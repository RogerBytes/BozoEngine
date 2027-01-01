#!/usr/bin/env python3
"""docker-windows-build: SoulCaliburIII_Recomp's Windows game (sc3.exe and its packs) built on Linux, in the bench's
build image (ghcr.io/rogerbytes/sc3-bench-build: GCC 16.2 for Windows at the port's kit versions, FFmpeg, SDL3, ImGui,
PyPy), with no Windows machine. Run it from the port's tree (or give --source); it needs Docker, Git and Python 3.11.

  python3 docker_windows_build.py --disc "/path/SoulCalibur III.iso" --out "~/Games/soul-calibur-3/drive_c/Games/SC3"

The image is pulled (made here only when it is not published), its versions checked against the trees; the engine is
the release the port pins (cmake/bozo_engine.json), or --engine <tree>. The build and its caches are kept in
~/.cache/docker-windows-build/<the source's name>, so the next build only does what changed (the packs are made once).
--out receives the files that differ (sc3.exe, packs/, the stamps); nothing else there is touched. The game as it is
played: the bench's seam off (--bench turns it on). Linux only: on Windows, the port's own kit builds natively.
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tarfile
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)


def pinned_engine(source, cache):
    """The BozoEngine release the port pins (cmake/bozo_engine.json), fetched once and checked by its SHA-256."""
    pin = json.load(open(os.path.join(source, 'cmake', 'bozo_engine.json'), encoding='utf-8'))
    v, sha = pin['version'], pin['sha256']
    dest = os.path.join(cache, f'BozoEngine-{v}')
    if os.path.isfile(os.path.join(dest, 'CMakeLists.txt')):
        return dest, f'release v{v}'
    os.makedirs(cache, exist_ok=True)
    archive = os.path.join(cache, f'BozoEngine-{v}.tar.gz')
    url = f'https://github.com/TheBozos/BozoEngine/releases/download/v{v}/BozoEngine-{v}.tar.gz'
    print(f'BozoEngine {v}: {url}', flush=True)
    with urllib.request.urlopen(url, timeout=600) as r, open(archive + '.part', 'wb') as f:
        shutil.copyfileobj(r, f, 1 << 22)
    h = hashlib.sha256(open(archive + '.part', 'rb').read()).hexdigest()
    if h != sha:
        os.remove(archive + '.part')
        raise SystemExit(f'BozoEngine {v}: SHA-256 {h}, not the pinned {sha}')
    os.replace(archive + '.part', archive)
    part = dest + '.part'
    shutil.rmtree(part, ignore_errors=True)
    os.makedirs(part)
    with tarfile.open(archive) as t:
        try:
            t.extractall(part, filter='tar')
        except TypeError:
            t.extractall(part)
    tops = os.listdir(part)
    os.replace(os.path.join(part, tops[0]) if len(tops) == 1 else part, dest)
    shutil.rmtree(part, ignore_errors=True)
    return dest, f'release v{v}'


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--source', default='.', help="the port's tree (default: here)")
    ap.add_argument('--engine', help="BozoEngine's tree (default: the release the port pins)")
    ap.add_argument('--disc', required=True, help="the game's disc image (.iso)")
    ap.add_argument('--out', help='the game folder to put sc3.exe and its packs in (default: <work>/out/SC3, nothing copied)')
    ap.add_argument('--bench', action='store_true', help="the bench's build (its seam on: BOZO_BENCH=ON)")
    args = ap.parse_args()
    import deps
    gone = [d for d in deps.missing() if not d.startswith('pactl')]  # the sound is the bench's, not the build's
    if gone:
        raise SystemExit('docker-windows-build needs: ' + '; '.join(gone))
    import build
    source = os.path.abspath(os.path.expanduser(args.source))
    if not os.path.isfile(os.path.join(source, 'cmake', 'bozo.cmake')):
        raise SystemExit(f"{source}: not SoulCaliburIII_Recomp's tree (no cmake/bozo.cmake): run it there or give --source")
    disc = os.path.abspath(os.path.expanduser(args.disc))
    if not os.path.isfile(disc):
        raise SystemExit(f'the disc image is not there: {disc}')
    work = os.path.join(os.path.expanduser('~/.cache/docker-windows-build'), os.path.basename(source.rstrip('/')))
    for d in ('build', 'out', 'home', 'src/game', 'src/engine'):  # (the mount points: made here, not by Docker as root)
        os.makedirs(os.path.join(work, d), exist_ok=True)
    if args.engine:
        engine, engine_what = os.path.abspath(os.path.expanduser(args.engine)), 'tree'
    else:
        engine, engine_what = pinned_engine(source, os.path.join(os.path.dirname(work), 'engines'))
    print(f'the port: {source}\nBozoEngine: {engine} ({engine_what})\nthe disc: {disc}\nthe work: {work}', flush=True)
    image = build.build_image(work, source, engine)

    def commit(tree):
        done = subprocess.run(['git', '-C', tree, 'rev-parse', 'HEAD'], capture_output=True, text=True)
        return done.stdout.strip() if done.returncode == 0 else 'unknown'
    command = ['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}', '-e', 'HOME=/cross/home',
               '-e', f'BENCH_IMAGE={image}', '-e', f'BENCH={"ON" if args.bench else "OFF"}',
               '-e', f'GAME_COMMIT={commit(source)}', '-e', f'ENGINE_COMMIT={commit(engine) if args.engine else engine_what}',
               '-v', f'{work}:/cross', '-v', f'{source}:/cross/src/game:ro', '-v', f'{engine}:/cross/src/engine:ro',
               '-v', f'{os.path.dirname(disc)}:/disc:ro', '-v', f'{HERE}:/bench:ro',
               image, 'bash', '/bench/cross_build.sh', os.path.basename(disc)]
    print(f'building ({os.cpu_count()} processors, {image}, the bench\'s seam {"on" if args.bench else "off"})', flush=True)
    code = subprocess.run(command).returncode
    if code != 0:
        raise SystemExit(f'the build failed (code {code}); its logs: {work}/build/*.log')
    built = os.path.join(work, 'out', 'SC3')
    if not args.out:
        print(f'built: {built}', flush=True)
        return
    out = os.path.abspath(os.path.expanduser(args.out))
    os.makedirs(out, exist_ok=True)
    changed = 0
    for base, _, files in os.walk(built):
        for f in files:
            src = os.path.join(base, f)
            dst = os.path.join(out, os.path.relpath(src, built))
            if os.path.isfile(dst) and os.path.getsize(dst) == os.path.getsize(src) and \
                    subprocess.run(['cmp', '-s', src, dst]).returncode == 0:
                continue
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copy2(src, dst + '.part')
            os.replace(dst + '.part', dst)
            changed += 1
            print(f'  {os.path.relpath(dst, out)}', flush=True)
    print(f'installed into {out}: {changed} file(s) changed', flush=True)


if __name__ == '__main__':
    main()

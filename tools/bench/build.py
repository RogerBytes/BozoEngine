#!/usr/bin/env python3
"""The bench's build: the port built for Windows on the host, in the bench's Docker image (cross/Dockerfile.cross and
Dockerfile.deps: GCC 16.2 for Windows at the port's kit versions, FFmpeg, SDL3, ImGui, wyrmyon, PyPy; ready-made on
GHCR, built here only when it is not there), from the trees of [build] sources, then installed into the game's folder in
the bench's own prefix (runtime.py: drive_c/Games/<key>). No VM, no Wine, no Lutris.

  python3 build.py                          build, then install
  python3 build.py --no-install             build only
  python3 build.py --install                install the last build only
  python3 build.py --branch B [--engine-branch E] [--fresh]
                                            a branch of the fork (a pull request's) built alone, the game as players
                                            get it (docker_windows_build.py), nothing installed
  python3 build.py --docker-windows-build ...   docker_windows_build.py (its own arguments)
  python3 build.py --runtime-check          what the bench's Proton runtime sees of the graphics (runtime.py --check)

The install: the output's files that differ copied (times kept), nothing deleted; the game's ELF taken from the disc
and the disc itself linked ([pcsx2] iso, the disc PCSX2 runs), once. The build's log: runs/<game>/<date>-build/build.log.
"""
import argparse
import datetime
import os
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bench_game  # noqa: E402
import port as port_run  # noqa: E402

HOME = os.path.expanduser('~')
QUIET = False  # --quiet: a build line now and then instead of all of them


def host_check():
    """(01/01/2027) the system's dependencies of the bench (deps.py), then the build image's versions."""
    import deps
    deps.check()

def bench_image_tags(cross_dir):
    """(31/12) the toolchain image's tag (the first 12 hex digits of Dockerfile.cross's SHA-256) and the build image's
    (of Dockerfile.cross then Dockerfile.deps), as .github/workflows/bench-image.yml publishes them."""
    import hashlib
    a = open(os.path.join(cross_dir, 'Dockerfile.cross'), 'rb').read()
    b = open(os.path.join(cross_dir, 'Dockerfile.deps'), 'rb').read()
    base = 'ghcr.io/rogerbytes/sc3-bench-build:'
    return base + hashlib.sha256(a).hexdigest()[:12], base + hashlib.sha256(a + b).hexdigest()[:12]


def bench_image_pins(cross, game_dir=None, engine_dir=None):
    """(31/12, Harry: the image must follow the port's versions, checked by the bench) each version Dockerfile.deps puts
    in the image against the one the trees pin (the port's scripts/make_build_kit.py for FFmpeg, the engine's
    runtime/CMakeLists.txt for SDL3, ImGui and wyrmyon): any one apart stops the build and says which."""
    bench = os.path.dirname(os.path.abspath(__file__))
    deps = open(os.path.join(bench, 'cross', 'Dockerfile.deps'), encoding='utf-8').read()
    arg = dict(re.findall(r'^ARG (\w+)=(\S+)', deps, re.M))
    game_dir = game_dir or os.path.join(cross, 'src', 'game')
    engine_dir = engine_dir or os.path.join(cross, 'src', 'engine')
    kit = os.path.join(game_dir, 'scripts', 'make_build_kit.py')
    cm = os.path.join(engine_dir, 'runtime', 'CMakeLists.txt')
    kit_ = open(kit, encoding='utf-8').read() if os.path.isfile(kit) else ''
    cm_ = open(cm, encoding='utf-8').read() if os.path.isfile(cm) else ''
    apart = []
    m = re.search(r"FFMPEG = \{.*?'version': '([^']+)'.*?'sha256': '([0-9a-f]+)'", kit_, re.S)
    if not m or (m.group(1), m.group(2)) != (arg.get('FF_VERSION'), arg.get('FF_SHA256')):
        apart.append(f'FFmpeg: the port {m.groups() if m else "not found"}, the image {arg.get("FF_VERSION")}')
    for name, url_re in (('SDL3', r'FetchContent_Declare\(SDL3\s+URL (\S+)\s+URL_HASH SHA256=([0-9a-f]+)'),
                         ('IMGUI', r'FetchContent_Declare\(imgui\s+URL (\S+)\s+URL_HASH SHA256=([0-9a-f]+)'),
                         ('WYRMYON', r'windows-x64\)\s+set\(bozo_wyrmyon_lib \S+\)\s+set\(bozo_wyrmyon_url (\S+)\)\s+'
                                     r'set\(bozo_wyrmyon_sha256 ([0-9a-f]+)\)')):
        m = re.search(url_re, cm_)
        if not m or (m.group(1), m.group(2)) != (arg.get(name + '_URL'), arg.get(name + '_SHA256')):
            apart.append(f'{name}: the engine {m.group(1) if m else "not found"}, the image {arg.get(name + "_URL")}')
    # (01/01, Harry) PyPy: the release the engine pins (cmake/build_python.cmake) for Linux x86-64
    bp = os.path.join(engine_dir, 'cmake', 'build_python.cmake')
    bp_ = open(bp, encoding='utf-8').read() if os.path.isfile(bp) else ''
    v = re.search(r'set\(bozo_pypy_version "([^"]+)"\)', bp_)
    h = re.search(r'set\(bozo_pypy_file "linux64\.tar\.gz"\)\s+set\(bozo_pypy_sha256 ([0-9a-f]+)\)', bp_)
    # (an engine older than its PyPy pin: nothing to check, the image's PyPy runs the build scripts as a plain Python 3)
    if bp_ and (not v or not h or (v.group(1), h.group(1)) != (arg.get('PYPY_VERSION'), arg.get('PYPY_SHA256'))):
        apart.append(f'PyPy: the engine {v.group(1) if v else "not found"}, the image {arg.get("PYPY_VERSION")}')
    if apart:
        raise SystemExit('the build image is behind the trees (cross/Dockerfile.deps to bring up to date, published '
                         'again by bench-image.yml): ' + '; '.join(apart))
    print('the build image\'s versions: the same as the trees\' (FFmpeg, SDL3, ImGui, wyrmyon, PyPy)', flush=True)



def clean_cross(really):
    """(31/12, Harry: no Wine, the Docker build checked by B018-B023) what the earlier builds on the host left in
    <bench>/cross and in Docker: the Wine prefix and its kit, their outputs, the Clang build, FFmpeg built on the host
    (now in the image), and every build image but the one in use. Without --yes, only listed with their sizes."""
    bench = os.path.dirname(os.path.abspath(__file__))
    cross = os.path.join(bench, 'cross')
    gone = ['wine', 'wine-out', 'kit2', 'kit2.part', 'docker-ctx', 'docker-out', 'Dockerfile', 'make_kit.py', 'ffmpeg',
            'ffmpeg-gcc', 'ffmpeg-host', 'work', os.path.join('build', 'game'), os.path.join('build', 'game-configure.log'),
            os.path.join('build', 'game-build.log')]

    def size(path):
        if os.path.isfile(path) or os.path.islink(path):
            return os.lstat(path).st_size
        return sum(os.lstat(os.path.join(b, f)).st_size for b, _, fs in os.walk(path) for f in fs)
    total = 0
    for rel in gone:
        path = os.path.join(cross, rel)
        if not os.path.lexists(path):
            continue
        n = size(path)
        total += n
        print(f'  cross/{rel}: {n / 1e9:.2f} GB', flush=True)
        if really:
            if os.path.isdir(path) and not os.path.islink(path):
                # the Wine prefix and the kit hold read-only files
                subprocess.run(['chmod', '-R', 'u+w', path], check=False)
                shutil.rmtree(path)
            else:
                os.remove(path)
    _, image = bench_image_tags(cross)
    listed = subprocess.run(['docker', 'images', '--format', '{{.Repository}}:{{.Tag}} {{.ID}} {{.Size}}'],
                            capture_output=True, text=True).stdout.splitlines()
    old = [l for l in listed if 'sc3-bench-build' in l.split()[0] and l.split()[0] != image]
    for l in old:
        print(f'  Docker image {l}', flush=True)
        if really:
            subprocess.run(['docker', 'rmi', l.split()[0]], check=False, capture_output=True)
    print(f'{"deleted" if really else "to delete (build.py --clean-cross --yes)"}: {total / 1e9:.1f} GB in cross/, '
          f'{len(old)} Docker image(s); kept: cross/src, cross/build/game-gcc, cross/build/tools, cross/out, {image}', flush=True)
    if really:
        subprocess.run(['docker', 'image', 'prune', '-f'], check=False, capture_output=True)



def pack_sums():
    """(31/12, B019: the Docker build's 7 pack files installed as changed over the Wine build's) each pack file's SHA-256
    in the bench's pack folders (the Docker build, the Wine build with the VM's kit, the Clang build, the installed
    game), and for a text file (.leaves) the same once its line ends are made one ("\r\n" as "\n")."""
    import hashlib
    bench = os.path.dirname(os.path.abspath(__file__))
    folders = {'docker': os.path.join(bench, 'cross', 'build', 'game-gcc', 'packs'),
               'wine (the VM\'s kit)': os.path.join(bench, 'cross', 'wine-out', 'SC3', 'packs'),
               'clang': os.path.join(bench, 'cross', 'build', 'game', 'packs')}
    names = sorted({n for d in folders.values() if os.path.isdir(d) for n in os.listdir(d)})
    for n in names:
        sums = {}
        for k, d in folders.items():
            f = os.path.join(d, n)
            if not os.path.isfile(f):
                continue
            h, h2 = hashlib.sha256(), hashlib.sha256()
            with open(f, 'rb') as fh:
                for chunk in iter(lambda: fh.read(1 << 22), b''):
                    h.update(chunk)
                    if n.endswith('.leaves'):
                        h2.update(chunk.replace(b'\r\n', b'\n'))
            sums[k] = (h.hexdigest()[:16], h2.hexdigest()[:16] if n.endswith('.leaves') else None, os.path.getsize(f))
        groups = {}
        for k, (a, _, _) in sums.items():
            groups.setdefault(a, []).append(k)
        line = f'{n}: ' + '; '.join(f'{" = ".join(ks)} {a} ({sums[ks[0]][2]} bytes)' for a, ks in groups.items())
        if n.endswith('.leaves') and len(groups) > 1:
            same = len({b for _, b, _ in sums.values()}) == 1
            line += ' -- with one line end: ' + ('the same' if same else 'still apart')
        print(line, flush=True)



def pack_check(every):
    """(31/12, Harry: PyPy for the packs) the port's texture pack script run in the build image on one leaf in EVERY
    (spread over the disc), once with Python and once with PyPy, all processors each: the two times, and the two packs
    and keys files compared byte for byte. Needs a Docker build before (the disc's files in cross/build/disc)."""
    bench = os.path.dirname(os.path.abspath(__file__))
    cross = os.path.join(bench, 'cross')
    _, image = bench_image_tags(os.path.join(bench, 'cross'))
    if subprocess.run(['docker', 'image', 'inspect', image], capture_output=True).returncode != 0:
        subprocess.run(['docker', 'pull', '-q', image], check=True)
    script = r"""
set -euo pipefail
cd /cross/src/game
export BOZO_ENGINE_TOOLS=/cross/src/engine/tools
ONLY=$(python3 -c '
import sys; sys.path.insert(0, "scripts"); sys.path.insert(0, "/cross/src/engine/tools")
from sc3_texture_pack import olk_leaves
with open("/cross/build/disc/ROOT.OLK", "rb") as f:
    leaves = [p for p, o, s in olk_leaves(f) if s]
print(",".join(leaves[::%d]))
print(len(leaves[::%d]), "of", len(leaves), "leaves", file=sys.stderr)')
rm -rf /tmp/pc && mkdir -p /tmp/pc
for py in python3 pypy3; do
    start=$(date +%%s.%%N)
    $py -I scripts/sc3_texture_pack.py /cross/build/disc /tmp/pc/$py.pack --only "$ONLY" > /tmp/pc/$py.log 2>&1 || { tail -20 /tmp/pc/$py.log; exit 1; }
    end=$(date +%%s.%%N)
    echo "$py ($($py --version 2>&1 | tr '\n' ' ')): $(python3 -c "print(round($end - $start, 1))") s; $(tail -1 /tmp/pc/$py.log)"
done
for f in pack keys; do
    if cmp -s /tmp/pc/python3.$f /tmp/pc/pypy3.$f; then echo "the $f files: the same, byte for byte ($(stat -c %%s /tmp/pc/python3.$f) bytes)"
    else echo "the $f files: APART"; fi
done
""" % (every, every)
    done = subprocess.run(['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}', '-e', 'HOME=/tmp',
                           '-v', f'{cross}:/cross', image, 'bash', '-c', script])
    raise SystemExit(done.returncode)



def build_image(cross, game_dir=None, engine_dir=None):
    """(01/01/2027) the build image, its versions checked against the trees: pulled from GHCR, made here when it is not
    there (the toolchain first, then FFmpeg, the sources and PyPy). Its tag."""
    bench = os.path.dirname(os.path.abspath(__file__))
    # (31/12, Harry) two files: the toolchain (Dockerfile.cross, GCC 16.2: about an hour) and on top of it what the
    # build used to make or download here (Dockerfile.deps: FFmpeg, SDL3, ImGui, wyrmyon); published ready-made by
    # the engine fork's workflow (bench-image.yml) and pulled; made here only when it is not there
    bench_image_pins(cross, game_dir, engine_dir)
    tool_tag, image = bench_image_tags(os.path.join(bench, 'cross'))
    if subprocess.run(['docker', 'image', 'inspect', image], capture_output=True).returncode != 0 and \
            subprocess.run(['docker', 'pull', '-q', image], capture_output=True).returncode == 0:
        print(f'the build image {image}: downloaded', flush=True)
    if subprocess.run(['docker', 'image', 'inspect', image], capture_output=True).returncode != 0:
        ctx = os.path.join(cross, 'docker-cross-ctx')  # the Dockerfile alone (cross/ holds gigabytes)
        if subprocess.run(['docker', 'image', 'inspect', tool_tag], capture_output=True).returncode != 0 and \
                subprocess.run(['docker', 'pull', '-q', tool_tag], capture_output=True).returncode != 0:
            print(f'making the toolchain image {tool_tag} here (GCC 16.2 for Windows built: once, about an hour)', flush=True)
            shutil.rmtree(ctx, ignore_errors=True)
            os.makedirs(ctx)
            shutil.copy2(os.path.join(bench, 'cross', 'Dockerfile.cross'), os.path.join(ctx, 'Dockerfile'))
            subprocess.run(['docker', 'build', '-t', tool_tag, ctx], check=True)
        print(f'making the build image {image} here (FFmpeg, SDL3, ImGui, wyrmyon)', flush=True)
        shutil.rmtree(ctx, ignore_errors=True)
        os.makedirs(ctx)
        shutil.copy2(os.path.join(bench, 'cross', 'Dockerfile.deps'), os.path.join(ctx, 'Dockerfile'))
        subprocess.run(['docker', 'build', '--build-arg', f'TOOLCHAIN={tool_tag}', '-t', image, ctx], check=True)
    return image


def docker_build(game, build, install_only=False, no_install=False):
    """(31/12, the build without the VM, decided 29/12) the port built on the host in the cross compiler's container
    (cross/Dockerfile.cross: mingw-w64 GCC for the UCRT, no Wine), every processor used, from the trees of
    [build] sources (their branches, brought up to date here with git), then installed (install_output): the files
    of the output that differ copied into the game folder, nothing deleted. Everything in <bench>/cross; nothing
    installed on the system."""
    bench = os.path.dirname(os.path.abspath(__file__))
    cross = os.path.join(bench, 'cross')
    for d in ('src', 'build', 'out', 'home'):
        os.makedirs(os.path.join(cross, d), exist_ok=True)
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    run = os.path.join(game['runs'], f'{stamp}-build')
    os.makedirs(run)
    log = os.path.join(run, 'build.log')
    if not install_only:
        update_trees(build, cross)
        # (31/12, with Harry: no Wine) the image made here from cross/Dockerfile.cross (mingw-w64 GCC for the UCRT),
        # once per version of that file: its tag a hash of it
        import hashlib
        image = build_image(cross)
        iso = os.path.expanduser(game.get('pcsx2', {}).get('iso', ''))
        if not os.path.isfile(iso):
            raise SystemExit(f'the disc image is not there: {iso}')
        command = ['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}', '-e', 'HOME=/cross/home',
                   '-e', f'BENCH_IMAGE={image}',
                   '-v', f'{cross}:/cross', '-v', f'{os.path.dirname(iso)}:/disc:ro', '-v', f'{bench}:/bench:ro',
                   image, 'bash', '/bench/cross_build.sh', os.path.basename(iso)]
        print(f'building on the host ({os.cpu_count()} processors, {image}); the log: {log}', flush=True)
        started = time.monotonic()
        with open(log, 'w', encoding='utf-8', errors='replace') as out:
            out.write(' '.join(command) + '\n')
            out.flush()
            process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
            for line in process.stdout:
                out.write(line)
                out.flush()
                print(line, end='', flush=True)
            code = process.wait()
        minutes = (time.monotonic() - started) / 60
        if code != 0:
            raise SystemExit(f'the build failed after {minutes:.1f} min (code {code}): see {log}')
        print(f'built in {minutes:.1f} min', flush=True)
        if no_install:
            return
    install_output(game, build, os.path.join(cross, 'out', 'SC3'))


def update_trees(build, cross):
    """The trees of [build] sources ("URL BRANCH KEY" lines, KEY commit / engine_commit) in <cross>/src/game and
    <cross>/src/engine, brought up to date with git."""
    trees = {}
    for line in build.get('sources', []):
        url, branch, key = line.split()
        trees['engine' if key == 'engine_commit' else 'game'] = (url, branch)
    for name, (url, branch) in trees.items():
        where = os.path.join(cross, 'src', name)
        if not os.path.isdir(os.path.join(where, '.git')):
            subprocess.run(['git', 'init', '-q', where], check=True)
        subprocess.run(['git', '-C', where, 'fetch', '-q', url, branch], check=True)
        subprocess.run(['git', '-C', where, 'checkout', '-qf', 'FETCH_HEAD'], check=True)
        subprocess.run(['git', '-C', where, 'clean', '-fdq'], check=True)


def install_output(game, build, output):
    """A built game folder installed into the game's folder in the bench's prefix: the files that differ copied, nothing
    deleted; the game's ELF ([port] elf) taken from the disc and the disc ([port] disc) linked to [pcsx2] iso, once."""
    port = game['port']
    target = port_run.bench_paths(game)[1]
    os.makedirs(target, exist_ok=True)
    changed = 0
    for base, _, files in os.walk(output):
        for name in files:
            src = os.path.join(base, name)
            rel = os.path.relpath(src, output)
            dest = os.path.join(target, rel)
            if os.path.isfile(dest) and os.path.getsize(dest) == os.path.getsize(src) and \
                    abs(os.path.getmtime(dest) - os.path.getmtime(src)) < 2.5:
                continue
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            shutil.copy2(src, dest + '.part')
            os.replace(dest + '.part', dest)
            changed += 1
            print(f'  installed {rel}', flush=True)
    iso = os.path.abspath(os.path.expanduser(game.get('pcsx2', {}).get('iso', '')))
    if port.get('disc'):
        there = os.path.join(target, port['disc'])
        if os.path.realpath(there) != os.path.realpath(iso):
            if os.path.lexists(there):
                os.remove(there)
            os.symlink(iso, there)
            print(f'  {port["disc"]} -> {iso}', flush=True)
    if port.get('elf') and not os.path.isfile(os.path.join(target, port['elf'])):
        import ps2_disc
        data = ps2_disc.read_file(iso, port['elf'])
        if not data:
            raise SystemExit(f'{port["elf"]} is not on the disc {iso}')
        with open(os.path.join(target, port['elf']) + '.part', 'wb') as f:
            f.write(data)
        os.replace(os.path.join(target, port['elf']) + '.part', os.path.join(target, port['elf']))
        print(f'  {port["elf"]} taken from the disc', flush=True)
    print(f'installed into {target}: {changed} file(s) changed', flush=True)


def main():
    # (01/01/2027, B037) build.py --runtime-check: runtime.py --check through the queue's tools
    if sys.argv[1:] == ['--runtime-check']:
        import runtime
        runtime.check()
        raise SystemExit(0)
    # (01/01/2027) build.py --docker-windows-build <its arguments>: docker_windows_build.py through the queue's tools
    if len(sys.argv) > 1 and sys.argv[1] == '--docker-windows-build':
        import docker_windows_build
        sys.argv = [sys.argv[0]] + sys.argv[2:]
        return docker_windows_build.main()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--no-install', action='store_true', help='build only')
    parser.add_argument('--install', action='store_true', help='install the last build only')
    parser.add_argument('--branch', help="a branch of the fork (a pull request's) built alone, the game as players get "
                                          "it (docker_windows_build.py), nothing installed")
    parser.add_argument('--engine-branch', help="with --branch: a branch of the engine's fork built with it (the "
                                                 "release the branch pins otherwise)")
    parser.add_argument('--fresh', action='store_true', help='with --branch: its work folder emptied first, a first build from nothing')
    parser.add_argument('--quiet', action='store_true', help='a build line now and then, not all of them')
    parser.add_argument('--clean-cross', action='store_true', help='(31/12) what the Wine and Clang builds left: listed, deleted with --yes')
    parser.add_argument('--yes', action='store_true', help='with --clean-cross: delete')
    parser.add_argument('--pack-sums', action='store_true', help='(31/12) the pack files of the Docker, Wine and Clang builds compared')
    parser.add_argument('--pack-check', type=int, default=0, metavar='EVERY',
                        help='(31/12) the texture pack with Python and with PyPy in the build image, on one leaf in EVERY: times, the same bytes')
    parser.add_argument('--host-check', action='store_true', help="the system's dependencies of the bench (deps.py): nothing built")
    bench_game.add_argument(parser)
    args = parser.parse_args()
    if args.clean_cross:
        clean_cross(args.yes)
        return
    if args.pack_sums:
        pack_sums()
        return
    if args.pack_check:
        pack_check(args.pack_check)
    if args.host_check:
        host_check()
        return
    import deps
    deps.check()  # (01/01/2027) what the bench needs from the system
    global QUIET
    QUIET = args.quiet
    game = bench_game.load(args.game)
    build = game.get('build')
    if not build:
        raise SystemExit(f'{game["path"]}: no [build] section')
    if args.branch:
        branch_build(game, build, args)
        return
    docker_build(game, build, install_only=args.install, no_install=args.no_install)


def branch_build(game, build, args):
    """(01/01/2027, no VM) a pull request's branch of the fork (and of the engine's with --engine-branch) fetched into
    <bench>/cross/pr/, then built by docker_windows_build.py: the game as players get it, nothing installed."""
    import re as _re
    import docker_windows_build
    for value, name in ((args.branch, '--branch'), (args.engine_branch, '--engine-branch')):
        if value and not _re.fullmatch(r'[A-Za-z0-9._/-]+', value):
            raise SystemExit(f'{name}: letters, digits, . _ / - only')
    urls = {('engine' if line.split()[2] == 'engine_commit' else 'game'): line.split()[0] for line in build.get('sources', [])}
    pr = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cross', 'pr')
    trees = {'game': args.branch}
    if args.engine_branch:
        trees['engine'] = args.engine_branch
    for name, branch in trees.items():
        where = os.path.join(pr, name)
        if not os.path.isdir(os.path.join(where, '.git')):
            subprocess.run(['git', 'init', '-q', where], check=True)
        subprocess.run(['git', '-C', where, 'fetch', '-q', urls[name], branch], check=True)
        subprocess.run(['git', '-C', where, 'checkout', '-qf', 'FETCH_HEAD'], check=True)
        subprocess.run(['git', '-C', where, 'clean', '-fdq'], check=True)
    if args.fresh:
        shutil.rmtree(os.path.join(HOME, '.cache', 'docker-windows-build', 'game'), ignore_errors=True)
    argv = ['--source', os.path.join(pr, 'game'), '--disc', os.path.expanduser(game['pcsx2']['iso'])]
    if args.engine_branch:
        argv += ['--engine', os.path.join(pr, 'engine')]
    sys.argv = [sys.argv[0]] + argv
    docker_windows_build.main()


if __name__ == '__main__':
    main()

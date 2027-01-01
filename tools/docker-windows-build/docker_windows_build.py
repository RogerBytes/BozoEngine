#!/usr/bin/env python3
"""docker-windows-build: a port's Windows game built on Linux, with no Windows machine and nothing installed but
Docker, Git and Python 3.11: in BozoEngine's Windows build image (Dockerfile.toolchain and Dockerfile.deps: GCC,
binutils and mingw-w64 at the versions tools/release/toolchain.sha256 pins, FFmpeg, SDL3, Dear ImGui, wyrmyon and PyPy
at the engine's pins), pulled ready-made (ghcr.io/thebozos/bozo-windows-build), made locally only when it is not
published.

  python3 <BozoEngine>/tools/docker-windows-build/docker_windows_build.py --source <port> --disc <game.iso> --out <folder>

The engine is the tree this tool is in (--engine for another). The engine's part is the same for every port: the image's
versions checked against the engine's pins, the engine's host tools built (inside.sh), then the port's own recipe run
(its scripts/docker_windows_build.sh, or --recipe), which configures and builds the game and puts its folder in
$BOZO_OUT (inside.sh lists what it is given). The build and its caches are kept in
~/.cache/docker-windows-build/<the port's folder name> (--work for another), so the next build does only what changed.
--out receives the files that differ; nothing else there is touched. Linux only: on Windows, a port's own kit builds
natively.
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REGISTRY = os.environ.get('BOZO_WINDOWS_BUILD_REGISTRY', 'ghcr.io/thebozos')
NAME = os.environ.get('BOZO_WINDOWS_BUILD_NAME', 'bozo-windows-build')   # the package's name on the registry


def tags(registry=REGISTRY):
    """(the toolchain image, the build image): their tags the first 12 hex digits of the SHA-256 of
    Dockerfile.toolchain, and of Dockerfile.toolchain then Dockerfile.deps (as windows-build-image.yml publishes)."""
    a = open(os.path.join(HERE, 'Dockerfile.toolchain'), 'rb').read()
    b = open(os.path.join(HERE, 'Dockerfile.deps'), 'rb').read()
    base = f'{registry}/{NAME}:'
    return base + 'toolchain-' + hashlib.sha256(a).hexdigest()[:12], base + hashlib.sha256(a + b).hexdigest()[:12]


def read(path):
    return open(path, encoding='utf-8').read() if os.path.isfile(path) else ''


def pins(engine):
    """Each version the image carries against the one the engine pins: the toolchain (tools/release/toolchain.sha256),
    SDL3, Dear ImGui and wyrmyon (runtime/CMakeLists.txt), PyPy (cmake/build_python.cmake, when the engine has it).
    Any one apart stops the build and says which; a line otherwise."""
    tool = dict(re.findall(r'^ARG (\w+)=(\S+)', read(os.path.join(HERE, 'Dockerfile.toolchain')), re.M))
    arg = dict(re.findall(r'^ARG (\w+)=(\S+)', read(os.path.join(HERE, 'Dockerfile.deps')), re.M))
    apart = []
    chain = read(os.path.join(engine, 'tools', 'release', 'toolchain.sha256'))
    for name, pkg, key in (('GCC', r'mingw-w64-ucrt-x86_64-gcc-([\d.]+)-', 'GCC_VERSION'),
                           ('binutils', r'mingw-w64-ucrt-x86_64-binutils-([\d.]+)-', 'BINUTILS_VERSION'),
                           ('mingw-w64', r'mingw-w64-ucrt-x86_64-crt-[\d.]+\.r\d+\.g([0-9a-f]+)-', 'MINGW_COMMIT')):
        m = re.search(pkg, chain)
        if chain and (not m or m.group(1) != tool.get(key)):
            apart.append(f'{name}: the engine {m.group(1) if m else "not found"}, the image {tool.get(key)}')
    cm = read(os.path.join(engine, 'runtime', 'CMakeLists.txt'))
    for name, url_re in (('SDL3', r'FetchContent_Declare\(SDL3\s+URL (\S+)\s+URL_HASH SHA256=([0-9a-f]+)'),
                         ('IMGUI', r'FetchContent_Declare\(imgui\s+URL (\S+)\s+URL_HASH SHA256=([0-9a-f]+)'),
                         ('WYRMYON', r'windows-x64\)\s+set\(bozo_wyrmyon_lib \S+\)\s+set\(bozo_wyrmyon_url (\S+)\)\s+'
                                     r'set\(bozo_wyrmyon_sha256 ([0-9a-f]+)\)')):
        m = re.search(url_re, cm)
        if not m or (m.group(1), m.group(2)) != (arg.get(name + '_URL'), arg.get(name + '_SHA256')):
            apart.append(f'{name}: the engine {m.group(1) if m else "not found"}, the image {arg.get(name + "_URL")}')
    bp = read(os.path.join(engine, 'cmake', 'build_python.cmake'))
    v = re.search(r'set\(bozo_pypy_version "([^"]+)"\)', bp)
    h = re.search(r'set\(bozo_pypy_file "linux64\.tar\.gz"\)\s+set\(bozo_pypy_sha256 ([0-9a-f]+)\)', bp)
    if bp and (not v or not h or (v.group(1), h.group(1)) != (arg.get('PYPY_VERSION'), arg.get('PYPY_SHA256'))):
        apart.append(f'PyPy: the engine {v.group(1) if v else "not found"}, the image {arg.get("PYPY_VERSION")}')
    if apart:
        raise SystemExit('the Windows build image is behind the engine (tools/docker-windows-build/Dockerfile.* to '
                         'bring up to date): ' + '; '.join(apart))
    print('the image\'s versions: the engine\'s (toolchain, SDL3, ImGui, wyrmyon' + (', PyPy)' if bp else ')'), flush=True)


def image(engine, registry=REGISTRY):
    """The build image: its versions checked, pulled, else made here (the toolchain first when it is not published:
    GCC built, about an hour, once)."""
    pins(engine)
    tool, full = tags(registry)

    def have(tag):
        return subprocess.run(['docker', 'image', 'inspect', tag], capture_output=True).returncode == 0

    def pull(tag):
        return subprocess.run(['docker', 'pull', '-q', tag], capture_output=True).returncode == 0
    if have(full):
        return full
    if pull(full):
        print(f'the build image {full}: downloaded', flush=True)
        return full
    ctx = os.path.join(os.path.expanduser('~/.cache/docker-windows-build'), 'image-context')
    if not have(tool) and not pull(tool):
        print(f'making the toolchain image {tool} here (GCC for Windows built: once, about an hour)', flush=True)
        shutil.rmtree(ctx, ignore_errors=True)
        os.makedirs(ctx)
        shutil.copy2(os.path.join(HERE, 'Dockerfile.toolchain'), os.path.join(ctx, 'Dockerfile'))
        subprocess.run(['docker', 'build', '-t', tool, ctx], check=True)
    print(f'making the build image {full} here (FFmpeg, SDL3, ImGui, wyrmyon, PyPy)', flush=True)
    shutil.rmtree(ctx, ignore_errors=True)
    os.makedirs(ctx)
    shutil.copy2(os.path.join(HERE, 'Dockerfile.deps'), os.path.join(ctx, 'Dockerfile'))
    subprocess.run(['docker', 'build', '--build-arg', f'TOOLCHAIN={tool}', '-t', full, ctx], check=True)
    return full


def missing():
    """What the tool needs from the system and does not find."""
    out = []
    if sys.version_info < (3, 11):
        out.append(f'Python 3.11 or newer (this one is {sys.version.split()[0]})')
    if not shutil.which('docker'):
        out.append('Docker')
    elif subprocess.run(['docker', 'info'], capture_output=True).returncode != 0:
        out.append("Docker's service, reachable by this user")
    if not shutil.which('git'):
        out.append('Git')
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--source', default='.', help="the port's tree (default: here)")
    ap.add_argument('--engine', default=os.path.dirname(os.path.dirname(HERE)),
                    help="BozoEngine's tree (default: the one this tool is in)")
    ap.add_argument('--disc', required=True, help="the game's disc image")
    ap.add_argument('--out', help='the game folder to put the build in (the files that differ; default: only built)')
    ap.add_argument('--work', help='the build\'s folder, kept between builds (default: ~/.cache/docker-windows-build/<port>)')
    ap.add_argument('--recipe', default='scripts/docker_windows_build.sh', help="the port's recipe, in its tree")
    ap.add_argument('--cmake-arg', action='append', default=[], metavar='ARG', help="a CMake argument for the port's "
                    'configure (given to its recipe as BOZO_CMAKE_ARGS), repeatable')
    ap.add_argument('--registry', default=REGISTRY, help=f'where the image is published (default: {REGISTRY})')
    args = ap.parse_args(argv)
    gone = missing()
    if gone:
        raise SystemExit('docker-windows-build needs: ' + '; '.join(gone))
    source = os.path.abspath(os.path.expanduser(args.source))
    engine = os.path.abspath(os.path.expanduser(args.engine))
    disc = os.path.abspath(os.path.expanduser(args.disc))
    if not os.path.isfile(os.path.join(source, args.recipe)):
        raise SystemExit(f'{source}: no {args.recipe} (the port\'s Windows build recipe): run it there or give --source')
    if not os.path.isfile(os.path.join(engine, 'CMakeLists.txt')):
        raise SystemExit(f'{engine}: not a BozoEngine tree')
    if not os.path.isfile(disc):
        raise SystemExit(f'the disc image is not there: {disc}')
    work = os.path.abspath(os.path.expanduser(args.work or os.path.join(
        '~/.cache/docker-windows-build', os.path.basename(source.rstrip('/')))))
    os.makedirs(os.path.join(work, 'home'), exist_ok=True)
    print(f'the port: {source}\nBozoEngine: {engine}\nthe disc: {disc}\nthe work: {work}', flush=True)
    tag = image(engine, args.registry)

    def commit(tree):
        done = subprocess.run(['git', '-C', tree, 'rev-parse', 'HEAD'], capture_output=True, text=True)
        return done.stdout.strip() if done.returncode == 0 else 'unknown'
    command = ['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}', '-e', 'HOME=/work/home',
               '-e', f'BOZO_IMAGE={tag}', '-e', f'BOZO_DISC=/disc/{os.path.basename(disc)}',
               '-e', f'BOZO_RECIPE={args.recipe}', '-e', f'BOZO_CMAKE_ARGS={" ".join(args.cmake_arg)}',
               '-e', f'BOZO_SOURCE_COMMIT={commit(source)}', '-e', f'BOZO_ENGINE_COMMIT={commit(engine)}',
               '-v', f'{work}:/work', '-v', f'{source}:/source:ro', '-v', f'{engine}:/engine:ro',
               '-v', f'{os.path.dirname(disc)}:/disc:ro', '-v', f'{HERE}:/bozo-windows-build:ro',
               tag, 'bash', '/bozo-windows-build/inside.sh']
    print(f'building ({os.cpu_count()} processors, {tag})', flush=True)
    code = subprocess.run(command).returncode
    if code != 0:
        raise SystemExit(f'the build failed (code {code}); its logs: {work}')
    built = os.path.join(work, 'out')
    if not args.out:
        print(f'built: {built}', flush=True)
        return built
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
    return built


if __name__ == '__main__':
    main()

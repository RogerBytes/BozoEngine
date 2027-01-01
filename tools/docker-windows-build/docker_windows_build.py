#!/usr/bin/env python3
"""docker-windows-build: a port's Windows game built on Linux, with no Windows machine and nothing installed but
Docker, Git and Python 3.11: in BozoEngine's Windows build image (Dockerfile.toolchain and Dockerfile.deps: GCC,
binutils and mingw-w64 at the versions tools/release/toolchain.sha256 pins, FFmpeg, SDL3, Dear ImGui, wyrmyon and PyPy
at the engine's pins), at the versions this engine pins, read where the engine already pins them (pins.py: no version
written in the Dockerfiles), pulled ready-made (ghcr.io/thebozos/bozo-windows-build), made locally only when it is not
published.

  python3 <BozoEngine>/tools/docker-windows-build/docker_windows_build.py --source <port> --disc <game.iso> --out <folder>

The engine is the tree this tool is in (--engine for another). Nothing is written for a port: the image for the
engine's versions, the engine's host tools built (inside.sh), then what the port needs found by reading
its CMake files and the disc (port_build.py: the disc's boot program for its <X>_ELF, the host tools for its
<X>_HOST_TOOLS, everything else its own defaults), its game and packs built, and the game folder put together. The build and its caches are kept in
~/.cache/docker-windows-build/<the port's folder name> (--work for another), so the next build does only what changed.
--out receives the files that differ; nothing else there is touched. Linux only: on Windows, a port's own kit builds
natively.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_REGISTRY = 'ghcr.io/thebozos'
REGISTRY = os.environ.get('BOZO_WINDOWS_BUILD_REGISTRY', DEFAULT_REGISTRY)
NAME = os.environ.get('BOZO_WINDOWS_BUILD_NAME', 'bozo-windows-build')   # the package's name on the registry


def image(engine, registry=REGISTRY):
    """The build image at the versions this engine pins (pins.py reads them where the engine already pins them; the
    tag changes with any of them): there already, pulled, else made here (the toolchain first when it is not
    published: GCC built, about half an hour, once)."""
    sys.path.insert(0, HERE)
    import pins
    tool, full, v = pins.tags(engine, registry, NAME)
    if registry != DEFAULT_REGISTRY:
        # (review of #479) another registry is trusted exactly as the engine's own: its image runs with the port's
        # sources, the disc and the build's output
        print(f'the image comes from {registry}, not {DEFAULT_REGISTRY} (--registry or BOZO_WINDOWS_BUILD_REGISTRY): it is '
              f'trusted as the engine\'s own; use a registry you control, with its digests in digests.txt', flush=True)
    print(f"the image for this engine's versions: GCC {v['GCC_VERSION']}, binutils {v['BINUTILS_VERSION']}, "
          f"SDL3, ImGui, wyrmyon" + (f", PyPy {v['PYPY_VERSION']}" if v['PYPY_VERSION'] else ' (no PyPy pinned)'),
          flush=True)

    def have(tag):
        return subprocess.run(['docker', 'image', 'inspect', tag], capture_output=True).returncode == 0

    # (review of #479) an image published for these versions is pulled by its digest when digests.txt names it (a
    # line "TAG DIGEST", added by hand from the publishing workflow's summary): what is run is then exactly the image
    # reviewed, whatever the registry serves under the tag; a tag with no line there is pulled by its name, and said
    digests = {}
    for line in open(os.path.join(HERE, 'digests.txt'), encoding='utf-8') if os.path.isfile(os.path.join(HERE, 'digests.txt')) else []:
        parts = line.split('#', 1)[0].split()
        if len(parts) == 2:
            digests[parts[0]] = parts[1]

    def pull(tag):
        """True once pulled; its reason said when not (docker's own words: a private package, a tag not published and a
        digest the registry does not hold each show as what they are)."""
        name = tag.rsplit(':', 1)[1]
        by_digest = name in digests
        ref = tag.rsplit(':', 1)[0] + '@' + digests[name] if by_digest else tag
        done = subprocess.run(['docker', 'pull', '-q', ref], capture_output=True, text=True)
        if done.returncode != 0:
            why = (done.stderr.strip().splitlines() or ['no reason given'])[-1]
            print(f'the image {ref}: not pulled ({why})' +
                  (': its digest in digests.txt is not what the registry holds for it' if by_digest and
                   'manifest unknown' in why.lower() else ''), flush=True)
            return False
        if by_digest:
            subprocess.run(['docker', 'tag', ref, tag], check=True)
            print(f'the image {tag}: pulled by its digest {digests[name]}', flush=True)
        else:
            print(f'the image {tag}: pulled by its tag (no digest for it in digests.txt)', flush=True)
        return True
    if have(full):
        return full
    if pull(full):
        return full
    print(f'the build image {full}: not pulled from {registry} (above): made here', flush=True)
    ctx = os.path.join(os.path.expanduser('~/.cache/docker-windows-build'), 'image-context')
    if not have(tool) and not pull(tool):
        print(f'making the toolchain image {tool} here (GCC for Windows built: once, about half an hour)', flush=True)
        shutil.rmtree(ctx, ignore_errors=True)
        os.makedirs(ctx)
        shutil.copy2(os.path.join(HERE, 'Dockerfile.toolchain'), os.path.join(ctx, 'Dockerfile'))
        subprocess.run(['docker', 'build'] + [x for k in pins.TOOLCHAIN_ARGS for x in ('--build-arg', f'{k}={v[k]}')]
                       + ['-t', tool, ctx], check=True)
    print(f'making the build image {full} here (FFmpeg, SDL3, ImGui, wyrmyon, PyPy)', flush=True)
    shutil.rmtree(ctx, ignore_errors=True)
    os.makedirs(ctx)
    shutil.copy2(os.path.join(HERE, 'Dockerfile.deps'), os.path.join(ctx, 'Dockerfile'))
    subprocess.run(['docker', 'build', '--build-arg', f'TOOLCHAIN={tool}']
                   + [x for k in pins.TOOLCHAIN_ARGS + pins.DEPS_ARGS for x in ('--build-arg', f'{k}={v[k]}')]
                   + ['-t', full, ctx], check=True)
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
    ap.add_argument('--cmake-arg', action='append', default=[], metavar='ARG', help="a CMake argument of one's own for "
                    "the port's configure, repeatable")
    ap.add_argument('--network', action='store_true', help='the build with network access (by default it has none)')
    ap.add_argument('--registry', default=REGISTRY, help=f'where the image is published (default: {REGISTRY})')
    args = ap.parse_args(argv)
    gone = missing()
    if gone:
        raise SystemExit('docker-windows-build needs: ' + '; '.join(gone))
    source = os.path.abspath(os.path.expanduser(args.source))
    engine = os.path.abspath(os.path.expanduser(args.engine))
    disc = os.path.abspath(os.path.expanduser(args.disc))
    if not os.path.isfile(os.path.join(source, 'CMakeLists.txt')):
        raise SystemExit(f'{source}: not a port\'s tree (no CMakeLists.txt): run it there or give --source')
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
    # (review of #479) no network in the build: every source is in the image already (CMake's fetches disconnected);
    # --network for a port whose own build must fetch something
    net = [] if args.network else ['--network', 'none']
    command = ['docker', 'run', '--rm'] + net + ['--user', f'{os.getuid()}:{os.getgid()}', '-e', 'HOME=/work/home',
               '-e', f'BOZO_IMAGE={tag}', '-e', f'BOZO_DISC=/disc/{os.path.basename(disc)}',
               '-e', f'BOZO_CMAKE_ARGS={" ".join(args.cmake_arg)}',
               '-e', f'BOZO_SOURCE_COMMIT={commit(source)}', '-e', f'BOZO_ENGINE_COMMIT={commit(engine)}',
               '-v', f'{work}:/work', '-v', f'{source}:/source:ro', '-v', f'{engine}:/engine:ro',
               '-v', f'{disc}:/disc/{os.path.basename(disc)}:ro', '-v', f'{HERE}:/bozo-windows-build:ro',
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
    skipped = []
    for base, dirs, files in os.walk(built):
        # (review of #479) a link made by the build is never followed: it could point at any file of this machine
        for d in [d for d in dirs if os.path.islink(os.path.join(base, d))]:
            skipped.append(os.path.join(base, d))
            dirs.remove(d)
        for f in files:
            src = os.path.join(base, f)
            if os.path.islink(src) or not os.path.isfile(src):
                skipped.append(src)
                continue
            dst = os.path.join(out, os.path.relpath(src, built))
            if os.path.isfile(dst) and os.path.getsize(dst) == os.path.getsize(src) and \
                    subprocess.run(['cmp', '-s', src, dst]).returncode == 0:
                continue
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copy2(src, dst + '.part')
            os.replace(dst + '.part', dst)
            changed += 1
            print(f'  {os.path.relpath(dst, out)}', flush=True)
    if skipped:
        print(f'not installed (links or special files made by the build, never followed): '
              + ', '.join(os.path.relpath(p, built) for p in skipped), flush=True)
    print(f'installed into {out}: {changed} file(s) changed', flush=True)
    return built


if __name__ == '__main__':
    main()

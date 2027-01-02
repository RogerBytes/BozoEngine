#!/usr/bin/env python3
"""The bench's build: the port built for Windows on the host by BozoEngine's docker-windows-build (the engine tree's
tools/docker-windows-build: the engine's image, GCC for Windows at the engine's toolchain pins, FFmpeg, SDL3, ImGui,
wyrmyon, PyPy, ready-made on GHCR; the engine's host tools; the port's own recipe), from the trees of [build] sources,
the bench's seam on, then installed into the game's folder in the bench's own prefix (runtime.py: drive_c/Games/<key>).
No VM, no Wine, no Lutris, nothing of the bench's own in the build.

  python3 build.py [--fresh]                build (--fresh: from nothing, the work folder deleted first), then install
  python3 build.py --no-install             build only
  python3 build.py --install                install the last build only
  python3 build.py --branch B [--engine-branch E] [--fresh]
                                            a branch of the fork (a pull request's) built alone, the game as players
                                            get it, nothing installed
  python3 build.py --docker-windows-build ...   the engine's docker-windows-build (its own arguments)
  python3 build.py --runtime-check          what the bench's Proton runtime sees of the graphics (runtime.py --check)

The install: the output's files that differ copied (times kept), nothing deleted; the game's ELF taken from the disc
and the disc itself linked ([pcsx2] iso, the disc PCSX2 runs), once. The build's folder: <bench>/cross/work.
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
    """(01/01/2027) the system's dependencies of the bench (deps.py)."""
    import deps
    deps.check()


def clean_cross(really):
    """What the earlier builds on the host left in <bench>/cross and in Docker: the Wine prefix and its kit, their
    outputs, the Clang build, FFmpeg built on the host, the bench's own Docker build before the engine's tool (01/01/2027:
    cross/build, cross/out, cross/home, its images sc3-bench-build). Kept: cross/src, cross/pr, cross/work (the engine
    tool's build). Without --yes, only listed with their sizes."""
    bench = os.path.dirname(os.path.abspath(__file__))
    cross = os.path.join(bench, 'cross')
    gone = ['wine', 'wine-out', 'kit2', 'kit2.part', 'docker-ctx', 'docker-out', 'Dockerfile', 'make_kit.py', 'ffmpeg',
            'ffmpeg-gcc', 'ffmpeg-host', 'build', 'out', 'home', 'docker-cross-ctx', 'docker-wine-ctx']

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
    listed = subprocess.run(['docker', 'images', '--format', '{{.Repository}}:{{.Tag}} {{.ID}} {{.Size}}'],
                            capture_output=True, text=True).stdout.splitlines()
    old = [l for l in listed if 'sc3-bench-build' in l.split()[0]]
    for l in old:
        print(f'  Docker image {l}', flush=True)
        if really:
            subprocess.run(['docker', 'rmi', l.split()[0]], check=False, capture_output=True)
    print(f'{"deleted" if really else "to delete (build.py --clean-cross --yes)"}: {total / 1e9:.1f} GB in cross/, '
          f'{len(old)} Docker image(s); kept: cross/src, cross/pr, cross/work and the engine\'s bozo-windows-build images', flush=True)
    if really:
        subprocess.run(['docker', 'image', 'prune', '-f'], check=False, capture_output=True)



REGISTRY = 'ghcr.io/thebozos'   # (02/01/2027) the engine's own published images (PR #479 merged); before: ghcr.io/rogerbytes


def engine_tool(cross, tool_dir=None):
    """(01/01/2027, Harry: the build is the engine's, not the bench's) BozoEngine's docker-windows-build, from the engine
    tree the bench builds with (<cross>/src/engine/tools/docker-windows-build), or from tool_dir (a version on trial)."""
    import importlib.util
    path = os.path.join(tool_dir or os.path.join(cross, 'src', 'engine', 'tools', 'docker-windows-build'),
                        'docker_windows_build.py')
    if not os.path.isfile(path):
        raise SystemExit(f'the engine tree has no docker-windows-build: {path}')
    spec = importlib.util.spec_from_file_location('docker_windows_build', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def docker_build(game, build, install_only=False, no_install=False, fresh=False):
    """The port built for Windows by BozoEngine's docker-windows-build (the engine's image and host tools, the port's
    own recipe), from the trees of [build] sources brought up to date, the bench's seam on (BOZO_BENCH=ON), in
    <bench>/cross/work; then installed into the game's folder of the bench's prefix (install_output)."""
    bench = os.path.dirname(os.path.abspath(__file__))
    cross = os.path.join(bench, 'cross')
    work = os.path.join(cross, 'work')
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    run = os.path.join(game['runs'], f'{stamp}-build')
    os.makedirs(run)
    if not install_only:
        update_trees(build, cross)
        if fresh:  # (02/01/2027) everything built before deleted: the build from nothing, as a new user's first one
            shutil.rmtree(work, ignore_errors=True)
            print(f'fresh: {work} deleted', flush=True)
        iso = os.path.expanduser(game.get('pcsx2', {}).get('iso', ''))
        started = time.monotonic()
        try:
            engine_tool(cross).main(['--source', os.path.join(cross, 'src', 'game'),
                                     '--engine', os.path.join(cross, 'src', 'engine'), '--disc', iso, '--work', work,
                                     '--cmake-arg=-DBOZO_BENCH=ON', '--registry', REGISTRY])
        except SystemExit as e:
            raise SystemExit(f'the build failed after {(time.monotonic() - started) / 60:.1f} min: {e}')
        print(f'built in {(time.monotonic() - started) / 60:.1f} min', flush=True)
        if no_install:
            return
    install_output(game, build, os.path.join(work, 'out'))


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
    # (01/01/2027, several tests at once) not while another test's port runs the installed game (bench_lock)
    import bench_lock
    bench_lock.hold('game', say=lambda t: print(t, flush=True))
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
    # (01/01/2027) build.py --docker-windows-build <its arguments>: the engine's docker-windows-build (the engine tree
    # the bench builds with), through the queue's tools
    # (02/01/2027) --tool DIR first: another copy of the tool (a pull request's, on trial), its own folder's files
    if len(sys.argv) > 1 and sys.argv[1] == '--docker-windows-build':
        cross = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cross')
        rest = sys.argv[2:]
        tool_dir = None
        if rest[:1] == ['--tool'] and len(rest) > 1:
            tool_dir = os.path.abspath(os.path.expanduser(rest[1]))
            rest = rest[2:]
        return engine_tool(cross, tool_dir).main(rest + ['--registry', REGISTRY])
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--no-install', action='store_true', help='build only')
    parser.add_argument('--install', action='store_true', help='install the last build only')
    parser.add_argument('--branch', help="a branch of the fork (a pull request's) built alone, the game as players get "
                                          "it (the engine's docker-windows-build), nothing installed")
    parser.add_argument('--engine-branch', help="with --branch: a branch of the engine's fork built with it (the "
                                                 "release the branch pins otherwise)")
    parser.add_argument('--fresh', action='store_true', help='the work folder emptied first (with --branch: its own): a first build from nothing')
    parser.add_argument('--quiet', action='store_true', help='a build line now and then, not all of them')
    parser.add_argument('--clean-cross', action='store_true', help='(31/12) what the Wine and Clang builds left: listed, deleted with --yes')
    parser.add_argument('--yes', action='store_true', help='with --clean-cross: delete')
    parser.add_argument('--host-check', action='store_true', help="the system's dependencies of the bench (deps.py): nothing built")
    bench_game.add_argument(parser)
    args = parser.parse_args()
    if args.clean_cross:
        clean_cross(args.yes)
        return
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
    docker_build(game, build, install_only=args.install, no_install=args.no_install, fresh=args.fresh)


def branch_build(game, build, args):
    """(01/01/2027, no VM) a pull request's branch of the fork (and of the engine's with --engine-branch) fetched into
    <bench>/cross/pr/, then built by the engine's docker-windows-build: the game as players get it, nothing installed."""
    import re as _re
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
    work = os.path.join(pr, 'work')
    if args.fresh:
        shutil.rmtree(work, ignore_errors=True)
    bench = os.path.dirname(os.path.abspath(__file__))
    engine = os.path.join(pr, 'engine') if args.engine_branch else os.path.join(bench, 'cross', 'src', 'engine')
    engine_tool(os.path.join(bench, 'cross')).main(
        ['--source', os.path.join(pr, 'game'), '--engine', engine, '--disc', os.path.expanduser(game['pcsx2']['iso']),
         '--work', work, '--registry', REGISTRY])


if __name__ == '__main__':
    main()

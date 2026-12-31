#!/usr/bin/env python3
"""The bench's build: the port built in the Windows VM (WinBoat, reached through SSH: the reference setup, README.md),
by the same command as by hand, then installed into the Lutris game's folder on the host. The port tested is the
Windows program players run, built by the same compiler as always.

  python3 build.py               build (the game's [build] command), then install
  python3 build.py --no-install  build only
  python3 build.py --install     install the last build only
  python3 build.py --check       the VM reached, MSYS2 found: nothing built

The game's settings ([build] in games/<game>.toml) give the SSH host, MSYS2's folder, the build command (run in
MSYS2's bash), the build's output folder in the VM and the files not to copy. The install is pulled by the host
(scp through the same SSH): the output folder's files listed in the VM (size, time), only the ones that differ from the
game folder's copied, times kept, nothing deleted. The build's log: runs/<game>/<date>-build/build.log.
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
VM_WAIT = 600  # seconds Windows is given to answer through SSH once WinBoat's container is started again


def ssh(host, command, timeout=60, log=None):
    """A command run in the VM's command prompt; its exit code and its output."""
    args = ['ssh', '-o', 'BatchMode=yes', '-o', 'ServerAliveInterval=30', host, command]
    if log is None:
        done = subprocess.run(args, capture_output=True, text=True, timeout=timeout, errors='replace')
        return done.returncode, done.stdout + done.stderr
    with open(log, 'a', encoding='utf-8', errors='replace') as out:
        process = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        last = time.monotonic()
        for line in process.stdout:
            out.write(line)
            out.flush()
            if not QUIET:
                print(line, end='', flush=True)  # live, as in the VM's own terminal
            elif time.monotonic() - last > 30 or 'error' in line.lower():
                print(f'  {line.rstrip()[:160]}', flush=True)  # a line now and then: the build is alive
                last = time.monotonic()
        return process.wait(), ''


def compare_gen(host, msys2, system, vm_dir):
    """(31/12, A934: compared by hand one file at a time) the VM's generated sources and compile flags against the
    Docker build's (<bench>/cross/build/game): hashes with line ends removed, the files apart named."""
    import hashlib
    import re as _re
    if not _re.fullmatch(r'[A-Za-z0-9._/-]+', vm_dir):
        raise SystemExit('--compare-gen: letters, digits, . _ / - only')
    local = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cross', 'build', 'game')
    script = (f"cd {vm_dir}/sc3_gen && for f in $(find . -type f | sort); do printf '%s ' $f; tr -d '\\r' < $f | sha256sum; done; "
              f"echo CACHE; grep -E '^CMAKE_(C|CXX)_(COMPILER|FLAGS)[A-Z_]*:|^CMAKE_BUILD_TYPE:' {vm_dir}/CMakeCache.txt; "
              f"echo VERSION; g++ --version | head -1")
    code, out = ssh(host, f'set MSYSTEM={system}&& set CHERE_INVOKING=1&& "{msys2}\\usr\\bin\\bash.exe" -lc "{script}"', timeout=600)
    part, vm, vm_cache = 'files', {}, []
    for line in out.splitlines():
        line = line.strip()
        if line in ('CACHE', 'VERSION'):
            part = line
            continue
        if part == 'files':
            m = _re.match(r'(\S+) ([0-9a-f]{64})', line)
            if m:
                vm[os.path.normpath(m.group(1))] = m.group(2)
        elif line:
            vm_cache.append(line)
    gen = os.path.join(local, 'sc3_gen')
    mine = {}
    for root, _dirs, files in os.walk(gen):
        for f in files:
            path = os.path.join(root, f)
            with open(path, 'rb') as fh:
                mine[os.path.normpath(os.path.relpath(path, gen))] = hashlib.sha256(fh.read().replace(b'\r', b'')).hexdigest()
    same = sorted(k for k in vm if mine.get(k) == vm[k])
    apart = sorted(k for k in vm if k in mine and mine[k] != vm[k])
    print(f'generated sources: {len(vm)} in the VM, {len(mine)} in Docker; {len(same)} the same, {len(apart)} apart'
          + (f': {", ".join(apart[:40])}' if apart else ''), flush=True)
    for k in sorted(set(vm) - set(mine))[:20]:
        print(f'  only in the VM: {k}', flush=True)
    for k in sorted(set(mine) - set(vm))[:20]:
        print(f'  only in Docker: {k}', flush=True)
    print('the VM\'s cache:', flush=True)
    for line in vm_cache:
        print(f'  {line}', flush=True)
    cache = os.path.join(local, 'CMakeCache.txt')
    if os.path.isfile(cache):
        print("Docker's cache:", flush=True)
        for line in open(cache, errors='replace'):
            if _re.match(r'CMAKE_(C|CXX)_(COMPILER|FLAGS)[A-Z_]*:|CMAKE_BUILD_TYPE:', line):
                print(f'  {line.strip()}', flush=True)
    if code != 0:
        print(f'(the VM\'s command ended with {code}: {out.strip().splitlines()[-1] if out.strip() else ""})', flush=True)


def msys_system(host, msys2):
    """The MSYS2 environment the toolchain is in (UCRT64, else MINGW64)."""
    for system, folder in (('UCRT64', 'ucrt64'), ('MINGW64', 'mingw64')):
        code, _ = ssh(host, f'if exist "{msys2}\\{folder}\\bin\\g++.exe" (exit 0) else (exit 1)')
        if code == 0:
            return system
    raise SystemExit(f'no g++ in {msys2}\\ucrt64 or {msys2}\\mingw64 (MSYS2\'s toolchain)')



CROSS_IMAGE = 'mstorsjo/llvm-mingw:latest'  # (31/12) the cross compiler to Windows (LLVM's MinGW), with CMake and Ninja


def host_check():
    """(31/12, the build without the VM, decided 29/12) the host's own tools, Docker, and the cross compiler's image:
    what each one is, nothing installed on the system (the image is Docker's)."""
    for tool in ('gcc', 'g++', 'clang', 'cmake', 'ninja', 'python3', 'git', 'docker', 'wine', 'x86_64-w64-mingw32-g++'):
        path = shutil.which(tool)
        version = ''
        if path:
            try:
                done = subprocess.run([path, '--version'], capture_output=True, text=True, timeout=30)
                version = ((done.stdout or done.stderr).strip().splitlines() or [''])[0][:100]
            except Exception as e:  # noqa: BLE001
                version = f'({e})'
        print(f'host {tool}: {path or "none"} {version}', flush=True)
    st = os.statvfs(os.path.dirname(os.path.abspath(__file__)))
    print(f'host: {os.cpu_count()} processors, {st.f_bavail * st.f_frsize / 1e9:.1f} GB free in the bench\'s folder', flush=True)
    if not shutil.which('docker'):
        return
    print(f'pulling {CROSS_IMAGE} ...', flush=True)
    done = subprocess.run(['docker', 'pull', '-q', CROSS_IMAGE], capture_output=True, text=True, timeout=1800)
    print((done.stdout + done.stderr).strip()[-300:], flush=True)
    probe_ = ('for t in x86_64-w64-mingw32-clang++ cmake ninja python3 gcc g++ clang git pkg-config; do '
              'printf "image %s: " $t; ($t --version 2>/dev/null | head -1) || echo none; done')
    done = subprocess.run(['docker', 'run', '--rm', CROSS_IMAGE, 'bash', '-c', probe_], capture_output=True, text=True,
                          timeout=300)
    print((done.stdout + done.stderr).strip(), flush=True)


def bench_image_tags(cross_dir):
    """(31/12) the toolchain image's tag (the first 12 hex digits of Dockerfile.cross's SHA-256) and the build image's
    (of Dockerfile.cross then Dockerfile.deps), as .github/workflows/bench-image.yml publishes them."""
    import hashlib
    a = open(os.path.join(cross_dir, 'Dockerfile.cross'), 'rb').read()
    b = open(os.path.join(cross_dir, 'Dockerfile.deps'), 'rb').read()
    base = 'ghcr.io/rogerbytes/sc3-bench-build:'
    return base + hashlib.sha256(a).hexdigest()[:12], base + hashlib.sha256(a + b).hexdigest()[:12]


def bench_image_pins(cross):
    """(31/12, Harry: the image must follow the port's versions, checked by the bench) each version Dockerfile.deps puts
    in the image against the one the trees pin (the port's scripts/make_build_kit.py for FFmpeg, the engine's
    runtime/CMakeLists.txt for SDL3, ImGui and wyrmyon): any one apart stops the build and says which."""
    bench = os.path.dirname(os.path.abspath(__file__))
    deps = open(os.path.join(bench, 'cross', 'Dockerfile.deps'), encoding='utf-8').read()
    arg = dict(re.findall(r'^ARG (\w+)=(\S+)', deps, re.M))
    kit = os.path.join(cross, 'src', 'game', 'scripts', 'make_build_kit.py')
    cm = os.path.join(cross, 'src', 'engine', 'runtime', 'CMakeLists.txt')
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
    if apart:
        raise SystemExit('the build image is behind the trees (cross/Dockerfile.deps to bring up to date, published '
                         'again by bench-image.yml): ' + '; '.join(apart))
    print('the build image\'s versions: the same as the trees\' (FFmpeg, SDL3, ImGui, wyrmyon)', flush=True)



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



def docker_build(game, build, install_only=False, no_install=False):
    """(31/12, the build without the VM, decided 29/12) the port built on the host in the cross compiler's container
    (cross/Dockerfile.cross: mingw-w64 GCC for the UCRT, no Wine), every processor used, from the trees of
    [build] sources (their branches, brought up to date here with git), then installed as the VM's build was: the files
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
        # (31/12, Harry) two files: the toolchain (Dockerfile.cross, GCC 16.2: about an hour) and on top of it what the
        # build used to make or download here (Dockerfile.deps: FFmpeg, SDL3, ImGui, wyrmyon); published ready-made by
        # the engine fork's workflow (bench-image.yml) and pulled; made here only when it is not there
        bench_image_pins(cross)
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
        iso = os.path.expanduser(game.get('pcsx2', {}).get('iso', ''))
        if not os.path.isfile(iso):
            raise SystemExit(f'the disc image is not there: {iso}')
        command = ['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}', '-e', 'HOME=/cross/home',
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
    """A built game folder installed as the VM's build was: the files that differ copied, nothing deleted."""
    port = game['port']
    _, _, _, config = port_run.find_game(port.get('lutris_game') or None, port['program'])
    target = port_run.game_folder(port, config)
    skip = set(build.get('skip', []))
    changed = 0
    for base, _, files in os.walk(output):
        for name in files:
            src = os.path.join(base, name)
            rel = os.path.relpath(src, output)
            if rel in skip or name in skip:
                continue
            dest = os.path.join(target, rel)
            if os.path.isfile(dest) and os.path.getsize(dest) == os.path.getsize(src) and \
                    abs(os.path.getmtime(dest) - os.path.getmtime(src)) < 2.5:
                continue
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            shutil.copy2(src, dest + '.part')
            os.replace(dest + '.part', dest)
            changed += 1
            print(f'  installed {rel}', flush=True)
    print(f'installed into {target}: {changed} file(s) changed', flush=True)

def fetch_kit(host, msys2, system, kit_dir):
    """(31/12, A942: the Docker build's Clang gives other cycles than the VM's GCC 16.2) the VM's build kit
    (C:/sc3/kit2: its compiler, Python, CMake, Ninja, FFmpeg and deps/) copied to <bench>/cross/kit2, for the build
    on the host under Wine with the very same programs."""
    import re as _re
    if not _re.fullmatch(r'[A-Za-z0-9._/-]+', kit_dir):
        raise SystemExit('--fetch-kit: letters, digits, . _ / - only')
    cross = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cross')
    dest = os.path.join(cross, 'kit2')
    part = dest + '.part'
    shutil.rmtree(part, ignore_errors=True)
    os.makedirs(part)
    parent, name = os.path.dirname(kit_dir.rstrip('/')), os.path.basename(kit_dir.rstrip('/'))
    started = time.monotonic()
    print(f'copying the VM\'s kit {kit_dir} to {dest} ...', flush=True)
    remote = subprocess.Popen(['ssh', '-o', 'BatchMode=yes', '-o', 'ServerAliveInterval=30', host,
                               f'set MSYSTEM={system}&& "{msys2}\\usr\\bin\\bash.exe" -lc "tar -C {parent} -cf - {name}"'],
                              stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    local = subprocess.run(['tar', '-x', '-C', part, '--strip-components=1'], stdin=remote.stdout)
    remote.stdout.close()
    code = remote.wait()
    if code != 0 or local.returncode != 0 or not os.path.isfile(os.path.join(part, 'kit_manifest.json')):
        raise SystemExit(f'the kit not copied (ssh {code}, tar {local.returncode})')
    shutil.rmtree(dest, ignore_errors=True)
    os.replace(part, dest)
    size = sum(os.path.getsize(os.path.join(b_, f)) for b_, _, fs in os.walk(dest) for f in fs)
    print(f'kit copied: {size / 1e9:.2f} GB in {(time.monotonic() - started) / 60:.1f} min', flush=True)


def docker_wine_image(cross):
    """(31/12) the bench's build image (cross/Dockerfile: Wine and the kit made from the port's pins by
    cross/make_kit.py), made once per set of pins: its tag a hash of the Dockerfile, make_kit.py and the pins."""
    import hashlib
    here = os.path.dirname(os.path.abspath(__file__))
    files = {'Dockerfile': os.path.join(here, 'cross', 'Dockerfile'),
             'make_kit.py': os.path.join(here, 'cross', 'make_kit.py'),
             'pins/build_kit_packages.json': os.path.join(cross, 'src', 'game', 'scripts', 'build_kit_packages.json'),
             'pins/make_build_kit.py': os.path.join(cross, 'src', 'game', 'scripts', 'make_build_kit.py')}
    h = hashlib.sha256()
    for k in sorted(files):
        h.update(k.encode())
        h.update(open(files[k], 'rb').read())
    tag = 'sc3-bench-build:' + h.hexdigest()[:12]
    if subprocess.run(['docker', 'image', 'inspect', tag], capture_output=True).returncode == 0:
        return tag
    ctx = os.path.join(cross, 'docker-ctx')
    shutil.rmtree(ctx, ignore_errors=True)
    os.makedirs(os.path.join(ctx, 'pins'))
    for k, v in files.items():
        shutil.copy2(v, os.path.join(ctx, k))
    print(f'making the build image {tag} (Wine and the kit from its pins: once, about 20 min)', flush=True)
    subprocess.run(['docker', 'build', '-t', tag, ctx], check=True)
    return tag


def wine_build(game, build, install_only=False, no_install=False, docker=False):
    """(31/12, the build without the VM; A942: Docker's Clang gives other cycles than the VM's GCC) the VM's own
    build (scripts/sc3_build.py --bench with the VM's kit: GCC 16.2, CMake, Ninja, Python, all Windows programs) run on
    the host under Wine, every processor used (Ninja's own count), from the trees of [build] sources. Its own Wine
    prefix in <bench>/cross/wine; nothing installed on the system. The kit: build.py --fetch-kit, once."""
    bench = os.path.dirname(os.path.abspath(__file__))
    cross = os.path.join(bench, 'cross')
    kit = os.path.join(cross, 'kit2')
    out = os.path.join(cross, 'wine-out')
    if not install_only:
        if not docker and not os.path.isfile(os.path.join(kit, 'kit_manifest.json')):
            raise SystemExit(f'no kit in {kit}: build.py --fetch-kit first (the VM\'s C:/sc3/kit2)')
        os.makedirs(os.path.join(cross, 'src'), exist_ok=True)
        update_trees(build, cross)
        iso = os.path.expanduser(game.get('pcsx2', {}).get('iso', ''))
        if not os.path.isfile(iso):
            raise SystemExit(f'the disc image is not there: {iso}')
        env = dict(os.environ, WINEPREFIX=os.path.join(cross, 'wine'), WINEDEBUG='-all', WINEDLLOVERRIDES='mscoree,mshtml=')
        env.pop('DISPLAY', None)
        env.pop('WAYLAND_DISPLAY', None)
        if not docker and not os.path.isdir(os.path.join(cross, 'wine', 'drive_c')):
            subprocess.run(['wineboot', '-i'], env=env, capture_output=True, timeout=600)
        stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
        run = os.path.join(game['runs'], f'{stamp}-build')
        os.makedirs(run)
        log = os.path.join(run, 'build.log')
        z = lambda p: 'Z:' + os.path.abspath(p)  # noqa: E731  (a host path as Wine's Windows programs see it)
        command = ['wine', z(os.path.join(kit, 'python', 'python.exe')), '-I',
                   z(os.path.join(cross, 'src', 'game', 'scripts', 'sc3_build.py')), '--kit', z(kit), '--disc', z(iso),
                   '--out', z(out), '--engine', z(os.path.join(cross, 'src', 'engine')), '--bench']
        if docker:
            # (31/12, with Harry: the build reproducible anywhere Docker is) the same build in the bench's image: its
            # own Wine and kit, the sources, the disc and the output mounted; the output given back to the user
            tag = docker_wine_image(cross)
            out = os.path.join(cross, 'docker-out')
            os.makedirs(out, exist_ok=True)
            command = ['docker', 'run', '--rm', '-v', f'{os.path.join(cross, "src")}:/src',
                       '-v', f'{os.path.dirname(os.path.abspath(iso))}:/disc:ro', '-v', f'{out}:/out', tag, 'sh', '-c',
                       'wine /kit/python/python.exe -I Z:/src/game/scripts/sc3_build.py --kit Z:/kit '
                       f'--disc "Z:/disc/{os.path.basename(iso)}" --out Z:/out --engine Z:/src/engine --bench; '
                       f'code=$?; chown -R {os.getuid()}:{os.getgid()} /out; exit $code']
        print(f'building on the host under Wine ({os.cpu_count()} processors, '
              f'{"the Docker image" if docker else "the VM\'s kit"}); the log: {log}', flush=True)
        started = time.monotonic()
        with open(log, 'w', encoding='utf-8', errors='replace') as fh:
            fh.write(' '.join(command) + '\n')
            fh.flush()
            process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                       errors='replace', env=env, cwd=cross)
            last = time.monotonic()
            for line in process.stdout:
                fh.write(line)
                fh.flush()
                if not QUIET or time.monotonic() - last > 30 or 'error' in line.lower():
                    print(line, end='', flush=True)
                    last = time.monotonic()
            code = process.wait()
        minutes = (time.monotonic() - started) / 60
        if code != 0:
            raise SystemExit(f'the build failed after {minutes:.1f} min (code {code}): see {log}')
        print(f'built in {minutes:.1f} min', flush=True)
        # the stamps: git is not under Wine, the commits written here (the bench checks them)
        game_dir = os.path.join(out, 'SC3')
        commits = {k: subprocess.run(['git', '-C', os.path.join(cross, 'src', d), 'rev-parse', 'HEAD'], capture_output=True,
                                     text=True, check=True).stdout.strip() for k, d in (('commit', 'game'), ('engine_commit', 'engine'))}
        for f in ('built_from.ini', 'built_dev.ini'):
            with open(os.path.join(game_dir, f), 'w', encoding='utf-8', newline='\n') as fh:
                fh.write("# The SoulCaliburIII_Recomp code this game folder was built from (the bench's Wine build).\n"
                         f"version = dev\ncommit = {commits['commit']}\nengine_commit = {commits['engine_commit']}\n")
        if no_install:
            return
    install_output(game, build, os.path.join(out, 'SC3'))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--no-install', action='store_true', help='build only')
    parser.add_argument('--install', action='store_true', help='install the last build only')
    parser.add_argument('--branch', help="a branch of the fork (a pull request's) built alone in the VM's pr-check "
                                          "folder, from its own tree, into build-pr-check (no install)")
    parser.add_argument('--engine-branch', help="with --branch: a branch of the engine's fork (a pull request's) "
                                                 "built with it, in the VM's pr-engine folder (the pinned release otherwise)")
    parser.add_argument('--try', dest='try_it', action='store_true',
                        help="with --branch: its build installed into the Lutris game's folder to be played (the files "
                             "that differ; build.py --install puts the usual build back)")
    parser.add_argument('--check', action='store_true', help='check the VM and MSYS2, build nothing')
    parser.add_argument('--quiet', action='store_true', help='a build line now and then, not all of them')
    parser.add_argument('--get', metavar='PATH', help="a file of the VM (path in MSYS2's form, /c/...) copied to "
                                                    'runs/<game>/<date>-get/, nothing built (to read the VM\'s sources)')
    parser.add_argument('--compare-gen', metavar='DIR', help="(31/12, rule 5) the VM's build folder (MSYS2's form, /c/...) "
                        "compared with the Docker build's: every generated source (sc3_gen, line ends aside) and the "
                        'compile flags of both caches, nothing built')
    parser.add_argument('--fetch-kit', metavar='DIR', help="(31/12) the VM's build kit (MSYS2's form, /c/sc3/kit2) copied "
                        'to <bench>/cross/kit2 for the Wine build, nothing built')
    parser.add_argument('--wine', action='store_true', help="(31/12) the build on the host under Wine with the VM's kit "
                        'even when [build] wine is not set')
    parser.add_argument('--pack-sums', action='store_true', help='(31/12) the pack files of the Docker, Wine and Clang builds compared')
    parser.add_argument('--pack-check', type=int, default=0, metavar='EVERY',
                        help='(31/12) the texture pack with Python and with PyPy in the build image, on one leaf in EVERY: times, the same bytes')
    parser.add_argument('--docker', action='store_true', help='(31/12) the Docker build even when [build] docker is not set')
    parser.add_argument('--docker-wine', action='store_true',
                        help='(31/12) the build in the bench\'s Docker image (cross/Dockerfile: Wine and the kit made from '
                             'the port\'s pins), even when [build] docker_wine is not set')
    parser.add_argument('--vm', action='store_true', help='(31/12) the VM\'s build even when [build] docker is set')
    parser.add_argument('--host-check', action='store_true',
                        help='(31/12) what the host offers a build without the VM (its tools, Docker and a cross '
                             'compiler image): nothing built')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    if args.pack_sums:
        pack_sums()
        return
    if args.pack_check:
        pack_check(args.pack_check)
    if args.host_check:
        host_check()
        return
    global QUIET
    QUIET = args.quiet
    game = bench_game.load(args.game)
    build = game.get('build')
    if not build:
        raise SystemExit(f'{game["path"]}: no [build] section')
    # (31/12, with Harry) the build in the bench's Docker image ([build] docker_wine = true, --docker-wine)
    # (31/12, B007: --docker built under Wine, the game's [build] wine = true went first) --docker before the game's settings
    if (build.get('docker_wine') or args.docker_wine) and not args.docker and not args.vm and not args.branch and not args.get \
            and not args.check and not args.fetch_kit and not args.compare_gen:
        wine_build(game, build, install_only=args.install, no_install=args.no_install, docker=True)
        return
    # (31/12) the build on the host under Wine with the VM's kit ([build] wine = true): no VM, the VM's programs
    if (build.get('wine') or args.wine) and not args.docker and not args.vm and not args.branch and not args.get and not args.check \
            and not args.fetch_kit and not args.compare_gen:
        wine_build(game, build, install_only=args.install, no_install=args.no_install)
        return
    # (31/12) the build on the host, in the cross compiler's container ([build] docker = true): no VM
    if (build.get('docker') or args.docker) and not args.vm and not args.branch and not args.get and not args.check:
        docker_build(game, build, install_only=args.install, no_install=args.no_install)
        return
    host, msys2 = build.get('ssh_host', 'winboat'), build.get('msys2', 'C:\\msys64')

    code, out = ssh(host, 'ver', timeout=20)
    if code != 0:
        # The VM stopped now and then (14/12): WinBoat's container started again (docker compose up -d in
        # ~/.winboat, as in the reference setup), Windows then waited for, at most VM_WAIT seconds
        compose = os.path.expanduser('~/.winboat')
        if os.path.isfile(os.path.join(compose, 'docker-compose.yml')):
            print('the VM does not answer: starting WinBoat\'s container ...', flush=True)
            subprocess.run(['docker', 'compose', 'up', '-d'], cwd=compose, timeout=300)
            deadline = time.monotonic() + VM_WAIT
            while code != 0 and time.monotonic() < deadline:
                time.sleep(15)
                code, out = ssh(host, 'ver', timeout=20)
            print('the VM answers' if code == 0 else 'the VM still does not answer', flush=True)
    if code != 0:
        raise SystemExit(f'the VM does not answer through SSH ({host}): {out.strip()}\n'
                         'Is WinBoat running? A WinBoat update may have removed the SSH port from '
                         '~/.winboat/docker-compose.yml (README.md, "The reference setup").')
    code, _ = ssh(host, f'if exist "{msys2}\\usr\\bin\\bash.exe" (exit 0) else (exit 1)')
    if code != 0:
        raise SystemExit(f'MSYS2 not found in the VM: {msys2}\\usr\\bin\\bash.exe')
    system = msys_system(host, msys2)
    print(f'VM: {out.strip().splitlines()[-1] if out.strip() else host}, MSYS2 {system}', flush=True)
    if args.check:
        return
    if args.fetch_kit:
        fetch_kit(host, msys2, system, args.fetch_kit)
        return
    if args.compare_gen:
        compare_gen(host, msys2, system, args.compare_gen)
        return
    if args.get:
        stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
        run = os.path.join(game['runs'], f'{stamp}-get')
        os.makedirs(run)
        local = os.path.join(run, os.path.basename(args.get))
        done = subprocess.run(['scp', '-q', '-o', 'BatchMode=yes', f'{host}:{args.get}', local],
                              capture_output=True, text=True)
        print(f'copied to {local}' if done.returncode == 0 else f'not copied: {done.stderr.strip()}', flush=True)
        return

    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    run = os.path.join(game['runs'], f'{stamp}-build')
    os.makedirs(run)
    log = os.path.join(run, 'build.log')

    if not args.install:
        command = build['command']
        if args.branch:  # a pull request's branch of the fork, built alone from its own tree (no install)
            import re as _re
            if not _re.fullmatch(r'[A-Za-z0-9._/-]+', args.branch):
                raise SystemExit('--branch: letters, digits, . _ / - only')
            engine = ''
            if args.engine_branch:
                if not _re.fullmatch(r'[A-Za-z0-9._/-]+', args.engine_branch):
                    raise SystemExit('--engine-branch: letters, digits, . _ / - only')
                engine = (f"(test -d /c/sc3/pr-engine/.git || git init -q /c/sc3/pr-engine) && cd /c/sc3/pr-engine "
                          f"&& git fetch -q https://github.com/RogerBytes/BozoEngine {args.engine_branch} "
                          f"&& git checkout -qf FETCH_HEAD && git clean -fdq && ")
            command = (f"{engine}cd /c/sc3/pr-check && git fetch https://github.com/RogerBytes/soulcaliburiii_recomp {args.branch} "
                       f"&& git checkout -f FETCH_HEAD && git clean -fdq "
                       # the pinned engine's archive fetched by MSYS2's curl (the kit's CMake has no CA certificates
                       # there: its own download failed, 15/12); CMake then finds it in build/ with its hash
                       f"&& v=$(grep -o '[0-9][0-9]*[.][0-9][0-9]*[.][0-9][0-9]*' cmake/bozo_engine.json | head -1) && mkdir -p build "
                       f"&& curl -sSfL -o build/BozoEngine-$v.tar.gz "
                       f"https://github.com/TheBozos/BozoEngine/releases/download/v$v/BozoEngine-$v.tar.gz "
                       f"&& python scripts/sc3_build.py --kit C:/sc3/kit2 "
                       f"--disc '{build.get('pr_disc', '')}' --out C:/sc3/build-pr-check"
                       + (" --engine C:/sc3/pr-engine" if args.engine_branch else ''))
            args.no_install = not args.try_it
        if '"' in command:
            raise SystemExit('[build] command: no double quotes (it goes through the VM\'s command prompt)')
        print(f'building in the VM (about 20 minutes for a full build); the log: {log}', flush=True)
        started = time.monotonic()
        code, _ = ssh(host, f'set MSYSTEM={system}&& set CHERE_INVOKING=1&& "{msys2}\\usr\\bin\\bash.exe" -lc "{command}"',
                      log=log)
        minutes = (time.monotonic() - started) / 60
        if code != 0:
            raise SystemExit(f'the build failed after {minutes:.0f} min (code {code}): see {log}')
        print(f'built in {minutes:.0f} min', flush=True)
        if args.no_install:
            return

    # The install, pulled by the host: the output's files listed by MSYS2 in the VM (size, time), the ones that differ
    # from the game folder's copied with scp (times kept), nothing deleted.
    port = game['port']
    _, _, _, config = port_run.find_game(port.get('lutris_game') or None, port['program'])
    target = port_run.game_folder(port, config)
    if args.branch:  # --try: a pull request's build into the player's game (Lutris's folder), never the bench's own
        target = os.path.dirname(config.get('game.exe', ''))  # (16/12, 567: it went into the bench's, 568 ran on it)
    output = build['output'].replace('\\', '/')
    if args.branch:  # --try: the pull request's build (sc3_build.py --out C:/sc3/build-pr-check)
        output = 'C:/sc3/build-pr-check/' + output.rstrip('/').rsplit('/', 1)[-1]
    skip = set(build.get('skip', []))
    # A folder of its own ([port] folder): the disc and the ELF the install never copies, linked from the Lutris game's
    # folder once (the same file, no copy of the disc).
    lutris_folder = os.path.dirname(config.get('game.exe', ''))
    if os.path.abspath(target) != os.path.abspath(lutris_folder):
        os.makedirs(target, exist_ok=True)
        for name in skip:
            source, there = os.path.join(lutris_folder, name), os.path.join(target, name)
            if os.path.isfile(source) and not os.path.exists(there):
                try:
                    os.link(source, there)
                except OSError:
                    shutil.copy2(source, there)
                print(f'  {name} linked from {lutris_folder}', flush=True)
    code, listing = ssh(host, f'"{msys2}\\usr\\bin\\find.exe" "{output}" -type f -printf "%s %T@ %P\\n"', timeout=120)
    if code != 0:
        raise SystemExit(f'the build\'s output cannot be listed ({output}): {listing.strip()}')
    changed = []
    for line in listing.splitlines():
        parts = line.strip().split(' ', 2)
        if len(parts) != 3 or not parts[0].isdigit():
            continue
        size, mtime, name = int(parts[0]), float(parts[1]), parts[2]
        if name in skip or os.path.basename(name) in skip:
            continue
        local = os.path.join(target, *name.split('/'))
        if os.path.isfile(local) and os.path.getsize(local) == size and abs(os.path.getmtime(local) - mtime) < 2.5:
            continue
        changed.append((name, local))
    with open(log, 'a', encoding='utf-8') as f:
        f.write(f'\ninstall into {target}: {len(changed)} file(s)\n')
        f.writelines(f'  {name}\n' for name, _ in changed)
    for name, local in changed:
        os.makedirs(os.path.dirname(local), exist_ok=True)
        done = subprocess.run(['scp', '-q', '-p', '-o', 'BatchMode=yes', f'{host}:/{output}/{name}', local + '.part'],
                              capture_output=True, text=True, errors='replace')
        if done.returncode != 0:
            raise SystemExit(f'the install failed on {name}: {(done.stdout + done.stderr).strip()}')
        os.replace(local + '.part', local)
        print(f'  installed {name}', flush=True)
    print(f'installed into {target}: {len(changed)} file(s) changed')


def stop_vm_after(game):
    """(29/12) WinBoat's VM held ~8 GB of the host's memory between builds (Harry's desktop froze, swapping): stopped
    after a build when [build] stop_vm_after is true; a build starts it again (above, as when it had stopped)."""
    if not (game.get('build') or {}).get('stop_vm_after'):
        return
    compose = os.path.expanduser('~/.winboat')
    if os.path.isfile(os.path.join(compose, 'docker-compose.yml')):
        done = subprocess.run(['docker', 'compose', 'stop'], cwd=compose, timeout=300, capture_output=True, text=True)
        print('the VM stopped (its memory given back)' if done.returncode == 0 else
              f'the VM not stopped: {(done.stdout + done.stderr).strip()[:200]}', flush=True)


if __name__ == '__main__':
    try:
        main()
    finally:
        try:
            import bench_game as _bg
            import sys as _sys
            _name = next((a.split('=', 1)[1] for a in _sys.argv if a.startswith('--game=')), None)
            if '--game' in _sys.argv:
                _name = _sys.argv[_sys.argv.index('--game') + 1]
            stop_vm_after(_bg.load(_name))
        except (SystemExit, Exception) as _e:  # noqa: BLE001 (never hides the build's own outcome)
            print(f'the VM left as it is ({_e})', flush=True)

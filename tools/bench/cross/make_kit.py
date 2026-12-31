#!/usr/bin/env python3
"""(31/12) The build kit of SoulCaliburIII_Recomp's scripts/sc3_build.py (the same one its release workflow and
scripts/make_build_kit.py make on Windows), made on Linux for the bench's Docker image: nothing taken from a VM, every
file downloaded at its pinned version and checked by its SHA-256.

  python3 make_kit.py --out /kit --pins <folder holding build_kit_packages.json and make_build_kit.py>

  ucrt64/   the toolchain: every MSYS2 UCRT64 package build_kit_packages.json pins (GCC 16.2, binutils, mingw-w64,
            CMake, Ninja and what they depend on), unpacked as pacman would (repo.msys2.org, SHA-256 checked)
  python/   the Windows embeddable Python make_build_kit.py pins
  deps/     <name>-src: the FetchContent sources (SDL3, Dear ImGui) make_build_kit.py pins
  ffmpeg/   FFmpeg built with the kit's own GCC (run under Wine) and make_build_kit.py's configure flags
  sources/  the FFmpeg tarball (its corresponding source, LGPL)

The pins are read from the port's own files (build_kit_packages.json, and make_build_kit.py's PYTHON, DEPS, DEP_PRUNE,
FFMPEG, FFMPEG_CONFIGURE and FFMPEG_LIBS, read as data, not imported): a pin moved there moves here.
Standard library only (plus tar with zstd for the packages).
"""
import argparse
import ast
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tarfile
import urllib.request
import zipfile

MSYS2_REPOS = ['https://repo.msys2.org/mingw/ucrt64/', 'https://mirror.msys2.org/mingw/ucrt64/']


def log(*a):
    print(*a, flush=True)


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def fetch(urls, name, want, downloads):
    """The file `name` from the first of `urls` that gives it, kept in `downloads`, its SHA-256 `want` checked."""
    path = os.path.join(downloads, name)
    if os.path.isfile(path) and sha256(path) == want:
        return path
    for url in urls:
        try:
            log(f'  downloading {url}')
            with urllib.request.urlopen(url, timeout=300) as r, open(path + '.part', 'wb') as f:
                shutil.copyfileobj(r, f)
        except Exception as e:  # noqa: BLE001
            log(f'  {url}: {e}')
            continue
        got = sha256(path + '.part')
        if got != want:
            os.remove(path + '.part')
            raise SystemExit(f'{name}: SHA-256 {got}, pinned {want}')
        os.replace(path + '.part', path)
        return path
    raise SystemExit(f'{name}: not downloaded')


def pins_of(make_build_kit):
    """make_build_kit.py's pinned constants, read as data from its source."""
    tree = ast.parse(open(make_build_kit, encoding='utf-8').read())
    want = {'PYTHON', 'DEPS', 'DEP_PRUNE', 'FFMPEG', 'FFMPEG_CONFIGURE', 'FFMPEG_LIBS'}
    out = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            if node.targets[0].id in want:
                out[node.targets[0].id] = ast.literal_eval(node.value)
    missing = want - set(out)
    if missing:
        raise SystemExit(f'{make_build_kit}: no {", ".join(sorted(missing))}')
    return out


def step_toolchain(out, pins_dir, downloads):
    pins = json.load(open(os.path.join(pins_dir, 'build_kit_packages.json'), encoding='utf-8'))
    for p in pins['packages']:
        path = fetch([r + p['file'] for r in MSYS2_REPOS], p['file'], p['sha256'], downloads)
        subprocess.run(['tar', '--zstd', '-xf', path, '-C', out, '--exclude=.BUILDINFO', '--exclude=.PKGINFO',
                        '--exclude=.MTREE', '--exclude=.INSTALL'], check=True)
    log(f'  toolchain: {len(pins["packages"])} packages')


def step_python(out, pins, downloads):
    p = pins['PYTHON']
    z = fetch([p['url']], os.path.basename(p['url']), p['sha256'], downloads)
    dst = os.path.join(out, 'python')
    shutil.rmtree(dst, ignore_errors=True)
    with zipfile.ZipFile(z) as zf:
        zf.extractall(dst)
    log(f'  python {p["version"]}')


def step_deps(out, pins, downloads, work):
    for dep in pins['DEPS']:
        archive = fetch([dep['url']], dep['name'] + '-' + os.path.basename(dep['url']), dep['sha256'], downloads)
        tmp = os.path.join(work, 'deps-' + dep['name'])
        shutil.rmtree(tmp, ignore_errors=True)
        os.makedirs(tmp)
        with tarfile.open(archive) as tf:
            tf.extractall(tmp, filter='data')
        dst = os.path.join(out, 'deps', dep['name'] + '-src')
        shutil.rmtree(dst, ignore_errors=True)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.move(os.path.join(tmp, dep['top']), dst)
        for rel in pins['DEP_PRUNE'].get(dep['name'], []):
            p = os.path.join(dst, *rel.split('/'))
            if os.path.isdir(p):
                shutil.rmtree(p)
            elif os.path.isfile(p):
                os.remove(p)
        log(f'  {dep["name"]} {dep["version"]}')


def step_ffmpeg(out, pins, downloads, work, jobs):
    """FFmpeg configured with make_build_kit.py's flags and built with the kit's own GCC, binutils run under Wine
    (small wrappers named as the flags name them: gcc, ar, nm, ranlib, strip, windres); configure cross-compiles (it
    cannot run the Windows test programs it makes)."""
    f = pins['FFMPEG']
    tarball = fetch([f['url']] + f.get('mirrors', []), os.path.basename(f['url']), f['sha256'], downloads)
    src_root = os.path.join(work, 'ffmpeg')
    shutil.rmtree(src_root, ignore_errors=True)
    os.makedirs(src_root)
    with tarfile.open(tarball) as tf:
        tf.extractall(src_root, filter='data')
    src = os.path.join(src_root, 'ffmpeg-' + f['version'])
    wrappers = os.path.join(work, 'wrappers')
    os.makedirs(wrappers, exist_ok=True)
    # (31/12, A990: "gcc -c -o /tmp/ffconf.../test.o /tmp/ffconf.../test.c" failed with no message) a Windows program
    # reads /tmp/x as C:\\tmp\\x: each absolute path given to the kit's tools (alone, or after an option: -o/x, -I/x)
    # passed as Wine's Z: drive
    for tool in ('gcc', 'g++', 'ar', 'nm', 'ranlib', 'strip', 'windres'):
        with open(os.path.join(wrappers, tool), 'w') as fh:
            fh.write('#!/usr/bin/env python3\n'
                     'import re, subprocess, sys\n'
                     'def fix(a):\n'
                     '    if a.startswith("/"):\n'
                     '        return "Z:" + a\n'
                     '    m = re.match(r"^(-[A-Za-z]{1,2}|--?[A-Za-z][\\w-]*=)(/.*)$", a)\n'
                     '    return m.group(1) + "Z:" + m.group(2) if m else a\n'
                     'import os\n'
                     'env = dict(os.environ, TEMP="Z:\\\\tmp", TMP="Z:\\\\tmp")\n'
                     f'sys.exit(subprocess.call(["wine", "{out}/ucrt64/bin/{tool}.exe"] + [fix(a) for a in sys.argv[1:]], env=env))\n')
        os.chmod(os.path.join(wrappers, tool), 0o755)
    env = dict(os.environ, PATH=wrappers + ':' + os.environ['PATH'], WINEDEBUG='-all', XDG_RUNTIME_DIR='/tmp')
    # (31/12, A995: configure's compiler test failed with no message) the compiler tried alone first, everything it says
    # shown: its version, then a small program compiled and linked through the same wrapper configure uses
    probe = os.path.join(work, 'probe')
    os.makedirs(probe, exist_ok=True)
    with open(os.path.join(probe, 't.c'), 'w') as fh:
        fh.write('int main(void){ return 0; }\n')
    for cmd in (['gcc', '--version'], ['gcc', '-v', '-c', '-o', os.path.join(probe, 't.o'), os.path.join(probe, 't.c')],
                ['gcc', '-o', os.path.join(probe, 't.exe'), os.path.join(probe, 't.o')]):
        r = subprocess.run(cmd, env=env, capture_output=True, text=True)
        print(f'  compiler probe: {" ".join(cmd)} -> exit {r.returncode}', flush=True)
        for line in (r.stdout + r.stderr).splitlines()[-40:]:
            print(f'    {line}', flush=True)
    flags = [x for x in pins['FFMPEG_CONFIGURE']] + ['--enable-cross-compile']
    # (31/12, A986: "gcc is unable to create an executable file") configure on Linux takes the host's system: without the
    # target named it looks for the test program without the .exe the MinGW compiler gives it
    if not any(f.startswith('--target-os') for f in flags):
        flags += ['--target-os=mingw32']
    if not any(f.startswith('--arch') for f in flags):
        flags += ['--arch=x86_64']
    done = subprocess.run(['sh', './configure'] + flags, cwd=src, env=env, capture_output=True, text=True)
    if done.returncode != 0:
        log = os.path.join(src, 'ffbuild', 'config.log')
        text = open(log, errors='replace').read() if os.path.isfile(log) else '(no config.log)'
        # the test's own lines, before configure's dump of its variables
        cut = text.find('\nALT_PP=') if '\nALT_PP=' in text else len(text)
        tail = text[max(0, cut - 4000):cut]
        raise SystemExit('FFmpeg configure failed:\n' + done.stdout[-2000:] + done.stderr[-2000:]
                         + '\nconfig.log, its end:\n' + tail)
    if 'LGPL' not in done.stdout:
        raise SystemExit('FFmpeg configure did not report an LGPL build')
    subprocess.run(['make', '-j', str(jobs)] + [f'lib{lib}/lib{lib}.a' for lib in pins['FFMPEG_LIBS']],
                   cwd=src, env=env, check=True)
    dst = os.path.join(out, 'ffmpeg')
    shutil.rmtree(dst, ignore_errors=True)
    os.makedirs(os.path.join(dst, 'lib', 'pkgconfig'))
    subprocess.run(['make', 'install-headers', f'prefix={dst}'], cwd=src, env=env, check=True,
                   capture_output=True)
    for lib in pins['FFMPEG_LIBS']:
        shutil.copy2(os.path.join(src, f'lib{lib}', f'lib{lib}.a'), os.path.join(dst, 'lib'))
        pc = os.path.join(src, f'lib{lib}', f'lib{lib}.pc')
        if os.path.isfile(pc):
            shutil.copy2(pc, os.path.join(dst, 'lib', 'pkgconfig'))
    os.makedirs(os.path.join(out, 'sources'), exist_ok=True)
    shutil.copy2(tarball, os.path.join(out, 'sources'))
    log(f'  ffmpeg {f["version"]}')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', required=True)
    ap.add_argument('--pins', required=True, help='the folder holding build_kit_packages.json and make_build_kit.py')
    ap.add_argument('--downloads', default='/tmp/kit-downloads')
    ap.add_argument('--work', default='/tmp/kit-work')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 4)
    ap.add_argument('--only', action='append', choices=['toolchain', 'python', 'deps', 'ffmpeg'])
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    os.makedirs(args.downloads, exist_ok=True)
    os.makedirs(args.work, exist_ok=True)
    pins = pins_of(os.path.join(args.pins, 'make_build_kit.py'))
    steps = args.only or ['toolchain', 'python', 'deps', 'ffmpeg']
    if 'toolchain' in steps:
        step_toolchain(args.out, args.pins, args.downloads)
    if 'python' in steps:
        step_python(args.out, pins, args.downloads)
    if 'deps' in steps:
        step_deps(args.out, pins, args.downloads, args.work)
    if 'ffmpeg' in steps:
        step_ffmpeg(args.out, pins, args.downloads, args.work, args.jobs)
    with open(os.path.join(args.out, 'kit_made_by.txt'), 'w') as fh:
        fh.write('tools/bench/cross/make_kit.py (the bench\'s Docker image), pins from the port\'s '
                 'scripts/build_kit_packages.json and scripts/make_build_kit.py\n')
    log('kit made: ' + args.out)


if __name__ == '__main__':
    sys.exit(main())

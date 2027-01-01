#!/usr/bin/env python3
"""The versions the Windows build image is made at, read from where the engine already pins them, so the image
follows the engine by itself (no version is written in the Dockerfiles):

  tools/release/toolchain.sha256   GCC, binutils, mingw-w64 (MSYS2's UCRT64 packages the engine's kit uses)
  sources.sha256 (here)            their archives' SHA-256, mingw-w64's full commit, Debian's image digest and packages'
                                   snapshot (`pins.py --sources` prints the lines for new versions)
  runtime/CMakeLists.txt           SDL3, Dear ImGui (their URL and SHA-256), wyrmyon for Windows
  cmake/build_python.cmake         PyPy for the build scripts (when the engine has it: none otherwise)

FFmpeg is not pinned by the engine (the TMB build kit's build): Dockerfile.deps keeps its version and SHA-256.

The tags: toolchain-<12 hex> (Dockerfile.toolchain and the toolchain's versions) and <12 hex> (that, Dockerfile.deps
and the other versions): a change of any version is a new image.

  python3 pins.py [ENGINE] [--registry R]       the versions and tags, one NAME=value a line
  python3 pins.py [ENGINE] --github-output      the same for a GitHub Actions step ($GITHUB_OUTPUT)
  python3 pins.py [ENGINE] --sources [--write]  sources.sha256's lines for the engine's current versions (--write: the
                                                missing ones added to it)
"""
import hashlib
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLCHAIN_ARGS = ('DEBIAN_IMAGE', 'DEBIAN_SNAPSHOT', 'GCC_VERSION', 'GCC_SHA256', 'BINUTILS_VERSION', 'BINUTILS_SHA256',
                  'MINGW_COMMIT')
SOURCES = os.path.join(HERE, 'sources.sha256')
DEPS_ARGS = ('SDL3_URL', 'SDL3_SHA256', 'IMGUI_URL', 'IMGUI_SHA256', 'WYRMYON_URL', 'WYRMYON_SHA256',
             'PYPY_VERSION', 'PYPY_SHA256')


def read(path):
    return open(path, encoding='utf-8').read() if os.path.isfile(path) else ''


def versions(engine):
    """{ARG: value} for every ARG of the two Dockerfiles the engine pins; SystemExit naming what is not found."""
    out, missing = {}, []
    chain = read(os.path.join(engine, 'tools', 'release', 'toolchain.sha256'))
    for key, pattern in (('GCC_VERSION', r'mingw-w64-ucrt-x86_64-gcc-([\d.]+)-\d+-'),
                         ('BINUTILS_VERSION', r'mingw-w64-ucrt-x86_64-binutils-([\d.]+)-\d+-'),
                         ('MINGW_COMMIT', r'mingw-w64-ucrt-x86_64-crt-[\d.]+\.r\d+\.g([0-9a-f]+)-')):
        m = re.search(pattern, chain)
        if m:
            out[key] = m.group(1)
        else:
            missing.append(f'{key} (tools/release/toolchain.sha256)')
    cm = read(os.path.join(engine, 'runtime', 'CMakeLists.txt'))
    for key, pattern in (('SDL3', r'FetchContent_Declare\(\s*SDL3\s+URL\s+(\S+)\s+URL_HASH\s+SHA256=([0-9a-f]{64})'),
                         ('IMGUI', r'FetchContent_Declare\(\s*imgui\s+URL\s+(\S+)\s+URL_HASH\s+SHA256=([0-9a-f]{64})'),
                         ('WYRMYON', r'windows-x64\)\s+set\(bozo_wyrmyon_lib \S+\)\s+set\(bozo_wyrmyon_url (\S+)\)\s+'
                                     r'set\(bozo_wyrmyon_sha256 ([0-9a-f]{64})\)')):
        m = re.search(pattern, cm)
        if m:
            out[key + '_URL'], out[key + '_SHA256'] = m.group(1), m.group(2)
        else:
            missing.append(f'{key} (runtime/CMakeLists.txt)')
    bp = read(os.path.join(engine, 'cmake', 'build_python.cmake'))
    v = re.search(r'set\(bozo_pypy_version "([^"]+)"\)', bp)
    h = re.search(r'set\(bozo_pypy_file "linux64\.tar\.gz"\)\s+set\(bozo_pypy_sha256 ([0-9a-f]{64})\)', bp)
    out['PYPY_VERSION'], out['PYPY_SHA256'] = (v.group(1), h.group(1)) if v and h else ('', '')
    if bp and not (v and h):
        missing.append('PyPy (cmake/build_python.cmake)')
    if missing:
        raise SystemExit("the Windows build image's versions: not found in the engine: " + ', '.join(missing))
    # what the image downloads beyond the engine's pins, each checked (sources.sha256): GCC's and binutils's archives
    # by SHA-256, mingw-w64 by its full commit, Debian by its image digest and its packages by a snapshot's date
    src = {}
    for line in read(SOURCES).splitlines():
        line = line.split('#', 1)[0].split()
        if len(line) == 2:
            src[line[0]] = line[1]
    need = {'GCC_SHA256': f"gcc-{out['GCC_VERSION']}.tar.xz", 'BINUTILS_SHA256': f"binutils-{out['BINUTILS_VERSION']}.tar.bz2",
            'MINGW_COMMIT': f"mingw-w64-{out['MINGW_COMMIT']}", 'DEBIAN_IMAGE': 'debian', 'DEBIAN_SNAPSHOT': 'debian-snapshot'}
    lacking = [name for name in need.values() if name not in src]
    if lacking:
        raise SystemExit('tools/docker-windows-build/sources.sha256: no line for ' + ', '.join(lacking) +
                         ' (a new version, or a new line): `python3 tools/docker-windows-build/pins.py --sources` '
                         'prints them, from MSYS2\'s PKGBUILDs and mingw-w64\'s repository')
    full = src[need['MINGW_COMMIT']]
    if not (re.fullmatch(r'[0-9a-f]{40}', full) and full.startswith(out['MINGW_COMMIT'])):
        raise SystemExit(f"sources.sha256: {need['MINGW_COMMIT']} is not a full commit starting {out['MINGW_COMMIT']}")
    for key, name in need.items():
        out[key] = src[name]
    return out


def sources(engine):
    """(--sources) sources.sha256's lines for the engine's current versions: the GCC and binutils archives' SHA-256 from
    MSYS2's PKGBUILDs (MINGW-packages; a PKGBUILD whose version is not the engine's is said, not used), mingw-w64's full
    commit from its repository, Debian's image digest from the registry and today's snapshot of its packages."""
    import datetime
    import subprocess
    import urllib.request
    chain = read(os.path.join(engine, 'tools', 'release', 'toolchain.sha256'))
    gcc = re.search(r'mingw-w64-ucrt-x86_64-gcc-([\d.]+)-\d+-', chain).group(1)
    binutils = re.search(r'mingw-w64-ucrt-x86_64-binutils-([\d.]+)-\d+-', chain).group(1)
    mingw = re.search(r'mingw-w64-ucrt-x86_64-crt-[\d.]+\.r\d+\.g([0-9a-f]+)-', chain).group(1)
    get = lambda url: urllib.request.urlopen(url, timeout=60).read().decode()
    import json

    def api(url):
        # GitHub's API (read only; GITHUB_TOKEN when there, for its rate limit, never needed to write anything)
        req = urllib.request.Request(url, headers={'Accept': 'application/vnd.github+json'})
        if os.environ.get('GITHUB_TOKEN'):
            req.add_header('Authorization', f"Bearer {os.environ['GITHUB_TOKEN']}")
        return json.loads(urllib.request.urlopen(req, timeout=60).read().decode())

    def pkgbuild(pkg, ver):
        """(review of #479: MSYS2's master moved past the engine's version, and the check passed without checking) the
        PKGBUILD of this version: master's, else the newest one of MINGW-packages' history at that version; None."""
        path = f'mingw-w64-{pkg}/PKGBUILD'
        pb = get(f'https://raw.githubusercontent.com/msys2/MINGW-packages/master/{path}')
        v = re.search(r'^_?pkgver=([\d.]+)', pb, re.M)
        if v and v.group(1) == ver:
            return pb
        for page in range(1, 4):
            for c in api(f'https://api.github.com/repos/msys2/MINGW-packages/commits?path={path}&per_page=100&page={page}'):
                pb = get(f"https://raw.githubusercontent.com/msys2/MINGW-packages/{c['sha']}/{path}")
                v = re.search(r'^_?pkgver=([\d.]+)', pb, re.M)
                if v and v.group(1) == ver:
                    return pb
        return None
    lines = []
    for pkg, ver, name in (('gcc', gcc, f'gcc-{gcc}.tar.xz'), ('binutils', binutils, f'binutils-{binutils}.tar.bz2')):
        pb = pkgbuild(pkg, ver)
        h = re.search(r"sha256sums=\(.([0-9a-f]{64})", pb) if pb else None
        if not h:
            # a comment, never a line: windows-build-image-check.yml fails on it (nothing checked is not a pass)
            lines.append(f'# {name}: no PKGBUILD of MSYS2 at {ver} found (master, then its last 300 changes): not checked')
            continue
        lines.append(f'{name} {h.group(1)}')
    full = api(f'https://api.github.com/repos/mingw-w64/mingw-w64/commits/{mingw}')['sha']
    lines.append(f'mingw-w64-{mingw} {full}')
    inspect = subprocess.run(['docker', 'buildx', 'imagetools', 'inspect', 'debian:trixie-slim'],
                             capture_output=True, text=True, check=True).stdout
    digest = re.search(r'Digest:\s+(sha256:[0-9a-f]{64})', inspect).group(1)
    lines.append(f'debian debian:trixie-slim@{digest}')
    lines.append(f"debian-snapshot {datetime.datetime.now(datetime.timezone.utc):%Y%m%dT000000Z}")
    return lines


def tags(engine, registry, name='bozo-windows-build'):
    """(the toolchain's tag, the build image's tag, the versions)."""
    v = versions(engine)
    a = open(os.path.join(HERE, 'Dockerfile.toolchain'), 'rb').read()
    b = open(os.path.join(HERE, 'Dockerfile.deps'), 'rb').read()
    tool_key = a + ''.join(f'{k}={v[k]}\n' for k in TOOLCHAIN_ARGS).encode()
    tool = f'{registry}/{name}:toolchain-' + hashlib.sha256(tool_key).hexdigest()[:12]
    full_key = tool_key + b + ''.join(f'{k}={v[k]}\n' for k in DEPS_ARGS).encode()
    full = f'{registry}/{name}:' + hashlib.sha256(full_key).hexdigest()[:12]
    return tool, full, v


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    engine = os.path.abspath(args[0]) if args else os.path.dirname(os.path.dirname(HERE))
    registry = 'ghcr.io/thebozos'
    if '--registry' in sys.argv:
        registry = sys.argv[sys.argv.index('--registry') + 1]
        args = [a for a in args if a != registry]
        engine = os.path.abspath(args[0]) if args else os.path.dirname(os.path.dirname(HERE))
    if '--sources' in sys.argv:
        lines = sources(engine)
        print('\n'.join(lines))
        if '--write' in sys.argv:
            # (--write) the lines sources.sha256 lacks added to it, the ones there left as they are: a new GCC, binutils or
            # mingw-w64 gets its pinned line with nothing to type (windows-build-image-check.yml commits it on a push)
            have = {l.split()[0] for l in read(SOURCES).splitlines() if l.strip() and not l.startswith('#')}
            new = [l for l in lines if not l.startswith('#') and l.split()[0] not in have]
            if new:
                with open(SOURCES, 'a', encoding='utf-8') as f:
                    f.write('\n'.join(new) + '\n')
                print('sources.sha256: added ' + ', '.join(l.split()[0] for l in new))
        return
    tool, full, v = tags(engine, registry)
    lines = [f'tool={tool}', f'image={full}',
             'tool_args=' + ' '.join(f'--build-arg {k}={v[k]}' for k in TOOLCHAIN_ARGS),
             'deps_args=' + ' '.join(f'--build-arg {k}={v[k]}' for k in TOOLCHAIN_ARGS + DEPS_ARGS)]
    if '--github-output' in sys.argv:
        with open(os.environ['GITHUB_OUTPUT'], 'a') as f:
            f.write('\n'.join(lines) + '\n')
    print('\n'.join(lines))


if __name__ == '__main__':
    main()

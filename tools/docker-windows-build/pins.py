#!/usr/bin/env python3
"""The versions the Windows build image is made at, read from where the engine already pins them, so the image
follows the engine by itself (no version is written in the Dockerfiles):

  tools/release/toolchain.sha256   GCC, binutils, mingw-w64 (MSYS2's UCRT64 packages the engine's kit uses)
  runtime/CMakeLists.txt           SDL3, Dear ImGui (their URL and SHA-256), wyrmyon for Windows
  cmake/build_python.cmake         PyPy for the build scripts (when the engine has it: none otherwise)

FFmpeg is not pinned by the engine (the TMB build kit's build): Dockerfile.deps keeps its version and SHA-256.

The tags: toolchain-<12 hex> (Dockerfile.toolchain and the toolchain's versions) and <12 hex> (that, Dockerfile.deps
and the other versions): a change of any version is a new image.

  python3 pins.py [ENGINE] [--registry R]       the versions and tags, one NAME=value a line
  python3 pins.py [ENGINE] --github-output      the same for a GitHub Actions step ($GITHUB_OUTPUT)
"""
import hashlib
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLCHAIN_ARGS = ('GCC_VERSION', 'BINUTILS_VERSION', 'MINGW_COMMIT')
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
    return out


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

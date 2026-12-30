#!/usr/bin/env python3
"""appimage.py: a port's Linux release with the compiler and development files its build needs, as one AppImage, for
systems that cannot install them (SteamOS on the Steam Deck). docs/appimage.md.

  python3 appimage.py --release <NAME>-<version>-linux.tar.gz --toolset <toolset.sh's work folder>
                      --port <the port's appimage.json> --out <folder>

The port's appimage.json:
  {"name": "TMB_Recomp",              the release's name (<name>-<version>-linux.tar.gz)
   "title": "Twisted Metal: Black",   for the player
   "launcher": "tmb-launcher",        in the release's top folder
   "play": "game/play_tmb.sh",        made by the build: --play starts it
   "icon": "source/launcher/tmb.ico"} an .ico with a PNG picture

The release's files are the AppImage's top, its recomplauncher.json among them: RecompLauncher never runs an AppImage, it
unpacks it, and gets the same folder as from the .tar.gz, with the compiler.

At its first start the AppImage unpacks itself into the release's folder beside it, and starts the launcher there: an
ordinary, writable release folder whose kit/ also has toolchain/ and ffmpeg/. The launcher's own Update button goes on
working (a .tar.gz update leaves both alone), and a newer AppImage updates the folder the same way.

A port's build uses kit/toolchain when it is there: bin/ (gcc, g++, cmake, ninja, pkg-config, python3) and
-DCMAKE_TOOLCHAIN_FILE=<kit>/toolchain/bozo_toolchain.cmake.

After SylphiaWindy's tools/make_appimage.py for VP2S_Recomp (MIT, Copyright (c) 2026 The Bozos (boubou666, Arzaroth) and
VP2S_Recomp contributors), whose choice of files and licence list this keeps.
"""
import argparse
import glob
import hashlib
import io
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tarfile

TRIPLET = 'x86_64-conda-linux-gnu'
SYSROOT = TRIPLET + '/sysroot'
GCC_TOOLS = ('gcc', 'g++', 'ar', 'as', 'ld', 'ld.bfd', 'nm', 'objcopy', 'objdump', 'ranlib', 'readelf', 'strip', 'gcc-ar',
             'gcc-nm', 'gcc-ranlib')
PROGRAMS = ('cmake', 'ninja', 'wayland-scanner', 'python3.13')
# What SDL opens at run time: only headers and names are used here, the player's own libraries run.
LIBRARIES = ('X11', 'X11-xcb', 'xcb', 'Xext', 'Xcursor', 'Xi', 'Xfixes', 'Xrandr', 'Xss', 'Xtst', 'Xrender',
             'wayland-client', 'wayland-egl', 'wayland-cursor', 'EGL', 'GL', 'GLESv2', 'xkbcommon', 'decor-0', 'dbus-1',
             'pulse', 'pulse-simple', 'pipewire-0.3', 'asound', 'udev', 'drm')
HEADERS = ('X11', 'xcb', 'wayland-*.h', 'xkbcommon', 'EGL', 'GL', 'GLES*', 'KHR', 'glvnd', 'alsa', 'asoundlib.h', 'pulse',
           'pipewire-0.3', 'spa-0.2', 'libdecor-0', 'dbus-1.0', 'libudev.h', 'libdrm', 'xf86drm*.h', 'libsync.h')
MODULES = ('x11', 'x11-xcb', 'xcb', 'xau', 'xdmcp', 'pthread-stubs', 'xext', 'xcursor', 'xi', 'xfixes', 'xrandr',
           'xscrnsaver', 'xtst', 'xrender', 'wayland-client', 'wayland-egl', 'wayland-cursor', 'wayland-scanner',
           'wayland-egl-backend', 'egl', 'gl', 'glx', 'glesv2', 'libglvnd', 'xkbcommon', 'libdecor-0', 'dbus-1',
           'libpulse', 'libpulse-simple', 'libpipewire-0.3', 'libspa-0.2', 'alsa', 'libudev', 'libdrm', 'libffi')
PYTHON_LEFT_OUT = {'test', 'idlelib', 'tkinter', 'turtledemo', 'ensurepip', 'site-packages', '__pycache__', 'lib2to3'}
GLIBC = re.compile(r'(ld-linux-x86-64|lib(c|m|dl|rt|pthread|util|resolv|nsl|crypt|anl))\.so')
# Their packages do not name their source's address.
GNU_SOURCES = (('gcc_impl', 'https://ftp.gnu.org/gnu/gcc/gcc-{0}/gcc-{0}.tar.xz'),
               ('gxx_impl', 'https://ftp.gnu.org/gnu/gcc/gcc-{0}/gcc-{0}.tar.xz'),
               ('libstdcxx', 'https://ftp.gnu.org/gnu/gcc/gcc-{0}/gcc-{0}.tar.xz'),
               ('libgcc', 'https://ftp.gnu.org/gnu/gcc/gcc-{0}/gcc-{0}.tar.xz'),
               ('binutils_impl', 'https://ftp.gnu.org/gnu/binutils/binutils-{0}.tar.xz'),
               ('ld_impl', 'https://ftp.gnu.org/gnu/binutils/binutils-{0}.tar.xz'),
               ('readline', 'https://ftp.gnu.org/gnu/readline/readline-{0}.tar.gz'))
# The packages made of AlmaLinux's: <a binary package's address in the recipe>: its source package.
SOURCE_RPMS = ((re.compile(r'^(https://repo\.almalinux\.org/vault/[^/]+/)[^/]+/x86_64/os/Packages/glibc-(\d[^/]*)\.x86_64\.rpm$'),
                r'\1BaseOS/Source/Packages/glibc-\2.src.rpm'),
               (re.compile(r'^(https://repo\.almalinux\.org/vault/[^/]+/)[^/]+/x86_64/os/Packages/kernel-headers-(\d[^/]*)\.x86_64\.rpm$'),
                r'\1BaseOS/Source/Packages/kernel-\2.src.rpm'))
# A licence that asks for the source along with the program.
COPYLEFT = re.compile(r'GPL|MPL|CDDL|EPL')
# The AppImage's own start program (toolset.sh's runtime) and the LGPL library in it, as its build script names them.
RUNTIME_SOURCES = ('https://github.com/AppImage/type2-runtime/archive/20251108.tar.gz',
                   'https://github.com/libfuse/libfuse/releases/download/fuse-3.15.0/fuse-3.15.0.tar.xz',
                   'https://github.com/vasi/squashfuse/archive/0.5.2.tar.gz')

TOOLCHAIN_CMAKE = '''# The compiler set of the AppImage (BozoEngine's tools/appimage). Headers and libraries come only from the kit.
set(bozo_tools "${CMAKE_CURRENT_LIST_DIR}")
get_filename_component(bozo_kit "${bozo_tools}/.." ABSOLUTE)
set(CMAKE_C_COMPILER "${bozo_tools}/bin/gcc")
set(CMAKE_CXX_COMPILER "${bozo_tools}/bin/g++")
set(CMAKE_FIND_ROOT_PATH "${bozo_tools}/@SYSROOT@" "${bozo_kit}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(PKG_CONFIG_EXECUTABLE "${bozo_tools}/bin/pkg-config" CACHE FILEPATH "")
# This glibc still has these apart from libc, and static libraries (FFmpeg) do not name them.
set(CMAKE_C_STANDARD_LIBRARIES_INIT "-lpthread -ldl -lm")
set(CMAKE_CXX_STANDARD_LIBRARIES_INIT "-lpthread -ldl -lm")
foreach(kind EXE SHARED MODULE)
    set(CMAKE_${kind}_LINKER_FLAGS_INIT "-static-libgcc -static-libstdc++")
endforeach()
'''

PKG_CONFIG = '''#!/bin/sh
# The kit's development files only, wherever the kit is.
tools="$(cd "${0%/*}/.." && pwd)"
unset PKG_CONFIG_PATH
export PKG_CONFIG_SYSROOT_DIR="$tools/@SYSROOT@"
export PKG_CONFIG_LIBDIR="$tools/@SYSROOT@/usr/lib/pkgconfig"
exec "$tools/bin/pkgconf.bin" "$@"
'''

APPRUN = r'''#!/bin/sh
# @TITLE@ (@NAME@), an AppImage made by BozoEngine's tools/appimage.
#   (no argument)      unpacks or updates @TOP@/ beside the AppImage, then the launcher
#   --play [options]   starts the built game; the launcher when there is none yet
# BOZO_APPIMAGE_DIR: the folder to unpack in, instead of the AppImage's.
# Its top is the release's folder: where someone else unpacked it (RecompLauncher, --appimage-extract) there is no
# APPIMAGE, and it is used as it is.
from="$(dirname "$(readlink -f "$0")")"

tell() { # <kind: note or error> <text>
    echo "$2" >&2
    if command -v kdialog >/dev/null 2>&1; then
        if [ "$1" = error ]; then kdialog --title "@TITLE@" --error "$2"; else kdialog --title "@TITLE@" --passivepopup "$2" 15 & fi
    elif command -v zenity >/dev/null 2>&1; then
        if [ "$1" = error ]; then zenity --error --title "@TITLE@" --text "$2"; else zenity --notification --text "$2" & fi
    fi >/dev/null 2>&1
}
fail() { tell error "$1"; exit 1; }
# 1.2.0-test.1 as 1.2.0~test.1, which sort -V puts before 1.2.0.
version() { sed -n '/^version *=/{s/^version *= *//;s/-/~/;p;}' "$1/source/release.ini" 2>/dev/null; }

# The release's files, not the AppImage's own.
unpack_release() {
    for path in "$from"/* "$from"/.[!.]*; do
        case "${path##*/}" in AppRun|.DirIcon|.appimage|@NAME@.desktop|@NAME@.png|'*'|'.[!.]*') continue ;; esac
        # Replaced, not written over: a running program's file cannot be written to.
        cp -a --remove-destination "$path" "$app/" || return 1
    done
    cp "$from/.appimage" "$app/.appimage"
}

base="${BOZO_APPIMAGE_DIR:-}"
if [ -z "$base" ] && [ -z "${APPIMAGE:-}" ] && [ -w "$from" ]; then
    app="$from"
else
    if [ -z "$base" ]; then
        base="$(dirname "$(readlink -f "${APPIMAGE:-$0}")")"
        if [ ! -w "$base" ]; then
            base="${XDG_DATA_HOME:-$HOME/.local/share}/@NAME@"
        fi
    fi
    mkdir -p "$base" || fail "Cannot make the folder $base."
    base="$(readlink -f "$base")"
    app="$base/@TOP@"
fi

mine="$(version "$from")"
theirs="$(version "$app")"
newest="$(printf '%s\n%s\n' "$mine" "$theirs" | sort -V | tail -n 1)"
unpack=
if [ "$app" = "$from" ]; then
    :
elif [ ! -x "$app/kit/toolchain/bin/g++" ]; then
    unpack=yes                                              # nothing there, or a release without the compiler
elif [ "$newest" = "$mine" ] && [ "$(cat "$from/.appimage")" != "$(cat "$app/.appimage" 2>/dev/null)" ]; then
    unpack=yes                                              # an older one, or an unpacking that was cut short
fi
if [ -n "$unpack" ]; then
    need=$(( $(du -sk "$from" | cut -f1) + 102400 ))
    free=$(df -Pk "$base" | awk 'NR==2 {print $4}')
    [ "$free" -ge "$need" ] || fail "Not enough free space in $base: $((need / 1024)) MB are needed to unpack."
    tell note "Unpacking into $app. This takes a moment, once."
    mkdir -p "$app/kit" || fail "Cannot write to $app."
    rm -rf "$app/kit/toolchain" "$app/.appimage"
    if [ -n "$theirs" ] && [ "$newest" != "$mine" ]; then   # a newer release: only what it lacks
        rm -rf "$app/kit/toolchain.new"
        cp -a "$from/kit/ffmpeg" "$app/kit/" && cp -a "$from/kit/toolchain" "$app/kit/toolchain.new" &&
            mv "$app/kit/toolchain.new" "$app/kit/toolchain" || fail "Cannot unpack into $app."
    else
        # The release's own folders go first, so that no file only the older one had stays and is built.
        rm -rf "$app/source" "$app/kit" "$app/LICENSES"
        unpack_release || fail "Cannot unpack into $app."
    fi
fi

cd "$app" || exit 1
if [ "${1:-}" = --play ]; then
    shift
    if [ -x "$app/@PLAY@" ]; then
        exec "$app/@PLAY@" "$@"
    fi
    set --
fi
exec "$app/@LAUNCHER@" "$@"
'''

DESKTOP = '''[Desktop Entry]
Type=Application
Name=@TITLE@
Comment=Native port, built from your own disc
Exec=@LAUNCHER@
Icon=@NAME@
Categories=Game;
Terminal=false
'''


def log(text):
    print(text, flush=True)


def fail(text):
    raise SystemExit('ERROR ' + text)


def is_elf(path):
    with open(path, 'rb') as f:
        return f.read(4) == b'\x7fELF'


def dynamic(path):
    return subprocess.run(['readelf', '-d', path], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                          universal_newlines=True).stdout


def needed(path):
    return re.findall(r'\(NEEDED\)\s+Shared library: \[([^\]]+)\]', dynamic(path))


def soname(path):
    return re.search(r'\(SONAME\)\s+Library soname: \[([^\]]+)\]', dynamic(path)).group(1)


def files_of(folder):
    for d, _dirs, names in os.walk(folder):
        for n in names:
            yield os.path.join(d, n)


class Toolset:
    """kit/toolchain, filled from the conda-forge environment env."""

    def __init__(self, env, dest):
        self.env, self.dest = env, dest
        self.used = set()  # the environment's files that are in it

    def copy(self, rel, to=None):
        """A file or link of the environment, at the same place or at to; a link's target comes along."""
        to = to or rel
        src, dst = os.path.join(self.env, rel), os.path.join(self.dest, to)
        self.used.add(rel)
        if os.path.lexists(dst):
            return
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.islink(src):
            target = os.readlink(src)
            if os.path.isabs(target):
                fail('%s is an absolute link' % src)
            os.symlink(target, dst)
            self.copy(os.path.normpath(os.path.join(os.path.dirname(rel), target)),
                      os.path.normpath(os.path.join(os.path.dirname(to), target)))
        elif os.path.isfile(src):
            shutil.copy2(src, dst)
        else:
            fail('%s is missing' % src)

    def tree(self, rel, skip=None, to=None):
        """A folder; skip: a pattern of the paths (from the environment) left out."""
        for d, dirs, names in os.walk(os.path.join(self.env, rel)):
            at = os.path.relpath(d, self.env)
            keep = [n for n in dirs if not (skip and re.search(skip, '/%s/%s' % (at, n)))]
            dirs[:] = [n for n in keep if not os.path.islink(os.path.join(d, n))]
            for n in names + [n for n in keep if n not in dirs]:
                src = os.path.join(d, n)
                r = os.path.join(at, n)
                if skip and re.search(skip, '/' + r) or os.path.islink(src) and not os.path.exists(src):
                    continue
                dst = (to + r[len(rel):]) if to else r
                if os.path.isdir(src):  # a link to a folder: the folder itself is walked
                    os.makedirs(os.path.dirname(os.path.join(self.dest, dst)), exist_ok=True)
                    os.symlink(os.readlink(src), os.path.join(self.dest, dst))
                else:
                    self.copy(r, dst)

    def fill(self):
        bin_dir = os.path.join(self.dest, 'bin')
        os.makedirs(bin_dir)
        for t in GCC_TOOLS:
            self.copy('bin/%s-%s' % (TRIPLET, t))
            os.symlink('%s-%s' % (TRIPLET, t), os.path.join(bin_dir, t))
        for t in PROGRAMS + ('pkgconf.bin',):
            self.copy('bin/' + t)
        for alias, t in (('cc', 'gcc'), ('c++', 'g++'), ('python3', 'python3.13')):
            os.symlink(t, os.path.join(bin_dir, alias))
        self.write('bin/pkg-config', PKG_CONFIG, 0o755)
        self.write('bozo_toolchain.cmake', TOOLCHAIN_CMAKE)
        gcc = os.path.relpath(glob.glob(os.path.join(self.env, 'libexec/gcc', TRIPLET, '*'))[0], self.env)
        self.tree(gcc, r'/(plugin|install-tools|cc1obj|cc1objplus)$')
        # Without conda's "specs" files: they write the environment's folder into every program as a search path.
        self.tree('lib/gcc', r'/(specs|builtin\.specs|plugin|install-tools|finclude|'
                             r'lib(asan|tsan|hwasan|lsan|ubsan|itm|gomp|quadmath|cc1|sanitizer|gfortran)[^/]*)$')
        self.tree(TRIPLET, r'/sysroot/(usr/)?(share|sbin|libexec|bin|etc)$|/sysroot/usr/lib64/(locale|gconv|audit)$|'
                           r'_p\.a$|/bin/(gprof|elfedit|addr2line|size|strings|c\+\+filt)$')
        if os.path.isdir(os.path.join(self.env, 'include/c++')):
            self.tree('include/c++')
        cmake = os.path.basename(glob.glob(os.path.join(self.env, 'share/cmake-*'))[0])
        self.tree('share/' + cmake, r'/(Help|completions|editors)$')
        self.tree('lib/python3.13', r'/(%s)$|\.(a|pyc)$|/config-3\.13|/(_tkinter|_test\w*|_xxtest\w*|_ctypes_test)\.'
                  % '|'.join(sorted(PYTHON_LEFT_OUT)))
        self.development_files()
        self.libraries([p for p in files_of(self.dest) if '/sysroot/' not in p], 'lib')
        self.strip()
        entries = sorted((os.path.relpath(p, self.dest), os.readlink(p) if os.path.islink(p) else sha256(p))
                         for p in files_of(self.dest))
        self.write('.id', hashlib.sha256(json.dumps(entries).encode()).hexdigest() + '\n')

    def write(self, rel, text, mode=0o644):
        path = os.path.join(self.dest, rel)
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text.replace('@SYSROOT@', SYSROOT))
        os.chmod(path, mode)

    def development_files(self):
        """Into the sysroot, where the compiler looks without being told: no flag has a folder's name in it."""
        for pattern in HEADERS:
            found = glob.glob(os.path.join(self.env, 'include', pattern))
            if not found:
                fail('no header %s' % pattern)
            for p in found:
                rel = os.path.relpath(p, self.env)
                (self.tree if os.path.isdir(p) else self.copy)(rel, to='%s/usr/%s' % (SYSROOT, rel))
        lib = SYSROOT + '/usr/lib'
        todo = []
        for name in LIBRARIES:
            so = 'lib/lib%s.so' % name
            self.copy(so, '%s/lib%s.so' % (lib, name))
            real = 'lib/' + soname(os.path.join(self.env, so))  # libXi.so.6, the name SDL opens
            self.copy(real, lib + real[3:])
            todo.append(os.path.join(self.dest, lib + real[3:]))
        self.libraries(todo, lib)
        self.tree('lib/dbus-1.0', to=lib + '/dbus-1.0')
        found = 0
        for m in MODULES:
            for d in ('lib', 'share'):
                src = os.path.join(self.env, d, 'pkgconfig', m + '.pc')
                if os.path.isfile(src):
                    self.used.add('%s/pkgconfig/%s.pc' % (d, m))
                    with open(src, encoding='utf-8') as f:
                        text = f.read()
                    os.makedirs(os.path.join(self.dest, lib, 'pkgconfig'), exist_ok=True)
                    self.write('%s/pkgconfig/%s.pc' % (lib, m), text.replace(self.env, '/usr'))
                    found += 1
        for src in glob.glob(os.path.join(self.env, 'share/pkgconfig/*proto*.pc')):
            with open(src, encoding='utf-8') as f:
                self.write('%s/pkgconfig/%s' % (lib, os.path.basename(src)), f.read().replace(self.env, '/usr'))
        if found < len(MODULES) - 6:
            fail('only %d of the %d pkg-config modules are in the environment' % (found, len(MODULES)))

    def libraries(self, todo, to):
        """The libraries these programs load, and those these load, into the folder to."""
        todo, seen = list(todo), set()
        while todo:
            p = os.path.realpath(todo.pop())
            if not is_elf(p):
                continue
            for lib in needed(p):
                if lib in seen or GLIBC.match(lib):
                    continue
                seen.add(lib)
                rel = next((r for r in ('lib/' + lib, 'lib/pulseaudio/' + lib) if os.path.exists(os.path.join(self.env, r))), None)
                if not rel:
                    fail('%s needs %s, which the environment does not have' % (p, lib))
                self.copy(rel, to + '/' + lib)
                todo.append(os.path.join(self.dest, to, lib))

    def strip(self):
        """The programs and the compiler's own libraries, the same bytes on every machine (-D: no dates in an archive)."""
        tool = os.path.join(self.env, 'bin', TRIPLET + '-strip')
        for p in files_of(self.dest):
            if os.path.islink(p) or '/sysroot/' in p:
                continue
            if is_elf(p) and not p.endswith('.o') or p.endswith('.a'):
                mode = os.stat(p).st_mode
                os.chmod(p, mode | 0o200)
                subprocess.run([tool, '-D', '--strip-debug' if p.endswith('.a') else '--strip-unneeded', p], check=True)
                os.chmod(p, mode)


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def licences(env, used, dest):
    """The licences of the packages that have a file in used, with where each package and its source come from. Returns
    (name, licence, source addresses, the package's info folder) of each."""
    os.makedirs(dest)
    lines = ['The compiler set in kit/toolchain: programs and development files of conda-forge (https://conda-forge.org),',
             'without their debug information. Each package\'s recipe, with the address of its source code, is in the package',
             'at the address given.', '']
    packages, left = [], set(used)
    for meta in sorted(glob.glob(os.path.join(env, 'conda-meta', '*.json'))):
        with open(meta) as f:
            m = json.load(f)
        files = m.get('files') or ()
        if not used.intersection(files):
            continue
        left.difference_update(files)
        licence = m.get('license') or '?'
        lines.append('%s %s  (%s)\n    %s' % (m['name'], m['version'], licence, m.get('url') or ''))
        info = os.path.join(m.get('extracted_package_dir') or (m.get('link') or {}).get('source') or '', 'info')
        if os.path.isdir(os.path.join(info, 'licenses')):
            shutil.copytree(os.path.join(info, 'licenses'), os.path.join(dest, m['name']))
        urls = set()
        for name in ('rendered_recipe.yaml', 'meta.yaml'):
            if os.path.isfile(os.path.join(info, 'recipe', name)):
                with open(os.path.join(info, 'recipe', name), encoding='utf-8', errors='replace') as f:
                    urls = set(re.findall(r'\burl:\s*["\']?(\w+://\S+?)["\']?\s*$', f.read(), re.M))
                break
        sources = set(a.format(m['version']) for start, a in GNU_SOURCES if m['name'].startswith(start))
        for u in urls:
            if '://conda.anaconda.org/' in u:
                continue
            if u.endswith('.x86_64.rpm'):
                sources.update(pattern.sub(to, u) for pattern, to in SOURCE_RPMS if pattern.match(u))
            else:
                sources.add(u)
        lines += ['    source: ' + u for u in sorted(sources)]
        packages.append((m['name'], licence, sorted(sources), info))
    if left:
        fail('no package has %s' % ', '.join(sorted(left)[:5]))
    lines += ['', 'The start of the AppImage itself (MIT; it holds libfuse, LGPL-2.1, and squashfuse, BSD-2-Clause):']
    lines += ['    source: ' + u for u in RUNTIME_SOURCES]
    with open(os.path.join(dest, 'PACKAGES.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    return packages


# Second addresses of the sources: the same files, held to the same sources.lock.
BUILDROOT = 'https://sources.buildroot.net/'
MIRRORS = [
    (r'http://dbus\.freedesktop\.org/releases/dbus/', BUILDROOT + 'dbus/'),
    (r'https?://ftp\.gnu\.org/(?:pub/)?gnu/', 'https://ftpmirror.gnu.org/'),
    (r'https://downloads\.sourceforge\.net/project/mpg123/mpg123/[^/]+/', 'https://www.mpg123.de/download/'),
    (r'https://ffmpeg\.org/releases/', BUILDROOT + 'ffmpeg/'),
    (r'https://git\.kernel\.org/.*/keyutils\.git/snapshot/', BUILDROOT + 'keyutils/'),
    (r'https://github\.com/libsndfile/libsndfile/releases/download/[^/]+/', BUILDROOT + 'libsndfile/'),
    (r'https://github\.com/madler/zlib/releases/download/[^/]+/', 'https://zlib.net/fossils/'),
    (r'https://www\.freedesktop\.org/software/pulseaudio/releases/', BUILDROOT + 'pulseaudio/'),
]


def fetch_source(url, path, pin):
    """url's file at path, from it or a second address: the one with the SHA-256 pin. A server can answer 200 with an
    empty file (git.kernel.org, 2026-12-30), which curl takes for a success. No pin yet: url's own file, not empty."""
    addresses = [url]
    if pin:
        addresses += [re.sub(old, lambda m: new, url) for old, new in MIRRORS if re.match(old, url)]
    part, tried = path + '.part', []
    for address in addresses * 2:
        got = subprocess.run(['curl', '-fsSL', '--retry', '3', '--retry-all-errors', '-o', part, address]).returncode
        digest = sha256(part) if got == 0 and os.path.isfile(part) else None
        if digest and (digest == pin if pin else os.path.getsize(part)):
            os.replace(part, path)
            return
        tried.append('  %s: %s' % (address, 'curl stopped with %d' % got if got else 'an empty file' if digest and
                                   not os.path.getsize(part) else 'SHA-256 %s' % digest))
        log(tried[-1])
        if os.path.isfile(part):
            os.unlink(part)
    fail('no address gave %s%s\n%s' % (os.path.basename(path), ' (SHA-256 %s)' % pin if pin else '', '\n'.join(tried)))


def write_sources(packages, toolset, own_ffmpeg, result):
    """<result>: a tar of the sources of the programs and libraries whose licence asks for them, each checked against
    sources.lock (made here for the addresses it lacks), with conda-forge's recipes and patches and this tool."""
    here = os.path.dirname(os.path.abspath(__file__))
    lock = os.path.join(here, 'sources.lock')
    pins = {}
    if os.path.isfile(lock):
        with open(lock, encoding='utf-8') as f:
            pins = dict(line.strip().split('#sha256:') for line in f if '#sha256:' in line)
    urls = set(RUNTIME_SOURCES)
    recipes = []
    for name, licence, sources, info in packages:
        if not COPYLEFT.search(licence):
            continue
        if not sources:
            fail('%s (%s) names no source' % (name, licence))
        urls.update(sources)
        recipes.append((name, os.path.join(info, 'recipe')))
    if own_ffmpeg:
        with open(os.path.join(toolset, 'ffmpeg', 'SOURCE.txt'), encoding='utf-8') as f:
            urls.add(re.search(r'https://\S+', f.read()).group(0))
    cache = os.path.join(toolset, 'downloads', 'sources')
    os.makedirs(cache, exist_ok=True)
    files, new = [], []
    for u in sorted(urls):
        # An archive GitHub makes is named after its tag only: the project's name goes first.
        name = u.rsplit('/', 1)[1]
        m = re.match(r'https://github\.com/[^/]+/([^/]+)/archive/', u)
        if m and not name.startswith(m.group(1)):
            name = m.group(1) + '-' + name
        path = os.path.join(cache, name)
        if not (os.path.isfile(path) and pins.get(u) == sha256(path)):
            fetch_source(u, path, pins.get(u))
        if u not in pins:
            new.append(u)
            pins[u] = sha256(path)
        files.append((name, path))
    if new:
        log('  added to sources.lock: %s' % ', '.join(new))
        with open(lock, 'w', encoding='utf-8', newline='\n') as f:
            f.write('# Made by tools/appimage/appimage.py --sources.\n')
            f.writelines('%s#sha256:%s\n' % (u, pins[u]) for u in sorted(pins))
    top = os.path.basename(result)[:-len('.tar')]

    def plain(info):
        info.uid = info.gid = info.mtime = 0
        info.uname = info.gname = ''
        info.mode = 0o755 if info.isdir() or info.mode & 0o100 else 0o644
        return info

    readme = ('The source code of the GPL and LGPL programs and libraries in the AppImage of the same name.\n\n'
              'sources/   as their authors published them (AlmaLinux: its source packages, with their patches)\n'
              'recipes/   how conda-forge built each package, with the patches it added\n'
              'appimage/  what puts them together: toolset.sh, then appimage.py\n').encode()
    with tarfile.open(result, 'w', format=tarfile.PAX_FORMAT) as tf:
        info = tarfile.TarInfo(top + '/README.txt')
        info.size = len(readme)
        tf.addfile(info, io.BytesIO(readme))
        for name, path in files:
            tf.add(path, '%s/sources/%s' % (top, name), filter=plain)
        for name, folder in sorted(recipes):
            if not os.path.isdir(folder):
                fail('no recipe of %s (%s)' % (name, folder))
            tf.add(folder, '%s/recipes/%s' % (top, name), filter=plain)
        for name in ('appimage.py', 'toolset.sh', 'packages.txt', 'packages.lock', 'sources.lock'):
            tf.add(os.path.join(here, name), '%s/appimage/%s' % (top, name), filter=plain)
    write_sha256(result)
    log('%s: %.0f MB, %d sources, %d recipes' % (os.path.basename(result), os.path.getsize(result) / 1e6, len(files), len(recipes)))


def write_sha256(path):
    digest = sha256(path)
    with open(path + '.sha256', 'w', newline='\n') as f:
        f.write('%s *%s\n' % (digest, os.path.basename(path)))
    return digest


def icon_png(ico):
    with open(ico, 'rb') as f:
        data = f.read()
    best = b''
    for i in range(struct.unpack_from('<H', data, 4)[0]):
        size, at = struct.unpack_from('<II', data, 6 + 16 * i + 8)
        image = data[at:at + size]
        if image[:4] == b'\x89PNG' and len(image) > len(best):
            best = image
    if not best:
        fail('%s holds no PNG picture' % ico)
    return best


def check_tree(app, release_files, forbidden):
    """No link out of the AppImage, and nothing this tool added has a folder of this computer in it (the release's own
    files had their port's audit)."""
    for p in files_of(app):
        if os.path.islink(p):
            if not os.path.exists(p) or not os.path.realpath(p).startswith(app + '/'):
                fail('%s links outside (%s)' % (p, os.readlink(p)))
            continue
        if p in release_files:
            continue
        with open(p, 'rb') as f:
            data = f.read()
        for folder in forbidden:
            if folder.encode() in data:
                fail('%s holds the folder %s' % (p, folder))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    for name in ('release', 'toolset', 'port', 'out'):
        ap.add_argument('--' + name, required=True)
    ap.add_argument('--sources', action='store_true', help='also <the AppImage>-sources.tar, which its licences ask for')
    args = ap.parse_args()
    release, toolset, out = (os.path.realpath(p) for p in (args.release, args.toolset, args.out))
    with open(args.port, encoding='utf-8') as f:
        port = json.load(f)
    m = re.fullmatch(re.escape(port['name']) + r'-(.+)-linux\.tar\.gz', os.path.basename(release))
    if not m:
        fail('%s is not a Linux release of %s' % (release, port['name']))
    env = os.path.join(toolset, 'env')
    work = os.path.join(out, 'work-appimage')
    shutil.rmtree(work, ignore_errors=True)
    app = os.path.join(work, 'AppDir')
    os.makedirs(app)
    with tarfile.open(release) as tf:
        tops = set(n.split('/', 1)[0] for n in tf.getnames())
        if len(tops) != 1:
            fail('%s has not one top folder: %s' % (release, sorted(tops)))
        epoch = max(int(i.mtime) for i in tf.getmembers())
        tf.extractall(app, **({'filter': 'data'} if hasattr(tarfile, 'data_filter') else {}))
    top = tops.pop()
    # The release's folder becomes the AppImage's top.
    os.rename(app, os.path.join(work, 'release'))
    os.rename(os.path.join(work, 'release', top), app)
    os.rmdir(os.path.join(work, 'release'))
    root = app
    for own in ('AppRun', '.DirIcon', '.appimage', port['name'] + '.desktop', port['name'] + '.png'):
        if os.path.lexists(os.path.join(root, own)):
            fail('the release has a file named %s, the AppImage\'s own' % own)
    if not os.path.isfile(os.path.join(root, 'recomplauncher.json')):
        log('  the release has no recomplauncher.json: RecompLauncher cannot set the game up from this AppImage')
    for need in (port['launcher'], port['icon'], 'source/release.ini', 'kit'):
        if not os.path.exists(os.path.join(root, need)):
            fail('the release has no %s' % need)
    release_files = set(files_of(app))

    log('[toolchain]')
    tools = os.path.join(root, 'kit', 'toolchain')
    os.makedirs(tools)
    filled = Toolset(env, tools)
    filled.fill()
    ffmpeg = os.path.join(root, 'kit', 'ffmpeg')
    own_ffmpeg = not os.path.isdir(ffmpeg)
    if not own_ffmpeg:
        log('  the release has its own kit/ffmpeg: kept')
    else:
        os.makedirs(os.path.join(ffmpeg, 'lib'))
        notices = os.path.join(root, 'LICENSES', 'ffmpeg')
        os.makedirs(notices, exist_ok=True)
        for lib in ('avcodec', 'avutil'):
            shutil.copytree(os.path.join(toolset, 'ffmpeg/include/lib' + lib), os.path.join(ffmpeg, 'include/lib' + lib))
            shutil.copy2(os.path.join(toolset, 'ffmpeg/lib/lib%s.a' % lib), os.path.join(ffmpeg, 'lib'))
        for n in ('COPYING.LGPLv2.1', 'LICENSE.md', 'SOURCE.txt'):
            shutil.copy2(os.path.join(toolset, 'ffmpeg', n), notices)
    packages = licences(env, filled.used, os.path.join(root, 'LICENSES', 'toolchain'))

    log('[AppImage]')
    names = {'NAME': port['name'], 'TITLE': port['title'], 'TOP': top, 'LAUNCHER': port['launcher'], 'PLAY': port['play']}

    def write(name, text, mode=0o644):
        for k, v in names.items():
            text = text.replace('@%s@' % k, v)
        with open(os.path.join(app, name), 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        os.chmod(os.path.join(app, name), mode)

    write('AppRun', APPRUN, 0o755)
    write(port['name'] + '.desktop', DESKTOP)
    with open(os.path.join(app, port['name'] + '.png'), 'wb') as f:
        f.write(icon_png(os.path.join(root, port['icon'])))
    os.symlink(port['name'] + '.png', os.path.join(app, '.DirIcon'))
    # What an unpacked folder came from: AppRun writes it last.
    with open(os.path.join(tools, '.id')) as f:
        write('.appimage', '%s\n%s\n%s' % (m.group(1), sha256(release), f.read()))
    home = os.path.expanduser('~')
    check_tree(app, release_files, [p for p in (home, out) if len(p) > 5 and p != '/root'])

    squash = os.path.join(work, 'app.squashfs')
    subprocess.run(['mksquashfs', app, squash, '-root-owned', '-noappend', '-comp', 'zstd', '-Xcompression-level', '19', '-b',
                    '256K', '-mkfs-time', str(epoch), '-all-time', str(epoch), '-no-progress', '-quiet'], check=True)
    result = os.path.join(out, '%s-%s-x86_64.AppImage' % (port['name'], m.group(1)))
    with open(result, 'wb') as f:
        for part in (os.path.join(toolset, 'runtime'), squash):
            with open(part, 'rb') as g:
                shutil.copyfileobj(g, f, 1 << 20)
    os.chmod(result, 0o755)
    digest = write_sha256(result)
    size = sum(os.lstat(p).st_size for p in files_of(app))
    shutil.rmtree(work)
    log('%s: %.0f MB (unpacked %.0f MB), SHA-256 %s' % (os.path.basename(result), os.path.getsize(result) / 1e6, size / 1e6, digest))
    if args.sources:
        write_sources(packages, toolset, own_ffmpeg, result + '-sources.tar')


if __name__ == '__main__':
    sys.exit(main())

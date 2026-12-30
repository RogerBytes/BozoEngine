#!/usr/bin/env bash
# toolset.sh <work folder>: what appimage.py packs beside a port's Linux release, made on any x86-64 Linux without root.
#
#   <work>/env       conda-forge's GCC, CMake, Ninja, Python and the development files SDL reads (packages.lock)
#   <work>/ffmpeg    FFmpeg, static, with only the MPEG-1/2 and IPU decoders the engine uses, LGPL
#   <work>/runtime   the AppImage project's static runtime
#
# The work folder's path is written into some of the programs: give one that names nobody (/var/tmp/bozo-appimage).
# Every download is checked against a SHA-256 kept here or in packages.lock. After the design and FFmpeg recipe of
# SylphiaWindy's VP2S_Recomp (MIT).
set -euo pipefail
[ $# -eq 1 ] || { echo "usage: $0 <work folder>" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1/downloads"
work=$(cd "$1" && pwd)

fetch() { # <file> <sha256> <url>
    if [ ! -f "$work/downloads/$1" ]; then
        curl -fsSL --retry 3 -o "$work/downloads/$1.part" "$3"
        mv "$work/downloads/$1.part" "$work/downloads/$1"
    fi
    echo "$2  $work/downloads/$1" | sha256sum -c --quiet - || { rm -f "$work/downloads/$1"; exit 1; }
}

micromamba_version=2.10.0-1
fetch "micromamba-$micromamba_version" 73ffc9f5294c552c6abf3c647a014e3076a19e6dccd01286302e923a1cba9d1d \
    "https://github.com/mamba-org/micromamba-releases/releases/download/$micromamba_version/micromamba-linux-64"
mkdir -p "$work/bin" # it refuses to run under another name
install -m 755 "$work/downloads/micromamba-$micromamba_version" "$work/bin/micromamba"
mamba() { MAMBA_ROOT_PREFIX="$work/mamba" "$work/bin/micromamba" --no-rc "$@"; }

wanted=$here/packages.lock
[ -f "$wanted" ] || wanted=$here/packages.txt
stamp=$(sha256sum "$wanted" | cut -d' ' -f1)
if [ "$(cat "$work/env/.bozo-packages" 2>/dev/null || true)" != "$stamp" ]; then
    rm -rf "$work/env" "$work/ffmpeg"
    if [ "$wanted" = "$here/packages.lock" ]; then
        mamba create -y -q -p "$work/env" --file "$here/packages.lock"
    else
        mamba create -y -q -p "$work/env" -c conda-forge --override-channels --file "$here/packages.txt"
        "$work/env/bin/python3" - "$work/env" > "$here/packages.lock" <<'PY'
import glob, json, sys
print('# Made by tools/appimage/toolset.sh from packages.txt.\n@EXPLICIT')
for path in sorted(glob.glob(sys.argv[1] + '/conda-meta/*.json')):
    m = json.load(open(path))
    print('%s#sha256:%s' % (m['url'], m['sha256']))
PY
        stamp=$(sha256sum "$here/packages.lock" | cut -d' ' -f1)
    fi
    echo "$stamp" > "$work/env/.bozo-packages"
fi

ffmpeg_version=9.0.2
ffmpeg_url=https://ffmpeg.org/releases/ffmpeg-$ffmpeg_version.tar.xz
ffmpeg_sha256=8c3850283eb25fa026482078a04051e0be17347b09ef81a0849bec15a96e002e
if [ ! -f "$work/ffmpeg/SOURCE.txt" ]; then
    fetch "ffmpeg-$ffmpeg_version.tar.xz" $ffmpeg_sha256 "$ffmpeg_url"
    rm -rf "$work/ffmpeg" "$work/ffmpeg-$ffmpeg_version"
    tar xJf "$work/downloads/ffmpeg-$ffmpeg_version.tar.xz" -C "$work"
    cd "$work/ffmpeg-$ffmpeg_version"
    tool=$work/env/bin/x86_64-conda-linux-gnu
    # A clean environment: nothing of this computer's (CFLAGS, a home folder) gets into the build.
    clean() { env -i PATH="$work/env/bin:/usr/bin:/bin" HOME=/var/tmp LC_ALL=C "$@"; }
    options=(--prefix="$work/ffmpeg" --cc="$tool-gcc" --ar="$tool-ar" --nm="$tool-nm" --ranlib="$tool-ranlib"
        --strip="$tool-strip" --enable-static --disable-shared --enable-pic --disable-everything --disable-autodetect
        --disable-programs --disable-doc --disable-network --disable-avdevice --disable-avformat --disable-avfilter
        --disable-swscale --disable-swresample --enable-decoder=mpeg2video,mpeg1video,ipu --enable-parser=mpegvideo,ipu
        --disable-debug --disable-x86asm)
    clean ./configure "${options[@]}" > configure.log 2>&1 || { tail -30 configure.log >&2; exit 1; }
    grep -q '^License: LGPL' configure.log || { echo "not an LGPL build" >&2; exit 1; }
    clean make -j "$(nproc)" > make.log 2>&1 || { tail -30 make.log >&2; exit 1; }
    clean make install > install.log 2>&1
    cp COPYING.LGPLv2.1 LICENSE.md "$work/ffmpeg/"
    printf 'FFmpeg %s, unchanged: %s\nSHA-256 %s\nconfigured: %s\n' $ffmpeg_version "$ffmpeg_url" $ffmpeg_sha256 \
        "${options[*]}" > "$work/ffmpeg/SOURCE.txt"
    cd "$work" && rm -rf "$work/ffmpeg-$ffmpeg_version"
fi

fetch runtime-x86_64-20251108 2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d \
    https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
cp "$work/downloads/runtime-x86_64-20251108" "$work/runtime"
echo "toolset ready: $work"

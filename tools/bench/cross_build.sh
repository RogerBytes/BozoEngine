#!/bin/bash
# (31/12, the build without the VM, decided 29/12) The bench's port built on the host, in a Docker container of the
# cross compiler to Windows (31/12: mingw-w64 GCC for the UCRT, cross/Dockerfile.cross, the port's own cross route
# cmake/mingw-cross.cmake; LLVM's MinGW gave other cycles, A942, and the port says Clang does not work), every processor
# used: the same Windows program the VM made (sc3.exe and its packs), from the same trees, no Wine.
# Run by build.py --docker, never by hand: /cross is the host's <bench>/cross (sources, builds, FFmpeg, output),
# /disc the disc image's folder (read only). Arguments: the disc image's file name in /disc.
#   /cross/src/game, /cross/src/engine   the two trees, brought up to date by build.py on the host
#   /cross/ffmpeg                        a static FFmpeg for Windows, built once (the build kit's own configuration)
#   /cross/build/tools                   the recompiler and the externals writer, built for this machine
#   /cross/build/game-gcc                    the game's cross build (CMake, Ninja)
#   /cross/out/SC3                       the game folder to install (sc3.exe, packs/, built_from.ini, sc3_build.json)
set -euo pipefail
ISO="/disc/$1"
JOBS=$(nproc)
GAME=/cross/src/game
ENGINE=/cross/src/engine
# (01/01/2027) BENCH=OFF (docker_windows_build.py): the game as it is played, without the bench's seam
BENCH=${BENCH:-ON}
cd /cross

# ---- FFmpeg 9.0.2, static for Windows: the build kit's configuration (scripts/make_build_kit.py FFMPEG_CONFIGURE), the
# cross compiler's tools in place of MSYS2's
FF_VERSION=9.0.2
FF_SHA256=8c3850283eb25fa026482078a04051e0be17347b09ef81a0849bec15a96e002e
# (31/12, Harry) the image's own FFmpeg and sources (cross/Dockerfile.deps) when it has them: nothing built or
# downloaded here
FFW=/cross/ffmpeg-gcc; FFH=/cross/ffmpeg-host; FETCH=()
if [ -n "${BENCH_IMAGE_DEPS:-}" ]; then
    FFW=/opt/ffmpeg-win; FFH=/opt/ffmpeg-host
    FETCH=(-DFETCHCONTENT_SOURCE_DIR_SDL3=/opt/src/sdl3 -DFETCHCONTENT_SOURCE_DIR_IMGUI=/opt/src/imgui
           -DFETCHCONTENT_SOURCE_DIR_WYRMYON=/opt/src/wyrmyon -DFETCHCONTENT_FULLY_DISCONNECTED=ON)
    echo "FFmpeg, SDL3, ImGui and wyrmyon: the image's"
    # (31/12, Harry; B017: the texture pack 13 times quicker, the same bytes) PyPy for the port's build scripts (the
    # packs, the engine overlay), checked below: each pack compared with the one before when it was made again
    # (01/01) the image's PyPy is the release the engine pins: given to it (BOZO_PYPY_DIR), it makes it the port's Python
    if [ -x /opt/pypy/bin/pypy3 ]; then
        FETCH+=(-DBOZO_PYPY_DIR=/opt/pypy)
        echo "the build scripts: $(/opt/pypy/bin/pypy3 --version 2>&1 | tail -1)"
    fi
fi
if [ -z "${BENCH_IMAGE_DEPS:-}" ] && [ ! -f /cross/ffmpeg-gcc/lib/libavcodec.a ]; then
    echo "FFmpeg $FF_VERSION for Windows: built once ($JOBS jobs)"
    mkdir -p /cross/work
    tarball=/cross/work/ffmpeg-$FF_VERSION.tar.xz
    if [ ! -f "$tarball" ]; then
        curl -sSfL -o "$tarball" "https://ffmpeg.org/releases/ffmpeg-$FF_VERSION.tar.xz" ||
            curl -sSfL -o "$tarball" "https://github.com/TheBozos/TMB_Recomp/releases/download/build-deps/ffmpeg-$FF_VERSION.tar.xz"
    fi
    echo "$FF_SHA256  $tarball" | sha256sum -c -
    rm -rf /cross/work/ffmpeg-$FF_VERSION
    tar -xf "$tarball" -C /cross/work
    (cd /cross/work/ffmpeg-$FF_VERSION &&
        ./configure --prefix=/cross/ffmpeg-gcc --arch=x86_64 --target-os=mingw32 --enable-cross-compile \
            --cross-prefix="$MINGW_ROOT/bin/x86_64-w64-mingw32-" --pkg-config=false \
            --enable-static --disable-shared --disable-programs --disable-doc --disable-debug \
            --disable-everything --disable-autodetect --disable-network --disable-avdevice --disable-avfilter \
            --enable-avcodec --enable-avutil --enable-avformat --enable-swresample --enable-swscale \
            --enable-decoder=mpeg1video --enable-decoder=mpeg2video --enable-decoder=adpcm_adx \
            --enable-parser=mpegvideo --enable-parser=adx --enable-parser=ac3 \
            --enable-demuxer=mpegps --enable-demuxer=mpegvideo --enable-demuxer=adx --enable-demuxer=ac3 \
            --enable-decoder=h264 --enable-parser=h264 --enable-demuxer=mov \
            --enable-w32threads --disable-x86asm > /cross/work/ffmpeg-configure.log 2>&1 &&
        grep -q "^License: LGPL" /cross/work/ffmpeg-configure.log &&
        make -j"$JOBS" > /cross/work/ffmpeg-make.log 2>&1 && make install > /cross/work/ffmpeg-install.log 2>&1) ||
        { tail -30 /cross/work/ffmpeg-*.log; exit 1; }
fi

# ---- the same FFmpeg for this machine (A932: the externals writer built without FFmpeg leaves libmpeg's functions out
# of the externals, the generated code then calls the game's own sceMpeg* where the VM's build calls the engine's: the
# boot's first vsync 2 cycles later, a disc read 4.2 M IOP cycles later)
if [ -z "${BENCH_IMAGE_DEPS:-}" ] && [ ! -f /cross/ffmpeg-host/lib/libavcodec.a ]; then
    echo "FFmpeg $FF_VERSION for this machine: built once ($JOBS jobs)"
    rm -rf /cross/work/ffmpeg-host-$FF_VERSION && mkdir -p /cross/work/ffmpeg-host-$FF_VERSION
    tar -xf /cross/work/ffmpeg-$FF_VERSION.tar.xz -C /cross/work/ffmpeg-host-$FF_VERSION --strip-components=1
    (cd /cross/work/ffmpeg-host-$FF_VERSION &&
        ./configure --prefix=/cross/ffmpeg-host --cc=gcc --cxx=g++ --pkg-config=false \
            --enable-static --disable-shared --disable-programs --disable-doc --disable-debug \
            --disable-everything --disable-autodetect --disable-network --disable-avdevice --disable-avfilter \
            --enable-avcodec --enable-avutil --enable-avformat --enable-swresample --enable-swscale \
            --enable-decoder=mpeg1video --enable-decoder=mpeg2video --enable-decoder=adpcm_adx \
            --enable-parser=mpegvideo --enable-parser=adx --enable-parser=ac3 \
            --enable-demuxer=mpegps --enable-demuxer=mpegvideo --enable-demuxer=adx --enable-demuxer=ac3 \
            --enable-decoder=h264 --enable-parser=h264 --enable-demuxer=mov \
            --enable-pthreads --disable-x86asm > /cross/work/ffmpeg-host-configure.log 2>&1 &&
        make -j"$JOBS" > /cross/work/ffmpeg-host-make.log 2>&1 && make install > /cross/work/ffmpeg-host-install.log 2>&1) ||
        { tail -30 /cross/work/ffmpeg-host-*.log; exit 1; }
fi

# (01/01, B035: the tools' CMake cache kept the FFmpeg the last image built on the host, deleted since) another image:
# the CMake caches made again (what each build found), the objects and the packs kept
mkdir -p /cross/build
if [ "$(cat /cross/build/image.txt 2>/dev/null)" != "${BENCH_IMAGE:-}" ]; then
    echo "another build image (${BENCH_IMAGE:-?}): the CMake caches made again"
    rm -f /cross/build/tools/CMakeCache.txt /cross/build/game-gcc/CMakeCache.txt
    echo "${BENCH_IMAGE:-}" > /cross/build/image.txt
fi

# ---- the recompiler and the externals writer, for this machine (the cross build's SC3_HOST_TOOLS)
echo "tools: bozo-recomp, bozo-externals ($JOBS jobs)"
cmake -S "$ENGINE" -B /cross/build/tools -G Ninja -DCMAKE_BUILD_TYPE=Release -DBOZO_BUILD_TOOLS=OFF -DBUILD_TESTING=OFF \
    -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DBOZO_FFMPEG_ROOT="$FFH" "${FETCH[@]}" > /cross/build/tools-configure.log 2>&1
grep -q "FFmpeg found" /cross/build/tools-configure.log || { echo "the tools' FFmpeg not found"; tail -20 /cross/build/tools-configure.log; exit 1; }
cmake --build /cross/build/tools --target bozo-recomp bozo-externals -j"$JOBS" > /cross/build/tools-build.log 2>&1
mkdir -p /cross/build/host-tools
cp -p /cross/build/tools/recompiler/bozo-recomp /cross/build/tools/tools/externals/bozo-externals /cross/build/host-tools/

# ---- the disc's files the build reads: the boot ELF, ROOT.OLK, the three sound modules (as sc3_build.py's extract)
DISC=/cross/build/disc
mkdir -p "$DISC/IRX"
python3 - "$ISO" "$DISC" "$ENGINE" <<'PY'
import os, sys
iso, out, engine = sys.argv[1:4]
sys.path.insert(0, os.path.join(engine, 'tools', 'native_pack'))
import ps2_disc
want = {'SCES_533.12', 'ROOT.OLK', 'IRX/CRI_ADXI.IRX', 'IRX/NUSOUND.IRX', 'IRX/SDRDRV.IRX'}
disc = ps2_disc.Disc(iso)
try:
    for e in disc.entries():
        rel = e.path.replace('\\', '/').split(';')[0]
        if e.is_dir or rel.upper() not in want:
            continue
        dest = os.path.join(out, rel.upper())
        if os.path.isfile(dest) and os.path.getsize(dest) == e.size:
            continue
        with open(dest + '.part', 'wb') as f:
            for chunk in disc.image.read_extent(e.lba, e.size):
                f.write(chunk)
        os.replace(dest + '.part', dest)
        print(f'  {rel}: {e.size} bytes')
finally:
    disc.close()
missing = [w for w in want if not os.path.isfile(os.path.join(out, w))]
if missing:
    raise SystemExit(f'not on the disc: {missing}')
PY

# ---- the game, cross built (the VM's configuration: sc3_build.py configure, the bench's)
echo "the game ($JOBS jobs; $("$MINGW_ROOT/bin/x86_64-w64-mingw32-g++" --version | head -1))"
cmake -S "$GAME" -B /cross/build/game-gcc -G Ninja -DCMAKE_BUILD_TYPE=Release \
    --toolchain "$GAME/cmake/mingw-cross.cmake" \
    -DBOZO_ENGINE_DIR="$ENGINE" -DSC3_HOST_TOOLS=/cross/build/host-tools \
    -DSC3_WINDOW=ON -DSC3_NATIVE_SOUND=ON -DSC3_INPUT_ASSIST=ON \
    -DSC3_ELF="$DISC/SCES_533.12" -DSC3_DISC_DIR="$DISC" -DSC3_IRX_DIR="$DISC/IRX" -DSC3_ISO= \
    -DBOZO_BUILD_TOOLS=OFF -DBUILD_TESTING=OFF -DSC3_GUI_SUBSYSTEM=ON -DBOZO_BENCH="$BENCH" \
    -DPython3_EXECUTABLE="$(command -v python3)" -DBOZO_FFMPEG_ROOT="$FFW" "${FETCH[@]}" > /cross/build/game-gcc-configure.log 2>&1 ||
    { tail -40 /cross/build/game-gcc-configure.log; exit 1; }
# the packs' digests before the build, compared after it (a pack made again by another interpreter must be the same)
PACKS=/cross/build/game-gcc/packs
before=$( (cd "$PACKS" 2>/dev/null && sha256sum *.pack *.keys *.leaves 2>/dev/null) || true)
started=$(date +%s)
# (31/12, B016: the queue stopped the build as stalled, the texture pack 24 minutes without a line) a line every 4 minutes
( while sleep 240; do echo "  still building ($(date +%H:%M); the packs take the longest)"; done ) &
keepalive=$!
trap 'kill $keepalive 2>/dev/null' EXIT
cmake --build /cross/build/game-gcc --target sc3 sc3_packs -j"$JOBS" > /cross/build/game-gcc-build.log 2>&1 ||
    { grep -m20 -E "error|Error" /cross/build/game-gcc-build.log; tail -20 /cross/build/game-gcc-build.log; exit 1; }

echo "the game and its packs built in $(( ($(date +%s) - started) / 60 )) min $(( ($(date +%s) - started) % 60 )) s"
after=$(cd "$PACKS" && sha256sum *.pack *.keys *.leaves 2>/dev/null)
while read -r sum name; do
    old=$(printf '%s\n' "$before" | awk -v n="$name" '$2 == n {print $1}')
    if [ "$(stat -c %Y "$PACKS/$name")" -lt "$started" ]; then echo "  pack $name: not made again"; continue; fi
    if [ -z "$old" ]; then echo "  pack $name: new"
    elif [ "$old" = "$sum" ]; then echo "  pack $name: the same bytes as before"
    else echo "  pack $name: APART from the one before"; fi
done <<< "$after"

# ---- the game folder: sc3.exe (debug information left out, as the VM's), the packs, the build's stamps
OUT=/cross/out/SC3
mkdir -p "$OUT/packs"
"$MINGW_ROOT/bin/x86_64-w64-mingw32-strip" --strip-debug -o "$OUT/sc3.exe.part" /cross/build/game-gcc/sc3.exe
mv "$OUT/sc3.exe.part" "$OUT/sc3.exe"
for p in sc3_textures.pack sc3_textures.keys sc3_meshes.pack sc3_meshes.leaves sc3_2d.pack sc3_2d.leaves sc3_2d_textures.pack; do
    if ! cmp -s "/cross/build/game-gcc/packs/$p" "$OUT/packs/$p"; then cp -p "/cross/build/game-gcc/packs/$p" "$OUT/packs/$p"; fi
done
commit=$(git -C "$GAME" rev-parse HEAD 2>/dev/null || echo "${GAME_COMMIT:-unknown}")
engine_commit=$(git -C "$ENGINE" rev-parse HEAD 2>/dev/null || echo "${ENGINE_COMMIT:-unknown}")
for f in built_from.ini built_dev.ini; do
    printf '# The SoulCaliburIII_Recomp code this game folder was built from (the Docker build for Windows).\nversion = dev\ncommit = %s\nengine_commit = %s\n' \
        "$commit" "$engine_commit" > "$OUT/$f"
done
printf '{\n "built": "%s",\n "engine": "BozoEngine",\n "build_type": "Release",\n "debug_info": "no",\n "toolchain": "docker %s",\n "exe": "sc3.exe",\n "files": [\n  "sc3.exe"\n ]\n}' \
    "$(date '+%Y-%m-%d %H:%M:%S')" "$("$MINGW_ROOT/bin/x86_64-w64-mingw32-g++" --version | head -1)" > "$OUT/sc3_build.json"
echo "built: $OUT ($(du -h "$OUT/sc3.exe" | cut -f1))"

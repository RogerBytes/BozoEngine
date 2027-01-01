#!/bin/bash
# Run by docker_windows_build.py inside the Windows build image, never by hand. The engine's part of a port's Windows
# build on Linux, the same for every port, with nothing written for a port: the engine's host tools (the recompiler
# and the externals writer, built for this machine, as a cross build needs them), then port_build.py, which finds
# what the port needs by reading its CMake files and the disc.
#
#   /engine   the BozoEngine tree           /source   the port's tree
#   /work     the build's folder, kept between builds (the disc's files, objects, packs, CMake caches)
#   /disc     the folder of the disc image (read only), its file name in BOZO_DISC
set -euo pipefail
export BOZO_ENGINE_DIR=/engine BOZO_SOURCE=/source BOZO_WORK=/work BOZO_OUT=/work/out
export BOZO_JOBS=$(nproc)
export BOZO_FFMPEG_ROOT=/opt/ffmpeg-win
export BOZO_HOST_TOOLS=/work/host-tools
FETCH="-DFETCHCONTENT_SOURCE_DIR_SDL3=/opt/src/sdl3 -DFETCHCONTENT_SOURCE_DIR_IMGUI=/opt/src/imgui"
FETCH="$FETCH -DFETCHCONTENT_SOURCE_DIR_WYRMYON=/opt/src/wyrmyon -DFETCHCONTENT_FULLY_DISCONNECTED=ON"
if [ -x /opt/pypy/bin/pypy3 ]; then
    FETCH="$FETCH -DBOZO_PYPY_DIR=/opt/pypy"
fi
export BOZO_FETCH_ARGS="$FETCH"
export BOZO_CMAKE_ARGS="${BOZO_CMAKE_ARGS:-}"   # the caller's own CMake arguments (--cmake-arg)
mkdir -p /work /work/out "$BOZO_HOST_TOOLS"

# another image: the CMake caches made again (what each build found), the objects and the packs kept
if [ "$(cat /work/image.txt 2>/dev/null)" != "${BOZO_IMAGE:-}" ]; then
    [ ! -f /work/image.txt ] || echo "another build image (${BOZO_IMAGE:-?}): the CMake caches made again"
    find /work -maxdepth 2 -name CMakeCache.txt -delete
    echo "${BOZO_IMAGE:-}" > /work/image.txt
fi

# a line every 4 minutes during the long steps (a caller watching for silence)
( while sleep 240; do echo "  still building ($(date +%H:%M))"; done ) &
keepalive=$!
trap 'kill $keepalive 2>/dev/null' EXIT

echo "the engine's host tools: bozo-recomp, bozo-externals ($BOZO_JOBS jobs)"
# shellcheck disable=SC2086
cmake -S /engine -B /work/tools -G Ninja -DCMAKE_BUILD_TYPE=Release -DBOZO_BUILD_TOOLS=OFF -DBUILD_TESTING=OFF \
    -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DBOZO_FFMPEG_ROOT=/opt/ffmpeg-host $FETCH \
    > /work/tools-configure.log 2>&1 || { tail -30 /work/tools-configure.log; exit 1; }
grep -q "FFmpeg found" /work/tools-configure.log || { echo "the host tools' FFmpeg not found"; tail -20 /work/tools-configure.log; exit 1; }
cmake --build /work/tools --target bozo-recomp bozo-externals -j"$BOZO_JOBS" > /work/tools-build.log 2>&1 ||
    { tail -30 /work/tools-build.log; exit 1; }
cp -p /work/tools/recompiler/bozo-recomp /work/tools/tools/externals/bozo-externals "$BOZO_HOST_TOOLS/"

echo "the port ($("$MINGW_ROOT/bin/x86_64-w64-mingw32-g++" --version | head -1))"
started=$(date +%s)
python3 /bozo-windows-build/port_build.py
echo "the port built in $(( ($(date +%s) - started) / 60 )) min $(( ($(date +%s) - started) % 60 )) s: $BOZO_OUT"

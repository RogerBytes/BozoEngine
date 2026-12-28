#!/usr/bin/env bash
# compiled.sh <BozoEngine-<version>.tar.gz> <work folder> <out .tar.gz>: compiled/<platform>/ of a release
# (docs/compiled-libraries.md) for this machine's platform, made from the release's own source archive; then the
# engine's tests, built with them. The work folder must not exist.
set -euo pipefail
[ $# -eq 3 ] || { echo "usage: $0 <source archive> <work folder> <out archive>" >&2; exit 2; }
[ ! -e "$2" ] || { echo "$2 exists" >&2; exit 2; }
archive=$(realpath "$1") out=$(realpath -m "$3")
mkdir -p "$2/make" "$2/use"
work=$(realpath "$2")
tar -xzf "$archive" -C "$work/make"
tar -xzf "$archive" -C "$work/use"
name=$(ls "$work/make")
jobs=${JOBS:-$(nproc)}

echo "== compiled libraries"
cmake -S "$work/make/$name" -B "$work/make/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBOZO_MAKE_COMPILED=ON \
  -DBOZO_APP=ON -DBOZO_PS1=ON -DBOZO_BUILD_TOOLS=OFF -DBUILD_TESTING=OFF -DBOZO_INVITES=OFF \
  -DBOZO_FFMPEG_ROOT="$work/none" | tee "$work/configure.log"
if [ "$(uname -s)" = Linux ]; then
  # SDL3 leaves out, without a word of failure, what the machine has no headers of.
  for part in SDL_VIDEO_DRIVER_X11 SDL_VIDEO_DRIVER_WAYLAND SDL_AUDIO_DRIVER_PIPEWIRE SDL_AUDIO_DRIVER_PULSEAUDIO \
      SDL_AUDIO_DRIVER_ALSA SDL_INPUT_LINUXEV HAVE_LIBUDEV_H HAVE_DBUS_DBUS_H; do
    grep -rqE "^#define $part 1" "$work/make/build/_deps/sdl3-build" ||
      { [ -n "${SDL_PARTS_OPTIONAL:-}" ] && echo "SDL3 without $part"; } || { echo "SDL3 has no $part" >&2; exit 1; }
  done
fi
cmake --build "$work/make/build" --target bozo-compiled -j "$jobs"

echo "== the tests, on them"
cp -r "$work/make/build/compiled" "$work/use/$name/"
cmake -S "$work/use/$name" -B "$work/use/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBOZO_APP=ON -DBOZO_PS1=ON |
  tee "$work/use.log"
grep -q "as the release compiled them" "$work/use.log" || { echo "the compiled libraries were not taken" >&2; exit 1; }
cmake --build "$work/use/build" -j "$jobs"
# CTEST_ARGS="-LE gpu" on a machine without a graphics card.
# shellcheck disable=SC2086
ctest --test-dir "$work/use/build" --output-on-failure ${CTEST_ARGS:-}

echo "== a port that gives one of the engine's targets options has that one compiled"
mkdir -p "$work/late"
cat > "$work/late/CMakeLists.txt" <<END
cmake_minimum_required(VERSION 3.20)
project(late CXX)
add_subdirectory("$(cd "$work/use/$name" && (pwd -W 2>/dev/null || pwd))" bozo)
target_compile_options(bozo_audio PRIVATE -O2)
END
cmake -S "$work/late" -B "$work/late/build" -G Ninja -DCMAKE_BUILD_TYPE=Release | tee "$work/late.log"
grep -q "as the release compiled them" "$work/late.log"
grep -q "compiling bozo_audio (this project" "$work/late.log"
[ "$(grep -c "BozoEngine: compiling" "$work/late.log")" = 1 ]
cmake --build "$work/late/build" --target bozo_audio -j "$jobs"
grep -qE "^build .*bozo_audio.dir/.*: CXX_COMPILER" "$work/late/build/build.ninja"
if grep -qE "^build .*bozo_runtime_core.dir/.*: CXX_COMPILER" "$work/late/build/build.ninja"; then
  echo "bozo_runtime_core is compiled too" >&2; exit 1
fi

mkdir -p "$(dirname "$out")"
tar -czf "$out" -C "$work/make/build" compiled
ls -l "$out"

# docker-windows-build

A port's Windows game built on Linux, with no Windows machine: Docker, Git and Python 3.11 are all it needs.

    python3 <BozoEngine>/tools/docker-windows-build/docker_windows_build.py --source <port> --disc <game.iso> --out <folder>

- **The image** (`ghcr.io/thebozos/bozo-windows-build`, published by `.github/workflows/windows-build-image.yml`):
  `Dockerfile.toolchain` builds GCC, binutils and mingw-w64 at the versions `tools/release/toolchain.sha256` pins
  (MSYS2's UCRT64 packages, configured as MSYS2 configures its GCC); `Dockerfile.deps` adds FFmpeg (the TMB build kit's
  static build and configuration, for Windows and for Linux), SDL3, Dear ImGui, wyrmyon and PyPy at the engine's pins,
  and the licences and exact sources of all of it (`/opt/sources`). The tool pulls it; it is built locally only when
  it is not published. Before each build, its versions are checked against the engine's pins.
- **The engine's part** (`inside.sh`), the same for every port: the engine's host tools (`bozo-recomp`,
  `bozo-externals`) built for the container, then the port's recipe run with the image's pieces.
- **The port's part**: its `scripts/docker_windows_build.sh` (or `--recipe`), which configures and builds the game and
  puts its folder in `$BOZO_OUT`. `inside.sh` lists what it is given (`BOZO_ENGINE_DIR`, `BOZO_SOURCE`, `BOZO_WORK`,
  `BOZO_OUT`, `BOZO_DISC`, `BOZO_HOST_TOOLS`, `BOZO_FFMPEG_ROOT`, `BOZO_FETCH_ARGS`, `BOZO_CMAKE_ARGS`, `MINGW_ROOT`).

The build's folder (`~/.cache/docker-windows-build/<port>`, or `--work`) is kept between builds: the next one does only
what changed. `--out` receives the files that differ; nothing else there is touched. On Windows, a port's own kit
builds natively.

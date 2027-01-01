# docker-windows-build

A port's Windows game built on Linux, with no Windows machine: Docker, Git and Python 3.11 are all it needs.

    python3 <BozoEngine>/tools/docker-windows-build/docker_windows_build.py --source <port> --disc <game.iso> --out <folder>

- **The image** (`ghcr.io/thebozos/bozo-windows-build`, published by `.github/workflows/windows-build-image.yml`):
  `Dockerfile.toolchain` builds GCC, binutils and mingw-w64 (MSYS2's UCRT64 packages, configured as MSYS2 configures
  its GCC); `Dockerfile.deps` adds FFmpeg (the TMB build kit's static build and configuration, for Windows and for
  Linux), SDL3, Dear ImGui, wyrmyon and PyPy, and the licences and exact sources of all of it (`/opt/sources`).
  **No version is written in them:** `pins.py` reads each one where the engine already pins it
  (`tools/release/toolchain.sha256`, `runtime/CMakeLists.txt`, `cmake/build_python.cmake`) and makes the image's tag
  from them, and the workflow runs whenever one of those files changes: the image follows the engine by itself. The
  tool pulls the image for its engine's versions; it is built locally only when it is not published.
- **Nothing written for a port.** The engine's part (`inside.sh`) builds the engine's host tools (`bozo-recomp`,
  `bozo-externals`) for the container. Then `port_build.py` finds what the port needs: it extracts the disc and takes
  the boot program `SYSTEM.CNF` names, reads the port's CMake files for the cache variables it declares, each found by its name or,
  when a port names it otherwise, by its type and description (the disc's program gets the boot program, the host
  tools' folder the host tools, the option for no console window is set ON; everything else keeps the port's
  defaults; `--cmake-arg` adds or overrides any), builds the port's default targets and its packs' targets, and puts the game folder together
  (the programs, the packs, the files the game reads next to itself, `built_from.ini`). When it cannot find something,
  it says what and stops.

The build's folder (`~/.cache/docker-windows-build/<port>`, or `--work`) is kept between builds: the next one does only
what changed. `--out` receives the files that differ; nothing else there is touched. On Windows, a port's own kit
builds natively.

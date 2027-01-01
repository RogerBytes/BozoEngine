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

**What is checked.** Everything the image downloads is pinned: SDL3, Dear ImGui, wyrmyon, PyPy and FFmpeg by their
SHA-256 (the engine's own pins, FFmpeg's in `Dockerfile.deps`); GCC's and binutils's archives by the SHA-256 in
`sources.sha256` (MSYS2's, from the PKGBUILD of the package `toolchain.sha256` pins, whose build checks GNU's
signature); mingw-w64 by its full commit; Debian by its image digest, and its packages from `snapshot.debian.org` at a
fixed date. When the engine moves to a new GCC, binutils or mingw-w64, `pins.py` stops until `sources.sha256` has their
lines: `python3 pins.py --sources` prints them (from MSYS2's PKGBUILD of that version, in its history when MSYS2 has
moved on). `windows-build-image-check.yml` checks a change before it is merged: on a push to a branch (never master),
a job of its own adds the missing lines and commits them, the token given to the final push alone (through git's
environment); a commit pushed that way starts no other workflow, so a maintainer re-runs CI on it, and the contributor
pulls it before pushing again; a second job, read only, checks that commit (or the pull request) against MSYS2 and mingw-w64,
fails on any version it could not check, and builds both images (nothing published). The image is published only from
master (`windows-build-image.yml`, a manual run too).

**The published image.** `ghcr.io/thebozos/bozo-windows-build` must be public (a new package on ghcr.io is private:
every pull would fail and each user would build the image, GCC included). The tool pulls an image by its digest when
`digests.txt` has its tag (the publishing workflow's summary gives the lines, the toolchain's and the image's), by its
tag otherwise, and says which; a pull that fails says docker's reason (a private package, a tag not published, a digest
the registry does not hold). `--registry` or `BOZO_WINDOWS_BUILD_REGISTRY` points it at another registry, and the tool
says so: the image there is then trusted as this one would be (it runs with the port's sources, the disc and the
build's output); use only a registry you control, and pin its digests in `digests.txt` the same way. The build itself
runs with no network (every source is in the image); `--network` gives it one, for a port whose build must fetch. It
sees the ISO file alone (read only), never its folder, and of what it builds only regular files are installed into
`--out`: a link it made is never followed, and is said. The images carry `org.opencontainers.image.source`, which
links the published package to the repository.

**The disc.** `port_build.py` reads it with the engine's `tools/native_pack/ps2_disc.py` (ISO 9660, its directory
records only) and writes each file only inside the build's `disc/` folder: a name with `..`, `.`, an empty part, a
drive (`:`) or a NUL, or one that would land outside `disc/`, stops the build.

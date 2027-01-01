<img src="docs/branding/bozoengine_banner.png" alt="BozoEngine" width="100%">

# BozoEngine

The Bozos' own toolchain for native PC ports of PlayStation 2 games: a static recompiler for the game's EE code, and a
runtime that answers the game's calls with native PC code. **No PS2 hardware at any level**: no GS, no VU, no VIF/GIF,
no DMA controller, no IOP machine backend, no SPU2. What the game draws goes to a native renderer; what it plays goes to a native
mixer; what it reads, saves and polls comes from native implementations of the libraries it calls.

To see which games run on it and how far along they are, go to [RecompWatcher](https://thebozos.github.io/RecompWatcher/).
The engine's own plan is in [docs/PLAN.md](docs/PLAN.md).

Ports can also statically compile disc libraries into native C++ and bind their SDK imports to reusable host services.
This has no interpreter or device fallback; see [native library and port services](docs/native-irx.md).

## What a port gets

A port built on the engine is a PC game on Windows and Linux. With the real-time layer (`BOZO_APP`), it gets these
without writing them:

- **A window** (SDL3, OpenGL 3.3): windowed, full screen or borderless, any size; widescreen where the port supports it.
- **Picture options** (the settings window, F2, Video tab, saved in `video.ini`):
  - render scale (the 3D drawn larger and averaged down) and MSAA anti-aliasing;
  - texture smoothing (trilinear, anisotropic), or pixelated textures (the 3D unfiltered);
  - [texture upscaling](docs/texture-upscale.md) (2x, 4x) and the player's own
    [texture packs](docs/texture-replace.md) (PNG or BC7 DDS files drawn instead of the game's textures, made from the
    texture dump's files: `PS2X_TEXTURE_DUMP=1`);
  - the frame rate: the game's, the monitor's, a set rate or unlimited (as many as the PC draws, without vsync),
    above the game's with the frames between interpolated.
- **A settings window made for a controller** (F2, or the gamepad's middle button): the game dimmed behind a panel,
  its sections on the left (LB / RB step through them; the D-pad moves through the list, Right into a section, Left
  back from its leftmost setting, the right stick scrolls a long one), each setting a row saying what it does, switches
  and side by side choices instead of drop-down lists; `PS2X_UI_FONT` picks its font (the system's interface font by default).
  With the mouse it is dragged by any empty part and resized by its edges, and stays so; the Video tab's "This window"
  sets how dark the game gets behind it (0: not at all) and puts it all back, once or at each opening.
  `bozo-panel-preview` (`tests/app/panel_preview.cpp`) draws it without a game, as a PNG.
- **Play:** controls and gamepads rebound in the Controls tab, the controller's and the keyboard and mouse's apart
  (gamepad buttons named as the controller labels them),
  multitap, fast forward, pause in the background, and Quit game in the settings window for a controller-only player.
- **[RecompLauncher](https://recomplauncher.com):** started from its Big Picture mode, a game set to windowed opens
  borderless full screen; the controller it reports names the buttons; the log says it started the game
  (`bozo/app/recomp_launcher.h`, which a port's own launcher can read to start the game at once and skip its updates).
- **[Online co-op](docs/netplay.md):** two players, one game each, over UDP; lockstep, off until a player starts a session.
- **[Save states](docs/save-states.md):** F5 saves, F7 loads, F6 picks a slot, F2's Save states tab deletes one (asked
  first); a state loads in a new process too.
- **The player's files in one folder** (`bozo::app::userDirectory`: memory cards, states, settings, logs): the system's
  for the user, or anywhere: a `portable.txt` beside the game keeps them in `user` next to it, or in the folder it
  names; `PS2X_USER_DIR` and a port's own option (`setUserDirectory`) too. One that cannot be written in is passed over.
- **Memory cards:** saves imported from or exported to a PS2 memory card file (`.ps2`, PCSX2's), in F2's Memory
  cards tab (`Game::memoryCards`; [libraries.md section 7.1](docs/specs/libraries.md)).
- **Tools:** a frame rate counter (F3); a sampling profiler (F2, Profiler tab); ReShade's effects under the HUD
  (Windows); a Debug tab (F2) switching the measures while the game runs (frame times, the sound queue, the latency
  from a press to its picture), listing the textures a pack lacks, showing the mixer's level and the processor's name;
  `BOZO_WATCH=<address>[,...]` logs the bytes at an address at each frame that changes them. A port adds its rows to
  that tab with `ui::registerDebugOptions`.
- **Its own tabs** beside Controls and Video (`bozo/app/settings_tabs.h`): cheats, a port's own options, drawn with
  the window's rows (`ui::toggleRow`, `ui::choiceRow`, `ui::sliderRow`, `ui::beginRow` / `ui::endRow`) to look like it.
- **Hooks for mods** (`bozo/app/observe.h`), a screen reader's say: the engine's own actions as they happen (each
  notice, the settings window opened or closed, F3, the window mode, fast forward, pause, the captures), the settings
  window's focused control (its section, heading, label, value and description; a tab's own ImGui widget reports
  its with `ui::reportFocus`), and filters that change the pads before the game reads them.
- **Its saves, settings and logs** in a user folder (`%APPDATA%\<port>`, `~/.local/share/<port>`), with a crash
  report (Windows) and message boxes instead of a silent exit.

## Building

CMake 3.20 or newer, Ninja, and a C++20 GCC: MinGW-w64's UCRT64 (MSYS2) on Windows, the system's on Linux. Movies
need FFmpeg's `libavcodec` and `libavutil` (`BOZO_FFMPEG_ROOT`, or pkg-config); SDL3 and Dear ImGui are fetched and built
static. A port usually builds the engine as part of itself (see Releases below); on its own:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBOZO_APP=ON
cmake --build build
ctest --test-dir build
```

`BOZO_APP=OFF` (the default) builds what needs no window: the recompiler, the runtime headless, the checkers. The
checkers (`bozo-run`, `bozo-replay`) need zlib; `-DBOZO_BUILD_TOOLS=OFF` leaves them out.
`tools/bench_lock.sh` shares one machine between game runs, builds and benchmarks.

A port runs its build scripts (its packs: pure Python on the standard library) as build steps made with
`bozo_add_build_script(OUTPUT <files> SCRIPT <script.py> [ARGS ...] [DEPENDS ...] [COMMENT ...])`
(`cmake/build_python.cmake`), not with Python itself: the engine runs them with PyPy by default, a pinned release fetched
on the first configure as SDL3 is (`-DBOZO_PYPY_DIR=<folder>`: one already there, a build kit's), else an installed
`pypy3`, else the build's Python 3, with `BOZO_ENGINE_TOOLS` naming its `tools/`. The packs come out the same byte for
byte, several times quicker (SC3's packs on Windows: 17 minutes with CPython, under 3 with PyPy).
`-DBOZO_BUILD_PYTHON=<interpreter>` names one; `-DBOZO_PYPY=OFF` keeps Python 3. The fetch is said on the configure's
output (what, how big, how to turn it off), and `-DBOZO_PYPY_URL=<url>` fetches the same archive from elsewhere (a mirror,
a `file://` copy), by CMake's download then the system's curl when it fails (`-DBOZO_PYPY_FETCH=curl`: curl only);
any archive whose SHA-256 is not the pinned one is refused, Python 3 then taken. The port's own
`find_package(Python3)` after `add_subdirectory(BozoEngine)` gets the same PyPy, unless the user or the port chose:
`Python3_EXECUTABLE` (`-DPython3_EXECUTABLE=<path>`, the port's presets, or a variable the port sets before
`add_subdirectory(BozoEngine)`), `Python3_ROOT_DIR` or `Python3_ROOT` (variable or environment),
`Python3_FIND_IMPLEMENTATIONS`, `Python3_FIND_STRATEGY`, `Python3_FIND_VIRTUALENV`, or an active virtual or conda
environment; that choice is never replaced.
Turning PyPy off later (`-DBOZO_PYPY=OFF`, `-DBOZO_BUILD_PYTHON=OFF` or another interpreter) in a build folder already
configured takes the engine's entries back from the cache in that same configure: the engine's scripts and the port
find their own Python 3 again. (One case CMake cannot tell apart: `-DPython3_EXECUTABLE=` naming the very PyPy the engine
had put there is taken back with it when PyPy is turned off; to keep PyPy for the port, leave `BOZO_PYPY` on.) A failed fetch (no
network) is tried again at the next configure, announced only the first time.
The test `build_python_same_bytes` runs a pack-like script (zlib, struct, floats, math functions, dict and set
iteration, a pool of processes with results in any order) under the chosen interpreter and the host's CPython and
compares the bytes: a new port can run its own scripts the same way to check they give the same packs. When the two are
the same interpreter (PyPy not fetched), the configure says the test is not registered.

For faster mesh pack checksums on supported CPUs, configure with `-DBOZO_USE_LIBDEFLATE=ON`.
CMake looks for an installed libdeflate CMake package and prefers its static library. If only a shared
library is available, ship it with the port or install it on the target system. The default build and
builds without the package use the built-in CRC-32 implementation.

## Why

- **Own it.** Code written by The Bozos, MIT-licensed, nothing copied from other projects (see "Clean room" in the
  plan).
- **Native by construction.** There are no emulation layers to route around: the runtime implements Sony's libraries
  at the call the game makes (read the pad, open a file, play a movie), not the chips below them.
- **Proved against what works.** Every step is checked against recordings of a working build: the same game state,
  calls, threads and draw lists, frame by frame.

## Layout

| Folder | What |
|---|---|
| `recompiler/` | `bozo-recomp`: ELF loader, function discovery, R5900 (EE) to C++ translation; the R3000A (PS1) profile |
| `runtime/ee/` | The EE kernel (threads, semaphores, interrupt handlers) and the dispatcher |
| `runtime/libs/` | Native Sony libraries: libc/libm, pad (multitap), memory card, CD/DVD, libmpeg (FFmpeg), GS library, VU0 programs, SIF, the 989SND sound driver |
| `runtime/native/`, `tools/native_irx/` | Strict offline library translation and native SDK host services |
| `runtime/render/`, `runtime/audio/` | The native renderer (OpenGL 3.3) and mixer |
| `runtime/app/`, `runtime/host/`, `runtime/port/` | Window, input and settings (SDL3); the real-time host; the API a port's own code uses |
| `tools/` | The checkers (`run`, `replay`), the pack writers and the glTF writer for model exports with shapes and motions, and its small previews (`native_pack`), `externals`, `symbolmap` (names a stripped ELF, [spec](docs/specs/symbol-map.md)), `discovery` (scores function discovery, [spec](docs/specs/discovery.md)), capture and IRX readers, `branding` |
| `tests/` | Instruction, library, audio and runtime tests |
| `reference/` | Hashes of the reference runs the checks compare against (no game data) |
| `docs/` | The plan, the [coverage matrix](docs/coverage.md), the specs the code is written from, the branding |

`tools/branding/make_logo.py` makes The Bozos' logos for any port: `python make_logo.py port <name> "<TITLE>"
"<SUBTITLE>" [fire]` (`--help`).

## Documentation

| Document | What |
|---|---|
| [docs/PLAN.md](docs/PLAN.md) | The plan: goals, architecture, phases, how nothing is allowed to change, clean room |
| [docs/coverage.md](docs/coverage.md) | Which PS2 libraries and IOP modules are answered natively, and which games link them |
| [docs/specs/](docs/specs) | The specs the code is written from: the R5900, the ABI, the kernel, the libraries, 989SND, IOP timing, call logs, capture and replay, the harness, symbol maps, function discovery |
| [docs/native-irx.md](docs/native-irx.md) | Disc libraries compiled to C++, their SDK calls bound to native services |
| [docs/explicit-entries.md](docs/explicit-entries.md) | `bozo-recomp --entries`: entry points from an offline analysis |
| [docs/native-image-processing.md](docs/native-image-processing.md) | Image operations a port gives the renderer (`Material::ImageProcessing`) |
| [docs/save-states.md](docs/save-states.md) | Save states: what is saved, the file, a port's own sections |
| [docs/netplay.md](docs/netplay.md) | Online co-op: lockstep over UDP, the wire, desync repair, the rules, how a port hooks in |
| [docs/texture-upscale.md](docs/texture-upscale.md) | Texture upscaling, and which textures a port marks as its art (`Texture::asset`) |
| [docs/texture-replace.md](docs/texture-replace.md) | Texture packs: the files' names (`textureIdentity`), sizes, DDS, settings, loading |
| [docs/appimage.md](docs/appimage.md) | A port's Linux release as an AppImage that brings its compiler (Steam Deck) |
| [docs/perf-notes.md](docs/perf-notes.md), `docs/phase4-*` | Working notes: frame time, the phase 4 milestones |

## Releases

A port builds on a released version, not on a commit. Each release `vX.Y.Z` on
[GitHub](https://github.com/TheBozos/BozoEngine/releases) carries `BozoEngine-X.Y.Z.tar.gz` (the source tree without
`reference/`) and its SHA-256; a port pins both and fetches the archive at configure time:

```cmake
FetchContent_Declare(BozoEngine
  URL https://github.com/TheBozos/BozoEngine/releases/download/v0.7.79/BozoEngine-0.7.79.tar.gz
  URL_HASH SHA256=<the release's .sha256>)
```

Working on the engine and a port together, point the port at a local checkout instead
(`-DFETCHCONTENT_SOURCE_DIR_BOZOENGINE=<checkout>`, or the port's own override).

To release: set `VERSION` in `CMakeLists.txt`'s `project()` on master, then tag that commit `vX.Y.Z` and push the tag.
`.github/workflows/release.yml` checks the tag against the version, builds and tests, and publishes the archive
(`tools/release/source_archive.sh`).

## Licence

MIT, see [LICENSE](LICENSE). Game data is never part of this repository: every port builds from the player's own disc.

By The Bozos (boubou666 and Arzaroth).

# A port's Linux AppImage

A port's `<NAME>-<version>-linux.tar.gz` builds the game with the player's own GCC, CMake and development files. SteamOS
(the Steam Deck) has none and cannot install them. `tools/appimage` packs that same release with everything the build needs
into `<NAME>-<version>-x86_64.AppImage`. The player still builds the game from their own disc.

```bash
tools/appimage/toolset.sh /var/tmp/bozo-appimage          # once: the compiler set, a small FFmpeg, the AppImage runtime
python3 tools/appimage/appimage.py --release TMB_Recomp-1.2.3-linux.tar.gz --toolset /var/tmp/bozo-appimage \
    --port <port>/tools/appimage.json --out release/
```

Both run on any x86-64 Linux without root; `appimage.py` needs `mksquashfs` 4.4 or newer and `readelf`.

## What a player gets

The first start unpacks the release's folder (`TMB_Recomp_Bozo/`) beside the AppImage, or under `~/.local/share/<NAME>` when
that place cannot be written, and starts the launcher there. From then on it is an ordinary release folder:

- the launcher's own Update button works; the `.tar.gz` it installs leaves `kit/toolchain` and `kit/ffmpeg` alone;
- a newer AppImage updates the folder (`source/`, `kit/` and `LICENSES/` are replaced whole, the built game stays until the
  launcher rebuilds it), an older one leaves it as it is;
- `--play` starts the built game directly, for Steam's library (Gaming Mode).

A release whose kit already has a static FFmpeg (`kit/ffmpeg`) keeps its own; it must link with glibc 2.28.

## RecompLauncher

RecompLauncher (recomplauncher.com) never runs an AppImage: it unpacks it with its own reader into the game's folder and
follows the `recomplauncher.json` at its top. The release's files are the AppImage's top, so that folder is the one the
`.tar.gz` gives, plus `kit/toolchain`, `kit/ffmpeg` and `AppRun`, and the port's `recomplauncher.json` works as it is: its
`prepare` must run `kit/toolchain/bin/python3` when it is there (TMB_Recomp's `kit/python3` script). `APPIMAGE` is not set
there, and `AppRun` then uses the folder it is in.

**The store's list must name the AppImage.** It has one file pattern per system. While a port's says
`<NAME>-*-linux.tar.gz`, a Steam Deck gets the archive without a compiler and stops with "the build needs gcc, g++, ...".
Once a release has an AppImage made by this version of the tool, the Linux pattern must become `<NAME>-*-x86_64.AppImage`.
AppImages made with the tool of BozoEngine 0.7.123 or older have the release one folder deeper and no `recomplauncher.json` where
RecompLauncher looks: leave the pattern alone until the port's latest release has a newer one.

The tool can come from a newer BozoEngine than the one the port pins: it only reads the port's release.

The system still gives glibc (2.28 or newer for what is built; the launcher asks for what the release's runner has), the
graphics driver, and the X11, Wayland and audio libraries, which SDL opens at run time.

## What a port does

1. `tools/appimage.json`: `name`, `title`, `launcher`, `play`, `icon` (see `appimage.py`).
2. When `kit/toolchain/bozo_toolchain.cmake` exists, its build uses `kit/toolchain/bin` as the compiler folder, gives CMake
   `-DCMAKE_TOOLCHAIN_FILE=<that file>` and `-DBOZO_FFMPEG_ROOT=<kit>/ffmpeg`, skips its check for the system's packages, and
   drops `CFLAGS`, `PKG_CONFIG_PATH` and the like from the environment. TMB_Recomp's `tools/tmb_build.py` is the example.
3. Its launcher runs `kit/toolchain/bin/python3` when it is there.

## The compiler set

conda-forge's GCC and tools, which work from any folder, with glibc 2.28 as the target. `tools/appimage/packages.lock` pins
every package by address and SHA-256; to move them, delete it and run `toolset.sh`, which resolves `packages.txt` again.
The development files are in the compiler's own sysroot, so no flag names a folder.

**A new lock changes the games it builds.** Online play that asks for the same program (TMB_Recomp's) then needs every
player to take the new AppImage: an install that updated itself keeps its old compiler.

`LICENSES/toolchain/PACKAGES.txt` in the release folder lists every package, its licence and its source's address.

**Publish the sources with the AppImage.** GCC, glibc and others are GPL or LGPL: `appimage.py --sources` also writes
`<the AppImage>-sources.tar` (about 450 MB), their sources and patches with this tool, to attach to the same release.
`tools/appimage/sources.lock` pins them; `--sources` adds what it lacks after `packages.lock` or FFmpeg moved.
A server that answers with another file than the pinned one, or an empty one, is passed over for a second address
(`MIRRORS` in the tool), where the file has one.

The idea, the choice of files and the FFmpeg recipe come from SylphiaWindy's AppImage of VP2S_Recomp (MIT).

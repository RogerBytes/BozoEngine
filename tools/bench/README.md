# The comparison bench (PCSX2 against a port)

A port and PCSX2 run the same disc one after the other, from the same memory card, and the bench compares them on the
game's own screens (its scene word and frame counter): which screens come, in what order, how long each lasts. The
first step of BozoEngine#318; the rest (a virtual controller for PCSX2, routes, pictures, resume points, a watchdog,
reports) comes on top of it.

Linux only: PCSX2 as the AppImage, the port under Proton as Lutris runs it. Python 3.11 or later, standard library only.
Nothing here comes from PCSX2 or any other emulator or GPL tool: PCSX2 is driven from the outside through its PINE
protocol (`pine.py`, written from the protocol's description), the memory cards are written from the card format's
published layout (`tools/memcard/ps2_memcard.py`).

## The reference setup

The bench supports one setup, the one it is developed and checked on, rather than every possible one:

- **The bench (comparing PCSX2 with a port: runs, routes, screenshots):** Linux (X11 or Wayland), Python 3.11 or
  later, the port installed in Lutris with a Proton runner (GE-Proton, through umu; Lutris as a Flatpak or not), PCSX2
  as the AppImage at `~/AppImages/pcsx2.appimage` with a BIOS of the player's own.
- **The automatic loop (building the port, then testing it, with nobody at the keyboard):** in addition, the port's
  Windows build in a WinBoat VM (Windows 11 in Docker, `dockur/windows`) with MSYS2, reached from the host through
  SSH. The port tested is the Windows program players run, built by the same compiler as always.

### Setting it up

1. **Python, Lutris, the port, PCSX2.** The port installed and started once from Lutris; PCSX2's AppImage started
   once (its first-run wizard: the BIOS, then quit), so `~/.config/PCSX2/inis/PCSX2.ini` exists. `probe.py` keeps a
   copy of that file as `PCSX2.ini.bench-backup` before changing it: this PCSX2 is the bench's.
2. **The game's settings:** a `games/<game>.toml` (see `games/sc3_pal.toml`), with the disc's path for PCSX2 and,
   if the port's settings follow the console's language, the language of the BIOS used.
3. **The bench's card** (`[bench] card`, in `cards/`, not in the repository: a save of one's own): a save made once in
   PCSX2 with the game set the way both runs must show it (for SC3, the screen in 4:3: R-AE starts in 16:9 on an empty
   card, and the port's 16:9 widens the 3D with its widescreen patch, which the bench's PCSX2 has not). Both runs then
   start from a copy of it.
4. **The virtual controller:** `python3 vpad.py check`. Many systems already let the user at the screen make input
   devices (`/dev/uinput`); if not, it prints the one-time commands (load the `uinput` module at boot, a udev rule with
   `TAG+="uaccess"`).
5. **The VM, for the automatic loop only** (not verified end to end yet):
   - in the VM, *Settings > System > Optional features > View features*, add **OpenSSH Server**; in `services.msc`,
     *OpenSSH SSH Server*: startup type *Automatic*, then *Start*;
   - on the host, a key for the bench: `ssh-keygen -t ed25519 -f ~/.ssh/winboat_bench -N ""`;
   - in the VM, from an administrator command prompt, the public key installed (the host's home folder is shared with
     the VM as `\\host.lan\Data`): copied to `C:\ProgramData\ssh\administrators_authorized_keys` (an administrator
     account; then `icacls <file> /inheritance:r /grant *S-1-5-32-544:F /grant *S-1-5-18:F`) and to
     `C:\Users\<user>\.ssh\authorized_keys`;
   - on the host, WinBoat's VM given an SSH port: in `~/.winboat/docker-compose.yml`, `USER_PORTS: "7148,22"` (the
     ports forwarded into Windows) and `- 127.0.0.1:2222:22` under `ports`, then `docker compose up -d` in that folder;
   - on the host, `~/.ssh/config`: a `Host winboat` with `HostName 127.0.0.1`, `Port 2222`, the user and
     `IdentityFile ~/.ssh/winboat_bench`; `ssh winboat ver` must print Windows's version without a password.

   Security: the port is bound to 127.0.0.1 (the host alone, never the network), the login is by key. A WinBoat update
   may write its `docker-compose.yml` again and drop the port: the bench then says the VM cannot be reached, and the
   two lines go back in.

Build times: an everyday build rebuilds only what changed (about 20 seconds through `build.py`); a full build, when
the game's code is translated again, takes about 20 minutes, bound by the VM's processor threads. The reference VM is
given 12 of the host's 16 threads (WinBoat's `CPU_CORES: "12"` in `~/.winboat/docker-compose.yml`, then
`docker compose up -d`): the host keeps 4, so do not build while playing.

## Files

| File | What it does |
|---|---|
| `games/<game>.toml` | The game's own settings: its name and serial, its disc for PCSX2, the EE addresses of its frame counter and scene word, the port's program, ELF and disc, the port's log line for a new screen, the port's variables for the game's original settings. `games/sc3_pal.toml` is the example (Soulcalibur III PAL, R-AE). A port keeps its file in its own repository. |
| `bench_game.py` | Reads a game's settings (`--game <name or file>`, default the only file in `games/`); the run and result folders. |
| `pine.py` | The PINE client: PCSX2's EE memory read and written, its status, the disc's serial (a Unix socket, `$XDG_RUNTIME_DIR/pcsx2.sock`); a block of memory read in batches (16384 reads a message, as the protocol allows). PINE has no button presses. |
| Exact frames | Since 12/12, `probe.py` holds PCSX2 on exact frames (`--live` for the way before): its hotkeys TogglePause and FrameAdvance on a second virtual pad (USB 1209:5344, SDL-1; PCSX2's port 2 empty, so the game never sees it). Each press: paused, the button down for exactly its frames (frame advance), let go, running again. Each screenshot: paused, asked, one frame on (PCSX2 writes none while paused: it comes with the next frame's picture); the memory read on that frame and the next. PCSX2 runs at the console's speed throughout (`--fast-between`: without its limit between the exact moments, a trial: it took about 100 frames to slow down and pause, too late for a route; a frame advanced at full speed is not shown, so its screenshot is not written). `exact_test.py` is the trial that showed it (seven steps, seven consecutive frames of the port at one offset). |
| `ps2_disc.py` | The game's executable read from the disc image (ISO 9660, the file SYSTEM.CNF's `BOOT2` names) and where it lies in memory (its ELF's loaded segments and sections): the part of the memory the bench compares, the game's own data and variables. |
| `probe.py` | The PCSX2 run: the AppImage (`~/AppImages/pcsx2.appimage`, its own settings in `~/.config/PCSX2`, backed up once as `PCSX2.ini.bench-backup`) with PINE and fast boot on, widescreen patches and cheats off, a new memory card for the run; the disc's serial checked; each screen written with the game's frame counter. With a route, `results/<game>/pcsx2_timeline.json`: every screen, press and screenshot with the game's frame it happened at (a screenshot's frame is read as its button goes down), and the game's memory read at each screenshot through PINE (the executable's part, twice in a row; compressed in the run's `ram/`; `--no-ram` not to). A screenshot "still" gives up after 600 of the game's frames from its first one (PCSX2 runs on while it writes one: at its full speed a few hundred frames each; without that limit the title screen went on to its demo). |
| `port.py` | The port run: the game's Lutris configuration read (its program, prefix, runner, variables), the port started with umu and the runner (inside the Lutris Flatpak's sandbox, or directly for a Lutris installed without Flatpak), deterministic (`PS2X_DETERMINISTIC=1`, as fast as the PC goes), with the game's original settings, a new user folder (`PS2X_USER_DIR`) and memory card; it closes by itself at the frame asked (`--quit-after`). Only its own process group is stopped on a timeout. `--real-time` runs it on the PC's clock, as players do; `--show` prints the command. `--follow <pcsx2_timeline.json>` (what `bench.py` uses): the PCSX2 run's moments done again in the port, each press, screenshot and memory reading at its screen's frame in the port plus the same number of frames as in PCSX2 (the game's own time from a screen: loads differ, that does not); run again only when new presses are placed (a run per screen a press leads to: 4 for the Solo route, against 11 before), one run when nothing changed (`results/<game>/route_cache/<route>.follow.json`). Where the port does not come to PCSX2's next screen, it stops there: `DIVERGED: after press START (PCSX2 frame …, port frame …), PCSX2 showed screen 0x7 4 frames later; the port did not…`, with the port's picture at that moment (`diverged.png`). The memory: the engine writes it at the frames asked (`PS2X_RAM_DUMP=<frame>,…`, `PS2X_RAM_DUMP_DIR`: 32 MiB raw, `ram_<frame>.bin`), the executable's part kept compressed, the rest removed. `results/<game>/port_timeline.json`: where each moment was placed. |
| `vpad.py` | The virtual controller for PCSX2 (PINE has no button presses): a gamepad made with the kernel's uinput (`/dev/uinput`, X11 and Wayland alike), its own USB ids (1209:5343) so PCSX2 is told to see it alone (`SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT`: the player's controllers do not interfere), Linux gamepad codes that SDL maps by itself. `python3 vpad.py check` says whether the user may make it and what to set up once if not (a udev rule); `python3 vpad.py test` presses each button for 20 s. |
| `route.py` | Routes: where to go in a game, written once for both runs and anchored on the game's screens (`screen 0x6`, `wait 30`, `press START`, `press START until change` — pressed again every 30 frames until the screen changes, for screens that take presses only once loaded, later in PCSX2 than in the port —, `shot title`, `shot title still` — once the picture has come to rest: screenshots one after the other until two in a row are nearly the same, so both runs show the same moment whatever their loads (PCSX2: a screenshot after another; the port: one every 20 frames over 600, the first at rest kept, the series in `shots/still/`) —; see the file's top). PCSX2 follows a route live (`probe.py --route`). The port, which cannot be read live yet, finds each press's frame from its own log: `port.py --route` runs it again after each new press (deterministic, so the frames before a press do not change), then a last run takes the screenshots; the port's pad script for the route is kept (`results/<game>/port_route_pad_script.txt`), and the presses found are kept in `results/<game>/route_cache/<route>.json` with a fingerprint of what they depend on (the route, the card, the port's program, `built_from.ini` and settings): while it matches, the next `port.py --route` is a single run that checks them. Routes live beside the game's settings: `games/<game>/*.route` (run by `bench.py`); one-off investigation routes go in `games/<game>/diag/` (run by hand). |
| `build.py` | The port built in the VM through SSH (the game's `[build]`: the same command as by hand, in MSYS2's bash), then installed into the Lutris game's folder: the build's files listed in the VM, the ones that differ copied back with scp (times kept, nothing deleted, the disc and ELF skipped). `--check` only checks the VM and MSYS2; `--no-install`, `--install`. The log: `runs/<game>/<date>-build/build.log`. |
| `shots.py`, `png.py` | The screenshots of the same name compared (`compare.py --shots`): the black bars cut off (the port letterboxes a 16:9 picture, PCSX2 shows 4:3), both scaled to the game's 640x448, then each one's mean brightness, the mean difference (0-255) and the share of the picture that differs clearly, with a picture of the three side by side (PCSX2, port, difference). Pillow when installed, else the standard library (`png.py`: PNG read and written with zlib). |
| `shots.py` alignment | PCSX2 takes a screenshot a few frames after its button goes down (its input, then the next picture), so the port captures every frame from 90 before to 30 after each moment (a window whose closest picture is at its edge is made three times wider on that side and the port run again, up to 900 before and 300 after; of pictures as close as the closest, the one nearest the moment) (`name__at<frame>.png`, in lockstep: `[port] lockstep`, each capture named by its picture's own frame) and the bench keeps the one closest to PCSX2's picture (`shots.align`): the same picture compared, the lag shown in the report and kept in the port run's `shots/aligned.json`. Without it, moving things (the title's floating rocks, the menu's water) sat apart and the differences were inflated. |
| `shots.py` placement | Before comparing, the port's picture is searched for PCSX2's up to 8 pixels each way and brought onto it (`find_offset`, `moved`): the report says how far it sat ("moved +0,-3": 3 pixels higher), and the first difference says so when every screenshot has it. 2026-12-12: the title 3 pixels higher in the port; with a tolerance of one pixel, 14 % of it differed, 1.7 % once placed. |
| `diagnose.py` | What points at a cause, for each route: the game's memory at each screenshot, PCSX2's against the port's (a byte that changed between a side's two readings is moving data, left out; what still differs is listed by address with its section of the executable and both values, the small ones first: a variable is a few bytes); the port's log, its warnings and errors and its lines on each screenshot's screen; the first difference (the `DIVERGED` line, else the first screenshot that differs). All of it in `<route>/bug_report.md`, to paste into an issue. |
| `bench.py` | The bench in one command: for each of a game's routes (`games/<game>/*.route`, or `--routes a,b`), the PCSX2 run, the port's run, both compared (screens and screenshots), then a report to open in a browser, `results/<game>/report/<date>/index.html`: each route with its problems, most serious first (1 a crash, a stall, a timeout or a route not followed; 2 screens that differ; 3 a screenshot that differs clearly, more than half its picture; 4 somewhat, more than a fifth), its pictures side by side and, where they differ most, cut out and enlarged (`shots.py`), the memory that differs, the port's log, the first difference at the top, the report to paste with a Copy button; the screens table folded. The port follows the PCSX2 run (`port.py --follow`). `--build` builds and installs the port first. The watchdog: a stalled run (PCSX2's frame counter stuck for `--stall` seconds, 30), a crash (PCSX2 closed, the port's exit code not 0) or a timeout is noted and the bench goes on with the next route. Differences already explained go in `games/<game>/known.txt` (`route: part of the problem's line  # why`): shown apart, greyed. |
| `compare.py` | The two runs side by side, screen by screen (matched on the screens' order, not on frame numbers: loads differ). |

Every run has its folder in `runs/<game>/` (the card, the port's user folder and log, `run.txt`: what was run, from what);
the results go to `results/<game>/` (`pcsx2_probe.txt`, `port_probe.txt`, `compare.txt`, the two timelines). The memory readings are kept in the six newest runs only (`bench.py`).

## A boot compared

    python3 probe.py && python3 port.py && python3 compare.py

The port goes as fast as the PC allows, in its deterministic mode (several hundred frames a second). PCSX2 runs at the
console's speed: without its limit (`probe.py --fast`, `[Framerate] NominalScalar = 0`), it runs ahead of its own input
and screenshots, and a screenshot asked at a frame was taken tens of frames later (2026-12-11: the Solo book already
open on a screenshot asked as CROSS was let go). The game does the same either way: each counts its own time. The port's window is the game's size (640x480), so its
screenshots are written faster.

Both runs are silent by default (PCSX2's output muted; the port's sound sent to a silent output of the sound server,
a null sink made with `pactl` for the run and removed after it, through `PULSE_SINK`): the game's sound
is still worked out, so nothing changes in what it does. `--sound` (also on `bench.py`) keeps it, PCSX2 at 15 %.

Options common to `probe.py` and `port.py`: `--frames N` (default 3000), `--card <card.ps2 | port card folder>` (the
same card for both; default an empty card), `--shots N,N` (screenshots at those game frames, in the run's `shots/`),
`--game`. `probe.py --press FRAME:BUTTON[/FRAMES]` presses a button of the virtual pad at a game frame (held 6 frames
by default; buttons: CROSS, CIRCLE, SQUARE, TRIANGLE, L1, R1, L2, R2, L3, R3, SELECT, START, UP, DOWN, LEFT, RIGHT).
PCSX2's screenshot is bound to the pad's guide button (no keyboard, no focused window); its files are renamed
`frame_N.png` (N: the frame asked), the port's are `frame_00000N.png` (its frames ended, a few more than the game's
counter at the start).

A route in both:

    python3 probe.py --route games/sc3_pal/title.route && python3 port.py --route games/sc3_pal/title.route

Every route, built first, with the report:

    python3 bench.py --build

Soulcalibur III, `games/sc3_pal/title.route` (2026-12-11): both followed it to the end. The port: START at its frame
3033 skips the film (the title, 0x6, at 3039), START at 3099 opens the mode menu (0x7); its pad script
`3033:START/6,3099:START/6`. PCSX2: START at 3337 skips the film (0x6 at 3348), but START at 3408, 60 frames after the
title came, left it on the title: its screenshot there is still fading in (mean brightness 18 against 60 in the
port's). A first difference to look into: the title's fade-in and when it takes START. The pictures differ in shape
too: the port, the game's 16:9 setting being on by default, letterboxes a 16:9 picture (1280×960 window), PCSX2 shows
the game's picture as 4:3 (903×677): comparing pictures will crop the bars and bring both to the game's own size.

The port's pad script is keyed on its frames ended, the game's screens on the game's own frame counter: a few frames
apart at most (the port's first screen comes at its frame 3, PCSX2's at 0), so a route's waits leave a margin.

Soulcalibur III, from an empty card (2026-12-11):

| Screen | PCSX2 (start, length) | Port (start, length) |
|---|---|---|
| 0x0 | 0, 288 | 3, 92 (a load) |
| 0x1 | 288, 55 | 95, 18 (a load) |
| 0x22 | 343, 3 | 113, 3 |
| 0x23 (the card checked) | 346, 68 | 116, 68 |
| 0x2 | 414, 151 | 184, 124 (a load) |
| 0x1d (logos) | 565, 249 | 308, 250 |
| 0x1e (the publisher's film) | 814, 2222 | 558, 2174 |
| 0x31 ("Produced by NAMCO") | 3036, 241 | 2732, 241 |
| 0xc (the intro film) | 3277 | 2973 |

The port's loads are shorter, the game's frame counter runs through them: runs are matched on the screens. The first
difference the bench found was a setting, not a bug: the port skips the publisher's film by default; the game's
settings now turn it on (`SC3_LOGO_FILM=1`).

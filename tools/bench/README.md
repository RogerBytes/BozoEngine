# The comparison bench (PCSX2 against a port)

A port and PCSX2 run the same disc one after the other, from the same memory card, and the bench compares them on the
game's own screens (its scene word and frame counter): which screens come, in what order, how long each lasts. The
first step of BozoEngine#318; the rest (a virtual controller for PCSX2, routes, pictures, resume points, a watchdog,
reports) comes on top of it.

Linux only: PCSX2 as the AppImage, the port under Proton as Lutris runs it. Python 3.11 or later, standard library only.
Nothing here comes from PCSX2 or any other emulator or GPL tool: PCSX2 is driven from the outside through its PINE
protocol (`pine.py`, written from the protocol's description), the memory cards are written from the card format's
published layout (`tools/memcard/ps2_memcard.py`).

## Files

| File | What it does |
|---|---|
| `games/<game>.toml` | The game's own settings: its name and serial, its disc for PCSX2, the EE addresses of its frame counter and scene word, the port's program, ELF and disc, the port's log line for a new screen, the port's variables for the game's original settings. `games/sc3_pal.toml` is the example (Soulcalibur III PAL, R-AE). A port keeps its file in its own repository. |
| `bench_game.py` | Reads a game's settings (`--game <name or file>`, default the only file in `games/`); the run and result folders. |
| `pine.py` | The PINE client: PCSX2's EE memory read and written, its status, the disc's serial (a Unix socket, `$XDG_RUNTIME_DIR/pcsx2.sock`). PINE has no button presses. |
| `probe.py` | The PCSX2 run: the AppImage (`~/AppImages/pcsx2.appimage`, its own settings in `~/.config/PCSX2`, backed up once as `PCSX2.ini.bench-backup`) with PINE and fast boot on, widescreen patches and cheats off, a new memory card for the run; the disc's serial checked; each screen written with the game's frame counter. |
| `port.py` | The port run: the game's Lutris configuration read (its program, prefix, runner, variables), the port started with umu and the runner (inside the Lutris Flatpak's sandbox, or directly for a Lutris installed without Flatpak), deterministic (`PS2X_DETERMINISTIC=1`, as fast as the PC goes), with the game's original settings, a new user folder (`PS2X_USER_DIR`) and memory card; it closes by itself at the frame asked (`--quit-after`). Only its own process group is stopped on a timeout. `--real-time` runs it on the PC's clock, as players do; `--show` prints the command. |
| `vpad.py` | The virtual controller for PCSX2 (PINE has no button presses): a gamepad made with the kernel's uinput (`/dev/uinput`, X11 and Wayland alike), its own USB ids (1209:5343) so PCSX2 is told to see it alone (`SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT`: the player's controllers do not interfere), Linux gamepad codes that SDL maps by itself. `python3 vpad.py check` says whether the user may make it and what to set up once if not (a udev rule); `python3 vpad.py test` presses each button for 20 s. |
| `route.py` | Routes: where to go in a game, written once for both runs and anchored on the game's screens (`screen 0x6`, `wait 30`, `press START`, `shot title`; see the file's top). PCSX2 follows a route live (`probe.py --route`). The port, which cannot be read live yet, finds each press's frame from its own log: `port.py --route` runs it again after each new press (deterministic, so the frames before a press do not change), then a last run takes the screenshots; the port's pad script for the route is kept (`results/<game>/port_route_pad_script.txt`). Routes live beside the game's settings: `games/<game>/*.route`. |
| `compare.py` | The two runs side by side, screen by screen (matched on the screens' order, not on frame numbers: loads differ). |

Every run has its folder in `runs/<game>/` (the card, the port's user folder and log, `run.txt`: what was run, from what);
the results go to `results/<game>/` (`pcsx2_probe.txt`, `port_probe.txt`, `compare.txt`).

## A boot compared

    python3 probe.py && python3 port.py && python3 compare.py

Options common to `probe.py` and `port.py`: `--frames N` (default 3000), `--card <card.ps2 | port card folder>` (the
same card for both; default an empty card), `--shots N,N` (screenshots at those game frames, in the run's `shots/`),
`--game`. `probe.py --press FRAME:BUTTON[/FRAMES]` presses a button of the virtual pad at a game frame (held 6 frames
by default; buttons: CROSS, CIRCLE, SQUARE, TRIANGLE, L1, R1, L2, R2, L3, R3, SELECT, START, UP, DOWN, LEFT, RIGHT).
PCSX2's screenshot is bound to the pad's guide button (no keyboard, no focused window); its files are renamed
`frame_N.png` (N: the frame asked), the port's are `frame_00000N.png` (its frames ended, a few more than the game's
counter at the start).

A route in both:

    python3 probe.py --route games/sc3_pal/title.route && python3 port.py --route games/sc3_pal/title.route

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

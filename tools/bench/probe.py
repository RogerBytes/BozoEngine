#!/usr/bin/env python3
"""The bench's PCSX2 run: the game booted in PCSX2 with no button pressed, each screen (the game's scene word) written
with the game's own frame counter when it comes, to compare with the port's run of the same boot (port.py, compare.py).

  python3 probe.py                 boot, follow the game up to frame 3000, then close PCSX2
  python3 probe.py --frames 6000   further
  python3 probe.py --card X.ps2    with a copy of this card (a .ps2, or a port card folder); default: an empty card
  python3 probe.py --game sc3_pal  the game's settings (games/*.toml; default: the only one there)
  python3 probe.py --press 3400:START --shots 3300,3500
                                   presses (the game's frame, the button, how many frames held: 3400:START/6), and
                                   screenshots taken at those frames (runs/<game>/<date>-pcsx2/shots/frame_N.png)
  python3 probe.py --route games/sc3_pal/main_menu.route
                                   a route followed live (route.py): its presses and named screenshots

PCSX2 is the bench's own AppImage (pcsx2/pcsx2-bench.AppImage), with its own settings (pcsx2/config/PCSX2):
the bench's PCSX2. The probe turns on what it needs there (PINE, fast boot) after a backup (PCSX2.ini.bench-backup,
once), and turns off the widescreen patches and cheats: the game as it is. Its memory card is a new one in the run's
folder (runs/<game>/<date>-pcsx2/memcards/Mcd001.ps2: empty, or the given card's saves), the same as port.py gives
the port; PCSX2's settings point to it (its second slot off). The disc must be the game's (its serial, checked).
The result: results/<game>/pcsx2_probe.txt, and results/<game>/pcsx2_timeline.json: every screen, press and screenshot
with the game's frame it happened at (port.py --follow does the same in the port at the same moments of the game), and
the game's memory read at each screenshot (its executable's part of it: its variables, where the disc's ELF lies,
ps2_disc.py; through PINE, twice in a row: what changes between the two reads is the game's moving data, left out when
the memories are compared), in the run's ram/ folder.

Exact frames (the default since 12/12; --live for the way before): for each press, screenshot and memory reading,
PCSX2 is paused through its own hotkeys (TogglePause, FrameAdvance) on a second virtual pad that the game never sees,
then moved on frame by frame: a press is down on exactly its frames, a screenshot is asked while paused and written
with the next frame's picture (PCSX2 writes none while paused), the memory is read on that frame and the next. PCSX2
runs at the console's speed throughout (--fast-between: without its limit between the exact moments; a trial, it took
about 100 frames to slow down and pause, too late for a route). The port then finds the same picture at consecutive frames (exact_test.py,
12/12: seven steps, seven consecutive frames of the port, one offset).

Presses and screenshots go through the bench's virtual controller (vpad.py: /dev/uinput, set up once). PCSX2 is
told to see that pad alone (the player's controllers ignored), on its port 1, and its screenshot is bound to the pad's
guide button: no keyboard, no focused window needed.
"""
import argparse
import datetime
import json
import os
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bench_game  # noqa: E402
import ps2_disc  # noqa: E402
import route as routes  # noqa: E402
import vpad  # noqa: E402
from pine import Pine, DEFAULT_SLOT, STATUS_NAMES  # noqa: E402

HOME = os.path.expanduser('~')
# (20/12) the bench's own PCSX2 (fetch_pcsx2.py). (01/01/2027, Harry: nothing of the PC's own) the only PCSX2 the bench
# runs: no other AppImage in its stead; fetched when it is not there
BENCH_APPIMAGE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pcsx2', 'pcsx2-bench.AppImage')
APPIMAGE = BENCH_APPIMAGE
# (01/01/2027, Harry) its settings in the bench's folder (pcsx2/config/PCSX2, PCSX2 run with XDG_CONFIG_HOME there),
# nothing of the PC's: written from the bench's own pcsx2_default.ini (the same for everyone; its BIOS folder the
# bench's bios/, the user's own BIOS), again whenever that file changes; the bench writes each run's settings in it
# before the run (set_ini)
CONFIG_HOME = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pcsx2', 'config')
INI = os.path.join(CONFIG_HOME, 'PCSX2', 'inis', 'PCSX2.ini')
BIOS_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'bios')


def _bench_config():
    import hashlib
    template = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pcsx2_default.ini')
    text = open(template, encoding='utf-8').read()
    digest = hashlib.sha256(text.encode()).hexdigest()
    mark = os.path.join(CONFIG_HOME, 'pcsx2_default.sha256')
    if not (os.path.isfile(INI) and os.path.isfile(mark) and open(mark).read().strip() == digest):
        body = ''.join(l for l in text.splitlines(True) if not l.startswith('#'))
        body = body.replace('@BIOS@', BIOS_DIR).replace('@RUN@', os.path.join(CONFIG_HOME, 'run'))
        os.makedirs(os.path.dirname(INI), exist_ok=True)
        with open(INI + '.part', 'w', encoding='utf-8') as f:
            f.write(body)
        os.replace(INI + '.part', INI)
        with open(mark, 'w') as f:
            f.write(digest + '\n')
    if not os.path.isfile(APPIMAGE):
        try:
            import fetch_pcsx2
            print(fetch_pcsx2.update(), flush=True)
        except Exception as e:  # noqa: BLE001
            print(f"the bench's PCSX2 not fetched ({e})", flush=True)


_bench_config()


def pcsx2_env(base=None):
    """The environment PCSX2 runs with: its settings the bench's (XDG_CONFIG_HOME)."""
    env = dict(os.environ if base is None else base)
    env['XDG_CONFIG_HOME'] = CONFIG_HOME
    return env

SETTINGS = {
    'UI': {'StartPaused': 'false', 'PauseOnFocusLoss': 'false', 'ConfirmShutdown': 'false'},
    # At the console's speed: a press or a screenshot lands within a frame or two of when it is asked. Without the speed
    # limit (--fast), PCSX2 runs several frames ahead of its input and screenshots: a screenshot asked at a frame was
    # taken tens of frames later (2026-12-11: the Solo book already open on a screenshot asked as CROSS was let go).
    'Framerate': {'NominalScalar': '1'},
    'EmuCore/GS': {'VsyncEnable': 'true'},
    'EmuCore/Speedhacks': {'fastCDVD': 'false'},  # the disc at its speed (replay.py turns it on)
    'EmuCore': {'EnablePINE': 'true', 'PINESlot': str(DEFAULT_SLOT), 'EnableFastBoot': 'true', 'EnableCheats': 'false',
                'EnableWideScreenPatches': 'false', 'EnableNoInterlacingPatches': 'false',
                'SaveStateOnShutdown': 'false'},
}


# PCSX2's port 1 bound to the virtual pad (SDL-0: PCSX2 sees it alone), its port 2 empty; the screenshot on its guide.
PAD_SETTINGS = {
    'InputSources': {'SDL': 'true'},
    'Pad1': {'Type': 'DualShock2', 'Up': 'SDL-0/DPadUp', 'Right': 'SDL-0/DPadRight', 'Down': 'SDL-0/DPadDown',
             'Left': 'SDL-0/DPadLeft', 'Triangle': 'SDL-0/FaceNorth', 'Circle': 'SDL-0/FaceEast',
             'Cross': 'SDL-0/FaceSouth', 'Square': 'SDL-0/FaceWest', 'Select': 'SDL-0/Back', 'Start': 'SDL-0/Start',
             'L1': 'SDL-0/LeftShoulder', 'L2': 'SDL-0/+LeftTrigger', 'R1': 'SDL-0/RightShoulder',
             'R2': 'SDL-0/+RightTrigger', 'L3': 'SDL-0/LeftStick', 'R3': 'SDL-0/RightStick',
             'LUp': 'SDL-0/-LeftY', 'LRight': 'SDL-0/+LeftX', 'LDown': 'SDL-0/+LeftY', 'LLeft': 'SDL-0/-LeftX',
             'RUp': 'SDL-0/-RightY', 'RRight': 'SDL-0/+RightX', 'RDown': 'SDL-0/+RightY', 'RLeft': 'SDL-0/-RightX'},
    'Pad2': {'Type': 'None'},
    'Hotkeys': {'Screenshot': 'SDL-0/Guide'},
}
# The second pad: PCSX2's hotkeys for an exact frame (PINE has no pause, no frame advance): pause and frame advance on
# its face buttons. Its own USB product id; PCSX2's port 2 is empty, so the game never sees it.
CONTROL_PRODUCT = 0x5344
# ToggleFrameLimit: the speed limit off between the exact moments, on for them: without it, a frame advanced while
# paused is not shown, so its screenshot is not written (12/12: written only once PCSX2 ran on).
CAL = 1             # exact screenshots of consecutive frames at each step of a "shot ... still" (the lag's measure)
BURST = 1           # exact screenshots of consecutive frames for each screenshot of a route (exact mode)
EXACT_HOTKEYS = {'TogglePause': 'SDL-1/FaceSouth', 'FrameAdvance': 'SDL-1/FaceEast', 'ToggleFrameLimit': 'SDL-1/FaceWest'}
PAD_ENVIRONMENT = {
    'SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT': f'0x{vpad.KIND_VENDOR:04x}/0x{vpad.KIND_PRODUCT:04x}',
    'SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS': '1',
}


def parse_presses(texts):
    """ "3400:START/6" (the game's frame, the button, frames held; 6 by default) -> sorted (frame, button, held)."""
    out = []
    for text in texts or []:
        for item in text.split(','):
            item = item.strip()
            if not item:
                continue
            try:
                frame, rest = item.split(':')
                button, _, held = rest.partition('/')
                button = button.upper()
                if button not in vpad.NAMES:
                    raise ValueError
                out.append((int(frame), button, int(held) if held else 6))
            except ValueError:
                raise SystemExit(f'a press is FRAME:BUTTON or FRAME:BUTTON/FRAMES ({item}); buttons: {", ".join(vpad.NAMES)}')
    return sorted(out)


def png_whole(path):
    """A PNG written to its end (its last chunk, IEND, there)."""
    try:
        with open(path, 'rb') as f:
            f.seek(0, os.SEEK_END)
            if f.tell() < 20:
                return False
            f.seek(-12, os.SEEK_END)
            return f.read(12)[4:8] == b'IEND'
    except OSError:
        return False


def get_ini(path, section, key):
    """A key's value in a section, or None."""
    if not os.path.exists(path):
        return None
    inside = False
    for line in open(path, encoding='utf-8').read().split('\n'):
        if line.startswith('['):
            inside = line.strip() == f'[{section}]'
        elif inside:
            m = re.match(rf'{re.escape(key)}\s*=\s*(.*)', line)
            if m:
                return m.group(1).strip()
    return None


def unset_ini(path, section, key):
    """A key taken out of its section (nothing when it is not there)."""
    if not os.path.exists(path):
        return
    lines = open(path, encoding='utf-8').read().split('\n')
    inside, out = False, []
    for line in lines:
        if line.startswith('['):
            inside = line.strip() == f'[{section}]'
        elif inside and re.match(rf'{re.escape(key)}\s*=', line):
            continue
        out.append(line)
    open(path, 'w', encoding='utf-8').write('\n'.join(out))


def set_ini(path, settings):
    """Each key set in its section (added when missing); the rest of the file as it was."""
    lines = open(path, encoding='utf-8').read().split('\n') if os.path.exists(path) else []
    for section, values in settings.items():
        head = f'[{section}]'
        if head not in lines:
            lines += ['', head]
        start = lines.index(head) + 1
        end = next((i for i in range(start, len(lines)) if lines[i].startswith('[')), len(lines))
        for key, value in values.items():
            hit = next((i for i in range(start, end) if re.match(rf'{re.escape(key)}\s*=', lines[i])), None)
            if hit is None:
                lines.insert(end, f'{key} = {value}')
                end += 1
            else:
                lines[hit] = f'{key} = {value}'
    open(path, 'w', encoding='utf-8').write('\n'.join(lines))


def main():
    if '--elf' in sys.argv[1:]:  # an ELF without a disc (elf_run.py)
        import elf_run
        return elf_run.main(sys.argv[1:])
    # --cpu-settings [--default] (17/12): pcsx2_settings.py through the queue (its allowed tools)
    if '--cpu-settings' in sys.argv:
        import pcsx2_settings
        sys.argv = [sys.argv[0]] + (['--default'] if '--default' in sys.argv else [])
        pcsx2_settings.main()
        return 0
    # --disc-files [TEXT] (28/12): the game's disc listed, and its files whose name holds TEXT (e.g. .IRX, the IOP's
    # modules) copied to runs/<game>/disc/, through the queue (its allowed tools): a module's code read on the PC
    if '--disc-files' in sys.argv:
        at = sys.argv.index('--disc-files')
        text = sys.argv[at + 1].upper() if at + 1 < len(sys.argv) and not sys.argv[at + 1].startswith('--') else None
        game = bench_game.load(None)
        iso = game.get('pcsx2', {}).get('iso', '')
        folder = os.path.join(game['runs'], 'disc')
        os.makedirs(folder, exist_ok=True)
        with open(iso, 'rb') as f:
            for name, lba, size in ps2_disc.walk(iso):
                print(f'{name} lba {lba} size {size}')
                if text and text in name.upper() and size < 64 * 1024 * 1024:
                    f.seek(lba * ps2_disc.SECTOR)
                    with open(os.path.join(folder, name.replace('/', '_')), 'wb') as out:
                        out.write(f.read(size))
        print(f'copied to {folder}')
        return 0
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--frames', type=int, help="the game's frame to stop at (default 3000; with a route, its end)")
    parser.add_argument('--timeout', type=float, default=600.0, help='seconds before giving up (default 600)')
    parser.add_argument('--card', help='a .ps2 card or a port card folder to start with (default: an empty card)')
    parser.add_argument('--fast', action='store_true', help="with --live: PCSX2 without its speed limit")
    parser.add_argument('--fast-between', action='store_true',
                        help="exact frames, without the speed limit between the exact moments (a trial: 12/12, PCSX2 "
                             "took about 100 frames to slow down and pause, the title went on to its demo)")
    parser.add_argument('--live', action='store_true',
                        help="presses and screenshots as the game runs, at the console's speed (the way before 12/12). "
                             "Default: exact frames: PCSX2 paused for each press, screenshot and memory reading, "
                             "frame by frame (its hotkeys on a second virtual pad), at the console's speed")
    parser.add_argument('--sound', action='store_true', help="PCSX2's sound on, at 15 %% (default: muted; the game's sound "
                                                             "is worked out the same either way)")
    parser.add_argument('--press', action='append', help='presses: FRAME:BUTTON[/FRAMES], comma-separated or repeated')
    parser.add_argument('--shots', help="screenshots at these game frames (comma-separated)")
    parser.add_argument('--route', help='a route to follow (route.py); the run stops at its end, or at --frames')
    parser.add_argument('--visible', action='store_true',
                        help='the windows shown (default: none on the desktop, PCSX2 in weston without a screen, the port '
                             'hidden by the engine; 12/12: the same frames either way)')
    parser.add_argument('--no-ram', action='store_true', help="no reading of the game's memory at the screenshots")
    parser.add_argument('--stall', type=float, default=30.0,
                        help="seconds without a new game frame before the run is called stalled and stopped (default 30)")
    bench_game.add_argument(parser)
    args = parser.parse_args()
    args.hidden = not args.visible
    game = bench_game.load(args.game)
    if args.card is None and game['card']:
        args.card = game['card']
    if args.frames is None:
        args.frames = 1_000_000 if args.route else 3000
    iso = game.get('pcsx2', {}).get('iso', '')
    frame_word, scene_word = game['anchors']['frame'], game['anchors']['scene']

    for path, what in ((APPIMAGE, 'the PCSX2 AppImage'), (iso, "the game's ISO ([pcsx2] iso)"),
                       (INI, "PCSX2's settings (run it once)")):
        if not path or not os.path.exists(path):
            raise SystemExit(f'not found: {what}: {path}')
    backup = INI + '.bench-backup'
    if not os.path.exists(backup):
        shutil.copy2(INI, backup)

    # The run's card: a new card in its own folder, empty or with the given card's saves.
    memcard = bench_game.memcard()
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    cards = os.path.join(game['runs'], f'{stamp}-pcsx2', 'memcards')
    os.makedirs(cards)
    saves = bench_game.card_saves(args.card, memcard)
    with open(os.path.join(cards, 'Mcd001.ps2'), 'wb') as f:
        f.write(memcard.build_card(saves))
    settings = dict(SETTINGS)
    exact = not args.live
    if args.fast:
        settings['Framerate'] = {'NominalScalar': '0'}
        settings['EmuCore/GS'] = {'VsyncEnable': 'false'}
    # Muted by default (the sound is still emulated: the game runs the same), at 15 % with --sound.
    settings['SPU2/Output'] = {'OutputMuted': 'false' if args.sound else 'true', 'OutputVolume': '15' if args.sound else '100'}
    settings['Folders'] = {'MemoryCards': cards}
    settings['MemoryCards'] = {'Slot1_Enable': 'true', 'Slot1_Filename': 'Mcd001.ps2', 'Slot2_Enable': 'false'}

    # The virtual pad, made before PCSX2 starts (it must find it), when there is something to press.
    presses = parse_presses(args.press)
    shots = sorted(int(n) for n in args.shots.split(',') if n.strip()) if args.shots else []
    shots_dir = os.path.join(os.path.dirname(cards), 'shots')
    pad, environment = None, dict(os.environ)
    live = None
    if args.route:
        try:
            live = routes.Live(routes.load(args.route))
        except routes.RouteError as e:
            raise SystemExit(str(e))
    control = None
    if presses or shots or live:
        pad = vpad.VirtualPad()
        settings.update(PAD_SETTINGS)
        if exact:
            # Made after the game's pad: SDL-1 (the game's is SDL-0, the first one SDL finds).
            time.sleep(0.3)
            control = vpad.VirtualPad(product=CONTROL_PRODUCT, name=b'BozoEngine bench control')
            settings['Hotkeys'] = dict(PAD_SETTINGS['Hotkeys'], **EXACT_HOTKEYS)
        os.makedirs(shots_dir)
        settings['Folders'] = {'MemoryCards': cards, 'Snapshots': shots_dir}
        environment.update(PAD_ENVIRONMENT)
        if exact:
            environment['SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT'] += f',0x{vpad.KIND_VENDOR:04x}/0x{CONTROL_PRODUCT:04x}'
    import bench_lock
    bench_lock.hold('pcsx2', say=lambda t: print(t, flush=True))  # (01/01/2027) PCSX2 one test at a time
    set_ini(INI, settings)

    out_path = os.path.join(game['results'], 'pcsx2_probe.txt')
    timeline_path = os.path.join(game['results'], 'pcsx2_timeline.json')
    if os.path.exists(timeline_path):
        os.remove(timeline_path)
    ram_dir = os.path.join(os.path.dirname(cards), 'ram')
    memory = None
    if not args.no_ram:
        try:
            memory = ps2_disc.game_memory(iso)
        except (OSError, ValueError) as e:
            print(f'note: the game\'s memory will not be read ({e})', flush=True)
    # The run's events with the game's frame of each: ['scene', frame, scene], ['down' / 'up', frame, button],
    # ['shot', frame, name], ['ram', frame, name, frame at the end of the reading].
    events = []
    finished = False
    compositor = None
    if args.hidden:  # PCSX2 in a compositor without a screen (headless.py): no window on the desktop
        import headless
        compositor = headless.Compositor()
        environment = compositor.environment(environment)
    pcsx2 = subprocess.Popen([APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL, env=pcsx2_env(environment))
    releases = []   # (frame, button): presses to let go of
    known = set()

    def take_still(label):
        """Screenshots one after the other until two in a row are nearly the same (route.py's "shot ... still"), within
        route.STILL_WITHIN of the game's frames from the first one (PCSX2 runs on while a screenshot is written: at its
        full speed, a few hundred frames a screenshot); the last one kept as <label>.png, the others removed. Its frame,
        or None."""
        import shots as pictures
        previous, index, first = None, 0, None
        while True:
            name = f'{label}__{index}'
            at = take_shot(name)
            path = os.path.join(shots_dir, name + '.png')
            if at is None or not os.path.isfile(path):
                return None
            first = at if first is None else first
            current = pictures.prepare(path)
            if previous is not None and pictures.nearly_same(previous[1], current, routes.STILL_CLEAR):
                break
            try:
                now_frame = pine.read32(frame_word)
            except RuntimeError:
                now_frame = at
            # The next one would come about as long after this one as this one took: past the limit, this one is kept.
            if index >= 7 or now_frame - first + (now_frame - at) > routes.STILL_WITHIN:
                lines.append(f'screenshot {label}: the picture never came to rest ({index + 1} screenshots, frames '
                             f'{first} to {at})')
                break
            if previous is not None:
                os.remove(previous[0])
            previous, index = (path, current), index + 1
        if previous is not None and os.path.exists(previous[0]):
            os.remove(previous[0])
        os.replace(path, os.path.join(shots_dir, label + '.png'))
        known.add(label + '.png')
        lines.append(f'{time.monotonic() - start:8.2f} s  frame {at:6d}  screenshot {label}.png (still, {index + 1} taken)')
        return at

    def take_shot(label):
        """A screenshot (the pad's guide), waited for: PCSX2 names its files to the second, so a second one asked
        before the first is written would be lost. The game goes on meanwhile; the frame read as the button goes down
        is the screenshot's (PCSX2 takes it at the next picture). Up to 3 s, else noted as missing. Its frame, or None."""
        pad.set('GUIDE', True)
        try:
            at = pine.read32(frame_word)
        except RuntimeError:
            at = frame
        time.sleep(0.05)
        pad.set('GUIDE', False)
        deadline = time.monotonic() + 3.0
        while time.monotonic() < deadline:
            new = [f for f in os.listdir(shots_dir) if f not in known and f.endswith('.png')]
            if new:
                path = os.path.join(shots_dir, new[0])
                if not png_whole(path):  # still being written: its end (the IEND chunk) not there yet
                    time.sleep(0.02)
                    continue
                os.rename(path, os.path.join(shots_dir, f'{label}.png'))
                known.add(f'{label}.png')
                lines.append(f'{time.monotonic() - start:8.2f} s  frame {at:6d}  screenshot {label}.png')
                return at
            time.sleep(0.01)
        lines.append(f'{time.monotonic() - start:8.2f} s  frame {at:6d}  screenshot {label} never written')
        return None

    def read_memory(label):
        """The game's main memory, twice in a row (label_a, label_b), compressed in the run's ram/ folder. The game runs
        on during a reading (PINE cannot pause PCSX2): what differs between the two is moving data."""
        import zlib
        nonlocal pine, memory
        if memory is None:
            return
        os.makedirs(ram_dir, exist_ok=True)
        for part in 'ab':
            try:
                began = pine.read32(frame_word)
                data = pine.read_block(memory['start'], memory['end'] - memory['start'])
                ended = pine.read32(frame_word)
            except (RuntimeError, ConnectionError, OSError) as e:
                # Not read: no more readings this run, and PINE's connection made again (a refused message may have
                # left it out of step).
                lines.append(f'memory {label}: not read ({e}); no more readings this run')
                memory = None
                try:
                    pine.close()
                except OSError:
                    pass
                pine = Pine(timeout=10.0)
                return
            with open(os.path.join(ram_dir, f'{label}_{part}.bin.z'), 'wb') as f:
                f.write(zlib.compress(data, 1))
            events.append(['ram', began, f'{label}_{part}', ended, memory['start']])
            lines.append(f'{time.monotonic() - start:8.2f} s  frame {began:6d}  memory {label}_{part} (to frame {ended})')

    # Exact frames (default): PCSX2 paused through its hotkeys on the control pad, frame by frame.
    def wait_status(wanted, seconds=5.0):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            if pine.status() == wanted:
                return True
            time.sleep(0.01)
        return False

    fast = [False]  # the speed limit taken off (exact mode, between the exact moments)

    def set_fast(on):
        if exact and control and args.fast_between and fast[0] != on:
            control.tap('SQUARE', 0.05)  # ToggleFrameLimit (SDL-1/FaceWest)
            fast[0] = on
            time.sleep(0.3)

    def pause():
        """Paused, at the console's speed (frames advanced then are shown); the frame it holds."""
        set_fast(False)
        if pine.status() != 1:
            control.tap('CROSS', 0.05)
            if not wait_status(1):
                raise RuntimeError('PCSX2 did not pause (its TogglePause hotkey on the control pad)')
        return pine.read32(frame_word)

    def resume():
        if pine.status() == 1:
            control.tap('CROSS', 0.05)
            if not wait_status(0):
                raise RuntimeError('PCSX2 did not run again (its TogglePause hotkey on the control pad)')
        set_fast(True)

    def advance():
        """One frame on (paused): the game's counter after it."""
        before = pine.read32(frame_word)
        control.tap('CIRCLE', 0.05)
        deadline = time.monotonic() + 3.0
        after = before
        while after == before and time.monotonic() < deadline:
            time.sleep(0.005)
            after = pine.read32(frame_word)
        if after == before:
            raise RuntimeError(f'PCSX2 did not advance a frame from {before} (its FrameAdvance hotkey on the control pad)')
        time.sleep(0.05)
        return pine.read32(frame_word)

    def exact_shot(label):
        """Paused, the screenshot asked, one frame on: PCSX2 writes it with that frame's picture (none is written while
        paused). Left paused. The frame, or None."""
        pause()
        before = set(os.listdir(shots_dir))
        # The screenshot's button held long enough for PCSX2 to see it while paused (it reads its inputs at its own
        # pace, slower when paused): asked after the frame advance, it waits for the next picture, which comes only
        # once PCSX2 runs again (12/12: 0.1 s was too short, the trial's 0.2 s was enough).
        pad.tap('GUIDE', 0.15)
        time.sleep(0.5)
        at = advance()
        deadline = time.monotonic() + 10.0
        while time.monotonic() < deadline:
            new = [f for f in os.listdir(shots_dir) if f not in before and f not in known and f.endswith('.png')]
            if new and png_whole(os.path.join(shots_dir, new[0])):
                os.rename(os.path.join(shots_dir, new[0]), os.path.join(shots_dir, f'{label}.png'))
                known.add(f'{label}.png')
                lines.append(f'{time.monotonic() - start:8.2f} s  frame {at:6d}  screenshot {label}.png (exact)')
                return at
            time.sleep(0.01)
        lines.append(f'{time.monotonic() - start:8.2f} s  frame {at:6d}  screenshot {label} never written')
        return None

    def exact_memory(label, at):
        """The game's memory read on the screenshot's frame (paused), and once more a frame later: what changes
        between the two is moving data. Left paused."""
        import zlib
        if memory is None:
            return
        os.makedirs(ram_dir, exist_ok=True)
        for part in 'ab':
            if part == 'b':
                at = advance()
            data = pine.read_block(memory['start'], memory['end'] - memory['start'])
            with open(os.path.join(ram_dir, f'{label}_{part}.bin.z'), 'wb') as f:
                f.write(zlib.compress(data, 1))
            events.append(['ram', at, f'{label}_{part}', at, memory['start']])
            lines.append(f'{time.monotonic() - start:8.2f} s  frame {at:6d}  memory {label}_{part} (exact)')

    def exact_still(label):
        """Until the picture rests: every 100 frames (within route.STILL_WITHIN of the first) a short burst of CAL exact
        screenshots of consecutive frames, kept as <label>-cal<n>.png and <label>-cal<n>__b<k>.png: the moments of the
        screen the port's lag is measured on (port.py: the burst that moves most of a screen sets that screen's lag;
        12/12: one lag a screen, the same from 300 to 520 frames into the title, checked by eye). Rest: the first
        pictures of two bursts in a row nearly the same. Left paused. The last burst's frame, or None."""
        import shots as pictures
        step = max(routes.STILL_STEP, 100)
        previous, first, index, at = None, None, 0, None
        while True:
            name = f'{label}-cal{index}'
            at = exact_shot(name)
            if at is None:
                return None
            events.append(['cal', at, name])
            for _ in range(CAL - 1):
                extra = exact_shot(f'{name}__next')
                if extra is None:
                    break
                os.replace(os.path.join(shots_dir, f'{name}__next.png'), os.path.join(shots_dir, f'{name}__b{extra - at}.png'))
                known.add(f'{name}__b{extra - at}.png')
            first = at if first is None else first
            current = pictures.prepare(os.path.join(shots_dir, name + '.png'))
            if previous is not None and pictures.nearly_same(previous, current, routes.STILL_CLEAR):
                break
            if at - first + step > routes.STILL_WITHIN:
                lines.append(f'screenshot {label}: the picture never came to rest (frames {first} to {at})')
                break
            previous, index = current, index + 1
            resume()
            while pine.read32(frame_word) < at + step - 1:
                time.sleep(0.002)
        lines.append(f'{time.monotonic() - start:8.2f} s  frame {at:6d}  {label}: {index + 1} burst(s) of {CAL} to measure '
                     f'the lag, until the picture rests')
        return at

    def exact_burst(label, settle=False):
        """The screenshot as a burst (12/12, the capture test): BURST exact screenshots of consecutive frames, the first
        as <label>.png and the others as <label>__b<frames after the first>.png, the game's memory read on the first
        one (and the frame after it: exact_memory). The port's frame is then found for the whole burst at once
        (shots.burst_choice), which one picture alone could not where the screen moves little. settle: frames left to
        settle: a "shot ... still": first the picture left to rest (exact_still: within route.STILL_WITHIN frames).
        Left paused. The first one's frame, or None."""
        if settle:
            # Until the picture rests, as before the bursts (12/12: a fixed 120 frames took the mode menu's
            # screenshot while PCSX2 still loaded it, black, and the press after it was lost: PCSX2 never reached
            # Solo). Its pictures are not kept: the burst starts on the frame after.
            if exact_still(label) is None:
                return None
        first = exact_shot(label)
        if first is None:
            return None
        events.append(['shot', first, label])  # before its memory: what follows the screenshot
        exact_memory(label, first)
        taken = 1
        for _ in range(BURST - 1):
            name = f'{label}__burst'
            at = exact_shot(name)
            if at is None:
                break
            os.replace(os.path.join(shots_dir, name + '.png'), os.path.join(shots_dir, f'{label}__b{at - first}.png'))
            known.add(f'{label}__b{at - first}.png')
            taken += 1
        lines.append(f'{time.monotonic() - start:8.2f} s  frame {first:6d}  screenshot {label}.png (exact, a burst of {taken})')
        return first

    def exact_press(button, held):
        """Paused, the button down, held frames on frame by frame, let go, running again: the press lands on exactly
        these frames. (the frame it went down at, the frame it was let go at)."""
        down = pause()
        pad.set(button, True)
        time.sleep(0.05)
        at = down
        for _ in range(max(1, held)):
            at = advance()
        pad.set(button, False)
        time.sleep(0.05)
        resume()
        return down, at

    lines = []
    try:
        pine = Pine(timeout=60.0)
        lines.append(f'PCSX2 {pine.version()}')
        lines.append(f'card {args.card or "empty"} ({len(saves)} save(s)): {cards}')
        serial = None
        start = time.monotonic()
        scene, frame, polls = None, 0, 0
        last_frame, last_change = None, time.monotonic()
        while time.monotonic() - start < args.timeout:
            if pcsx2.poll() is not None:
                lines.append(f'PCSX2 CLOSED before the end (code {pcsx2.returncode})')
                break
            if serial is None:
                try:  # the disc's serial, once PCSX2 has it running (asked too early, PINE says no)
                    serial = pine.game_id()
                    lines.append(f'game {serial}')
                    if exact and control:
                        set_fast(True)  # without the speed limit until the first exact moment
                    if serial != game['game']['serial']:
                        lines.append(f'not the game of {game["path"]} ({game["game"]["serial"]}): stopped')
                        break
                except RuntimeError:
                    pass
            try:  # refused until the game runs (PCSX2 still starting it)
                frame = pine.read32(frame_word)
                now = pine.read32(scene_word)
            except RuntimeError:
                time.sleep(0.05)
                continue
            polls += 1
            # The watchdog: the game's frame counter stuck (a hang, a crash PCSX2 survives) ends the run.
            if frame != last_frame:
                last_frame, last_change = frame, time.monotonic()
            elif time.monotonic() - last_change > args.stall:
                lines.append(f'{time.monotonic() - start:8.2f} s  frame {frame:6d}  STALLED: no new frame for '
                             f'{args.stall:.0f} s (scene 0x{now:x})')
                print(lines[-1], flush=True)
                break
            if now != scene:
                line = f'{time.monotonic() - start:8.2f} s  frame {frame:6d}  scene 0x{now:x}'
                lines.append(line)
                print(line, flush=True)
                scene = now
                events.append(['scene', frame, now])
            # Presses and screenshots, on the game's frame counter (a press lands within a frame or so: the pad is
            # read by PCSX2 at its own pace).
            while presses and frame >= presses[0][0]:
                at, button, held = presses.pop(0)
                pad.set(button, True)
                events.append(['down', frame, button])
                releases.append((frame + held, button))
                lines.append(f'{time.monotonic() - start:8.2f} s  frame {frame:6d}  press {button} (asked {at}, {held} frames)')
            for item in [r for r in releases if frame >= r[0]]:
                pad.set(item[1], False)
                events.append(['up', frame, item[1]])
                releases.remove(item)
            if shots and frame >= shots[0]:
                name = f'frame_{shots.pop(0)}'
                at = take_shot(name)
                if at is not None:
                    events.append(['shot', at, name])
            if live:
                try:
                    for action, what in live.update(frame, now):
                        if exact and action == 'down':
                            held = (live.release[0] - frame) if live.release else routes.DEFAULT_HOLD
                            down, up = exact_press(what, held)
                            events.append(['down', down, what])
                            events.append(['up', up, what])
                            live.release = None  # let go already, on its frame
                            frame = up
                        elif exact and action == 'up':
                            pass
                        elif exact:
                            exact_burst(what, action == 'still')
                            resume()
                        elif action == 'down':
                            pad.set(what, True)
                            events.append(['down', frame, what])
                        elif action == 'up':
                            pad.set(what, False)
                            events.append(['up', frame, what])
                        else:
                            at = take_still(what) if action == 'still' else take_shot(what)
                            if at is not None:
                                events.append(['shot', at, what])
                                read_memory(what)
                        lines.append(f'{time.monotonic() - start:8.2f} s  frame {frame:6d}  route: {action} {what}')
                except routes.RouteError as e:
                    lines.append(f'route stopped: {e}')
                    print(lines[-1], flush=True)
                    live = None
                    break
                except RuntimeError as e:  # an exact frame not reached (pause, frame advance)
                    lines.append(f'route stopped: exact frames: {e}')
                    print(lines[-1], flush=True)
                    live = None
                    break
                if live.finished():
                    lines.append(f'{time.monotonic() - start:8.2f} s  frame {frame:6d}  route done')
                    finished = True
                    break
            if frame >= args.frames:
                lines.append(f'{time.monotonic() - start:8.2f} s  frame {frame:6d}  stop ({polls} reads, '
                             f'status {STATUS_NAMES.get(pine.status(), "?")})')
                break
            time.sleep(0.002)
        else:
            lines.append(f'timeout after {args.timeout:.0f} s at frame {frame}')
        pine.close()
    finally:
        if pad:
            pad.close()
        if control:
            control.close()
        pcsx2.terminate()
        try:
            pcsx2.wait(15)
        except subprocess.TimeoutExpired:
            pcsx2.kill()
        if compositor:
            compositor.close()
        with open(out_path, 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
        with open(timeline_path, 'w', encoding='utf-8') as f:
            json.dump({'run': os.path.dirname(cards), 'route': args.route or '', 'complete': finished,
                       'ram': ram_dir if os.path.isdir(ram_dir) else '', 'memory': memory, 'events': events}, f, indent=0)
        print(f'written: {out_path}')


if __name__ == '__main__':
    main()

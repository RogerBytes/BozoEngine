#!/usr/bin/env python3
"""Does the bench capture the frame it says? A short test, to run before the bench (and after any change to it).

No route, no press, no automatic lining up: a screen without chance whose pictures move on every frame (SC3: the title
screen, scene 0x6, its asteroids), and

  - PCSX2: paused INTO frames after that screen came, then SHOTS exact screenshots of consecutive frames (screenshot
    asked, one frame advanced: the picture of the frame advanced to), each with its frame counter;
  - the port: run once to find the frame that screen comes on (it is deterministic), then again with a capture of every
    frame from REACH before to REACH after the same moments (lockstep: each capture named by its own frame);
  - every PCSX2 picture that moves compared with every port picture.

The capture is right when one lag fits every moving PCSX2 frame: its port picture at that lag as close as the closest
(the load before the screen's picture differs between PCSX2 and the port: a lag, the same for all; a film's picture
shown on two frames fits two lags). The verdict is one line: OK, FAILED with the frames that do not fit, or
INCONCLUSIVE when too few PCSX2 pictures change there. The intro is skipped (START) on both sides.

  python3 capture_test.py            about two minutes; nothing to press, nothing to watch, no window (needs weston)
  python3 capture_test.py --visible  the same with the windows shown

Written: results/<game>/capture_test.txt (the verdict and each frame), and the pictures in the two run folders.
"""
import datetime
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bench_game  # noqa: E402
import probe  # noqa: E402
import vpad  # noqa: E402
from pine import Pine  # noqa: E402
import shots  # noqa: E402

CONTROL_PRODUCT = 0x5344  # the second pad: PCSX2's hotkeys only (its port 2 empty: the game never sees it)
SCREEN = 0x6              # the title screen: the asteroids behind it move on every frame, the same every boot (12/12:
                          # two PCSX2 runs, the same picture to the bit at the same frame)
SKIP = 0xC                # the intro film, skipped: START SKIP_AFTER frames into it, held SKIP_HELD frames
SKIP_AFTER = 60
SKIP_HELD = 6
INTO = 300                # frames into the title screen before the first screenshot
LATE = 520                # frames into it for the later screenshot (the console's time checked there)
SHOTS = 20                # consecutive frames
REACH = 100               # the port's captures this far either side of the same moments


def pcsx2_shots(game, lines, hidden=False):
    """PCSX2 to the screen, then SHOTS exact screenshots: (run folder, the screen's frame, [(frame, path)])."""
    iso = game.get('pcsx2', {}).get('iso', '')
    frame_word, scene_word = game['anchors']['frame'], game['anchors']['scene']
    for path, what in ((probe.APPIMAGE, 'the PCSX2 AppImage'), (iso, "the game's ISO"), (probe.INI, "PCSX2's settings")):
        if not path or not os.path.exists(path):
            raise SystemExit(f'not found: {what}: {path}')
    backup = probe.INI + '.bench-backup'
    if not os.path.exists(backup):
        shutil.copy2(probe.INI, backup)
    memcard = bench_game.memcard()
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    run = os.path.join(game['runs'], f'{stamp}-pcsx2-capture-test')
    cards, shots_dir = os.path.join(run, 'memcards'), os.path.join(run, 'shots')
    for d in (cards, shots_dir):
        os.makedirs(d)
    with open(os.path.join(cards, 'Mcd001.ps2'), 'wb') as f:
        f.write(memcard.build_card(bench_game.card_saves(game['card'], memcard)))
    settings = dict(probe.SETTINGS)
    settings['SPU2/Output'] = {'OutputMuted': 'true', 'OutputVolume': '100'}
    settings.update(probe.PAD_SETTINGS)
    settings['Hotkeys'] = {'Screenshot': 'SDL-0/Guide', 'TogglePause': 'SDL-1/FaceSouth', 'FrameAdvance': 'SDL-1/FaceEast'}
    settings['Folders'] = {'MemoryCards': cards, 'Snapshots': shots_dir}
    settings['MemoryCards'] = {'Slot1_Enable': 'true', 'Slot1_Filename': 'Mcd001.ps2', 'Slot2_Enable': 'false'}
    environment = dict(os.environ)
    environment.update(probe.PAD_ENVIRONMENT)
    environment['SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT'] = (f'0x{vpad.KIND_VENDOR:04x}/0x{vpad.KIND_PRODUCT:04x},'
                                                               f'0x{vpad.KIND_VENDOR:04x}/0x{CONTROL_PRODUCT:04x}')

    pad = vpad.VirtualPad()  # first: SDL-0, the game's (its screenshot button)
    time.sleep(0.5)
    control = vpad.VirtualPad(product=CONTROL_PRODUCT, name=b'BozoEngine bench control')  # SDL-1: pause, advance
    probe.set_ini(probe.INI, settings)
    compositor = None
    if hidden:  # PCSX2 in a compositor without a screen (headless.py)
        import headless
        compositor = headless.Compositor()
        environment = compositor.environment(environment)
        lines.append(f'PCSX2 hidden: weston headless ({compositor.renderer})')
    pcsx2 = subprocess.Popen([probe.APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL, env=probe.pcsx2_env(environment))
    taken, late = [], None
    try:
        pine = Pine(timeout=60.0)

        def status_is(want):
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline:
                if pine.status() == want:
                    return True
                time.sleep(0.02)
            return False

        def advance():
            before = pine.read32(frame_word)
            control.tap('CIRCLE', 0.05)  # FrameAdvance
            deadline = time.monotonic() + 3
            after = before
            while after == before and time.monotonic() < deadline:
                time.sleep(0.01)
                after = pine.read32(frame_word)
            time.sleep(0.1)
            return pine.read32(frame_word)

        came = intro = None
        skipped = False
        start = time.monotonic()
        while True:
            if time.monotonic() - start > 150:
                raise SystemExit(f'PCSX2: screen 0x{SCREEN:x} never came')
            try:
                frame, scene = pine.read32(frame_word), pine.read32(scene_word)
            except RuntimeError:
                time.sleep(0.05)
                continue
            if intro is None and scene == SKIP:
                intro = frame
            if intro is not None and not skipped and frame >= intro + SKIP_AFTER:
                pad.set('START', True)  # the intro skipped
                time.sleep(SKIP_HELD / 50 + 0.02)
                pad.set('START', False)
                skipped = True
                lines.append(f'PCSX2: intro (screen 0x{SKIP:x} at frame {intro}) skipped with START at frame {frame}')
            if came is None and scene == SCREEN:
                came = frame
                lines.append(f'PCSX2: screen 0x{SCREEN:x} at frame {came}')
            if came is not None and frame >= came + INTO - 2:
                break
            time.sleep(0.002)
        control.tap('CROSS', 0.05)  # TogglePause
        if not status_is(1):
            raise SystemExit('PCSX2 did not pause (its TogglePause hotkey on the second pad)')
        lines.append(f'PCSX2: paused at frame {pine.read32(frame_word)}')
        known = set(os.listdir(shots_dir))

        def shot():
            pad.tap('GUIDE', 0.15)  # the screenshot, written with the next picture shown
            time.sleep(0.5)
            at = advance()
            deadline = time.monotonic() + 10
            path = None
            while time.monotonic() < deadline and path is None:
                new = [f for f in os.listdir(shots_dir) if f not in known and f.endswith('.png')]
                if new and probe.png_whole(os.path.join(shots_dir, new[0])):
                    path = os.path.join(shots_dir, f'shot_{at}.png')
                    os.rename(os.path.join(shots_dir, new[0]), path)
                    known.add(os.path.basename(path))
                time.sleep(0.01)
            if path is None:
                raise SystemExit(f'PCSX2: the screenshot at frame {at} was never written')
            return at, path
        for k in range(SHOTS):
            taken.append(shot())
        # Later on the same screen, where the pictures alone chose wrong (12/12: the bench at 520 frames in): one exact
        # screenshot, its port frame then given by the console's time (the vblanks) and shown to be checked by eye.
        control.tap('CROSS', 0.05)  # running again
        while pine.read32(frame_word) < came + LATE - 2:
            time.sleep(0.002)
        control.tap('CROSS', 0.05)  # paused
        if not status_is(1):
            raise SystemExit('PCSX2 did not pause again')
        late = shot()
        pine.close()
    finally:
        pad.close()
        control.close()
        pcsx2.terminate()
        try:
            pcsx2.wait(15)
        except subprocess.TimeoutExpired:
            pcsx2.kill()
        if compositor:
            compositor.close()
    return run, came, taken, late


def port_run(game_arg, frames, shots, name, script=None, hidden=False, ram=None, vblanks=False):
    """port.py run once: (run folder, {scene: first frame}). shots: game frames to capture; script: its pad script."""
    command = [sys.executable, os.path.join(HERE, 'port.py'), '--frames', str(frames), '--name', name]
    if game_arg:
        command += ['--game', game_arg]
    if not hidden:
        command.append('--visible')  # port.py hides its window by default
    script_path = None
    if script:
        import tempfile
        with tempfile.NamedTemporaryFile('w', suffix='.txt', delete=False) as f:
            f.write(script + '\n')
        script_path = f.name
        command += ['--pad-script', script_path]
    if shots:
        command += ['--shots', ','.join(str(f) for f in shots)]
    if ram:
        command += ['--ram', ','.join(str(f) for f in ram)]
    if vblanks:
        command.append('--vblank-log')
    try:
        out = subprocess.run(command, capture_output=True, text=True)
    finally:
        if script_path:
            os.remove(script_path)
    run = next((line.split('the run:', 1)[1].strip() for line in out.stdout.splitlines() if 'the run:' in line), None)
    if out.returncode != 0 or not run:
        raise SystemExit(f'the port did not run:\n{out.stdout}\n{out.stderr}')
    scenes = {}
    for line in out.stdout.splitlines():
        m = re.match(r'\s*frame\s+(\d+)\s+scene\s+0x([0-9a-f]+)', line)
        if m:
            scenes.setdefault(int(m.group(2), 16), int(m.group(1)))
    times = {}
    log = os.path.join(run, 'port.log')
    if vblanks and os.path.isfile(log):
        for raw in open(log, encoding='utf-8', errors='replace'):
            m = re.search(r'\[bench\] frame (\d+) vblanks (\d+)', raw)
            if m:
                times[int(m.group(1))] = int(m.group(2))
    return run, scenes, times


# The comparison: shots.py's, the one the bench chooses its frames with (one function for both: 12/12, the bench had
# kept another and chose 9 frames off).
picture = shots.frame_picture
difference = shots.frame_difference


def main():
    import argparse
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--visible', action='store_true',
                        help='the windows shown (default: none on the desktop, PCSX2 in weston without a screen, the port '
                             'hidden by the engine; 12/12: the same frames either way)')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    args.hidden = not args.visible
    game = bench_game.load(args.game)
    lines = []

    def say(text):
        lines.append(text)
        print(text, flush=True)

    print('PCSX2 ...', flush=True)
    run_p, came_p, taken, late = pcsx2_shots(game, lines, args.hidden)
    for line in lines:
        print(line, flush=True)
    print('the port ...', flush=True)
    # The intro skipped the same way: START SKIP_AFTER frames into it (the port's frames to it found first).
    _, scenes, _ = port_run(args.game, came_p + 200, None, 'capture-test-intro', hidden=args.hidden)
    if SKIP not in scenes:
        raise SystemExit(f'the port: screen 0x{SKIP:x} (the intro) never came')
    script = f'{scenes[SKIP] + SKIP_AFTER}:START/{SKIP_HELD}'
    say(f'the port: intro at frame {scenes[SKIP]}, skipped with START at frame {scenes[SKIP] + SKIP_AFTER}')
    _, scenes, _ = port_run(args.game, scenes[SKIP] + SKIP_AFTER + LATE + 200, None, 'capture-test-scenes', script,
                         hidden=args.hidden)
    if SCREEN not in scenes:
        raise SystemExit(f'the port: screen 0x{SCREEN:x} never came')
    came_q = scenes[SCREEN]
    say(f'the port: screen 0x{SCREEN:x} at frame {came_q}')
    # The same moments in the port (counted from the screen), REACH either side.
    moments = [came_q + (at - came_p) for at, _ in taken]
    late_moment = came_q + (late[0] - came_p)
    wanted = list(range(max(1, moments[0] - REACH), moments[-1] + REACH + 1))
    wanted += [f for f in range(late_moment - REACH, late_moment + REACH + 1) if f not in wanted]
    ram_frames = []  # (12/12: no clock shared by both sides in the game's memory: the frames are found by pictures)
    run_q, _, times = port_run(args.game, max(wanted) + 5, wanted, 'capture-test', script, hidden=args.hidden,
                                ram=ram_frames, vblanks=True)
    import json
    shots_q = os.path.join(run_q, 'shots')
    shown = json.load(open(os.path.join(shots_q, 'frames.json'), encoding='utf-8'))
    port = {}
    for label, frame in shown.items():
        if frame not in port:
            port[frame] = picture(os.path.join(shots_q, f'{label}.png'))
    if not port:
        raise SystemExit('the port: no capture written')
    frames_q = sorted(port)
    gaps = [f for f in range(frames_q[0], frames_q[-1] + 1) if f not in port]
    say(f'the port: {len(port)} captures, frames {frames_q[0]} to {frames_q[-1]}'
        + (f'; MISSING {len(gaps)}: {gaps[:10]}' if gaps else ', none missing'))

    pcsx2 = [(at, picture(path)) for at, path in taken]
    # Only PCSX2 frames whose picture differs from the one before and the one after tell frames apart.
    MOVES = 0.2
    # (A film's picture lasts two frames: a frame that differs from one side moves.)
    moving = [k for k in range(len(pcsx2))
              if (k > 0 and difference(pcsx2[k - 1][1], pcsx2[k][1]) > MOVES)
              or (k < len(pcsx2) - 1 and difference(pcsx2[k][1], pcsx2[k + 1][1]) > MOVES)]
    say(f'PCSX2: {len(moving)} of its {len(pcsx2)} frames move (differ from a frame beside them)')
    if len(moving) < 5:
        say(f'INCONCLUSIVE: too few PCSX2 frames move here ({len(moving)})')
        write(game, lines, run_p, run_q)
        return

    # Where the port's picture sits: found once, on a moving PCSX2 picture and its closest port frame.
    mid = pcsx2[moving[len(moving) // 2]][1]
    offset = shots.frame_offset(mid, list(port.values()))
    say(f"the port's picture moved by {offset[0]:+d},{offset[1]:+d} (pixels at {shots.FRAME_SIZE[0]}x"
        f"{shots.FRAME_SIZE[1]}) to sit on PCSX2's")

    results, fits = [], []
    for k in moving:
        at, image = pcsx2[k]
        moment = moments[k]
        scores = {f: difference(image, port[f], offset) for f in frames_q}
        best = min(scores, key=scores.get)
        # Every lag whose port picture is as close as the closest (the same picture shown on two frames: two lags).
        near_best = {f - moment for f, v in scores.items() if v <= scores[best] * 1.02 + 0.02}
        second = min((v for f, v in scores.items() if f - moment not in near_best), default=float('inf'))
        results.append((at, moment, best, scores[best], second))
        fits.append(near_best)
        say(f'PCSX2 frame {at}: closest port frame {best} (lag {best - moment:+d}'
            + (f', equally close: {", ".join(f"{l:+d}" for l in sorted(near_best) if l != best - moment)}'
               if len(near_best) > 1 else '')
            + f'), difference {scores[best]:.2f}, next closest {second:.2f}')

    common = set.intersection(*fits) if fits else set()
    lags = [best - moment for _, moment, best, _, _ in results]
    usual = max(set(lags), key=lags.count)
    edge = [at for at, _, best, _, _ in results if best in (frames_q[0], frames_q[-1])]
    found = {best for _, _, best, _, _ in results}
    if len(found) <= 2:
        verdict = (f'FAILED: every moving PCSX2 frame closest to the same port picture (frames {sorted(found)}): the '
                   f'two do not show the same thing there')
    elif edge:
        verdict = f'FAILED: the closest port picture at the edge of its captures for PCSX2 frames {edge} (the lag is ' \
                  f'larger than {REACH} frames)'
    elif common:
        verdict = (f'OK: {len(results)}/{len(results)} moving frames found at the same lag '
                   f'({", ".join(f"{l:+d}" for l in sorted(common))})')
    else:
        off = [(r[0], r[2] - r[1]) for r, fit in zip(results, fits) if usual not in fit]
        verdict = (f'FAILED: {len(results) - len(off)}/{len(results)} moving frames at lag {usual:+d}; the others: '
                   + ', '.join(f'{at} at {lag:+d}' for at, lag in off))
    # The bench's own choice (shots.burst_choice), on the same pictures: it must give the same lag.
    burst = [(at - pcsx2[0][0], image) for at, image in pcsx2]
    chosen, _ = shots.burst_choice(burst, port, offset)
    if chosen is None:
        verdict += '; the bench\'s burst choice found no place for the burst'
    else:
        bench_lag = chosen - moments[0]
        say(f'the bench\'s choice (the whole burst at once): port frame {chosen} for PCSX2 frame {pcsx2[0][0]} '
            f'(lag {bench_lag:+d})')
        if verdict.startswith('OK') and bench_lag not in common:
            verdict = f'FAILED: the bench\'s burst choice gives lag {bench_lag:+d}, the frames one by one {sorted(common)}'
    if gaps:
        verdict += f' (port frames without a new picture: {len(gaps)})'
    say(verdict)
    if chosen is not None:
        late_check(game, say, times, came_p, came_q, pcsx2[0][0], chosen, late, late_moment, shown, shots_q)
    write(game, lines, run_p, run_q)


def late_check(game, say, times, came_p, came_q, first_p, first_q, late, late_moment, shown, shots_q):
    """The console's time as the way to line the two up: on the frames the pictures pair up (first_p -> first_q, the
    burst), how many vblanks the port counted from the screen's start against PCSX2's frames from it (PCSX2 runs a frame
    a vblank there); the same difference carried to the later moment gives its port frame. A sheet of PCSX2's later
    picture beside that port frame, to be checked by eye (results/<game>/capture_test_late.png)."""
    if not times or came_q not in times or first_q not in times:
        say('time: the port logged no vblanks (the --vblank-log build is needed)')
        return
    since_q = lambda f: times[f] - times[came_q]
    gap = since_q(first_q) - (first_p - came_p)  # the port's vblanks from the screen's start, beyond PCSX2's frames
    want = (late[0] - came_p) + gap
    candidates = [f for f in times if f >= came_q and f in shown.values()]
    if not candidates:
        say('time: no port capture around the later moment')
        return
    by_time = min(candidates, key=lambda f: (abs(since_q(f) - want), f))
    by_frame = late_moment + (first_q - (came_q + (first_p - came_p)))
    say(f'time: at the pair {first_p} -> {first_q} the port had counted {since_q(first_q)} vblanks from the screen\'s '
        f'start against PCSX2\'s {first_p - came_p} frames ({gap:+d}); PCSX2\'s later frame {late[0]} '
        f'({late[0] - came_p} frames in): the port\'s frame by the time {by_time} ({since_q(by_time)} vblanks in), by the '
        f'frames (the same lag) {by_frame}')
    say(f'time: the port\'s vblanks a frame from the screen\'s start to the later moment: '
        f'{(since_q(by_time)) / max(1, by_time - came_q):.3f}')
    from PIL import Image, ImageDraw
    path = next((os.path.join(shots_q, f'{label}.png') for label, f in shown.items() if f == by_time), None)
    if not path:
        return
    w, h = 640, 480
    sheet = Image.new('RGB', (2 * w, h + 24), (25, 25, 25))
    d = ImageDraw.Draw(sheet)
    with Image.open(late[1]) as im:
        sheet.paste(im.convert('RGB').resize((w, h)), (0, 24))
    with Image.open(path) as im:
        sheet.paste(im.convert('RGB').resize((w, h)), (w, 24))
    d.text((6, 5), f'PCSX2 frame {late[0]}', fill=(255, 255, 0))
    d.text((w + 6, 5), f'port frame {by_time} (by the time)', fill=(255, 255, 0))
    out = os.path.join(game['results'], 'capture_test_late.png')
    sheet.save(out)
    say(f'time: the sheet to check by eye: {out}')


def write(game, lines, run_p, run_q):
    lines.append(f'PCSX2 run: {run_p}\nport run: {run_q}')
    print(lines[-1])
    out = os.path.join(game['results'], 'capture_test.txt')
    with open(out, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    print(f'written: {out}')


if __name__ == '__main__':
    main()

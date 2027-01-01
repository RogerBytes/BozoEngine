#!/usr/bin/env python3
"""A trial: PCSX2 paused on an exact frame of the game, its screenshot and memory taken there, then frame by frame.

Today a PCSX2 screenshot is asked while the game runs and shows a frame a little later than the one counted when its
button went down: the bench lines the port's pictures up on it by searching (shots.align), to within a frame or two.
This trial checks whether PCSX2 can be held on an exact frame instead, through its own hotkeys pressed by a second
virtual pad (PINE has no pause and no frame advance):

  - "TogglePause" and "FrameAdvance" bound to a second pad (its own USB product id: PCSX2 sees it as SDL-1, its port 2
    empty, so the game never sees it);
  - the game booted to its title screen (the intro film skipped with START), left 300 frames;
  - paused: the game's frame counter read through PINE several times over a second (it must not move), PINE's status
    (it must say paused), a screenshot, the game's memory;
  - then FRAME_STEPS frame advances, each one: the counter (it must go up by one, or by a known step), a screenshot;
  - unpaused: the counter must run again.

The result: results/<game>/exact_test.txt (each step: the frame, the screenshot, how much it differs from the one
before), and results/<game>/pcsx2_timeline.json as probe.py writes it (the screens, the START press, a screenshot per
step at its exact frame): `python3 port.py --follow results/<game>/pcsx2_timeline.json` then lines the port up on each
step (port.py's alignment). If PCSX2's steps are exact, the port's pictures found for them are consecutive frames.

  python3 exact_test.py          the trial (about two minutes; nothing to press)
"""
import datetime
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bench_game  # noqa: E402
import ps2_disc  # noqa: E402
import probe  # noqa: E402
import vpad  # noqa: E402
from pine import Pine  # noqa: E402

CONTROL_PRODUCT = 0x5344  # the second pad: hotkeys only
FRAME_STEPS = 6
SETTLE = 300  # frames left on the title screen before pausing


def main():
    import argparse
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    bench_game.add_argument(parser)
    args = parser.parse_args()
    game = bench_game.load(args.game)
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
    run = os.path.join(game['runs'], f'{stamp}-pcsx2-exact')
    cards, shots_dir, ram_dir = (os.path.join(run, n) for n in ('memcards', 'shots', 'ram'))
    for d in (cards, shots_dir, ram_dir):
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
    memory = ps2_disc.game_memory(iso)

    lines, events, steps = [], [], []
    pad = vpad.VirtualPad()            # made first: SDL-0, the game's
    time.sleep(0.5)
    control = vpad.VirtualPad(product=CONTROL_PRODUCT, name=b'BozoEngine bench control')  # SDL-1, the hotkeys
    probe.set_ini(probe.INI, settings)
    pcsx2 = subprocess.Popen([probe.APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL, env=probe.pcsx2_env(environment))
    known = set()

    def say(text):
        lines.append(text)
        print(text, flush=True)

    def advance():
        """One frame on (FrameAdvance): the game's counter after it."""
        before = pine.read32(frame_word)
        control.tap('CIRCLE', 0.05)  # FrameAdvance (SDL-1/FaceEast)
        deadline = time.monotonic() + 3
        after = before
        while after == before and time.monotonic() < deadline:
            time.sleep(0.01)
            after = pine.read32(frame_word)
        time.sleep(0.2)
        after = pine.read32(frame_word)
        if after == before:
            say(f'FrameAdvance moved nothing (frame {before})')
        return after

    def screenshot(label):
        """Asked while paused, then one frame on: PCSX2 writes a screenshot with the next picture it shows (paused, it
        shows none: 2026-12-12, nothing written). The picture is the frame advanced to. Returns (written, frame)."""
        before = set(os.listdir(shots_dir))
        pad.tap('GUIDE', 0.05)
        time.sleep(0.2)
        at = advance()
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            new = [f for f in os.listdir(shots_dir) if f not in before and f not in known and f.endswith('.png')]
            if new and probe.png_whole(os.path.join(shots_dir, new[0])):
                os.rename(os.path.join(shots_dir, new[0]), os.path.join(shots_dir, label + '.png'))
                known.add(label + '.png')
                return True, at
            time.sleep(0.02)
        return False, at

    try:
        pine = Pine(timeout=60.0)
        frame = scene = None
        start = time.monotonic()
        # The boot, to the intro film; START to skip it (held 6 frames), then the title screen.
        while time.monotonic() - start < 180:
            try:
                frame, now = pine.read32(frame_word), pine.read32(scene_word)
            except RuntimeError:
                time.sleep(0.05)
                continue
            if now != scene:
                scene = now
                events.append(['scene', frame, now])
                say(f'frame {frame:6d}  scene 0x{now:x}')
            if now == 0xC and not any(e[0] == 'down' for e in events) and frame >= next(e[1] for e in events if e[0] == 'scene' and e[2] == 0xC) + 60:
                pad.set('START', True)
                events.append(['down', frame, 'START'])
                time.sleep(0.1)
                pad.set('START', False)
                events.append(['up', pine.read32(frame_word), 'START'])
            if now == 0x6 and frame >= next(e[1] for e in events if e[0] == 'scene' and e[2] == 0x6) + SETTLE:
                break
            time.sleep(0.002)
        else:
            raise SystemExit('the title screen never came (see the lines above)')

        # Paused: the counter must hold, PINE must say paused.
        control.tap('CROSS', 0.05)  # TogglePause (SDL-1/FaceSouth)
        held = []
        for _ in range(5):
            time.sleep(0.25)
            held.append(pine.read32(frame_word))
        status = pine.status()
        say(f'paused: PINE status {status} (1: paused), the frame counter over a second: {held}')
        if len(set(held[1:])) != 1:
            say('NOT HELD: the counter still moves (TogglePause not taken from the second pad?)')
        for k in range(FRAME_STEPS + 1):
            # Each step: the screenshot asked, one frame on (it is written with that frame's picture).
            label = f'step{k}'
            ok, at = screenshot(label)
            data = pine.read_block(memory['start'], memory['end'] - memory['start'])
            import zlib
            with open(os.path.join(ram_dir, f'{label}_a.bin.z'), 'wb') as f:
                f.write(zlib.compress(data, 1))
            again = pine.read32(frame_word)
            steps.append((label, at, ok, again))
            say(f'{label}: frame {at}, screenshot {"written" if ok else "NOT written"}, still frame {again} after it')
            if ok:
                events.append(['shot', at, label])
        control.tap('CROSS', 0.05)  # TogglePause again: running
        time.sleep(1.0)
        moving = pine.read32(frame_word) - steps[-1][1]
        say(f'unpaused: {moving} frames in a second ({"running" if moving > 10 else "NOT running"})')
        pine.close()
    finally:
        pad.close()
        control.close()
        pcsx2.terminate()
        try:
            pcsx2.wait(15)
        except subprocess.TimeoutExpired:
            pcsx2.kill()

    # How much each step's picture differs from the one before: they must differ (the title moves), if the screenshot
    # taken while paused is the frame shown then.
    import shots
    previous = None
    for label, at, ok, _ in steps:
        path = os.path.join(shots_dir, label + '.png')
        if not ok or not os.path.isfile(path):
            continue
        picture = shots.prepare(path)
        if previous is not None:
            _, _, mean, clear, _ = shots.measure(previous[1], picture)
            say(f'{previous[0]} -> {label}: mean difference {mean:.2f}, {clear * 100:.1f} % clearly (0: the same picture)')
        previous = (label, picture)
    with open(os.path.join(game['results'], 'exact_test.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    with open(os.path.join(game['results'], 'pcsx2_timeline.json'), 'w', encoding='utf-8') as f:
        json.dump({'run': run, 'route': 'exact_test', 'complete': True, 'ram': '', 'memory': memory, 'events': events},
                  f, indent=0)
    print(f'written: {os.path.join(game["results"], "exact_test.txt")}')


if __name__ == '__main__':
    main()

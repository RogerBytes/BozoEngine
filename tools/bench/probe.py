#!/usr/bin/env python3
"""The bench's PCSX2 run: the game booted in PCSX2 with no button pressed, each screen (the game's scene word) written
with the game's own frame counter when it comes, to compare with the port's run of the same boot (port.py, compare.py).

  python3 probe.py                 boot, follow the game up to frame 3000, then close PCSX2
  python3 probe.py --frames 6000   further
  python3 probe.py --card X.ps2    with a copy of this card (a .ps2, or a port card folder); default: an empty card
  python3 probe.py --game sc3_pal  the game's settings (games/*.toml; default: the only one there)

PCSX2 is the AppImage (~/AppImages/pcsx2.appimage), with its own settings (~/.config/PCSX2, apart from a Flatpak's):
the bench's PCSX2. The probe turns on what it needs there (PINE, fast boot) after a backup (PCSX2.ini.bench-backup,
once), and turns off the widescreen patches and cheats: the game as it is. Its memory card is a new one in the run's
folder (runs/<game>/<date>-pcsx2/memcards/Mcd001.ps2: empty, or the given card's saves), the same as port.py gives
the port; PCSX2's settings point to it (its second slot off). The disc must be the game's (its serial, checked).
The result: results/<game>/pcsx2_probe.txt.
"""
import argparse
import datetime
import os
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bench_game  # noqa: E402
from pine import Pine, DEFAULT_SLOT, STATUS_NAMES  # noqa: E402

HOME = os.path.expanduser('~')
APPIMAGE = os.path.join(HOME, 'AppImages', 'pcsx2.appimage')
INI = os.path.join(HOME, '.config', 'PCSX2', 'inis', 'PCSX2.ini')

SETTINGS = {
    'UI': {'StartPaused': 'false', 'PauseOnFocusLoss': 'false', 'ConfirmShutdown': 'false'},
    'EmuCore': {'EnablePINE': 'true', 'PINESlot': str(DEFAULT_SLOT), 'EnableFastBoot': 'true', 'EnableCheats': 'false',
                'EnableWideScreenPatches': 'false', 'EnableNoInterlacingPatches': 'false',
                'SaveStateOnShutdown': 'false'},
}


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
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--frames', type=int, default=3000, help="the game's frame to stop at (default 3000)")
    parser.add_argument('--timeout', type=float, default=600.0, help='seconds before giving up (default 600)')
    parser.add_argument('--card', help='a .ps2 card or a port card folder to start with (default: an empty card)')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    game = bench_game.load(args.game)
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
    settings['Folders'] = {'MemoryCards': cards}
    settings['MemoryCards'] = {'Slot1_Enable': 'true', 'Slot1_Filename': 'Mcd001.ps2', 'Slot2_Enable': 'false'}
    set_ini(INI, settings)

    out_path = os.path.join(game['results'], 'pcsx2_probe.txt')
    pcsx2 = subprocess.Popen([APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL)
    lines = []
    try:
        pine = Pine(timeout=60.0)
        lines.append(f'PCSX2 {pine.version()}')
        lines.append(f'card {args.card or "empty"} ({len(saves)} save(s)): {cards}')
        serial = None
        start = time.monotonic()
        scene, frame, polls = None, 0, 0
        while time.monotonic() - start < args.timeout:
            if pcsx2.poll() is not None:
                lines.append('PCSX2 closed before the end')
                break
            if serial is None:
                try:  # the disc's serial, once PCSX2 has it running (asked too early, PINE says no)
                    serial = pine.game_id()
                    lines.append(f'game {serial}')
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
            if now != scene:
                line = f'{time.monotonic() - start:8.2f} s  frame {frame:6d}  scene 0x{now:x}'
                lines.append(line)
                print(line, flush=True)
                scene = now
            if frame >= args.frames:
                lines.append(f'{time.monotonic() - start:8.2f} s  frame {frame:6d}  stop ({polls} reads, '
                             f'status {STATUS_NAMES.get(pine.status(), "?")})')
                break
            time.sleep(0.002)
        else:
            lines.append(f'timeout after {args.timeout:.0f} s at frame {frame}')
        pine.close()
    finally:
        pcsx2.terminate()
        try:
            pcsx2.wait(15)
        except subprocess.TimeoutExpired:
            pcsx2.kill()
        with open(out_path, 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
        print(f'written: {out_path}')


if __name__ == '__main__':
    main()

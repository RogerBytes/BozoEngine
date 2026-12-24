#!/usr/bin/env python3
"""A record's presses moved to the port's new pace: the same record played by the port with other options (a bench
option that changes how long its loads last, e.g. --port-env PS2X_CD_TIMED=1), each press kept at the same count of
frames from the start of its screen, screen after screen, until the port's screens come where the presses expect them.
Written as a new record (games/<game>/records/NEW): replay.py NEW with the same options then.

  python3 retime.py partie3 --port-env PS2X_CD_TIMED=1 --field-per-frame          -> the record partie3-retimed
  python3 retime.py partie3 --port-env PS2X_CD_TIMED=1 --field-per-frame --out partie3-cd
  python3 replay.py partie3 --retime partie3-cd --port-env PS2X_CD_TIMED=1 --field-per-frame   the same, from replay.py

Nothing to watch (the port runs hidden, about a minute a try; one try per screen whose start moved).
"""
import argparse
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import bench_game  # noqa: E402
import replay  # noqa: E402

TRIES = 80
STEP = int(os.environ.get('RETIME_STEP', '10'))  # (24/12) frames more a try for a screen whose presses lead elsewhere


def write_script(path, presses):
    with open(path, 'w', encoding='utf-8') as f:
        f.writelines(f'{frame}:{button}/{held}\n' for frame, button, held in sorted(presses))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('name', help='the record (games/<game>/records/NAME)')
    parser.add_argument('--out', help='the new record\'s name (default NAME-retimed)')
    parser.add_argument('--port-env', action='append', default=[], metavar='KEY=VALUE',
                        help="the port's variable for these runs (repeatable): the options the record is moved to")
    parser.add_argument('--field-per-frame', action='store_true', help="the engine's bench option (as replay.py's)")
    parser.add_argument('--visible', action='store_true', help='the window shown')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    retime(args, bench_game.load(args.game))


def retime(args, game):
    """The record args.name moved to the port's options in args (port_env, field_per_frame, visible): args.out."""
    base = os.path.join(os.path.dirname(game['path']), game['game']['key'])
    folder = os.path.join(base, 'records', args.name)
    out_name = args.out or f'{args.name}-retimed'
    out_folder = os.path.join(base, 'records', out_name)
    if not os.path.isdir(folder):
        raise SystemExit(f'no record: {folder}')
    if os.path.exists(out_folder):
        raise SystemExit(f'{out_folder} exists already (another --out, or remove it first)')
    args.skips = replay.load_skips(os.path.join(base, 'state.txt'))
    presses, screens = replay.load_record(folder)
    target = replay.anchors_of(screens)
    # Each press's screen (its anchor) and frames since that screen's start, in the record.
    where = [(replay.locate(target, f, strict=True), button, held) for f, button, held in presses]
    placed = [frame for frame, _ in target]  # where each screen is expected in the port's new runs
    end = max([f + h for f, _, h in presses] + [screens[-1][0]]) + 120
    script = os.path.join(game['runs'], f'retime-{out_name}.txt')
    # (24/12, A264: with a slower disc the character select's presses came before it took them, the screen after it
    # another one) a screen whose presses lead elsewhere: its presses waited for, 10 frames more each try
    extra = [0] * len(placed)
    for attempt in range(1, TRIES + 1):
        moved = [(placed[k] + extra[k] + since, button, held) for (k, since), button, held in where]
        write_script(script, moved)
        run, got = replay.port_replay_run(args, game, script, end + (placed[-1] - target[-1][0]), [], f'retime-{out_name}')
        anchors = replay.anchors_of(got)
        bad = None
        for k, (frame, scene) in enumerate(target):
            if k >= len(anchors):
                bad = (k, f'the screen 0x{scene:x} never came (the port stopped at screen 0x{anchors[-1][1]:x}, frame '
                          f'{anchors[-1][0]}; {run})')
                break
            if anchors[k][1] != scene:
                bad = (k, f'screen 0x{anchors[k][1]:x} at the port\'s frame {anchors[k][0]} instead of 0x{scene:x} '
                          f'({run})')
                break
            if anchors[k][0] != placed[k]:
                delta = anchors[k][0] - placed[k]
                print(f'try {attempt}: screen 0x{scene:x} (the record\'s frame {frame}) came at {anchors[k][0]}, '
                      f'{delta:+d}: the presses from it moved', flush=True)
                for j in range(k, len(placed)):
                    placed[j] += delta
                break
        else:
            os.makedirs(out_folder)
            write_script(os.path.join(out_folder, 'pad_script.txt'), moved)
            with open(os.path.join(out_folder, 'screens.txt'), 'w', encoding='utf-8') as f:
                f.writelines(f'frame {frame} scene 0x{scene:x}\n' for frame, scene in got)
            with open(os.path.join(out_folder, 'run.txt'), 'w', encoding='utf-8') as f:
                f.write(f'retimed from the record {args.name} for the port options {" ".join(args.port_env)}'
                        f'{" --field-per-frame" if args.field_per_frame else ""} ({attempt} tries; {run})\n')
            card = os.path.join(folder, 'card.ps2')
            if os.path.isfile(card):
                shutil.copy2(card, out_folder)
            print(f'retimed: {out_name} ({len(moved)} presses, {len(target)} screens, {attempt} tries): '
                  f'replay.py {out_name} with the same options', flush=True)
            return
        if bad:
            k_bad = bad[0]
            if k_bad > 0 and extra[k_bad - 1] < 300:
                extra[k_bad - 1] += STEP
                for j in range(k_bad, len(placed)):
                    placed[j] += STEP
                print(f'try {attempt}: {bad[1]}: the presses of the screen before (0x{target[k_bad - 1][1]:x}) '
                      f'{extra[k_bad - 1]} frames later', flush=True)
                continue
            raise SystemExit(f'try {attempt}: {bad[1]}: a press no longer leads where it did (the record cannot be '
                             'moved by screens alone)')
    raise SystemExit(f'not settled after {TRIES} tries')


if __name__ == '__main__':
    main()

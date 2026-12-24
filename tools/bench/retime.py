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
COUNTER = int(os.environ.get('RETIME_COUNTER', '0'), 16)  # --menu-ready: the menus' counter forced (hex)
REPORT = None
MENU_TRIES = 400  # --menu-ready: one press settled a try at worst (a press moved changes the loads after it)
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
    parser.add_argument('--menu-ready', action='store_true',
                        help="(24/12) each press placed on its menu's own logic (MENU_COUNTERS' ticks since its screen's "
                             "start) instead of frames since the screen: a menu slower to be ready gets its presses later")
    parser.add_argument('--from-env', action='append', default=[], metavar='KEY=VALUE',
                        help="with --menu-ready: the port's variables the record was made with (default none)")
    bench_game.add_argument(parser)
    args = parser.parse_args()
    (retime_menu_ready if args.menu_ready else retime)(args, bench_game.load(args.game))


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


def logic_ticks(run, anchors, end):
    """{frame: (screen index, the menu's logic ticks since its screen's start)} of a port run watched on MENU_COUNTERS:
    per screen the counter that moved most there, its increments (each under 1000) summed from the screen's start."""
    by = replay.ranges_by_frame(run)
    val = {f: {a: int.from_bytes(b.get(a & ~3, b'')[:4], 'little') for a in replay.MENU_COUNTERS
               if len(b.get(a & ~3, b'')) >= 4} for f, b in by.items()}
    out = {}
    for k, (start, _) in enumerate(anchors):
        stop = anchors[k + 1][0] if k + 1 < len(anchors) else end
        frames = [f for f in range(start, stop) if f in val]
        best, best_n = None, -1
        for a in (COUNTER,) if COUNTER else replay.MENU_COUNTERS:
            if a == 0x473e08:  # the frame word: counts every frame, loads included (not the menu's logic)
                continue
            n = sum(1 for f in frames if f - 1 in val and a in val[f] and a in val[f - 1]
                    and 0 < (val[f][a] - val[f - 1][a]) & 0xFFFFFFFF < 1000)
            if n > best_n:
                best, best_n = a, n
        ticks = 0
        for f in frames:
            if best is not None and f - 1 in val and best in val[f] and best in val[f - 1]:
                d = (val[f][best] - val[f - 1][best]) & 0xFFFFFFFF
                if 0 < d < 1000 and f > start:
                    ticks += d
            out[f] = (k, ticks)
        if REPORT is not None:
            REPORT.append(f'  screen {k} (0x{anchors[k][1]:x}, frames {start}-{stop - 1}): counter '
                          f'{hex(best) if best else "none"}, {ticks} ticks in {len(frames)} frames')
    return out


def place(ticks_new, anchors_new, k, n, rest):
    """The new run's frame for a press of screen k at n logic ticks (rest frames after the tick count was reached):
    the first frame of screen k with that many ticks, plus rest; None when the screen never gets there."""
    for f in sorted(f for f, (kk, _) in ticks_new.items() if kk == k):
        if ticks_new[f][1] >= n:
            return f + rest
    return None


def retime_menu_ready(args, game):
    """(24/12, A282: fixed delays changed the choices on the character select) the record args.name moved to the
    port's options with each press on its menu's logic: in the record (the port with --from-env) a press at n ticks of
    its screen's menu counter (logic_ticks) and r frames after the tick that made n; in the new options placed at the
    first frame of the same screen with n ticks, plus r. Tried again until every press sits where it should and every
    screen is the record's."""
    base = os.path.join(os.path.dirname(game['path']), game['game']['key'])
    folder = os.path.join(base, 'records', args.name)
    out_name = args.out or f'{args.name}-retimed'
    out_folder = os.path.join(base, 'records', out_name)
    if not os.path.isdir(folder):
        raise SystemExit(f'no record: {folder}')
    if os.path.exists(out_folder):
        raise SystemExit(f'{out_folder} exists already (another --out, or remove it first)')
    args.skips = replay.load_skips(os.path.join(base, 'state.txt'))
    # (24/12, A287: partie3 replayed as it is no longer gives its own screens with today's port: 0x1e at 481, not 423)
    # the ticks are taken from the record first moved by screens to the --from-env pace (retime: NAME-base, kept)
    base_name = f'{args.name}-base{"-" + "-".join(e.split("=")[0].lower() for e in args.from_env) if args.from_env else ""}'
    base_folder = os.path.join(base, 'records', base_name)
    if not os.path.isdir(base_folder):
        keep = (args.port_env, args.out)
        args.port_env, args.out = args.from_env, base_name
        print(f'the record moved by screens to the --from-env pace first: {base_name}', flush=True)
        retime(args, game)
        args.port_env, args.out = keep
    folder = base_folder
    presses, screens = replay.load_record(folder)
    presses = sorted(presses)
    end = max([f + h for f, _, h in presses] + [screens[-1][0]]) + 120
    watch = [(a & ~3, 4) for a in replay.MENU_COUNTERS]
    new_env = args.port_env
    args.port_env = args.from_env
    run0, got0 = replay.port_replay_run(args, game, os.path.join(folder, 'pad_script.txt'), end, [],
                                        f'retime-{out_name}-0', watch=watch, watch_frames=[(0, end)])
    args.port_env = new_env
    target = replay.anchors_of(got0)
    if [s for _, s in target] != [s for _, s in replay.anchors_of(screens)]:
        raise SystemExit(f'the record replayed with --from-env {args.from_env} does not give its own screens ({run0})')
    global REPORT
    REPORT = []
    t0 = logic_ticks(run0, target, end)
    print('\n'.join(REPORT), flush=True)
    REPORT = None
    where = []  # (screen, ticks, rest, button, held)
    for f, button, held in presses:
        k = replay.locate(target, f, strict=True)[0]
        kk, n = t0.get(f, (k, 0))
        if kk != k:  # a press on the very frame its screen changes counts in the screen before: its last tick count
            n = max((nn for g, (k2, nn) in t0.items() if k2 == k and g < f), default=0)
        first = min(g for g, (kk, nn) in t0.items() if kk == k and nn >= n) if any(
            kk == k and nn >= n for kk, nn in t0.values()) else target[k][0]
        where.append((k, n, f - first, button, held))
    print(f'the record: {len(where)} presses on {len(target)} screens\' logic ({run0})', flush=True)
    script = os.path.join(game['runs'], f'retime-{out_name}.txt')
    moved = [(f, b, h) for f, b, h in presses]  # the first try: the record as it was
    for attempt in range(1, MENU_TRIES + 1):
        write_script(script, moved)
        run, got = replay.port_replay_run(args, game, script, max(f + h for f, _, h in moved) + 240, [],
                                          f'retime-{out_name}', watch=watch,
                                          watch_frames=[(0, max(f + h for f, _, h in moved) + 240)])
        anchors = replay.anchors_of(got)
        wrong = next((k for k in range(len(target)) if k >= len(anchors) or anchors[k][1] != target[k][1]), None)
        t1 = logic_ticks(run, anchors, max(f for f, _ in got) + 240 if got else end)
        new, changed = [], None
        for i, (k, n, r, b, h) in enumerate(where):
            if wrong is not None and k >= wrong:
                new.append(moved[i])
                continue
            f = place(t1, anchors, k, n, r)
            if f is None:
                f = moved[i][0]
            if new and f < new[-1][0]:  # never before the press before it (the record's order kept)
                f = new[-1][0]
            new.append((f, b, h))
            if changed is None and f != moved[i][0]:
                changed = i
        if changed is None and wrong is None:
            os.makedirs(out_folder)
            write_script(os.path.join(out_folder, 'pad_script.txt'), moved)
            with open(os.path.join(out_folder, 'screens.txt'), 'w', encoding='utf-8') as fh:
                fh.writelines(f'frame {frame} scene 0x{scene:x}\n' for frame, scene in got)
            with open(os.path.join(out_folder, 'run.txt'), 'w', encoding='utf-8') as fh:
                fh.write(f'retimed on the menus\' logic from the record {args.name} ({" ".join(args.from_env) or "no env"}) '
                         f'for the port options {" ".join(args.port_env)}'
                         f'{" --field-per-frame" if args.field_per_frame else ""} ({attempt} tries; {run})\n')
            card = os.path.join(folder, 'card.ps2')
            if os.path.isfile(card):
                shutil.copy2(card, out_folder)
            print(f'retimed: {out_name} ({len(moved)} presses, {len(target)} screens, {attempt} tries): '
                  f'replay.py {out_name} with the same options', flush=True)
            return
        # only the presses up to the first one moved (or the screen that went wrong) are trusted: the later ones
        # follow it by the same shift until the next try
        cut = changed if changed is not None else len(where)
        if wrong is not None:
            cut = min(cut, next(i for i, w in enumerate(where) if w[0] >= wrong) if any(w[0] >= wrong for w in where)
                      else cut)
        shift = (new[cut][0] - moved[cut][0]) if cut < len(where) else 0
        if wrong is not None and changed is None:
            raise SystemExit(f'try {attempt}: screen {wrong} ({"never came" if wrong >= len(anchors) else hex(anchors[wrong][1])}'
                             f') instead of 0x{target[wrong][1]:x} with every press on its logic ({run})')
        moved = new[:cut] + [(f + shift, b, h) for f, b, h in moved[cut:]]
        print(f'try {attempt}: press {cut} (screen 0x{target[where[cut][0]][1]:x}, {where[cut][1]} ticks) moved '
              f'{shift:+d}, the later ones with it', flush=True)
    raise SystemExit(f'not settled after {MENU_TRIES} tries')


if __name__ == '__main__':
    main()

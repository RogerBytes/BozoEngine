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
# --menu-ready: the menus' cursor words (A0's, 24/12) and how long after a press its effect is read
CURSOR_WORDS = tuple(int(a, 16) for a in os.environ.get('RETIME_CURSORS', '47689c,5760e0,5bc468,614e70').split(','))
EFFECT_WINDOW = 900  # (A291: 20 read a load set at its end as a lost press; A297: 120 cut the window before a press waited for)
MATCH_SCREENS = (0x8,)  # the match: its presses not checked by their effect on the menus' words
MENU_TRIES = 400  # --menu-ready: one press settled a try at worst (a press moved changes the loads after it)
STEP = int(os.environ.get('RETIME_STEP', '5'))  # (24/12) frames more a try for a press (or a screen's presses) leading elsewhere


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
    """(24/12) the record args.name moved to the port's options, each press checked to do what it did. A289: the
    menus' counters tick every frame, loads or not (no "ready" to read there); the character select under a slower
    disc takes no press while a hovered character loads, so a press at the same frame of its screen is lost and the
    choices change. Here: the record first moved by screens to the --from-env pace (NAME-base); its run watched on the
    menus' cursor words (CURSOR_WORDS): each press's effect, the cursor words' change from the frame before it to the
    press after it (EFFECT_WINDOW frames at most). In the new options: the presses moved by screens (as retime), then
    the first press whose effect differs is pressed STEP frames later (the ones after with it), try after try."""
    base = os.path.join(os.path.dirname(game['path']), game['game']['key'])
    out_name = args.out or f'{args.name}-retimed'
    out_folder = os.path.join(base, 'records', out_name)
    if not os.path.isdir(os.path.join(base, 'records', args.name)):
        raise SystemExit(f'no record: {args.name}')
    if os.path.exists(out_folder):
        raise SystemExit(f'{out_folder} exists already (another --out, or remove it first)')
    args.skips = replay.load_skips(os.path.join(base, 'state.txt'))
    # (A287: partie3 replayed as it is no longer gives its own screens with today's port) the record first moved by
    # screens to the --from-env pace (retime: NAME-base, kept)
    base_name = f'{args.name}-base{"-" + "-".join(e.split("=")[0].lower() for e in args.from_env) if args.from_env else ""}'
    folder = os.path.join(base, 'records', base_name)
    if not os.path.isdir(folder):
        keep = (args.port_env, args.out)
        args.port_env, args.out = args.from_env, base_name
        print(f'the record moved by screens to the --from-env pace first: {base_name}', flush=True)
        retime(args, game)
        args.port_env, args.out = keep
    presses, screens = replay.load_record(folder)
    presses = sorted(presses)
    target = replay.anchors_of(screens)
    end = max([f + h for f, _, h in presses] + [screens[-1][0]]) + 120
    watch = [(a, 4) for a in CURSOR_WORDS]
    new_env = args.port_env
    args.port_env = args.from_env
    run0, got0 = replay.port_replay_run(args, game, os.path.join(folder, 'pad_script.txt'), end, [],
                                        f'retime-{out_name}-0', watch=watch, watch_frames=[(0, end)])
    args.port_env = new_env
    if [s for _, s in replay.anchors_of(got0)] != [s for _, s in target]:
        raise SystemExit(f'{base_name} replayed does not give its own screens ({run0})')
    def changes(anchors):
        return lambda f, stop: any(f < a <= stop + 1 for a, _ in anchors)
    e0 = effects(run0, presses, changes(replay.anchors_of(got0)))
    print(f'the record: {len(presses)} presses, {sum(1 for e in e0 if e)} of them moving a cursor, '
          f'{sum(1 for e in e0 if e is None)} changing the screen ({run0})', flush=True)
    where = [replay.locate(target, f, strict=True) for f, _, _ in presses]
    placed = [frame for frame, _ in target]
    extra = [0] * len(presses)
    first_in = (lambda k: next((i for i, (kk, _) in enumerate(where) if kk >= k), len(presses)))
    script = os.path.join(game['runs'], f'retime-{out_name}.txt')
    for attempt in range(1, MENU_TRIES + 1):
        # extra[j]: the frames press j waits, its screen's later presses with it; the screens after it follow by
        # their own start (placed), never twice
        moved = [(placed[k] + since + sum(extra[j] for j in range(first_in(k), i + 1)), b, h)
                 for i, ((k, since), (_, b, h)) in enumerate(zip(where, presses))]
        write_script(script, moved)
        last = max(f + h for f, _, h in moved) + 240
        run, got = replay.port_replay_run(args, game, script, last, [], f'retime-{out_name}', watch=watch,
                                          watch_frames=[(0, last)])
        anchors = replay.anchors_of(got)
        # the first press whose effect differs, and the first screen that moved or is another: whichever comes first
        e1 = effects(run, moved, changes(anchors))
        bad_press = next((i for i in range(len(presses)) if target[where[i][0]][1] not in MATCH_SCREENS
                          and e0[i] is not None and e1[i] != e0[i]), None)
        bad_screen = None
        for k, (_, scene) in enumerate(target):
            if k >= len(anchors) or anchors[k][1] != scene or anchors[k][0] != placed[k]:
                bad_screen = k
                break
        if bad_press is None and bad_screen is None:
            os.makedirs(out_folder)
            write_script(os.path.join(out_folder, 'pad_script.txt'), moved)
            with open(os.path.join(out_folder, 'screens.txt'), 'w', encoding='utf-8') as fh:
                fh.writelines(f'frame {frame} scene 0x{scene:x}\n' for frame, scene in got)
            with open(os.path.join(out_folder, 'run.txt'), 'w', encoding='utf-8') as fh:
                fh.write(f'retimed press by press from {base_name} for the port options {" ".join(args.port_env)}'
                         f'{" --field-per-frame" if args.field_per_frame else ""} ({attempt} tries; {run})\n')
            card = os.path.join(folder, 'card.ps2')
            if os.path.isfile(card):
                shutil.copy2(card, out_folder)
            print(f'retimed: {out_name} ({len(moved)} presses, {len(target)} screens, {attempt} tries, '
                  f'{sum(1 for x in extra if x)} presses waited for): replay.py {out_name} with the same options', flush=True)
            return
        if bad_screen is not None and (bad_press is None or first_in(bad_screen) <= bad_press):
            k = bad_screen
            if k < len(anchors) and anchors[k][1] == target[k][1]:
                delta = anchors[k][0] - placed[k]
                for j in range(k, len(placed)):
                    placed[j] += delta
                print(f'try {attempt}: screen 0x{target[k][1]:x} came at {anchors[k][0]}, {delta:+d}: the presses '
                      'from it moved', flush=True)
                continue
            # another screen with every press before it doing what it did: the press that leads to it waited for
            bad_press = max(first_in(k) - 1, 0)
            wait_self = True
        else:
            # (A299: RIGHT on 0xb, nothing at all where the record moved the cursor) a press with no effect was not
            # taken (its menu not ready yet): it waits itself; one with part of its effect was taken, the load it
            # started not over by the next press: the next one waits
            wait_self = bool(e0[bad_press]) and not e1[bad_press]
        # (A293: CROSS on 0x6, a load counter +1 by the next press where the record had +2: the press was taken, the
        # load not over by the next press) the presses after the one whose effect differs wait: the menu's state at
        # the next press as the record's. A screen gone wrong: the press leading to it waited for itself.
        i = bad_press if wait_self else bad_press + 1
        if i >= len(presses):
            raise SystemExit(f'try {attempt}: the last press ({presses[-1][1]}) does not do what it did ({run})')
        if extra[i] >= 300:
            raise SystemExit(f'try {attempt}: the press {i} ({presses[i][1]}, the record\'s frame {presses[i][0]}) '
                             f'still not as it was, 300 frames later ({run})')
        # (A295: 5 frames a try, the window capped at EFFECT_WINDOW, never got there) the wait read off this run: the
        # frame its effect is whole here, and the record's frames from its own effect whole to its next press kept
        step = STEP
        if not wait_self and e0[bad_press]:
            got_at = effect_whole(run, moved[bad_press][0], e0[bad_press])
            ref_at = effect_whole(run0, presses[bad_press][0], e0[bad_press])
            if got_at is not None and ref_at is not None:
                step = max(STEP, got_at + (presses[i][0] - ref_at) - moved[i][0])
        extra[i] += step
        print(f'try {attempt}: press {bad_press} ({presses[bad_press][1]} at {moved[bad_press][0]}, screen '
              f'0x{target[where[bad_press][0]][1]:x}): {fmt(e1[bad_press])} instead of {fmt(e0[bad_press])}: press {i} '
              f'and the later ones {step} frames later', flush=True)
    raise SystemExit(f'not settled after {MENU_TRIES} tries')


def effects(run, presses, screen_at=None):
    """Each press's effect in a run watched on CURSOR_WORDS: {word: change} from the frame before the press to the
    next press's frame (EFFECT_WINDOW frames after it at most); only the words that changed."""
    by = replay.ranges_by_frame(run)

    def at(f):
        b = by.get(f, {})
        return {a: int.from_bytes(b[a][:4], 'little') for a in CURSOR_WORDS if len(b.get(a, b'')) >= 4}

    out = []
    for i, (f, _, h) in enumerate(presses):
        stop = min([g for g, _, _ in presses[i + 1:] if g > f] + [f + h + EFFECT_WINDOW])
        if screen_at is not None and screen_at(f, stop):  # (A291) a press that changes the screen: the screens judge it
            out.append(None)
            continue
        before, after = at(f - 1), at(stop)
        out.append({a: (after[a] - before[a]) & 0xFFFFFFFF for a in CURSOR_WORDS
                    if a in before and a in after and after[a] != before[a]})
    return out


def effect_whole(run, f, effect, horizon=900):
    """The first frame after a press at f (within horizon) where the cursor words have changed from the frame before
    it by effect (as effects() reads them); None if never."""
    by = replay.ranges_by_frame(run)

    def at(g):
        b = by.get(g, {})
        return {a: int.from_bytes(b[a][:4], 'little') for a in CURSOR_WORDS if len(b.get(a, b'')) >= 4}

    before = at(f - 1)
    for g in range(f, f + horizon):
        now = at(g)
        if all(a in now and a in before and (now[a] - before[a]) & 0xFFFFFFFF == d for a, d in effect.items()):
            return g
    return None


def fmt(e):
    if e is None:
        return 'a screen change'
    return ', '.join(f'0x{a:x} {d - (1 << 32) if d >= 1 << 31 else d:+d}' for a, d in sorted(e.items())) or 'nothing'


if __name__ == '__main__':
    main()

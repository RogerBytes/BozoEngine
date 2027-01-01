#!/usr/bin/env python3
"""The bench's port run: the game's port started as Lutris starts it (its GE-Proton runner and the game's
prefix, through umu, inside the Lutris Flatpak's sandbox), but with the game's original settings, deterministic, in a
run folder of its own: nothing of the everyday game is changed (its settings, its memory card, its logs).

  python3 port.py                      boot, no button, up to the game's frame 3000, then the port closes by itself
  python3 port.py --frames 5000        further
  python3 port.py --card my_card.ps2   with a copy of this card's saves (a PCSX2 .ps2 card, or a port card folder)
  python3 port.py --real-time          on the PC's clock, as players run it (default: deterministic, as fast as it can)
  python3 port.py --route games/sc3_pal/main_menu.route
                                       a route (route.py): each press's frame found from the port's own screens
  python3 port.py --follow results/sc3_pal/pcsx2_timeline.json
                                       the PCSX2 run's moments done again in the port (bench.py's way): each press,
                                       screenshot and memory reading at the same moment of the game, counted from the
                                       screen it came on; where the port leaves PCSX2's way, said (DIVERGED)
  python3 port.py --show               only print what would be run
  python3 port.py --game sc3_pal       the game's settings (games/*.toml; default: the only one there)

What it reads (never writes): the game's Lutris configuration (its .yml in Lutris's games folder: the program, the
prefix, the runner, its variables), the runner and umu in Lutris's folders. What it writes: runs/<date>-port/ (the
port's user folder, its card, its log) and results/port_probe.txt (each screen with the game's frame counter, the same
lines as probe.py's results/pcsx2_probe.txt), all under runs/<game>/ and results/<game>/.

The game's settings (games/<game>.toml) give the port's program, its ELF and disc, the log line of a new screen and the
port's own variables for the game's original settings (for SC3: 4:3 from the card, Standard, the publisher's film, no
Modern start-up, no quick saves, no HD movies, no modern fonts). The engine's are set here: deterministic, render scale
1, no texture upscaling, no message box; the run's user folder is new (no video.ini: no HD texture pack).
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bench_game  # noqa: E402
import route as routes  # noqa: E402

HOME = os.path.expanduser('~')
FLATPAK_ID = 'net.lutris.Lutris'
LUTRIS_DATA = [  # (where Lutris keeps its games, runners and runtime; through Flatpak or not)
    (os.path.join(HOME, '.var', 'app', FLATPAK_ID, 'data', 'lutris'), True),
    (os.path.join(HOME, '.local', 'share', 'lutris'), False),
]
# The engine's settings for a bench run (every port); the port's own come from the game's settings ([port.env]).
SETTINGS = {
    'PS2X_DETERMINISTIC': '1',      # nothing the game sees follows the PC's clock
    'PS2X_LOCKSTEP': '1',           # each capture named by its picture's own frame (15/12: a frame off now and then)
    'PS2X_LOCKSTEP_HOLD': '1',      # (18/12, E16, test 831: 0 of 14 captures off, 6 before) the next frame waits for the present of the one before
    'PS2X_NO_DIALOGS': '1',         # no message box waits for a click
    'PS2X_PAUSE_IN_BACKGROUND': '0',
    'PS2X_RENDER_SCALE': '1',
    'PS2X_TEXTURE_UPSCALE': 'off',
    'PS2X_WINDOW_SIZE': '640x480',  # the game's own size: smaller screenshots, written faster (the picture is the same)
    'WINEDEBUG': '-all',
    'UMU_RUNTIME_UPDATE': '0',      # no update check before each run
}


def read_yaml(path):
    """The few keys Lutris's game files hold ("game.exe", "system.env.GAMEID"...), as a flat dictionary."""
    out, stack = {}, []
    for raw in open(path, encoding='utf-8'):
        if not raw.strip() or raw.lstrip().startswith('#'):
            continue
        indent = len(raw) - len(raw.lstrip(' '))
        m = re.match(r'\s*([^:\s][^:]*):(?:\s+(.*))?$', raw.rstrip('\n'))
        if not m:
            continue  # a value continued on the next line
        while stack and stack[-1][0] >= indent:
            stack.pop()
        key = '.'.join([k for _, k in stack] + [m.group(1).strip()])
        value = m.group(2)
        if value is None or value == '':
            stack.append((indent, m.group(1).strip()))
        else:
            value = value.strip()
            if len(value) >= 2 and value[0] == value[-1] and value[0] in '\'"':
                value = value[1:-1]
            out[key] = value
    return out


def find_game(slug, program):
    """The game's Lutris configuration: the one named (its slug), else the one whose program folder holds the program."""
    for data, flatpak in LUTRIS_DATA:
        games = os.path.join(data, 'games')
        if not os.path.isdir(games):
            continue
        for name in sorted(os.listdir(games)):
            if not name.endswith('.yml'):
                continue
            config = read_yaml(os.path.join(games, name))
            exe = config.get('game.exe', '')
            if slug and config.get('game_slug') != slug:
                continue
            # (18/12: the player's game launched through a .bat, "cmd" as its program and "/C Record.bat" as its
            # arguments, the bench found no game) the program's folder, else the game's working folder
            work = config.get('game.working_dir', '')
            folders = [os.path.dirname(exe), work, os.path.dirname(os.path.join(work, exe)) if work else '']
            if not slug and not any(f and os.path.isfile(os.path.join(f, program)) for f in folders):
                continue
            return data, flatpak, os.path.join(games, name), config
    raise SystemExit('no Lutris game found' + (f' named {slug}' if slug else f' whose folder holds {program}') +
                     ' (give it with --lutris-game <slug>)')


def game_folder(port, config):
    """The port's folder: [port] folder when set (a build of its own beside the player's, in the same prefix), else the
    Lutris game's."""
    if port.get('folder'):
        return os.path.expanduser(port['folder'])
    return os.path.dirname(config.get('game.exe', ''))


def windows_path(path, prefix):
    """A Linux path as the port sees it under Wine: C: inside the prefix, Z: for the rest."""
    path = os.path.abspath(path)
    drive_c = os.path.join(prefix, 'drive_c')
    if path == drive_c or path.startswith(drive_c + os.sep):
        return 'C:' + (path[len(drive_c):].replace('/', '\\') or '\\')
    return 'Z:' + path.replace('/', '\\')


def route_shots(resolved):
    """The screenshots of a route's resolved steps: (label, frame) (a "shot ... still" at its resting frame)."""
    return [(step[1], frame) for step, frame in resolved if step[0] == 'shot']


def rest_frame(folder, label, start):
    """The resting frame of a "shot ... still" from its series (label~N.png, one every route.STILL_STEP frames from
    start): the first picture nearly the same as the one before; (frame, note) (the last one's, with a note, when the
    picture never came to rest). The series is moved to still/."""
    import shots as pictures
    series = sorted((f for f in os.listdir(folder) if f.startswith(label + '~')), key=lambda f: int(f[len(label) + 1:-4]))
    if not series:
        return start, f'{label}: no screenshot of its series'
    chosen, note, previous = series[-1], f'{label}: the picture never came to rest within {routes.STILL_WITHIN} frames', None
    for name in series:
        current = pictures.prepare(os.path.join(folder, name))
        if previous is not None and pictures.nearly_same(previous, current, routes.STILL_CLEAR):
            chosen, note = name, ''
            break
        previous = current
    os.makedirs(os.path.join(folder, 'still'), exist_ok=True)
    for name in series:
        os.replace(os.path.join(folder, name), os.path.join(folder, 'still', name))
    return start + int(chosen[len(label) + 1:-4]) * routes.STILL_STEP, note


# The replay's port settings (the bench's queue lines: --port-env), a recording made with them (--record).
RECORD_BENCH_ENV = {
    'SC3_NO_LOGO_SKIP': '1',
    'PS2X_NO_NATIVE': 'libc,libm',
    'PS2X_CD_RPC_S': '426000',
    # (29/12) every rule of the engine that imitates PCSX2 at once (the engine's own list: free_host.cpp)
    'PS2X_PCSX2_LIKE': '1',
}
SILENT_SINK = 'bozo_bench_silent'


def silent_output():
    """A silent output on the sound server (PipeWire or PulseAudio, through pactl): {'name', 'module'}, the module
    set when it was made here (removed at the end), None without pactl."""
    if not shutil.which('pactl'):
        print('note: no pactl, the port is not muted', flush=True)
        return None
    sinks = subprocess.run(['pactl', 'list', 'short', 'sinks'], capture_output=True, text=True).stdout
    if any(line.split('\t')[1:2] == [SILENT_SINK] for line in sinks.splitlines()):
        return {'name': SILENT_SINK, 'module': None}
    made = subprocess.run(['pactl', 'load-module', 'module-null-sink', f'sink_name={SILENT_SINK}',
                           'sink_properties=device.description=BozoEngine-bench-silent'], capture_output=True, text=True)
    if made.returncode != 0:
        print(f'note: the silent output could not be made ({made.stderr.strip()}), the port is not muted', flush=True)
        return None
    return {'name': SILENT_SINK, 'module': made.stdout.strip()}


def file_hash(path):
    digest = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def prepare_card(source, folder):
    """The run's card (folder/mc0): empty, or the saves of a .ps2 card or of a port card folder."""
    mc0 = os.path.join(folder, 'mc0')
    os.makedirs(mc0)
    memcard = bench_game.memcard()
    saves = bench_game.card_saves(source, memcard)
    for save in saves:
        memcard.write_save(save, os.path.join(mc0, memcard._safe_name(save.name)))
    return f'{source or "empty"} ({len(saves)} save(s))'


TRANSIENT = 4  # a PCSX2 screen this short (frames) is not an anchor: polled through PINE, it can be missed or seen late


def follow_plan(timeline):
    """A PCSX2 timeline as anchors and actions. Anchors: its screens [(frame, scene)] (a screen of TRANSIENT frames or
    fewer left out, and the same screen twice in a row then merged). Actions: [{'kind': 'press' / 'shot' / 'ram', 'what',
    'frame', 'held' (a press), 'anchor' (the index of the screen it came on, -1 before the first), 'delta' (frames
    since that screen began)}], in the order they happened."""
    events = timeline.get('events', [])
    scenes = [(e[1], e[2]) for e in events if e[0] == 'scene']
    anchors = []
    for i, (frame, scene) in enumerate(scenes):
        if i + 1 < len(scenes) and scenes[i + 1][0] - frame <= TRANSIENT:
            continue
        if anchors and anchors[-1][1] == scene:
            continue
        anchors.append((frame, scene))
    actions, held_from = [], {}
    for e in events:
        if e[0] == 'down':
            held_from[e[2]] = len(actions)
            actions.append({'kind': 'press', 'what': e[2], 'frame': e[1], 'held': None})
        elif e[0] == 'up' and e[2] in held_from:
            press = actions[held_from.pop(e[2])]
            press['held'] = max(1, e[1] - press['frame'])
        elif e[0] == 'shot':
            actions.append({'kind': 'shot', 'what': e[2], 'frame': e[1]})
        elif e[0] == 'cal':  # a burst of PCSX2's to measure the screen's lag by (probe.py's exact_still), not compared
            actions.append({'kind': 'cal', 'what': e[2], 'frame': e[1]})
        elif e[0] == 'ram':
            actions.append({'kind': 'ram', 'what': e[2], 'frame': e[1]})
    for a in actions:
        if a['kind'] == 'press' and a['held'] is None:
            a['held'] = routes.DEFAULT_HOLD
        k = max((n for n, (frame, _) in enumerate(anchors) if frame <= a['frame']), default=-1)
        a['anchor'] = k
        a['delta'] = a['frame'] - (anchors[k][0] if k >= 0 else 0)
    return anchors, actions


# The same number of frames from a screen's start is not the same picture in both: the game counts its frames through
# the loads a screen starts with, which take the console's time in PCSX2 and next to none in the port (2026-12-12: the
# port's picture closest to PCSX2's was 20 to 30 frames earlier on the menus). The port captures every frame from
# WINDOW[0] to WINDOW[1] around each moment (name__at<frame>.png); follow() finds the one closest to PCSX2's picture
# (shots.align), shifts that screenshot and what comes after it on the same screen (the memory readings, the presses)
# by the lag found, and runs the port again: the same picture, and the memory read at the same point of the game.
WINDOW = (-90, 45)  # (the end: past the moment by the burst's length too, probe.py's BURST)


WINDOW_LIMIT = (-900, 300)  # a window widened (the closest picture at its edge) at most this far


def window_shots(actions, placed, windows=None):
    out = []
    by_pictures = os.environ.get('BENCH_LINE_UP_BY_PICTURES') == '1'
    for i, a in enumerate(actions):
        if not by_pictures:
            if a['kind'] == 'shot' and i in placed:
                out.append((a['what'], placed[i]))  # by the logic: the moment itself, no frames around it
            continue
        if a['kind'] in ('shot', 'cal') and i in placed:
            low, high = (windows or {}).get(i, WINDOW)
            out.append((a['what'], placed[i]))
            out += [(f'{a["what"]}__at{placed[i] + d}', placed[i] + d) for d in range(low, high + 1) if d and placed[i] + d > 0]
    return out


def lag_corrections(actions, placed, pcsx2_shots, port_shots):
    """({action index: frames to move it}, {burst's action index: the edge's side, -1 or 1}): one lag a screen (12/12:
    the same from 300 to 520 frames into the title, checked by eye; a picture alone where the screen moves little chose
    9 frames off), measured on the burst of that screen that moves most (shots.align: the PCSX2 burst laid on the port's
    frames), and every action on that screen moved by it. A burst at its window's edge measures nothing yet (follow()
    widens that window)."""
    import shots as pictures
    lags = pictures.align(pcsx2_shots, port_shots, choose=False)
    out, edges, best = {}, {}, {}
    for i, a in enumerate(actions):
        if a['kind'] not in ('shot', 'cal') or i not in placed or a['what'] not in lags:
            continue
        found = lags[a['what']]
        if found.get('edge'):
            edges[i] = -1 if found['lag'] < 0 else 1
            continue
        if a['anchor'] not in best or found.get('motion', 0) > best[a['anchor']].get('motion', 0):
            best[a['anchor']] = found
    for anchor, found in best.items():
        if abs(found['lag']) < 1:
            continue
        for j, b in enumerate(actions):
            if b['anchor'] == anchor:
                out[j] = found['lag']
    return out, edges


def describe_action(a):
    return f'press {a["what"]} {a["held"]}' if a['kind'] == 'press' else f'{a["kind"]} {a["what"]}'


def follow(args, game, launch, write_result, base_env, game_dir, program):
    """The PCSX2 run's moments done again in the port: each action at its screen's frame in the port plus the same
    delta (the game's own time from that screen: loads differ, the game's time from a screen does not). The port is
    run again whenever new presses are placed (the screens after a press only come in a run that has it), so a route
    takes one run per screen a press leads to (a few), and one run when nothing changed since the last time (cache)."""
    import zlib
    timeline = json.load(open(args.follow, encoding='utf-8'))
    anchors, actions = follow_plan(timeline)
    if not actions:
        raise SystemExit(f'{args.follow}: nothing to follow (no press, no screenshot)')
    needed = {a['anchor'] for a in actions if a['anchor'] >= 0}
    last_needed = max(needed, default=-1)
    memory = timeline.get('memory') or None

    # Where each action was placed last time, kept while nothing it depends on changed: one run then.
    cache_dir = os.path.join(game['results'], 'route_cache')
    route_name = os.path.splitext(os.path.basename(timeline.get('route') or 'follow'))[0]
    cache_path = os.path.join(cache_dir, route_name + '.follow.json')
    built_from = os.path.join(game_dir, 'built_from.ini')
    fingerprint = hashlib.sha256(json.dumps({
        'bench': 10,  # bumped when the way the port follows PCSX2 changes (10: lined up on the game's logic)
        'plan': [[a['kind'], a['what'], a.get('held'), a['anchor'], a['delta']] for a in actions],
        'anchors': [scene for _, scene in anchors[:last_needed + 1]],
        'card': args.card or '',
        'env': sorted((k, v) for k, v in base_env.items() if k != 'PULSE_SINK'),
        'program': file_hash(os.path.join(game_dir, program)),
        'built_from': open(built_from, encoding='utf-8', errors='replace').read() if os.path.isfile(built_from) else '',
    }, sort_keys=True).encode()).hexdigest()
    placed, shift = {}, {}
    try:
        cached = json.load(open(cache_path, encoding='utf-8'))
        if cached.get('fingerprint') == fingerprint:
            placed = {int(i): f for i, f in cached['placed'].items()}
            shift = {int(i): f for i, f in cached.get('shift', {}).items()}
            print(f'follow: the moments found last time ({len(placed)}), one run to check them', flush=True)
    except (OSError, ValueError, KeyError):
        pass

    def horizon_for(k, base):
        """How far a run must go to see anchor k after base (port frame, PCSX2 frame)."""
        gap = max(0, anchors[k][0] - base[1])
        return base[0] + max(gap * 13 // 10, gap + 1500)

    first_anchor = min(needed) if needed else -1
    horizon = 0 if placed else (horizon_for(first_anchor, (0, 0)) if first_anchor >= 0 else 600)
    divergence, diverged_at, notes = None, None, []
    order = sorted([(anchors[k][0], 0, 'anchor', k) for k in range(last_needed + 1)] +
                   [(a['frame'], 1, 'action', i) for i, a in enumerate(actions)])
    runs = []
    pcsx2_shots = os.path.join(timeline.get('run', ''), 'shots')
    alignments, windows = 0, {}  # windows: a screenshot's own window once widened
    for attempt in range(1, 41):
        script = ','.join(f'{placed[i]}:{a["what"]}/{a["held"]}' for i, a in enumerate(actions)
                          if a['kind'] == 'press' and i in placed) or None
        shots = window_shots(actions, placed, windows)
        ram = [placed[i] for i, a in enumerate(actions) if a['kind'] == 'ram' and i in placed]
        if placed:
            horizon = max(horizon, max(placed[i] + actions[i].get('held', 0) for i in placed) + 30)
        print(f'follow: run {attempt}, {len(placed)} of {len(actions)} moments placed, up to frame {horizon}', flush=True)
        run, scenes, ending, card = launch(horizon, f'{args.name}-follow{attempt}', shots, script, quiet=True, ram=ram)
        runs.append(run)
        port_anchor, pos, base, new, need, notes = {}, 0, (0, 0), False, None, []
        for _, _, kind, index in order:
            if kind == 'anchor':
                k = index
                if new:  # this run did not have the presses just placed: its screens after them do not count
                    need = horizon_for(k, base)
                    break
                target = anchors[k][1]
                j = next((n for n in range(pos, len(scenes)) if scenes[n][1] == target and scenes[n][0] >= base[0]), None)
                if j is None:
                    if k not in needed:
                        notes.append(f"PCSX2's screen 0x{target:x} (its frame {anchors[k][0]}) never came in the port")
                        continue
                    if horizon < horizon_for(k, base):
                        need = horizon_for(k, base)
                        break
                    gap = anchors[k][0] - base[1]
                    seen = ', '.join(f'0x{sc:x}@{f}' for f, sc in scenes if f >= base[0])[:300] or 'none'
                    last = next((describe_action(actions[i]) for _, _, kd, i in reversed(order)
                                 if kd == 'action' and i in placed and placed[i] <= base[0]), 'the boot')
                    divergence = (f'after {last} (PCSX2 frame {base[1]}, port frame {base[0]}), PCSX2 showed screen '
                                  f'0x{target:x} {gap} frames later; the port did not within {horizon - base[0]} frames '
                                  f'(its screens from there: {seen})')
                    diverged_at = base[0] + gap + 30
                    break
                port_anchor[k] = scenes[j][0]
                pos, base = j + 1, (scenes[j][0], anchors[k][0])
            else:
                a = actions[index]
                at = (port_anchor.get(a['anchor'], 0) if a['anchor'] >= 0 else 0) + a['delta'] + shift.get(index, 0)
                if placed.get(index) != at:
                    for later in [i for i in placed if i >= index]:  # moved: what follows is placed again
                        del placed[later]
                    placed[index] = at
                    new = True
                base = (at, a['frame'])
        if divergence:
            break
        if need is None and not new:
            # Every moment was in this run, where PCSX2 had it. Then the pictures lined up (twice at most: the second
            # one checks the first); the run is the result once no screenshot needs moving.
            # The lags found once and applied once (12/12, the capture test: the closest frame is the right one, 20 of
            # 20; correcting again and again made the moves oscillate). Windows widened first: a lag at a window's
            # edge is not known yet.
            # Lined up on the game's logic (12/12): each action at the same number of the game's frames from its screen's
            # start as in PCSX2, nothing moved by the pictures. The port's logic and its time (the vblanks, which
            # backgrounds and some animations follow) do not keep the console's ratio: no frame matches both (the
            # title's asteroids against its blinking text, the Solo book against the water, checked by eye); what
            # follows the time shows as a difference of rhythm, a real one of the port's.
            corrections, edges = {}, {}
            if os.environ.get('BENCH_LINE_UP_BY_PICTURES') == '1' and os.path.isdir(pcsx2_shots):
                corrections, edges = lag_corrections(actions, placed, pcsx2_shots, os.path.join(run, 'shots'))
                if alignments >= 1 or edges:
                    corrections = {}
            # A picture closest at its window's edge: the same picture is further off (a long load in PCSX2: the mode
            # menu, 2026-12-12); its window three times wider on that side, and the port run again.
            widened = []
            for i, side in edges.items():
                low, high = windows.get(i, WINDOW)
                wider = (max(WINDOW_LIMIT[0], low * 3), high) if side < 0 else (low, min(WINDOW_LIMIT[1], high * 3))
                if wider != (low, high):
                    windows[i] = wider
                    widened.append(f'{actions[i]["what"]} {wider[0]}..{wider[1]}')
            if widened:
                print('follow: closest picture at the edge, window widened: ' + ', '.join(widened), flush=True)
            if not corrections and not widened:
                break
            if corrections:
                alignments += 1
            for j, lag in corrections.items():
                shift[j] = shift.get(j, 0) + lag
            if corrections:
                print('follow: pictures lined up on PCSX2\'s: ' + ', '.join(
                    f'{actions[j]["what"]} {lag:+d}' for j, lag in corrections.items() if actions[j]['kind'] == 'shot'), flush=True)
            horizon = 0
            continue
        horizon = need if need is not None else 0
    else:
        divergence = 'the port could not be brought to follow PCSX2 in 40 runs'

    if divergence:
        # One more run with everything placed, and the port's picture where PCSX2's screen should have come.
        shots = window_shots(actions, placed, windows)
        if diverged_at:
            shots.append(('diverged', diverged_at))
        script = ','.join(f'{placed[i]}:{a["what"]}/{a["held"]}' for i, a in enumerate(actions)
                          if a['kind'] == 'press' and i in placed) or None
        ram = [placed[i] for i, a in enumerate(actions) if a['kind'] == 'ram' and i in placed]
        end = max([f for _, f in shots] + list(placed.values()) + [horizon]) + 30
        run, scenes, ending, card = launch(end, args.name, shots, script, quiet=True, ram=ram)
        runs.append(run)

    # The memory read at each "ram" moment: the game's part (the PCSX2 run's), compressed; the 32 MiB files removed.
    final = runs[-1]
    for earlier in runs[:-1]:
        shutil.rmtree(os.path.join(earlier, 'ram'), ignore_errors=True)
    ram_dir = os.path.join(final, 'ram')
    for i, a in enumerate(actions):
        if a['kind'] != 'ram' or i not in placed:
            continue
        raw = os.path.join(ram_dir, f'ram_{placed[i]}.bin')
        if os.path.isfile(raw) and memory:
            with open(raw, 'rb') as f:
                f.seek(memory['start'])
                data = f.read(memory['end'] - memory['start'])
            with open(os.path.join(ram_dir, a['what'] + '.bin.z'), 'wb') as f:
                f.write(zlib.compress(data, 1))
    if os.path.isdir(ram_dir):
        for name in os.listdir(ram_dir):
            if name.startswith('ram_') and name.endswith('.bin'):
                os.remove(os.path.join(ram_dir, name))

    extra = []
    for i, a in enumerate(actions):
        where = f'{a["delta"]:+d} from screen 0x{anchors[a["anchor"]][1]:x}' if a['anchor'] >= 0 else 'from the boot'
        if shift.get(i):
            where += f', moved {shift[i]:+d} to line the pictures up'

        extra.append(f'follow: frame {placed[i]:6d}  {describe_action(a)}  (PCSX2 frame {a["frame"]}, {where})'
                     if i in placed else f'follow: not reached  {describe_action(a)}  (PCSX2 frame {a["frame"]})')
    extra += notes
    extra.append(f'DIVERGED: {divergence}' if divergence else 'route done (PCSX2 followed)')
    with open(os.path.join(game['results'], 'port_timeline.json'), 'w', encoding='utf-8') as f:
        json.dump({'run': final, 'divergence': divergence or '', 'diverged_shot': 'diverged' if diverged_at else '',
                   'memory': memory, 'ram': ram_dir if os.path.isdir(ram_dir) else '',
                   'scenes': scenes,
                   'placed': [{'kind': a['kind'], 'what': a['what'], 'port_frame': placed.get(i),
                               'pcsx2_frame': a['frame'], 'anchor_scene': anchors[a['anchor']][1] if a['anchor'] >= 0 else None,
                               'delta': a['delta']} for i, a in enumerate(actions)]}, f, indent=1)
    if not divergence:
        os.makedirs(cache_dir, exist_ok=True)
        with open(cache_path, 'w', encoding='utf-8') as f:
            json.dump({'fingerprint': fingerprint, 'placed': {str(i): v for i, v in placed.items()},
                       'shift': {str(i): v for i, v in shift.items()}}, f, indent=1)
    write_result(final, scenes, ending, card, extra)


def record(args, game, launch, write_result, base_env, prefix):
    """--record NAME: the port with the bench's settings (as the PCSX2 run has them: the same card, 4:3, no modern
    start-up), its window shown, at the console's pace (SC3_PACED=1, deterministic), player 1's buttons written frame by
    frame (SC3_PAD_RECORD, the port's own recorder: the same format as --pad-script, what Record.bat writes too). The
    person plays, then closes the game. Kept in games/<game>/records/NAME/: pad_script.txt (the buttons), screens.txt
    (each screen's first frame), run.txt (where it was recorded)."""
    import re as _re
    if not _re.fullmatch(r'[A-Za-z0-9_-]+', args.record):
        raise SystemExit('--record: a name of letters, digits, "-" and "_"')
    folder = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records', args.record)
    if os.path.exists(folder):
        raise SystemExit(f'--record: {folder} exists already (another name, or remove it first)')
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    # Written where the port's sandbox can reach (the runs' folder), then kept with the game's routes.
    target = os.path.join(game['runs'], f'record-{args.record}.txt')
    if os.path.exists(target):
        os.remove(target)
    base_env['SC3_PACED'] = '1'
    base_env['SC3_PAD_RECORD'] = windows_path(target, prefix)
    print(f'record "{args.record}": the game opens; play with the pad, then close the game (its window).', flush=True)
    run, scenes, ending, card = launch(10 ** 9, f'record-{args.record}')
    if not os.path.isfile(target):
        raise SystemExit(f'record: no buttons written ({ending}; see {run}/port.log)')
    os.makedirs(folder)
    shutil.move(target, os.path.join(folder, 'pad_script.txt'))
    with open(os.path.join(folder, 'screens.txt'), 'w', encoding='utf-8') as f:
        f.writelines(f'frame {frame} scene 0x{scene:x}\n' for frame, scene in scenes)
    with open(os.path.join(folder, 'run.txt'), 'w', encoding='utf-8') as f:
        f.write(f'recorded {stamp} in {run}\ncard {card}\n{ending}\n')
    text = open(os.path.join(folder, 'pad_script.txt'), encoding='utf-8').read()
    presses = len([p_ for p_ in re.split(r'[,\s]+', text) if ':' in p_])
    print(f'record "{args.record}": {presses} presses, {len(scenes)} screens, kept in {folder}', flush=True)


def current_build(game, game_dir, quiet=False):
    """(29/12) the bench never tests a game folder built from older code: [build] sources (\"URL BRANCH KEY\" lines,
    KEY the built_from.ini line holding that tree's commit) against each branch's last commit (git ls-remote); a
    folder behind any of them is built again (build.py --quiet), and the run refused if it is still behind. A test
    run without the change it tests (A704-A705, 29/12: the engine pushed, never built) is no test."""
    sources = (game.get('build') or {}).get('sources') or []
    if not sources:
        return
    # (29/12, the queue's port runs in parallel) one check and build at a time: the others wait for it
    import fcntl
    lock = open(os.path.join(HERE, 'queue', '.build.lock'), 'w')
    fcntl.flock(lock, fcntl.LOCK_EX)
    def only_tools(url, old, new):
        # (29/12, A737: each push of the bench's own tools, in the engine's repository, built the game again) the
        # commits between the built one and the last touching nothing but tools/ (not part of the game): current.
        # Asked of GitHub's compare; any doubt (not GitHub, no answer, too many files) builds again.
        import json, re, urllib.request
        m = re.match(r'https://github\.com/([^/]+)/([^/]+?)(?:\.git)?$', url)
        if not m:
            return False
        cache = os.path.join(HERE, 'queue', '.tools_only.txt')
        line = f'{m.group(1)}/{m.group(2)} {old} {new}'
        if os.path.isfile(cache) and line in open(cache).read().splitlines():
            return True
        try:
            with urllib.request.urlopen(f'https://api.github.com/repos/{m.group(1)}/{m.group(2)}/compare/{old}...{new}',
                                        timeout=30) as r:
                data = json.load(r)
        except Exception:
            return False
        files = [f.get('filename', '') for f in data.get('files') or []]
        if data.get('status') != 'ahead' or not files or len(files) >= 300 or \
                any(not f.startswith('tools/') for f in files):
            return False
        with open(cache, 'a') as fh:
            fh.write(line + '\n')
        return True

    def behind():
        built = {}
        path = os.path.join(game_dir, 'built_from.ini')
        if os.path.isfile(path):
            for line in open(path, encoding='utf-8', errors='replace'):
                k, _, v = line.partition('=')
                built[k.strip()] = v.strip()
        late = []
        for source in sources:
            url, branch, key = source.split()
            out = subprocess.run(['git', 'ls-remote', url, f'refs/heads/{branch}'], stdout=subprocess.PIPE,
                                 stderr=subprocess.DEVNULL, universal_newlines=True, timeout=60).stdout.split()
            if out and built.get(key) and built.get(key) != out[0] and only_tools(url, built[key], out[0]):
                continue
            if out and built.get(key) != out[0]:
                late.append(f'{url} {branch}: built {built.get(key) or "(none)"[:12]}, last {out[0][:12]}')
        return late
    try:
        late = behind()
    except (OSError, subprocess.TimeoutExpired) as e:
        print(f'build check: the branches not read ({e}): the run goes on with the installed build', flush=True)
        return
    if not late:
        return
    print('build check: the installed game is behind (' + '; '.join(late) + '): built again', flush=True)
    code = subprocess.run([sys.executable, os.path.join(HERE, 'build.py'), '--quiet'] + ['--game', game['path']]).returncode
    late = behind() if code == 0 else late
    if late:
        raise SystemExit('build check: the installed game is still behind (' + '; '.join(late) + '): no run')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--check-build', action='store_true',
                        help="only check that the installed game is built from the branches' last commits ([build] "
                             "sources), build it again when it is not, and stop (replay.py does it once before its runs)")
    parser.add_argument('--frames', type=int, help="the game's frames to run (default 3000; with a route, how far past "
                                                    "the last press to look for the next screen)")
    parser.add_argument('--timeout', type=float, default=900.0, help='seconds before the run is stopped (default 900)')
    parser.add_argument('--card', help='a .ps2 card or a port card folder to start with (default: an empty card)')
    parser.add_argument('--pad-script', help="the port's pad script (frame:BUTTON/frames lines), default none")
    parser.add_argument('--shots', help="screenshots at these game frames (comma-separated): the run's shots/frame_N.png")
    parser.add_argument('--ram', help="the game's memory written at these frames (comma-separated): the run's ram/ram_N.bin")
    parser.add_argument('--vblank-log', action='store_true', help="each frame's vblanks in the port's log (PS2X_VBLANK_LOG)")
    parser.add_argument('--watch', help="these words of the game's memory (hexadecimal, comma-separated) in the port's log "
                                        "at each frame's end (PS2X_WATCH; a build with patches/bozoengine-watch-poke)")
    parser.add_argument('--watch-ranges', help="ADDRESS:BYTES[,...] (hexadecimal): these blocks of the game's memory in "
                                               "the port's log at each frame's end, one hexadecimal run each "
                                               "(PS2X_WATCH_RANGES; a build with patches/bozoengine-watch-ranges)")
    parser.add_argument('--watch-frames', help="FIRST-LAST[,...]: --watch's words and --watch-ranges' blocks written on these frames only "
                                               "(PS2X_WATCH_FRAMES; a build with patches/bozoengine-watch-frames)")
    parser.add_argument('--poke', help="FRAME:ADDRESS=VALUE[,...] (address and value hexadecimal): written into the game's "
                                       "memory at the end of that frame (PS2X_POKE; the same build)")
    parser.add_argument('--random-log', action='store_true',
                        help="each call of the game's random functions in the port's log, with its caller and result "
                             "(PS2X_RANDOM_LOG; a game whose port reads it, Soulcalibur III's fork)")
    parser.add_argument('--native-rand', action='store_true',
                        help="the port's native rand state (kept by the engine, not in the game's memory) in its log at "
                             "each frame's end (PS2X_RAND_STATE; a build with patches/bozoengine-native-rand)")
    parser.add_argument('--rand-poke', help="FRAME:STATE[,...] (state hexadecimal): the port's native rand state set at "
                                            "the end of that frame (PS2X_RAND_POKE; a build with "
                                            "patches/bozoengine-native-rand-poke)")
    parser.add_argument('--env', action='append', default=[], metavar='KEY=VALUE',
                        help='an environment variable for the port (a bench option of its build), as many as needed')
    parser.add_argument('--save-state-at', type=int, metavar='F',
                        help="the port's state saved when F frames have ended, as runs/<game>/states/<name>_F.bin (--save-state)")
    parser.add_argument('--load-state', metavar='FILE', help="a state of the port loaded before its first frame "
                                                             "(--load-state; the frames go on from the state's)")
    parser.add_argument('--field-per-frame', action='store_true',
                        help='a frame never takes more than one field (PS2X_FIELD_PER_FRAME, the engine\'s bench option: '
                             'a vblank due while the game\'s thread still runs held until it waits)')
    parser.add_argument('--skip', help="ADDRESS[,...] (hexadecimal): game functions made to return at once, the bench's "
                                       "\"skip\" lines (PS2X_SKIP; a game whose port reads it, Soulcalibur III's fork)")
    parser.add_argument('--lutris-game', help="the game's slug in Lutris (default: the game's settings', else the game "
                                              "whose folder holds the port's program)")
    parser.add_argument('--name', default='port', help='the run folder\'s name after its date (default "port")')
    parser.add_argument('--real-time', action='store_true',
                        help='the port on the PC\'s clock as players run it (not deterministic): to tell a difference of '
                             'the deterministic mode from one of the port')
    parser.add_argument('--record', metavar='NAME',
                        help="a person plays the port with the pad, its window shown, at the console's pace, with the bench's "
                             "settings: player 1's buttons written as a pad script, with the run's screens, to "
                             "games/<game>/records/NAME/ (replayed later: --pad-script, and by the bench)")
    parser.add_argument('--route', help='a route to follow (route.py): its presses found from the port\'s screens')
    parser.add_argument('--follow', help="a PCSX2 run's timeline (probe.py's results/<game>/pcsx2_timeline.json) done "
                                         "again in the port")
    parser.add_argument('--sound', action='store_true', help="the port's sound on (default: sent to a silent output of "
                                                             "the sound server: the game's sound is worked out the same)")
    parser.add_argument('--visible', action='store_true',
                        help='the windows shown (default: none on the desktop, PCSX2 in weston without a screen, the port '
                             'hidden by the engine; 12/12: the same frames either way)')
    parser.add_argument('--show', action='store_true', help='print the command and stop')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    if args.record:  # someone plays: the window, the sound, all the time it takes
        args.visible, args.sound, args.timeout = True, True, max(args.timeout, 4 * 3600.0)
    args.hidden = not args.visible
    game = bench_game.load(args.game)
    if args.record and not args.skip:
        # A recording runs as its replays will (14/12: recorded without the "skip" lines of state.txt, the game's
        # random stirring on, partie2 drew Sophitia; replayed with them, Xianghua: not the fight that was played)
        state = (os.path.expanduser(os.environ['BENCH_STATE_FILE']) if os.environ.get('BENCH_STATE_FILE')
                 else os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
        if os.path.isfile(state):
            skips = [m.group(1) for m in (re.match(r'skip\s+0x([0-9a-fA-F]+)', line) for line in open(state, encoding='utf-8')) if m]
            if skips:
                args.skip = ','.join(skips)
                print(f'record: skipped as in the replays (state.txt): {args.skip}', flush=True)
    if args.card is None and game['card']:
        args.card = game['card']
    port = game['port']
    program, elf, disc = port['program'], port.get('elf', ''), port.get('disc', '')

    data, flatpak, config_path, config = find_game(args.lutris_game or port.get('lutris_game') or None, program)
    exe = config.get('game.exe', '')
    game_dir = game_folder(port, config)
    if not os.environ.get('BENCH_BUILD_CHECKED') or args.check_build:
        current_build(game, game_dir)
        os.environ['BENCH_BUILD_CHECKED'] = '1'
    if args.check_build:
        print('build check: the installed game is current', flush=True)
        return
    prefix = config.get('game.prefix', '')
    runner_version = config.get('wine.version') or read_yaml(os.path.join(data, 'runners', 'wine.yml')).get('wine.version', '')
    runner = os.path.join(data, 'runners', 'wine', runner_version)
    umu = os.path.join(data, 'runtime', 'umu', 'umu-run')
    # (01/01/2027, Harry) the bench's own Proton and umu ([port] runtime = "bench"): the pinned releases in <bench>/runtime
    # (runtime.py), run on the host, not Lutris's runner and umu in its Flatpak. (B037: on the host, the game's OpenGL
    # context refused by X, GLX BadValue, with the NVIDIA driver: "lutris", Lutris's Flatpak, stays the default until
    # that is solved)
    runtime_env = {}
    if port.get('runtime', 'lutris') == 'bench':
        import runtime as bench_runtime
        runner, umu, runtime_env = bench_runtime.proton_and_umu()
        runner_version = os.path.basename(runner)
        flatpak = False
    for path, what in ((os.path.join(game_dir, program), 'the port'),
                       (os.path.join(game_dir, elf) if elf else game_dir, "the game's ELF"),
                       (os.path.join(game_dir, disc) if disc else game_dir, "the game's disc"), (prefix, 'the prefix'),
                       (os.path.join(runner, 'proton'), f'the runner {runner_version} (a Proton build)'),
                       (umu, 'umu (the bench\'s runtime/, or Lutris\'s)')):
        if not os.path.exists(path):
            raise SystemExit(f'not found: {what}: {path}')

    base_env = {k[len('system.env.'):]: v for k, v in config.items() if k.startswith('system.env.')}
    base_env.update({'WINEPREFIX': prefix, 'PROTONPATH': runner, 'GAMEID': base_env.get('GAMEID', 'umu-default')})
    base_env.update(runtime_env)
    base_env.update(SETTINGS)
    base_env.update({k: str(v) for k, v in port.get('env', {}).items()})
    if args.real_time:
        del base_env['PS2X_DETERMINISTIC']
    if not args.visible and not getattr(args, 'record', None):
        # (29/12, the tests' speed: partie11, 23985 frames in 405 s, 59 frames/s, 58 presents/s: each frame held to its
        # present, the present to the screen's 60 Hz) the hidden runs' presents not waiting for the screen; a run with no
        # capture not holding its frames to their pictures either (nothing named by them)
        base_env['PS2X_VSYNC'] = '0'
        if not args.shots and not getattr(args, 'route', None):
            base_env.pop('PS2X_LOCKSTEP_HOLD', None)
    if args.vblank_log:
        base_env['PS2X_VBLANK_LOG'] = '1'
    if args.watch:
        base_env['PS2X_WATCH'] = args.watch
    if args.watch_ranges:
        base_env['PS2X_WATCH_RANGES'] = args.watch_ranges
    if args.watch_frames:
        base_env['PS2X_WATCH_FRAMES'] = args.watch_frames
    if args.poke:
        base_env['PS2X_POKE'] = args.poke
    if args.random_log:
        base_env['PS2X_RANDOM_LOG'] = '1'
    if args.native_rand:
        base_env['PS2X_RAND_STATE'] = '1'
    if args.rand_poke:
        base_env['PS2X_RAND_POKE'] = args.rand_poke
    if args.skip:
        base_env['PS2X_SKIP'] = args.skip
    if getattr(args, 'field_per_frame', False):
        base_env['PS2X_FIELD_PER_FRAME'] = '1'
    if getattr(args, 'record', None):
        # (26/12, partie8) a recording runs at the replay's own pace: the replay's port settings (its --port-env), or
        # its presses land elsewhere in the replay (the title's press of partie8, recorded without them, fell in the
        # film in the replay and cut it: the menus 2 frames apart from PCSX2's after). --env still overrides.
        base_env.update(RECORD_BENCH_ENV)
    for item in getattr(args, 'env', None) or []:
        key, _, value = item.partition('=')
        base_env[key] = value or '1'
    # (29/12) the IOP rules' measured values (replay.py measure_iop, runs/<game>/iop_timing.txt), never set by hand
    if any(base_env.get(k) == '1' for k in ('PS2X_CD_IOP_MOMENT', 'PS2X_CD_SEARCH_TIMED', 'PS2X_CD_MODULE_TIMED')):
        timing = os.path.join(game['runs'], 'iop_timing.txt')
        if os.path.isfile(timing):
            for line in open(timing, encoding='utf-8'):
                k, _, v = line.strip().partition('=')
                if k.startswith('PS2X_') and v.isdigit():
                    base_env.setdefault(k, v)
    # Silent by default: the port's sound sent to a silent output of the sound server (a "null sink", made for the
    # bench and removed after it; PULSE_SINK sends a program there). SDL's dummy driver did nothing under Proton (tried),
    # so the sound is still worked out by the game and the port the same way, only nobody hears it.
    silent_sink = None
    if not args.sound:
        silent_sink = silent_output()
        if silent_sink and silent_sink['module']:
            import atexit
            atexit.register(lambda: subprocess.run(['pactl', 'unload-module', silent_sink['module']], capture_output=True))
        if silent_sink:
            base_env['PULSE_SINK'] = silent_sink['name']
    scene_line = re.compile(port['scene_log'])

    def launch(frames, name, shots=(), script=None, quiet=False, ram=()):
        """One run of the port: its folder, its screens [(frame, scene)], how it ended. shots: [(label, frame)]."""
        stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
        run = os.path.join(game['runs'], f'{stamp}-{name}')
        while os.path.exists(run):
            run += '_'
        log = os.path.join(run, 'port.log')
        env = dict(base_env)
        env['PS2X_USER_DIR'] = windows_path(os.path.join(run, 'user'), prefix)
        if getattr(args, 'record', None):
            # (18/12) a recording played full screen (borderless, the desktop's size): the picture only, the game's
            # logic and the buttons written the same
            os.makedirs(os.path.join(run, 'user'), exist_ok=True)
            with open(os.path.join(run, 'user', 'video.ini'), 'w', encoding='utf-8') as fh:
                fh.write('mode = borderless\n')
        env['PS2X_LOG_FILE'] = windows_path(log, prefix)
        program_args = [os.path.join(game_dir, program)]
        if elf:
            program_args += ['--elf', windows_path(os.path.join(game_dir, elf), prefix)]
        if disc:
            program_args += ['--iso', windows_path(os.path.join(game_dir, disc), prefix)]
        program_args += ['--card-dir', windows_path(os.path.join(run, 'cards'), prefix), '--quit-after', str(frames)]
        if getattr(args, 'save_state_at', None):  # the port's state when F frames have ended: states/<name>_F.bin
            states = os.path.join(game['runs'], 'states')
            os.makedirs(states, exist_ok=True)
            program_args += ['--save-state', windows_path(os.path.join(states, f'{args.name}_{args.save_state_at}.bin'),
                                                          prefix), '--save-state-at', str(args.save_state_at)]
        if getattr(args, 'load_state', None):  # a state of the port loaded before its first frame
            program_args += ['--load-state', windows_path(os.path.abspath(args.load_state), prefix)]
        if shots:
            program_args += ['--capture-dir', windows_path(os.path.join(run, 'shots'), prefix),
                             '--capture-frames', ','.join(str(f) for f in sorted({f for _, f in shots}))]
            # Each game frame shown once, a capture named by its picture's own frame ([port] lockstep: the port's option).
            if port.get('lockstep'):
                program_args.append(port['lockstep'])
        if args.hidden and port.get('hidden'):  # no window on the desktop ([port] hidden: the port's option)
            program_args.append(port['hidden'])
        if script:
            program_args += ['--pad-script', windows_path(os.path.join(run, 'pad_script.txt'), prefix)]
        if ram:  # the game's memory written at these frames (the engine's PS2X_RAM_DUMP): ram/ram_<frame>.bin
            env['PS2X_RAM_DUMP'] = ','.join(str(f) for f in sorted(set(ram)))
            env['PS2X_RAM_DUMP_DIR'] = windows_path(os.path.join(run, 'ram'), prefix)
        if flatpak:
            command = ['flatpak', 'run', f'--filesystem={os.path.dirname(game["runs"])}', f'--command={umu}']
            command += [f'--env={k}={v}' for k, v in env.items()] + [FLATPAK_ID] + program_args
        else:
            command = [umu] + program_args
        if args.show:
            print('\n'.join(command))
            raise SystemExit(0)
        os.makedirs(os.path.join(run, 'user'), exist_ok=True)
        if shots:
            os.makedirs(os.path.join(run, 'shots'))
        if ram:
            os.makedirs(os.path.join(run, 'ram'))
        if script:
            with open(os.path.join(run, 'pad_script.txt'), 'w', encoding='utf-8') as f:
                f.write(script + '\n')
        card = prepare_card(args.card, os.path.join(run, 'cards'))

        # The run's record: what was run, from what.
        built = os.path.join(game_dir, 'built_from.ini')
        with open(os.path.join(run, 'run.txt'), 'w', encoding='utf-8') as f:
            f.write(f'date {stamp}\ngame {game["path"]}\nlutris {config_path}\nprefix {prefix}\nrunner {runner_version}\n'
                    f'card {card}\nframes {frames}\npad script {script or "none"}\n')
            f.writelines(f'env {k}={v}\n' for k, v in env.items())
            if os.path.isfile(built):
                f.write('\n' + open(built, encoding='utf-8', errors='replace').read())
        if not quiet:
            print(f'{game["game"]["name"]}: {game_dir}\nthe run: {run}\ncard: {card}\nup to frame {frames} (closes by itself)',
                  flush=True)
        started = time.monotonic()
        process = subprocess.Popen(command, env=None if flatpak else {**os.environ, **env}, stdout=subprocess.DEVNULL,
                                   stderr=open(os.path.join(run, 'runner.txt'), 'w'), start_new_session=True)
        try:
            # (29/12, the tests' speed: stopped at the first difference) the run's stop file (run/stop) ends it early
            stop_file = os.path.join(run, 'stop')
            while process.poll() is None:
                if time.monotonic() - started > args.timeout:
                    raise subprocess.TimeoutExpired(command, args.timeout)
                if os.path.exists(stop_file):
                    os.killpg(process.pid, signal.SIGTERM)
                    try:
                        process.wait(20)
                    except subprocess.TimeoutExpired:
                        os.killpg(process.pid, signal.SIGKILL)
                    break
                time.sleep(0.5)
            ending = f'closed by itself after {time.monotonic() - started:.0f} s (code {process.returncode})' \
                if not os.path.exists(stop_file) else f'stopped by its stop file after {time.monotonic() - started:.0f} s'
        except subprocess.TimeoutExpired:
            # Only this run's processes (its own process group): other games keep running.
            os.killpg(process.pid, signal.SIGTERM)
            try:
                process.wait(20)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
            ending = f'stopped after {args.timeout:.0f} s (timeout)'
        scenes = []
        if os.path.isfile(log):
            for raw in open(log, encoding='utf-8', errors='replace'):
                m = scene_line.search(raw)
                if m:
                    # The engine's frames ended when the port writes them (third group): the count the pad script, the
                    # captures and the memory dumps are keyed on; else the game's own counter.
                    ended = m.group(3) if m.re.groups >= 3 else None
                    scenes.append((int(ended) if ended else int(m.group(1)), int(m.group(2), 0)))
        else:
            ending += f'; no log: {log} (see runner.txt in the run folder)'
        # The captures named: the port writes frame_00000N.png at the first picture it shows at or after each frame asked
        # (N: that picture's frame, in lockstep). Each label takes the first one at or after its frame; the frames they
        # show are kept in shots/frames.json (label: frame).
        if shots:
            made = sorted((int(f[6:-4]), f) for f in os.listdir(os.path.join(run, 'shots'))
                          if f.startswith('frame_') and f.endswith('.png') and f[6:-4].isdigit())
            shown = {}
            for label, frame in shots:
                hit = next(((n, f) for n, f in made if n >= frame), None)
                if hit:
                    shutil.copy(os.path.join(run, 'shots', hit[1]), os.path.join(run, 'shots', f'{label}.png'))
                    shown[label] = hit[0]
            for _, name in made:
                os.remove(os.path.join(run, 'shots', name))
            with open(os.path.join(run, 'shots', 'frames.json'), 'w', encoding='utf-8') as f:
                json.dump(shown, f, indent=0)
            missing = [label for label, _ in shots if label not in shown and '~' not in label and '__at' not in label]
            if missing:
                ending += f'; no capture for {", ".join(missing)}'
        return run, scenes, ending, card

    def write_result(run, scenes, ending, card, extra=()):
        lines = [f'port {runner_version} {os.path.basename(run)}', f'card {card}']
        lines += [f'frame {frame:6d}  scene 0x{scene:x}' for frame, scene in scenes]
        lines += list(extra)
        lines.append(ending)
        out = os.path.join(game['results'], 'port_probe.txt')
        with open(out, 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
        print('\n'.join(lines[2:]))
        print(f'written: {out}')

    if args.follow:
        follow(args, game, launch, write_result, base_env, game_dir, program)
        return

    if args.record:
        record(args, game, launch, write_result, base_env, prefix)
        return

    if not args.route:
        shots = [(f'frame_{int(n)}', int(n)) for n in args.shots.split(',') if n.strip()] if args.shots else []
        script = open(args.pad_script, encoding='utf-8').read().strip() if args.pad_script else None
        ram = [int(n) for n in args.ram.split(',') if n.strip()] if args.ram else []
        run, scenes, ending, card = launch(args.frames or 3000, args.name, shots, script, ram=ram)
        write_result(run, scenes, ending, card)
        return

    # A route: each press's frame found from the port's own screens, the port run again after each new press (its
    # frames up to a press are the same every time: deterministic), then a last run with the screenshots.
    try:
        steps = routes.load(args.route)
    except routes.RouteError as e:
        raise SystemExit(str(e))
    if args.real_time:
        raise SystemExit('a route needs the deterministic mode (no --real-time)')
    # The presses found last time, kept while nothing they depend on changed (the route, the card, the port's program
    # and settings): one run then instead of one a press.
    cache_dir = os.path.join(game['results'], 'route_cache')
    cache_path = os.path.join(cache_dir, os.path.splitext(os.path.basename(args.route))[0] + '.json')
    program_path = os.path.join(game_dir, program)
    built_from = os.path.join(game_dir, 'built_from.ini')
    fingerprint = hashlib.sha256(json.dumps({
        'bench': 2,  # bumped when the way presses and resting frames are found changes (2: black is never at rest)
        'route': open(args.route, encoding='utf-8').read(),
        'card': args.card or '',
        'env': sorted((k, v) for k, v in base_env.items() if k != 'PULSE_SINK'),
        'program': file_hash(program_path),  # its content: a build installed again unchanged keeps the presses
        'built_from': open(built_from, encoding='utf-8', errors='replace').read() if os.path.isfile(built_from) else '',
    }, sort_keys=True).encode()).hexdigest()
    cached = None
    if os.path.isfile(cache_path):
        try:
            cached = json.load(open(cache_path, encoding='utf-8'))
        except ValueError:
            cached = None
    if cached and cached.get('fingerprint') == fingerprint:
        presses = [tuple(p) for p in cached['presses']]
        shots = [tuple(p) for p in cached['shots']]
        rest = dict(cached.get('rest', {}))
        script = ','.join(f'{f}:{b}/{h}' for f, b, h in presses) or None
        print(f'route: the presses found last time ({len(presses)}), one run to check them', flush=True)
        run, scenes, ending, card = launch(cached['end'], args.name, shots, script)
        resolved, stop = routes.resolve(steps, scenes, cached['end'], rest)
        ending += ''.join(f'; {n}' for n in cached.get('notes', []))
        found = sorted({(frame, step[1], step[2]) for step, frame in resolved if step[0] == 'press'})
        if stop is None and found == sorted(presses) and route_shots(resolved) == shots:
            extra = [f'route: frame {frame:6d}  {routes.describe(step)}' for step, frame in resolved]
            extra.append('route done (the presses found last time, checked)')
            write_result(run, scenes, ending, card, extra)
            return
        print('route: the game no longer goes the same way, searching again', flush=True)

    lookahead = args.frames or 3000
    presses = []  # (frame, button, held)
    rest, notes = {}, []  # the resting frame of each "shot ... still", and what to note about them
    attempt = 0
    while True:
        attempt += 1
        horizon = max([p[0] + p[2] for p in presses] + list(rest.values()) + [0]) + lookahead
        script = ','.join(f'{f}:{b}/{h}' for f, b, h in presses) or None
        print(f'route: run {attempt}, {len(presses)} press(es) known, up to frame {horizon}', flush=True)
        run, scenes, ending, card = launch(horizon, f'{args.name}-route{attempt}', script=script, quiet=True)
        resolved, stop = routes.resolve(steps, scenes, horizon, rest)
        known = {(f, b) for f, b, _ in presses}
        new = [(frame, step[1], step[2]) for step, frame in resolved
               if step[0] == 'press' and (frame, step[1]) not in known]
        if new:
            presses.append(new[0])  # the first new press only: the screens after it change with it
            continue
        if stop is None:
            break
        if isinstance(stop, tuple) and stop[0] == 'still':
            # A screenshot at rest: a series from its frame, in a run with only the presses before it (the ones
            # after would disturb the picture), then the route goes on from the frame it came to rest.
            label, start = stop[1], stop[2]
            series = [(f'{label}~{n}', start + n * routes.STILL_STEP)
                      for n in range(routes.STILL_WITHIN // routes.STILL_STEP + 1)]
            attempt += 1
            print(f'route: run {attempt}, "{label}" until its picture comes to rest', flush=True)
            still_run, _, _, _ = launch(series[-1][1] + 30, f'{args.name}-still-{label}', series, script, quiet=True)
            rest[label], note = rest_frame(os.path.join(still_run, 'shots'), label, start)
            if note:
                notes.append(note)
            continue
        if stop == 'beyond':
            lookahead *= 2
            if lookahead > 200_000:
                raise SystemExit('route: the run never got far enough')
            continue
        write_result(run, scenes, f'route stopped: {stop}', card)
        raise SystemExit(f'route stopped: {stop}')

    shots = route_shots(resolved)
    end = max([frame for _, frame in shots] + [frame for _, frame in resolved] + [0]) + 30
    script = ','.join(f'{f}:{b}/{h}' for f, b, h in presses) or None
    run, scenes, ending, card = launch(end, args.name, shots, script)
    ending += ''.join(f'; {n}' for n in notes)
    resolved, stop = routes.resolve(steps, scenes, end, rest)
    extra = [f'route: frame {frame:6d}  {routes.describe(step)}' for step, frame in resolved]
    extra.append('route done' if stop is None else f'route not followed to its end in the last run: {stop}')
    if script:
        with open(os.path.join(game['results'], 'port_route_pad_script.txt'), 'w', encoding='utf-8') as f:
            f.write(script + '\n')
    if stop is None:
        os.makedirs(cache_dir, exist_ok=True)
        with open(cache_path, 'w', encoding='utf-8') as f:
            json.dump({'fingerprint': fingerprint, 'presses': presses, 'shots': shots, 'end': end, 'rest': rest,
                       'notes': notes}, f, indent=1)
    write_result(run, scenes, ending, card, extra)


if __name__ == '__main__':
    main()

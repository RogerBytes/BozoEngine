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
            if not slug and not os.path.isfile(os.path.join(os.path.dirname(exe), program)):
                continue
            return data, flatpak, os.path.join(games, name), config
    raise SystemExit('no Lutris game found' + (f' named {slug}' if slug else f' whose folder holds {program}') +
                     ' (give it with --lutris-game <slug>)')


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


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--frames', type=int, help="the game's frames to run (default 3000; with a route, how far past "
                                                    "the last press to look for the next screen)")
    parser.add_argument('--timeout', type=float, default=900.0, help='seconds before the run is stopped (default 900)')
    parser.add_argument('--card', help='a .ps2 card or a port card folder to start with (default: an empty card)')
    parser.add_argument('--pad-script', help="the port's pad script (frame:BUTTON/frames lines), default none")
    parser.add_argument('--shots', help="screenshots at these game frames (comma-separated): the run's shots/frame_N.png")
    parser.add_argument('--lutris-game', help="the game's slug in Lutris (default: the game's settings', else the game "
                                              "whose folder holds the port's program)")
    parser.add_argument('--name', default='port', help='the run folder\'s name after its date (default "port")')
    parser.add_argument('--real-time', action='store_true',
                        help='the port on the PC\'s clock as players run it (not deterministic): to tell a difference of '
                             'the deterministic mode from one of the port')
    parser.add_argument('--route', help='a route to follow (route.py): its presses found from the port\'s screens')
    parser.add_argument('--sound', action='store_true', help="the port's sound on (default: sent to a silent output of "
                                                             "the sound server: the game's sound is worked out the same)")
    parser.add_argument('--show', action='store_true', help='print the command and stop')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    game = bench_game.load(args.game)
    if args.card is None and game['card']:
        args.card = game['card']
    port = game['port']
    program, elf, disc = port['program'], port.get('elf', ''), port.get('disc', '')

    data, flatpak, config_path, config = find_game(args.lutris_game or port.get('lutris_game') or None, program)
    exe = config.get('game.exe', '')
    game_dir = os.path.dirname(exe)
    prefix = config.get('game.prefix', '')
    runner_version = config.get('wine.version') or read_yaml(os.path.join(data, 'runners', 'wine.yml')).get('wine.version', '')
    runner = os.path.join(data, 'runners', 'wine', runner_version)
    umu = os.path.join(data, 'runtime', 'umu', 'umu-run')
    for path, what in ((os.path.join(game_dir, program), 'the port'),
                       (os.path.join(game_dir, elf) if elf else game_dir, "the game's ELF"),
                       (os.path.join(game_dir, disc) if disc else game_dir, "the game's disc"), (prefix, 'the prefix'),
                       (os.path.join(runner, 'proton'), f'the runner {runner_version} (a Proton build)'),
                       (umu, 'umu (Lutris installs it with its runtime)')):
        if not os.path.exists(path):
            raise SystemExit(f'not found: {what}: {path}')

    base_env = {k[len('system.env.'):]: v for k, v in config.items() if k.startswith('system.env.')}
    base_env.update({'WINEPREFIX': prefix, 'PROTONPATH': runner, 'GAMEID': base_env.get('GAMEID', 'umu-default')})
    base_env.update(SETTINGS)
    base_env.update({k: str(v) for k, v in port.get('env', {}).items()})
    if args.real_time:
        del base_env['PS2X_DETERMINISTIC']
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

    def launch(frames, name, shots=(), script=None, quiet=False):
        """One run of the port: its folder, its screens [(frame, scene)], how it ended. shots: [(label, frame)]."""
        stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
        run = os.path.join(game['runs'], f'{stamp}-{name}')
        while os.path.exists(run):
            run += '_'
        log = os.path.join(run, 'port.log')
        env = dict(base_env)
        env['PS2X_USER_DIR'] = windows_path(os.path.join(run, 'user'), prefix)
        env['PS2X_LOG_FILE'] = windows_path(log, prefix)
        program_args = [os.path.join(game_dir, program)]
        if elf:
            program_args += ['--elf', windows_path(os.path.join(game_dir, elf), prefix)]
        if disc:
            program_args += ['--iso', windows_path(os.path.join(game_dir, disc), prefix)]
        program_args += ['--card-dir', windows_path(os.path.join(run, 'cards'), prefix), '--quit-after', str(frames)]
        if shots:
            program_args += ['--capture-dir', windows_path(os.path.join(run, 'shots'), prefix),
                             '--capture-frames', ','.join(str(f) for f in sorted({f for _, f in shots}))]
        if script:
            program_args += ['--pad-script', windows_path(os.path.join(run, 'pad_script.txt'), prefix)]
        if flatpak:
            command = ['flatpak', 'run', f'--filesystem={os.path.dirname(game["runs"])}', f'--command={umu}']
            command += [f'--env={k}={v}' for k, v in env.items()] + [FLATPAK_ID] + program_args
        else:
            command = [umu] + program_args
        if args.show:
            print('\n'.join(command))
            raise SystemExit(0)
        os.makedirs(os.path.join(run, 'user'))
        if shots:
            os.makedirs(os.path.join(run, 'shots'))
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
            process.wait(args.timeout)
            ending = f'closed by itself after {time.monotonic() - started:.0f} s (code {process.returncode})'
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
                    scenes.append((int(m.group(1)), int(m.group(2), 0)))
        else:
            ending += f'; no log: {log} (see runner.txt in the run folder)'
        # The captures named: the port writes frame_00000N.png at the first picture it shows after each frame asked (N:
        # its frames ended then, which can be a few frames later), so they are matched in order.
        if shots:
            made = sorted(f for f in os.listdir(os.path.join(run, 'shots')) if f.startswith('frame_') and f.endswith('.png'))
            frames = sorted({frame for _, frame in shots})  # one capture a frame, whatever the labels on it
            by_frame = dict(zip(frames, made))
            for label, frame in shots:
                if frame in by_frame:
                    shutil.copy(os.path.join(run, 'shots', by_frame[frame]), os.path.join(run, 'shots', f'{label}.png'))
            for name in made:
                os.remove(os.path.join(run, 'shots', name))
            if len(made) != len(frames):
                ending += f'; {len(made)} capture(s) for {len(frames)} asked'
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

    if not args.route:
        shots = [(f'frame_{int(n)}', int(n)) for n in args.shots.split(',') if n.strip()] if args.shots else []
        script = open(args.pad_script, encoding='utf-8').read().strip() if args.pad_script else None
        run, scenes, ending, card = launch(args.frames or 3000, args.name, shots, script)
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

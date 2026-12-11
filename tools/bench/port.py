#!/usr/bin/env python3
"""The bench's port run: the game's port started as Lutris starts it (its GE-Proton runner and the game's
prefix, through umu, inside the Lutris Flatpak's sandbox), but with the game's original settings, deterministic, in a
run folder of its own: nothing of the everyday game is changed (its settings, its memory card, its logs).

  python3 port.py                      boot, no button, up to the game's frame 3000, then the port closes by itself
  python3 port.py --frames 5000        further
  python3 port.py --card my_card.ps2   with a copy of this card's saves (a PCSX2 .ps2 card, or a port card folder)
  python3 port.py --real-time          on the PC's clock, as players run it (default: deterministic, as fast as it can)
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
    parser.add_argument('--frames', type=int, default=3000, help="the game's frames to run (default 3000)")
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
    parser.add_argument('--show', action='store_true', help='print the command and stop')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    game = bench_game.load(args.game)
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

    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    run = os.path.join(game['runs'], f'{stamp}-{args.name}')
    results = game['results']
    log = os.path.join(run, 'port.log')
    env = {k[len('system.env.'):]: v for k, v in config.items() if k.startswith('system.env.')}
    env.update({'WINEPREFIX': prefix, 'PROTONPATH': runner, 'GAMEID': env.get('GAMEID', 'umu-default')})
    env.update(SETTINGS)
    env.update({k: str(v) for k, v in port.get('env', {}).items()})
    if args.real_time:
        del env['PS2X_DETERMINISTIC']
    env['PS2X_USER_DIR'] = windows_path(os.path.join(run, 'user'), prefix)
    env['PS2X_LOG_FILE'] = windows_path(log, prefix)
    program_args = [os.path.join(game_dir, program)]
    if elf:
        program_args += ['--elf', windows_path(os.path.join(game_dir, elf), prefix)]
    if disc:
        program_args += ['--iso', windows_path(os.path.join(game_dir, disc), prefix)]
    program_args += ['--card-dir', windows_path(os.path.join(run, 'cards'), prefix), '--quit-after', str(args.frames)]
    if args.shots:
        program_args += ['--capture-dir', windows_path(os.path.join(run, 'shots'), prefix),
                         '--capture-frames', ','.join(n.strip() for n in args.shots.split(',') if n.strip())]
    if args.pad_script:
        program_args += ['--pad-script', windows_path(args.pad_script, prefix)]
    if flatpak:
        command = ['flatpak', 'run', f'--filesystem={os.path.dirname(game["runs"])}', f'--command={umu}']
        command += [f'--env={k}={v}' for k, v in env.items()] + [FLATPAK_ID] + program_args
    else:
        command = [umu] + program_args

    if args.show:
        print('\n'.join(command))
        return
    os.makedirs(os.path.join(run, 'user'))
    if args.shots:
        os.makedirs(os.path.join(run, 'shots'))
    card = prepare_card(args.card, os.path.join(run, 'cards'))

    # The run's record: what was run, from what.
    built = os.path.join(game_dir, 'built_from.ini')
    with open(os.path.join(run, 'run.txt'), 'w', encoding='utf-8') as f:
        f.write(f'date {stamp}\ngame {game["path"]}\nlutris {config_path}\nprefix {prefix}\nrunner {runner_version}\n'
                f'card {card}\nframes {args.frames}\n')
        f.writelines(f'env {k}={v}\n' for k, v in env.items())
        if os.path.isfile(built):
            f.write('\n' + open(built, encoding='utf-8', errors='replace').read())

    print(f'{game["game"]["name"]}: {game_dir}\nthe run: {run}\ncard: {card}\nup to frame {args.frames} (closes by itself)',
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

    lines = [f'port {runner_version} {os.path.basename(run)}', f'card {card}']
    scene_line = re.compile(port['scene_log'])
    if os.path.isfile(log):
        for raw in open(log, encoding='utf-8', errors='replace'):
            m = scene_line.search(raw)
            if m:
                lines.append(f'frame {int(m.group(1)):6d}  scene 0x{int(m.group(2), 0):x}')
    else:
        lines.append(f'no log: {log} (see runner.txt in the run folder)')
    lines.append(ending)
    out = os.path.join(results, 'port_probe.txt')
    with open(out, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    print('\n'.join(lines[1:]))
    print(f'written: {out}')


if __name__ == '__main__':
    main()

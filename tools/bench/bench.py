#!/usr/bin/env python3
"""The bench in one command: for each of a game's routes, the PCSX2 run, then the port's run, then both compared (their
screens and their screenshots); the problems found ranked, in a report to open in a browser.

  python3 bench.py                          every route of the game (games/<game>/*.route)
  python3 bench.py --routes title,solo_menu only these
  python3 bench.py --build                  the port built and installed first (build.py; stops if the build fails)
  python3 bench.py --card X.ps2             the same card for both runs (default: an empty card)

The watchdog: a run that stalls (PCSX2's frame counter stuck: probe.py's --stall), crashes (PCSX2 closed, the port's
code not 0), times out or cannot follow its route is noted as a problem and the bench goes on with the next route.
The problems, most serious first:
  1  a crash, a stall, a timeout, a route that could not be followed (in either run)
  2  screens that differ (a screen one run never showed)
  3  a screenshot that differs clearly (more than half its picture)
  4  a screenshot that differs somewhat (more than a fifth)
Differences already known and explained are listed in games/<game>/known.txt (one a line: "route: text" where text is
part of the problem's line, then "# why"): they are shown apart, greyed, instead of among the problems.

The report: results/<game>/report/<date>/index.html (with each route's runs, tables and pictures beside it), opened in
the browser at the end (xdg-open; --no-open not to), its link printed too.
"""
import argparse
import datetime
import html
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bench_game  # noqa: E402
import compare  # noqa: E402
import shots  # noqa: E402

SEVERITY = {1: 'crash, stall or route not followed', 2: 'screens differ', 3: 'picture differs clearly',
            4: 'picture differs somewhat'}


def run_step(command, log):
    """A script of the bench run, its output kept; its exit code."""
    with open(log, 'w', encoding='utf-8', errors='replace') as out:
        process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        for line in process.stdout:
            out.write(line)
            print(f'    {line.rstrip()}', flush=True)
        return process.wait()


def run_problems(text, who):
    """Problems a run's result tells of itself."""
    problems = []
    for line in text.splitlines():
        if re.search(r'STALLED|CLOSED|timeout|route stopped|never written|no log|capture\(s\) for', line):
            problems.append((1 if 'never written' not in line and 'capture(s)' not in line else 3, f'{who}: {line.strip()}'))
        m = re.search(r'closed by itself after \d+ s \(code (-?\d+)\)', line)
        if m and m.group(1) != '0':
            problems.append((1, f'{who}: the port ended with code {m.group(1)} (a crash?): {line.strip()}'))
    return problems


def copy_result(source, target, who):
    if os.path.isfile(source):
        shutil.copy(source, target)
    else:
        with open(target, 'w', encoding='utf-8') as f:
            f.write(f'{who}: no result: route stopped before the run ended (see its output)\n')


def load_known(path):
    known = []
    if os.path.isfile(path):
        for raw in open(path, encoding='utf-8'):
            line, _, why = raw.partition('#')
            route, _, text = line.partition(':')
            if route.strip() and text.strip():
                known.append((route.strip(), text.strip(), why.strip()))
    return known


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--routes', help='the routes to run (names, comma-separated; default: all of the game\'s)')
    parser.add_argument('--build', action='store_true', help='build and install the port first (build.py)')
    parser.add_argument('--card', help='a .ps2 card or a port card folder for both runs (default: an empty card)')
    parser.add_argument('--no-open', action='store_true', help='do not open the report in the browser at the end')
    parser.add_argument('--sound', action='store_true', help='the sound on (PCSX2 at 15 %%; default: both muted)')
    parser.add_argument('--port-timeout', type=float, default=300.0, help='seconds before a port run is stopped (300)')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    game = bench_game.load(args.game)
    key = game['game']['key']
    game_args = ['--game', game['path']]
    route_dir = os.path.join(os.path.dirname(game['path']), key)
    every = sorted(f[:-6] for f in os.listdir(route_dir) if f.endswith('.route')) if os.path.isdir(route_dir) else []
    names = [n.strip() for n in args.routes.split(',') if n.strip()] if args.routes else every
    missing = [n for n in names if n not in every]
    if missing or not names:
        raise SystemExit(f'routes not found in {route_dir}: {", ".join(missing) or "none"} (there: {", ".join(every) or "none"})')
    card_args = (['--card', args.card] if args.card else []) + (['--sound'] if args.sound else [])

    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    report = os.path.join(game['results'], 'report', stamp)
    os.makedirs(report)
    started = time.monotonic()
    summary = []

    if args.build:
        print('build', flush=True)
        code = run_step([sys.executable, os.path.join(HERE, 'build.py')] + game_args, os.path.join(report, 'build.txt'))
        if code != 0:
            raise SystemExit(f'the build failed: see {os.path.join(report, "build.txt")}')

    known = load_known(os.path.join(route_dir, 'known.txt'))
    sections = []
    for name in names:
        route_file = os.path.join(route_dir, name + '.route')
        folder = os.path.join(report, name)
        os.makedirs(folder)
        for stale in ('pcsx2_probe.txt', 'port_probe.txt'):  # a run that fails before writing its result leaves none
            if os.path.exists(os.path.join(game['results'], stale)):
                os.remove(os.path.join(game['results'], stale))
        print(f'route {name}: PCSX2', flush=True)
        pcsx2_code = run_step([sys.executable, os.path.join(HERE, 'probe.py'), '--route', route_file] + card_args + game_args,
                 os.path.join(folder, 'pcsx2_output.txt'))
        pcsx2_result = os.path.join(folder, 'pcsx2.txt')
        copy_result(os.path.join(game['results'], 'pcsx2_probe.txt'), pcsx2_result, 'PCSX2')
        print(f'route {name}: the port', flush=True)
        port_code = run_step([sys.executable, os.path.join(HERE, 'port.py'), '--route', route_file, '--timeout', str(args.port_timeout)]
                 + card_args + game_args, os.path.join(folder, 'port_output.txt'))
        port_result = os.path.join(folder, 'port.txt')
        copy_result(os.path.join(game['results'], 'port_probe.txt'), port_result, 'port')

        pcsx2_text = open(pcsx2_result, encoding='utf-8').read()
        port_text = open(port_result, encoding='utf-8').read()
        problems = run_problems(pcsx2_text, 'PCSX2') + run_problems(port_text, 'port')
        for who, code, output in (('PCSX2', pcsx2_code, 'pcsx2_output.txt'), ('port', port_code, 'port_output.txt')):
            if code != 0:
                problems.append((1, f'{who}: the bench\'s run failed (code {code}): see {output}'))
        screen_lines, screen_problems = compare.compare_screens(pcsx2_result, port_result)
        problems += screen_problems

        # The screenshots: from the two runs' folders (PCSX2's on its card line, the port's on its first line).
        shot_lines = []
        m_pcsx2 = re.search(r'^card .*?: (.+)/memcards$', pcsx2_text, re.M)
        m_port = re.match(r'port \S+ (\S+)', port_text)
        if m_pcsx2 and m_port:
            pcsx2_shots = os.path.join(m_pcsx2.group(1), 'shots')
            port_shots = os.path.join(game['runs'], m_port.group(1), 'shots')
            if os.path.isdir(pcsx2_shots) and os.path.isdir(port_shots):
                shot_lines = shots.compare_folders(pcsx2_shots, port_shots, os.path.join(folder, 'shots'))
                for line in shot_lines[1:]:
                    m = re.match(r'(\S+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)%', line)
                    if m and float(m.group(5)) > 50:
                        problems.append((3, f'screenshot {m.group(1)}: {m.group(5)}% of the picture differs clearly'))
                    elif m and float(m.group(5)) > 20:
                        problems.append((4, f'screenshot {m.group(1)}: {m.group(5)}% of the picture differs clearly'))

        open_problems, explained = [], []
        for severity, text in sorted(problems):
            why = next((w for r, t, w in known if r == name and t in text), None)
            (explained.append((severity, text, why)) if why is not None else open_problems.append((severity, text)))
        worst = min((s for s, _ in open_problems), default=None)
        summary.append((name, worst, len(open_problems), len(explained)))
        sections.append((name, open_problems, explained, screen_lines, shot_lines))
        print(f'route {name}: ' + (f'{len(open_problems)} problem(s), the worst: {SEVERITY[worst]}' if worst else 'no problem'),
              flush=True)

    index = os.path.join(report, 'index.html')
    write_html(index, game, stamp, summary, sections, time.monotonic() - started)
    url = 'file://' + urllib.parse.quote(index)
    print(f'\nthe report: {url}')  # a link most terminals open with a click (Ctrl+click)
    if not args.no_open and shutil.which('xdg-open'):
        subprocess.Popen(['xdg-open', url], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)  # the browser
    for name, worst, count, explained in summary:
        print(f'  {name}: ' + (f'{count} problem(s), the worst: {SEVERITY[worst]}' if worst else 'no problem')
              + (f' ({explained} known)' if explained else ''))


def write_html(path, game, stamp, summary, sections, seconds):
    e = html.escape
    colours = {None: '#2e7d32', 1: '#c62828', 2: '#e65100', 3: '#f9a825', 4: '#9e9d24'}
    out = [f'<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>{e(game["game"]["name"])} — bench {stamp}'
           '</title><style>body{font-family:system-ui,sans-serif;margin:2em;background:#15181d;color:#e6e6e6}'
           'h1,h2{font-weight:600}table{border-collapse:collapse;margin:.5em 0}td,th{padding:.3em .8em;'
           'border-bottom:1px solid #333;text-align:left}pre{background:#0d0f12;padding:1em;overflow:auto}'
           '.badge{display:inline-block;padding:.1em .6em;border-radius:1em;color:#fff;font-size:.9em}'
           '.known{color:#888}img{max-width:100%;border:1px solid #333;margin:.3em 0}.shots td{width:33%;vertical-align:top}.shots img{width:100%}.numbers{color:#aaa;font-family:monospace}a{color:#8ab4f8}</style></head><body>',
           f'<h1>{e(game["game"]["name"])} — PCSX2 against the port</h1>',
           f'<p>{stamp}, {len(summary)} route(s), {seconds / 60:.0f} min. Each screenshot: PCSX2 (the reference) on the left, '
           'the port in the middle, their difference on the right (black: the same, white: different), all at the game\'s '
           'own size (bars cut off).</p><table><tr><th>Route</th><th>Result</th><th>Problems</th><th>Known</th></tr>']
    for name, worst, count, known in summary:
        label = SEVERITY[worst] if worst else 'no problem'
        out.append(f'<tr><td><a href="#{e(name)}">{e(name)}</a></td><td><span class="badge" '
                   f'style="background:{colours[worst]}">{e(label)}</span></td><td>{count}</td><td>{known}</td></tr>')
    out.append('</table>')
    for name, problems, explained, screen_lines, shot_lines in sections:
        out.append(f'<h2 id="{e(name)}">{e(name)}</h2>')
        if problems:
            out.append('<ul>' + ''.join(f'<li><span class="badge" style="background:{colours[s]}">{s}</span> {e(t)}</li>'
                                        for s, t in problems) + '</ul>')
        else:
            out.append('<p>No problem.</p>')
        if explained:
            out.append('<ul class="known">' + ''.join(f'<li>{e(t)} — known: {e(w)}</li>' for _, t, w in explained) + '</ul>')
        out.append('<h3>Screens</h3><pre>' + e('\n'.join(screen_lines)) + '</pre>')
        if shot_lines:
            out.append('<h3>Screenshots</h3><pre>' + e('\n'.join(shot_lines)) + '</pre>')
            for line in shot_lines[1:]:
                shot = line.split()[0] if line and not line.startswith('in one run') else None
                base = os.path.join(os.path.dirname(path), name, 'shots', f'{shot}_pcsx2.png') if shot else ''
                if shot and os.path.isfile(base):
                    cells = ''.join(f'<td><b>{label}</b><br><img src="{e(name)}/shots/{e(shot)}_{kind}.png" alt="{label}"></td>'
                                    for kind, label in (('pcsx2', 'PCSX2 (the reference)'), ('port', 'The port'),
                                                        ('diff', 'Difference (white: differs)')))
                    m = re.match(r'\S+\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)%', line)
                    numbers = (f'{m.group(4)} % of the picture differs clearly (mean difference {m.group(3)} out of 255); '
                               f'brightness {m.group(1)} in PCSX2, {m.group(2)} in the port') if m else line
                    out.append(f'<h4>{e(shot)}</h4><p class="numbers">{e(numbers)}</p>'
                               f'<table class="shots"><tr>{cells}</tr></table>')
        out.append(f'<p><a href="{e(name)}/pcsx2_output.txt">PCSX2 run</a> · <a href="{e(name)}/port_output.txt">port run</a>'
                   '</p>')
    out.append('</body></html>')
    with open(path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(out))


if __name__ == '__main__':
    main()

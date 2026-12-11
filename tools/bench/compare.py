#!/usr/bin/env python3
"""The bench's comparison of a boot: results/<game>/pcsx2_probe.txt (probe.py) against results/<game>/port_probe.txt
(port.py), screen by screen. The game's frame counter runs during loads, so the two are matched on the screens (the scene word), in their
order; each screen's length (frames until the next one) is what is compared.

  python3 compare.py                 the table, also written to results/<game>/compare.txt
  python3 compare.py --game sc3_pal  the game's settings (games/*.toml; default: the only one there)
  python3 compare.py --shots         also the screenshots of the same name (shots.py), from the last PCSX2 run and
                                     the last port run that have some: results/<game>/shots.txt, and the pictures side
                                     by side in results/<game>/shots/
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bench_game  # noqa: E402


def screens(path):
    out = []
    for line in open(path, encoding='utf-8'):
        m = re.search(r'frame\s+(\d+)\s+scene (0x[0-9a-f]+)', line)
        if m:
            out.append((m.group(2), int(m.group(1))))
    return out


def compare_screens(pcsx2_path, port_path):
    """The two runs' screens side by side; (the table's lines, the problems: [(severity, text)])."""
    pcsx2 = screens(pcsx2_path)
    port = screens(port_path)
    problems = []
    lines = [f'{"screen":>8}  {"PCSX2":>7} {"lasts":>6}   {"port":>7} {"lasts":>6}   difference']
    j = 0
    for i, (scene, frame) in enumerate(pcsx2):
        k = next((n for n in range(j, len(port)) if port[n][0] == scene), None)
        lasts = pcsx2[i + 1][1] - frame if i + 1 < len(pcsx2) else None
        if k is None:
            lines.append(f'{scene:>8}  {frame:7d} {lasts if lasts is not None else "":>6}   {"missing":>7}')
            problems.append((2, f'screen {scene} (PCSX2, frame {frame}) never came in the port'))
            continue
        j = k + 1
        port_frame = port[k][1]
        port_lasts = port[k + 1][1] - port_frame if k + 1 < len(port) else None
        diff = ''
        if lasts is not None and port_lasts is not None:
            diff = f'{port_lasts - lasts:+d}'
        lines.append(f'{scene:>8}  {frame:7d} {lasts if lasts is not None else "":>6}   {port_frame:7d} '
                     f'{port_lasts if port_lasts is not None else "":>6}   {diff}')
    # The port's screens past the last one both reached: beyond the PCSX2 run (the port's loads are shorter, so it gets
    # further in the same frames), not differences; a screen of the port's that PCSX2 skipped before its end is one.
    last = max((n for n in range(len(port)) if port[n][0] in {p for p, _ in pcsx2}), default=-1)
    skipped = [s for s, _ in port[:last + 1] if s not in {p for p, _ in pcsx2}]
    beyond = [s for s, _ in port[last + 1:]]
    if skipped:
        lines.append('screens of the port only: ' + ', '.join(skipped))
        problems.append((2, 'screens of the port only (PCSX2 never showed them): ' + ', '.join(skipped)))
    if beyond:
        lines.append('past the end of the PCSX2 run (run it further to compare them): ' + ', '.join(beyond))
    return lines, problems


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--shots', action='store_true', help='also compare the screenshots of the same name')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    game = bench_game.load(args.game)
    results = game['results']
    for name in ('pcsx2_probe.txt', 'port_probe.txt'):
        if not os.path.isfile(os.path.join(results, name)):
            raise SystemExit(f'not found: {os.path.join(results, name)} (run probe.py and port.py first)')
    lines, _ = compare_screens(os.path.join(results, 'pcsx2_probe.txt'), os.path.join(results, 'port_probe.txt'))
    text = '\n'.join(lines)
    print(text)
    with open(os.path.join(results, 'compare.txt'), 'w', encoding='utf-8') as f:
        f.write(text + '\n')
    if args.shots:
        compare_shots(game)


def last_run_with_shots(runs, kind):
    """The newest run folder of this kind (pcsx2, or the port's final run: not its route searches) holding shots."""
    if not os.path.isdir(runs):
        return None
    for name in sorted(os.listdir(runs), reverse=True):
        if kind == 'pcsx2' and not name.endswith('-pcsx2'):
            continue
        if kind == 'port' and (name.endswith('-pcsx2') or name.endswith('-build') or '-route' in name):
            continue
        shots_dir = os.path.join(runs, name, 'shots')
        if os.path.isdir(shots_dir) and any(f.endswith('.png') for f in os.listdir(shots_dir)):
            return os.path.join(runs, name)
    return None


def compare_shots(game):
    import shots
    pcsx2 = last_run_with_shots(game['runs'], 'pcsx2')
    port = last_run_with_shots(game['runs'], 'port')
    if not pcsx2 or not port:
        raise SystemExit('screenshots: a PCSX2 run and a port run with shots are needed (a route with "shot" steps)')
    out = os.path.join(game['results'], 'shots')
    lines = [f'PCSX2: {os.path.basename(pcsx2)}', f'port:  {os.path.basename(port)}']
    lines += shots.compare_folders(os.path.join(pcsx2, 'shots'), os.path.join(port, 'shots'), out)
    text = '\n'.join(lines)
    print('\n' + text)
    with open(os.path.join(game['results'], 'shots.txt'), 'w', encoding='utf-8') as f:
        f.write(text + '\n')
    print(f'the pictures side by side (PCSX2, port, difference): {out}')


if __name__ == '__main__':
    main()

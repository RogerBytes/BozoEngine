#!/usr/bin/env python3
"""The bench's comparison of a boot: results/<game>/pcsx2_probe.txt (probe.py) against results/<game>/port_probe.txt
(port.py), screen by screen. The game's frame counter runs during loads, so the two are matched on the screens (the scene word), in their
order; each screen's length (frames until the next one) is what is compared.

  python3 compare.py                 the table, also written to results/<game>/compare.txt
  python3 compare.py --game sc3_pal  the game's settings (games/*.toml; default: the only one there)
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


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    bench_game.add_argument(parser)
    results = bench_game.load(parser.parse_args().game)['results']
    for name in ('pcsx2_probe.txt', 'port_probe.txt'):
        if not os.path.isfile(os.path.join(results, name)):
            raise SystemExit(f'not found: {os.path.join(results, name)} (run probe.py and port.py first)')
    pcsx2 = screens(os.path.join(results, 'pcsx2_probe.txt'))
    port = screens(os.path.join(results, 'port_probe.txt'))
    lines = [f'{"screen":>8}  {"PCSX2":>7} {"lasts":>6}   {"port":>7} {"lasts":>6}   difference']
    j = 0
    for i, (scene, frame) in enumerate(pcsx2):
        k = next((n for n in range(j, len(port)) if port[n][0] == scene), None)
        lasts = pcsx2[i + 1][1] - frame if i + 1 < len(pcsx2) else None
        if k is None:
            lines.append(f'{scene:>8}  {frame:7d} {lasts if lasts is not None else "":>6}   {"missing":>7}')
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
    if beyond:
        lines.append('past the end of the PCSX2 run (run it further to compare them): ' + ', '.join(beyond))
    text = '\n'.join(lines)
    print(text)
    with open(os.path.join(results, 'compare.txt'), 'w', encoding='utf-8') as f:
        f.write(text + '\n')


if __name__ == '__main__':
    main()

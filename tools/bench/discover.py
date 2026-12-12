#!/usr/bin/env python3
"""The game's random state found in its memory, once per game, from a play recorded in the port (port.py --record NAME).

  python3 discover.py partie1       (a few minutes; nothing to watch)

The port plays the record again and writes the game's memory (32 MiB, laid out as on the console: the same addresses in
PCSX2) on consecutive frames in its two longest screens (a match, a menu). A random generator's state is a word that
changes on (nearly) every frame, all its bits stirred, each value following the one before by a known generator step
(applied one or more times a frame: the game draws as often as it needs). The steps tried: the usual linear
congruential generators (32-bit: ANSI C / newlib's rand, Microsoft's, Numerical Recipes', 69069; 64-bit: newlib's
rand on a 64-bit state) and xorshift32. Found: written to games/<game>/state.txt ("random <address> <size> <step>"),
which replay.py reads to give PCSX2 the port's random state before each press on a menu (the same opponent, the same
draws). Not found: the most stirred words are listed (a generator of another kind), nothing written.

The memory written by the port (ram/ram_N.bin) is removed once read.
"""
import array
import datetime
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bench_game  # noqa: E402
import replay  # noqa: E402

FRAMES = 8          # consecutive frames written in each screen
SCREENS = 2         # in this many screens (the longest ones)
CHANGED = 0.8       # a candidate changes between this share of consecutive frames at least
STIRRED = 10        # and flips this many of its bits on average (a counter flips one or two; a random value 16)
STEPS = 2000        # the generator applied up to this many times between two frames
M32, M64 = 0xFFFFFFFF, 0xFFFFFFFFFFFFFFFF

GENERATORS32 = {
    'lcg-ansi': lambda x: (x * 1103515245 + 12345) & M32,
    'lcg-microsoft': lambda x: (x * 214013 + 2531011) & M32,
    'lcg-numerical-recipes': lambda x: (x * 1664525 + 1013904223) & M32,
    'lcg-69069': lambda x: (x * 69069 + 1) & M32,
}


def xorshift32(x):
    x ^= (x << 13) & M32
    x ^= x >> 17
    x ^= (x << 5) & M32
    return x


GENERATORS32['xorshift32'] = xorshift32
GENERATORS64 = {'lcg-newlib64': lambda x: (x * 6364136223846793005 + 1) & M64}


def steps_between(step, a, b):
    """How many times the step takes a to b (0: the same), None past STEPS."""
    x = a
    for n in range(STEPS + 1):
        if x == b:
            return n
        x = step(x)
    return None


def follows(step, values):
    """The steps between each frame and the next, when every pair follows the step (None otherwise)."""
    out = []
    for a, b in zip(values, values[1:]):
        n = steps_between(step, a, b)
        if n is None:
            return None
        out.append(n)
    return out if any(out) else None


def words(path):
    data = array.array('I')
    with open(path, 'rb') as f:
        data.frombytes(f.read())
    if sys.byteorder != 'little':
        data.byteswap()
    return data


def analyse(ram, groups):
    """(found [(address, size, step, steps a frame)], the stirred words, {word: [frames changed, bits flipped]}, pairs)."""
    candidates, pairs = {}, 0
    for _, group in groups:
        previous = None
        for f in group:
            path = os.path.join(ram, f'ram_{f}.bin')
            if not os.path.isfile(path):
                raise SystemExit(f'the port did not write its memory at frame {f}: {path}')
            current = words(path)
            if previous is not None:
                first = pairs == 0
                pairs += 1
                changed = int.from_bytes(previous.tobytes(), 'little') ^ int.from_bytes(current.tobytes(), 'little')
                diff = array.array('I')
                diff.frombytes(changed.to_bytes(len(current) * 4, 'little'))
                if first:  # a candidate changes between most frames: the first two already
                    candidates = {i: [1, v.bit_count()] for i, v in enumerate(diff) if v}
                else:
                    for i, c in candidates.items():
                        v = diff[i]
                        if v:
                            c[0] += 1
                            c[1] += v.bit_count()
            previous = current
    stirred = sorted((i for i, (n, b) in candidates.items() if n >= CHANGED * pairs and b / n >= STIRRED),
                     key=lambda i: -candidates[i][1])
    print(f'{len(stirred)} words stirred on most frames', flush=True)
    series = {i: [] for i in stirred}
    for _, group in groups:
        for f in group:
            data = words(os.path.join(ram, f'ram_{f}.bin'))
            for i in stirred:
                series[i].append(data[i])
    jobs, done64 = [], set()
    for i in stirred:
        jobs.append((i * 4, 4, [series[i][k * FRAMES:(k + 1) * FRAMES] for k in range(len(groups))]))
        base = i - i % 2
        if base not in done64:  # the 64-bit state: both halves (from the files when one is not stirred)
            done64.add(base)
            lows = series.get(base) or read_series(ram, groups, base)
            highs = series.get(base + 1) or read_series(ram, groups, base + 1)
            both = [lo | (hi << 32) for lo, hi in zip(lows, highs)]
            jobs.append((base * 4, 8, [both[k * FRAMES:(k + 1) * FRAMES] for k in range(len(groups))]))
    import multiprocessing
    with multiprocessing.Pool() as pool:  # each word tried on its own core
        found = [hit for hits in pool.imap(try_generators, jobs, chunksize=64) for hit in hits]
    return found, stirred, candidates, pairs


def try_generators(job):
    """[(address, size, step, steps a frame)] of the generators this word follows in every screen."""
    address, size, groups = job
    out = []
    for name, step in (GENERATORS32 if size == 4 else GENERATORS64).items():
        got = [follows(step, g) for g in groups]
        if all(g is not None for g in got):
            out.append((address, size, name, got))
    return out


def read_series(ram, groups, i):
    out = []
    for _, group in groups:
        for f in group:
            with open(os.path.join(ram, f'ram_{f}.bin'), 'rb') as fh:
                fh.seek(i * 4)
                out.append(int.from_bytes(fh.read(4), 'little'))
    return out


def main():
    import argparse
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('name', help='the record (games/<game>/records/NAME, made by port.py --record NAME)')
    parser.add_argument('--visible', action='store_true', help='the window shown')
    parser.add_argument('--force', action='store_true', help='replace games/<game>/state.txt when one is there')
    bench_game.add_argument(parser)
    args = parser.parse_args()
    game = bench_game.load(args.game)
    folder = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records', args.name)
    if not os.path.isdir(folder):
        raise SystemExit(f'no record: {folder} (port.py --record {args.name})')
    presses, screens = replay.load_record(folder)
    anchors = replay.anchors_of(screens)
    end = max([f + h for f, _, h in presses] + [screens[-1][0]]) + 120
    spans = [(anchors[n + 1][0] if n + 1 < len(anchors) else end) - f for n, (f, _) in enumerate(anchors)]
    longest = sorted(range(len(anchors)), key=lambda n: -spans[n])[:SCREENS]
    groups = []
    for n in sorted(longest):
        middle = anchors[n][0] + spans[n] // 2
        groups.append((anchors[n][1], list(range(middle, middle + FRAMES))))
    frames = [f for _, g in groups for f in g]
    print(f'the port, its memory at {len(frames)} frames (' +
          '; '.join(f'screen 0x{s:x}: {g[0]}-{g[-1]}' for s, g in groups) + ') ...', flush=True)

    script_path = os.path.join(game['runs'], f'discover-{args.name}.txt')
    os.makedirs(game['runs'], exist_ok=True)
    with open(os.path.join(folder, 'pad_script.txt'), encoding='utf-8') as src, open(script_path, 'w') as dst:
        dst.write(src.read())
    command = [sys.executable, os.path.join(HERE, 'port.py'), '--frames', str(max(frames) + 2), '--name',
               f'discover-{args.name}', '--pad-script', script_path, '--ram', ','.join(str(f) for f in frames),
               '--game', game['path']]
    if args.visible:
        command.append('--visible')
    out = subprocess.run(command, capture_output=True, text=True)
    run = next((line.split('the run:', 1)[1].strip() for line in out.stdout.splitlines() if 'the run:' in line), None)
    if out.returncode != 0 or not run:
        raise SystemExit(f'the port did not run:\n{out.stdout}\n{out.stderr}')
    ram = os.path.join(run, 'ram')

    print('looking for the random state ...', flush=True)
    found, stirred, candidates, pairs = analyse(ram, groups)
    # Every stirred word's values, frame by frame (a generator of another kind is looked for in them, without the
    # port running again): results/<game>/discover_<NAME>.txt.
    report = os.path.join(game['results'], f'discover_{args.name}.txt')
    with open(report, 'w', encoding='utf-8') as f:
        f.write('# frames: ' + ' | '.join(f'screen 0x{s:x} {g[0]}-{g[-1]}' for s, g in groups) + '\n')
        f.write('# address changed/pairs bits-a-frame: values (hexadecimal, one a frame)\n')
        for address, size, name, got in found:
            f.write(f'# found 0x{address:08x} {size} {name} steps {got}\n')
        for i in stirred:
            n, b = candidates[i]
            values = read_series(ram, groups, i)
            f.write(f'0x{i * 4:08x} {n}/{pairs} {b / n:.1f}: ' + ' '.join(f'{v:08x}' for v in values) + '\n')
    print(f'written: {report}', flush=True)
    for f in frames:
        try:
            os.remove(os.path.join(ram, f'ram_{f}.bin'))
        except OSError:
            pass

    state_path = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
    if not found:
        print('no known generator found. The most stirred words (address, frames changed, bits flipped a frame):')
        for i in stirred[:20]:
            n, b = candidates[i]
            print(f'  0x{i * 4:08x}  {n}/{pairs}  {b / n:.1f}')
        raise SystemExit('nothing written')
    for address, size, name, got in found:
        print(f'random state: 0x{address:08x} ({size} bytes, {name}; steps a frame: ' +
              ' | '.join(' '.join(str(n) for n in g) for g in got) + ')')
    address, size, name, _ = found[0]
    if os.path.isfile(state_path) and not args.force:
        print(f'kept: {state_path} (already there; --force to replace it)')
        return
    os.makedirs(os.path.dirname(state_path), exist_ok=True)
    with open(state_path, 'w', encoding='utf-8') as f:
        f.write(f'# found by discover.py {args.name} on {datetime.date.today()}\n')
        f.write(f'random 0x{address:08x} {size} {name}\n')
    print(f'written: {state_path}')


if __name__ == '__main__':
    main()

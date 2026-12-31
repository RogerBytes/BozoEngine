#!/usr/bin/env python3
"""(31/12) What a game's games/<game>/state.txt needs, found by the bench itself rather than read by hand in the game's
code, for every port of the engine. Each finder reads the port's own log of a follow (port.log) and the game's
executable (from the disc), and gives state.txt lines marked "auto" (the reasons beside them).

  python3 autostate.py <run folder with port.log> [--elf <executable>] [--write]

seed: the game's random seed made from the console's clocks at its boot. The engine logs each read of the clocks the
      game makes (PS2X_CLOCK_READ_LOG: the CPU's count and performance counters, the timers) with the instruction's
      address; the reads made once only are followed forward in the executable's code (the value's registers through
      its arithmetic) to the first call whose first argument holds them: that function seeds, the instruction that
      last wrote the argument makes the seed ("seed <instruction> a0 <function>").
"""
import argparse
import collections
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import ps2_disc  # noqa: E402

REG = ['zero', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7',
       's0', 's1', 's2', 's3', 's4', 's5', 's6', 's7', 't8', 't9', 'k0', 'k1', 'gp', 'sp', 'fp', 'ra']


def clock_reads(port_log):
    """{instruction address: (clock, times read)} of the game's clock reads in a port log (writes left out)."""
    seen = collections.OrderedDict()
    for l in open(port_log, errors='replace'):
        m = re.match(r'\[bench\] clock read (\w+) pc 0x([0-9a-f]+) ', l)
        if m and m.group(1) != 'write':
            pc = int(m.group(2), 16)
            clock, n = seen.get(pc, (m.group(1), 0))
            seen[pc] = (clock, n + 1)
    return seen


def _dest_of_read(word):
    """The register a clock read writes: mfc0/mfpc (COP0, its rt) or a load (its rt)."""
    op = word >> 26
    if op == 0x10 or (op >= 0x20 and op <= 0x27) or op == 0x37:
        return (word >> 16) & 31
    return None


def follow(elf, pc, tainted, limit=48):
    """Forward from the instruction after `pc`, the registers holding a clock's value followed through the code's
    arithmetic (straight on, a branch's fall-through), to the first call: (call address, its target, the argument's
    last writer, the tainted registers then) or None."""
    writer = {}
    pending_call = None
    at = pc + 4
    for _ in range(limit):
        words = ps2_disc.elf_words(elf, at, 1)
        if not words:
            return None
        w = words[0]
        op, rs, rt, rd, funct = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, w & 63
        dest, srcs = None, []
        if op == 0 and funct in (0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f):
            dest, srcs = rd, [rs, rt]
        elif op == 0 and funct in (0x00, 0x02, 0x03, 0x38, 0x3a, 0x3b, 0x3c, 0x3e, 0x3f):
            dest, srcs = rd, [rt]
        elif op in (0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x18, 0x19):
            dest, srcs = rt, [rs]
        elif op == 0x0f:
            dest, srcs = rt, []
        elif (op >= 0x20 and op <= 0x27) or op == 0x37:
            dest, srcs = rt, []  # a load: a value from memory (its address may hold a clock's, not the value)
        elif op == 0x10 and rs in (0, 0x00) and (w & 0x7FF) in (0, 1, 3):
            dest, srcs = rt, []
        if dest:
            if any(s in tainted for s in srcs):
                tainted.add(dest)
            else:
                tainted.discard(dest)
            writer[dest] = at
        if pending_call is not None:  # the call's delay slot has run
            target, call_at = pending_call
            if 4 in tainted:
                return call_at, target, writer.get(4), sorted(REG[r] for r in tainted)
            return None
        if op == 0x03:  # jal
            pending_call = (((at + 4) & 0xF0000000) | ((w & 0x03FFFFFF) << 2), at)
        elif op == 0 and funct in (0x08, 0x09):  # jr / jalr: the code leaves straight lines
            return None
        at += 4
    return None


def find_seed(elf, reads):
    """The state.txt seed line: from the clock reads made once only, the first call whose first argument holds them;
    the one most clocks feed. ('seed 0x.. a0 0x.. auto ...', reason) or (None, reason)."""
    once = [(pc, clock) for pc, (clock, n) in reads.items() if n == 1]
    found = collections.defaultdict(set)
    for pc, clock in once:
        words = ps2_disc.elf_words(elf, pc, 1)
        dest = _dest_of_read(words[0]) if words else None
        if dest is None:
            continue
        r = follow(elf, pc, {dest})
        if r:
            call_at, target, maker, _ = r
            found[(maker, target)].add(f'{clock}@0x{pc:x}')
    if not found:
        return None, f'no call takes a clock read once ({len(once)} read once)'
    (maker, target), clocks = max(found.items(), key=lambda kv: len(kv[1]))
    return (f'seed 0x{maker:x} a0 0x{target:x} auto (made from {", ".join(sorted(clocks))})',
            f'{len(found)} candidate(s); kept the one {len(clocks)} clock read(s) feed')


def clock_writes(port_log):
    """{instruction address: what} of the game's writes to the clock registers (PCCR, PCR0, PCR1) in a port log."""
    seen = collections.OrderedDict()
    for l in open(port_log, errors='replace'):
        m = re.match(r'\[bench\] clock read write (\w+) pc 0x([0-9a-f]+) ', l)
        if m:
            seen.setdefault(int(m.group(2), 16), m.group(1))
    return seen


def function_around(elf, pc, limit=1024):
    """(start, end) of the function holding `pc`: from just after the previous `jr ra` and its delay slot to the next
    `jr ra`'s delay slot (end excluded)."""
    start = pc
    for _ in range(limit):
        w = ps2_disc.elf_words(elf, start - 8, 1)
        if not w or w[0] == 0x03E00008:
            break
        start -= 4
    while start < pc and (ps2_disc.elf_words(elf, start, 1) or [1])[0] == 0:  # the padding between two functions
        start += 4
    end = pc
    for _ in range(limit):
        w = ps2_disc.elf_words(elf, end, 1)
        if not w:
            break
        end += 4
        if w[0] == 0x03E00008:
            end += 4
            break
    return start, end


def find_trace(elf, writes):
    """The state.txt trace line: the routines writing the performance counters' control (PCCR: their set and stop),
    one range from the first's start to the last's end, traced in PCSX2 beside the seed."""
    pcs = [pc for pc, what in writes.items() if what == 'PCCR']
    if not pcs:
        return None, 'no write of the performance counters'
    spans = [function_around(elf, pc) for pc in pcs]
    lo, hi = min(a for a, _ in spans), max(b for _, b in spans)
    return f'trace 0x{lo:x} 0x{hi:x} performance-counters-set-and-stop auto', f'{len(pcs)} PCCR write(s) in {len(set(spans))} routine(s)'


def frame_vblanks(port_log):
    """{the port's frame (port.py's count, its --ram frames): the vblanks begun by its end}, from the port's log: each
    frame's cycles ("[bench] frame N cycles C", summed) set against the vsyncs' cycles ("[bench] vsync V cycle C")."""
    import bisect
    ends, total, vsyncs = {}, 0, []
    for l in open(port_log, errors='replace'):
        m = re.match(r'\[bench\] frame (\d+) cycles (\d+)', l)
        if m:
            total += int(m.group(2))
            ends[int(m.group(1))] = total
            continue
        m = re.match(r'\[bench\] vsync (\d+) cycle (\d+)', l)
        if m:
            vsyncs.append(int(m.group(2)))
    vsyncs.sort()
    return {f: bisect.bisect_right(vsyncs, c) for f, c in ends.items()}


def find_time_words(ram_dir, groups, vblanks, limit=64):
    """The words that count time rather than the game's logic, from the game's memory on consecutive frames
    (ram_dir/ram_N.bin, groups: [[frames]] of consecutive frames in a few screens) and each frame's vblank:
    - vblank: a word that grows by the vblanks between two frames, in every group (the game's count of fields);
    - timer: a word that grows by the same step at every frame in every group, that step under 0x10000 (a frame
      counter, a clock's copy).
    [(kind, address, line)]: the first `limit` of each kind, by address."""
    import numpy as np
    vb_ok = None
    tm_ok = None
    for frames in groups:
        mats = []
        for f in frames:
            path = os.path.join(ram_dir, f'ram_{f}.bin')
            if not os.path.isfile(path) or vblanks.get(f) is None:
                return []
            mats.append(np.fromfile(path, dtype='<u4'))
        m = np.stack(mats)                                 # frames x words
        d = (m[1:].astype(np.int64) - m[:-1].astype(np.int64)) & 0xFFFFFFFF
        dvb = np.array([vblanks[b] - vblanks[a] for a, b in zip(frames, frames[1:])], dtype=np.int64)[:, None]
        moved = (d != 0).all(axis=0)
        vb = moved & (d == dvb).all(axis=0)
        tm = moved & (d == d[0]).all(axis=0) & (d[0] < 0x10000) & ~vb
        vb_ok = vb if vb_ok is None else vb_ok & vb
        tm_ok = tm if tm_ok is None else tm_ok & tm
    out = []
    for kind, mask in (('vblank', vb_ok), ('timer', tm_ok)):
        for i in np.nonzero(mask)[0][:limit]:
            out.append((kind, int(i) * 4, f'{kind} 0x{int(i) * 4:x} 0x4 auto'))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('run', help='a follow\'s folder (its port.log) or a port.log')
    ap.add_argument('--elf', required=True, help='the game\'s executable')
    args = ap.parse_args()
    log = args.run if os.path.isfile(args.run) else os.path.join(args.run, 'port.log')
    elf = open(args.elf, 'rb').read()
    line, why = find_seed(elf, clock_reads(log))
    print(line or 'seed: not found', '|', why)
    line, why = find_trace(elf, clock_writes(log))
    print(line or 'trace: not found', '|', why)


if __name__ == '__main__':
    main()

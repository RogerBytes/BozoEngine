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




# (31/12, rule 26) the random generators by their constants: C's rand() (newlib's 64-bit multiplier 0x5851f42d4c957f2d),
# the Mersenne twister (its tempering mask 0x9d2c5680) and the TT800 (its tempering mask 0x2b5b2500).
RANDOM_CONSTANTS = {'newlib-rand': (0x5851, 0xf42d, 0x4c95, 0x7f2d), 'mt19937': (0x9d2c, 0x5680), 'tt800': (0x2b5b, 0x2500),
                    # (31/12, Harry: for every port) the other usual generators: the C standard's example and glibc's
                    # rand (1103515245, 12345), Microsoft's (214013, 2531011), Park-Miller's minimal standard (16807,
                    # with its modulus 0x7fffffff), the twister's seeding multiplier (1812433253)
                    'ansi-rand': (0x41c6, 0x4e6d, 0x3039), 'msvc-rand': (0x0003, 0x43fd, 0x0026, 0x9ec3),
                    'park-miller': (0x41a7, 0x7fff), 'mt19937-seeding': (0x6c07, 0x8965)}
# the generators whose own state is a fixed word or table their functions address (the C libraries' rand() keeps it in
# a structure reached through a pointer: newlib's reentrancy structure, found by the load through the pointer)


def elf_text(elf):
    """{address: word} of the executable's loaded segments."""
    import struct
    phoff = struct.unpack_from('<I', elf, 0x1C)[0]
    phentsize, phnum = struct.unpack_from('<HH', elf, 0x2A)
    out = {}
    for i in range(phnum):
        kind, offset, vaddr, _, filesz, _ = struct.unpack_from('<IIIIII', elf, phoff + i * phentsize)
        if kind == 1:
            for j in range(0, filesz - 3, 4):
                out[vaddr + j] = struct.unpack_from('<I', elf, offset + j)[0]
    return out


def _s16(x):
    return x - 0x10000 if x & 0x8000 else x


WIDTH = {0x20: 1, 0x24: 1, 0x28: 1, 0x21: 2, 0x25: 2, 0x29: 2, 0x37: 8, 0x3f: 8, 0x1e: 16, 0x1f: 16}


def globals_in(words, start, end):
    """{(kind, address): times} of the fixed addresses a function makes (lui then addiu/ori) or loads and stores at
    (lui then a load/store from that register), kind 'addr', 'load' or 'store'; also ('loadoff', base, offset) for a
    load from a register just loaded from a fixed word (a structure reached through a pointer)."""
    hi, ptr, base, out = {}, {}, {}, collections.Counter()
    loads = (0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x37, 0x1e, 0x31, 0x35)
    stores = (0x28, 0x29, 0x2b, 0x3f, 0x1f, 0x39, 0x3d)
    for a in range(start, end, 4):
        w = words.get(a, 0)
        op, rs, rt, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xffff
        if op == 0x0f:
            hi[rt] = imm << 16
            ptr.pop(rt, None)
            base.pop(rt, None)
            continue
        if rs in hi and op in (0x09, 0x0d):
            made = (hi[rs] + (_s16(imm) if op == 0x09 else imm)) & 0xffffffff
            out[('addr', made)] += 1
            if rt != rs:
                hi.pop(rt, None)
            base[rt] = made
        elif op in (0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x18, 0x19) or (op == 0 and (w & 63) not in (0x08, 0x09)):
            # any other write of a register ends what it held (a pointer moved along a table is not the table)
            dest = rt if op else (w >> 11) & 31
            base.pop(dest, None)
            hi.pop(dest, None)
            ptr.pop(dest, None)
        elif rs in base and (op in loads or op in stores):
            # (A: the library's variables reached through a register holding their block's address)
            at = (base[rs] + _s16(imm)) & 0xffffffff
            out[('load' if op in loads else 'store', at)] += 1
            out[('end', at + WIDTH.get(op, 4))] += 1
            if op in loads:
                base.pop(rt, None)
        elif rs in hi and (op in loads or op in stores):
            at = (hi[rs] + _s16(imm)) & 0xffffffff
            out[('load' if op in loads else 'store', at)] += 1
            out[('end', at + WIDTH.get(op, 4))] += 1
            if op == 0x23:
                ptr[rt] = at
            if op in loads:
                hi.pop(rt, None)
        elif rs in ptr and op in loads:
            out[('loadoff', ptr[rs], imm)] += 1
    return out


def find_random(elf, data_lo=0x100000, data_hi=0x2000000):
    """The state.txt random lines: the functions holding each generator's constants, and the fixed words they use:
    rand()'s state through the C library's reentrancy pointer (*pointer+offset, 8 bytes), the generators' tables
    (the words their functions address, joined when under 16 bytes apart, sized to the next word the library uses
    or 8 bytes) and the library's own variables (the words its neighbouring functions load and store).
    [(line, reason)]."""
    words = elf_text(elf)
    funcs = generator_functions(elf, words, data_lo)
    out = []
    return _random_lines(elf, words, funcs, data_lo, data_hi)


def generator_functions(elf, words, data_lo=0x100000):
    """{generator: {(start, end)}} of the functions holding each known generator's constants."""
    funcs = collections.defaultdict(set)
    # a function holds a generator when all of its constants' halves are there (one half alone is too common)
    seen_ = {}
    for a, w in words.items():
        if w >> 26 in (0x0f, 0x0d, 0x09) and a < data_lo * 8:
            for name, consts in RANDOM_CONSTANTS.items():
                if (w & 0xffff) == consts[0]:
                    f = function_around(elf, a)
                    if (name, f) in seen_:
                        continue
                    imms = {x & 0xffff for x in (words.get(y, 0) for y in range(f[0], f[1], 4))
                            if x >> 26 in (0x0f, 0x0d, 0x09)}
                    seen_[(name, f)] = True
                    if all(c in imms for c in consts):
                        funcs[name].add(f)
    funcs.pop('mt19937-seeding', None) if 'mt19937' in funcs else None
    return funcs


def _random_lines(elf, words, funcs, data_lo, data_hi):
    out = []
    refs = {}            # generator: Counter of the data addresses its functions make
    variables, ends = set(), set()
    for name, spans in sorted(funcs.items()):
        refs[name] = collections.Counter()
        for s, e in spans:
            g = globals_in(words, s, e)
            if name == 'newlib-rand':
                for (k, *rest), n in g.items():
                    if k == 'loadoff':
                        out.append((f'random *0x{rest[0]:x}+0x{rest[1]:x} 8 newlib-rand auto',
                                    f'rand() at 0x{s:x} loads its state from *0x{rest[0]:x}+0x{rest[1]:x}'))
                continue
            for (k, *rest), n in g.items():
                x = rest[0]
                if not (data_lo <= x < data_hi) or x & 0xffff in (0, 0xffff) or x & 0xffffff == 0x7fffff:
                    continue  # a register's upper half alone, or a mask
                if k == 'addr':
                    refs[name][x] += n
                elif k == 'end':
                    ends.add(x)
                else:
                    variables.add(x)
    # the library's neighbours: the functions next to the generators' that use words near the same variables
    starts = sorted(s for spans in funcs.values() for s, _ in spans)
    if variables and starts:
        for direction in (1, -1):
            at, miss = starts[0] if direction == -1 else starts[-1], 0
            while miss <= 4:
                s, e = function_around(elf, at)
                g_ = globals_in(words, s, e)
                near = {x for (k, x, *_) in g_ if k in ('load', 'store')
                        and isinstance(x, int) and x & 0xffff not in (0, 0xffff)
                        and any(abs(x - v) < 0x100 for v in variables)}
                miss = 0 if near else miss + 1
                variables |= near
                ends |= {x for (k, x, *_) in g_ if k == 'end' and any(abs(x - v) < 0x100 for v in variables)}
                at = e + 8 if direction == 1 else s - 12
                while direction == 1 and words.get(at, 1) == 0:
                    at += 4
    # the variables: the largest group of words less than 0x100 apart (other groups: a table's own pointers)
    if variables:
        groups_ = []
        for x in sorted(variables):
            if groups_ and x - groups_[-1][-1] < 0x100:
                groups_[-1].append(x)
            else:
                groups_.append([x])
        variables = set(max(groups_, key=len))
        ends = {x for x in ends if min(variables) < x <= max(variables) + 16}
    if variables:
        lo = min(variables)
        hi = max([x for x in ends if x > lo and x - lo < 0x1000] + [max(variables) + 4])
        out.append((f'random 0x{lo:x} {hi - lo} random-library-variables auto',
                    f'{len(variables)} word(s) the library loads and stores'))
    # each generator's table: the data address its functions make most, away from the variables, sized by the
    # generator (the twister 624 words, the TT800 25 words and its index); tables less than 16 bytes apart joined
    sizes = {'mt19937': 624 * 4, 'tt800': 25 * 4 + 4}
    tables = []
    for name, c in refs.items():
        cand = [(n, x) for x, n in c.items() if not any(abs(x - v) < 0x100 for v in variables)]
        if cand and name in sizes:
            x = max(cand)[1]
            tables.append([x, x + sizes[name], name])
    tables.sort()
    joined = []
    for lo, hi, name in tables:
        if joined and lo - joined[-1][1] < 16:
            joined[-1][1] = max(joined[-1][1], hi)
            joined[-1][2] += '-and-' + name
        else:
            joined.append([lo, hi, name])
    for lo, hi, name in joined:
        out.append((f'random 0x{lo:x} {hi - lo} {name} auto', f'the table its functions address most'))
    return out


def calls_to(words):
    """{target: [call addresses]} of the executable's jal."""
    out = collections.defaultdict(list)
    for a, w in words.items():
        if w >> 26 == 3:
            out[((a + 4) & 0xF0000000) | ((w & 0x03FFFFFF) << 2)].append(a)
    return out


def in_loop(words, at, reach=64):
    """A backward branch within `reach` instructions after `at` going back to `at` or before (the call in a loop)."""
    for k in range(1, reach):
        w = words.get(at + 4 * k, 0)
        op = w >> 26
        if op in (0x01, 0x04, 0x05, 0x06, 0x07, 0x14, 0x15, 0x16, 0x17):
            target = at + 4 * k + 4 + 4 * _s16(w & 0xffff)
            if target <= at:
                return True
        elif op == 0x02:
            target = ((at + 4 * k + 4) & 0xF0000000) | ((w & 0x03FFFFFF) << 2)
            if target <= at:
                return True
        elif op == 0 and (w & 63) == 0x08 and ((w >> 21) & 31) == 31:
            return False  # the function returns first
    return False


def find_skip(elf):
    """(31/12, rule 26) the skip line: the function that stirs the random generators while the game waits: it calls
    rand() more than once (it reseeds and draws), and every call to it sits in a loop (the game's wait loops call it as
    long as they wait, as many times as the machine's speed allows: no frame-exact replay can match that).
    [(line, reason)]."""
    words = elf_text(elf)
    calls = calls_to(words)
    # (31/12) every generator's function the random finder knows, not only newlib's rand()
    # the C library's rand() whichever its maker (the one the game's own generators reseed from)
    rands = sorted({f[0] for name, spans in generator_functions(elf, words).items()
                    if name in ('newlib-rand', 'ansi-rand', 'msvc-rand', 'park-miller') for f in spans})
    out = []
    for r in rands:
        callers = collections.Counter(function_around(elf, c)[0] for c in calls.get(r, []))
        for f, n in sorted(callers.items()):
            sites = calls.get(f, [])
            if n >= 2 and sites and all(in_loop(words, c) for c in sites) and not any(f'0x{f:x} ' in l for l, _ in out):
                out.append((f'skip 0x{f:x} random-stirring-while-waiting auto',
                            f'calls rand() {n} times; its {len(sites)} caller(s) call it in a loop'))
    return out






def find_words_by_window(ram_dir, groups, vblanks, limit=None):
    """(31/12, rule 26) each window of consecutive frames alone (the intro's, the menus', a fight's), from the game's
    memory: [(kind, address, size, window)]:
    - timer: a word or a halfword moved at every frame by time rather than by the game's logic: by the vblanks between
      two frames (the game's count of fields and its copies), or by the same step (under 0x1000) at every frame (a
      frame counter, a clock's copy, the fighters' counters); those less than 16 bytes apart joined into one range;
    - loaded: a word held at 0 in every window but the last and held through the last at small halfwords (1-0xff, or
      0xffff: a fight's characters loaded).
    - (timer, too) a word that alternates between two values at every frame (a field's parity)."""
    import numpy as np
    out = []
    loaded_masks, zero_masks = [], []
    for gi, frames in enumerate(groups):
        mats = []
        for f in frames:
            path = os.path.join(ram_dir, f'ram_{f}.bin')
            if not os.path.isfile(path) or vblanks.get(f) is None:
                break
            mats.append(np.fromfile(path, dtype='<u4'))
        if len(mats) < 3:
            continue
        m = np.stack(mats)
        d = (m[1:].astype(np.int64) - m[:-1].astype(np.int64)) & 0xFFFFFFFF
        dvb = np.array([vblanks[b] - vblanks[a] for a, b in zip(frames, frames[1:len(mats)])], dtype=np.int64)[:, None]
        moved = (d != 0).all(axis=0)
        vb = moved & (d == dvb).all(axis=0)
        tm = moved & (d == d[0]).all(axis=0) & (d[0] < 0x1000)
        h = np.stack([x.view('<u2') for x in mats])
        dh = (h[1:].astype(np.int32) - h[:-1].astype(np.int32)) & 0xFFFF
        htm = (dh != 0).all(axis=0) & (dh == dh[0]).all(axis=0) & (dh[0] < 0x1000)
        # (31/12, A996: the field parity 0x46e984, 0 and 0x01010000 frame after frame, never found) a word that goes back
        # and forth between two values at every frame: a field's or a frame's parity, time's doing too
        alt = np.zeros(m.shape[1], dtype=bool)
        if len(mats) >= 4:
            alt = (m[0] != m[1]) & (m[0::2] == m[0]).all(axis=0) & (m[1::2] == m[1]).all(axis=0)
        spans = []
        for a in sorted({int(i) * 4 for i in np.nonzero(tm | vb | alt)[0]} | {int(i) * 2 for i in np.nonzero(htm)[0]}):
            if spans and a - spans[-1][1] < 16:
                spans[-1][1] = max(spans[-1][1], a + 4)
            else:
                spans.append([a, a + 4])
        for lo, hi in spans[:limit]:
            out.append(('timer', lo, hi - lo, gi))
        loaded_masks.append(((d == 0).all(axis=0), m[0]))
        zero_masks.append((m == 0).all(axis=0))
    if loaded_masks and len(loaded_masks) >= 2:
        last_held, last_vals = loaded_masks[-1]
        # (31/12, A996: the characters' loaded flags 0x4d7828, two halfwords, 0x0000ffff once loaded) a small value in
        # either halfword: a flag, a count or a halfword's -1
        lo, hi = last_vals & 0xFFFF, last_vals >> 16
        small = lambda h: (h >= 1) & ((h <= 0xff) | (h == 0xFFFF))
        ok = last_held & (last_vals != 0) & (small(lo) | (lo == 0)) & (small(hi) | (hi == 0))
        for z in zero_masks[:-1]:
            ok &= z
        for i in np.nonzero(ok)[0][:limit]:
            out.append(('loaded', int(i) * 4, 4, len(groups) - 1))
    return out


def find_decided(ram_a, ram_b, frames, limit=None):
    """(31/12, rule 26) what the game drew and keeps, from two passes given different seeds: the words held through
    `frames` in both passes (the same value at each frame of a pass) whose value differs between the passes, small
    (under 0x10000: a number, an index, a choice); those less than 16 bytes apart joined. [(address, size)]."""
    import numpy as np
    def held(d):
        mats = [np.fromfile(os.path.join(d, f'ram_{f}.bin'), dtype='<u4') for f in frames
                if os.path.isfile(os.path.join(d, f'ram_{f}.bin'))]
        if len(mats) < 2:
            return None, None
        m = np.stack(mats)
        return m[0], (m == m[0]).all(axis=0)
    a, ha = held(ram_a)
    b, hb = held(ram_b)
    if a is None or b is None:
        return []
    mask = ha & hb & (a != b) & (a < 0x10000) & (b < 0x10000)
    spans = []
    for i in np.nonzero(mask)[0]:
        x = int(i) * 4
        if spans and x - spans[-1][1] < 16:
            spans[-1][1] = x + 4
        else:
            spans.append([x, x + 4])
    return [(lo, hi - lo) for lo, hi in spans[:limit]]


def seed_frame(port_log):
    """The port's frame its seeding function ran in (the "[bench] seed" line, after the frame lines before it), or None."""
    frame = 0
    for l in open(port_log, errors='replace'):
        m = re.match(r'\[bench\] frame (\d+) cycles', l)
        if m:
            frame = int(m.group(1)) + 1
        elif l.startswith('[bench] seed 0x'):
            return frame
    return None


def find_random_by_seeds(ram_a, ram_b, frames, limit=16):
    """(31/12, Harry: every port, whatever its generator) the random state from two passes given different seeds, just
    after the seeding: the words apart between the passes at every one of `frames` (the generators' state, tables and
    variables: whatever the seed set), joined when under 64 bytes apart. [(address, size)], the largest first."""
    import numpy as np
    diff = None
    for f in frames:
        pa, pb = os.path.join(ram_a, f'ram_{f}.bin'), os.path.join(ram_b, f'ram_{f}.bin')
        if not (os.path.isfile(pa) and os.path.isfile(pb)):
            continue
        d = np.fromfile(pa, dtype='<u4') != np.fromfile(pb, dtype='<u4')
        diff = d if diff is None else diff & d
    if diff is None:
        return []
    spans = []
    for i in np.nonzero(diff)[0]:
        x = int(i) * 4
        if spans and x - spans[-1][1] < 64:
            spans[-1][1] = x + 4
        else:
            spans.append([x, x + 4])
    spans.sort(key=lambda s_: s_[0] - s_[1])
    return [(lo, hi - lo) for lo, hi in spans[:limit]]


def resolve(line, ram_file):
    """(address, size) of a state.txt line, its *pointer+offset form read in a memory dump."""
    p = line.split()
    m = re.match(r'(\*)?0x([0-9a-f]+)(?:\+0x([0-9a-f]+))?$', p[1])
    if not m:
        return None
    a = int(m.group(2), 16)
    if m.group(1):
        import numpy as np
        mem = np.fromfile(ram_file, dtype='<u4')
        a = int(mem[a // 4]) & 0x1ffffff
    a += int(m.group(3), 16) if m.group(3) else 0
    try:
        n = int(p[2], 0) if len(p) > 2 else 4
    except ValueError:
        n = 4
    return a, n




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
    for line, why in find_random(elf) + find_skip(elf):
        print(line, '|', why)


if __name__ == '__main__':
    main()


def explain(kind, address, size, ram_a, ram_b, groups):
    """(31/12, A9801: lines of the hand-made state.txt the finders missed) a line's words in every window frame of the
    first pass and in the last window of the second pass (another seed): what a finder would have had to see. Lines."""
    import numpy as np
    out = []
    words = max(1, min(size // 4, 4))
    def at(d, f):
        path = os.path.join(d, f'ram_{f}.bin')
        if not os.path.isfile(path):
            return None
        m = np.fromfile(path, dtype='<u4', count=(address // 4) + words)
        return ' '.join(f'{int(x):08x}' for x in m[address // 4:address // 4 + words])
    for gi, frames in enumerate(groups):
        out.append(f'      window {gi} pass 1: ' + ' | '.join(f'{f}: {at(ram_a, f)}' for f in frames[:6]))
    if ram_b:
        out.append(f'      window {len(groups) - 1} pass 2: ' + ' | '.join(f'{f}: {at(ram_b, f)}' for f in groups[-1][:6]))
    return out

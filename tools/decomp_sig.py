#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
"""Masked signatures and references of a PS2 ELF's functions (docs/specs/shared-decomp.md, sections 2 and 3).

    python decomp_sig.py <elf> [<symbol|address[:size]> ...]       signature and references of each function
    python decomp_sig.py <elf> --all                                one line per function symbol
    python decomp_sig.py <elf> --match <signatures file>            which known signatures bind in that ELF
    python decomp_sig.py --words <hex word> ...                     a bare word sequence (entry 0, no image)

A function is named by its symbol (extent: the symbol's size) or by an address, with an optional size
(0x1234:0x40); an address with no size takes the symbol there, else up to the next function symbol.

The signatures file has one signature a line: `<hash> <length> <name>` (hex hash, length in bytes), `#` comments.

This is the same algorithm as runtime/decomp/bind.cpp, written again: both must give the same hashes (the engine's
test decomp_sig checks them on hand-made sequences and, given the ELF, on real functions).
"""
import struct
import sys

FNV_OFFSET = 0xCBF29CE484222325
FNV_PRIME = 0x100000001B3
MASK64 = (1 << 64) - 1

# Register states of the forward scan (bind.cpp's State).
UNV, NONE, LUI, LUIX, ADDR, ADDRX, TLOAD = range(7)
MAX_TABLE = 1024  # a jump table's entries at most
BOUND_WINDOW = 64  # how far back from the jr its bound check (sltiu) is looked for
CALLER_SAVED = [r for r in range(32) if not (16 <= r <= 23 or r in (28, 29, 30))]

MEM_OPS = {0x1A, 0x1B, 0x1E, 0x1F} | set(range(0x20, 0x30)) | {0x31, 0x33, 0x35, 0x36, 0x37, 0x39, 0x3D, 0x3E, 0x3F}
GPR_LOADS = {0x1A, 0x1B, 0x1E, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x37}


def fnv(h, data):
    for b in data:
        h = ((h ^ b) * FNV_PRIME) & MASK64
    return h


def s16(v):
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


def branch(w):
    """(kind, target delta) of a branch: kind 'cond', 'always' or None."""
    op, rs, rt = w >> 26, (w >> 21) & 31, (w >> 16) & 31
    if op == 4:
        return ('always' if rs == 0 and rt == 0 else 'cond'), s16(w)
    if op in (5, 6, 7, 0x14, 0x15, 0x16, 0x17):
        return 'cond', s16(w)
    if op == 1 and rt in (0, 1, 2, 3, 0x10, 0x11, 0x12, 0x13):
        return 'cond', s16(w)
    if op in (0x10, 0x11, 0x12) and rs == 8:
        return 'cond', s16(w)
    return None, 0


def dest(w):
    """The GPR an instruction writes (0: none)."""
    op, rs, rt, rd, fn = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, w & 63
    if op == 0:
        if fn in (0x08, 0x0C, 0x0D, 0x0F, 0x11, 0x13, 0x1A, 0x1B, 0x29) or 0x30 <= fn <= 0x36:
            return 0
        return rd
    if op == 1:
        return 31 if rt in (0x10, 0x11, 0x12, 0x13) else 0
    if op == 3:
        return 31
    if 8 <= op <= 15 or op in (0x18, 0x19) or op in GPR_LOADS:
        return rt
    if op == 0x1C:
        return rd
    if op == 0x10 and rs == 0:
        return rt
    if op in (0x11, 0x12) and rs in (0, 1, 2):
        return rt
    return 0


def meet(a, b):
    if a[0] == UNV:
        return b
    if b[0] == UNV:
        return a
    if a == b:
        return a
    if a[0] == b[0] and a[0] in (LUI, LUIX):
        return (a[0], min(a[1], b[1]))
    return (NONE, 0)


class Image:
    def __init__(self, segments, gp=0):
        self.segments = segments  # [(address, bytes)]
        self.gp = gp

    def word(self, address):
        for base, data in self.segments:
            if base <= address and address + 4 <= base + len(data):
                return struct.unpack_from('<I', data, address - base)[0]
        return None


class Scan:
    pass


def scan(image, start, size):
    n = size // 4
    words = [image.word(start + 4 * i) for i in range(n)]
    if any(w is None for w in words):
        raise ValueError('function 0x%x+0x%x is not in the image' % (start, size))
    end = start + 4 * n
    table_targets = {}  # jr index -> [target index]
    tables = {}  # jr index -> (base, [rebased words]) or None (unresolved)

    def leaders_and_blocks():
        lead = {0}
        for i, w in enumerate(words):
            k, d = branch(w)
            op = w >> 26
            if k:
                t = i + 1 + d
                if 0 <= t < n:
                    lead.add(t)
                lead.add(i + 2)
            elif op == 2:
                t = ((start + 4 * i + 4) & 0xF0000000 | (w & 0x3FFFFFF) << 2)
                if start <= t < end:
                    lead.add((t - start) // 4)
                lead.add(i + 2)
            elif op == 0 and (w & 63) == 8:
                lead.add(i + 2)
        for ts in table_targets.values():
            lead.update(ts)
        lead = sorted(x for x in lead if 0 <= x < n)
        blocks = []
        for k, s in enumerate(lead):
            e = lead[k + 1] if k + 1 < len(lead) else n
            blocks.append((s, e))
        return blocks

    def successors(s, e):
        out = []
        last = e - 1
        # the control instruction is the block's last but one (its delay slot last), or none
        ctl = last - 1 if last - 1 >= s else None
        if ctl is not None:
            w = words[ctl]
            k, d = branch(w)
            op = w >> 26
            if k:
                t = ctl + 1 + d
                if 0 <= t < n:
                    out.append(t)
                if k == 'cond' and e < n:
                    out.append(e)
                return out
            if op == 2:
                t = ((start + 4 * ctl + 4) & 0xF0000000 | (w & 0x3FFFFFF) << 2)
                if start <= t < end:
                    out.append((t - start) // 4)
                return out
            if op == 0 and (w & 63) == 8:
                return list(table_targets.get(ctl, []))
        if e < n:
            out.append(e)
        return out

    def run_block(s, e, st, record):
        st = list(st)
        pending = False
        for i in range(s, e):
            w = words[i]
            op, rs, rt, rd, fn = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, w & 63
            newst = None  # (reg, state)
            if op == 0x0F:
                record and record('lui', i, None)
                newst = (rt, (LUI, i))
            elif op in (0x09, 0x19, 0x0D):
                b = st[rs]
                if b[0] in (LUI, LUIX):
                    record and record('lo', i, b[1])
                    newst = (rt, (ADDR if b[0] == LUI else ADDRX, i))
                elif rs == 28 and op in (0x09, 0x19):
                    record and record('gp', i, None)
                    newst = (rt, (NONE, 0))
                else:
                    newst = (rt, (NONE, 0))
            elif op in MEM_OPS:
                b = st[rs]
                if b[0] in (LUI, LUIX):
                    record and record('lo', i, b[1])
                elif rs == 28:
                    record and record('gp', i, None)
                if op in GPR_LOADS:
                    if op == 0x23 and b[0] == LUIX:
                        newst = (rt, (TLOAD, i))
                    elif op == 0x23 and b[0] == ADDRX and s16(w) == 0:
                        newst = (rt, (TLOAD, b[1]))
                    else:
                        newst = (rt, (NONE, 0))
            elif op == 3:
                record and record('jal', i, None)
                newst = (31, (NONE, 0))
                pending = 2
            elif op == 2:
                record and record('j', i, None)
            elif op == 0 and fn == 8:
                if rs != 31 and st[rs][0] == TLOAD and record:
                    record('jr', i, st[rs][1])
            elif op == 0 and fn == 9:
                newst = (rd, (NONE, 0))
                pending = 2
            elif op == 0 and fn in (0x20, 0x21, 0x2C, 0x2D, 0x25):
                a, c = st[rs], st[rt]
                if rt == 0:
                    newst = (rd, a)
                elif rs == 0:
                    newst = (rd, c)
                elif fn == 0x25:
                    newst = (rd, (NONE, 0))
                else:
                    kinds = (a[0], c[0])
                    if kinds.count(LUI) == 1 and all(k in (LUI, NONE) for k in kinds):
                        newst = (rd, (LUIX, a[1] if a[0] == LUI else c[1]))
                    elif kinds.count(ADDR) == 1 and all(k in (ADDR, NONE) for k in kinds):
                        newst = (rd, (ADDRX, a[1] if a[0] == ADDR else c[1]))
                    else:
                        newst = (rd, (NONE, 0))
            else:
                d = dest(w)
                if d:
                    newst = (d, (NONE, 0))
            if newst and newst[0] != 0:
                st[newst[0]] = newst[1] if newst[1][0] != UNV else (NONE, 0)
            if pending:
                pending -= 1
                if pending == 0:
                    for r in CALLER_SAVED:
                        if r:
                            st[r] = (NONE, 0)
        if pending:
            for r in CALLER_SAVED:
                if r:
                    st[r] = (NONE, 0)
        return st

    def dataflow(blocks):
        index = {b[0]: k for k, b in enumerate(blocks)}
        ins = [[(UNV, 0)] * 32 for _ in blocks]
        ins[0] = [(NONE, 0)] * 32
        work = [0]
        queued = {0}
        while work:
            k = work.pop(0)
            queued.discard(k)
            s, e = blocks[k]
            out = run_block(s, e, [x if x[0] != UNV else (NONE, 0) for x in ins[k]], None)
            for t in successors(s, e):
                j = index[t]
                merged = [meet(ins[j][r], out[r]) for r in range(32)]
                if merged != ins[j]:
                    ins[j] = merged
                    if j not in queued:
                        work.append(j)
                        queued.add(j)
        return ins

    events = []
    for _ in range(8):
        blocks = leaders_and_blocks()
        ins = dataflow(blocks)
        events = []

        def rec(kind, i, x):
            events.append((kind, i, x))

        for k, (s, e) in enumerate(blocks):
            run_block(s, e, [x if x[0] != UNV else (NONE, 0) for x in ins[k]], rec)
        # jump tables found this round
        found = False
        for kind, i, x in events:
            if kind != 'jr' or i in tables:
                continue
            found = True
            tables[i] = None
            base = None
            w = words[x]
            # the table's address: the reference at instruction x (a %lo use), with its lui
            for kind2, i2, x2 in events:
                if kind2 == 'lo' and i2 == x:
                    hi = (words[x2] & 0xFFFF) << 16
                    base = (hi | (w & 0xFFFF)) if (w >> 26) == 0x0D else (hi + s16(w)) & 0xFFFFFFFF
            count = None
            for j in range(i - 1, max(-1, i - 1 - BOUND_WINDOW), -1):
                if words[j] >> 26 == 0x0B:
                    count = words[j] & 0xFFFF
                    break
            if base is None:
                continue
            if count:
                entries = [image.word(base + 4 * m) for m in range(count)]
            else:  # no bound check: the words that are labels of the function, up to the first that is not
                entries = []
                while len(entries) < MAX_TABLE:
                    t = image.word(base + 4 * len(entries))
                    if t is None or t < start or t >= end or (t - start) % 4:
                        break
                    entries.append(t)
                if not entries:
                    continue
            if any(t is None or t < start or t >= end or (t - start) % 4 for t in entries):
                continue
            tables[i] = (base, [(t - start) & 0xFFFFFFFF for t in entries])
            table_targets[i] = sorted(set((t - start) // 4 for t in entries))
        if not found:
            break

    masked = list(words)
    refs = []
    used_lui = set()
    for kind, i, x in events:
        w = words[i]
        off = 4 * i
        if kind in ('lui', 'lo', 'gp'):
            masked[i] = w & 0xFFFF0000
        elif kind in ('jal', 'j'):
            masked[i] = w & 0xFC000000
        if kind == 'lo':
            used_lui.add(x)
            hi = (words[x] & 0xFFFF) << 16
            value = (hi | (w & 0xFFFF)) if (w >> 26) == 0x0D else (hi + s16(w)) & 0xFFFFFFFF
            refs.append((i, 'global', off, value))
        elif kind == 'gp':
            refs.append((i, 'gp', off, (image.gp + s16(w)) & 0xFFFFFFFF))
        elif kind in ('jal', 'j'):
            t = ((start + off + 4) & 0xF0000000) | (w & 0x3FFFFFF) << 2
            if kind == 'jal':
                refs.append((i, 'callee', off, t))
            elif start <= t < end:
                refs.append((i, 'label', off, t))
            else:
                refs.append((i, 'tail', off, t))
    for kind, i, x in events:
        if kind == 'lui' and i not in used_lui:
            refs.append((i, 'hi', 4 * i, (words[i] & 0xFFFF) << 16))
    refs.sort(key=lambda r: r[0])

    h = FNV_OFFSET
    for w in masked:
        h = fnv(h, struct.pack('<I', w))
    for i in sorted(tables):
        if tables[i]:
            for t in tables[i][1]:
                h = fnv(h, struct.pack('<I', t))
    h = fnv(h, struct.pack('<I', 4 * n))
    r = Scan()
    r.hash, r.length = h, 4 * n
    r.refs = [x[1:] for x in refs]
    r.tables = tables
    r.complete = all(t is not None for t in tables.values())
    r.masked = masked
    return r


# ---- ELF ------------------------------------------------------------------------------------------------------------

def load_elf(path):
    data = open(path, 'rb').read()
    if data[:4] != b'\x7fELF' or data[4] != 1 or data[5] != 1:
        raise ValueError('%s: not a 32-bit little-endian ELF' % path)
    e_entry, e_phoff, e_shoff = struct.unpack_from('<III', data, 0x18)
    e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx = struct.unpack_from('<HHHHH', data, 0x2A)
    segments = []
    for k in range(e_phnum):
        p_type, p_offset, p_vaddr, _, p_filesz, _, _, _ = struct.unpack_from('<8I', data, e_phoff + k * e_phentsize)
        if p_type == 1 and p_filesz:
            segments.append((p_vaddr, data[p_offset:p_offset + p_filesz]))
    symbols = []
    for k in range(e_shnum):
        sh = struct.unpack_from('<10I', data, e_shoff + k * e_shentsize)
        if sh[1] != 2:  # SHT_SYMTAB
            continue
        strtab = struct.unpack_from('<10I', data, e_shoff + sh[6] * e_shentsize)
        for m in range(sh[5] // 16):
            st_name, st_value, st_size, st_info, _, st_shndx = struct.unpack_from('<IIIBBH', data, sh[4] + 16 * m)
            o = strtab[4] + st_name
            name = data[o:data.index(b'\0', o)].decode('latin-1')
            symbols.append((name, st_value, st_size, st_info & 15))
    gp = 0
    for name, value, _, _ in symbols:
        if name == '_gp':
            gp = value
    if not gp:  # the entry's `lui gp, hi; addiu gp, gp, lo`
        img = Image(segments)
        hi = None
        for i in range(64):
            w = img.word(e_entry + 4 * i)
            if w is None:
                break
            if w >> 16 == 0x3C1C:
                hi = (w & 0xFFFF) << 16
            elif hi is not None and w >> 16 in (0x279C, 0x379C):
                gp = (hi | (w & 0xFFFF)) if w >> 16 == 0x379C else (hi + s16(w)) & 0xFFFFFFFF
                break
    return Image(segments, gp), symbols


def functions(symbols):
    funcs = {}
    for name, value, size, typ in symbols:
        if typ == 2 and value:  # STT_FUNC
            if value not in funcs or (size and not funcs[value][1]):
                funcs[value] = (name, size)
    return funcs


def extent(funcs, address):
    if address in funcs and funcs[address][1]:
        return funcs[address][1]
    later = [a for a in funcs if a > address]
    return (min(later) - address) if later else None


def resolve(spec, image, symbols, funcs):
    size = None
    if ':' in spec:
        spec, s = spec.split(':', 1)
        size = int(s, 0)
    try:
        address = int(spec, 0)
        name = funcs.get(address, ('0x%x' % address,))[0]
    except ValueError:
        hits = [(v, sz) for n, v, sz, t in symbols if n == spec and t == 2]
        if not hits:
            raise ValueError('no function symbol %s' % spec)
        address, size0 = hits[0]
        name = spec
        size = size or size0 or None
    if size is None:
        size = extent(funcs, address)
    if not size:
        raise ValueError('no extent for %s' % spec)
    return name, address, size


def show(name, address, r):
    print('%s 0x%08x: signature %016x length 0x%x%s' %
          (name, address, r.hash, r.length, '' if r.complete else ' (jump table unresolved: never binds)'))
    for n, (kind, off, value) in enumerate(r.refs):
        print('  #%-3d +0x%04x %-6s 0x%08x' % (n, off, kind, value))
    for i, t in sorted(r.tables.items()):
        if t:
            print('  table at 0x%08x (jr +0x%x): %d entries' % (t[0], 4 * i, len(t[1])))
        else:
            print('  table (jr +0x%x): unresolved' % (4 * i))


def main(argv):
    if len(argv) >= 2 and argv[1] == '--words':
        words = [int(x, 16) for x in argv[2:]]
        r = scan(Image([(0, b''.join(struct.pack('<I', w) for w in words))]), 0, 4 * len(words))
        show('words', 0, r)
        return 0
    if len(argv) < 2:
        print(__doc__)
        return 2
    image, symbols = load_elf(argv[1])
    funcs = functions(symbols)
    args = argv[2:]
    if args and args[0] == '--match':
        known = {}
        for line in open(args[1]):
            line = line.split('#', 1)[0].split()
            if len(line) >= 3:
                known.setdefault((int(line[0], 16), int(line[1], 0)), []).append(line[2])
        bound = 0
        for address in sorted(funcs):
            size = extent(funcs, address)
            if not size:
                continue
            try:
                r = scan(image, address, size)
            except ValueError:
                continue
            names = known.get((r.hash, r.length))
            if names and r.complete:
                bound += 1
                print('0x%08x %-32s binds %s' % (address, funcs[address][0], ' '.join(names)))
        print('%d of %d functions bind' % (bound, len(funcs)))
        return 0
    if args and args[0] == '--all':
        for address in sorted(funcs):
            size = extent(funcs, address)
            if not size:
                continue
            try:
                r = scan(image, address, size)
            except ValueError:
                continue
            print('%016x 0x%x %s 0x%08x' % (r.hash, r.length, funcs[address][0], address))
        return 0
    print('gp 0x%08x' % image.gp)
    for spec in args:
        name, address, size = resolve(spec, image, symbols, funcs)
        show(name, address, scan(image, address, size))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))

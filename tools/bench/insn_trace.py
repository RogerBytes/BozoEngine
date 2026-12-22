"""The bench PCSX2's instruction trace read (PINE 0x33: each instruction of a pc range logged before it runs, with the
integer registers it names, the accumulator and every float register): each float operation's result in PCSX2 set
beside the same operation on the same inputs rounded to nearest (IEEE, the PC's own) and toward zero ("chop", PCSX2's
EE setting): an operation whose result is neither, or only one of them, tells where and how the arithmetic differs."""
import math
import re
import struct

LINE = re.compile(r'f (\d+) pc ([0-9a-f]{8}) code ([0-9a-f]{8}) rs ([0-9a-f]{16}) rt ([0-9a-f]{16}) acc ([0-9a-f]{8}) '
                  r'fpr((?: [0-9a-f]{8}){32})')
S_OPS = {0x00: 'add.s', 0x01: 'sub.s', 0x02: 'mul.s', 0x03: 'div.s', 0x04: 'sqrt.s', 0x16: 'rsqrt.s', 0x18: 'adda.s',
         0x19: 'suba.s', 0x1a: 'mula.s', 0x1c: 'madd.s', 0x1d: 'msub.s', 0x1e: 'madda.s', 0x1f: 'msuba.s'}


def f32(u):
    return struct.unpack('<f', struct.pack('<I', u & 0xFFFFFFFF))[0]


def u32(x):
    try:
        return struct.unpack('<I', struct.pack('<f', x))[0]
    except OverflowError:
        return 0x7f7fffff if x > 0 else 0xff7fffff


def nearest(x):
    """x (a float64) rounded to the nearest float32 (as the PC's float arithmetic does)."""
    return u32(x)


def chop(x):
    """x rounded toward zero to a float32."""
    if x == 0 or math.isnan(x) or math.isinf(x):
        return u32(x)
    n = u32(x)
    if abs(f32(n)) > abs(x):
        n -= 1
    return n


def ps2_add(a, b):
    """The PS2's float add (a and b as bits) as PCSX2 gives it (20/12, 999997: 8 of 8 "neither" cases): the operands
    aligned with one guard bit (the smaller one's lower bits dropped), summed, then cut toward zero. Bits, or None."""
    g = 1

    def parts(u):
        e = (u >> 23) & 0xFF
        return u >> 31, e, ((u & 0x7FFFFF) | (0x800000 if e else 0)) << g
    sa, ea, ma = parts(a)
    sb, eb, mb = parts(b)
    if ea == 0 or eb == 0 or ea == 255 or eb == 255:
        return None
    if ea < eb or (ea == eb and ma < mb):
        sa, ea, ma, sb, eb, mb = sb, eb, mb, sa, ea, ma
    d = ea - eb
    mb = mb >> d if d < 40 else 0
    m = ma + mb if sa == sb else ma - mb
    if m == 0:
        return 0
    e, top = ea, 0x800000 << g
    while m >= top * 2:
        m >>= 1
        e += 1
    while m < top:
        m <<= 1
        e -= 1
    if e <= 0 or e >= 255:
        return None
    return (sa << 31) | (e << 23) | ((m >> g) & 0x7FFFFF)


def exact(name, a, b, acc):
    """The operation's value in float64 (products and sums of float32 values exact or nearly), None if not one."""
    if name in ('add.s', 'adda.s'):
        return a + b
    if name in ('sub.s', 'suba.s'):
        return a - b
    if name in ('mul.s', 'mula.s'):
        return a * b
    if name == 'div.s':
        return a / b if b else None
    if name == 'sqrt.s':
        return math.sqrt(abs(b))
    if name == 'rsqrt.s':
        return a / math.sqrt(abs(b)) if b else None
    if name in ('madd.s', 'madda.s'):
        return acc + f32(nearest(a * b))
    if name in ('msub.s', 'msuba.s'):
        return acc - f32(nearest(a * b))
    return None


def analyze(path, limit=12):
    rows = []
    for ln in open(path, errors='replace'):
        m = LINE.match(ln)
        if m and not ln.rstrip().endswith(' ds'):  # (22/12) a delay slot's line: its result not seen after it
            rows.append((int(m.group(1)), int(m.group(2), 16), int(m.group(3), 16), int(m.group(6), 16),
                         [int(x, 16) for x in m.group(7).split()]))
    if not rows:
        return ['PCSX2 TRACE: no instruction logged (the range not run in those frames?)']
    counts = {'nearest': 0, 'chop': 0, 'both': 0, 'neither': 0}
    odd = []
    for (f, pc, code, acc, fpr), nxt in zip(rows, rows[1:]):
        if code >> 26 != 0x11 or (code >> 21) & 31 != 0x10:
            continue
        name = S_OPS.get(code & 63)
        if not name or nxt[1] != pc + 4 or nxt[0] != f:
            continue
        fs, ft, fd = (code >> 11) & 31, (code >> 16) & 31, (code >> 6) & 31
        a, b = f32(fpr[fs]), f32(fpr[ft])
        x = exact(name, a, b, f32(acc))
        if x is None:
            continue
        got = nxt[3] if name.endswith('a.s') else nxt[4][fd]
        n_, c_ = nearest(x), chop(x)
        if name.startswith(('madd', 'msub')):
            # (22/12, A146: 198 "neither" at 0x103030/0x10304c, each acc + the product both cut toward zero) the
            # console's madd: the product rounded toward zero, then the FPU's add (one guard bit, cut)
            prod = chop(a * b) ^ (0x80000000 if name.startswith('msub') else 0)
            # (22/12, 0-cause-trace-102fd0-1405: 4 "neither" with ACC 0, PCSX2 the product cut toward zero) ACC zero:
            # the product itself
            p_ = prod if acc & 0x7FFFFFFF == 0 else ps2_add(acc, prod)
            if p_ is not None:
                c_ = p_
        if name in ('add.s', 'sub.s', 'adda.s', 'suba.s'):
            p_ = ps2_add(fpr[fs], fpr[ft] ^ (0x80000000 if name.startswith('sub') else 0))
            if p_ is not None:
                counts['ps2'] = counts.get('ps2', 0) + (got == p_)
                counts['adds'] = counts.get('adds', 0) + 1
        if got == n_ and got == c_:
            counts['both'] += 1
            continue
        kind = 'nearest' if got == n_ else 'chop' if got == c_ else 'neither'
        counts[kind] += 1
        if kind != 'chop' and len(odd) < limit:
            odd.append(f'    {name} at 0x{pc:08x} (PCSX2 frame {f}): f{fs} {fpr[fs]:08x}, f{ft} {fpr[ft]:08x}'
                       + (f', acc {acc:08x}' if name.startswith(('madd', 'msub')) else '')
                       + f': PCSX2 {got:08x}, to nearest {n_:08x}, toward zero {c_:08x} ({kind})')
    adds, ps2 = counts.pop('adds', 0), counts.pop('ps2', 0)
    total = sum(counts.values())
    out = [f'PCSX2 TRACE: {len(rows)} instruction(s), {total} float operation(s) checked: the same either way '
           f'{counts["both"]}, rounded toward zero {counts["chop"]}, to nearest {counts["nearest"]}, '
           f'neither {counts["neither"]}']
    if adds:
        out.append(f'    additions and subtractions as the PS2 does them (one guard bit, then cut toward zero): {ps2} of '
                   f'{adds} the same as PCSX2' + (' (the port\'s FPU adds this way too: ops_fpu.h)' if ps2 == adds else ''))
    if counts['chop'] and not counts['nearest'] and not counts['neither']:
        out.append('    PCSX2 rounds toward zero here: a port rounding to nearest differs exactly at these operations')
    # (20/12, A1c) the VU0 macro instructions logged with their vector registers (a PCSX2 of the fork from 5eac383 on)
    vu = [ln for ln in open(path, errors='replace') if ' vu0 ' in ln]
    if vu:
        out.append(f'PCSX2 TRACE: {len(vu)} VU0 instruction(s) with their registers (fd, fs, ft, ACC, Q), first: '
                   + ' | '.join(ln.split(' pc ', 1)[1].split(' rs ')[0] + ' ' + ln.split(' vu0 ', 1)[1].strip()[:120]
                                for ln in vu[:3]))
    return out + vu0_check(path) + odd


def vu0_check(path):
    """(22/12) VU0's ACC-writing macro operations (VMULA, VMADDA, VMSUBA, field by field) beside the console's way:
    the product cut toward zero, then the sum cut toward zero; their result read as the ACC of the next instruction
    when it is the next one in the code (pc + 4). A line: how many fields match, the first ones that do not."""
    vline = re.compile(r'f (\d+) pc ([0-9a-f]{8}) code ([0-9a-f]{8}) .* vu0 (.*)$')
    rows = []
    for ln in open(path, errors='replace'):
        m = vline.match(ln.strip())
        if m and not ln.rstrip().endswith(' ds'):
            t = m.group(4).split()
            rows.append((int(m.group(1)), int(m.group(2), 16), int(m.group(3), 16),
                         [(t[i], t[i + 1]) for i in range(0, len(t) - 1, 2)]))
    def vec(h):
        return [int(h[24:32], 16), int(h[16:24], 16), int(h[8:16], 16), int(h[0:8], 16)]
    def normal(u):
        return 0 < (u >> 23) & 0xFF < 255
    s2 = {0x08: 'madda', 0x09: 'madda', 0x0a: 'madda', 0x0b: 'madda', 0x0c: 'msuba', 0x0d: 'msuba', 0x0e: 'msuba',
          0x0f: 'msuba', 0x18: 'mula', 0x19: 'mula', 0x1a: 'mula', 0x1b: 'mula'}
    ok = bad = 0
    odd = []
    for i, (f, pc, code, regs) in enumerate(rows[:-1]):
        if code >> 26 != 0x12 or not (code >> 25) & 1 or code & 0x3f < 0x3c:
            continue
        op = s2.get(((code >> 4) & 0x7c) | (code & 3))
        nf, npc, _, nregs = rows[i + 1]
        if not op or nf != f or npc != pc + 4:
            continue
        vals = [v for k, v in regs if k.startswith('vf')]
        acc_b, acc_a = dict(regs).get('acc'), dict(nregs).get('acc')
        if len(vals) < 3 or not acc_b or not acc_a:
            continue
        fs, ft, acc, res = vec(vals[1]), vec(vals[2]), vec(acc_b), vec(acc_a)
        dest, bc = (code >> 21) & 0xF, code & 3
        for c in range(4):
            if not (dest >> (3 - c)) & 1:
                continue
            a, b = fs[c], ft[bc]
            if not (normal(a) and normal(b)):
                continue
            prod = chop(f32(a) * f32(b))
            if op == 'mula':
                want = prod
            else:
                x = f32(acc[c]) + (f32(prod) if op == 'madda' else -f32(prod))
                if x == 0:
                    continue
                want = chop(x)
            if res[c] == want:
                ok += 1
            else:
                bad += 1
                if len(odd) < 4:
                    odd.append(f'{op} at 0x{pc:x} field {"xyzw"[c]}: PCSX2 {res[c]:08x}, the console\'s way {want:08x}')
    if not ok and not bad:
        return []
    return [f'PCSX2 TRACE: VU0 ACC operations {ok + bad} field(s) checked: {ok} the console\'s way (cut toward zero), '
            f'{bad} not' + (': ' + '; '.join(odd) if odd else '')]


if __name__ == '__main__':
    import sys
    print('\n'.join(analyze(sys.argv[1])))

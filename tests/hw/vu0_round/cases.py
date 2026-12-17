#!/usr/bin/env python3
"""The cases of vu0_round and what each rounding rule predicts; writes cases.h and expected.md."""
from fractions import Fraction as F

def val(b):
    s = -1 if b >> 31 else 1
    e = (b >> 23) & 255
    return s * F((b & 0x7fffff) | 0x800000) * F(2) ** (e - 150)

def rnd(x, mode):
    s = 0x80000000 if x < 0 else 0
    x = abs(x); e = 0
    while x >= 2 ** 24: x /= 2; e += 1
    while x < 2 ** 23: x *= 2; e -= 1
    i = int(x); fr = x - i
    if mode == 'nearest' and (fr > F(1, 2) or (fr == F(1, 2) and i & 1)): i += 1
    if i == 2 ** 24: i //= 2; e += 1
    return s | ((e + 150) << 23) | (i & 0x7fffff)

def guard_add(a, b):
    A, B = val(a), val(b)
    if abs(A) < abs(B): A, B = B, A
    u = F(2) ** (((max(a & 0x7f800000, b & 0x7f800000)) >> 23) - 151)
    Bt = int(B / u) if B >= 0 else -int(-B / u)
    return rnd(A + Bt * u, 'chop')

# (op, a, b): op 'add', 'sub', 'mul'
CASES = [
    ('add', 0x3f800000, 0x33c00000),  # 1 + 0.75 ulp
    ('add', 0x3f800000, 0x33a00000),  # 1 + 0.625 ulp
    ('add', 0x3f800001, 0x33800000),  # tie, odd: 1+1.5 ulp
    ('add', 0x3f800000, 0x34400000),  # 1 + 1.5 ulp
    ('sub', 0x3f800000, 0x33c00000),  # 1 - 0.75 ulp (result below 1)
    ('sub', 0x3f800000, 0x33a00000),  # 1 - 0.625 ulp
    ('add', 0x3f59a903, 0x3d23d70a),  # ordinary values
    ('mul', 0x3f599999, 0x3f599999),  # dx*dx, the case found by the bench
    ('mul', 0x3fc00001, 0x3fc00001),
    ('mul', 0x3f800001, 0x3fffffff),
    ('mul', 0x3f800000, 0x3fffffff),  # 1.0 * x: the FPU gives x - 1 step (ps2autotests)
    ('mul', 0x3fffffff, 0x3f800000),  # x * 1.0
]

# Accumulator sequence (VU0 only; a game's interpolation, Soulcalibur III 0x102fd0):
# ACC = a * 1.0 (vmulabc.w with vf0); ACC -= a * t (vmsubabc.x); r = ACC + b * t (vmaddbc.x)
LERPS = [
    (0x401147ae, 0x40114000, 0x3e4ccccd),
    (0x3fb70a3c, 0x3fb70000, 0x3f000001),
    (0x3f800000, 0x40000000, 0x3eaaaaab),
]

def lerp(a, b, t, mode):
    acc = rnd(val(a), mode)
    acc = rnd(val(acc) - val(rnd(val(a) * val(t), mode)), mode)
    return rnd(val(acc) + val(rnd(val(b) * val(t), mode)), mode)

def predict(op, a, b):
    if op == 'mul':
        x = val(a) * val(b)
        return {'nearest': rnd(x, 'nearest'), 'chop': rnd(x, 'chop')}
    if op == 'sub': b ^= 0x80000000
    x = val(a) + val(b)
    return {'nearest': rnd(x, 'nearest'), 'chop': rnd(x, 'chop'), 'guard bit, chop': guard_add(a, b)}

if __name__ == '__main__':
    with open('cases.h', 'w') as h:
        h.write('/* written by cases.py */\n')
        for op, a, b in CASES:
            h.write('{ %s, 0x%08x, 0x%08x },\n' % ({'add': 'OP_ADD', 'sub': 'OP_SUB', 'mul': 'OP_MUL'}[op], a, b))
    with open('expected.md', 'w') as m:
        m.write('| # | op | a | b | to nearest (even) | toward zero | one guard bit, then toward zero |\n|---|---|---|---|---|---|---|\n')
        for n, (op, a, b) in enumerate(CASES, 1):
            p = predict(op, a, b)
            m.write('| %d | %s | %08x | %08x | %08x | %08x | %s |\n' % (n, op, a, b, p['nearest'], p['chop'],
                    '%08x' % p['guard bit, chop'] if 'guard bit, chop' in p else '-'))
        m.write('\nAccumulator sequence (VU0, the LERP lines): ACC = a; ACC -= a*t; r = ACC + b*t, each product and sum '
                'rounded by the rule (a model: the VU0 may keep ACC wider)\n\n| # | a | b | t | to nearest (even) | '
                'toward zero |\n|---|---|---|---|---|---|\n')
        for n, (a, b, t) in enumerate(LERPS, len(CASES) + 1):
            m.write('| %d | %08x | %08x | %08x | %08x | %08x |\n' % (n, a, b, t, lerp(a, b, t, 'nearest'), lerp(a, b, t, 'chop')))
    with open('cases.h', 'a') as h:
        h.write('#define LERP_CASES \\\n' + ' \\\n'.join('{ 0x%08x, 0x%08x, 0x%08x },' % c for c in LERPS) + '\n')
    print(open('expected.md').read())

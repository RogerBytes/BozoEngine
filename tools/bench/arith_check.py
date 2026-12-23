"""arith_check (22/12): the port's own arithmetic set beside PCSX2's, operation by operation.

Every FPU and VU0 operation of a PCSX2 instruction trace (replay.py --pcsx2-trace: each line the registers before the
instruction) whose result the trace shows (the next instruction's registers, or a later one's that reads it, no jump
between) is run again by the engine's own runtime functions (the ones the recompiled code calls: arith_check.cpp,
built in the VM against the engine the port is built from). A difference there is the port's arithmetic; none means
the port computes these operations as PCSX2 does: a value apart then comes from its inputs (memory, or registers).

Run alone: arith_check.py TRACE [--game NAME] [--local INCLUDE_DIR] (--local: built here with g++, for a test)."""
import os
import collections
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROW = re.compile(r'f (\d+) pc ([0-9a-f]{8}) code ([0-9a-f]{8}) rs [0-9a-f]{16} rt [0-9a-f]{16} acc ([0-9a-f]{8}) '
                 r'fpr((?: [0-9a-f]{8}){32})(.*)$')
FPU_S = {0x00: 'add', 0x01: 'sub', 0x02: 'mul', 0x03: 'div', 0x04: 'sqrt', 0x16: 'rsqrt', 0x18: 'adda', 0x19: 'suba',
         0x1a: 'mula', 0x1c: 'madd', 0x1d: 'msub', 0x1e: 'madda', 0x1f: 'msuba', 0x24: 'cvtws'}
# VU0 macro FMAC operations: (the runtime's function, the second operand: 'bc', 'q', 'ft'; into ACC)
SP1 = {**{k: ('add', 'bc', False) for k in range(0x00, 0x04)}, **{k: ('sub', 'bc', False) for k in range(0x04, 0x08)},
       **{k: ('madd', 'bc', False) for k in range(0x08, 0x0c)}, **{k: ('msub', 'bc', False) for k in range(0x0c, 0x10)},
       **{k: ('mul', 'bc', False) for k in range(0x18, 0x1c)}, 0x1c: ('mul', 'q', False), 0x20: ('add', 'q', False),
       0x21: ('madd', 'q', False), 0x24: ('sub', 'q', False), 0x25: ('msub', 'q', False), 0x28: ('add', 'ft', False),
       0x29: ('madd', 'ft', False), 0x2a: ('mul', 'ft', False), 0x2c: ('sub', 'ft', False),
       0x2d: ('msub', 'ft', False), 0x2e: ('opmsub', 'ft', False)}
SP2 = {**{k: ('add', 'bc', True) for k in range(0x00, 0x04)}, **{k: ('sub', 'bc', True) for k in range(0x04, 0x08)},
       **{k: ('madd', 'bc', True) for k in range(0x08, 0x0c)}, **{k: ('msub', 'bc', True) for k in range(0x0c, 0x10)},
       **{k: ('mul', 'bc', True) for k in range(0x18, 0x1c)}, 0x1c: ('mul', 'q', True), 0x20: ('add', 'q', True),
       0x21: ('madd', 'q', True), 0x24: ('sub', 'q', True), 0x25: ('msub', 'q', True), 0x28: ('add', 'ft', True),
       0x29: ('madd', 'ft', True), 0x2a: ('mul', 'ft', True), 0x2c: ('sub', 'ft', True), 0x2d: ('msub', 'ft', True),
       0x2e: ('opmula', 'ft', True)}
Q_OPS = {0x38: 'div', 0x39: 'sqrt', 0x3a: 'rsqrt'}


def vec(h):
    return [int(h[24:32], 16), int(h[16:24], 16), int(h[8:16], 16), int(h[0:8], 16)]


def rows_of(path):
    rows = []
    for ln in open(path, errors='replace'):
        m = ROW.match(ln.strip())
        if not m:
            continue
        vu = m.group(6)
        vf = {int(n): vec(h) for n, h in re.findall(r'vf(\d+) ([0-9a-f]{32})', vu)}
        acc = re.search(r' acc ([0-9a-f]{32})', vu)
        q = re.search(r' q ([0-9a-f]{8})', vu)
        rows.append({'ds': ln.rstrip().endswith(' ds'),
                     'f': int(m.group(1)), 'pc': int(m.group(2), 16), 'code': int(m.group(3), 16),
                     'facc': int(m.group(4), 16), 'fpr': [int(x, 16) for x in m.group(5).split()], 'vf': vf,
                     'acc': vec(acc.group(1)) if acc else None, 'q': int(q.group(1), 16) if q else None})
    return rows


def writes_vf(code):
    """The VU0 register an instruction writes (None: none, or not one we know)."""
    op = code >> 26
    if op == 0x36:  # lqc2
        return (code >> 16) & 31
    if op == 0x12:
        if (code >> 21) & 31 == 5:  # qmtc2
            return (code >> 11) & 31
        if (code >> 25) & 1:
            lo = code & 0x3f
            if lo < 0x3c:
                return (code >> 6) & 31
            sp2 = ((code >> 4) & 0x7c) | (code & 3)
            if 0x10 <= sp2 <= 0x17 or sp2 in (0x1d, 0x30, 0x31, 0x34, 0x36):  # itof, ftoi, abs, move, mr32, lqi, lqd
                return (code >> 16) & 31
    return -1  # a COP2 op writing no vf, or not a COP2 op


def cases(rows):
    out = []
    for i, r in enumerate(rows):
        code, pc = r['code'], r['pc']
        if r['ds']:
            # (22/12, 0-cause-trace-102fd0-1405: a sqrt.s in jr's delay slot "apart", its result read in the next
            # function's first line, pc + 4 by chance) a delay slot's line (PCSX2 from 20302f5): its registers are the
            # branch's, the line after it is the branch's target: no result seen, not checked
            continue
        nxt = rows[i + 1] if i + 1 < len(rows) else None
        adjacent = nxt is not None and nxt['f'] == r['f'] and nxt['pc'] == pc + 4 and not nxt['ds']
        op = code >> 26
        if op == 0x11 and adjacent:
            fmt, fn = (code >> 21) & 31, code & 63
            fs, ft, fd = (code >> 11) & 31, (code >> 16) & 31, (code >> 6) & 31
            name = FPU_S.get(fn) if fmt == 0x10 else ('cvtsw' if fmt == 0x14 and fn == 0x20 else None)
            if not name:
                continue
            a, b = r['fpr'][fs], r['fpr'][ft]
            into_acc = name in ('adda', 'suba', 'mula', 'madda', 'msuba')
            want = nxt['facc'] if into_acc else nxt['fpr'][fd]
            base = {'adda': 'add', 'suba': 'sub', 'mula': 'mul', 'madda': 'madd', 'msuba': 'msub'}.get(name, name)
            if base == 'sqrt':
                a, b = 0, r['fpr'][ft]
            if base == 'cvtsw' or base == 'cvtws':
                a = r['fpr'][fs]
            out.append(f'F {pc:08x} {base} {a:08x} {b:08x} {r["facc"]:08x} {want:08x}')
            continue
        if op != 0x12 or not (code >> 25) & 1:
            continue
        lo = code & 0x3f
        fs, ft, fd = (code >> 11) & 31, (code >> 16) & 31, (code >> 6) & 31
        dest = (code >> 21) & 15
        if lo >= 0x3c:
            sp2 = ((code >> 4) & 0x7c) | (code & 3)
            if sp2 in Q_OPS:
                fsf, ftf = (code >> 21) & 3, (code >> 23) & 3
                if fs not in r['vf'] or ft not in r['vf'] or r['q'] is None:
                    continue
                # Q's new value: the first later line (no jump between) where Q changed
                want = None
                for j in range(i + 1, min(len(rows), i + 24)):
                    if rows[j]['f'] != r['f'] or rows[j]['pc'] != rows[j - 1]['pc'] + 4 or rows[j - 1]['ds']:
                        break
                    if rows[j]['q'] is not None and rows[j]['q'] != r['q']:
                        want = rows[j]['q']
                        break
                if want is not None:
                    out.append(f'Q {pc:08x} {Q_OPS[sp2]} {r["vf"][fs][fsf]:08x} {r["vf"][ft][ftf]:08x} {want:08x}')
                continue
            spec = SP2.get(sp2)
        else:
            spec = SP1.get(lo)
        if not spec or fs not in r['vf'] or r['acc'] is None:
            continue
        fn, second, into_acc = spec
        if second == 'bc':
            if ft not in r['vf']:
                continue
            t = [r['vf'][ft][code & 3]] * 4
        elif second == 'q':
            if r['q'] is None:
                continue
            t = [r['q']] * 4
        else:
            if ft not in r['vf']:
                continue
            t = r['vf'][ft]
        s, acc = r['vf'][fs], r['acc']
        want = None
        if into_acc:
            if adjacent and nxt['acc'] is not None:
                want = nxt['acc']
        elif fd != 0:
            for j in range(i + 1, min(len(rows), i + 64)):
                if rows[j]['f'] != r['f'] or rows[j]['pc'] != rows[j - 1]['pc'] + 4 or rows[j - 1]['ds']:
                    break
                if fd in rows[j]['vf']:
                    want = rows[j]['vf'][fd]
                    break
                if writes_vf(rows[j]['code']) == fd:
                    break
        if want is None:
            continue
        if fn in ('opmula', 'opmsub'):
            dest = 0xE
        out.append(f'V {pc:08x} {fn} {dest:x} ' + ' '.join(f'{x:08x}' for x in s + t + acc + want))
    return out


def run(text, game=None, local=None):
    """The checker run on the cases: (exit code, its output)."""
    src = open(os.path.join(HERE, 'arith_check.cpp'), encoding='utf-8').read()
    if local:
        exe = '/tmp/arith_check_local'
        done = subprocess.run(['g++', '-O2', '-std=c++20', f'-I{local}', os.path.join(HERE, 'arith_check.cpp'), '-o',
                               exe], capture_output=True, text=True)
        if done.returncode:
            return done.returncode, done.stderr
        done = subprocess.run([exe], input=text, capture_output=True, text=True)
        return done.returncode, done.stdout + done.stderr
    sys.path.insert(0, HERE)
    import bench_game
    import build
    g = bench_game.load(game)
    b = g.get('build', {})
    host, msys2 = b.get('ssh_host', 'winboat'), b.get('msys2', 'C:\\msys64')
    engine = b.get('engine', 'C:/sc3/bench-engine').replace('\\', '/')
    engine_msys = '/' + engine[0].lower() + engine[2:] if re.match(r'[A-Za-z]:/', engine) else engine
    system = build.msys_system(host, msys2)
    bash = f'set MSYSTEM={system}&& set CHERE_INVOKING=1&& "{msys2}\\usr\\bin\\bash.exe" -lc '

    def vm(command, data):
        done = subprocess.run(['ssh', '-o', 'BatchMode=yes', host, bash + f'"{command}"'], input=data,
                              capture_output=True, text=True, timeout=600, errors='replace')
        return done.returncode, done.stdout + done.stderr
    code, out = vm('mkdir -p /c/sc3/bench-tools && cat > /c/sc3/bench-tools/arith_check.cpp', src)
    if code:
        return code, out
    code, out = vm(f'cd /c/sc3/bench-tools && g++ -O2 -std=c++20 -I{engine_msys}/runtime/include arith_check.cpp '
                   f'-o arith_check.exe', '')
    if code:
        return code, 'the build failed: ' + out
    return vm('/c/sc3/bench-tools/arith_check.exe', text)


def check(path, game=None, local=None, limit=8):
    """The lines for replay.py: how many operations checked, the ones apart."""
    try:
        cs = cases(rows_of(path))
    except OSError as e:
        return [f'ARITH: the trace not read ({e})']
    if not cs:
        return ['ARITH: no operation of the trace with its result seen: nothing checked']
    try:
        code, out = run('\n'.join(cs) + '\n', game, local)
    except (OSError, subprocess.SubprocessError, SystemExit) as e:
        return [f'ARITH: CHECK: the port\'s arithmetic not run ({str(e)[:160]})']
    m = re.search(r'checked (\d+) apart (\d+)', out)
    if code or not m:
        return [f'ARITH: CHECK: the port\'s arithmetic not run (code {code}: {out.strip()[-200:]})']
    n, k = int(m.group(1)), int(m.group(2))
    lines = [f'ARITH: the port\'s own arithmetic (the engine\'s runtime) on PCSX2\'s operands: {len(cs)} operation(s), '
             f'{n} result(s) checked, {k} apart'
             + (': the port computes these operations as PCSX2 does; a value apart comes from the inputs' if not k
                else ': the port\'s arithmetic differs here (the engine to fix)')]
    ap = [x for x in out.splitlines() if x.startswith('APART')]
    if ap:
        # (23/12, 0-cause-writer-102e40-1389: 317 apart, 8 shown, all rsqrt) every operation apart counted by its pc
        # and kind, so none is left unseen behind the first lines
        by = collections.Counter(' '.join(x.split()[2:4]) for x in ap)
        lines.append('ARITH: apart by pc and operation: ' + ', '.join(f'{k} {n}' for k, n in by.most_common()))
    lines += ['    ' + x for x in ap][:limit]
    return lines


if __name__ == '__main__':
    args = sys.argv[1:]
    game = args[args.index('--game') + 1] if '--game' in args else None
    local = args[args.index('--local') + 1] if '--local' in args else None
    print('\n'.join(check(args[0], game, local)))

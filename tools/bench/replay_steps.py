"""(02/01/2027, M7) the time of each step of a test: the follow's functions (the port's passes, PCSX2's passes, the
comparisons, the cause, the timing, the sheets) timed as they run, the top level said at the end of the report
(STEP TIME lines), with the rest of the test beside them. Nothing changes in what the steps do."""
import functools
import time

_STACK = []
TIMES = []  # (depth, name, seconds), in the order they ended


def _timed(name, fn):
    @functools.wraps(fn)
    def run(*a, **k):
        _STACK.append(name)
        t0 = time.monotonic()
        try:
            return fn(*a, **k)
        finally:
            TIMES.append((len(_STACK) - 1, name, time.monotonic() - t0))
            _STACK.pop()
    run._timed = True
    return run


def install(module, names):
    """each function named, in the module's own namespace (where its callers find it), timed"""
    for n in names:
        fn = getattr(module, n, None)
        if callable(fn) and not getattr(fn, '_timed', False):
            setattr(module, n, _timed(n, fn))


def lines(total):
    """the STEP TIME lines: each top-level step's total time (a step run several times summed, its count said),
    the rest of the test (what no timed step covers)"""
    top = {}
    for depth, name, sec in TIMES:
        if depth == 0:
            t, c = top.get(name, (0.0, 0))
            top[name] = (t + sec, c + 1)
    out = [f'STEP TIME: {name} {t:.0f} s' + (f' ({c} times)' if c > 1 else '')
           for name, (t, c) in sorted(top.items(), key=lambda kv: -kv[1][0])]
    # (B154: follow_trace 182 s, its parts unknown) the steps inside a long one (10 s or more), one level down
    inner = {}
    for depth, name, sec in TIMES:
        if depth == 1:
            t, c = inner.get(name, (0.0, 0))
            inner[name] = (t + sec, c + 1)
    if any(t >= 10 for t, _ in top.values()):
        out += [f'STEP TIME:   inside: {name} {t:.0f} s' + (f' ({c} times)' if c > 1 else '')
                for name, (t, c) in sorted(inner.items(), key=lambda kv: -kv[1][0]) if t >= 1]
    covered = sum(t for t, _ in top.values())
    out.append(f'STEP TIME: the rest (no timed step) {max(0.0, total - covered):.0f} s; the test {total:.0f} s')
    return out

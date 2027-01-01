"""probe.py --elf PATH: an ELF run in the bench's PCSX2 (no disc), its results read from its memory through PINE.

Made for tests/hw/vu0_round (17/12): the program keeps its results in memory ('VU0R', the count, FPU and VU0 per case,
'DONE'); they are read, then set against what each rounding rule predicts (cases.py). PCSX2's own answers, and a
check that the program runs before it is sent to someone with a console."""
import argparse
import importlib.util
import os
import subprocess
import sys
import time

import pine
import probe

MAGIC, DONE = 0x52305556, 0x454e4f44


def cases_module(elf):
    # the copy next to the bench's files (vu0_round_cases.py), else the repository's
    here = os.path.dirname(os.path.abspath(__file__))
    path = os.path.join(here, 'vu0_round_cases.py')
    if not os.path.exists(path):
        path = os.path.join(here, '..', '..', 'tests', 'hw', 'vu0_round', 'cases.py')
    spec = importlib.util.spec_from_file_location('vu0_cases', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def find_results(memory):
    words = memoryview(memory).cast('I')
    for i in range(len(words) - 2):
        if words[i] == MAGIC and 0 < words[i + 1] < 64 and i + 2 + 2 * words[i + 1] < len(words):
            n = words[i + 1]
            if words[i + 2 + 2 * n] == DONE:
                return [(words[i + 2 + 2 * k], words[i + 3 + 2 * k]) for k in range(n)]
    return None


def main(argv):
    parser = argparse.ArgumentParser(prog='probe.py --elf')
    parser.add_argument('--elf', required=True, help='the ELF to run')
    parser.add_argument('--seconds', type=float, default=60.0, help='seconds before giving up (default 60)')
    parser.add_argument('--visible', action='store_true', help="PCSX2's window on the desktop")
    args = parser.parse_args(argv)
    elf = os.path.abspath(os.path.expanduser(args.elf))
    for path, what in ((probe.APPIMAGE, 'the PCSX2 AppImage'), (elf, 'the ELF'), (probe.INI, "PCSX2's settings")):
        if not os.path.exists(path):
            raise SystemExit(f'not found: {what}: {path}')
    backup = probe.INI + '.bench-backup'
    if not os.path.exists(backup):
        import shutil
        shutil.copy2(probe.INI, backup)
    probe.set_ini(probe.INI, probe.SETTINGS)
    environment, compositor = dict(os.environ), None
    if not args.visible:
        import headless
        compositor = headless.Compositor()
        environment = compositor.environment(environment)
    pcsx2 = subprocess.Popen([probe.APPIMAGE, '-batch', '-fastboot', '-elf', elf], stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL, env=probe.pcsx2_env(environment))
    found = None
    try:
        link = pine.Pine(timeout=args.seconds)
        start = time.monotonic()
        while time.monotonic() - start < args.seconds:
            try:
                found = find_results(link.read_block(0x100000, 0x100000))
            except (RuntimeError, ConnectionError):
                found = None
            if found:
                break
            time.sleep(1.0)
    finally:
        pcsx2.terminate()
        try:
            pcsx2.wait(timeout=10)
        except subprocess.TimeoutExpired:
            pcsx2.kill()
        if compositor:
            compositor.close()
    if not found:
        raise SystemExit(f'no results in the ELF\'s memory after {args.seconds:.0f} s (did it start?)')
    cases = cases_module(elf)
    print(f'{os.path.basename(elf)} in PCSX2: {len(found)} results\n')
    print(' #  op    a        b         FPU       rule        VU0       rule')
    for n, (op, a, b) in enumerate(cases.CASES):
        f, v = found[n]
        p = cases.predict(op, a, b)
        rule = lambda r: ', '.join(k for k, x in p.items() if x == r) or 'none'
        print(f'{n + 1:2d}  {op}  {a:08x} {b:08x}  {f:08x}  {rule(f):10s}  {v:08x}  {rule(v)}')
    for k, (a, b, t) in enumerate(cases.LERPS):
        n = len(cases.CASES) + k
        v = found[n][1]
        p = {m: cases.lerp(a, b, t, m) for m in ('nearest', 'chop')}
        print(f'{n + 1:2d}  lerp  {a:08x} {b:08x} {t:08x}  VU0 {v:08x}  '
              f"{', '.join(m for m, x in p.items() if x == v) or 'none'}")
    return 0

"""The bench's replay.py, in parts (M2d, 02/01/2027): the search for a difference's cause (--cause, traces, scratchpad writes, registers)."""
import glob
import hashlib
import collections
import os
import re
import struct
import sys
from replay_common import (  # noqa: E402,F401
    CAUSE_READS, DIFF_SEEN, GIVEN_DIFFS, GIVEN_PCSX2, HEAP_OBJECT, HW_HI, HW_LO, KERNEL_END, MOVED_SPAN, NOTED_WORDS,
    STACK_FROM, TIMING_WORDS, _auto_base, _re_match, _re_search, _settings_sig, _watch_lines, _word_in,
    same_but_float_bits, step_done)
from replay_port import port_replay_run, state_lines  # noqa: E402,F401


def pcsx2_reads_beside(args, addr, fn, wf, pcsx2_after, cause_reads, level, heap_same=None):
    """(20/12) --cause with the bench's PCSX2: the loads its read watch logged for the writer (pcs fn..fn+0x1000) in
    the vsync where PCSX2 wrote the word (its value after the frame), up to that store, paired from the store back with
    the port's loads before its write (PS2X_CAUSE): the first pairs whose values differ, with each side's address.
    None when there is no such log; then (level 0) a pass with the read watch is queued, once."""
    wlog = getattr(args, '_pcsx2_watch_log', None)
    p_addr = int(args.cause_twin, 16) if getattr(args, 'cause_twin', None) else addr  # PCSX2's own address of it
    has_reads = False
    seq, cur, found, first_any = [], [], None, None
    if wlog and os.path.isfile(wlog):
        for ln in _watch_lines(wlog):
            m = _re_match(r'frame (\d+) (store|load) 0x([0-9a-f]+) ra 0x[0-9a-f]+ watch 0x[0-9a-f]+ addr 0x([0-9a-f]+) '
                         r'size (\d+) value 0x([0-9a-f]+)((?: [0-9a-f]{8})*)', ln)
            if not m:
                continue
            vs, kind, pc, a, size, v = int(m.group(1)), m.group(2), int(m.group(3), 16), int(m.group(4), 16), \
                int(m.group(5)), int(m.group(6), 16)
            words = [v] + [int(x, 16) for x in m.group(7).split()]
            if kind == 'store' and not fn <= pc < fn + 0x1000:
                continue
            if kind == 'load':
                has_reads = True
                if HW_LO <= a < HW_HI:
                    cur.append((a, size, v, vs))  # (20/12) a hardware register (a timer...): kept, not masked
                    continue
                if size < 4:
                    # (20/12, A003: a byte at 0x8b1f8f read as its whole word 01030000) PCSX2's watch gives the word
                    # holding the load: its own bytes taken
                    v = (v >> (8 * (a & 3))) & ((1 << (8 * size)) - 1)
                cur.append((a & 0x1FFFFFF, size, v, vs))
            elif (a & 0x1FFFFFF) <= (p_addr & 0x1FFFFFF) < (a & 0x1FFFFFF) + max(size, 4):
                # (22/12, 0-cause-reads-4d9948-1303: "no store of 0x4d9948" — the sqc2 logged at its 16-byte start,
                # 0x4d9940) a store of 16 or 8 bytes holding the word: the word's own value taken
                k = ((p_addr & 0x1FFFFFF) - (a & 0x1FFFFFF)) // 4
                v = words[k] if k < len(words) else v
                # (20/12, A046: PCSX2 writes the word's value every frame, the first such store taken was the frame
                # before the one asked, its loads before the watch began) the store of the asked frame by its vsync
                v0 = getattr(args, '_read_vsync0', None)
                if v0 is not None and vs < v0[1] + (wf - v0[0]):
                    cur = []
                    continue
                # (20/12, A001: the first such store at vsync 5213, before the loads' window: none paired) only a store
                # with loads logged before it
                if first_any is None and cur:
                    first_any = (vs, list(cur))
                if found is None and cur and (pcsx2_after is None or v == pcsx2_after):
                    # (20/12, 999994: the last such store taken, frames later) the first store giving the value PCSX2
                    # has after the frame: the one that set it apart
                    found = (vs, list(cur))
                cur = []
    if not has_reads:
        if level == 0 and getattr(args, 'bench_pcsx2', False) and not getattr(args, 'pcsx2_watch_read', None):
            argv = [x for x in sys.argv[1:] if x not in ('--cause-no-auto',)]
            # (21/12, 0-cause-reads-4d9944-1110: one step, then "the start not reached") the chain goes on from it
            for opt in ('--cause-depth', '--pcsx2-trace', '--store-regs', '--cause-reg', '--cause-writer', '--pcsx2-watch-read'):
                while opt in argv:
                    j = argv.index(opt)
                    del argv[j:j + 2]
            argv += ['--pcsx2-watch-read', f'0:2000000:100000-400000@{wf}']
            qname = f'0-cause-reads-{addr:x}-{wf}.cmd'
            qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
            try:
                if not step_done(qdir, qname):
                    with open(os.path.join(qdir, qname), 'w', encoding='utf-8') as fh:
                        fh.write('replay.py ' + ' '.join(argv) + '\n')
                    return [f'CAUSE {level}: the writer 0x{fn:x}\'s loads in PCSX2 asked: queue/{qname} (its read '
                            'watch, set beside the port\'s)']
            except OSError:
                pass
        return None
    if not found and first_any:
        # (22/12, 0-cause-trace-102fd0-1405: the word rewritten by later code in the frame, PCSX2's value at the frame's
        # end not one 0x102fd0 stored) the first store of the frame with its loads set beside the port's
        found = first_any
    if not found:
        return [f'CAUSE {level}: PCSX2\'s loads by 0x{fn:x} logged, but no store of 0x{addr:x} by it in the frame: '
                'not set beside the port\'s']
    vs, pl = found
    # (20/12, A002: the pairs parted at the 9th load, a stack read in PCSX2 beside the port's read of the kernel's 0x24)
    # the kernel's memory and the stack left out on both sides: the BIOS's code and the stacks are not the same calls
    pl = [x for x in pl if KERNEL_END <= x[0] < STACK_FROM or HW_LO <= x[0] < HW_HI]
    ql = []
    # (20/12, A048: PCSX2's loads watched from 0x1b2160's own pcs only, the port's with its callees': the sequences
    # parted at once) the port's loads taken from the same pcs as PCSX2's watch
    pc_lo, pc_hi = 0, 1 << 32
    spec = getattr(args, 'pcsx2_watch_read', None) or ''
    parts = spec.partition('@')[0].split(':')
    if len(parts) > 2 and '-' in parts[2]:
        lo_s, _, hi_s = parts[2].partition('-')
        pc_lo, pc_hi = int(lo_s, 16), int(hi_s, 16)
    for m in (cause_reads or []):
        if m.lastindex and m.lastindex >= 7 and not pc_lo <= int(m.group(7), 16) < pc_hi:
            continue
        # (20/12, 999996: the writer's value computed in its callees, 0x11c... : none of the port's loads its own)
        # every load before the write on both sides, PCSX2's watched over the frame only (--pcsx2-watch-read @FRAME)
        a_q = int(m.group(1), 16)
        if not HW_LO <= a_q < HW_HI:
            a_q &= 0x1FFFFFF
        if KERNEL_END <= a_q < STACK_FROM or HW_LO <= a_q < HW_HI:
            ql.append((a_q, int(m.group(2)), int(m.group(3), 16)))
    out = [f'CAUSE {level}: the writer 0x{fn:x}\'s loads before its store of 0x{addr:x}: PCSX2 {len(pl)} (its vsync '
           f'{vs}), the port {len(ql)}; paired from the store back:']
    diffs = 0
    for k in range(1, min(len(pl), len(ql)) + 1):
        pa, ps, pv, _ = pl[-k]
        qa, qs, qv = ql[-k]
        mask = 0xFFFFFFFF if min(ps, qs) >= 4 else (1 << (8 * min(ps, qs))) - 1
        if ps == qs and (pv & mask) != (qv & mask) and all(0x100000 <= v < 0x2000000 for v in (pv & mask, qv & mask)) \
                and not (heap_same and heap_same(pv & mask, qv & mask)):
            continue  # two pointers (the heaps laid out otherwise): not a difference
        if (pv & mask) != (qv & mask) or ps != qs:
            if diffs == 0 and ps == qs and level == 0 and not getattr(args, 'cause_no_auto_next', False) \
                    and not (HW_LO <= pa < HW_HI or HW_LO <= qa < HW_HI):  # a timer: no writer to look for
                # (20/12) the first value read otherwise: the next step of the tracing, the port's address of it at
                # the same frame (its twin in PCSX2 found again there by the same pairing)
                next_cmd = [x for x in sys.argv[1:]]
                try:
                    i = next_cmd.index('--cause')
                    next_cmd[i + 1] = f'{qa:x}@{wf}'
                except ValueError:
                    next_cmd = None
                if next_cmd:
                    while '--pcsx2-watch-read' in next_cmd:
                        j = next_cmd.index('--pcsx2-watch-read')
                        del next_cmd[j:j + 2]
                    while '--cause-twin' in next_cmd:
                        j = next_cmd.index('--cause-twin')
                        del next_cmd[j:j + 2]
                    next_cmd += ['--pcsx2-watch-read', f'0:2000000:100000-400000@{wf}', '--cause-twin', f'{pa:x}']
                    qname = f'0-cause-next-{qa:x}-{wf}.cmd'
                    qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
                    try:
                        if not step_done(qdir, qname):
                            with open(os.path.join(qdir, qname), 'w', encoding='utf-8') as fh:
                                fh.write('replay.py ' + ' '.join(next_cmd) + '\n')
                            out.append(f'    the next step queued by itself: queue/{qname} (who set the port\'s '
                                       f'0x{qa:x} and PCSX2\'s 0x{pa:x})')
                    except OSError:
                        pass
            diffs += 1
            if diffs <= 12:
                hw = HW_LO <= pa < HW_HI or HW_LO <= qa < HW_HI
                out.append(f'    load -{k}: PCSX2 0x{pa:x} = {pv:08x} / the port 0x{qa:x} = {qv:08x}'
                           + (' (a hardware register: ' + ('the EE\'s timers' if min(pa, qa) < 0x10002000 else
                                                          'the EE\'s hardware') + ', its value the moment it was read: '
                              'a time, not a computation)' if hw else '')
                           + (f' (sizes {ps}/{qs}: the sequences part here)' if ps != qs else '')
                           + (' (the same address)' if pa == qa else ' (another address: its twin)'))
            if ps != qs:
                if k == 1:
                    # (20/12, self-check) parted at the very first load: the two lists are not of the same code, the
                    # pairing tells nothing; said so, not taken as a result
                    out.append('    CHECK: the two sides\' loads part at the first one: not the same code watched, '
                               'this pairing is not a result')
                    args._pairing_invalid = True
                break
    if min(len(pl), len(ql)) == 0:
        out.append('    nothing to pair (one side logged no load before the store)')
    elif diffs == 0:
        out.append(f'    every paired load the same ({min(len(pl), len(ql))}): the function computed another value '
                   'from the same inputs (the place to look: its arithmetic, its rounding)')
    return out


def queue_earlier_cause(args, addr, frame, lines):
    """(20/12, A016: the cause of 0x4ba354 at 3936 asked, PCSX2 apart from the port at 1291 already, its run stopped
    at 1547: nothing to compare at 3936) the earliest difference of the run traced first, by itself, then the cause
    asked again: two requests queued (0-cause-first-..., 0-cause-then-...)."""
    if getattr(args, 'cause_no_auto', False):
        return
    # (20/12, A029: 0x4bc124 noted at 1290 picked before the divergence at 1420, a word the run had gone on with)
    # the order: a difference given from the port, then the divergence, then a noted word
    # (22/12, 0-cause-reads-4d9940-1396: 0x4f2eec at 1393 picked, a word the chain had found a timing) the timing words
    # left out
    first = next((g for g in GIVEN_DIFFS if g[0] < frame and g[1] not in TIMING_WORDS), None)
    diverged = getattr(args, '_diverged', None)
    if first is None and diverged and diverged[1] < frame and getattr(args, '_diverged_words', None):
        first = (diverged[1] - 1, args._diverged_words[0])
    for f, a, _, _ in NOTED_WORDS:  # the words noted on the way (one or two apart, everything else the same)
        if f < frame and first is None:
            first = (f, a)
    if first is None:
        return
    f, a = first
    base = [x for x in sys.argv[1:] if x != '--cause-no-auto']
    # (22/12) a trace step's own options (its trace, its registers, one step) not carried to the steps it queues
    for opt in ('--pcsx2-watch-read', '--cause-twin', '--cause', '--resume-at', '--until', '--pcsx2-trace',
                '--store-regs', '--cause-reg', '--cause-writer', '--cause-depth'):
        while opt in base:
            j = base.index(opt)
            del base[j:j + 2]
    earlier = base + ['--cause', f'{a:x}@{f}', '--resume-at', str(max(0, f - 90)), '--until', str(f + 1)]
    qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
    # (21/12, 0-cause-auto-4bc158-1424: the step at 0x4bc120 done before with the drift tolerated, not made again
    # without it: the chain stopped) the run's own options in the names: the same step with other options made too
    # (21/12, 0-cause-auto-4bc158-1424-withtimer: the step before done without the timer found since, not made
    # again) the timers the bench found by itself in the names too
    found_timers = ''
    for g in glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'games', '*', 'auto_timers.txt')):
        try:
            found_timers += open(g, encoding='utf-8').read()
        except OSError:
            pass
    tag = hashlib.sha1((' '.join(x for x in base if x != '--port-full') + found_timers).encode()).hexdigest()[:6]
    first_name = f'0-cause-first-{a:x}-{f}-{tag}.cmd'
    then_name = f'0-cause-then-{addr:x}-{frame}-{tag}.cmd'
    try:
        if step_done(qdir, first_name):
            return  # traced once already: not queued again
        # (20/12, self-check: partie3 3773, 3736, 3351, 3067, 2749, 2449... each step back to an earlier difference,
        # none concluded) at most 5 steps back waiting: then said, not stepped further
        waiting = [n for n in os.listdir(qdir) if n.startswith('0-cause-then-') and n.endswith('.cmd')
                   and not os.path.exists(os.path.join(qdir, n.replace('.cmd', '.done')))]
        if False and len(waiting) >= 5:  # (21/12, Harry: no limit on the steps, back to the origin)
            lines.append(f'CAUSE: CHECK: {len(waiting)} steps back already waiting ({", ".join(sorted(waiting)[:6])}): the '
                         f'run apart from the port all along (0x{a:x} at {f}); not stepped further back: the differences '
                         'start earlier than any checkpoint window, to look at from the start of that part')
            return
        with open(os.path.join(qdir, first_name), 'w', encoding='utf-8') as fh:
            fh.write('replay.py ' + ' '.join(earlier) + '\n')
        if not step_done(qdir, then_name):
            with open(os.path.join(qdir, then_name), 'w', encoding='utf-8') as fh:
                then_argv = [x for x in sys.argv[1:] if x != '--cause-no-auto']
                for opt in ('--pcsx2-trace', '--store-regs', '--cause-reg', '--cause-writer', '--pcsx2-watch-read', '--cause-depth'):
                    while opt in then_argv:
                        j = then_argv.index(opt)
                        del then_argv[j:j + 2]
                fh.write('replay.py ' + ' '.join(then_argv) + '\n')
        lines.append(f'CAUSE: PCSX2 apart from the port earlier than {frame} (0x{a:x} at {f}): that difference traced '
                     f'first, by itself (queue/{first_name}), then 0x{addr:x} again (queue/{then_name})')
    except OSError:
        pass


def _auto_queue(name, argv, lines, said):
    """(21/12) a follow-up request queued by the bench itself (not again once done)."""
    qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
    if '--port-follow' in sys.argv:
        # (29/12, A744: "0-cause-when-0-1" queued from a follow ran the follow again, its options not read) the old
        # circuit's next steps are not requests of the follow: said, not queued, until the follow takes them
        lines.append(f'AUTO: next step not queued (the follow does not take it yet): {said}')
        return False
    # (23/12, 0x46e894, 0x473e10... read apart by the vsync handler 0x12e1c0 at 1197, then 1194, then 1193: the same
    # words followed a few frames back per step, 15 minutes a frame) a word's step already made a few frames later:
    # its history looked at instead (--cause-history: memories every 30 frames from the start, the first apart)
    m_ = _re_match(r'0-cause-(auto|when|reads)-([0-9a-f]+)-(\d+)\.cmd$', name)
    if m_ and not any(x.startswith('--cause-history') for x in argv):
        w_, f_ = m_.group(2), int(m_.group(3))
        later = [f_ + k for k in range(1, 12) for kind in ('auto', 'when', 'reads')
                 if step_done(qdir, f'0-cause-{kind}-{w_}-{f_ + k}.cmd')]
        if later:
            lines.append(f'AUTO: 0x{w_} already followed at {min(later)}: not a frame back again (a crawl)')
            return _auto_queue(f'0-cause-history-{w_}.cmd',
                               _auto_base(drop=('--cause-history', '--dumps', '--resume-at', '--cause-when')) +
                               ['--cause-history', f'{w_}@{f_}'], lines,
                               f'0x{w_}: where it went apart, looked for over the whole run')
    try:
        if step_done(qdir, name, argv) or os.path.exists(os.path.join(qdir, name)):
            return False
        with open(os.path.join(qdir, name), 'w', encoding='utf-8') as fh:
            fh.write('replay.py ' + ' '.join(argv) + '\n')
        with open(os.path.join(qdir, name.replace('.cmd', '.sig')), 'w', encoding='utf-8') as fh:
            fh.write(_settings_sig(argv))
        lines.append(f'AUTO: {said} (queue/{name})')
        return True
    except OSError:
        return False


def cause_history(args, lines, pcsx2_run, port_run):
    """(23/12) --cause-history ADDR@FRAME: the word in PCSX2's and the port's memories every 30 frames; the first memory
    it is apart in (after one it was the same in), and its cause looked for in the 30 frames before (--cause)."""
    a_s, _, f_s = args.cause_history.partition('@')
    a4 = int(a_s, 16) & ~3
    seen, first, last_same = [], None, None
    for d in getattr(args, '_history_frames', []):
        try:
            with open(os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{d}.bin'), 'rb') as fh:
                fh.seek(a4)
                pv = int.from_bytes(fh.read(4), 'little')
            with open(os.path.join(port_run, 'ram', f'ram_{d - 1}.bin'), 'rb') as fh:
                fh.seek(a4)
                qv = int.from_bytes(fh.read(4), 'little')
        except OSError:
            continue
        seen.append(f'{d}:{pv:x}/{qv:x}')
        if pv == qv:
            last_same, first = d, None
        elif first is None:
            first = d
    lines.append(f'HISTORY: 0x{a4:x} (PCSX2/port) ' + ' '.join(seen[-40:]))
    if first is None:
        lines.append(f'HISTORY: 0x{a4:x} the same in the last memory: nothing to follow')
        return
    lines.append(f'HISTORY: 0x{a4:x} apart from the memory of {first} on (the same at '
                 + (f'{last_same})' if last_same else 'none before: apart since the first memory)'))
    if not getattr(args, 'cause_no_auto', False):
        _auto_queue(f'0-cause-first-{a4:x}-{first}.cmd',
                    [x for x in _auto_base(drop=('--cause-history', '--dumps', '--resume-at')) if x != '--no-keep-going'] +
                    ['--cause', f'{a4:x}@{first}', '--cause-window', str(30 if last_same else first),
                     '--until', str(first + 1)], lines,
                    f'0x{a4:x}: its cause in the frames before {first}'
                    + ('' if last_same else ' (apart since the first memory: from the boot)'))


def cause_when(args, game, script_path, lines, pcsx2_run, port_run):
    """(23/12) --cause-when ADDR@FRAME: a word apart only by a timing (PCSX2 0 or a neighbour frame's value). The port's
    stores of the word (PS2X_WRITE_WATCH, from the resume point to FRAME) and PCSX2's (its write watch, the whole run):
    the frame the port wrote the value it has at FRAME, the vsync PCSX2 wrote the same value, the shift. The port's
    writer at that frame is then followed (--cause-writer: the words it read already apart, its operations): what made
    it run then, or compute that value then."""
    a_s, _, f_s = args.cause_when.partition('@')
    addr, frame = int(a_s, 16), int(f_s)
    a4 = addr & ~3
    v_at = (getattr(args, '_vsync_at', None) or {}).get(frame)
    try:
        q_mem = open(os.path.join(port_run, 'ram', f'ram_{frame - 1}.bin'), 'rb').read()
        p_mem = open(os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{frame}.bin'), 'rb').read()
    except OSError as e:
        lines.append(f'WHEN: CHECK: a memory missing ({e}): nothing concluded')
        return
    qv = int.from_bytes(q_mem[a4:a4 + 4], 'little')
    pv = int.from_bytes(p_mem[a4:a4 + 4], 'little')
    lines.append(f'WHEN: 0x{a4:x} at the port\'s frame {frame} (PCSX2\'s vsync {v_at}): PCSX2 {pv:08x}, the port {qv:08x}')
    # PCSX2's stores (vsync, pc, ra, the word's value)
    mine = []
    wlog = getattr(args, '_pcsx2_watch_log', None)
    if wlog and os.path.isfile(wlog):
        for ln in _watch_lines(wlog):
            m = _re_match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x([0-9a-f]+) watch 0x[0-9a-f]+ addr 0x([0-9a-f]+) size '
                         r'(\d+) value 0x([0-9a-f]+)((?: [0-9a-f]{8})*)', ln)
            if m and int(m.group(4), 16) <= a4 < int(m.group(4), 16) + int(m.group(5)):
                ws = [int(m.group(6), 16)] + [int(x, 16) for x in m.group(7).split()]
                k = (a4 - int(m.group(4), 16)) // 4
                if k < len(ws):
                    mine.append((int(m.group(1)), int(m.group(2), 16), int(m.group(3), 16), ws[k]))
    # the port's stores (frame, function, from, value)
    saved = list(getattr(args, 'port_env', None) or [])
    port_st = []
    try:
        args.port_env = saved + [f'PS2X_WRITE_WATCH={a4:x}:4']
        run_w, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-when')
    except (SystemExit, OSError) as e:
        lines.append(f'WHEN: CHECK: the port\'s watched pass failed ({str(e)[:120]})')
        return
    finally:
        args.port_env = saved
    plog = os.path.join(run_w, 'port.log')
    if os.path.isfile(plog):
        for ln in open(plog, errors='replace'):
            m = _re_search(r'\[bench\] write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function 0x([0-9a-f]+) '
                          r'from 0x([0-9a-f]+) frame (\d+)', ln)
            if m and int(m.group(1), 16) <= a4 < int(m.group(1), 16) + max(4, int(m.group(2))) and int(m.group(6)) <= frame:
                port_st.append((int(m.group(6)), int(m.group(4), 16), int(m.group(5), 16),
                                _word_in(int(m.group(3), 16), 2 * min(8, int(m.group(2))), a4 - int(m.group(1), 16))))
    lines.append(f'WHEN: stores of 0x{a4:x}: PCSX2 {len(mine)} (the whole run), the port {len(port_st)} (its pass up to '
                 f'{frame})')
    # (28/12, the films' end: which code set the state word, when) each side's changes of value, the first 40
    for side, st in (('PCSX2', mine), ('the port', port_st)):
        ch, last_v = [], None
        for x in st:
            if x[3] is not None and x[3] != last_v:
                ch.append(x)
                last_v = x[3]
        if ch:
            lines.append(f'WHEN: {side}\'s changes of 0x{a4:x} ({len(ch)}): ' + ', '.join(
                (f'{x[3]:x} at vsync {x[0]} (pc 0x{x[1]:x}, ra 0x{x[2]:x})' if side == 'PCSX2' else
                 f'{x[3]:x} at frame {x[0]} (function 0x{x[1]:x}, from 0x{x[2]:x})') for x in ch[:40]))
    # (28/12, Harry: "la remontée ne peut pas servir à rendre le banc stable ?") the bench's own checks before any
    # conclusion: a word the port counts up by one (a counter) seen in PCSX2 jumping values, or PCSX2's history not
    # reaching back to the boot, says the history is incomplete (A631/A633: 0x16 then 0x1e, a resumed run): no conclusion
    # drawn from it; the test made again from the boot, once
    def _changes(st):
        out, last = [], None
        for x in st:
            if x[3] is not None and x[3] != last:
                out.append(x[3])
                last = x[3]
        return out
    ch_port, ch_pcsx2 = _changes(port_st), _changes(mine)
    counter = len(ch_port) >= 4 and all((b - a) & 0xFFFFFFFF == 1 for a, b in zip(ch_port, ch_port[1:]))
    jumps = [(a, b) for a, b in zip(ch_pcsx2, ch_pcsx2[1:]) if counter and a != 0 and (b - a) & 0xFFFFFFFF > 1]
    if jumps:
        lines.append(f'BENCH CHECK: 0x{a4:x} counts up by one in the port, PCSX2\'s history jumps '
                     + ', '.join(f'{a:x} to {b:x}' for a, b in jumps[:4])
                     + ': stores missing from PCSX2\'s watch, this history not used')
        if not getattr(args, 'cause_recheck', False) and not getattr(args, 'cause_no_auto', False):
            _auto_queue(f'0-cause-recheck-{a4:x}-{frame}.cmd',
                        _auto_base(drop=('--resume-at',)) + ['--cause-when', f'{a4:x}@{frame}', '--until',
                                                             str(getattr(args, 'until', None) or frame + 2),
                                                             '--full', '--cause-recheck'], lines,
                        f'0x{a4:x}\'s history again from the boot (a check of the bench)')
        else:
            lines.append('BENCH CHECK: already made again from the boot: the watch itself to look at (PINE watch, '
                         'its log), no conclusion drawn')
        return
    last_q =next((x for x in reversed(port_st) if x[3] == qv), None)
    if last_q is None:
        lines.append(f'WHEN: the port\'s value {qv:08x} not stored in its pass (written before its resume point, or by '
                     f'a copy the watch does not see)')
        if getattr(args, 'resume_at', None) and not getattr(args, 'port_full', False) \
                and not getattr(args, 'cause_no_auto', False):
            _auto_queue(f'0-cause-when-full-{a4:x}-{frame}.cmd',
                        _auto_base(drop=('--cause-when', '--dumps', '--resume-at')) +
                        ['--cause-when', f'{a4:x}@{frame}', '--port-full'], lines,
                        f'0x{a4:x}\'s stores looked for from the boot')
        return
    # the first store of a run of stores leaving that value (the moment it was set, not a store of the same value again)
    i_q = port_st.index(last_q)
    while i_q > 0 and port_st[i_q - 1][3] == qv:
        i_q -= 1
    fq, fn_q, from_q = port_st[i_q][0], port_st[i_q][1], port_st[i_q][2]
    lines.append(f'WHEN: the port set {qv:08x} at its frame {fq} (function 0x{fn_q:x}, from 0x{from_q:x})')
    same_p = [x for x in mine if x[3] == qv]
    if v_at is not None and same_p:
        # (23/12, 13h-18h: 0x4750f8, 0x474c24... set by the port at 1383, by PCSX2 a vsync later, the writer followed at
        # 1383, then 1382, then 1381: the chain walking the same one-frame shift back a frame per step) the shift over
        # the word's whole history in the pass: each change of value on the port's side set beside PCSX2's same change,
        # the first change of the run of changes shifted alike: where the shift began, the writer followed there
        def changes(st):
            out, last = [], None
            for x in st:
                if x[3] is not None and x[3] != last:
                    out.append((x[0], x[3], x[1]))
                    last = x[3]
            return out
        ch_q = changes(port_st)
        ch_p = changes(mine)
        shifts = []
        for fq_, val_, fn_ in ch_q:
            vq_ = v_at - (frame - fq_)
            cand = [vp for vp, vv, _ in ch_p if vv == val_ and abs(vp - vq_) <= 60]
            # (23/12, 0-cause-when-4750ec-1338: "+0" while PCSX2 still had 0 at the frame) a port store logged at its
            # frame F is in the memory compared at F; PCSX2's logged at vsync V is in the one dumped at V + 1 (dumped
            # at the vsync's start): the shift counted so, in frames
            shifts.append((fq_, fn_, min(cand, key=lambda vp: abs(vp - vq_)) + 1 - vq_ if cand else None))
        if shifts and shifts[-1][2]:
            # (23/12, 0x4750f8 at 1384 +2, 0x4750ec at 1338 +1: the shift not constant, a cycle) the run of changes
            # shifted at all, back to the last one in step (0) or not found
            k_ = len(shifts) - 1
            while k_ > 0 and shifts[k_ - 1][2]:
                k_ -= 1
            f_start, fn_start, sh_ = shifts[k_]
            before_ = shifts[k_ - 1] if k_ > 0 else None
            lines.append(f'WHEN: the word\'s changes of value: {len(shifts)} in the port\'s pass; the last '
                         f'{len(shifts) - k_} shifted (' + ' '.join(f'{x[2]:+d}' for x in shifts[k_:][-12:])
                         + f' frame(s), the last ones), from the port\'s frame {f_start} '
                         f'(function 0x{fn_start:x})' + (f'; the change before it at {before_[0]}: '
                         + ('not found in PCSX2' if before_[2] is None else f'{before_[2]:+d}') if before_ else
                         '; none before it in the pass'))
            if k_ == 0 and getattr(args, 'resume_at', None) and not getattr(args, 'port_full', False) \
                    and not getattr(args, 'cause_no_auto', False):
                _auto_queue(f'0-cause-when-full-{a4:x}-{frame}.cmd',
                            _auto_base(drop=('--cause-when', '--dumps', '--resume-at')) +
                            ['--cause-when', f'{a4:x}@{frame}', '--port-full'], lines,
                            f'0x{a4:x}: shifted since the pass\'s start, its history looked for from the boot')
                return
            fq, fn_q = f_start, fn_start
        v_q = v_at - (frame - fq)
        near = min(same_p, key=lambda x: abs(x[0] - v_q))
        lines.append(f'WHEN: PCSX2 stored the same value at its vsync {near[0]} (pc 0x{near[1]:x}, ra 0x{near[2]:x}), '
                     f'in its memory from the vsync {near[0] + 1}; the port\'s store at {fq} in its memory compared at '
                     f'{fq} (vsync {v_q}): {near[0] + 1 - v_q:+d} frame(s)')
    else:
        lines.append(f'WHEN: PCSX2 never stored {qv:08x} there in the whole run: a value of its own, not only a timing')
    if not getattr(args, 'cause_no_auto', False):
        base = _auto_base(drop=('--cause-when', '--trace-fn', '--dumps', '--cause-writer', '--spr-writes', '--resume-at'))
        _auto_queue(f'0-cause-writer-{fn_q:x}-{fq}.cmd',
                    base + ['--cause-writer', f'{fn_q:x}@{fq}', '--cause-word', f'{a4:x}', '--trace-fn', f'{fn_q:x}-{fn_q + 0x400:x}@{fq}',
                            '--pcsx2-trace', f'{fn_q:x}-{fn_q + 0x400:x}@{fq}', '--dumps',
                            f'{fq - 1},{fq},{fq + 1}', '--until', str(fq + 1), '--resume-at', str(max(0, fq - 90))],
                    lines, f'the port\'s writer 0x{fn_q:x} of 0x{a4:x} at {fq}: the words it read apart, its operations')


def spr_writes(args, game, script_path, lines, pcsx2_run, port_run):
    """(21/12) --spr-writes ADDR@FRAME: the stores of a scratchpad word during the port's frame FRAME, PCSX2's (its
    write watch, at its own frame number for that port's frame) and the port's (PS2X_WRITE_WATCH, its port.log), in
    order; the first store apart is the computation to look at: its function in the port, its pc in PCSX2. The
    scratchpad is a work area rewritten many times a frame: its memory at a frame's end tells nothing, its stores do."""
    a_s, _, f_s = args.spr_writes.partition('@')
    addr, frame = int(a_s, 16), int(f_s)
    their = None
    for ln in lines:
        m = _re_search(r"PCSX2's memory at the port's frame (\d+) \(its (\d+)\)", ln)
        if m and int(m.group(1)) == frame:
            their = int(m.group(2))
    wlog = getattr(args, '_pcsx2_watch_log', None)
    mine_st, port_st = [], []
    # (23/12, A209: the stores taken at "frame 1812", the game's frame word at the dump, while the watch log counts
    # PCSX2's vsyncs (1907-1915 there): the stores of another moment set beside the port's) the frame's vsync: the one
    # the reader's loads were found at (its read watch), else the one counted at the dump
    vs_ = getattr(args, '_spr_vsync', None) or (getattr(args, '_vsync_at', None) or {}).get(frame)
    by_vs = collections.defaultdict(list)
    if wlog and os.path.isfile(wlog) and vs_ is not None:
        for ln in _watch_lines(wlog):
            m = _re_match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x([0-9a-f]+) watch 0x[0-9a-f]+ addr 0x([0-9a-f]+) size '
                         r'(\d+) value 0x([0-9a-f]+)((?: [0-9a-f]{8})*)', ln)
            if m and int(m.group(4), 16) <= addr < int(m.group(4), 16) + int(m.group(5)):
                # a 128-bit store logs its words low first ("0xw0 w1 w2 w3"): the watched word by its offset
                ws = [int(m.group(6), 16)] + [int(x, 16) for x in m.group(7).split()]
                off = addr - int(m.group(4), 16)
                w_ = ws[off // 4] if len(ws) > 1 and off // 4 < len(ws) else \
                    _word_in(int(m.group(6), 16), len(m.group(6)), off)
                by_vs[int(m.group(1))].append((int(m.group(2), 16), int(m.group(3), 16), w_ if len(ws) > 1 else
                                               int(m.group(6), 16), w_))
        mine_st = by_vs.get(vs_, [])
    their = vs_
    saved = list(getattr(args, 'port_env', None) or [])
    try:
        args.port_env = saved + [f'PS2X_WRITE_WATCH={addr:x}:4']
        port_run, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-spr',
                                      state_before=frame)  # (M2c point 4) its stores during frame FRAME only
    except (SystemExit, OSError) as e:
        lines.append(f'SPR: the port\'s watched pass failed ({str(e)[:120]})')
        return
    finally:
        args.port_env = saved
    plog = os.path.join(port_run, 'port.log')
    if os.path.isfile(plog):
        for ln in open(plog, errors='replace'):
            m = _re_search(r'\[bench\] write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function 0x([0-9a-f]+) '
                          r'from 0x([0-9a-f]+) frame (\d+)', ln)
            if m and int(m.group(6)) == frame and int(m.group(1), 16) <= addr < int(m.group(1), 16) + max(4, int(m.group(2))):
                port_st.append((int(m.group(4), 16), int(m.group(5), 16), int(m.group(3), 16),
                                _word_in(int(m.group(3), 16), 2 * min(8, int(m.group(2))), addr - int(m.group(1), 16))))
    lines.append(f'SPR: 0x{addr:x} at the port\'s frame {frame} (PCSX2\'s {their}): {len(mine_st)} store(s) in PCSX2, '
                 f'{len(port_st)} in the port')
    if port_st and mine_st:
        # (22/12, 0-cause-spr-700021a0-1356: 32 stores in PCSX2, 14 in the port, the scratchpad shared by other
        # functions on one side's count) PCSX2's stores kept to those inside the port's writers of the word (a pc from
        # the function's start up to 0x2000 past it), the same code on both sides set side by side
        fns = sorted({x[0] for x in port_st})
        kept = [m for m in mine_st if any(fn <= m[0] < fn + 0x2000 for fn in fns)]
        if kept and len(kept) != len(mine_st):
            lines.append(f'SPR: PCSX2\'s stores by the port\'s writers ({", ".join(f"0x{fn:x}" for fn in fns)}): '
                         f'{len(kept)} of {len(mine_st)}')
            mine_st = kept
    if their is None or not mine_st or not port_st:
        lines.append('SPR: CHECK: the stores of one side missing (its watch or its frame not found): nothing concluded')
        return
    # (21/12) the scratchpad reused by several functions a frame, each side's stores not one for one: the two
    # sequences of values set side by side (longest common run), the first values replaced named with their writers
    import difflib
    sm = difflib.SequenceMatcher(None, [x[2] for x in mine_st], [x[2] for x in port_st], autojunk=False)
    same = sum(b.size for b in sm.get_matching_blocks())
    told = 0
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal' or told >= 4:
            continue
        told += 1
        pm = mine_st[i1] if i1 < i2 else None
        pp = port_st[j1] if j1 < j2 else None
        lines.append('SPR: stores apart (' + tag + '): '
                     + (f'PCSX2 {pm[2]:08x} (pc 0x{pm[0]:x}, ra 0x{pm[1]:x})' if pm else 'PCSX2 none')
                     + ', ' + (f'the port {pp[2]:08x} (function 0x{pp[0]:x})' if pp else 'the port none')
                     + f' (store {i1 + 1} of {len(mine_st)} / {j1 + 1} of {len(port_st)})')
    lines.append(f'SPR: {same} store(s) the same on both sides in order' + ('' if told else ': none apart'))
    lines.append('SPR: PCSX2 ' + ' '.join(f'{x[2]:08x}' for x in mine_st[:12]))
    lines.append('SPR: port  ' + ' '.join(f'{x[2]:08x}' for x in port_st[:12]))
    # (22/12, 0-cause-spr-700021a0-1389: 0x1c56ac stored 3abaa9c0 in the port, 3ab7d8c0 in PCSX2, and the chain
    # stopped there) the writer of the first value apart followed: the words it read in that frame already apart
    # (--trace-fn in the port), its operations checked (--pcsx2-trace, ARITH), each word apart followed as any word
    # (23/12, 0-cause-spr-700004e0-1389: the port's first stores [0 20000000] set beside PCSX2's 3da3f275 by another
    # function, 0x10d588 followed instead of 0x102fa0) the first pair apart stored by the same function on both sides
    # (PCSX2's pc inside the port's writer)
    writer = None
    if getattr(args, 'spr_value', None):
        # (23/12, 0-cause-spr-700000c4-981: 0x1c56ac loaded 3f375b57 / 3f3781a2, the stores set side by side by their
        # order were heap pointers of another use of the word) the store that left the value loaded, on each side
        pv_s, _, qv_s = args.spr_value.partition(':')
        pv, qv = int(pv_s, 16), int(qv_s, 16)
        pm_ = next((x for x in reversed(mine_st) if x[3] == pv), None)
        pp_ = next((x for x in reversed(port_st) if x[3] == qv), None)
        seen_q = sorted(v for v, st in by_vs.items() if any(x[3] == qv for x in st))
        if seen_q and not any(x[3] == qv for x in mine_st):
            # (23/12, A209: the port's 3f3781a2 stored by PCSX2 33 vsyncs later) the port's value in PCSX2 at another
            # moment: the same computation at another time (a timing), said with the shift
            near = min(seen_q, key=lambda v: abs(v - vs_))
            lines.append(f'SPR: the port\'s value {qv:08x} stored by PCSX2 at its vsync {near} ({near - vs_:+d} from '
                         f'{vs_}): the same value at another moment')
        lines.append(f'SPR: the store of the value loaded ({pv:08x} / {qv:08x}): '
                     + (f'PCSX2 pc 0x{pm_[0]:x} (ra 0x{pm_[1]:x})' if pm_ else 'PCSX2 none') + ', '
                     + (f'the port function 0x{pp_[0]:x} (from 0x{pp_[1]:x})' if pp_ else 'the port none'))
        if pm_ and pp_ and pp_[0] <= pm_[0] < pp_[0] + 0x2000:
            writer = pp_[0]
        else:
            lines.append('SPR: CHECK: the store of the value loaded not found on both sides by the same function: '
                         'not followed')
            return
    for tag, i1, i2, j1, j2 in (sm.get_opcodes() if writer is None else []):
        if tag != 'replace':
            continue
        for k in range(min(i2 - i1, j2 - j1)):
            pm_, pp_ = mine_st[i1 + k], port_st[j1 + k]
            if pp_[0] <= pm_[0] < pp_[0] + 0x400 and pm_[2] != pp_[2]:
                writer = pp_[0]
                lines.append(f'SPR: the first value apart by the same function: PCSX2 {pm_[2]:08x} / the port '
                             f'{pp_[2]:08x} (0x{writer:x})')
                break
        if writer is not None:
            break
    if writer is None:
        writer = next((port_st[j1][0] for tag, i1, i2, j1, j2 in sm.get_opcodes() if tag == 'insert' and j1 < j2), None)
    if writer is not None and not getattr(args, 'cause_no_auto', False):
        base = _auto_base(drop=('--spr-writes', '--trace-fn', '--dumps', '--cause-writer'))
        _auto_queue(f'0-cause-writer-{writer:x}-{frame}.cmd',
                    base + ['--cause-writer', f'{writer:x}@{frame}', '--trace-fn', f'{writer:x}-{writer + 0x400:x}@{frame}',
                            '--pcsx2-trace', f'{writer:x}-{writer + 0x400:x}@{frame}',
                            # (22/12) its scratchpad loads in PCSX2 (the port's: its read watch)
                            '--pcsx2-watch-read', f'70000000:4000:{writer:x}-{writer + 0x400:x}@{frame}', '--dumps',
                            # (23/12, 0-cause-writer-1c56ac-981: "ram_980.bin missing": --trace-fn reads the port's
                            # memory at the end of the frame before)
                            f'{frame - 1},{frame},{frame + 1}', '--until', str(frame + 1)], lines,
                    f'the scratchpad\'s writer 0x{writer:x} at {frame}: the words it read apart, its operations')


def store_regs(args, game, script_path, lines, pcsx2_run, port_run):
    """(21/12) --store-regs ADDR@FRAME:FN-END: the float registers at each store of a word during the port's frame
    FRAME, PCSX2's (its instruction trace of FN-END: a store's line logs the registers before it runs) and the port's
    (PS2X_WRITE_WATCH with PS2X_WRITE_WATCH_REGS=1: the engine's float registers and accumulator at the write), the
    stores set side by side by their values; at the first store apart, the registers apart named. A value computed
    from other inputs shows them there: the inputs the memory never held (passed in registers)."""
    a_s, _, rest = args.store_regs.partition('@')
    f_s, _, _r = rest.partition(':')
    addr, frame = int(a_s, 16), int(f_s)
    tpath = (getattr(args, '_trace_state', None) or {}).get('path')
    mine, jumps, jr_ra, codes = [], [], set(), {}

    def is_jump(c):
        o = c >> 26
        return (o in (2, 3, 4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17) or (o == 0 and c & 0x3f in (8, 9))
                or (o == 1 and (c >> 16) & 0x1f in (0, 1, 2, 3, 0x10, 0x11, 0x12, 0x13))
                or (o in (0x11, 0x12) and (c >> 21) & 31 == 8))
    if tpath and os.path.isfile(tpath):
        rx = re.compile(r'f (\d+) pc ([0-9a-f]{8}) code ([0-9a-f]{8}) rs ([0-9a-f]{16}) rt ([0-9a-f]{16}) acc '
                        r'([0-9a-f]{8}) fpr((?: [0-9a-f]{8}){32})')
        for ln in open(tpath, errors='replace'):
            m = rx.match(ln)
            if not m:
                continue
            code = int(m.group(3), 16)
            op = code >> 26
            fpr = [int(x, 16) for x in m.group(7).split()]
            codes[int(m.group(2), 16)] = code
            if is_jump(code):
                # (22/12, A165: 0x4d9940 stored by an sqc2 in jr's delay slot at 0x102ff8, a line PCSX2's trace never
                # logs) the jump's line: the registers just before its delay slot runs
                jumps.append((int(m.group(1)), int(m.group(2), 16), int(m.group(6), 16), fpr))
                if code == 0x03e00008:
                    jr_ra.add(int(m.group(2), 16))
            if op not in (0x39, 0x2b, 0x3e, 0x1f, 0x3f):  # swc1, sw, sqc2, sq, sd
                continue
            imm = code & 0xFFFF
            ea = (int(m.group(4), 16) + (imm - 0x10000 if imm & 0x8000 else imm)) & 0xFFFFFFFF
            size = {0x3e: 16, 0x1f: 16, 0x3f: 8}.get(op, 4)
            if not (ea & 0x1FFFFFFF <= addr & 0x1FFFFFFF < (ea & 0x1FFFFFFF) + size):
                continue
            ft = (code >> 16) & 31
            off = (addr - ea) & (size - 1)
            if op == 0x39:
                val = fpr[ft]
            elif op == 0x3e:
                # the VU0 register stored: the trace's vu0 part names the instruction's fields fd, fs, ft (ft last)
                vu = re.findall(r'vf(\d+) ([0-9a-f]{32})', ln.split(' vu0 ', 1)[1]) if ' vu0 ' in ln else []
                h = vu[2][1] if len(vu) >= 3 else None
                val = int(h[24 - off * 2:32 - off * 2], 16) if h else None
            else:
                val = (int(m.group(5), 16) >> (8 * off if op != 0x2b else 0)) & 0xFFFFFFFF
            mine.append((int(m.group(1)), int(m.group(2), 16), val, int(m.group(6), 16), fpr))
    saved = list(getattr(args, 'port_env', None) or [])
    port_st = []
    try:
        args.port_env = saved + [f'PS2X_WRITE_WATCH={addr:x}:4', 'PS2X_WRITE_WATCH_REGS=1']
        run_r, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-regs',
                                   state_before=frame)  # (M2c point 4) its stores during frame FRAME only
    except (SystemExit, OSError) as e:
        lines.append(f'REGS: the port\'s watched pass failed ({str(e)[:120]})')
        return
    finally:
        args.port_env = saved
    plog = os.path.join(run_r, 'port.log')
    regs_seen = False
    if os.path.isfile(plog):
        last = None
        for ln in open(plog, errors='replace'):
            m = _re_search(r'\[bench\] write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function 0x([0-9a-f]+) '
                          r'from 0x([0-9a-f]+) frame (\d+)', ln)
            if m:
                last = None
                if frame - 2 <= int(m.group(6)) <= frame + 1 and int(m.group(1), 16) == addr:
                    last = [int(m.group(6)), int(m.group(4), 16), int(m.group(3), 16) & 0xFFFFFFFF, None, None,
                            int(m.group(5), 16)]
                    port_st.append(last)
                continue
            r = _re_search(r'\[bench\] write regs acc ([0-9a-f]{8}) fpr((?: [0-9a-f]{8}){32})', ln)
            if r:
                regs_seen = True
                if last is not None:
                    last[3], last[4] = int(r.group(1), 16), [int(x, 16) for x in r.group(2).split()]
                last = None
    lines.append(f'REGS: 0x{addr:x} around the port\'s frame {frame}: {len(mine)} store(s) in PCSX2\'s trace, '
                 f'{len(port_st)} in the port')
    if not regs_seen:
        lines.append('REGS: CHECK: the port logged no registers (a port built before PS2X_WRITE_WATCH_REGS: build.py)')
        return
    if not mine and port_st and jumps:
        # (22/12, A165) no store of the word in PCSX2's trace (a store in a jump's delay slot): the port's store at the
        # frame set beside the jump line of PCSX2 whose registers are the nearest (most registers the same): a call
        # of the same code with the same inputs but the ones apart
        pp = next((x for x in reversed(port_st) if x[0] == frame and x[4] is not None), None)
        if pp is not None:
            # the writer's own jumps: from its first instruction to its first jr ra
            ends = sorted(pc for _, pc, _, _ in jumps if pc >= pp[1] and pc in jr_ra)
            own = [j for j in jumps if pp[1] <= j[1] <= (ends[0] if ends else pp[1] + 0x400)] or jumps
            jumps = own
            best = max(jumps, key=lambda j: sum(a == b for a, b in zip(j[3], pp[4])) + (j[2] == pp[3]))
            n_same = sum(a == b for a, b in zip(best[3], pp[4]))
            # (22/12, 0-cause-trace-102fd0-1405: f16 "apart", a register 0x102fd0 never reads: another call's leftover)
            # only the writer's inputs compared: the float registers its code reads and never writes (still the
            # values passed in at its jump), and the accumulator if it reads it first
            ins = writer_inputs(codes, pp[1], ends[0] if ends else pp[1] + 0x400)
            apart = [f'f{k} {best[3][k]:08x}/{pp[4][k]:08x}' for k in sorted(ins['f']) if best[3][k] != pp[4][k]]
            if ins['acc'] and best[2] != pp[3]:
                apart.insert(0, f'acc {best[2]:08x}/{pp[3]:08x}')
            lines.append(f'REGS: the float inputs of 0x{pp[1]:x} (read, never written by it): '
                         + (', '.join(f'f{k}' for k in sorted(ins['f'])) + (', acc' if ins['acc'] else '') or 'none'))
            lines.append(f'REGS: no store of 0x{addr:x} in PCSX2\'s trace (a jump\'s delay slot, never logged): the '
                         f'port\'s store at {frame} ({pp[2]:08x}) set beside the nearest of PCSX2\'s {len(jumps)} jump '
                         f'line(s) (pc 0x{best[1]:x}, its frame {best[0]}: {n_same} of 32 float registers the same)')
            lines.append('REGS: registers apart (PCSX2/the port): ' + (', '.join(apart) if apart else 'none'))
            lines.append('REGS: PCSX2 fpr ' + ' '.join(f'{x:08x}' for x in best[3]))
            lines.append('REGS: port  fpr ' + ' '.join(f'{x:08x}' for x in pp[4]))
            if apart:
                # (22/12, 0-cause-trace-102fd0-1303: f12 0.6 / 0.3, two calls of the same function set side by side)
                # the nearest line is a guess: nothing followed from it (PCSX2 from 20302f5 logs the delay slot's store)
                lines.append('REGS: CHECK: the call set beside the port\'s by its registers only (a guess, the store not '
                             'in PCSX2\'s trace: a PCSX2 of the bench before 20302f5): not followed')
            return
    if not mine or not port_st:
        lines.append('REGS: CHECK: the stores of one side missing: nothing concluded')
        return
    import difflib
    sm = difflib.SequenceMatcher(None, [m_[2] for m_ in mine], [p_[2] for p_ in port_st], autojunk=False)
    told = 0
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != 'replace' or told >= 3:
            continue
        told += 1
        pm, pp = mine[i1], port_st[j1]
        lines.append(f'REGS: store apart: PCSX2 {pm[2]:08x} (pc 0x{pm[1]:x}, its frame {pm[0]}), the port '
                     f'{pp[2]:08x} (function 0x{pp[1]:x}, frame {pp[0]})')
        if pp[4] is None:
            continue
        apart = [f'f{k} {pm[4][k]:08x}/{pp[4][k]:08x}' for k in range(32) if pm[4][k] != pp[4][k]]
        if pm[3] != pp[3]:
            apart.insert(0, f'acc {pm[3]:08x}/{pp[3]:08x}')
        lines.append('REGS: registers apart (PCSX2/the port): ' + (', '.join(apart) if apart else 'none'))
        ins = writer_inputs(codes, pp[1], min([pc for pc in jr_ra if pc >= pp[1]] or [pp[1] + 0x400]))
        inputs_apart = [x for x in apart if x.split()[0] in {f'f{k}' for k in ins['f']}
                        or (x.startswith('acc') and ins['acc'])]
        lines.append('REGS: of them the inputs of 0x%x (read, never written by it): %s'
                     % (pp[1], ', '.join(inputs_apart) or 'none'))
        if inputs_apart and not getattr(args, '_regs_apart', None):
            args._regs_apart = ([x.split()[0] for x in inputs_apart], pp[5], pp[0], pp[1])
        lines.append('REGS: PCSX2 fpr ' + ' '.join(f'{x:08x}' for x in pm[4]))
        lines.append('REGS: port  fpr ' + ' '.join(f'{x:08x}' for x in pp[4]))
    if not told:
        lines.append('REGS: the stores the same on both sides in order: none apart in this window')


def writer_inputs(codes, lo, hi):
    """(22/12) the float registers a function's code (its traced instructions, lo..hi) reads before it writes them, in
    the order of its code, and never writes: its inputs passed in registers; and whether it reads the FPU accumulator
    first (madd, msub, madda, msuba before any adda/suba/mula)."""
    reads, writes, acc_read, acc_written = set(), set(), False, False
    for pc in sorted(c for c in codes if lo <= c <= hi):
        c = codes[pc]
        op, fmt = c >> 26, (c >> 21) & 31
        fs, ft, fd, fn = (c >> 11) & 31, (c >> 16) & 31, (c >> 6) & 31, c & 63
        r, w = [], []
        if op == 0x11 and fmt == 0:  # mfc1
            r = [fs]
        elif op == 0x11 and fmt == 4:  # mtc1
            w = [fs]
        elif op == 0x31:  # lwc1
            w = [ft]
        elif op == 0x39:  # swc1
            r = [ft]
        elif op == 0x11 and fmt == 0x10:
            if fn == 0x04:  # sqrt
                r, w = [ft], [fd]
            elif fn in (0x05, 0x06, 0x07, 0x24):  # abs, mov, neg, cvt.w
                r, w = [fs], [fd]
            elif fn in (0x18, 0x19, 0x1a):  # adda, suba, mula
                r = [fs, ft]
                acc_written = True
            elif fn in (0x1c, 0x1d, 0x1e, 0x1f):  # madd, msub, madda, msuba
                r = [fs, ft]
                if not acc_written:
                    acc_read = True
                if fn in (0x1e, 0x1f):
                    acc_written = True
                else:
                    w = [fd]
            elif fn >= 0x30:  # compares
                r = [fs, ft]
            else:
                r, w = [fs, ft], [fd]
        elif op == 0x11 and fmt == 0x14:  # cvt.s.w
            r, w = [fs], [fd]
        for x in r:
            if x not in writes:
                reads.add(x)
        writes.update(w)
    return {'f': reads - writes, 'acc': acc_read}


def queue_spr_step(args, addr, frame, lines):
    """(22/12) the scratchpad's stores of the word a DMA copied into addr, compared at the frame it went apart."""
    pend = getattr(args, '_spr_pending', None)
    if not pend:
        return
    src, n, total = pend
    base = [x for x in sys.argv[1:] if x != '--cause-no-auto']
    for opt in ('--pcsx2-watch-read', '--pcsx2-watch', '--cause-twin', '--cause', '--resume-at', '--until',
                '--cause-window', '--cause-depth', '--pcsx2-trace', '--store-regs', '--cause-reg', '--cause-writer', '--spr-writes'):
        while opt in base:
            j = base.index(opt)
            del base[j:j + 2]
    qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
    name = f'0-cause-spr-{src:x}-{frame}.cmd'
    if step_done(qdir, name):
        return
    try:
        with open(os.path.join(qdir, name), 'w') as fh:
            fh.write(' '.join(['replay.py'] + base + ['--spr-writes', f'{src:x}@{frame}', '--resume-at',
                                                      str(max(0, frame - 90))]) + '\n')
        lines.append(f'CAUSE: 0x{addr:x} copied from the scratchpad\'s 0x{src:x} ({n} of {total} copies): its stores '
                     f'there compared at {frame}, the frame it went apart: queue/{name}')
    except OSError:
        pass


def trace_cause(args, game, script_path, lines, pcsx2_run, port_run, timers):
    """--cause ADDR@FRAME (19/12, A1: the automatic tracing of a difference's cause, for any game): from a word apart at
    the port's frame FRAME, back to where the difference began. PCSX2's whole memory and the port's at every frame of a
    window before FRAME (--cause-window, the --dumps of each frame) tell when a word first went apart; the port's
    write watch tells which function wrote it then (and its caller); its read watch, the words that function read in
    that frame; those already apart before it are the next step back. The one apart the earliest is followed, up to
    --cause-depth steps. It stops at a function whose inputs were all the same (it computed another value from the same
    words: the place to look), at a word written by no function (a DMA, the IOP, a load) or at the window's start
    (older than the window). A float's last bits, the timers (state.txt) and the stacks are left out."""
    a_s, _, f_s = args.cause.partition('@')
    addr, frame = int(a_s, 16), int(f_s)
    dv = getattr(args, '_diverged', None)
    if dv and dv[1] == frame + 1 and addr in (getattr(args, '_diverged_words', None) or []):
        # (20/12, 0-cause-then-4ba0d8-1424: the run stopped at the difference after 1424, PCSX2's memory of 1425 only in
        # its divergence dump, the window up to 1424 the same on both sides) the frame where the word is apart
        lines.append(f'CAUSE: 0x{addr:x} apart after the port\'s frame {frame} (the run stopped there): traced at {frame + 1}')
        frame += 1
    if (frame, addr) in DIFF_SEEN and not (dv and dv[1] <= frame):
        # (21/12) apart after the frame asked, given from the port and the run gone on: its memory at the start of the
        # next frame (the dumps' own frame numbering) is where it shows
        lines.append(f'CAUSE: 0x{addr:x} apart after the port\'s frame {frame} (given, the run went on): traced at '
                     f'{frame + 1}')
        frame += 1
    lost = getattr(args, '_lost_place', None)
    if lost is not None and lost <= frame:
        # (20/12, self-check, A054) PCSX2 lost its place before the frame: no step concluded, nothing queued from it
        lines.append(f'CAUSE: CHECK: the run lost its place at the port\'s frame {lost} (PCSX2 far past a press), before '
                     f'{frame}: not traced; to make again')
        return
    # (21/12, A093-A104: 5 pad reads wrong at 1381-1387 after a resume, 41 from 1812 in a slow reads pass whose
    # difference came at 1895 instead of 1898) the inputs checked before the frame: wrong in the window, not traced;
    # wrong before it, said with the result
    bad = [(f_, g) for f_, i_, g, ok in (getattr(args, '_readcheck', None) or []) if ok is False and g <= frame]
    if bad:
        in_win = [g for _, g in bad if g >= frame - args.cause_window]
        shown = ', '.join(str(g) for _, g in bad[:12])
        if in_win:
            lines.append(f'CAUSE: CHECK: {len(bad)} pad read(s) of PCSX2 with the wrong frame\'s bytes before {frame}, '
                         f'{len(in_win)} in the window (the port\'s frames {shown}): the inputs not the port\'s, not '
                         f'traced; to make again')
            return
        lines.append(f'CAUSE: CHECK: {len(bad)} pad read(s) of PCSX2 with the wrong frame\'s bytes before the window '
                     f'(the port\'s frames {shown}), none in it: traced, the result to confirm by a run without them')
    addr0 = addr  # the word asked (its PCSX2 address: --cause-twin)
    lo = frame - args.cause_window
    mem_p, mem_q = {}, {}

    def mems(f):
        if f not in mem_p:
            try:
                at_f = os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{f}.bin')
                if not os.path.isfile(at_f):  # (20/12) the frame where the run stopped: its divergence dump
                    at_f = os.path.join(pcsx2_run, 'ram', f'pcsx2_diverged_{f}.bin')
                mem_p[f] = open(at_f, 'rb').read()
                put = [(a, v) for (gf, a), v in GIVEN_PCSX2.items() if gf == f and a + 4 <= len(mem_p[f])]
                if put:  # (21/12) the words given just before this dump: PCSX2's own values back
                    b = bytearray(mem_p[f])
                    for a, v in put:
                        b[a:a + 4] = v
                    mem_p[f] = bytes(b)
                mem_q[f] = open(os.path.join(port_run, 'ram', f'ram_{f - 1}.bin'), 'rb').read()
            except OSError:
                mem_p[f] = mem_q[f] = None
        return mem_p[f], mem_q[f]

    timer_words = {t + i for t, n in timers for i in range(0, n, 4)}
    word = lambda m, a: int.from_bytes(m[a:a + 4], 'little')
    # (19/12, faster: 15 to 20 min a trace) the port's memories of the window in one pass of their own, the first
    # word's write watch in the same pass (run 1 and run 2 then kept from the cache, the window not in them)
    saved0 = list(getattr(args, 'port_env', None) or [])
    first_watch = {}
    try:
        args.port_env = saved0 + [f'PS2X_WRITE_WATCH={addr:x}:4']
        run_m, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-cause-m',
                                   ram=list(range(lo - 1, frame + 1)))
        port_run = run_m
        first_watch[addr] = open(os.path.join(run_m, 'port.log'), encoding='utf-8', errors='replace').read().splitlines()
    except (SystemExit, OSError) as e:
        lines.append(f'CAUSE: the port\'s pass for the window failed ({str(e)[:120]})')
        return
    finally:
        args.port_env = saved0

    heap_maps = {}

    def heap_map(f):
        """(19/12, 923: the camera's source object at another address in PCSX2, read through its own pointer there)
        the pointers both sides hold at the same address (the game's data, outside the heaps' own blocks), as pairs
        (the port's value, PCSX2's): a port address in an object (within HEAP_OBJECT of a pointed-to start) has its
        twin in PCSX2 at the same distance from the paired pointer."""
        if f in heap_maps:
            return heap_maps[f]
        import numpy as np
        p, q = mems(f)
        pairs = []
        if p is not None:
            pa = np.frombuffer(p, dtype='<u4')
            qa = np.frombuffer(q, dtype='<u4')
            lo_p, hi_p = 0x100000, 0x2000000
            both = ((qa >= lo_p) & (qa < hi_p) & ((qa & 3) == 0) & (pa >= lo_p) & (pa < hi_p) & ((pa & 3) == 0))
            from collections import Counter
            seen_p = {}
            for qv, pv in zip(qa[both].tolist(), pa[both].tolist()):
                seen_p.setdefault(qv, Counter())[pv] += 1
            pairs = sorted((qv, c.most_common(1)[0][0]) for qv, c in seen_p.items())
        heap_maps[f] = pairs
        return pairs

    static_end = (getattr(args, '_data_region', None) or (0, 0))[1]

    def twin(f, a):
        """PCSX2's address of the port's word a (through the nearest pointer pair at or below it), a itself if none.
        (19/12, 929: the camera's two buffers, in the game's static data, taken as a relocation by swapped pointers)
        only in the heap, past the ELF's end: the static data are at the same addresses on both sides."""
        import bisect
        if getattr(args, 'cause_twin', None) and (a & ~3) == (addr0 & ~3):
            # (20/12, A005: 0x4f92a4 "not apart", PCSX2's word read at the port's address) the step before found it
            return (int(args.cause_twin, 16) & ~3) + (a & 3)
        if a < static_end:
            return a
        pairs = heap_map(f)
        i = bisect.bisect_right(pairs, (a, 0xFFFFFFFF)) - 1
        if i >= 0 and a - pairs[i][0] < HEAP_OBJECT and pairs[i][0] != pairs[i][1]:
            return pairs[i][1] + (a - pairs[i][0])
        return a

    layout_said = set()

    def apart(f, a):
        p, q = mems(f)
        if p is None or a + 4 > len(p):
            return None
        b = twin(f, a)
        if b + 4 > len(p):
            return None
        pv, qv = int.from_bytes(p[b:b + 4], 'little'), int.from_bytes(q[a:a + 4], 'little')
        if 0x100000 <= pv < 0x2000000 and 0x100000 <= qv < 0x2000000 and not (pv | qv) & 3:
            # (19/12, 926/927: the camera reading an object, the same in both, from the same inputs another result: a
            # pointer, left out as "the heap laid out otherwise", may point to ANOTHER object) a pointer apart when the
            # port's object's twin is not the one PCSX2's points to
            if twin(f, qv) == pv:
                return False
            # (21/12, A104: 0x4ba010 PCSX2 008b2750, the port 008a5ed0, written once at the boot, no pointer pair
            # through it) the objects pointed to compared: the same 16 words (pointers aside, not mostly zero) on both
            # sides, the same object laid out elsewhere, not followed; said in the report
            po, qo = p[pv:pv + 64], q[qv:qv + 64]
            if len(po) == 64 and len(qo) == 64:
                pw = [int.from_bytes(po[i:i + 4], 'little') for i in range(0, 64, 4)]
                qw = [int.from_bytes(qo[i:i + 4], 'little') for i in range(0, 64, 4)]
                isp = lambda v: 0x100000 <= v < 0x2000000 and not v & 3
                same = all(x == y or (isp(x) and isp(y)) for x, y in zip(pw, qw))
                if same and sum(1 for y in qw if y and not isp(y)) >= 4:
                    if a not in layout_said:
                        layout_said.add(a)
                        lines.append(f'CAUSE: 0x{a:x} a pointer apart (PCSX2 {pv:08x}, the port {qv:08x}) to the same '
                                     f'object (its first 16 words the same, pointers aside): laid out elsewhere, not '
                                     f'followed')
                    return None
            return True
        ptr = lambda v: 0x100000 <= v < 0x2000000 and not v & 3
        if a >= static_end and ptr(pv) != ptr(qv) and (pv and qv):
            # (19/12, 952: 0x8e2e00 a pointer in PCSX2, a float in the port, the chain then on it to the window's
            # start and beyond) in the heap, a pointer facing a value of another kind: not the same object on both
            # sides (no twin found), not a difference to follow
            return None
        return bool(same_but_float_bits(p[b:b + 4], q[a:a + 4]))

    def moved_to(p, q, a):
        """Where in PCSX2's memory (within MOVED_SPAN of a) the port's 3 words at a are found, a float's last bits
        apart allowed; None if not, or if they are mostly zeros."""
        import numpy as np
        if a < 4 or a + 8 > len(q):
            return None
        mine = np.frombuffer(q[a:a + 12], dtype='<u4')
        if np.count_nonzero(mine) < 2:
            return None
        lo_s, hi_s = max(0, (a - MOVED_SPAN) & ~3), min(len(p) - 12, (a + MOVED_SPAN) & ~3)
        area = np.frombuffer(p[lo_s:hi_s + 12], dtype='<u4').astype(np.int64)
        want = mine.astype(np.int64)
        tol = 64  # a float's last bits (the same sign and exponent: the low mantissa bits)
        m = None
        for k in range(3):
            hit = np.abs(area[k:len(area) - 2 + k] - want[k]) <= tol
            m = hit if m is None else (m & hit)
        found = np.flatnonzero(m)
        found = [lo_s + 4 * int(i) for i in found if lo_s + 4 * int(i) != a]
        return min(found, key=lambda x: abs(x - a)) if found else None

    def first_apart(a, upto):
        """The first frame of the window whose start has the word apart (it went apart in the frame before), None if
        never apart up to upto; lo if already apart at the window's start."""
        def timing_only(f):
            # (22/12, 0x4c4b90 followed back from 1292 to the menus, 947, one SPR comparison after another: a word
            # rewritten each frame, 1 ulp apart in the match, before that set a frame sooner in the port) PCSX2's value
            # the port's of a frame up to 3 before or after, or set on one side only (0 on the other): a timing, not
            # the frame its value went apart; the search goes on to the frame a value really apart starts
            p, q = mems(f)
            if p is None or q is None:
                return False
            b = twin(f, a)
            pv, qv = word(p, b), word(q, a)
            if pv == 0 or qv == 0:
                return True
            # (22/12, 0-cause-auto-4c4b90-1292: the intro's animation value of PCSX2 at 1173 the port's of some
            # frames later, an update every 3 frames out of phase) up to 10 frames either way, the value exactly
            for d in sorted(range(-10, 11), key=abs):
                if d and lo <= f + d <= upto:
                    _, qd = mems(f + d)
                    if qd is not None and word(qd, a) == pv:
                        return True
            return False
        # (22/12, 0-cause-auto-4c0b90-1378: apart at 1348-1350, the same at 1351-1353, apart again before 1378; the
        # earliest frame apart taken, the chain sent back window after window to the menus, an SPR step queued at
        # each) the start of the run of frames apart that reaches the frame asked: the latest frame the word went
        # apart from the same value
        f = upto
        while f >= lo and not (apart(f, a) and not timing_only(f)):
            f -= 1
        if f < lo:
            return None
        while f - 1 >= lo and apart(f - 1, a) and not timing_only(f - 1):
            f -= 1
        return f

    wlog = getattr(args, '_pcsx2_watch_log', None)
    if wlog and os.path.isfile(wlog):
        # (20/12) PCSX2's own writers of the word over the run (its build's write watch): set beside the port's below
        import collections
        by = collections.Counter()
        last = {}
        for ln in _watch_lines(wlog):
            m = _re_match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x([0-9a-f]+)', ln)
            if ' load 0x' in ln[:30]:
                continue
            ma = _re_search(r' addr 0x([0-9a-f]+) size (\d+)', ln)
            t_addr = int(args.cause_twin, 16) if getattr(args, 'cause_twin', None) else addr
            if ma and not (int(ma.group(1), 16) <= t_addr < int(ma.group(1), 16) + int(ma.group(2))):
                continue  # a store of a --pcsx2-watch range, not the word's
            if m:
                k = (int(m.group(2), 16), int(m.group(3), 16))
                by[k] += 1
                last[k] = int(m.group(1))
        at = collections.defaultdict(list)
        for ln in _watch_lines(wlog):
            m = _re_match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x[0-9a-f]+ watch 0x[0-9a-f]+ addr 0x([0-9a-f]+) size (\d+)'
                         r' value 0x([0-9a-f]+)', ln)
            if m:
                at[int(m.group(3), 16)].append((int(m.group(1)), int(m.group(2), 16), int(m.group(5), 16)))
        args._pcsx2_range_stores = at
        if getattr(args, 'pcsx2_watch', None) and at:
            # (20/12) the range's addresses PCSX2 wrote (filtered by pc): where its twin of the port's object lies
            lines.append(f'CAUSE: PCSX2\'s stores into {args.pcsx2_watch}: {len(at)} address(es); ' + ', '.join(
                f'0x{a:x} (pc 0x{v[-1][1]:x}, last value 0x{v[-1][2]:08x}, {len(v)} time(s))'
                for a, v in sorted(at.items())[:24]))
        t_addr = int(args.cause_twin, 16) if getattr(args, 'cause_twin', None) else addr
        dmas = collections.Counter()
        dma_last = {}
        spr_src = collections.Counter()
        for ln in _watch_lines(wlog):
            m = _re_match(r'frame (\d+) dma (\S+) addr 0x([0-9a-f]+) size (\d+)', ln)
            if m and int(m.group(3), 16) <= t_addr < int(m.group(3), 16) + int(m.group(4)):
                dmas[m.group(2)] += 1
                dma_last[m.group(2)] = int(m.group(1))
                ms = _re_search(r' src 0x([0-9a-f]+)', ln)
                if ms:  # (21/12) the scratchpad word it was copied from (the bench's PCSX2 from 21/12)
                    spr_src[int(ms.group(1), 16) + (t_addr & 3)] += 1  # the source of the watched word itself
        if spr_src and not getattr(args, 'cause_no_auto', False):
            # (21/12, 0x4c0b90: copied from the scratchpad, its writer there not seen) its stores there compared, by
            # themselves: queued once the frame it went apart is known (22/12, A158: queued at the window's start,
            # 1360, for a word that went apart at 1389)
            src = spr_src.most_common(1)[0][0]
            args._spr_pending = (src, spr_src[src], sum(spr_src.values()))
        if dmas:
            # (20/12) a copy by the hardware, not a store of the game: the IOP's data (SIF0: a file read, the pad, the
            # memory card, the sound), the scratchpad's
            lines.append(f'CAUSE: 0x{addr:x} copied in PCSX2 by DMA (not by the game\'s code): ' + ', '.join(
                f'{ch} {n} time(s) (last at its vsync {dma_last[ch]})' for ch, n in dmas.most_common()))
        if by:
            lines.append(f'CAUSE: 0x{addr:x} written in PCSX2 (its write watch, the whole run) by: ' + ', '.join(
                f'pc 0x{pc:08x} ra 0x{ra:08x} {n} time(s) (last at its vsync {last[(pc, ra)]})'
                for (pc, ra), n in by.most_common(6)))
        elif not dmas:
            lines.append(f'CAUSE: 0x{addr:x} never written in PCSX2 over the run (its write watch, DMA included): '
                         'set before the run, or not at this address there')
    # (21/12, A131: the gameplay difference of 2278 sent back to 0x4d9948 at 1316, a float word whose own chain was
    # made already) an earlier difference whose word has a chain of its own (a queue step done for it) is not traced
    # first again: said, the asked one traced
    qdir_ = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
    def _has_chain(a_):
        # (21/12, the camera's float words: a chain for each of them, one after another, the queue full of them) a
        # chain for a word of the same object (within 0x100) counts
        try:
            for n in os.listdir(qdir_):
                if not n.endswith('.done'):
                    continue
                for part in n.split('-'):
                    if len(part) >= 6 and all(c in '0123456789abcdef' for c in part):
                        try:
                            if abs(int(part, 16) - a_) < 0x100:
                                return True
                        except ValueError:
                            pass
            return False
        except OSError:
            return False
    skipped_ = []
    # (21/12, Harry: no filter hides a difference) an earlier difference is always traced first, chain or not
    while False and GIVEN_DIFFS and GIVEN_DIFFS[0][0] < lo and _has_chain(GIVEN_DIFFS[0][1]):
        skipped_.append(GIVEN_DIFFS.pop(0))
    if skipped_:
        words_ = sorted({a_ for _, a_ in skipped_})
        lines.append(f'CAUSE: {len(skipped_)} earlier difference(s) ({", ".join(f"0x{a_:x}" for a_ in words_[:8])}, from '
                     f'{skipped_[0][0]}) with a chain of their own already: not traced first again')
    if GIVEN_DIFFS and GIVEN_DIFFS[0][0] < lo:
        # (20/12, A020: 2347 differences given from the port from 1419 on, the asked 3936 far downstream of them)
        lines.append(f'CAUSE: the run apart from the port well before {frame} ({len(GIVEN_DIFFS)} difference(s) given '
                     f'from the port, the first at {GIVEN_DIFFS[0][0]}): the earliest traced first')
        queue_earlier_cause(args, addr, frame, lines)
    lines.append(f'CAUSE: from 0x{addr:x} apart at the port\'s frame {frame}, back through the window {lo}-{frame} '
                 f'(PCSX2\'s memory and the port\'s at each frame), {args.cause_depth} step(s) at most:')
    saved = list(getattr(args, 'port_env', None) or [])
    seen = set()
    try:  # (20/12, A1d) the scratchpad at the asked frame on both sides: a difference there is not in the dumps above
        sp = open(os.path.join(pcsx2_run, 'ram', f'pcsx2_scratch_{frame}.bin'), 'rb').read()
        sq = open(os.path.join(port_run, 'ram', f'scratch_{frame - 1}.bin'), 'rb').read()
        apart_s = [i for i in range(0, min(len(sp), len(sq)), 4) if sp[i:i + 4] != sq[i:i + 4]]
        # (20/12, A036: 2974 of its 4096 words apart at a frame's end in partie4, the game's work area each frame:
        # told, not followed; a function that reads it shows it in its loads (0x70000000...))
        lines.append(f'CAUSE: the scratchpad at {frame} (a work area: most of it apart at a frame\'s end, the words a '
                     f'function read are in its loads): ' + ('the same on both sides' if not apart_s else
                     f'{len(apart_s)} word(s) apart, first ' + ', '.join(
                         f'0x{0x70000000 + i:x} (PCSX2 {sp[i:i + 4][::-1].hex()}, the port {sq[i:i + 4][::-1].hex()})'
                         for i in apart_s[:6])))
    except OSError:
        pass
    time_words = set(timer_words)
    for ln in state_lines(game):  # (20/12, 0-cause-first-4d9910-1366: 0x473e10, the vertical blanks since the boot)
        parts = ln.split()
        if parts and parts[0] == 'vblank':
            time_words.update(int(x, 16) for x in parts[1:] if x.startswith('0x'))
    try:
        import itertools
        for level in (itertools.count() if args.cause_depth <= 0 else range(args.cause_depth)):
            if level and addr in time_words:
                # a count of time (state.txt's timers and vertical blanks): apart because one side took more frames
                # to get here (its loads, its menus), not a computation; the end of the chain
                lines.append(f'CAUSE {level}: 0x{addr:x} is a count of time (state.txt): the difference comes from the '
                             f'time each side took to get here (frames since the boot), not from a computation: stopped '
                             f'(the cause found: the game reads it)')
                args._cause_time_root = addr
                break
            seen.add(addr)
            pf, qf = mems(frame)
            rs_ = getattr(args, '_pcsx2_range_stores', None)
            if level == 0 and rs_ and qf is not None:
                # (20/12, 999985: 4693 addresses listed, none picked) the range's stores in PCSX2 whose last value is
                # the port's at the word: where PCSX2 keeps its twin
                a4 = addr & ~3
                want = int.from_bytes(qf[a4:a4 + 4], 'little')
                sh = 8 * (addr & 3)
                hits = []
                for ta, v in rs_.items():
                    val = v[-1][2]
                    if (ta & 3) == (addr & 3) and (val & 0xFF) == ((want >> sh) & 0xFF) and \
                            (val == (want >> sh) or (val & 0xFFFF) == ((want >> sh) & 0xFFFF)):
                        hits.append(ta)
                lines.append(f'CAUSE: 0x{addr:x}\'s twin in PCSX2 (stores of the range with the port\'s value '
                             f'{want:08x}): ' + (', '.join(f'0x{h:x}' for h in hits[:12]) if hits else 'none'))
            if pf is not None and level == 0:
                mv = twin(frame, addr)
                mv = mv if mv != addr and not apart(frame, addr) else None
                if mv is not None:
                    # (19/12, 920 then 0-cause-auto 3690..3602: the heap's array followed back a window after another)
                    lines.append(f'CAUSE {level}: the port\'s words at 0x{addr:x} found in PCSX2 near 0x{mv:x}: the same '
                                 f'values laid out elsewhere (the heap), not a difference of the game\'s logic: stopped')
                    break
            f0 = first_apart(addr, frame)
            if f0 is None:
                p_f, q_f = mems(frame)
                # (22/12, B-A198: 0x4d9950 asked at 1303 where it is not apart, kept as a "timing word"; the passes
                # with watches now play the same game as the plain ones) a word not apart at its frame at all: nothing
                # to follow, never a timing word; only a neighbour frame's value makes one
                timing_ = p_f is not None and level == 0 and apart(frame, addr)
                why = ('the dumps missing' if p_f is None else
                       'not apart at its frame in this pass: nothing to follow (if another pass has it apart, the two '
                       'passes differ: CHECK)' if level == 0 and not apart(frame, addr) else
                       'apart only by a timing: a neighbour frame\'s value, or set on one side only' if level == 0
                       else 'a float\'s last bits only')
                lines.append(f'CAUSE {level}: 0x{addr:x} not apart in the window ({why}): stopped')
                if timing_ and not getattr(args, 'cause_no_auto', False):
                    # (23/12, Harry: no tolerance; 13 words had been listed as "timing words" and given to PCSX2 in the
                    # cause passes) a word apart by a timing is followed like any other: when each side wrote the
                    # port's value, and why the port's writer ran then (--cause-when)
                    _auto_queue(f'0-cause-when-{addr:x}-{frame}.cmd',
                                _auto_base(drop=('--cause-when', '--dumps', '--resume-at')) +
                                ['--cause-when', f'{addr:x}@{frame}', '--resume-at', str(max(0, frame - 300))],
                                lines, f'0x{addr:x} apart by a timing at {frame}: when each side wrote it, and why')
                if level == 0 and p_f is None:
                    queue_earlier_cause(args, addr, frame, lines)
                elif level == 0 and not getattr(args, 'port_full', False) and getattr(args, 'resume_at', None):
                    # (20/12, A018/A020: 0x4bc124 2.1 in the port's pass from the boot, 20.0 in its pass from a state
                    # at 1000, the same memory at 1030: the port keeps something outside the game's memory) the cause
                    # made again with the port's passes whole
                    qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
                    qname = f'0-cause-full-{addr:x}-{frame}.cmd'
                    try:
                        if not step_done(qdir, qname):
                            with open(os.path.join(qdir, qname), 'w', encoding='utf-8') as fh:
                                fh.write('replay.py ' + ' '.join(sys.argv[1:] + ['--port-full']) + '\n')
                            lines.append(f'CAUSE: the port\'s passes resumed from a state: made again with them whole '
                                         f'(queue/{qname})')
                    except OSError:
                        pass
                break
            if f0 == lo:
                p, q = mems(lo)
                # (20/12, A1e) a count of time not in state.txt: +1 a frame on both sides through the window, the two
                # a constant apart: the frames each side took, not a computation
                steps = []
                for f in range(lo, min(lo + 8, frame)):
                    a1, b1 = mems(f)
                    a2, b2 = mems(f + 1)
                    if None in (a1, b1, a2, b2):
                        break
                    steps.append((word(a2, twin(f + 1, addr)) - word(a1, twin(f, addr)), word(b2, addr) - word(b1, addr),
                                  word(a1, twin(f, addr)) - word(b1, addr)))
                if len(steps) >= 4 and all(sp == sq and sp in (1, 2) for sp, sq, _ in steps) \
                        and len({d for _, _, d in steps}) == 1:
                    lines.append(f'CAUSE {level}: 0x{addr:x} goes up {steps[0][0]} a frame on both sides, '
                                 f'{steps[0][2]} apart all along: a count of time (not in state.txt), the difference '
                                 f'from the frames each side took to get here, not a computation: stopped (to add to '
                                 f'state.txt as a timer)')
                    args._cause_time_root = addr
                    break
                # (21/12, 0-cause-first-4bc120-1399: 0x4d6050 cycling 0, 1, 2 each frame, PCSX2 a step ahead all
                # along) the same sequence on both sides a few frames shifted: a cycle or count started at another
                # moment (a timing), not a computation
                vals = []
                for g in range(lo, min(lo + 12, frame + 1)):
                    pg, qg = mems(g)
                    if pg is None or qg is None:
                        break
                    vals.append((word(pg, twin(g, addr)), word(qg, addr)))
                shift = None
                if len(vals) >= 6 and len({v for _, v in vals}) > 1:
                    for k in (1, -1, 2, -2, 3, -3):
                        pairs = [(vals[i][0], vals[i + k][1]) for i in range(len(vals)) if 0 <= i + k < len(vals)]
                        if len(pairs) >= 5 and all(x == y for x, y in pairs):
                            shift = k
                            break
                if shift is not None:
                    lines.append(f'CAUSE {level}: 0x{addr:x} the same sequence on both sides, PCSX2 {abs(shift)} frame(s) '
                                 + ('ahead' if shift > 0 else 'behind') + ' all along (' + ', '.join(
                                     f'{x:x}/{y:x}' for x, y in vals[:6]) + '): a cycle or count started at another '
                                 'moment, a timing, not a computation: stopped (to give it as a timer, state.txt, or to '
                                 'trace when it started)')
                    args._cause_time_root = addr
                    break
                # (21/12, 0x4c0b90: an animation value copied from the scratchpad every 3 frames, PCSX2's copies a
                # frame before the port's all along, the values then the computation of another frame) a word changed
                # at the same period on both sides with a constant phase between them: when it is updated differs (a
                # timing), not how; the counters that keep that phase looked for in the window's memories
                allv = []
                for g in range(lo, frame + 1):
                    pg, qg = mems(g)
                    if pg is None or qg is None:
                        break
                    allv.append((g, word(pg, twin(g, addr)), word(qg, addr)))
                chg_p = [allv[i][0] for i in range(1, len(allv)) if allv[i][1] != allv[i - 1][1]]
                chg_q = [allv[i][0] for i in range(1, len(allv)) if allv[i][2] != allv[i - 1][2]]
                per = lambda c: {b - a for a, b in zip(c, c[1:])}
                if len(chg_p) >= 4 and len(chg_q) >= 4 and per(chg_p) == per(chg_q) and len(per(chg_p)) == 1:
                    P_ = per(chg_p).pop()
                    ph = (chg_p[0] - chg_q[0]) % P_
                    if ph:
                        ph_ = ph if ph <= P_ // 2 else ph - P_
                        lines.append(f'CAUSE {level}: 0x{addr:x} updated every {P_} frames on both sides, PCSX2\'s '
                                     f'updates {abs(ph_)} frame(s) ' + ('after' if ph_ > 0 else 'before') + ' the port\'s '
                                     f'all along (PCSX2 at {", ".join(map(str, chg_p[:4]))}; the port at '
                                     f'{", ".join(map(str, chg_q[:4]))}): when it is updated differs, a timing, not a '
                                     f'computation')
                        # the words with that period whose PCSX2 sequence is the port's shifted by the phase: the
                        # counters that decide when
                        try:
                            import numpy as np
                            seqs_p, seqs_q = [], []
                            for g, _, _ in allv[:3 * P_ + 3]:
                                pg, qg = mems(g)
                                seqs_p.append(np.frombuffer(pg[:0x2000000], dtype='<u4'))
                                seqs_q.append(np.frombuffer(qg[:0x2000000], dtype='<u4'))
                            SP, SQ = np.stack(seqs_p), np.stack(seqs_q)
                            n_ = len(SP)
                            k_ = ph_
                            a0, a1 = max(0, -k_), min(n_, n_ - k_)
                            same_shift = np.all(SP[a0:a1] == SQ[a0 + k_:a1 + k_], axis=0)
                            moving = np.any(SQ[1:] != SQ[:-1], axis=0) & np.any(SP[1:] != SP[:-1], axis=0)
                            apart_now = SP[0] != SQ[0]
                            cand = np.nonzero(same_shift & moving & apart_now)[0][:16] * 4
                            if len(cand):
                                lines.append(f'CAUSE {level}: the words that keep that phase (PCSX2\'s the port\'s '
                                             f'{abs(k_)} frame(s) shifted, moving): ' + ', '.join(f'0x{c:x}' for c in cand))
                                args._cause_time_root = int(cand[0])
                            else:
                                lines.append(f'CAUSE {level}: no word of the memory keeps that phase (the counter '
                                             f'elsewhere: the IOP, a register, the scratchpad)')
                        except Exception as e:
                            lines.append(f'CAUSE {level}: the phase\'s counters not looked for ({str(e)[:80]})')
                        break
                lines.append(f'CAUSE {level}: 0x{addr:x} already apart at the window\'s start ({lo}: PCSX2 '
                             f'{word(p, addr):08x}, the port {word(q, addr):08x}): older than the window, to trace again '
                             f'with --cause 0x{addr:x}@{lo} from an earlier checkpoint')
                # (24/12, 0-cause-first-473e30-60: apart at 30, the window's start, the step said and not taken) the
                # earlier window queued by the bench itself, from the boot
                # (25/12, 0x509f98: apart at the start of each window, 1365 → 1335 → … → 495, two steps every 120
                # frames, 13 queued) its history instead (memories every 30 frames from the start): the first apart
                if level == 0 and lo > 1 and not getattr(args, 'cause_no_auto', False):
                    _auto_queue(f'0-cause-history-{addr:x}.cmd',
                                [x for x in _auto_base(drop=('--cause-history', '--dumps', '--resume-at'))
                                 if x != '--no-keep-going'] +
                                ['--cause-history', f'{addr:x}@{lo}', '--until', str(lo + 1)],
                                lines, f'0x{addr:x}: apart at {lo} already, where it went apart looked for over the run')
                    lines.append(f'CAUSE {level}: no earlier window queued (the history above looks for the start)')
                    break
                # (19/12, 937: the field parity apart at every frame, its writer never told) the word on both sides at
                # the window's first frames (a phase shows) and who writes it in the port
                seq = []
                for g in range(lo, min(lo + 6, frame + 1)):
                    pg, qg = mems(g)
                    if pg is not None:
                        seq.append(f'{g}: {word(pg, addr):08x}/{word(qg, addr):08x}')
                if seq:
                    lines.append(f'CAUSE {level}: 0x{addr:x} PCSX2/the port at the window\'s first frames: ' + ', '.join(seq))
                wl = first_watch.get(addr) or []
                ws = {}
                for l in wl:
                    m = _re_search(r'write 0x[0-9a-f]+ size \d+ value 0x([0-9a-f]+) by function 0x([0-9a-f]+) from '
                                  r'0x([0-9a-f]+) frame (\d+)', l)
                    if m and lo <= int(m.group(4)) <= frame:
                        k = (m.group(2), m.group(3))
                        ws.setdefault(k, []).append(int(m.group(4)))
                    elif 'native write' in l:
                        mn = _re_search(r'call at 0x([0-9a-f]+), from 0x([0-9a-f]+)\) frame (\d+)', l)
                        if mn and lo <= int(mn.group(3)) <= frame:
                            ws.setdefault(('native ' + mn.group(1), mn.group(2)), []).append(int(mn.group(3)))
                if ws:
                    lines.append(f'CAUSE {level}: 0x{addr:x} written in the port in the window by: ' + '; '.join(
                        f'0x{fn} from 0x{ca} at {len(fr)} frame(s) ({", ".join(map(str, sorted(set(fr))[:6]))})'
                        for (fn, ca), fr in ws.items()))
                elif level == 0:
                    lines.append(f'CAUSE {level}: 0x{addr:x} written by no function of the game in the port in the window')
                # (21/12, Harry: the chain ends at the origin, not at a count of steps) the same word followed further
                # back is no step of the chain: only a word changed for another one counts; it goes back to the frame 0
                left = args.cause_depth - level if args.cause_depth > 0 else 0
                if not getattr(args, 'cause_no_auto', False) and (left > 0 or args.cause_depth <= 0) and lo - args.cause_window > 0:
                    # (19/12, Harry: the tracing goes on by itself) the next window asked at once: the same command, the
                    # word and its frame, the resume point before the new window, the steps left; queued first
                    argv = sys.argv[1:]
                    out, skip = [], False
                    for i, x in enumerate(argv):
                        if skip:
                            skip = False
                            continue
                        if x in ('--cause', '--resume-at', '--cause-depth', '--cause-window', '--pcsx2-trace',
                                 '--store-regs', '--cause-reg', '--cause-writer', '--pcsx2-watch-read'):
                            skip = True
                            continue
                        if x.startswith(('--cause=', '--resume-at=', '--cause-depth=', '--cause-window=')):
                            continue
                        if x == '--cause-no-auto':
                            # (22/12, 0-cause-auto-4d9980-1368: the trace step's own options carried to every next
                            # window, its trace of 0x102fd0 made again each time and the next trace step never asked)
                            continue
                        out.append(x)
                    # (20/12, A037/A040: 0x4ba0d8 apart through 1410-1424, then 1396-1410, 14 frames a test) the next
                    # window four times wider (at most 120 frames): the first frame apart found in fewer steps
                    out += ['--cause-window', str(min(args.cause_window * 4, 120))]
                    # (19/12, A1b: 0x4ba354 followed back 30 frames a window from 4456, apart since 3925 by the last
                    # whole run's report) the word's first frame apart in the last report (noted, given or in a
                    # DIFFERENCE line), if before this window: the next window ends just after it, not 30 frames back
                    target = lo
                    try:
                        rep = open(os.path.join(game['results'], f'replay_{args.name}', 'replay.txt'),
                                   encoding='utf-8', errors='replace').read()
                        hits = [int(m.group(1)) for m in re.finditer(r"after the port's frame (\d+)[^\n]*0x%x\b" % addr,
                                                                     rep)]
                        early = [h for h in hits if h < lo]
                        if early:
                            target = min(early) + 2
                            lines.append(f'CAUSE: 0x{addr:x} first apart at {min(early)} in the last report: the next '
                                         f'window ends at {target}')
                    except (OSError, KeyError):
                        pass
                    out += ['--cause', f'{addr:x}@{target}', '--resume-at', str(max(1, target - min(args.cause_window * 4, 120) - 5)),
                            '--cause-depth', str(left)]
                    fns = [fn for fn, _ in ws if not fn.startswith('native')] if ws else []
                    if addr >= 0x800000 and fns and '--bench-pcsx2' in out and '--pcsx2-watch' not in out:
                        # (20/12) a heap word: PCSX2's stores by the port's writer of it looked for in its heap (its
                        # twin's address when laid out otherwise)
                        f0 = int(fns[0], 16)
                        out += ['--pcsx2-watch', f'800000:1800000:{f0:x}-{f0 + 0x200:x}']
                    qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
                    qname = f'0-cause-auto-{addr:x}-{target}.cmd'
                    try:
                        # (23/12, night: 0-cause-auto-4754c0-1359…-999 made twice, two chains reaching the same window)
                        # a window already done with this bench not made again
                        if step_done(qdir, qname):
                            lines.append(f'CAUSE: the next window already done: queue/{qname.replace(".cmd", ".out")}')
                            break
                        with open(os.path.join(qdir, qname), 'w', encoding='utf-8') as fh:
                            fh.write('replay.py ' + ' '.join(out) + '\n')
                        lines.append(f'CAUSE: going on by itself: queue/{qname} (the next window, {left} step(s) left)')
                    except OSError as e:
                        lines.append(f'CAUSE: the next window could not be queued ({e})')
                break
            wf = f0 - 1
            p0, q0 = mems(wf)
            p1, q1 = mems(f0)
            # (19/12, faster: one pass of the port a step) the writes watched and, on that frame, every load before
            # each of them (PS2X_CAUSE): the writer and what it read, its callees included
            first_watch.pop(addr, None)
            args.port_env = saved + [f'PS2X_WRITE_WATCH={addr:x}:4', f'PS2X_CAUSE={wf}']
            # (24/12: 0-cause-auto-4ba6d0-1107 stopped as stuck after 58 minutes, while it was making its 55th pass)
            # each pass told as it starts: a long chain shows it moves
            print(f'cause pass {level}: 0x{addr:x} at the port\'s frame {wf}', flush=True)
            run_w, _ = port_replay_run(args, game, script_path, wf + 4, [], f'replay-{args.name}-cause-w{level}')
            log = open(os.path.join(run_w, 'port.log'), encoding='utf-8', errors='replace').read().splitlines()
            cause_reads, block = None, []
            for l in log:
                m = _re_search(r'cause read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
                              r'([0-9a-f]+) by 0x([0-9a-f]+)', l)
                if m:
                    block.append(m)
                    continue
                mw = _re_search(r'write 0x[0-9a-f]+ size \d+ value 0x[0-9a-f]+ by function 0x[0-9a-f]+ from 0x[0-9a-f]+ '
                               r'frame (\d+)', l)
                if mw:
                    if int(mw.group(1)) == wf:
                        cause_reads = block
                    block = []
            writes = [m for m in (_re_search(r'write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function '
                                            r'0x([0-9a-f]+) from 0x([0-9a-f]+) frame (\d+)', l) for l in log)
                      if m and int(m.group(6)) == wf]
            before = (f'before the frame PCSX2 {word(p0, addr):08x}, the port {word(q0, addr):08x}; after it PCSX2 '
                      f'{word(p1, addr):08x}, the port {word(q1, addr):08x}' if p0 is not None and p1 is not None
                      else '')
            if not writes:
                # (19/12, 932: the camera written by PCSX2 at 3647, not by the port) the port's writes around it: a word
                # the port writes a frame later (or earlier) with PCSX2's value is a phase shift, not a computation
                allw = [m for m in (_re_search(r'write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function '
                                              r'0x([0-9a-f]+) from 0x([0-9a-f]+) frame (\d+)', l) for l in log) if m]
                prev = [m for m in allw if int(m.group(6)) < wf][-3:]
                nxt = [m for m in allw if wf < int(m.group(6)) <= wf + 3][:3]
                desc = lambda ms: ', '.join(f'{int(m.group(6))}: {int(m.group(3), 16) & 0xFFFFFFFF:08x} by 0x{m.group(4)}'
                                            for m in ms) or 'none'
                natives = [m for m in (_re_search(r'native write 0x([0-9a-f]+) size (\d+) \(a library call at 0x([0-9a-f]+), '
                                                 r'from 0x([0-9a-f]+)\) frame (\d+)', l) for l in log)
                           if m and int(m.group(5)) == wf]
                pv1 = word(p1, addr) if p1 is not None else None
                def near(a, b):
                    # (19/12, 0-cause-auto-46ec50: the port's value a frame later a float's last bits off PCSX2's)
                    if a == b:
                        return True
                    fa, fb = struct.unpack('<f', a.to_bytes(4, 'little'))[0], struct.unpack('<f', b.to_bytes(4, 'little'))[0]
                    return (fa == fa and fb == fb and abs(fa) < 1e30 and abs(fb) < 1e30
                            and abs(fa - fb) <= max(1e-3, 0.01 * max(abs(fa), abs(fb))))
                late = [int(m.group(6)) - wf for m in nxt if pv1 is not None
                        and near(int(m.group(3), 16) & 0xFFFFFFFF, pv1)]
                lines.append(f'CAUSE {level}: 0x{addr:x} went apart during the port\'s frame {wf}, written by no function '
                             f'of the game in the port then ({before}); the port\'s last writes before: {desc(prev)}; '
                             f'after: {desc(nxt)}'
                             + (f'; a native library call wrote it then: '
                                + ', '.join(f'0x{m.group(1)} ({m.group(2)} bytes, the call at 0x{m.group(3)} from '
                                            f'0x{m.group(4)})' for m in natives[-3:]) if natives else '')
                             + (f': PCSX2\'s value written by the port {late[0]} frame(s) LATER, the same computation '
                                f'out of phase (a frame skipped or run twice on a side: the frame\'s timing, not a '
                                f'value): stopped' if late else
                                ': a DMA, the IOP or a load wrote it in one of the two, or PCSX2 alone wrote it: stopped'))
                if level == 0 and not late:
                    queue_spr_step(args, addr, wf, lines)
                if level > 0 and not late and not getattr(args, 'cause_no_auto', False) and '--bench-pcsx2' in sys.argv:
                    # (22/12, 0-cause-reads-4d9940-1405: an input of 0x102fd0, 0x4c4b90, written by no function at 1381
                    # (a DMA from the scratchpad), the chain stopped there) the input's own step queued at its frame:
                    # the first step of a cause looks for a DMA copy from the scratchpad and compares its stores there
                    qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
                    qname = f'0-cause-auto-{addr:x}-{wf + 1}.cmd'
                    try:
                        if not step_done(qdir, qname):
                            with open(os.path.join(qdir, qname), 'w', encoding='utf-8') as fh:
                                fh.write('replay.py ' + ' '.join(_auto_base() + ['--cause', f'{addr:x}@{wf + 1}',
                                                                               '--resume-at', str(max(1, wf - 120))])
                                         + '\n')
                            lines.append(f'CAUSE: the input 0x{addr:x} followed by a step of its own: queue/{qname}')
                    except OSError:
                        pass
                break
            # (20/12, A041: 0x4ba0d8's byte 0x4ba0da set to 1 by 0x1b2160 from 0x1d6028, then byte 0x4ba0db written 0:
            # the last write taken as the word's value, "changed by no function") byte writes laid over the word as the
            # frame began, in order; the writer the last one to touch the bytes apart at the frame's end
            def lay(start, ws):
                b = bytearray(start.to_bytes(4, 'little'))
                for m in ws:
                    a, n, v = int(m.group(1), 16), int(m.group(2)), int(m.group(3), 16)
                    for k in range(n):
                        if addr <= a + k < addr + 4:
                            b[a + k - addr] = (v >> (8 * k)) & 0xFF
                return int.from_bytes(b, 'little')
            last_v = lay(word(q0, addr), writes) if q0 is not None else int(writes[-1].group(3), 16) & 0xFFFFFFFF
            apart_b = [k for k in range(4) if p1 is not None and q1 is not None
                       and p1[twin(f0, addr) + k] != q1[addr + k]] or list(range(4))
            touching = [m for m in writes if any(int(m.group(1), 16) <= addr + k < int(m.group(1), 16) + int(m.group(2))
                                                 for k in apart_b)]
            w_last = touching[-1] if touching else writes[-1]
            fn, caller = int(w_last.group(4), 16), w_last.group(5)
            if q1 is not None and word(q1, addr) != last_v:
                # (19/12, 914: the control's poke at 1400, after the game's own write of the frame) the port's word at
                # the frame's end not the last value a function wrote: changed after, by no function of the game
                lines.append(f'CAUSE {level}: 0x{addr:x} went apart during the port\'s frame {wf}: the game\'s last write '
                             f'(0x{fn:x}) left {last_v:08x}, the frame ended with {word(q1, addr):08x} in the port: '
                             f'changed after it by no function of the game (a poke, a DMA, the IOP) ({before}): stopped')
                break
            reads, read_size = {}, {}
            if cause_reads is not None:
                # the loads before the last write, the nearest first (the value just read wins over an older one)
                # (the last CAUSE_READS loads: the computation that led to the write, not the whole frame's)
                for m in reversed(cause_reads[-CAUSE_READS:]):
                    a0, size = int(m.group(1), 16) & 0x1FFFFFF, int(m.group(2))
                    if size < 4:
                        read_size.setdefault(a0, size)
                    for k in range(0, min(max(size, 4), 16), 4):
                        reads.setdefault(a0 + k, int(m.group(3 + k // 4), 16))
            else:  # a port built before PS2X_CAUSE: the writer's own reads, a pass of their own
                args.port_env = saved + [f'PS2X_READ_WATCH_FN={fn:x}:{wf}-{wf}']
                run_r, _ = port_replay_run(args, game, script_path, wf + 1, [], f'replay-{args.name}-cause-r{level}')
                for l in open(os.path.join(run_r, 'port.log'), encoding='utf-8', errors='replace'):
                    m = _re_search(r'read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
                                  r'([0-9a-f]+) frame', l)
                    if m:
                        a0, size = int(m.group(1), 16) & 0x1FFFFFF, int(m.group(2))
                        for k in range(0, min(max(size, 4), 16), 4):
                            reads.setdefault(a0 + k, int(m.group(3 + k // 4), 16))
            # (19/12, 912: 0x46eed0 written at the label 0x135b08, the return of a call, from a register: no read
            # there) the word before the label a jal: the called function's reads taken (its body up to its first
            # "jr ra", read from the game's code in PCSX2's memory), told as such
            callee = None
            if cause_reads is None and p0 is not None and fn >= 8 and not any(apart(wf, a) for a in reads if a < STACK_FROM):
                jw = word(p0, fn - 8)
                if jw >> 26 == 3:
                    callee = (jw & 0x3FFFFFF) << 2
                    end_c = callee
                    while end_c < callee + 0x4000 and word(p0, end_c) != 0x03E00008:
                        end_c += 4
                    args.port_env = saved + [f'PS2X_READ_WATCH_FN={callee:x}-{end_c + 4:x}:{wf}-{wf}']
                    run_c, _ = port_replay_run(args, game, script_path, wf + 1, [], f'replay-{args.name}-cause-c{level}')
                    for l in open(os.path.join(run_c, 'port.log'), encoding='utf-8', errors='replace'):
                        m = _re_search(r'read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
                                      r'([0-9a-f]+) frame', l)
                        if m:
                            a0, size = int(m.group(1), 16) & 0x1FFFFFF, int(m.group(2))
                            for k in range(0, min(max(size, 4), 16), 4):
                                reads.setdefault(a0 + k, int(m.group(3 + k // 4), 16))
                    lines.append(f'CAUSE {level}: the value came from the call before the label (0x{fn - 8:x}: jal '
                                 f'0x{callee:x}); that function\'s reads (0x{callee:x}-0x{end_c + 4:x}) taken too')
            # (20/12) the bench's PCSX2: the writer's own loads there (its read watch, filtered by its pcs), set beside
            # the port's in the same order: a value read otherwise shows at once, at whatever address each side keeps it
            def heap_same(pv, qv, f=wf):
                # (20/12, A006: the pointer 0x4d7808 004f9278 / 004f92a0 told "heaps laid out otherwise", yet PCSX2
                # holds the port's object at 004f92a0 too: it pointed to ANOTHER one) the port's target the same bytes
                # at the same address in PCSX2: a pointer apart there is a real difference
                pm, qm = mems(f)
                if pm is None or qm is None or qv + 16 > len(qm) or pv + 16 > len(pm):
                    return False
                return pm[qv & ~3:(qv & ~3) + 16] == qm[qv & ~3:(qv & ~3) + 16]
            cmp_lines = pcsx2_reads_beside(args, addr, fn, wf, word(p1, addr) if p1 is not None else None,
                                           cause_reads, level, heap_same)
            if cmp_lines is not None:
                lines.extend(cmp_lines)
            inputs, moved = [], []
            cand = []
            for a in sorted(reads):
                if a >= STACK_FROM or a in timer_words or a == addr or p0 is None or a + 4 > len(p0):
                    continue
                if a < KERNEL_END:
                    continue  # (20/12, 999984: 0x24 "apart") the BIOS kernel's memory: PCSX2's, none in the port
                t = twin(wf, a)
                sz = read_size.get(a, 4)
                if sz < 4:
                    # (20/12, 988: 0x88d3a5 a byte read, its 4-byte word apart by the byte after it) a byte or a half
                    # read compared on its own size only
                    if p0[t:t + sz] == q0[a:a + sz]:
                        if t != a:
                            moved.append((a, t))
                        continue
                if t != a and not apart(wf, a):
                    moved.append((a, t))  # the same value at its twin in PCSX2's heap: not apart
                    continue
                if apart(wf, a):
                    cand.append((a, t))
            # (20/12, 987: 0x88d38c..0x88d3a4 found 0x80 further in PCSX2, 0x88d3a5 next to them taken at its own
            # address, apart, the chain then on it) an input with no twin of its own tried at the shift of the moved
            # inputs near it (within HEAP_OBJECT), the same object read on both sides
            for a, t in cand:
                if t == a and a >= static_end:
                    near = [b - x for x, b in moved if abs(x - a) < HEAP_OBJECT]
                    if near:
                        d = max(set(near), key=near.count)
                        n = read_size.get(a, 4)
                        if a + d + 4 <= len(p0) and (p0[a + d:a + d + n] == q0[a:a + n] if n < 4 else
                                                     not same_but_float_bits(p0[a + d:a + d + 4], q0[a:a + 4])):
                            moved.append((a, a + d))
                            continue
                if t == a and a >= static_end:
                    # (20/12, 989: 0x89ab2f, a byte of an object PCSX2 has elsewhere, no moved input near it) the
                    # port's 32 bytes around it looked for in PCSX2's memory nearby: found once, the same object there
                    lo_b, hi_b = max(0, a - 16), a + 16
                    ctx = q0[lo_b:hi_b]
                    if ctx.count(0) < len(ctx) // 2:
                        found, start = [], max(0, lo_b - MOVED_SPAN)
                        while len(found) < 2:
                            i = p0.find(ctx, start, min(len(p0), hi_b + MOVED_SPAN))
                            if i < 0:
                                break
                            found.append(i)
                            start = i + 1
                        if len(found) == 1:
                            moved.append((a, found[0] + (a - lo_b)))
                            continue
                inputs.append((first_apart(a, wf) or wf, a, word(p0, t), word(q0, a)))
            if moved:
                lines.append(f'CAUSE {level}: {len(moved)} input(s) at another address in PCSX2\'s heap (its twin through the '
                             f'pointers, the same value), not apart: ' + ' '.join(f'0x{a:x}->0x{b:x}' for a, b in moved[:8]))
            lines.append(f'CAUSE {level}: 0x{addr:x} went apart during the port\'s frame {wf}, written by function '
                         f'0x{fn:x} (called from 0x{caller}), {len(writes)} write(s) then ({before}); the function read '
                         f'{len(reads)} word(s) then, {len(inputs)} already apart before the frame'
                         + (':' if inputs else ''))
            if level == 0:
                args._cause_inputs_apart = len(inputs)
            for f_in, a, x, y in sorted(inputs)[:12]:
                lines.append(f'    0x{a:x}: PCSX2 {x:08x} / the port {y:08x} (apart since the port\'s frame {f_in})')
            if not inputs and last_v:
                # (22/12, 0-2-cause-trace-1e3d18-1353-b: 0x1e3d18 "wrote another value from the same inputs", its trace
                # with no float operation at all: 0x4d9980 stored by an sq at 0x1e3dd8 of 16 bytes just read by an lq,
                # a copy) the value written is one the function read in the frame: a copy, its source followed (read
                # then, it may hold another value at the frame's end: its own window then tells)
                src = next((a for a, v in reads.items() if v == last_v and a != addr and a < STACK_FROM
                            and a not in seen), None)
                if src is not None:
                    lines.append(f'CAUSE {level}: 0x{addr:x}\'s value {last_v:08x} is the one 0x{fn:x} read at 0x{src:x} '
                                 f'in the frame: a copy, not a computation; its source followed')
                    seen.add(src)
                    addr = src
                    continue
            if not inputs and getattr(args, '_pairing_invalid', False):
                lines.append(f'CAUSE: CHECK: PCSX2\'s loads not set beside the port\'s (not the same code): 0x{fn:x} '
                             f'not concluded; the step made again with all the game\'s code watched')
                break
            if not inputs:
                where = f'0x{callee:x} (called before 0x{fn:x})' if callee is not None else f'0x{fn:x}'
                # (22/12, A184: "the same inputs" said of 0x102fd0 at 1405, its input 0x4d9950 rewritten earlier in the
                # frame and apart when read: the words are compared as they were before the frame, not when read)
                lines.append(f'CAUSE: function {where} wrote another value at the port\'s frame {wf} from inputs the '
                             f'same before the frame: a computation that differs, an input written earlier in the frame '
                             f'and apart when read (its read watch step tells), or a register (its trace step tells)')
                # (20/12, Harry: the tracing does it, not by hand) the next step queued by itself: the same cause with
                # PCSX2's trace of the function (its instructions, registers, VU0) at that frame, its loads watched
                if (not getattr(args, 'cause_no_auto', False) and '--bench-pcsx2' in sys.argv
                        and not getattr(args, 'pcsx2_trace', None)):
                    t_fn = callee if callee is not None else fn
                    nxt_cmd = [x for x in sys.argv[1:]]
                    for opt in ('--pcsx2-trace', '--pcsx2-watch-read', '--cause-depth', '--store-regs', '--cause-reg', '--cause-writer'):
                        while opt in nxt_cmd:
                            j = nxt_cmd.index(opt)
                            del nxt_cmd[j:j + 2]
                    nxt_cmd = [x for x in nxt_cmd if x != '--cause-no-auto']
                    nxt_cmd += ['--cause-depth', '1', '--cause-no-auto',
                                '--pcsx2-trace', f'{t_fn:x}-{t_fn + 0x400:x}@{wf}',
                                # (21/12) with the registers at the word's stores on both sides (the inputs passed in
                                # registers, never in memory) when the writer is the function traced
                                ] + (['--store-regs', f'{addr:x}@{wf}:{t_fn:x}-{t_fn + 0x400:x}'] if callee is None
                                     else []) + [
                                '--pcsx2-watch-read', f'0:2000000:100000-400000@{wf}']
                    qdir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'queue')
                    qname = f'0-cause-trace-{t_fn:x}-{wf}.cmd'
                    try:
                        if not step_done(qdir, qname):
                            with open(os.path.join(qdir, qname), 'w', encoding='utf-8') as fh:
                                fh.write('replay.py ' + ' '.join(nxt_cmd) + '\n')
                            lines.append(f'CAUSE: the next step queued by itself: queue/{qname} (PCSX2\'s trace of '
                                         f'0x{t_fn:x} at {wf}: its instructions and registers, set beside the port\'s)')
                    except OSError:
                        pass
                break
            nxt = [(f_in, a) for f_in, a, _, _ in sorted(inputs) if a not in seen]
            if not nxt:
                lines.append('CAUSE: the inputs already followed (a loop): stopped')
                break
            addr = nxt[0][1]
        else:
            lines.append(f'CAUSE: {args.cause_depth} steps done (--cause-depth {args.cause_depth} asked), the start not reached')
    except (SystemExit, OSError) as e:
        lines.append(f'CAUSE: stopped ({str(e)[:160]})')
    finally:
        args.port_env = saved
    print('\n'.join(l for l in lines if l.startswith(('CAUSE', '    0x'))), flush=True)

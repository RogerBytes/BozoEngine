"""The bench's replay.py, in parts (M2d, 02/01/2027): timings measured on PCSX2's and the port's logs (IOP, pad RPC, loader, modules, kernel)."""
import glob
import collections
import contextlib
import os
import re
import replay_common  # noqa: E402
from replay_common import _re_match, _re_search, cached_lines  # noqa: E402,F401


def measure_iop(path):
    """(29/12, the bench's rule: no value set by hand) the IOP's timing from a PCSX2 event log (its fork's: vsyncs,
    the drive's reads, the RPC calls sent, the ADX driver's AutoDMA blocks), in IOP cycles: the vblank's work before
    cdvdman serves a read called early in the field (the median drive start after the vblank, no ADX block before
    it), the more when an ADX block lands in that work, a call's time to the drive when the IOP is free (the median of
    the drive start less its call, for calls after the work), and the module loader's pieces (the commonest length of
    reads that follow each other on the disc, and the median gap from one's end to the next's start). None for what
    the log cannot tell."""
    import bisect
    import statistics
    vs, reads, dones, blocks, calls = [], [], [], [], []
    try:
        for line in open(path, errors='replace'):
            if not line.startswith('frame '):
                continue
            m = _re_match(r'frame \d+ vsync iop (\d+)', line)
            if m:
                vs.append(int(m.group(1)))
                continue
            m = _re_match(r'frame \d+ cdread lsn (\d+) sectors (\d+) iop (\d+)', line)
            if m:
                reads.append((int(m.group(3)), int(m.group(1)), int(m.group(2))))
                continue
            m = _re_match(r'frame \d+ cdreaddone lsn (\d+) iop (\d+)', line)
            if m:
                dones.append((int(m.group(2)), int(m.group(1))))
                continue
            m = _re_match(r'frame \d+ adma core 1 bytes \d+ iopcyc (\d+)', line)
            if m:
                blocks.append(int(m.group(1)))
                continue
            if ' dma-out sif1 ' in line and ' 8000000a ' in line and ' cyc ' in line:
                m = _re_match(r'frame \d+ dma-out sif1 addr 0x[0-9a-f]+ size \d+ words((?: [0-9a-f]{8})+)', line)
                w = [int(x, 16) for x in m.group(1).split()] if m else []
                if len(w) >= 14 and w[6] == 0x8000000A:
                    calls.append((int(line.rsplit(' cyc ', 1)[1]) // 8, w[12], w[13]))
    except OSError:
        return None
    # the drive's read request: the RPC call (function, size) that comes right before most reads (the game's sceCdRead
    # through cdvdfsv); reads after another call (the IOP's own module loader, the BIOS) are not the game's
    import collections
    times = [c[0] for c in calls]
    sig = collections.Counter()
    read_times = [r[0] for r in reads]
    for k, (t, fno, size) in enumerate(calls):
        # a read request is answered by one read: the calls followed by exactly one read before the next call (the
        # module loader's call is followed by a file's many pieces)
        nxt = times[k + 1] if k + 1 < len(times) else float('inf')
        a, b = bisect.bisect_left(read_times, t), bisect.bisect_left(read_times, nxt)
        if b - a == 1:
            sig[(fno, size)] += 1
    if not sig:
        return None
    read_call = sig.most_common(1)[0][0]
    all_calls = list(calls)
    calls = [c[0] for c in calls if c[1:] == read_call]
    if len(vs) < 3 or not reads:
        return None
    out = {}
    early, delayed, free = [], [], []
    for t, lsn, n in reads:
        i = bisect.bisect_right(vs, t) - 1
        k = bisect.bisect_right(calls, t) - 1
        if i < 0 or k < 0:
            continue
        vb, call = vs[i], calls[k]
        field = vs[i + 1] - vb if i + 1 < len(vs) else vs[i] - vs[i - 1]
        if not (0 <= t - call < field // 4):
            continue  # the drive not started by that call (another driver's, the BIOS's)
        j = bisect.bisect_left(blocks, vb)
        block = blocks[j] - vb if blocks and blocks[0] < vb and j < len(blocks) else None
        if call - vb < 0 or call - vb > field // 2:
            continue
        if block is not None and block < t - vb:
            delayed.append((t - vb, block))
        early.append((t - vb, call - vb, block))
    base = [d for d, c, b in early if (b is None or b > d)]
    if base:
        work = int(statistics.median(base))
        out['PS2X_CD_IOP_WORK'] = work
        late = [d for d, b in delayed if b < work]
        if late:
            out['PS2X_CD_IOP_ADX'] = int(statistics.median(late)) - work
        for t, lsn, n in reads:
            i = bisect.bisect_right(vs, t) - 1
            k = bisect.bisect_right(calls, t) - 1
            if i < 0 or k < 0:
                continue
            vb, call = vs[i], calls[k]
            if call - vb > work and 0 <= t - call < 20000:
                free.append(t - call)
        if free:
            out['PS2X_CD_IOP_CALL'] = int(statistics.median(free))
    # the loader's pieces: a read starting where the one before ended
    # (29/12, A730: the game's own long reads, split into 64-sector pieces by its driver, outnumbered the loader's)
    # only the reads made under one call of another kind than the game's read call, several of them (the module
    # loader's: one call, a file's pieces)
    ends = {lsn: t for t, lsn in dones}
    pieces, gaps = [], []
    all_times = [c[0] for c in all_calls]
    for (t0, l0, n0), (t1, l1, n1) in zip(reads, reads[1:]):
        k0, k1 = bisect.bisect_right(all_times, t0) - 1, bisect.bisect_right(all_times, t1) - 1
        if k0 < 0 or k0 != k1 or all_calls[k0][1:] == read_call:
            continue
        if l1 == l0 + n0 and (l1 in ends):
            pieces.append(n0)
            gaps.append((t1 - ends[l1], n0))
    if pieces:
        common = statistics.mode(pieces)
        g = [d for d, n in gaps if n == common and 0 < d < 200000]
        if g:
            out['PS2X_CD_MODULE_PIECE'] = common
            out['PS2X_CD_MODULE_GAP'] = int(statistics.median(g))
    out['_samples'] = {'sig': read_call, 'base': base, 'delayed': delayed, 'free': free, 'gaps': [d for d, n in gaps], 'pieces': pieces}
    out['_counts'] = f'read call fno {read_call[0]} size {read_call[1]}; {len(base)} reads after the vblank, {len(delayed)} with an ADX block, {len(free)} called when free, {len(pieces)} pieces'
    return out


def port_module_sectors(runs_dir):
    """(29/12, A778) the files the port's own loader reads (its newest timing pass's "event cdmodule" lines): their
    first sectors; empty when no pass logged them yet."""
    logs = sorted(glob.glob(os.path.join(runs_dir, '*-timing', 'port.log')), key=os.path.getmtime, reverse=True)
    for log in logs[:3]:
        found = {}
        for l in open(log, errors='replace'):
            m = _re_search(r'event cdmodule \S+ sectors (\d+)-(\d+)', l)
            if m:
                found[int(m.group(1))] = int(m.group(2))
        if found:
            return found
    return {}


def port_pad_calls(runs_dir):
    """(29/12, A787) the port's native libpad calls of its boot (its newest timing pass's "event padcall" lines): the
    calls that send a request to padman on the console, in order."""
    # (01/01/2027, B079: the timing passes now start from a state near the difference, with no boot in their logs; once
    # the newest three were such passes the calls were lost and PS2X_PAD_RPC_TIMES left out) the calls last found kept
    # in runs/<game>/port_pad_calls.txt, used when no newer log has them
    kept = os.path.join(runs_dir, 'port_pad_calls.txt')
    logs = sorted(glob.glob(os.path.join(runs_dir, '*-timing', 'port.log')), key=os.path.getmtime, reverse=True)
    for log in logs[:3]:
        calls = []
        for l in open(log, errors='replace'):
            m = _re_search(r'event padcall (scePadInit|scePadPortOpen) ee', l)
            if m:
                calls.append(m.group(1))
            elif calls and 'event padcall' in l:
                break  # the boot's sequence ends at the first other call
        if calls:
            try:
                with open(kept, 'w', encoding='utf-8') as fh:
                    fh.write('\n'.join(calls) + '\n')
            except OSError:
                pass
            return calls
    if os.path.isfile(kept):
        return [l.strip() for l in open(kept, encoding='utf-8') if l.strip() in ('scePadInit', 'scePadPortOpen')]
    return []


def measure_pad_rpc(path, calls):
    """(29/12, A787) padman's requests in PCSX2's event log (the SIF1 packets 8000000a to a client bound to
    0x80000100 or 0x80000101, in the boot's first 600 vsyncs), each one's wait (its packet to the next SIF0 transfer,
    EE cycles), paired with the port's calls from the last back (the first call keeps the requests left over: libpad's
    init sends more than one); each function's total wait, median over its calls. None when nothing to pair."""
    import statistics
    if not calls:
        return None
    binds, reqs, sif0 = {}, [], []
    try:
        for l in open(path, errors='replace'):
            f_ = _re_match(r'frame (\d+) ', l)
            if f_ and int(f_.group(1)) > 600:
                break
            if ' dma sif0 ' in l:
                m = _re_search(r' cyc (\d+)', l)
                if m:
                    sif0.append(int(m.group(1)))
                continue
            if ' dma-out sif1 ' not in l:
                continue
            m = _re_search(r' words((?: [0-9a-f]{8})+)', l)
            c = _re_search(r' cyc (\d+)', l)
            w = [int(x, 16) for x in m.group(1).split()] if m else []
            if len(w) < 13:
                continue
            if w[6] == 0x80000009:
                binds[w[11]] = w[12]
            elif w[6] == 0x8000000A and c and binds.get(w[11]) in (0x80000100, 0x80000101):
                reqs.append(int(c.group(1)))
    except OSError:
        return None
    waits = []
    for t in reqs:
        nxt = next((x for x in sif0 if x > t), None)
        if nxt is None:
            return None
        waits.append(nxt - t)
    if len(waits) < len(calls):
        return None
    extra = len(waits) - len(calls)
    per = {}
    for i, name in enumerate(calls):
        part = waits[:extra + 1] if i == 0 else [waits[extra + i]]
        per.setdefault(name, []).append(sum(part))
    return {k: int(statistics.median(v)) for k, v in per.items()}


def measure_loader_gap(path, piece, files=None):
    """(29/12, A776) the IOP's module loader in PCSX2's event log (its first 400 reads): within a file read in pieces
    of PS2X_CD_MODULE_PIECE sectors, each next piece's command less the piece before's end ("cdreaddone"), in IOP
    cycles; their median. None when nothing to measure."""
    import statistics
    if not piece:
        return None
    # (A778: the BIOS's loader, before the game's IOP reset, waits 12,964 IOP cycles between two pieces, the game's
    # 15,625: the pieces of the files the port's own loader reads, when known)
    reads, gaps, last_done, file_start = [], [], None, None
    try:
        for l in open(path, errors='replace'):
            # (A777: the first 400 reads ended in the BIOS's, before the game's loader) the boot's first 600 vsyncs
            f_ = _re_match(r'frame (\d+) ', l)
            if f_ and int(f_.group(1)) > 600:
                break
            m = _re_match(r'frame \d+ cdread lsn (\d+) sectors (\d+) iop (\d+)', l)
            if m:
                lsn, n, iop = int(m.group(1)), int(m.group(2)), int(m.group(3))
                contiguous = reads and lsn == reads[-1][0] + reads[-1][1]
                if not contiguous or (files and lsn in files):
                    file_start = lsn
                if contiguous and last_done is not None and reads[-1][1] == piece and \
                        (not files or file_start in files):
                    gaps.append((iop - last_done) & 0xffffffff)
                reads.append((lsn, n))
                last_done = None
                continue
            m = _re_match(r'frame \d+ cdreaddone lsn \d+ iop (\d+)', l)
            if m:
                last_done = int(m.group(1))
    except OSError:
        return None
    gaps = [g for g in gaps if g < 1 << 24]
    return int(statistics.median(gaps)) if gaps else None


def measure_module_start(path, piece=0, files=None):
    """(29/12, A771) the IOP's module loader in PCSX2's event log (the boot, before the game's first own read): a file
    read in pieces (each read the sectors after the one before), then the next file's first read. A module's start =
    the next read's command less its last piece's end (its "cdreaddone", turned to EE cycles by the vsync before it,
    8 EE cycles an IOP cycle): what the IOP spent starting it before the loader's next read. By the module's first
    sector; None when nothing to measure."""
    reads, dones, vs, adds = [], {}, [], []
    try:
        for l in open(path, errors='replace'):
            # (A779: CRI_ADXI, the last module, followed by the game's own read) the game's next step after a file:
            # its handlers added (AddIntcHandler) too
            m = _re_match(r'frame (\d+) syscall 0x10 .* ee (\d+)', l)
            if m and int(m.group(1)) <= 600:
                adds.append(int(m.group(2)))
                continue
            m = _re_match(r'frame (\d+) vsync iop (\d+) ee (\d+)', l)
            if m:
                vs.append((int(m.group(2)), int(m.group(3))))
                continue
            m = _re_match(r'frame (\d+) cdread lsn (\d+) sectors (\d+) iop (\d+) ee (\d+)', l)
            if m:
                if int(m.group(1)) > 600:  # (A777) the boot's first 600 vsyncs, not the first 400 reads
                    break
                reads.append((int(m.group(2)), int(m.group(3)), int(m.group(5))))
                continue
            m = _re_match(r'frame (\d+) cdreaddone lsn (\d+) iop (\d+)', l)
            if m and vs:
                iop = int(m.group(3))
                v_iop, v_ee = vs[-1]
                dones[len(reads) - 1] = v_ee + ((iop - v_iop) & 0xffffffff) * 8
    except OSError:
        return None
    if files:
        # (A778: a file's pieces end 7 then 1 sector where the next file starts on the next sector: contiguity is no
        # file's bound) the files the port's own loader reads, by their sectors: a file's start = the next read's
        # command less its last read's end, when that next read is the loader's (a file's or a one-sector directory
        # read before one)
        def owner(lsn):
            return next((a for a, b in files.items() if a <= lsn <= b), None)
        table = {}
        for i, (lsn, n, ee) in enumerate(reads):
            a = owner(lsn)
            if a is None or i + 1 >= len(reads) or owner(reads[i + 1][0]) == a or i not in dones:
                continue
            nxt = reads[i + 1]
            loader_next = owner(nxt[0]) is not None or (nxt[1] == 1 and i + 2 < len(reads) and owner(reads[i + 2][0]) is not None)
            if lsn + n - 1 != files[a]:
                continue
            if loader_next:
                gap = nxt[2] - dones[i]
            else:
                # the last module before the game's own work: up to the game's next step (a handler added before the
                # next read), else not measured
                step = next((e for e in adds if dones[i] < e < nxt[2]), None)
                if step is None:
                    continue
                gap = step - dones[i]
            if 0 < gap < 1 << 31:
                table[a] = gap  # the last time the file was loaded before the difference's window
        return table or None
    if not piece:
        return None
    # (A772: the game's own reads, in 64-sector pieces, and the last module before the game's first read, measured as
    # modules: 26 M EE cycles after CRI_ADXI, the game's init) the loader's files only: read in more than one piece,
    # every piece but the last the loader's piece (PS2X_CD_MODULE_PIECE); and only when the loader's next read
    # follows (a next module's piece, or a directory read of one sector right before one)
    runs, k = [], 0
    while k < len(reads):
        first = k
        while k + 1 < len(reads) and reads[k + 1][0] == reads[k][0] + reads[k][1]:
            k += 1
        runs.append((first, k))
        k += 1
    def loader(r):
        a, b = r
        return b > a and all(reads[i][1] == piece for i in range(a, b)) and reads[b][1] <= piece
    table = {}
    for i, r in enumerate(runs):
        if not loader(r) or r[1] not in dones or i + 1 >= len(runs):
            continue
        nxt = runs[i + 1]
        follows = loader(nxt) or (nxt[0] == nxt[1] and reads[nxt[0]][1] == 1 and i + 2 < len(runs) and loader(runs[i + 2]))
        if not follows:
            continue
        gap = reads[nxt[0]][2] - dones[r[1]]
        if 0 < gap < 1 << 31:
            table.setdefault(reads[r[0]][0], gap)
    return table or None



def port_time_line(log):
    """(01/01/2027, M2c, B063: 5100 fields in 101 s, the IOP 38 s of it) where the port's pass spent the PC's time: its
    [bench-iop] profile lines (PS2X_BENCH_IOP_PROFILE, set for every pass: port.py SETTINGS) summed: the IOP's emulation
    (its sound apart) and the rest (the game, its pictures, the waits), by the game's fields."""
    wall = iop = snd = 0.0
    n = 0
    try:
        for l in open(log, errors='replace'):
            m = _re_search(r'profile vblank \d+: ([\d.]+) s for 50 fields, the IOP ([\d.]+) s \(its sound ticks ([\d.]+) s\)', l)
            if m:
                n += 1
                wall += float(m.group(1))
                iop += float(m.group(2))
                snd += float(m.group(3))
    except OSError:
        pass
    if not n or wall <= 0:
        return 'PORT TIME: not measured (no profile lines in the port\'s log)'
    fields = 50 * n
    return (f'PORT TIME: {fields} fields in {wall:.0f} s ({fields / wall:.0f} fields/s, the console 50): the IOP '
            f'{100 * iop / wall:.0f} %' + (f' (its sound {100 * snd / wall:.0f} %)' if snd else '') + ', the rest (the game, its pictures, the waits) '
            f'{100 * (wall - iop) / wall:.0f} %; {1000 * (wall - iop) / fields:.1f} ms and {1000 * iop / fields:.1f} ms a field')


def measured_file(game, args, name):
    """(31/12, A984/A997: the recording a983rec given partie20's boot phase and clock, its boot 50 vsyncs shorter in
    PCSX2) a file the bench measures on a recording's reference (boot_phase.txt, boot_clock.txt): one per recording,
    runs/<game>/measured/<recording>/<name>."""
    folder = os.path.join(game['runs'], 'measured', getattr(args, 'name', None) or replay_common.RECORDING or 'default')
    os.makedirs(folder, exist_ok=True)
    return os.path.join(folder, name)

def iop_timing_env(args, game, lines):
    """(29/12) the IOP rules' values (PS2X_CD_IOP_*, PS2X_CD_MODULE_*) given to the port, measured, never set by hand:
    the bench's own file (runs/<game>/iop_timing.txt) when it is there, else measured from the newest PCSX2 event log
    of the game's runs; the rules stay off in the engine when nothing could be measured."""
    env = list(getattr(args, 'port_env', None) or [])
    # (29/12, A766: under PS2X_PCSX2_LIKE the IOP rules were on without their values, "its rules off" in port.log, the
    # port's first read 7 vsyncs ahead) the rules' set turned on also by PS2X_PCSX2_LIKE=1
    if not any(e.startswith(('PS2X_CD_IOP_MOMENT=1', 'PS2X_CD_SEARCH_TIMED=1', 'PS2X_CD_MODULE_TIMED=1',
                             'PS2X_PCSX2_LIKE=1')) for e in env):
        return
    path = os.path.join(game['runs'], 'iop_timing.txt')
    values = {}
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            k, _, v = line.strip().partition('=')
            if k.startswith('PS2X_') and (v.isdigit() or re.fullmatch(r'\d+:\d+(,\d+:\d+)*', v)):
                values[k] = v
    if not values or len([k for k in values if k != 'PS2X_CD_MODULE_START']) < 5:
        # every PCSX2 event log of the game's runs (newest first, 20 at most) pooled: the read call that comes before
        # most of their reads, then each value's median over all the logs' samples
        import collections
        import statistics
        # (29/12, A767) the references' logs too (reference/NAME/<PCSX2's commit>/)
        logs = sorted(glob.glob(os.path.join(game['runs'], '*pcsx2*', 'pcsx2_events.txt')) +
                      glob.glob(os.path.join(game['runs'], 'reference', '*', '*', 'pcsx2_events.txt')),
                      key=os.path.getmtime, reverse=True)[:20]
        found = [m['_samples'] for m in (measure_iop(log) for log in logs) if m and '_samples' in m]
        sigs = collections.Counter()
        for f in found:
            sigs[f['sig']] += len(f['base'])  # the game's reads come with the vblank's work (the loader's do not)
        if sigs:
            sig = sigs.most_common(1)[0][0]
            pool = collections.defaultdict(list)
            for f in found:
                pool['gaps'] += f['gaps']
                pool['pieces'] += f['pieces']
                if f['sig'] == sig:
                    for k in ('base', 'delayed', 'free'):
                        pool[k] += f[k]
            values = {}
            if pool['base']:
                work = int(statistics.median(pool['base']))
                values['PS2X_CD_IOP_WORK'] = str(work)
                late = [d for d, b in pool['delayed'] if b < work]
                if late:
                    values['PS2X_CD_IOP_ADX'] = str(int(statistics.median(late)) - work)
            if pool['free']:
                values['PS2X_CD_IOP_CALL'] = str(int(statistics.median(pool['free'])))
            if pool['pieces']:
                values['PS2X_CD_MODULE_PIECE'] = str(statistics.mode(pool['pieces']))
                values['PS2X_CD_MODULE_GAP'] = str(int(statistics.median(g for g in pool['gaps'] if 0 < g < 200000)))
            with open(path, 'w', encoding='utf-8') as fh:
                fh.write(f'# measured by replay.py (measure_iop) over {len(found)} PCSX2 event logs: read call fno {sig[0]} '
                         f'size {sig[1]}; {len(pool["base"])} reads after the vblank, {len(pool["delayed"])} with an ADX '
                         f'block, {len(pool["free"])} called when free, {len(pool["pieces"])} pieces\n')
                fh.writelines(f'{k}={v}\n' for k, v in values.items())
    # (29/12, A771: the boot's modules loaded 13.6 M EE cycles quicker in the port, the gaps between two modules: the
    # IOP running each module's start in PCSX2, natively at once in the port) each module's start measured on the
    # references' logs, in EE cycles, by its first sector (PS2X_CD_MODULE_START), never set by hand
    # (A772: a value kept in the file outlives a fix of its measure) measured again at each run, from the newest
    # reference (its first 600 vsyncs), never kept in iop_timing.txt
    values.pop('PS2X_CD_MODULE_START', None)
    # (29/12, A776: the loader's gap between two pieces of a file 15,600-16,300 IOP cycles in the boot, against the
    # 12,964 of the pooled measure, which mixed other reads: the port's read-ahead a sector short at each piece) the
    # gap measured on the loader's own files of the newest reference, again at each run
    refs_ = sorted(glob.glob(os.path.join(game['runs'], 'reference', '*', '*', 'pcsx2_events.txt')),
                   key=os.path.getmtime, reverse=True)
    gap_ = measure_loader_gap(refs_[0], int(values.get('PS2X_CD_MODULE_PIECE', 0) or 0),
                              port_module_sectors(game['runs'])) if refs_ else None
    if gap_:
        values['PS2X_CD_MODULE_GAP'] = str(gap_)
    # (29/12, A787) libpad's waits for padman, measured on the newest reference, paired with the port's calls
    pad_ = measure_pad_rpc(refs_[0], port_pad_calls(game['runs'])) if refs_ else None
    if pad_:
        values['PS2X_PAD_RPC_TIMES'] = ','.join(f'{k}:{v}' for k, v in sorted(pad_.items()))
    # (31/12, the EE time brick: PCR0 7,821 cycles more in the port between the seed's counters' set and stop, the
    # port's native kernel charging nothing for a call) each kernel call's time in the console's kernel, measured on
    # the newest reference (PCSX2's BENCH_KERNEL_TIMES lines), again at each run (rule 1)
    kernel_path_ = os.path.join(os.path.dirname(refs_[0]), 'kernel_times.txt') if refs_ else ''
    if os.path.isfile(kernel_path_):
        for line in open(kernel_path_, encoding='utf-8'):
            k, _, v = line.strip().partition('=')
            if k == 'PS2X_KERNEL_CYCLES' and re.fullmatch(r'\d+:\d+(,\d+:\d+)*', v):
                values[k] = v
    elif refs_:
        kernel_ = measure_kernel_times(refs_[0])
        if kernel_:
            values['PS2X_KERNEL_CYCLES'] = ','.join(f'{k}:{v}' for k, v in sorted(kernel_.items()))
    refs = sorted(glob.glob(os.path.join(game['runs'], 'reference', '*', '*', 'pcsx2_events.txt')),
                  key=os.path.getmtime, reverse=True)
    table = measure_module_start(refs[0], int(values.get('PS2X_CD_MODULE_PIECE', 0) or 0),
                                 port_module_sectors(game['runs'])) if refs else None
    if table:
        values['PS2X_CD_MODULE_START'] = ','.join(f'{k}:{v}' for k, v in sorted(table.items()))
    # (29/12, A781) the port's first vblank, measured by follow_steps on the last run (rule 1)
    phase_path = measured_file(game, args, 'boot_phase.txt')
    if os.path.isfile(phase_path):
        for line in open(phase_path, encoding='utf-8'):
            k, _, v = line.strip().partition('=')
            if k == 'PS2X_BOOT_VBLANK_PHASE' and v.isdigit():
                values[k] = v
    # (30/12, A920-A922) the console's clocks at the game's start, measured by compare_seeds on the last run (rule 1)
    clock_path = measured_file(game, args, 'boot_clock.txt')
    if os.path.isfile(clock_path):
        for line in open(clock_path, encoding='utf-8'):
            k, _, v = line.strip().partition('=')
            if k in ('PS2X_BOOT_CLOCK', 'PS2X_BOOT_T3_LINES') and v.lstrip('-').isdigit():
                values[k] = v
    given = [k for k in values if not any(e.startswith(k + '=') for e in env)]
    args.port_env = env + [f'{k}={values[k]}' for k in given]
    lines.append('the IOP\'s timing (measured, ' + path + '): ' + (', '.join(f'{k}={values[k]}' for k in sorted(values))
                                                              or 'nothing measured yet: its rules stay off'))
    print(lines[-1], flush=True)


def measure_kernel_times(events_path, limit=4000000):
    """(31/12) each kernel call's time in the console's kernel: PCSX2's "ksys" line (the call's entry) paired with the
    "eret" after it (the return to the program), EE cycles. Only the calls that come back where that call usually comes
    back (no thread switched in between); the median of each call number with 8 samples or more. None without
    BENCH_KERNEL_TIMES lines (an older reference)."""
    import collections
    import statistics
    samples = collections.defaultdict(list)  # (call, eret target) -> times
    open_ = None
    seen = False
    with contextlib.nullcontext(cached_lines(events_path)) as fh:
        for i, line in enumerate(fh):
            if limit is not None and i > limit:
                break
            if ' ksys ' in line:
                m = _re_match(r'frame \d+ ksys 0x([0-9a-f]+) ra 0x[0-9a-f]+ ee (\d+)', line)
                if m:
                    open_ = (int(m.group(1), 16), int(m.group(2)))
                    seen = True
            elif ' kint ' in line:
                open_ = None  # an interrupt's own kernel time is not a call's
            elif ' eret ' in line and open_:
                m = _re_match(r'frame \d+ eret to 0x([0-9a-f]+) ee (\d+)', line)
                if m:
                    samples[(open_[0], int(m.group(1), 16))].append((int(m.group(2)) - open_[1]) & 0xFFFFFFFF)
                open_ = None
    if not seen:
        return None
    by_call = collections.defaultdict(list)
    for (call, _to), times in samples.items():
        by_call[call].append(times)
    out = {}
    for call, groups in by_call.items():
        times = max(groups, key=len)  # where the call usually comes back: no other thread run
        if len(times) >= 8:
            out[call] = int(statistics.median(times))
    return out or None

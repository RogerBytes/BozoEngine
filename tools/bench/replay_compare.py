"""The bench's replay.py, in parts (M2d, 02/01/2027): the comparisons of a follow (pictures, sound, journal, disc, SIF, activity, RPC calls)."""
import collections
import contextlib
import json
import os
import re
import struct
import sys
import time
import replay_common  # noqa: E402
from replay_common import (  # noqa: E402,F401
    ACTIVITY_BY_DESIGN, DMAC_CAUSES, INTC_CAUSES, IOP_CAUSES, LEARNED_FILE, PORT_STATE_CHECK, _DISC_NAMES, _SOUND,
    _re_match, _re_search, cached_lines)
from replay_port import port_build_stamp, port_replay_run  # noqa: E402,F401
import probe  # noqa: E402
import ps2_disc  # noqa: E402


def pad_polls(events):
    """(30/12, A902: PCSX2's input recording's frames run 4 to 6 ahead of its vsyncs: a stick nudge of the recording's
    frame 492 read by the game at vsync 488, keyed 4 vsyncs late in the port) the pad's polls PCSX2 logs (the bench's
    PCSX2 from 5560f1f: "padcmd slot 0 cmd 0x42 ... buttons B sticks a b c d"): {vsync: its first 6 bytes}"""
    out = {}
    if not os.path.isfile(events):
        return out
    pat = re.compile(r'frame (\d+) padcmd slot 0 cmd 0x42 .* buttons ([0-9a-f]{4}) sticks ([0-9a-f]{2}) ([0-9a-f]{2}) '
                     r'([0-9a-f]{2}) ([0-9a-f]{2})')
    with contextlib.nullcontext(cached_lines(events)) as fh:
        for line in fh:
            if ' padcmd ' not in line:
                continue
            m = pat.match(line)
            if m:
                b = int(m.group(2), 16)
                out[int(m.group(1))] = bytes([b >> 8, b & 0xFF] + [int(m.group(k), 16) for k in range(3, 7)])
    return out


def console_language_check(port_log):
    """(30/12, A904-A905: the port in English, PCSX2 in French; found by hand in the NVM's bytes) the language each side's
    console gives the game: PCSX2's from the NVM beside its BIOS (PCSX2.ini [Folders] Bios, [Filenames] BIOS), the
    port's from its log's OSD line. The NVM's second configuration block is at 0x2B0 (BIOS v1.70 and later), its
    language the low 5 bits of the block's byte 0x11."""
    nvm = None
    folder = probe.get_ini(probe.INI, 'Folders', 'Bios')
    name = probe.get_ini(probe.INI, 'Filenames', 'BIOS')
    if folder and name:
        if not os.path.isabs(folder):
            folder = os.path.join(os.path.dirname(os.path.dirname(probe.INI)), folder)
        for ext in ('.NVM', '.nvm'):
            path = os.path.join(folder, os.path.splitext(name)[0] + ext)
            if os.path.exists(path):
                nvm = open(path, 'rb').read()
                break
    pcsx2 = nvm[0x2B0 + 0x11] & 0x1F if nvm and len(nvm) >= 0x2C2 else None
    port = None
    try:
        for l in cached_lines(port_log):
            m = _re_search(r"the OSD settings from the console's NVM: \S+ \(language (\d+)", l)
            if m:
                port = int(m.group(1))
                break
    except OSError:
        pass
    if pcsx2 is None or port is None:
        return f'console language: PCSX2 {pcsx2 if pcsx2 is not None else "unknown"}, the port ' \
               f'{port if port is not None else "unknown"} (not compared)'
    if pcsx2 != port:
        return f'LANGUAGE APART: PCSX2\'s console gives the game language {pcsx2} (its NVM), the port\'s {port}'
    return f'console language: {port} on both sides'


def picture_apart(ar, br, width, cols=8, rows_=6):
    """(30/12, A904-A905: the port's sheets without their backgrounds and scaled otherwise, seen by hand) two pictures of
    the same size compared: the mean of |PCSX2 - the port| over every pixel's luminance (0-100 % of full scale), and
    the cell of a cols x rows grid most apart, with each side's mean luminance there. No tolerance: any non-zero mean
    is apart; the number says how much."""
    height = min(len(ar), len(br))
    if not height or not width:
        return None
    cell = [[[0, 0] for _ in range(cols)] for _ in range(rows_)]
    counts = [[0] * cols for _ in range(rows_)]
    total = 0
    for y in range(height):
        ra, rb = ar[y], br[y]
        cy = y * rows_ // height
        for x in range(width):
            i = x * 3
            la = (ra[i] * 299 + ra[i + 1] * 587 + ra[i + 2] * 114) // 1000
            lb = (rb[i] * 299 + rb[i + 1] * 587 + rb[i + 2] * 114) // 1000
            total += abs(la - lb)
            c = cell[cy][x * cols // width]
            c[0] += la
            c[1] += lb
            counts[cy][x * cols // width] += 1
    worst = None
    for r in range(rows_):
        for c in range(cols):
            n = counts[r][c] or 1
            a, b = cell[r][c][0] / n, cell[r][c][1] / n
            if worst is None or abs(a - b) > worst[0]:
                worst = (abs(a - b), c, r, a, b)
    return 100.0 * total / (255.0 * width * height), worst


def _sound_bytes(path, start, count):
    """(01/01/2027, M2c) `count` stereo samples' bytes of a bench sound file from sample `start` (whole samples only),
    the file read once and kept (it was opened again for each field, 40 000 times a test)"""
    st = os.stat(path)
    hit = _SOUND.get(path)
    if not hit or hit[0] != (st.st_size, st.st_mtime_ns):
        with open(path, 'rb') as f:
            hit = _SOUND[path] = ((st.st_size, st.st_mtime_ns), f.read())
        while len(_SOUND) > 2:
            _SOUND.pop(next(iter(_SOUND)))
    if start < 0:
        raise OSError(f'{path}: a negative sample {start}')
    data = hit[1][start * 4:(start + count) * 4]
    return data[:len(data) // 4 * 4]


def _sound_tuples(data):
    """A sound file's bytes as a list of (left, right) samples (signed 16-bit)."""
    import array
    a = array.array('h')
    a.frombytes(data)
    if sys.byteorder != 'little':
        a.byteswap()
    return list(zip(a[0::2], a[1::2]))


def _sound_slice(path, start, count):
    """`count` stereo samples (signed 16-bit, left then right) of a bench sound file from sample `start`: a list of
    (left, right); shorter at the file's end."""
    return _sound_tuples(_sound_bytes(path, start, count))


def sound_sheet(path, a, b):
    """(rule 20: a result shown with its picture) the two sides' waveforms of one field, PCSX2 above, the port below,
    left channel in white, right in grey, 640x256."""
    import png
    w, h = 640, 256
    rows = [bytearray(w * 3) for _ in range(h)]
    for half, samples in ((0, a), (1, b)):
        top = half * 128
        for x in range(w):
            rows[top + 64][x * 3:x * 3 + 3] = b'\x40\x40\x40'
        if not samples:
            continue
        for x in range(w):
            i = x * len(samples) // w
            for ch, colour in ((1, b'\x90\x90\x90'), (0, b'\xff\xff\xff')):
                y = top + 64 - samples[i][ch] * 63 // 32768
                rows[max(top, min(top + 127, y))][x * 3:x * 3 + 3] = colour
    png.write(path, w, h, [bytes(r) for r in rows])


def _best_lag(pc_file, port_file, pa, qa, n, reach=2400):
    """The shift (in samples, the port's minus PCSX2's) at which the port's stream best matches PCSX2's field
    [pa, pa+n): the sum of |left| + |right| differences smallest; (lag, that sum's mean a sample, exact)."""
    a = _sound_slice(pc_file, pa, n)
    lo = max(0, qa - reach)
    b = _sound_slice(port_file, lo, n + 2 * reach)
    best = None
    for k in range(0, max(0, len(b) - len(a)) + 1):
        d = 0
        for x, y in zip(a, b[k:k + len(a)]):
            d += abs(x[0] - y[0]) + abs(x[1] - y[1])
            if best is not None and d >= best[1]:
                break
        if best is None or d < best[1]:
            best = (lo + k - qa, d)
            if d == 0:
                break
    if best is None or not a:
        return None
    return best[0], best[1] / (2 * len(a)), best[1] == 0


def _exact_lag(a, b, centre, reach, prefer):
    """The shift k (|k| <= reach) at which b[centre + k:] starts with all of a, tried from `prefer` outward; None."""
    order = [prefer] + [prefer + d * s for d in range(1, 2 * reach + 1) for s in (1, -1)]
    n = len(a)
    for k in order:
        if abs(k) > reach:
            continue
        i = centre + k
        if i < 0 or i + n > len(b):
            continue
        if b[i] == a[0] and b[i:i + n] == a:
            return k
    return None


def _exact_lag_bytes(a, b, centre, reach, prefer):
    """(01/01/2027, M2c) _exact_lag on the samples' bytes: the same shift, in the same order of preference (prefer, then
    prefer + 1, prefer - 1, prefer + 2...), found by searching b for a's bytes (aligned on whole samples) instead of
    comparing every shift's list (a field with no match tried its 19 201 shifts)"""
    n4, nb = len(a), len(b) // 4
    n = n4 // 4
    if not n:
        return None

    def valid(k):
        i = centre + k
        return abs(k) <= reach and i >= 0 and i + n <= nb
    if valid(prefer) and b[4 * (centre + prefer):4 * (centre + prefer) + n4] == a:
        return prefer
    lo, hi = max(0, centre - reach), min(centre + reach, nb - n)
    best = None
    at = 4 * lo
    while lo <= hi:
        pos = b.find(a, at, 4 * hi + n4)
        if pos < 0:
            break
        at = pos + 1
        if pos % 4:
            continue
        k = pos // 4 - centre
        if not valid(k):
            continue
        rank = (abs(k - prefer), 0 if k > prefer else 1)
        if best is None or rank < best[0]:
            best = (rank, k)
    return best[1] if best else None


def compare_sound(ref_out, folder, port_log, ref, port, port_vblanks, upto_v):
    """(30/12, the roadmap's sound) the final mix of both sides, field by field, each field taken where the game's
    counter first shows a value on each side (PCSX2: BENCH_SOUND_FILE, its vsync lines' " snd N"; the port: the bench
    IOP's PS2X_BENCH_IOP_SOUND, its "[bench-iop] vblank V snd N" lines). No tolerance: a field matches only when every
    sample is found in the port's stream, at no shift or shifted (A914: the same samples everywhere they were drawn, the
    port's stream up to 110 samples earlier; the fields' starts fall on other samples on the two sides). The fields
    with no exact match anywhere near are the sound's real differences: the first one is measured (its best shift, the
    loudness of each side) and drawn (sound_first_apart.png). Fields of another length (samples from one field's start
    to the next) are counted apart."""
    reach = 4800  # 0.1 s each way
    pc_file, port_file = os.path.join(ref_out, 'sound.raw'), os.path.join(folder, 'port_sound.raw')
    if not (os.path.isfile(pc_file) and os.path.isfile(port_file)):
        return [f'SOUND: not compared (no {"PCSX2" if not os.path.isfile(pc_file) else "port"} sound file)']
    pc_snd, port_snd = {}, {}
    for l in cached_lines(os.path.join(ref_out, 'pcsx2_events.txt')):
        m = _re_match(r'frame (\d+) vsync .* snd (\d+)', l)
        if m:
            pc_snd[int(m.group(1))] = int(m.group(2))
    for l in cached_lines(port_log):
        m = _re_match(r'\[bench-iop\] vblank (\d+) snd (\d+)', l)
        if m:
            port_snd[int(m.group(1))] = int(m.group(2))
    if not pc_snd or not port_snd:
        return ['SOUND: not compared (no sample counts on ' + ('PCSX2\'s vsyncs)' if not pc_snd else 'the port\'s vblanks)')]
    first_port = {}
    for (c_, _), q in zip(port, port_vblanks):
        if c_:
            first_port.setdefault(c_, q)
    fields = same = silent = shifted = 0
    lengths = collections.Counter()
    shifts = collections.Counter()
    first_len = first_shift = first = None
    unmatched = 0
    lag = 0
    seen = set()
    for w in range(min(upto_v, len(ref) - 1)):
        c_ = ref[w][0]
        if not c_ or c_ in seen or c_ not in first_port:
            continue
        seen.add(c_)
        q = first_port[c_]
        if w not in pc_snd or w + 1 not in pc_snd or q not in port_snd or q + 1 not in port_snd:
            continue
        pa, pb = pc_snd[w], pc_snd[w + 1]
        qa, qb = port_snd[q], port_snd[q + 1]
        if pb <= pa or qb <= qa:
            continue
        a_ = _sound_bytes(pc_file, pa, pb - pa)
        lo = max(0, qa - reach)
        b_ = _sound_bytes(port_file, lo, (qa - lo) + (pb - pa) + reach)
        if not a_ or len(b_) < len(a_):
            continue
        fields += 1
        if pb - pa != qb - qa:
            lengths[(pb - pa, qb - qa)] += 1
            if first_len is None:
                first_len = (w, q, c_, pb - pa, qb - qa)
        k = _exact_lag_bytes(a_, b_, qa - lo, reach, lag)
        if k == 0:
            same += 1
            if not any(a_):
                silent += 1
        elif k is not None:
            shifted += 1
            shifts[k] += 1
            if first_shift is None:
                first_shift = (w, q, c_, k)
        else:
            unmatched += 1
            if first is None:
                a, b = _sound_tuples(a_), _sound_tuples(b_)
                n = min(len(a), len(b) - (qa - lo))
                bb = b[qa - lo:qa - lo + n]
                peak = max(max(abs(x[0] - y[0]), abs(x[1] - y[1])) for x, y in zip(a[:n], bb))
                la = (sum(x[0] * x[0] + x[1] * x[1] for x in a[:n]) / (2 * n)) ** 0.5
                lb = (sum(y[0] * y[0] + y[1] * y[1] for y in bb) / (2 * n)) ** 0.5
                first = (w, q, c_, n, peak, la, lb, pa, qa, a[:n], bb)
        if k is not None:
            lag = k
    if not fields:
        return ['SOUND: no field to compare (no counter value seen on both sides with its sample counts)']
    out = [f'SOUND: {fields} fields compared by the game\'s counter (to vsync {upto_v}): {same} the same at no shift '
           f'({silent} silent on both sides), {shifted} the same samples shifted, {unmatched} with no exact match '
           f'within {reach} samples']
    if shifts:
        w, q, c_, k = first_shift
        out.append(f'  SOUND shifts: the port\'s stream from {min(shifts)} to {max(shifts)} samples (negative: the port '
                   f'earlier), first shifted at PCSX2 vsync {w} / the port vblank {q} (counter {c_}): {k}; most often '
                   + ', '.join(f'{x}: {n}' for x, n in shifts.most_common(4)))
    if lengths:
        w, q, c_, na, nb = first_len
        out.append(f'  SOUND lengths: {sum(lengths.values())} fields of another length (samples from one field\'s start '
                   f'to the next), first at PCSX2 vsync {w} / the port vblank {q} (counter {c_}): PCSX2 {na}, the port {nb}; '
                   + ', '.join(f'PCSX2 {x} the port {y}: {k_}' for (x, y), k_ in lengths.most_common(4)))
    if first is not None:
        w, q, c_, n, peak, la, lb, pa, qa, a, bb = first
        line = (f'  SOUND FIRST APART (no exact match): PCSX2 vsync {w} / the port vblank {q} (counter {c_}): largest '
                f'difference {peak}; loudness (RMS) PCSX2 {la:.0f}, the port {lb:.0f}')
        try:
            best = _best_lag(pc_file, port_file, pa, qa, n)
            if best:
                line += f'; closest with the port shifted {best[0]} samples (mean difference {best[1]:.0f} a sample)'
        except Exception as e_:  # noqa: BLE001
            line += f'; closest shift not searched ({e_})'
        out.append(line)
        try:
            sheet = os.path.join(folder, 'sound_first_apart.png')
            sound_sheet(sheet, a, bb)
            out.append(f'  SOUND: the first field apart drawn (PCSX2 above, the port below): {sheet}')
        except Exception as e:  # noqa: BLE001
            out.append(f'  SOUND: the first field apart not drawn ({e})')
    else:
        out.append('  SOUND: every field compared found sample for sample in the port\'s stream')
    # the follow's sound kept apart from later passes' (A913: a later pass from a state wrote port_sound.raw again)
    try:
        os.replace(port_file, os.path.join(folder, 'port_sound_follow.raw'))
    except OSError:
        pass
    return out

def follow_script(rec, frames_txt, lines, events=None):
    """(29/12, the port follows PCSX2) PCSX2's recording as the port's pad script keyed by the game's frame counter
    (the engine's PS2X_PAD_CLOCK), the pad's 18 bytes exactly as PCSX2 replays them ("RAW=" entries: the buttons, the
    sticks and the pressures, not the buttons alone): the bytes of the recording's frame k (PCSX2's vsync k) keyed by the
    counter's value once frame k-1 ran (frames.txt's line k-1), the port reading them while its own counter had that
    value at its frame before. Frames whose 18 bytes are all 0 (the pad not read yet: the boot) are left out. Two frames
    under the same key with other bytes (the counter standing still while the pad changed) cannot be keyed: said,
    never chosen. Returns (script text, the frames that cannot be keyed)."""
    import p2m2
    frames = p2m2.raw(rec)
    counter = {}
    for line in open(frames_txt, encoding='utf-8'):
        if line.startswith('#'):
            continue
        v, c, _ = line.split()
        counter[int(v)] = int(c)
    by_key, unkeyed = {}, []
    polls = pad_polls(events) if events else {}
    if polls:
        # the bytes the game really read at each vsync (PCSX2's polls), the pressures from the recording's frame that
        # holds the same first 6 bytes (the nearest at or after it), keyed by the counter once the frame before ran
        rebuilt = []
        for v in range(len(frames)):
            p6 = polls.get(v)
            if p6 is None:
                rebuilt.append(bytes(18))
                continue
            full = next((frames[k] for k in range(v, min(v + 12, len(frames))) if frames[k][:6] == p6), None)
            rebuilt.append(full if full is not None else p6 + bytes(12))
        lines.append(f'pad: from PCSX2\'s own polls ({len(polls)} vsyncs; the recording\'s frames ahead of them)')
        frames = rebuilt
    for k, b in enumerate(frames):
        if k - 1 not in counter:
            continue  # the boot's first frame, or past the reference's end (--until): not played
        if not any(b):
            continue
        key = counter[k - 1]
        if key in by_key and by_key[key] != b:
            unkeyed.append((k, key))
            continue
        by_key[key] = b
    entries, run = [], None
    for key in sorted(by_key):
        b = by_key[key]
        if run and run[0] + run[2] == key and run[1] == b:
            run[2] += 1
        else:
            if run:
                entries.append(run)
            run = [key, b, 1]
    if run:
        entries.append(run)
    for k, key in unkeyed[:20]:
        lines.append(f'pad not keyed: PCSX2 vsync {k} (counter {key} already holding other bytes)')
    if len(unkeyed) > 20:
        lines.append(f'pad not keyed: {len(unkeyed)} frames in all')
    return ','.join(f'{k}:RAW={b.hex()}/{n}' for k, b, n in entries), unkeyed


# (30/12, one journal of events on both sides) each kind of event both sides log: how to read it from PCSX2's event
# log ("frame N ..." lines) and from the port's log, as (payload compared, the moment's number on that side). A new
# kind is one entry here; a kind both sides write as "event KIND PAYLOAD" (PCSX2: "frame N event KIND PAYLOAD", the
# port: "[bench-event] KIND PAYLOAD") is compared with no entry at all.
def _j_pcsx2_cdread(line):
    if ' cdread lsn ' in line:
        w = line.split()
        return 'disc read', (int(w[4]),)


def _j_port_cdread(line):
    if '[bench-iop] cdread lsn ' in line:
        w = line.split()
        return 'disc read', (int(w[3]),)


def _j_pcsx2_sif(line):
    if ' dma-out sif1 ' in line and ' words ' in line:
        words = line.split(' words ', 1)[1].split(' cyc ')[0].split()
        # (A899) the commands only (their id's bit 31), as the port logs them: not the plain data sent
        if len(words) >= 13 and int(words[6], 16) & 0x80000000:
            return 'SIF packet', (int(words[6], 16),) + tuple(int(x, 16) for x in words[8:13])


def _j_port_sif(line):
    if '[bench-iop] sif EE->IOP cid ' in line:
        head, _, rest = line.partition(' words ')
        words = rest.split('(iop cycle ')[0].split()
        if len(words) >= 5:
            return 'SIF packet', (int(head.split('cid ')[1].split()[0], 16),) + tuple(int(x, 16) for x in words[:5])


def _j_pcsx2_sif0(line):
    # (30/12) the IOP's packets into EE RAM, by destination (PCSX2 logs a large one in pieces: its first piece only
    # meets the port's packet), their first words
    if ' dma sif0 addr ' in line and ' words' in line:
        addr = int(line.split(' addr ', 1)[1].split()[0], 16)
        return f'SIF0 to {addr:#x}', tuple(int(x, 16) for x in line.rsplit(' words', 1)[1].split()[:4])


def _j_port_sif0(line):
    if line.startswith('[bench-iop] sif0 to '):
        w = line.split()
        return f'SIF0 to {int(w[3], 16):#x}', tuple(int(x, 16) for x in w[7:11])


def _j_pcsx2_spu(line):
    # (30/12) the sound processor's voices keyed on and off, its AutoDMA blocks
    w = line.split()
    if len(w) > 7 and w[2] in ('keyon', 'keyoff'):
        return f'SPU {w[2]}', (int(w[4]), int(w[6])) + ((int(w[8], 16), int(w[10], 16)) if w[2] == 'keyon' and len(w) > 10 else ())
    if len(w) > 6 and w[2] == 'adma':
        return 'SPU AutoDMA', (int(w[4]), int(w[6]))


def _j_port_spu(line):
    if line.startswith('[bench-iop] SPU2 key '):
        m = _re_match(r'\[bench-iop\] SPU2 key (on|off): core (\d+), voice (\d+)(?:, from (0x[0-9a-f]+), pitch (0x[0-9a-f]+))?', line)
        if m:
            return f'SPU key{m.group(1)}', (int(m.group(2)), int(m.group(3))) + (
                (int(m.group(4), 16), int(m.group(5), 16)) if m.group(4) else ())
    if line.startswith('[bench-iop] SPU2 AutoDMA: core '):
        m = _re_match(r'\[bench-iop\] SPU2 AutoDMA: core (\d+), (\d+) bytes', line)
        if m:
            return 'SPU AutoDMA', (int(m.group(1)), int(m.group(2)))


JOURNAL_KINDS = [(_j_pcsx2_cdread, _j_port_cdread), (_j_pcsx2_sif, _j_port_sif), (_j_pcsx2_sif0, _j_port_sif0),
                 (_j_pcsx2_spu, _j_port_spu)]


def _jf(payload):
    return ' '.join(f'{x:#x}' if isinstance(x, int) else str(x) for x in payload)


def compare_journal(events, port_log, upto_vsync=None, from_vsync=0, from_vblank=0, upto_vblank=None):
    """(30/12, one journal of events on both sides) every kind of event both sides log (JOURNAL_KINDS, and the
    "event KIND PAYLOAD" lines of either side), each kind's sequence beside the other side's from the first four
    alike, the first event apart of each kind; the earliest of them (by PCSX2's vsync) said first. (02/01/2027, M2d)
    upto_vblank: the port's side cut at its vblank of the compared limit (upto_vsync), as PCSX2's is: its events after
    it (the port runs on until it is stopped, a few fields more or less from one run to the next) not counted"""
    pr, po = {}, {}
    with contextlib.nullcontext(cached_lines(events)) as fh:
        for line in fh:
            m = _re_match(r'frame (\d+) ', line)
            if not m:
                continue
            v = int(m.group(1))
            if upto_vsync is not None and v > upto_vsync:
                break
            if v < from_vsync:  # (A899: the boot's packets, PCSX2's BIOS loading its modules, not the game's)
                continue
            got = None
            m2 = _re_match(r'frame \d+ event (\S+) (.*)', line)
            if m2:
                got = (m2.group(1), tuple(m2.group(2).split()))
            else:
                for fp, _ in JOURNAL_KINDS:
                    got = fp(line)
                    if got:
                        break
            if got:
                pr.setdefault(got[0], []).append((got[1], v))
    vblank = 0
    for line in cached_lines(port_log):
        if line.startswith('[bench] vblank '):
            vblank = int(line.split()[2])
            if upto_vblank is not None and vblank > upto_vblank:
                break
            continue
        if vblank < from_vblank:
            continue
        got = None
        m2 = _re_match(r'\[bench-event\] (\S+) (.*)', line)
        if m2:
            got = (m2.group(1), tuple(m2.group(2).split()))
        else:
            for _, fq in JOURNAL_KINDS:
                got = fq(line)
                if got:
                    break
        if got:
            po.setdefault(got[0], []).append((got[1], vblank))
    out, firsts, moved = [], [], []
    for kind in sorted(set(pr) | set(po)):
        a, b = pr.get(kind, []), po.get(kind, [])
        if not a or not b:
            out.append(f'  {kind}: PCSX2 {len(a)}, the port {len(b)}: logged on one side only')
            continue
        index = {}
        for i in range(len(a) - 3):
            index.setdefault(tuple(x[0] for x in a[i:i + 4]), i)
        found = next(((j, index[k]) for j in range(len(b) - 3) if (k := tuple(x[0] for x in b[j:j + 4])) in index), None)
        if found is None:
            out.append(f'  {kind}: no four alike in order on both sides')
            continue
        j0, i0 = found
        n = 0
        while i0 + n < len(a) and j0 + n < len(b) and a[i0 + n][0] == b[j0 + n][0]:
            n += 1
        # (30/12) the moments of the events alike: PCSX2's vsync less the port's vblank, the usual offset (the most
        # common), and the first event alike that came in another field
        if n:
            import collections
            offs = [a[i0 + k][1] - b[j0 + k][1] for k in range(n)]
            usual = collections.Counter(offs).most_common(1)[0][0]
            k = next((k for k in range(n) if offs[k] != usual), None)
            if k is not None:
                moved.append((a[i0 + k][1], kind, a[i0 + k], b[j0 + k], offs[k] - usual))
        if i0 + n < len(a) and j0 + n < len(b):
            pa, pb = a[i0 + n], b[j0 + n]
            firsts.append((pa[1], kind, pa, pb))
            out.append(f'  {kind}: {n} alike, then at PCSX2 vsync {pa[1]} (the port vblank {pb[1]}): PCSX2 '
                       f'{_jf(pa[0])}, the port {_jf(pb[0])}')
        else:
            out.append(f'  {kind}: {n} alike, no event apart (PCSX2 {len(a) - i0}, the port {len(b) - j0} from there)')
    # (30/12, A899: the IOP's command 0x80000019 sent to the EE at every vsync in PCSX2, never in the port) the SIF
    # commands each side's IOP sent (the packets into EE RAM whose third word is a command id), counted: those one
    # side sends and the other never does, with their first moment
    cmds = []
    for side, seqs in (('PCSX2', pr), ('the port', po)):
        cnt, first_at = {}, {}
        for kind_, evs in seqs.items():
            if not kind_.startswith('SIF0 to '):
                continue
            for pay, at_ in evs:
                if len(pay) >= 3 and pay[2] & 0xFFFFFF00 == 0x80000000:
                    cnt[pay[2]] = cnt.get(pay[2], 0) + 1
                    first_at.setdefault(pay[2], at_)
        cmds.append((cnt, first_at))
    (cp_, fp_), (cq_, fq_) = cmds
    only = [(fp_[c], f'the IOP\'s command {c:#x} sent {cp_[c]} times in PCSX2 (first at its vsync {fp_[c]}), never in the port')
            for c in cp_ if c not in cq_] + \
           [(fq_[c], f'the IOP\'s command {c:#x} sent {cq_[c]} times in the port (first at its vblank {fq_[c]}), never in PCSX2')
            for c in cq_ if c not in cp_]
    # (30/12: a kind a destination, hundreds of them) the kinds apart said, earliest first, 8 at most; the rest counted
    alike = sum(1 for l in out if 'no event apart' in l)
    one_side = sum(1 for l in out if 'logged on one side only' in l or 'no four alike' in l)
    out = [f'  {kind}: at PCSX2 vsync {pa[1]} (the port vblank {pb[1]}): PCSX2 {_jf(pa[0])}, the port {_jf(pb[0])}'
           for _, kind, pa, pb in sorted(firsts, key=lambda x: x[0])[:8]]
    out.append(f'  ({len(firsts)} kind(s) apart, {alike} alike, {one_side} logged on one side only or not paired)')
    out.extend(f'  ONE SIDE ONLY: {t}' for _, t in sorted(only)[:6])
    for v_, kind, pa, pb, by in sorted(moved, key=lambda x: x[0])[:6]:
        out.append(f'  moment: {kind} {_jf(pa[0])} at PCSX2 vsync {v_} (the port vblank {pb[1]}): '
                   f'{abs(by)} field(s) {"later" if by < 0 else "sooner"} in the port than the usual offset')
    if firsts:
        v, kind, pa, pb = min(firsts, key=lambda x: x[0])
        head = (f'JOURNAL: the first event apart: {kind} at PCSX2 vsync {v} (the port vblank {pb[1]}): PCSX2 '
                f'{_jf(pa[0])}, the port {_jf(pb[0])}')
    else:
        head = 'JOURNAL: no event apart in the kinds both sides log'
    return [head] + out


def compare_disc_reads(events, port_log, shown=4):
    """(29/12) the bench IOP's disc reads (PS2X_BENCH_IOP_CDLOG) beside PCSX2's (its event log's cdread), paired from
    the first read whose sector both have in the same order (PCSX2's BIOS reads the ELF first); the gaps between reads
    in IOP cycles, the largest differences said"""
    pr = []
    with contextlib.nullcontext(cached_lines(events)) as fh:
        for line in fh:
            if ' cdread lsn ' in line:
                w = line.split()
                pr.append((int(w[4]), int(w[8])))
    po = []
    for line in cached_lines(port_log):
        if '[bench-iop] cdread lsn ' in line:
            w = line.split()
            po.append((int(w[3]), int(w[7])))
    if not po or not pr:
        return [f'disc reads: PCSX2 {len(pr)}, the port {len(po)}: not compared']
    start = next((i for i in range(len(pr)) if [x[0] for x in pr[i:i + 4]] == [x[0] for x in po[:4]]), None)
    if start is None:
        return ['disc reads: the port\'s first reads not found in PCSX2\'s']
    pr = pr[start:]
    n = 0
    while n < min(len(pr), len(po)) and pr[n][0] == po[n][0]:
        n += 1
    gaps = [(po[i][1] - po[i - 1][1]) - (pr[i][1] - pr[i - 1][1]) for i in range(1, n)]
    out = [f'disc reads: {n} the same in order from PCSX2\'s read {start}'
           + (f', then PCSX2 {pr[n][0]} the port {po[n][0]}' if n < min(len(pr), len(po)) else '')
           + f'; the port\'s time over them {sum(gaps):+d} IOP cycles']
    for i in sorted(range(len(gaps)), key=lambda k: -abs(gaps[k]))[:shown]:
        if gaps[i]:
            out.append(f'  before read {i + 1} (sector {po[i + 1][0]}, after {po[i][0]}): the port {gaps[i]:+d} IOP cycles '
                       f'(PCSX2 {pr[i + 1][1] - pr[i][1]}, the port {po[i + 1][1] - po[i][1]})')
    return out


def compare_sif_packets(events, port_log, shown=4):
    """(29/12) the EE's SIF command packets to the IOP (binds, calls) on both sides, the bench IOP's
    (PS2X_BENCH_IOP_SIFLOG) beside PCSX2's (its event log's dma-out sif1), paired in order by their command and
    first words from the first four both have alike; the gaps between them in IOP cycles (PCSX2's EE cycles / 8)"""
    def key(cid, payload):
        return (cid, tuple(payload[:5]))
    pr = []
    with contextlib.nullcontext(cached_lines(events)) as fh:
        for line in fh:
            if ' dma-out sif1 ' not in line or ' words ' not in line or ' cyc ' not in line:
                continue
            w = line.split(' words ', 1)[1].split(' cyc ')
            words = w[0].split()
            if len(words) < 13:
                continue
            pr.append((key(int(words[6], 16), [int(x, 16) for x in words[8:13]]), int(w[1].split()[0]) / 8))
    po = []
    for line in cached_lines(port_log):
        if '[bench-iop] sif EE->IOP cid ' in line and '(iop cycle ' in line:
            head, _, rest = line.partition(' words ')
            words = rest.split('(iop cycle ')[0].split()
            po.append((key(int(head.split('cid ')[1].split()[0], 16), [int(x, 16) for x in words[:5]]),
                       int(rest.split('(iop cycle ')[1].split(')')[0])))
    if not po or not pr:
        return [f'SIF packets: PCSX2 {len(pr)}, the port {len(po)}: not compared']
    # the first four alike on both sides (PCSX2's log may lack the boot's packets: the port's skipped are said)
    index = {}
    for i in range(len(pr) - 3):
        index.setdefault(tuple(x[0] for x in pr[i:i + 4]), i)
    found = next(((j, index[k]) for j in range(len(po) - 3) if (k := tuple(x[0] for x in po[j:j + 4])) in index), None)
    if found is None:
        return ['SIF packets: no four alike in order on both sides']
    skipped, start = found
    pr, po = pr[start:], po[skipped:]
    n = 0
    while n < min(len(pr), len(po)) and pr[n][0] == po[n][0]:
        n += 1
    gaps = [(po[i][1] - po[i - 1][1]) - (pr[i][1] - pr[i - 1][1]) for i in range(1, n)]
    out = [f'SIF packets: {n} alike in order from PCSX2\'s packet {start} (the port\'s {skipped} first not in PCSX2\'s log)'
           + (f', then PCSX2 cid {pr[n][0][0]:#x} {pr[n][0][1][2]:#x} the port cid {po[n][0][0]:#x} {po[n][0][1][2]:#x}'
              if n < min(len(pr), len(po)) else '')
           + f'; the port\'s time over them {sum(gaps):+.0f} IOP cycles']
    for i in sorted(range(len(gaps)), key=lambda k: -abs(gaps[k]))[:shown]:
        if gaps[i]:
            out.append(f'  before packet {i + 1} (cid {po[i + 1][0][0]:#x}, word {po[i + 1][0][1][4]:#x}): the port '
                       f'{gaps[i]:+.0f} IOP cycles (PCSX2 {pr[i + 1][1] - pr[i][1]:.0f}, the port {po[i + 1][1] - po[i][1]})')
    return out


def disc_namer(game):
    """(30/12, A916, rule 5: a sector's file found by hand in the packs' leaves) a function naming a disc sector: the
    disc's file holding it (ISO 9660), and inside the game's archive ([disc] archive, e.g. ROOT.OLK) the archive's leaf
    holding it, from the port's leaves lists ([disc] leaves: files beside the port's program, "name offset size" in
    hexadecimal, offsets from the archive's start)."""
    key = game['game']['key']
    if key in _DISC_NAMES:
        return _DISC_NAMES[key]
    import ps2_disc
    files, leaves, archive, iso = [], [], None, ''
    try:
        iso = os.path.expanduser(game.get('pcsx2', {}).get('iso', ''))
        files = ps2_disc.walk(iso)
    except Exception:  # noqa: BLE001
        files = []
    disc = game.get('disc', {})
    if disc.get('archive'):
        archive = next(((l, n) for name, l, n in files if name.upper().endswith(disc['archive'].upper())), None)
    if archive and disc.get('leaves'):
        try:
            import port as port_mod
            folder = port_mod.bench_paths(game)[1]
            seen = set()
            for rel in disc['leaves']:
                for line in open(os.path.join(folder, rel), errors='replace'):
                    p_ = line.split()
                    if len(p_) >= 3 and p_[0] not in seen:
                        seen.add(p_[0])
                        leaves.append((int(p_[1], 16), int(p_[2], 16), p_[0]))
        except Exception:  # noqa: BLE001
            leaves = []
    leaves.sort()
    # (02/01/2027, A5, rule 5: the arena menu's preview film missing in the port, seen only on the sheets, its reads
    # counted with every other film's in MOVIE.AFS) an AFS archive (CRI's: "AFS\0", its count, then each entry's
    # offset and size) named by entry, MOVIE.AFS/12: a film or a sound never read, read late or stopped is its own
    afs = {}
    try:
        with open(iso, 'rb') as fh_:
            for fname, l, n in files:
                fh_.seek(l * 2048)
                head = fh_.read(8)
                if len(head) == 8 and head[:4] == b'AFS\0':
                    count = struct.unpack('<I', head[4:])[0]
                    if 0 < count < 65536:
                        table = fh_.read(8 * count)
                        afs[l] = sorted((o, sz, f'/{i}') for i, (o, sz) in enumerate(struct.iter_unpack('<II', table))
                                        if sz)
    except Exception:  # noqa: BLE001
        afs = {}

    def name(lsn):
        for fname, l, n in files:
            if l <= lsn < l + (n + 2047) // 2048:
                if archive and l == archive[0]:
                    off = (lsn - l) * 2048
                    hit = next((lf for o, sz, lf in leaves if o <= off < o + sz), None)
                    if hit:
                        return f'{fname}{hit}'
                if l in afs:
                    off = (lsn - l) * 2048
                    hit = next((e for o, sz, e in afs[l] if o <= off < o + sz), None)
                    if hit:
                        return f'{fname}{hit}'
                return fname
        return None
    _DISC_NAMES[key] = name
    return name

def compare_disc_sectors(events, port_log, upto_vsync, offset, shown=6, namer=None):
    """(30/12, A864, rule 5: a file read at another place found by hand) the disc reads paired by their first sector
    over the whole pass, up to the vsync compared: the reads one side made and the other did not (another file, another
    language), and the paired reads more than two fields apart (PCSX2's vsync against the port's vblank + offset)"""
    pr = []
    with contextlib.nullcontext(cached_lines(events)) as fh:
        for line in fh:
            if ' cdread lsn ' in line:
                p = line.split()
                if int(p[1]) > upto_vsync:
                    break
                pr.append((int(p[1]), int(p[4]), int(p[6])))
    po, vb = [], 0
    for line in cached_lines(port_log):
        if line.startswith('[bench] vsync '):
            vb = int(line.split()[2])
            if vb + offset > upto_vsync:
                break
        elif '[bench-iop] cdread lsn ' in line:
            p = line.split()
            po.append((vb + offset, int(p[3]), int(p[5])))
    # the sectors each side read (the boot left out: PCSX2's BIOS loads its modules where the port does not): a read is
    # "only" when none of its sectors was read by the other side (a film's stream read in other pieces is not)
    boot = replay_common.BOOT_LO
    pr = [x for x in pr if x[0] >= boot]
    po = [x for x in po if x[0] >= boot]
    sa, sb = set(), set()
    for v, l, n in pr:
        sa.update(range(l, l + n))
    for v, l, n in po:
        sb.update(range(l, l + n))
    only_a = [(v, l, n) for v, l, n in pr if not any(x in sb for x in range(l, l + n))]
    only_b = [(v, l, n) for v, l, n in po if not any(x in sa for x in range(l, l + n))]
    firsts_b = {}
    for v, l, n in po:
        firsts_b.setdefault(l, []).append(v)
    seen_a = {}
    apart = []
    for v, l, n in pr:
        i = seen_a.get(l, 0)
        seen_a[l] = i + 1
        if l in firsts_b and i < len(firsts_b[l]) and abs(firsts_b[l][i] - v) > 2:
            apart.append((firsts_b[l][i] - v, v, l))
    out = [f'disc sectors: {len(pr)} reads in PCSX2, {len(po)} in the port from vsync {boot} to {upto_vsync}; '
           f'{len(only_a)} only in PCSX2, {len(only_b)} only in the port (no sector in common), '
           f'{len(apart)} starting at the same sector more than 2 fields apart']
    def named(l):
        n_ = namer(l) if namer else None
        return f'{l} {n_}' if n_ else f'{l}'
    if only_a:
        # (31/12, A969-A973: the intro film's stream never read by the port, its frames frozen from vblank 1116, with the
        # screen and the counter the same up to vsync 3356: unseen for days) a read the port never makes is a
        # difference (rule 6), said first
        v0, l0, n0 = only_a[0]
        out.insert(0, f'DISC DIFFERENCE at PCSX2 vsync {v0}: the port never read sector {named(l0)} ({n0} sectors) '
                      f'nor any of {len(only_a)} read(s) PCSX2 made from there')
        out.append('  only in PCSX2: ' + ', '.join(f'{named(l)} ({n}) at {v}' for v, l, n in only_a[:shown]))
    if only_b:
        out.append('  only in the port: ' + ', '.join(f'{named(l)} ({n}) at {v}' for v, l, n in only_b[:shown]))
    if apart:
        out.append('  apart: ' + ', '.join(f'{l} at {v} ({d:+d})' for d, v, l in apart[:shown]))
    return out


def _act_counts(text):
    """{('intc'|'dmac', cause): count} of an act line's tail ("intc 2:1 3:1 dmac 5:12")."""
    out, kind = {}, None
    for w in text.split():
        if w in ('intc', 'dmac', 'iop'):
            kind = w
        elif kind and ':' in w:
            c, n = w.split(':')
            out[(kind, int(c))] = int(n)
    return out


def compare_activity(events, port_log, upto_vsync, offset, window=10, start=None, shown=4):
    """(31/12, rule 13, Harry: "remonter automatiquement jusqu'à l'origine") the follow-up to the origin of any
    difference: the console's devices' activity, every INTC and DMAC cause raised, field by field on both sides
    (PCSX2's "act" lines, the port's "[bench] act" lines, the port's vblank + offset against PCSX2's vsync), summed
    over windows of `window` fields from `start` to the difference. The first device a side raises and the other
    never does in a window, then the first window whose counts differ, are the origin: the device named, with the
    engine's file that answers it (A973-A976: the IPU's DMA 3/4 a film never got, found by hand)."""
    start = replay_common.BOOT_LO if start is None else start
    pc, po = collections.defaultdict(collections.Counter), collections.defaultdict(collections.Counter)
    with contextlib.nullcontext(cached_lines(events)) as fh:
        for line in fh:
            if ' act intc' in line:
                p = line.split(' act ', 1)
                v = int(p[0].split()[1])
                if v > upto_vsync:
                    break
                if v >= start:
                    pc[(v - start) // window].update(_act_counts(p[1]))
    handled = 0  # (31/12) the DMAC causes the game handles at some point (the port's "enabled" mask)
    for line in cached_lines(port_log):
        if line.startswith(('[bench] act vsync ', '[bench-iop] act vblank ')):
            p = line.split()
            v = int(p[3]) + offset
            if v > upto_vsync:
                break
            if 'enabled' in p:
                tail_ = p[p.index('enabled') + 1:]
                handled |= int(tail_[0], 16) if tail_ else 0
                p = p[:p.index('enabled')]
            if v >= start:
                po[(v - start) // window].update(_act_counts(' '.join(p[4:])))
    if not pc:
        return ['ACTIVITY: not compared (no act lines in PCSX2\'s reference: a bench PCSX2 from 31/12 on)']
    if not po:
        return ['ACTIVITY: not compared (no act lines in the port\'s log: an engine from 31/12 on, PS2X_KERNEL_LOG)']
    def name(k):
        table = {'intc': INTC_CAUSES, 'dmac': DMAC_CAUSES, 'iop': IOP_CAUSES}[k[0]]
        what, where = table.get(k[1], (f'cause {k[1]}', 'runtime'))
        return f'{k[0].upper()} {k[1]} ({what})', where
    out, absent, apart = [], None, None
    ws = sorted(set(pc) | set(po))
    keys = sorted({k for w in ws for k in list(pc.get(w, {})) + list(po.get(w, {}))})
    # (31/12, A981: DMAC 1 raised 90 times in 30 fields by PCSX2, never by the port) a device the engine retires by
    # design is counted apart and said (rule 6), not taken for an origin: a port's native renderer draws without the
    # VIF0, VIF1 and GIF transfers (io.cpp: "do not manufacture CHCR, D_STAT, or CPCOND0 state for a retired device")
    # (31/12, Harry: "are we not hiding something?") set aside only while the game handles none of these causes: a
    # cause the game enables a handler on is compared as any other (the native renderer's missing transfers then the
    # origin, its file named)
    used = [k for k in keys if k in ACTIVITY_BY_DESIGN and handled >> k[1] & 1]
    if used:
        out.append('ACTIVITY by design NOT taken: the game handles ' + ', '.join(name(k)[0] for k in used)
                   + ' (its handler enabled): compared (the native renderer, runtime/render and libs/io.cpp)')
    design = [k for k in keys if k in ACTIVITY_BY_DESIGN and not handled >> k[1] & 1]
    if design:
        tot = lambda side, k: sum(side[w].get(k, 0) for w in side)
        out.append('ACTIVITY by design (the native renderer, not compared; the game handles none of them): ' + ', '.join(
            f'{name(k)[0]} PCSX2 {tot(pc, k)}, the port {tot(po, k)}' for k in design))
        keys = [k for k in keys if k not in design]
    persist = 3  # a device raised on one side only for 3 windows in a row (a field's jitter moves single events)
    for i, w in enumerate(ws):
        a, b = pc.get(w, collections.Counter()), po.get(w, collections.Counter())
        lo = start + w * window
        for k in keys:
            if apart is None and a.get(k, 0) != b.get(k, 0):
                apart = (lo, k, a.get(k, 0), b.get(k, 0))
            if absent is None and i + persist <= len(ws):
                run = [(pc.get(x, {}).get(k, 0), po.get(x, {}).get(k, 0)) for x in ws[i:i + persist]]
                if all(x > 0 and y == 0 for x, y in run) or all(x == 0 and y > 0 for x, y in run):
                    absent = (lo, k, sum(x for x, _ in run), sum(y for _, y in run))
        if absent:
            break
    if absent:
        lo, k, x, y = absent
        n_, where = name(k)
        out.append(f'ACTIVITY ORIGIN from PCSX2 vsync {lo} ({persist * window} fields): {n_} raised {x} time(s) in PCSX2, {y} in the '
                   f'port: {"the port never raises it there" if y == 0 else "PCSX2 never raises it there"}; '
                   f'look in {where}')
    if apart and (not absent or apart[0] < absent[0]):
        lo, k, x, y = apart
        n_, where = name(k)
        out.append(f'ACTIVITY first apart at PCSX2 vsyncs {lo}-{lo + window - 1}: {n_} PCSX2 {x}, the port {y} ({where})')
    if not out:
        out.append(f'ACTIVITY: every INTC and DMAC cause raised as often on both sides, {window} fields at a time, '
                   f'from vsync {start} to {upto_vsync}')
    return out


def compare_disc_files(events, port_log, upto_vsync, offset, namer, late=30):
    """(31/12, A969-A973, Harry: "que les films, que les sons se lancent bien") the disc's files read on each side, by
    name (the film's MOVIE.AFS, a stage's pack...), each with its first read: a file PCSX2 reads and the port never does
    (a film or a sound that never starts) and a file the port starts reading more than `late` fields later are
    differences (rule 6), whatever the screen and the counter show"""
    if not namer:
        return ['disc files: not compared (no disc names)']
    first_a, first_b, last_a, last_b = {}, {}, {}, {}
    count_a, count_b = collections.Counter(), collections.Counter()
    with contextlib.nullcontext(cached_lines(events)) as fh:
        for line in fh:
            if ' cdread lsn ' in line:
                p = line.split()
                if int(p[1]) > upto_vsync:
                    break
                if int(p[1]) < replay_common.BOOT_LO:
                    continue
                n_ = namer(int(p[4])) or f'sector {p[4]}'
                first_a.setdefault(n_, int(p[1]))
                last_a[n_] = int(p[1])
                count_a[n_] += 1
    vb = 0
    for line in cached_lines(port_log):
        if line.startswith('[bench] vsync '):
            vb = int(line.split()[2])
            if vb + offset > upto_vsync:
                break
        elif '[bench-iop] cdread lsn ' in line and vb + offset >= replay_common.BOOT_LO:
            n_ = namer(int(line.split()[3])) or f'sector {line.split()[3]}'
            first_b.setdefault(n_, vb + offset)
            last_b[n_] = vb + offset
            count_b[n_] += 1
    never = sorted((v, n_) for n_, v in first_a.items() if n_ not in first_b)
    later = sorted((v, n_, first_b[n_] - v) for n_, v in first_a.items() if n_ in first_b and first_b[n_] - v > late)
    # (A973: the film's first pieces read, then its stream never went on) a file whose reads stop in the port while
    # PCSX2 goes on reading it
    stopped = sorted((last_b[n_], n_, last_a[n_]) for n_ in first_a if n_ in last_b
                     and last_a[n_] - last_b[n_] > late and count_b[n_] < count_a[n_])
    out = []
    if stopped:
        vb_, n_, va_ = stopped[0]
        out.append(f'FILE READING STOPPED in the port: {n_} read up to vsync {vb_} ({count_b[n_]} reads), PCSX2 goes on to '
                   f'{va_} ({count_a[n_]} reads): a film or a sound streamed from it stalls')
    if never:
        v, n_ = never[0]
        out.append(f'FILE NEVER READ by the port: {n_} (PCSX2 reads it from vsync {v}, {count_a[n_]} reads)'
                   + (f'; also {", ".join(f"{x} at {y}" for y, x in never[1:6])}' if len(never) > 1 else ''))
    if later:
        v, n_, d = later[0]
        out.append(f'FILE READ LATE by the port: {n_} from vsync {v} in PCSX2, {d} fields later in the port'
                   + (f'; also {", ".join(f"{x} ({z:+d})" for y, x, z in later[1:6])}' if len(later) > 1 else ''))
    out.append(f'disc files: {len(first_a)} read by PCSX2, {len(first_b)} by the port up to vsync {upto_vsync}; '
               + ', '.join(f'{n_} {count_a[n_]}/{count_b.get(n_, 0)}' for v, n_ in sorted((v, n_) for n_, v in first_a.items())[:12]))
    # (02/01/2027, A5) every file read a different number of times, with its first and last read on each side (the
    # summary above names the first twelve only)
    apart = sorted((first_a[n_], n_) for n_ in first_a if count_a[n_] != count_b.get(n_, 0))
    for v, n_ in apart[:8]:
        out.append(f'  disc file read apart: {n_} PCSX2 {count_a[n_]} reads (vsyncs {first_a[n_]}-{last_a[n_]}), the port '
                   f'{count_b.get(n_, 0)}' + (f' (vsyncs {first_b[n_]}-{last_b[n_]})' if n_ in first_b else ''))
    return out


def compare_sound_presence(ref_out, folder, port_log, upto_v, offset, block=50, loud=200, quiet=20):
    """(31/12, Harry: "que les sons se lancent bien") whatever the counter shows, second by second (`block` fields) from
    vsync 200: a second where one side plays sound (rms over `loud`) and the other is silent (rms under `quiet`) is a
    sound that did not start, or did not stop (rule 6). PCSX2's vsync v against the port's vblank v - offset."""
    pc_file, port_file = os.path.join(ref_out, 'sound.raw'), os.path.join(folder, 'port_sound.raw')
    # (31/12, A979: "no sound file") compare_sound, run first, keeps the follow's sound as port_sound_follow.raw
    if os.path.isfile(os.path.join(folder, 'port_sound_follow.raw')):
        port_file = os.path.join(folder, 'port_sound_follow.raw')
    if not (os.path.isfile(pc_file) and os.path.isfile(port_file)):
        return ['sound presence: not checked (no sound file)']
    pc_snd, port_snd = {}, {}
    for l in cached_lines(os.path.join(ref_out, 'pcsx2_events.txt')):
        m = _re_match(r'frame (\d+) vsync .* snd (\d+)', l)
        if m:
            pc_snd[int(m.group(1))] = int(m.group(2))
    for l in cached_lines(port_log):
        m = _re_match(r'\[bench-iop\] vblank (\d+) snd (\d+)', l)
        if m:
            port_snd[int(m.group(1))] = int(m.group(2))

    def rms(path, a, b):
        if a is None or b is None or b <= a:
            return None
        import array
        import operator
        data = _sound_bytes(path, a, min(b - a, 96000))
        if not data:
            return None
        x = array.array('h')
        x.frombytes(data)
        if sys.byteorder != 'little':
            x.byteswap()
        # (01/01/2027, M2c) the same sum of squares over every sample, in C (the pairs' list and generator before)
        return (sum(map(operator.mul, x, x)) / len(x)) ** 0.5
    bad, checked = [], 0
    for v in range(replay_common.BOOT_LO, upto_v - block, block):
        a = rms(pc_file, pc_snd.get(v), pc_snd.get(v + block))
        b = rms(port_file, port_snd.get(v - offset), port_snd.get(v - offset + block))
        if a is None or b is None:
            continue
        checked += 1
        if (a > loud and b < quiet) or (b > loud and a < quiet):
            bad.append((v, a, b))
    out = []
    if bad:
        v, a, b = bad[0]
        out.append(f'SOUND MISSING at PCSX2 vsync {v}: PCSX2 rms {a:.0f}, the port rms {b:.0f} over {block} fields; '
                   f'{len(bad)} such second(s): ' + ', '.join(f'{x[0]}' for x in bad[:10]))
    out.append(f'sound presence: {checked} seconds checked, {len(bad)} with sound on one side only')
    return out


def compare_rpc_calls(events, port_log, upto_vsync, shown=8, upto_counter=None):
    """(30/12, A842, rule 5: the ADX driver's 0x408/0x409 per film found missing by hand) the EE's RPC calls to the IOP
    (SIF command 0x8000000a) counted by client and function on both sides, PCSX2's up to the vsync the port's pass
    reached; the pairs whose counts differ said (a call the port makes natively, never sent to the IOP)"""
    import collections
    pc, po = collections.Counter(), collections.Counter()
    first = {}
    with contextlib.nullcontext(cached_lines(events)) as fh:
        for line in fh:
            if ' dma-out sif1 ' not in line or ' words ' not in line:
                continue
            f = int(line.split()[1])
            if f > upto_vsync:
                break
            if f < replay_common.BOOT_LO and replay_common.BOOT_LO > 200:  # a follow resumed from a state: from its first vsync on
                continue
            words = line.split(' words ', 1)[1].split(' cyc ')[0].split()
            if len(words) >= 13 and int(words[6], 16) == 0x8000000a:
                k = (int(words[11], 16), int(words[12], 16))
                pc[k] += 1
                first.setdefault(k, []).append(f)
    # (30/12, A863: the port run on to its vblank 20 796, its calls all counted against PCSX2's to 3 700) the port's
    # calls up to the game's counter PCSX2 had at that vsync
    for line in cached_lines(port_log):
        if upto_counter is not None and line.startswith('[bench] vblank ') and ' watch ' in line:
            m_ = _re_search(r'watch 0x[0-9a-f]+=0x([0-9a-f]+)', line)
            if m_ and int(m_.group(1), 16) > upto_counter:
                break
        if '[bench-iop] sif EE->IOP cid 0x8000000a ' in line:
            words = line.partition(' words ')[2].split('(iop cycle ')[0].split()
            if len(words) >= 5:
                po[(int(words[3], 16), int(words[4], 16))] += 1
    diff = [k for k in sorted(set(pc) | set(po)) if pc[k] != po[k]]
    if not diff:
        return [f'RPC calls: the same counts by client and function on both sides ({sum(pc.values())} to vsync {upto_vsync})']
    out = []
    # (31/12, A974: the film's second stream request 0x579090/1, PCSX2's vsync 1250, never made by the port: found by
    # hand) a call the port makes fewer times: its first call missing, said first
    # (a call missing long before the pass's end: the per-frame calls' last few, cut by the pass's end, left out)
    missing = sorted((first[k][po[k]], k) for k in diff if k in first and po[k] < pc[k]
                     and replay_common.BOOT_LO <= first[k][po[k]] < upto_vsync - 300)  # the boot left out (PCSX2's BIOS calls)
    if missing:
        v_, k_ = missing[0]
        out.append(f'RPC MISSING at PCSX2 vsync {v_}: client {k_[0]:#x} function {k_[1]:#x}, call {po[k_] + 1} of {pc[k_]} '
                   f'in PCSX2, the port made {po[k_]}'
                   + (f'; also ' + ', '.join(f'{k[0]:#x}/{k[1]:#x} at {v}' for v, k in missing[1:5]) if len(missing) > 1 else ''))
    out.append(f'RPC calls: {len(diff)} client/function pair(s) counted differently (PCSX2 to vsync {upto_vsync}):')
    for k in diff[:shown]:
        out.append(f'  client {k[0]:#x} function {k[1]:#x}: PCSX2 {pc[k]}, the port {po[k]}'
                   + (f' (PCSX2 at vsyncs {", ".join(map(str, first[k][:6]))})' if k in first else ''))
    return out


def compare_extra_words(words_txt, ref, port, port_extra, extra_words, shown=6):
    """(30/12, A840) the extra words ([anchors] extra) as they changed on both sides, each change at the game's
    counter it came in (PCSX2: words.txt's vsync's counter in frames.txt; the port: its vblank's), compared in order:
    the first change at another counter or to another value said, with its lead in fields."""
    out_ = []
    pc = {}
    for line in open(words_txt, encoding='utf-8'):
        if line.startswith('#'):
            continue
        v, w, val = line.split()
        pc.setdefault(int(w, 16), []).append((int(v), int(val, 16)))
    for k, w in enumerate(extra_words):
        a_ = [(ref[v][0] if v < len(ref) else None, val, v) for v, val in pc.get(w, [])]
        # (30/12, A841) both sides from 0 (PCSX2's words.txt holds stores only: the port's first 0 is no change)
        b_, last_ = [], 0
        for i, ex in enumerate(port_extra):
            if ex[k] != last_:
                b_.append((port[i][0], ex[k], i))
                last_ = ex[k]
        # PCSX2's changes past the port's last counter not compared
        top = port[-1][0] if port else 0
        a_ = [x for x in a_ if x[0] is not None and x[0] <= top]
        bad = next((i for i in range(min(len(a_), len(b_))) if a_[i][:2] != b_[i][:2]), None)
        if bad is None:
            out_.append(f'word 0x{w:x}: {min(len(a_), len(b_))} changes alike (value and counter): '
                        + ', '.join(f'{val:x} at {c}' for c, val, _ in a_[:shown]))
        else:
            x, y = a_[bad], b_[bad]
            out_.append(f'word 0x{w:x}: change {bad + 1} apart: PCSX2 {x[1]:x} at counter {x[0]} (vsync {x[2]}), the port '
                        f'{y[1]:x} at counter {y[0]} (its vblank {y[2]}); before it: '
                        + (', '.join(f'{val:x} at {c}' for c, val, _ in a_[max(0, bad - shown):bad]) or 'none'))
    return out_


def port_state_check(args, game, script_path, at):
    """(29/12) a state of the port made at frame `at` and the pass resumed from it against the pass from the boot: the
    EE's memory compared to the byte PORT_STATE_CHECK and 120 frames on (with PS2X_BENCH_IOP: the IOP in the state)"""
    checks = [at + PORT_STATE_CHECK, at + 120]
    name = f'statecheck-{args.name}'
    full_run, _ = port_replay_run(args, game, script_path, checks[-1] + 2, [], name, ram=checks, save_state_at=at)
    made = os.path.join(game['runs'], 'states', f'{name}_{at}.bin')
    if not os.path.isfile(made):
        return [f'state check at {at}: no state written ({full_run})']
    res_run, _ = port_replay_run(args, game, script_path, checks[-1] + 2, [], name + '-resumed', ram=checks,
                                 load_state=made)
    out = []
    for c in checks:
        try:
            a = open(os.path.join(full_run, 'ram', f'ram_{c}.bin'), 'rb').read()
            b = open(os.path.join(res_run, 'ram', f'ram_{c}.bin'), 'rb').read()
        except OSError as e:
            out.append(f'state check at {at}: a memory at {c} missing ({e}; {full_run}, {res_run})')
            continue
        apart = [i for i in range(0, min(len(a), len(b)), 4) if a[i:i + 4] != b[i:i + 4]]
        out.append(f'state check at {at}: frame {c}: ' + ('the same memory as the pass from the boot' if not apart and
                   len(a) == len(b) else f'{len(apart)} word(s) apart, first ' + ', '.join(
                       f'0x{i:x} (boot {a[i:i + 4][::-1].hex()}, resumed {b[i:i + 4][::-1].hex()})' for i in apart[:4])))
    return out


def built_from(game):
    """(30/12) the installed port's sources: built_from.ini's lines (each tree's commit), {} if not read"""
    try:
        exe = port_build_stamp(game).rsplit(':', 1)[0]
        out = {}
        for line in open(os.path.join(os.path.dirname(exe), 'built_from.ini'), encoding='utf-8', errors='replace'):
            k, _, v = line.partition('=')
            if k.strip() and v.strip():
                out[k.strip()] = v.strip()
        return out
    except Exception:  # noqa: BLE001
        return {}


def difference_signature(lines):
    """(30/12, the causes kept) a difference's signature: the screens apart at the first difference and its tracing's
    first finding (the first event or word apart), their numbers of the moment (vsyncs, frames, vblanks, cycles) taken
    out, their addresses kept. (A904: the tracing's first finding alone, the same "write" against "vblank" at two
    differences, said a regression of the first one's fix)"""
    screens = next((re.sub(r'.*(PCSX2 counter \d+ screen \w+).*(the port counter \d+ screen \w+).*', r'\1 \2', l)
                    for l in lines if l.startswith('FIRST DIFFERENCE')), '')
    screens = re.sub(r'counter \d+ ', '', screens)
    for l in lines:
        if l.startswith(('TIMING: the first event apart', 'TRACE: the first word apart', 'STATE: ')):
            t = re.sub(r'\((?:/|[A-Za-z]:\\)[^)]*\)', '', l)  # its files
            t = re.sub(r'\b(vsyncs?|frames?|vblanks?|cycles?|no\.|at) [0-9][0-9-]*', r'\1 #', t)
            t = re.sub(r'\b\d{3,}\b', '#', t)
            t = re.sub(r'value [0-9a-f]+', 'value #', t)  # (a counter's value: the moment's)
            return (screens + ' | ' if screens else '') + ' '.join(t.split())[:300]
    return None


def learned_load(game):
    path = os.path.join(game['runs'], LEARNED_FILE)
    try:
        return json.load(open(path, encoding='utf-8'))
    except (OSError, ValueError):
        return {'passes': {}, 'causes': [], 'events': [], 'seen': 0}


def learned_save(game, data):
    path = os.path.join(game['runs'], LEARNED_FILE)
    with open(path + '.part', 'w', encoding='utf-8') as fh:
        json.dump(data, fh, indent=1, ensure_ascii=False)
    os.replace(path + '.part', path)


def learn_from_follow(args, game, lines, gap_vsync, compared_vsyncs):
    """(30/12, Harry: the bench learns by itself, and says what it learnt) after a valid follow: the pass beside the
    last valid one of the same recording (AMÉLIORATION when its first difference comes later or is gone, RÉGRESSION
    when it comes sooner), the difference's signature against the causes kept (CAUSE CONNUE), and a cause kept as
    resolved when the difference it went with is gone after a change of the sources. Nothing is pushed: the git
    command is only proposed. All of it in runs/<game>/learned.json, listed by --learned."""
    data = learned_load(game)
    now = time.strftime('%Y-%m-%d %H:%M')
    src = built_from(game)
    sig = difference_signature(lines) if gap_vsync is not None else None
    key = args.name
    last = data['passes'].get(key)
    events = []
    if sig:
        known = next((c for c in data['causes'] if c['signature'] == sig), None)
        if known and known.get('resolved_by'):
            lines.append(f'CAUSE CONNUE: this difference\'s signature was resolved before by {known["resolved_by"]} '
                         f'({known.get("note", "")}); a regression of that change?')
        elif known:
            known['seen'] = known.get('seen', 1) + 1
            lines.append(f'CAUSE CONNUE (not resolved yet): seen {known["seen"]} times, first on {known["first"]}')
        else:
            data['causes'].append({'signature': sig, 'recording': key, 'first': now, 'vsync': gap_vsync, 'seen': 1,
                                   'sources': src})
            events.append(('nouvelle cause', f'{key}: a new difference at vsync {gap_vsync}: {sig}'))
    if last:
        changed = last.get('sources') != src
        last_reach = last['difference'] if last.get('difference') is not None else last.get('compared', 0)
        better = (last.get('difference') is not None and
                  (gap_vsync is None and compared_vsyncs > last['difference'] or
                   gap_vsync is not None and gap_vsync > last['difference']))
        worse = gap_vsync is not None and gap_vsync < last_reach
        before = (f'before: vsync {last["difference"]}' if last.get('difference') is not None
                  else f'before: none up to vsync {last.get("compared")}') + f', {last["date"]}'
        if better:
            what = (f'no difference up to vsync {compared_vsyncs}' if gap_vsync is None
                    else f'the first difference now at vsync {gap_vsync}')
            msg = f'{key}: {what} ({before})'
            lines.append(f'AMÉLIORATION: {msg}' + ('; the changes to push (after a look): git add -A && git commit -m '
                                                    '"…" && git push' if changed else ''))
            events.append(('amélioration', msg + (f'; sources {src}' if changed else '')))
            old = next((c for c in data['causes'] if c['signature'] == last.get('signature')), None)
            if old and changed and not old.get('resolved_by'):
                old['resolved_by'] = ', '.join(f'{k} {v[:12]}' for k, v in sorted(src.items())) or 'a change'
                old['note'] = f'gone in {key} on {now}'
                events.append(('cause résolue', f'{old["signature"]}: resolved by {old["resolved_by"]}'))
        elif worse:
            msg = f'{key}: the first difference now at vsync {gap_vsync} ({before})'
            lines.append(f'RÉGRESSION: {msg}')
            events.append(('régression', msg + (f'; sources {src}, before {last.get("sources")}' if changed else '')))
    # (a shorter pass with no difference, a --until before the last difference, says nothing past it: kept as was)
    if not last or gap_vsync is not None or compared_vsyncs >= (
            last['difference'] if last.get('difference') is not None else last.get('compared', 0)):
        data['passes'][key] = {'difference': gap_vsync, 'compared': compared_vsyncs, 'signature': sig, 'date': now,
                               'sources': src}
    for kind, text in events:
        data['events'].append({'date': now, 'kind': kind, 'text': text})
    data['events'] = data['events'][-500:]
    learned_save(game, data)


def show_learned(game, all_=False):
    """(30/12) --learned: what the bench learnt since the last time it was shown (--learned-all: everything), and
    the causes kept; written to runs/<game>/learned.txt too (for an interface)"""
    data = learned_load(game)
    start = 0 if all_ else data.get('seen', 0)
    out = [f'What the bench learnt{" (all)" if all_ else " since the last look"}:']
    news = data['events'][start:] if start <= len(data['events']) else data['events']
    out += [f'  {e["date"]}  {e["kind"]}: {e["text"]}' for e in news] or ['  nothing new']
    out.append(f'Causes kept: {len(data["causes"])} ({sum(1 for c in data["causes"] if c.get("resolved_by"))} resolved)')
    for c in data['causes']:
        out.append(f'  [{"résolue: " + c["resolved_by"] if c.get("resolved_by") else "à résoudre"}] '
                   f'{c["recording"]} vsync {c.get("vsync")}: {c["signature"]}')
    out.append('Recordings, how far each is exact:')
    for k, p_ in sorted(data['passes'].items()):
        out.append(f'  {k}: ' + (f'first difference at vsync {p_["difference"]}' if p_.get('difference') is not None
                                 else 'no difference so far') + f' ({p_["date"]})')
    text = '\n'.join(out)
    print(text)
    with open(os.path.join(game['runs'], 'learned.txt'), 'w', encoding='utf-8') as fh:
        fh.write(text + '\n')
    data['seen'] = len(data['events'])
    learned_save(game, data)

"""The bench's replay.py, in parts (M2d, 02/01/2027): shared pieces: settings, the caches of files and expressions, the recordings' side files, the cleaning of runs."""
import json
import glob
import os
import re
import shutil
import struct
import sys
import time
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import probe  # noqa: E402

TRANSIENT = 8       # a screen this many frames long or less is passed through, not an anchor
DEFAULT_OPTIONS = (('--field-per-frame',), ('--pcsx2-set', 'EmuCore/Speedhacks/EECycleRate=1'), ('--auto-resume',))
KEEP_TEST_FOLDERS = 4  # (01/01/2027) each recording's newest test folders kept (follow/NAME/TEST)
PRUNE_HOURS = 2
CACHE_KEEP = 24  # (19/12) the port's passes the cache keeps: a test makes up to 6 per record
RAM_MINUTES = 30  # (19/12) the memories of PCSX2's runs and of the traces' passes, kept that long
KEEP_TRACES = 2  # (02/01/2027) each recording's newest tests whose traces (memories, about 2 GB a test) are kept
KEEP_RUNS = 20  # (19/12: 40, the disk full: the trace runs hold 30 memories of 32 MB each) run folders kept at least (a test makes up to 9: the port's passes, PCSX2's, the analysis)
KEEP_CP_KEYS = 2  # (19/12: 4, the disk full) checkpoint folders (one per set of options) kept per record, the most recently used
MENU_COUNTERS = (0x531170, 0x509f38, 0x473e08, 0x4f2eec)  # retime.py: candidates for lining a menu screen on its logic
FULL_EVERY = 10       # --auto-resume: one run in this many from the boot
GAME_RAND = False  # (25/12, A343) the port runs the game's own libc (PS2X_NO_NATIVE=libc...): its rand too, not the engine's
NO_TOLERANCE = False  # (21/12, Harry: the tolerances hid real errors) --no-tolerance: nothing left out, nothing given
FLOAT_DRIFT = None  # --float-drift REL: floats of one sign at most REL apart (relative), left out as drift
FLOAT_DRIFT_STEP = 1e-3  # with it: two floats at most this far apart (absolute)
FLOAT_DRIFT_ABS = 1e-4  # with it: two floats both this close to zero, whatever their signs (751: 0x4d9930 at 1536,
                        # 34800000 / b4000000, the same near-zero speed on either side of zero)
RESYNC_ULPS = 64    # --resync: a float this many last-bit steps from the port's is the same number computed otherwise


_RX = {}


def _rx(pattern):
    """(01/01/2027, M2c) a pattern compiled once, with the longest run of plain characters it must hold at its top level
    (None when it has none, or flags): a line without that run cannot match, and is answered without the engine (the
    comparisons ran re.match over every line of 100 MB logs, some 60 million calls a test)"""
    hit = _RX.get(pattern)
    if hit is None:
        compiled, needed = re.compile(pattern), None
        try:
            from re import _parser, _constants
            parsed = _parser.parse(pattern)
            if parsed.state.flags & ~(re.UNICODE | re.TEMPLATE if hasattr(re, 'TEMPLATE') else re.UNICODE) == 0:
                run, best = [], ''
                for op, av in list(parsed) + [(None, None)]:
                    if op is _constants.LITERAL:
                        run.append(chr(av))
                        continue
                    if len(run) > len(best):
                        best = ''.join(run)
                    run = []
                needed = best or None
        except Exception:
            needed = None
        hit = _RX[pattern] = (compiled, needed)
    return hit


def _re_match(pattern, string, flags=0):
    if flags or not isinstance(pattern, str) or not isinstance(string, str):
        return re.match(pattern, string, flags)
    compiled, needed = _rx(pattern)
    if needed is not None and needed not in string:
        return None
    return compiled.match(string)


def _re_search(pattern, string, flags=0):
    if flags or not isinstance(pattern, str) or not isinstance(string, str):
        return re.search(pattern, string, flags)
    compiled, needed = _rx(pattern)
    if needed is not None and needed not in string:
        return None
    return compiled.search(string)


_LINES = {}


def cached_lines(path):
    """(01/01/2027, M2c) a log's lines read once and kept (the pass's port.log, about 100 MB, was read again by each of
    some twenty comparisons): read again when its size or time changed; the last three files kept"""
    st = os.stat(path)
    where = os.path.abspath(path)
    key = (st.st_size, st.st_mtime_ns)
    hit = _LINES.get(where)
    if hit and hit[0] == key:
        return hit[1]
    with open(path, encoding='utf-8', errors='replace') as fh:
        lines = fh.readlines()
    _LINES.pop(where, None)
    if len(_LINES) >= 3:
        _LINES.pop(next(iter(_LINES)))
    _LINES[where] = (key, lines)
    return lines


def state_file(game):
    """(31/12) the game's state.txt: games/<game>/state.txt, or the file BENCH_STATE_FILE names (--state-file: a new
    game's state made by the bench from nothing, autostate)."""
    over = os.environ.get('BENCH_STATE_FILE')
    return os.path.expanduser(over) if over else os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')


def load_state(path):
    """The game's random state (games/<game>/state.txt: discover.py, or read in the game's code): its parts, each
    {'pointer': the address of a pointer to it or None, 'address': its address (or offset from the pointer's value),
    'size'}. None when not known yet. A line: "random <address> <size> [what]", the address "0x...", or "*0x...+0x..."
    (a pointer's value plus an offset). "native-rand" on the line: the port keeps this state in the engine (its own rand,
    the game's copy in memory left at 1), read from the port's log (port.py --native-rand) instead of its memory."""
    if not os.path.isfile(path):
        return None
    parts = []
    for line in open(path, encoding='utf-8'):
        m = _re_match(r'random\s+(\*?)0x([0-9a-fA-F]+)(?:\+0x([0-9a-fA-F]+))?\s+(\d+)', line)
        if m:
            native = bool(_re_search(r'\bnative-rand\b', line.split('#')[0]))
            if m.group(1):
                parts.append({'pointer': int(m.group(2), 16), 'address': int(m.group(3) or '0', 16),
                              'size': int(m.group(4)), 'native': native})
            else:
                parts.append({'pointer': None, 'address': int(m.group(2), 16), 'size': int(m.group(4)),
                              'native': native})
    return parts or None


def load_decided(path):
    """[(address, size)] of words a draw decides (games/<game>/state.txt: "decided <address> <size> [what]"): given
    with the random state (at each press given it, frame by frame after it), the port's values over PCSX2's: what the
    game drew stays the port's even where PCSX2's own draw differs (13/12: the game stirs its generators while it waits,
    also within a frame, so the state given at a frame's start may not be the one a draw later in it sees)."""
    if not os.path.isfile(path):
        return []
    out = []
    for line in open(path, encoding='utf-8'):
        m = _re_match(r'decided\s+0x([0-9a-fA-F]+)\s+(\d+)', line)
        if m:
            out.append((int(m.group(1), 16), int(m.group(2))))
    return out


def load_skips(path):
    """[(address, what)] of the game's functions made to return at once on both sides during the bench's runs
    (games/<game>/state.txt: "skip <address> [what]"): the port through its PS2X_SKIP (port.py --skip), PCSX2 through a
    patch (a .pnach in the run's cheats folder: "jr ra" and "nop" at the function's first two words). For a function
    whose work depends on the machine's speed and changes the game's state (14/12, Soulcalibur III's 0x153ef0: the
    random generators stirred as long as the game waits), which no frame-exact replay can match otherwise."""
    if not os.path.isfile(path):
        return []
    out = []
    for line in open(path, encoding='utf-8'):
        m = _re_match(r'skip\s+0x([0-9a-fA-F]+)\s*([^#]*)', line)
        if m:
            out.append((int(m.group(1), 16), m.group(2).strip()))
    return out


SKIP_WORDS = (0x03E00008, 0x00000000)  # jr ra; nop


def load_seeds(path):
    """[(instruction, register, function, what)] of games/<game>/state.txt's "seed <instruction> <register> <function>
    [what]" lines (26/12): the game makes its random seed at that instruction into that register (a time read from
    the machine's counters: no replay can share it) and passes it to that function. The port logs the function's
    first argument (PS2X_SEED_LOG), kept as the recording's seed (records/<name>/seed.txt); PCSX2 gets that value at
    the instruction (a patch: "addiu register, zero, value"). The only thing the port gives PCSX2 (decided with Harry,
    26/12): the recording's own seed, at the boot, the same random state on both sides from there on."""
    if not os.path.isfile(path):
        return []
    out = []
    for line in open(path, encoding='utf-8'):
        m = _re_match(r'seed\s+0x([0-9a-fA-F]+)\s+\$?([a-z0-9]+)\s+0x([0-9a-fA-F]+)\s*([^#]*)', line)
        if m:
            out.append((int(m.group(1), 16), m.group(2), int(m.group(3), 16), m.group(4).strip()))
    return out


def seed_file(args):
    return os.path.join(args._record_folder, 'seed.txt')


def note_seed(args, run):
    """The port's seed from a pass that ran the boot (its log: "[bench] seed <function> a0 <value>"), kept beside the
    recording once (seed.txt): the recording's own seed."""
    if not getattr(args, 'seeds', None) or os.path.isfile(seed_file(args)):
        return
    log = os.path.join(run, 'port.log')
    try:
        with open(log, errors='replace') as fh:
            for line in fh:
                m = _re_match(r'\[bench\] seed 0x([0-9a-f]+) a0 0x([0-9a-f]+)', line)
                if m:
                    with open(seed_file(args), 'w') as out:
                        out.write(f'seed 0x{m.group(1)} 0x{m.group(2)}\n')
                    print(f'  the recording\'s seed (the port\'s boot): 0x{m.group(2)}', flush=True)
                    return
    except OSError:
        pass


def skip_pnach(skips):
    """The .pnach lines of the skips (a patch applied at every frame, from PCSX2's documented pnach format)."""
    lines = ['// The bench (tools/bench/replay.py): game functions made to return at once, as in the port (PS2X_SKIP).']
    for address, what in skips:
        lines.append(f'// {what or "skip"}')
        for i, word in enumerate(SKIP_WORDS):
            lines.append(f'patch=1,EE,{address + 4 * i:08X},word,{word:08X}')
    return '\n'.join(lines) + '\n'


def load_timers(path):
    """[(address, bytes)] of counters the game moves by the time a frame took, not by its logic (games/<game>/state.txt:
    "timer <address> <bytes> [what]"): inside a check block, given from the port to PCSX2 at each compared frame
    (as the random state is), so the game reads the same on both sides. "loaded <address> <bytes> [what]" lines too:
    words a load sets, the port's load done before a press and PCSX2's after it (15/12, 0x4d7828), given the same way."""
    out = []
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = _re_match(r'(?:timer|loaded)\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', line)
            if m:
                out.append((int(m.group(1), 16), int(m.group(2), 16)))
    return out


def prune_runs(runs):
    """The runs' folder kept small (15/12: 180 GB of old runs): before each run, every run folder and checkpoint folder
    untouched for PRUNE_HOURS deleted (but each record's newest checkpoint folder), but the port's passes the cache still uses (port_cache.json, entries whose
    folder is gone dropped from it); the cache's passes of another program than the installed one go with their age."""
    limit = time.time() - PRUNE_HOURS * 3600
    cache_path = os.path.join(runs, 'port_cache.json')
    try:
        cache = json.load(open(cache_path, encoding='utf-8'))
    except (OSError, ValueError):
        cache = {}
    # (19/12, 629 folders, 140 GB: every pass the cache ever named kept, each 0.6 to 1.7 GB of memories) the cache
    # held to its CACHE_KEEP most recently made passes; the others dropped from it, their folders deleted below
    def _mt(v):
        try:
            return os.path.getmtime(v.get('run', ''))
        except OSError:
            return 0
    if len(cache) > CACHE_KEEP:
        newest_keys = set(sorted(cache, key=lambda k: _mt(cache[k]))[-CACHE_KEEP:])
        cache = {k: v for k, v in cache.items() if k in newest_keys}
        with open(cache_path, 'w', encoding='utf-8') as fh:
            json.dump(cache, fh)
    kept = {os.path.normpath(v.get('run', '')) for v in cache.values()}
    before = shutil.disk_usage(runs).free
    gone = 0
    gone_new = []
    # (31/12, B020: the bench's own folders (measured/, newgame5/...) deleted as old runs, the boot's measures with them,
    # partie20 apart at vsync 19334) only the runs' folders, named by their time (20261231-221958-...), are pruned here
    folders = [os.path.join(runs, f) for f in os.listdir(runs) if _re_match(r'\d{8}-\d{6}-', f)]
    # (29/12, the new circuit's folders) PCSX2's references: only the one of the bench's PCSX2 now, per recording (a
    # reference of an older PCSX2 is never read again); the follows' tracing memories (about 2 GB) past RAM_MINUTES
    ref_root = os.path.join(runs, 'reference')
    if os.path.isdir(ref_root):
        now_commit = pcsx2_commit()
        # (01/01/2027, B059: a test with another PCSX2 --pcsx2-version deleted the pinned one's reference) the current
        # PCSX2's kept, and the 2 newest others (the pinned one's, after a test with another version)
        for name in os.listdir(ref_root):
            others = [os.path.join(ref_root, name, c) for c in os.listdir(os.path.join(ref_root, name)) if c != now_commit]
            others = sorted((o for o in others if os.path.isdir(o)), key=os.path.getmtime, reverse=True)
            for path in others[2:]:
                shutil.rmtree(path, ignore_errors=True)
                gone_new.append(path)
    follow_root = os.path.join(runs, 'follow')
    if os.path.isdir(follow_root):
        # (01/01/2027) each test's own follow folder (follow/NAME/TEST): the KEEP_TEST_FOLDERS newest of a recording
        # kept, the older ones deleted once untouched for PRUNE_HOURS
        for name in os.listdir(follow_root):
            base_ = os.path.join(follow_root, name)
            if not os.path.isdir(base_):
                continue
            tests_ = sorted((os.path.join(base_, t) for t in os.listdir(base_)
                             if os.path.isdir(os.path.join(base_, t)) and _re_match(r'\d+-\d+-', t)),
                            key=os.path.getmtime, reverse=True)
            for t_ in tests_[KEEP_TEST_FOLDERS:]:
                if os.path.getmtime(t_) < limit:
                    shutil.rmtree(t_, ignore_errors=True)
                    gone_new.append(t_)
        for name in os.listdir(follow_root):
            base_ = os.path.join(follow_root, name)
            if not os.path.isdir(base_):
                continue
            # the recording's folder and (01/01/2027) each test's folder in it; (02/01/2027, Harry: nothing deleted by
            # its age, a pause or a night never takes a test's traces) the traces of the KEEP_TRACES newest tests kept,
            # the older ones deleted whatever their age
            subs_ = [os.path.join(base_, t) for t in os.listdir(base_) if _re_match(r'\d+-\d+-', t)
                     and os.path.isdir(os.path.join(base_, t, 'trace'))]
            subs_ = sorted(subs_, key=lambda d: os.path.getmtime(os.path.join(d, 'trace')), reverse=True)
            old_ = subs_[KEEP_TRACES:] + ([base_] if os.path.isdir(os.path.join(base_, 'trace')) and subs_ else [])
            for sub_ in old_:
                trace = os.path.join(sub_, 'trace')
                if os.path.isdir(trace):
                    shutil.rmtree(trace, ignore_errors=True)
                    gone_new.append(trace)
    cps = os.path.join(runs, 'checkpoints')
    if os.path.isdir(cps):
        # each record's newest checkpoint folder always kept (16/12: test 563 started from the boot, the night's
        # pause past PRUNE_HOURS had deleted the checkpoints it was to resume from)
        for r in os.listdir(cps):
            if not os.path.isdir(os.path.join(cps, r)):
                continue
            keys = sorted((os.path.join(cps, r, k) for k in os.listdir(os.path.join(cps, r))), key=os.path.getmtime)
            # (18/12, tests 773/774: a run with another --pad-key made its own folder, the newest; the default's, then
            # older than PRUNE_HOURS, deleted, the next test played from the boot) the KEEP_CP_KEYS newest kept, a
            # folder made new again each time a run resumes from it
            kept.update(os.path.normpath(k) for k in keys[-KEEP_CP_KEYS:])
            folders += keys
    # (17/12) the newest KEEP_RUNS run folders kept whatever their age, not only those younger than PRUNE_HOURS: a
    # test's folders are there until enough later tests have run (a pause, a night, no longer takes them)
    newest = sorted((f for f in folders if os.path.isdir(f) and os.path.dirname(f) == runs), key=os.path.getmtime)
    kept.update(os.path.normpath(f) for f in newest[-KEEP_RUNS:])
    for path in folders:
        if not os.path.isdir(path) or os.path.normpath(path) in kept or os.path.getmtime(path) >= limit:
            continue
        shutil.rmtree(path, ignore_errors=True)
        gone += 1
    # (19/12, Harry: the disk full) the memories of PCSX2's runs and of the traces' passes (32 MB a frame, up to 60 a
    # run) not kept past RAM_MINUTES: nothing reads them after their test; the port's cached passes keep theirs
    ram_limit = time.time() - RAM_MINUTES * 60
    for f in os.listdir(runs):
        path = os.path.join(runs, f)
        ram = os.path.join(path, 'ram')
        if (os.path.isdir(ram) and ('-pcsx2-' in f or '-cause-' in f or '-follow-' in f) and os.path.normpath(path) not in
                {os.path.normpath(v.get('run', '')) for v in cache.values()} and os.path.getmtime(path) < ram_limit):
            shutil.rmtree(ram, ignore_errors=True)
            gone += 1
    # the checkpoints of the old layout, files straight in a record's folder (before one folder per key, 15/12)
    if os.path.isdir(cps):
        for r in os.listdir(cps):
            rp = os.path.join(cps, r)
            if os.path.isdir(rp):
                for f in os.listdir(rp):
                    fp = os.path.join(rp, f)
                    if os.path.isfile(fp) and f.endswith(('.p2s', '.ram', '.pickle')):
                        os.remove(fp)
                        gone += 1
    # (20/12) the port's states for resumed passes not used for a day (another build of the port: never again)
    pst = os.path.join(runs, 'port_states')
    if os.path.isdir(pst):
        for f in os.listdir(pst):
            fp = os.path.join(pst, f)
            if os.path.isdir(fp) and os.path.getmtime(fp) < time.time() - 24 * 3600:
                shutil.rmtree(fp, ignore_errors=True)
                gone += 1
    # the cache's entries whose pass is gone
    alive = {k: v for k, v in cache.items() if os.path.isdir(v.get('run', ''))}
    if len(alive) != len(cache):
        with open(cache_path, 'w', encoding='utf-8') as fh:
            json.dump(alive, fh)
    if gone:
        freed = (shutil.disk_usage(runs).free - before) / 2 ** 30
        print(f'disk: {gone} old folder(s) deleted (older than {PRUNE_HOURS} h), {freed:.1f} GB freed', flush=True)


ANALYSIS_REGION = (0x100000, 0x2000000)  # the game's memory compared at a stop (its program, data and heap)


HEAP_OBJECT = 0x4000  # --cause: a heap object's size at most, for an address's twin in PCSX2 (19/12)
MOVED_SPAN = 0x10000  # --cause: an input looked for this far in PCSX2's memory, laid out elsewhere (19/12)
CAUSE_READS = 1500  # --cause: the loads before the write taken as its inputs (19/12)
STACK_FROM = 0x1F00000  # the game's stacks (SC3: sp near 0x1ff....), left out of the traces


TRIAL = False  # (31/12) --trial: the measured files not written
RECORDING = None  # (31/12) the recording this run follows (measured_file)
# (31/12, Harry: the tests near a known difference from a state, not from the boot) the first PCSX2 vsync a follow
# resumed from a port state compares (the whole-pass checks start there); 200 (the boot left out) otherwise
BOOT_LO = 200
# (31/12) the engine's rules still on trial (off by default, outside PS2X_PCSX2_LIKE): any of them given makes a trial
TRIAL_RULES = {'PS2X_KERNEL_TIMED', 'PS2X_IOP_MULDIV_CYCLES', 'PS2X_IOP_BLOCK_INTERRUPTS', 'PS2X_CD_SECTOR_RESTART',
               'PS2X_CD_EVENTS_AT_BLOCKS'}  # (02/01/2027) the drive's events at the IOP's block ends


def _watch_lines(path):
    """(23/12) PCSX2's watch log line by line, its "frame F repeat N of the load at PC" lines (a load read again unchanged
    by the same instruction in the frame, written once by the bench's PCSX2 since 56aa609) given back as the N lines."""
    last = None
    with open(path, errors='replace') as fh:
        for ln in fh:
            m = _re_match(r'frame \d+ repeat (\d+) of the load at', ln)
            if m:
                if last is not None:
                    for _ in range(int(m.group(1))):
                        yield last
                continue
            if ' load 0x' in ln:
                last = ln
            yield ln


def _auto_base(drop=()):
    """The run's own arguments without the cause's and the automatic steps' own."""
    base = list(sys.argv[1:])
    for opt in ('--cause', '--cause-window', '--cause-depth', '--cause-twin', '--pcsx2-trace', '--pcsx2-watch-read', '--store-regs', '--cause-reg', '--cause-writer',
                '--spr-value', '--cause-word', '--cause-when', '--cause-history', '--give-words', '--auto-check', '--auto-set', '--auto-n', '--auto-i', '--auto-fast', '--auto-whole', '--auto-need', '--auto-lo', '--auto-hi', '--auto-mid', '--until', '--auto-base-diffs') + tuple(drop):
        while opt in base:
            j = base.index(opt)
            del base[j:j + 2]
    for flag in ('--cause-no-auto', '--auto-timer', '--auto-bisect', '--port-full'):
        while flag in base:
            base.remove(flag)
    return base


def _word_in(value, digits, off):
    """(23/12, 0-cause-when-474c24-1381: the port logs its values without leading zeros, "0x6" read as no word at all: the
    callers give the digits from the store's size) the 32-bit word at byte offset OFF of a store's value logged with DIGITS hex digits (a 64- or 128-bit
    store holds the word watched at its offset), None if the log did not carry that part."""
    if off < 0 or 8 * off + 32 > 4 * digits:
        return None
    return (value >> (8 * off)) & 0xFFFFFFFF


def _settings_sig(argv):
    """(25/12) the settings a step ran under: its --port-env and --pcsx2-set values (A334: 0x4b5c40's step at 1470 done
    under the measured disc model, not made again under PS2X_CD_PCSX2_EXACT: the chain stopped silently)"""
    out = []
    for i, x in enumerate(argv):
        if x in ('--port-env', '--pcsx2-set') and i + 1 < len(argv):
            out.append(f'{x} {argv[i + 1]}')
    return '\n'.join(sorted(out))


def step_done(qdir, name, argv=None):
    """(22/12, A161: the chain stopped silently at 0x4bcb90, its step done an hour before with the bench's older code)
    a queued step is done only if it ran with the bench's present code (its .done newer than replay.py) and (25/12)
    under the same settings (its .sig beside it, written when it was queued)."""
    done = os.path.join(qdir, name.replace('.cmd', '.done'))
    sig = os.path.join(qdir, name.replace('.cmd', '.sig'))
    want = _settings_sig(argv if argv is not None else sys.argv[1:])
    try:
        with open(sig, encoding='utf-8') as fh:
            if fh.read() != want:
                return False
    except OSError:
        if want:  # a step queued before the settings were kept: made again under settings
            return False
    here = os.path.dirname(os.path.abspath(__file__))
    try:
        # (22/12) the bench's code that concludes a step: replay.py (02/01/2027, M2d: and its parts, replay_*.py) and
        # the trace's checks (arith_check, insn_trace)
        newest = max(os.path.getmtime(f) for f in [os.path.join(here, 'replay.py'), os.path.join(here, 'arith_check.py'),
                                                   os.path.join(here, 'insn_trace.py')]
                     + glob.glob(os.path.join(here, 'replay_*.py')) if os.path.isfile(f))
        return os.path.getmtime(done) >= newest
    except OSError:
        return False


TOLERATED_WORDS = {}  # (21/12) address -> the first frame a float word was left out (drift, last bits, +0/-0)
TIMING_WORDS = set()  # (22/12) words the chain found apart by a timing only (games/<game>/timing_words.txt)
KEEP_RAM = set()  # the port's memories asked with --dumps: never deleted
GIVEN_PCSX2 = {}  # (21/12) (PCSX2's dump frame, address) -> its 4 bytes before the port's value was given
DIFF_SEEN = set()  # (21/12) (the port's frame, address) of every word found apart and given, for --auto-check


def _words_apart(a, b):
    """(18/12, C5: same_but_float_bits 79 s of a fight, its loop over every word) the offsets of the words apart, the
    same as range(0, min(len(a), len(b)) - 3, 4) with the equal words skipped: the whole block compared at once
    (numpy), no size of slice to choose; the words apart alone go on to the rules."""
    import numpy as np
    n = max(min(len(a), len(b)) // 4, 0)
    if not n:
        return []
    u = np.frombuffer(a, '<u4', n)
    v = np.frombuffer(b, '<u4', n)
    return (np.flatnonzero(u != v) * 4).tolist()


def same_but_float_bits(a, b, tally=None, base=0, frame=None):
    """The word addresses (offsets) where two blocks differ, a float's last bits left out: the same sign and exponent,
    the mantissas at most RESYNC_ULPS apart, or both a zero (14/12: PCSX2's float arithmetic is not the console's to
    the bit; such words were all that differed up to the round 2's first real difference)."""
    out = []
    if a == b:
        return out
    for i in _words_apart(a, b):
        x, y = a[i:i + 4], b[i:i + 4]
        u, v = int.from_bytes(x, 'little'), int.from_bytes(y, 'little')
        def left_out(kind):
            # (16/12, decided: nothing left out unseen) counted for the report when asked (the frame's own check)
            if tally is not None:
                if 'float' in kind or 'zero' in kind or '-0' in kind:
                    # (21/12) each float word left out: its first frame, and whether its sign ever differed or one side
                    # was a zero (the camera's 0x4bc158: +5e-10 in PCSX2, 0 in the port: the sign decided the inputs)
                    rec = TOLERATED_WORDS.setdefault(base + i, [frame, False])
                    if (u ^ v) & 0x80000000 or not (u & 0x7FFFFFFF) or not (v & 0x7FFFFFFF):
                        rec[1] = True
                t = tally.setdefault(kind, {'words': 0, 'frames': set(), 'examples': []})
                t['words'] += 1
                t['frames'].add(frame)
                if len(t['examples']) < 8:
                    t['examples'].append((frame, base + i, u, v))
        if NO_TOLERANCE:
            # (24/12, audit: any two word-aligned values from 1 MB to 32 MB were left out as "heap pointers", counts
            # and sizes in that range with them) nothing left out
            out.append(i)
            continue
        if (u | v) & 0x7FFFFFFF == 0:  # +0 and -0
            left_out('+0 and -0')
            continue
        # Both an address in the game's memory: a block allocated elsewhere (14/12: PCSX2's heap not laid out as the
        # port's, the same pointers a few KB apart at every frame of the match's start, nothing else different)
        if 0x100000 <= u < 0x2000000 and 0x100000 <= v < 0x2000000 and not (u | v) & 3:
            left_out('pointers elsewhere (heaps laid out otherwise)')
            continue
        # A pointer on one side, still none on the other (14/12: 0x4ba418 set to 0x1293000 at the match's start in the
        # port, PCSX2's loads later): a load's timing, not the game's logic
        if (u == 0 and 0x100000 <= v < 0x2000000 and not v & 3) or (v == 0 and 0x100000 <= u < 0x2000000 and not u & 3):
            left_out('a pointer on one side only (a load later)')
            continue
        eu = (u >> 23) & 0xFF
        if (u >> 23) == (v >> 23) and 0 < eu < 255 and abs((u & 0x7FFFFF) - (v & 0x7FFFFF)) <= RESYNC_ULPS:
            left_out(f'floats a few last bits apart (at most {RESYNC_ULPS})')
            continue
        # --float-drift (17/12, test 746: of 16170 words in the differences of a whole fight, 15437 floats less than
        # 10 % apart, 341 not floats): the same quantity drifted by the arithmetic's last bits, not the game's logic
        ev = (v >> 23) & 0xFF
        # floats only: an exponent from 0x40 (about 1e-19) to below 255, or a zero; small integers and flags (exponent
        # 0 to 0x3f, e.g. 00abcdef, the control test's poke) are never taken for floats
        def floaty(w, e):
            return 0x40 <= e < 255 or w & 0x7FFFFFFF == 0
        if FLOAT_DRIFT and floaty(u, eu) and floaty(v, ev):
            fu = struct.unpack('<f', x)[0]
            fv = struct.unpack('<f', y)[0]
            # (17/12, test 757: fighter 2's small speeds, 0.005 to 0.03, 1 to 10 % apart from 3472) two floats at most
            # FLOAT_DRIFT_STEP apart whatever their size: a small quantity's drift, its percentage large
            if (((u >> 31) == (v >> 31) and abs(fu - fv) <= FLOAT_DRIFT * max(abs(fu), abs(fv)))
                    or (abs(fu) <= FLOAT_DRIFT_ABS and abs(fv) <= FLOAT_DRIFT_ABS)
                    or abs(fu - fv) <= FLOAT_DRIFT_STEP):
                left_out(f'floats drifted apart (at most {FLOAT_DRIFT:g} relative or {FLOAT_DRIFT_STEP:g} absolute, or both '
                         f'within {FLOAT_DRIFT_ABS:g} of zero, --float-drift)')
                continue
        out.append(i)
    return out


GIVEN_DIFFS = []  # (the port's frame, first address): differences of the run given from the port
NOTED_WORDS = []  # (the port's frame, address, PCSX2's value, the port's): single words apart, noted
PORT_CACHE_LOCK = threading.Lock()
PORT_UNTIL_STEP = 250  # (26/12) a resumed pass of the port runs to --until + 100 rounded up to this


HW_LO, HW_HI = 0x10000000, 0x10010000  # the EE's hardware registers (timers at 0x10000000-0x10001830)
KERNEL_END = 0x80000  # the BIOS kernel's memory in PCSX2 (the port has none: zeros there)
# the port's bench options that only log (watches, traces): a state is the same with or without them
WATCH_ENVS = ('PS2X_WRITE_WATCH', 'PS2X_READ_WATCH', 'PS2X_CAUSE', 'PS2X_TRACE')
PORT_STATE_STEP = 500  # (20/12) the port's states for resumed passes, at multiples of this (shared by the tests)
PORT_STATE_CHECK_V = 2  # (20/12) the check's rule: checked again when it changes
PORT_STATE_CHECK = 30  # frames after the state where the resumed pass's memory must be the full pass's to the byte
PORT_RESUME_PASSES = ('-1', '-2', '-3', '-3b', '-3c', '-5')


REFERENCE_STATE_EVERY = 2000  # (29/12) PCSX2's states in its reference: 11 for a 22,000-vsync recording
# (02/01/2027, M5) PCSX2's states set close together where the windows of a tracing run: one every DENSE_STATE_EVERY
# vsyncs, saved by the windows' own passes as they go (a next window starts at most 2 x that before its first vsync);
# kept per zone (one window pass's states), DENSE_ZONES_KEPT zones a recording and PCSX2 version, the oldest gone first,
# and all of them under DENSE_MIN_FREE_GB free on the disk (rule 19: by count, never by age)
DENSE_STATE_EVERY = 50
DENSE_ZONES_KEPT = 3
DENSE_MIN_FREE_GB = 30
PORT_FOLLOW_STATE_EVERY = 300  # (29/12) the port's in a follow (38 MB each); (30/12, A876: none before the difference
# at the port's frame ~1,400 with every 4000 frames; A883: by frames ended, none during a film, a cause's pass through a
# whole film) every 300 vblanks (PS2X_SAVE_STATE_EVERY_VBLANKS), the 3 newest kept
PORT_FOLLOW_STATES_KEPT = 3
PORT_STATE_NAME = re.compile(r'frame_(\d+)(?:_v_(\d+))?\.bin$')


_SOUND = {}


_DISC_NAMES = {}


# (31/12, rule 13: the follow-up to the origin, every kind of difference) the console's devices by their interrupt
# causes: what each INTC and DMAC cause is, and where the engine answers it (the origin to look into)
INTC_CAUSES = {0: ('GS', 'runtime/render (the GS)'), 1: ('SBUS', 'runtime/bench_iop (the IOP)'),
               2: ('vblank start', 'runtime/ee/kernel.cpp (vblankStart)'), 3: ('vblank end', 'runtime/ee/kernel.cpp (vblankEnd)'),
               4: ('VIF0', 'runtime/libs/io.cpp (VIF0)'), 5: ('VIF1', 'runtime/libs/io.cpp (VIF1)'),
               6: ('VU0', 'runtime (VU0)'), 7: ('VU1', 'runtime (VU1)'), 8: ('IPU', 'runtime/bench_ipu (the IPU)'),
               9: ('timer 0', 'runtime/libs/io.cpp (timers)'), 10: ('timer 1', 'runtime/libs/io.cpp (timers)'),
               11: ('timer 2', 'runtime/libs/io.cpp (timers)'), 12: ('timer 3', 'runtime/libs/io.cpp (timers)'),
               13: ('SFIFO', 'runtime/libs/sif.cpp'), 14: ('VU0 watchdog', 'runtime (VU0)')}
IOP_CAUSES = {0: ('IOP vblank start', 'runtime/bench_iop/iop_devices.cpp'), 1: ('SBUS', 'runtime/bench_iop (SIF)'),
              2: ('CDVD', 'runtime/bench_iop/iop_cdvd.cpp (the drive)'), 3: ('IOP DMA', 'runtime/bench_iop/iop_dma.cpp'),
              4: ('IOP timer 0', 'runtime/bench_iop/iop_devices.cpp (timers)'), 5: ('IOP timer 1', 'runtime/bench_iop/iop_devices.cpp (timers)'),
              6: ('IOP timer 2', 'runtime/bench_iop/iop_devices.cpp (timers)'), 7: ('SIO0', 'runtime/bench_iop'),
              8: ('SIO1', 'runtime/bench_iop'), 9: ('SPU2', 'runtime/bench_iop/iop_spu2.cpp (the sound)'),
              10: ('PIO', 'runtime/bench_iop'), 11: ('IOP vblank end', 'runtime/bench_iop/iop_devices.cpp'),
              12: ('DEV9', 'runtime/bench_iop'), 13: ('PCMCIA', 'runtime/bench_iop'),
              14: ('IOP timer 3', 'runtime/bench_iop/iop_devices.cpp (timers)'), 15: ('IOP timer 4', 'runtime/bench_iop/iop_devices.cpp (timers)'),
              16: ('IOP timer 5', 'runtime/bench_iop/iop_devices.cpp (timers)'), 17: ('SIO2 (pads, cards)', 'runtime/bench_iop/iop_sio2.cpp')}
DMAC_CAUSES = {0: ('VIF0', 'runtime/libs/io.cpp (DMA 0)'), 1: ('VIF1', 'runtime/libs/io.cpp (DMA 1)'),
               2: ('GIF', 'runtime/libs/io.cpp (DMA 2, the GS)'), 3: ('from IPU', 'runtime/bench_ipu (DMA 3)'),
               4: ('to IPU', 'runtime/bench_ipu (DMA 4)'), 5: ('SIF0 (IOP to EE)', 'runtime/libs/sif.cpp, runtime/bench_iop (DMA 5)'),
               6: ('SIF1 (EE to IOP)', 'runtime/libs/sif.cpp, runtime/bench_iop (DMA 6)'), 7: ('SIF2', 'runtime/libs/sif.cpp (DMA 7)'),
               8: ('from SPR', 'runtime/libs/io.cpp (DMA 8)'), 9: ('to SPR', 'runtime/libs/io.cpp (DMA 9)'),
               13: ('MFIFO empty', 'runtime/libs/io.cpp (MFIFO)'), 15: ('DMAC stall', 'runtime/libs/io.cpp')}


# the devices a port's native renderer retires (its draws go to the host's GPU, not through these transfers); set
# aside only while the game handles none of them (the port's "enabled" mask)
# (31/12, B002/B004: the scratchpad's channels 8/9, 1 410 ends in 30 fields on the console, none in the port: SC3's packets
# for the GS built through the scratchpad by the drawing code the native renderer replaces; set aside on the same terms)
ACTIVITY_BY_DESIGN = {('dmac', 0), ('dmac', 1), ('dmac', 2), ('dmac', 8), ('dmac', 9)}


LEARNED_FILE = 'learned.json'


def pcsx2_commit():
    source = os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')
    return open(source).read().split()[-1][:12] if os.path.isfile(source) else 'unknown'


IOP_HW_REGS = {0x1070: 'I_STAT', 0x1074: 'I_MASK', 0x10F0: 'DPCR', 0x10F4: 'DICR', 0x1570: 'DPCR2', 0x1574: 'DICR2'}
for _n in range(14):
    _b = 0x1080 + 0x10 * _n if _n < 7 else 0x1500 + 0x10 * (_n - 7)
    for _k, _r in enumerate(('MADR', 'BCR', 'CHCR', 'TADR')):
        IOP_HW_REGS[_b + 4 * _k] = f'DMA{_n} {_r}'


WINDOW_CACHE_KEEP = 3  # (01/01/2027, M2c) PCSX2's windows kept (each up to ~350 MB: its memories at each vsync)


STALL_DUMP = 600

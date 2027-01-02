"""The bench's replay.py, in parts (M2d, 02/01/2027): the follow (--port-follow) and what it runs after a difference (states, seeds, timing, sheets)."""
import collections
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import threading
import replay_common  # noqa: E402
from replay_common import (  # noqa: E402,F401
    ANALYSIS_REGION, HERE, IOP_HW_REGS, PORT_FOLLOW_STATES_KEPT, PORT_FOLLOW_STATE_EVERY, SKIP_WORDS, WATCH_ENVS,
    _re_match, _re_search, cached_lines, load_decided, load_seeds, load_state, load_timers, pcsx2_commit, state_file)
from replay_port import (  # noqa: E402,F401
    bench_iop_env, follow_state_before, follow_states, port_build_stamp, port_replay_run)
from replay_timing import iop_timing_env, measured_file, port_time_line  # noqa: E402,F401
from replay_cause import trace_cause  # noqa: E402,F401
from replay_compare import (  # noqa: E402,F401
    compare_activity, compare_disc_files, compare_disc_reads, compare_disc_sectors, compare_extra_words,
    compare_journal, compare_rpc_calls, compare_sif_packets, compare_sound, compare_sound_presence,
    console_language_check, disc_namer, follow_script, learn_from_follow, picture_apart, port_state_check)
from replay_pcsx2 import pcsx2_reference  # noqa: E402,F401
import ps2_disc  # noqa: E402


def port_follow(args, game, lines, extra_env=(), tag='', sheets=True, port_env=None):
    """(29/12) the port plays PCSX2's recording (its reference kept or made: pcsx2_reference), its pads keyed by the
    game's frame counter, and is compared with the reference counter value by counter value: the screen at each, and
    how many frames each lasted (PCSX2's vsyncs, the port's frames). The first difference is said."""
    out = pcsx2_reference(args, game, lines)
    args._reference_out = out
    # (29/12, A784: the timing pass ran with --field-per-frame (the old circuit's default: a vblank held while the
    # game's thread runs, never PCSX2's way), the follow pass without: the port's vblank 26 a field late in the timing
    # pass only) the follow's passes all with the same settings
    args.field_per_frame = False
    # (29/12, A766-A767: under PS2X_PCSX2_LIKE the IOP rules were off, "nothing measured yet": no PCSX2 event log left
    # to measure them from) the rules' values measured from the references' event logs, once, before the port runs
    if not getattr(args, '_iop_given', False):
        args._iop_given = True
        iop_timing_env(args, game, lines)
    frame_word, scene_word = game['anchors']['frame'], game['anchors']['scene']
    extra_words = [int(w) for w in game['anchors'].get('extra', [])]
    rec = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records', args.name, 'pcsx2.p2m2')
    script, unkeyed = follow_script(rec, os.path.join(out, 'frames.txt'), lines,
                                    events=os.path.join(out, 'pcsx2_events.txt'))
    folder = os.path.join(game['runs'], 'follow', args.name)
    # (01/01/2027, several tests at once) each test of the queue its own folder (follow/NAME/TEST: its states, pictures,
    # sound, sheets), two tests of one recording side by side; passes.json (the determinism check across tests) kept in
    # follow/NAME
    passes_folder = folder
    if os.environ.get('BENCH_TEST'):
        folder = os.path.join(folder, os.environ['BENCH_TEST'])
    os.makedirs(folder, exist_ok=True)
    script_path = os.path.join(folder, 'pad_script.txt')
    with open(script_path, 'w', encoding='utf-8') as fh:
        fh.write(script + '\n')
    # (29/12, the bench IOP in the save states) --port-state-check F: a state made at F, a pass from it, the memory
    # compared with the pass from the boot 30 and 120 frames on
    if getattr(args, 'port_state_check', None):
        lines.extend(port_state_check(args, game, script_path, int(args.port_state_check)))
        return None
    ref = []
    for line in open(os.path.join(out, 'frames.txt'), encoding='utf-8'):
        if not line.startswith('#'):
            v, c, sc = line.split()
            ref.append((int(c), int(sc, 16)))
    frames = int(getattr(args, 'until', 0) or 0) or len(ref)
    command = [sys.executable, os.path.join(HERE, 'port.py'), '--frames', str(frames + 200), '--name',
               f'follow-{args.name}{tag}', '--pad-script', script_path, '--game', game['path'],
               '--watch', ','.join(f'{w:x}' for w in [frame_word, scene_word] + extra_words),
               '--env', f'PS2X_PAD_CLOCK={frame_word:x}',
               '--env', 'PS2X_WATCH_AT_VBLANK=1']
    if not replay_common.GAME_RAND:
        command.append('--native-rand')
    if getattr(args, 'skips', None):
        command += ['--skip', ','.join(f'{a:x}' for a, _ in args.skips)]
    items = list(port_env if port_env is not None else (getattr(args, 'port_env', None) or [])) + list(extra_env)
    for item in items + bench_iop_env(game, items):
        command += ['--env', item]
    # (31/12, Harry: the tests near a known difference) --follow-from V: the port started from its own state kept from
    # an earlier follow of the same build, script and settings (runs/<game>/follow_cache/<record>/<key>), the newest one
    # before PCSX2's vsync V; the checks of the whole pass then start at its first compared vsync (BOOT_LO). No state
    # yet: this pass from the boot keeps one for the next.
    import hashlib as _hl
    follow_from_ = int(getattr(args, 'follow_from', 0) or 0)
    cache_key_ = _hl.sha1(json.dumps([port_build_stamp(game), script, sorted(e for e in items if not e.startswith(WATCH_ENVS))],
                                     default=str).encode()).hexdigest()[:12]
    cache_ = os.path.join(game['runs'], 'follow_cache', args.name, cache_key_)
    resumed_ = None
    if follow_from_ and sheets and not tag:
        meta_ = {}
        try:
            meta_ = json.load(open(os.path.join(cache_, 'meta.json')))
        except (OSError, ValueError):
            pass
        off_ = int(meta_.get('offset', 0) or 0)
        cands_ = [x for x in follow_states(cache_) if x[0] and off_ and x[0] + off_ <= follow_from_ - 50]
        if cands_:
            resumed_ = cands_[-1]
            command += ['--load-state', os.path.join(cache_, resumed_[2])]
            lines.append(f'RESUMED: the port from its state at its vblank {resumed_[0]} (frame {resumed_[1]}, about PCSX2 '
                         f'vsync {resumed_[0] + off_}), kept by an earlier follow of this build and settings; the whole '
                         f'pass\'s checks from there on')
        else:
            lines.append(f'RESUMED: no state yet for this build and settings before vsync {follow_from_}: this pass from '
                         f'the boot keeps one ({cache_})')
    args._follow_resumed = resumed_ is not None
    if sheets:
        # (29/12, the tests' speed) the port's state every PORT_FOLLOW_STATE_EVERY frames (follow/NAME/port_states,
        # made again with each follow: no states piling up), for a tracing to start near its difference
        states = os.path.join(folder, 'port_states')
        shutil.rmtree(states, ignore_errors=True)
        os.makedirs(states)
        win_states = 'Z:' + os.path.abspath(states).replace('/', '\\')
        # (30/12, A877: the timing's pass from a state, its log without the boot's steps) the disc's events in the
        # follow's own log (from the boot), for the steps (follow_steps)
        command += ['--env', 'PS2X_EVENT_LOG=cd']
        command += ['--env', f'PS2X_SAVE_STATE_EVERY_VBLANKS={PORT_FOLLOW_STATE_EVERY}',
                    '--env', f'PS2X_SAVE_STATE_DIR={win_states}']
        # (30/12) the bench IOP's final mix (compare_sound)
        sound_ = os.path.join(folder, 'port_sound.raw')
        if os.path.exists(sound_):
            os.remove(sound_)
        command += ['--env', 'PS2X_BENCH_IOP_SOUND=Z:' + os.path.abspath(sound_).replace('/', '\\')]
        # (30/12, the tests' speed: the sheets' second pass) the port's picture at each PCSX2 snapshot's counter taken in
        # this pass (PS2X_CAPTURE_AT_WORD: at the first vblank whose counter is that one, the game held until it is
        # written), follow/NAME/port_shots/counter_<hex>.png; the sheets' pass made only for the pictures missing
        shots_dir = os.path.join(folder, 'port_shots')
        shutil.rmtree(shots_dir, ignore_errors=True)
        os.makedirs(shots_dir)
        snaps_ = os.path.join(out, 'snapshots')
        lim_ = int(getattr(args, 'until', 0) or 0) or len(ref)
        at_ = sorted({ref[w][0] for w in (int(f[6:-4]) for f in (os.listdir(snaps_) if os.path.isdir(snaps_) else [])
                                          if f.startswith('vsync_') and f.endswith('.png') and f[6:-4].isdigit())
                      if w <= lim_ and w < len(ref) and ref[w][0] != 0})
        # (30/12, when the IOP's state starts to differ) the port's IOP and sound memory at each vsync PCSX2's
        # reference kept a state at (states/vsync_N.p2s, every 2000 vsyncs), compared after the pass
        dumps_dir = os.path.join(folder, 'state_dumps')
        shutil.rmtree(dumps_dir, ignore_errors=True)
        os.makedirs(dumps_dir)
        ref_states = sorted(int(f[6:-4]) for f in os.listdir(os.path.join(out, 'states'))
                            if f.startswith('vsync_') and f.endswith('.p2s') and f[6:-4].isdigit()) \
            if os.path.isdir(os.path.join(out, 'states')) else []
        trig_ = state_dump_triggers(ref, [n for n in ref_states if n <= lim_], frame_word)
        if trig_ and any(i.startswith('PS2X_BENCH_IOP=') for i in items):
            command += ['--env', f'PS2X_STATE_DUMP_AT_WORD={trig_}',
                        '--env', 'PS2X_STATE_DUMP_DIR=Z:' + os.path.abspath(dumps_dir).replace('/', '\\')]
            # (30/12, A916) the EE's memory too: the game's random state compared at PCSX2's states
            command += ['--env', 'PS2X_STATE_DUMP_EE=1']
        # (30/12) the port's seed at its boot (state.txt's seed lines: the seeding function's first argument)
        for _, _, fn_, _ in load_seeds(state_file(game)):
            command += ['--env', f'PS2X_SEED_LOG={fn_:x}']
            command += ['--env', 'PS2X_CLOCK_READ_LOG=64']  # (30/12) the clocks the seed reads (compare_seeds)
            # (31/12, with Harry: the seed given from the side the recording was made in to the other; this recording
            # made in PCSX2) PCSX2's own seed, read from its reference's trace, given to the port's seeding function
            # (the engine's givenArgument); --own-seed keeps the port's own (the clocks' brick measured alone)
            given_ = None if getattr(args, 'own_seed', False) else pcsx2_seed(game, out)
            if given_:
                command += ['--env', f'PS2X_ARG_SET={given_[0]:x}:{given_[1]:x}']
                lines.append(f'the seed: PCSX2\'s 0x{given_[1]:x} given to the port (the recording made in PCSX2)')
            # (31/12, rule 5: the kernel calls compared by hand, A950-A951) the port's kernel calls of its first
            # fields (the seed's window, PCSX2's kernel lines of vsyncs 100-199), compared by trace_seed_time
            command += ['--env', 'PS2X_KERNEL_LOG=counts']  # (A963: each call's line slowed the port to a stop) counts by vsync
        # (31/12, a new game: no state.txt yet) the logs autostate reads (the clocks' reads and writes for the seed and
        # the trace, the kernel's and the pad reads' lines) on in every follow, not only when a seed line exists
        if '--env' not in command or 'PS2X_CLOCK_READ_LOG=64' not in command:
            command += ['--env', 'PS2X_CLOCK_READ_LOG=64', '--env', 'PS2X_KERNEL_LOG=counts']
        if at_:
            command += ['--env', f'PS2X_CAPTURE_AT_WORD={frame_word:x}:' + ','.join(f'{c:x}' for c in at_),
                        '--env', 'PS2X_CAPTURE_AT_DIR=Z:' + os.path.abspath(shots_dir).replace('/', '\\')]
    args._follow_folder = folder if sheets else None  # (30/12) the follow's states for the cause's passes
    started = time.monotonic()
    # (29/12, the tests' speed: stopped at the first difference) the port's log read while it runs, each counter value
    # compared once the next one comes; at the first difference the run is stopped (port.py's stop file)
    import threading
    proc = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    said = []
    reader = threading.Thread(target=lambda: said.extend(proc.stdout), daemon=True)
    reader.start()
    run = None
    while run is None and proc.poll() is None:
        run = next((l.split('the run:', 1)[1].strip() for l in list(said) if 'the run:' in l), None)
        time.sleep(0.5)
    if run is None:
        run = next((l.split('the run:', 1)[1].strip() for l in list(said) if 'the run:' in l), None)
    if run is None:
        raise SystemExit('the port did not run:\n' + ''.join(said)[-3000:])

    def runs(seq):
        # [(counter, screen at its first frame, frames it lasted)], in order
        out_ = []
        for c, sc in seq:
            if out_ and out_[-1][0] == c:
                out_[-1][2] += 1
            else:
                out_.append([c, sc, 1])
        return out_
    a = runs(ref[:frames])
    # (29/12, A755: a port frame of a load spans several fields, the counter 2 -> 12 in one) the port's values at each
    # vblank's start (PS2X_WATCH_AT_VBLANK: once the field before ran), beside PCSX2's at each vsync; the port's frame
    # each vblank came in kept for the tracing's windows
    pat = re.compile(r'\[bench\] vblank (\d+) frame (\d+) watch((?: 0x[0-9a-f]+=0x[0-9a-f]+)+)(?: pub (\d+))?')
    pair = re.compile(r'0x([0-9a-f]+)=0x([0-9a-f]+)')
    port_extra = []  # each vblank's extra words
    port, port_frames, done_i, v, p_, difference, pos, rest = [], [], 0, 0, 0, None, 0, ''
    port_vblanks = []
    port_pubs = []  # (30/12, A873) the renderer's publishes at each vblank (None: a build without them)
    boot_lengths = []
    log = os.path.join(run, 'port.log')

    def take():
        nonlocal pos, rest
        if not os.path.isfile(log):
            return
        with open(log, encoding='utf-8', errors='replace') as fh:
            fh.seek(pos)
            chunk = fh.read()
            pos = fh.tell()
        text = rest + chunk
        cut = text.rfind('\n') + 1
        rest = text[cut:]
        for line in text[:cut].splitlines():
            m = pat.search(line)
            if m:
                vals = {int(a_, 16): int(b_, 16) for a_, b_ in pair.findall(m.group(3))}
                port.append((vals.get(frame_word, 0), vals.get(scene_word, 0)))
                port_extra.append(tuple(vals.get(w, 0) for w in extra_words))
                port_frames.append(int(m.group(2)))
                port_vblanks.append(int(m.group(1)))
                port_pubs.append(int(m.group(4)) if m.group(4) else None)

    state = {'i': 0, 'j': 0, 'started': False}
    boot_skipped = []

    def compare(final):
        nonlocal done_i, v, p_
        b = runs(port)
        upto = len(b) if final else len(b) - 1  # the last value still under way
        while state['i'] < len(a) and state['j'] < upto:
            x, y = a[state['i']], b[state['j']]
            if not state['started']:
                # (29/12, A754) the boot: PCSX2 boots its BIOS before the game, the port starts at the game; the values
                # each side shows before the first one both show are the boot's, said (boot_lengths), not compared. The
                # counter only goes up there: the side with the smaller value goes on.
                if x[0] != y[0]:
                    if x[0] < y[0]:
                        boot_skipped.append(('PCSX2', x[0], x[2]))
                        v += x[2]
                        state['i'] += 1
                    else:
                        boot_skipped.append(('port', y[0], y[2]))
                        p_ += y[2]
                        state['j'] += 1
                    continue
                state['started'] = True
                boot_lengths[:] = [v, p_]
                # the first common value's own length begins at a moment the boot set: not compared either
                v += x[2]
                p_ += y[2]
                state['i'] += 1
                state['j'] += 1
                done_i = state['j']
                continue
            last = final and (state['i'] + 1 >= len(a) or state['j'] + 1 >= len(b))
            if x[0] != y[0] or x[1] != y[1] or (x[2] != y[2] and not last):
                return (f'FIRST DIFFERENCE at PCSX2 vsync {v} / port frame {p_}: PCSX2 counter {x[0]} screen '
                        f'{x[1]:x} for {x[2]} vsyncs, the port counter {y[0]} screen {y[1]:x} for {y[2]} frames')
            v += x[2]
            p_ += y[2]
            state['i'] += 1
            state['j'] += 1
            done_i = state['j']
        return None

    # (29/12, A783: the port hung at its boot, 10 minutes before it was seen by hand) a port whose log stays still for
    # 120 s is stopped and the pass said HUNG (not valid)
    log_path, last_size, still_since = os.path.join(run, 'port.log'), -1, time.monotonic()
    # (29/12, the IOP's speed measured over a whole pass) --follow-run-on: the port not stopped at the first difference
    run_on = getattr(args, 'follow_run_on', False)
    # (30/12, A851, rule 5: a port at half a field a second found by hand after 8 minutes) a port under a field a second
    # over a minute is stopped and the pass said SLOW (not valid)
    pace = [(time.monotonic(), 0)]
    # (01/01/2027, B052: no --until, the port ran on past the reference's end, 52520 frames in 902 s against 422 s) the
    # reference's own length when no --until is given
    until_ = int(getattr(args, 'until', 0) or 0) or len(ref)
    while proc.poll() is None and (difference is None or run_on):
        time.sleep(2)
        take()
        if sheets:  # (30/12) the follow's states rolled: the newest kept (the disk's rule)
            try:
                keep_ = None
                if follow_from_ and not resumed_:  # (31/12) and the newest before --follow-from, for the cache
                    before_ = [x for x in follow_states(states) if x[0] and x[0] + 150 <= follow_from_]
                    keep_ = before_[-1][2] if before_ else None
                for _, _, f_ in follow_states(states)[:-PORT_FOLLOW_STATES_KEPT]:
                    if f_ != keep_:
                        os.remove(os.path.join(states, f_))
            except OSError:
                pass
        now_ = time.monotonic()
        pace.append((now_, len(port_vblanks)))
        while len(pace) > 2 and now_ - pace[1][0] >= 60:
            pace.pop(0)
        if now_ - pace[0][0] >= 60 and port_vblanks and len(port_vblanks) - pace[0][1] < (now_ - pace[0][0]):
            open(os.path.join(run, 'stop'), 'w').close()
            lines.append(f'NOT VALID: the port SLOW ({len(port_vblanks) - pace[0][1]} fields in {now_ - pace[0][0]:.0f} s, '
                         f'at its vblank {port_vblanks[-1]}): stopped')
            args._follow_invalid = True
            break
        if difference is None:
            difference = compare(False)
        # (30/12, A872: --until 3700, the port ran on to its frame 20796, 404 s instead of about 80) with --until, the
        # port stopped once every value of the reference up to there is compared, 100 fields further for the logs'
        # comparisons (disc reads, SIF packets) to hold the window whole
        if difference is None and until_ and state['i'] >= len(a) and port_vblanks and \
                port_vblanks[-1] >= until_ + 100:
            open(os.path.join(run, 'stop'), 'w').close()
            lines.append(f'the port stopped at its vblank {port_vblanks[-1]}: the reference compared up to --until {until_}')
            break
        size_ = os.path.getsize(log_path) if os.path.isfile(log_path) else 0
        if size_ != last_size:
            last_size, still_since = size_, time.monotonic()
        elif time.monotonic() - still_since > 120:
            open(os.path.join(run, 'stop'), 'w').close()
            lines.append(f'NOT VALID: the port HUNG (its log still for 120 s at {size_} bytes: {log_path})')
            args._follow_invalid = True
            break
        if difference and not run_on:
            open(os.path.join(run, 'stop'), 'w').close()
    proc.wait()
    take()
    if difference is None:
        difference = compare(True)
    # (30/12, A879: the port's log stopped at its vblank 3415 with no end line, the pass said "the same over 3350
    # values" as if whole) a port ended before --until with no difference and no stop of the bench's: not valid
    if not difference and until_ and not getattr(args, '_follow_invalid', False) and \
            not os.path.exists(os.path.join(run, 'stop')) and (not port_vblanks or port_vblanks[-1] < until_):
        tail_ = ''
        try:
            tail_ = [l.strip() for l in open(log, errors='replace')][-1][:200]
        except (OSError, IndexError):
            pass
        lines.append(f'NOT VALID: the port ended at its vblank {port_vblanks[-1] if port_vblanks else 0} before '
                     f'--until {until_}, nobody stopping it (its log\'s last line: {tail_})')
        args._follow_invalid = True
    lines.append(f'the port followed {args.name}: {len(port)} frames in {time.monotonic() - started:.0f} s ({run}); '
                 f'{len(script.split(",")) if script else 0} pad entries (exact bytes), {len(unkeyed)} frames not keyed')
    lines.append(console_language_check(os.path.join(run, 'port.log')))
    lines.append(port_time_line(os.path.join(run, 'port.log')))
    # (30/12, A870: the port stopped at frame 0 on a fault, read by hand in port.log) the port's own stop line, and a
    # pass whose port ran no frame said not valid at once
    if not port:
        try:
            for l in open(os.path.join(run, 'port.log'), errors='replace'):
                if l.startswith('sc3: stopped') or '[native:fault]' in l:
                    lines.append('NOT VALID: the port ran no frame: ' + l.strip()[:300])
                    break
            else:
                lines.append('NOT VALID: the port ran no frame (nothing in its log says why)')
        except OSError:
            lines.append('NOT VALID: the port ran no frame (no port.log)')
        args._follow_invalid = True
    # (29/12, A766: "the IOP's timing not measured ... its rules off" in port.log, found by hand, the result used for
    # two runs) a rule the settings ask for that the port says it turned off: the pass is not valid, said at once
    off = []
    try:
        for l in open(os.path.join(run, 'port.log'), errors='replace'):
            if l.startswith('[bench]') and ('rules off' in l or 'rule off' in l or 'not measured' in l):
                if l.strip() not in off:
                    off.append(l.strip())
    except OSError:
        pass
    if off:
        lines.append('NOT VALID: the port turned off rules the settings ask for (its result not used): ' + ' | '.join(off[:5]))
        args._follow_invalid = True
    # (29/12, rule 4: the port gives the same pass twice) the pass's frames (counter, screen) kept by the port's build,
    # the script and the settings; a follow made again with the same three goes the same way over the frames both
    # have, or the run is said NOT DETERMINISTIC (its result not used)
    try:
        import hashlib as _h
        key = _h.sha1(json.dumps([port_build_stamp(game), script, command[command.index('--pad-script') + 2:]],
                                 default=str).encode()).hexdigest()[:16]
        fp_path = os.path.join(passes_folder, 'passes.json')
        passes = json.load(open(fp_path)) if os.path.isfile(fp_path) else {}
        seen = passes.get(key)
        if seen:
            n_ = min(len(seen), len(port))
            bad = next((i for i in range(n_) if list(seen[i]) != list(port[i])), None)
            if bad is not None:
                lines.append(f'NOT DETERMINISTIC: the same follow went another way at its frame {port_frames[bad]} '
                             f'(counter {seen[bad][0]} screen {seen[bad][1]:x} before, {port[bad][0]} {port[bad][1]:x} '
                             f'now): this result not used, to trace')
            else:
                lines.append(f'determinism: the same as the last pass with these settings over {n_} frames')
        if not seen or len(port) > len(seen):
            passes[key] = [list(x) for x in port]
            passes = dict(list(passes.items())[-8:])
            json.dump(passes, open(fp_path, 'w'))
    except Exception as e:  # noqa: BLE001
        lines.append(f'determinism: not checked ({e})')
    if boot_lengths:
        lines.append(f'boot (not compared): PCSX2 {boot_lengths[0]} vsyncs, the port {boot_lengths[1]} frames before the '
                     f'first value both show; values shown by one side only: '
                     + (', '.join(f'{w} {c} for {n}' for w, c, n in boot_skipped) or 'none'))
    lines.append(difference or f'the same over {done_i} counter values ({v} vsyncs)')
    replay_common.BOOT_LO = 200
    if resumed_ is not None and boot_lengths:
        replay_common.BOOT_LO = max(200, boot_lengths[0])  # the first vsync both sides showed after the state
    elif follow_from_ and sheets and not tag and port_vblanks and not getattr(args, '_follow_invalid', False):
        try:  # (31/12) the state kept for the next --follow-from, with this pass's offset (PCSX2's vsync - the vblank)
            k_ = min(p_, len(port_vblanks) - 1)
            off_ = v - port_vblanks[k_]
            before_ = [x for x in follow_states(os.path.join(folder, 'port_states'))
                       if x[0] and x[0] + off_ <= follow_from_ - 50]
            if before_:
                os.makedirs(cache_, exist_ok=True)
                for _, _, old_f in follow_states(cache_):
                    os.remove(os.path.join(cache_, old_f))
                shutil.copy2(os.path.join(folder, 'port_states', before_[-1][2]), os.path.join(cache_, before_[-1][2]))
                json.dump({'offset': off_}, open(os.path.join(cache_, 'meta.json'), 'w'))
                lines.append(f'RESUMED: the port\'s state at its vblank {before_[-1][0]} kept for --follow-from {follow_from_}')
        except OSError as e:
            lines.append(f'RESUMED: no state kept ({e})')
    # (31/12, A969-A973) the port's frames frozen while its vblanks go on (a game stuck in a load or a film whose data
    # never comes), whatever the screen word shows: said beside the result
    try:
        import autostate
        fv_ = autostate.frame_vblanks(log)
        if fv_:
            last_f_, last_vb_ = max(fv_.items(), key=lambda kv: kv[0])
            all_vb_ = max((int(m_.group(1)) for m_ in (_re_match(r'\[bench\] vsync (\d+) cycle', l_)
                                                          for l_ in open(log, errors='replace')) if m_), default=0)
            if all_vb_ - last_vb_ > 300:  # (A976: 176 vblanks at a film's start, the pass cut there)
                lines.append(f'FROZEN: the port ended no frame after its frame {last_f_} (vblank {last_vb_}); its vblanks went '
                             f'on to {all_vb_} ({all_vb_ - last_vb_} vblanks without a frame)')
    except Exception as e:  # noqa: BLE001
        lines.append(f'FROZEN: not checked ({e})')
    # (30/12, A840, rule 5: a film's preparation and end read by hand in the port's log) the extra words' changes
    # compared, each at the game's counter it came in on both sides
    if extra_words:
        try:
            lines.extend(compare_extra_words(os.path.join(out, 'words.txt'), ref, port, port_extra, extra_words))
        except Exception as e:  # noqa: BLE001
            lines.append(f'extra words: not compared ({e})')
    # (29/12, rule 5: the disc reads compared by hand once) with the bench's IOP, its disc reads against PCSX2's
    if any(i.startswith('PS2X_BENCH_IOP_CDLOG=') for i in items):
        try:
            if not resumed_:  # in order from the boot
                lines.extend(compare_disc_reads(os.path.join(out, 'pcsx2_events.txt'), log))
        except Exception as e:  # noqa: BLE001
            lines.append(f'disc reads: not compared ({e})')
        try:
            k_ = min(p_, len(port_vblanks) - 1)
            lines.extend(compare_disc_sectors(os.path.join(out, 'pcsx2_events.txt'), log, v,
                                              v - port_vblanks[k_] if port_vblanks else 0, namer=disc_namer(game)))
            lines.extend(compare_disc_files(os.path.join(out, 'pcsx2_events.txt'), log, v,
                                            v - port_vblanks[k_] if port_vblanks else 0, disc_namer(game)))
            # (31/12, rule 13) the devices' activity: the origin of a difference the disc, the sound or the RPC
            # calls show, said first when found
            act_ = compare_activity(os.path.join(out, 'pcsx2_events.txt'), log, v,
                                    v - port_vblanks[k_] if port_vblanks else 0)
            lines[:0] = [x for x in act_ if x.startswith('ACTIVITY ORIGIN')]
            lines.extend(x for x in act_ if not x.startswith('ACTIVITY ORIGIN'))
        except Exception as e:  # noqa: BLE001
            lines.append(f'disc sectors: not compared ({e})')
    if any(i.startswith('PS2X_BENCH_IOP_SIFLOG=') for i in items):
        try:
            if not resumed_:  # in order from the boot
                lines.extend(compare_sif_packets(os.path.join(out, 'pcsx2_events.txt'), log))
        except Exception as e:  # noqa: BLE001
            lines.append(f'SIF packets: not compared ({e})')
        try:
            lines.extend(compare_rpc_calls(os.path.join(out, 'pcsx2_events.txt'), log, v,
                                           upto_counter=ref[min(v, len(ref) - 1)][0] if ref else None))
        except Exception as e:  # noqa: BLE001
            lines.append(f'RPC calls: not compared ({e})')
    if any(i.startswith(('PS2X_BENCH_IOP_CDLOG=', 'PS2X_BENCH_IOP_SIFLOG=')) for i in items) and not resumed_:
        try:
            # from the game's start on both sides: its counter's first value other than 0
            j_v = next((i for i, (c_, _) in enumerate(ref) if c_), 0)
            j_q = next((port_vblanks[i] for i, (c_, _) in enumerate(port) if c_), 0)
            lines.append(f'JOURNAL: from the game\'s start, PCSX2 vsync {j_v}, the port vblank {j_q}')
            k_ = min(p_, len(port_vblanks) - 1)
            lines.extend(compare_journal(os.path.join(out, 'pcsx2_events.txt'), log, upto_vsync=v, from_vsync=j_v,
                                         from_vblank=j_q, upto_vblank=port_vblanks[k_] if port_vblanks else None))
        except Exception as e:  # noqa: BLE001
            lines.append(f'JOURNAL: not compared ({e})')
    # (30/12, the roadmap: sound after pictures) both sides' final mix, field by field
    if sheets and any(i.startswith('PS2X_BENCH_IOP=') for i in items):
        try:
            lines.extend(compare_sound(out, folder, log, ref, port, port_vblanks, v))
        except Exception as e:  # noqa: BLE001
            lines.append(f'SOUND: not compared ({e})')
        try:
            j_v = next((i for i, (c_, _) in enumerate(ref) if c_), 0)
            j_q = next((port_vblanks[i] for i, (c_, _) in enumerate(port) if c_), 0)
            sp_ = compare_sound_presence(out, folder, log, v, j_v - j_q)
            lines[:0] = [x for x in sp_ if x.startswith('SOUND MISSING')]
            lines.extend(x for x in sp_ if not x.startswith('SOUND MISSING'))
        except Exception as e:  # noqa: BLE001
            lines.append(f'sound presence: not checked ({e})')
        # (31/12, A969-A972: the later passes of this follow waited for a frame the game never ended in a film, until
        # their timeout) those passes also stop at the vblank this follow reached, plus a few
        try:
            last_v_ = max((int(m_.group(1)) for m_ in (_re_match(r'\[bench\] vsync (\d+) cycle', l_)
                                                         for l_ in open(log, errors='replace')) if m_), default=0)
            args._vblank_limit = last_v_ + 10 if last_v_ else None
        except OSError:
            args._vblank_limit = None
        # (31/12, with Harry: state.txt's lines found by the bench, for every port) the seed line found on its own and
        # set beside state.txt's; written there (marked auto) when state.txt has none
        try:
            if not resumed_:  # (31/12) the boot's lines: a pass from the boot only
                lines.extend(auto_state(game, log))
        except Exception as e:  # noqa: BLE001
            lines.append(f'AUTO STATE: not found ({e})')
        # (31/12, rule 26) --autostate: the time words (vblank, timer) found from the game's memory on consecutive
        # frames of a pass of the follow's own script, set beside state.txt's
        if getattr(args, 'autostate', False) and not resumed_:
            try:
                lines.extend(auto_time_words(args, game, folder, log))
            except Exception as e:  # noqa: BLE001
                lines.append(f'AUTO STATE time words: not found ({e})')
        try:
            if not resumed_:
                lines.extend(compare_seeds(game, out, log))
        except Exception as e:  # noqa: BLE001
            lines.append(f'SEED: not compared ({e})')
        # (31/12, rule 5: A946-A962 traced by hand) the seed's time followed down on its own: the IOP's answers
        # command by command, the kernel calls, the drive's seeks and sectors
        try:
            win_ = None
            for l_ in lines:
                m_ = _re_search(r'SEED counters: set at PCSX2 vsync (\d+) .*stopped at PCSX2 vsync (\d+)', l_)
                if m_:
                    win_ = (int(m_.group(1)), int(m_.group(2)))
            if not resumed_:
                k_ = min(p_, len(port_vblanks) - 1)
                lines.extend(trace_seed_time(out, log, window=win_,
                                             upto=(v, port_vblanks[k_]) if port_vblanks else None))
        except Exception as e:  # noqa: BLE001
            lines.append(f'SEED TIME: not followed ({e})')
    if sheets and os.path.isdir(os.path.join(folder, 'state_dumps')):
        try:
            frame_of_ = {}
            for (c_, _), f_ in zip(port, port_frames):
                frame_of_.setdefault(c_, f_)
            lines.extend(follow_state_compare(args, game, out, folder, ref, v, frame_of_))
        except Exception as e:  # noqa: BLE001
            lines.append(f'STATE: the run\'s IOP and sound memory not compared ({e})')
    if sheets:
        # the tracing first: its PCSX2 pass takes the picture of the difference's own vsync, for its sheet
        if difference and not getattr(args, 'no_follow_trace', False) and not getattr(args, '_follow_invalid', False):
            # the window kept after the boot's value: before it the two sides do not run the same frames (PCSX2's BIOS)
            boot_end = port_frames[min(boot_lengths[1], len(port_frames) - 1)] if boot_lengths else 0
            k = min(p_, len(port_frames) - 1)
            # (29/12, A756) PCSX2's vsyncs against the port's fields: the port's field F is PCSX2's frame F + d (the
            # entry k: the port's values at its vblank K, once its field K-1 ran; PCSX2's line v, once its frame v ran)
            fieldmap = {'d': v - (port_vblanks[k] - 1), 'frame_hi': port_frames[k] + 1, 'gap_vsync': v,
                        'boot_vsync': boot_lengths[0] if boot_lengths else 0, 'follow_log': log}
            # (02/01/2027, B088: the port's frames and fields apart, the memories paired by frames at a wrong moment)
            # each port frame's first vblank: its memory paired with PCSX2's at that field (the memories by fields)
            frame_vblank = {}
            for f_, vb_ in zip(port_frames, port_vblanks):
                frame_vblank.setdefault(f_, vb_)
            fieldmap['frame_vblank'] = frame_vblank
            follow_trace(args, game, script_path, folder, v, port_frames[k], lines, first_frame=boot_end,
                         fieldmap=fieldmap)
        follow_sheets(args, game, out, command, ref, port, port_frames, v if difference else None, folder, lines,
                      port_pubs=port_pubs)
    # (30/12, Harry: the bench learns by itself) the pass beside the last valid one, the causes kept (--learned)
    # (a difference made on purpose, PS2X_POKE: a test of the bench, nothing learnt from it)
    if sheets and not tag and not resumed_ and not getattr(args, '_follow_invalid', False) and \
            not any(l.startswith('NOT DETERMINISTIC') for l in lines) and \
            not any(e.startswith('PS2X_POKE=') for e in items):
        try:
            learn_from_follow(args, game, lines, v if difference else None, v)
        except Exception as e:  # noqa: BLE001
            lines.append(f'learned: not kept ({e})')
    return v if difference else None


def follow_moments(pcsx2_events, port_log, off, lo, hi, lines):
    """(29/12, the moment's cause chained to the tracing) a difference in time only: the disc's reads of the window
    on both sides, paired in order by sector, each one's frame (PCSX2's vsync less the window's offset) and its drive
    start in IOP cycles after the vblank before it. Every read is listed (follow/NAME/trace/moments.txt); the first one
    that came at another frame, or whose drive started at another moment, is said."""
    p_at, last_v = [], None
    try:
        for l in cached_lines(pcsx2_events):
            m = _re_match(r'frame (\d+) vsync iop (\d+)', l)
            if m:
                last_v = int(m.group(2))
                continue
            m = _re_match(r'frame (\d+) cdread lsn (\d+) sectors (\d+) iop (\d+)', l)
            if m and last_v is not None:
                p_at.append((int(m.group(2)), int(m.group(1)) - off, (int(m.group(4)) - last_v) & 0xffffffff))
        q_at = []
        frame_of = None
        for l in cached_lines(port_log):
            m = _re_search(r'event cdread lsn (\d+) sectors \d+ frame (\d+)', l)
            if m:
                frame_of = int(m.group(2))
            m = _re_search(r'event cdreadat lsn (\d+) after-vblank (\d+) iop', l)
            if m and frame_of is not None and lo <= frame_of <= hi:
                q_at.append((int(m.group(1)), frame_of, int(m.group(2))))
    except OSError as e:
        lines.append(f'MOMENTS: not compared ({e})')
        return
    rows, first, j = [], None, 0
    for lsn, qf, qa in q_at:
        k = next((i for i in range(j, len(p_at)) if p_at[i][0] == lsn), None)
        if k is None:
            continue
        j = k + 1
        pf, pa = p_at[k][1], p_at[k][2]
        rows.append(f'{lsn} {pf} {pa} {qf} {qa}')
        if first is None and (pf != qf or pa != qa):
            first = (lsn, pf, pa, qf, qa)
    path = os.path.join(os.path.dirname(os.path.dirname(pcsx2_events)), 'moments.txt')
    with open(path, 'w', encoding='utf-8') as fh:
        fh.write('sector pcsx2_frame pcsx2_after_vblank port_frame port_after_vblank (IOP cycles)\n')
        fh.writelines(r + '\n' for r in rows)
    if first:
        lsn, pf, pa, qf, qa = first
        lines.append(f'MOMENTS: the first read apart: sector {lsn}, PCSX2 at the port\'s frame {pf} (drive {pa} IOP cycles '
                     f'after the vblank), the port at {qf} ({qa}, {qa - pa:+d}); {len(rows)} reads paired ({path})')
    else:
        lines.append(f'MOMENTS: {len(rows)} reads paired, all at the same frame and moment: the time comes from '
                     f'elsewhere (the IOP\'s requests, the sound) ({path})')


def follow_pcsx2_trace(args):
    t = getattr(args, 'follow_pcsx2_trace', None)
    if not t:
        return None
    rng, _, frames_ = t.partition('@')
    a, _, b = rng.partition('-')
    f0, _, f1 = frames_.partition('-')
    return int(a, 16), int(b, 16), int(f0), int(f1 or f0)


def state_dump_triggers(ref, vsyncs, word):
    """(30/12, when the IOP's state starts to differ) the port's dumps asked at the same moments as PCSX2's vsyncs:
    each vsync v's dump made at the start of the port's vblank after the one whose counter value and run position
    (consecutive vsyncs with it, from 0) are PCSX2's at v - 1 (the follow pairs them so up to the first difference).
    PS2X_STATE_DUMP_AT_WORD's value, or None."""
    pos, out = [], []
    for i, (c, _) in enumerate(ref):
        pos.append(pos[-1] + 1 if i and ref[i - 1][0] == c else 0)
    for v in sorted(vsyncs):
        if 1 <= v < len(ref) and ref[v - 1][0] != 0:
            out.append(f'{ref[v - 1][0]:x}@{pos[v - 1]}=v{v}')
    return f'{word:x}:' + ','.join(out) if out else None


def pcsx2_state_pieces(p2s):
    """(30/12) PCSX2's state file: its IOP RAM (iopMemory.bin) and its sound memory (SPU2.bin from byte 65540, found
    against the bench's own dump: 99.9 % the same)"""
    import zipfile
    with zipfile.ZipFile(p2s) as z:
        return z.read('iopMemory.bin'), z.read('SPU2.bin')[65540:65540 + 0x200000]


def compare_hw_regs(what, pairs):
    """(30/12, the tracing's whole state) the IOP's interrupt and DMA controllers' registers, PCSX2's hardware page
    (iopHw) beside the port's at the same addresses: [(vsync, PCSX2's file or bytes, the port's file, its moment)]; the
    first vsync where one is apart, each register apart said by name"""
    seen = 0
    for v, a_, b_, at in pairs:
        if isinstance(a_, (bytes, bytearray)):
            a = a_
        elif os.path.isfile(a_):
            a = open(a_, 'rb').read()
        else:
            continue
        if not os.path.isfile(b_):
            continue
        b = open(b_, 'rb').read()
        seen += 1
        w_ = lambda m, x: int.from_bytes(m[x:x + 4], 'little')
        apart = [(o, n) for o, n in sorted(IOP_HW_REGS.items()) if w_(a, o) != w_(b, o)]
        if apart:
            return [f'STATE: {what} first apart at PCSX2 vsync {v} (the port {at}): ' + ', '.join(
                f'{n} PCSX2 {w_(a, o):08x} the port {w_(b, o):08x}' for o, n in apart[:12])
                + (f' (+{len(apart) - 12} more)' if len(apart) > 12 else '')]
    return [f'STATE: {what} the same at the {seen} vsync(s)' if seen else f'STATE: {what} not compared (no dump)']


def compare_state_dumps(what, pairs, shown=6):
    """(30/12, the tracing's whole state, not chosen pieces) a piece of the machine's state at each vsync of a window,
    PCSX2's beside the port's: [(vsync, PCSX2's file, the port's file, the port's moment)]. The first vsync where they
    are apart, its first word apart and the ranges apart (each its first address, its length, PCSX2's and the port's
    first words); the same over the window otherwise. No tolerance: every byte counts."""
    out, seen = [], 0
    for v, a_path, b_path, at in pairs:
        if not (os.path.isfile(a_path) and os.path.isfile(b_path)):
            continue
        a, b = open(a_path, 'rb').read(), open(b_path, 'rb').read()
        n = min(len(a), len(b)) // 4 * 4
        seen += 1
        if a[:n] == b[:n]:
            continue
        ranges, start, last = [], None, None
        for x in range(0, n, 4):
            if a[x:x + 4] != b[x:x + 4]:
                if start is None or x - last > 16:
                    if start is not None:
                        ranges.append((start, last + 4))
                    start = x
                last = x
        ranges.append((start, last + 4))
        words = sum(1 for x in range(0, n, 4) if a[x:x + 4] != b[x:x + 4])
        w_ = lambda m, x: int.from_bytes(m[x:x + 4], 'little')
        out.append(f'STATE: {what} first apart at PCSX2 vsync {v} (the port {at}): {words} word(s) in {len(ranges)} '
                   f'range(s); the first at 0x{ranges[0][0]:x} (PCSX2 {w_(a, ranges[0][0]):08x}, the port '
                   f'{w_(b, ranges[0][0]):08x}) ({a_path}, {b_path})')
        for lo_, hi_ in ranges[:shown]:
            out.append(f'  0x{lo_:x}-0x{hi_:x} ({(hi_ - lo_) // 4} word(s)): PCSX2 {w_(a, lo_):08x}, the port {w_(b, lo_):08x}')
        return out
    return [f'STATE: {what} the same at the {seen} vsync(s) of the window' if seen else
            f'STATE: {what} not compared (no dump on one side)']


def apart_set(a, b):
    """(30/12) the word offsets where two memories differ (4 KB blocks compared first)"""
    out = set()
    n = min(len(a), len(b))
    for blk in range(0, n, 4096):
        if a[blk:blk + 4096] != b[blk:blk + 4096]:
            for x in range(blk, min(blk + 4096, n), 4):
                if a[x:x + 4] != b[x:x + 4]:
                    out.add(x)
    return out


def describe_words(what, words, a, b, v, shown=6):
    """the words of a set as ranges (each its first address, its length, PCSX2's and the port's first words)"""
    ranges, start, last = [], None, None
    for x in sorted(words):
        if start is None or x - last > 16:
            if start is not None:
                ranges.append((start, last + 4))
            start = x
        last = x
    if start is not None:
        ranges.append((start, last + 4))
    w_ = lambda m, x: int.from_bytes(m[x:x + 4], 'little')
    out = [f'STATE: {what} at PCSX2 vsync {v}: {len(words)} word(s) in {len(ranges)} range(s)']
    for lo_, hi_ in ranges[:shown]:
        out.append(f'  0x{lo_:x}-0x{hi_:x} ({(hi_ - lo_) // 4} word(s)): PCSX2 {w_(a, lo_):08x}, the port {w_(b, lo_):08x}')
    return out


def window_beyond_first(iop_dir, vsyncs, d):
    """(30/12, A895: 98,367 words of the EE's memory apart at a window's first frame, its "first word apart" the noise
    of a film's buffers) each piece of the window's state (the EE's memory from 0x100000, the IOP's, the sound's):
    the words apart at the window's first vsync are its baseline; the first vsync where words apart beyond it come,
    and those words, said. The EE's dumps (32 MB each) deleted once read."""
    out = []
    for what, p_pat, q_pat, lo_byte in (('EE RAM', 'pcsx2_ee_v{}.bin', 'ee_v{}.bin', ANALYSIS_REGION[0]),
                                        ('IOP RAM', 'pcsx2_v{}.bin', 'iop_v{}.bin', 0),
                                        ('sound RAM', 'pcsx2_spu_v{}.bin', 'spu_v{}.bin', 0)):
        base, base_v, found = None, None, None
        for v in vsyncs:
            a_, b_ = os.path.join(iop_dir, p_pat.format(v)), os.path.join(iop_dir, q_pat.format(v - d + 1))
            if not (os.path.isfile(a_) and os.path.isfile(b_)):
                continue
            a, b = open(a_, 'rb').read(), open(b_, 'rb').read()
            words = {x for x in apart_set(a, b) if x >= lo_byte}
            if base is None:
                base, base_v = words, v
                continue
            new_ = words - base
            if new_:
                found = describe_words(f'{what} apart beyond the window\'s first vsync {base_v} ({len(base)} word(s) '
                                       f'there)', new_, a, b, v)
                break
        if base is None:
            out.append(f'STATE: {what} in the window: not compared (no dump)')
        elif found:
            out.extend(found)
        else:
            out.append(f'STATE: {what} in the window: nothing apart beyond its first vsync {base_v} ({len(base)} word(s) '
                       f'there)')
    for f in os.listdir(iop_dir):  # the EE's dumps: 32 MB each
        if 'ee_v' in f:
            try:
                os.remove(os.path.join(iop_dir, f))
            except OSError:
                pass
    return out


def follow_state_compare(args, game, out, folder, ref, upto, frame_of=None):
    """(30/12, when the IOP's state starts to differ) the port's IOP and sound memory at each of PCSX2's reference
    states up to the compared vsync, against the state's own. The words apart at the first state are the baseline
    (mostly the boot's: PCSX2 boots its BIOS's OSD, the port the game); the first state with words apart beyond it is
    said, and with --state-search narrowed (state_search)."""
    dumps = os.path.join(folder, 'state_dumps')
    found = sorted(int(m.group(1)) for f in os.listdir(dumps)
                   if (m := re.fullmatch(r'iop_v(\d+)\.bin', f)) and int(m.group(1)) <= upto)
    if not found:
        return ['STATE: the run\'s IOP and sound memory: no dump made (no reference state reached)']
    out_lines, base, first_new = [], {}, {}
    for n in found:
        iop_p, spu_p = pcsx2_state_pieces(os.path.join(out, 'states', f'vsync_{n}.p2s'))
        for what, pa, port_file in (('IOP RAM', iop_p, f'iop_v{n}.bin'), ('sound RAM', spu_p, f'spu_v{n}.bin')):
            q = open(os.path.join(dumps, port_file), 'rb').read()
            words = apart_set(pa, q)
            if what not in base:
                base[what] = (n, words)
                out_lines.extend(describe_words(f'{what} (the run, the first state: the baseline)', words, pa, q, n))
            elif what not in first_new and words - base[what][1]:
                first_new[what] = n
                out_lines.extend(describe_words(f'{what} (the run, apart beyond the baseline)', words - base[what][1],
                                                pa, q, n))
    try:
        import zipfile
        hw_pairs = []
        for n in found:
            with zipfile.ZipFile(os.path.join(out, 'states', f'vsync_{n}.p2s')) as z:
                hw_pairs.append((n, z.read('iopHwRegs.bin'), os.path.join(dumps, f'hw_v{n}.bin'), 'the same moment'))
        out_lines.extend(compare_hw_regs('IOP registers (the run, at PCSX2\'s states)', hw_pairs))
    except Exception as e:  # noqa: BLE001
        out_lines.append(f'STATE: IOP registers (the run) not compared ({e})')
    for what in ('IOP RAM', 'sound RAM'):
        out_lines.append(f'STATE: {what} (the run): ' + (
            f'nothing apart beyond the baseline (vsync {base[what][0]}) at the states {", ".join(map(str, found))}'
            if what not in first_new else
            f'apart beyond the baseline (vsync {base[what][0]}) from vsync {first_new[what]}'))
    try:
        out_lines.extend(compare_random_states(game, out, dumps, found))
    except Exception as e:  # noqa: BLE001
        out_lines.append(f'RANDOM: not compared at the states ({e})')
    if getattr(args, 'state_search', False):
        if first_new:
            what = min(first_new, key=first_new.get)
            hi = first_new[what]
            lo = max(n for n in found if n < hi)
            out_lines.extend(state_search(args, game, out, folder, ref, lo, hi, frame_of or {},
                                          baseline={w: b[1] for w, b in base.items()},
                                          baseline_at=base[what][0]))
        else:
            # the baseline itself: from the first vsync both run (the boot's end) to the first state
            b0 = next((v for v in range(1, len(ref)) if ref[v - 1][0] != 0), 1)
            out_lines.extend(state_search(args, game, out, folder, ref, b0 - 1, found[0], frame_of or {}))
    return out_lines


def drive_timeline(ev_path, port_log, sector, events=16):
    """(31/12) both drives' events around a sector: from the seek of the read holding it (its last cdseek before),
    each cdready / cdsector / cddmastart as IOP cycles after that seek, PCSX2 then the port."""
    def side(path, prefix):
        out_, seek_at, in_read = [], None, False
        for l in open(path, errors='replace'):
            l = l.strip()
            if prefix and l.startswith(prefix):
                l = l[len(prefix):].strip()
            elif prefix:
                continue
            body = l.split(' ', 2)[2] if l.startswith('frame ') else l
            if body.startswith('cdseek '):
                m = _re_match(r'cdseek lsn (\d+).* iop (\d+)', body)
                if m and int(m.group(1)) <= sector < int(m.group(1)) + 64:
                    seek_at, in_read, out_ = int(m.group(2)), True, [f'seek {m.group(1)}']
                elif in_read and len(out_) > 1:
                    break
                continue
            if not in_read:
                continue
            m = _re_search(r' iop (\d+)', ' ' + body)
            if m and body.split()[0] in ('cdready', 'cdsector', 'cddmastart', 'cdwaitdma'):
                what = body.split()[0][2:]
                lsn = _re_search(r'lsn (\d+)', body)
                buf = _re_search(r'buffered (\d+)', body)
                out_.append(f'{what}{(" " + lsn.group(1)) if lsn else ""}@{int(m.group(1)) - seek_at}'
                            f'{("/b" + buf.group(1)) if buf else ""}')
                if len(out_) > events:
                    break
        return out_
    return [f'DRIVE timeline PCSX2: ' + ' '.join(side(ev_path, '')),
            f'DRIVE timeline the port: ' + ' '.join(side(port_log, '[bench-iop]'))]


def trace_seed_time(out, port_log, limit=40, window=None, upto=None):
    """(31/12, rule 5: what A946-A962 followed by hand, now the bench's own) the seed's clocks apart, its causes
    followed on both sides, from the reference's event log (out/pcsx2_events.txt) and the port's log:
    - RPC TIMES: each SIF command (its sequence word) from its sending to the IOP's answer, in the IOP's cycles
      (PCSX2's "dma-out sif1 ... iop N" / "dma sif0 ... iop M", the bench IOP's "sif EE->IOP" / "sif0 to"), the
      commands apart sorted by size;
    - KERNEL CALLS: the kernel calls by number in the same span on both sides (PCSX2's BENCH_KERNEL_TIMES lines of
      vsyncs 100-199, the port's PS2X_KERNEL_LOG), counted, from the first command paired to the last;
    - DRIVE: the drive's seeks paired by sector in order (PCSX2's "cdseek", the bench IOP's), the first whose state
      (where from, sectors read ahead, seeking or not) differs; the sectors handed over ("cdsector"): their gaps and
      read-ahead on each side over the same sectors, the first sector whose read-ahead differs.
    (02/01/2027, M2d) upto=(PCSX2's vsync, the port's vblank) of the compared limit: both logs read up to there only (the
    port runs on until it is stopped, a few fields more or less from one run to the next: its counts moved with it)."""
    ev_path = os.path.join(out, 'pcsx2_events.txt')
    if not os.path.isfile(ev_path) or not os.path.isfile(port_log):
        return ['SEED TIME: no event log']
    lines = []
    # ---- the commands: sending -> answer, IOP cycles
    pc, cur = {}, None
    pc_kernel, pc_seek, pc_sector = [], [], []
    pc_first10 = None
    pc_frame = {}  # a command's sequence -> the PCSX2 vsync it was sent at
    rx_seek = re.compile(r'cdseek lsn (\d+) from (\d+) delta (\d+) seeking (\d) spinning (\d) buffered (\d+) readtime (\d+) '
                         r'rot (\d+).*?action (-?\d+) iop (\d+)( served)?')
    with open(ev_path, errors='replace') as fh:
        for l in fh:
            if upto and l.startswith('frame ') and (f_ := l.split(None, 2)[1]).isdigit() and int(f_) > upto[0]:
                break
            if 'dma-out sif1 ' in l:
                m = _re_search(r' 00000005 2064b240 ([0-9a-f]{8}) .*cyc \d+ iop (\d+)', l)
                if m:
                    cur = int(m.group(1), 16)
                    if cur == 0x10 and pc_first10 is None:
                        pc_first10 = int(l.split()[1])
                    pc_frame.setdefault(cur, int(l.split()[1]))
                    pc.setdefault(cur, [int(m.group(2)), None])
            elif ' dma sif0 addr 0x0064af40 size 64 ' in l:
                m = _re_search(r' iop (\d+)', l)
                if m and cur is not None and pc[cur][1] is None:
                    pc[cur][1] = int(m.group(1))
            elif ' ksys ' in l:
                m = _re_match(r'frame (\d+) ksys 0x([0-9a-f]+) ra 0x([0-9a-f]+) ee (\d+)', l)
                if m:
                    pc_kernel.append((int(m.group(1)), int(m.group(2), 16)))
            elif 'cdseek ' in l:
                m = rx_seek.search(l)
                if m:
                    pc_seek.append(m.groups())
            elif l.startswith('cdsector '):
                m = _re_match(r'cdsector lsn (\d+) iop (\d+) buffered (\d+)', l)
                if m:
                    pc_sector.append(tuple(int(x) for x in m.groups()))
    po, cur = {}, None
    po_kernel, po_seek, po_sector = [], [], []
    port_vsync_now, po_first10 = 0, None
    with open(port_log, errors='replace') as fh:
        for l in fh:
            if 'sif EE->IOP ' in l:
                m = _re_search(r' words 00000005 2064b240 ([0-9a-f]{8}) .*iop cycle (\d+)', l)
                if m:
                    cur = int(m.group(1), 16)
                    po.setdefault(cur, [int(m.group(2)), None])
                    if cur == 0x10 and po_first10 is None:
                        po_first10 = port_vsync_now
            elif 'sif0 to 0x0064af40 size 64 ' in l:
                m = _re_search(r'iop cycle (\d+)', l)
                if m and cur is not None and po[cur][1] is None:
                    po[cur][1] = int(m.group(1))
            elif l.startswith('[bench] ksys counts vsync '):
                parts = l.split()
                v_ = int(parts[4])
                for kv in parts[5:]:
                    k_, _, c_ = kv.partition(':')
                    po_kernel.append((v_, int(k_, 16), int(c_)))
            elif l.startswith('[bench] vsync '):
                m = _re_match(r'\[bench\] vsync (\d+) cycle', l)
                if m:
                    port_vsync_now = int(m.group(1))
                    if upto and port_vsync_now > upto[1]:
                        break

            elif 'cdseek ' in l:
                m = rx_seek.search(l)
                if m:
                    po_seek.append(m.groups())
            elif l.startswith('[bench-iop] cdsector '):
                m = _re_search(r'cdsector lsn (\d+) iop (\d+) buffered (\d+)', l)
                if m:
                    po_sector.append(tuple(int(x) for x in m.groups()))
    both = [k for k in sorted(set(pc) & set(po)) if pc[k][1] is not None and po[k][1] is not None]
    if both:
        d = [(k, pc[k][1] - pc[k][0], po[k][1] - po[k][0]) for k in both]
        apart = [x for x in d if x[1] != x[2]]
        lines.append(f'RPC TIMES: {len(d)} commands answered on both sides (sending to answer, IOP cycles), '
                     f'{len(apart)} apart, the port {sum(x[2] - x[1] for x in d):+d} over them')
        for k, a_, b_ in sorted(apart, key=lambda x: -abs(x[2] - x[1]))[:8]:
            lines.append(f'  RPC 0x{k:x}: PCSX2 {a_}, the port {b_} ({b_ - a_:+d})')
        if window:
            # the seed's own window: the commands sent between the counters' set and stop (PCSX2's vsyncs), in order
            w_ = [x for x in d if window[0] <= pc_frame.get(x[0], -1) <= window[1]]
            lines.append(f'RPC TIMES in the seed\'s window (PCSX2 vsyncs {window[0]}-{window[1]}): {len(w_)} commands, the port '
                         f'{sum(x[2] - x[1] for x in w_):+d} IOP cycles over them; '
                         + ', '.join(f'0x{k:x} {b_ - a_:+d}' for k, a_, b_ in w_[:24]))
    else:
        lines.append('RPC TIMES: not compared (no IOP cycles on one side: a reference older than 31/12?)')
    # ---- the kernel calls: by number over the same vsyncs, the two sides set side by side by the first RPC 0x10
    if pc_kernel and po_kernel and pc_first10 is not None and po_first10 is not None:
        import collections
        off = pc_first10 - po_first10
        lo, hi = pc_kernel[0][0], pc_kernel[-1][0]
        cp = collections.Counter(c for _, c in pc_kernel)
        cq = collections.Counter()
        for v_, k_, c_ in po_kernel:
            if lo <= v_ + off <= hi:
                cq[k_] += c_
        diff = sorted(((k, cp[k], cq[k]) for k in set(cp) | set(cq) if cp[k] != cq[k]), key=lambda x: -abs(x[1] - x[2]))
        lines.append(f'KERNEL CALLS: PCSX2 vsyncs {lo}-{hi} against the port\'s {lo - off}-{hi - off} (paired by the first '
                     f'RPC 0x10: {off} vsyncs apart): PCSX2 {sum(cp.values())}, the port {sum(cq.values())}; by number apart '
                     '(PCSX2/the port): ' + (', '.join(f'0x{k:x} {a}/{b}' for k, a, b in diff[:10]) or 'none'))
    else:
        lines.append('KERNEL CALLS: not compared (' + ('no PCSX2 kernel lines' if not pc_kernel else
                                                      'no port kernel counts' if not po_kernel else 'no RPC 0x10 on a side') + ')')
    # ---- the drive: the seeks paired by sector, in order
    if pc_seek and po_seek:
        j, first = 0, None
        keys = ('lsn', 'from', 'delta', 'seeking', 'spinning', 'buffered')
        paired = 0
        for a_ in pc_seek:
            k = j
            while k < len(po_seek) and po_seek[k][0] != a_[0]:
                k += 1
            if k >= len(po_seek):
                continue
            j = k + 1
            paired += 1
            b_ = po_seek[k]
            apart = [n for n, x, y in zip(keys, a_[:6], b_[:6]) if x != y]
            if (a_[10] or '') != (b_[10] or ''):
                apart.append('served')
            if apart and first is None:
                first = (a_, b_, apart)
        import collections
        ra_, rb_ = collections.Counter(x[6] for x in pc_seek), collections.Counter(x[6] for x in po_seek)
        lines.append(f'DRIVE seeks: {len(pc_seek)} in PCSX2, {len(po_seek)} in the port, {paired} paired by sector; their '
                     f'sector times (readtime: count) PCSX2 ' + ', '.join(f'{k}: {v}' for k, v in ra_.most_common(5))
                     + '; the port ' + ', '.join(f'{k}: {v}' for k, v in rb_.most_common(5)))
        if first:
            a_, b_, apart = first
            lines.append(f'  DRIVE first seek apart: sector {a_[0]} ({", ".join(apart)}): PCSX2 from {a_[1]} buffered {a_[5]}'
                         f'{" served" if a_[10] else ""}, the port from {b_[1]} buffered {b_[5]}{" served" if b_[10] else ""}')
    if pc_sector and po_sector:
        pmap = {}
        for lsn, iop, buf in pc_sector:
            pmap.setdefault(lsn, []).append((iop, buf))
        rows, first = [], None
        prev_a = prev_b = prev_lsn = None
        for lsn, iop, buf in po_sector:
            if lsn not in pmap or not pmap[lsn]:
                prev_a = prev_b = None
                continue
            a_iop, a_buf = pmap[lsn].pop(0)
            if prev_a is not None and lsn == prev_lsn + 1:  # within one read: the next sector
                rows.append((lsn, a_iop - prev_a, iop - prev_b, a_buf, buf))
                if first is None and a_buf != buf:
                    first = rows[-1]
            prev_a, prev_b, prev_lsn = a_iop, iop, lsn
        if rows:
            import statistics
            lines.append(f'DRIVE sectors: {len(rows)} paired; the gap between two sectors (IOP cycles) PCSX2 median '
                         f'{int(statistics.median(r[1] for r in rows))} (min {min(r[1] for r in rows)}, max '
                         f'{max(r[1] for r in rows)}), the port median {int(statistics.median(r[2] for r in rows))} (min '
                         f'{min(r[2] for r in rows)}, max {max(r[2] for r in rows)}); read ahead on average PCSX2 '
                         f'{sum(r[3] for r in rows) / len(rows):.2f}, the port {sum(r[4] for r in rows) / len(rows):.2f}')
            if first:
                lines.append(f'  DRIVE first sector apart: {first[0]}: read ahead PCSX2 {first[3]}, the port {first[4]}; '
                             f'gap PCSX2 {first[1]}, the port {first[2]}')
    elif not pc_sector:
        lines.append('DRIVE sectors: not compared (no PCSX2 cdsector lines: a reference older than 31/12?)')
    # (31/12) the drive's events of the first read apart, side by side from its seek: sectors read ahead (cdready),
    # handed over (cdsector), the DMA armed (cddmastart), each as IOP cycles after the seek
    try:
        if pc_sector and po_sector and first:
            lines.extend(drive_timeline(ev_path, port_log, first[0]))
    except Exception as e:  # noqa: BLE001
        lines.append(f'DRIVE timeline: not made ({e})')
    return lines[:limit]


def auto_state(game, port_log):
    """(31/12) the state.txt lines the bench finds itself (autostate.py), checked against the file: the same, apart,
    or written there (marked auto) when it has none of that kind."""
    import autostate
    import ps2_disc
    iso = os.path.expanduser(game.get('pcsx2', {}).get('iso', ''))
    if not os.path.isfile(iso):
        return ['AUTO STATE: no disc image']
    _, elf = ps2_disc.boot_elf(iso)
    state_path = state_file(game)
    os.makedirs(os.path.dirname(state_path), exist_ok=True)  # (31/12) a new game: its folder made, its file written
    out_ = []
    text_ = open(state_path, encoding='utf-8').read() if os.path.isfile(state_path) else ''
    # each kind: (its finder's line, the file's own line of that kind)
    seed_line, seed_why = autostate.find_seed(elf, autostate.clock_reads(port_log))
    trace_line, trace_why = autostate.find_trace(elf, autostate.clock_writes(port_log))
    for kind, line, why in (('seed', seed_line, seed_why), ('trace', trace_line, trace_why)):
        if not line:
            out_.append(f'AUTO STATE {kind}: not found ({why})')
            continue
        key_ = ' '.join(line.split()[:4 if kind == 'seed' else 3])
        have_ = [l.strip() for l in text_.splitlines() if l.startswith(kind + ' ')]
        if have_:
            same = any(' '.join(h.split()[:4 if kind == 'seed' else 3]).replace('$', '') == key_ for h in have_)
            out_.append(f'AUTO STATE {kind}: {"the same as" if same else "APART from"} state.txt\'s ({line}; {why})')
        else:
            with open(state_path, 'a', encoding='utf-8') as fh:
                fh.write(f'# (found by the bench, autostate.py find_{kind})\n{line}\n')
            out_.append(f'AUTO STATE {kind}: written to state.txt ({line}; {why})')
    # (31/12, rule 26) the kinds found in the executable alone: random (by the generators' constants), skip (the
    # stirring while waiting); each line the same as one of the file's, inside one (part of it), or apart
    found_ = autostate.find_random(elf) + autostate.find_skip(elf)
    out_.extend(check_auto_lines(state_path, text_, found_))
    return out_


def _range_of(line):
    """(kind, address, size, pointer) of a state.txt line with an address and a size, or None."""
    p = line.split()
    if len(p) < 2:
        return None
    m = _re_match(r'(\*)?0x([0-9a-f]+)(?:\+0x([0-9a-f]+))?$', p[1])
    if not m:
        return None
    size = 4
    if len(p) > 2:
        try:
            size = int(p[2], 0)
        except ValueError:
            size = 4
    return p[0], int(m.group(2), 16) + (int(m.group(3), 16) if m.group(3) else 0), size, bool(m.group(1))


def check_auto_lines(state_path, text_, found):
    """Each line a finder gave against state.txt's lines of its kind: the same (address and size), covered by one
    (inside it), covering one (wider), or apart; a kind the file has none of written there."""
    out_ = []
    have = [l.strip() for l in text_.splitlines() if l.strip() and not l.startswith('#')]
    for line, why in found:
        kind = line.split()[0]
        r = _range_of(line)
        mine = [h for h in have if h.split()[0] == kind]
        if not mine:
            with open(state_path, 'a', encoding='utf-8') as fh:
                fh.write(f'# (found by the bench, autostate.py)\n{line}\n')
            out_.append(f'AUTO STATE {kind}: written to state.txt ({line}; {why})')
            continue
        verdict = 'APART from'
        for h in mine:
            q = _range_of(h)
            if r is None or q is None:
                if h.split()[:2] == line.split()[:2]:
                    verdict = 'the same as'
                continue
            if q[3] != r[3]:
                continue
            if (q[1], q[2]) == (r[1], r[2]):
                verdict = 'the same as'
                break
            if q[1] <= r[1] and r[1] + r[2] <= q[1] + q[2]:
                verdict = f'INSIDE ({r[2]} of {q[2]} bytes)'
            elif r[1] <= q[1] and q[1] + q[2] <= r[1] + r[2] and verdict == 'APART from':
                verdict = 'WIDER than'
        out_.append(f'AUTO STATE {kind}: {verdict} state.txt\'s ({line}; {why})')
    return out_


def auto_time_words(args, game, folder, port_log, window=8):
    """(31/12, rule 26) a pass of the follow's script with the game's memory on windows of consecutive frames
    (--autostate-at, fractions of the follow: by default 40 %, 80 % and 97 %, the last in a fight on a long pass), the
    words and ranges autostate.find_words_by_window finds there (vblank, timer, clock, phase, check) against
    state.txt's lines of the matching kinds: each of the file's lines found (the same, or overlapped) or not, each found
    one in the file or new."""
    import autostate
    vbl = autostate.frame_vblanks(port_log)
    if not vbl:
        return ['AUTO STATE memory words: no frame-vblank lines in the follow']
    last = max(vbl)
    fracs = [float(x) for x in (getattr(args, 'autostate_at', None) or '0.4,0.8,0.97').split(',')]
    groups = [list(range(int(last * q), int(last * q) + window)) for q in fracs]
    # (31/12, the random state for any generator) a window just after the game's seeding, in both passes
    sf_ = autostate.seed_frame(port_log)
    # (no seed line: a window at 5 % of the follow, the game's start)
    early = list(range(sf_ + 2, sf_ + 6)) if sf_ is not None else list(range(int(last * 0.05), int(last * 0.05) + 4))
    frames = sorted(set([f for g in groups for f in g] + early))
    run, _ = port_replay_run(args, game, os.path.join(folder, 'pad_script.txt'), max(frames) + 2, [],
                             f'follow-{args.name}-autostate', ram=frames)
    pass_log = os.path.join(run, 'port.log')
    vbl2 = autostate.frame_vblanks(pass_log) if os.path.isfile(pass_log) else vbl
    found = autostate.find_words_by_window(os.path.join(run, 'ram'), groups, vbl2)
    # (31/12, rule 26: the opponent's numbers found by hand by changing rand, 13/12) decided: a second pass with
    # another seed given to the game's seeding function; the words held through the last window in both passes, each
    # pass its own value: what the game drew and keeps (state.txt's decided lines)
    seeds_ = load_seeds(state_path_ := state_file(game))
    decided_ = []
    extra_lines_ = []
    if True:
        # (31/12, Harry: every game) another seed given to the seeding function the bench found; for a game it found
        # none for, another time since the console's power-on (the clocks a game's seed is made from on the console)
        other = (f'PS2X_ARG_SET={seeds_[0][2]:x}:{0x5a5:x}' if seeds_
                 else f'PS2X_BOOT_CLOCK={123456789 + 7919 * 4096}')
        run2, _ = port_replay_run(args, game, os.path.join(folder, 'pad_script.txt'), max(groups[-1]) + 2, [],
                                  f'follow-{args.name}-autostate-seed2', ram=sorted(set(groups[-1] + early)),
                                  extra_env=[other])
        decided_ = autostate.find_decided(os.path.join(run, 'ram'), os.path.join(run2, 'ram'), groups[-1])
        # the random state by the two seeds (any generator, its constants known or not), against the file's random
        # lines (their *pointer forms read in the first pass's memory)
        rnd_ = autostate.find_random_by_seeds(os.path.join(run, 'ram'), os.path.join(run2, 'ram'), early)
        rlines_ = [l.strip() for l in open(state_path_, encoding='utf-8') if l.startswith('random ')] \
            if os.path.isfile(state_path_) else []
        ram0_ = os.path.join(run, 'ram', f'ram_{early[0]}.bin') if early else None
        theirs_ = [(l, autostate.resolve(l, ram0_)) for l in rlines_] if ram0_ and os.path.isfile(ram0_) else []
        hit_ = [l for l, r in theirs_ if r and any(a < r[0] + r[1] and r[0] < a + n for a, n in rnd_)]
        extra_lines_ = [f'AUTO STATE random by two seeds ({other}; frames {early[0] if early else "-"}-{early[-1] if early else "-"} '
                        f'after the seeding): '
                        f'{len(rnd_)} range(s) apart; the file\'s random lines found {len(hit_)} of {len(theirs_)}']
        extra_lines_ += [f'    not found: {l}' for l, r in theirs_ if l not in hit_]
        extra_lines_ += [f'    AUTO new: random 0x{a:x} {n} by-two-seeds auto' for a, n in rnd_
                         if not any(r and a < r[0] + r[1] and r[0] < a + n for _, r in theirs_)][:8]
        found += [('decided', a, n, len(groups) - 1) for a, n in decided_]
    # (31/12, A9801: decided 0 of 4, timer 5 of 10, loaded 0 of 1 against the game's own file) the lines of the game's
    # hand-made state.txt (games/<game>/state.txt, when the run makes its own from nothing) the finders miss, each with
    # its words in the windows of both passes (rule 5: what was looked at by hand, said by the bench)
    hand_ = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
    if os.path.isfile(hand_):
        for l in open(hand_, encoding='utf-8'):
            p_ = l.split('#')[0].split()
            if len(p_) < 3 or p_[0] not in ('timer', 'loaded', 'decided') or not p_[1].startswith('0x'):
                continue
            a_, n_ = int(p_[1], 16), int(p_[2], 0)
            if any(fa < a_ + n_ and a_ < fa + fn for fk, fa, fn, _ in found):
                continue
            extra_lines_.append(f'AUTO STATE missed (the game\'s own file): {l.strip()}')
            extra_lines_ += autostate.explain(p_[0], a_, n_, os.path.join(run, 'ram'),
                                              os.path.join(run2, 'ram') if 'run2' in locals() else None, groups)
    for f in sorted(set(frames) | set(groups[-1])):
        try:
            os.remove(os.path.join(run2, 'ram', f'ram_{f}.bin')) if 'run2' in locals() else None
        except OSError:
            pass
    for f in frames:
        try:
            os.remove(os.path.join(run, 'ram', f'ram_{f}.bin'))
        except OSError:
            pass
    state_path = state_file(game)
    # the file's kinds each finder answers
    # (31/12: the frame-by-frame replay removed) the kinds the follow reads: timer, loaded, decided
    family = {'timer': 'time', 'loaded': 'loaded', 'decided': 'decided'}
    fam_found = {'timer': 'time', 'loaded': 'loaded', 'decided': 'decided'}
    found = [x for x in found if x[0] in fam_found]
    lines = []
    for l in open(state_path, encoding='utf-8') if os.path.isfile(state_path) else []:
        p_ = l.split()
        if not p_ or p_[0] not in family or len(p_) < 2 or not p_[1].startswith('0x'):
            continue
        size = 4
        if len(p_) > 2:
            try:
                size = int(p_[2], 0)
            except ValueError:
                size = 4
        if p_[0] in ('vblank', 'padhold', 'padlogic'):
            size = 4
        lines.append((p_[0], int(p_[1], 16), size))
    out_ = [f'AUTO STATE memory words: windows at frames ' + ', '.join(f'{g[0]}-{g[-1]}' for g in groups)
            + f': {len(found)} found']
    for fam in ('time', 'loaded', 'decided'):
        mine = [x for x in found if fam_found[x[0]] == fam]
        theirs = [x for x in lines if family[x[0]] == fam]
        hit = [x for x in theirs if any(a < x[1] + x[2] and x[1] < a + n for _, a, n, _ in mine)]
        new = [x for x in mine if not any(x[1] < y[1] + y[2] and y[1] < x[1] + x[2] for y in theirs)]
        out_.append(f'  {fam}: the file\'s lines found {len(hit)} of {len(theirs)}; found by the bench {len(mine)}, '
                    f'{len(new)} not in the file')
        out_ += [f'    not found: {k} 0x{a:x} 0x{n:x}' for k, a, n in theirs if (k, a, n) not in hit][:10]
        out_ += [f'    AUTO new: {k} 0x{a:x} 0x{n:x} auto (window {w})' for k, a, n, w in new][:10]
    out_ += extra_lines_
    # (31/12, Harry: a complete working state.txt made by the bench for any port) every line the finders give, in the
    # loaders' formats: state.auto.txt beside state.txt (the whole file the bench would use on its own), and each kind
    # the file has no line of written into it
    try:
        gen = generated_state_lines(game, port_log, found, rnd_ if 'rnd_' in locals() else [])
        auto_path = os.path.join(os.path.dirname(state_path), 'state.auto.txt')
        with open(auto_path, 'w', encoding='utf-8') as fh:
            fh.write('# Made by the bench (autostate.py, replay.py --autostate): every line found, nothing written by hand\n')
            fh.writelines(l + '\n' for l in gen)
        have_kinds = {l.split()[0] for l in (open(state_path, encoding='utf-8') if os.path.isfile(state_path) else [])
                      if l.strip() and not l.startswith('#')}
        added = [l for l in gen if not l.startswith('#') and l.split()[0] not in have_kinds]
        if added:
            with open(state_path, 'a', encoding='utf-8') as fh:
                fh.write('# (found by the bench, autostate: kinds the file had none of)\n')
                fh.writelines(l + '\n' for l in added)
        out_.append(f'AUTO STATE file: {len(gen)} line(s) in {auto_path}; {len(added)} written to state.txt '
                    f'(kinds it had none of: {", ".join(sorted({l.split()[0] for l in added})) or "none"})')
    except Exception as e:  # noqa: BLE001
        out_.append(f'AUTO STATE file: not made ({e})')
    return out_


def generated_state_lines(game, port_log, found, rnd_by_seeds=()):
    """(31/12) the state.txt lines the bench finds, every kind the follow reads, in the formats the loaders read: from
    the executable and the port's log (seed, trace, random, skip) and from the memory windows (`found`: timer, loaded,
    decided)."""
    import autostate
    import ps2_disc
    lines = []
    iso = os.path.expanduser(game.get('pcsx2', {}).get('iso', ''))
    elf = ps2_disc.boot_elf(iso)[1] if os.path.isfile(iso) else None
    if elf:
        l_, _ = autostate.find_seed(elf, autostate.clock_reads(port_log))
        if l_:
            lines.append(l_)
        l_, _ = autostate.find_trace(elf, autostate.clock_writes(port_log))
        if l_:
            lines.append(l_)
        rnd = autostate.find_random(elf)
        lines += [l for l, _ in rnd]
        if not rnd:
            lines += [f'random 0x{a:x} {n} by-two-seeds auto' for a, n in rnd_by_seeds]
        lines += [l for l, _ in autostate.find_skip(elf)]
    seen = set()
    for k, a, n, w in found:
        if k == 'timer' and (a, n) not in seen:
            seen.add((a, n))
            lines.append(f'timer 0x{a:x} 0x{n:x} auto')
    lines += [f'loaded 0x{a:x} 0x{n:x} auto' for k, a, n, w in found if k == 'loaded']
    lines += [f'decided 0x{a:x} {n} auto' for k, a, n, w in found if k == 'decided']
    return lines


def pcsx2_seed(game, out):
    """(31/12) (function, value): the game's seed as PCSX2 made it in the reference (its trace of the seed's
    instruction, as compare_seeds reads it), for the port; None when not traced."""
    seeds_ = load_seeds(state_file(game))
    path = os.path.join(out, 'seed_trace.txt')
    if not seeds_ or not os.path.isfile(path):
        return None
    ins_, _, fn_, _ = seeds_[0]
    for l in open(path, errors='replace'):
        if f' pc {ins_:08x} ' in l:
            m = _re_search(r' f (\d+) pc [0-9a-f]+ code ([0-9a-f]{8}) rs ([0-9a-f]{16}) rt ([0-9a-f]{16}).* cyc (\d+)', ' ' + l)
            if m:
                code = int(m.group(2), 16)
                rs = int(m.group(3), 16) & 0xFFFFFFFF
                return fn_, (rs & (code & 0xFFFF) if (code >> 26) == 0x0C else rs)
            return None
    return None


def compare_seeds(game, out, port_log):
    """(30/12, A917/A918: the random state apart at PCSX2's first state, not by a number of steps) the game's seed on
    both sides: PCSX2's from its trace of the seed's instruction (BENCH_TRACE, seed_trace.txt: the register it reads
    there, and the EE's cycle), the port's from its log ("[bench] seed <function> a0 <value>")."""
    seeds_ = load_seeds(state_file(game))
    if not seeds_:
        return []
    ins_, reg_, fn_, what_ = seeds_[0]
    pc_line = None
    path = os.path.join(out, 'seed_trace.txt')
    if os.path.isfile(path):
        for l in open(path, errors='replace'):
            if f' pc {ins_:08x} ' in l:  # (a call's delay slot: its " ds" line, the registers before the call)
                pc_line = l
                break
    port_v = None
    for l in cached_lines(port_log):
        m = _re_match(r'\[bench\] seed 0x([0-9a-f]+) a0 0x([0-9a-f]+)', l)
        if m and int(m.group(1), 16) == fn_:
            port_v = int(m.group(2), 16)
            break
    pc_v = cyc = None
    if pc_line:
        m = _re_search(r' f (\d+) pc [0-9a-f]+ code ([0-9a-f]{8}) rs ([0-9a-f]{16}) rt ([0-9a-f]{16}).* cyc (\d+)', ' ' + pc_line)
        if m:
            code = int(m.group(2), 16)
            rs = int(m.group(3), 16) & 0xFFFFFFFF
            # the seed's instruction (andi rt, rs, imm): its result as the next instruction sees it
            pc_v = rs & (code & 0xFFFF) if (code >> 26) == 0x0C else rs
            cyc = int(m.group(5))
    # (30/12, A920-A922) T3's count as each side read it there: PCSX2's from its trace (a load from T3_COUNT, 0x10001800,
    # the value in the next traced line naming its register), the port's from its log (the engine's timer reads, "clock
    # read T3", or the port's own clock, "[sc3:clock] lines": the first after the seed's PCR0 read); the cycles before
    # the game for the port's next run (PS2X_BOOT_CLOCK: the console's clocks as the BIOS left them) kept in
    # runs/<game>/boot_clock.txt, measured, never set by hand
    out_extra = []
    try:
        trace = [l.split() for l in open(path, errors='replace')] if os.path.isfile(path) else []
        pc_t3 = None
        for i, t in enumerate(trace):
            code = int(t[5], 16)
            if (code >> 26) == 0x23 and ((int(t[7][-8:], 16) + ((code & 0xFFFF) ^ 0x8000) - 0x8000) & 0x1FFFFFFF) == 0x10001800:
                reg = (code >> 16) & 31
                for u in trace[i + 1:]:
                    c2 = int(u[5], 16)
                    if ((c2 >> 21) & 31) == reg:
                        pc_t3 = int(u[7][-8:], 16)
                        break
                    if ((c2 >> 16) & 31) == reg:
                        pc_t3 = int(u[9][-8:], 16)
                        break
                break
        port_t3 = seed_cycle = None
        line_cycles = None
        for l in cached_lines(port_log):
            m = _re_match(r'\[bench\] boot clock -?\d+ cycles \(a line (\d+) cycles\)', l)
            if m:
                line_cycles = int(m.group(1))
            m = _re_match(r'\[bench\] clock read PCR0 pc 0x([0-9a-f]+) value \S+ cycle (\d+)', l)
            if m and int(m.group(1), 16) == ins_ - 0x28:
                seed_cycle = int(m.group(2))
            m = _re_match(r'\[(?:bench\] clock read T3|sc3:clock\] lines ra \S+) value 0x([0-9a-f]+) cycle (\d+)', l)
            if m and seed_cycle is not None and int(m.group(2)) >= seed_cycle:
                port_t3 = int(m.group(1), 16)
                break
        if pc_t3 is not None and port_t3 is not None:
            boot_path = measured_file(game, None, 'boot_clock.txt')
            old_ = {}
            if os.path.isfile(boot_path):
                for l in open(boot_path):
                    k_, _, v_ = l.strip().partition('=')
                    if k_.startswith('PS2X_') and v_.lstrip('-').isdigit():
                        old_[k_] = int(v_)
            new_ = dict(old_)
            # (30/12) the console's power-on before the port's cycle 0: the vsync before the seed on each side (PCSX2's
            # cycle on its vsync line, the port's on its own), the same vsync of the game's
            pc_vs_ = {}
            ev_ = os.path.join(out, 'pcsx2_events.txt')
            if os.path.isfile(ev_):
                for l in open(ev_, errors='replace'):
                    m = _re_match(r'frame (\d+) vsync iop \d+ ee (\d+)', l)
                    if m:
                        pc_vs_[int(m.group(1))] = int(m.group(2))
                        if len(pc_vs_) > 600:
                            break
            po_vs_ = []
            for l in cached_lines(port_log):
                m = _re_match(r'\[bench\] vsync (\d+) cycle (\d+)', l)
                if m:
                    po_vs_.append(int(m.group(2)))
            pc_before = max((c for c in pc_vs_.values() if c <= cyc), default=None) if cyc is not None else None
            po_before = max((c for c in po_vs_ if c <= seed_cycle), default=None) if seed_cycle is not None else None
            clock_refused = False
            if pc_before is not None and po_before is not None:
                new_['PS2X_BOOT_CLOCK'] = pc_before - po_before
                # (31/12, A932: a run whose game went another way wrote a boot clock 68.8 M cycles off) a change of more
                # than a field is no measure: the vsyncs paired are not the same vsync of the game
                if 'PS2X_BOOT_CLOCK' in old_ and abs(new_['PS2X_BOOT_CLOCK'] - old_['PS2X_BOOT_CLOCK']) > 5898240:
                    out_extra.append(f'  SEED boot clock: not kept ({new_["PS2X_BOOT_CLOCK"]} against {old_["PS2X_BOOT_CLOCK"]}: '
                                     f'more than a field apart, the vsyncs paired are not the same)')
                    new_ = dict(old_)
                    clock_refused = True
            # timer 3 there: the lines before the BIOS started it, so that the port's count is PCSX2's
            # (31/12, A940: the boot clock refused, its T3 lines were still written, 6432 -> 10233) a run whose boot clock is
            # refused measures nothing
            if not clock_refused and (new_.get('PS2X_BOOT_CLOCK') == old_.get('PS2X_BOOT_CLOCK') or 'PS2X_BOOT_CLOCK' not in old_):
                new_['PS2X_BOOT_T3_LINES'] = max(0, old_.get('PS2X_BOOT_T3_LINES', 0) + ((port_t3 - pc_t3 + 0x8000) & 0xFFFF) - 0x8000)
            if new_ != old_ and replay_common.TRIAL:
                out_extra.append(f'  SEED: a trial, another state.txt or a resumed pass: {boot_path} not written')
            elif new_ != old_:
                with open(boot_path, 'w') as fh:
                    fh.write(f'# measured by replay.py (compare_seeds): T3 at the seed PCSX2 0x{pc_t3:x}, the port 0x{port_t3:x}; '
                             f'the vsync before it PCSX2 {pc_before}, the port {po_before}; with {old_}\n')
                    fh.writelines(f'{k_}={v_}\n' for k_, v_ in sorted(new_.items()))
            out_extra.append(f'  SEED T3: PCSX2 0x{pc_t3:x}, the port 0x{port_t3:x} (with {old_})'
                             + (f'; next run {new_} ({boot_path})' if new_ != old_ else ': the same'))
        else:
            out_extra.append(f'  SEED T3: not measured (PCSX2 {pc_t3}, the port {port_t3})')
    except Exception as e_:  # noqa: BLE001
        out_extra.append(f'  SEED T3: not measured ({e_})')
    # (30/12, A925, rule 5: read by hand) the routines the seed's counters come from (state.txt's trace line): each side's
    # last counters' set before the seed and the stop after it, as a place in its field (cycles after the vsync before)
    try:
        trace_lines = []
        if os.path.isfile(path):
            for l in open(path, errors='replace'):
                m = _re_match(r'f (\d+) pc ([0-9a-f]{8}) .* cyc (\d+)', l)
                if m:
                    trace_lines.append((int(m.group(1)), int(m.group(2), 16), int(m.group(3))))
        pc_vs = {}
        ev = os.path.join(out, 'pcsx2_events.txt')
        if os.path.isfile(ev):
            for l in open(ev, errors='replace'):
                m = _re_match(r'frame (\d+) vsync iop \d+ ee (\d+)', l)
                if m:
                    pc_vs[int(m.group(1))] = int(m.group(2))
                    if int(m.group(1)) > 3000:
                        break
        port_vs, port_w = [], []
        for l in cached_lines(port_log):
            m = _re_match(r'\[bench\] vsync (\d+) cycle (\d+)', l)
            if m:
                port_vs.append((int(m.group(1)), int(m.group(2))))
            m = _re_match(r'\[bench\] clock read write (PCCR) pc 0x([0-9a-f]+) value 0x([0-9a-f]+) cycle (\d+)', l)
            if m:
                port_w.append((int(m.group(2), 16), int(m.group(3), 16), int(m.group(4))))

        def place(cycle, vsyncs):
            before = [(n, c) for n, c in vsyncs if c <= cycle]
            return (before[-1][0], cycle - before[-1][1]) if before else (None, None)
        seed_pc = next((c for f, a, c in trace_lines if a == ins_ - 0x28), None)
        pc_set = [(f, c) for f, a, c in trace_lines if a == 0x42c968 and seed_pc is not None and c < seed_pc]
        pc_stop = [(f, c) for f, a, c in trace_lines if a == 0x42c998 and seed_pc is not None and c < seed_pc]
        po_set = [c for a, v, c in port_w if v & 0x80000000 and seed_cycle is not None and c < seed_cycle]
        po_stop = [c for a, v, c in port_w if not v & 0x80000000 and seed_cycle is not None and c < seed_cycle]
        if pc_set and pc_stop and po_set and po_stop:
            # PCSX2's vsync lines give the EE cycle on 32 bits: a traced instruction's place from its own frame's vsync
            def place_pc(fc):
                f_, c_ = fc
                for k_ in range(f_ + 1, f_ - 4, -1):  # the frame's count moves near its vsync, not at its line
                    if k_ in pc_vs and ((c_ - pc_vs[k_]) & 0xFFFFFFFF) < 0x40000000:
                        return k_, (c_ - pc_vs[k_]) & 0xFFFFFFFF
                return None, None
            a1, a2 = place_pc(pc_set[-1]), place_pc(pc_stop[-1])
            b1, b2 = place(po_set[-1], port_vs), place(po_stop[-1], port_vs)
            out_extra.append(f'  SEED counters: set at PCSX2 vsync {a1[0]} +{a1[1]}, the port vsync {b1[0]} +{b1[1]} '
                             f'({b1[1] - a1[1]:+d}); stopped at PCSX2 vsync {a2[0]} +{a2[1]}, the port vsync {b2[0]} +{b2[1]} '
                             f'({b2[1] - a2[1]:+d}); counted PCSX2 {pc_stop[-1][1] - pc_set[-1][1]}, the port {po_stop[-1] - po_set[-1]} '
                             f'cycles')
    except Exception as e_:  # noqa: BLE001
        out_extra.append(f'  SEED counters: not compared ({e_})')
    line = (f'SEED ({what_ or "seed"}): PCSX2 ' + (f'0x{pc_v:x} (its EE cycle {cyc})' if pc_v is not None else 'not traced')
            + ', the port ' + (f'0x{port_v:x}' if port_v is not None else 'not logged'))
    if pc_v is not None and port_v is not None:
        line = ('SEED APART: ' if pc_v != port_v else 'SEED the same: ') + line[line.index(': ') + 2:]
    return [line] + out_extra

def compare_random_states(game, out, dumps, found):
    """(30/12, A916: Quick Play's opponent another one, its file read at vsync 19186 another; found by hand in the disc
    reads and the packs' leaves) the game's random state (state.txt's "random" and "decided" lines) in PCSX2's states
    (eeMemory.bin) and in the port's EE memory at the same moments (ee_v<N>.bin, PS2X_STATE_DUMP_EE): the first state
    where a part is apart, with its first word apart. The port's EE dumps removed once compared (32 MB each)."""
    import zipfile
    base = state_file(game)
    parts = load_state(base) or []
    blocks = [(('*0x%x+0x%x' % (p['pointer'], p['address'])) if p['pointer'] is not None else '0x%x' % p['address'],
               p['pointer'], p['address'], p['size']) for p in parts]
    blocks += [('0x%x (decided)' % a, None, a, n) for a, n in load_decided(base)]
    if not blocks:
        return ['RANDOM: no random state known for this game (state.txt)']
    same_at, first = [], None
    for n in found:
        ee_p = os.path.join(dumps, f'ee_v{n}.bin')
        if not os.path.isfile(ee_p):
            continue
        if first is not None:
            # (A981: 600 s silent reading every state) past the first state apart nothing more is read; the dump goes
            try:
                os.remove(ee_p)
            except OSError:
                pass
            continue
        print(f'  random state: PCSX2 vsync {n}', flush=True)
        q = open(ee_p, 'rb').read()
        with zipfile.ZipFile(os.path.join(out, 'states', f'vsync_{n}.p2s')) as z:
            a = z.read('eeMemory.bin')
        apart = []
        for name, ptr, addr, size in blocks:
            def at(mem, ptr=ptr, addr=addr):
                if ptr is None:
                    return addr & 0x1FFFFFF
                return (struct.unpack_from('<I', mem, ptr & 0x1FFFFFF)[0] + addr) & 0x1FFFFFF
            ia, ib = at(a), at(q)
            xa, xb = a[ia:ia + size], q[ib:ib + size]
            if xa != xb:
                k = next(i for i in range(0, min(len(xa), len(xb)), 4) if xa[i:i + 4] != xb[i:i + 4])
                apart.append(f'{name} (+0x{k:x}: PCSX2 {xa[k:k + 8][::-1].hex()}, the port {xb[k:k + 8][::-1].hex()})')
        if apart and first is None:
            first = (n, apart)
        elif not apart and first is None:
            same_at.append(n)
        try:
            os.remove(ee_p)
        except OSError:
            pass
    if not same_at and first is None:
        return ['RANDOM: not compared (no EE dump of the port at PCSX2\'s states)']
    if first is None:
        return [f'RANDOM: the game\'s random state the same at the states {", ".join(map(str, same_at))}']
    return [f'RANDOM: the game\'s random state the same at the states {", ".join(map(str, same_at)) or "none"}; '
            f'first apart at PCSX2 vsync {first[0]}: ' + '; '.join(first[1][:4])]

def state_search(args, game, out, folder, ref, lo, hi, frame_of, steps=(100, 1), baseline=None, baseline_at=None):
    """(30/12) between lo and hi: PCSX2's IOP and sound memory every `step` vsyncs (a held window from its reference's
    state before lo) and the port's at the same moments (a pass of its own); the words apart at the first vsync
    compared are the baseline (unless given), the first vsync with words apart beyond it narrowed, then again at
    each vsync: when the IOP's state starts to differ"""
    res = []
    for step in steps:
        vs = list(range(lo + step, hi + 1, step)) or [hi]
        if baseline is None and vs[0] != lo + 1:
            vs = [lo + 1] + vs  # the baseline's own vsync
        sdir = os.path.join(folder, 'state_search', f'step{step}')
        shutil.rmtree(sdir, ignore_errors=True)
        os.makedirs(sdir)
        names = {v: os.path.join(sdir, f'pcsx2_v{v}.bin') for v in vs}
        try:
            pcsx2_reference(args, game, res, window={'dir': sdir, 'from': max(vs[0] - 1, 1), 'to': vs[-1] + 1,
                                                     'names': {}, 'iop_at': names})
        except SystemExit as e:
            res.append(f'STATE SEARCH: PCSX2\'s window not made ({e})')
            return res
        saved = list(getattr(args, 'port_env', None) or [])
        trig = state_dump_triggers(ref, vs, game['anchors']['frame'])
        args.port_env = saved + [f'PS2X_STATE_DUMP_AT_WORD={trig}',
                                 'PS2X_STATE_DUMP_DIR=Z:' + os.path.abspath(sdir).replace('/', '\\')]
        try:
            # its frames: up to the port's first frame with PCSX2's counter at the last vsync asked, and a few more
            last_f = frame_of.get(ref[min(vs[-1] + 1, len(ref) - 1)][0]) or max(frame_of.values() or [0])
            # (M2c point 4) from the follow's latest state before the first vsync asked (its dumps go by the game's
            # counter: the same from a state as from the boot)
            first_f = frame_of.get(ref[max(0, min(vs[0] - 1, len(ref) - 1))][0])
            port_replay_run(args, game, os.path.join(folder, 'pad_script.txt'), last_f + 5, [],
                            f'follow-{args.name}-state', state_before=first_f)
        except SystemExit as e:
            res.append(f'STATE SEARCH: the port\'s pass not made ({str(e)[:200]})')
            return res
        finally:
            args.port_env = saved
        first, last_ok, compared = None, None, 0
        for v in vs:
            new_here = None
            for what, p_name, q_name in (('IOP RAM', f'pcsx2_v{v}.bin', f'iop_v{v}.bin'),
                                         ('sound RAM', f'pcsx2_spu_v{v}.bin', f'spu_v{v}.bin')):
                a_, b_ = os.path.join(sdir, p_name), os.path.join(sdir, q_name)
                if not (os.path.isfile(a_) and os.path.isfile(b_)):
                    continue
                a, b = open(a_, 'rb').read(), open(b_, 'rb').read()
                words = apart_set(a, b)
                compared += 1
                if baseline is None or what not in baseline:
                    baseline = dict(baseline or {})
                    baseline[what] = words
                    baseline_at = v
                    res.extend(describe_words(f'{what} (the baseline: the first vsync compared)', words, a, b, v))
                    continue
                if words - baseline[what] and new_here is None:
                    new_here = (what, words - baseline[what], a, b)
            if new_here:
                first = (v, new_here)
                break
            last_ok = v
        if not compared:
            res.append(f'STATE SEARCH: nothing compared every {step} vsync(s) from {vs[0]} to {vs[-1]} (no dump)')
            return res
        if not first:
            res.append(f'STATE SEARCH: nothing apart beyond the baseline (vsync {baseline_at}) every {step} vsync(s) '
                       f'from {vs[0]} to {vs[-1]}')
            return res
        v, (what, words, a, b) = first
        res.extend(describe_words(f'{what} apart beyond the baseline (every {step} vsync(s))', words, a, b, v))
        res.extend(compare_hw_regs(f'IOP registers (every {step} vsync(s))',
                                   [(v_, os.path.join(sdir, f'pcsx2_hw_v{v_}.bin'), os.path.join(sdir, f'hw_v{v_}.bin'),
                                     'the same moment') for v_ in vs if v_ <= v]))
        lo, hi = (last_ok if last_ok is not None else lo), v
    res.append(f'STATE SEARCH: the IOP\'s state apart beyond the baseline (vsync {baseline_at}) first at PCSX2 vsync '
               f'{hi}, not yet at {lo}')
    return res


def follow_trace(args, game, script_path, folder, gap_vsync, gap_frame, lines, first_frame=1, fieldmap=None):
    """(29/12, the tracing from the first difference, by itself) up to the difference the counter's values lasted
    as long on both sides: the port's frame f is PCSX2's vsync f + (gap_vsync - gap_frame). PCSX2's memory at the start
    of each port frame of the window before the difference (its vsync held, from the reference's state before it) and
    the port's at the end of the frame before (a pass with --ram) are set side by side: the first word apart, at the
    first frame where one is, is given to the automatic tracing of its cause (trace_cause, the same as --cause)."""
    off = gap_vsync - gap_frame
    w = args.cause_window
    lo, hi = max(1, first_frame, gap_frame - 2 * w), gap_frame + 1
    vsync_of = None
    if fieldmap:
        # (29/12, A756: frame 3 of the port against PCSX2's vsync 157, a load's frame spanning fields) the memories
        # paired frame to vsync only where the port's frames are its fields; (02/01/2027, B088) else by fields: the
        # port's frame f (its memory once frame f-1 ran) against PCSX2's at the field frame f began on (its first
        # vblank less one, plus d); the timing traced when the follow's log does not give every frame's field
        fv_ = fieldmap.get('frame_vblank') or {}
        if fieldmap['d'] != off and not getattr(args, 'trace_memory', False):
            if all(f in fv_ for f in range(lo, hi + 1)):
                vsync_of = {f: fv_[f] - 1 + fieldmap['d'] for f in range(lo, hi + 1)}
                lines.append(f'TRACE: the port\'s frames and fields apart around the difference: the memories paired by '
                             f'fields (the port\'s frames {lo}-{hi}, PCSX2\'s vsyncs {vsync_of[lo]}-{vsync_of[hi]})')
            else:
                lines.append('TRACE: the port\'s frames and fields apart around the difference: the memories not paired; '
                             'the timing traced')
                follow_timing(args, game, script_path, folder, game['anchors']['frame'], lines, fieldmap)
                if game['anchors'].get('scene'):  # (02/01/2027, A1) the screen word's writes too, vsync by vsync
                    follow_timing(args, game, script_path, folder, game['anchors']['scene'], lines, fieldmap)
                return
    if vsync_of is None:
        vsync_of = {f: f + off for f in range(lo, hi + 1)}
    trace_dir = os.path.join(folder, 'trace')
    shutil.rmtree(trace_dir, ignore_errors=True)  # the last tracing's memories (about 2 GB) not kept
    pcsx2_run = os.path.join(trace_dir, 'pcsx2')
    os.makedirs(os.path.join(pcsx2_run, 'ram'))
    names = {vsync_of[f]: os.path.join('ram', f'pcsx2_at_{f}.bin') for f in range(lo, hi + 1)}
    try:
        ref_out = os.path.join(game['runs'], 'reference', args.name, pcsx2_commit())
        pcsx2_reference(args, game, lines, window={'dir': pcsx2_run, 'from': vsync_of[lo], 'to': vsync_of[hi], 'names': names,
                                                   'trace': follow_pcsx2_trace(args),
                                                   'snap_at': gap_vsync,
                                                   'snap': os.path.join(ref_out, 'snapshots', f'vsync_{gap_vsync}.png')})
    except SystemExit as e:
        lines.append(f'TRACE: PCSX2\'s window not made ({e})')
        return
    saved = list(getattr(args, 'port_env', None) or [])
    clock = f'PS2X_PAD_CLOCK={game["anchors"]["frame"]:x}'
    args.port_env = saved + ([clock] if clock not in saved else [])
    try:
        args.port_env = args.port_env + ['PS2X_EVENT_LOG=cd']
        # (30/12, the tests' speed: the tracing's pass from the boot, the follow's states kept for it never used) from
        # the follow's latest state before the window (follow/NAME/port_states/frame_F.bin, the same build, script and
        # settings), said
        start_state = follow_state_before(args, folder, lo - 1, lines, 'TRACE')
        port_run, _ = port_replay_run(args, game, script_path, hi + 1, [], f'follow-{args.name}-trace',
                                      ram=list(range(lo - 1, hi + 1)), load_state=start_state)
        args.port_env = [e for e in args.port_env if e != 'PS2X_EVENT_LOG=cd']
    except SystemExit as e:
        lines.append(f'TRACE: the port\'s window not made ({str(e)[:200]})')
        args.port_env = saved
        return
    timers = load_timers(state_file(game))
    # (29/12, A746: 0x153ef0 "apart" from the first frame: PCSX2's skip patch, "jr ra; nop" written into the game's
    # code, the port skipping the same function in its recompiled code) the skips' patched words, by design not the
    # same: said in the result when one is the first apart, never the start of a tracing
    patched = {a + 4 * i for a, _ in (getattr(args, 'skips', None) or []) for i in range(len(SKIP_WORDS))}
    timer_words = {t + i for t, n in timers for i in range(0, n, 4)}
    first = None
    # (02/01/2027, B089: PCSX2's memory at the game's counter 19148, the port's at 19147: every moving buffer apart,
    # 3.5 million words) the pair lined up on the game's own counter (the anchor's frame word), measured at the window's
    # first frame: the port's memory taken that many frames later or earlier
    shift = 0
    try:
        fw_ = game['anchors']['frame']
        a0 = open(os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{lo}.bin'), 'rb').read(fw_ + 4)[fw_:fw_ + 4]
        b0 = open(os.path.join(port_run, 'ram', f'ram_{lo - 1}.bin'), 'rb').read(fw_ + 4)[fw_:fw_ + 4]
        k_ = int.from_bytes(a0, 'little') - int.from_bytes(b0, 'little')
        if k_ and -1 <= k_ <= 2 and os.path.isfile(os.path.join(port_run, 'ram', f'ram_{lo - 1 + k_}.bin')):
            shift = k_
            # PCSX2's memories renamed by the port's frame they match (the cause's tracing pairs pcsx2_at_F with the
            # port's ram_F-1): the last ones first, so that none is written over
            for f in sorted(range(lo, hi + 1), reverse=shift > 0):
                src = os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{f}.bin')
                if os.path.isfile(src):
                    os.replace(src, os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{f + shift}.bin'))
            lines.append(f'TRACE: the memories lined up on the game\'s counter: PCSX2\'s paired with the port\'s frame '
                         f'{k_:+d} (the counter {int.from_bytes(a0, "little")} on both sides)')
    except (OSError, KeyError, TypeError):
        pass
    start_words, start_frame = None, None
    for f in range(lo, hi + 1):
        try:
            a = open(os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{f}.bin'), 'rb').read()
            b = open(os.path.join(port_run, 'ram', f'ram_{f - 1}.bin'), 'rb').read()
        except OSError:
            continue
        # the game's memory (ANALYSIS_REGION, from 0x100000): below it PCSX2 has its BIOS kernel, the port none (A744:
        # "0x0 apart" at the first frame)
        n = min(len(a), len(b), ANALYSIS_REGION[1]) // 4 * 4
        if a[ANALYSIS_REGION[0]:n] == b[ANALYSIS_REGION[0]:n]:
            if start_words is None:  # the window starts with the memories the same
                start_words, start_frame = set(), f
            continue
        # (02/01/2027, B090: 3.5 million words apart from the window's first frame, the native renderer's buffers, and
        # the chain started from the lowest address of them) the words apart at the first frame compared are said and
        # kept as the window's start; the chain starts from the earliest word that goes apart after it (the lowest
        # address of that frame), or from the first of the start's when none does (a difference older than the window)
        words = {x for x in apart_set(a[:n], b[:n]) if x >= ANALYSIS_REGION[0] and x not in patched}
        if start_words is None:
            start_words, start_frame = words, f
            lines.append(f'TRACE: {len(words)} word(s) apart at the window\'s first frame compared {f}'
                         + (f' ({len(patched)} patched words of the skips not counted)' if patched else ''))
            continue
        new_ = sorted(words - start_words)
        if new_:
            first = (new_[0], f)
            lines.append(f'TRACE: {len(new_)} word(s) newly apart at the port\'s frame {f} (beyond the {len(start_words)} '
                         f'apart from the window\'s start)')
            break
    if not first and start_words:
        first = (min(start_words), start_frame)
        lines.append('TRACE: no word newly apart in the window: the difference is older than the window')
    if not first:
        lines.append(f'TRACE: the memories the same over the port\'s frames {lo}-{hi}: the difference '
                     f'is in the time only (a frame longer on one side); its moment traced')
        follow_moments(os.path.join(pcsx2_run, 'pcsx2_events.txt'), os.path.join(port_run, 'port.log'), off, lo, hi,
                       lines)
        args.port_env = saved
        follow_timing(args, game, script_path, folder, game['anchors']['frame'], lines, fieldmap)
        return
    lines.append(f'TRACE: the first word apart: 0x{first[0]:x} at the start of the port\'s frame {first[1]} '
                 f'(PCSX2 vsync {vsync_of.get(first[1], first[1] + off)})' + (' (a timer of state.txt)' if first[0] in timer_words else '')
                 + '; its cause traced')
    args.cause = f'{first[0]:x}@{first[1]}'
    if '--chain-origin' not in sys.argv:  # (02/01/2027) the steps it queues are a chain's, not a --cause given by hand
        args.chain_origin = args.cause
        sys.argv += ['--chain-origin', args.cause]
    before = len(lines)
    try:
        trace_cause(args, game, script_path, lines, pcsx2_run, port_run, timers)
    except (SystemExit, OSError) as e:
        lines.append(f'TRACE: stopped ({str(e)[:200]})')
    finally:
        args.port_env = saved
    # (29/12, A751: the first word apart was 0x46e884, not the counter whose values differed) the counter's own
    # writes and the interrupts timed first, the first word apart's after
    follow_timing(args, game, script_path, folder, game['anchors']['frame'], lines, fieldmap)
    if fieldmap and game['anchors'].get('scene'):  # (02/01/2027, A1) the screen word's writes too, vsync by vsync
        follow_timing(args, game, script_path, folder, game['anchors']['scene'], lines, fieldmap)
    if first[0] != game['anchors']['frame'] and any('by a timing' in l for l in lines[before:]):
        # (29/12, Harry: the tracing stopped at "a timing", the rest made by hand in A748-A750) the timing's steps by
        # themselves: who writes the word on each side, in what context, and when, beside the interrupts' and the
        # kernel's events of the window
        follow_timing(args, game, script_path, folder, first[0], lines, fieldmap)


def follow_steps(pcsx2_events, port_log, until_vsync, tdir, lines, port_until_field=None, phase_file=None,
                 phase_now=None):
    """(29/12, A768: the port's boot has no BIOS, the counter's first value a poor anchor; the load 0x10e660 -> 0x1503b0
    73.4 M EE cycles in the port, 83.4 M in PCSX2) the game's own steps from its start to the difference, on both
    sides: the handlers it adds (cause and handler) and the disc's reads (sector, its n-th read), each one's EE cycle
    from the first step both made. The drift (the port's time from that step less PCSX2's) at each step, in
    steps.txt; the two steps between which it grew the most are said: the work between them took another time."""
    def unwrap(vals):
        out, base, last = [], 0, None
        for v in vals:
            if last is not None and v + base < last - (1 << 31):
                base += 1 << 32
            out.append(v + base)
            last = v + base
        return out
    p_raw, seen = [], {}
    # (29/12, A772: the module piece 1768194 0.7 field longer in PCSX2) each read's time (its command to its last
    # sector, "cdreaddone" turned to EE cycles by the vsync before it) and its seek's figures ("cdseek"), both sides
    p_dur, p_seek, last_v, pend, p_vs = {}, {}, None, {}, []
    try:
        for l in cached_lines(pcsx2_events):
            m = _re_match(r'frame \d+ vsync iop (\d+) ee (\d+)', l)
            if m:
                last_v = (int(m.group(1)), int(m.group(2)))
                p_vs.append(int(m.group(2)))
                continue
            m = _re_match(r'frame \d+ cdseek lsn (\d+) (.*)', l)
            if m:
                if p_raw and p_raw[-1][0].startswith(f'read {m.group(1)} #') and len(p_raw) - 1 not in p_seek:
                    p_seek[len(p_raw) - 1] = m.group(2).strip()
                else:
                    pend[m.group(1)] = m.group(2).strip()
                continue
            m = _re_match(r'frame \d+ cdreaddone lsn \d+ iop (\d+)', l)
            if m and last_v and p_raw and p_raw[-1][0].startswith('read ') and len(p_raw) - 1 not in p_dur:
                done = (last_v[1] + ((int(m.group(1)) - last_v[0]) & 0xffffffff) * 8) & 0xffffffff
                p_dur[len(p_raw) - 1] = (done - p_raw[-1][1]) & 0xffffffff
                continue
            m = _re_match(r'frame (\d+) syscall 0x10 ra 0x[0-9a-f]+ a0 0x([0-9a-f]+) a1 0x([0-9a-f]+) .* ee (\d+)', l)
            if m:
                if int(m.group(1)) > until_vsync:
                    break
                p_raw.append((f'add {int(m.group(2), 16)} 0x{int(m.group(3), 16):x}', int(m.group(4)), int(m.group(1))))
                continue
            m = _re_match(r'frame (\d+) cdread lsn (\d+) sectors \d+ iop \d+ ee (\d+)', l)
            if m:
                if int(m.group(1)) > until_vsync:
                    break
                n = seen.get(m.group(2), 0)
                seen[m.group(2)] = n + 1
                p_raw.append((f'read {m.group(2)} #{n}', int(m.group(3)), int(m.group(1))))
                if m.group(2) in pend:
                    p_seek[len(p_raw) - 1] = pend.pop(m.group(2))
    except OSError as e:
        lines.append(f'STEPS: PCSX2\'s events not read ({e})')
        return
    if not any(k.startswith('read') for k, _, _ in p_raw):
        lines.append('STEPS: PCSX2\'s reads carry no EE cycle (a PCSX2 build before ed0b6a0): not compared')
        return
    p_cyc = unwrap([c for _, c, _ in p_raw])
    # (29/12, A770: PCSX2's BIOS reads sector 259 and others at its own boot, which the port never makes: paired with
    # the game's first such read, a drift of 91 fields from the anchor) each sector's reads paired from the last one
    # before the difference back: the BIOS's extra reads left unpaired at the start
    def from_end(keys):
        total, out = {}, []
        for k in keys:
            base = k.rsplit(' #', 1)[0] if k.startswith('read ') else k
            total[base] = total.get(base, 0) + 1
        seen_ = {}
        for k in keys:
            base = k.rsplit(' #', 1)[0] if k.startswith('read ') else k
            seen_[base] = seen_.get(base, 0) + 1
            out.append(f'{base} #-{total[base] - seen_[base] + 1}' if k.startswith('read ') else k)
        return out
    p_steps, p_info = {}, {}
    for i, (k, (_, _, v), c) in enumerate(zip(from_end([k for k, _, _ in p_raw]), p_raw, p_cyc)):
        p_steps.setdefault(k, (c, v))
        p_info.setdefault(k, (p_dur.get(i), p_seek.get(i)))
    q_steps, seen, dirs, q_info, q_pend, q_vs = {}, {}, set(), {}, {}, []
    for l in cached_lines(port_log):
        m = _re_search(r'\[bench\] vsync (\d+) cycle (\d+)', l)
        if m:
            q_vs.append(int(m.group(2)))
        m = _re_search(r'event cdseek lsn (\d+) (.*)', l)
        if m:
            q_pend[m.group(1)] = m.group(2).strip()
            continue
        # (29/12) the port's steps up to the same moment as PCSX2's (the pairing counts from the last one)
        m = _re_search(r'\[bench\] vsync (\d+) cycle', l)
        if m and port_until_field is not None and int(m.group(1)) > port_until_field:
            break
        m = _re_search(r'\[bench\] intc (\d+) handler (0x[0-9a-f]+) added cycle (\d+)', l)
        if m:
            q_steps.setdefault(f'add {m.group(1)} {m.group(2)}', int(m.group(3)))
            continue
        # (29/12, A769: the boot's module and directory reads had no step, 1 step before the difference) each read's
        # drive command in EE cycles, as PCSX2's "cdread" lines: the game's reads (cdreadend's drive), the module
        # loader's pieces and cdvdman's directory reads (cdpiece)
        m = _re_search(r'event cdreadend lsn (\d+) sectors \d+ frame \d+ fields [0-9.]+ ee \d+ end (\d+) drive (\d+)', l)
        if m:
            sec, cmd, end = m.group(1), int(m.group(3)), int(m.group(2))
        else:
            m = _re_search(r'event cdpiece lsn (\d+) sectors \d+ ee (\d+)(?: end (\d+))?', l)
            if m:
                sec, cmd, end = m.group(1), int(m.group(2)), int(m.group(3)) if m.group(3) else None
        if m:
            n = seen.get(sec, 0)
            seen[sec] = n + 1
            q_steps.setdefault(f'read {sec} #{n}', cmd)
            q_info.setdefault(f'read {sec} #{n}', (end - cmd if end is not None else None, q_pend.pop(sec, None)))
            if l.rstrip().endswith(' dir'):
                dirs.add(f'read {m.group(1)}')
    q_keys = list(q_steps)
    q_info = dict(zip(from_end(q_keys), (q_info.get(k, (None, None)) for k in q_keys)))
    q_steps = dict(zip(from_end(q_keys), (q_steps[k] for k in q_keys)))
    both = sorted((k for k in p_steps if k in q_steps), key=lambda k: p_steps[k][0])
    # (29/12, A771: the root's sector 259 read by PCSX2's BIOS at vsync 12, by the port's first search) cdvdman's
    # directory reads hang on its cache, whose state at the game's start differs by construction (the BIOS's own reads):
    # said apart (rule 6), never the anchor
    apart = [k for k in both if k.rsplit(' #', 1)[0] in dirs]
    both = [k for k in both if k.rsplit(' #', 1)[0] not in dirs]
    if apart:
        lines.append(f'STEPS: {len(apart)} directory read(s) apart (cdvdman\'s cache, by construction): '
                     + ', '.join(f'{k} (PCSX2 vsync {p_steps[k][1]})' for k in apart[:6]))
    if len(both) < 2:
        lines.append(f'STEPS: {len(both)} step(s) on both sides: not compared')
        return
    p0, q0 = p_steps[both[0]][0], q_steps[both[0]]
    # (29/12, A780, rule 5: read by hand) the vblanks' spacing and the grid's phase at the first common step: the
    # cycles from it to the next vblank, both sides
    try:
        # the boot's EE cycles stay under 2^32 (PCSX2's counter): no unwrapping there
        p_next = next(v for v in p_vs if v > p0)
        q_next = next(v for v in q_vs if v > q0)
        p_sp = sorted({b - a for a, b in zip(p_vs, p_vs[1:]) if p0 - 20_000_000 < a < p0 + 20_000_000 and b > a})
        q_sp = sorted({b - a for a, b in zip(q_vs, q_vs[1:]) if q0 - 20_000_000 < a < q0 + 20_000_000})
        lines.append(f'STEPS: at "{both[0]}", the next vblank {p_next - p0} EE cycles later in PCSX2, {q_next - q0} in '
                     f'the port; the vblanks\' spacing around it: PCSX2 {p_sp[:3]}, the port {q_sp[:3]}')
        # (29/12, A781: the port has no BIOS, its first vblank at its own place) the port's first vblank moved so that
        # the step's next vblank comes as PCSX2's: measured, kept for the next run (PS2X_BOOT_VBLANK_PHASE)
        # (01/01/2027, B060-B062: measured on a run that differs for another cause, written and used by the next run,
        # which then parted at vsync 3355: the same phase gives 233860 one run, 2269572 the next; the measure does not
        # hold) written beside it as a proposal only (boot_phase.proposed.txt), never taken by the next run by itself
        if phase_file and q_sp and p_sp and q_sp[0] == p_sp[0] and not replay_common.TRIAL:
            phase_file = phase_file.replace('boot_phase.txt', 'boot_phase.proposed.txt')
            field_ = q_sp[0]
            now_ = phase_now or field_
            new_ = (now_ + (p_next - p0) - (q_next - q0)) % field_ or field_
            with open(phase_file, 'w', encoding='utf-8') as fh:
                fh.write(f'# measured by replay.py (follow_steps) at "{both[0]}": PCSX2 {p_next - p0}, the port '
                         f'{q_next - q0} EE cycles to the next vblank with the phase {now_}\nPS2X_BOOT_VBLANK_PHASE={new_}\n')
            lines.append(f'STEPS: the port\'s first vblank proposed: {new_} (kept: {now_}; boot_phase.proposed.txt)')
    except (StopIteration, IndexError):
        pass
    field = 294912000 / 50
    rows, worst, last = [], None, 0
    for k in both:
        drift = (q_steps[k] - q0) - (p_steps[k][0] - p0)
        pd, qd = p_info.get(k, (None, None))[0], q_info.get(k, (None, None))[0]
        rows.append(f'{k:24s} PCSX2 vsync {p_steps[k][1]:6d} +{p_steps[k][0] - p0:12d}  port +{q_steps[k] - q0:12d}  '
                    f'drift {drift:+12d} ({drift / field:+.2f} fields)'
                    + (f'  read time PCSX2 {pd} port {qd}' if pd is not None and qd is not None else '')
                    # (29/12, A774: only the first and the most apart had their seek's figures) every read's
                    + (f'\n{"":24s}   seek PCSX2: {p_info[k][1]}\n{"":24s}   seek port:  {q_info[k][1]}'
                       if k.startswith('read ') and k in p_info and k in q_info else ''))
        if worst is None or abs(drift - last) > abs(worst[0]):
            worst = (drift - last, prev if rows[:-1] else k, k)
        prev, last = k, drift
    # the reads whose time differs: the first and the most, with both sides' seek figures (the same logic's)
    apart_t = [(k, p_info[k][0], q_info[k][0]) for k in both if k in p_info and k in q_info and
               p_info[k][0] is not None and q_info[k][0] is not None and p_info[k][0] != q_info[k][0]]
    extra = []
    if apart_t:
        most = max(apart_t, key=lambda t: abs(t[1] - t[2]))
        for tag, (k, pd, qd) in (('first', apart_t[0]), ('most', most)):
            lines.append(f'STEPS: the {tag} read whose time differs: "{k}" PCSX2 {pd} EE cycles, the port {qd} '
                         f'({(qd - pd) / field:+.2f} fields); its seek: PCSX2 "{p_info[k][1]}", the port "{q_info[k][1]}"')
            extra.append(f'# {tag} read apart: {k}: PCSX2 seek {p_info[k][1]} | port seek {q_info[k][1]}')
    with open(os.path.join(tdir, 'steps.txt'), 'w', encoding='utf-8') as fh:
        fh.write(f'# the game\'s steps from "{both[0]}" (EE cycles; drift = the port less PCSX2)\n')
        fh.writelines(r + '\n' for r in rows)
        fh.writelines(r + '\n' for r in extra)
    lines.append(f'STEPS: {len(both)} steps on both sides from "{both[0]}"; drift at the last {last:+d} cycles '
                 f'({last / field:+.2f} fields); it grew the most between "{worst[1]}" and "{worst[2]}": '
                 f'{worst[0]:+d} cycles ({worst[0] / field:+.2f} fields, {"the port quicker" if worst[0] < 0 else "the port slower"}) '
                 f'({tdir}/steps.txt)')


def follow_timing(args, game, script_path, folder, word, lines, fieldmap):
    """(29/12) a word apart only by its moment: both sides' writes of it and both sides' interrupt and kernel events
    (PCSX2: its store watch, the interrupt handlers' syscalls with INTC_STAT and INTC_MASK, the vsyncs; the port: its
    write watch, the causes masked, enabled, raised while masked, taken, the handlers added, its vblanks), on one axis:
    PCSX2's vsyncs (the port's field F is PCSX2's frame F + d, fieldmap), the window the 6 vsyncs before the difference
    and the one after; in order, side by side (follow/NAME/trace/timing_WORD/timing.txt); the first event not the same
    on both sides is said. One vocabulary: add C, on C, off C, write, vblank."""
    if not fieldmap:
        lines.append('TIMING: no field map (not traced)')
        return
    d, gap = fieldmap['d'], fieldmap['gap_vsync']
    # (29/12, A763: the counter the same up to vsync 161, the game's handler 0x1503b0 added at PCSX2's vsync 162 and at
    # the port's 150) the window from the first value both show when it is near (the game's own steps in order), else
    # the 6 vsyncs before the difference
    v_lo = fieldmap.get('boot_vsync') or gap - 6
    v_lo = v_lo if gap - v_lo <= 60 else gap - 6
    v_hi = gap + 2
    tdir = os.path.join(folder, 'trace', f'timing_{word:x}')
    shutil.rmtree(tdir, ignore_errors=True)
    os.makedirs(tdir)
    try:
        # (30/12, A878: the difference's sheet missing when the tracing goes by the timing) PCSX2's picture of the
        # difference's vsync taken in this window too, as the memories' window does
        ref_out = os.path.join(game['runs'], 'reference', args.name, pcsx2_commit())
        # (30/12, the tracing's whole state, not chosen pieces) the IOP's RAM at each vsync of the window on both sides
        iop_dir = os.path.join(tdir, 'iop')
        os.makedirs(iop_dir, exist_ok=True)
        iop_at = {v: os.path.join(iop_dir, f'pcsx2_v{v}.bin') for v in range(v_lo, v_hi + 1)}
        pcsx2_reference(args, game, lines, window={'dir': tdir, 'from': v_lo - 2, 'to': v_hi + 1, 'names': {},
                                                   'watch': [word], 'trace': follow_pcsx2_trace(args),
                                                   'iop_at': iop_at, 'ee_too': True,
                                                   'snap_at': gap,
                                                   'snap': os.path.join(ref_out, 'snapshots', f'vsync_{gap}.png')})
    except SystemExit as e:
        lines.append(f'TIMING: PCSX2\'s pass not made ({e})')
        return
    saved = list(getattr(args, 'port_env', None) or [])
    # the port's IOP RAM at the start of its vblank v - d + 1, PCSX2's vsync v (the follow's pairing)
    args.port_env = saved + [f'PS2X_WRITE_WATCH={word:x}:4', 'PS2X_CYCLE_LOG=1', 'PS2X_EVENT_LOG=cd',
                             f'PS2X_BENCH_IOP_DUMP_AT={v_lo - d + 1}-{v_hi - d + 1}:Z:'
                             + os.path.abspath(iop_dir).replace('/', '\\')]
    try:
        # (29/12, A762: the pass ended 4 fields before the window's end, the port's frames there shorter than fields)
        # long enough for the window: its frames up to the difference, and as many more as the window's vsyncs
        # (30/12) from the follow's state before the window: the port's frames come one a field at most, its frame
        # at v_lo is at least frame_hi less the fields between
        start_state = follow_state_before(args, folder, fieldmap['frame_hi'] - (gap - v_lo) - 4, lines, 'TIMING')
        port_run, _ = port_replay_run(args, game, script_path, fieldmap['frame_hi'] + 2 * (v_hi - v_lo) + 10, [],
                                      f'follow-{args.name}-timing', load_state=start_state)
    except SystemExit as e:
        lines.append(f'TIMING: the port\'s pass not made ({str(e)[:200]})')
        return
    finally:
        args.port_env = saved
    try:
        lines.extend(compare_state_dumps('IOP RAM', [(v, iop_at[v], os.path.join(iop_dir, f'iop_v{v - d + 1}.bin'),
                                                       f'its vblank {v - d + 1}') for v in sorted(iop_at)]))
        lines.extend(compare_state_dumps('sound RAM', [(v, iop_at[v].replace('pcsx2_v', 'pcsx2_spu_v'),
                                                         os.path.join(iop_dir, f'spu_v{v - d + 1}.bin'),
                                                         f'its vblank {v - d + 1}') for v in sorted(iop_at)]))
        lines.extend(window_beyond_first(iop_dir, sorted(iop_at), d))
        lines.extend(compare_hw_regs('IOP registers', [(v, iop_at[v].replace('pcsx2_v', 'pcsx2_hw_v'),
                                                        os.path.join(iop_dir, f'hw_v{v - d + 1}.bin'),
                                                        f'its vblank {v - d + 1}') for v in sorted(iop_at)]))
    except Exception as e:  # noqa: BLE001
        lines.append(f'STATE: the IOP RAM not compared ({e})')
    p_ev, p_sw, q_sw, q_vs = [], [], [], {}
    try:
        for l in open(os.path.join(tdir, 'pcsx2_watch_window.txt'), errors='replace'):
            m = _re_match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x([0-9a-f]+) .*value 0x([0-9a-f]+)', l)
            # (B155) the log holds the first pass's watched words too: only this word's writes
            if m and f'watch 0x{word:08x}' in l:
                p_ev.append((int(m.group(1)), 'write', f'pc {m.group(2)} ra {m.group(3)} value {m.group(4)}'))
        # (29/12, A757: 0x15 is DisableIntc, 0x16 EnableDmac: INTC_MASK before and after) the kernel's numbers
        names = {0x10: 'add', 0x11: 'remove', 0x14: 'on', 0x15: 'off', 0x1a: 'on', 0x1b: 'off'}
        for l in cached_lines(os.path.join(tdir, 'pcsx2_events.txt')):
            m = _re_match(r'frame (\d+) syscall 0x([0-9a-f]+) ra 0x([0-9a-f]+) a0 0x([0-9a-f]+) a1 0x([0-9a-f]+) '
                         r'intc_stat 0x([0-9a-f]+) intc_mask 0x([0-9a-f]+) ee (\d+)', l)
            if m and int(m.group(2), 16) in names:
                p_sw.append((int(m.group(1)), names[int(m.group(2), 16)], int(m.group(4), 16), int(m.group(3), 16),
                             int(m.group(8))))
                p_ev.append((int(m.group(1)), f'{names[int(m.group(2), 16)]} {int(m.group(4), 16)}',
                             (f'handler 0x{int(m.group(5), 16):x} ' if int(m.group(2), 16) == 0x10 else '') +
                             f'stat {m.group(6)} mask {m.group(7)} ee {m.group(8)}'))
                continue
            m = _re_match(r'frame (\d+) vsync ', l)
            if m:
                p_ev.append((int(m.group(1)), 'vblank', ''))
                continue
            # (29/12, A764: the port ahead by 12 vsyncs in a load) the disc's reads, a step of the game paired by sector
            m = _re_match(r'frame (\d+) cdread lsn (\d+) sectors (\d+) iop (\d+)', l)
            if m:
                p_ev.append((int(m.group(1)), 'read', f'lsn {m.group(2)} sectors {m.group(3)} iop {m.group(4)}'))
                continue
            # (29/12, A758) an INTC interrupt held back by the COP0 Status (DI, an exception level), and its taking
            m = _re_match(r'frame (\d+) intc (held|taken) pc 0x([0-9a-f]+) status 0x([0-9a-f]+) intc_stat 0x([0-9a-f]+)'
                         r'( \(was held\))? ee (\d+)', l)
            if m and (m.group(2) == 'held' or m.group(6)):
                p_ev.append((int(m.group(1)), f'intc {m.group(2)}', f'pc {m.group(3)} status {m.group(4)} '
                                                                    f'stat {m.group(5)} ee {m.group(7)}'))
    except OSError as e:
        lines.append(f'TIMING: PCSX2\'s events not read ({e})')
    q_ev, field = [], 0
    for l in open(os.path.join(port_run, 'port.log'), errors='replace'):
        m = _re_search(r'\[bench\] vsync (\d+) cycle (\d+)', l)
        if m:
            field = int(m.group(1))
            q_vs[field] = int(m.group(2))
            q_ev.append((field + d, 'vblank', f'its vblank {field}'))
            continue
        m = _re_search(r'\[bench\] intc (\d+) (on|off) cycle (\d+) ra 0x([0-9a-f]+)', l)
        if m and int(m.group(4), 16):
            q_sw.append((field + d, m.group(2), int(m.group(1)), int(m.group(4), 16), int(m.group(3)), field))
        m = _re_search(r'write 0x([0-9a-f]+) size \d+ value 0x([0-9a-f]+) by function 0x([0-9a-f]+) from 0x([0-9a-f]+) '
                      r'frame \d+ vsync (\d+)', l)
        if m and int(m.group(1), 16) == word:
            # placed by the field it came in (the vblank starts before it), as its other events
            q_ev.append((field + d, 'write', f'function {m.group(3)} from {m.group(4)} value {m.group(2)}'))
            continue
        # (29/12, A766) cdvdman's search (its directory read, the drive's time it cost)
        m = _re_search(r'event cdsearch (\S+) directory sectors (\d+)-(\d+) frame \d+ fields ([0-9.]+)', l)
        if m:
            q_ev.append((field + d, 'search', f'{m.group(1)} sectors {m.group(2)}-{m.group(3)} fields {m.group(4)}'))
            continue
        m = _re_search(r'event cdread lsn (\d+) sectors (\d+) frame', l)
        if m:
            q_ev.append((field + d, 'read', f'lsn {m.group(1)} sectors {m.group(2)}'))
            continue
        m = _re_search(r'\[bench\] ee (di|ei) pc 0x([0-9a-f]+) cycle (\d+)', l)
        if m:
            q_ev.append((field + d, m.group(1), f'pc {m.group(2)} cycle {m.group(3)}'))
            continue
        m = _re_search(r'\[bench\] intc (\d+) (on|off|handler 0x[0-9a-f]+ added)[^c]*cycle (\d+)', l)
        if m:
            kind = m.group(2)
            tok = f'{"add" if kind.startswith("handler") else kind} {m.group(1)}'
            q_ev.append((field + d, tok, f'{kind} cycle {m.group(3)}'))
    # (29/12, Harry's rule 5: A759-A760's trace ranges chosen by hand) a vsync of the window whose vblank PCSX2 took in
    # a later vsync: the code where it was at last taken traced by itself (its pc less 0x200 to plus 0x40, those
    # vsyncs), and the instruction after which PCSX2's cycle jumped the most there said (where it went on without
    # testing its interrupts)
    try:
        vs = sorted({f for f, t, _ in p_ev if t == 'vblank' and v_lo <= f <= v_hi})
        taken_in = {f for f, t, _ in p_ev if t == 'intc taken'} | {f for f, t, x in p_ev if t == 'intc held'}
        late = [f for f in vs if f not in taken_in]
        if late and not getattr(args, '_timing_traced', False):
            f0 = late[0]
            site = next(((f, x) for f, t, x in p_ev if t == 'intc taken' and f > f0), None)
            if site:
                pc = int(_re_search(r'pc ([0-9a-f]+)', site[1]).group(1), 16)
                args._timing_traced = True
                tr_dir = os.path.join(tdir, 'late')
                os.makedirs(tr_dir, exist_ok=True)
                pcsx2_reference(args, game, lines, window={'dir': tr_dir, 'from': f0 - 2, 'to': site[0], 'names': {},
                                                           'trace': (max(0, pc - 0x200), pc + 0x40, f0, site[0])})
                rows = []
                for l in open(os.path.join(tr_dir, 'pcsx2_trace.txt'), errors='replace'):
                    m = _re_match(r'f (\d+) pc ([0-9a-f]+) code ([0-9a-f]+) .* cyc (\d+)', l)
                    if m:
                        rows.append((int(m.group(4)), m.group(2), m.group(3), int(m.group(1))))
                jumps = [(b[0] - a[0], a) for a, b in zip(rows, rows[1:])]
                if jumps:
                    gap_, at = max(jumps)
                    nxt = next(b for a, b in zip(rows, rows[1:]) if a is at)
                    lines.append(f'TIMING: vsync {f0}\'s vblank taken in vsync {site[0]} at pc 0x{pc:x}; in that code, '
                                 f'PCSX2 left after 0x{at[1]} (code {at[2]}, vsync {at[3]}) and came back {gap_} cycles '
                                 f'later at 0x{nxt[1]} (code {nxt[2]}) ({tr_dir}/pcsx2_trace.txt)')
                else:
                    lines.append(f'TIMING: vsync {f0}\'s vblank taken in vsync {site[0]} at pc 0x{pc:x}; the trace '
                                 f'there is empty ({tr_dir})')
    except (OSError, SystemExit, AttributeError) as e:
        lines.append(f'TIMING: the late vblank\'s code not traced ({e})')
    p_ev = [e for e in p_ev if v_lo <= e[0] <= v_hi]
    q_ev = [e for e in q_ev if v_lo <= e[0] <= v_hi]
    # (02/01/2027, B095, rule 5: the port's EnableIntc(2) from 0x12ddcc, its wait for the vblank at the end of each
    # frame, never made by PCSX2: its frame longer than a field) the interrupt switches the game makes, by (switch,
    # cause, return address), over the window: those made by one side only said, with the moment in the field the
    # port makes them (cycles after its vblank, a field's length beside it)
    try:
        import collections as _co
        # (B096: PCSX2's syscall lines carry the library's return address, the port's the game's: the switches paired
        # by (switch, cause) and counted; a side making more, its return addresses named by the port's)
        pk = _co.Counter((t, c) for f, t, c, r, _ in p_sw if v_lo <= f <= v_hi)
        qk = _co.Counter((t, c) for f, t, c, r, _, _ in q_sw if v_lo <= f <= v_hi)
        qr = _co.Counter((t, c, r) for f, t, c, r, _, _ in q_sw if v_lo <= f <= v_hi)
        spans = [q_vs[k + 1] - q_vs[k] for k in sorted(q_vs) if k + 1 in q_vs]
        said = False
        for key in sorted(set(pk) | set(qk)):
            n_p, n_q = pk.get(key, 0), qk.get(key, 0)
            if n_p == n_q:
                continue
            said = True
            t, c = key
            if n_q > n_p:
                # every return address of the port making as many as the extra ones, with its moments in the field
                extra = sorted(r for (t_, c_, r), n in qr.items() if (t_, c_) == key and n == n_q - n_p)
                parts = []
                for r in extra:
                    at = [cy - q_vs[fl] for f, t_, c_, r_, cy, fl in q_sw
                          if (t_, c_) == key and r_ == r and v_lo <= f <= v_hi and fl in q_vs]
                    if at:
                        parts.append(f'0x{r:x} at {min(at)}-{max(at)}')
                # (02/01/2027, B3) the candidate away from the vblank's handler (made more than 10 000 cycles after the
                # vblank): PCSX2's own moment there, from a trace of its code around the call (the call is 8 bytes
                # before the return address), against its vblank (its interrupt taken)
                late_ = [r for r in extra if any(cy - q_vs[fl] > 10000 for f, t_, c_, r_, cy, fl in q_sw
                                                 if (t_, c_) == key and r_ == r and fl in q_vs)]
                done_ = getattr(args, '_frame_end_traced', None) or set()
                args._frame_end_traced = done_
                if late_ and late_[0] not in done_ and len(done_) < 3:
                    r_ = late_[0]
                    done_.add(r_)
                    try:
                        fe_dir = os.path.join(tdir, f'frame_end_{r_:x}')
                        os.makedirs(fe_dir, exist_ok=True)
                        # (B099: an empty trace, "never reached", not told from a trace that did not work) the
                        # word's own writer in the same trace, a control reached at every vsync
                        ctrl = next((int(mm.group(1), 16) for f, t_, x in p_ev if t_ == 'write'
                                     for mm in [_re_search(r'pc ([0-9a-f]+)', x)] if mm), None)
                        lo_t = min(r_ - 8, ctrl) if ctrl and abs(ctrl - r_) < 0x4000 else r_ - 8
                        hi_t = max(r_, ctrl) if ctrl and abs(ctrl - r_) < 0x4000 else r_
                        # (02/01/2027, B104, rule 5: PCSX2 never made the call in the window; the function holding it,
                        # called once a frame by a screen's loop, not entered there either: the port already in the
                        # next screen's loop) the vsyncs widened by 60 on each side, so the report says from which
                        # vsync each side makes the call; (B106: PCSX2 made it at none of 19289-19417, the port at
                        # every one: the window widened back to PCSX2's state before it and 240 vsyncs after)
                        w_lo, w_hi = max(0, v_lo - 1300), v_hi + 240
                        pcsx2_reference(args, game, lines, window={'dir': fe_dir, 'from': w_lo - 2, 'to': w_hi,
                                                                   'names': {}, 'trace': (lo_t, hi_t, w_lo, w_hi)})
                        reach, ctrl_seen = {}, set()
                        for l in open(os.path.join(fe_dir, 'pcsx2_trace.txt'), errors='replace'):
                            m = _re_match(r'f (\d+) pc ([0-9a-f]+) .* cyc (\d+)', l)
                            if m and int(m.group(2), 16) == r_ - 8:
                                reach.setdefault(int(m.group(1)), int(m.group(3)))
                            if m and ctrl and int(m.group(2), 16) == ctrl:
                                ctrl_seen.add(int(m.group(1)))
                        if ctrl and lo_t <= ctrl <= hi_t:
                            lines.append(f'FRAME END: the control (the word\'s writer 0x{ctrl:x}) in PCSX2\'s trace at '
                                         f'{len(ctrl_seen)} vsync(s) of {w_hi - w_lo + 1}')
                        taken = {}
                        for f, t_, x in p_ev:
                            mm = _re_search(r' ee (\d+)', x) if t_ == 'intc taken' else None
                            if mm:
                                taken.setdefault(f, int(mm.group(1)))
                        # (B100: the events' "ee" is the cycle's low 32 bits, the trace's the whole cycle) the moment
                        # after the vblank taken modulo 2^32; the port's at the same return address, vsync by vsync
                        rel = {f: (cy - taken[f]) % (1 << 32) for f, cy in reach.items() if f in taken}
                        port_all = {}
                        for f, t_, c_, rr, cy, fl in q_sw:
                            if (t_, c_) == key and rr == r_ and fl in q_vs:
                                port_all.setdefault(f, cy - q_vs[fl])
                        port_rel = {f: x for f, x in port_all.items() if v_lo <= f <= v_hi}
                        p_first = min(reach) if reach else None
                        q_first = min((f for f in port_all if f >= w_lo), default=None)
                        lines.append(f'FRAME END: the call before 0x{r_:x} first made in vsyncs {w_lo}-{w_hi}: PCSX2 at '
                                     f'{p_first if p_first is not None else "none"}, the port at '
                                     f'{q_first if q_first is not None else "none"}'
                                     + (f' ({q_first - p_first:+d} vsyncs the port)' if p_first is not None
                                        and q_first is not None else '')
                                     + f'; PCSX2 made it at {len(reach)} vsync(s), the port at '
                                       f'{sum(1 for f in port_all if w_lo <= f <= w_hi)} (the port\'s log from its pass only)')
                        rel = {f: x for f, x in rel.items() if v_lo <= f <= v_hi}
                        both_ = sorted(set(rel) | set(port_rel))
                        lines.append(f'FRAME END: the call before 0x{r_:x}, EE cycles after each side\'s vblank (PCSX2 / the '
                                     f'port): ' + (', '.join(f'{f} {rel.get(f, "-")}/{port_rel.get(f, "-")}' for f in both_[:9])
                                                  if both_ else 'reached by neither')
                                     + f' ({fe_dir}/pcsx2_trace.txt)')
                    except (OSError, SystemExit) as e:
                        lines.append(f'FRAME END: PCSX2\'s moment not traced ({e})')
                lines.append(f'FRAME END: INTC {c} {t}: the port\'s game {n_q} time(s) in vsyncs {v_lo}-{v_hi}, PCSX2\'s {n_p}'
                             + (f'; the port\'s extra ones from one of: {", ".join(parts)} EE cycles after its vblank '
                                f'(a field {spans[0] if spans else "?"} cycles)' if parts else '')
                             + ' (PCSX2\'s syscalls are logged in its interrupt handlers only: a switch made outside one shows '
                               'on the port\'s side alone; its moment on both sides is the line above)')
            else:
                lines.append(f'FRAME END: INTC {c} {t}: PCSX2\'s game {n_p} time(s) in vsyncs {v_lo}-{v_hi}, the port\'s {n_q}')
        if not said:
            lines.append(f'FRAME END: the game\'s interrupt switches the same on both sides in vsyncs {v_lo}-{v_hi}')
        # (02/01/2027, B157, rule 4: a window from a close state counted 40 switches a vsync more than a window of
        # the earlier PCSX2) the same switches in the first pass's own log over the same vsyncs: a window must count
        # what the first pass counted
        try:
            import subprocess as _sp
            ref_ev = os.path.join(getattr(args, '_reference_out', ''), 'pcsx2_events.txt')
            pat = r'^frame (' + '|'.join(str(v) for v in range(v_lo, v_hi + 1)) + r') syscall 0x1[0-9ab] '
            out_ = _sp.run(['grep', '-E', pat, ref_ev], capture_output=True, text=True).stdout.splitlines()
            rk = _co.Counter()
            for l in out_:
                m = _re_match(r'frame (\d+) syscall 0x([0-9a-f]+) ra 0x[0-9a-f]+ a0 0x([0-9a-f]+) ', l)
                if m and int(m.group(2), 16) in names:
                    rk[(names[int(m.group(2), 16)], int(m.group(3), 16))] += 1
            apart_ = [k for k in sorted(set(rk) | set(pk)) if rk.get(k, 0) != pk.get(k, 0)]
            # (B158: 360 in the window, 165 in the first pass) vsync by vsync over the window's whole log: the
            # switches (all kinds) and the interrupts taken (the reduced log keeps no DMA), where the window first leaves the first pass
            if apart_:
                w_sw, w_dma = _co.Counter(), _co.Counter()
                for l in cached_lines(os.path.join(tdir, 'pcsx2_events.txt')):
                    m = _re_match(r'frame (\d+) (syscall 0x1[0-9ab] |intc taken )', l)
                    if m:
                        (w_dma if m.group(2) == 'intc taken ' else w_sw)[int(m.group(1))] += 1
                if w_sw or w_dma:
                    f_lo, f_hi = min(list(w_sw) + list(w_dma)), max(list(w_sw) + list(w_dma))
                    pat2 = r'^frame (' + '|'.join(str(v) for v in range(f_lo, f_hi + 1)) + r') (syscall 0x1[0-9ab] |intc taken )'
                    r_sw, r_dma = _co.Counter(), _co.Counter()
                    for l in _sp.run(['grep', '-E', pat2, ref_ev], capture_output=True, text=True).stdout.splitlines():
                        m = _re_match(r'frame (\d+) (syscall|intc)', l)
                        if m:
                            (r_dma if m.group(2) == 'intc' else r_sw)[int(m.group(1))] += 1
                    rows_ = [f'{v} {w_sw[v]}/{r_sw[v]} {w_dma[v]}/{r_dma[v]}' for v in range(f_lo, f_hi + 1)
                             if (w_sw[v], w_dma[v]) != (r_sw[v], r_dma[v])]
                    lines.append(f'FRAME END: PCSX2\'s window log vsyncs {f_lo}-{f_hi} against its first pass (vsync '
                                 f'switches window/first pass, interrupts taken window/first pass), the vsyncs apart: '
                                 + (', '.join(rows_[:12]) if rows_ else 'none')
                                 + (f' ({len(rows_)} vsyncs apart)' if rows_ else ''))
            lines.append(f'FRAME END: PCSX2\'s window and its first pass in vsyncs {v_lo}-{v_hi}: '
                         + ('the same switches' if not apart_ else 'apart: CHECK ' + ', '.join(
                             f'INTC {c} {t} window {pk.get((t, c), 0)} first pass {rk.get((t, c), 0)}' for t, c in apart_)))
        except (OSError, ValueError) as e:
            lines.append(f'FRAME END: PCSX2\'s first pass not compared ({e})')
    except Exception as e:  # noqa: BLE001
        lines.append(f'FRAME END: not compared ({e})')
    # (30/12, A877) the steps from the boot: the follow's own log when this pass started from a state
    follow_steps(os.path.join(getattr(args, '_reference_out', ''), 'pcsx2_events.txt'),
                 fieldmap['follow_log'] if start_state and fieldmap.get('follow_log') else os.path.join(port_run, 'port.log'),
                 gap + 2, tdir, lines, port_until_field=gap + 2 - d,
                 phase_file=measured_file(game, args, 'boot_phase.txt'),
                 phase_now=next((int(e.split('=', 1)[1]) for e in (args.port_env or [])
                                 if e.startswith('PS2X_BOOT_VBLANK_PHASE=')), None))
    # (02/01/2027, B083: PCSX2's lines grouped by kind, its writes before its vblanks, and "the first event apart" a
    # write against a vblank) each side's events in order within each vsync, the vblank first; PCSX2's watch lines carry
    # no cycle, so within a vsync the two sides are compared as sets of kinds, not in their order
    p_ev = sorted(p_ev, key=lambda e: (e[0], e[1] != 'vblank'))
    with open(os.path.join(tdir, 'timing.txt'), 'w', encoding='utf-8') as fh:
        fh.write(f'# PCSX2\'s vsync (the port\'s field + {d}) event detail, vsync by vsync: PCSX2\'s, then the port\'s\n')
        for v_ in sorted({e[0] for e in p_ev} | {e[0] for e in q_ev}):
            fh.writelines(f'PCSX2 {f} {t} {x}\n' for f, t, x in p_ev if f == v_)
            fh.writelines(f'port  {f} {t} {x}\n' for f, t, x in q_ev if f == v_)
    # the game's own steps (a handler added, a cause enabled or disabled outside a handler) paired in order, by kind:
    # the first one that came at another vsync on one side (the game ahead or behind, whatever the counter says)
    # (29/12, A764: the port's libgraph handler installed natively, without AddIntcHandler) paired by cause and handler
    def _steps(ev):
        out = {}
        for e in ev:
            h = _re_search(r'handler (0x[0-9a-f]+)', e[2])
            if e[1].startswith('add ') and h:
                out.setdefault((e[1], h.group(1)), e)
            r = _re_match(r'lsn (\d+) sectors (\d+)', e[2])
            if e[1] == 'read' and r:
                n = sum(1 for k in out if k[0] == 'read' and k[1].startswith(f'lsn {r.group(1)} '))
                out[('read', f'lsn {r.group(1)} #{n}')] = e
        return out
    ps_, qs_ = _steps(p_ev), _steps(q_ev)
    for kind in ('add', 'read'):
        both = sorted((k for k in ps_ if k in qs_ and k[0].split()[0] == kind), key=lambda k: ps_[k][0])
        for k in both:
            a, b = ps_[k], qs_[k]
            if a[0] != b[0]:
                lines.append(f'TIMING: the game\'s first {kind} apart, "{k[0]} {k[1]}": at PCSX2\'s vsync {a[0]} ({a[2]}), the port\'s '
                             f'at vsync {b[0]} ({b[2]}): {"the port ahead" if b[0] < a[0] else "the port behind" if b[0] > a[0] else "another step"} by '
                             f'{abs(a[0] - b[0])} vsync(s)')
                break
    import collections as _co
    for v_ in sorted({e[0] for e in p_ev} | {e[0] for e in q_ev}):
        # (02/01/2027, B092: "PCSX2 only intc held, intc taken" at every vsync) the kinds only one side can log (PCSX2's
        # interrupt held and taken, the port's di/ei) shown in timing.txt, not compared
        one_side = ('intc held', 'intc taken', 'di', 'ei')
        ka = _co.Counter(t for f, t, _ in p_ev if f == v_ and t not in one_side)
        kb = _co.Counter(t for f, t, _ in q_ev if f == v_ and t not in one_side)
        if ka != kb:
            only_a = sorted((ka - kb).elements())
            only_b = sorted((kb - ka).elements())
            wa = [x for f, t, x in p_ev if f == v_ and t == 'write']
            wb = [x for f, t, x in q_ev if f == v_ and t == 'write']
            lines.append(f'TIMING: the first vsync whose events are apart (word 0x{word:x}, vsyncs {v_lo}-{v_hi}): {v_}: '
                         f'PCSX2 only {", ".join(only_a) or "nothing"}, the port only {", ".join(only_b) or "nothing"}'
                         + (f'; its writes PCSX2 {"; ".join(wa) or "none"}, the port {"; ".join(wb) or "none"}' if wa or wb else '')
                         + f' ({tdir}/timing.txt)')
            return
    wv = [(f, x) for f, t, x in p_ev if t == 'write']
    wq = [(f, x) for f, t, x in q_ev if t == 'write']
    lines.append(f'TIMING: the same events vsync by vsync for word 0x{word:x}, vsyncs {v_lo}-{v_hi} ({len(p_ev)} and '
                 f'{len(q_ev)})' + (f'; its last writes PCSX2 {wv[-1][1]} at {wv[-1][0]}, the port {wq[-1][1]} at {wq[-1][0]}'
                                   if wv and wq else '') + f' ({tdir}/timing.txt)')


def follow_all(args, game, lines):
    """(29/12, rule 2: non-regression) every recording made in PCSX2 (games/<game>/records/*/pcsx2.p2m2) followed
    by the port with the same settings, each one's first difference said (a rule that moves one back is seen)."""
    records = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records')
    names = sorted(n for n in os.listdir(records) if os.path.isfile(os.path.join(records, n, 'pcsx2.p2m2')))
    own = args.name
    for n in names:
        args.name = n
        import language
        print(language.for_record(game, n), flush=True)  # (01/01/2027) each recording in its own language
        lines.append(f'--- {n}')
        try:
            port_follow(args, game, lines, sheets=False)
        except SystemExit as e:
            lines.append(f'{n}: not followed ({e})')
    args.name = own


def known_causes(args, game, lines):
    """(29/12, the known causes first) the follow made once as asked, then once with each known cause's setting
    ([known_causes] of the game: "NAME" = "KEY=VALUE[ KEY=VALUE...]"), two at a time: a cause that moves the first
    difference later is said before any tracing."""
    from concurrent.futures import ThreadPoolExecutor
    causes = (game.get('known_causes') or {})
    base_lines = []
    base = port_follow(args, game, base_lines, sheets=False)
    lines += base_lines
    def one(item):
        name, settings = item
        out_ = []
        try:
            # a cause already in the asked settings is tried without it, else with it
            keys = {kv.split('=', 1)[0] for kv in settings.split()}
            asked = list(getattr(args, 'port_env', None) or [])
            if any(e.split('=', 1)[0] in keys for e in asked):
                env_, how = [e for e in asked if e.split('=', 1)[0] not in keys], 'without'
            elif 'PS2X_PCSX2_LIKE=1' in asked:
                # (29/12) the rules all on by PS2X_PCSX2_LIKE: this one turned off (=0, the engine keeps it off)
                env_, how = asked + [f'{k}=0' for k in sorted(keys)], 'without'
            else:
                env_, how = asked + settings.split(), 'with'
            out_.append(f'({how} {settings})')
            at = port_follow(args, game, out_, tag=f'-cause-{name}', sheets=False, port_env=env_)
        except SystemExit as e:
            return name, None, [f'not run ({e})']
        return name, at, out_
    with ThreadPoolExecutor(2) as pool:
        for name, at, out_ in pool.map(one, causes.items()):
            moved = 'no difference left' if at is None and base is not None else \
                (f'first difference at vsync {at}' + (f' (was {base}: LATER)' if base is not None and at > base else
                                                       f' (was {base})'))
            lines.append(f'known cause {name}: {moved}')


def follow_sheets(args, game, out, command, ref, port, port_frames, gap_vsync, folder, lines, port_pubs=None):
    """(29/12, every verdict shown in pictures) PCSX2's picture at each new screen of the reference (its snapshots)
    beside the port's at the same game moment (the first port frame whose counter, once it ran, is PCSX2's at that
    vsync), up to the first difference, and the difference itself: sheets/NNNNN_vsync_V.png, PCSX2 on the left. The
    port's pictures from a second pass to the last one asked (the same script: the port gives the same pass)."""
    import shots as shot_lib
    snaps = os.path.join(out, 'snapshots')
    wanted = sorted(int(f[6:-4]) for f in os.listdir(snaps) if f.startswith('vsync_') and f.endswith('.png')) \
        if os.path.isdir(snaps) else []
    if gap_vsync is not None:
        wanted = sorted(set(w for w in wanted if w <= gap_vsync) | {gap_vsync})  # (A885: the gap's picture twice)
    elif int(getattr(args, 'until', 0) or 0):
        # (30/12, A872: no difference up to --until 3700, the pictures' pass ran on to PCSX2's snapshot at 18600, 6
        # minutes) the screens of the window compared only
        wanted = [w for w in wanted if w <= int(args.until)]
    first_at, pub_at = {}, {}
    for i, ((c, _), f) in enumerate(zip(port, port_frames)):
        first_at.setdefault(c, f)
        if port_pubs and i < len(port_pubs) and port_pubs[i] is not None:
            pub_at.setdefault(c, port_pubs[i])
    pairs = []
    for w in wanted:
        if w < len(ref) and ref[w][0] in first_at and ref[w][0] != 0:
            pairs.append((w, first_at[ref[w][0]]))
    # (30/12, A873: the films' pictures black, the port's frame count still during a film, its captures by frame came
    # after the film) the picture taken by the renderer's publishes at that vblank (PS2X_CAPTURE_PUBLISHES) when the
    # port's log gives them; by frame otherwise
    by_pub = {w: pub_at[ref[w][0]] for w, _ in pairs if ref[w][0] in pub_at}
    if not pairs:
        lines.append('sheets: no picture to pair (no PCSX2 snapshot, or its counter never reached by the port)')
        return
    first_pass = {w: os.path.join(folder, 'port_shots', f'counter_{ref[w][0]:x}.png') for w, _ in pairs}
    first_pass = {w: p for w, p in first_pass.items() if os.path.isfile(p)}
    need = [(w, f) for w, f in pairs if w not in first_pass]
    run = None
    if need:
        # (30/12, A876: the difference's picture alone, a second pass of 6 minutes from the boot) from the follow's
        # latest state before it, the pictures taken by counter as in the follow
        run = _sheets_pass(args, command, need, ref, folder, lines)
        if not run:
            lines.append('sheets: the port\'s pictures not made')
        for w, _ in need:
            p_ = os.path.join(folder, 'port_shots', f'counter_{ref[w][0]:x}.png')
            if os.path.isfile(p_):
                first_pass[w] = p_
        if not first_pass:
            return
    sheets = os.path.join(folder, 'sheets')
    shutil.rmtree(sheets, ignore_errors=True)
    os.makedirs(sheets)
    made = 0
    pictures = []
    for w, f in pairs:
        a_path = os.path.join(snaps, f'vsync_{w}.png')
        a_tag = ''
        def usable(p_):  # (A883, A885: a picture written empty or cut)
            try:
                shot_lib.prepare(p_)
                return True
            except Exception:  # noqa: BLE001
                return False
        if not usable(a_path) and usable(os.path.join(snaps, f'vsync_{w + 1}.png')):
            # (30/12, A881: PCSX2's picture of the difference's vsync not written in the tracing's window) the
            # reference's own picture of the next vsync, said in the sheet's name
            a_path, a_tag = os.path.join(snaps, f'vsync_{w + 1}.png'), f'_pcsx2_{w + 1}'
        b_path = first_pass.get(w)
        if not (b_path and os.path.isfile(a_path) and os.path.isfile(b_path)):
            continue
        try:
            (aw, ah, ar), (_, _, br) = shot_lib.prepare(a_path), shot_lib.prepare(b_path)
        except (OSError, ValueError) as e:
            lines.append(f'sheets: vsync {w} not made ({e})')
            continue
        rows = [bytes(x) + bytes(y) for x, y in zip(ar, br)]
        tag = 'difference' if gap_vsync is not None and w == gap_vsync else 'screen'
        apart = picture_apart(ar, br, aw)
        if apart:
            pictures.append((w, f, made, apart))
        shot_lib.png.write(os.path.join(sheets, f'{made:03d}_{tag}_vsync_{w}{a_tag}_port_{f}.png'), aw * 2, ah, rows)
        made += 1
    # (30/12) the pictures compared: each sheet's measure, the most apart first (rule 5: the backgrounds and the scale
    # seen by hand in A904's and A905's sheets)
    for w, f, n, (mean, (d, c, r, a, b)) in sorted(pictures, key=lambda t: -t[3][0]):
        lines.append(f'PICTURES: sheet {n:03d} (vsync {w}, the port frame {f}): {mean:.1f} % apart; the most at cell '
                     f'({c},{r}) of 8x6: PCSX2 {a:.0f}, the port {b:.0f} (mean luminance 0-255)')
    lines.append(f'sheets: {made} (PCSX2 left, the port right) in {sheets}; {len(pairs) - len(need)} picture(s) from '
                 f'the follow\'s own pass, {len(need)} from a second pass'
                 + (f'; NOT TAKEN: vsync(s) {", ".join(str(w) for w, _ in pairs if w not in first_pass)}'
                    if len(first_pass) < len(pairs) else ''))


def _sheets_pass(args, command, pairs, ref, folder, lines):
    """The sheets' second pass, for the pictures the follow did not take (the difference's): the port again from the
    follow's latest state before the first of them (from the boot without one) up to the last, each picture taken by
    the game's counter (PS2X_CAPTURE_AT_WORD) into follow/NAME/port_shots; the run's folder (None if not made)"""
    last = max(f for _, f in pairs)
    word = next(a for a in command if a.startswith('PS2X_PAD_CLOCK=')).split('=', 1)[1]
    cmd, drop = [], ('PS2X_CAPTURE_AT_', 'PS2X_SAVE_STATE_EVERY', 'PS2X_SAVE_STATE_DIR=')
    for a in command:
        if cmd and cmd[-1] == '--env' and a.startswith(drop):
            cmd.pop()
            continue
        cmd.append(a)
    cmd[cmd.index('--frames') + 1] = str(last + 2)
    cmd[cmd.index('--name') + 1] = f'follow-{args.name}-sheets'
    cmd += ['--env', f'PS2X_CAPTURE_AT_WORD={word}:' + ','.join(f'{ref[w][0]:x}' for w, _ in pairs),
            '--env', 'PS2X_CAPTURE_AT_DIR=Z:' + os.path.abspath(os.path.join(folder, 'port_shots')).replace('/', '\\')]
    state = follow_state_before(args, folder, min(f for _, f in pairs), lines, 'sheets')
    if state:
        cmd += ['--load-state', state]
    res = subprocess.run(cmd, capture_output=True, text=True)
    run = next((l.split('the run:', 1)[1].strip() for l in res.stdout.splitlines() if 'the run:' in l), None)
    return run if res.returncode == 0 and run else None

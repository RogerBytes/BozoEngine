#!/usr/bin/env python3
"""The bench's comparison of the port with PCSX2 on the same recorded play (31/12: the frame-by-frame replay, PCSX2
stepped and given the port's state at each press, removed; the follow replaced it).

  python3 replay.py partie20 --port-follow --until 22400      the follow: PCSX2's reference run on its own, the port
                                                              run on the same inputs, compared counter value by
                                                              counter value (screens, sound, disc, RPC calls...)
  python3 replay.py partie20 --pcsx2-reference                 PCSX2's reference alone
  python3 replay.py partie20 --pcsx2-record                    a recording made in PCSX2
  ... --autostate [--state-file F]                             state.txt found by the bench (autostate.py)

The follow's results: the first difference and its causes, the sheets (PCSX2 left, the port right), RULES.txt first.
"""
import os
import subprocess
import time
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bench_game  # noqa: E402
import probe  # noqa: E402
import ps2_disc  # noqa: E402
import replay_common  # noqa: E402
from replay_common import (  # noqa: E402,F401
    DEFAULT_OPTIONS, FULL_EVERY, KEEP_RAM, TRIAL_RULES, load_skips, prune_runs, state_file)
from replay_compare import show_learned  # noqa: E402,F401
from replay_pcsx2 import _stall_watchdog, pcsx2_record_run, pcsx2_reference  # noqa: E402,F401
from replay_follow import follow_all, known_causes, port_follow  # noqa: E402,F401

from replay_port import (  # noqa: E402,F401  (retime.py, discover.py)
    anchors_of, load_record, locate, port_replay_run, ranges_by_frame)
from replay_common import MENU_COUNTERS  # noqa: E402,F401  (retime.py, discover.py)


def main():
    import argparse
    import time
    started_ = time.strftime('%Y-%m-%d %H:%M:%S %Z')
    _stall_watchdog()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('name', help='the record (games/<game>/records/NAME, made by port.py --record NAME)')
    parser.add_argument('--language', choices=['en', 'fr'],
                        help="(01/01/2027) the console's language for a new recording (English by default); a recording "
                             "keeps its own (records/NAME/language.txt)")
    parser.add_argument('--pcsx2-record', action='store_true',
                        help="(29/12, PCSX2 the reference) record NAME in the bench's PCSX2 instead: shown with its "
                             "sound, the comparisons' settings, its own input recording from power-on into "
                             "games/<game>/records/NAME/pcsx2.p2m2, ended when PCSX2 is closed")
    parser.add_argument('--follow-pcsx2-trace', metavar='LO-HI@F0-F1',
                        help="(29/12) --port-follow: in the tracing's PCSX2 pass, each instruction in [LO, HI) (hex) run "
                             "during the vsyncs F0-F1, with its EE cycle (trace/pcsx2/pcsx2_trace.txt)")
    parser.add_argument('--no-follow-trace', action='store_true',
                        help="(29/12) --port-follow: no tracing from the first difference")
    parser.add_argument('--follow-records', action='store_true',
                        help="(29/12) every PCSX2 recording followed by the port, each one's first difference (non-regression)")
    parser.add_argument('--learned', action='store_true',
                        help="(30/12) what the bench learnt since the last look: improvements, regressions, the causes "
                             "kept (runs/<game>/learned.json; written to learned.txt too)")
    parser.add_argument('--learned-all', action='store_true', help="(30/12) --learned, everything since the start")
    parser.add_argument('--known-causes', action='store_true',
                        help="(29/12) NAME followed as asked, then with each [known_causes] setting of the game: which one moves the first difference")
    parser.add_argument('--port-follow', action='store_true',
                        help="(29/12) the port plays NAME's PCSX2 recording (its reference kept or made first), its "
                             "pads keyed by the game's frame counter, compared counter value by counter value")
    parser.add_argument('--pcsx2-reference', action='store_true',
                        help="(29/12) NAME's recording made in PCSX2 played by the bench's PCSX2 as the reference "
                             "(frames.txt: each vsync's game frame and screen; --events; --until VSYNCS), kept in "
                             "runs/<game>/reference/NAME/<PCSX2's commit>/")
    parser.add_argument('--reference-trial', default='', metavar='KINDS',
                        help="(02/01/2027) with --pcsx2-reference: a reference made with some of its work left out "
                             "(none, events, sound, kernel, seedtrace, watch, snaps, states, gs-null, poll; comma-separated), "
                             "its time said and its files deleted: what the first pass spends its time on")
    parser.add_argument('--pcsx2-record-pad', type=int, default=0,
                        help="with --pcsx2-record: the player's pad, by its SDL index (0: the first pad SDL sees)")
    parser.add_argument('--pcsx2-record-seconds', type=float,
                        help='with --pcsx2-record: PCSX2 closed after this many seconds (a check of the command)')
    parser.add_argument('--visible', action='store_true', help='the windows shown')
    parser.add_argument('--pcsx2-env', action='append', metavar='NAME=VALUE',
                        help='(28/12) an environment variable for PCSX2 (the fork\'s bench switches, e.g. '
                             'PCSX2_BENCH_IOP_PC=219-229: the IOP\'s pc in the event log over those vsyncs)')
    parser.add_argument('--pcsx2-set', action='append', metavar='SECTION/KEY=VALUE',
                        help="one of PCSX2's settings for this run only (PCSX2.ini; put back after), e.g. "
                             "EmuCore/CPU/VU0.Roundmode=0")
    parser.add_argument('--state-file', default=None,
                        help='(31/12) the state.txt to use (a new game\'s, made by --autostate from nothing) instead of '
                             'games/<game>/state.txt')
    parser.add_argument('--autostate-at', default=None,
                        help='(31/12) the --autostate windows, fractions of the follow (default 0.4,0.8,0.97)')
    parser.add_argument('--autostate', action='store_true',
                        help="(31/12, rule 26) the follow also finds state.txt's time words (a pass with the game's "
                             'memory on consecutive frames)')
    parser.add_argument('--own-seed', action='store_true',
                        help="(31/12) the port keeps its own seed (by default it is given the recording's: PCSX2's when "
                             'the recording was made in PCSX2)')
    parser.add_argument('--trial', action='store_true',
                        help="(31/12, A949-A954: trials of a rule rewrote boot_clock.txt and boot_phase.txt) a trial: "
                             'the measured files (boot clock, boot phase) read, never written')
    parser.add_argument('--port-env', action='append', default=[], metavar='KEY=VALUE',
                        help='an environment variable for the port\'s passes (port.py --env)')
    parser.add_argument('--no-cache', action='store_true',
                        help='the port\'s passes made again, not taken from runs/<game>/port_cache.json')
    parser.add_argument('--pcsx2-determinism', type=int, default=0, metavar='VSYNC',
                        help="(02/01/2027, rule 4) PCSX2's EE memory at VSYNC from the reference's state before it, the "
                             "one before that and the boot, compared word by word")
    parser.add_argument('--determinism-starts', default='', metavar='LIST',
                        help="with --pcsx2-determinism: the starts, comma-separated (a state's vsync, boot, boot+obs); "
                             "one named twice runs twice")
    parser.add_argument('--determinism-watch', default='', metavar='ADDRS',
                        help="with --pcsx2-determinism: EE words (hex, comma-separated) watched in each run, their writes "
                             "near VSYNC said")
    parser.add_argument('--determinism-roundtrip', action='store_true',
                        help="with --pcsx2-determinism and a start S@H!: the state saved at H loaded again at once and "
                             "saved again, the two compared member by member (what a load changes)")
    parser.add_argument('--disk', action='store_true',
                        help="(02/01/2027) the disk's free space and the biggest runs folders (disk.py), nothing else; NAME ignored")
    parser.add_argument('--no-window-cache', action='store_true',
                        help="(02/01/2027) PCSX2's windows played again, not given back from runs/<game>/window_cache "
                             "(their pass kept again): to time them, or to save their close states (M5)")
    parser.add_argument('--field-per-frame', action='store_true',
                        help='the port\'s frames never more than one field (port.py --field-per-frame; 14/12: the port '
                             'counted 2 fields at the match\'s load, PCSX2 one, the game\'s time a field apart)')
    parser.add_argument('--mtvu', action='store_true',
                        help="PCSX2's VU1 thread (MTVU) on (26/12: off by default, its state not in saved states)")
    parser.add_argument('--fast', type=int, default=0, metavar='N',
                        help="the fast mode (C6): from a checkpoint, PCSX2 runs on its own, paused every N of its "
                             "frames (under 57) for a comparison with the port's memory; nothing given")
    parser.add_argument('--state-search', action='store_true',
                        help="(30/12) the follow's IOP and sound memory apart at PCSX2's states: the first vsync apart "
                             "narrowed (every 100 vsyncs, then each)")
    parser.add_argument('--trace-memory', action='store_true',
                        help="(bench, a test of the tracing) the follow's tracing by the memories even where the frames "
                             "and fields are apart")
    parser.add_argument('--trace-from-boot', action='store_true',
                        help="(bench) the follow's tracing: the port's window from its boot, not from the follow's states")
    parser.add_argument('--follow-from', type=int, default=0, metavar='VSYNC',
                        help="(31/12, Harry: tests near a known difference) --port-follow from the port's own state kept "
                             "by an earlier follow of the same build, script and settings, the newest before this PCSX2 "
                             "vsync; the first such follow runs from the boot and keeps one")
    parser.add_argument('--until', type=int, default=0, metavar='FRAME',
                        help="PCSX2 stopped after the port's frame FRAME, the comparison made up to there: a test on one "
                             "question in minutes, not the whole recording (0, the default: to the end)")
    parser.add_argument('--dumps', help="FRAME[,...]: PCSX2's whole memory at these port frames (run/ram/pcsx2_at_F.bin) "
                                        "and the port's at the end of the frame before (run 2's ram/ram_<F-1>.bin)")
    parser.add_argument('--resume-at', type=int, metavar='F',
                        help="PCSX2 started from the last checkpoint at or before the port's frame F (made by an earlier "
                             "run with the same program and options), not from the boot")
    parser.add_argument('--auto-resume', action='store_true',
                        help='C1 bis: from the last checkpoint before the last run\'s first divergence; a whole run '
                             f'from the boot once in {FULL_EVERY}')
    parser.add_argument('--save-elf', action='store_true', help="only write the disc's executable to results/<game>/")
    parser.add_argument('--retime', metavar='NEW',
                        help="only make the record NEW: NAME's presses moved to the port's pace under --port-env / "
                             "--field-per-frame (retime.py), no comparison")
    parser.add_argument('--retime-menu-ready', action='store_true',
                        help="with --retime: each press on its menu's logic (retime.py --menu-ready)")
    parser.add_argument('--retime-from-env', action='append', default=[], metavar='KEY=VALUE',
                        help="with --retime-menu-ready: the port's variables the record was made with")
    bench_game.add_argument(parser)
    parser.add_argument('--padread', action='store_true', help="state.txt's padread line used even commented out")
    parser.add_argument('--fast-settle', action='store_true',
                        help='--fast: one frame advance after each pause (a frame\'s end, not within one)')
    parser.add_argument('--fast-by-clock', action='store_true',
                        help='--fast: the port\'s frame of each check found by the match\'s clock, not the frame word')
    parser.add_argument('--chain-origin', metavar='ADDR@FRAME',
                        help='(set by the bench) the word and frame a cause chain started from')
    parser.add_argument('--store-regs', metavar='ADDR@FRAME:FN-END',
                        help='(21/12) the float registers at each store of a word around the port\'s frame FRAME, '
                             'PCSX2\'s (its trace of FN-END) and the port\'s (PS2X_WRITE_WATCH_REGS), the first store '
                             'apart named with its registers apart')
    parser.add_argument('--spr-writes', metavar='ADDR@FRAME',
                        help='(21/12) a scratchpad word written on both sides during the port\'s frame FRAME: its '
                             'stores in order, PCSX2\'s and the port\'s, set side by side; the first one apart named')
    parser.add_argument('--cause-history', metavar='ADDR@FRAME',
                        help='(23/12) the word in both memories every 30 frames from the start to FRAME: the first '
                             'memory it is apart in, its cause then looked for there (--cause)')
    parser.add_argument('--cause-when', metavar='ADDR@FRAME',
                        help='(23/12) a word apart by a timing (set on one side, or a neighbour frame\'s value): the '
                             'frame the port wrote its value and the vsync PCSX2 wrote the same value, the shift '
                             'between them, and the port\'s writer then followed (the words it read apart)')
    parser.add_argument('--spr-value', metavar='PCSX2:PORT',
                        help='(23/12) with --spr-writes: the word\'s values the reader loaded (hex), PCSX2\'s and the '
                             'port\'s: on each side the store that left that value is the one set beside the other')
    parser.add_argument('--cause', metavar='ADDR@FRAME',
                        help="the automatic tracing of a difference's cause: from the word ADDR (hex) apart at the port's "
                             "frame FRAME, back from writer to the inputs it read already apart, to where it began")
    parser.add_argument('--cause-no-auto', action='store_true',
                        help='--cause: not going on by itself to an earlier window when the cause is older')
    parser.add_argument('--cause-window', type=int, default=30, metavar='N',
                        help='--cause: the frames before FRAME dumped on both sides (default 30)')
    parser.add_argument('--cause-depth', type=int, default=0, metavar='N',
                        help='--cause: the steps back at most (0, the default: no limit, back to the origin; 21/12, '
                             'Harry: N steps, whatever N)')
    parser.add_argument('--tolerant', action='store_true',
                        help='the old tolerances (floats close, timers and load flags given, words noted): only to '
                             'compare with an old run; the default has none')
    parser.add_argument('--float-drift', type=float, default=None, metavar='REL',
                        help="floats of one sign at most REL apart (relative, e.g. 0.01) left out of the comparison as "
                             "drift, counted in the report: the differences left are the game's logic")
    parser.add_argument('--random-give-always', action='store_true',
                        help="(before 25/12) the port's random state written into PCSX2 at every give, not at the first only")
    parser.add_argument('--no-random-give', action='store_true',
                        help="(audit, 24/12) the port's random state and drawn opponent not written into PCSX2, only "
                             "the words apart counted: does the random state go apart by itself?")
    parser.add_argument('--random-give-start', action='store_true',
                        help="(before 26/12, not to be used: Harry) the port's random state written into PCSX2 at the "
                             "first press; by default nothing is given, the console's clock the same on both sides "
                             "from the boot instead (state.txt: the recording's seed, seed lines)")
    parser.add_argument('--no-keep-going', dest='keep_going', action='store_false',
                        help='stop at the first difference (by default: noted, the port\'s values given, the run goes on)')
    parser.add_argument('--pcsx2-version', metavar='SHA',
                        help="the bench PCSX2 of that release (a tag, or an old bench-pine commit), for this test only, not the pinned one (pcsx2_version.txt)")
    parser.add_argument('--cause-twin', metavar='ADDR',
                        help="--cause: PCSX2's own address of the word (its heap laid out otherwise; given by the step "
                             "before)")
    parser.add_argument('--pcsx2-trace-frames', type=int, metavar='N',
                        help="with --pcsx2-trace: PCSX2's frames logged (6 by default)")
    parser.add_argument('--pcsx2-trace', metavar='FN[-END]@FRAME',
                        help="with --bench-pcsx2: the instructions of FN (to END, else 4 KB) in PCSX2 around the port's "
                             "FRAME, each float operation set beside the same rounded to nearest and toward zero")
    parser.add_argument('--pcsx2-watch-read', metavar='ADDR:SIZE[:PCLO-PCHI]',
                        help="with --bench-pcsx2: a range's loads in PCSX2 logged (only from pcs in the range if given)")
    parser.add_argument('--pcsx2-watch', metavar='ADDR:SIZE[:PCLO-PCHI]',
                        help="with --bench-pcsx2: a range's stores in PCSX2 logged (only from pcs in the range if given)")
    parser.add_argument('--port-state-check', metavar='F',
                        help="with --port-follow: a state of the port made at frame F, the pass resumed from it compared "
                             "with the pass from the boot (the EE's memory 30 and 120 frames on)")
    parser.add_argument('--follow-run-on', action='store_true',
                        help="with --port-follow: the port runs its frames to the end, not stopped at the first difference")
    parser.add_argument('--port-full', action='store_true',
                        help="the port's passes played from the boot even with --resume-at (not from its state)")
    parser.add_argument('--bench-pcsx2', action='store_true',
                        help="the bench's own PCSX2 (pcsx2/pcsx2-bench.AppImage, fetch_pcsx2.py) instead of the stock one")
    parser.add_argument('--cause-recheck', action='store_true',
                        help="(the bench's checks) a --cause-when made again after its history was found incomplete: "
                             "not made again a second time")
    parser.add_argument('--full', action='store_true',
                        help='--auto-resume: this run from the boot (a whole one), its checkpoints the new ones')
    parser.add_argument('--no-defaults', action='store_true',
                        help='without the usual options (DEFAULT_OPTIONS): only the ones given')
    # The usual options (15/12): each run with all of them unless --no-defaults, none forgotten on a command line. In
    # sys.argv as given ones (the checkpoints' key the same as a run that gave them all).
    if '--no-defaults' not in sys.argv:
        for option in DEFAULT_OPTIONS:
            # (a --pcsx2-set by its value: another one given keeps this one; the others by their name)
            # (16/12: a --pcsx2-set of the same setting with another value given: that one, not the default's)
            given_sets = [a.split('=', 1)[0] for a in sys.argv if '=' in a and '/' in a]
            if option[0] == '--pcsx2-set' and option[-1].split('=', 1)[0] in given_sets:
                continue
            if (option[-1] if option[0] == '--pcsx2-set' else option[0]) not in sys.argv:
                sys.argv += list(option)
    # (26/12: every test from A436 on ran with --no-defaults, so without --auto-resume: each one from the boot, 20
    # minutes for 2 of play, the checkpoints written and never used) --auto-resume kept with --no-defaults too
    if '--no-defaults' in sys.argv and '--auto-resume' not in sys.argv and '--full' not in sys.argv:
        sys.argv += ['--auto-resume']
    args = parser.parse_args()
    if getattr(args, 'disk', False):
        import runpy
        runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'disk.py'), run_name='__main__')
        return
    if args.state_file:  # (31/12) this run's state.txt, for its port.py passes too
        os.environ['BENCH_STATE_FILE'] = os.path.abspath(os.path.expanduser(args.state_file))
        # (31/12, a new game's first run: its state made by autostate) the port run to the end, not stopped at the
        # first difference (without a state, the game's draws differ early), so its windows reach the fights
        sf_ = os.environ['BENCH_STATE_FILE']
        if getattr(args, 'autostate', False) and not (os.path.isfile(sf_) and os.path.getsize(sf_) > 0):
            args.follow_run_on = True
    import deps
    deps.check()  # (01/01/2027, Harry) what the bench needs from the system, at each start
    import language
    print(language.for_record(bench_game.load(args.game), args.name, getattr(args, 'language', None),
                              new=bool(getattr(args, 'pcsx2_record', False))), flush=True)
    replay_common.TRIAL = bool(getattr(args, 'trial', False))
    # (31/12, B005-B010: B005, partie20 with another state.txt (newgame5), wrote its boot phase over partie20's, 1315406
    # -> 1878606; B008 then started from it and wrote 406094, and partie20 went apart at vsync 3355 instead of the same
    # over 22252 values) the boot's measures (boot_phase.txt, boot_clock.txt) written only by a pass from the boot with the
    # recording's own state.txt: another state.txt or a resumed pass reads them, never writes them
    if getattr(args, 'state_file', None) or getattr(args, 'follow_from', None):
        replay_common.TRIAL = True
    replay_common.RECORDING = getattr(args, 'name', None)
    # (31/12) the rules in front of every result: printed first in each test's output
    rules_ = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'RULES.txt')
    if os.path.isfile(rules_):
        print(''.join(l for l in open(rules_, encoding='utf-8') if not l.startswith('#')), end='', flush=True)
    # (31/12, A949-A954: trials rewrote the measured files when --trial was forgotten) a rule still on trial
    # (TRIAL_RULES: off in the engine, not in PS2X_PCSX2_LIKE) given with --port-env makes the run a trial by itself
    if not replay_common.TRIAL and any(e.split('=', 1)[0] in TRIAL_RULES for e in (getattr(args, 'port_env', None) or [])):
        replay_common.TRIAL = True
        print('a rule on trial given: this run is a trial (the measured files not written)', flush=True)
    # (29/12) the installed game checked once against the branches' last commits (built again when behind, the run
    # refused when it stays behind), and not again by each port run: every run of this comparison on the same build
    # (29/12) PCSX2's own runs (its reference, a recording) need no port build
    if not os.environ.get('BENCH_BUILD_CHECKED') and '--pcsx2-reference' not in sys.argv and \
            '--pcsx2-record' not in sys.argv:
        check = subprocess.run([sys.executable, os.path.join(HERE, 'port.py'), '--check-build']
                               + (['--game', args.game] if getattr(args, 'game', None) else []))
        if check.returncode != 0:
            raise SystemExit('build check failed: no comparison')
        os.environ['BENCH_BUILD_CHECKED'] = '1'
    for kv in getattr(args, 'pcsx2_env', None) or []:  # (28/12) inherited by PCSX2, started from this process
        k, _, v = kv.partition('=')
        os.environ[k] = v
    # (26/12, Harry: the random state copied at START, "une idée à la con") nothing given by default: the same clock
    # on both sides from the boot: the recording's seed given to PCSX2 at its making (state.txt seed lines)
    if getattr(args, 'pcsx2_trace', None) and getattr(args, 'until', None):
        # (28/12, A646/A647: a trace of 60 frames cut at the run's end, --until 30: the window asked never reached) the
        # run made long enough for the trace's window (PCSX2 may be some frames behind the port's moments: a margin)
        try:
            t_at = int(args.pcsx2_trace.rpartition('@')[2])
            t_need = t_at + int(getattr(args, 'pcsx2_trace_frames', None) or 6) + 10
            if int(args.until) < t_need:
                print(f'--pcsx2-trace: --until {args.until} raised to {t_need}, the trace\'s window within the run',
                      flush=True)
                args.until = t_need
        except ValueError:
            pass
    if getattr(args, 'cause_when', None) and not getattr(args, 'full', False):
        # (28/12, A631/A633: "PCSX2 never stored 0x1d", the run resumed from a checkpoint at 3527, the store at 694 made
        # before it: in the state loaded, not in the watch's log) a word's whole history wanted: PCSX2 from the boot
        args.full = True
        lines_note = '--cause-when: PCSX2 from the boot (--full), the word\'s stores before a checkpoint seen too'
        print(lines_note, flush=True)
    if getattr(args, 'full', False):
        # (26/12, A551-A552) --full is --auto-resume's whole run: its outcome kept (auto.json), or the next test, not
        # knowing a whole run was made, made another whole one
        args.auto_resume = True
    if not args.random_give_start and not args.random_give_always:
        args.no_random_give = True
    if getattr(args, 'cause', None) and not getattr(args, 'chain_origin', None):
        # (21/12) the word a chain started from, carried by every step it queues (sys.argv is their base)
        args.chain_origin = args.cause
        args._cause_by_hand = True  # a chain's first step (its later steps carry --chain-origin)
        sys.argv += ['--chain-origin', args.cause]
    if getattr(args, 'pcsx2_trace', None) and '@' in args.pcsx2_trace:
        # (21/12, 0-cause-trace-102fd0-1376-again: armed at the moment of 1343 for 1376, PCSX2's frames counted ahead
        # across 33 frames, nothing logged) moments at every frame around the trace's frame: armed just before it
        try:
            _tf = int(args.pcsx2_trace.partition('@')[2])
            args.dumps = ','.join(x for x in [args.dumps or '', ','.join(str(_tf + k) for k in range(-3, 4))] if x)
        except ValueError:
            pass
    if getattr(args, 'store_regs', None):
        _a, _, _rest = args.store_regs.partition('@')
        _f, _, _r = _rest.partition(':')
        args.pcsx2_trace = f'{_r}@{_f}'
        args.dumps = ','.join(x for x in [args.dumps or '', ','.join(str(int(_f) + k) for k in range(-3, 4))] if x)
        if not args.until or args.until < int(_f) + 4:
            args.until = int(_f) + 4
    if getattr(args, 'cause_history', None):
        _a, _, _f = args.cause_history.partition('@')
        args._history_frames = list(range(60, int(_f) + 1, 30)) + [int(_f)]
        args.dumps = ','.join(str(x) for x in args._history_frames)
        args.until = int(_f) + 1
        args.keep_going = False
    if getattr(args, 'cause_when', None):
        # (23/12) the word's stores in PCSX2 over the whole run (its write watch), its memory at the frame
        _a, _, _f = args.cause_when.partition('@')
        args.pcsx2_watch = f'{int(_a, 16) & ~3:x}:4'
        args.dumps = ','.join(x for x in [args.dumps or '', _f] if x)
        if not args.until or args.until < int(_f) + 1:
            args.until = int(_f) + 1
    if getattr(args, 'spr_writes', None):
        # (21/12, 0x4c0b90: copied by DMA from the scratchpad, written there by the VU0's code) the scratchpad word
        # watched on both sides, the frame dumped in PCSX2 (its own frame number), the run up to the frame after it
        _a, _, _f = args.spr_writes.partition('@')
        args.pcsx2_watch = f'{int(_a, 16):x}:4'
        # (21/12, 0-cause-spr-700021a0-1220: the watch on every port pass, each made again over the whole recording,
        # 30 min) the port's watch only in a pass of its own, up to the frame (spr_writes)
        args.dumps = ','.join(x for x in [args.dumps or '', _f] if x)
        if not args.until or args.until < int(_f) + 1:
            args.until = int(_f) + 1
    if getattr(args, 'cause', None):
        # (20/12, A025a: the cause of 0x4ba0d8 at 1424 not apart: 0x4d9910 apart at 1419 had been given from the port,
        # PCSX2's memory then the port's, its dumps of the window too) a cause run gives no difference from the port:
        # the first one stops it and becomes the difference traced (queue_earlier_cause)
        args.cause_strict = True
        try:
            args._cause_strict_from = int(args.cause.partition('@')[2]) - 4 * args.cause_window
        except ValueError:
            pass
    if getattr(args, 'bench_pcsx2', False):
        # (20/12, Harry: the newest build taken by itself) the fork's newest AppImage fetched when it is a new one
        import fetch_pcsx2
        # (20/12) --pcsx2-version SHA: a test made again with the PCSX2 an older one used (its release bench-<commit>)
        args._pcsx2_line = fetch_pcsx2.update(sha=getattr(args, 'pcsx2_version', None))
        print(args._pcsx2_line, flush=True)
        if not os.path.isfile(probe.BENCH_APPIMAGE):
            raise SystemExit(f"--bench-pcsx2: {probe.BENCH_APPIMAGE} missing (fetch_pcsx2.py)")
        probe.APPIMAGE = probe.BENCH_APPIMAGE
        # (20/12) the bench's PCSX2: its states not compressed (checkpoints saved and loaded faster), no sound sent to
        # the PC (its emulation unchanged, the machine spared)
        probe.SETTINGS.setdefault('EmuCore', {})['SavestateCompressionType'] = '0'
    if getattr(args, 'fast', 0):
        # (18/12, 867/868: 16 of 18 checks the same, 2 a frame off, the poke at 1600 found at 1619) the fast mode's
        # settings by default: the port's frame by the match's clock, one frame advance after each pause
        args.fast_by_clock = args.fast_settle = True
    replay_common.FLOAT_DRIFT = args.float_drift
    # (21/12, Harry: the tolerances out, by default) --tolerant only to see an old run's way again
    replay_common.NO_TOLERANCE = not getattr(args, 'tolerant', False)
    replay_common.GAME_RAND = any(e.startswith('PS2X_NO_NATIVE=') and 'libc' in e.split('=', 1)[1].split(',')
                    for e in (getattr(args, 'port_env', None) or []))
    if replay_common.NO_TOLERANCE:
        replay_common.FLOAT_DRIFT = None
    if args.save_elf:  # the disc's executable written to results/<game>/<its name> (to read the game's code)
        game = bench_game.load(args.game)
        name, elf = ps2_disc.boot_elf(os.path.expanduser(game.get('pcsx2', {}).get('iso', '')))
        os.makedirs(game['results'], exist_ok=True)
        target = os.path.join(game['results'], os.path.basename(name))
        with open(target, 'wb') as f:
            f.write(elf)
        print(f'written: {target} ({len(elf)} bytes)')
        return
    if args.retime:  # retime.py's work only (the bench's queue runs replay.py): a new record, no comparison
        import retime
        args.out = args.retime
        if args.retime_menu_ready:
            args.from_env = args.retime_from_env
            retime.retime_menu_ready(args, bench_game.load(args.game))
        else:
            retime.retime(args, bench_game.load(args.game))
        return
    args.dump_frames = [int(x) for x in args.dumps.split(',')] if args.dumps else []
    # (23/12, 0-cause-writer-1c56ac-981: "ram_980.bin missing" twice, deleted by the clean-ups below after the run) the
    # port's memories of the frames asked with --dumps are never deleted
    KEEP_RAM.update(g for d in args.dump_frames for g in (d - 2, d - 1, d))
    args._user_dumps = list(args.dump_frames)  # (19/12) the port's passes take these only, not --cause's window
    if args.cause and getattr(args, 'port_follow', False) and getattr(args, '_cause_by_hand', False):
        # (02/01/2027, B087: --cause with --port-follow only cut the follow before the difference, nothing traced) the
        # follow traces its own first difference (follow_trace): --cause is for the old circuit's passes
        raise SystemExit('--cause is not taken with --port-follow: the follow traces its first difference by itself '
                         '(--trace-memory to trace it by the memories where the frames and fields are apart)')
    if args.cause:
        # --cause ADDR@FRAME: the window's frames dumped on both sides, the run up to FRAME
        c_frame = int(args.cause.partition('@')[2])
        # (21/12, A101/A102: a difference given "after the port's frame 1898" shows in the memory at the start of 1899;
        # the window's dumps stopped at 1898, the word "not apart in this pass at all") one frame more each way
        args.dump_frames = sorted(set(args.dump_frames) | set(range(c_frame - args.cause_window, c_frame + 2)))
        if not args.until or args.until < c_frame + 2:
            args.until = c_frame + 2
    args.resync_frames, args.resync_dir = [], ''
    game = bench_game.load(args.game)
    if getattr(args, 'learned', False) or getattr(args, 'learned_all', False):
        show_learned(game, all_=getattr(args, 'learned_all', False))
        return
    if getattr(args, 'pcsx2_reference', False) or getattr(args, 'pcsx2_record', False) or \
            getattr(args, 'pcsx2_determinism', 0) or \
            getattr(args, 'port_follow', False) or getattr(args, 'follow_records', False) or \
            getattr(args, 'known_causes', False):
        # (29/12, A736-A738: the reference started the user's own PCSX2, which has none of the bench's calls: every
        # one refused) PCSX2's own runs always on the bench's PCSX2, its newest build fetched first (A751: the reference
        # kept from the build before, the new events never asked)
        if not getattr(args, 'bench_pcsx2', False):
            import fetch_pcsx2
            try:
                print(fetch_pcsx2.update(sha=getattr(args, 'pcsx2_version', None)), flush=True)
            except Exception as e:  # noqa: BLE001
                print(f'the bench\'s PCSX2 not fetched ({e}): the one already in the bench used', flush=True)
        if not os.path.isfile(probe.BENCH_APPIMAGE):
            raise SystemExit(f"{probe.BENCH_APPIMAGE} missing (fetch_pcsx2.py)")
        probe.APPIMAGE = probe.BENCH_APPIMAGE
    if getattr(args, 'pcsx2_reference', False) or getattr(args, 'port_follow', False) or \
            getattr(args, 'follow_records', False) or getattr(args, 'known_causes', False) or \
            getattr(args, 'pcsx2_determinism', 0):
        ref_lines = []
        state_txt = state_file(game)
        args.skips = load_skips(state_txt)
        prune_runs(game['runs'])  # (29/12) the new circuit's runs cleaned as the old ones
        if getattr(args, 'known_causes', False):
            known_causes(args, game, ref_lines)
        elif getattr(args, 'follow_records', False):
            follow_all(args, game, ref_lines)
        elif getattr(args, 'pcsx2_determinism', 0):
            from replay_pcsx2 import pcsx2_determinism
            pcsx2_determinism(args, game, ref_lines)
        elif getattr(args, 'port_follow', False):
            # (02/01/2027, M7) the time of each step said at the end (STEP TIME)
            import replay_steps
            import replay_follow
            t_follow = time.monotonic()
            replay_steps.install(replay_follow, [
                'port_replay_run', 'pcsx2_reference', 'trace_cause', 'follow_trace', 'follow_timing', 'follow_sheets',
                'follow_state_compare', 'state_search', 'compare_seeds', 'auto_state', 'auto_time_words',
                'trace_seed_time', 'compare_random_states', 'compare_activity', 'compare_disc_files',
                'compare_disc_reads', 'compare_disc_sectors', 'compare_extra_words', 'compare_journal',
                'compare_rpc_calls', 'compare_sif_packets', 'compare_sound', 'compare_sound_presence',
                'learn_from_follow', 'picture_apart', 'port_state_check', 'measured_file', 'iop_timing_env',
                'follow_steps', 'follow_moments', 'compare_state_dumps', 'window_beyond_first'])
            import replay_cause
            replay_steps.install(replay_cause, ['port_replay_run', 'pcsx2_reference'])
            port_follow(args, game, ref_lines)
            ref_lines.extend(replay_steps.lines(time.monotonic() - t_follow))
        else:
            pcsx2_reference(args, game, ref_lines)
        print('\n'.join(ref_lines), flush=True)
        # (02/01/2027, M3) the same result for a program (mcp_bench.py): queue/<test>.json and the test's result.json
        try:
            import bench_result
            test_ = os.environ.get('BENCH_TEST')
            data_ = bench_result.summarize(ref_lines, test=test_, recording=args.name, argv=sys.argv[1:],
                                           started=started_)
            folder_ = os.path.join(game['runs'], 'follow', args.name, test_) if test_ else None
            bench_result.write(data_, os.path.join(HERE, 'queue', test_ + '.json') if test_ else None,
                               os.path.join(folder_, 'result.json') if folder_ and os.path.isdir(folder_) else None)
        except Exception as e:  # noqa: BLE001
            print(f'RESULT JSON: not written ({e})', flush=True)
        return
    if getattr(args, 'pcsx2_record', False):
        # (29/12) a recording made in PCSX2: nothing of the port run, the comparisons' PCSX2 settings only
        state_txt = state_file(game)
        args.skips = load_skips(state_txt)
        args.pcsx2_record = args.name
        rec_lines = []
        pcsx2_record_run(args, game, rec_lines)
        print('\n'.join(rec_lines), flush=True)
        return
    # (31/12, with Harry) the frame-by-frame replay (PCSX2 stepped and given the port's state at each press: state.txt's
    # check, padtable, resync, phasestate, observe... lines) removed: the follow (--port-follow) replaced it
    raise SystemExit('the frame-by-frame replay was removed (31/12): use --port-follow, --pcsx2-reference or '
                     '--pcsx2-record')

if __name__ == '__main__':
    # --profile (17/12: a whole fight about 50 min, 1 to 2 PCSX2 frames a second): where the time goes, the 30 most
    # costly functions (their own time and with what they call) printed at the end
    if '--profile' in sys.argv:
        sys.argv.remove('--profile')
        import cProfile
        import pstats
        profiler = cProfile.Profile()
        try:
            profiler.runcall(main)
        finally:
            for order in ('cumulative', 'tottime'):
                print(f'\nPROFILE by {order}:')
                pstats.Stats(profiler, stream=sys.stdout).sort_stats(order).print_stats(30)
    else:
        main()

"""The bench's replay.py, in parts (M2d, 02/01/2027): the port's passes: its build stamp, its states, the resumed passes and their runs."""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
import replay_common  # noqa: E402
from replay_common import (  # noqa: E402,F401
    HERE, PORT_CACHE_LOCK, PORT_RESUME_PASSES, PORT_STATE_CHECK, PORT_STATE_CHECK_V, PORT_STATE_NAME, PORT_STATE_STEP,
    PORT_UNTIL_STEP, TRANSIENT, WATCH_ENVS, _re_match, load_state, note_seed, state_file)
import bench_game  # noqa: E402


def ranges_by_frame(run):
    """{frame: {address: bytes}} of the blocks a port run's log has ("[bench] frame N range 0xADDRESS <hex>")."""
    out = {}
    log = os.path.join(run, 'port.log')
    if os.path.isfile(log):
        for line in open(log, encoding='utf-8', errors='replace'):
            m = _re_match(r'\[bench\] frame (\d+) range 0x([0-9a-f]+) ([0-9a-f]*)', line)
            if m:
                out.setdefault(int(m.group(1)), {})[int(m.group(2), 16)] = bytes.fromhex(m.group(3))
    return out


def load_record(folder):
    """(presses [(frame, button, held)], screens [(frame, scene)]) of a record's folder."""
    text = open(os.path.join(folder, 'pad_script.txt'), encoding='utf-8').read()
    presses = []
    for item in re.split(r'[,\s]+', text):
        m = re.fullmatch(r'(\d+):([A-Z0-9]+)/(\d+)', item.strip())
        if m:
            presses.append((int(m.group(1)), m.group(2), int(m.group(3))))
    screens = []
    for line in open(os.path.join(folder, 'screens.txt'), encoding='utf-8'):
        m = _re_match(r'frame (\d+) scene 0x([0-9a-f]+)', line)
        if m:
            screens.append((int(m.group(1)), int(m.group(2), 16)))
    return sorted(presses), screens


def anchors_of(screens):
    """The screens a moment is counted from: the passing ones (TRANSIENT frames or fewer) left out, the same one twice in
    a row merged (port.py's follow_plan does the same)."""
    out = []
    for i, (frame, scene) in enumerate(screens):
        if i + 1 < len(screens) and screens[i + 1][0] - frame <= TRANSIENT:
            continue
        if out and out[-1][1] == scene:
            continue
        out.append((frame, scene))
    return out


def locate(anchors, frame, strict=False):
    """(the anchor's index, frames since it) of a port frame. strict: a moment on the very frame a screen begins counts
    in the screen before (a press on that frame is what changed the screen: 12/12, CROSS at the title's first frame;
    counted in the title, PCSX2 waited for the title, which only that press brings: it never came)."""
    k = max((n for n, (f, _) in enumerate(anchors) if (f < frame if strict else f <= frame)), default=0)
    return k, frame - anchors[k][0]


def port_build_stamp(game):
    """The port's program as installed (path, size, time): a pass of the port is kept while it does not change."""
    try:
        import port as port_mod
        program = game['port']['program']

        # the program itself, beside what Lutris starts (15/12: Lutris's game.exe is a launcher, the same file at each
        # build: the passes of an older program were kept)
        # (15/12: the bench's own build, [port] folder, not Lutris's: game_folder; the player's program was hashed and
        # passes of an older bench build were kept)
        exe = os.path.join(port_mod.bench_paths(game)[1], program)
        # Its content's hash (14/12: a new build with the same size and an install keeping the time had reused a pass
        # made by the program before it).
        digest = hashlib.sha1()
        with open(exe, 'rb') as fh:
            for chunk in iter(lambda: fh.read(1 << 22), b''):
                digest.update(chunk)
        return f'{exe}:{digest.hexdigest()}'
    except Exception:
        return None


def state_lines(game):
    """games/<game>/state.txt's lines that are not comments, for the port's cache key."""
    try:
        path = state_file(game)
        return [l.strip() for l in open(path, encoding='utf-8') if l.strip() and not l.lstrip().startswith('#')]
    except OSError:
        return []


def port_resume_plan(args, game, script_path, name):
    """(20/12, Harry: the port's passes no longer played from the boot for a test of a few hundred frames) a record's
    main passes (runs 1, 2, 3, 3b, 3c, 5) started from a state of the port before --resume-at: (state file, card folder,
    its frame), or None (no --resume-at, --port-full, a state that does not give the full pass's memory). Each state is
    made once (a pass to it) and checked once: a pass resumed from it must have, PORT_STATE_CHECK frames on, the same
    memory to the byte as the pass played from the boot; otherwise it is never used (the passes stay whole)."""
    import hashlib
    # (20/12, Harry: the cause tracing's own passes too) its watch and trace passes (-cause-*) from the same states
    if (getattr(args, 'port_full', False) or not getattr(args, 'resume_at', None) or getattr(args, 'no_cache', False)
            or not name.startswith(f'replay-{args.name}')
            or not (name.endswith(PORT_RESUME_PASSES) or '-cause-' in name or name.endswith('-events'))):
        return None
    at = (args.resume_at - 60) // PORT_STATE_STEP * PORT_STATE_STEP
    if at < PORT_STATE_STEP:
        return None
    stamp = port_build_stamp(game)
    if stamp is None:
        return None
    key = hashlib.sha1(json.dumps([stamp, open(script_path, 'rb').read().hex(),
                                   [a for a, _ in getattr(args, 'skips', None) or []],
                                   bool(getattr(args, 'field_per_frame', False)),
                                   sorted(e for e in (getattr(args, 'port_env', None) or [])
                                          if not e.startswith(WATCH_ENVS)), state_lines(game)]).encode()
                       ).hexdigest()[:12]
    folder = os.path.join(game['runs'], 'port_states', f'{key}_{at}')
    meta_path = os.path.join(folder, 'check.json')
    with PORT_CACHE_LOCK:
        try:
            meta = json.load(open(meta_path))
        except (OSError, ValueError):
            meta = None
        if meta is not None and 'screens' not in meta:
            meta = None  # (20/12, 99962) made before the screens were kept: made again once
        if meta is not None and meta.get('v') != PORT_STATE_CHECK_V:
            meta = None  # checked by an older rule: checked again
        if meta is None:
            os.makedirs(folder, exist_ok=True)
            # (20/12, A018/A020, Harry: a state as complete as a rollback's) checked at 30 frames and again 500 frames
            # on (0x4bc124 the same at 1030 from the state at 1000, apart at 1291)
            checks = [at + PORT_STATE_CHECK, at + PORT_STATE_STEP]
            check = checks[-1]
            print(f'  (the port\'s state at {at}: made once, then checked)', flush=True)
            sname = f'replay-{args.name}-state{at}'
            full_run, full_screens = port_replay_run(args, game, script_path, check + 2, [], sname, ram=checks,
                                                     save_state_at=at)
            made = os.path.join(game['runs'], 'states', f'{sname}_{at}.bin')
            ok, why = False, ''
            if os.path.isfile(made):
                shutil.move(made, os.path.join(folder, 'state.bin'))
                if os.path.isdir(os.path.join(full_run, 'cards')):
                    shutil.copytree(os.path.join(full_run, 'cards'), os.path.join(folder, 'cards'), dirs_exist_ok=True)
                card = os.path.join(folder, 'cards') if os.path.isdir(os.path.join(folder, 'cards')) else None
                res_run, _ = port_replay_run(args, game, script_path, check + 2, [], sname + '-check', ram=checks,
                                             load_state=os.path.join(folder, 'state.bin'), card=card)
                ok = True
                for c in checks:
                    try:
                        a = open(os.path.join(full_run, 'ram', f'ram_{c}.bin'), 'rb').read()
                        b = open(os.path.join(res_run, 'ram', f'ram_{c}.bin'), 'rb').read()
                        apart = [i for i in range(0, min(len(a), len(b)), 4) if a[i:i + 4] != b[i:i + 4]]
                        if len(a) != len(b) or apart:
                            ok = False
                            why = (f'{len(apart)} word(s) apart at {c}, first ' + ', '.join(
                                f'0x{i:x} (full {a[i:i + 4][::-1].hex()}, resumed {b[i:i + 4][::-1].hex()})'
                                for i in apart[:4]))
                            break
                    except OSError as e:
                        ok, why = False, f'a memory missing ({e})'
                        break
                for r in (full_run, res_run):
                    shutil.rmtree(r, ignore_errors=True)
            else:
                why = 'no state written'
                shutil.rmtree(full_run, ignore_errors=True)
            # (20/12, 99962: the resumed passes told no screen before the state, the match's screen entered before it
            # never seen: its clock watched at 0 frames, its sync test and comparisons empty) the screens of the pass
            # from the boot up to the state, given back with every resumed pass
            meta = {'v': PORT_STATE_CHECK_V, 'ok': ok, 'why': why, 'at': at, 'screens': [list(x) for x in full_screens if x[0] <= at]}
            with open(meta_path, 'w') as fh:
                json.dump(meta, fh)
            print(f'  (the port\'s state at {at}: ' + ('the same memory as the full pass, used)' if ok else
                  f'not the full pass\'s memory ({why}): the passes stay whole)'), flush=True)
    if not meta.get('ok'):
        return None
    try:
        os.utime(folder)  # used: kept by prune_runs
    except OSError:
        pass
    card = os.path.join(folder, 'cards')
    return os.path.join(folder, 'state.bin'), (card if os.path.isdir(card) else None), at, \
        [tuple(x) for x in meta['screens']]


def port_replay(args, game, script_path, frames, shots, name, ram=(), watch=(), watch_frames=(), accept=None):
    """port_replay_run, a pass kept (runs/<game>/port_cache.json) while the port's program, the recording and the
    pass's options are the same: the port gives the same pass each time (its memory the same to the byte), its
    pictures but now and then another frame's (all passes then kept as they were made). --no-cache: made again."""
    import hashlib
    import json
    plan = None
    try:
        plan = port_resume_plan(args, game, script_path, name)
    except (OSError, SystemExit) as e:
        print(f'  (the port\'s state not made: {e}; the pass whole)', flush=True)
    resumed = {}
    if getattr(args, 'until', None):
        # (26/12) rounded up to a step of PORT_UNTIL_STEP frames: tests stopping a few frames apart (1617, 1620)
        # share the port's passes instead of each making its own; a pass from the boot too (A531: partie9's first
        # pass played its 21709 frames, 13 minutes, for a test up to 3400)
        frames = min(frames, -(-(int(args.until) + 100) // PORT_UNTIL_STEP) * PORT_UNTIL_STEP)
    if plan:
        # (20/12) the pass from the state before --resume-at, up to just past --until: what it would have given
        # before the state is not asked (nothing of the test reads it: PCSX2 starts at --resume-at too)
        state_file, card, at, before_screens = plan
        args._port_plan_at = at if getattr(args, '_port_plan_at', None) is None else min(args._port_plan_at, at)
        shots = [f for f in shots if f > at]
        ram = [f for f in ram if f > at]
        watch_frames = [(max(a, at + 1), b) for a, b in watch_frames if b > at]
        resumed = {'load_state': state_file, 'card': card}
        print(f'  (from the port\'s state at {at}, up to {frames})', flush=True)
    stamp = None if getattr(args, 'no_cache', False) else port_build_stamp(game)
    if stamp is None:
        r, sc = port_replay_run(args, game, script_path, frames, shots, name, ram, watch, watch_frames, **resumed)
        return r, ([tuple(x) for x in plan[3]] if plan else []) + sc
    key = hashlib.sha1(json.dumps([stamp, [plan[2], 'screens-before'] if plan else None, open(script_path, 'rb').read().hex(), frames, sorted(shots), name,
                                   sorted(set(ram)), [list(w) for w in watch], [list(w) for w in watch_frames],
                                   [a for a, _ in getattr(args, 'skips', None) or []],
                                   bool(getattr(args, 'field_per_frame', False)),
                                   sorted(getattr(args, 'port_env', None) or []),
                                   # (17/12, test 685: blocks added to state.txt, the pass kept from before them, their
                                   # memory never recorded, nothing compared and nothing said) the state's lines
                                   state_lines(game)]).encode()).hexdigest()
    cache_path = os.path.join(game['runs'], 'port_cache.json')
    try:
        cache = json.load(open(cache_path))
    except (OSError, ValueError):
        cache = {}
    hit = cache.get(key)
    # (28/12, Harry: the tests long again) a pass made further (a later --until) with the same program, recording and
    # options serves a shorter test: its first frames are the same pass (the port is deterministic). Found by the
    # key made without the frames and shots, the pass's own frames at least these, its shots all those asked.
    base = hashlib.sha1(json.dumps([stamp, [plan[2], 'screens-before'] if plan else None, open(script_path, 'rb').read().hex(), name,
                                    sorted(set(ram)), [list(w) for w in watch], [list(w) for w in watch_frames],
                                    [a for a, _ in getattr(args, 'skips', None) or []],
                                    bool(getattr(args, 'field_per_frame', False)),
                                    sorted(getattr(args, 'port_env', None) or []), state_lines(game)]).encode()).hexdigest()
    if not hit:
        longer = [h for h in cache.values() if h.get('base') == base and h.get('frames', 0) >= frames
                  and set(shots) <= set(h.get('shots', [])) and os.path.isdir(h['run'])]
        if longer:
            hit = dict(min(longer, key=lambda h: h['frames']))
            hit['screens'] = [x for x in hit['screens'] if x[0] <= frames]
    # a pass whose memories the replay used and removed (run 2's, to spare the disk) is made again
    # (18/12, C5) or kept with what the replay drew from those memories (accept: run 2's derived.pkl.gz)
    if hit and os.path.isdir(hit['run']) and (all(os.path.isfile(os.path.join(hit['run'], 'ram', f'ram_{f}.bin'))
                                                  for f in set(ram)) or (accept is not None and accept(hit['run']))):
        print(f'  (the port\'s pass kept: {hit["run"]})', flush=True)
        if not plan:
            note_seed(args, hit['run'])
        return hit['run'], ([tuple(x) for x in plan[3]] if plan else []) + [tuple(x) for x in hit['screens']]
    run, screens = port_replay_run(args, game, script_path, frames, shots, name, ram, watch, watch_frames, **resumed)
    if not resumed.get('load_state'):
        note_seed(args, run)
    before = [tuple(x) for x in plan[3]] if plan else []
    if '-cause-' in name or name.endswith('-analysis'):
        # (20/12, 996: the record's passes made again each test) a trace's one-time passes kept out of the cache:
        # its CACHE_KEEP places hold the passes every test of a record asks again (runs 1, 2, 3, 3b, 5), not
        # those that pushed them out
        return run, before + screens
    with PORT_CACHE_LOCK:  # (20/12) passes made side by side: the cache read again and written one at a time
        try:
            cache = json.load(open(cache_path))
        except (OSError, ValueError):
            cache = {}
        cache[key] = {'run': run, 'screens': [list(x) for x in screens], 'base': base, 'frames': frames,
                      'shots': sorted(shots)}
        with open(cache_path, 'w') as fh:
            json.dump(cache, fh)
    return run, before + screens


def bench_iop_env(game, items):
    """(29/12, the bench's IOP: PS2X_BENCH_IOP) the IOP's memory card: the same card PCSX2 is given (its Mcd001.ps2,
    built from the game's card saves), written afresh before each pass and named to the port (PS2X_BENCH_IOP_CARD)."""
    if not any(str(i).startswith('PS2X_BENCH_IOP=') for i in items):
        return []
    memcard = bench_game.memcard()
    folder = os.path.join(game['runs'], 'bench_iop')
    os.makedirs(folder, exist_ok=True)
    # one card a pass (the queue's passes run side by side; the game writes to its card)
    for old in os.listdir(folder):
        try:
            if time.time() - os.path.getmtime(os.path.join(folder, old)) > 6 * 3600:
                os.remove(os.path.join(folder, old))
        except OSError:
            pass
    path = os.path.join(folder, f'Mcd001-{os.getpid()}-{int(time.time() * 1000)}.ps2')
    with open(path, 'wb') as f:
        f.write(memcard.build_card(bench_game.card_saves(game['card'], memcard)))
    return ['PS2X_BENCH_IOP_CARD=Z:' + os.path.abspath(path).replace('/', '\\')]

def port_replay_run(args, game, script_path, frames, shots, name, ram=(), watch=(), watch_frames=(), load_state=None,
                    card=None, save_state_at=None, extra_env=(), state_before=None):
    """One pass of the port. state_before=F (01/01/2027, M2c point 4: a cause search's pass looking only at frame F and
    after): in a follow, from the follow's latest state before F, as the cause's own passes already are; from the boot
    when there is none."""
    if load_state is None and state_before and getattr(args, '_follow_folder', None):
        load_state = follow_state_before(args, args._follow_folder, state_before, [], 'PASS')
        if load_state:
            print(f'{name}: from the follow\'s state {os.path.basename(load_state)}', flush=True)
    command = [sys.executable, os.path.join(HERE, 'port.py'), '--frames', str(frames), '--name', name,
               '--pad-script', script_path, '--shots', ','.join(str(f) for f in shots), '--game', game['path']]
    if not replay_common.GAME_RAND:  # (25/12) the game's own rand (PS2X_NO_NATIVE with libc): its state is in its memory, as PCSX2's
        command.append('--native-rand')
    if load_state is None and '-cause-' in name:
        # (20/12) a cause tracing's pass called on its own (not through port_replay): from the state before --resume-at
        # when every memory it is asked for is after it
        try:
            plan = port_resume_plan(args, game, script_path, name)
        except (OSError, SystemExit):
            plan = None
        if plan and frames > plan[2] + 1 and all(f > plan[2] for f in ram):
            load_state, card = plan[0], plan[1]
            shots = [f for f in shots if f > plan[2]]
            watch_frames = [(max(a, plan[2] + 1), b) for a, b in watch_frames if b > plan[2]]
            command[command.index('--shots') + 1] = ','.join(str(f) for f in shots)
    if load_state is None and '-cause-' in name and getattr(args, '_follow_folder', None):
        # (30/12, the tracing's speed: in a follow, no --resume-at, each pass of the cause's chain from the boot) the
        # follow's latest state before the pass's first frame needed (its memories, or the frame it watches)
        need_ = min(ram) if ram else frames - 4
        load_state = follow_state_before(args, args._follow_folder, need_, [], 'CAUSE')
        if load_state:
            print(f'{name}: from the follow\'s state {os.path.basename(load_state)}', flush=True)
    if load_state:
        command += ['--load-state', load_state]
    if card:
        command += ['--card', card]
    if save_state_at:
        command += ['--save-state-at', str(save_state_at)]
    if getattr(args, 'skips', None):
        command += ['--skip', ','.join(f'{a:x}' for a, _ in args.skips)]
    for _, _, function, _ in getattr(args, 'seeds', None) or []:
        command += ['--env', f'PS2X_SEED_LOG={function:x}']
    if getattr(args, 'field_per_frame', False):
        command.append('--field-per-frame')
    for item in list(getattr(args, 'port_env', None) or []) + bench_iop_env(game, getattr(args, 'port_env', None) or []):
        command += ['--env', item]
    for item in extra_env:  # (31/12) a pass's own settings (autostate's other seed)
        command += ['--env', item]
    if getattr(args, '_vblank_limit', None):  # (31/12) a pass of a follow stops at the follow's last vblank too
        command += ['--env', f'PS2X_QUIT_AFTER_VBLANKS={args._vblank_limit}']
    if watch:
        command += ['--watch-ranges', ','.join(f'{a:x}:{n:x}' for a, n in watch)]
        if watch_frames:
            command += ['--watch-frames', ','.join(f'{a}-{b}' for a, b in watch_frames)]
    if ram:
        command += ['--ram', ','.join(str(f) for f in sorted(set(ram)))]
    if args.visible:
        command.append('--visible')
    out = subprocess.run(command, capture_output=True, text=True)
    run = next((line.split('the run:', 1)[1].strip() for line in out.stdout.splitlines() if 'the run:' in line), None)
    if out.returncode != 0 or not run:
        raise SystemExit(f'the port did not run:\n{out.stdout}\n{out.stderr}')
    screens = [(int(m.group(1)), int(m.group(2), 16)) for m in
               (_re_match(r'\s*frame\s+(\d+)\s+scene\s+0x([0-9a-f]+)', l) for l in out.stdout.splitlines()) if m]
    return run, screens


def follow_states(st_dir):
    """(30/12) the follow's states: [(vblank or 0, frame, file name)], oldest first"""
    out = []
    for f in os.listdir(st_dir) if os.path.isdir(st_dir) else []:
        m = PORT_STATE_NAME.match(f)
        if m:
            out.append((int(m.group(2) or 0), int(m.group(1)), f))
    return sorted(out)


def follow_state_before(args, folder, frame, lines, what):
    """(30/12, the tests' speed) the follow's latest state of the port ended before its frame `frame`
    (follow/NAME/port_states/frame_F.bin: the same build, script and settings as the follow), or None (from the boot;
    --trace-from-boot)"""
    st_dir = os.path.join(folder, 'port_states')
    if not os.path.isdir(st_dir) or getattr(args, 'trace_from_boot', False):
        return None
    # (a state is asked at a vblank and taken at the next safe point: its frame may be one more than its name's)
    made_ = [x for x in follow_states(st_dir) if 0 < x[1] < frame - 1]
    if not made_:
        return None
    v_, f_, name_ = made_[-1]
    lines.append(f'{what}: the port\'s pass from the follow\'s state at its frame {f_}' + (f' (vblank {v_})' if v_ else ''))
    return os.path.join(st_dir, name_)

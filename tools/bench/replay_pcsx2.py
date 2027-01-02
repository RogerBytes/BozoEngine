"""The bench's replay.py, in parts (M2d, 02/01/2027): PCSX2's side: the reference runs, the window cache, the recordings."""
import datetime
import json
import os
import re
import shutil
import subprocess
import sys
import time
import threading
from replay_common import (  # noqa: E402,F401
    DENSE_MIN_FREE_GB, DENSE_STATE_EVERY, DENSE_ZONES_KEPT, REFERENCE_STATE_EVERY, SKIP_WORDS, STALL_DUMP, WINDOW_CACHE_KEEP, _re_match, load_seeds, load_skips, pcsx2_commit,
    skip_pnach, state_file)
from replay_port import state_lines  # noqa: E402,F401
from replay_timing import measure_kernel_times  # noqa: E402,F401
import bench_game  # noqa: E402
import probe  # noqa: E402
import ps2_disc  # noqa: E402
from pine import Pine  # noqa: E402


def end_bench_pcsx2():
    """Every process of the bench's own PCSX2 AppImage (by its path in the bench's folder: never another PCSX2 of the
    PC) ended and waited for: asked first, then killed. True when there was one."""
    path = os.path.abspath(probe.BENCH_APPIMAGE)

    def alive():
        return subprocess.run(['pgrep', '-f', '--', path], capture_output=True).returncode == 0

    if not alive():
        return False
    subprocess.run(['pkill', '-TERM', '-f', '--', path], capture_output=True)
    deadline = time.monotonic() + 10
    while alive() and time.monotonic() < deadline:
        time.sleep(0.2)
    if alive():
        subprocess.run(['pkill', '-KILL', '-f', '--', path], capture_output=True)
        deadline = time.monotonic() + 5
        while alive() and time.monotonic() < deadline:
            time.sleep(0.2)
    time.sleep(1)  # the GPU's device let go
    return True


def reduce_events(ev_path, lines):
    """(29/12, A770: the reference's event log 3.5 GB, the disk's rule) only the lines the bench reads kept: the
    vsyncs, the disc's reads, the ADX blocks, the SIF's RPC calls, the INTC syscalls and their taking"""
    # (A783: a log already reduced, 231 MB, read again at each run) a mark beside it once reduced
    if not os.path.isfile(ev_path) or os.path.getsize(ev_path) < 200 * 1024 * 1024 or os.path.isfile(ev_path + '.reduced'):
        return
    keep = re.compile(r'frame \d+ (vsync |cdread|cdseek |adma |intc |syscall 0x1[0-9a-b] |padcmd |keyo|act )')
    before = os.path.getsize(ev_path)
    # (31/12, A948: the kernel's lines dropped here before measured) the kernel calls' times measured on the whole
    # log first, kept beside it (kernel_times.txt, read by iop_timing_env)
    try:
        kernel_ = measure_kernel_times(ev_path, limit=None)
        if kernel_:
            with open(os.path.join(os.path.dirname(ev_path), 'kernel_times.txt'), 'w', encoding='utf-8') as fh:
                fh.write('# measured by replay.py (measure_kernel_times) on this reference\'s whole event log\n')
                fh.write('PS2X_KERNEL_CYCLES=' + ','.join(f'{k}:{v}' for k, v in sorted(kernel_.items())) + '\n')
    except OSError as e:
        lines.append(f'the kernel calls\' times not measured ({e})')
    try:
        with open(ev_path, errors='replace') as src, open(ev_path + '.part', 'w', encoding='utf-8') as dst:
            for l in src:
                # (29/12, A787) the RPC binds (80000009) and the SIF0 answers too: padman's requests timed
                # (31/12) the kernel's lines of vsyncs 100-199 too: the seed's counters' window, call by call
                if keep.match(l) or (' dma-out sif1 ' in l and (' 8000000a ' in l or ' 80000009 ' in l)) or ' dma sif0 ' in l \
                        or ((' ksys ' in l or ' eret ' in l or ' kint ' in l) and l[6:7] == '1' and l[9:10] == ' ') \
                        or l.startswith(('cdsector ', 'cdwaitdma ', 'cddmastart ', 'cdready ')):  # (31/12) each sector handed over (the drive's read-ahead)
                    dst.write(l)
        os.replace(ev_path + '.part', ev_path)
        open(ev_path + '.reduced', 'w').close()
        lines.append(f'the reference\'s event log reduced: {before / 1e9:.1f} GB to {os.path.getsize(ev_path) / 1e6:.0f} MB')
    except OSError as e:
        lines.append(f'the reference\'s event log not reduced ({e})')


def pcsx2_reference(args, game, lines, window=None):
    """(01/01/2027, several tests at once) PCSX2 used by one test at a time (bench_lock): its reference made, or found
    kept, under the lock, so a second test of the same recording waits and then finds it kept."""
    import bench_lock
    if window and not getattr(args, 'no_window_cache', False):
        kept = _window_cache(args, game, lines, window)
        if kept:
            return kept
    bench_lock.hold('pcsx2', say=lambda t: print(t, flush=True))
    try:
        n0 = len(lines)
        out = _pcsx2_reference(args, game, lines, window)
        if window:
            _window_cache(args, game, lines, window, keep_from=n0)
        return out
    finally:
        bench_lock.release('pcsx2')


def _window_cache(args, game, lines, window, keep_from=None):
    """(01/01/2027, M2c: a test's trace ran PCSX2 again over the same window at each test, ~1 min) PCSX2's pass over a
    window is the same for the same PCSX2, recording, settings, reference and window (rule 4, PCSX2 deterministic):
    kept in runs/<game>/window_cache/<key>/ with the report's lines it wrote, and given back instead of a new pass.
    keep_from=None: look (the window's dir filled, its lines added, the window's folder returned; None if not kept);
    keep_from=N: keep the pass just made (lines[N:] its lines)."""
    import hashlib as _hl
    import json as _js
    folder = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records', args.name)
    rec = os.path.join(folder, 'pcsx2.p2m2')
    wdir = os.path.abspath(window['dir'])

    def rel(path):
        a = os.path.abspath(path)
        return ('dir', os.path.relpath(a, wdir)) if a.startswith(wdir + os.sep) else ('abs', a)
    try:
        ref_done = os.path.join(game['runs'], 'reference', args.name, pcsx2_commit(), 'done.txt')
        parts = ['obs-default', pcsx2_commit(), os.path.getsize(rec), int(os.path.getmtime(rec)),
                 open(os.path.join(folder, 'pcsx2_settings.json'), encoding='utf-8').read(),
                 open(ref_done).read() if os.path.isfile(ref_done) else '', state_lines(game), args.name,
                 int(getattr(args, 'until', 0) or 0), game['anchors'], game.get('pcsx2', {}), game.get('card'),
                 {k: (rel(v) if k in ('snap',) else v) for k, v in window.items()
                  if k not in ('dir', 'iop_at', 'names')},
                 sorted((v, rel(p)) for v, p in (window.get('iop_at') or {}).items()),
                 sorted((v, n) for v, n in (window.get('names') or {}).items())]
        key = _hl.sha1(_js.dumps(parts, sort_keys=True, default=str).encode()).hexdigest()[:16]
    except (OSError, TypeError, ValueError):
        return None
    root = os.path.join(game['runs'], 'window_cache')
    here = os.path.join(root, key)
    manifest = os.path.join(here, 'manifest.json')
    if keep_from is None:
        if not os.path.isfile(manifest):
            return None
        try:
            meta = _js.load(open(manifest, encoding='utf-8'))
            os.makedirs(wdir, exist_ok=True)
            for i, (kind, path) in enumerate(meta['files']):
                target = os.path.join(wdir, path) if kind == 'dir' else path
                os.makedirs(os.path.dirname(target), exist_ok=True)
                shutil.copyfile(os.path.join(here, f'{i}.bin'), target)
            window.update(meta['window'])
            lines.extend(meta['lines'])
            lines.append(f'PCSX2\'s window: the pass kept for this window given again ({here})')
            os.utime(here)
            return wdir
        except (OSError, ValueError, KeyError):
            return None
    # keep what the pass wrote: every file of the window's folder, its picture and memories outside it
    files = []
    for base, _, names in os.walk(wdir):
        for n in names:
            files.append(rel(os.path.join(base, n)))
    extra = [window.get('snap')] + [p for p in (window.get('iop_at') or {}).values()]
    for p in list(extra):
        if p:
            extra += [p.replace('pcsx2_v', x) for x in ('pcsx2_spu_v', 'pcsx2_ee_v', 'pcsx2_hw_v')]
    for p in extra:
        if p and os.path.isfile(p) and rel(p) not in files:
            files.append(rel(p))
    shutil.rmtree(here, ignore_errors=True)
    try:
        os.makedirs(here)
        for i, (kind, path) in enumerate(files):
            shutil.copyfile(os.path.join(wdir, path) if kind == 'dir' else path, os.path.join(here, f'{i}.bin'))
        meta = {'files': files, 'lines': lines[keep_from:],
                'window': dict(({'iop_at': {}} if 'iop_at' in window and not window['iop_at'] else {}),
                               **({'no_hw': window['no_hw']} if 'no_hw' in window else {}))}
        with open(manifest, 'w', encoding='utf-8') as fh:
            _js.dump(meta, fh)
    except OSError:
        shutil.rmtree(here, ignore_errors=True)
        return None
    kept = sorted((os.path.getmtime(os.path.join(root, d)), d) for d in os.listdir(root))
    for _, d in kept[:-WINDOW_CACHE_KEEP]:
        shutil.rmtree(os.path.join(root, d), ignore_errors=True)
    return None


def held_at_exact(pine, target):
    """(02/01/2027, M5) PCSX2 held a few vsyncs before `target`, let through one by one to it (the reference's way for
    its states, B059): the vsync it is held at."""
    def held_at():
        hold = time.monotonic() + 30
        while not pine.held() and time.monotonic() < hold:
            time.sleep(0.002)
        return pine.frame_count()
    at = held_at()
    while at < target:
        pine.step(1)
        hold = time.monotonic() + 30
        while pine.frame_count() == at and time.monotonic() < hold:
            time.sleep(0.002)
        at = held_at()
    return at


def reference_frames(reference_out):
    """(M5) the reference's frames.txt: {vsync: (game frame, scene)}"""
    out = {}
    try:
        for line in open(os.path.join(reference_out, 'frames.txt'), encoding='utf-8'):
            p_ = line.split()
            if len(p_) == 3 and p_[0].isdigit():
                out[int(p_[0])] = (int(p_[1]), int(p_[2], 16))
    except OSError:
        pass
    return out


_DENSE_ZONE = {}


def dense_zone(reference_out, lines):
    """(02/01/2027, M5) the zone of close states of this test (states/zones.json: each zone's states): one zone a test,
    its windows' passes all adding to it (B127: one zone a window pass, 3 zones kept, a test's 5 windows dropped the
    zones the same test had just made); the oldest zones dropped past DENSE_ZONES_KEPT or under DENSE_MIN_FREE_GB free;
    None when the disk is too full for one."""
    if reference_out in _DENSE_ZONE:
        return _DENSE_ZONE[reference_out]
    states_dir = os.path.join(reference_out, 'states')
    path = os.path.join(states_dir, 'zones.json')
    try:
        zones = json.load(open(path, encoding='utf-8')) if os.path.isfile(path) else []
    except (OSError, ValueError):
        zones = []

    def drop(z):  # noqa: E306
        for v in z.get('states', []):
            f = os.path.join(states_dir, f'vsync_{v}.p2s')
            if os.path.isfile(f):
                os.remove(f)
    # (B130) the zones made before the rule of the stretch (states from another stretch's run) all dropped, and the
    # screen words seen with them
    if any(z.get('rule') != 'stretch' for z in zones):
        for z in zones:
            drop(z)
        zones = []
        words_ = os.path.join(states_dir, 'dense_words.json')
        if os.path.isfile(words_):
            os.remove(words_)
        lines.append('DENSE STATES: the close states made before the rule of the stretch dropped (B130)')
    while len(zones) >= DENSE_ZONES_KEPT or (zones and shutil.disk_usage(states_dir).free < DENSE_MIN_FREE_GB * 2 ** 30):
        drop(zones.pop(0))
    if shutil.disk_usage(states_dir).free < DENSE_MIN_FREE_GB * 2 ** 30:
        lines.append(f'DENSE STATES: none saved (under {DENSE_MIN_FREE_GB} GB free on the disk)')
        json.dump(zones, open(path, 'w', encoding='utf-8'))
        return None
    zone = {'states': [], 'path': path, 'all': zones, 'bad': [], 'apart': [], 'said': 0}
    zones.append({'states': zone['states'], 'rule': 'stretch'})  # this test's zone, filled as its windows go
    _DENSE_ZONE[reference_out] = zone
    return zone


def save_dense(pine, states_dir, at, frame_word, scene_word, frames_ref, zone, lines):
    """(02/01/2027, M5) a close state saved at the vsync PCSX2 is held at, checked first (rule 4): the game's frame
    counter there the same as the reference's (frames.txt's line for the vsync before: the counter as that vsync's frame
    left it); (B125: the screen word at the hold is not frames.txt's value, the watch logs not every write to it; two
    passes read 6 and c at vsync 18500, the reference's log 7) the screen word checked against every other pass held at
    that vsync (states/dense_words.json): two passes not the same there is said (PASSES APART), its state not saved"""
    words = (pine.read32(frame_word), pine.read32(scene_word))
    want = frames_ref.get(at - 1)
    if want is not None and words[0] != want[0]:
        zone['bad'].append((at, words, want))
        return
    seen_path = os.path.join(states_dir, 'dense_words.json')
    try:
        seen = json.load(open(seen_path, encoding='utf-8')) if os.path.isfile(seen_path) else {}
    except (OSError, ValueError):
        seen = {}
    before = seen.get(str(at))
    if before is not None and tuple(before) != words:
        zone['apart'].append((at, words, tuple(before)))
        return
    seen[str(at)] = list(words)
    json.dump(seen, open(seen_path, 'w', encoding='utf-8'))
    pine.save_state_file(os.path.join(states_dir, f'vsync_{at}.p2s'))
    zone['states'].append(at)


def dense_done(zone, lines):
    """(M5) the zone written in zones.json, said in the report"""
    json.dump([z for z in zone['all'] if z['states']], open(zone['path'], 'w', encoding='utf-8'))
    if zone['states'] or zone['bad'] or zone['apart']:
        lines.append(f'DENSE STATES (this test so far): {len(zone["states"])} saved every {DENSE_STATE_EVERY} vsyncs '
                     f'({zone["states"][0] if zone["states"] else "-"}-{zone["states"][-1] if zone["states"] else "-"}); '
                     f'{len(zone["bad"])} with the game\'s frame counter not the reference\'s, not saved'
                     + (f' (first at vsync {zone["bad"][0][0]}: PCSX2 {zone["bad"][0][1][0]}, the reference '
                        f'{zone["bad"][0][2][0]}: CHECK)' if zone['bad'] else ''))
    if zone['apart']:
        a_ = zone['apart'][0]
        lines.append(f'DENSE STATES: PASSES APART (rule 4) at {len(zone["apart"])} vsync(s): the screen word at the hold of '
                     f'vsync {a_[0]} 0x{a_[1][1]:x} in this pass, 0x{a_[2][1]:x} in an earlier one (the frame counter '
                     f'{a_[1][0]} / {a_[2][0]}): CHECK')


def _pcsx2_reference(args, game, lines, window=None):
    """(29/12, PCSX2 the reference) --pcsx2-reference NAME: the recording made in PCSX2 (records/NAME/pcsx2.p2m2)
    played by the bench's PCSX2, hidden, with the settings it was made with (pcsx2_settings.json), held at each vsync
    by its lockstep: each vsync's game frame counter and screen (the anchors' words) in frames.txt, its events
    (--events) in pcsx2_events.txt. Kept in runs/<game>/reference/NAME/<PCSX2's commit>/ and used again while
    neither the recording nor PCSX2 changes (its done.txt holds the recording's size and time)."""
    import json
    import p2m2
    folder = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records', args.name)
    rec = os.path.join(folder, 'pcsx2.p2m2')
    if not os.path.isfile(rec):
        raise SystemExit(f'{rec}: no recording made in PCSX2 (replay.py NAME --pcsx2-record)')
    header, frames = p2m2.read(rec)
    source = os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')
    commit = (open(source).read().split()[-1][:12] if os.path.isfile(source) else 'unknown')
    out = os.path.join(game['runs'], 'reference', args.name, commit)
    # (02/01/2027, the first pass's speed) --reference-trial KINDS: a reference made with some of its work left out
    # (events, sound, kernel, seedtrace, watch, snaps, states, gs-null), in its own folder, never kept nor read by the
    # comparisons: its time said, to find what the first pass spends its time on
    trial = sorted(k for k in (getattr(args, 'reference_trial', '') or '').split(',') if k) if not window else []
    known_ = {'none', 'events', 'sound', 'kernel', 'seedtrace', 'watch', 'snaps', 'states', 'gs-null', 'poll', 'limiter', 'mtvu-off'}
    if set(trial) - known_:
        raise SystemExit(f'--reference-trial: unknown {", ".join(sorted(set(trial) - known_))} (known: {", ".join(sorted(known_))})')
    off = set(trial) - {'none'}
    if trial:
        out = os.path.join(game['runs'], 'reference_trial', args.name, f'{commit}-{"-".join(trial)}')
    stamp = f'{os.path.getsize(rec)} {int(os.path.getmtime(rec))} watch states snapshots events seeks rpc sound seed trace2 kernel3 iop cdsector cddma cdready act states-exact clear50'  # (29/12) watched words, PCSX2's states and pictures
    # (30/12, A840) the game's other watched words ([anchors] extra: a film player's state...) in the reference too
    extra_words = [int(w) for w in game['anchors'].get('extra', [])]
    if extra_words:
        stamp += ' extra ' + ','.join(f'{w:x}' for w in extra_words)
    done = os.path.join(out, 'done.txt')
    until = int(getattr(args, 'until', 0) or 0) or len(frames)
    reference_out = out
    if window:
        # (29/12, the tracing from the first difference) PCSX2's memory at each vsync of a window, from the reference's
        # state before it: window = {'dir', 'from', 'to', 'names'} (names: vsync -> the dump's file name)
        out = window['dir']
        done = os.path.join(out, 'done.txt')
        os.makedirs(out, exist_ok=True)
    elif os.path.isfile(done) and open(done).read().split('\n')[0] == stamp and \
            int(open(done).read().split('\n')[1] or 0) >= until:
        pass
    if not window and not trial and os.path.isfile(done) and open(done).read().split('\n')[0] != stamp:
        # (30/12) a reference made again for new words keeps the length the last one had (no long pass lost)
        try:
            until = max(until, int(open(done).read().split('\n')[1] or 0))
        except ValueError:
            pass
    if window or trial:
        pass
    elif os.path.isfile(done) and open(done).read().split('\n')[0] == stamp and \
            int(open(done).read().split('\n')[1] or 0) >= until:
        lines.append(f'the reference of {args.name}: kept ({out})')
        reduce_events(os.path.join(out, 'pcsx2_events.txt'), lines)  # (29/12) a reference made before the reduction
        print(lines[-1], flush=True)
        return out
    if not window:
        shutil.rmtree(out, ignore_errors=True)
        os.makedirs(out)
    saved = json.load(open(os.path.join(folder, 'pcsx2_settings.json'), encoding='utf-8'))
    settings = saved['settings']
    # hidden, silent, the bench's own folders for this run (the card made again, logs, cheats as saved)
    settings['SPU2/Output'] = {'OutputMuted': 'true', 'OutputVolume': '100', 'Backend': 'Null'}
    settings['EmuCore/GS'] = dict(settings.get('EmuCore/GS', {}), FrameLimitEnable='false', VsyncEnable='false')  # as fast as the PC goes
    settings.setdefault('Folders', {})['Logs'] = out
    if 'mtvu-off' in off:
        # (trial) PCSX2's VU1 on its own thread (MTVU): the recording's setting (off) left out, its speed measured
        settings.setdefault('EmuCore/Speedhacks', {})['vuThread'] = 'true'
    if 'limiter' in off:
        # (trial) PCSX2 2.x's speed limit: the nominal speed set to 0 (unlimited), beside FrameLimitEnable (1.x)
        settings.setdefault('Framerate', {})['NominalScalar'] = '0'
    if 'gs-null' in off:
        settings['EmuCore/GS']['Renderer'] = '11'  # (trial) PCSX2's null renderer: nothing drawn
    # the card as the recording started with it (made again from the bench's card: the recording's own card was
    # written by the game while it was played) and the skips' patch, both in the reference's folder
    memcard = bench_game.memcard()
    cards = os.path.join(out, 'memcards')
    shutil.rmtree(cards, ignore_errors=True)
    os.makedirs(cards)
    with open(os.path.join(cards, 'Mcd001.ps2'), 'wb') as f:
        f.write(memcard.build_card(bench_game.card_saves(game['card'], memcard)))
    settings['Folders']['MemoryCards'] = cards
    skips = load_skips(state_file(game))
    if skips:
        cheats = os.path.join(out, 'cheats')
        shutil.rmtree(cheats, ignore_errors=True)
        os.makedirs(cheats)
        name_, elf = ps2_disc.boot_elf(game.get('pcsx2', {}).get('iso', ''))
        crc = ps2_disc.elf_crc(elf)
        for file_name in (f'{game["game"]["serial"]}_{crc:08X}.pnach', f'{crc:08X}.pnach'):
            with open(os.path.join(cheats, file_name), 'w', encoding='utf-8') as fh:
                fh.write(skip_pnach(skips))
        settings['Folders']['Cheats'] = cheats
        settings.setdefault('EmuCore', {})['EnableCheats'] = 'true'
    for d in ('Snapshots', 'Savestates'):
        settings['Folders'][d] = out
    restore = {}
    for section, kv in settings.items():
        for key in kv:
            restore.setdefault(section, {})[key] = probe.get_ini(probe.INI, section, key)
    probe.set_ini(probe.INI, settings)
    import headless
    if probe.APPIMAGE == probe.BENCH_APPIMAGE:
        end_bench_pcsx2()
    compositor = headless.Compositor()
    environment = compositor.environment(dict(os.environ))
    # (02/01/2027, B148) every PCSX2 run throws its compiled code away at the same vsyncs (the close states' spacing):
    # a run from a state then resumes as the run that saved it (a PCSX2 without it ignores the variable)
    environment['BENCH_CLEAR_EVERY'] = str(DENSE_STATE_EVERY)
    if not window or window.get('obs', True):  # (30/12) PCSX2's final mix, compared with the port's (compare_sound); (B130) a window with the first pass's observations too
        # (B156: a window with the kernel's times logged every syscall, not only those in interrupt handlers: 360
        # switches a window in PCSX2's events, the timing and the frame end wrong) the sound file and the kernel's times
        # in the first pass only: they log, they do not change what PCSX2 runs
        if 'sound' not in off and not window:
            environment['BENCH_SOUND_FILE'] = os.path.join(out, 'sound.raw')
        if 'kernel' not in off and not window:
            environment['BENCH_KERNEL_TIMES'] = '1'  # (31/12) each kernel call's time (measure_kernel_times)
        # (30/12, A917: the random state apart from the first state) the instructions making the game's seed traced at
        # the boot (state.txt's seed lines: their instruction and the 0x28 bytes before it), set beside the port's
        seeds_ = load_seeds(state_file(game))
        if seeds_ and 'seedtrace' not in off:
            ins_ = seeds_[0][0]
            extra_ = ''
            for l_ in open(state_file(game), encoding='utf-8'):
                m_ = _re_match(r'trace\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', l_)
                if m_:  # (30/12) a second range: the routines setting what the seed reads
                    extra_ = f',{int(m_.group(1), 16):x}-{int(m_.group(2), 16):x}'
                    break
            environment['BENCH_TRACE'] = f'{ins_ - 0x28:x}-{ins_ + 4:x}{extra_}@0-3000:' + os.path.join(out, 'seed_trace.txt')
    iso = game.get('pcsx2', {}).get('iso', '')
    pcsx2 = subprocess.Popen([probe.APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=open(os.path.join(out, 'pcsx2.log'), 'wb'),
                             stderr=subprocess.STDOUT, env=probe.pcsx2_env(environment))
    frame_word, scene_word = game['anchors']['frame'], game['anchors']['scene']
    started = time.monotonic()
    try:
        pine = Pine(timeout=60.0)
        deadline = time.monotonic() + 120
        step, errors = 0, {}
        while True:
            # (29/12, A736/A737: "never answered", not a word of which call) each call once done not asked again, the
            # last failure of each kept and said
            try:
                if step == 0:
                    # (29/12, A767) always: the disc's reads and the IOP's requests the IOP rules are measured from
                    if 'events' not in off:
                        pine.events(os.path.join(out, 'pcsx2_events.txt'))
                    step = 1
                if step == 1:
                    # (29/12, A736: the lockstep set first, PCSX2's CPU thread held at a vsync never ran the play's
                    # reset (asked on that thread)) the recording played first, the lockstep at once after
                    # (29/12) a copy played: at its last frame PCSX2 turns to recording and writes on into the file
                    shutil.copyfile(rec, os.path.join(out, 'played.p2m2'))
                    pine.record_play(os.path.join(out, 'played.p2m2'))
                    step = 2
                break
            except (RuntimeError, OSError) as e:
                errors[('events', 'record_play', 'started')[step]] = f'{e} at {time.monotonic() - started:.1f} s'
                if time.monotonic() > deadline or pcsx2.poll() is not None:
                    try:
                        st = pine.status()
                    except Exception as e2:
                        st = f'unknown ({e2})'
                    raise SystemExit(f'PCSX2 did not play the recording: {errors}; its status {st}; '
                                     f'PCSX2 {"ended" if pcsx2.poll() is not None else "running"}')
                time.sleep(0.5)
        if window:
            states_dir = os.path.join(reference_out, 'states')
            # (B131: the old zones dropped after the start was chosen, a window loaded a state then deleted) the zone made
            # first, the states there are read after it
            zone = None if window.get('no_dense') else dense_zone(reference_out, lines)
            have = sorted(int(f[6:-4]) for f in os.listdir(states_dir) if f.startswith('vsync_') and f.endswith('.p2s')) \
                if os.path.isdir(states_dir) else []
            try:
                pine.events(os.path.join(out, 'pcsx2_events.txt'))  # the window's disc reads and IOP requests
            except RuntimeError:
                pass
            # (B152-B155: the first pass's words watched first, PCSX2 wrote every watch to their file and the window's own
            # log was never made; PCSX2 keeps one log, opened by the first watch) one log, the window's: its own words
            # and (02/01/2027, the determinism check) the first pass's watched words, each line naming its word
            for w_addr in window.get('watch', ()):
                pine.watch(w_addr, 4, os.path.join(out, 'pcsx2_watch_window.txt'))
            if window.get('obs', True):
                for w_ in [frame_word, scene_word] + extra_words:
                    if w_ not in window.get('watch', ()):
                        pine.watch(w_, 4, os.path.join(out, 'pcsx2_watch_window.txt'))
            if window.get('trace'):
                # --follow-pcsx2-trace LO-HI@F0-F1 (hexadecimal range, PCSX2's vsyncs): each instruction run there, with
                # its EE cycle (the order and the moment of the game's code around a difference)
                lo_t, hi_t, f0_t, f1_t = window['trace']
                pine.trace(lo_t, hi_t, f0_t, f1_t, os.path.join(out, 'pcsx2_trace.txt'))
            # the state loaded while PCSX2 runs (an order run on its CPU thread never comes while it is held: A736),
            # far enough before the window for the hold to come in time
            start = max((h for h in have if h <= window['from'] - 50), default=None)
            if 'start' in window:  # (02/01/2027, the determinism check) a start asked: a state's vsync, or None (the boot)
                start = window['start']
            if start is not None:
                pine.load_state_file(os.path.join(states_dir, f'vsync_{start}.p2s'))
            t_load = time.monotonic()
            # (02/01/2027, M5) the states every DENSE_STATE_EVERY vsyncs on the way to the window and in it, saved where
            # the reference has none: the next windows near here start close to their first vsync
            frames_ref = reference_frames(reference_out)
            # (B130: from vsync 18500, PCSX2 from the reference's state at 18000 and from the one at 16000 not the same,
            # 917 words apart) a close state only in the start's own stretch of the reference (up to its next state):
            # what a window started from the reference's nearest state sees, never another stretch's run
            seg_end = ((start or 0) // REFERENCE_STATE_EVERY + 1) * REFERENCE_STATE_EVERY if start is not None else 0
            dense_at = [] if zone is None or start is None else \
                [v for v in range((start // DENSE_STATE_EVERY + 1) * DENSE_STATE_EVERY, min(window['from'] - 3, seg_end),
                                  DENSE_STATE_EVERY) if v not in have]
            # (B132, the determinism check) holds asked on the way (window['holds']): PCSX2 held at each, let go at once
            for h_ in sorted(window.get('holds', ()), key=lambda x: int(str(x).rstrip('!~'))):
                save_ = str(h_).endswith('!')  # (B134) H!: a state saved there too (as the first pass saves its own)
                clear_ = str(h_).endswith('~')  # (B147) H~: PCSX2's compiled code thrown away there (as a load does)
                h_ = int(str(h_).rstrip('!~'))
                while pine.frame_count() < h_ - 4:
                    if pcsx2.poll() is not None:
                        raise SystemExit('PCSX2 ended before the window')
                    time.sleep(0.005)
                pine.lockstep(True)
                held_at_exact(pine, h_)
                if clear_:
                    # the seed's trace range set again (the same range, as the first pass has it): PCSX2 clears its
                    # compiled code when a trace range is set, nothing else changed
                    seeds_c = load_seeds(state_file(game))
                    if seeds_c:
                        pine.trace(seeds_c[0][0] - 0x28, seeds_c[0][0] + 4, 0, 3000, os.path.join(out, 'seed_trace.txt'))
                    else:
                        pine.trace(0, 0, 0, 0, os.path.join(out, 'scratch_trace.txt'))
                if save_:
                    pine.save_state_file(os.path.join(out, f'scratch_{h_}.p2s'))
                    if window.get('roundtrip'):
                        # (B141) the state just saved loaded again while held, and saved a second time before anything
                        # runs: what a load changes in PCSX2's state, member by member
                        pine.load_state_file(os.path.join(out, f'scratch_{h_}.p2s'))
                        time.sleep(1.0)
                        pine.save_state_file(os.path.join(out, f'scratch_{h_}_again.p2s'))
                pine.lockstep(False)
            for v_ in dense_at:
                while pine.frame_count() < v_ - 4:
                    if pcsx2.poll() is not None:
                        raise SystemExit('PCSX2 ended before the window')
                    time.sleep(0.005)
                pine.lockstep(True)
                at_ = held_at_exact(pine, v_)
                save_dense(pine, states_dir, at_, frame_word, scene_word, frames_ref, zone, lines)
                pine.lockstep(False)
            while pine.frame_count() < window['from'] - 3:
                if pcsx2.poll() is not None:
                    raise SystemExit('PCSX2 ended before the window')
                time.sleep(0.005)
            t_reach = time.monotonic()
            pine.lockstep(True)
            while True:
                hold = time.monotonic() + 30
                while not pine.held():
                    if time.monotonic() > hold or pcsx2.poll() is not None:
                        raise SystemExit(f'PCSX2 not held in the window (at {pine.frame_count()})')
                    time.sleep(0.002)
                at = pine.frame_count()
                if at > window['to']:
                    break
                if at >= window['from'] and at in window['names']:
                    pine.dump_ram(os.path.join(out, window['names'][at]))
                if at == window.get('snap_at'):
                    pine.snapshot(window['snap'])  # the picture of frame `at`, written as the step shows it
                if at in window.get('iop_at', {}):
                    # (30/12, the tracing's whole state) the IOP's RAM and the SPU2's sound RAM (the bench's PCSX2's
                    # dumps; A887, A888: not readable through the EE's side)
                    try:
                        pine.dump_iop(window['iop_at'][at])
                        pine.dump_spu(window['iop_at'][at].replace('pcsx2_v', 'pcsx2_spu_v'))
                    except (RuntimeError, OSError) as e_:
                        lines.append(f'STATE: PCSX2\'s IOP and sound RAM not dumped ({e_}): a PCSX2 without them')
                        window['iop_at'] = {}
                    if window.get('iop_at') and window.get('ee_too'):
                        pine.dump_ram(window['iop_at'][at].replace('pcsx2_v', 'pcsx2_ee_v'))
                    if window.get('iop_at') and not window.get('no_hw'):
                        try:
                            pine.dump_iop_hw(window['iop_at'][at].replace('pcsx2_v', 'pcsx2_hw_v'))
                        except (RuntimeError, OSError) as e_:
                            lines.append(f'STATE: PCSX2\'s IOP registers not dumped ({e_}): a PCSX2 without them')
                            window['no_hw'] = True
                if zone is not None and start is not None and at < seg_end and at % DENSE_STATE_EVERY == 0 and \
                        at not in have and \
                        not os.path.isfile(os.path.join(states_dir, f'vsync_{at}.p2s')):
                    save_dense(pine, states_dir, at, frame_word, scene_word, frames_ref, zone, lines)
                before = at
                pine.step(1)
                wait = time.monotonic() + 30
                while pine.frame_count() == before:
                    if time.monotonic() > wait or pcsx2.poll() is not None:
                        raise SystemExit(f'PCSX2 did not go past vsync {before}')
                    time.sleep(0.001)
            lines.append(f'PCSX2\'s window: vsyncs {window["from"]}-{window["to"]} from its state at '
                         f'{start if start is not None else "the boot"} ({t_reach - t_load:.0f} s to reach it, '
                         f'{time.monotonic() - t_reach:.0f} s in it)')
            if zone is not None:
                dense_done(zone, lines)
            # (30/12, A880: the difference's picture never written, PCSX2 closed right after the window) the picture
            # waited for (PCSX2 writes it at a next present, from its own thread), the window let run on meanwhile
            if window.get('snap'):
                wait_ = time.monotonic() + 10
                pine.lockstep(False)
                def whole_(p_):
                    # (A885: the picture still being written, cut) a PNG that reads to its end
                    try:
                        from PIL import Image
                        with Image.open(p_) as im_:
                            im_.load()
                        return True
                    except Exception:  # noqa: BLE001
                        return False
                while not (os.path.isfile(window['snap']) and whole_(window['snap'])) and \
                        time.monotonic() < wait_ and pcsx2.poll() is None:
                    time.sleep(0.1)
                if os.path.isfile(window['snap']) and not whole_(window['snap']):
                    os.remove(window['snap'])  # (A883, A885: written empty or cut, the sheets then stopped on it)
                if not os.path.isfile(window['snap']):
                    lines.append(f'PCSX2\'s picture of vsync {window.get("snap_at")} NOT WRITTEN ({window["snap"]})')
            return out
        # (29/12, A739: held at each vsync, 600 vsyncs took 44 s (22,467 about 27 min) and a vsync read twice where
        # "held" was still true just after the step) PCSX2 runs freely, its limiter off; the game frame counter's and
        # the screen's words watched (each store logged with its vsync); frames.txt made from them at the end: each
        # vsync's line the words' values once that vsync's frame ran (the last store logged at or before it)
        watch_log = os.path.join(out, 'pcsx2_watch.txt')
        for word in ([] if 'watch' in off else [frame_word, scene_word] + extra_words):
            pine.watch(word, 4, watch_log)
        open(watch_log, 'a').close()
        last = -1
        # (29/12, the tests' speed) a state of PCSX2 every REFERENCE_STATE_EVERY vsyncs (states/vsync_N.p2s): a tracing
        # starts from the one before its difference instead of the boot; held at a vsync for it, nothing else changed
        states = os.path.join(out, 'states')
        os.makedirs(states, exist_ok=True)
        next_state = REFERENCE_STATE_EVERY if 'states' not in off else 1 << 40
        # (29/12, the verdicts shown in pictures) PCSX2's picture at each new screen (snapshots/vsync_N.png: held at
        # vsync N, the picture of frame N, frames.txt's line N), the screen word read as PCSX2 runs
        snaps = os.path.join(out, 'snapshots')
        os.makedirs(snaps, exist_ok=True)
        screen_now = None
        # (01/01/2027, B045: PCSX2 paused at vsync 22466 of the 22467-frame recording, its playback over, and the loop
        # waited on it) the recording played out: PCSX2 pauses on its last frame and no vsync follows; the reference
        # ends there, at the last frame the recording reaches
        stuck_at, stuck_since = None, None
        asked = until  # (B051: a reference ended by its recording made again at each run, its length short of the one asked)
        while True:
            v = pine.frame_count()
            if v >= until:
                break
            if v != stuck_at:
                stuck_at, stuck_since = v, time.monotonic()
            elif time.monotonic() - stuck_since > 10 and pine.status() == 1:
                # (B046: paused at a vsync short of the recording's frame count: the recording's frames are not the
                # vsyncs) PCSX2 paused by itself, no vsync for 10 s: its playback is over
                print(f'  reference: the recording played out at vsync {v} (PCSX2 paused itself, {len(frames)} frames '
                      'recorded)', flush=True)
                until = v
                break
            sc = screen_now if 'poll' in off else pine.read32(scene_word)
            if sc != screen_now and off & {'snaps', 'gs-null'}:
                screen_now = sc
            if sc != screen_now:
                screen_now = sc
                pine.lockstep(True)
                hold = time.monotonic() + 30
                while not pine.held() and time.monotonic() < hold:
                    time.sleep(0.002)
                at = pine.frame_count()
                pine.snapshot(os.path.join(snaps, f'vsync_{at}.png'))
                pine.lockstep(False)
            if v >= next_state - 4:
                # (01/01/2027, B059 beside B058: the states at 2000 or 2001, 20000 or 20001 by the polling's timing, the
                # comparisons made at them not the same from one run to the next) held a few vsyncs before, then let
                # through one by one to the state's exact vsync
                def held_at():
                    hold = time.monotonic() + 30
                    while not pine.held() and time.monotonic() < hold:
                        time.sleep(0.002)
                    return pine.frame_count()
                pine.lockstep(True)
                at = held_at()
                while at < next_state:
                    pine.step(1)
                    hold = time.monotonic() + 30
                    while pine.frame_count() == at and time.monotonic() < hold:
                        time.sleep(0.002)
                    at = held_at()
                pine.save_state_file(os.path.join(states, f'vsync_{at}.p2s'))
                pine.lockstep(False)
                next_state = (at // REFERENCE_STATE_EVERY + 1) * REFERENCE_STATE_EVERY
            if pcsx2.poll() is not None:
                raise SystemExit(f'PCSX2 ended at vsync {v} of {until}')
            if v // 2000 != last // 2000 and v:
                print(f'  reference: {v}/{until} vsyncs ({time.monotonic() - started:.0f} s)', flush=True)
            last = v
            time.sleep(0.5 if 'poll' in off else 0.02)  # (trial 'poll') PINE asked twice a second, not fifty times
        pine.lockstep(True)  # held where it is: nothing more played past the end asked
        try:
            pine.watch_clear()
        except RuntimeError:
            pass
        values = {w: {} for w in [frame_word, scene_word] + extra_words}
        import re as _re
        for line in open(watch_log, encoding='utf-8', errors='replace'):
            m = _re_match(r'frame (\d+) \S+ 0x[0-9a-f]+ ra 0x[0-9a-f]+ watch 0x([0-9a-f]+) addr 0x([0-9a-f]+) '
                          r'size (\d+) value 0x([0-9a-f]+)', line)
            if not m:
                continue
            f, w, addr, size, value = int(m.group(1)), int(m.group(2), 16), int(m.group(3), 16), int(m.group(4)), \
                int(m.group(5), 16)
            if w in values and addr == w and size == 4:
                values[w][f] = value
        with open(os.path.join(out, 'frames.txt'), 'w', encoding='utf-8') as fh:
            fh.write('# vsync game_frame scene (PCSX2 playing the recording; each the words once that vsync\'s frame ran)\n')
            cur = {frame_word: 0, scene_word: 0}
            for v in range(until):
                for w in cur:
                    if v in values[w]:
                        cur[w] = values[w][v]
                fh.write(f'{v} {cur[frame_word]} {cur[scene_word]:x}\n')
        if extra_words:
            # (30/12) words.txt: each extra word's value at each vsync it changed (the last store logged at or before it)
            with open(os.path.join(out, 'words.txt'), 'w', encoding='utf-8') as fh:
                fh.write('# vsync word value (PCSX2: an extra word changed, once that vsync\'s frame ran)\n')
                for w in extra_words:
                    last_ = 0
                    for v in sorted(values[w]):
                        if values[w][v] != last_:
                            fh.write(f'{v} {w:x} {values[w][v]:x}\n')
                            last_ = values[w][v]
        try:
            pine.record_stop()
        except RuntimeError:
            pass
        # (29/12, A770: the reference's event log 3.5 GB, the disk's rule) only the lines the bench reads kept: the
        # vsyncs, the disc's reads, the ADX blocks, the SIF's RPC calls, the INTC syscalls and their taking
        if not trial:
            reduce_events(os.path.join(out, 'pcsx2_events.txt'), lines)
        with open(done, 'w', encoding='utf-8') as fh:
            fh.write(f'{stamp}\n{max(until, asked) if not window else until}\n')
    finally:
        if pcsx2.poll() is None:
            pcsx2.terminate()
        if probe.APPIMAGE == probe.BENCH_APPIMAGE:
            end_bench_pcsx2()
        compositor.close()
        dl = time.monotonic() + 30
        while time.monotonic() < dl and subprocess.run(['pgrep', '-f', '-i', 'pcsx2'], capture_output=True).returncode == 0:
            time.sleep(0.5)
        time.sleep(1)
        probe.set_ini(probe.INI, {sec: {k: v for k, v in kv.items() if v is not None} for sec, kv in restore.items()})
        for sec, kv in restore.items():
            for k, v in kv.items():
                if v is None:
                    probe.unset_ini(probe.INI, sec, k)
    took_ = time.monotonic() - started
    if trial:
        sizes_ = {}
        for base_, _, names_ in os.walk(out):
            for n_ in names_:
                key_ = 'states' if base_ == os.path.join(out, 'states') else 'snapshots' if base_ == os.path.join(out, 'snapshots') else n_
                sizes_[key_] = sizes_.get(key_, 0) + os.path.getsize(os.path.join(base_, n_))
        big_ = ', '.join(f'{k} {v / 1e6:.0f} MB' for k, v in sorted(sizes_.items(), key=lambda kv: -kv[1])[:5])
        lines.append(f'REFERENCE TRIAL ({"-".join(trial)} left out): {until} vsyncs in {took_:.0f} s '
                     f'({until / max(took_, 1e-9):.1f} vsyncs/s); written: {big_} ({out})')
        print(lines[-1], flush=True)
        shutil.rmtree(out, ignore_errors=True)  # (the disk's rule) a trial's files never kept
        return out
    lines.append(f'the reference of {args.name}: {until} vsyncs in {took_:.0f} s ({out})')
    print(lines[-1], flush=True)
    return out


def pcsx2_record(args, game, settings, restore, run, iso, lines):
    """(29/12, PCSX2 the reference) --pcsx2-record NAME: a recording made in the bench's PCSX2, with the settings the
    comparisons give it (the console's clock, the card, MTVU off, the disc at a drive's pace, the skip patch, any
    --pcsx2-set), shown with its sound, the player's pad on its port 1 (SDL's first pad), and PCSX2's own input
    recording started from power-on (PINE 0x37): games/<game>/records/NAME/pcsx2.p2m2, closed when PCSX2 is closed. The
    settings used are kept beside it (pcsx2_settings.json)."""
    import json
    folder = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records', args.pcsx2_record)
    os.makedirs(folder, exist_ok=True)
    target = os.path.join(folder, 'pcsx2.p2m2')
    if os.path.exists(target):
        raise SystemExit(f'{target}: already there (another name, or the old one removed first)')
    # (29/12, the second try: no sound) the sound's backend set again: the comparisons leave it on Null
    settings['SPU2/Output'] = {'OutputMuted': 'false', 'OutputVolume': '100', 'Backend': 'Cubeb'}
    # (29/12, the second try: the pad did not answer) the player's pad by its SDL index (--pcsx2-record-pad, 0 by
    # default): on Harry's PC his pad is SDL-1 (the first try's hotkeys on SDL-1 answered it)
    index = int(getattr(args, 'pcsx2_record_pad', 0) or 0)
    pad1 = {k: (v.replace('SDL-0/', f'SDL-{index}/') if isinstance(v, str) else v)
            for k, v in probe.PAD_SETTINGS['Pad1'].items()}
    settings['InputSources'] = {'SDL': 'true', 'Keyboard': 'true'}
    settings['Pad1'] = pad1
    settings['Pad2'] = {'Type': 'None'}
    # (29/12, the first recording: the pad "did not work normally") the comparisons' hotkeys put on the bench's control
    # pad (SDL-1: pause, frame advance, save and load a state on its face buttons) taken off: a player's own pad can be
    # SDL-1, and its buttons then paused PCSX2 or loaded a state
    settings['Hotkeys'] = {k: '' for k in ('TogglePause', 'FrameAdvance', 'SaveStateToSlot', 'LoadStateFromSlot',
                                           'ToggleFrameLimit', 'Screenshot')}
    for section in ('SPU2/Output', 'InputSources', 'Pad1', 'Pad2', 'Hotkeys'):
        for key in settings[section]:
            restore.setdefault(section, {}).setdefault(key, probe.get_ini(probe.INI, section, key))
    import bench_lock
    bench_lock.hold('pcsx2', say=lambda t: print(t, flush=True))  # (01/01/2027) PCSX2 one test at a time
    probe.set_ini(probe.INI, settings)
    with open(os.path.join(folder, 'pcsx2_settings.json'), 'w', encoding='utf-8') as fh:
        json.dump({'settings': settings, 'pcsx2': open(os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')).read().strip()
                   if os.path.isfile(os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')) else ''}, fh, indent=1)
    if probe.APPIMAGE == probe.BENCH_APPIMAGE:
        end_bench_pcsx2()
    # (29/12, partie20: PCSX2 back at its game list once the game was closed, the command waiting on it for ever)
    # -batch: PCSX2 quits with the game
    pcsx2 = subprocess.Popen([probe.APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=open(os.path.join(run, 'pcsx2.log'), 'wb'),
                             stderr=subprocess.STDOUT, env=probe.pcsx2_env())
    try:
        pine = Pine(timeout=60.0)
        deadline = time.monotonic() + 120
        while True:
            try:
                pine.record_new(target)
                break
            except RuntimeError:
                if time.monotonic() > deadline or pcsx2.poll() is not None:
                    raise SystemExit('PCSX2\'s input recording not started (its VM never answered)')
                time.sleep(0.5)
        print(f'recording into {target}: play, then close PCSX2 to end it', flush=True)
        lines.append(f'recording: {target} (PCSX2\'s input recording from power-on, the bench\'s settings)')
        try:
            # --pcsx2-record-seconds S (the bench's own check of this command): PCSX2 closed by itself after S seconds
            pcsx2.wait(getattr(args, 'pcsx2_record_seconds', None) or None)
        except subprocess.TimeoutExpired:
            pine.record_stop()
    finally:
        if pcsx2.poll() is None:
            pcsx2.terminate()
        if probe.APPIMAGE == probe.BENCH_APPIMAGE:
            end_bench_pcsx2()
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline and subprocess.run(['pgrep', '-f', '-i', 'pcsx2'], capture_output=True).returncode == 0:
            time.sleep(0.5)
        time.sleep(1)
        probe.set_ini(probe.INI, {sec: {k: v for k, v in kv.items() if v is not None} for sec, kv in restore.items()})
        for sec, kv in restore.items():
            for k, v in kv.items():
                if v is None:
                    probe.unset_ini(probe.INI, sec, k)
    size = os.path.getsize(target) if os.path.isfile(target) else 0
    lines.append(f'recording done: {target} ({size} bytes)')
    print(lines[-1], flush=True)
    return run, {}, []


def pcsx2_record_run(args, game, lines):
    """(31/12) --pcsx2-record: PCSX2 set up as the bench's comparisons set it (its card, the console's clock, MTVU off,
    the skip and seed patches, --pcsx2-set), then the recording made (pcsx2_record)."""
    iso = game.get('pcsx2', {}).get('iso', '')
    frame_word, scene_word = game['anchors']['frame'], game['anchors']['scene']
    for path, what in ((probe.APPIMAGE, 'the PCSX2 AppImage'), (iso, "the game's ISO"), (probe.INI, "PCSX2's settings")):
        if not path or not os.path.exists(path):
            raise SystemExit(f'not found: {what}: {path}')
    backup = probe.INI + '.bench-backup'
    if not os.path.exists(backup):
        shutil.copy2(probe.INI, backup)
    memcard = bench_game.memcard()
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    run = os.path.join(game['runs'], f'{stamp}-pcsx2-record-{args.name}')
    cards, shots_dir = os.path.join(run, 'memcards'), os.path.join(run, 'shots')
    for d in (cards, shots_dir):
        os.makedirs(d)
    with open(os.path.join(cards, 'Mcd001.ps2'), 'wb') as f:
        f.write(memcard.build_card(bench_game.card_saves(game['card'], memcard)))
    settings = dict(probe.SETTINGS)
    settings['SPU2/Output'] = {'OutputMuted': 'true', 'OutputVolume': '100'}
    if getattr(args, 'bench_pcsx2', False):
        settings['SPU2/Output']['Backend'] = 'Null'  # (20/12) no sound sent to the PC, the emulation unchanged
    # The disc read at once, as the port reads its files (12/12: PCSX2's slower loads ate the presses made as soon as a
    # screen was there: the character select's cursor never moved). The game's logic is not touched.
    settings['EmuCore/Speedhacks'] = {'fastCDVD': 'true'}
    # (24/12, audit: A252/A256 with the port's disc at a drive's pace, PCSX2's at once: the fight lined up a frame apart)
    # the port's disc read at a drive's pace (PS2X_CD_TIMED=1): PCSX2's too, the console's (no fastCDVD)
    if any(e.strip() == 'PS2X_CD_TIMED=1' for e in (getattr(args, 'port_env', None) or [])):
        settings['EmuCore/Speedhacks'] = {'fastCDVD': 'false'}
        lines.append('PCSX2: its disc at a drive\'s pace (no fastCDVD), as the port\'s (PS2X_CD_TIMED=1)')
    settings.update(probe.PAD_SETTINGS)
    # SaveStateToSlot / LoadStateFromSlot on the control pad too: a press of a match the game did not take on its frame
    # tried again from just before it (14/12: START at the port's 1260 not seen by PCSX2's logic that frame)
    settings['Hotkeys'] = {'Screenshot': 'SDL-0/Guide', 'TogglePause': 'SDL-1/FaceSouth', 'FrameAdvance': 'SDL-1/FaceEast',
                           'SaveStateToSlot': 'SDL-1/FaceNorth', 'LoadStateFromSlot': 'SDL-1/FaceWest'}
    states_dir = os.path.join(run, 'sstates')
    os.makedirs(states_dir)
    settings['Folders'] = {'MemoryCards': cards, 'Snapshots': shots_dir, 'Savestates': states_dir}
    settings['MemoryCards'] = {'Slot1_Enable': 'true', 'Slot1_Filename': 'Mcd001.ps2', 'Slot2_Enable': 'false'}
    skips = getattr(args, 'skips', None) or []
    restore, skip_original = {}, {}
    # PCSX2's log (emulog.txt) in the run's folder, put back after (17/12: the game database's settings it applies to
    # the game, its rounding and clamping among them, are written there, not to its standard output)
    # MTVU off (17/12, tests 727-729: paused and advanced frame by frame, PCSX2's game ran its logic twice a frame then
    # not at all from the port's 1572, on its own once a frame; its log: "MTVU speedhack is enabled, saved states may
    # not be stable"), unless --mtvu
    # (test 730: MTVU off, the pairs the same, 28 from 2525; 731: PCSX2's frame advance alone makes them) MTVU left as
    # set; --no-mtvu for a run without it
    # (26/12, A556-A559: two full runs the same, two resumed the same, but a resumed one 2012 words from the full one at
    # 18700: the heap's order, the kernel, the stack, the sound buffers; PCSX2's log at each load "MTVU speedhack is
    # enabled, saved states may not be stable": the VU1 thread's state not in the saved one) MTVU always off for the
    # bench's runs (a resume is then the run it was saved from); --mtvu for a run with it
    extra = () if getattr(args, 'mtvu', False) else (('EmuCore/Speedhacks', 'vuThread', 'false'),)
    # (20/12, E13, A056: PCSX2 read the PC's date, the port its fixed 2001-06-18 12:00:00) the console's clock set to
    # the port's, so the game's date reads (saves, any randomness from it) are the same on both sides
    # (A058: set to 12:00, the game read 20:00) PCSX2 takes the set time as the PC's local time and gives the game
    # Japan's (UTC+9): the hour set so that Japan's is 12:00
    rtc_hour = (12 - 9 + (-(time.altzone if time.localtime().tm_isdst > 0 else time.timezone)) // 3600) % 24
    extra += tuple(('EmuCore', k, v) for k, v in (('ManuallySetRealTimeClock', 'true'), ('RtcYear', '1'),
                                                  ('RtcMonth', '6'), ('RtcDay', '18'), ('RtcHour', str(rtc_hour)),
                                                  ('RtcMinute', '0'), ('RtcSecond', '0')))
    for section, key, value in (('Folders', 'Logs', run), ('Logging', 'EnableFileLogging', 'true')) + extra:
        restore.setdefault(section, {})[key] = probe.get_ini(probe.INI, section, key)
        settings.setdefault(section, {})[key] = value
    for item in getattr(args, 'pcsx2_set', None) or []:  # --pcsx2-set SECTION/KEY=VALUE: one of PCSX2's settings, this run
        where, value = item.split('=', 1)
        section, key = where.rsplit('/', 1)
        restore.setdefault(section, {})[key] = probe.get_ini(probe.INI, section, key)  # None: not there, taken out after
        settings.setdefault(section, {})[key] = value
        lines.append(f'PCSX2 setting for this run: [{section}] {key} = {value}')
    if skips:  # the skips as a patch in the run's own cheats folder, cheats on for this run only
        cheats = os.path.join(run, 'cheats')
        os.makedirs(cheats)
        name, elf = ps2_disc.boot_elf(iso)
        crc = ps2_disc.elf_crc(elf)
        for address, _ in skips:
            had = ps2_disc.elf_words(elf, address, len(SKIP_WORDS))
            if had is None or tuple(had) == SKIP_WORDS:
                raise SystemExit(f'skip 0x{address:x}: not a function of {name} (its words: {had})')
            skip_original[address] = had
        for file_name in (f'{game["game"]["serial"]}_{crc:08X}.pnach', f'{crc:08X}.pnach'):
            with open(os.path.join(cheats, file_name), 'w', encoding='utf-8') as fh:
                fh.write(skip_pnach(skips))
        # (17/12) added to what is put back, not in its place: a --pcsx2-set was not put back when a skip was there
        restore.setdefault('EmuCore', {})['EnableCheats'] = probe.get_ini(probe.INI, 'EmuCore', 'EnableCheats') or 'false'
        restore.setdefault('Folders', {})['Cheats'] = probe.get_ini(probe.INI, 'Folders', 'Cheats') or 'cheats'
        settings['EmuCore'] = dict(settings['EmuCore'], EnableCheats='true')
        settings['Folders']['Cheats'] = cheats
        if skips:
            lines.append('skipped on both sides: ' + ', '.join(f'0x{a:x} ({w})' for a, w in skips)
                         + f' (PCSX2: patch {crc:08X} in the run\'s cheats folder)')
    # (31/12: the frame-by-frame replay removed) PCSX2 set up as the comparisons set it, then the recording made
    return pcsx2_record(args, game, settings, restore, run, iso, lines)


def _stall_watchdog():
    """(24/12, A275: the bench stood still from 16:57 to 17:26, PCSX2 too, nothing in its output) a run that writes
    nothing to its output for STALL_DUMP seconds has every thread's stack written there (once a stall), with the last
    PINE call and how long ago it was made."""
    import faulthandler
    import pine as pine_mod

    def watch():
        last_size, since, dumped = -1, time.monotonic(), False
        while True:
            time.sleep(30)
            try:
                size = os.fstat(sys.stdout.fileno()).st_size
            except (OSError, ValueError):
                size = -2
            if size != last_size:
                last_size, since, dumped = size, time.monotonic(), False
            elif not dumped and time.monotonic() - since > STALL_DUMP:
                op, at = pine_mod.LAST_CALL
                print(f'STALL: nothing written for {STALL_DUMP} s; the last PINE call op {op} '
                      f'{time.monotonic() - at:.0f} s ago; the stacks:', flush=True)
                faulthandler.dump_traceback(file=sys.stdout, all_threads=True)
                sys.stdout.flush()
                dumped = True

    threading.Thread(target=watch, daemon=True).start()


def reference_dir(args, game):
    """(02/01/2027) the first pass's folder for this recording and the bench's PCSX2 (as pcsx2_reference makes it)"""
    source = os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')
    commit = (open(source).read().split()[-1][:12] if os.path.isfile(source) else 'unknown')
    return os.path.join(game['runs'], 'reference', args.name, commit)


def events_vs_first_pass(ev_path, ref_dir, name, lines):
    """(02/01/2027, B159) a PCSX2 run's interrupts taken and kernel switches (0x10-0x1b) counted vsync by vsync
    against the first pass's log over the same vsyncs (the vsyncs whose counts differ, the first twelve)"""
    import collections as _co
    import subprocess as _sp
    if not os.path.isfile(ev_path):
        lines.append(f'EVENTS vs the first pass: {name}: no event log ({ev_path})')
        return
    w_sw, w_it = _co.Counter(), _co.Counter()
    for l in open(ev_path, errors='replace'):
        m = _re_match(r'frame (\d+) (syscall 0x1[0-9ab] |intc taken )', l)
        if m:
            (w_it if m.group(2) == 'intc taken ' else w_sw)[int(m.group(1))] += 1
    if not (w_sw or w_it):
        lines.append(f'EVENTS vs the first pass: {name}: no switch nor interrupt logged')
        return
    f_lo, f_hi = min(list(w_sw) + list(w_it)), max(list(w_sw) + list(w_it))
    pat = r'^frame (' + '|'.join(str(x) for x in range(f_lo, f_hi + 1)) + r') (syscall 0x1[0-9ab] |intc taken )'
    r_sw, r_it = _co.Counter(), _co.Counter()
    out_ = _sp.run(['grep', '-E', pat, os.path.join(ref_dir, 'pcsx2_events.txt')], capture_output=True, text=True).stdout
    for l in out_.splitlines():
        m = _re_match(r'frame (\d+) (syscall|intc)', l)
        if m:
            (r_it if m.group(2) == 'intc' else r_sw)[int(m.group(1))] += 1
    rows = [f'{x} {w_sw[x]}/{r_sw[x]} {w_it[x]}/{r_it[x]}' for x in range(f_lo, f_hi + 1)
            if (w_sw[x], w_it[x]) != (r_sw[x], r_it[x])]
    # (B161: a run from the state at 18000 apart from the first pass from vsync 18481) the first vsync apart's own
    # events on both sides, the kept kinds, side by side (the reduced log's kinds, "ee" and "iop" cycles dropped)
    if rows:
        # (B160-B161: a lone vsync with one interrupt taken less, here and there) the first vsync whose switches differ
        sw_apart = [x for x in range(f_lo, f_hi + 1) if w_sw[x] != r_sw[x]]
        v0 = sw_apart[0] if sw_apart else int(rows[0].split()[0])
        kinds = re.compile(r'frame \d+ (vsync |cdread|cdseek |adma |intc |syscall 0x1[0-9a-b] |padcmd |keyo|act )')
        strip = lambda l: re.sub(r' (ee|iop|cyc) \d+', '', l.strip())  # noqa: E731
        lo_ = v0 - 1
        mine = [strip(l) for l in open(ev_path, errors='replace')
                if kinds.match(l) and lo_ <= int(l.split()[1]) <= v0]
        pat0 = r'^frame (' + str(lo_) + '|' + str(v0) + r') '
        theirs = [strip(l) for l in _sp.run(['grep', '-E', pat0, os.path.join(ref_dir, 'pcsx2_events.txt')],
                                             capture_output=True, text=True).stdout.splitlines() if kinds.match(l)]
        import difflib as _dl
        d_ = [l for l in _dl.unified_diff(theirs, mine, 'the first pass', name, n=0, lineterm='')
              if l[:1] in '+-' and not l.startswith(('+++', '---'))]
        lines.append(f'EVENTS vs the first pass: {name}, vsyncs {lo_}-{v0}, the lines apart (- the first pass, + the run): '
                     + (f'{len(d_)}' if d_ else 'none') + ''.join(f'\n    {l}' for l in d_[:40]))
    lines.append(f'EVENTS vs the first pass: {name}, vsyncs {f_lo}-{f_hi} (switches run/first pass, interrupts taken '
                 f'run/first pass): ' + ('the same' if not rows else ', '.join(rows[:12]) + f' ({len(rows)} vsyncs apart)'))


def pcsx2_determinism(args, game, lines):
    """(02/01/2027, rule 4; B125-B128: from the same vsync, passes started from different states read the screen word
    0x6 or 0xc at the hold of vsync 18500, the reference's log 7) --pcsx2-determinism V: PCSX2's EE memory at vsync V
    dumped three times, from the reference's state just before V, from the one before that, and from the boot (PCSX2
    free up to a few vsyncs before V, then held once and let through to V); the three compared word by word"""
    import struct as _st
    args.no_window_cache = True  # each dump made now, never a kept one
    commit = pcsx2_commit()
    ref = os.path.join(game['runs'], 'reference', args.name, commit)
    states = os.path.join(ref, 'states')
    v = int(args.pcsx2_determinism)
    have = sorted(int(f[6:-4]) for f in os.listdir(states) if f.startswith('vsync_') and f.endswith('.p2s')
                  and int(f[6:-4]) % REFERENCE_STATE_EVERY == 0) if os.path.isdir(states) else []
    near = [h for h in have if h <= v - 50]
    starts = ([near[-1]] if near else []) + ([near[-2]] if len(near) > 1 else []) + [None]
    # (B130) --determinism-starts: the starts asked, comma-separated: a state's vsync, boot, or boot+obs (the boot with
    # the first pass's observations: the watched words, the seed's trace, the sound and kernel logs); a start may be
    # named twice (the same start run twice)
    spec = getattr(args, 'determinism_starts', '') or ''
    holds_ = [[] for _ in starts]
    if spec:
        # (B132) START@H1/H2: that start with PCSX2 held once at each vsync H (as the first pass holds it for its
        # pictures and states)
        toks = [t for t in spec.split(',') if t]
        holds_ = [[h for h in t.split('@', 1)[1].split('/') if h] if '@' in t else [] for t in toks]
        toks = [t.split('@', 1)[0] for t in toks]
        starts = [None if t.split('+')[0] == 'boot' else int(t.split('+')[0]) for t in toks]
        obs_ = [t.endswith('+obs') for t in toks]  # (B136) S+obs too: a state's start with the observations
    else:
        obs_ = [False] * len(starts)
    # (B163: a new PCSX2, no reference yet, the first state's load refused) the reference made first when it is missing
    # (kept otherwise: this call only checks it)
    pcsx2_reference(args, game, lines)
    out = os.path.join(game['runs'], f'determinism_{v}')
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    dumps = {}
    for k_, st in enumerate(starts):
        name = ('boot' if st is None else str(st)) + ('+obs' if obs_[k_] else '') + \
            (('@' + '/'.join(map(str, holds_[k_]))) if holds_[k_] else '') + f'#{k_ + 1}'
        wdir = os.path.join(out, name.replace('#', '_').replace('+', '_').replace('@', '_').replace('/', '_'))
        watch_ = [int(a, 16) for a in (getattr(args, 'determinism_watch', '') or '').split(',') if a]
        window = {'dir': wdir, 'from': v, 'to': v, 'names': {v: f'ee_{v}.bin'}, 'start': st, 'no_dense': True,
                  'obs': obs_[k_], 'holds': holds_[k_], 'watch': watch_,
                  'roundtrip': bool(getattr(args, 'determinism_roundtrip', False))}
        pcsx2_reference(args, game, lines, window=window)
        # (B139) the words asked watched (--determinism-watch): their writes in the last 2 vsyncs before V, each run
        wlog = os.path.join(wdir, 'pcsx2_watch_window.txt')
        if watch_ and os.path.isfile(wlog):
            got_ = [l.strip() for l in open(wlog, errors='replace')
                    if (m_ := _re_match(r'frame (\d+) ', l)) and v - 2 <= int(m_.group(1)) <= v]
            lines.append(f'DETERMINISM: {name}: {len(got_)} write(s) of the watched words in vsyncs {v - 2}-{v}'
                         + ''.join(f'\n    {g}' for g in got_[-12:]))
        for h_ in holds_[k_]:
            a_ = os.path.join(wdir, f'scratch_{str(h_).rstrip("!~")}.p2s')
            b_ = a_.replace('.p2s', '_again.p2s')
            if os.path.isfile(a_) and os.path.isfile(b_):
                lines.append(f'ROUNDTRIP at vsync {str(h_).rstrip("!~")} ({name}): saved, loaded again, saved again')
                roundtrip_report(a_, b_, lines)
        # (B159: a follow's window took 14 interrupts a vsync where the first pass took 36) each run's interrupts
        # taken and kernel switches vsync by vsync against the first pass's log: a run must log what the first pass did
        events_vs_first_pass(os.path.join(wdir, 'pcsx2_events.txt'), reference_dir(args, game), name, lines)
        path = os.path.join(wdir, f'ee_{v}.bin')
        if os.path.isfile(path):
            dumps[name] = open(path, 'rb').read()
        else:
            lines.append(f'DETERMINISM: no dump from {name} ({path})')
    names = list(dumps)
    fw_, sw_ = game['anchors']['frame'], game['anchors']['scene']
    for n_ in names:
        d_ = dumps[n_]
        if len(d_) >= max(fw_, sw_) + 4:
            lines.append(f'DETERMINISM: {n_}: the game\'s frame counter {_st.unpack_from("<I", d_, fw_)[0]}, '
                         f'screen 0x{_st.unpack_from("<I", d_, sw_)[0]:x}')
    lines.append(f'DETERMINISM at PCSX2 vsync {v}: EE memory dumped from ' + ', '.join(
        ('the boot' if n == 'boot' else f'the state at {n}') for n in names))
    for i in range(len(names)):
        for j in range(i + 1, len(names)):
            a, b = dumps[names[i]], dumps[names[j]]
            n = min(len(a), len(b)) // 4
            wa, wb = _st.unpack_from(f'<{n}I', a), _st.unpack_from(f'<{n}I', b)
            apart = [k for k in range(n) if wa[k] != wb[k]]
            ranges = []
            for k in apart:
                if ranges and k == ranges[-1][1] + 1:
                    ranges[-1][1] = k
                else:
                    ranges.append([k, k])
            lines.append(f'  {names[i]} / {names[j]}: {len(apart)} word(s) apart in {len(ranges)} range(s)'
                         + ('; ' + ', '.join(f'0x{r[0] * 4:x}-0x{r[1] * 4 + 4:x} ({wa[r[0]]:08x}/{wb[r[0]]:08x})'
                                             for r in ranges[:8]) if ranges else ' (the same)'))
    shutil.rmtree(out, ignore_errors=True)  # (rule 19) 32 MB a dump, said above


ROUNDTRIP_TAGS = {'Gif Unit', 'BIOS', 'cpuRegs', 'Cycles', 'EE-Subsystems', 'IOP-Subsystems', 'MTVU', 'hostHandles',
                  'iopCounters', 'deci2', 'SPRdma', 'SIFdma', 'vuMicroRegs', 'VIF0dma', 'VIF1dma', 'GIFdma', 'IPU',
                  'IPUdma', 'cdvd', 'cdrom', 'InputRecording'}


def roundtrip_report(a_path, b_path, lines):
    """(B141) two states of PCSX2 compared member by member (the zip's files): the bytes apart in each"""
    import zipfile
    try:
        za, zb = zipfile.ZipFile(a_path), zipfile.ZipFile(b_path)
    except (OSError, zipfile.BadZipFile) as e:
        lines.append(f'ROUNDTRIP: states not read ({e})')
        return
    names = sorted(set(za.namelist()) | set(zb.namelist()))
    for n in names:
        try:
            a, b = za.read(n), zb.read(n)
        except KeyError:
            lines.append(f'ROUNDTRIP: {n} in one state only')
            continue
        if a == b:
            continue
        m = min(len(a), len(b))
        apart = [i for i in range(m) if a[i] != b[i]]
        ranges = []
        for i in apart:
            if ranges and i <= ranges[-1][1] + 4:
                ranges[-1][1] = i
            else:
                ranges.append([i, i])
        # (B143) each range named by the section tag before it (PCSX2's FreezeTag: 32 bytes, the name, zeros after)
        import re as _re2
        tags = [(m_.start(), m_.group(1).decode()) for m_ in _re2.finditer(rb'([A-Za-z][A-Za-z0-9 _\-]{2,30})\x00{2}', a)
                if m_.start() % 1 == 0 and m_.group(1).decode() in ROUNDTRIP_TAGS]

        def tag_of(i):
            t_ = [(o, t) for o, t in tags if o <= i]
            return f'{t_[-1][1]}+0x{i - t_[-1][0] - 32:x}' if t_ else 'start'
        lines.append(f'ROUNDTRIP: {n}: {len(apart)} byte(s) apart in {len(ranges)} range(s) (sizes {len(a)}/{len(b)}): '
                     + ', '.join(f'0x{r[0]:x}-0x{r[1]:x} [{tag_of(r[0])}] ({a[r[0]:r[1] + 1][:16].hex()}/'
                                 f'{b[r[0]:r[1] + 1][:16].hex()})' for r in ranges[:24]))
    lines.append(f'ROUNDTRIP: {len(names)} member(s) compared')

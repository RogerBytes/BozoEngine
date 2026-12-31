#!/usr/bin/env python3
"""A play recorded in the port (port.py --record NAME) played again: twice in the port (both runs must be the same:
determinism) and once in PCSX2, each press at its exact frame, then their screenshots side by side.

  python3 replay.py partie1          the record games/<game>/records/partie1 (about 10 minutes; nothing to watch)
  python3 replay.py partie1 --visible   the windows shown

Lined up on the game's logic: each press goes on the same frame counted from the start of its screen as in the port
(the screens read through PINE). A press on a screen standing still also waits, from
that frame on, for PCSX2's picture to be the port's just before it (the port loads faster: a press made as soon as its
menu was there would fall in PCSX2's load and be lost); the presses after it on that screen keep their spacing from it.
A screen the port reached by a press that does not come in PCSX2 gets the press again (RETRIES); one that never comes
stops the replay at once (STOPPED in replay.txt), the screenshots taken so far still put side by side. PCSX2 runs at
full speed between presses and is held on the exact frame for each (paused, frame by frame up to it: probe.py's way,
its hotkeys on a second virtual pad). Screenshots: SHOT_AFTER frames into each screen, and
every SHOT_EVERY frames in the long ones (a match), the same moments on all three runs.

Written to results/<game>/replay_<NAME>/: replay.txt (each press's frame on both sides, the screens, the verdicts),
determinism.txt (the port's two runs compared: pictures and screens), and for each screenshot <n>_<name>.png: PCSX2's
picture beside the port's.
"""
import datetime
import glob
import hashlib
import collections
import json
import pickle
import os
import re
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bench_game  # noqa: E402
import probe  # noqa: E402
import ps2_disc  # noqa: E402
import vpad  # noqa: E402
from pine import Pine  # noqa: E402

CONTROL_PRODUCT = 0x5344
TRANSIENT = 8       # a screen this many frames long or less is passed through, not an anchor
PAD_LATER = False  # pad changes a frame later in a lined-up match: tried 14/12 and 15/12 (test 558: the first press
                   # of the match then not taken). Off: PCSX2's game copies the pad a frame before the port's (557), and
                   # takes it in its logic at the same frame as the port's
PRESS_RETRY_FRAMES = 4
UNTIL_TAKEN_TRIES = 60
CHECKPOINTS = True     # C1: PCSX2's state kept at each new screen and every CHECKPOINT_EVERY frames of a match
CHECKPOINT_EVERY = 300  # (21/12, Harry: denser ones cost disk and time for nothing; a tracing gets its own at its window, made when needed)
DEFAULT_OPTIONS = (('--follow-all',), ('--stop-on-divergence', '20'), ('--field-per-frame',), ('--no-press-retry',),
                   ('--press-until-taken',), ('--pcsx2-set', 'EmuCore/Speedhacks/EECycleRate=1'), ('--auto-resume',),
                   ('--pcsx2-shot-later', '1'))
PRUNE_HOURS = 2
PHASE_NEAR_BEFORE, PHASE_NEAR_AFTER = 5, 60  # (19/12, A2) the report's differences near a phase change
CACHE_KEEP = 24  # (19/12) the port's passes the cache keeps: a test makes up to 6 per record
RAM_MINUTES = 30  # (19/12) the memories of PCSX2's runs and of the traces' passes, kept that long
KEEP_RUNS = 20  # (19/12: 40, the disk full: the trace runs hold 30 memories of 32 MB each) run folders kept at least (a test makes up to 9: the port's passes, PCSX2's, the analysis)
KEEP_CP_KEYS = 2  # (19/12: 4, the disk full) checkpoint folders (one per set of options) kept per record, the most recently used
KEEP_RESULTS = 3  # a record's results kept: the newest and the 2 before (replay_<record>.<date>)
HELD_WAIT = 900  # (22/12) seconds a frame may take in PCSX2 (its watches over all the RAM) before the run stops
PADTABLE_WINDOW = 3  # padtable: the frames each way whose entries are kept written
# The table's size (16/12, test 601: the stub and table at 0x1d7fe00, thought free, overwritten by the game at the
# fight's first hit, its call then into garbage: PCSX2 hung; now in the dead body of the skipped 0x153ef0, 784 bytes:
# 64 entries, the frames around the one played rewritten each frame)
PADTABLE_MASK = 0x3F
PADTABLE_SHIFT = 1  # padtable: the clock's entry the port's bytes of the next frame (16/12, tests 563-565)
MENU_SHIFT = 30  # menu_frame_check: the port's frames searched for PCSX2's menu state
PADREAD_FORCE = [False]  # replay.py --padread: a '# padread' line of state.txt used too
SPACING_RULE = False  # two pad changes kept at least as far apart in PCSX2's frames as in the port's: off (559)
PHASE_GRACE = 20  # check_state: frames after a phase change where a few words apart are given from the port
PHASE_GIVE_WORDS = 16  # (16/12, 578: 10 at 1327, the six intro flags of 1295 again and the inputs they hold)
STUCK_ADVANCES = 5  # frame advances in a row with PCSX2's frame counter still: a stop (Stuck)
STUCK_SECONDS = 60
KEEP_GOING_MAX = 100000  # differences given from the port before the run is stopped (--no-keep-going: at the first); all counted and reported
PHASE_WAIT = 30  # check_state: frames looked back for the phase word's value before the port's change
PHASE_WAIT_MAX = 900  # frames PCSX2 is played on alone at most to reach the port's phase (16/12, test 605: the load
# before the next fight's intro at 4096 longer than 30 frames in PCSX2, the rest of the recording a few frames apart)
PHASE_RUNNING = 60  # (25/12, A303) frames of PCSX2's match clock moving by one that end a phase wait: its fight goes on
PHASE_GIVES = 3  # check_state: times words are given after one phase change
PHASES = []  # state.txt "phase" lines (load_phases), set in main
CP_VERSION = 30  # (28/12, 30: the films' clock and end from their sound (PS2X_SOFDEC_PREP); 29: the films' Sofdec preparation (SC3_SOFDEC_PREP); 28: the port's sticks at rest 0x7f with PS2X_PAD_PCSX2; 27: a checkpoint loaded again in the run that saved it; 26: MTVU off; 25: PCSX2 held after the vsync counter's mode is set; 24: PCSX2 held at the end of VSyncStart, its states saved there; 23: the port's states keep the PCSX2-exact drive; 22: the recording's seed given to PCSX2 at the boot; 21: nothing given at the first press any more; 20: the pad moments' state in them; 19: a spaced first direction not waited for; 18: every moment of a screen spaced from its last pad moment; 17: presses spaced from the last pad moment on the same screen; 21/12, 16: saved by passes that gave float words or their port values, resumed by others: out of step at once at 1514, 1809); raised by hand: every checkpoint dropped (20/12, 14: saved by A010, PCSX2 from the boot beside the port's passes from a state, out of step at the character select; 19/12, 13: some saved while PCSX2 moved, 942; 17/12, 12: PCSX2 had its FPU and VU0 rounding at nearest, left by a --pcsx2-set not put back, 714; 16/12, 10: the logic key's stub, 631; 9: the read stub without its frame record, 627; 8: the read key's anchor not in them, 610; 7: the phase wait capped at 30 frames, 605; 3: those after the padtable came on held the 8-pad stub, 595; 4: the port's pointers given at the fight's start, 598; 5: the stub now makes player 1's own read too, 600)
EARLIER_SLACK = 5  # frames a resumed run may diverge before the whole run (15/12: 1160 and 1161)
FULL_EVERY = 10       # --auto-resume: one run in this many from the boot
MENU_COUNTERS = (0x531170, 0x509f38, 0x473e08, 0x4f2eec)  # A0: candidates for lining a menu screen on its logic
SKIP_PAST_PRESSES = False  # a press PCSX2 went past after a press pressed again: not made (tests 413-429). Off since
                           # PCSX2's frame is found by its state (430: START at 1313 not made, the port's 1296 event missing)
UNTIL_TAKEN_SPAN = 150  # the port's frames after the press searched for PCSX2's state, after each press again
UNTIL_TAKEN_LINE = 1  # after a press pressed again: PCSX2 about to play the port's frame of the same clock + this (14/12,
                      # test 416: + 1, the press at 1313 then reached PCSX2's game a frame before the port's; 417: + 2,
                      # PCSX2 then a frame past that press; 418: + 0, the state never the port's until 1368. Kept at
                      # + 1, the presses after it made a frame later instead: pad_late)
PAD_LATE_AFTER_RETRY = False  # the first press after a press pressed again made a frame later: tried (tests 420-424),
                              # no gain (at 1313 PCSX2 differs before the press itself). Off.
UNTIL_TAKEN_WORDS = 16  # --press-until-taken only when this few words differ (14/12: the intro's START, 13 words, the
                        # press's own flags; 48 at 1313: the fighter otherwise, not a press not taken)  # --press-until-taken: a press of the match pressed again this many times at most  # a match's press tried again when PCSX2 differs this many frames after it at most
MARGIN = 8          # PCSX2 paused this many frames before a press, then advanced frame by frame to it
CLOSE = 40          # presses this close stay paused between them (frame by frame) instead of running
SHOT_AFTER = 120    # a screenshot this many frames into each screen
SHOT_EVERY = 300    # and every this many frames in screens this long or longer
GATE_GAP = 30       # a press this many frames or more after the one before waits for PCSX2 to be where the port was
STILL_BEFORE = 10   # a screen standing still: its picture this many frames before the press nearly the same
GATE_MAX = 26       # (its fixed parts this close to the port's, 0-255, and no longer getting closer: the same menu 10-22, another one or a load 34 and up)
FIXED_DIFF = 6      # a pixel of the port's picture that changes less than this in STILL_BEFORE frames: a fixed part
FIXED_DARK = 16     # and brighter than this (a black part would also match a black load)
MENU_SHARE = 0.1    # a press on a menu waits for its picture with this share of fixed parts or more (its frame, its text)
FIXED_SHARE = 0.35  # a press waits when its picture is at least this share fixed parts (a menu 0.6-0.9; a match 0.1-0.25: never waits;
                    # 15/12: 0.39 for the Solo book still fading in, on 0.5.0 opened faster in the port than in PCSX2)
RETRY_AFTER = 120   # a screen the port reached by a press, still not there in PCSX2 this many frames after: pressed again
RETRIES = 5
GATE_FRAMES = 300   # nor more than this many of PCSX2's frames (a screen's own timer: the title's demo)
GATE_SECONDS = 20   # at most this long waiting for a press's picture
CURSOR_AFTER = 4    # PCSX2 run this many frames after a direction pressed again, before its cursor is read
CURSOR_SETTLE = 20  # the port's memory after a screen's last direction, its cursor settled
LIT_SHARE = 0.85    # a menu press on a picture fading in: PCSX2's at least this bright for the port's (its fade done)
SETTLED_FRAMES = 15 # a menu's words standing still this long: set up, its first direction can go
CLOCK_WORDS = 200   # in-game counters (+1 a frame) read in PCSX2 to put a press on the port's frame exactly
CLOCK_SPAN = 120    # a counter this far from the port's value or nearer is taken (a whole-run counter is far off)
MATCH_SPAN = 2      # --match: the port's frames compared with PCSX2's memory, this many either side of the expected one
CLOCK_AGREE = 3     # the counters' frame taken only this near the screen's own count (14/12: menu counters misled)
FOLLOW_AFTER = 60   # frames after each press given the random state: PCSX2 frame by frame, the port's state each frame
ANCHOR_AFTER_PRESS = 120  # a screen this soon after a press: its random state given at its first frame
DRAW_SETTLE = 4     # frames a draw may take to write all its words
DRAW_STEPS = 600    # frames PCSX2 is taken one by one, the random state held, waiting for its draw
DRAW_WINDOW = 30    # the port's draw looked for up to this many frames after the screen's first frame
ANCHOR_STEPS = 600  # frames PCSX2 is taken one by one to a screen whose first frame gets the random state
CURSOR_LARGEST = 4096  # a cursor's word stays below this
CURSOR_STEP = 16    # and moves by at most this much a direction
PAD_SETTLE = 0.25   # seconds between a change of the virtual pad and the next frame let go (PCSX2 paused)
GAME_RAND = False  # (25/12, A343) the port runs the game's own libc (PS2X_NO_NATIVE=libc...): its rand too, not the engine's
NO_TOLERANCE = False  # (21/12, Harry: the tolerances hid real errors) --no-tolerance: nothing left out, nothing given
FLOAT_DRIFT = None  # --float-drift REL: floats of one sign at most REL apart (relative), left out as drift
FLOAT_DRIFT_STEP = 1e-3  # with it: two floats at most this far apart (absolute)
FLOAT_DRIFT_ABS = 1e-4  # with it: two floats both this close to zero, whatever their signs (751: 0x4d9930 at 1536,
                        # 34800000 / b4000000, the same near-zero speed on either side of zero)
RESYNC_ULPS = 64    # --resync: a float this many last-bit steps from the port's is the same number computed otherwise
NOTE_WORDS = 2  # --stop-on-divergence: words apart noted instead of a stop, the rest the same
CHECK_SHIFT = 30    # --stop-on-divergence: PCSX2's memory the port's of a frame this far before or after: caught up
CLOCK_MOVE = 4      # a match's clock this many frames apart at most is a frame PCSX2's logic did not run (moved)
DIVERGE_AFTER = 15  # --stop-on-divergence: the clocks still that far apart this many frames later
MATCH_PRESSES = 30  # a screen with more presses than this is a match: its presses put on the game's own counters
COUNTER_VOTES = 3   # counters that must agree to move a press in a match
CURSOR_PRESSES = 12 # cursors looked for on screens with at most this many direction presses (a menu, not a match)
CURSOR_WORDS = 64   # more words than this moving with the presses: no cursor told apart (the check left out)
CURSOR_TRIES = 8    # a direction not taken by PCSX2 (still loading): pressed again up to this many times
DIRECTIONS = {'UP': 'Y', 'DOWN': 'Y', 'LEFT': 'X', 'RIGHT': 'X'}


class Desync(Exception):
    """PCSX2 no longer on the recording's way (a screen that never came)."""


class BadResume(Exception):
    """(21/12) words apart within 5 frames of the checkpoint resumed from: that checkpoint not to be trusted."""


class Stuck(Exception):
    """PCSX2's frame counter standing still (16/12, test 591: the run hung 30 min at the port's frame ~1660, no line
    written): the run stopped and said, not left waiting."""


# The port's pictures kept around each screenshot, PCSX2's picture matched among them (15/12: f - 1..f + 1; 17/12, test
# 655: f - 4..f + 1 tried, the closest at the window's end, 3643 for 3647: PCSX2's camera at 3647 is none of the port's,
# its memory apart (test 654, 0x46ea50...), not a picture late: back to f - 1..f + 1)
SHOT_SPAN = range(-1, 2)


class Diverged(Exception):
    """--stop-on-divergence: PCSX2's match clock this far from the port's (the match went otherwise)."""


def screen_triggers(anchors, presses):
    """{screen index: (button, held, frames from the press to the screen in the port)} for the screens the port reached
    by a press (the last one on the screen before, at most 10 frames before it; the D-pad left out)."""
    out = {}
    for k in range(1, len(anchors)):
        start, frame = anchors[k - 1][0], anchors[k][0]
        near = [(f, b, h) for f, b, h in presses if start < f <= frame and frame - f <= 10 and b not in DIRECTIONS]
        if near:
            f, b, h = near[-1]
            out[k] = (b, h, frame - f)
    return out


def fixed_parts(before, at):
    """The fixed parts of the port's picture just before a press (a menu, its text; not a moving background: that one
    follows time, not the game's logic, and differs in PCSX2 at the same frame): a mask (255 fixed), its share."""
    from PIL import ImageChops
    still = ImageChops.difference(before, at).point(lambda v: 255 if v < FIXED_DIFF else 0)
    lit = before.point(lambda v: 255 if v > FIXED_DARK else 0)
    mask = ImageChops.multiply(still, lit)
    share = sum(1 for v in mask.getdata() if v) / (mask.width * mask.height)
    return mask, share


def masked_difference(reference, picture, mask, offset):
    """Mean difference (0-255) over the mask, the picture moved by offset."""
    from PIL import ImageChops, ImageStat
    import shots as pictures
    dx, dy = offset
    w, h = pictures.FRAME_SIZE
    box_a = (max(0, dx), max(0, dy), w + min(0, dx), h + min(0, dy))
    box_b = (max(0, -dx), max(0, -dy), w + min(0, -dx), h + min(0, -dy))
    diff = ImageChops.difference(reference.crop(box_a), picture.crop(box_b))
    return ImageStat.Stat(diff, mask.crop(box_a)).mean[0]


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
        m = re.match(r'random\s+(\*?)0x([0-9a-fA-F]+)(?:\+0x([0-9a-fA-F]+))?\s+(\d+)', line)
        if m:
            native = bool(re.search(r'\bnative-rand\b', line.split('#')[0]))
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
        m = re.match(r'decided\s+0x([0-9a-fA-F]+)\s+(\d+)', line)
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
        m = re.match(r'skip\s+0x([0-9a-fA-F]+)\s*([^#]*)', line)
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
        m = re.match(r'seed\s+0x([0-9a-fA-F]+)\s+\$?([a-z0-9]+)\s+0x([0-9a-fA-F]+)\s*([^#]*)', line)
        if m:
            out.append((int(m.group(1), 16), m.group(2), int(m.group(3), 16), m.group(4).strip()))
    return out


MIPS_REGISTERS = ['zero', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7',
                  's0', 's1', 's2', 's3', 's4', 's5', 's6', 's7', 't8', 't9', 'k0', 'k1', 'gp', 'sp', 'fp', 'ra']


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
                m = re.match(r'\[bench\] seed 0x([0-9a-f]+) a0 0x([0-9a-f]+)', line)
                if m:
                    with open(seed_file(args), 'w') as out:
                        out.write(f'seed 0x{m.group(1)} 0x{m.group(2)}\n')
                    print(f'  the recording\'s seed (the port\'s boot): 0x{m.group(2)}', flush=True)
                    return
    except OSError:
        pass


def recording_seeds(args):
    """{function: value} of seed.txt, or {}."""
    out = {}
    try:
        for line in open(seed_file(args)):
            m = re.match(r'seed 0x([0-9a-f]+) 0x([0-9a-f]+)', line)
            if m:
                out[int(m.group(1), 16)] = int(m.group(2), 16)
    except OSError:
        pass
    return out


def seed_pnach(seeds, values):
    lines = ['// The bench (tools/bench/replay.py): the recording\'s random seed, made by the port at its boot.']
    for instruction, register, function, what in seeds:
        value = values[function]
        lines.append(f'// {what or "seed"}: {register} = 0x{value:x}')
        word = 0x24000000 | (MIPS_REGISTERS.index(register) << 16) | (value & 0xffff)
        lines.append(f'patch=1,EE,{instruction:08X},word,{word:08X}')
    return '\n'.join(lines) + '\n'


def skip_pnach(skips):
    """The .pnach lines of the skips (a patch applied at every frame, from PCSX2's documented pnach format)."""
    lines = ['// The bench (tools/bench/replay.py): game functions made to return at once, as in the port (PS2X_SKIP).']
    for address, what in skips:
        lines.append(f'// {what or "skip"}')
        for i, word in enumerate(SKIP_WORDS):
            lines.append(f'patch=1,EE,{address + 4 * i:08X},word,{word:08X}')
    return '\n'.join(lines) + '\n'


def load_resync(path):
    """[(address, size)] of the memory --resync lays the port's floats over (games/<game>/state.txt: "resync <address>
    <size> [what]", the match's own objects), or [] (all the memory)."""
    if not os.path.isfile(path):
        return []
    out = []
    for line in open(path, encoding='utf-8'):
        m = re.match(r'resync\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', line)
        if m:
            out.append((int(m.group(1), 16), int(m.group(2), 16)))
    return out


def load_pad(path):
    """The address of the game's copy of the pad's buttons (games/<game>/state.txt: "pad <address> [what]"), or None:
    read at every frame on both sides (the port's run 2, PCSX2 when stepped frame by frame) to see whether each press
    reaches the game at the same frame."""
    if not os.path.isfile(path):
        return None
    for line in open(path, encoding='utf-8'):
        m = re.match(r'pad\s+0x([0-9a-fA-F]+)', line)
        if m:
            return int(m.group(1), 16) & ~3
    return None


def load_clock(path):
    """(address, size) of a match's own clock (games/<game>/state.txt: "clock <address> <size> [what]"), or None: a
    count the game's logic adds 1 to at each of its frames in a match. Each press of a match is made when PCSX2's
    clock is the port's at the frame before it."""
    if not os.path.isfile(path):
        return None
    for line in open(path, encoding='utf-8'):
        m = re.match(r'clock\s+0x([0-9a-fA-F]+)\s+(\d+)', line)
        if m:
            return int(m.group(1), 16), int(m.group(2))
    return None


def load_checks(path):
    """[(address, bytes)] of the blocks compared at every frame of a match (games/<game>/state.txt: "check <address>
    <bytes> [what]"): the run stopped at the first frame where PCSX2's differ from the port's (--stop-on-divergence)."""
    out = []
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'check\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', line)
            if m:
                a, n = int(m.group(1), 16), int(m.group(2), 16)
                out.append((a & ~7, ((a & 7) + n + 7) // 8 * 8))
    return out


OBSERVE_LAG = 12  # frames each way an observed block apart is looked for in the port's
OBSERVE_BLOCKS = []  # (address, bytes, name): compared at every frame, never given (state.txt "observe")
OBSERVED = {}        # address -> {'first': (frame, offset, PCSX2's word, the port's), 'frames': n}


def load_observes(path):
    """[(address, bytes, name)] of blocks compared at every frame of a match but never given to PCSX2 (games/<game>/
    state.txt: "observe <address> <bytes> [what]", 18/12: the camera, whose values given broke PCSX2's match in test
    660): the first frame each differs (floats as in the checks) and how many frames, in the report."""
    out = []
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'observe\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\s*(\S*)', line)
            if m:
                a, n = int(m.group(1), 16), int(m.group(2), 16)
                out.append((a & ~7, ((a & 7) + n + 7) // 8 * 8, m.group(3) or ''))
    return out


def load_timers(path):
    """[(address, bytes)] of counters the game moves by the time a frame took, not by its logic (games/<game>/state.txt:
    "timer <address> <bytes> [what]"): inside a check block, given from the port to PCSX2 at each compared frame
    (as the random state is), so the game reads the same on both sides. "loaded <address> <bytes> [what]" lines too:
    words a load sets, the port's load done before a press and PCSX2's after it (15/12, 0x4d7828), given the same way."""
    out = []
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'(?:timer|loaded)\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', line)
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
    folders = [os.path.join(runs, f) for f in os.listdir(runs) if f not in ('checkpoints', 'port_states', 'reference',
                                                                            'follow')]
    # (29/12, the new circuit's folders) PCSX2's references: only the one of the bench's PCSX2 now, per recording (a
    # reference of an older PCSX2 is never read again); the follows' tracing memories (about 2 GB) past RAM_MINUTES
    ref_root = os.path.join(runs, 'reference')
    if os.path.isdir(ref_root):
        now_commit = pcsx2_commit()
        for name in os.listdir(ref_root):
            for commit in os.listdir(os.path.join(ref_root, name)):
                path = os.path.join(ref_root, name, commit)
                if commit != now_commit and os.path.isdir(path):
                    shutil.rmtree(path, ignore_errors=True)
                    gone_new.append(path)
    follow_root = os.path.join(runs, 'follow')
    if os.path.isdir(follow_root):
        for name in os.listdir(follow_root):
            trace = os.path.join(follow_root, name, 'trace')
            if os.path.isdir(trace) and os.path.getmtime(trace) < time.time() - RAM_MINUTES * 60:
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


def load_padread(path):
    """(call, buffer, bytes) of the game's read of the pad (games/<game>/state.txt: "padread <call's address> <buffer>
    <bytes> [what]"), or None: in PCSX2 once a match is lined up, the call made to return at once (1) and the buffer
    written by the bench before each frame with the port's bytes of that frame (15/12: PCSX2's pad, a virtual one,
    read by its game 0 or 1 frame after the bench set it: a one-frame press lost at 1770)."""
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'#?\s*padread\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\s+(\d+)', line)
            if m and line.lstrip().startswith('#') and not PADREAD_FORCE[0]:
                continue
            if m:
                return int(m.group(1), 16), int(m.group(2), 16), int(m.group(3))
    return None


def load_padtable(path):
    """games/<game>/state.txt "padtable <call> <buffer> <bytes> <clock> <table> <stub> [what]": the game's read of the
    pad (call) made to go to a stub the bench writes at <stub>, which copies the table's entry for the match's clock
    (its halfword at <clock>) into the buffer. The table, at <table>, holds the port's pad bytes by the clock's value
    for the phase PCSX2 is in (rewritten at each phase). The pad then by the game's own clock, wherever PCSX2 was
    paused (15/12-16/12: the virtual pad 0 or 1 frame off; padread, written by the bench between frames, too)."""
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'padtable' + r'\s+0x([0-9a-fA-F]+)' * 2 + r'\s+(\d+)' + r'\s+0x([0-9a-fA-F]+)' * 3, line)
            if m:
                return tuple(int(m.group(i), 16) if i != 3 else int(m.group(i)) for i in range(1, 7))
    return None


def padtable_tick_stub(tick, table):
    """padtick's stub: t1 = the game's frame counter (a word at <tick>) & 0xFFF; t2 = table + t1 * 8; the buffer (a2)
    gets its 8 bytes; v0 = 1."""
    def hi_lo(a):
        return ((a + 0x8000) >> 16) & 0xFFFF, a & 0xFFFF
    kh, kl = hi_lo(tick)
    th, tl = hi_lo(table)
    return [0x3C080000 | kh,                    # lui t0, hi(tick)
            0x8D090000 | kl,                    # lw t1, lo(tick)(t0)
            0x31290000 | PADTABLE_MASK,         # andi t1, t1, mask
            0x000948C0,                         # sll t1, t1, 3
            0x3C0A0000 | th,                    # lui t2, hi(table)
            0x254A0000 | tl,                    # addiu t2, t2, lo(table)
            0x01495021,                         # addu t2, t2, t1
            0x8D4B0000, 0x8D4C0004,             # lw t3, 0(t2); lw t4, 4(t2)
            0xACCB0000, 0xACCC0004,             # sw t3, 0(a2); sw t4, 4(a2)
            # the reads counted in the word before the table (16/12: does the game read the pad while it loads? the
            # TAS way, inputs by read rather than by frame, works only if it does not)
            0x3C0A0000 | th,                    # lui t2, hi(table)
            0x8D4B0000 | ((tl - 16) & 0xFFFF),  # lw t3, lo(table) - 16(t2)
            0x256B0001,                         # addiu t3, t3, 1
            0xAD4B0000 | ((tl - 16) & 0xFFFF),  # sw t3, lo(table) - 16(t2)
            0x03E00008, 0x24020001]             # jr ra; addiu v0, zero, 1


def padtable_read_stub(table, frame_counter=None, logic=None):
    """--pad-key read's stub: player 1's reads counted (the word 16 bytes before the table), the entry the count & 0xFFF:
    the port's pads taken one per read, in order, as the TAS tools carry a movie from one emulator to another (a read
    the game skips while it loads takes nothing)."""
    th, tl = ((table + 0x8000) >> 16) & 0xFFFF, table & 0xFFFF
    return [0x3C0A0000 | th, 0x254A0000 | tl,          # lui t2, hi(table); addiu t2, t2, lo(table)
            0x8D4CFFF0, 0x258C0001, 0xAD4CFFF0,        # lw t4, -16(t2); addiu t4, t4, 1; sw t4, -16(t2)
            ] + ([0x3C0B0000 | (((frame_counter + 0x8000) >> 16) & 0xFFFF),  # lui t3, hi(frame counter)
                  0x8D6B0000 | (frame_counter & 0xFFFF),                   # lw t3, lo(frame counter)(t3)
                  0xAD4BFFEC]                                              # sw t3, -20(t2): the frame of this read
                 if frame_counter is not None else []) + (
            # --pad-key logic (16/12, tests 628-631): the entry the game's count of its logic frames (a frame PCSX2's
            # logic did not run reads the same entry again), kept 24 bytes before the table
            [0x3C0B0000 | (((logic + 0x8000) >> 16) & 0xFFFF), 0x8D6B0000 | (logic & 0xFFFF),  # lw t3, logic counter
             0xAD4BFFE8, 0x31690000 | PADTABLE_MASK]                                          # sw t3, -24(t2); andi t1, t3, mask
            if logic is not None else [0x31890000 | PADTABLE_MASK]) + [                       # andi t1, t4, mask
            0x000948C0, 0x01494821,                    # sll t1, t1, 3; addu t1, t2, t1
            0x8D2B0000, 0x8D2C0004,                    # lw t3, 0(t1); lw t4, 4(t1)
            0xACCB0000, 0xACCC0004,                    # sw t3, 0(a2); sw t4, 4(a2)
            0x03E00008, 0x24020001]                    # jr ra; addiu v0, zero, 1


def padtable_hold_stub(clock, tick, table):
    """padhold's stub: the entry (clock * 8 + d) & 0xFFF, d the pad reads (counted by the stub) since the clock last
    changed, 7 at most: the clock's entries as before, and a held clock (16/12, test 580: 0 from 1509 to 1514) one
    entry a frame. The clock and the counter at its change kept in the two words 32 and 28 bytes before the table."""
    def hi_lo(a):
        return ((a + 0x8000) >> 16) & 0xFFFF, a & 0xFFFF
    ch, cl = hi_lo(clock)
    kh, kl = hi_lo(tick)
    th, tl = hi_lo(table)
    t0, t1, t2, t3, t4, t5, t6, t7 = 8, 9, 10, 11, 12, 13, 14, 15

    def i_type(op, rs, rt, imm):
        return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF)

    def r_type(rs, rt, rd, shamt, funct):
        return (rs << 21) | (rt << 16) | (rd << 11) | (shamt << 6) | funct
    lui = lambda rt, imm: i_type(0x0F, 0, rt, imm)
    w = [lui(t0, ch), i_type(0x25, t0, t1, cl),                  # lhu t1, clock
         lui(t2, th), i_type(0x09, t2, t2, tl),                  # t2 = table
         i_type(0x23, t2, t3, -32),                              # lw t3, -32(t2): the clock kept
         # (16/12, test 585: the frame counter counts vertical blanks, 2 in a frame PCSX2's logic was late, a press
         # then read a frame early: the stub's own calls counted instead, one per pad read, the TAS way)
         i_type(0x23, t2, t4, -16), i_type(0x09, t4, t4, 1),     # lw t4, -16(t2); addiu t4, t4, 1
         i_type(0x2B, t2, t4, -16),                              # sw t4, -16(t2): the pad reads counted
         i_type(0x04, t1, t3, 3), 0,                             # beq t1, t3, +3; nop
         i_type(0x2B, t2, t1, -32), i_type(0x2B, t2, t4, -28),   # sw t1, -32(t2); sw t4, -28(t2)
         i_type(0x23, t2, t6, -28), r_type(t4, t6, t6, 0, 0x23), # lw t6, -28(t2); subu t6, t4, t6
         i_type(0x0B, t6, t7, 8),                                # sltiu t7, t6, 8
         i_type(0x05, t7, 0, 2), 0,                              # bne t7, zero, +2; nop
         i_type(0x09, 0, t6, 7),                                 # addiu t6, zero, 7
         r_type(0, t1, t1, 3, 0x00), r_type(t1, t6, t1, 0, 0x21),  # sll t1, t1, 3; addu t1, t1, t6
         i_type(0x0C, t1, t1, PADTABLE_MASK), r_type(0, t1, t1, 3, 0x00),  # andi t1, t1, mask; sll t1, t1, 3
         r_type(t2, t1, t1, 0, 0x21),                            # addu t1, t2, t1
         i_type(0x23, t1, t3, 0), i_type(0x23, t1, t4, 4),       # lw t3, 0(t1); lw t4, 4(t1)
         i_type(0x2B, 6, t3, 0), i_type(0x2B, 6, t4, 4),         # sw t3, 0(a2); sw t4, 4(a2)
         0x03E00008, 0x24020001]                                 # jr ra; addiu v0, zero, 1
    return w


def padhold_index(values, g):
    """The padhold entry of the port's frame g: (clock * 8 + frames since it changed, 7 at most) & 0xFFF."""
    c = values[g]
    d = 0
    while d < 7 and g - d - 1 in values and values[g - d - 1] == c:
        d += 1
    return (c * 8 + d) & PADTABLE_MASK


def load_padhold(path):
    """games/<game>/state.txt "padhold <frame counter> [what]": the padtable by the match's clock, a held clock told apart
    by the frame counter (padtable_hold_stub)."""
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'padhold\s+0x([0-9a-fA-F]+)', line)
            if m:
                return int(m.group(1), 16)
    return None


def load_padtick(path):
    """games/<game>/state.txt "padtick <address> [what]": the padtable keyed by the game's frame counter there (a word
    counting every frame) instead of the match's clock (16/12, test 580: the clock held at 0 for 6 frames at 1509, one
    entry for six frames' pads)."""
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'padtick\s+0x([0-9a-fA-F]+)', line)
            if m:
                return int(m.group(1), 16)
    return None


def padtable_stub(clock, table, shift=0):
    """The stub's words: t1 = clock halfword (+ shift: --padtable-shift); t2 = table + t1 * 8; the buffer (a2) gets
    its 8 bytes; v0 = 1."""
    def hi_lo(a):
        return ((a + 0x8000) >> 16) & 0xFFFF, a & 0xFFFF
    ch, cl = hi_lo(clock)
    th, tl = hi_lo(table)
    return [0x3C080000 | ch,                    # lui t0, hi(clock)
            0x95090000 | cl,                    # lhu t1, lo(clock)(t0)
            0x25290000 | (shift & 0xFFFF),      # addiu t1, t1, shift
            0x000948C0,                         # sll t1, t1, 3
            0x3C0A0000 | th,                    # lui t2, hi(table)
            0x254A0000 | tl,                    # addiu t2, t2, lo(table)
            0x01495021,                         # addu t2, t2, t1
            0x8D4B0000, 0x8D4C0004,             # lw t3, 0(t2); lw t4, 4(t2)
            0xACCB0000, 0xACCC0004,             # sw t3, 0(a2); sw t4, 4(a2)
            0x03E00008, 0x24020001]             # jr ra; addiu v0, zero, 1


def load_phases(path):
    """[(address, bytes)] of words telling the game's phase (games/<game>/state.txt: "phase <address> <bytes> [what]",
    inside a check block): while one differs, a phase changed on one side first."""
    out = []
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'phase\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', line)
            if m:
                out.append((int(m.group(1), 16), int(m.group(2), 16)))
    return out


def load_phase_state(path):
    """[(address, bytes)] of the game's state given from the port when PCSX2 reaches a phase later than the port
    (games/<game>/state.txt: "phasestate <address> <bytes> [what]"; 16/12, tests 575-577: the match's intro 6 or 7
    frames longer in PCSX2, its loads, the fighters then otherwise at the fight's start)."""
    out = []
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            m = re.match(r'phasestate\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', line)
            if m:
                out.append((int(m.group(1), 16), int(m.group(2), 16)))
    return out


def load_vblank(path):
    """[address] of the game's count of vertical blanks (games/<game>/state.txt: "vblank <address> [<address>...]
    [what]"): +1 a field in both, but now and then +2 in a frame of the port (its accounting of a frame's cycles, 14/12:
    0x473e10 at the port's 1074, the match's start, +1 in PCSX2), every count of time in the game then a field apart.
    Before PCSX2 plays such a frame, the fields more the port counted are added to PCSX2's."""
    if os.path.isfile(path):
        for line in open(path, encoding='utf-8'):
            if re.match(r'vblank\s', line):
                return [int(w, 16) for w in re.findall(r'0x([0-9a-fA-F]+)', line)]
    return []


ANALYSIS_REGION = (0x100000, 0x2000000)  # the game's memory compared at a stop (its program, data and heap)
ANALYSIS_SHOWN = 40  # suspect words listed
DATA_REGION = (0x100000, 0x2000000)  # without the disc's layout: the whole memory (the game's data: .data to the ELF's end)


def analyse_stop(args, game, script_path, lines, timers):
    """At a stop (--stop-on-divergence): the whole of the game's memory compared, both sides, at the stop and where the
    match was lined up. Words apart at the stop and not at the lining up (nor pointers, a float's last bits or the
    timers) are the suspects, listed by block, with both values then and at the start. The port's memory from a run
    of its own (port.py --ram, the same options)."""
    run, at = args._diverged
    lined = args._lined
    print('analysis of the stop: the port\'s memory at the same frames ...', flush=True)
    port_run, _ = port_replay(args, game, script_path, at + 2, [], f'replay-{args.name}-analysis', ram=[lined - 1, at - 1])
    try:
        x1 = open(os.path.join(run, 'ram', f'pcsx2_diverged_{at}.bin'), 'rb').read()
        p1 = open(os.path.join(port_run, 'ram', f'ram_{at - 1}.bin'), 'rb').read()
    except OSError as e:
        lines.append(f'analysis of the stop: a memory missing ({e})')
        return
    # the lining up's memories: none in a run resumed from a checkpoint (16/12, test 612: the analysis and the "why"
    # skipped for it); then the words apart at the stop all listed
    try:
        x0 = open(os.path.join(run, 'ram', f'pcsx2_lined_{lined}.bin'), 'rb').read()
        p0 = open(os.path.join(port_run, 'ram', f'ram_{lined - 1}.bin'), 'rb').read()
    except OSError:
        x0, p0 = bytes(len(x1)), bytes(len(p1))
        lines.append('analysis of the stop: no memory of the lining up (a resumed run): the words apart at the stop '
                     'all listed, their values then shown as 0')
    # The words that stopped the run, both sides' values (16/12: read by hand from the memories until then)
    words = getattr(args, '_diverged_words', [])
    if words:
        lines.append('the words that stopped the run (PCSX2 / the port, at the stop; both at the lining up):')
        for a in words:
            v = lambda m: int.from_bytes(m[a:a + 4], 'little')
            lines.append(f'  0x{a:x}: {v(x1):08x} / {v(p1):08x}   (lined up: {v(x0):08x} / {v(p0):08x})')
        # Who wrote them in the port (the record-and-replay debuggers' question, 16/12): a pass of the port up to the
        # stop with a write watch on the first of them, its last writes (the function and its caller)
        if not getattr(args, 'no_why', False):
            # --why-word A[:N]: another word watched (16/12: the CPU fighter's input object, its decision's writer)
            a, n = words[0], 4
            if getattr(args, 'why_word', None):
                a, _, n = args.why_word.partition(':')
                a, n = int(a, 16), int(n or '4', 0)
            saved = list(getattr(args, 'port_env', None) or [])
            args.port_env = saved + [f'PS2X_WRITE_WATCH={a:x}:{n}']
            try:
                why_run, _ = port_replay_run(args, game, script_path, at, [], f'replay-{args.name}-why')
                log = open(os.path.join(why_run, 'port.log'), encoding='utf-8', errors='replace').read().splitlines()
                writes = [l for l in log if l.startswith('[bench] write') or l.startswith('[bench] native write')]
                lines.append(f'the port\'s last writes to 0x{a:x} before its frame {at} ({len(writes)} in all):')
                for l in writes[-(12 if getattr(args, 'why_word', None) else 4):]:
                    lines.append('  ' + l)
            except (SystemExit, OSError) as e:
                lines.append(f'the port\'s writes to 0x{a:x}: not found ({str(e)[:120]})')
            finally:
                args.port_env = saved
    lo, hi = ANALYSIS_REGION
    then = set(apart_words(x0[lo:hi], p0[lo:hi]))
    now = apart_words(x1[lo:hi], p1[lo:hi])
    timer_words = {t + i for t, n in timers for i in range(0, n, 4)}
    suspects = [lo + i for i in now if i not in then and lo + i not in timer_words]
    # The game's own state first (14/12: 300,000 words apart, the GS's and the sound's buffers mostly): its data
    # (DATA_REGION) and small values on both sides (counters, flags, a pad's buttons), listed before the rest
    d_lo, d_hi = getattr(args, '_data_region', None) or DATA_REGION

    def small(b, a):
        v = int.from_bytes(b[a:a + 4], 'little')
        return v < 100000 or v > 0xFFFF0000

    state = [a for a in suspects if d_lo <= a < d_hi and small(x1, a) and small(p1, a)]
    lines.append(f'the game\'s state apart (0x{d_lo:x}-0x{d_hi:x}, small values): {len(state)} word(s)')
    for a in state[:ANALYSIS_SHOWN]:
        lines.append(f'  0x{a:x}: PCSX2 {int.from_bytes(x1[a:a + 4], "little")}, the port '
                     f'{int.from_bytes(p1[a:a + 4], "little")} (both {int.from_bytes(x0[a:a + 4], "little")} at the '
                     f'lining up)')
    blocks = []
    for a in suspects:
        if blocks and a - blocks[-1][-1] <= 16:
            blocks[-1].append(a)
        else:
            blocks.append([a])
    lines.append(f'analysis of the stop (the game\'s memory 0x{lo:x}-0x{hi:x}): {len(now)} words apart at the port\'s '
                 f'frame {at - 1}, {len(then)} at the lining up ({lined - 1}); {len(suspects)} new, in {len(blocks)} '
                 f'block(s) (the port\'s run: {port_run}):')
    shown = 0
    for block in blocks:
        if shown >= ANALYSIS_SHOWN:
            lines.append(f'  ... {len(suspects) - shown} more')
            break
        words = ', '.join(f'0x{a:x} PCSX2 {x1[a:a + 4].hex()} port {p1[a:a + 4].hex()} (then {x0[a:a + 4].hex()})'
                          for a in block[:4])
        lines.append(f'  0x{block[0]:x}-0x{block[-1] + 3:x} ({len(block)} words): {words}'
                     f'{" ..." if len(block) > 4 else ""}')
        shown += len(block)
    print('\n'.join(lines[-min(len(blocks), 12) - 1:]), flush=True)


def trace_difference(args, game, script_path, lines, pcsx2_run, port_run):
    """--trace ADDR@FRAME (16/12, the trace of a difference): the port's function that wrote ADDR during its frame FRAME
    (a pass with PS2X_WRITE_WATCH), then the words that function read during that frame (a pass with
    PS2X_READ_WATCH_FN), each set beside PCSX2's memory and the port's at the end of the frame before (--dumps FRAME):
    the inputs already apart before the frame are where the difference came from. A word read after the function
    called another one is not seen (the function is told by its entry, ctx->pc)."""
    a_s, _, f_s = args.trace.partition('@')
    addr, frame = int(a_s, 16), int(f_s)
    try:
        pcsx2_mem = open(os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{frame}.bin'), 'rb').read()
        port_mem = open(os.path.join(port_run, 'ram', f'ram_{frame - 1}.bin'), 'rb').read()
    except OSError as e:
        lines.append(f'TRACE: a memory missing ({e}); run with --dumps {frame}')
        return
    word = lambda m, a: int.from_bytes(m[a:a + 4], 'little')
    saved = list(getattr(args, 'port_env', None) or [])
    try:
        args.port_env = saved + [f'PS2X_WRITE_WATCH={addr:x}:4']
        run_w, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-trace-w')
        log = open(os.path.join(run_w, 'port.log'), encoding='utf-8', errors='replace').read().splitlines()
        writes = [m for m in (re.search(r'write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function 0x([0-9a-f]+) '
                                        r'from 0x([0-9a-f]+) frame (\d+)', l) for l in log) if m and int(m.group(6)) == frame]
        if not writes:
            lines.append(f'TRACE: no write to 0x{addr:x} during the port\'s frame {frame} (written before: the difference '
                         f'came in earlier; trace it at the frame it first differs)')
            return
        fn = int(writes[-1].group(4), 16)
        lines.append(f'TRACE: 0x{addr:x} written during the port\'s frame {frame} by function 0x{fn:x} (called from '
                     f'0x{writes[-1].group(5)}), {len(writes)} write(s) that frame, the last 0x{writes[-1].group(3)}; '
                     f'before the frame: PCSX2 {word(pcsx2_mem, addr):08x}, the port {word(port_mem, addr):08x}')
        args.port_env = saved + [f'PS2X_READ_WATCH_FN={fn:x}:{frame}-{frame}']
        run_r, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-trace-r')
        log = open(os.path.join(run_r, 'port.log'), encoding='utf-8', errors='replace').read().splitlines()
        reads = {}
        for l in log:
            m = re.search(r'read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) frame', l)
            if m:
                a0, size = int(m.group(1), 16), int(m.group(2))
                for k in range(0, max(size, 4), 4):
                    reads.setdefault(a0 + k, int(m.group(3 + k // 4), 16) if k < 16 else 0)
        apart = [(a, word(pcsx2_mem, a), word(port_mem, a), v) for a, v in sorted(reads.items())
                 if a + 4 <= len(pcsx2_mem) and word(pcsx2_mem, a) != word(port_mem, a)]
        lines.append(f'TRACE: function 0x{fn:x} read {len(reads)} word(s) during that frame; {len(apart)} of them already '
                     f'apart before the frame (PCSX2 / the port at the end of the frame before / the port\'s value read):')
        for a, x, y, v in apart[:30]:
            lines.append(f'  0x{a:x}: {x:08x} / {y:08x} / {v:08x}')
        if not apart:
            lines.append('  none: the difference was made during the frame (a word written earlier in it, or read by a '
                         'function this one called)')
    except (SystemExit, OSError) as e:
        lines.append(f'TRACE: stopped ({str(e)[:160]})')
    finally:
        args.port_env = saved


def trace_reads(args, game, script_path, lines, pcsx2_run, port_run):
    """--trace-fn FN@FRAME (17/12, trace 2): every word the port's function FN (hex, or 'all': every function) read
    during its frame FRAME (PS2X_READ_WATCH_FN), those already apart before the frame (PCSX2's memory at FRAME, the
    port's at the end of FRAME - 1: --dumps FRAME) listed by function. A word the frame wrote before reading it is left
    out (the value read is not the port's before the frame); so are the stack's (above STACK_FROM)."""
    f_s, _, fr_s = args.trace_fn.partition('@')
    frame = int(fr_s)
    # FN: a function's entry (hex), 'all', or LO-HI (hex): every read made under a label in [LO, HI], a function's body
    # after its calls returned too (17/12: 0x1fb540 reads nothing before its first call, the rest under its labels)
    spec = 'all' if f_s == 'all' else ('-'.join(f'{int(x, 16):x}' for x in f_s.split('-')) if '-' in f_s
                                       else f'{int(f_s, 16):x}')
    try:
        pcsx2_mem = open(os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{frame}.bin'), 'rb').read()
        port_mem = open(os.path.join(port_run, 'ram', f'ram_{frame - 1}.bin'), 'rb').read()
    except OSError as e:
        lines.append(f'TRACE-FN: a memory missing ({e}); run with --dumps {frame}')
        return
    word = lambda m, a: int.from_bytes(m[a:a + 4], 'little')
    saved = list(getattr(args, 'port_env', None) or [])
    try:
        args.port_env = saved + [f'PS2X_READ_WATCH_FN={spec}:{frame}-{frame}']
        run_r, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-trace-fn')
        args._trace_fn_log = os.path.join(run_r, 'port.log')
        by_fn, seen = {}, set()
        for l in open(os.path.join(run_r, 'port.log'), encoding='utf-8', errors='replace'):
            m = re.search(r'read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
                          r'frame \d+ by function 0x([0-9a-f]+)', l)
            if not m:
                continue
            a0, size, fn = int(m.group(1), 16), int(m.group(2)), int(m.group(7), 16)
            if a0 >= 0x2000000 and a0 & 0x1FFFFFFF >= 0x2000000:
                # (22/12, 0-cause-writer-1c56ac-1389: 0x70000330 masked to 0x330, compared with the main memory and
                # "followed") the scratchpad and the hardware: not in the dumps; the scratchpad set side by side apart
                continue
            for k in range(0, max(size, 4), 4):
                a = (a0 + k) & 0x1FFFFFF
                if k >= 16 or (a, fn) in seen or a + 4 > len(port_mem) or a >= STACK_FROM:
                    continue
                seen.add((a, fn))
                v = int(m.group(3 + k // 4), 16)
                x, y = word(pcsx2_mem, a), word(port_mem, a)
                if v == y and x != y:
                    by_fn.setdefault(fn, []).append((a, x, y))
        # (17/12, test 703: a word the frame wrote before reading it is left out above, the fighters' positions among
        # them) with --dumps FRAME+1 too: the words whose value read is the port's at the end of the frame (not changed
        # after the read) and not PCSX2's then: apart when read, whoever wrote them in the frame
        after = None
        try:
            after = (open(os.path.join(pcsx2_run, 'ram', f'pcsx2_at_{frame + 1}.bin'), 'rb').read(),
                     open(os.path.join(port_run, 'ram', f'ram_{frame}.bin'), 'rb').read())
        except OSError:
            pass
        when_read = {}
        if after:
            for l in open(os.path.join(run_r, 'port.log'), encoding='utf-8', errors='replace'):
                m = re.search(r'read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
                              r'frame \d+ by function 0x([0-9a-f]+)', l)
                if not m:
                    continue
                a0, size, fn = int(m.group(1), 16), int(m.group(2)), int(m.group(7), 16)
                if a0 >= 0x2000000 and a0 & 0x1FFFFFFF >= 0x2000000:
                    continue
                for k in range(0, min(max(size, 4), 16), 4):
                    a = (a0 + k) & 0x1FFFFFF
                    if a >= STACK_FROM or a + 4 > len(after[1]) or (a, fn) in when_read:
                        continue
                    v = int(m.group(3 + k // 4), 16)
                    x, y = word(after[0], a), word(after[1], a)
                    if v == y and x != y:
                        when_read[(a, fn)] = (x, v)
        total = sum(len(v) for v in by_fn.values())
        args._trace_fn_apart = sorted({a for items in by_fn.values() for a, _, _ in items}
                                      | {a for (a, _) in when_read})
        lines.append(f'TRACE-FN {spec} at the port\'s frame {frame}: {len(seen)} (word, function) read(s), {total} of the '
                     f'words already apart before the frame (PCSX2 / the port), by function:')
        for fn, items in sorted(by_fn.items(), key=lambda kv: -len(kv[1]))[:40]:
            lines.append(f'  function 0x{fn:x}: {len(items)} word(s): ' +
                         ' '.join(f'0x{a:x} {x:08x}/{y:08x}' for a, x, y in items[:8]))
        if after:
            lines.append(f'TRACE-FN {spec}: {len(when_read)} word(s) read in the frame, unchanged after in the port and '
                         f'not PCSX2\'s at the frame\'s end (PCSX2 / the port\'s value read):')
            for (a, fn), (x, v) in sorted(when_read.items())[:40]:
                lines.append(f'  0x{a:x} by 0x{fn:x}: {x:08x} / {v:08x}')
    except (SystemExit, OSError) as e:
        lines.append(f'TRACE-FN: stopped ({str(e)[:160]})')
    finally:
        args.port_env = saved


HEAP_OBJECT = 0x4000  # --cause: a heap object's size at most, for an address's twin in PCSX2 (19/12)
MOVED_SPAN = 0x10000  # --cause: an input looked for this far in PCSX2's memory, laid out elsewhere (19/12)
CAUSE_READS = 1500  # --cause: the loads before the write taken as its inputs (19/12)
STACK_FROM = 0x1F00000  # the game's stacks (SC3: sp near 0x1ff....), left out of the traces


def cards_beside(pcsx2_run, port_run, lines):
    """(20/12, E13) the memory card at the run's end on both sides (PCSX2's .ps2 card, the port's card folder): each
    save's files, the same bytes or not (what the game wrote: its saves, its options)."""
    try:
        p_card = os.path.join(pcsx2_run, 'memcards', 'Mcd001.ps2')
        q_card = os.path.join(port_run, 'cards')
        if not os.path.isfile(p_card) or not os.path.isdir(q_card):
            return
        memcard = bench_game.memcard()
        def files(saves):
            out = {}
            def walk(prefix, e):
                if getattr(e, 'children', None):
                    for c in e.children:
                        walk(prefix + e.name + '/', c)
                elif getattr(e, 'data', None) is not None:
                    out[prefix + e.name] = bytes(e.data)
            for sv in saves:
                walk('', sv)
            return out
        pf = files(bench_game.card_saves(p_card, memcard))
        qf = files(bench_game.card_saves(q_card, memcard))
        apart = [n for n in sorted(set(pf) | set(qf)) if pf.get(n) != qf.get(n)]
        lines.append(f'MEMORY CARD at the run\'s end: {len(pf)} file(s) in PCSX2\'s, {len(qf)} in the port\'s; '
                     + ('the same bytes' if not apart else f'{len(apart)} apart: ' + ', '.join(
                         f'{n} ({len(pf.get(n, b""))}/{len(qf.get(n, b""))} bytes'
                         + (f', first byte apart at {next((i for i in range(min(len(pf[n]), len(qf[n]))) if pf[n][i] != qf[n][i]), "the end")}'
                            if n in pf and n in qf else '') + ')' for n in apart[:6])))
    except Exception as e:  # noqa: BLE001 (a card not readable: told, the report goes on)
        lines.append(f'MEMORY CARD: not compared ({e})')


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
            m = re.match(r'frame \d+ vsync iop (\d+)', line)
            if m:
                vs.append(int(m.group(1)))
                continue
            m = re.match(r'frame \d+ cdread lsn (\d+) sectors (\d+) iop (\d+)', line)
            if m:
                reads.append((int(m.group(3)), int(m.group(1)), int(m.group(2))))
                continue
            m = re.match(r'frame \d+ cdreaddone lsn (\d+) iop (\d+)', line)
            if m:
                dones.append((int(m.group(2)), int(m.group(1))))
                continue
            m = re.match(r'frame \d+ adma core 1 bytes \d+ iopcyc (\d+)', line)
            if m:
                blocks.append(int(m.group(1)))
                continue
            if ' dma-out sif1 ' in line and ' 8000000a ' in line and ' cyc ' in line:
                m = re.match(r'frame \d+ dma-out sif1 addr 0x[0-9a-f]+ size \d+ words((?: [0-9a-f]{8})+)', line)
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
            m = re.search(r'event cdmodule \S+ sectors (\d+)-(\d+)', l)
            if m:
                found[int(m.group(1))] = int(m.group(2))
        if found:
            return found
    return {}


def port_pad_calls(runs_dir):
    """(29/12, A787) the port's native libpad calls of its boot (its newest timing pass's "event padcall" lines): the
    calls that send a request to padman on the console, in order."""
    logs = sorted(glob.glob(os.path.join(runs_dir, '*-timing', 'port.log')), key=os.path.getmtime, reverse=True)
    for log in logs[:3]:
        calls = []
        for l in open(log, errors='replace'):
            m = re.search(r'event padcall (scePadInit|scePadPortOpen) ee', l)
            if m:
                calls.append(m.group(1))
            elif calls and 'event padcall' in l:
                break  # the boot's sequence ends at the first other call
        if calls:
            return calls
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
            f_ = re.match(r'frame (\d+) ', l)
            if f_ and int(f_.group(1)) > 600:
                break
            if ' dma sif0 ' in l:
                m = re.search(r' cyc (\d+)', l)
                if m:
                    sif0.append(int(m.group(1)))
                continue
            if ' dma-out sif1 ' not in l:
                continue
            m = re.search(r' words((?: [0-9a-f]{8})+)', l)
            c = re.search(r' cyc (\d+)', l)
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
            f_ = re.match(r'frame (\d+) ', l)
            if f_ and int(f_.group(1)) > 600:
                break
            m = re.match(r'frame \d+ cdread lsn (\d+) sectors (\d+) iop (\d+)', l)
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
            m = re.match(r'frame \d+ cdreaddone lsn \d+ iop (\d+)', l)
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
            m = re.match(r'frame (\d+) syscall 0x10 .* ee (\d+)', l)
            if m and int(m.group(1)) <= 600:
                adds.append(int(m.group(2)))
                continue
            m = re.match(r'frame (\d+) vsync iop (\d+) ee (\d+)', l)
            if m:
                vs.append((int(m.group(2)), int(m.group(3))))
                continue
            m = re.match(r'frame (\d+) cdread lsn (\d+) sectors (\d+) iop (\d+) ee (\d+)', l)
            if m:
                if int(m.group(1)) > 600:  # (A777) the boot's first 600 vsyncs, not the first 400 reads
                    break
                reads.append((int(m.group(2)), int(m.group(3)), int(m.group(5))))
                continue
            m = re.match(r'frame (\d+) cdreaddone lsn (\d+) iop (\d+)', l)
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


TRIAL = False  # (31/12) --trial: the measured files not written
# (31/12) the engine's rules still on trial (off by default, outside PS2X_PCSX2_LIKE): any of them given makes a trial
TRIAL_RULES = {'PS2X_KERNEL_TIMED', 'PS2X_IOP_MULDIV_CYCLES', 'PS2X_IOP_BLOCK_INTERRUPTS', 'PS2X_CD_SECTOR_RESTART'}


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
    phase_path = os.path.join(game['runs'], 'boot_phase.txt')
    if os.path.isfile(phase_path):
        for line in open(phase_path, encoding='utf-8'):
            k, _, v = line.strip().partition('=')
            if k == 'PS2X_BOOT_VBLANK_PHASE' and v.isdigit():
                values[k] = v
    # (30/12, A920-A922) the console's clocks at the game's start, measured by compare_seeds on the last run (rule 1)
    clock_path = os.path.join(game['runs'], 'boot_clock.txt')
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
    with open(events_path, errors='replace') as fh:
        for i, line in enumerate(fh):
            if limit is not None and i > limit:
                break
            if ' ksys ' in line:
                m = re.match(r'frame \d+ ksys 0x([0-9a-f]+) ra 0x[0-9a-f]+ ee (\d+)', line)
                if m:
                    open_ = (int(m.group(1), 16), int(m.group(2)))
                    seen = True
            elif ' kint ' in line:
                open_ = None  # an interrupt's own kernel time is not a call's
            elif ' eret ' in line and open_:
                m = re.match(r'frame \d+ eret to 0x([0-9a-f]+) ee (\d+)', line)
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


def events_beside(args, game, script_path, lines):
    """(20/12) --events: the disc's reads in order on both sides (PCSX2's fork's event log, the port's PS2X_EVENT_LOG
    pass), paired by their sector: the frame each came at; the first read whose distance from PCSX2's (vsyncs less the
    port's frames) is not the one before it: a load that came at another time on one side."""
    path = getattr(args, '_pcsx2_events', None)
    if not path or not os.path.isfile(path):
        lines.append('EVENTS: no PCSX2 event log (a build of the fork without it?)')
        return
    p_reads = [(int(m.group(1)), int(m.group(2)), int(m.group(3))) for m in
               (re.match(r'frame (\d+) cdread lsn (\d+) sectors (\d+)', l) for l in open(path, errors='replace')) if m]
    saved = list(getattr(args, 'port_env', None) or [])
    # (28/12, A684: PS2X_EVENT_LOG=1's texture and kernel events, 240,000 lines by the THX film's frame 1271, held the
    # port to a frame a second) only the disc's reads and the IOP's requests this comparison reads: PS2X_EVENT_LOG=cd
    args.port_env = saved + ['PS2X_EVENT_LOG=cd']
    try:
        # (29/12, A726: --full with no --until ran the events' pass 50 frames, 8 reads compared) the record's end then
        until = int(getattr(args, 'until', 0) or 0)
        end = until + 50 if until else int(getattr(args, '_record_end', 0) or 0) + 50
        run_e, _ = port_replay_run(args, game, script_path, end, [], f'replay-{args.name}-events')
    finally:
        args.port_env = saved
    q_reads = [(int(m.group(3)), int(m.group(1)), int(m.group(2))) for m in
               (re.search(r'event cdread lsn (\d+) sectors (\d+) frame (\d+)', l)
                for l in open(os.path.join(run_e, 'port.log'), errors='replace')) if m]
    lines.append(f'EVENTS: disc reads: PCSX2 {len(p_reads)}, the port {len(q_reads)} (in the port\'s pass)')
    # (27/12) both lists kept beside the run, small (PCSX2's whole event log can pass 400 MB): frame, sector, count;
    # and PCSX2's events of the boot (its first 400 vsyncs: the IOP's reboot, the modules) in pcsx2_events_boot.txt
    try:
        with open(path, errors='replace') as src, \
                open(os.path.join(os.path.dirname(path), 'pcsx2_events_boot.txt'), 'w', encoding='utf-8') as fh:
            for line in src:
                m = re.match(r'frame (\d+) ', line)
                if m and int(m.group(1)) > 400:
                    break
                fh.write(line)
    except OSError:
        pass
    try:
        with open(os.path.join(os.path.dirname(path), 'pcsx2_cdreads.txt'), 'w', encoding='utf-8') as fh:
            fh.writelines(f'{f} {lsn} {n}\n' for f, lsn, n in p_reads)
        with open(os.path.join(run_e, 'port_cdreads.txt'), 'w', encoding='utf-8') as fh:
            fh.writelines(f'{f} {lsn} {n}\n' for f, lsn, n in q_reads)
        lines.append(f'EVENTS: the reads listed in {os.path.join(os.path.dirname(path), "pcsx2_cdreads.txt")} and '
                     f'{os.path.join(run_e, "port_cdreads.txt")} (frame, sector, count)')
    except OSError:
        pass
    # the port's reads matched to PCSX2's in order, by sector
    j, gap, shown = 0, None, 0
    for qf, lsn, n in q_reads:
        k = next((i for i in range(j, len(p_reads)) if p_reads[i][1] == lsn), None)
        if k is None:
            continue
        j = k + 1
        d = p_reads[k][0] - qf
        if gap is not None and d != gap and shown < 8:
            lines.append(f'    disc read of sector {lsn} ({n}): the port\'s frame {qf}, PCSX2\'s vsync {p_reads[k][0]}: '
                         f'{d - gap:+d} frame(s) from the reads before it on one side (a load later or sooner there)')
            shown += 1
        gap = d
    if shown == 0:
        lines.append('    every paired disc read at the same distance: no load came at another time')
    # (29/12) the moment's cause, by itself: each read's drive start in IOP cycles after the vblank start before it,
    # both sides (PCSX2: "cdread ... iop C" less its last "vsync iop V"; the port: "cdreadat ... after-vblank A"),
    # paired in order by sector; the reads whose drive started at another moment than PCSX2's (any difference: no
    # threshold, 29/12), first ones
    try:
        p_at, last_v = [], None
        for l in open(path, errors='replace'):
            m = re.match(r'frame (\d+) vsync iop (\d+)', l)
            if m:
                last_v = int(m.group(2))
                continue
            m = re.match(r'frame (\d+) cdread lsn (\d+) sectors \d+ iop (\d+)', l)
            if m and last_v is not None:
                p_at.append((int(m.group(2)), int(m.group(1)), (int(m.group(3)) - last_v) & 0xffffffff))
        q_at = [(int(m.group(1)), int(m.group(2))) for m in
                (re.search(r'event cdreadat lsn (\d+) after-vblank (\d+) iop', l)
                 for l in open(os.path.join(run_e, 'port.log'), errors='replace')) if m]
        j, apart, rows = 0, 0, []
        for lsn, qa in q_at:
            k = next((i for i in range(j, len(p_at)) if p_at[i][0] == lsn), None)  # (29/12, A730: the boot's 4,000 reads before the first paired one)
            if k is None:
                continue
            j = k + 1
            pa = p_at[k][2]
            rows.append(f'{lsn} {p_at[k][1]} {pa} {qa}')
            if pa != qa:  # (29/12, Harry: no tolerance) every read whose drive started at another moment
                apart += 1
                if apart <= 8:
                    lines.append(f'    MOMENT: disc read of sector {lsn} (PCSX2\'s vsync {p_at[k][1]}): the drive started '
                                 f'{pa} IOP cycles after the vblank in PCSX2, {qa} in the port ({qa - pa:+d})')
        with open(os.path.join(run_e, 'cdread_moments.txt'), 'w', encoding='utf-8') as fh:
            fh.write('sector pcsx2_vsync pcsx2_after_vblank port_after_vblank (IOP cycles)\n')
            fh.writelines(r + '\n' for r in rows)
        lines.append(f'EVENTS: the drive\'s start after the vblank: {len(rows)} reads paired, {apart} apart '
                     f'(all in {os.path.join(run_e, "cdread_moments.txt")})' if q_at else
                     'EVENTS: the port\'s drive starts not logged (an engine without "cdreadat")')
    except OSError as e:
        lines.append(f'EVENTS: the drive starts not compared ({e})')
    # (20/12, A1e) the requests to the IOP (RPC calls: sounds, files, the pad, the card) the same way, by function
    # number and send size: PCSX2's SIF1 transfers whose command is an RPC call (0x8000000a), the port's calls
    p_rpc = []
    for l in open(path, errors='replace'):
        m = re.match(r'frame (\d+) dma-out sif1 addr 0x[0-9a-f]+ size \d+ words((?: [0-9a-f]{8})+)', l)
        if m:
            w = [int(x, 16) for x in m.group(2).split()]
            # (20/12, A042: the transfer starts with the DMA's 4-word tag, then the command's header: its id word 6)
            if len(w) >= 14 and w[6] == 0x8000000A:
                p_rpc.append((int(m.group(1)), w[12], w[13]))
    q_rpc = [(int(m.group(4)), int(m.group(2)), int(m.group(3))) for m in
             (re.search(r'event rpc sid 0x([0-9a-f]+) fno (\d+) ssize (\d+) frame (\d+)', l)
              for l in open(os.path.join(run_e, 'port.log'), errors='replace')) if m]
    lines.append(f'EVENTS: requests to the IOP: PCSX2 {len(p_rpc)}, the port {len(q_rpc)}')
    j, gap, shown = 0, None, 0
    for qf, fno, size in q_rpc:
        k = next((i for i in range(j, min(len(p_rpc), j + 64)) if p_rpc[i][1:] == (fno, size)), None)
        if k is None:
            continue
        j = k + 1
        d = p_rpc[k][0] - qf
        if gap is not None and d != gap and shown < 8:
            lines.append(f'    request fno {fno} ({size} bytes): the port\'s frame {qf}, PCSX2\'s vsync {p_rpc[k][0]}: '
                         f'{d - gap:+d} frame(s) from the requests before it on one side')
            shown += 1
        gap = d
    if shown == 0 and q_rpc and p_rpc:
        lines.append('    every paired request at the same distance')
    # (20/12, E13) the console's clock as the game read it, both sides (the port's is fixed: 2001-06-18 12:00:00)
    p_clock = [l.split(' clock ', 1)[1].strip() for l in open(path, errors='replace') if ' clock ' in l and l.startswith('frame')]
    q_clock = [m.group(1) for m in (re.search(r'event clock (\S+ \S+) frame', l)
                                    for l in open(os.path.join(run_e, 'port.log'), errors='replace')) if m]
    if p_clock or q_clock:
        lines.append(f'EVENTS: the console\'s clock read: PCSX2 {len(p_clock)} time(s) (first {p_clock[0] if p_clock else "-"}), '
                     f'the port {len(q_clock)} (first {q_clock[0] if q_clock else "-"})'
                     + ('' if not p_clock or not q_clock or p_clock[0][:14] == q_clock[0][:14] else
                        ': not the same date (PCSX2\'s clock to set as the port\'s: EmuCore/ManuallySetRealTimeClock)')
                     + (': the same to the minute (the seconds tick in PCSX2)' if p_clock and q_clock
                        and p_clock[0][:14] == q_clock[0][:14] else ''))
    # (20/12, E13) the sound: each voice started (core, voice, pitch; its sound's start told), both sides in order
    p_kon = [(int(m.group(1)), int(m.group(2)), int(m.group(3)), int(m.group(5), 16), int(m.group(4), 16)) for m in
             (re.match(r'frame (\d+) keyon core (\d+) voice (\d+) start 0x([0-9a-f]+) pitch 0x([0-9a-f]+)', l)
              for l in open(path, errors='replace')) if m]
    q_kon = [(int(m.group(5)), int(m.group(1)), int(m.group(2)), int(m.group(4), 16), int(m.group(3), 16)) for m in
             (re.search(r'event keyon core (\d+) voice (\d+) start 0x([0-9a-f]+) pitch 0x([0-9a-f]+) frame (\d+)', l)
              for l in open(os.path.join(run_e, 'port.log'), errors='replace')) if m]
    lines.append(f'EVENTS: voices started (the sound): PCSX2 {len(p_kon)}, the port {len(q_kon)}')
    if p_kon and q_kon:
        # (20/12, A056) the voice's number is the sound driver's choice (the IOP's in PCSX2, the engine's in the port):
        # a sound by its start in the sound memory and its pitch; PCSX2's IOP keying every voice at its start (silence
        # at 0x5000, pitch 0x3fff) left out
        p_kon = [x for x in p_kon if not (x[4] == 0x5000 and x[3] == 0x3fff)]
        if getattr(args, 'resume_at', None) and not any(x[4] == 0x5000 for x in p_kon[:1]) and p_kon and p_kon[0][0] > 1000:
            # (20/12, A058) PCSX2's log from a checkpoint (the boot's sounds not in it): the port's from that frame on
            q_kon = [x for x in q_kon if x[0] >= args.resume_at]
        keyed = lambda x: (x[4], x[3])  # start, pitch
        qi = {}
        for i, x in enumerate(q_kon):
            qi.setdefault(keyed(x), i)
        # (20/12, A059: PCSX2's log from a checkpoint, the port's from the boot, the first shared sound a menu one
        # played on both sides at other moments) the pairing with the longest run of the same sounds in order
        start, best = None, -1
        for i0 in range(min(len(p_kon), 40)):
            for j0 in [j for j, x in enumerate(q_kon) if keyed(x) == keyed(p_kon[i0])][:200]:
                n = 0
                while i0 + n < len(p_kon) and j0 + n < len(q_kon) and keyed(p_kon[i0 + n]) == keyed(q_kon[j0 + n]):
                    n += 1
                if n > best:
                    start, best = (i0, j0), n
        if start:
            i, j = start
            same = 0
            while i < len(p_kon) and j < len(q_kon) and keyed(p_kon[i]) == keyed(q_kon[j]):
                i, j, same = i + 1, j + 1, same + 1
            show = lambda xs: ', '.join(f'0x{x[4]:x}/0x{x[3]:x}@{x[0]}' for x in xs)
            lines.append(f'    {same} the same in order (start, pitch)' + (
                f'; then apart: PCSX2 {show(p_kon[i:i + 4])} (its vsyncs), the port {show(q_kon[j:j + 4])} (its frames)'
                if i < len(p_kon) and j < len(q_kon) else ', to the end of one side'))
            p_set, q_set = {keyed(x) for x in p_kon}, {keyed(x) for x in q_kon}
            if p_set - q_set or q_set - p_set:
                lines.append('    sounds on one side only (start/pitch): PCSX2 ' + (' '.join(
                    f'0x{a:x}/0x{b:x}' for a, b in sorted(p_set - q_set)[:8]) or 'none') + ', the port ' + (' '.join(
                    f'0x{a:x}/0x{b:x}' for a, b in sorted(q_set - p_set)[:8]) or 'none'))
        else:
            lines.append('    none the same on both sides')
    # (20/12, E13) what the game sends to draw: each GIF (drawings, textures) and VIF1 (models) transfer's digest, in
    # order on both sides from the first one they share; the first that differs, with its frames
    for kind in ('draw', 'texture'):
        p_x = [(int(m.group(1)), m.group(2), int(m.group(3)), m.group(4)) for m in
               (re.match(r'frame (\d+) %s (\w+) qwords (\d+)(?: tags \d+)? hash ([0-9a-f]+)' % kind, l)
                for l in open(path, errors='replace')) if m]
        q_x = [(int(m.group(4)), m.group(1), int(m.group(2)), m.group(3)) for m in
               (re.search(r'event %s (\w+) qwords (\d+)(?: tags \d+)? hash ([0-9a-f]+) frame (\d+)' % kind, l)
                for l in open(os.path.join(run_e, 'port.log'), errors='replace')) if m]
        name = 'drawings and models sent (GIF, VIF1)' if kind == 'draw' else 'textures sent (GIF image transfers)'
        lines.append(f'EVENTS: {name}: PCSX2 {len(p_x)}, the port {len(q_x)}')
        if not p_x or not q_x:
            continue
        q_index = {}
        for i, x in enumerate(q_x):
            q_index.setdefault((x[1], x[3]), i)
        start = next(((i, q_index[(x[1], x[3])]) for i, x in enumerate(p_x) if (x[1], x[3]) in q_index), None)
        if start is None:
            lines.append('    none the same on both sides (another game state, or the digests not comparable)')
            continue
        i, j = start
        same = 0
        while i < len(p_x) and j < len(q_x) and (p_x[i][1], p_x[i][3]) == (q_x[j][1], q_x[j][3]):
            i, j, same = i + 1, j + 1, same + 1
        if i < len(p_x) and j < len(q_x):
            lines.append(f'    {same} the same in order from PCSX2\'s vsync {p_x[start[0]][0]} / the port\'s frame '
                         f'{q_x[start[1]][0]}; then apart: PCSX2 {p_x[i][1]} {p_x[i][2]} qwords at its vsync {p_x[i][0]}, '
                         f'the port {q_x[j][1]} {q_x[j][2]} qwords at its frame {q_x[j][0]}')
        else:
            lines.append(f'    {same} the same in order, to the end of one side')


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
            m = re.match(r'frame (\d+) (store|load) 0x([0-9a-f]+) ra 0x[0-9a-f]+ watch 0x[0-9a-f]+ addr 0x([0-9a-f]+) '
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


def _watch_lines(path):
    """(23/12) PCSX2's watch log line by line, its "frame F repeat N of the load at PC" lines (a load read again unchanged
    by the same instruction in the frame, written once by the bench's PCSX2 since 56aa609) given back as the N lines."""
    last = None
    with open(path, errors='replace') as fh:
        for ln in fh:
            m = re.match(r'frame \d+ repeat (\d+) of the load at', ln)
            if m:
                if last is not None:
                    for _ in range(int(m.group(1))):
                        yield last
                continue
            if ' load 0x' in ln:
                last = ln
            yield ln


def _one_per_block(words, gap=0x40):
    """(23/12) [(first word, words in its block)]: the words apart grouped by neighbourhood (no more than GAP bytes
    between two of a block), one followed for each block."""
    out = []
    for a in sorted(set(words)):
        if out and a - out[-1][2] <= gap:
            out[-1][1] += 1
            out[-1][2] = a
        else:
            out.append([a, 1, a])
    return [(a, n) for a, n, _ in out]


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
    m_ = re.match(r'0-cause-(auto|when|reads)-([0-9a-f]+)-(\d+)\.cmd$', name)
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


def auto_after_cause(args, game, lines):
    """(21/12, Harry: the bench to find by itself what took a night by hand: the camera's floats left out as a drift
    drove the fighters' inputs, and a counter cycling 0, 1, 2 a step ahead in PCSX2 drove the camera) after a cause:
    1. a time root found (a count or a sequence a few frames shifted): the word given as a timer in a short run; the
       difference gone, it is kept as a timer (auto_timers.txt);
    2. otherwise, the chain ended (the start found, or no step further) with float words left out as a drift before the
       frame: those given in a short run; the difference gone, halved run after run down to the word, then that word's
       own cause traced without the drift tolerance."""
    if getattr(args, 'cause_no_auto', False) or '--bench-pcsx2' not in sys.argv:
        return
    a_s, _, f_s = args.cause.partition('@')
    addr, frame = int(a_s, 16), int(f_s)
    base = _auto_base()
    root = getattr(args, '_cause_time_root', None)
    if root is not None and (root & ~0xF) == (addr & ~0xF):
        # (21/12, 0-auto-timer-4b88d0-1290: the root itself checked once given: the same by construction) the check on
        # the word the chain started from
        o_a, _, o_f = (getattr(args, 'chain_origin', None) or '').partition('@')
        if o_a and o_f and int(o_a, 16) != root:
            addr, frame = int(o_a, 16), int(o_f)
        else:
            lines.append(f'AUTO: 0x{root:x} a time root, but no other word to check it on: not tried')
            root = None
    if root is not None:
        # (22/12, 0x4c0b90 at 1398: 0x46ee90, 0x5bc7b8, 0x473380, 0x473dbc, 0x4d5a60 kept one after the other, each
        # "the same once given", the camera at 1405 still apart: the chain looping, one more word given each time) a
        # word already made the same at that frame by a kept timer: no other timer for it; the phase itself followed,
        # those timers not given, from where it first went apart
        path_t = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'auto_timers.txt')
        try:
            kept = [ln.split()[1] for ln in open(path_t, encoding='utf-8')
                    if f'(0x{addr:x} at {frame} the same' in ln] if os.path.isfile(path_t) else []
        except OSError:
            kept = []
        if kept:
            without = ','.join(k.replace('0x', '') for k in kept + [f'0x{root:x}'])
            lines.append(f'AUTO: 0x{addr:x} at {frame} already the same once {", ".join(kept)} given, and still the '
                         f'chain came back to it: no other timer kept; the phase word 0x{root:x} followed itself, '
                         f'those not given (when it first went apart, and why)')
            _auto_queue(f'0-cause-phase-{root:x}-{frame}.cmd',
                        base + ['--cause', f'{root:x}@{frame}', '--without-timer', without, '--cause-no-auto'], lines,
                        f'the phase word 0x{root:x}: where it first went apart, timers {without} not given')
            return
        # (23/12, Harry: choice B, nothing given) a time root is never kept as a timer: when each side set it, and
        # what made the port's writer run then, followed (--cause-when)
        _auto_queue(f'0-cause-when-{root:x}-{frame}.cmd',
                    _auto_base(drop=('--cause-when', '--dumps', '--resume-at')) +
                    ['--cause-when', f'{root:x}@{frame}', '--resume-at', str(max(0, frame - 300))], lines,
                    f'0x{root:x} a time root: when each side set it, and why (never given as a timer)')
        return
        before = sorted({a for f, a in DIFF_SEEN if f <= frame + 1})
        _auto_queue(f'0-auto-timer-{root:x}-{frame}.cmd',
                    base + ['--until', str(frame + 1), '--give-words', f'{root:x}', '--auto-check', f'{addr:x}@{frame}',
                            '--auto-timer', '--auto-base-diffs', ','.join(f'{a:x}' for a in before) or 'none'], lines,
                    f'0x{root:x} a time root: given as a timer in a short run, kept if 0x{addr:x} then stays the same')
        return
    ended = any('the start found' in l or 'from inputs the same before the frame' in l or 'steps back already waiting' in l or 'start not reached' in l
                for l in lines)
    # (21/12, 0-auto-give-4d9944-1386: the word asked was among the words given, so given it was "the same": a result
    # that says nothing) the word asked and its 16 bytes left out of the words to give
    floats = sorted(a for a, (f, _) in TOLERATED_WORDS.items() if f is not None and f <= frame
                    and (a & ~0xF) != (addr & ~0xF))
    if not ended or not floats:
        return
    # (21/12, Harry: the fewest runs, nothing left out) the likeliest first, none taken away: a word read by the
    # functions of the chain (named in its lines), a sign apart or a zero on one side, apart the earliest. The
    # suspects given alone first; if they are not enough, the halving goes on with the others, and the last check
    # falls back to the whole set: the order saves runs, the search stays whole.
    named = {int(x, 16) for l in lines if l.startswith('CAUSE') or l.startswith('    ')
             for x in re.findall(r'0x([0-9a-f]{5,8})', l)}
    def score(a):
        f, sign = TOLERATED_WORDS[a]
        return (-(3 * (a in named) + 4 * sign), f, a)
    floats = sorted(floats, key=score)[:96]
    suspects = [a for a in floats[:3] if score(a)[0] < 0]
    words = ','.join(f'{a:x}' for a in floats)
    if suspects:
        _auto_queue(f'0-auto-give-{addr:x}-{frame}-suspects.cmd',
                    base + ['--until', str(frame + 1), '--give-words', ','.join(f'{a:x}' for a in suspects),
                            '--auto-check', f'{addr:x}@{frame}', '--auto-bisect', '--auto-fast', words,
                            '--auto-whole', words], lines,
                    f'{len(floats)} float word(s) left out as a drift before {frame}: the {len(suspects)} likeliest '
                    f'given first (' + ' '.join(f'0x{a:x}' for a in suspects) + ')')
        return
    _auto_queue(f'0-auto-give-{addr:x}-{frame}.cmd',
                base + ['--until', str(frame + 1), '--give-words', words,
                        '--auto-check', f'{addr:x}@{frame}', '--auto-bisect'], lines,
                f'{len(floats)} float word(s) left out as a drift before {frame}: given in a short run, to see if '
                f'0x{addr:x} then stays the same')


def auto_check(args, game, lines):
    """(21/12) --auto-check ADDR@FRAME: was ADDR found apart up to FRAME in this run (given words: --give-words)?
    With --auto-timer, kept as a timer when not; with --auto-bisect, the given words halved run after run."""
    a_s, _, f_s = args.auto_check.partition('@')
    addr, frame = int(a_s, 16), int(f_s)
    seen = {(f, a) for f, a in DIFF_SEEN} | {(f, a) for f, a, _, _ in NOTED_WORDS}
    dv = getattr(args, '_diverged', None)
    if dv:
        seen |= {(dv[1] - 1, a) for a in (getattr(args, '_diverged_words', None) or [])}
    apart = any(a == addr and f <= frame + 1 for f, a in seen)
    reached = dv is None or dv[1] > frame
    given = [w for w in (args.give_words or '').split(',') if w]
    lines.append(f'AUTO-CHECK: 0x{addr:x} up to {frame} with {len(given)} word(s) given: '
                 + ('still apart' if apart else ('the same' if reached else 'not reached (the run stopped before)')))
    if not reached and not apart:
        lines.append('AUTO-CHECK: CHECK: the run stopped before the frame: not a result')
        return
    base = _auto_base()
    if getattr(args, 'auto_timer', False):
        if apart:
            lines.append(f'AUTO: 0x{given[0]} given as a timer: 0x{addr:x} still apart: not the cause, not kept')
            return
        base_s = getattr(args, 'auto_base_diffs', None)
        if base_s is None:
            lines.append(f'AUTO: CHECK: 0x{given[0]} not kept as a timer: the words apart without it not known (a step '
                         f'queued by an older bench): to make again')
            return
        known = {int(x, 16) for x in base_s.split(',') if x and x != 'none'}
        g0 = int(given[0], 16)
        now = {a for f, a in seen if f <= frame + 1}
        new_apart = sorted(a for a in now - known if not (g0 <= a < g0 + 4))
        if new_apart:
            # (22/12, A168/A169: 0x5bc7b8 kept, PCSX2's camera computed otherwise since) a time counter changes
            # nothing else when given: this one does, a value of the game's logic, followed as a difference instead
            lines.append(f'AUTO: RESULT: 0x{given[0]} NOT a time counter: given, {len(new_apart)} other word(s) went '
                         f'apart that were not without it (' + ' '.join(f'0x{a:x}' for a in new_apart[:8])
                         + '): a value of the game, not kept; its own cause followed')
            _auto_queue(f'0-cause-auto-{g0:x}-{frame}.cmd',
                        _auto_base(drop=('--auto-base-diffs',)) + ['--cause', f'{g0:x}@{frame}', '--until',
                                                                    str(frame + 1)], lines,
                        f'0x{g0:x} apart: its cause followed (not a timer)')
            return
        path = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'auto_timers.txt')
        try:
            have = open(path, encoding='utf-8').read() if os.path.isfile(path) else ''
            if False and f'timer 0x{int(given[0], 16):x} ' not in have:  # (23/12, Harry: choice B) never written
                with open(path, 'a', encoding='utf-8') as fh:
                    fh.write(f'timer 0x{int(given[0], 16):x} 0x4 found-by-the-bench {datetime.date.today()} '
                             f'(0x{addr:x} at {frame} the same once given)\n')
            lines.append(f'AUTO: RESULT: 0x{given[0]} a time counter (given, 0x{addr:x} at {frame} the same): not kept '
                         f'(nothing given), when each side set it followed')
            _auto_queue(f'0-cause-when-{int(given[0], 16):x}-{frame}.cmd',
                        _auto_base(drop=('--cause-when', '--dumps', '--resume-at', '--give-words', '--auto-base-diffs')) +
                        ['--cause-when', f'{int(given[0], 16):x}@{frame}', '--resume-at', str(max(0, frame - 300))],
                        lines, f'0x{given[0]}: when each side set it, and why')
        except OSError as e:
            lines.append(f'AUTO: auto_timers.txt not written ({e})')
        return
    if not getattr(args, 'auto_bisect', False):
        return
    # (21/12, Harry: two words that matter only together must be found too) the words that matter found by taking
    # pieces away from a set that keeps ADDR the same: a piece taken away and ADDR still the same, the piece is not
    # needed; ADDR apart again, it holds a needed word and is kept; no piece left to take away, the pieces cut finer
    # until single words. The end: the smallest set that keeps ADDR the same, one word or several together.
    full = [w for w in (getattr(args, 'auto_set', None) or '').split(',') if w]
    n = int(getattr(args, 'auto_n', None) or 2) if getattr(args, 'auto_n', None) != '0' else 0
    k = int(getattr(args, 'auto_i', None) or 0)
    # (21/12, Harry: the cheapest way first) a single word assumed: one half given, kept if it is enough, else the
    # other half taken without a run; at one word, a run with it alone checks it. Only if that check fails (words
    # together) the pieces way below, from the whole set again.
    fast = [w for w in (getattr(args, 'auto_fast', None) or '').split(',') if w]
    fresh = False
    if not full and not fast:  # the first run: every float word left out, given
        if apart:
            lines.append(f'AUTO: CHECK: giving the {len(given)} float word(s) left out does not keep 0x{addr:x} the '
                         'same: none of them is the cause, the tracing goes on elsewhere')
            return
        cand = given
        whole = given
    elif fast:
        whole = [w for w in (getattr(args, 'auto_whole', None) or '').split(',') if w]
        if len(given) == 1 and len(fast) == 1:  # the check of the single word
            if not apart:
                return auto_found(args, base, addr, frame, given, lines)
            lines.append(f'AUTO: 0x{given[0]} alone not enough: words together, the pieces way from the whole set '
                         '(the whole set checked first)')
            _auto_queue(f'0-auto-give-{addr:x}-{frame}-whole-{len(whole)}.cmd',
                        base + ['--until', str(frame + 1), '--give-words', ','.join(whole), '--auto-check',
                                f'{addr:x}@{frame}', '--auto-bisect', '--auto-set', ','.join(whole), '--auto-n', '0'],
                        lines, f'the {len(whole)} word(s) given together')
            return
        else:
            cand = given if not apart else [w for w in fast if w not in given]
    else:
        cand = None
    if cand is not None:
        if len(cand) == 1:
            _auto_queue(f'0-auto-give-{addr:x}-{frame}-one-{cand[0]}.cmd',
                        base + ['--until', str(frame + 1), '--give-words', cand[0], '--auto-check', f'{addr:x}@{frame}',
                                '--auto-bisect', '--auto-fast', cand[0], '--auto-whole', ','.join(whole)], lines,
                        f'0x{cand[0]} the one word left: a run with it alone, to check')
            return
        half = cand[:len(cand) // 2]
        _auto_queue(f'0-auto-give-{addr:x}-{frame}-half-{half[0]}-{len(half)}.cmd',
                    base + ['--until', str(frame + 1), '--give-words', ','.join(half), '--auto-check',
                            f'{addr:x}@{frame}', '--auto-bisect', '--auto-fast', ','.join(cand), '--auto-whole',
                            ','.join(whole)], lines,
                    f'{len(cand)} word(s) left: {len(half)} of them given')
        return
    if not full:
        return
    elif n == 0:  # the whole set's check before the search of the words together
        if apart:
            lines.append(f'AUTO: CHECK: giving the {len(given)} float word(s) left out does not keep 0x{addr:x} the '
                         'same: none of them is the cause, the tracing goes on elsewhere')
            return
        return auto_prefix(args, base, addr, frame, [], full, 1, len(full), lines)
    # (21/12, Harry: fewer than 47 runs for two words together) the smallest start of the list that keeps ADDR the
    # same, found by halving: its last word is needed; kept, the same again among the words before it, until the
    # needed words alone keep ADDR the same (about log2(n) runs a word: 15 for two words among 96)
    need = [w for w in (getattr(args, 'auto_need', None) or '').split(',') if w]
    lo, hi = int(args.auto_lo), int(args.auto_hi)
    mid = int(args.auto_mid)
    if apart:
        lo = mid + 1
    else:
        hi = mid
    return auto_prefix(args, base, addr, frame, need, full, lo, hi, lines)


def auto_prefix(args, base, addr, frame, need, pool, lo, hi, lines):
    """(21/12) one step of the search of the words together: pool[:hi] with the needed words keeps ADDR the same,
    pool[:lo - 1] does not; the next run gives pool[:mid]."""
    while lo >= hi:
        if hi == 0:  # the needed words alone are enough
            return auto_found(args, base, addr, frame, need, lines)
        need = need + [pool[hi - 1]]
        lines.append(f'AUTO: 0x{pool[hi - 1]} needed ({len(need)} so far)')
        pool = pool[:hi - 1]
        lo, hi = 0, len(pool)
        if hi == 0:
            return auto_found(args, base, addr, frame, need, lines)
    mid = (lo + hi) // 2
    test = need + pool[:mid]
    _auto_queue(f'0-auto-give-{addr:x}-{frame}-together-{len(need)}-{len(pool)}-{mid}.cmd',
                base + ['--until', str(frame + 1), '--give-words', ','.join(test) or 'ffffffff', '--auto-check',
                        f'{addr:x}@{frame}', '--auto-bisect', '--auto-set', ','.join(pool), '--auto-need',
                        ','.join(need), '--auto-lo', str(lo), '--auto-hi', str(hi), '--auto-mid', str(mid),
                        '--auto-n', '1'], lines,
                f'words together: {len(need)} found, {mid} of the {len(pool)} others given with them')


def auto_found(args, base, addr, frame, words, lines):
    """(21/12) the smallest set of float words left out that keeps ADDR the same: said, each one's cause traced
    without the drift tolerance."""
    lines.append(f'AUTO: RESULT: the float word(s) left out as a drift that make 0x{addr:x} at {frame} go apart: '
                 + ' '.join(f'0x{w}' for w in words) + (' (together)' if len(words) > 1 else '')
                 + ': their cause traced, without the drift tolerance')
    nb = list(base)
    while '--float-drift' in nb:
        j = nb.index('--float-drift')
        del nb[j:j + 2]
    for w in words[:4]:
        w = int(w, 16)
        _auto_queue(f'0-cause-auto-{w:x}-{frame}.cmd',
                    nb + ['--cause', f'{w:x}@{frame}', '--cause-window', '14', '--cause-depth', '3', '--until',
                          str(frame + 1), '--port-full'], lines, f'the cause of 0x{w:x}, the drift not tolerated')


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
            m = re.match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x([0-9a-f]+) watch 0x[0-9a-f]+ addr 0x([0-9a-f]+) size '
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
            m = re.search(r'\[bench\] write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function 0x([0-9a-f]+) '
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


def _word_in(value, digits, off):
    """(23/12, 0-cause-when-474c24-1381: the port logs its values without leading zeros, "0x6" read as no word at all: the
    callers give the digits from the store's size) the 32-bit word at byte offset OFF of a store's value logged with DIGITS hex digits (a 64- or 128-bit
    store holds the word watched at its offset), None if the log did not carry that part."""
    if off < 0 or 8 * off + 32 > 4 * digits:
        return None
    return (value >> (8 * off)) & 0xFFFFFFFF


def spr_writes(args, game, script_path, lines, pcsx2_run, port_run):
    """(21/12) --spr-writes ADDR@FRAME: the stores of a scratchpad word during the port's frame FRAME, PCSX2's (its
    write watch, at its own frame number for that port's frame) and the port's (PS2X_WRITE_WATCH, its port.log), in
    order; the first store apart is the computation to look at: its function in the port, its pc in PCSX2. The
    scratchpad is a work area rewritten many times a frame: its memory at a frame's end tells nothing, its stores do."""
    a_s, _, f_s = args.spr_writes.partition('@')
    addr, frame = int(a_s, 16), int(f_s)
    their = None
    for ln in lines:
        m = re.search(r"PCSX2's memory at the port's frame (\d+) \(its (\d+)\)", ln)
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
            m = re.match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x([0-9a-f]+) watch 0x[0-9a-f]+ addr 0x([0-9a-f]+) size '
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
        port_run, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-spr')
    except (SystemExit, OSError) as e:
        lines.append(f'SPR: the port\'s watched pass failed ({str(e)[:120]})')
        return
    finally:
        args.port_env = saved
    plog = os.path.join(port_run, 'port.log')
    if os.path.isfile(plog):
        for ln in open(plog, errors='replace'):
            m = re.search(r'\[bench\] write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function 0x([0-9a-f]+) '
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
        run_r, _ = port_replay_run(args, game, script_path, frame + 1, [], f'replay-{args.name}-regs')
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
            m = re.search(r'\[bench\] write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function 0x([0-9a-f]+) '
                          r'from 0x([0-9a-f]+) frame (\d+)', ln)
            if m:
                last = None
                if frame - 2 <= int(m.group(6)) <= frame + 1 and int(m.group(1), 16) == addr:
                    last = [int(m.group(6)), int(m.group(4), 16), int(m.group(3), 16) & 0xFFFFFFFF, None, None,
                            int(m.group(5), 16)]
                    port_st.append(last)
                continue
            r = re.search(r'\[bench\] write regs acc ([0-9a-f]{8}) fpr((?: [0-9a-f]{8}){32})', ln)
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


def spr_loads_beside(args, fn, frame, lines):
    """(22/12, 0x1c56ac at 1389: its inputs in the scratchpad) the scratchpad loads of FN during the port's frame FRAME,
    PCSX2's (its read watch of 0x70000000, the frame by the vsync taken when the watch was set; the neighbour vsyncs
    tried for the one with as many loads) beside the port's (its read watch, port.log), in order: the first load whose
    value differs named, and that scratchpad word's stores in the frame queued (--spr-writes)."""
    wlog, plog = getattr(args, '_pcsx2_watch_log', None), getattr(args, '_trace_fn_log', None)
    v0 = getattr(args, '_read_vsync0', None)
    if not (wlog and os.path.isfile(wlog) and plog and os.path.isfile(plog) and v0):
        lines.append('CAUSE: CHECK: the scratchpad loads not set side by side (a watch log missing)')
        return
    mine = collections.defaultdict(list)
    for ln in _watch_lines(wlog):
        m = re.match(r'frame (\d+) load 0x([0-9a-f]+) ra 0x[0-9a-f]+ watch 0x[0-9a-f]+ addr 0x(70[0-9a-f]{6}) size (\d+) '
                     r'value 0x([0-9a-f]+)((?: [0-9a-f]{8})*)', ln)
        if m and fn <= int(m.group(2), 16) < fn + 0x400:
            mine[int(m.group(1))].append((int(m.group(3), 16), int(m.group(4)),
                                          tuple([int(m.group(5), 16)] + [int(x, 16) for x in m.group(6).split()])))
    port = []
    for ln in open(plog, errors='replace'):
        m = re.search(r'read 0x(70[0-9a-f]{6}) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
                      r'frame (\d+) by function 0x([0-9a-f]+)', ln)
        if m and int(m.group(8), 16) == fn:
            port.append((int(m.group(1), 16), int(m.group(2)), tuple(int(m.group(k), 16) for k in (3, 4, 5, 6))))
    want = v0[1] + (frame - v0[0])
    cands = [want + d for d in (0, -1, 1, -2, 2) if mine.get(want + d)]
    if not port or not cands:
        lines.append(f'CAUSE: CHECK: scratchpad loads of 0x{fn:x}: PCSX2 {sum(len(v) for v in mine.values())} '
                     f'(vsyncs {sorted(mine)[:6]}), the port {len(port)}: nothing set side by side')
        return
    vs = next((c for c in cands if len(mine[c]) == len(port)), cands[0])
    pl = mine[vs]
    lines.append(f'CAUSE: scratchpad loads of 0x{fn:x} at {frame}: PCSX2 {len(pl)} (its vsync {vs}), the port '
                 f'{len(port)}')
    for i, (a, b) in enumerate(zip(pl, port)):
        if a[0] != b[0]:
            lines.append(f'CAUSE: the loads part at {i + 1}: PCSX2 0x{a[0]:x}, the port 0x{b[0]:x} (another path)')
            return
        n = max(1, min(4, a[1] // 4))
        if a[2][:n] != b[2][:n]:
            lines.append(f'CAUSE: the scratchpad word 0x{a[0]:x} read apart by 0x{fn:x} (load {i + 1}): PCSX2 '
                         + ' '.join(f'{x:08x}' for x in a[2][:n]) + ' / the port ' + ' '.join(f'{x:08x}' for x in b[2][:n])
                         + ': its stores in the frame followed')
            k = next(j for j in range(n) if a[2][j] != b[2][j])
            base = _auto_base(drop=('--cause-writer', '--trace-fn', '--dumps', '--spr-writes'))
            base = [x for i_, x in enumerate(base) if x != '--spr-value' and (i_ == 0 or base[i_ - 1] != '--spr-value')]
            _auto_queue(f'0-cause-spr-{a[0] + 4 * k:x}-{frame}.cmd',
                        base + ['--spr-writes', f'{a[0] + 4 * k:x}@{frame}', '--spr-value', f'{a[2][k]:08x}:{b[2][k]:08x}',
                                '--resume-at', str(max(0, frame - 90))],
                        lines, f'the scratchpad word 0x{a[0] + 4 * k:x}\'s stores at {frame}')
            return
    lines.append(f'CAUSE: the scratchpad loads of 0x{fn:x} the same on both sides ({min(len(pl), len(port))} compared): '
                 f'its registers then (VU0 ones not compared yet); the place to look')


CALLER_SPAN = 0x400  # --cause-reg: the caller's code before the call traced (its computation of the register)


def follow_register(args, lines):
    """(22/12, A165: 0x102fd0 wrote another value from the same memory, its t passed in f12; Harry: the chain follows
    it by itself) a value apart passed in a register: with the port's arithmetic the same as PCSX2's on the traced
    operations (ARITH), the register's value comes from the caller. Step 1 (a trace step's REGS): the caller's code
    before the call queued: PCSX2's trace of it (its operations checked the same way) and the words it read in the
    frame already apart (--trace-fn). Step 2 (that step, --cause-reg): each word apart it read followed as any word
    (--cause); none: said, the place to look (the caller's own register inputs, its caller)."""
    arith = getattr(args, '_arith_apart', None)
    if arith:
        lines.append(f'CAUSE: the start found: the port\'s arithmetic differs from PCSX2\'s on {arith} traced '
                     f'result(s) (ARITH above): the engine\'s operation to fix')
        return
    wr = getattr(args, 'cause_writer', None)
    if wr:
        fn_s, _, f_s = wr.partition('@')
        frame, fn = int(f_s), int(fn_s, 16)
        words = getattr(args, '_trace_fn_apart', None)
        if words is None:
            lines.append('CAUSE: CHECK: the writer\'s reads not known (--trace-fn not run): not concluded')
            return
        if not words:
            lines.append(f'CAUSE: the scratchpad\'s writer 0x{fn:x} read no word of the main memory apart at {frame} and '
                         f'computes as PCSX2 (ARITH): its scratchpad loads set side by side')
            spr_loads_beside(args, fn, frame, lines)
            return
        base = _auto_base(drop=('--cause-writer', '--trace-fn', '--dumps', '--cause-word'))
        # (28/12, A637: 0x150610 read 0x47689c, the counter it was asked about (read, then written one more): followed
        # again, the chain going round) the word the writer was followed for left out: its own store, not its cause
        own = getattr(args, 'cause_word', None)
        if own is not None:
            own_a = int(own, 16) & ~3
            if own_a in words:
                lines.append(f'CAUSE: 0x{own_a:x}, the word 0x{fn:x} writes (followed for it), read too: not followed again')
                words = [w for w in words if w != own_a]
            if not words:
                lines.append(f'CAUSE: the writer 0x{fn:x} read no other word apart: its timing (its caller) to look at')
                return
        lines.append(f'CAUSE: the scratchpad\'s writer 0x{fn:x} read {len(words)} word(s) apart at {frame}: '
                     + ' '.join(f'0x{a:x}' for a in words[:8]) + ': each followed')
        # (23/12, Harry: the same paths made again and again; 0x4750e0, 0x4750e4, 0x4750e8... each followed to the same
        # writer at the same frame) one word followed for each block of neighbouring words (an object's fields are
        # written by the same code at the same moment); every block followed, no cap
        for a, n_ in _one_per_block(words):
            _auto_queue(f'0-cause-auto-{a:x}-{frame}.cmd', base + ['--cause', f'{a:x}@{frame}', '--until',
                                                                  str(frame + 1)], lines,
                        f'0x{a:x} (for {n_} neighbouring word(s)), read apart by 0x{fn:x}, followed')
        return
    reg = getattr(args, 'cause_reg', None)
    if reg:
        _, _, rest = reg.partition('@')
        f_s, _, ra_s = rest.partition(':')
        frame, ra = int(f_s), int(ra_s, 16)
        words = getattr(args, '_trace_fn_apart', None)
        if words is None:
            lines.append('CAUSE: CHECK: the caller\'s reads not known (--trace-fn not run): not concluded')
            return
        if not words:
            lines.append(f'CAUSE: the caller before 0x{ra:x} read no word apart in the frame {frame} and computes as '
                         f'PCSX2 (ARITH): the register comes from its own register inputs (its caller); the place to '
                         f'look')
            return
        base = _auto_base(drop=('--cause-reg', '--trace-fn', '--dumps'))
        lines.append(f'CAUSE: the caller before 0x{ra:x} read {len(words)} word(s) apart in the frame {frame}: '
                     + ' '.join(f'0x{a:x}' for a in words[:8]) + ': each followed')
        # (23/12, Harry: the same paths made again and again; 0x4750e0, 0x4750e4, 0x4750e8... each followed to the same
        # writer at the same frame) one word followed for each block of neighbouring words (an object's fields are
        # written by the same code at the same moment); every block followed, no cap
        for a, n_ in _one_per_block(words):
            _auto_queue(f'0-cause-auto-{a:x}-{frame}.cmd', base + ['--cause', f'{a:x}@{frame}', '--until',
                                                                  str(frame + 1)], lines,
                        f'0x{a:x} (for {n_} neighbouring word(s)), read apart by the caller, followed')
        return
    found = getattr(args, '_regs_apart', None)
    if not found or arith is None:
        return
    if getattr(args, '_cause_inputs_apart', 0):
        # (22/12) words the writer read were already apart: those are followed by the chain, not the registers
        lines.append(f'CAUSE: registers apart ({", ".join(found[0])}) but {args._cause_inputs_apart} word(s) the '
                     f'writer read were already apart: those followed first, not the registers')
        return
    regs, ra, frame, fn = found
    if not ra:
        lines.append('CAUSE: CHECK: registers apart, the caller not known (the port\'s write line): not followed')
        return
    lo = max(0, ra - CALLER_SPAN)
    base = _auto_base(drop=('--cause-reg', '--trace-fn', '--dumps', '--spr-writes'))
    lines.append(f'CAUSE: 0x{fn:x} computes as PCSX2 (ARITH) but its register input(s) {", ".join(regs)} are apart: '
                 f'passed by its caller (the call returns to 0x{ra:x}); the caller\'s code before the call followed')
    _auto_queue(f'0-cause-reg-{ra:x}-{frame}.cmd',
                base + ['--cause-reg', f'{",".join(regs)}@{frame}:{ra:x}', '--cause-no-auto',
                        '--pcsx2-trace', f'{lo:x}-{ra:x}@{frame}', '--trace-fn', f'{lo:x}-{ra:x}@{frame}',
                        '--dumps', f'{frame - 1},{frame},{frame + 1}', '--until', str(frame + 1)], lines,
                f'the caller of 0x{fn:x} before 0x{ra:x}: its trace and its reads apart at {frame}')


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
        # (22/12) the bench's code that concludes a step: replay.py and the trace's checks (arith_check, insn_trace)
        newest = max(os.path.getmtime(os.path.join(here, f)) for f in ('replay.py', 'arith_check.py', 'insn_trace.py')
                     if os.path.isfile(os.path.join(here, f)))
        return os.path.getmtime(done) >= newest
    except OSError:
        return False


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
            m = re.match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x([0-9a-f]+)', ln)
            if ' load 0x' in ln[:30]:
                continue
            ma = re.search(r' addr 0x([0-9a-f]+) size (\d+)', ln)
            t_addr = int(args.cause_twin, 16) if getattr(args, 'cause_twin', None) else addr
            if ma and not (int(ma.group(1), 16) <= t_addr < int(ma.group(1), 16) + int(ma.group(2))):
                continue  # a store of a --pcsx2-watch range, not the word's
            if m:
                k = (int(m.group(2), 16), int(m.group(3), 16))
                by[k] += 1
                last[k] = int(m.group(1))
        at = collections.defaultdict(list)
        for ln in _watch_lines(wlog):
            m = re.match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x[0-9a-f]+ watch 0x[0-9a-f]+ addr 0x([0-9a-f]+) size (\d+)'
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
            m = re.match(r'frame (\d+) dma (\S+) addr 0x([0-9a-f]+) size (\d+)', ln)
            if m and int(m.group(3), 16) <= t_addr < int(m.group(3), 16) + int(m.group(4)):
                dmas[m.group(2)] += 1
                dma_last[m.group(2)] = int(m.group(1))
                ms = re.search(r' src 0x([0-9a-f]+)', ln)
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
                    m = re.search(r'write 0x[0-9a-f]+ size \d+ value 0x([0-9a-f]+) by function 0x([0-9a-f]+) from '
                                  r'0x([0-9a-f]+) frame (\d+)', l)
                    if m and lo <= int(m.group(4)) <= frame:
                        k = (m.group(2), m.group(3))
                        ws.setdefault(k, []).append(int(m.group(4)))
                    elif 'native write' in l:
                        mn = re.search(r'call at 0x([0-9a-f]+), from 0x([0-9a-f]+)\) frame (\d+)', l)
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
                m = re.search(r'cause read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
                              r'([0-9a-f]+) by 0x([0-9a-f]+)', l)
                if m:
                    block.append(m)
                    continue
                mw = re.search(r'write 0x[0-9a-f]+ size \d+ value 0x[0-9a-f]+ by function 0x[0-9a-f]+ from 0x[0-9a-f]+ '
                               r'frame (\d+)', l)
                if mw:
                    if int(mw.group(1)) == wf:
                        cause_reads = block
                    block = []
            writes = [m for m in (re.search(r'write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function '
                                            r'0x([0-9a-f]+) from 0x([0-9a-f]+) frame (\d+)', l) for l in log)
                      if m and int(m.group(6)) == wf]
            before = (f'before the frame PCSX2 {word(p0, addr):08x}, the port {word(q0, addr):08x}; after it PCSX2 '
                      f'{word(p1, addr):08x}, the port {word(q1, addr):08x}' if p0 is not None and p1 is not None
                      else '')
            if not writes:
                # (19/12, 932: the camera written by PCSX2 at 3647, not by the port) the port's writes around it: a word
                # the port writes a frame later (or earlier) with PCSX2's value is a phase shift, not a computation
                allw = [m for m in (re.search(r'write 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) by function '
                                              r'0x([0-9a-f]+) from 0x([0-9a-f]+) frame (\d+)', l) for l in log) if m]
                prev = [m for m in allw if int(m.group(6)) < wf][-3:]
                nxt = [m for m in allw if wf < int(m.group(6)) <= wf + 3][:3]
                desc = lambda ms: ', '.join(f'{int(m.group(6))}: {int(m.group(3), 16) & 0xFFFFFFFF:08x} by 0x{m.group(4)}'
                                            for m in ms) or 'none'
                natives = [m for m in (re.search(r'native write 0x([0-9a-f]+) size (\d+) \(a library call at 0x([0-9a-f]+), '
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
                    m = re.search(r'read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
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
                        m = re.search(r'read 0x([0-9a-f]+) size (\d+) value 0x([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) '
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


def apart_words(a, b):
    """same_but_float_bits for megabytes (numpy): the offsets of the words apart, a float's last bits, zeros and pointers
    on both sides left out."""
    import numpy as np
    u = np.frombuffer(a[:len(a) // 4 * 4], '<u4').astype(np.int64)
    v = np.frombuffer(b[:len(b) // 4 * 4], '<u4').astype(np.int64)
    d = u != v
    zero = ((u | v) & 0x7FFFFFFF) == 0
    eu = (u >> 23) & 0xFF
    near = ((u >> 23) == (v >> 23)) & (eu > 0) & (eu < 255) & (np.abs((u & 0x7FFFFF) - (v & 0x7FFFFF)) <= RESYNC_ULPS)
    ptr = (u >= 0x100000) & (u < 0x2000000) & (v >= 0x100000) & (v < 0x2000000) & (((u | v) & 3) == 0)
    return [int(i) * 4 for i in np.nonzero(d & ~zero & ~near & ~ptr)[0]]


TOLERATED = {}  # kind -> {'words': n, 'frames': set(), 'examples': [...]}: what the comparison left out, in the report
TOLERATED_WORDS = {}  # (21/12) address -> the first frame a float word was left out (drift, last bits, +0/-0)
LOADED_WORDS = set()  # (21/12) state.txt "loaded" words
TIMING_WORDS = set()  # (22/12) words the chain found apart by a timing only (games/<game>/timing_words.txt)
KEEP_RAM = set()  # the port's memories asked with --dumps: never deleted
TIMING_FILE = None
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


FLOATS_GIVEN = {'words': 0}
ADVANCE_T = {'n': 0, 'tap': 0.0, 'counter': 0.0, 'pause': 0.0}
CP_TAINT_WAIT = 60  # a phase waited for this many of PCSX2's frames or more: no checkpoint after it in that run
CP_SUSPECT = 300  # checkpoints this close before a divergence dropped; a resumed run out of step this soon: dropped
GIVEN_DIFFS = []  # (the port's frame, first address): differences of the run given from the port
NOTED_WORDS = []  # (the port's frame, address, PCSX2's value, the port's): single words apart, noted


def float_bits_apart(a, b):
    """The offsets of the words that are floats a few last bits apart (same_but_float_bits's rule), nothing else."""
    out = []
    for i in range(0, min(len(a), len(b)) - 3, 4):
        u, v = int.from_bytes(a[i:i + 4], 'little'), int.from_bytes(b[i:i + 4], 'little')
        if u == v or (u | v) & 0x7FFFFFFF == 0:
            continue
        eu = (u >> 23) & 0xFF
        if (u >> 23) == (v >> 23) and 0 < eu < 255 and abs((u & 0x7FFFFF) - (v & 0x7FFFFF)) <= RESYNC_ULPS:
            out.append(i)
    return out


def transitions(trace):
    """[(frame, value)] where the value changes, from [(frame, value)] in order."""
    out = []
    for f, v in trace:
        if not out or out[-1][1] != v:
            out.append((f, v))
    return out


def load_draws(path):
    """[(address, size)] of the words a draw writes (games/<game>/state.txt: "draw <address> <size> [what]"): the
    random state is held at the port's value from just before the draw until PCSX2 has drawn too."""
    if not os.path.isfile(path):
        return []
    out = []
    for line in open(path, encoding='utf-8'):
        m = re.match(r'draw\s+0x([0-9a-fA-F]+)\s+(\d+)', line)
        if m:
            out.append((int(m.group(1), 16), int(m.group(2))))
    return out


def describe_part(part):
    if part['pointer'] is not None:
        return f"*0x{part['pointer']:08x}+0x{part['address']:x} ({part['size']} bytes)"
    return f"0x{part['address']:08x} ({part['size']} bytes)"


def cursor_samples(directions):
    """The port's frames whose memory tells a menu's cursor apart: 4 frames and 1 frame before each direction, and
    CURSOR_SETTLE frames after the last one let go."""
    out = set()
    for f, _, _ in directions:
        out |= {f - 4, f - 1}
    f, _, h = directions[-1]
    out.add(f + h + CURSOR_SETTLE)
    return out


def find_clocks(paths):
    """[(address, value at the last)] of the 32-bit words that grow by exactly 1 from each of these memories to the
    next (the port's memory at 3 frames in a row): the game's own counters (a round's time, a screen's frames)."""
    import array
    data = []
    for path in paths:
        a = array.array('I')
        with open(path, 'rb') as fh:
            a.frombytes(fh.read())
        data.append(a)
    page = 1024  # words
    out = []
    for start in range(0, len(data[0]), page):
        chunks = [d[start:start + page] for d in data]
        if chunks[0] == chunks[1] or chunks[1] == chunks[2]:
            continue
        for i, (a, b, c) in enumerate(zip(*chunks)):
            if b == (a + 1) & 0xFFFFFFFF and c == (b + 1) & 0xFFFFFFFF:
                out.append(((start + i) * 4, c))
    return out


def find_cursors(run, by_screen, lines, static_end=None, data_start=0x100000):
    """{direction's frame: {'words', 'before', 'after' (their values in the port), 'button', 'held', 'at' (the port's
    frame of the check)}} for the menus whose cursor is told apart: the words that stand still just before each
    direction (4 frames before and 1 frame before: the same) and are different before each next one (the cursor moved:
    a word that only animates also changes in the 3 frames before a press, so it is left out)."""
    import array

    def memory(f):
        path = os.path.join(run, 'ram', f'ram_{f}.bin')
        if not os.path.isfile(path):
            return None
        data = array.array('I')
        with open(path, 'rb') as fh:
            data.frombytes(fh.read())
        return data

    def differing(a, b):
        diff = int.from_bytes(a.tobytes(), 'little') ^ int.from_bytes(b.tobytes(), 'little')
        d = array.array('I')
        d.frombytes(diff.to_bytes(len(a) * 4, 'little'))
        return {i for i, v in enumerate(d) if v}

    out = {}
    for k, directions in sorted(by_screen.items()):
        if len(directions) > CURSOR_PRESSES or len(directions) < 2:
            continue
        before = [memory(f - 1) for f, _, _ in directions]
        early = [memory(f - 4) for f, _, _ in directions]
        f, _, h = directions[-1]
        last = memory(f + h + CURSOR_SETTLE)
        if any(m is None for m in before + early) or last is None:
            continue
        settled = before + [last]
        # The same small step at each direction (a menu's cursor, or its count of moves), small values, standing still
        # just before each direction. Not the values themselves: only the step is compared in PCSX2 (where such a count
        # may have started elsewhere).
        moving = None
        for a, b in zip(settled, settled[1:]):
            moved = differing(a, b)
            moving = moved if moving is None else moving & moved
            if not moving:
                break
        for a, b in zip(early, before):
            if not moving:
                break
            moving -= differing(a, b)
        keep = set()
        for i in moving or ():
            values = [m[i] for m in settled]
            if max(values) >= CURSOR_LARGEST:
                continue
            d = [(y - x) for x, y in zip(values, values[1:])]
            by_button = {}
            for (_, button, _), x in zip(directions, d):
                by_button.setdefault(button, set()).add(x)
            # each direction always the same step (a word that only flips back and forth is left out)
            if all(0 < abs(x) <= CURSOR_STEP for x in d) and all(len(v) == 1 for v in by_button.values()):
                keep.add(i)
        # A word in the memory the game allocates is elsewhere in PCSX2 (14/12, partie2: the character select's
        # cursor taken at 0x88e6a0 and 0x8b0040, never moving in PCSX2: RIGHT pressed again 60 times, another
        # character, then the demo). Such a word is found again through a pointer of the game's own variables (below
        # static_end) that points a little before it in all these memories: read in PCSX2, plus the same offset.
        located = {}
        if static_end and any(i * 4 >= static_end for i in keep):
            pointers = {}
            first = settled[0]
            for j in range(data_start // 4, min(static_end // 4, len(first))):  # its data, not its code
                v = first[j]
                if static_end <= v < 0x2000000 and all(m[j] == v for m in settled[1:]):
                    pointers.setdefault(v, j * 4)
            targets = sorted(pointers)
            import bisect
            for i in keep:
                if i * 4 < static_end:
                    located[i] = i * 4
                    continue
                at = bisect.bisect_right(targets, i * 4) - 1
                if at >= 0 and i * 4 - targets[at] < 0x10000:
                    located[i] = (pointers[targets[at]], i * 4 - targets[at])
            keep = {i for i in keep if i in located}
        else:
            located = {i: i * 4 for i in keep}
        moving = keep
        if not moving or len(moving) > CURSOR_WORDS:
            lines.append(f'screen {k}: no cursor told apart ({len(moving or ())} words moving with its directions)')
            print(lines[-1], flush=True)
            continue
        words = sorted(moving)
        lines.append(f'screen {k}: cursor ' + ' '.join(f'0x{located[i]:x}' if isinstance(located[i], int) else
                                                      f'*0x{located[i][0]:x}+0x{located[i][1]:x}' for i in words) +
                     f' ({len(directions)} directions checked)')
        print(lines[-1], flush=True)
        for n, (f, button, h) in enumerate(directions):
            at = directions[n + 1][0] - 2 if n + 1 < len(directions) else f + h + CURSOR_SETTLE
            out[f] = {'words': [located[i] for i in words], 'delta': [settled[n + 1][i] - settled[n][i] for i in words],
                      'button': button, 'held': h, 'at': at, 'first': n == 0}
    return out


NATIVE_RAND = {}


def native_rand(run):
    """{frame: the port's native rand state at its end} from a port run's log (port.py --native-rand)."""
    if run not in NATIVE_RAND:
        found = {}
        log = os.path.join(run, 'port.log')
        if os.path.isfile(log):
            for line in open(log, encoding='utf-8', errors='replace'):
                m = re.search(r'\[bench\] frame (\d+) rand 0x([0-9a-f]+)', line)
                if m:
                    found[int(m.group(1))] = int(m.group(2), 16)
        NATIVE_RAND[run] = found
    return NATIVE_RAND[run]


def random_words(random_state):
    """[(address, bytes)] of the random state's blocks at fixed addresses (watched in the port at every frame's end)."""
    return [(part['address'], part['size']) for part in random_state
            if part['pointer'] is None and not part.get('native')]


def random_by_frame(run, random_state, wanted):
    """{frame: [(part, its bytes)]} of the random state at the end of the frames wanted in a port run (its log:
    "[bench] frame N range 0xADDRESS <hex>" for the blocks, "[bench] frame N rand" for a native rand): what PCSX2 is
    given frame by frame (wanted None: every frame)."""
    log = os.path.join(run, 'port.log')
    blocks, native = {}, native_rand(run)
    if os.path.isfile(log):
        for line in open(log, encoding='utf-8', errors='replace'):
            m = re.match(r'\[bench\] frame (\d+) range 0x([0-9a-f]+) ([0-9a-f]*)', line)
            if m and (wanted is None or int(m.group(1)) in wanted):
                blocks.setdefault(int(m.group(1)), {})[int(m.group(2), 16)] = bytes.fromhex(m.group(3))
    out = {}
    for f, found in blocks.items():
        parts = []
        for part in random_state:
            if part.get('native'):
                if f in native:
                    parts.append((part, native[f].to_bytes(8, 'little')[:part['size']]))
                continue
            if part['pointer'] is None and (part['address'] & 0x1FFFFFF) in found:
                parts.append((part, found[part['address'] & 0x1FFFFFF][:part['size']]))
        out[f] = parts
    return out


def ranges_by_frame(run):
    """{frame: {address: bytes}} of the blocks a port run's log has ("[bench] frame N range 0xADDRESS <hex>")."""
    out = {}
    log = os.path.join(run, 'port.log')
    if os.path.isfile(log):
        for line in open(log, encoding='utf-8', errors='replace'):
            m = re.match(r'\[bench\] frame (\d+) range 0x([0-9a-f]+) ([0-9a-f]*)', line)
            if m:
                out.setdefault(int(m.group(1)), {})[int(m.group(2), 16)] = bytes.fromhex(m.group(3))
    return out


def word_blocks(words, gap=64):
    """[(address, bytes)] covering these word addresses, neighbours within `gap` bytes in one block."""
    out = []
    for a in sorted(words):
        if out and a - (out[-1][0] + out[-1][1]) <= gap:
            out[-1] = (out[-1][0], a + 4 - out[-1][0])
        else:
            out.append((a, 4))
    return out


def state_parts(path, random_state):
    """[(part, its bytes)] of the random state in a memory written by the port (ram/ram_<frame>.bin): a "native-rand"
    part from the run's log at that frame (the port's rand is the engine's: its copy in the game's memory stays at 1)."""
    with open(path, 'rb') as fh:
        memory = fh.read()
    out = []
    for part in random_state:
        if part.get('native') and not GAME_RAND:
            m = re.search(r'ram_(\d+)\.bin$', path)
            states = native_rand(os.path.dirname(os.path.dirname(path)))
            if m and int(m.group(1)) in states:
                out.append((part, states[int(m.group(1))].to_bytes(8, 'little')[:part['size']]))
                continue
            print(f"note: no native rand state in the port's log for {path} (a build with patches/bozoengine-native-rand); "
                  f"its memory's copy is given instead", flush=True)
        address = part['address']
        if part['pointer'] is not None:
            p = part['pointer'] & 0x1FFFFFF
            address += int.from_bytes(memory[p:p + 4], 'little')
        address &= 0x1FFFFFF
        out.append((part, memory[address:address + part['size']]))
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
        m = re.match(r'frame (\d+) scene 0x([0-9a-f]+)', line)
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


def shot_moments(anchors, end):
    """The port's frames of the screenshots: SHOT_AFTER into each screen (from the title on), every SHOT_EVERY in long
    ones."""
    out = []
    for n, (frame, scene) in enumerate(anchors):
        stop = anchors[n + 1][0] if n + 1 < len(anchors) else end
        f = frame + SHOT_AFTER
        while f < stop - 10:
            out.append(f)
            f += SHOT_EVERY
    return out


def dynamic_words(paths):
    """The words (byte offsets) that are not the same in all these memories (the port's ram dumps of nearby frames):
    the game's state as it moves. Pages the same in all are skipped at once."""
    datas = [open(p, 'rb').read() for p in paths]
    size = min(len(d) for d in datas)
    out = []
    for off in range(0, size, 4096):
        pages = [d[off:off + 4096] for d in datas]
        if all(pg == pages[0] for pg in pages[1:]):
            continue
        for i in range(0, len(pages[0]), 4):
            first = pages[0][i:i + 4]
            if any(pg[i:i + 4] != first for pg in pages[1:]):
                out.append(off + i)
    return out, datas


def port_build_stamp(game):
    """The port's program as installed (path, size, time): a pass of the port is kept while it does not change."""
    try:
        import port as port_mod
        program = game['port']['program']
        _, _, _, config = port_mod.find_game(game['port'].get('lutris_game') or None, program)
        # the program itself, beside what Lutris starts (15/12: Lutris's game.exe is a launcher, the same file at each
        # build: the passes of an older program were kept)
        # (15/12: the bench's own build, [port] folder, not Lutris's: game_folder; the player's program was hashed and
        # passes of an older bench build were kept)
        exe = os.path.join(port_mod.game_folder(game['port'], config), program)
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
        path = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
        return [l.strip() for l in open(path, encoding='utf-8') if l.strip() and not l.lstrip().startswith('#')]
    except OSError:
        return []


import threading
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
                    card=None, save_state_at=None, extra_env=()):
    command = [sys.executable, os.path.join(HERE, 'port.py'), '--frames', str(frames), '--name', name,
               '--pad-script', script_path, '--shots', ','.join(str(f) for f in shots), '--game', game['path']]
    if not GAME_RAND:  # (25/12) the game's own rand (PS2X_NO_NATIVE with libc): its state is in its memory, as PCSX2's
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
               (re.match(r'\s*frame\s+(\d+)\s+scene\s+0x([0-9a-f]+)', l) for l in out.stdout.splitlines()) if m]
    return run, screens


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


REFERENCE_STATE_EVERY = 2000  # (29/12) PCSX2's states in its reference: 11 for a 22,000-vsync recording
PORT_FOLLOW_STATE_EVERY = 300  # (29/12) the port's in a follow (38 MB each); (30/12, A876: none before the difference
# at the port's frame ~1,400 with every 4000 frames; A883: by frames ended, none during a film, a cause's pass through a
# whole film) every 300 vblanks (PS2X_SAVE_STATE_EVERY_VBLANKS), the 3 newest kept
PORT_FOLLOW_STATES_KEPT = 3
PORT_STATE_NAME = re.compile(r'frame_(\d+)(?:_v_(\d+))?\.bin$')


def follow_states(st_dir):
    """(30/12) the follow's states: [(vblank or 0, frame, file name)], oldest first"""
    out = []
    for f in os.listdir(st_dir) if os.path.isdir(st_dir) else []:
        m = PORT_STATE_NAME.match(f)
        if m:
            out.append((int(m.group(2) or 0), int(m.group(1)), f))
    return sorted(out)


def pad_polls(events):
    """(30/12, A902: PCSX2's input recording's frames run 4 to 6 ahead of its vsyncs: a stick nudge of the recording's
    frame 492 read by the game at vsync 488, keyed 4 vsyncs late in the port) the pad's polls PCSX2 logs (the bench's
    PCSX2 from 5560f1f: "padcmd slot 0 cmd 0x42 ... buttons B sticks a b c d"): {vsync: its first 6 bytes}"""
    out = {}
    if not os.path.isfile(events):
        return out
    pat = re.compile(r'frame (\d+) padcmd slot 0 cmd 0x42 .* buttons ([0-9a-f]{4}) sticks ([0-9a-f]{2}) ([0-9a-f]{2}) '
                     r'([0-9a-f]{2}) ([0-9a-f]{2})')
    with open(events, encoding='utf-8', errors='replace') as fh:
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
        for l in open(port_log, errors='replace'):
            m = re.search(r"the OSD settings from the console's NVM: \S+ \(language (\d+)", l)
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


def _sound_slice(path, start, count):
    """`count` stereo samples (signed 16-bit, left then right) of a bench sound file from sample `start`: a list of
    (left, right); shorter at the file's end."""
    import array
    a = array.array('h')
    with open(path, 'rb') as f:
        f.seek(start * 4)
        data = f.read(count * 4)
    a.frombytes(data[:len(data) // 4 * 4])
    if sys.byteorder != 'little':
        a.byteswap()
    return list(zip(a[0::2], a[1::2]))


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
    for l in open(os.path.join(ref_out, 'pcsx2_events.txt'), errors='replace'):
        m = re.match(r'frame (\d+) vsync .* snd (\d+)', l)
        if m:
            pc_snd[int(m.group(1))] = int(m.group(2))
    for l in open(port_log, errors='replace'):
        m = re.match(r'\[bench-iop\] vblank (\d+) snd (\d+)', l)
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
        a = _sound_slice(pc_file, pa, pb - pa)
        lo = max(0, qa - reach)
        b = _sound_slice(port_file, lo, (qa - lo) + (pb - pa) + reach)
        if not a or len(b) < len(a):
            continue
        fields += 1
        if pb - pa != qb - qa:
            lengths[(pb - pa, qb - qa)] += 1
            if first_len is None:
                first_len = (w, q, c_, pb - pa, qb - qa)
        k = _exact_lag(a, b, qa - lo, reach, lag)
        if k == 0:
            same += 1
            if not any(x != (0, 0) for x in a):
                silent += 1
        elif k is not None:
            shifted += 1
            shifts[k] += 1
            if first_shift is None:
                first_shift = (w, q, c_, k)
        else:
            unmatched += 1
            if first is None:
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
        m = re.match(r'\[bench-iop\] SPU2 key (on|off): core (\d+), voice (\d+)(?:, from (0x[0-9a-f]+), pitch (0x[0-9a-f]+))?', line)
        if m:
            return f'SPU key{m.group(1)}', (int(m.group(2)), int(m.group(3))) + (
                (int(m.group(4), 16), int(m.group(5), 16)) if m.group(4) else ())
    if line.startswith('[bench-iop] SPU2 AutoDMA: core '):
        m = re.match(r'\[bench-iop\] SPU2 AutoDMA: core (\d+), (\d+) bytes', line)
        if m:
            return 'SPU AutoDMA', (int(m.group(1)), int(m.group(2)))


JOURNAL_KINDS = [(_j_pcsx2_cdread, _j_port_cdread), (_j_pcsx2_sif, _j_port_sif), (_j_pcsx2_sif0, _j_port_sif0),
                 (_j_pcsx2_spu, _j_port_spu)]


def _jf(payload):
    return ' '.join(f'{x:#x}' if isinstance(x, int) else str(x) for x in payload)


def compare_journal(events, port_log, upto_vsync=None, from_vsync=0, from_vblank=0):
    """(30/12, one journal of events on both sides) every kind of event both sides log (JOURNAL_KINDS, and the
    "event KIND PAYLOAD" lines of either side), each kind's sequence beside the other side's from the first four
    alike, the first event apart of each kind; the earliest of them (by PCSX2's vsync) said first"""
    pr, po = {}, {}
    with open(events, encoding='utf-8', errors='replace') as fh:
        for line in fh:
            m = re.match(r'frame (\d+) ', line)
            if not m:
                continue
            v = int(m.group(1))
            if upto_vsync is not None and v > upto_vsync:
                break
            if v < from_vsync:  # (A899: the boot's packets, PCSX2's BIOS loading its modules, not the game's)
                continue
            got = None
            m2 = re.match(r'frame \d+ event (\S+) (.*)', line)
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
    for line in open(port_log, encoding='utf-8', errors='replace'):
        if line.startswith('[bench] vblank '):
            vblank = int(line.split()[2])
            continue
        if vblank < from_vblank:
            continue
        got = None
        m2 = re.match(r'\[bench-event\] (\S+) (.*)', line)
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
    with open(events, encoding='utf-8', errors='replace') as fh:
        for line in fh:
            if ' cdread lsn ' in line:
                w = line.split()
                pr.append((int(w[4]), int(w[8])))
    po = []
    for line in open(port_log, encoding='utf-8', errors='replace'):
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
    with open(events, encoding='utf-8', errors='replace') as fh:
        for line in fh:
            if ' dma-out sif1 ' not in line or ' words ' not in line or ' cyc ' not in line:
                continue
            w = line.split(' words ', 1)[1].split(' cyc ')
            words = w[0].split()
            if len(words) < 13:
                continue
            pr.append((key(int(words[6], 16), [int(x, 16) for x in words[8:13]]), int(w[1].split()[0]) / 8))
    po = []
    for line in open(port_log, encoding='utf-8', errors='replace'):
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



_DISC_NAMES = {}


def disc_namer(game):
    """(30/12, A916, rule 5: a sector's file found by hand in the packs' leaves) a function naming a disc sector: the
    disc's file holding it (ISO 9660), and inside the game's archive ([disc] archive, e.g. ROOT.OLK) the archive's leaf
    holding it, from the port's leaves lists ([disc] leaves: files beside the port's program, "name offset size" in
    hexadecimal, offsets from the archive's start)."""
    key = game['game']['key']
    if key in _DISC_NAMES:
        return _DISC_NAMES[key]
    import ps2_disc
    files, leaves, archive = [], [], None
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
            _, _, _, config = port_mod.find_game(game['port'].get('lutris_game') or None, game['port']['program'])
            folder = port_mod.game_folder(game['port'], config)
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

    def name(lsn):
        for fname, l, n in files:
            if l <= lsn < l + (n + 2047) // 2048:
                if archive and l == archive[0]:
                    off = (lsn - l) * 2048
                    hit = next((lf for o, sz, lf in leaves if o <= off < o + sz), None)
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
    with open(events, encoding='utf-8', errors='replace') as fh:
        for line in fh:
            if ' cdread lsn ' in line:
                p = line.split()
                if int(p[1]) > upto_vsync:
                    break
                pr.append((int(p[1]), int(p[4]), int(p[6])))
    po, vb = [], 0
    for line in open(port_log, encoding='utf-8', errors='replace'):
        if line.startswith('[bench] vsync '):
            vb = int(line.split()[2])
            if vb + offset > upto_vsync:
                break
        elif '[bench-iop] cdread lsn ' in line:
            p = line.split()
            po.append((vb + offset, int(p[3]), int(p[5])))
    # the sectors each side read (the boot left out: PCSX2's BIOS loads its modules where the port does not): a read is
    # "only" when none of its sectors was read by the other side (a film's stream read in other pieces is not)
    boot = 200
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


def compare_disc_files(events, port_log, upto_vsync, offset, namer, late=30):
    """(31/12, A969-A973, Harry: "que les films, que les sons se lancent bien") the disc's files read on each side, by
    name (the film's MOVIE.AFS, a stage's pack...), each with its first read: a file PCSX2 reads and the port never does
    (a film or a sound that never starts) and a file the port starts reading more than `late` fields later are
    differences (rule 6), whatever the screen and the counter show"""
    if not namer:
        return ['disc files: not compared (no disc names)']
    first_a, first_b, last_a, last_b = {}, {}, {}, {}
    count_a, count_b = collections.Counter(), collections.Counter()
    with open(events, encoding='utf-8', errors='replace') as fh:
        for line in fh:
            if ' cdread lsn ' in line:
                p = line.split()
                if int(p[1]) > upto_vsync:
                    break
                if int(p[1]) < 200:
                    continue
                n_ = namer(int(p[4])) or f'sector {p[4]}'
                first_a.setdefault(n_, int(p[1]))
                last_a[n_] = int(p[1])
                count_a[n_] += 1
    vb = 0
    for line in open(port_log, encoding='utf-8', errors='replace'):
        if line.startswith('[bench] vsync '):
            vb = int(line.split()[2])
            if vb + offset > upto_vsync:
                break
        elif '[bench-iop] cdread lsn ' in line and vb + offset >= 200:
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
    return out


def compare_sound_presence(ref_out, folder, port_log, upto_v, offset, block=50, loud=200, quiet=20):
    """(31/12, Harry: "que les sons se lancent bien") whatever the counter shows, second by second (`block` fields) from
    vsync 200: a second where one side plays sound (rms over `loud`) and the other is silent (rms under `quiet`) is a
    sound that did not start, or did not stop (rule 6). PCSX2's vsync v against the port's vblank v - offset."""
    pc_file, port_file = os.path.join(ref_out, 'sound.raw'), os.path.join(folder, 'port_sound.raw')
    if not (os.path.isfile(pc_file) and os.path.isfile(port_file)):
        return ['sound presence: not checked (no sound file)']
    pc_snd, port_snd = {}, {}
    for l in open(os.path.join(ref_out, 'pcsx2_events.txt'), errors='replace'):
        m = re.match(r'frame (\d+) vsync .* snd (\d+)', l)
        if m:
            pc_snd[int(m.group(1))] = int(m.group(2))
    for l in open(port_log, errors='replace'):
        m = re.match(r'\[bench-iop\] vblank (\d+) snd (\d+)', l)
        if m:
            port_snd[int(m.group(1))] = int(m.group(2))

    def rms(path, a, b):
        if a is None or b is None or b <= a:
            return None
        x = _sound_slice(path, a, min(b - a, 96000))
        if not x:
            return None
        return (sum(l * l + r * r for l, r in x) / (2 * len(x))) ** 0.5
    bad, checked = [], 0
    for v in range(200, upto_v - block, block):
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
    with open(events, encoding='utf-8', errors='replace') as fh:
        for line in fh:
            if ' dma-out sif1 ' not in line or ' words ' not in line:
                continue
            f = int(line.split()[1])
            if f > upto_vsync:
                break
            words = line.split(' words ', 1)[1].split(' cyc ')[0].split()
            if len(words) >= 13 and int(words[6], 16) == 0x8000000a:
                k = (int(words[11], 16), int(words[12], 16))
                pc[k] += 1
                first.setdefault(k, []).append(f)
    # (30/12, A863: the port run on to its vblank 20 796, its calls all counted against PCSX2's to 3 700) the port's
    # calls up to the game's counter PCSX2 had at that vsync
    for line in open(port_log, encoding='utf-8', errors='replace'):
        if upto_counter is not None and line.startswith('[bench] vblank ') and ' watch ' in line:
            m_ = re.search(r'watch 0x[0-9a-f]+=0x([0-9a-f]+)', line)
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
                     and 200 <= first[k][po[k]] < upto_vsync - 300)  # the boot left out (PCSX2's BIOS calls)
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


LEARNED_FILE = 'learned.json'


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
    if not GAME_RAND:
        command.append('--native-rand')
    if getattr(args, 'skips', None):
        command += ['--skip', ','.join(f'{a:x}' for a, _ in args.skips)]
    items = list(port_env if port_env is not None else (getattr(args, 'port_env', None) or [])) + list(extra_env)
    for item in items + bench_iop_env(game, items):
        command += ['--env', item]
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
        for _, _, fn_, _ in load_seeds(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')):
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
    until_ = int(getattr(args, 'until', 0) or 0)
    while proc.poll() is None and (difference is None or run_on):
        time.sleep(2)
        take()
        if sheets:  # (30/12) the follow's states rolled: the newest kept (the disk's rule)
            try:
                for _, _, f_ in follow_states(states)[:-PORT_FOLLOW_STATES_KEPT]:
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
        fp_path = os.path.join(folder, 'passes.json')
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
    # (31/12, A969-A973) the port's frames frozen while its vblanks go on (a game stuck in a load or a film whose data
    # never comes), whatever the screen word shows: said beside the result
    try:
        import autostate
        fv_ = autostate.frame_vblanks(log)
        if fv_:
            last_f_, last_vb_ = max(fv_.items(), key=lambda kv: kv[0])
            all_vb_ = max((int(m_.group(1)) for m_ in (re.match(r'\[bench\] vsync (\d+) cycle', l_)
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
            lines.extend(compare_disc_reads(os.path.join(out, 'pcsx2_events.txt'), log))
        except Exception as e:  # noqa: BLE001
            lines.append(f'disc reads: not compared ({e})')
        try:
            k_ = min(p_, len(port_vblanks) - 1)
            lines.extend(compare_disc_sectors(os.path.join(out, 'pcsx2_events.txt'), log, v,
                                              v - port_vblanks[k_] if port_vblanks else 0, namer=disc_namer(game)))
            lines.extend(compare_disc_files(os.path.join(out, 'pcsx2_events.txt'), log, v,
                                            v - port_vblanks[k_] if port_vblanks else 0, disc_namer(game)))
        except Exception as e:  # noqa: BLE001
            lines.append(f'disc sectors: not compared ({e})')
    if any(i.startswith('PS2X_BENCH_IOP_SIFLOG=') for i in items):
        try:
            lines.extend(compare_sif_packets(os.path.join(out, 'pcsx2_events.txt'), log))
        except Exception as e:  # noqa: BLE001
            lines.append(f'SIF packets: not compared ({e})')
        try:
            lines.extend(compare_rpc_calls(os.path.join(out, 'pcsx2_events.txt'), log, v,
                                           upto_counter=ref[min(v, len(ref) - 1)][0] if ref else None))
        except Exception as e:  # noqa: BLE001
            lines.append(f'RPC calls: not compared ({e})')
    if any(i.startswith(('PS2X_BENCH_IOP_CDLOG=', 'PS2X_BENCH_IOP_SIFLOG=')) for i in items):
        try:
            # from the game's start on both sides: its counter's first value other than 0
            j_v = next((i for i, (c_, _) in enumerate(ref) if c_), 0)
            j_q = next((port_vblanks[i] for i, (c_, _) in enumerate(port) if c_), 0)
            lines.append(f'JOURNAL: from the game\'s start, PCSX2 vsync {j_v}, the port vblank {j_q}')
            lines.extend(compare_journal(os.path.join(out, 'pcsx2_events.txt'), log, upto_vsync=v, from_vsync=j_v,
                                         from_vblank=j_q))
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
            last_v_ = max((int(m_.group(1)) for m_ in (re.match(r'\[bench\] vsync (\d+) cycle', l_)
                                                         for l_ in open(log, errors='replace')) if m_), default=0)
            args._vblank_limit = last_v_ + 10 if last_v_ else None
        except OSError:
            args._vblank_limit = None
        # (31/12, with Harry: state.txt's lines found by the bench, for every port) the seed line found on its own and
        # set beside state.txt's; written there (marked auto) when state.txt has none
        try:
            lines.extend(auto_state(game, log))
        except Exception as e:  # noqa: BLE001
            lines.append(f'AUTO STATE: not found ({e})')
        # (31/12, rule 26) --autostate: the time words (vblank, timer) found from the game's memory on consecutive
        # frames of a pass of the follow's own script, set beside state.txt's
        if getattr(args, 'autostate', False):
            try:
                lines.extend(auto_time_words(args, game, folder, log))
            except Exception as e:  # noqa: BLE001
                lines.append(f'AUTO STATE time words: not found ({e})')
        try:
            lines.extend(compare_seeds(game, out, log))
        except Exception as e:  # noqa: BLE001
            lines.append(f'SEED: not compared ({e})')
        # (31/12, rule 5: A946-A962 traced by hand) the seed's time followed down on its own: the IOP's answers
        # command by command, the kernel calls, the drive's seeks and sectors
        try:
            win_ = None
            for l_ in lines:
                m_ = re.search(r'SEED counters: set at PCSX2 vsync (\d+) .*stopped at PCSX2 vsync (\d+)', l_)
                if m_:
                    win_ = (int(m_.group(1)), int(m_.group(2)))
            lines.extend(trace_seed_time(out, log, window=win_))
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
            follow_trace(args, game, script_path, folder, v, port_frames[k], lines, first_frame=boot_end,
                         fieldmap=fieldmap)
        follow_sheets(args, game, out, command, ref, port, port_frames, v if difference else None, folder, lines,
                      port_pubs=port_pubs)
    # (30/12, Harry: the bench learns by itself) the pass beside the last valid one, the causes kept (--learned)
    # (a difference made on purpose, PS2X_POKE: a test of the bench, nothing learnt from it)
    if sheets and not tag and not getattr(args, '_follow_invalid', False) and \
            not any(l.startswith('NOT DETERMINISTIC') for l in lines) and \
            not any(e.startswith('PS2X_POKE=') for e in items):
        try:
            learn_from_follow(args, game, lines, v if difference else None, v)
        except Exception as e:  # noqa: BLE001
            lines.append(f'learned: not kept ({e})')
    return v if difference else None


def pcsx2_commit():
    source = os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')
    return open(source).read().split()[-1][:12] if os.path.isfile(source) else 'unknown'


def follow_moments(pcsx2_events, port_log, off, lo, hi, lines):
    """(29/12, the moment's cause chained to the tracing) a difference in time only: the disc's reads of the window
    on both sides, paired in order by sector, each one's frame (PCSX2's vsync less the window's offset) and its drive
    start in IOP cycles after the vblank before it. Every read is listed (follow/NAME/trace/moments.txt); the first one
    that came at another frame, or whose drive started at another moment, is said."""
    p_at, last_v = [], None
    try:
        for l in open(pcsx2_events, errors='replace'):
            m = re.match(r'frame (\d+) vsync iop (\d+)', l)
            if m:
                last_v = int(m.group(2))
                continue
            m = re.match(r'frame (\d+) cdread lsn (\d+) sectors (\d+) iop (\d+)', l)
            if m and last_v is not None:
                p_at.append((int(m.group(2)), int(m.group(1)) - off, (int(m.group(4)) - last_v) & 0xffffffff))
        q_at = []
        frame_of = None
        for l in open(port_log, errors='replace'):
            m = re.search(r'event cdread lsn (\d+) sectors \d+ frame (\d+)', l)
            if m:
                frame_of = int(m.group(2))
            m = re.search(r'event cdreadat lsn (\d+) after-vblank (\d+) iop', l)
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


IOP_HW_REGS = {0x1070: 'I_STAT', 0x1074: 'I_MASK', 0x10F0: 'DPCR', 0x10F4: 'DICR', 0x1570: 'DPCR2', 0x1574: 'DICR2'}
for _n in range(14):
    _b = 0x1080 + 0x10 * _n if _n < 7 else 0x1500 + 0x10 * (_n - 7)
    for _k, _r in enumerate(('MADR', 'BCR', 'CHCR', 'TADR')):
        IOP_HW_REGS[_b + 4 * _k] = f'DMA{_n} {_r}'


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
                m = re.match(r'cdseek lsn (\d+).* iop (\d+)', body)
                if m and int(m.group(1)) <= sector < int(m.group(1)) + 64:
                    seek_at, in_read, out_ = int(m.group(2)), True, [f'seek {m.group(1)}']
                elif in_read and len(out_) > 1:
                    break
                continue
            if not in_read:
                continue
            m = re.search(r' iop (\d+)', ' ' + body)
            if m and body.split()[0] in ('cdready', 'cdsector', 'cddmastart', 'cdwaitdma'):
                what = body.split()[0][2:]
                lsn = re.search(r'lsn (\d+)', body)
                buf = re.search(r'buffered (\d+)', body)
                out_.append(f'{what}{(" " + lsn.group(1)) if lsn else ""}@{int(m.group(1)) - seek_at}'
                            f'{("/b" + buf.group(1)) if buf else ""}')
                if len(out_) > events:
                    break
        return out_
    return [f'DRIVE timeline PCSX2: ' + ' '.join(side(ev_path, '')),
            f'DRIVE timeline the port: ' + ' '.join(side(port_log, '[bench-iop]'))]


def trace_seed_time(out, port_log, limit=40, window=None):
    """(31/12, rule 5: what A946-A962 followed by hand, now the bench's own) the seed's clocks apart, its causes
    followed on both sides, from the reference's event log (out/pcsx2_events.txt) and the port's log:
    - RPC TIMES: each SIF command (its sequence word) from its sending to the IOP's answer, in the IOP's cycles
      (PCSX2's "dma-out sif1 ... iop N" / "dma sif0 ... iop M", the bench IOP's "sif EE->IOP" / "sif0 to"), the
      commands apart sorted by size;
    - KERNEL CALLS: the kernel calls by number in the same span on both sides (PCSX2's BENCH_KERNEL_TIMES lines of
      vsyncs 100-199, the port's PS2X_KERNEL_LOG), counted, from the first command paired to the last;
    - DRIVE: the drive's seeks paired by sector in order (PCSX2's "cdseek", the bench IOP's), the first whose state
      (where from, sectors read ahead, seeking or not) differs; the sectors handed over ("cdsector"): their gaps and
      read-ahead on each side over the same sectors, the first sector whose read-ahead differs."""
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
            if 'dma-out sif1 ' in l:
                m = re.search(r' 00000005 2064b240 ([0-9a-f]{8}) .*cyc \d+ iop (\d+)', l)
                if m:
                    cur = int(m.group(1), 16)
                    if cur == 0x10 and pc_first10 is None:
                        pc_first10 = int(l.split()[1])
                    pc_frame.setdefault(cur, int(l.split()[1]))
                    pc.setdefault(cur, [int(m.group(2)), None])
            elif ' dma sif0 addr 0x0064af40 size 64 ' in l:
                m = re.search(r' iop (\d+)', l)
                if m and cur is not None and pc[cur][1] is None:
                    pc[cur][1] = int(m.group(1))
            elif ' ksys ' in l:
                m = re.match(r'frame (\d+) ksys 0x([0-9a-f]+) ra 0x([0-9a-f]+) ee (\d+)', l)
                if m:
                    pc_kernel.append((int(m.group(1)), int(m.group(2), 16)))
            elif 'cdseek ' in l:
                m = rx_seek.search(l)
                if m:
                    pc_seek.append(m.groups())
            elif l.startswith('cdsector '):
                m = re.match(r'cdsector lsn (\d+) iop (\d+) buffered (\d+)', l)
                if m:
                    pc_sector.append(tuple(int(x) for x in m.groups()))
    po, cur = {}, None
    po_kernel, po_seek, po_sector = [], [], []
    port_vsync_now, po_first10 = 0, None
    with open(port_log, errors='replace') as fh:
        for l in fh:
            if 'sif EE->IOP ' in l:
                m = re.search(r' words 00000005 2064b240 ([0-9a-f]{8}) .*iop cycle (\d+)', l)
                if m:
                    cur = int(m.group(1), 16)
                    po.setdefault(cur, [int(m.group(2)), None])
                    if cur == 0x10 and po_first10 is None:
                        po_first10 = port_vsync_now
            elif 'sif0 to 0x0064af40 size 64 ' in l:
                m = re.search(r'iop cycle (\d+)', l)
                if m and cur is not None and po[cur][1] is None:
                    po[cur][1] = int(m.group(1))
            elif l.startswith('[bench] ksys counts vsync '):
                parts = l.split()
                v_ = int(parts[4])
                for kv in parts[5:]:
                    k_, _, c_ = kv.partition(':')
                    po_kernel.append((v_, int(k_, 16), int(c_)))
            elif l.startswith('[bench] vsync '):
                m = re.match(r'\[bench\] vsync (\d+) cycle', l)
                if m:
                    port_vsync_now = int(m.group(1))

            elif 'cdseek ' in l:
                m = rx_seek.search(l)
                if m:
                    po_seek.append(m.groups())
            elif l.startswith('[bench-iop] cdsector '):
                m = re.search(r'cdsector lsn (\d+) iop (\d+) buffered (\d+)', l)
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
    state_path = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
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
    # (31/12, rule 26) the pad from the engine's log of scePadRead; padtable only with a clock the bench found
    clock_ = next((int(l.split()[1], 16) for l in text_.splitlines() if l.startswith('clock ') and ' auto' in l), None)
    pad_ = autostate.find_pad(elf, autostate.pad_reads(port_log), [l for l, _ in found_], clock_)
    out_.extend(f'AUTO STATE pad: not found ({why})' for l, why in pad_ if not l)
    found_ += [(l, why) for l, why in pad_ if l and not l.startswith('#')]
    if clock_ is None:
        out_.append('AUTO STATE padtable: not built (no clock line found by the bench yet: the fighters\' clock needs a fight)')
    out_.extend(check_auto_lines(state_path, text_, found_))
    return out_


def _range_of(line):
    """(kind, address, size, pointer) of a state.txt line with an address and a size, or None."""
    p = line.split()
    if len(p) < 2:
        return None
    m = re.match(r'(\*)?0x([0-9a-f]+)(?:\+0x([0-9a-f]+))?$', p[1])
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
    seeds_ = load_seeds(state_path_ := os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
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
        # padtable's place when the game has no stirring function: the longest run of zeros in every memory taken
        free_ = autostate.find_free_area([(os.path.join(run, 'ram'), frames), (os.path.join(run2, 'ram'), groups[-1])])
        extra_lines_.append(f'AUTO STATE free area (padtable without a skip line): '
                            + (f'0x{free_:x}' if free_ is not None else 'none found'))
        text0_ = open(state_path_, encoding='utf-8').read() if os.path.isfile(state_path_) else ''
        pad0_ = next((l.split() for l in text0_.splitlines() if l.startswith('pad ')), None)
        rd0_ = next((l.split() for l in text0_.splitlines() if l.lstrip('# ').startswith('padread ')), None)
        clk_ = next((x for x in found if x[0] == 'clock'), None)
        if free_ is not None and clk_ and rd0_ and not any(l.startswith('skip ') for l in text0_.splitlines()):
            # (the game without a stirring function: the stub and its table in the free area)
            rd0_ = rd0_[1:] if rd0_[0] == '#' else rd0_
            extra_lines_.append(f'AUTO STATE padtable (free area): padtable {rd0_[1]} {rd0_[2]} {rd0_[3]} 0x{clk_[1]:x} '
                                f'0x{free_ + 0x100:x} 0x{free_:x} pad-by-clock auto')
        for f in sorted(set(groups[-1] + early)):
            try:
                os.remove(os.path.join(run2, 'ram', f'ram_{f}.bin'))
            except OSError:
                pass
        found += [('decided', a, n, len(groups) - 1) for a, n in decided_]
    for f in frames:
        try:
            os.remove(os.path.join(run, 'ram', f'ram_{f}.bin'))
        except OSError:
            pass
    state_path = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
    # the file's kinds each finder answers
    family = {'timer': 'time', 'vblank': 'time', 'clock': 'time', 'padhold': 'time', 'padlogic': 'time',
              'phase': 'phase', 'check': 'object', 'observe': 'object', 'phasestate': 'object', 'resync': 'object',
              'loaded': 'loaded', 'decided': 'decided'}
    fam_found = {'vblank': 'time', 'timer': 'time', 'clock': 'time', 'phase': 'phase', 'check': 'object',
                 'decided': 'decided', 'loaded': 'loaded'}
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
    for fam in ('time', 'phase', 'object', 'loaded', 'decided'):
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
        gen = generated_state_lines(game, port_log, found, rnd_ if 'rnd_' in locals() else [], free_ if 'free_' in locals() else None)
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
    # (31/12) padtick (off by default, the commented line): the game's frame counter, a vblank word found above
    tick_ = next((l.split()[2] for l in (open(state_path, encoding='utf-8') if os.path.isfile(state_path) else [])
                  if l.startswith('# padtick ')), None)
    vbw_ = [x[1] for x in found if x[0] == 'vblank']
    if tick_:
        out_.append(f'AUTO STATE padtick (off by default): the file\'s {tick_} '
                    + ('found among the vblank words' if int(tick_, 16) in vbw_ else 'NOT found among the vblank words')
                    + f' ({len(vbw_)} found)')
    return out_


def generated_state_lines(game, port_log, found, rnd_by_seeds=(), free=None):
    """(31/12) the state.txt lines the bench finds, every kind, in the formats the loaders read: from the executable and
    the port's log (seed, trace, random, skip, pad, padread, padkey) and from the memory windows (`found`: vblank,
    timer, clock, phase, check, loaded, decided), the objects' ranges as check lines, their span as resync and
    phasestate, the vblank words as vblank, padhold (the first) and padlogic (the second), padtable from the pad read,
    the clock and the stirring function's body or the free area."""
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
    vbw = [a for k, a, n, w in found if k == 'vblank']
    vbw = list(dict.fromkeys(vbw))
    if vbw:
        lines.append('vblank ' + ' '.join(f'0x{a:x}' for a in vbw[:4]) + ' vertical-blanks auto')
        lines.append(f'padhold 0x{vbw[0]:x} frame-number auto')
        if len(vbw) > 1:
            lines.append(f'padlogic 0x{vbw[1]:x} auto')
    seen = set()
    for k, a, n, w in found:
        if k == 'timer' and (a, n) not in seen:
            seen.add((a, n))
            lines.append(f'timer 0x{a:x} 0x{n:x} auto')
    clocks = [(a, n) for k, a, n, w in found if k == 'clock']
    if clocks:
        lines.append(f'clock 0x{clocks[0][0]:x} {clocks[0][1]} fighters-frame-count auto')
    lines += [f'phase 0x{a:x} 0x{n:x} auto' for k, a, n, w in found if k == 'phase']
    lines += [f'loaded 0x{a:x} 0x{n:x} auto' for k, a, n, w in found if k == 'loaded']
    lines += [f'decided 0x{a:x} {n} auto' for k, a, n, w in found if k == 'decided']
    last_w = max((w for k, a, n, w in found if k == 'check'), default=None)
    objs = sorted((a, n) for k, a, n, w in found if k == 'check' and w == last_w)
    lines += [f'check 0x{a:x} 0x{n:x} auto' for a, n in objs]
    if objs:
        lo, hi = objs[0][0], max(a + n for a, n in objs)
        lines.append(f'resync 0x{lo:x} 0x{hi - lo:x} objects auto')
        lines.append(f'phasestate 0x{lo:x} 0x{hi - lo:x} objects auto')
    if elf:
        pad = autostate.find_pad(elf, autostate.pad_reads(port_log), [l for l in lines if l.startswith('skip ')],
                                 clocks[0][0] if clocks else None)
        lines += [l for l, _ in pad if l]
        if clocks and not any(l.startswith('padtable ') for l in lines) and free is not None:
            rd = autostate.pad_reads(port_log)
            if rd:
                c, b, n_, _ = rd[-1]
                lines.append(f'padtable 0x{c:x} 0x{b:x} {n_} 0x{clocks[0][0]:x} 0x{free + 0x100:x} 0x{free:x} '
                             f'pad-by-clock auto')
    return lines


def load_seeds_text(text):
    """load_seeds' reading of one line."""
    m = re.match(r'seed\s+0x([0-9a-fA-F]+)\s+\$?([a-z0-9]+)\s+0x([0-9a-fA-F]+)\s*([^#]*)', text)
    return [(int(m.group(1), 16), m.group(2), int(m.group(3), 16), m.group(4).strip())] if m else []


def pcsx2_seed(game, out):
    """(31/12) (function, value): the game's seed as PCSX2 made it in the reference (its trace of the seed's
    instruction, as compare_seeds reads it), for the port; None when not traced."""
    seeds_ = load_seeds(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    path = os.path.join(out, 'seed_trace.txt')
    if not seeds_ or not os.path.isfile(path):
        return None
    ins_, _, fn_, _ = seeds_[0]
    for l in open(path, errors='replace'):
        if f' pc {ins_:08x} ' in l:
            m = re.search(r' f (\d+) pc [0-9a-f]+ code ([0-9a-f]{8}) rs ([0-9a-f]{16}) rt ([0-9a-f]{16}).* cyc (\d+)', ' ' + l)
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
    seeds_ = load_seeds(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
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
    for l in open(port_log, errors='replace'):
        m = re.match(r'\[bench\] seed 0x([0-9a-f]+) a0 0x([0-9a-f]+)', l)
        if m and int(m.group(1), 16) == fn_:
            port_v = int(m.group(2), 16)
            break
    pc_v = cyc = None
    if pc_line:
        m = re.search(r' f (\d+) pc [0-9a-f]+ code ([0-9a-f]{8}) rs ([0-9a-f]{16}) rt ([0-9a-f]{16}).* cyc (\d+)', ' ' + pc_line)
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
        for l in open(port_log, errors='replace'):
            m = re.match(r'\[bench\] boot clock -?\d+ cycles \(a line (\d+) cycles\)', l)
            if m:
                line_cycles = int(m.group(1))
            m = re.match(r'\[bench\] clock read PCR0 pc 0x([0-9a-f]+) value \S+ cycle (\d+)', l)
            if m and int(m.group(1), 16) == ins_ - 0x28:
                seed_cycle = int(m.group(2))
            m = re.match(r'\[(?:bench\] clock read T3|sc3:clock\] lines ra \S+) value 0x([0-9a-f]+) cycle (\d+)', l)
            if m and seed_cycle is not None and int(m.group(2)) >= seed_cycle:
                port_t3 = int(m.group(1), 16)
                break
        if pc_t3 is not None and port_t3 is not None:
            boot_path = os.path.join(game['runs'], 'boot_clock.txt')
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
                    m = re.match(r'frame (\d+) vsync iop \d+ ee (\d+)', l)
                    if m:
                        pc_vs_[int(m.group(1))] = int(m.group(2))
                        if len(pc_vs_) > 600:
                            break
            po_vs_ = []
            for l in open(port_log, errors='replace'):
                m = re.match(r'\[bench\] vsync (\d+) cycle (\d+)', l)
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
            if new_ != old_ and TRIAL:
                out_extra.append(f'  SEED: a trial (--trial): {boot_path} not written')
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
                m = re.match(r'f (\d+) pc ([0-9a-f]{8}) .* cyc (\d+)', l)
                if m:
                    trace_lines.append((int(m.group(1)), int(m.group(2), 16), int(m.group(3))))
        pc_vs = {}
        ev = os.path.join(out, 'pcsx2_events.txt')
        if os.path.isfile(ev):
            for l in open(ev, errors='replace'):
                m = re.match(r'frame (\d+) vsync iop \d+ ee (\d+)', l)
                if m:
                    pc_vs[int(m.group(1))] = int(m.group(2))
                    if int(m.group(1)) > 3000:
                        break
        port_vs, port_w = [], []
        for l in open(port_log, errors='replace'):
            m = re.match(r'\[bench\] vsync (\d+) cycle (\d+)', l)
            if m:
                port_vs.append((int(m.group(1)), int(m.group(2))))
            m = re.match(r'\[bench\] clock read write (PCCR) pc 0x([0-9a-f]+) value 0x([0-9a-f]+) cycle (\d+)', l)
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
    base = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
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
            port_replay_run(args, game, os.path.join(folder, 'pad_script.txt'), last_f + 5, [],
                            f'follow-{args.name}-state')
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


def follow_trace(args, game, script_path, folder, gap_vsync, gap_frame, lines, first_frame=1, fieldmap=None):
    """(29/12, the tracing from the first difference, by itself) up to the difference the counter's values lasted
    as long on both sides: the port's frame f is PCSX2's vsync f + (gap_vsync - gap_frame). PCSX2's memory at the start
    of each port frame of the window before the difference (its vsync held, from the reference's state before it) and
    the port's at the end of the frame before (a pass with --ram) are set side by side: the first word apart, at the
    first frame where one is, is given to the automatic tracing of its cause (trace_cause, the same as --cause)."""
    off = gap_vsync - gap_frame
    w = args.cause_window
    if fieldmap:
        # (29/12, A756: frame 3 of the port against PCSX2's vsync 157, a load's frame spanning fields) the memories
        # paired frame to vsync only where the port's frames are its fields; else straight to the timing, said
        lines.append('TRACE: the port\'s frames and fields apart around the difference: the memories not paired; '
                     'the timing traced') if fieldmap['d'] != off else None
        if fieldmap['d'] != off and not getattr(args, 'trace_memory', False):
            follow_timing(args, game, script_path, folder, game['anchors']['frame'], lines, fieldmap)
            return
    lo, hi = max(1, first_frame, gap_frame - 2 * w), gap_frame + 1
    trace_dir = os.path.join(folder, 'trace')
    shutil.rmtree(trace_dir, ignore_errors=True)  # the last tracing's memories (about 2 GB) not kept
    pcsx2_run = os.path.join(trace_dir, 'pcsx2')
    os.makedirs(os.path.join(pcsx2_run, 'ram'))
    names = {f + off: os.path.join('ram', f'pcsx2_at_{f}.bin') for f in range(lo, hi + 1)}
    try:
        ref_out = os.path.join(game['runs'], 'reference', args.name, pcsx2_commit())
        pcsx2_reference(args, game, lines, window={'dir': pcsx2_run, 'from': lo + off, 'to': hi + off, 'names': names,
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
    timers = load_timers(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    # (29/12, A746: 0x153ef0 "apart" from the first frame: PCSX2's skip patch, "jr ra; nop" written into the game's
    # code, the port skipping the same function in its recompiled code) the skips' patched words, by design not the
    # same: said in the result when one is the first apart, never the start of a tracing
    patched = {a + 4 * i for a, _ in (getattr(args, 'skips', None) or []) for i in range(len(SKIP_WORDS))}
    timer_words = {t + i for t, n in timers for i in range(0, n, 4)}
    first = None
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
            continue
        if f == lo:
            lines.append(f'TRACE: {sum(1 for x in range(ANALYSIS_REGION[0], n, 4) if a[x:x + 4] != b[x:x + 4] and x not in patched)} '
                         f'word(s) apart at the window\'s first frame {lo}' + (f' ({len(patched)} patched words of the skips '
                                                                                 f'not counted)' if patched else ''))
        for at in range(ANALYSIS_REGION[0], n, 4):
            if a[at:at + 4] != b[at:at + 4] and at not in patched:  # (no tolerance: a timer counts, said as one)
                first = (at, f)
                break
        if first:
            break
    if not first:
        lines.append(f'TRACE: the memories the same over the port\'s frames {lo}-{hi}: the difference '
                     f'is in the time only (a frame longer on one side); its moment traced')
        follow_moments(os.path.join(pcsx2_run, 'pcsx2_events.txt'), os.path.join(port_run, 'port.log'), off, lo, hi,
                       lines)
        args.port_env = saved
        follow_timing(args, game, script_path, folder, game['anchors']['frame'], lines, fieldmap)
        return
    lines.append(f'TRACE: the first word apart: 0x{first[0]:x} at the start of the port\'s frame {first[1]} '
                 f'(PCSX2 vsync {first[1] + off})' + (' (a timer of state.txt)' if first[0] in timer_words else '')
                 + '; its cause traced')
    args.cause = f'{first[0]:x}@{first[1]}'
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
        for l in open(pcsx2_events, errors='replace'):
            m = re.match(r'frame \d+ vsync iop (\d+) ee (\d+)', l)
            if m:
                last_v = (int(m.group(1)), int(m.group(2)))
                p_vs.append(int(m.group(2)))
                continue
            m = re.match(r'frame \d+ cdseek lsn (\d+) (.*)', l)
            if m:
                if p_raw and p_raw[-1][0].startswith(f'read {m.group(1)} #') and len(p_raw) - 1 not in p_seek:
                    p_seek[len(p_raw) - 1] = m.group(2).strip()
                else:
                    pend[m.group(1)] = m.group(2).strip()
                continue
            m = re.match(r'frame \d+ cdreaddone lsn \d+ iop (\d+)', l)
            if m and last_v and p_raw and p_raw[-1][0].startswith('read ') and len(p_raw) - 1 not in p_dur:
                done = (last_v[1] + ((int(m.group(1)) - last_v[0]) & 0xffffffff) * 8) & 0xffffffff
                p_dur[len(p_raw) - 1] = (done - p_raw[-1][1]) & 0xffffffff
                continue
            m = re.match(r'frame (\d+) syscall 0x10 ra 0x[0-9a-f]+ a0 0x([0-9a-f]+) a1 0x([0-9a-f]+) .* ee (\d+)', l)
            if m:
                if int(m.group(1)) > until_vsync:
                    break
                p_raw.append((f'add {int(m.group(2), 16)} 0x{int(m.group(3), 16):x}', int(m.group(4)), int(m.group(1))))
                continue
            m = re.match(r'frame (\d+) cdread lsn (\d+) sectors \d+ iop \d+ ee (\d+)', l)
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
    for l in open(port_log, errors='replace'):
        m = re.search(r'\[bench\] vsync (\d+) cycle (\d+)', l)
        if m:
            q_vs.append(int(m.group(2)))
        m = re.search(r'event cdseek lsn (\d+) (.*)', l)
        if m:
            q_pend[m.group(1)] = m.group(2).strip()
            continue
        # (29/12) the port's steps up to the same moment as PCSX2's (the pairing counts from the last one)
        m = re.search(r'\[bench\] vsync (\d+) cycle', l)
        if m and port_until_field is not None and int(m.group(1)) > port_until_field:
            break
        m = re.search(r'\[bench\] intc (\d+) handler (0x[0-9a-f]+) added cycle (\d+)', l)
        if m:
            q_steps.setdefault(f'add {m.group(1)} {m.group(2)}', int(m.group(3)))
            continue
        # (29/12, A769: the boot's module and directory reads had no step, 1 step before the difference) each read's
        # drive command in EE cycles, as PCSX2's "cdread" lines: the game's reads (cdreadend's drive), the module
        # loader's pieces and cdvdman's directory reads (cdpiece)
        m = re.search(r'event cdreadend lsn (\d+) sectors \d+ frame \d+ fields [0-9.]+ ee \d+ end (\d+) drive (\d+)', l)
        if m:
            sec, cmd, end = m.group(1), int(m.group(3)), int(m.group(2))
        else:
            m = re.search(r'event cdpiece lsn (\d+) sectors \d+ ee (\d+)(?: end (\d+))?', l)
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
        if phase_file and q_sp and p_sp and q_sp[0] == p_sp[0] and not TRIAL:
            field_ = q_sp[0]
            now_ = phase_now or field_
            new_ = (now_ + (p_next - p0) - (q_next - q0)) % field_ or field_
            with open(phase_file, 'w', encoding='utf-8') as fh:
                fh.write(f'# measured by replay.py (follow_steps) at "{both[0]}": PCSX2 {p_next - p0}, the port '
                         f'{q_next - q0} EE cycles to the next vblank with the phase {now_}\nPS2X_BOOT_VBLANK_PHASE={new_}\n')
            lines.append(f'STEPS: the port\'s first vblank for the next run: {new_} (was {now_})')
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
    p_ev = []
    try:
        for l in open(os.path.join(tdir, 'pcsx2_watch_window.txt'), errors='replace'):
            m = re.match(r'frame (\d+) store 0x([0-9a-f]+) ra 0x([0-9a-f]+) .*value 0x([0-9a-f]+)', l)
            if m:
                p_ev.append((int(m.group(1)), 'write', f'pc {m.group(2)} ra {m.group(3)} value {m.group(4)}'))
        # (29/12, A757: 0x15 is DisableIntc, 0x16 EnableDmac: INTC_MASK before and after) the kernel's numbers
        names = {0x10: 'add', 0x11: 'remove', 0x14: 'on', 0x15: 'off', 0x1a: 'on', 0x1b: 'off'}
        for l in open(os.path.join(tdir, 'pcsx2_events.txt'), errors='replace'):
            m = re.match(r'frame (\d+) syscall 0x([0-9a-f]+) ra 0x([0-9a-f]+) a0 0x([0-9a-f]+) a1 0x([0-9a-f]+) '
                         r'intc_stat 0x([0-9a-f]+) intc_mask 0x([0-9a-f]+) ee (\d+)', l)
            if m and int(m.group(2), 16) in names:
                p_ev.append((int(m.group(1)), f'{names[int(m.group(2), 16)]} {int(m.group(4), 16)}',
                             (f'handler 0x{int(m.group(5), 16):x} ' if int(m.group(2), 16) == 0x10 else '') +
                             f'stat {m.group(6)} mask {m.group(7)} ee {m.group(8)}'))
                continue
            m = re.match(r'frame (\d+) vsync ', l)
            if m:
                p_ev.append((int(m.group(1)), 'vblank', ''))
                continue
            # (29/12, A764: the port ahead by 12 vsyncs in a load) the disc's reads, a step of the game paired by sector
            m = re.match(r'frame (\d+) cdread lsn (\d+) sectors (\d+) iop (\d+)', l)
            if m:
                p_ev.append((int(m.group(1)), 'read', f'lsn {m.group(2)} sectors {m.group(3)} iop {m.group(4)}'))
                continue
            # (29/12, A758) an INTC interrupt held back by the COP0 Status (DI, an exception level), and its taking
            m = re.match(r'frame (\d+) intc (held|taken) pc 0x([0-9a-f]+) status 0x([0-9a-f]+) intc_stat 0x([0-9a-f]+)'
                         r'( \(was held\))? ee (\d+)', l)
            if m and (m.group(2) == 'held' or m.group(6)):
                p_ev.append((int(m.group(1)), f'intc {m.group(2)}', f'pc {m.group(3)} status {m.group(4)} '
                                                                    f'stat {m.group(5)} ee {m.group(7)}'))
    except OSError as e:
        lines.append(f'TIMING: PCSX2\'s events not read ({e})')
    q_ev, field = [], 0
    for l in open(os.path.join(port_run, 'port.log'), errors='replace'):
        m = re.search(r'\[bench\] vsync (\d+) cycle', l)
        if m:
            field = int(m.group(1))
            q_ev.append((field + d, 'vblank', f'its vblank {field}'))
            continue
        m = re.search(r'write 0x([0-9a-f]+) size \d+ value 0x([0-9a-f]+) by function 0x([0-9a-f]+) from 0x([0-9a-f]+) '
                      r'frame \d+ vsync (\d+)', l)
        if m and int(m.group(1), 16) == word:
            # placed by the field it came in (the vblank starts before it), as its other events
            q_ev.append((field + d, 'write', f'function {m.group(3)} from {m.group(4)} value {m.group(2)}'))
            continue
        # (29/12, A766) cdvdman's search (its directory read, the drive's time it cost)
        m = re.search(r'event cdsearch (\S+) directory sectors (\d+)-(\d+) frame \d+ fields ([0-9.]+)', l)
        if m:
            q_ev.append((field + d, 'search', f'{m.group(1)} sectors {m.group(2)}-{m.group(3)} fields {m.group(4)}'))
            continue
        m = re.search(r'event cdread lsn (\d+) sectors (\d+) frame', l)
        if m:
            q_ev.append((field + d, 'read', f'lsn {m.group(1)} sectors {m.group(2)}'))
            continue
        m = re.search(r'\[bench\] ee (di|ei) pc 0x([0-9a-f]+) cycle (\d+)', l)
        if m:
            q_ev.append((field + d, m.group(1), f'pc {m.group(2)} cycle {m.group(3)}'))
            continue
        m = re.search(r'\[bench\] intc (\d+) (on|off|handler 0x[0-9a-f]+ added)[^c]*cycle (\d+)', l)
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
                pc = int(re.search(r'pc ([0-9a-f]+)', site[1]).group(1), 16)
                args._timing_traced = True
                tr_dir = os.path.join(tdir, 'late')
                os.makedirs(tr_dir, exist_ok=True)
                pcsx2_reference(args, game, lines, window={'dir': tr_dir, 'from': f0 - 2, 'to': site[0], 'names': {},
                                                           'trace': (max(0, pc - 0x200), pc + 0x40, f0, site[0])})
                rows = []
                for l in open(os.path.join(tr_dir, 'pcsx2_trace.txt'), errors='replace'):
                    m = re.match(r'f (\d+) pc ([0-9a-f]+) code ([0-9a-f]+) .* cyc (\d+)', l)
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
    # (30/12, A877) the steps from the boot: the follow's own log when this pass started from a state
    follow_steps(os.path.join(getattr(args, '_reference_out', ''), 'pcsx2_events.txt'),
                 fieldmap['follow_log'] if start_state and fieldmap.get('follow_log') else os.path.join(port_run, 'port.log'),
                 gap + 2, tdir, lines, port_until_field=gap + 2 - d,
                 phase_file=os.path.join(game['runs'], 'boot_phase.txt'),
                 phase_now=next((int(e.split('=', 1)[1]) for e in (args.port_env or [])
                                 if e.startswith('PS2X_BOOT_VBLANK_PHASE=')), None))
    with open(os.path.join(tdir, 'timing.txt'), 'w', encoding='utf-8') as fh:
        fh.write(f'# PCSX2\'s vsync (the port\'s field + {d}) event detail; PCSX2 first, then the port\n')
        fh.writelines(f'PCSX2 {f} {t} {x}\n' for f, t, x in p_ev)
        fh.writelines(f'port  {f} {t} {x}\n' for f, t, x in q_ev)
    # the game's own steps (a handler added, a cause enabled or disabled outside a handler) paired in order, by kind:
    # the first one that came at another vsync on one side (the game ahead or behind, whatever the counter says)
    # (29/12, A764: the port's libgraph handler installed natively, without AddIntcHandler) paired by cause and handler
    def _steps(ev):
        out = {}
        for e in ev:
            h = re.search(r'handler (0x[0-9a-f]+)', e[2])
            if e[1].startswith('add ') and h:
                out.setdefault((e[1], h.group(1)), e)
            r = re.match(r'lsn (\d+) sectors (\d+)', e[2])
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
    first = next((i for i, (a, b) in enumerate(zip(p_ev, q_ev)) if (a[0], a[1]) != (b[0], b[1])), None)
    if first is None and len(p_ev) != len(q_ev):
        first = min(len(p_ev), len(q_ev))
    if first is None:
        lines.append(f'TIMING: the same {len(p_ev)} events on both sides, vsyncs {v_lo}-{v_hi} ({tdir}/timing.txt)')
        return
    a = p_ev[first] if first < len(p_ev) else None
    b = q_ev[first] if first < len(q_ev) else None
    lines.append(f'TIMING: the first event apart (no. {first + 1}, vsyncs {v_lo}-{v_hi}): PCSX2 '
                 + (f'"{a[1]}" at vsync {a[0]} ({a[2]})' if a else 'none') + ', the port '
                 + (f'"{b[1]}" at vsync {b[0]} ({b[2]})' if b else 'none') + f' ({tdir}/timing.txt)')


def follow_all(args, game, lines):
    """(29/12, rule 2: non-regression) every recording made in PCSX2 (games/<game>/records/*/pcsx2.p2m2) followed
    by the port with the same settings, each one's first difference said (a rule that moves one back is seen)."""
    records = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records')
    names = sorted(n for n in os.listdir(records) if os.path.isfile(os.path.join(records, n, 'pcsx2.p2m2')))
    own = args.name
    for n in names:
        args.name = n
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


def reduce_events(ev_path, lines):
    """(29/12, A770: the reference's event log 3.5 GB, the disk's rule) only the lines the bench reads kept: the
    vsyncs, the disc's reads, the ADX blocks, the SIF's RPC calls, the INTC syscalls and their taking"""
    # (A783: a log already reduced, 231 MB, read again at each run) a mark beside it once reduced
    if not os.path.isfile(ev_path) or os.path.getsize(ev_path) < 200 * 1024 * 1024 or os.path.isfile(ev_path + '.reduced'):
        return
    keep = re.compile(r'frame \d+ (vsync |cdread|cdseek |adma |intc |syscall 0x1[0-9a-b] |padcmd |keyo)')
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
    stamp = f'{os.path.getsize(rec)} {int(os.path.getmtime(rec))} watch states snapshots events seeks rpc sound seed trace2 kernel3 iop cdsector cddma cdready'  # (29/12) watched words, PCSX2's states and pictures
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
    if not window and os.path.isfile(done) and open(done).read().split('\n')[0] != stamp:
        # (30/12) a reference made again for new words keeps the length the last one had (no long pass lost)
        try:
            until = max(until, int(open(done).read().split('\n')[1] or 0))
        except ValueError:
            pass
    if window:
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
    # the card as the recording started with it (made again from the bench's card: the recording's own card was
    # written by the game while it was played) and the skips' patch, both in the reference's folder
    memcard = bench_game.memcard()
    cards = os.path.join(out, 'memcards')
    shutil.rmtree(cards, ignore_errors=True)
    os.makedirs(cards)
    with open(os.path.join(cards, 'Mcd001.ps2'), 'wb') as f:
        f.write(memcard.build_card(bench_game.card_saves(game['card'], memcard)))
    settings['Folders']['MemoryCards'] = cards
    skips = load_skips(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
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
    if not window:  # (30/12) PCSX2's final mix, compared with the port's (compare_sound)
        environment['BENCH_SOUND_FILE'] = os.path.join(out, 'sound.raw')
        environment['BENCH_KERNEL_TIMES'] = '1'  # (31/12) each kernel call's time (measure_kernel_times)
        # (30/12, A917: the random state apart from the first state) the instructions making the game's seed traced at
        # the boot (state.txt's seed lines: their instruction and the 0x28 bytes before it), set beside the port's
        seeds_ = load_seeds(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
        if seeds_:
            ins_ = seeds_[0][0]
            extra_ = ''
            for l_ in open(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'), encoding='utf-8'):
                m_ = re.match(r'trace\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', l_)
                if m_:  # (30/12) a second range: the routines setting what the seed reads
                    extra_ = f',{int(m_.group(1), 16):x}-{int(m_.group(2), 16):x}'
                    break
            environment['BENCH_TRACE'] = f'{ins_ - 0x28:x}-{ins_ + 4:x}{extra_}@0-3000:' + os.path.join(out, 'seed_trace.txt')
    iso = game.get('pcsx2', {}).get('iso', '')
    pcsx2 = subprocess.Popen([probe.APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=open(os.path.join(out, 'pcsx2.log'), 'wb'),
                             stderr=subprocess.STDOUT, env=environment)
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
            have = sorted(int(f[6:-4]) for f in os.listdir(states_dir) if f.startswith('vsync_') and f.endswith('.p2s')) \
                if os.path.isdir(states_dir) else []
            try:
                pine.events(os.path.join(out, 'pcsx2_events.txt'))  # the window's disc reads and IOP requests
            except RuntimeError:
                pass
            for w_addr in window.get('watch', ()):
                pine.watch(w_addr, 4, os.path.join(out, 'pcsx2_watch_window.txt'))
            if window.get('trace'):
                # --follow-pcsx2-trace LO-HI@F0-F1 (hexadecimal range, PCSX2's vsyncs): each instruction run there, with
                # its EE cycle (the order and the moment of the game's code around a difference)
                lo_t, hi_t, f0_t, f1_t = window['trace']
                pine.trace(lo_t, hi_t, f0_t, f1_t, os.path.join(out, 'pcsx2_trace.txt'))
            # the state loaded while PCSX2 runs (an order run on its CPU thread never comes while it is held: A736),
            # far enough before the window for the hold to come in time
            start = max((h for h in have if h <= window['from'] - 50), default=None)
            if start is not None:
                pine.load_state_file(os.path.join(states_dir, f'vsync_{start}.p2s'))
            while pine.frame_count() < window['from'] - 3:
                if pcsx2.poll() is not None:
                    raise SystemExit('PCSX2 ended before the window')
                time.sleep(0.005)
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
                before = at
                pine.step(1)
                wait = time.monotonic() + 30
                while pine.frame_count() == before:
                    if time.monotonic() > wait or pcsx2.poll() is not None:
                        raise SystemExit(f'PCSX2 did not go past vsync {before}')
                    time.sleep(0.001)
            lines.append(f'PCSX2\'s window: vsyncs {window["from"]}-{window["to"]} from its state at '
                         f'{start if start is not None else "the boot"}')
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
        for word in [frame_word, scene_word] + extra_words:
            pine.watch(word, 4, watch_log)
        last = -1
        # (29/12, the tests' speed) a state of PCSX2 every REFERENCE_STATE_EVERY vsyncs (states/vsync_N.p2s): a tracing
        # starts from the one before its difference instead of the boot; held at a vsync for it, nothing else changed
        states = os.path.join(out, 'states')
        os.makedirs(states, exist_ok=True)
        next_state = REFERENCE_STATE_EVERY
        # (29/12, the verdicts shown in pictures) PCSX2's picture at each new screen (snapshots/vsync_N.png: held at
        # vsync N, the picture of frame N, frames.txt's line N), the screen word read as PCSX2 runs
        snaps = os.path.join(out, 'snapshots')
        os.makedirs(snaps, exist_ok=True)
        screen_now = None
        while True:
            v = pine.frame_count()
            if v >= until:
                break
            sc = pine.read32(scene_word)
            if sc != screen_now:
                screen_now = sc
                pine.lockstep(True)
                hold = time.monotonic() + 30
                while not pine.held() and time.monotonic() < hold:
                    time.sleep(0.002)
                at = pine.frame_count()
                pine.snapshot(os.path.join(snaps, f'vsync_{at}.png'))
                pine.lockstep(False)
            if v >= next_state:
                pine.lockstep(True)
                hold = time.monotonic() + 30
                while not pine.held() and time.monotonic() < hold:
                    time.sleep(0.005)
                at = pine.frame_count()
                pine.save_state_file(os.path.join(states, f'vsync_{at}.p2s'))
                pine.lockstep(False)
                next_state = (at // REFERENCE_STATE_EVERY + 1) * REFERENCE_STATE_EVERY
            if pcsx2.poll() is not None:
                raise SystemExit(f'PCSX2 ended at vsync {v} of {until}')
            if v // 2000 != last // 2000 and v:
                print(f'  reference: {v}/{until} vsyncs ({time.monotonic() - started:.0f} s)', flush=True)
            last = v
            time.sleep(0.02)
        pine.lockstep(True)  # held where it is: nothing more played past the end asked
        try:
            pine.watch_clear()
        except RuntimeError:
            pass
        values = {w: {} for w in [frame_word, scene_word] + extra_words}
        import re as _re
        for line in open(watch_log, encoding='utf-8', errors='replace'):
            m = _re.match(r'frame (\d+) \S+ 0x[0-9a-f]+ ra 0x[0-9a-f]+ watch 0x([0-9a-f]+) addr 0x([0-9a-f]+) '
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
        reduce_events(os.path.join(out, 'pcsx2_events.txt'), lines)
        with open(done, 'w', encoding='utf-8') as fh:
            fh.write(f'{stamp}\n{until}\n')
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
    lines.append(f'the reference of {args.name}: {until} vsyncs in {time.monotonic() - started:.0f} s ({out})')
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
    probe.set_ini(probe.INI, settings)
    with open(os.path.join(folder, 'pcsx2_settings.json'), 'w', encoding='utf-8') as fh:
        json.dump({'settings': settings, 'pcsx2': open(os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')).read().strip()
                   if os.path.isfile(os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')) else ''}, fh, indent=1)
    if probe.APPIMAGE == probe.BENCH_APPIMAGE:
        end_bench_pcsx2()
    # (29/12, partie20: PCSX2 back at its game list once the game was closed, the command waiting on it for ever)
    # -batch: PCSX2 quits with the game
    pcsx2 = subprocess.Popen([probe.APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=open(os.path.join(run, 'pcsx2.log'), 'wb'),
                             stderr=subprocess.STDOUT)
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


def pcsx2_replay(args, game, presses, anchors, shots, lines, gates, port_shots, random_at=None, cursors=None,
                 random_anchor=None, random_draw=None, random_frames=None, clocks=None, match_words=None,
                 counters=None, pad_word=None, pad_trace=None, checks=None, menu_refs=None):
    """PCSX2 from the boot, each press on its frame (counted from its screen), a screenshot at each moment. (run folder,
    {port frame of a screenshot: (PCSX2 frame, path)}, the PCSX2 screens seen)."""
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
    run = os.path.join(game['runs'], f'{stamp}-pcsx2-replay-{args.name}')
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
    seeds = getattr(args, 'seeds', None) or []
    seed_values = recording_seeds(args) if seeds else {}
    if seeds and any(f not in seed_values for _, _, f, _ in seeds):
        raise SystemExit('the recording\'s seed is not known (seed.txt): a port pass from the boot gives it (--full)')
    if skips or seeds:  # the skips and the seed as a patch in the run's own cheats folder, cheats on for this run only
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
                fh.write((skip_pnach(skips) if skips else '') + (seed_pnach(seeds, seed_values) if seeds else ''))
        # (17/12) added to what is put back, not in its place: a --pcsx2-set was not put back when a skip was there
        restore.setdefault('EmuCore', {})['EnableCheats'] = probe.get_ini(probe.INI, 'EmuCore', 'EnableCheats') or 'false'
        restore.setdefault('Folders', {})['Cheats'] = probe.get_ini(probe.INI, 'Folders', 'Cheats') or 'cheats'
        settings['EmuCore'] = dict(settings['EmuCore'], EnableCheats='true')
        settings['Folders']['Cheats'] = cheats
        if skips:
            lines.append('skipped on both sides: ' + ', '.join(f'0x{a:x} ({w})' for a, w in skips)
                         + f' (PCSX2: patch {crc:08X} in the run\'s cheats folder)')
        for instruction, register, function, what in seeds:
            lines.append(f'the recording\'s seed given to PCSX2: {register} = 0x{seed_values[function]:x} at 0x{instruction:x} '
                         f'({what or "seed"}; the port\'s at its boot, seed.txt)')
    if getattr(args, 'pcsx2_record', None):
        return pcsx2_record(args, game, settings, restore, run, iso, lines)
    environment = dict(os.environ)
    environment.update(probe.PAD_ENVIRONMENT)
    environment['SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT'] = (f'0x{vpad.KIND_VENDOR:04x}/0x{vpad.KIND_PRODUCT:04x},'
                                                               f'0x{vpad.KIND_VENDOR:04x}/0x{CONTROL_PRODUCT:04x}')
    # The moments in the port's frames: presses down and up, screenshots (taken a frame before: written with the next).
    todo = {}
    for frame, button, held in presses:
        todo.setdefault(frame, []).append(('down', button))
        todo.setdefault(frame + held, []).append(('up', button))
    for f in shots:  # taken as PCSX2 plays the port's frame f (14/12: at f - 1, the match's clock said a frame early)
        # --pcsx2-shot-later: asked at the moment after (PCSX2 having played f, its picture then f's): no frame added
        # (15/12, tests 552-555: a frame played more at each screenshot put PCSX2 a frame ahead from 1547 on)
        todo.setdefault(f, []).append(('shot', f))
    for f in getattr(args, 'dump_frames', []):  # --dumps: PCSX2's whole memory there (the port's at f - 1)
        todo.setdefault(f, []).append(('dump', f))
    for f in getattr(args, 'resync_frames', []):  # --resync: the port's float values given to PCSX2 there
        todo.setdefault(f, []).append(('resync', f))
    for f, check in (cursors or {}).items():  # a menu's cursor checked after each direction
        todo.setdefault(check['at'], []).append(('cursor', f))
    # (22/12, A186/A189: a read watch @1303 set at 1253, the fast mode's moment before it: 50 frames of every load
    # logged, 6.6 GB) a moment 3 frames before a watch's or a trace's frame: they are set there, not earlier
    for spec in (getattr(args, 'pcsx2_watch_read', None), getattr(args, 'pcsx2_trace', None)):
        if spec and '@' in spec:
            try:
                todo.setdefault(max(0, int(spec.rpartition('@')[2]) - 3), []).append(('mark', None))
            except ValueError:
                pass
    # (25/12, A384: --until 80 --events, the first moment at 122: PCSX2 stopped at once, its boot never played) a
    # moment at --until itself, so that PCSX2 plays up to there
    if getattr(args, 'until', 0):
        todo.setdefault(int(args.until), []).append(('mark', None))
    order = sorted(todo)
    triggers = screen_triggers(anchors, presses)
    # the random state held from the last moment before each of the port's draws (13/12: PCSX2 drew before its screen
    # came in one run, after it in another: its loads vary)
    hold_after = {}
    for k, draw in (random_draw or {}).items():
        before = [m for m in order if m < draw[4]]
        if before:
            hold_after[max(before)] = k

    pad = vpad.VirtualPad()
    time.sleep(0.5)
    control = vpad.VirtualPad(product=CONTROL_PRODUCT, name=b'BozoEngine bench control')
    if getattr(args, 'no_vsync', False):
        # --no-vsync (18/12, C5, test 801: ~80 ms of a frame advance spent waiting for PCSX2's frame): its picture not
        # waited on the screen's refresh (its emulation the same); a test option
        settings['EmuCore/GS'] = dict(settings.get('EmuCore/GS', {}), VsyncEnable='false')
    if getattr(args, 'no_limiter', False):
        # --no-limiter (18/12, C5: 803, vsync off, no gain): PCSX2's frame limiter off, a frame advanced as fast as
        # the PC goes instead of at the console's pace (20 ms a frame); its emulation the same; a test option
        settings['EmuCore/GS'] = dict(settings.get('EmuCore/GS', {}), FrameLimitEnable='false')
    probe.set_ini(probe.INI, settings)
    compositor = None
    if not args.visible:
        import headless
        # (20/12: two bench westons left by stopped tests, PCSX2's Vulkan device refused since) the bench's own
        # compositors still there (socket bozo-bench-*) ended first, with any bench PCSX2
        if probe.APPIMAGE == probe.BENCH_APPIMAGE:
            end_bench_pcsx2()
        if subprocess.run(['pkill', '-f', '--', '--socket=bozo-bench-'], capture_output=True).returncode == 0:
            print("  (the bench's compositor of an earlier test still running: ended)", flush=True)
            time.sleep(2)
        compositor = headless.Compositor()
        environment = compositor.environment(environment)
    # PCSX2's own log kept (17/12: the game database's settings it applies, its rounding and clamping among them)
    pcsx2_log = open(os.path.join(run, 'pcsx2.log'), 'wb')
    # (20/12, 9975-9995: a PCSX2 left running by a stopped test, every later one failed to open its Vulkan device)
    # the bench's own PCSX2 still there from an earlier test ended first (by its AppImage's path in the bench's folder:
    # never another PCSX2 of the PC)
    if probe.APPIMAGE == probe.BENCH_APPIMAGE and end_bench_pcsx2():
        lines.append("the bench's PCSX2 of an earlier test still running: ended")
        print("  (the bench's PCSX2 of an earlier test still running: ended)", flush=True)
    # (20/12, 9975-999978: now and then PCSX2's "vkCreateDevice failed", its GS not opened, PCSX2 gone at once) its
    # opening watched in its log; on that failure it is ended and launched again (3 tries, 5 s apart)
    emulog = os.path.join(run, 'emulog.txt')
    # (25/12, A407-A411) the console's screen type set as the port's console has it (its SC3_WIDE_START: 16:9 when on,
    # else 4:3), not as the BIOS's NVM keeps it: the game reads it at boot (sceScfGetAspect) before the save is loaded
    wide = str(game.get('port', {}).get('env', {}).get('SC3_WIDE_START', '1'))
    for e in (getattr(args, 'port_env', None) or []):
        if e.startswith('SC3_WIDE_START='):
            wide = e.split('=', 1)[1]
    environment = dict(environment, BENCH_OSD_SCREEN='0' if wide == '0' else '2')
    if getattr(args, 'cycle_log', False):
        # (24/12) the EE's busy and idle cycles a vsync (the bench's PCSX2, BENCH_CYCLE_LOG): cycles.log of the run
        environment = dict(environment, BENCH_CYCLE_LOG=os.path.join(run, 'cycles.log'))
        # (24/12) with it, the game's frame counters at each vsync (the anchors' frame word, and --cycle-words)
        words_ = [game['anchors']['frame']] + [int(w, 16) for w in (getattr(args, 'cycle_words', '') or '').split(',') if w]
        environment['BENCH_CYCLE_WORDS'] = ','.join(f'{w:x}' for w in words_)
    for attempt in range(3):
        pcsx2 = subprocess.Popen([probe.APPIMAGE, '-batch', '-fastboot', '--', iso], stdout=pcsx2_log,
                                 stderr=subprocess.STDOUT, env=environment)
        failed, deadline = False, time.monotonic() + 30
        while time.monotonic() < deadline:
            time.sleep(0.2)
            try:
                text = open(emulog, errors='replace').read()
            except OSError:
                text = ''
            if 'Failed to create GS device' in text or 'GS failed to open' in text:
                failed = True
                break
            if 'Opening GS' in text and ('VK_EXT' in text or 'GL_' in text or time.monotonic() > deadline - 20):
                break
            if pcsx2.poll() is not None:
                failed = True
                break
        if not failed:
            break
        lines.append(f"PCSX2's GS not opened (try {attempt + 1} of 3): launched again")
        print(f"  (PCSX2's GS not opened, try {attempt + 1} of 3: launched again)", flush=True)
        pcsx2.terminate()
        try:
            pcsx2.wait(10)
        except subprocess.TimeoutExpired:
            pcsx2.kill()
        if probe.APPIMAGE == probe.BENCH_APPIMAGE:
            end_bench_pcsx2()
        try:
            os.rename(emulog, f'{emulog}.failed{attempt + 1}')
        except OSError:
            pass
        time.sleep(5)
    taken, seen, held = {}, [], set()
    started = time.monotonic()
    try:
        pine = Pine(timeout=60.0)
        state = {'paused': False}
        bench_ops = {'advance': getattr(args, 'bench_pcsx2', False) and not getattr(args, 'bench_hotkeys', False)
                     and pine.has_bench()}
        # (20/12, 9975/998/999: PCSX2 gone at its first snapshot, the fork's op called GS on the CPU thread; fixed in the
        # fork) the snapshot through PINE only with --bench-snapshot until a build with the fix is checked
        # (20/12, 999982: with the lockstep the screenshot hotkey wrote no picture) the snapshot through PINE (its fix,
        # 96be4fa, in the builds since); --bench-hotkey-shots for the hotkey
        bench_ops['shot'] = bench_ops['advance'] and not getattr(args, 'bench_hotkey_shots', False)
        bench_ops['lockstep'] = False
        if bench_ops['advance'] and not getattr(args, 'bench_no_lockstep', False):
            try:
                pine.held()  # the op there (a build with the lockstep)
                bench_ops['lockstep'] = True
                lines.append("the bench's PCSX2: held at each vsync by its lockstep (never paused and resumed)")
            except RuntimeError:
                pass
        try:  # the PCSX2 this test used (its commit: --pcsx2-version to use it again)
            lines.append("the bench's PCSX2: " + open(os.path.join(os.path.dirname(probe.BENCH_APPIMAGE), 'source.txt')).read().strip())
        except OSError:
            pass
        if bench_ops['advance']:
            lines.append("the bench's PCSX2: frames advanced through its PINE op (exactly one each)")
        if bench_ops['advance'] and not getattr(args, 'bench_vpad', False):
            # (20/12) the game's presses through PINE too: set in PCSX2 at once, not read by it a frame later or not
            import pine as pine_mod
            pad = pine_mod.PinePad(pad, pine, log=os.path.join(run, 'pad_ops.txt'))
            lines.append("the bench's PCSX2: the game's presses set through its PINE op")
        def pine_retry(call, seconds=60.0):
            """(20/12, 999984: "PINE op 44 failed": a watch asked while PCSX2 was still booting, its VM not there yet)
            a bench op tried again until PCSX2's VM answers it"""
            deadline = time.monotonic() + seconds
            while True:
                try:
                    return call()
                except RuntimeError:
                    if time.monotonic() > deadline:
                        raise
                    time.sleep(0.25)

        if getattr(args, 'cause', None) and getattr(args, 'bench_pcsx2', False) and pine.has_bench():
            # (20/12) --cause: the word's writers in PCSX2 too (its write watch, the store's pc and ra), to set beside
            # the port's
            try:
                w_addr = int(getattr(args, 'cause_twin', None) or args.cause.partition('@')[0], 16) & ~3
                args._pcsx2_watch_log = os.path.join(run, 'pcsx2_watch.log')
                pine_retry(lambda: pine.watch(w_addr, 4, args._pcsx2_watch_log))
            except (RuntimeError, ValueError) as e:
                lines.append(f"the bench's PCSX2: the cause word's write watch not set ({e})")
        if getattr(args, 'events', False) and getattr(args, 'bench_pcsx2', False) and pine.has_bench():
            # (20/12) --events: PCSX2's disc reads and DMA by frame (its fork's event log)
            try:
                args._pcsx2_events = os.path.join(run, 'pcsx2_events.txt')
                pine_retry(lambda: pine.events(args._pcsx2_events))
            except RuntimeError as e:
                lines.append(f"the bench's PCSX2: its events not logged ({e})")
        if (getattr(args, 'pcsx2_watch_read', None) and '@' not in args.pcsx2_watch_read
                and getattr(args, 'bench_pcsx2', False) and pine.has_bench()):
            # (20/12) --pcsx2-watch-read ADDR:SIZE[:PCLO-PCHI]: a range's loads in PCSX2 (by the writer's pcs)
            try:
                args._pcsx2_watch_log = getattr(args, '_pcsx2_watch_log', None) or os.path.join(run, 'pcsx2_watch.log')
                # (29/12) several ranges in one pass of PCSX2: ADDR:SIZE[,ADDR:SIZE...] (one pc range, the first's)
                for i, one in enumerate(args.pcsx2_watch_read.split(',')):
                    parts = one.split(':')
                    if i == 0 and len(parts) > 2:
                        plo, _, phi = parts[2].partition('-')
                        pine_retry(lambda: pine.watch_pc(int(plo, 16), int(phi, 16)))
                    pine_retry(lambda: pine.watch_read(int(parts[0], 16), int(parts[1], 16), args._pcsx2_watch_log))
                lines.append(f"the bench's PCSX2: loads from {args.pcsx2_watch_read} logged")
            except (RuntimeError, ValueError, IndexError) as e:
                lines.append(f"the bench's PCSX2: --pcsx2-watch-read not set ({e})")
        if getattr(args, 'pcsx2_watch', None) and getattr(args, 'bench_pcsx2', False) and pine.has_bench():
            # (20/12) --pcsx2-watch ADDR:SIZE[:PCLO-PCHI]: a range's stores in PCSX2 (a heap object's twin found by
            # its writer)
            try:
                args._pcsx2_watch_log = args._pcsx2_watch_log if getattr(args, '_pcsx2_watch_log', None) else \
                    os.path.join(run, 'pcsx2_watch.log')
                # (29/12) several ranges in one pass of PCSX2: ADDR:SIZE[,ADDR:SIZE...] (one pc range, the first's)
                for i, one in enumerate(args.pcsx2_watch.split(',')):
                    parts = one.split(':')
                    if i == 0 and len(parts) > 2:
                        plo, _, phi = parts[2].partition('-')
                        pine_retry(lambda: pine.watch_pc(int(plo, 16), int(phi, 16)))
                    pine_retry(lambda: pine.watch(int(parts[0], 16), int(parts[1], 16), args._pcsx2_watch_log))
                lines.append(f"the bench's PCSX2: stores into {args.pcsx2_watch} logged")
            except (RuntimeError, ValueError, IndexError) as e:
                lines.append(f"the bench's PCSX2: --pcsx2-watch not set ({e})")

        def status_is(want):
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline:
                if pine.status() == want:
                    return True
                time.sleep(0.02)
            return False

        def held_wait(seconds=3.0):
            deadline = time.monotonic() + seconds
            while time.monotonic() < deadline:
                if pine.held():
                    return True
                time.sleep(0.0005)
            return False

        def pause():
            if state.get('stepping'):
                # (24/12) stepping (resume() under the lockstep): PCSX2 already held at a vsync
                state['stepping'] = False
                state['paused'] = True
                return
            if not state['paused']:
                if bench_ops['lockstep']:
                    # (20/12) the bench's PCSX2 held at its next vsync, still running (no pause each frame)
                    pine.lockstep(True)
                    if not held_wait():
                        raise SystemExit('PCSX2 was not held by its lockstep')
                    state['paused'] = True
                    return
                control.tap('CROSS', 0.05)
                if not status_is(1):
                    raise SystemExit('PCSX2 did not pause')
                state['paused'] = True

        def save_state():
            """PCSX2's state now (paused) in its slot, written before going on."""
            def done_files():  # PCSX2 writes a ".part" file, then renames it (14/12: read while renamed: a crash)
                out = {}
                for f in os.listdir(states_dir):
                    if f.endswith('.p2s'):
                        try:
                            out[f] = os.path.getmtime(os.path.join(states_dir, f))
                        except OSError:
                            pass
                return out

            if bench_ops['advance'] and not getattr(args, 'bench_hotkeys', False):
                # (20/12) the bench's PCSX2: its state written to the slot's file through PINE, returning once written
                names = done_files()
                name = max(names, key=names.get) if names else pine.slot_name()
                try:
                    pine.save_state_file(os.path.join(states_dir, name))
                    return True
                except RuntimeError:
                    return False
            before = done_files()
            control.tap('TRIANGLE', 0.05)
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                time.sleep(0.05)
                if any(before.get(f) != t for f, t in done_files().items()):
                    time.sleep(0.2)
                    return True
            return False

        def load_state(frame):
            """PCSX2 back to the state saved at its frame `frame` (paused there)."""
            if bench_ops['advance'] and not getattr(args, 'bench_hotkeys', False):
                # (20/12) the bench's PCSX2: the slot's file (the newest, as the hotkey's slot) loaded through PINE
                files = [f for f in os.listdir(states_dir) if f.endswith('.p2s')]
                if files:
                    newest = max(files, key=lambda f: os.path.getmtime(os.path.join(states_dir, f)))
                    try:
                        pine.load_state_file(os.path.join(states_dir, newest))
                    except RuntimeError:
                        return False
                    if frame_now() == frame:
                        state['paused'] = True
                        return True
                    return False
            control.tap('SQUARE', 0.05)
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                time.sleep(0.05)
                if frame_now() == frame:
                    time.sleep(0.3)
                    if frame_now() == frame:
                        state['paused'] = True
                        return True
            return False

        def resume():
            if state['paused'] and bench_ops['lockstep'] and not getattr(args, 'free_run', False):
                # (24/12, audit, A261/A266: two runs of the same command, PCSX2's game 11 frames apart at the port's
                # 1100) PCSX2 never let run on its own: "running" is stepped a vsync at a time by tick(), so where it
                # stops never depends on the PC's speed
                state['paused'] = False
                state['stepping'] = True
                return
            if state['paused'] and bench_ops['lockstep']:
                pine.lockstep(False)
                state['paused'] = False
                return
            if state['paused']:
                control.tap('CROSS', 0.05)
                if not status_is(0):
                    raise SystemExit('PCSX2 did not run again')
                state['paused'] = False

        def tick(wait=0.002):
            """(24/12) one vsync more while stepping (resume() under the lockstep), else a short wait."""
            if not state.get('stepping'):
                time.sleep(wait)
                return
            vs0 = pine.frame_count()
            pine.step(1)
            # (24/12, A275: stood still 30 min) a vsync that does not come within 5 s: the lockstep set again and the
            # vsync asked again (said), then the long wait
            for retry in range(4):
                hold_limit = time.monotonic() + (5 if retry < 3 else HELD_WAIT)
                while not (pine.frame_count() != vs0 and pine.held()) and time.monotonic() < hold_limit:
                    time.sleep(0.0005)
                if pine.frame_count() != vs0 and pine.held():
                    return
                lines.append(f'tick: no vsync 5 s after a step (PCSX2 vsync {pine.frame_count()}, held '
                             f'{pine.held()}): its lockstep set again (try {retry + 1})')
                print(lines[-1], flush=True)
                pine.lockstep(True)
                pine.step(1)
            raise Stuck(f'PCSX2 not held again {HELD_WAIT} s after a vsync let through its lockstep')

        pad_cur = {'f': None}  # padread: the port's frame whose pad bytes the next frame PCSX2 plays gets

        stall = {'n': 0}

        def advance():
            pr = getattr(args, '_padread', None)
            if pr and pr[4]['on'] and pad_cur['f'] is not None:
                data = pr[3].get(pad_cur['f'] + getattr(args, 'padread_shift', 0))
                if data is not None:
                    for i in range(0, pr[2], 4):
                        pine.write32(pr[1] + i, int.from_bytes(data[i:i + 4], 'little'))
                    pr[4]['written'] += 1
                pad_cur['f'] += 1
            before = pine.read32(frame_word)
            t0 = time.monotonic()
            if bench_ops['lockstep']:
                # (20/12) one frame let through the lockstep hold (the VM never paused nor resumed)
                vs0 = pine.frame_count()
                pine.step(1)
            elif bench_ops['advance']:
                # (20/12) the bench's PCSX2: exactly one frame through PINE (no hotkey held, so never two)
                pine.frame_advance(1)
            else:
                control.tap('CIRCLE', getattr(args, 'advance_press', None) or 0.02)  # (18/12, 801/802: 0.02 s, was 0.05)
            t1 = time.monotonic()
            if bench_ops['lockstep']:
                # (22/12, A173-A181: a read watch over all the RAM, PCSX2 seconds a frame, the 3 s below ran out, PCSX2
                # then let run on its own: frames more than the port's, the game's "late frame" word 0x4f2eec set,
                # PCSX2 apart from 1253; a small watch the same as without) the frame waited for until the lockstep
                # holds PCSX2 again, however long it takes: the frame done, never a frame more
                # (PCSX2's vsync count past the one before the step, and held again: "held" alone is still true for
                # a moment after the step)
                hold_limit = time.monotonic() + HELD_WAIT
                while not (pine.frame_count() != vs0 and pine.held()) and time.monotonic() < hold_limit:
                    time.sleep(0.0005)
                if not (pine.frame_count() != vs0 and pine.held()):
                    raise Stuck(f'PCSX2 not held again {HELD_WAIT} s after a frame let through its lockstep')
            # (24/12) held by the lockstep after its vsync, the game's counter is final: read once (3 s lost at each
            # vsync of a load otherwise)
            deadline = time.monotonic() + (0 if bench_ops['lockstep'] else 3)
            after = pine.read32(frame_word)
            while after == before and time.monotonic() < deadline:
                time.sleep(0.002)  # (18/12, C5, 8275: 79 ms a frame until the counter moved, polled every 10 ms)
                after = pine.read32(frame_word)
            t2 = time.monotonic()
            if after == before:
                # The game's counter still after a frame advance (16/12, tests 591, 594, 596: after the port's frame
                # 1668, the memory card written then, the game waiting on it without counting frames): PCSX2 let run
                # on its own until the counter moves, then paused again (its game's frames not run meanwhile)
                start = time.monotonic()
                resume()
                while after == before and time.monotonic() - start < STUCK_SECONDS:
                    tick(0.001)
                    after = pine.read32(frame_word)
                pause()
                waited_s = time.monotonic() - start
                stall['times'] = stall.get('times', 0) + 1
                if stall['times'] <= 20:
                    lines.append(f'PCSX2 let run {waited_s:.1f} s on its own, its game\'s frame counter still after a '
                                 f'frame advance (at {before}; then {after}): waiting on its memory card or a load')
                if after == before:
                    raise Stuck(f'PCSX2\'s frame counter stood still {STUCK_SECONDS} s running (at {after})')
            if not getattr(args, 'advance_fixed_wait', False):  # (18/12, 795/796: the default)
                # --advance-wait-pause (18/12, C5, test 793: 0.05 s fixed after each advance, 194 s of a 908 s fight;
                # 761: none at all, the frame's logic not run yet): PCSX2 paused again after the advanced frame means
                # the frame is done; waited for (at most 0.05 s), the fixed wait kept as a floor of none
                limit = time.monotonic() + 0.05
                if bench_ops['lockstep']:
                    while time.monotonic() < limit and not pine.held():
                        time.sleep(0.0005)
                while not bench_ops['lockstep'] and time.monotonic() < limit and pine.status() != 1:
                    time.sleep(0.002)
                # (18/12, C5: 100 ms a frame, neither vsync nor the limiter) the advance's parts timed: the press, until
                # the game's counter moves, until PCSX2 is paused again; in the report
                t3 = time.monotonic()
                ADVANCE_T['n'] += 1
                ADVANCE_T['tap'] += t1 - t0
                ADVANCE_T['counter'] += t2 - t1
                ADVANCE_T['pause'] += t3 - t2
            else:
                time.sleep(0.05)
            note_scene()
            now_frame = pine.read32(frame_word)
            if pad_word is not None:
                pad_trace.append((now_frame, pine.read32(pad_word)))
                # (17/12, test 724: pads 0 or 1 frame off from the port's, one press of a frame lost) the stub's read
                # count and the game's frame at its last read, each frame, for padreads.txt
                pt = getattr(args, '_padtable', None)
                if pt:
                    table = pt[4]
                    args._padreads = getattr(args, '_padreads', [])
                    count = pine.read32(table - 16)
                    logic_word = getattr(args, '_padlogic', None)
                    args._padreads.append((now_frame, pine.read32(pad_word), count,
                                           pine.read32(logic_word) if logic_word else pine.read32(table - 20)))
                    # (17/12, test 731: PCSX2's frame advance makes the game read twice then not at all) each read's
                    # entry against the port's frame it stands for: the bytes the game got at each read, right or not
                    prev = getattr(args, '_readcheck_last', None)
                    try:
                        anchor = padtab.get('anchor')
                    except NameError:  # before the table's state exists
                        anchor = None
                    pr_bytes = getattr(args, '_padtable_bytes', None)
                    if prev is not None and anchor and pr_bytes and 0 < count - prev <= 8:
                        r0, g0 = anchor
                        shift = getattr(args, 'padtable_shift', PADTABLE_SHIFT)
                        for i in range(prev + 1, count + 1):
                            base = table + (i & PADTABLE_MASK) * 8
                            got = pine.read32(base).to_bytes(4, 'little') + pine.read32(base + 4).to_bytes(4, 'little')
                            g = i - r0 - 1 + g0
                            want = pr_bytes.get(g + shift)
                            args._readcheck = getattr(args, '_readcheck', [])
                            args._readcheck.append((now_frame, i, g, got == want if want is not None else None))
                    args._readcheck_last = count
            return now_frame

        anchor_at = {}  # anchor index -> PCSX2 frame it came on
        pressed_at = {}  # button -> PCSX2 frame of its last press
        picture_lag = {}  # (25/12, A435) screen -> PCSX2's picture's lag behind its logic, frames
        last_moment = {}  # (25/12, A443) 'm' -> (screen, the port's frame, PCSX2's frame) of the last pad moment
        press_frames = {}  # (25/12) button -> (the port's frame, PCSX2's frame) of its last press: its release spaced from it

        def note_scene():
            try:
                frame, scene = pine.read32(frame_word), pine.read32(scene_word)
            except RuntimeError:  # the game not running yet (the boot): PINE has nothing to read
                time.sleep(0.05)
                return
            if not seen or seen[-1][1] != scene:
                seen.append((frame, scene))
            # The next anchor of the recording, once PCSX2 is on its screen (in the recording's order).
            k = len(anchor_at)
            if k < len(anchors) and scene == anchors[k][1]:
                anchor_at[k] = frame
                lines.append(f'PCSX2 frame {frame:6d}: screen 0x{scene:x} (the port\'s {anchors[k][0]})')


        def apply_directions():
            # The left stick pushed to its end with the D-pad, as the port's pad script does (libs/pad.cpp's
            # applyButtons; 15/12, test 520: the game's stick direction 0x04 in the port at RIGHT, not in PCSX2, its
            # pad words 0x473378 apart and fighter 1's input otherwise at 1425)
            for axis in 'XY':
                pair = [d for d, a in DIRECTIONS.items() if a == axis]
                on = [d for d in pair if d in held]
                if on:
                    pad.set(on[-1], True)
                else:
                    pad.set(pair[0], False)
                end = {'LEFT': -32768, 'RIGHT': 32767, 'UP': -32768, 'DOWN': 32767}
                pad.stick(vpad.ABS_X if axis == 'X' else vpad.ABS_Y, end[on[-1]] if on else 0)

        def shot(port_frame, now=False):
            before = set(os.listdir(shots_dir))
            later = getattr(args, 'pcsx2_shot_later', 0)
            if later:
                # --pcsx2-shot-later (15/12, the poses at 1547 a frame apart, PCSX2's behind): the frame played and its
                # memory read first, the screenshot asked after, taken as PCSX2 plays the next one (that frame played
                # more is followed by the frames counted after it: the runs 547-550 went on to 1770 with it; asked at
                # the moment after instead, 557 stopped at 1326)
                at = advance()
                state_now = memory_state(port_frame)
            if getattr(args, 'shot_paused', False) and not later:
                # --shot-paused (16/12, test 645: PCSX2's picture a frame before its memory's at 3647, after at 2447,
                # the screenshot taken while the frame was played): the frame played first, the screenshot asked with
                # PCSX2 paused, its picture standing still: always the same frame for the same memory
                at = advance()
                pad.tap('GUIDE', 0.15)
                time.sleep(0.5)
            elif bench_ops['shot']:
                # (20/12) the bench's PCSX2: the next frame's picture asked through PINE (no hotkey held, no 0.5 s),
                # written as that frame is shown
                pine.snapshot(os.path.join(shots_dir, f'bench_{port_frame}.png'))
                if later:
                    advance()
                else:
                    at = advance()
            else:
                pad.tap('GUIDE', 0.15)
                time.sleep(0.5)
                if later:
                    advance()
                else:
                    at = advance()
            clock = None  # the match's clock in the frame the screenshot shows (in a match)
            if counters and counters[0]:
                ca, csize = counters[0]
                clock = (pine.read32(ca & ~3) >> (8 * (ca & 3))) & ((1 << (8 * csize)) - 1)
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                new = [f for f in os.listdir(shots_dir) if f not in before and f.endswith('.png')]
                if new and probe.png_whole(os.path.join(shots_dir, new[0])):
                    path = os.path.join(shots_dir, f'at_{port_frame}.png')
                    os.rename(os.path.join(shots_dir, new[0]), path)
                    taken[port_frame] = (at, path, clock, state_now if later else memory_state(port_frame))
                    return
                time.sleep(0.01)
            lines.append(f'PCSX2: the screenshot for the port\'s frame {port_frame} was never written')

        import shots as pictures

        def live_picture():
            """PCSX2's picture now (running): a screenshot, read and removed."""
            before = set(os.listdir(shots_dir))
            if bench_ops['shot']:
                pine.snapshot(os.path.join(shots_dir, f'live_{time.monotonic_ns()}.png'))
                if state.get('stepping'):
                    tick()  # (24/12) the next presented frame's picture: a vsync let through for it
            else:
                pad.tap('GUIDE', 0.15)
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                new = [f for f in os.listdir(shots_dir) if f not in before and f.endswith('.png')]
                if new and probe.png_whole(os.path.join(shots_dir, new[0])):
                    path = os.path.join(shots_dir, new[0])
                    picture = pictures.frame_picture(path)
                    os.remove(path)
                    return picture
                time.sleep(0.01)
            return None

        def frame_now():
            try:
                return pine.read32(frame_word)
            except RuntimeError:  # the boot: the game not running yet
                time.sleep(0.05)
                return 0

        def clock_offset(words):
            """Frames PCSX2 is before the port's frame by the game's counters (negative: past it), None when they do
            not agree: the difference most of them give, among those within CLOCK_SPAN."""
            counts = {}
            for address, value in words:
                d = (value - pine.read32(address)) & 0xFFFFFFFF
                d = d - (1 << 32) if d >= 1 << 31 else d
                if abs(d) <= CLOCK_SPAN:
                    counts[d] = counts.get(d, 0) + 1
            if not counts:
                return None
            best = max(counts, key=lambda d: counts[d])
            return best if counts[best] >= 2 else None

        def press_again(button, held):
            """The press once more, PCSX2 running (its first one fell where the game did not take it)."""
            start = frame_now()
            pad.set(button, True)
            while frame_now() < start + max(held, 2):
                tick()  # (24/12, A277: waited forever under the step-by-step, PCSX2 held) a vsync at a time
            pad.set(button, False)

        resynced = {'moments': 0, 'words': 0}

        def resync_floats(port_frame):
            """The port's memory at the end of the frame before (run 2's ram dump) laid over PCSX2's where a word is the
            same float but for its last bits (same sign and exponent, the mantissas at most RESYNC_ULPS apart): the
            float arithmetic's last-bit differences (14/12: PCSX2's FPU is not the console's to the bit, the engine's
            is; in a match they grew until a hit landed on one side only) taken away, nothing else touched (pointers,
            counters, states)."""
            path = os.path.join(args.resync_dir, f'ram_{port_frame - 1}.bin')
            if not os.path.isfile(path):
                lines.append(f'resync at the port\'s frame {port_frame}: no memory of the port')
                return
            with open(path, 'rb') as fh:
                port_mem = fh.read()
            mine = pine.read_block(0, len(port_mem))
            written = 0
            ranges = args.resync_ranges or [(0x100000, len(port_mem) - 0x100000)]
            pages = sorted({p for a, n in ranges for p in range(a & ~4095, a + n, 4096)})
            for page in pages:
                a, b = port_mem[page:page + 4096], mine[page:page + 4096]
                if a == b:
                    continue
                for i in range(0, 4096, 4):
                    if args.resync_ranges and not any(ra <= page + i < ra + rn for ra, rn in args.resync_ranges):
                        continue
                    if a[i:i + 4] == b[i:i + 4]:
                        continue
                    x, y = int.from_bytes(a[i:i + 4], 'little'), int.from_bytes(b[i:i + 4], 'little')
                    # floats of everyday size only (exponent 0x60-0x9f: about 1e-10 to 1e10): a pointer, a count or
                    # a set of flags is not one (14/12: pointers into the heap, exponent 0 or 1, written over: PCSX2's
                    # match fell further behind at each resync)
                    if (x >> 23) == (y >> 23) and 0x60 <= (x >> 23) & 0xFF <= 0x9F and \
                            abs((x & 0x7FFFFF) - (y & 0x7FFFFF)) <= RESYNC_ULPS:
                        pine.write32(page + i, x)
                        written += 1
            resynced['moments'] += 1
            resynced['words'] += written

        random_once = {'done': False, 'held': 0, 'said': 0}

        def give_random(parts, label, where=None):
            """The port's random state written into PCSX2 (only the words that differ). (25/12, decided with Harry: the
            random state a starting condition only) written at the first give only (the boot's seed, read from the line
            counter at 0x12d5e4); every later one counted and said, never written (--random-give-always: as before)"""
            given = 0
            hold = getattr(args, 'no_random_give', False) or (random_once['done']
                                                               and not getattr(args, 'random_give_always', False))
            for part, data in parts:
                address = part['address'] + (pine.read32(part['pointer']) if part['pointer'] is not None else 0)
                if address % 8 == 0 and len(data) % 8 == 0:
                    had = pine.read_block(address, len(data))
                else:
                    had = b''.join(pine.read32(address + i).to_bytes(4, 'little') for i in range(0, len(data), 4))
                for i in range(0, len(data), 4):
                    if had[i:i + 4] != data[i:i + 4]:
                        # (24/12, audit) --no-random-give: counted and said, not written (does the random state go
                        # apart by itself?)
                        if not hold:
                            pine.write32(address + i, int.from_bytes(data[i:i + 4], 'little'))
                        given += 1
                        if where is not None and len(where) < 12:
                            where.append(f'0x{address + i:x} {had[i:i + 4][::-1].hex()}/{data[i:i + 4][::-1].hex()}')
            if given and not hold:
                random_once['done'] = True
            if given and hold:
                random_once['held'] += given
            if given and hold and label and random_once['said'] < 3:
                # (25/12, A307: 32 words apart at 1477, given once at 784) which ones, the first times
                random_once['said'] += 1
                where_h = []
                for part, data in parts:
                    address = part['address'] + (pine.read32(part['pointer']) if part['pointer'] is not None else 0)
                    for i in range(0, len(data), 4):
                        v = pine.read32(address + i)
                        if v != int.from_bytes(data[i:i + 4], 'little') and len(where_h) < 16:
                            where_h.append(f'0x{address + i:x} {v:08x}/{int.from_bytes(data[i:i + 4], "little"):08x}')
                lines.append(f'{label}: random words apart (PCSX2/the port): ' + ', '.join(where_h))
            if given and label:
                lines.append(f'{label}: random state ' + ('NOT given (--no-random-give)' if getattr(
                    args, 'no_random_give', False) else 'NOT given (a starting condition only, given once)' if hold
                    else 'given') + f' ({given} words differed)')

        def draw_values(words):
            return [pine.read_block(a - a % 8, ((a % 8 + n + 7) // 8) * 8)[a % 8:a % 8 + n] for a, n in words]

        draw_ref = {}  # screen index -> (the port's frame of its draw, PCSX2's)
        draw_count = {'same': 0, 'other': 0}

        def held_draw(k):
            """The draw that comes with screen k (an opponent, a stage): the port drew it a little before its first
            frame, PCSX2 after (13/12: its load is longer). PCSX2 frame by frame, the port's random state from just
            before its draw written before each frame, until PCSX2's drawn words change: it then drew from the same
            state. Its result set beside the port's."""
            words, before_parts, port_drawn, port_before, port_frame_drawn = random_draw[k]
            start = draw_values(words)
            if start != port_before:  # PCSX2 drew already (before its screen came), or holds something else
                lines.append(f'screen 0x{anchors[k][1]:x}: PCSX2\'s drawn words already ' + ' '.join(v.hex() for v in start)
                             + (' (the same draw)' if start == port_drawn else ', not the port\'s before its draw: '
                                + ' '.join(v.hex() for v in port_before)))
                return
            for steps in range(DRAW_STEPS):
                give_random(before_parts, None)
                advance()
                now_values = draw_values(words)
                if now_values != start:
                    draw_ref[k] = (port_frame_drawn, frame_now())  # the screen lined up on its draw from here on
                    for _ in range(DRAW_SETTLE):  # the drawn words may be written over a few frames
                        if now_values == port_drawn:
                            break
                        advance()
                        now_values = draw_values(words)
                    same = now_values == port_drawn
                    lines.append(f'screen 0x{anchors[k][1]:x}: PCSX2 drew {steps + 1} frame(s) in, the random state held '
                                 f'at the port\'s: ' + ('the same draw' if same else 'ANOTHER draw (' + ' '.join(
                                     v.hex() for v in now_values) + ', the port: ' + ' '.join(
                                     v.hex() for v in port_drawn) + '), the port\'s written over it so that the rest '
                                     'can be compared (the draw itself differs: to look into)'))
                    draw_count['same' if same else 'other'] += 1
                    if not same and not getattr(args, 'no_random_give', False):
                        for (a, n), v in zip(words, port_drawn):
                            for i in range(0, n, 4):
                                pine.write32(a + i, int.from_bytes(v[i:i + 4], 'little'))
                    return
            lines.append(f'screen 0x{anchors[k][1]:x}: PCSX2 never drew within {DRAW_STEPS} frames')

        def reach(k):
            """Running until PCSX2 is on the recording's screen k. A screen the port reached by a press (the press
            RETRY_AFTER frames or more ago and PCSX2 still not there: it fell in a load, the game did not take it) gets
            the press again, up to RETRIES times; past that, or a screen that never comes: PCSX2 left the recording."""
            if k in anchor_at:
                return
            # A screen the port reached by a press, its random state known at its first frame: PCSX2 frame by frame
            # up to that screen's first frame, and the port's random state given there (13/12: the opponent is drawn
            # as the match screen comes, after a load longer in PCSX2: given at the press before, the draw came after
            # PCSX2's longer load, another opponent).
            if random_anchor and k in random_anchor and (k - 1) in anchor_at:
                pause()
                for _ in range(ANCHOR_STEPS):
                    advance()
                    if k in anchor_at:
                        if args.state_dumps:  # its whole memory before the random state is given
                            os.makedirs(os.path.join(run, 'ram'), exist_ok=True)
                            with open(os.path.join(run, 'ram', f'pcsx2_{anchors[k][0]}.bin'), 'wb') as fh:
                                fh.write(pine.read_block(0, 32 * 1024 * 1024))
                            lines.append(f'screen 0x{anchors[k][1]:x}: PCSX2\'s memory written (ram/pcsx2_'
                                         f'{anchors[k][0]}.bin, its frame {frame_now()})')
                        give_random(random_anchor[k], f'screen 0x{anchors[k][1]:x} (the port\'s {anchors[k][0]})')
                        return
            resume()
            base = anchor_at.get(k - 1, 0)
            gap = anchors[k][0] - (anchors[k - 1][0] if k else 0)
            limit = base + 3 * gap + 1500
            trigger, tries = triggers.get(k), 0
            while k not in anchor_at:
                note_scene()
                if k in anchor_at:
                    break
                now = frame_now()
                if trigger and trigger[0] in pressed_at:
                    button, held, lag = trigger
                    still_before = k and seen and seen[-1][1] == anchors[k - 1][1]  # not in a change already
                    if still_before and now >= pressed_at[button] + lag + RETRY_AFTER * (tries + 1):
                        if tries >= RETRIES:
                            raise Desync(k, now)
                        press_again(button, held)
                        tries += 1
                        lines.append(f'PCSX2 frame {now}: {button} pressed again (try {tries}) for screen '
                                     f'0x{anchors[k][1]:x}')
                        continue
                if now > limit + RETRY_AFTER * tries:
                    raise Desync(k, now)
                tick()

        def memory_state(port_frame):
            """For a screenshot (PCSX2 having just played the port's frame port_frame): the words of the check blocks
            differing from the port's at that frame (a float's last bits left out), and the port's frame near it whose
            memory PCSX2's is (None: none of them). None without check blocks."""
            if not (checks and checks[0] and checks[1].get(port_frame)):
                return None
            mine = {address: pine.read_block(address, size) for address, size in checks[0]}

            def count(f):
                theirs = checks[1].get(f)
                if not theirs:
                    return None
                return sum(len(same_but_float_bits(mine[a], theirs[a])) for a, _ in checks[0] if a in theirs)

            n = count(port_frame)
            same = [g for g in sorted(range(port_frame - 6, port_frame + 7), key=lambda x: abs(x - port_frame))
                    if count(g) == 0]
            return n, (same[0] if same else None)

        logic = {'start': {}, 'done': set()}  # match screen index -> (port frame, clock value) its logic is on at

        def logic_pending():
            """PCSX2 on a match screen whose logic it has not been lined up on yet (its loads slower than the port's:
            14/12, 11 frames behind at the intro). The screen's own start (the match's clock ticking) is the mark,
            not the screen's first frame."""
            if not (counters and counters[0] and counters[1] and anchor_at):
                return False
            k = max(anchor_at)
            if k not in counters[2] or k in logic['done']:
                return False
            if k not in logic['start']:
                values = counters[1]
                f0 = anchors[k][0]
                mark = None
                for f in range(f0 + 2, f0 + 120):  # the clock ticking 3 frames in a row in the port
                    if all(g in values for g in (f - 2, f - 1, f)) and values[f] - values[f - 1] == 1 \
                            and values[f - 1] - values[f - 2] == 1 and 6 <= values[f] < 30:
                        # (14/12: a clock left from the screen before, 172 and on, ticking: not the match's start;
                        # from 6: at 3, fighter 2's 0x4d7828 still -1 in PCSX2, 1 in the port, its load not over)
                        mark = (f, values[f])
                        break
                if mark is None:
                    logic['done'].add(k)
                    return False
                logic['start'][k] = mark
            return True

        def logic_started():
            """The port's frame PCSX2 is about to play once its match's clock has reached the port's mark (None: not
            yet), the screen then lined up."""
            k = max(anchor_at)
            (a, size), _ = counters[0], counters[1]
            mark_frame, mark_value = logic['start'][k]
            have = (pine.read32(a & ~3) >> (8 * (a & 3))) & ((1 << (8 * size)) - 1)
            if have < mark_value or have > mark_value + 30:
                return None
            logic['done'].add(k)
            started = mark_frame + 1 + have - mark_value
            # PCSX2's whole memory here, the start the analysis at a stop compares with (the words apart already then
            # are not the stop's)
            if args.stop_on_divergence and not getattr(args, '_lined', None):
                os.makedirs(os.path.join(run, 'ram'), exist_ok=True)
                with open(os.path.join(run, 'ram', f'pcsx2_lined_{started}.bin'), 'wb') as fh:
                    fh.write(pine.read_block(0, 32 * 1024 * 1024))
                args._lined = started
                args._lined_pcsx2 = frame_now()
            lines.append(f'screen 0x{anchors[k][1]:x}: its logic under way at PCSX2\'s frame {frame_now()} (the '
                         f'match\'s clock {have}), the port\'s frame {started - 1}: lined up there (PCSX2\'s screen '
                         f'came at its frame {anchor_at[k]}, the port\'s at {anchors[k][0]})')
            return started

        def give_fields(port_frame):
            """Before PCSX2 plays the port's frame port_frame: the vertical blanks the port counted more than one in it
            added to PCSX2's count (its game then sees as much time gone by)."""
            # (24/12, audit: a count given from the port to PCSX2, against choice B and --no-tolerance; 0x473e10 is
            # the game's count of its loop's turns, not of vertical blanks) never under --no-tolerance
            if NO_TOLERANCE:
                return
            if not (checks and len(checks) > 4 and checks[3] and lined_now()):
                return
            values = checks[4]
            if port_frame not in values or port_frame - 1 not in values:
                return
            more = values[port_frame][0] - values[port_frame - 1][0] - 1
            if more <= 0 or more > 4:
                return
            for w in checks[3]:
                pine.write32(w, (pine.read32(w) + more) & 0xFFFFFFFF)
            fields_given['times'] += 1
            if fields_given['times'] <= 20:
                lines.append(f'before the port\'s frame {port_frame}: {more} vertical blank(s) more given to PCSX2 (the port '
                             f'counted {more + 1} in it)')

        def menu_check(port_frame):
            """A0: the game's data (its small values) at a press of the menus, PCSX2's against the port's. The words
            apart at the first press are the ground (the heap laid out otherwise, the sound's state...); a word apart
            later and not then is new: listed, with both values, the press it first shows at."""
            refs, (lo, hi) = menu_refs
            mine = pine.read_block(lo, hi - lo)
            theirs = refs[port_frame]
            words = set(apart_words(mine, theirs))

            def small(b, i):
                v = int.from_bytes(b[i:i + 4], 'little')
                return v < 100000 or v > 0xFFFF0000

            words = {i for i in words if small(mine, i) and small(theirs, i)}
            prev = menu_seen.get('prev')
            menu_seen['prev'] = (mine, theirs)
            if menu_seen['ground'] is None:
                menu_seen['ground'] = words
                lines.append(f'menus: the game\'s data at the press of the port\'s frame {port_frame}: {len(words)} '
                             f'small words apart (the ground: the later presses list only new ones)')
                return
            new = sorted(words - menu_seen['ground'] - menu_seen['listed'])
            menu_seen['listed'] |= set(new)
            # A word that moved on both sides since the press before (a counter, an animation: the menus' time, which
            # the loads' lengths make differ) is set apart from the others (14/12, A0: hundreds such words a press)
            timed = []
            if prev is not None:
                timed = [i for i in new if mine[i:i + 4] != prev[0][i:i + 4] and theirs[i:i + 4] != prev[1][i:i + 4]]
                new = [i for i in new if i not in set(timed)]
            with open(os.path.join(run, 'menus.txt'), 'a', encoding='utf-8') as fh:  # every word, for the analysis
                for c in MENU_COUNTERS:  # the candidate logic counters of the menus, both sides at each press
                    if lo <= c < hi:
                        o = c - lo
                        fh.write(f'{port_frame} counter 0x{c:x} pcsx2 {int.from_bytes(mine[o:o + 4], "little")} '
                                 f'port {int.from_bytes(theirs[o:o + 4], "little")}\n')
                for i in new:
                    fh.write(f'{port_frame} still 0x{lo + i:x} pcsx2 {mine[i:i + 4].hex()} port {theirs[i:i + 4].hex()}\n')
                for i in timed:
                    fh.write(f'{port_frame} timed 0x{lo + i:x} pcsx2 {mine[i:i + 4].hex()} port {theirs[i:i + 4].hex()}\n')
            if timed:
                lines.append(f'menus: at the press of the port\'s frame {port_frame}, {len(timed)} word(s) apart moving '
                             'on both sides (time: counters, animations)')
            if new:
                shown = ', '.join(f'0x{lo + i:x} PCSX2 {int.from_bytes(mine[i:i + 4], "little")} port '
                                  f'{int.from_bytes(theirs[i:i + 4], "little")}' for i in new[:12])
                lines.append(f'menus: at the press of the port\'s frame {port_frame}, {len(new)} new word(s) apart, one '
                             f'side still: '
                             f'{shown}{" ..." if len(new) > 12 else ""}')
                print(lines[-1], flush=True)

        found_all = []  # find_port_frame's matches, all of them (for the report)

        def find_port_frame(lo, hi):
            """The first of the port's frames lo..hi whose check blocks PCSX2's are now (the timers taken as the port's,
            the noted words left out), None if none: where PCSX2 is after a press pressed again (14/12, test 428: the
            match's clock, given from the port, jumped back and forth, never the right frame)."""
            mine = {address: pine.read_block(address, size) for address, size in checks[0]}
            timers = checks[2] if len(checks) > 2 else []
            found_all.clear()
            for g in range(lo, hi + 1):
                theirs_all = checks[1].get(g)
                if not theirs_all:
                    continue
                ok = True
                for address, _ in checks[0]:
                    theirs = theirs_all.get(address)
                    if theirs is None:
                        continue
                    data = mine[address]
                    for t_address, t_size in timers:
                        if address <= t_address < address + len(data):
                            o = t_address - address
                            data = data[:o] + theirs[o:o + t_size] + data[o + t_size:]
                    words = [i for i in same_but_float_bits(data, theirs)
                             if noted.get(address + i) != (data[i:i + 4], theirs[i:i + 4])]
                    if words:
                        ok = False
                        break
                if ok:
                    found_all.append(g)
            return found_all[0] if found_all else None

        def pad_as_script(ld):
            """After a press pressed again (--press-until-taken): its buttons put back as the port's script has them now
            (14/12, test 426: START left down in PCSX2 from 1290 to 1313, its release at 1273 made during the presses
            again and undone by the next one; the port's pad copy 0x4733a0 ffff7300, PCSX2's fff77300)."""
            for b in ld['buttons']:
                if b not in script_held:
                    held.discard(b)
                    if b not in DIRECTIONS:
                        pad.set(b, False)
            apply_directions()
            time.sleep(PAD_SETTLE)

        def lined_now():
            return bool(counters and anchor_at and max(anchor_at) in counters[2] and max(anchor_at) in logic['done'])

        def phase_behind(port_frame):
            """A phase word (state.txt "phase") in PCSX2 at the value the port had before its frame port_frame's: PCSX2
            not yet in the port's phase."""
            for p_address, p_size in PHASES:
                now = before = None
                for address, data in checks[1].get(port_frame, {}).items():
                    if address <= p_address < address + len(data):
                        now = data[p_address - address:p_address - address + p_size]
                for g in range(port_frame - 1, port_frame - PHASE_WAIT - 1, -1):
                    for address, data in checks[1].get(g, {}).items():
                        if address <= p_address < address + len(data):
                            value = data[p_address - address:p_address - address + p_size]
                            if value != now:
                                before = value
                    if before is not None:
                        break
                if now is None or before is None:
                    continue
                have = b''.join(pine.read32(p_address + i).to_bytes(4, 'little') for i in range(0, p_size, 4))
                if have == before:
                    return True
            return False

        def check_state(port_frame):
            """PCSX2 having just played the port's frame port_frame: the check blocks against the port's at the end of
            that frame; the run stopped at the first one differing (but for a float's last bits)."""
            if not (args.stop_on_divergence and checks and checks[1].get(port_frame)):
                return 0
            # only once PCSX2 is on the match screen and lined up on its logic (14/12: compared at the port's frame
            # 1060, PCSX2 still on the screen before, loading)
            if not (counters and anchor_at and max(anchor_at) in counters[2] and max(anchor_at) in logic['done']):
                return 0
            mine = {address: pine.read_block(address, size) for address, size in checks[0]}
            # The timers (14/12: the fighters' counters at 0x4ba6d0, +2 in one frame of the port and +1 in PCSX2 at the
            # match's start, nothing else different): not compared; once the frame is settled, the port's values of
            # that frame written over PCSX2's.
            timers = checks[2] if len(checks) > 2 else []

            def masked(address, data, f):
                theirs = checks[1].get(f, {}).get(address)
                if theirs is None:
                    return data
                for t_address, t_size in timers:
                    if address <= t_address < address + len(data):
                        o = t_address - address
                        data = data[:o] + theirs[o:o + t_size] + data[o + t_size:]
                return data

            def give_timers(f):
                theirs_all = checks[1].get(f, {})
                for t_address, t_size in timers:
                    if not any(b <= t_address < b + size for b, size in checks[0]):  # outside the check blocks
                        block = theirs_all.get(t_address & ~7)
                        if block is None:
                            continue
                        o = t_address & 7
                        want = block[o:o + t_size]
                        have = b''.join(pine.read32(t_address + i).to_bytes(4, 'little') for i in range(0, t_size, 4))
                        if want != have:
                            for i in range(0, t_size, 4):
                                if want[i:i + 4] != have[i:i + 4]:
                                    pine.write32(t_address + i, int.from_bytes(want[i:i + 4], 'little'))
                            timers_given['frames'] += 1
                            if timers_given['frames'] <= 20:
                                lines.append(f'after the port\'s frame {f}: timer 0x{t_address:x} given (PCSX2\'s '
                                             f'{have[:4].hex()}, the port\'s {want[:4].hex()})')
                        continue
                    for address, _ in checks[0]:
                        theirs = theirs_all.get(address)
                        if theirs is None or not address <= t_address < address + len(theirs):
                            continue
                        o = t_address - address
                        want, have = theirs[o:o + t_size], mine[address][o:o + t_size]
                        if want == have:
                            continue
                        for i in range(0, t_size, 4):
                            if want[i:i + 4] != have[i:i + 4]:
                                pine.write32(t_address + i, int.from_bytes(want[i:i + 4], 'little'))
                        timers_given['frames'] += 1
                        if timers_given['frames'] <= 20:
                            lines.append(f'after the port\'s frame {f}: timer 0x{t_address:x} given (PCSX2\'s '
                                         f'{have[:4].hex()}, the port\'s {want[:4].hex()})')

            unrecorded = set()

            def differing(f, mask=True):
                # unmasked for finding a frame lost or gained (14/12: the fighters standing still, the timers
                # left out, frames 3 apart looked the same: PCSX2 put 3 frames ahead wrongly, a press then late)
                theirs = checks[1].get(f, {})
                out = []
                for address, _ in checks[0]:
                    if address not in theirs and theirs and address not in unrecorded:
                        unrecorded.add(address)  # (17/12, test 685) said, not skipped unseen
                        lines.append(f'block 0x{address:x}: the port\'s pass has no memory of it (not compared)')
                    if address in theirs:
                        data = masked(address, mine[address], f) if mask else mine[address]
                        own = f == port_frame and mask
                        words = same_but_float_bits(data, theirs[address], TOLERATED if own else None, address, f)
                        # --give-floats (16/12, a test: the first real difference at 3487, 0x4d7ae0's last bits apart
                        # since 3370 before it): the floats a few last bits apart written from the port's, an aid
                        if own and getattr(args, 'give_floats', False):
                            for i in float_bits_apart(data, theirs[address]):
                                pine.write32(address + i, int.from_bytes(theirs[address][i:i + 4], 'little'))
                                FLOATS_GIVEN['words'] += 1
                        # a word noted (below), each side still at its value then: not a new difference
                        words = [i for i in words if noted.get(address + i) !=
                                 (data[i:i + 4], theirs[address][i:i + 4])]
                        if words:
                            out.append((address, words))
                return out

            # observed blocks (18/12): compared, never given
            for o_address, o_size, _ in OBSERVE_BLOCKS:
                theirs_o = checks[1].get(port_frame, {}).get(o_address)
                if theirs_o is None:
                    continue
                mine_o = pine.read_block(o_address, o_size)
                apart_o = same_but_float_bits(mine_o, theirs_o)
                if apart_o:
                    rec = OBSERVED.setdefault(o_address, {'frames': 0, 'lags': {}})
                    rec['frames'] += 1
                    if 'first' not in rec:
                        i = apart_o[0]
                        rec['first'] = (port_frame, i, mine_o[i:i + 4][::-1].hex(), theirs_o[i:i + 4][::-1].hex())
                    # (18/12, test 783: the victory camera's first frame on one side only) PCSX2's block the port's of
                    # a frame up to OBSERVE_LAG before or after: counted by that lag
                    for lag in sorted(range(-OBSERVE_LAG, OBSERVE_LAG + 1), key=abs):
                        other_o = checks[1].get(port_frame + lag, {}).get(o_address)
                        if lag and other_o is not None and not same_but_float_bits(mine_o, other_o):
                            rec['lags'][lag] = rec['lags'].get(lag, 0) + 1
                            break
            # (18/12, tests 782-789 (787: only reached when a frame differed, moved here): at the first fight's end, 3704, the victory camera another shot from 3705, the
            # random state apart there (0x4b5c10, *(0x579de0)+0xa8), given only at presses; 785: PCSX2's phase word not
            # seen apart there) the port's random state given at each of the port's phase changes (run 5's frames) and
            # the frame before, before PCSX2 plays the next frame
            phase_ram = getattr(args, '_phase_ram', None) or {}
            if port_frame in phase_ram or port_frame + 1 in phase_ram:
                if random_frames and port_frame in random_frames:
                    give_random(random_frames[port_frame], f'phase change at the port\'s frame {port_frame}')
                elif phase_seen.setdefault('random_missing', 0) < 20:
                    phase_seen['random_missing'] += 1
                    lines.append(f'phase change at the port\'s frame {port_frame}: no random state of the port for it '
                                 f'({len(random_frames or {})} frames followed)')
            differ = differing(port_frame)
            # the game's pad copy against the port's at this frame (15/12: a press reaching PCSX2's game a frame off
            # was seen only 160 frames later by the fighters): said when it differs, the run goes on
            port_pad = getattr(args, '_port_pad', {})
            # (PCSX2's game copies the pad a frame before the port's, 557: PCSX2's at f against the port's at f + 1)
            if pad_word is not None and port_frame + 1 in port_pad:
                mine_pad = pine.read32(pad_word)
                if mine_pad != port_pad[port_frame + 1]:
                    if pad_seen['said'] < 40 and pad_seen.get('last') != port_frame - 1:
                        pad_seen['said'] += 1
                        lines.append(f'after the port\'s frame {port_frame}: the game\'s pad copy apart (PCSX2 '
                                     f'{mine_pad:08x}, the port\'s of its next frame {port_pad[port_frame + 1]:08x})')
                    pad_seen['last'] = port_frame
            if not differ:
                give_timers(port_frame)
                return 0
            # A frame PCSX2's logic did not run (14/12: its fighters' clock a frame behind now and then, the first of
            # them at the round 2's frame 2930 left as it was, the computer's actions a slot apart 5 frames later):
            # its memory the port's of a frame or two before. Caught up at once, each frame with its random state.
            # PCSX2 ahead (its memory the port's of a later frame): the port's frames followed without PCSX2 playing
            # them, until they meet again.
            # (14/12: the match's intro, PCSX2 10 frames behind the port by its loads)
            caught = False
            # A phase of the game changed on one side and not yet on the other (15/12, the match's intro: its step
            # 0x4f2ee8 taken 4 frames earlier in PCSX2, its reads and sounds timed otherwise; the fighters' clocks
            # started again at another frame, the timers then never the same, no frame of the port found as PCSX2's):
            # the timers left out of this search while the phase word differs (state.txt "phase").
            transition = False
            for p_address, p_size in PHASES:
                theirs_all = checks[1].get(port_frame, {})
                for address, data in theirs_all.items():
                    if address <= p_address < address + len(data):
                        o = p_address - address
                        # (word by word: a 4-byte read_block hung PINE, test 532)
                        have = b''.join(pine.read32(p_address + i).to_bytes(4, 'little') for i in range(0, p_size, 4))
                        if have != data[o:o + p_size]:
                            transition = True
            if transition:
                phase_seen['at'] = port_frame
            # The match's clock started again (16/12, test 579: 53 to 1 at 1378, both sides' phase word the same, the
            # six intro flags of 1295 and 1327 apart 3 frames later): a phase change too, for the words given after it
            clock_values = counters[1] if counters else {}
            for g in range(port_frame, port_frame - PHASE_GRACE - 1, -1):
                if g in clock_values and g - 1 in clock_values and clock_values[g] < clock_values[g - 1]:
                    if phase_seen['at'] is None or g > phase_seen['at']:
                        phase_seen['at'] = g
                    break
            if transition and lagged['times'] <= 40:
                lines.append(f'after the port\'s frame {port_frame}: a phase word apart (a phase changed on one side '
                             f'first): timers left out of the search for the same frame')
            # PCSX2 still in the phase the port has just left (16/12, test 574: the intro's step 0x4f2ee8 6 in PCSX2, 7
            # in the port at 1325, the fighters' inputs then apart; no earlier frame of the port the same, the timers
            # started otherwise): PCSX2 played on alone, PHASE_WAIT frames at most, until its phase word is the
            # port's; the frames it took counted as its lag, then compared with the timers left out as above.
            if transition:
                waited = 0
                still = {'sig': None, 'since': 0}
                running = {'last': None, 'steps': 0}
                while waited < PHASE_WAIT_MAX and phase_behind(port_frame):
                    advance()
                    waited += 1
                    # (25/12, A303 at 2072: the port's round over, PCSX2's fight going on, 900 frames played on, 816
                    # past a press: the run lost) PCSX2's match clock moving by one at every frame of the wait: its
                    # fight is played, not loading toward the port's phase: the runs went apart before; the wait
                    # stopped after PHASE_RUNNING frames, said
                    if counters and counters[0]:
                        (ca, csize) = counters[0]
                        cnow = (pine.read32(ca & ~3) >> (8 * (ca & 3))) & ((1 << (8 * csize)) - 1)
                        running['steps'] = running['steps'] + 1 if running['last'] is not None and \
                            cnow == running['last'] + 1 else 0
                        running['last'] = cnow
                        if running['steps'] >= PHASE_RUNNING:
                            lines.append(f'CHECK: after the port\'s frame {port_frame}: PCSX2\'s match going on '
                                         f'({PHASE_RUNNING} frames of its clock moving, {waited} frames played on) '
                                         f'without the port\'s phase change: the two went apart before it; the wait '
                                         f'stopped')
                            phase_seen['diverged'] = port_frame
                            break
                    # (21/12, A110 at 1294 and A130 at 4096: 900 frames played on, PCSX2 never reaching the port's
                    # phase, then 854 frames past a press: the run lost) PCSX2's game standing still (its compared
                    # memory the same over 120 frames: waiting for something the bench does not give, not loading):
                    # the wait stopped, said; the phase's state is given from the port below
                    if waited % 30 == 0:
                        sig = hashlib.sha1(b''.join(pine.read_block(a_, n_) for a_, n_ in checks[0])).digest()
                        if sig == still['sig']:
                            still['since'] += 30
                        else:
                            still['sig'], still['since'] = sig, 0
                        if still['since'] >= 120:
                            lines.append(f'CHECK: after the port\'s frame {port_frame}: PCSX2 standing still {waited} '
                                         f'frames short of the port\'s phase (its memory the same for 120 frames): the '
                                         f'wait stopped, the phase\'s state given from the port')
                            break
                if waited:
                    phase_seen['waited_at'] = port_frame
                    lagged['frames'] += waited
                    lagged['times'] += 1
                    # (21/12, A093/A103/A104/A108: PCSX2 played 8 frames on to the port's phase at 1377, its game read
                    # the pad in them, the entries of 1381-1385 by the read count; the anchor then taken again at 1378
                    # and the phase's state given from the port) the reads of the frames played on to a phase are not
                    # the port's frames': left out of the reads' check (not a wrong input)
                    rc_ = getattr(args, '_readcheck', None)
                    if rc_:
                        f_wait = frame_now() - waited
                        kept_rc = [x for x in rc_ if x[0] <= f_wait]
                        if len(kept_rc) != len(rc_):
                            lines.append(f'padtable: {len(rc_) - len(kept_rc)} pad read(s) of the {waited} frame(s) '
                                         f'played on to the phase not checked (not the port\'s frames)')
                        args._readcheck = kept_rc
                    # the game's state of the phase's start given from the port (state.txt "phasestate"): PCSX2's
                    # longer intro (its loads) leaves its fighters otherwise when the fight starts (tests 575-577)
                    phase_ram = getattr(args, '_phase_ram', {})
                    ram_path = next((phase_ram[port_frame - d] for d in range(4) if port_frame - d in phase_ram), None)
                    if ram_path and getattr(args, '_phase_state', None):
                        with open(ram_path, 'rb') as fh:
                            port_mem = fh.read()
                        given = pointers = 0
                        for s_address, s_size in args._phase_state:
                            have = pine.read_block(s_address, s_size)
                            want = port_mem[s_address:s_address + s_size]
                            for i in range(0, min(len(have), len(want)) - 3, 4):
                                if have[i:i + 4] != want[i:i + 4]:
                                    u = int.from_bytes(have[i:i + 4], 'little')
                                    v = int.from_bytes(want[i:i + 4], 'little')
                                    # never a pointer of the port's (16/12, tests 591-598: PCSX2's game hung at the
                                    # first hit after the fight's start, its fighters given the port's heap addresses;
                                    # the heaps are laid out otherwise on each side)
                                    if (0x100000 <= v < 0x2000000 and not v & 3) and (u == 0 or (0x100000 <= u < 0x2000000 and not u & 3)):
                                        pointers += 1
                                        continue
                                    pine.write32(s_address + i, v)
                                    given += 1
                        lines.append(f'after the port\'s frame {port_frame}: the game\'s state of the phase\'s start '
                                     f'given from the port: {given} word(s), {pointers} pointer(s) left as PCSX2 has them '
                                     f'(PCSX2 there {waited} frame(s) later)')
                    mine = {address: pine.read_block(address, size) for address, size in checks[0]}
                    differ = differing(port_frame)
                    if waited >= CP_TAINT_WAIT and phase_seen.get('taint') is None:
                        # (20/12, A016/A019: 900 frames waited at 1294, a checkpoint saved at 1514 with PCSX2 900
                        # frames ahead, resumed from by the next test and out of step at once) no checkpoint after this
                        phase_seen['taint'] = port_frame
                        # (20/12, A054: a press past at 1323, the checkpoint's state of before the wait loaded again,
                        # PCSX2 back 1078 frames while the port went on: every comparison after it on a stale PCSX2)
                        # the last checkpoint's state, from before this wait, never loaded again
                        cp_last['pcsx2'] = None
                    if lagged['times'] <= 40:
                        lines.append(f'after the port\'s frame {port_frame}: PCSX2 played {waited} frame(s) on to the '
                                     f'port\'s phase ({sum(len(w) for _, w in differ)} word(s) apart then)')
                    if not differ:
                        give_timers(port_frame)
                        return waited
            # (19/12, 951: the intro's phase changed in PCSX2 at 1292, in the port at 1294: PCSX2 ahead, nothing given;
            # its camera's intro then 3 frames ahead of the port's, the CPU's AI reading it in partie4) the port's
            # state of the phase's start given too when PCSX2 got there first, at the port's own phase change
            phase_ram = getattr(args, '_phase_ram', {})
            # (19/12, 953: not given at 1294, the port's phase frame not one the run compares) the port's newest phase
            # change since PCSX2's, at the first compared frame after it
            ph = max((g for g in phase_ram if phase_seen.get('at') is not None
                      and phase_seen['at'] <= g <= port_frame), default=None)
            waited_here = (phase_seen.get('waited_at') is not None and phase_seen.get('at') is not None
                           and phase_seen['waited_at'] >= phase_seen['at'])
            # (19/12, 955-958: given once, PCSX2's own intro camera went on from its own state, worse than without:
            # left to --phase-first, off by default)
            if (getattr(args, 'phase_first', False) and ph is not None and getattr(args, '_phase_state', None)
                    and not waited_here
                    and 0 <= port_frame - phase_seen['at'] <= PHASE_GRACE and phase_seen.get('given_at') != ph):
                port_frame_given = ph
                with open(phase_ram[ph], 'rb') as fh:
                    port_mem = fh.read()
                given = pointers = 0
                for s_address, s_size in args._phase_state:
                    if port_frame - ph > 1:
                        continue  # (955: the port's memory of 1294 given at 1301, the camera 7 frames back) below
                    have = pine.read_block(s_address, s_size)
                    want = port_mem[s_address:s_address + s_size]
                    for i in range(0, min(len(have), len(want)) - 3, 4):
                        if have[i:i + 4] != want[i:i + 4]:
                            u = int.from_bytes(have[i:i + 4], 'little')
                            v = int.from_bytes(want[i:i + 4], 'little')
                            if (0x100000 <= v < 0x2000000 and not v & 3) and (u == 0 or (0x100000 <= u < 0x2000000 and not u & 3)):
                                pointers += 1
                                continue
                            pine.write32(s_address + i, v)
                            given += 1
                if port_frame - ph > 1:
                    # (19/12, 955) the port's own values of this very frame, the observed blocks (the camera's) the
                    # run holds for it, given instead of its memory at its phase change a few frames back
                    for o_address, o_size, o_name in OBSERVE_BLOCKS:
                        want = checks[1].get(port_frame, {}).get(o_address)
                        if want is None or 'camera' not in o_name:
                            continue
                        have = pine.read_block(o_address, o_size)
                        for i in range(0, min(len(have), len(want)) - 3, 4):
                            if have[i:i + 4] != want[i:i + 4]:
                                v = int.from_bytes(want[i:i + 4], 'little')
                                if 0x100000 <= v < 0x2000000 and not v & 3:
                                    pointers += 1
                                    continue
                                pine.write32(o_address + i, v)
                                given += 1
                phase_seen['given_at'] = port_frame_given
                lines.append(f'after the port\'s frame {port_frame}: the port\'s phase change ({port_frame_given}), PCSX2 there first: the '
                             f'game\'s state of the phase\'s start given from the port: {given} word(s), {pointers} '
                             f'pointer(s) left as PCSX2 has them')
            # Shortly after PCSX2 was played on to a phase (16/12, test 575: 7 frames at 1324, then at 1333 its fighters'
            # counters 7 behind the port's, the timers started otherwise): the timers left out, a single earlier
            # frame of the port the same (several: the fighters standing still, test 532, nothing taken)
            masked_lag = None
            if (phase_seen.get('waited_at') is not None and port_frame - phase_seen['waited_at'] <= PHASE_GRACE):
                found = [lag for lag in range(1, CHECK_SHIFT + 1)
                         if checks[1].get(port_frame - lag) and not differing(port_frame - lag, True)]
                if len(found) == 1:
                    masked_lag = found[0]
            for lag in range(1, CHECK_SHIFT + 1):
                # (unmasked always: masked during a phase change, the fighters standing still, every earlier frame
                # looked the same and PCSX2 was run on and on, test 532)
                if checks[1].get(port_frame - lag) and (lag == masked_lag or not differing(port_frame - lag, False)):
                    for i in range(lag):
                        f = port_frame - lag + 1 + i  # the port's frame PCSX2 plays now
                        if random_frames and (f - 1) in random_frames:
                            give_random(random_frames[f - 1], None)
                        pad_inject(f)
                        advance()
                    lagged['frames'] += lag
                    lagged['times'] += 1
                    # the read key anchored again (16/12, test 628: after the catch-up at 2275 the fighter's pads a frame
                    # off from 2282, its game having read the pad in the frame its logic did not run)
                    if getattr(args, 'pad_key', 'clock') == 'read':
                        padtab['anchor'] = None
                    if lagged['times'] <= 40:
                        lines.append(f'after the port\'s frame {port_frame}: PCSX2\'s memory the port\'s of {lag} '
                                     f'frame(s) before (a frame its logic did not run): caught up')
                    mine = {address: pine.read_block(address, size) for address, size in checks[0]}
                    differ = differing(port_frame)
                    if not differ:
                        give_timers(port_frame)
                        return lag
                    caught = True
                    break
            for ahead in range(1, CHECK_SHIFT + 1):
                if caught:
                    break
                if checks[1].get(port_frame + ahead) and not differing(port_frame + ahead, transition):
                    lagged['times'] += 1
                    if lagged['times'] <= 40:
                        lines.append(f'after the port\'s frame {port_frame}: PCSX2\'s memory the port\'s of {ahead} '
                                     f'frame(s) later: waited for')
                    return -ahead
            # One or two words apart, everything else the same: noted, not a stop, as long as each side keeps its value
            # (14/12: fighter 2's 0x4d7828 -1 in PCSX2, 1 in the port, from the match's start, nothing else apart).
            # A new difference stops the run, the noted words listed with it.
            total = sum(len(w) for _, w in differ)
            # Just after a phase change taken at another frame on each side (15/12, the intro's step 6: 4 frames
            # earlier in PCSX2, its reads and sounds timed otherwise; then fighter 1's 6 intro flags set in the port,
            # not in PCSX2): a few words apart given from the port, once, said in the report (an aid, like 'loaded')
            if (phase_seen['at'] is not None and port_frame - phase_seen['at'] <= PHASE_GRACE
                    and total <= PHASE_GIVE_WORDS
                    and phase_seen.get('gives', {}).get(phase_seen['at'], 0) < PHASE_GIVES):
                theirs_all = checks[1][port_frame]
                for address, words in differ:
                    for i in words:
                        pine.write32(address + i, int.from_bytes(theirs_all[address][i:i + 4], 'little'))
                # PHASE_GIVES times a phase change (16/12, 565/571: given at 1295, 0x4ba1b8 apart the frame after,
                # noted, then the fighters' inputs apart at 1325)
                gives = phase_seen.setdefault('gives', {})
                gives[phase_seen['at']] = gives.get(phase_seen['at'], 0) + 1
                lines.append(f'after the port\'s frame {port_frame}, {port_frame - phase_seen["at"]} frame(s) after a '
                             f'phase change: {total} word(s) given from the port (' + ' '.join(
                                 f'0x{address + i:x}' for address, words in differ for i in words) + ')')
                give_timers(port_frame)
                return 0
            if total <= NOTE_WORDS and len(noted) + total <= 2 * NOTE_WORDS and not NO_TOLERANCE:
                for address, words in differ:
                    for i in words:
                        a = address + i
                        noted[a] = (mine[address][i:i + 4], checks[1][port_frame][address][i:i + 4])
                        # (16/12, test 632, the control test: a word written into the port at 1400 found there, but
                        # only as a note, not in the summary) every noted word counted for the report too
                        NOTED_WORDS.append((port_frame, a, noted[a][0][::-1].hex(), noted[a][1][::-1].hex()))
                        lines.append(f'after the port\'s frame {port_frame}: 0x{a:x} apart (PCSX2 '
                                     f'{noted[a][0][::-1].hex()}, the port {noted[a][1][::-1].hex()}), everything else the same: '
                                     f'noted, the run goes on')
                give_timers(port_frame)
                return 0
            address, words = differ[0]
            shown_words = ' '.join(f'0x{address + i:x}' for i in words[:12])
            if noted:
                shown_words += ' (noted before: ' + ' '.join(f'0x{a:x}' for a in noted) + ')'
            # The run kept going (16/12, decided: the bench to the recording's end first, the differences listed for
            # later): the words apart written from the port's values, the difference in the report, the run goes on;
            # at most KEEP_GOING times (past that, PCSX2 is no longer playing the same game: a stop)
            near_phase = phase_seen['at'] is not None and port_frame - phase_seen['at'] <= PHASE_GRACE
            # (20/12, A030: a cause run giving nothing stopped at 1292, the intro's phase 2 frames sooner in PCSX2, given
            # in the other runs) a cause run gives only at a phase change (a timing, not a computation)
            # (20/12, A047: a cause at 1821 stopped at 1685, out of step in the match's clock, far from the frame asked)
            # strict only near the frame asked; a difference given before it is kept (GIVEN_DIFFS) and traced first
            strict_from = getattr(args, '_cause_strict_from', None)
            strict = getattr(args, 'cause_strict', False) and (strict_from is None or port_frame >= strict_from)
            # (20/12, 0-cause-trace-1b2160-1424: stopped at 1422 on the camera's 0x4bc128/0x4bc158, words noted long
            # before) words all noted before: not a new difference, given even in a cause run
            if strict and differ and all((address + i) in noted for address, words in differ for i in words):
                strict = False
            if strict and differ and all((d_a + i) in {a for _, a in DIFF_SEEN} for d_a, d_w in differ for i in d_w):
                # (21/12, A131: stopped at 2223 on the float words given since 1303, the run's own known differences)
                # words all given before in this run: not a new difference, given again
                strict = False
            if strict and differ:
                # (21/12, 0-cause-auto-4c0b90-1290: stopped at 1169 on the load words of 1168, twice, the checkpoint
                # dropped for it) a difference made only of a load's words: not a stop either
                isp2_ = lambda w: 0x100000 <= w < 0x2000000 and not w & 3
                if all((d_a + i) in LOADED_WORDS or (lambda u, v: (u == 0 and isp2_(v)) or (v == 0 and isp2_(u)))(
                        int.from_bytes(mine[d_a][i:i + 4], 'little'),
                        int.from_bytes(checks[1].get(port_frame, {}).get(d_a, b'\0' * (i + 4))[i:i + 4], 'little'))
                       for d_a, d_w in differ for i in d_w):
                    strict = False
            if strict and differ:
                # (21/12, 0-cause-then-4d9948-1303: the strict pass stopped at 1291 on the intro's camera word, PCSX2 2
                # frames behind, a timing the plain pass waited for) a difference whose words are all the port's of a
                # frame up to 3 before or after: a timing, given and the run goes on, not a stop
                theirs_ = checks[1]
                for step_ in (-1, 1, -2, 2, -3, 3):
                    other_ = theirs_.get(port_frame + step_, {})
                    if all(d_a in other_ and not same_but_float_bits(mine[d_a][i:i + 4], other_[d_a][i:i + 4])
                           for d_a, d_w in differ for i in d_w):
                        strict = False
                        break
            if phase_seen.get('at') == port_frame and phase_seen.get('held_at') != port_frame:
                # (22/12, A145/A147 partie3 1292: the intro's phase changed on one side, 78 words of the port's given
                # to PCSX2 at that very frame, its phase machine then half the port's: at 1294 it waited 900 frames for
                # a phase it never reached; the plain pass A141 found PCSX2 2 frames ahead and waited) at the frame a
                # phase changes on one side, nothing given: compared again at the next frames, where PCSX2 is lined up
                # (ahead or behind) or the difference is given as before
                phase_seen['held_at'] = port_frame
                lines.append(f'after the port\'s frame {port_frame}: a phase change on one side: '
                             f'{sum(len(w) for _, w in differ)} word(s) apart not given at its frame, compared again '
                             f'at the next')
                return 0
            if (getattr(args, 'keep_going', True) and (not strict or near_phase)
                    and kept['count'] < KEEP_GOING_MAX):
                kept['count'] += 1
                for d_address, d_words in differ:
                    for i in d_words:
                        DIFF_SEEN.add((port_frame, d_address + i))
                        # (21/12, A103: the word given before PCSX2's next dump, its memory there the port's value: the
                        # trace found it "not apart") PCSX2's own value kept, put back in that dump by the trace
                        GIVEN_PCSX2[(port_frame + 1, d_address + i)] = bytes(mine[d_address][i:i + 4])
                isptr_ = lambda w: 0x100000 <= w < 0x2000000 and not w & 3
                load_only = bool(differ) and all(
                    (d_a + i) in LOADED_WORDS or (lambda u, v: (u == 0 and isptr_(v)) or (v == 0 and isptr_(u)))(
                        int.from_bytes(mine[d_a][i:i + 4], 'little'), int.from_bytes(checks[1][port_frame][d_a][i:i + 4], 'little'))
                    for d_a, d_w in differ for i in d_w)
                if load_only and not near_phase and not any(0 <= port_frame - pf <= 120 for pf in (args._press_frames or [])):
                    # (21/12, Harry: the exceptions watched) a load's timing far from any press or phase change (where
                    # loads happen): not one, said
                    lines.append(f'CHECK: after the port\'s frame {port_frame}: a difference made of load words, far from '
                                 f'any press or phase change: not a load\'s timing, to look at')
                    load_only = False
                if load_only:
                    # (21/12, A114: 0x4ba418 0 in PCSX2, 0x1293000 in the port at 1168, the port's load done sooner, traced
                    # first) a pointer set on one side only: a load's timing, said, not a cause to trace first
                    lines.append(f'after the port\'s frame {port_frame}: the words apart are each a pointer on one side '
                                 f'and 0 on the other (a load done sooner in one): a load\'s timing, not traced first')
                if differ and not near_phase and not load_only:  # (20/12, A020) the run's differences given: the first, for the cause
                    GIVEN_DIFFS.append((port_frame, differ[0][0] + differ[0][1][0]))
                theirs_all = checks[1][port_frame]
                total = 0
                for d_address, d_words in differ:
                    for i in d_words:
                        pine.write32(d_address + i, int.from_bytes(theirs_all[d_address][i:i + 4], 'little'))
                        total += 1
                for a in list(noted):  # the noted words given too: the port's values from here on
                    for b, data in theirs_all.items():
                        if b <= a < b + len(data):
                            pine.write32(a, int.from_bytes(data[a - b:a - b + 4], 'little'))
                    del noted[a]
                kept['frames'].append(port_frame)
                r_at0 = getattr(args, '_resumed_at', None)
                isp3_ = lambda w: 0x100000 <= w < 0x2000000 and not w & 3
                load_words_ = all((d_a + i) in LOADED_WORDS or (lambda u, v: (u == 0 and isp3_(v)) or (v == 0 and isp3_(u)))(
                    int.from_bytes(mine[d_a][i:i + 4], 'little'),
                    int.from_bytes(checks[1].get(port_frame, {}).get(d_a, b'\0' * (i + 4))[i:i + 4], 'little'))
                    for d_a, d_w in differ for i in d_w)
                if (r_at0 is not None and 0 <= port_frame - r_at0 <= 5 and not load_words_
                        and int(os.environ.get('BENCH_CP_RETRY', '0')) < 3):
                    # (21/12, A096-A100: resumed at 1514, words apart at once where the run played through had none)
                    raise BadResume(r_at0)
                # the values on both sides (16/12, test 606: the same words apart every frame, each time given)
                values = ' '.join(f'0x{d_address + i:x} {mine[d_address][i:i + 4][::-1].hex()}/'
                                  f'{theirs_all[d_address][i:i + 4][::-1].hex()}'
                                  for d_address, d_words in differ for i in d_words[:6])
                # (17/12, tests 755 and 756: PCSX2's values were the port's of the frame before, the next frame the
                # same on both sides) the words apart that are the port's of a frame before or after: an event's
                # timing one frame apart, told as such and counted
                timing = ''
                # (18/12, 839: a flag down one frame early in PCSX2, the next two frames apart too, the port's own frames
                # then 2 and 3 on) up to 3 frames either side
                for step, said in ((-1, 'one frame ahead'), (1, 'one frame behind'), (-2, '2 frames ahead'),
                                   (2, '2 frames behind'), (-3, '3 frames ahead'), (3, '3 frames behind')):
                    other = checks[1].get(port_frame + step, {})
                    if all(d_address in other and not same_but_float_bits(
                            mine[d_address][i:i + 4], other[d_address][i:i + 4])
                            for d_address, d_words in differ for i in d_words):
                        timing = f' [timing: PCSX2 {said} of the port, its values the port\'s of frame {port_frame + step}]'
                        kept.setdefault('timing', []).append(port_frame)
                        # (20/12, chain 3773-3736-3351-3067-2749: each step went back to a given difference that was
                        # only PCSX2 a frame or two off the port) a timing difference is not a cause to trace first
                        if GIVEN_DIFFS and GIVEN_DIFFS[-1][0] == port_frame:
                            GIVEN_DIFFS.pop()
                        break
                # (18/12, the clock check) every word apart one the port changes when its clock alone drifts: the
                # game's clock's doing (its time is the PC's in the port, the console's counted in PCSX2)
                moved = (getattr(args, '_clock_words', None) or {}).get(port_frame)
                if not timing and moved and all(i in moved.get(d_address, ()) for d_address, d_words in differ
                                                for i in d_words):
                    timing = ' [clock: the port changes these words when its clock alone drifts]'
                    kept.setdefault('clock', []).append(port_frame)
                lines.append(f'DIFFERENCE {kept["count"]} after the port\'s frame {port_frame}: {total} word(s) apart, '
                             f'block 0x{address:x}: {shown_words} -- the port\'s values given, the run goes on '
                             f'(PCSX2/the port: {values}){timing}')
                give_timers(port_frame)
                return 0
            raise Diverged(port_frame + 1, f'PCSX2\'s memory differs from the port\'s after its frame {port_frame}: '
                           f'{sum(len(w) for _, w in differ)} word(s), in the block 0x{address:x}: {shown_words}'
                           f'{" ..." if len(words) > 12 else ""}')

        def run_to(frame):
            if frame_now() < frame:
                resume()
                last, since = frame_now(), time.monotonic()
                while frame_now() < frame:
                    note_scene()
                    tick()
                    now = frame_now()
                    if now != last:
                        last, since = now, time.monotonic()
                    elif time.monotonic() - since > STUCK_SECONDS:
                        raise Stuck(f'PCSX2\'s frame counter stood still {STUCK_SECONDS} s (at {now}, for {frame})')

        def wait_ready(port_frame, k):
            """A press on a screen standing still in the port (or the first on its screen): from its frame counted in
            the screen on, running until PCSX2's picture is the port's just before it (STILL_BEFORE frames: the press's
            own effect left out), close and no longer getting closer, at most GATE_SECONDS (a picture that never
            matches, a moving background: pressed anyway). Then paused: the frame this press goes on."""
            if gates[port_frame][0] == 'light':
                from PIL import ImageStat
                wanted = LIT_SHARE * gates[port_frame][1]
                resume()
                deadline = time.monotonic() + GATE_SECONDS
                lights = []
                first_frame = frame_now()
                while time.monotonic() < deadline and frame_now() - first_frame <= GATE_FRAMES:
                    tick()
                    picture = live_picture()
                    if picture is None:
                        continue
                    lights.append(ImageStat.Stat(picture).mean[0])
                    if lights[-1] >= wanted:  # bright enough: its fade done (15/12: waiting for it to stand still too,
                        # the title screen's moving logo kept it waiting until its demo)
                        break
                else:
                    lines.append(f'press at the port\'s frame {port_frame}: PCSX2\'s picture never as bright as the '
                                 f'port\'s ({lights[-1] if lights else "none"} for {wanted:.1f}), pressed anyway')
                pause()
                return frame_now()
            reference, mask = gates[port_frame]
            history = []

            def distance(picture):
                # Its offset found on each picture (12/12: found once, on a first picture still black from a load,
                # a wrong offset kept every later picture far from the port's: waits of 20 s, the character select's
                # own timer then ran out and chose for us).
                r = pictures.FRAME_OFFSET
                return min(masked_difference(reference, picture, mask, (dx, dy))
                           for dx in range(-r, r + 1) for dy in range(-r, r + 1))

            # Already there at its frame counted in the screen (13/12: a press on a screen already lined up waited
            # anyway, the game's own timer ran on, the opponent was drawn later): its picture now (paused, one frame
            # on to have it written), and pressed at once when it is the port's.
            if state['paused']:
                before_files = set(os.listdir(shots_dir))
                if bench_ops['shot']:
                    pine.snapshot(os.path.join(shots_dir, f'screen_{time.monotonic_ns()}.png'))
                else:
                    pad.tap('GUIDE', 0.15)
                    time.sleep(0.3)
                advance()
                deadline = time.monotonic() + 5
                while time.monotonic() < deadline:
                    new = [f for f in os.listdir(shots_dir) if f not in before_files and f.endswith('.png')]
                    if new and probe.png_whole(os.path.join(shots_dir, new[0])):
                        path = os.path.join(shots_dir, new[0])
                        d = distance(pictures.frame_picture(path))
                        os.remove(path)
                        if d < GATE_MAX:
                            return frame_now()
                        history.append(d)
                        break
                    time.sleep(0.01)
            resume()
            deadline = time.monotonic() + GATE_SECONDS
            first_frame = frame_now()
            while time.monotonic() < deadline:
                if frame_now() - first_frame > GATE_FRAMES:  # (15/12: the title screen waited 648 frames, its demo
                    # started; a screen whose picture never matches must not wait that long)
                    lines.append(f'press at the port\'s frame {port_frame}: PCSX2\'s picture not the port\'s after '
                                 f'{GATE_FRAMES} frames, pressed anyway (closest {min(history) if history else "none"})')
                    break
                tick()
                picture = live_picture()
                note_scene()
                if seen and seen[-1][1] != anchors[k][1]:  # the screen went on: waiting longer would miss it
                    lines.append(f'press at the port\'s frame {port_frame}: its screen ended while waiting for its picture')
                    break
                if picture is None:
                    continue
                d = distance(picture)
                history.append(d)
                # close, and no longer getting closer (a fade-in still going: wait; a screen that moves a little,
                # its difference going up and down: good, 13/12: the VS screen came to 17 but never stood still)
                if d < GATE_MAX and len(history) >= 2 and d >= history[-2] - 1.0:
                    break
            else:
                lines.append(f'press at the port\'s frame {port_frame}: PCSX2\'s picture never the port\'s (last '
                             f'difference {history[-1] if history else "none"}, closest {min(history) if history else "none"}, '
                             f'{len(history)} pictures), pressed anyway')
            pause()
            return frame_now()

        def pad_inject(port_f):
            """padread on: the port's frame PCSX2 is about to play (its pad bytes written by advance, the frames after
            it counted on from there)."""
            pad_cur['f'] = port_f

        padtab = {'on': False, 'segment': None, 'tables': 0}

        def padtable_update(at):
            """padtable: once lined up, the stub and the call written (once), and the table kept written around the port's
            frame `at` (the entries of the match's clock values PADTABLE_WINDOW frames each way)."""
            pt = getattr(args, '_padtable', None)
            values = counters[1] if counters else None
            pr_bytes = getattr(args, '_padtable_bytes', None)
            if not pt or not values or not pr_bytes or at not in values:
                return
            call, buf, size, clock, table, stub = pt
            tick = getattr(args, '_padtick', None)
            hold = getattr(args, '_padhold', None)
            if not padtab['on'] and pine.read32(call) == 0x0C000000 | ((stub >> 2) & 0x3FFFFFF):
                # resumed from a checkpoint taken with the stub in place (16/12, test 597: written again there, its
                # kept clock and read count reset in a held clock at 1514, the pads a frame off from 1516 on): kept
                padtab['on'] = True
                lines.append(f'padtable: the stub already in place (a checkpoint\'s), kept as it is')
            if not padtab['on']:
                by_read = getattr(args, 'pad_key', 'clock') in ('read', 'logic')
                logic = getattr(args, '_padlogic', None) if getattr(args, 'pad_key', 'clock') == 'logic' else None
                stub_words = (padtable_read_stub(table, hold, logic) if by_read else
                              padtable_hold_stub(clock, hold, table) if hold is not None else
                              padtable_tick_stub(tick, table) if tick is not None else padtable_stub(clock, table))
                pine.write32(table - 32, 0xFFFF)  # no clock kept yet
                # Only player 1's read (16/12, test 586: the game reads 8 pads a frame through this call, 200 reads
                # in 25 frames; the stub answered all of them with player 1's bytes and success, 7 more pads seen
                # connected in PCSX2, 0x473524...): another buffer goes on to the game's own scePadRead
                original = pine.read32(call)
                target = (original & 0x3FFFFFF) << 2 if original >> 26 == 3 else 0x427700
                bh, bl = ((buf + 0x8000) >> 16) & 0xFFFF, buf & 0xFFFF
                # Player 1's read made too, then its buffer overwritten (16/12, tests 591-600: PCSX2's game hung at the
                # first hit of the fight, the pad's own read of player 1 left out since the table came on: its
                # library's state not moved on, the hit's vibration waited on): the stub's body without its return
                assert stub_words[-2:] == [0x03E00008, 0x24020001]
                body = []
                for w in stub_words[:-2]:
                    # the buttons and sticks only: the read's own status and mode bytes kept (16/12, test 602: no hang
                    # without the stub; with it, the port's mode byte 0x73 forced at every read, the game waiting at the
                    # first hit for its pad to answer in another mode)
                    body += [0x000B5C02, 0xA4CB0002] if w == 0xACCB0000 else [w]  # srl t3, t3, 16; sh t3, 2(a2)
                stub_words = ([0x3C080000 | bh,                      # lui t0, hi(buf)
                               0x25080000 | bl,                      # addiu t0, t0, lo(buf)
                               0x10C80003,                           # beq a2, t0, +3 (player 1's)
                               0x00000000,                           # nop
                               0x08000000 | ((target >> 2) & 0x3FFFFFF),  # j scePadRead (ra: the game's)
                               0x00000000,                           # nop
                               0x27BDFFF0,                           # addiu sp, sp, -16
                               0xAFBF0000, 0xAFA60004,               # sw ra, 0(sp); sw a2, 4(sp)
                               0x0C000000 | ((target >> 2) & 0x3FFFFFF),  # jal scePadRead (its own work done)
                               0x00000000,                           # nop
                               0x8FA60004]                           # lw a2, 4(sp)
                              + body +
                              [0x8FBF0000,                           # lw ra, 0(sp)
                               0x24020001,                           # addiu v0, zero, 1
                               0x03E00008,                           # jr ra
                               0x27BD0010])                          # addiu sp, sp, 16
                for i, w in enumerate(stub_words):
                    pine.write32(stub + 4 * i, w)
                pine.write32(call, 0x0C000000 | ((stub >> 2) & 0x3FFFFFF))
                padtab['on'] = True
                lines.append(f'padtable: from PCSX2\'s frame {frame_now()}, the pad\'s read at 0x{call:x} goes to the '
                             f'stub at 0x{stub:x}: the port\'s pad bytes by the match\'s clock (table at 0x{table:x})')
            # The frames around `at` (16/12, test 572: a table rewritten phase by phase was late at the clock's jump of
            # 1325, PCSX2 two frames ahead since 1292 read the next phase's entries before they were there): each
            # entry the port's bytes of the nearest frame with that clock value, PADTABLE_WINDOW frames each way,
            # written when it changes.
            shift = getattr(args, 'padtable_shift', PADTABLE_SHIFT)
            written = padtab.setdefault('entries', {})
            wanted = {}
            if getattr(args, 'pad_key', 'clock') in ('read', 'logic'):
                # --pad-key read: the port's frame g's pad on PCSX2's read R0 + 1 + (g - g0), R0 its reads counted when
                # the frame g0 was about to be played; anchored again after PCSX2 is played on to a phase (its reads
                # then not the port's)
                wait_mark = phase_seen.get('waited_at')
                if padtab.get('anchor') is None or padtab.get('anchor_wait') != wait_mark:
                    # (16/12, tests 622/627: the read count taken at a pause, the frame's read done or not yet: anchored
                    # a read apart from one run to the next, a stop at 1336 in one of two runs) the count corrected by
                    # the frame counter the stub kept at its last read: d = the counter now - then, its usual value c
                    # (the mode of the 25-frame samples, 0 before any)
                    r_last = pine.read32(table - (24 if getattr(args, 'pad_key', 'clock') == 'logic' else 16))
                    d = (pine.read32(hold) - pine.read32(table - 20)) & 0xFFFFFFFF if hold is not None else 0
                    seen = padtab.setdefault('d_seen', {})
                    c = max(seen, key=seen.get) if seen else 0
                    if d > 4:  # no read kept yet (a stub of a checkpoint without it), or a load: as before
                        d = c
                    fresh = (r_last + (d - c), at)
                    old_anchor = padtab.get('anchor')
                    keep = getattr(args, 'pad_anchor_keep', None)
                    # --pad-anchor-keep N (18/12, tests 772/774: after a resume, the anchor taken again at the fight's
                    # end, 3706, one read early, the post-fight press two frames early; from the boot, the old anchor's
                    # reckoning and the new one the same): when the old anchor's read for `at` is within N reads of the
                    # new one (no load, no run on its own between), the old anchor kept
                    if keep is not None and old_anchor is not None:
                        predicted = old_anchor[0] + (at - old_anchor[1])
                        if abs(predicted - fresh[0]) <= keep:
                            if padtab.get('kept_said', 0) < 20:
                                padtab['kept_said'] = padtab.get('kept_said', 0) + 1
                                lines.append(f'padtable: at the port\'s frame {at}, the anchor kept (its read '
                                             f'{predicted + 1}, a new one {fresh[0] + 1}: {predicted - fresh[0]:+d})')
                            fresh = old_anchor
                    padtab['anchor'] = fresh
                    padtab['anchor_wait'] = wait_mark
                    if padtab.get('anchors_said', 0) < 20:
                        padtab['anchors_said'] = padtab.get('anchors_said', 0) + 1
                        lines.append(f'padtable: by read, the port\'s frame {at} on PCSX2\'s read {padtab["anchor"][0] + 1} '
                                     f'(the count {r_last}, frames since its last read {d}, usually {c})')
                if getattr(args, 'pad_key', 'clock') == 'logic' and hold is not None:
                    # --pad-key logic (16/12, test 633: anchored before the stub's first read, its logic count kept 0:
                    # every pad wrong from 1169): the key k = the logic count of the game's read of the port's frame at-1
                    # - (at-1), taken from the stub's record of its last read when that read is the just-played frame's
                    # (the frame counter then usual, d == c) and the logic count one more than at the record before
                    # (not a frame its logic did not run); kept otherwise. Before any such record: the count now.
                    c_last = pine.read32(table - 24)
                    f_last = pine.read32(table - 20)
                    d_now = (pine.read32(hold) - f_last) & 0xFFFFFFFF
                    seen = padtab.setdefault('d_seen', {})
                    c_mode = max(seen, key=seen.get) if seen else 0
                    prev = padtab.get('logic_prev')
                    if prev is not None and f_last != prev[1] and c_last == prev[0] + 1 and d_now == c_mode:
                        k_new = c_last - (at - 1)
                        if padtab.get('k') != k_new:
                            if padtab.get('k_said', 0) < 20:
                                padtab['k_said'] = padtab.get('k_said', 0) + 1
                                lines.append(f'padtable: by the logic count, the port\'s frame {at - 1} read at the count '
                                             f'{c_last} (key {k_new}, was {padtab.get("k")})')
                            padtab['k'] = k_new
                    padtab['logic_prev'] = (c_last, f_last)
                    if padtab.get('k') is None:
                        padtab['k'] = pine.read32(args._padlogic) + 1 - at
                    padtab['anchor'] = (padtab['k'] - 1 + at, at)  # entry of g: k + g
                r0, g0 = padtab['anchor']
                # (22/12, B-A163: PCSX2's reads 201674044-54 got the port's bytes of 1214-1224, 63 frames before the
                # frames asked, 1277-1287: the 64-entry ring's old entries, only `at` +-3 rewritten while PCSX2 ran
                # several frames between two updates) the whole ring written ahead: each entry the frame it stands for
                # from at - PADTABLE_WINDOW on, never one 64 frames old
                for g in range(at - PADTABLE_WINDOW, at - PADTABLE_WINDOW + PADTABLE_MASK + 1):
                    data = pr_bytes.get(g + shift)
                    if data is not None:
                        wanted[(r0 + 1 + g - g0) & PADTABLE_MASK] = data
            elif tick is not None:
                # padtick: the entry of PCSX2's frame counter when it plays the port's frame g, its counter now taken
                # for `at` (PCSX2 ahead or behind: the entries moved with it at the next call)
                now = pine.read32(tick)
                for g in range(at - PADTABLE_WINDOW, at - PADTABLE_WINDOW + PADTABLE_MASK + 1):  # (22/12) the whole ring
                    data = pr_bytes.get(g + shift)
                    if data is not None:
                        wanted[(now + g - at) & PADTABLE_MASK] = data
            by_read = getattr(args, 'pad_key', 'clock') in ('read', 'logic')
            near = sorted((g for g in range(at - PADTABLE_WINDOW, at + PADTABLE_WINDOW + 1) if g in values),
                          key=lambda g: (-abs(g - at), g > at)) if tick is None and not by_read else []
            if hold is not None and not by_read:
                # padhold: a frame's bytes also for the later entries of its clock value (d up to 7), PCSX2 holding a
                # clock the port did not (its lag) reading the last frame's, as by the clock alone (test 584); a
                # later frame of the same run its own entries on; runs of the same value, the nearest to `at` kept
                best = {}
                for g in sorted(g for g in range(at - PADTABLE_WINDOW, at + PADTABLE_WINDOW + 1) if g in values):
                    data = pr_bytes.get(g + shift)
                    if data is None:
                        continue
                    d0 = (padhold_index(values, g) - values[g] * 8) & 7
                    r = g - d0
                    while r - 1 in values and values[r - 1] == values[g]:
                        r -= 1
                    e = g
                    while e + 1 in values and values[e + 1] == values[g]:
                        e += 1
                    far = 0 if r <= at <= e else min(abs(r - at), abs(e - at))
                    for d in range(d0, 8):
                        index = (values[g] * 8 + d) & PADTABLE_MASK
                        old = best.get(index)
                        if old is None or far < old[0] or (far == old[0] and g > old[1]):
                            best[index] = (far, g, data)
                wanted = {index: v[2] for index, v in best.items()}
            for g in near if hold is None or by_read else []:  # the farthest first: the nearest frame's bytes last, kept
                data = pr_bytes.get(g + shift)
                if data is not None and values[g] < 4096:
                    wanted[values[g] & 0xFFFF] = data
            changed = 0
            for index, data in wanted.items():
                if written.get(index) != data:
                    base_addr = table + index * 8
                    pine.write32(base_addr, int.from_bytes(data[0:4], 'little'))
                    pine.write32(base_addr + 4, int.from_bytes(data[4:8], 'little'))
                    written[index] = data
                    changed += 1
            counter = tick if tick is not None else hold
            if counter is not None and at % 25 == 0 and padtab.get('polls_said', 0) < 80:
                # the TAS question (16/12): does the game read the pad on every frame, while it loads too?
                padtab['polls_said'] = padtab.get('polls_said', 0) + 1
                fc, fr = pine.read32(counter), pine.read32(table - 20)
                if getattr(args, 'pad_key', 'clock') in ('read', 'logic') and 0 <= fc - fr <= 4:
                    seen = padtab.setdefault('d_seen', {})
                    seen[fc - fr] = seen.get(fc - fr, 0) + 1
                lines.append(f'padtable: at the port\'s frame {at}, PCSX2\'s frame counter {fc}, its pad '
                             f'reads {pine.read32(table - 16)} (the last at its frame {fr})')
            jump = at in values and at - 1 in values and (values[at] - values[at - 1]) & 0xFFFF != 1
            if jump and padtab['tables'] < 20:
                padtab['tables'] += 1
                lines.append(f'padtable: the match\'s clock jumps at the port\'s frame {at} ({values[at - 1]} to '
                             f'{values[at]}): the entries around it written ahead ({changed} this frame)')

        def pad_inject_start():
            """padread: the call to the pad's read made to return 1 at once (addiu v0, zero, 1), the bench's bytes
            then the game's."""
            pr = getattr(args, '_padread', None)
            if not pr or pr[4]['on']:
                return
            pine.write32(pr[0], 0x24020001)
            if pine.read32(pr[0]) != 0x24020001:
                lines.append(f'padread: the call at 0x{pr[0]:x} could not be written')
                return
            pr[4]['on'] = True
            lines.append(f'padread: from PCSX2\'s frame {frame_now()}, the pad\'s read at 0x{pr[0]:x} left out, the '
                         'port\'s pad bytes written before each frame')

        menu_stats = {'frames': 0, 'same': 0, 'shifted': {}, 'apart': 0, 'said': 0, 'last_shift': None}

        def menu_frame_check(at):
            """A0 (15/12): PCSX2 having played the port's frame `at` of a menu screen. The menus' counters
            (MENU_COUNTERS: counts since the boot, the loads' lengths make them differ) lined up at the screen's first
            frame compared here (their difference then kept); each frame after, a counter moving by one a frame in the
            port tells how many frames PCSX2's logic is off since (said when it changes); the cursor words compared
            with the port's at the frame PCSX2's logic is at (apart: said, the run goes on)."""
            ref = getattr(args, '_menu_frames', {})
            theirs = ref.get(at)
            if not theirs or not anchor_at:
                return
            k = max(anchor_at)
            counters_here = [a for a in MENU_COUNTERS if a in theirs]
            cursor_words = [a for a in sorted(theirs) if a not in MENU_COUNTERS]
            mine = {a: pine.read32(a) for a in theirs}
            menu_stats['frames'] += 1
            base = menu_stats.setdefault('base', {})
            if base.get('screen') != k:
                base.clear()
                base.update({'screen': k, 'at': at})
                base.update({a: (mine[a] - theirs[a]) & 0xFFFFFFFF for a in counters_here})
                menu_stats['last_shift'] = 0
            # the frames PCSX2's logic is off: by a counter moving one a frame in the port here
            d = 0
            for a in counters_here:
                before = ref.get(at - 1, {}).get(a)
                if before is not None and (theirs[a] - before) & 0xFFFFFFFF == 1:
                    d = ((mine[a] - theirs[a] - base[a] + 2 ** 31) & 0xFFFFFFFF) - 2 ** 31
                    break
            if abs(d) > MENU_SHIFT:
                d = 0
            if d != menu_stats['last_shift'] and menu_stats['said'] < 40:
                menu_stats['said'] += 1
                lines.append(f'A0: at the port\'s frame {at} (screen 0x{anchors[k][1]:x}), PCSX2\'s menu logic {d:+d} '
                             f'frame(s) from the port\'s since the screen\'s first compared frame ({base["at"]})')
            menu_stats['last_shift'] = d
            menu_stats['shifted'][d] = menu_stats['shifted'].get(d, 0) + 1
            other = ref.get(at + d, theirs)
            apart = [a for a in cursor_words if a in other and mine[a] != other[a]]
            if not apart:
                if menu_stats.get('last_apart'):
                    lines.append(f'A0: from the port\'s frame {at} (screen 0x{anchors[k][1]:x}), cursor words the same again')
                menu_stats['last_apart'] = None
                menu_stats['same'] += 1
                return
            menu_stats['apart'] += 1
            per = menu_stats.setdefault('per_screen', {})
            per[k] = per.get(k, 0) + 1
            # said when what is apart changes (a run of frames with the same difference: one line, its length at the end)
            what = tuple((a, mine[a], other[a]) for a in apart)
            if what != menu_stats.get('last_apart') and menu_stats['said'] < 60:
                menu_stats['said'] += 1
                lines.append(f'A0: from the port\'s frame {at} (screen 0x{anchors[k][1]:x}, the port\'s {at + d}), cursor '
                             'words apart: ' + ', '.join(f'0x{a:x} PCSX2 {mine[a]} port {other[a]}' for a in apart[:6]))
            menu_stats['last_apart'] = what
            return

        def cursor_values(words):
            """A menu's words in PCSX2: at their address, or (pointer, offset): through a pointer of the game's."""
            return [pine.read32(a) if isinstance(a, int) else pine.read32((pine.read32(a[0]) + a[1]) & 0x1FFFFFC)
                    for a in words]

        cursor_start = {}  # direction's frame -> PCSX2's values of its words when it was pressed

        def took(check, start, values):
            """The direction taken: any of its words moved by what it moved in the port (12/12: asking for most of
            them pressed taken directions again, the menu went too far: some of these words are only the port's)."""
            return any((v1 - v0) & 0xFFFFFFFF == d & 0xFFFFFFFF for v0, v1, d in zip(start, values, check['delta']))

        def wait_settled(press_frame, words):
            """Before a menu's first direction: PCSX2 running until the menu's words stand still for SETTLED_FRAMES
            frames (12/12: the first direction on the character select fell while they were still being set up, the
            cursor one place short). PCSX2's frame then (paused): the presses after it keep their spacing from it."""
            values, since = cursor_values(words), frame_now()
            resume()
            deadline = time.monotonic() + GATE_SECONDS
            waited = False
            while time.monotonic() < deadline:
                now_frame, now_values = frame_now(), cursor_values(words)
                if now_values != values:
                    values, since, waited = now_values, now_frame, True
                elif now_frame - since >= SETTLED_FRAMES:
                    break
                tick(0.005)
            else:
                lines.append(f'direction at the port\'s frame {press_frame}: PCSX2\'s menu never stood still')
            pause()
            at = frame_now()
            if waited:
                lines.append(f'direction at the port\'s frame {press_frame}: PCSX2\'s menu settled at its frame {at}')
            return at

        def check_cursor(press_frame, check, port_frame):
            """After a direction on a menu: did PCSX2 take it (its menu words moved as the port's did)? If not (it fell
            where the game did not take it: a screen still loading), pressed again, PCSX2 running, until it is taken
            (CURSOR_TRIES). None when it was taken the first time, else PCSX2's frame after it (paused)."""
            start = cursor_start.get(press_frame)
            if start is None:
                return None
            words = check['words']
            values = cursor_values(words)
            if took(check, start, values):
                return None
            if values != start:  # moved, but not as in the port: not pressed again (it could go too far)
                lines.append(f'direction at the port\'s frame {press_frame}: PCSX2\'s menu words moved otherwise')
                return None
            if press_frame in gates:  # it waited for PCSX2's picture: made on time; not pressed again (15/12: the
                # character select's words never moved as the port's, each RIGHT pressed 8 times more, the cursor ran
                # to Voldo while the port went to Siegfried)
                lines.append(f'direction at the port\'s frame {press_frame}: PCSX2\'s menu words not moved as the '
                             f'port\'s (not pressed again: it waited for its picture)')
                return None
            for tries in range(1, CURSOR_TRIES + 1):
                button, hold = check['button'], check['held']
                held.add(button)
                apply_directions()
                run_to(frame_now() + hold)
                held.discard(button)
                apply_directions()
                run_to(frame_now() + CURSOR_AFTER + 4)
                pause()
                values = cursor_values(words)
                if took(check, start, values):
                    lines.append(f'direction at the port\'s frame {press_frame}: {button} not taken, pressed again '
                                 f'{tries} time(s)')
                    return frame_now()
                if any(v != s0 for v, s0 in zip(values, start)) and not took(check, start, values):
                    moved = [(v - s0) & 0xFFFFFFFF for v, s0 in zip(values, start)]
                    if any(m == (2 * d) & 0xFFFFFFFF for m, d in zip(moved, check['delta'])):
                        lines.append(f'direction at the port\'s frame {press_frame}: {button} taken twice')
                        return frame_now()
            lines.append(f'direction at the port\'s frame {press_frame}: {button} never taken by PCSX2')
            return None

        moment_n = 0
        skip_checked = False
        counted = {'ok': 0, 'moved': 0, 'unsure': 0}
        far_since = {'at': None}
        lagged = {'frames': 0, 'times': 0}
        menu_seen = {'ground': None, 'listed': set()}
        noted = {}  # word address -> (PCSX2's, the port's) when noted
        phase_seen = {'at': None}
        kept = {'count': 0, 'frames': []}
        pad_seen = {'said': 0, 'last': None}
        spacing = {'port': None, 'pcsx2': 0, 'held': 0, 'said': 0}  # the last pad change's frames, both sides  # the port's frame a phase word was last seen apart
        fields_given = {'times': 0}
        press_state = None
        pad_late = {'on': False}
        script_held = set()  # the buttons down by the port's script (held: by what PCSX2 is given)
        late_moment, skipped_late = None, set()  # --press-until-taken: a press PCSX2 is past, not made
        last_down = None  # the last press of a lined-up match ({'port', 'buttons', 'tries'}): --press-until-taken
        saving = {'on': True}
        timers_given = {'frames': 0}
        follow_until = -1
        followed = {'frames': 0}
        # C1: checkpoints. PCSX2's state saved (its savestate and the replay's own state) at each new screen and every
        # CHECKPOINT_EVERY frames in a match, kept in runs/<game>/checkpoints/<record>/ under the port's program and the
        # options; --resume-at F starts from the last one at or before the port's frame F instead of the boot.
        # Checkpoints kept across the bench's changes (15/12), each run's checked: a run's checkpoints at or after its
        # divergence dropped (test 515 resumed from one written by a run past its divergence, its selection gone
        # elsewhere), and a resumed run diverging before the last whole run did makes the next run a whole one.
        # CP_VERSION in the key: raised by hand to drop them all.
        # --cp-any-port-env (16/12): the port's settings (--port-env) out of the key, PCSX2's checkpoints shared by
        # runs that only change the port (an option of the port's set beside another, from the same savestate)
        _argv = list(sys.argv[2:])
        if '--cp-any-port-env' in _argv:
            _kept = []
            _skip = False
            for _a in _argv:
                if _skip:
                    _skip = False
                    continue
                if _a == '--port-env':
                    _skip = True
                    continue
                if _a.startswith('--port-env='):
                    continue
                _kept.append(_a)
            _argv = _kept
        # (17/12, tests 675-682: --trace-fn's value, not a number, kept in the key: every trace a run from the boot,
        # its difference at 1626 for 1624) the values of the options left out are left out with them
        _vals = ('--chain-origin', '--without-timer', '--auto-base-diffs', '--trace', '--trace-fn', '--cause', '--cause-window', '--cause-depth', '--why-word', '--freerun', '--fast', '--dumps', '--state-dumps', '--resume-at', '--until',
                 '--pad-anchor-keep', '--advance-press', '--clock-drift', '--pcsx2-watch', '--pcsx2-watch-read', '--pcsx2-trace', '--cause-twin', '--pcsx2-version', '--auto-check', '--store-regs', '--cause-reg', '--cause-writer', '--spr-writes', '--spr-value', '--cause-when')
        _argv = [a for i, a in enumerate(_argv) if not (i > 0 and _argv[i - 1] in _vals)]
        cp_key = hashlib.sha1(json.dumps([port_build_stamp(game), CP_VERSION, sorted(
            a for a in _argv if not a.startswith(('--chain-origin', '--without-timer', '--auto-base-diffs', '--resume-at', '--store-regs', '--cause-reg', '--cause-writer', '--spr-writes', '--spr-value', '--cause-when', '--dumps', '--no-cache', '--state-dumps',
                                                          '--visible', '--auto-resume', '--full', '--padread-shift', '--padread', '--padtable-shift', '--no-sync-test', '--no-why', '--why-word', '--cause', '--trace', '--until', '--freerun', '--freerun-advance', '--fast', '--no-mtvu', '--shot-paused', '--pad-anchor-keep', '--advance-wait-pause', '--advance-fixed-wait', '--advance-press', '--no-vsync', '--no-limiter', '--clock-check', '--clock-drift', '--cp-any-port-env', '--no-keep-going', '--no-phasestate', '--no-padtable', '--no-undo-overshoot', '--phase-first', '--serial-port', '--bench-pcsx2', '--bench-hotkeys', '--bench-vpad', '--pcsx2-watch', '--pcsx2-watch-read', '--port-full', '--bench-snapshot', '--bench-no-lockstep', '--bench-hotkey-shots', '--pcsx2-trace', '--cause-twin', '--events', '--pcsx2-version', '--auto-check', '--auto-timer', '--auto-bisect', )) and not a.replace(',', '').lstrip('-').isdigit())
        ]).encode()).hexdigest()[:12]
        # one folder per key (15/12: a run with other options wrote its checkpoints over these, a resume found none)
        cp_dir = os.path.join(game['runs'], 'checkpoints', args.name, cp_key)
        cp_last = {'k': None, 'frame': -10 ** 9}
        cp_written = []  # this run's checkpoints (the port's frames)
        cp_clean = set()  # (21/12) those saved in place: no place lost, no difference given in the 30 frames before

        def cp_state():
            return {'anchor_at': anchor_at, 'draw_ref': draw_ref, 'logic': logic, 'cursor_start': cursor_start,
                    'pressed_at': pressed_at, 'held': held, 'script_held': script_held, 'noted': noted,
                    'lagged': lagged, 'counted': counted, 'menu_seen': menu_seen, 'pad_late': pad_late,
                    'followed': followed, 'timers_given': timers_given, 'fields_given': fields_given, 'seen': seen,
                    'state': state, 'phase_seen': phase_seen,
                    # (21/12, A096/A097: a resume at 1514 had the pads apart at once, 0x4ba020 and the game's pad
                    # history; test 597 already: the stub's clock and read count reset at 1514) the pad table's own
                    # state saved too: its anchor, the wait it was anchored for, the entries written
                    'padtab': padtab,
                    # (26/12, A497 beside A496: resumed at 1337, its release made at PCSX2 1536 for 1534; the spacing
                    # from the last pad moment and the press's frames were not saved) the pad moments' state saved too
                    'last_moment': last_moment, 'press_frames': press_frames, 'picture_lag': picture_lag}

        def checkpoint(n, port_frame, k, gate_ref, follow_until, last_down, skip_checked):
            if GIVEN_DIFFS:
                # (21/12, 0-cause-auto-4ba010-1885: resumed at 1809 from a pass that had given the port's values from
                # 1530 on, apart at once) after a difference given from the port, PCSX2's state is no longer its own
                # run's: no checkpoint
                return
            if phase_seen.get('taint') is not None:  # (20/12, A019) after a long wait for a phase: none kept
                # (21/12, Harry: the whole fight then had no checkpoint, every step of a tracing replayed hundreds of
                # frames) kept again once the run is in place: no place lost, no difference given in the last 30
                # frames; the phase's own state saved with it (phase_seen, the A019 resume out of step without it)
                # (21/12, A096: resumed from the checkpoint at 1514, saved after the wait, 27 words apart at once,
                # where the same run played through had none) still none after a long wait: a resume from there is
                # not the same run (something of the wait not in the saved state)
                return
            pause()
            f_before = frame_now()
            if not save_state():
                lines.append(f'checkpoint at the port\'s frame {port_frame}: PCSX2\'s state not saved')
                return
            # (19/12, 932: after the save at 4600, the next advance played two frames, 4602 for 4601: the camera's
            # double buffer then on the other field) the state just saved loaded again: nothing pending after it
            f_after = frame_now()
            if f_after != f_before:
                # (19/12, 932/942: the checkpoint at 3647 written with PCSX2 at 4600, PCSX2 at 4602 after it, past the
                # next press; a resume from it 2 frames off, the camera's double buffer then on the other field from
                # 3649 on, the CPU's AI after it in partie4) a state saved while PCSX2 moved: not kept
                lines.append(f'checkpoint at the port\'s frame {port_frame}: PCSX2 moved while saving ({f_before} to '
                             f'{f_after}): not kept')
                print(lines[-1], flush=True)
                return
            newest = max((f for f in os.listdir(states_dir) if f.endswith('.p2s')),
                         key=lambda f: os.path.getmtime(os.path.join(states_dir, f)))
            # (27/12, A562/A563: the full run and the run resumed from its checkpoint at 18222, the same memory at the
            # load, 85 words apart one frame later (the game's own time readings, the sound's state), the pads the same:
            # a load clears PCSX2's recompiled code and works its counters out again, the run that saved went on with
            # its own) the state just saved loaded again in the run that saved it: it goes on as a resumed run does
            if bench_ops['advance'] and not getattr(args, 'bench_hotkeys', False):
                try:
                    pine.load_state_file(os.path.join(states_dir, newest))
                except RuntimeError:
                    lines.append(f'checkpoint at the port\'s frame {port_frame}: PCSX2\'s state not loaded again: '
                                 'not kept')
                    print(lines[-1], flush=True)
                    return
                if frame_now() != f_before:
                    raise SystemExit(f'checkpoint at the port\'s frame {port_frame}: PCSX2 at {frame_now()} after '
                                     f'loading again its state of {f_before}')
            os.makedirs(cp_dir, exist_ok=True)
            shutil.copy2(os.path.join(states_dir, newest), os.path.join(cp_dir, f'{port_frame}.p2s'))
            with open(os.path.join(cp_dir, f'{port_frame}.ram'), 'wb') as fh:  # checked against at a resume
                fh.write(pine.read_block(0, 32 * 1024 * 1024))
            with open(os.path.join(cp_dir, f'{port_frame}.pickle'), 'wb') as fh:
                pickle.dump({'key': cp_key, 'n': n, 'frame': frame_now(), 'slot': newest, 'gate_ref': gate_ref,
                             'follow_until': follow_until, 'last_down': last_down, 'skip_checked': skip_checked,
                             'lined': getattr(args, '_lined', None),
                             'lined_pcsx2': getattr(args, '_lined_pcsx2', None), 'vars': cp_state(),
                             'pad_anchor': padtab.get('anchor')}, fh)
            cp_last['k'], cp_last['frame'] = k, port_frame
            cp_last['pcsx2'] = f_before  # (19/12, 974) the state just saved, loaded again if PCSX2 then plays past a press
            cp_written.append(port_frame)
            if getattr(args, '_lost_place', None) is None and not (kept['frames'] and
                                                                   port_frame - kept['frames'][-1] < 30):
                cp_clean.add(port_frame)
            lines.append(f'checkpoint at the port\'s frame {port_frame} (PCSX2 frame {frame_now()}): {cp_dir}')

        resume_n, gate_ref = 0, None
        fast_fn, fast_skip = None, -1  # (18/12, C6) the fast mode, run again inside the detailed loop
        # C1 bis, --auto-resume: from the last checkpoint before the last run's first divergence (or its last one), a
        # whole run from the boot once in FULL_EVERY runs (the checkpoints checked against a fresh run).
        auto_path = os.path.join(cp_dir, 'auto.json')
        auto = {'diverged': None, 'since_full': FULL_EVERY}
        if getattr(args, 'auto_resume', False):
            try:
                with open(auto_path) as fh:
                    auto.update(json.load(fh))
            except (OSError, ValueError):
                pass
            if getattr(args, 'resume_at', None) is None and auto['since_full'] < FULL_EVERY - 1 \
                    and not getattr(args, 'full', False):
                args.resume_at = (auto['diverged'] - 1) if auto['diverged'] else 10 ** 9
                if getattr(args, 'until', None):
                    # (19/12, 944: --until 2100 resumed at 8843, nothing compared) a resume before --until's frame
                    args.resume_at = min(args.resume_at, max(0, int(args.until) - 200))
                lines.append(f'--auto-resume: from the last checkpoint before the port\'s frame {args.resume_at + 1} '
                             f'(run {auto["since_full"] + 2} of {FULL_EVERY} since a whole one)')
            elif getattr(args, 'resume_at', None) is None:
                lines.append(f'--auto-resume: a whole run from the boot (one in {FULL_EVERY})')
        args._auto = (auto_path, auto)
        if getattr(args, 'resume_at', None) is not None:
            found = sorted(int(f[:-7]) for f in (os.listdir(cp_dir) if os.path.isdir(cp_dir) else [])
                           if f.endswith('.pickle') and int(f[:-7]) <= args.resume_at)
            chosen = None
            for f in reversed(found):
                with open(os.path.join(cp_dir, f'{f}.pickle'), 'rb') as fh:
                    cp = pickle.load(fh)
                if cp['key'] == cp_key:
                    # (21/12) those saved after a long phase wait (A086-A096, a resume from them out of step) never used
                    if (cp.get('vars') or {}).get('phase_seen', {}).get('taint') is not None:
                        continue
                    chosen = (f, cp)
                    break
            p_at = getattr(args, '_port_plan_at', None)
            if p_at is not None and (chosen is None or int(chosen[0]) <= p_at):
                # (20/12, A010-A012: PCSX2 from the boot, the port's passes from its state at 3500: no pictures nor
                # memories of the menus for PCSX2 to follow, stuck at the character select) the test made again with
                # the port's passes whole
                print(f'  (PCSX2 has no checkpoint past the port\'s state at {p_at}: the test made again with the '
                      f'port\'s passes whole, --port-full)', flush=True)
                try:
                    pcsx2.terminate()
                except Exception:
                    pass
                if probe.APPIMAGE == probe.BENCH_APPIMAGE:
                    end_bench_pcsx2()
                os.execv(sys.executable, [sys.executable] + sys.argv + ['--port-full'])
            if chosen is None:
                lines.append(f'--resume-at {args.resume_at}: no checkpoint of these options at or before it: from the boot')
            else:
                f, cp = chosen
                # PCSX2 well into the game before its state is loaded: the game's serial known, its own settings (the
                # game database's fixes) and patches on (15/12: loaded at the 30th frame, before the game started, the
                # resumed runs parted from the full ones and from each other, the memory the same at the load)
                run_to(min(max(frame_now(), 400), cp['frame'] - 1))
                pause()
                shutil.copy2(os.path.join(cp_dir, f'{f}.p2s'), os.path.join(states_dir, cp['slot']))
                if not load_state(cp['frame']):
                    raise SystemExit(f'--resume-at: PCSX2\'s state of the port\'s frame {f} not loaded')
                for name, value in cp['vars'].items():
                    target_obj = cp_state()[name]
                    if isinstance(target_obj, dict):
                        target_obj.clear()
                        target_obj.update(value)
                    elif isinstance(target_obj, set):
                        target_obj.clear()
                        target_obj |= value
                    elif isinstance(target_obj, list):
                        target_obj[:] = value
                state['paused'] = True
                def _bad_resume(bad):
                    # (22/12, step 4) a checkpoint found wrong at its load: dropped, the test made again (the resume is
                    # before the run's try: the same as its BadResume handler)
                    for ext in ('p2s', 'ram', 'pickle'):
                        try:
                            os.remove(os.path.join(cp_dir, f'{bad}.{ext}'))
                        except OSError:
                            pass
                    print(f'  (the checkpoint at {bad} wrong at its load: dropped, the test made again from an '
                          'earlier one)', flush=True)
                    try:
                        pcsx2.terminate()
                    except Exception:
                        pass
                    if probe.APPIMAGE == probe.BENCH_APPIMAGE:
                        end_bench_pcsx2()
                    os.environ['BENCH_CP_RETRY'] = str(int(os.environ.get('BENCH_CP_RETRY', '0')) + 1)
                    os.execv(sys.executable, [sys.executable] + sys.argv)
                saved_ram = os.path.join(cp_dir, f'{f}.ram')
                if os.path.isfile(saved_ram):  # PCSX2 loaded as it was saved: its memory the same, word for word
                    now_ram = pine.read_block(0, 32 * 1024 * 1024)
                    with open(saved_ram, 'rb') as fh:
                        then_ram = fh.read()
                    import numpy as np
                    apart = [int(i) * 4 for i in np.flatnonzero(np.frombuffer(now_ram, '<u4') != np.frombuffer(then_ram, '<u4'))]
                    lines.append(f'resume: PCSX2\'s memory after the load {len(apart)} word(s) apart from the saved one'
                                 + (': ' + ', '.join(f'0x{i:x} {int.from_bytes(now_ram[i:i + 4], "little"):08x} was '
                                                      f'{int.from_bytes(then_ram[i:i + 4], "little"):08x}'
                                                      for i in apart[:24]) if apart else ''))
                    print(lines[-1], flush=True)
                    if apart and int(os.environ.get('BENCH_CP_RETRY', '0')) < 3:
                        # (22/12, step 4) PCSX2 not as it was saved: the load failed, the checkpoint not used
                        _bad_resume(int(f))
                # (22/12, step 4) the game's phase words (state.txt "phase") at the resume the port's at that frame: a
                # checkpoint saved in another phase than the port's is not used
                if PHASES and checks and checks[1].get(int(f)) and int(os.environ.get('BENCH_CP_RETRY', '0')) < 3:
                    for p_address, p_size in PHASES:
                        for address, data in checks[1][int(f)].items():
                            if address <= p_address < address + len(data):
                                have = b''.join(pine.read32(p_address + i).to_bytes(4, 'little')
                                                for i in range(0, p_size, 4))
                                if have != data[p_address - address:p_address - address + p_size]:
                                    lines.append(f'resume: the phase word 0x{p_address:x} at the checkpoint of {f} '
                                                 f'not the port\'s: the checkpoint not used')
                                    _bad_resume(int(f))
                resume_n, gate_ref = cp['n'], cp['gate_ref']
                # (19/12, 922: --cause's window frames 3690-3705 never dumped: the checkpoint's n an index in its own
                # run's list of moments, this run's list longer by the dumps) the index found again by the frame
                if not (0 <= resume_n < len(order) and order[resume_n] == int(f)):
                    resume_n = next((i for i, g in enumerate(order) if g >= int(f)), len(order))
                follow_until, last_down, skip_checked = cp['follow_until'], cp['last_down'], cp['skip_checked']
                args._lined = cp['lined']
                args._lined_pcsx2 = cp.get('lined_pcsx2')
                # the read key's anchor kept (16/12, test 610: anchored again at the resume, PCSX2's pads 3 frames
                # early, a stop at 3352): the stub's read count is in the checkpoint's memory, the anchor with it
                if cp.get('pad_anchor'):
                    padtab['anchor'] = tuple(cp['pad_anchor'])
                    padtab['anchor_wait'] = phase_seen.get('waited_at')
                args._resumed_at = f
                for b in held:
                    if b not in DIRECTIONS:
                        pad.set(b, True)
                apply_directions()
                cp_last['k'], cp_last['frame'] = locate(anchors, f)[0], f
                lines.append(f'resumed from the checkpoint at the port\'s frame {f} (PCSX2 frame {cp["frame"]})')
                print(lines[-1], flush=True)
                try:  # (18/12) a folder resumed from counts as new for prune_runs
                    os.utime(cp_dir)
                except OSError:
                    pass
                if getattr(args, 'freerun', 0):
                    # --freerun N (17/12, test 727: from the port's 1572 PCSX2's game read the pad twice a frame then
                    # not at all, its frame counter +2 then +0, paused and advanced frame by frame): PCSX2 let run on
                    # its own from the checkpoint, its frame counter and the stub's read count noted at each change,
                    # nothing compared; the pads of the table as they are (the reads' count only matters)
                    pt = getattr(args, '_padtable', None)
                    table = pt[4] if pt else None
                    log, last = [], None
                    start_frame = pine.read32(frame_word)
                    t0 = time.monotonic()
                    if getattr(args, 'freerun_advance', False):
                        # --freerun-advance: the same frames by PCSX2's frame advance alone, nothing written or
                        # read between (17/12: is the frame advance itself what makes the pairs?)
                        for _ in range(args.freerun):
                            control.tap('CIRCLE', 0.05)
                            time.sleep(0.05)
                            fw = pine.read32(frame_word)
                            rc = pine.read32(table - 16) if table else 0
                            log.append((round(time.monotonic() - t0, 4), fw, rc))
                    else:
                        args.free_run = True  # (24/12) --freerun: PCSX2 let run on its own, as asked
                        resume()
                    while not getattr(args, 'freerun_advance', False) and time.monotonic() - t0 < 120:
                        fw = pine.read32(frame_word)
                        rc = pine.read32(table - 16) if table else 0
                        if (fw, rc) != last:
                            log.append((round(time.monotonic() - t0, 4), fw, rc))
                            last = (fw, rc)
                        if fw - start_frame >= args.freerun:
                            break
                    if not getattr(args, 'freerun_advance', False):
                        pause()
                    steps = [(b[1] - a[1], b[2] - a[2]) for a, b in zip(log, log[1:])]
                    pairs = sum(1 for df, dr in steps if df == 2)
                    lines.append(f'FREERUN: PCSX2 {"by frame advances" if getattr(args, "freerun_advance", False) else "on its own"} '
                                 f'from its frame {start_frame}, {len(log)} changes seen; frame counter steps of 2: '
                                 f'{pairs}, of 1: {sum(1 for df, dr in steps if df == 1)}; read steps of 2: '
                                 f'{sum(1 for df, dr in steps if dr == 2)}, of 0: {sum(1 for df, dr in steps if dr == 0)}')
                    lines += [f'  {t:.4f} s: frame {fw}, reads {rc}' for t, fw, rc in log[:400]]
                    print('\n'.join(lines[-min(len(log), 400) - 1:]), flush=True)
                    resume_n = len(order)  # nothing compared after it
                elif getattr(args, 'fast', 0):
                    # --fast N (18/12, C6, the fast mode): PCSX2 let run on its own from the checkpoint (728: its frames
                    # then one by one, none in pairs), paused every N of its frames; its memory then compared with the
                    # port's at the frame it has reached and the 6 either side (memory_state: the check blocks, a
                    # float's last bits left out). The pads: the table entries of the next N frames written at each
                    # pause (padtable_update, the match's clock as key). Nothing given (random state, timers): a check
                    # apart is told, the detailed mode tells why. N under 57 (the table's 64 entries).
                    def fast_run(f):
                        if counters and counters[0]:
                            # (19/12, 890: from the checkpoint at 1582, PCSX2's clock 90, the port's 91: the frame
                            # counted from one too far) the start taken by PCSX2's clock, as at a return
                            ca0 = counters[0][0]
                            c0 = (pine.read32(ca0 & ~3) >> (8 * (ca0 & 3))) & 0xFFFF
                            if counters[1].get(f) != c0:
                                near0 = [g for g in range(f - 6, f + 7) if counters[1].get(g) == c0]
                                if near0:
                                    g0 = min(near0, key=lambda g: abs(g - f))
                                    lines.append(f'FAST: start at the port\'s frame {g0}, not {f} (PCSX2\'s clock {c0})')
                                    f = g0
                        step = max(1, min(int(args.fast), 40))  # (18/12, 866: entries written step + 16 ahead, the table's 64)
                        end_port = getattr(args, 'until', 0) or order[-1]
                        start_fw = pine.read32(frame_word)
                        checks_done, same_at, fast_lag, apart = 0, 0, {}, []
                        t_fast = time.monotonic()
                        at_port = f
                        # --fast-handover (18/12, 869/871: the fast mode apart at 2580, the detailed mode gives the random
                        # state at the phase change of 2588): the fast mode stopped before the port's next phase change,
                        # the detailed mode going on from there
                        handover = getattr(args, 'fast_handover', False)
                        # (18/12, 879: the clock's jumps back taken as phase changes cut good fast runs, the clock
                        # wrapping within a round) the phase changes only
                        phases_next = sorted(p for p in (getattr(args, '_phase_ram', None) or {}) if p > f)
                        handed = None
                        while at_port < end_port:
                            if handover:
                                p_next = next((p for p in phases_next if p > at_port), None)
                                if p_next is not None and at_port + step + 12 >= p_next:
                                    handed = at_port
                                    lines.append(f'FAST: handed over to the detailed mode at the port\'s frame {at_port} '
                                                 f'(its phase change at {p_next})')
                                    print(lines[-1], flush=True)
                                    break
                            pad_note = 'no padtable'
                            if getattr(args, '_padtable', None):
                                before_w = len(padtab.get('entries', {}))
                                pad_note = ''
                                for g in range(at_port, at_port + step + 16, 3):  # (18/12, 866: the pause ~7 late, its frames' pads stale)
                                    try:
                                        padtable_update(g)
                                    except Exception as e:
                                        pad_note = f'padtable_update({g}) failed: {e!r}'[:200]
                                        break
                                pad_note = pad_note or (f'pads on {padtab.get("on")}, entries {before_w} -> '
                                                        f'{len(padtab.get("entries", {}))}')
                            if checks_done < 6:  # (18/12, 853) the first pauses described
                                vals = counters[1] if counters else {}
                                ca = counters[0][0] if counters and counters[0] else None
                                clock_now = (pine.read32(ca & ~3) >> (8 * (ca & 3))) & 0xFFFF if ca is not None else None
                                lines.append(f'FAST: pause {checks_done}: the port\'s frame {at_port}, PCSX2\'s clock '
                                             f'{clock_now}, the port\'s {vals.get(at_port)}; {pad_note}')
                            target = pine.read32(frame_word) + step
                            resume()
                            limit = time.monotonic() + 30
                            while pine.read32(frame_word) < target and time.monotonic() < limit:
                                tick(0.001)
                            pause()
                            time.sleep(0.03)
                            if getattr(args, 'fast_settle', False):
                                # (18/12, 863: the match's clock the same, the other counters a unit behind: the pause
                                # lands within a frame) one frame advance after it, PCSX2 then paused at a frame's end
                                advance()
                            fw = pine.read32(frame_word)
                            at_port = f + (fw - start_fw)
                            # (18/12, 857-862: the checks a frame off, PCSX2's counters a unit behind the frame word's
                            # reckoning) the port's frame taken by the match's clock: the nearest frame with PCSX2's value
                            if getattr(args, 'fast_by_clock', False) and counters and counters[0]:
                                ca = counters[0][0]
                                clock_now = (pine.read32(ca & ~3) >> (8 * (ca & 3))) & 0xFFFF
                                by_clock = [g for g in range(at_port - 6, at_port + 7) if counters[1].get(g) == clock_now]
                                if by_clock:
                                    at_port = min(by_clock, key=lambda g: (abs(g - at_port), g))
                            if at_port > end_port:
                                break
                            checks_done += 1
                            # (18/12, 851: every check hundreds of words apart) the timer words (state.txt "timer": the
                            # fighters' counters, PCSX2's ~957 ahead, the detailed mode gives them each frame) left out of
                            # the comparison, then given for the frames after
                            tmrs = checks[2] if len(checks) > 2 else []
                            mine_f = {address: bytearray(pine.read_block(address, size)) for address, size in checks[0]}

                            def apart_from(g):
                                theirs = checks[1].get(g)
                                if not theirs:
                                    return None
                                n = 0
                                for address, size in checks[0]:
                                    if address not in theirs:
                                        continue
                                    a1, b1 = bytearray(mine_f[address]), bytearray(theirs[address])
                                    for t_address, t_size in tmrs:
                                        lo = max(t_address, address)
                                        hi = min(t_address + t_size, address + len(b1))
                                        if lo < hi:
                                            a1[lo - address:hi - address] = b1[lo - address:hi - address]
                                    n += len(same_but_float_bits(bytes(a1), bytes(b1)))
                                return n
                            n_differ = apart_from(at_port)
                            if n_differ is None:
                                continue
                            near_same = [g for g in sorted(range(at_port - 6, at_port + 7), key=lambda x: abs(x - at_port))
                                         if apart_from(g) == 0]
                            g_same = near_same[0] if near_same else None
                            g_give = g_same if g_same is not None else at_port
                            theirs_give = checks[1].get(g_give, {})
                            if getattr(args, 'fast_give', False) and random_frames and random_frames.get(g_give):
                                # (19/12, 892: partie4's fast checks apart from 1822, the computer's input object
                                # 0x526694 first: its AI's draws from a random state the detailed mode gives at every
                                # frame, the fast mode never) the port's random state of that frame given at each pause
                                where_r = [] if checks_done <= 12 else None
                                give_random(random_frames[g_give], f'FAST: at the port\'s frame {g_give}'
                                            if checks_done <= 40 else None, where_r)
                                if where_r:
                                    lines.append(f'FAST: random words at {g_give} (PCSX2/the port): ' + ' '.join(where_r))
                                if getattr(args, 'fast_random_probe', False) and checks_done <= 12 and random_frames.get(g_give + 1):
                                    # (19/12, 897/898: the random state apart at every pause) one frame played from
                                    # the port's state: still the port's after it, or apart already (a draw that differs
                                    # within one frame)
                                    advance()
                                    pre_w = {pa: pine.read32(pa) for pa in (0x4b5c40, 0x4b5c30, 0x5fa4c4)}
                                    where_p = []
                                    give_random(random_frames[g_give + 1], None, where_p)
                                    for pa, pv in pre_w.items():
                                        pine.write32(pa, pv)  # read back below, then given again

                                    lines.append(f'FAST: one frame after {g_give}: random words apart {len(where_p)}'
                                                 + (': ' + ' '.join(where_p) if where_p else ''))
                                    # (19/12, 900: PCSX2's 0x4b5c40 at one pause the port's at the next) where in the
                                    # port's frames PCSX2's generator words are found
                                    def word_in(parts, addr):
                                        for part, data in parts:
                                            base_a = part['address'] + (pine.read32(part['pointer'])
                                                                        if part['pointer'] is not None else 0)
                                            if base_a <= addr < base_a + len(data):
                                                o = addr - base_a
                                                return data[o:o + 4]
                                        return None
                                    for probe_a in (0x4b5c40, 0x4b5c30, 0x5fa4c4):
                                        mine_w = pine.read32(probe_a).to_bytes(4, 'little')
                                        found_h = [h for h in range(g_give - 120, g_give + 121)
                                                   if random_frames.get(h) and word_in(random_frames[h], probe_a) == mine_w]
                                        lines.append(f'FAST: PCSX2\'s 0x{probe_a:x} ({mine_w[::-1].hex()}) after the '
                                                     f'port\'s frame {g_give}+1 found at the port\'s frames '
                                                     + (' '.join(str(h) for h in found_h[:8]) or 'none'))
                                    give_random(random_frames[g_give + 1], None)
                            for t_address, t_size in tmrs:
                                for address, data in theirs_give.items():
                                    if address <= t_address and t_address + t_size <= address + len(data):
                                        o = t_address - address
                                        for i in range(0, t_size - 3, 4):
                                            pine.write32(t_address + i, int.from_bytes(data[o + i:o + i + 4], 'little'))
                                        break
                            if n_differ == 0:
                                same_at += 1
                            elif g_same is not None:
                                fast_lag[g_same - at_port] = fast_lag.get(g_same - at_port, 0) + 1
                            else:
                                apart.append((at_port, n_differ))
                                if len(apart) <= 3:  # the words, for the first ones
                                    theirs = checks[1].get(at_port, {})
                                    sample = []
                                    for address, size in checks[0]:
                                        if address in theirs:
                                            for i in same_but_float_bits(bytes(mine_f[address]), theirs[address])[:6]:
                                                sample.append(f'0x{address + i:x} {bytes(mine_f[address][i:i + 4])[::-1].hex()}/'
                                                              f'{theirs[address][i:i + 4][::-1].hex()}')
                                    lines.append(f'FAST: apart at the port\'s frame {at_port}: ' + ' '.join(sample[:24]))
                                if getattr(args, 'fast_give', False):
                                    # --fast-give (19/12, 885/886: after a real difference every later check apart, the
                                    # detailed mode giving the port's values there, the fast mode not): the port's check
                                    # blocks of that frame written into PCSX2, the run goes on from the same state
                                    theirs = checks[1].get(at_port, {})
                                    for address, size in checks[0]:
                                        data = theirs.get(address)
                                        if data is None:
                                            continue
                                        for i in same_but_float_bits(bytes(mine_f[address]), data):
                                            pine.write32(address + i, int.from_bytes(data[i:i + 4], 'little'))
                        took = time.monotonic() - t_fast
                        lines.append(f'FAST (every {step} frames of PCSX2, from the port\'s frame {f} to {min(at_port, end_port)}, '
                                     f'{took:.0f} s): {checks_done} checks; the same: {same_at}; the same as the port\'s '
                                     f'frame a few away (lag: count): '
                                     + (', '.join(f'{d:+d}: {n}' for d, n in sorted(fast_lag.items())) or 'none')
                                     + f'; apart: {len(apart)}'
                                     + (' at the port\'s frames ' + ', '.join(f'{a} ({n} words)' for a, n in apart[:40])
                                        if apart else ''))
                        print(lines[-1], flush=True)
                        return handed

                    fast_fn = fast_run
                    vals_s = counters[1] if counters else {}
                    if (getattr(args, 'fast_return', False) and
                            not (vals_s.get(f) and vals_s.get(f - 10) is not None and vals_s[f] != vals_s[f - 10])):
                        # (19/12, 870: a checkpoint before the fight, the match's clock not running, the fast mode's
                        # frames by the clock wrong) the detailed mode from there, the fast mode once the clock runs
                        handed = f
                        lines.append(f'FAST: the match\'s clock not running at the port\'s frame {f}: the detailed '
                                     f'mode first')
                        print(lines[-1], flush=True)
                    else:
                        handed = fast_run(f)
                    if handed is not None:
                        resume_n = next((i for i, g in enumerate(order) if g > handed), len(order))
                        fast_skip = handed
                    else:
                        resume_n = len(order)  # the detailed comparison skipped
        try:
            shown = len(lines)
            for n, port_frame in enumerate(order):
                if n < resume_n:
                    continue
                if port_frame <= fast_skip:
                    continue
                if (fast_fn is not None and getattr(args, 'fast_return', False) and n > 0 and counters
                        and port_frame > fast_skip + 30):
                    # --fast-return (18/12, C6): back to the fast mode once the match's clock runs again after a phase
                    # change, the next one far enough away; from the last frame the detailed mode played
                    c_now, c_before = counters[1].get(port_frame), counters[1].get(port_frame - 10)
                    vals_c = counters[1]
                    phases = sorted(getattr(args, '_phase_ram', None) or {})
                    p_prev = max((p for p in phases if p <= port_frame), default=None)
                    p_next = min((p for p in phases if p > port_frame), default=None)
                    far = p_next is None or p_next - port_frame > int(args.fast) + 40
                    settled = p_prev is None or port_frame - p_prev >= 20
                    if c_now and c_before is not None and c_now != c_before and far and settled:
                        # (18/12, 877: PCSX2's clock 77 at the return, the port's 68 at order[n - 1]: the detailed
                        # mode had played on to the next moment) the start taken by PCSX2's clock
                        ca = counters[0][0]
                        clock_p = (pine.read32(ca & ~3) >> (8 * (ca & 3))) & 0xFFFF
                        cands = [g for g in range(order[n - 1] - 6, port_frame + 41) if vals_c.get(g) == clock_p]
                        start_g = min(cands, key=lambda g: abs(g - order[n - 1])) if cands else order[n - 1]
                        lines.append(f'FAST: back to the fast mode from the port\'s frame {start_g} (PCSX2\'s clock '
                                     f'{clock_p}; the detailed mode\'s last moment {order[n - 1]})')
                        print(lines[-1], flush=True)
                        handed = fast_fn(start_g)
                        fast_skip = handed if handed is not None else 10 ** 9
                        if port_frame <= fast_skip:
                            continue
                if getattr(args, 'pcsx2_trace', None) and bench_ops.get('advance'):
                    # (20/12) --pcsx2-trace FN[-END]@FRAME: the function's instructions in PCSX2 logged from just
                    # before the port's FRAME for a few of its frames, then read (insn_trace.py)
                    t_s, _, t_f = args.pcsx2_trace.partition('@')
                    t_lo_s, _, t_hi_s = t_s.partition('-')
                    t_lo = int(t_lo_s, 16)
                    t_hi = int(t_hi_s, 16) if t_hi_s else t_lo + 0x1000
                    # (28/12, A684/A688: two traces empty, their port frame taken for PCSX2's vsync) @vN: PCSX2's own
                    # vsync N (its frame count, its event log's "frame N"), set at the first moment before it
                    t_vsync = int(t_f[1:]) if t_f.startswith('v') else None
                    t_frame = -10 ** 9 if t_vsync is not None else int(t_f)
                    tstate = args.__dict__.setdefault('_trace_state', {})
                    # (20/12, 999995: the moments are not every frame, the first past FRAME was 1882) set at the
                    # last moment before it, PCSX2's frames for FRAME counted ahead from its frame count now
                    nxt = order[n + 1] if n + 1 < len(order) else 10 ** 9
                    if (not tstate.get('on') and not tstate.get('done')
                            and (port_frame >= t_frame - 1 or nxt >= t_frame - 1)):
                        tstate['path'] = os.path.join(run, 'pcsx2_trace.txt')
                        fc0 = pine.frame_count()
                        fc = fc0 + max(0, t_frame - port_frame - 2) if t_vsync is None else max(fc0, t_vsync)
                        try:
                            span = int(getattr(args, 'pcsx2_trace_frames', None) or 6)
                            pine.trace(t_lo, t_hi, fc, fc + span, tstate['path'])
                            tstate['on'] = True
                            tstate['span'] = span
                            tstate['f1'] = fc + span
                            lines.append(f'PCSX2 TRACE: 0x{t_lo:x}-0x{t_hi:x} logged from the port\'s frame {port_frame} '
                                         f'(PCSX2\'s frames {fc}-{fc + span})')
                        except RuntimeError as e:
                            tstate['done'] = True
                            lines.append(f'PCSX2 TRACE: not set ({e}: a build without it?)')
                    # (27/12, A593-A595: PCSX2 40 frames behind the port's moments there, the trace closed at its
                    # frame 386 of 381-421) closed once PCSX2 itself is past the window, or at the port's end
                    elif tstate.get('on') and (pine.frame_count() > tstate.get('f1', 0)
                                               or n + 1 >= len(order)):
                        pine.trace_clear()
                        tstate['on'], tstate['done'] = False, True
                        import insn_trace
                        got = insn_trace.analyze(tstate['path'])
                        lines.extend(got)
                        if got and 'no instruction logged' in got[0]:
                            # (20/12, self-check) an empty trace: its frames missed (said so, made again once)
                            lines.append('CHECK: PCSX2\'s trace empty: its frames missed, this step is not a result')
                spec = getattr(args, 'pcsx2_watch_read', None)
                if spec and '@' in spec and bench_ops.get('advance'):
                    # (20/12, 999996) --pcsx2-watch-read ADDR:SIZE:PCLO-PCHI@FRAME: the loads watched over the port's
                    # FRAME only (a whole run's would be hundreds of MB)
                    r_spec, _, r_f = spec.partition('@')
                    r_frame = int(r_f)
                    rstate = args.__dict__.setdefault('_read_state', {})
                    nxt_r = order[n + 1] if n + 1 < len(order) else 10 ** 9
                    if not rstate.get('on') and not rstate.get('done') and (port_frame >= r_frame - 2
                                                                           or nxt_r >= r_frame - 2):
                        parts = r_spec.split(':')
                        args._pcsx2_watch_log = getattr(args, '_pcsx2_watch_log', None) or os.path.join(
                            run, 'pcsx2_watch.log')
                        try:
                            if len(parts) > 2:
                                plo, _, phi = parts[2].partition('-')
                                pine.watch_pc(int(plo, 16), int(phi, 16))
                            pine.watch_read(int(parts[0], 16), int(parts[1], 16), args._pcsx2_watch_log)
                            if not getattr(args, 'watch_read_no_hw', False):
                                try:  # (20/12) the hardware registers' reads too (timers...)
                                    pine.watch_read(HW_LO, 0x2000, args._pcsx2_watch_log)
                                except RuntimeError:
                                    pass
                            rstate['on'] = True
                            try:  # (20/12, A046) the vsync of this port frame: the store of the asked frame found by it
                                args._read_vsync0 = (port_frame, pine.frame_count())
                            except RuntimeError:
                                pass
                            lines.append(f"the bench's PCSX2: loads from {r_spec} logged from the port's frame "
                                         f"{port_frame}")
                        except RuntimeError as e:
                            rstate['done'] = True
                            lines.append(f"the bench's PCSX2: --pcsx2-watch-read not set ({e})")
                    elif rstate.get('on') and port_frame >= r_frame + 2:
                        pine.watch_clear()
                        rstate['on'], rstate['done'] = False, True
                if getattr(args, 'until', 0) and port_frame > args.until:
                    tstate = args.__dict__.get('_trace_state') or {}
                    if tstate.get('on'):  # (20/12, 999995) the trace read even when the run stops before its end
                        pine.trace_clear()
                        tstate['on'], tstate['done'] = False, True
                        import insn_trace
                        lines.extend(insn_trace.analyze(tstate['path']))
                    lines.append(f'stopped after the port\'s frame {args.until} (--until): a test on one question, '
                                 f'not the whole recording')
                    print('\n' + lines[-1], flush=True)
                    break
                moment_n = n
                if CHECKPOINTS and n > resume_n and not getattr(args, 'no_checkpoints', False):
                    k_now = locate(anchors, port_frame)[0]
                    # (21/12, A092: a cause pass wrote over the checkpoint at 1514 with PCSX2 11 frames elsewhere, the
                    # next steps resumed from it and saw differences the plain runs never had) a cause pass writes no
                    # checkpoint but its window's lead-in, and never over one there
                    # (21/12, Harry: a tracing's steps resumed hundreds of frames before their window) a cause run
                    # keeps one at the first compared frame of its window's lead-in too, for the next steps
                    c_lo = None
                    if getattr(args, 'cause', None):
                        try:
                            c_lo = int(args.cause.partition('@')[2]) - args.cause_window - 20
                        except ValueError:
                            c_lo = None
                    if c_lo is not None:
                        want = (port_frame >= c_lo and cp_last['frame'] < c_lo
                                and not any(os.path.exists(os.path.join(cp_dir, f'{g}.pickle'))
                                            for g in range(c_lo - 150, port_frame + 1)))
                    else:
                        want = k_now != cp_last['k'] or (port_frame - cp_last['frame'] >= CHECKPOINT_EVERY
                                                         and k_now in logic['done'])
                    if want:
                        checkpoint(n, port_frame, k_now, gate_ref, follow_until, last_down, skip_checked)
                downs = any(kind == 'down' for kind, _ in todo[port_frame])
                k, delta = locate(anchors, port_frame, strict=downs)
                reach(k)
                if downs and skips and not skip_checked:
                    # the patch really there (checked at the first press: at the first screens the game's code may not
                    # be loaded yet, 14/12: zeros read there); else the two sides would draw otherwise
                    skip_checked = True
                    for address, _ in skips:
                        got = tuple(pine.read32(address + 4 * i) for i in range(len(SKIP_WORDS)))
                        if got == SKIP_WORDS:
                            lines.append(f'PCSX2: skip patch at 0x{address:x} in place (its frame {frame_now()})')
                            continue
                        if list(got) != skip_original[address]:
                            raise SystemExit(f'PCSX2: neither the game\'s code nor the skip patch at 0x{address:x} '
                                             '(its words: ' + ' '.join(f'{w:08x}' for w in got) + ')')
                        # the patch not taken: its words written through PINE (the same change, from here on)
                        for i, word in enumerate(SKIP_WORDS):
                            pine.write32(address + 4 * i, word)
                        got = tuple(pine.read32(address + 4 * i) for i in range(len(SKIP_WORDS)))
                        if got != SKIP_WORDS:
                            raise SystemExit(f'PCSX2: the skip at 0x{address:x} could not be written')
                        lines.append(f'PCSX2: skip patch at 0x{address:x} NOT taken from the cheats folder, written '
                                     f'through PINE at its frame {frame_now()}')
                # A match screen's first press, its logic not lined up yet: PCSX2 frame by frame until its match's
                # clock starts, the press then placed from there (15/12, tests 516/517: PCSX2 ran from its screen's
                # first frame to the press by the screen's count, 12 frames for its loads against 1 in the port; the
                # press at 1168 made 10 frames early, fighter 1's input words apart at 1161)
                if downs and anchor_at and max(anchor_at) == k and logic_pending():
                    pause()
                    begun = None
                    for _ in range(GATE_FRAMES):
                        advance()
                        begun = logic_started()
                        if begun is not None:
                            break
                    if begun is not None:
                        gate_ref = (k, begun, frame_now())
                    else:
                        lines.append(f'press at the port\'s frame {port_frame}: PCSX2\'s match clock not started '
                                     f'after {GATE_FRAMES} frames')
                if gate_ref and gate_ref[0] == k:  # after a press that waited: the same spacing from it
                    target = gate_ref[2] + port_frame - gate_ref[1]
                elif k in draw_ref:  # after the screen's draw: the same spacing from it (13/12: PCSX2 draws later)
                    target = draw_ref[k][1] + port_frame - draw_ref[k][0]
                else:
                    target = anchor_at[k] + delta
                # (25/12, A433: PCSX2 held presses 1 or 2 game frames longer than the port, 14/12 against 15/13: the
                # release spaced from the cursor's move or the gate, not from the press) a moment that only releases
                # buttons lands the port's hold after the press's own PCSX2 frame
                ups = [w for kind, w in todo[port_frame] if kind == 'up']
                if ups and not any(kind == 'down' for kind, _ in todo[port_frame]):
                    starts = [press_frames[w] for w in ups if w in press_frames]
                    if starts and len(starts) == len(ups):
                        target = max(pcsx2_at + port_frame - port_at for port_at, pcsx2_at in starts)
                clocked = False
                # (25/12, A442-A445: the loads of screen 0x6 end on the same spacing from the press of 846 on both
                # sides, then the gate of 950 by the counters and the screen's count pressed 4 frames late) a press on
                # the screen of the last pad moment, no screen change since: the port's spacing from that moment
                spaced = False
                lm = last_moment.get('m')
                # (A449: the menus' frame checks between two presses still placed by the screen's count ran PCSX2
                # past the next spaced press, 1324 for 1322: every moment of the screen spaced so)
                if lm and lm[0] == k and not (anchor_at and max(anchor_at) == k and logic_pending()):
                    target = lm[2] + port_frame - lm[1]
                    spaced = True
                if downs and spaced:
                    lines.append(f'press at the port\'s frame {port_frame}: PCSX2 frame {target}, spaced from the last '
                                 f'pad moment on the screen (the port\'s {lm[1]}, PCSX2\'s {lm[2]})')
                # A match screen lined up on its logic (by memory, frame by frame since): its presses on that count
                # alone (14/12: the press at 1105 waited for its picture, PCSX2 went 2 frames past, the fighters
                # standing still in the intro looked the same; the computer played otherwise 56 frames later)
                lined = k in logic['done'] and k in logic['start']
                if lined:
                    clocked = True
                if downs and clocks and port_frame in clocks and not lined and not spaced:
                    if getattr(args, 'trust_counters', False):
                        # (A458: run to the screen's count first, PCSX2 was already 43 frames past the counters' frame)
                        # the counters read where PCSX2 is now, before running on
                        pause()
                        early = clock_offset(clocks[port_frame])
                        if early is not None and early > 0 and frame_now() + early < target - MARGIN:
                            lines.append(f'press at the port\'s frame {port_frame}: the game\'s counters (read at '
                                         f'PCSX2 {frame_now()}) put it at {frame_now() + early}, before the screen\'s '
                                         f'count {target}')
                            target = frame_now() + early
                    run_to(target - MARGIN)
                    pause()
                    off = clock_offset(clocks[port_frame])
                    # (A452: at 784 the counters said 796, the screen's count 847: pressed at 849, the game's logic
                    # count then 53 frames past the port's, the press missed, the screen left by itself 129 frames
                    # later: +132 at 846) --trust-counters: the counters taken over the screen's count
                    if off is not None and abs(frame_now() + off - target) > CLOCK_AGREE and getattr(args, 'trust_counters', False):
                        lines.append(f'press at the port\'s frame {port_frame}: the game\'s counters say PCSX2 frame '
                                     f'{frame_now() + off}, the screen\'s count {target}: the counters taken')
                    elif off is not None and abs(frame_now() + off - target) > CLOCK_AGREE:
                        lines.append(f'press at the port\'s frame {port_frame}: the game\'s counters say PCSX2 frame '
                                     f'{frame_now() + off}, the screen\'s count {target}: not taken')
                        off = None
                    if off is not None:
                        if off < 0:
                            lines.append(f'press at the port\'s frame {port_frame}: PCSX2 {-off} frame(s) past the '
                                         f'port\'s by the game\'s counters (pressed now)')
                        target = frame_now() + max(off, 0)
                        while frame_now() < target:
                            advance()
                        gate_ref = (k, port_frame, target)
                        clocked = True
                        lines.append(f'press at the port\'s frame {port_frame}: PCSX2 frame {target} by the game\'s '
                                     f'counters (screen 0x{anchors[k][1]:x} + {target - anchor_at[k]}, the port: + {delta})')
                # (A459/A460: the logos' fade of screen 0x1d 23 frames further in PCSX2 at the screen's count, the
                # counters' frame right; the picture wait took PCSX2 38 frames past it, CROSS then ignored)
                if (downs and port_frame in gates and clocked and not lined and not spaced
                        and not getattr(args, 'trust_counters', False)):
                    # On a menu, the counters agreeing is not enough: its picture waited for too (15/12, 0.5.0: the
                    # counters put PCSX2 on the port's frame while it still showed the mode select, the port already
                    # the Solo book; the direction fell before the book)
                    ready = wait_ready(port_frame, k)
                    if ready > target:
                        lines.append(f'press at the port\'s frame {port_frame}: PCSX2\'s picture came {ready - target} '
                                     f'frame(s) after the counters\' frame')
                        # (25/12, A435) the picture's lag behind the logic on this screen, measured where the counters
                        # agree: the later gates of the screen take it off (each added a frame to PCSX2 before)
                        picture_lag[k] = ready - target
                        target = ready
                        gate_ref = (k, port_frame, target)
                if downs and port_frame in gates and not clocked and not spaced:
                    run_to(target - MARGIN)
                    pause()
                    while frame_now() < target:  # on its frame counted in the screen: looked at there first
                        advance()
                    # (A438: waiting for the picture plays PCSX2 past the logic's frame, then too late to press there:
                    # a checkpoint loaded again) the picture not waited for once its lag on this screen is known
                    if picture_lag.get(k):
                        lines.append(f'press at the port\'s frame {port_frame}: PCSX2 frame {target}, the picture not '
                                     f'waited for (its lag on this screen measured: {picture_lag[k]})')
                    else:
                        target = max(target, wait_ready(port_frame, k))
                    gate_ref = (k, port_frame, target)
                    lines.append(f'press at the port\'s frame {port_frame}: PCSX2 frame {target} (screen 0x'
                                 f'{anchors[k][1]:x} + {target - anchor_at[k]}, the port: + {delta})')
                now = frame_now()
                if now < target - MARGIN and not (state['paused'] and target - now <= CLOSE):
                    run_to(target - MARGIN)
                pause()
                now = frame_now()
                # (19/12, 974: after a checkpoint's save PCSX2 was already past the next press when it got there, 5729
                # for 5728, the undo below never armed) the state the checkpoint saved loaded again, if before the press
                cpf = cp_last.get('pcsx2')
                if now > target and cpf is not None and cpf <= target and not getattr(args, 'no_undo_overshoot', False):
                    lines.append(f'PCSX2 past the frame of a press ({now} for {target}, port frame {port_frame}) after '
                                 f'the checkpoint: its state at {cpf} loaded again')
                    print(lines[-1], flush=True)
                    if load_state(cpf):
                        now = frame_now()
                        while now < target:
                            now = advance()
                    cp_last['pcsx2'] = None
                # (19/12, 932/942: an advance played two frames, 4602 for 4601; PCSX2 then a field further, the
                # camera's double buffer on the other field, the CPU's AI after it) the state before the last advances
                # saved; PCSX2 past the press: that state loaded again and the advances made again
                undo = now if (now < target and not getattr(args, 'no_undo_overshoot', False) and save_state()) else None
                while now < target:
                    now = advance()
                tries = 0
                while now > target and undo is not None and tries < 3:
                    tries += 1
                    lines.append(f'PCSX2 played past the frame of a press ({now} for {target}, port frame {port_frame}): '
                                 f'back to its state at {undo}, the advances made again ({tries})')
                    print(lines[-1], flush=True)
                    if not load_state(undo):
                        lines.append(f'press at the port\'s frame {port_frame}: the state at {undo} not loaded again')
                        break
                    now = frame_now()
                    while now < target:
                        now = advance()
                if now > target:
                    lines.append(f'PCSX2 went past the frame of a press: {now} for {target} (port frame {port_frame})')
                    if now - target > 30 and not args.__dict__.get('_lost_place'):
                        # (20/12, self-check, A054) far past: the run lost its place, its comparisons after it not results
                        args._lost_place = port_frame
                        lines.append(f'CHECK: PCSX2 {now - target} frames past a press at the port\'s frame {port_frame}: '
                                     'the run lost its place, what it compares after it is not a result')
                    if (SKIP_PAST_PRESSES and lined and getattr(args, 'press_until_taken', False)
                            and any(kind == 'down' for kind, _ in todo[port_frame])):
                        # PCSX2 lined up past this press (its state already the port's after it, by the match's clock
                        # after a press pressed again): not made late (14/12, test 412: made 16 frames late, the
                        # computer then played otherwise)
                        late_moment = port_frame
                        lines.append(f'press at the port\'s frame {port_frame}: PCSX2 already past it, its state the '
                                     'port\'s: not made')
                # Also once lined up (15/12, test 518: lined up by memory only, the presses kept PCSX2's spacing
                # where its logic skipped frames: START at 1323 made 3 frames early, pressed again; RIGHT at 1416 a
                # frame late, fighter 1 apart at 1425). Two references of time, both agreeing before a press.
                if (counters and counters[0] and k in counters[2]
                        and all(g in counters[1] for g in (port_frame - 3, port_frame - 2, port_frame - 1))):
                    # A press of a match made when PCSX2's clock of the match is the port's at the frame before it
                    # (14/12: the fighters' frame count, PCSX2 2 frames behind the port at the round's start while the
                    # presses kept the port's spacing: the computer played otherwise). Only forward: PCSX2 behind
                    # advanced; ahead, told.
                    (a, size), values = counters[0], counters[1]
                    bits = 8 * size
                    live = all((values[port_frame - j] - values[port_frame - j - 1]) % (1 << bits) == 1 for j in (1, 2))
                    if live:
                        have = (pine.read32(a & ~3) >> (8 * (a & 3))) & ((1 << bits) - 1)
                        d = (values[port_frame - 1] - have) % (1 << bits)
                        d = d - (1 << bits) if d >= 1 << (bits - 1) else d
                        # A large difference for one moment is a clock started again a frame apart (a new move:
                        # the count back to 0 on one side a frame before the other), not a match gone otherwise:
                        # only a difference still there DIVERGE_AFTER frames later stops the run
                        if args.stop_on_divergence and abs(d) >= args.stop_on_divergence:
                            if far_since['at'] is None:
                                far_since['at'] = port_frame
                            elif port_frame - far_since['at'] >= DIVERGE_AFTER:
                                raise Diverged(port_frame, f'PCSX2\'s match clock {d:+d} frames from the port\'s')
                        else:
                            far_since['at'] = None
                        if 0 < d <= CLOCK_MOVE:
                            for i in range(d):  # each frame caught up with its random state (the port's, that frame)
                                if random_frames and (port_frame - 1 - d + i) in random_frames:
                                    give_random(random_frames[port_frame - 1 - d + i], None)
                                now = advance()
                            gate_ref = (k, port_frame, now)
                            target = now  # the frames followed after this moment counted from here
                            counted['moved'] += 1
                            lines.append(f'moment at the port\'s frame {port_frame}: PCSX2 {d} frame(s) behind by the '
                                         f'match\'s clock (a frame its logic did not run), now at its frame {now}')
                        elif -CLOCK_MOVE <= d < 0:
                            counted['unsure'] += 1
                            lines.append(f'moment at the port\'s frame {port_frame}: PCSX2 {-d} frame(s) AHEAD by the '
                                         f'match\'s clock (late)')
                        elif d == 0:
                            counted['ok'] += 1
                if match_words and port_frame in match_words:
                    offsets, ports = match_words[port_frame]
                    memory = pine.read_block(0, 32 * 1024 * 1024)
                    mine = [memory[o:o + 4] for o in offsets]
                    del memory
                    folder = os.path.join(run, 'match')
                    os.makedirs(folder, exist_ok=True)
                    with open(os.path.join(folder, f'{port_frame}_offsets.bin'), 'wb') as fh:
                        fh.write(b''.join(o.to_bytes(4, 'little') for o in offsets))
                    with open(os.path.join(folder, f'{port_frame}_pcsx2.bin'), 'wb') as fh:
                        fh.write(b''.join(mine))
                    for g, v in ports.items():
                        with open(os.path.join(folder, f'{port_frame}_port_{g}.bin'), 'wb') as fh:
                            fh.write(b''.join(v))
                    # only the words PCSX2 has as one of these port frames has them (the rest is never alike: the
                    # pictures being built, the port's own data)
                    alike = [i for i, a in enumerate(mine) if any(a == v[i] for v in ports.values())]
                    scores = {g: sum(mine[i] == v[i] for i in alike) for g, v in ports.items()}
                    best = max(scores, key=lambda g: scores[g])
                    total = max(len(alike), 1)
                    lines.append(f'match at the port\'s frame {port_frame} (PCSX2 {now}): closest to the port\'s '
                                 f'{best} (expected {port_frame - 1}: {best - port_frame + 1:+d}), '
                                 + ' '.join(f'{g}:{100 * scores[g] / total:.1f}%' for g in sorted(scores))
                                 + f' of {len(alike)} words alike in some frame ({len(offsets)} moving)')
                if any(kind == 'resync' for kind, _ in todo[port_frame]):
                    resync_floats(port_frame)
                if any(kind == 'dump' for kind, _ in todo[port_frame]):
                    os.makedirs(os.path.join(run, 'ram'), exist_ok=True)
                    with open(os.path.join(run, 'ram', f'pcsx2_at_{port_frame}.bin'), 'wb') as fh:
                        fh.write(pine.read_block(0, 32 * 1024 * 1024))
                    try:  # (20/12, A1d) its scratchpad beside it (a PCSX2 of the fork from 5eac383 on)
                        pine.dump_scratch(os.path.join(run, 'ram', f'pcsx2_scratch_{port_frame}.bin'))
                    except (OSError, RuntimeError):
                        pass
                    try:  # (23/12, A209) PCSX2's vsync count then: its watch logs number their lines by it
                        args.__dict__.setdefault('_vsync_at', {})[port_frame] = pine.frame_count()
                    except RuntimeError:
                        pass
                    lines.append(f'PCSX2\'s memory at the port\'s frame {port_frame} (its {now}'
                                 + (f', vsync {args._vsync_at[port_frame]}' if port_frame in getattr(args, '_vsync_at', {})
                                    else '') + f'): ram/pcsx2_at_{port_frame}.bin, the port\'s: ram/ram_{port_frame - 1}.bin of run 2')
                    # its picture too only when asked (--dump-shots): shot() plays a frame (17/12, tests 683, 684, 694,
                    # 701: a memory at 1623 or 1624 put the AI's difference at 1625 or 1626, the same values, PCSX2 a
                    # frame on; at 1500 or 1700 nothing changed after the lining up)
                    if getattr(args, 'dump_shots', False):
                        shot(port_frame, now=True)  # shots/at_<frame>.png; the port's: shots/frame_<frame - 1>.png
                if downs and cursors and port_frame in cursors:
                    # (A452: the menu's words already still at the spaced frame, the wait still ran SETTLED_FRAMES on:
                    # RIGHT at 1477 made 15 frames late, the screen's loads lined up on the port's) a spaced press not
                    # waited for
                    if cursors[port_frame]['first'] and not spaced:  # the menu settled before its first direction
                        settled_at = wait_settled(port_frame, cursors[port_frame]['words'])
                        if settled_at is not None:
                            gate_ref = (k, port_frame, settled_at)
                            now = settled_at
                    cursor_start[port_frame] = cursor_values(cursors[port_frame]['words'])  # to see it taken
                if downs and random_at and port_frame in random_at and args.state_dumps:
                    os.makedirs(os.path.join(run, 'ram'), exist_ok=True)
                    with open(os.path.join(run, 'ram', f'pcsx2_press_{port_frame}.bin'), 'wb') as fh:
                        fh.write(pine.read_block(0, 32 * 1024 * 1024))
                if downs and random_at and port_frame in random_at:  # the port's random state, as it was then
                    give_random(random_at[port_frame], f'press at the port\'s frame {port_frame}')
                if lined_now() and any(kind == 'down' for kind, _ in todo[port_frame]) and late_moment != port_frame:
                    if last_down and last_down['tries'] and not last_down.get('done'):
                        last_down['done'] = True  # pressed again and passed on: the next press a frame later
                        pad_as_script(last_down)
                        pad_late['on'] = PAD_LATE_AFTER_RETRY  # this very press (test 422: 'next', the one after)
                    last_down = {'port': port_frame, 'tries': 0,
                                 'buttons': [w for kind, w in todo[port_frame] if kind == 'down']}
                if downs and menu_refs and port_frame in menu_refs[0]:
                    menu_check(port_frame)
                if lined and any(kind in ('down', 'up') for kind, _ in todo[port_frame]) and (PAD_LATER or (pad_late['on'] and any(kind == 'down' for kind, _ in todo[port_frame]))):
                    if pad_late['on']:
                        lines.append(f'press at the port\'s frame {port_frame}: made a frame later in PCSX2 (the first '
                                     'press after a press pressed again)')
                    pad_late['on'] = False  # once: the first press after a press pressed again (test 420: every change
                    # a frame later, the release at 1273 too: stopped at 1274)
                    # In a lined-up match a change of the pad reaches PCSX2's game a frame sooner than the port's
                    # (14/12, pad.txt: the presses at 1105, 1179 and 1260 in PCSX2's copy a frame before the port's;
                    # the intro's START at 1260 then came before its window, not taken): PCSX2 plays this frame first.
                    if random_frames and (port_frame - 1) in random_frames:
                        give_random(random_frames[port_frame - 1], None)
                    give_fields(port_frame + 1)
                    advance()
                    target += check_state(port_frame)  # a frame caught up there: the frames counted from it
                if pad_late.get('next'):
                    pad_late['on'], pad_late['next'] = True, False
                # Two changes of the pad never in fewer of PCSX2's frames than the port's (15/12, test 549: RIGHT down at
                # the port's 1609 and a button up at 1610 made in the same frame of PCSX2, after a frame caught up: the
                # one-frame state lost, fighter 1's input otherwise at 1770)
                pad_moment = any(kind in ('down', 'up') for kind, _ in todo[port_frame])
                # (off: SPACING_RULE, test 559: after PCSX2 was found 2 frames ahead and waited for at 1294, the rule ran
                # it 2 frames on before the intro's START at 1323, the START late, the run apart at 1326)
                if SPACING_RULE and pad_moment and lined_now() and spacing['port'] is not None:
                    need = spacing['pcsx2'] + (port_frame - spacing['port'])
                    ran = 0
                    while frame_now() < need:
                        f_play = port_frame - (need - frame_now())
                        if random_frames and (f_play - 1) in random_frames:
                            give_random(random_frames[f_play - 1], None)
                        advance()
                        ran += 1
                        spacing['held'] += 1
                    if ran and spacing['said'] < 20:
                        spacing['said'] += 1
                        lines.append(f'moment at the port\'s frame {port_frame}: PCSX2 run on to keep the pad\'s spacing '
                                     f'({ran} frame(s); {spacing["held"]} in all)')
                if pad_moment:
                    spacing['port'], spacing['pcsx2'] = port_frame, frame_now()
                    # (25/12, A434: PCSX2's menu logic a frame further at each press) each pad moment's frames, to see
                    # where PCSX2 plays a frame more than the port between two of them
                    lines.append(f'pad moment: the port\'s frame {port_frame}, PCSX2\'s {frame_now()} '
                                 f'({" ".join(f"{kd}:{w}" for kd, w in todo[port_frame] if kd in ("down", "up"))})')
                for kind, what in todo[port_frame]:
                    if kind in ('shot', 'cursor', 'dump', 'resync', 'mark'):
                        continue
                    if kind == 'down' and late_moment == port_frame:
                        skipped_late.add(what)
                        continue
                    if kind == 'up' and what in skipped_late:
                        skipped_late.discard(what)
                        continue
                    (held.add if kind == 'down' else held.discard)(what)
                    (script_held.add if kind == 'down' else script_held.discard)(what)
                    if kind == 'down':
                        pressed_at[what] = now
                        press_frames[what] = (port_frame, frame_now())
                    if kind in ('down', 'up'):
                        last_moment['m'] = (k, port_frame, frame_now())
                    if what in DIRECTIONS:
                        apply_directions()
                    else:
                        pad.set(what, kind == 'down')
                if any(kind in ('down', 'up') for kind, _ in todo[port_frame]):
                    # PCSX2 paused: its input read the virtual pad before the next frame is let go (14/12: pressed and
                    # advanced at once, a change reached the game a frame late one time in several, by pad.txt)
                    time.sleep(PAD_SETTLE)
                for kind, what in todo[port_frame]:
                    if kind == 'cursor':
                        moved_at = check_cursor(what, cursors[what], port_frame)
                        if moved_at is not None:  # the presses after it on this screen keep their spacing from it
                            gate_ref = (locate(anchors, port_frame)[0], port_frame, moved_at)
                for kind, what in todo[port_frame]:
                    if kind == 'shot':
                        shot(what)
                if port_frame in hold_after:
                    held_draw(hold_after[port_frame])
                # The random state followed frame by frame for FOLLOW_AFTER frames after each press given it (13/12:
                # the game stirs its generators thousands of times a frame while it waits, as many as the machine's
                # speed allows: given once at the press, it was another by the opponent's draw 14 frames later):
                # PCSX2 one frame at a time up to the next moment, the port's state at the same frame given before each.
                if downs and random_at and port_frame in random_at:
                    follow_until = 10 ** 9 if args.follow_all else port_frame + FOLLOW_AFTER
                if random_frames and port_frame < follow_until:
                    stop = min(order[n + 1] if n + 1 < len(order) else port_frame + 1, follow_until)
                    pause()
                    base_pcsx2, base_port = target, port_frame  # PCSX2's frame of this moment, the port's
                    steps = 0
                    while True:
                        at = base_port + frame_now() - base_pcsx2  # the port's frame PCSX2 is about to play
                        if at >= stop:
                            break
                        if lined_now():
                            pad_inject_start()
                            padtable_update(at)
                        loading = logic_pending()
                        if (at - 1) in random_frames and not loading:
                            give_random(random_frames[at - 1], None)
                        if not loading:
                            # a frame ahead (14/12: given before the frame itself, PCSX2's game had taken its time step
                            # already at the frame's start, its counters +1 still): counted at the end of the frame before
                            give_fields(at + 1)
                        pad_inject(at)
                        advance()
                        steps += 1
                        menu_frame_check(at)
                        if loading:
                            begun = logic_started()
                            if begun is None:
                                continue  # PCSX2 still loading the screen: nothing compared
                            # PCSX2 now about to play the port's frame `begun`: the frames counted from here
                            base_pcsx2, base_port = frame_now(), begun
                            gate_ref = (locate(anchors, begun)[0], begun, frame_now())
                            pad_inject_start()
                            if begun >= stop:
                                break
                            continue
                        try:
                            shift = check_state(at)
                        except Diverged as why:
                            # --press-until-taken: a press of the match the port's game took and PCSX2's did not (14/12:
                            # the intro's START at 1260, PCSX2's game still reading the disc, the port's done): pressed
                            # again in PCSX2, released a frame then down a frame, until its game takes it; the frames
                            # this costs PCSX2 are counted as its lag (caught up by check_state, said in the report).
                            ld = last_down
                            m_words = re.search(r'(\d+) word\(s\)', str(why))
                            few = m_words is not None and int(m_words.group(1)) <= UNTIL_TAKEN_WORDS
                            # (16/12, test 563: not with padtable on, the game no longer reads the bench's pad: PCSX2
                            # only ran on, its table read further each frame)
                            if (getattr(args, 'press_until_taken', False) and ld and not ld.get('done')
                                    and not padtab['on']
                                    and (ld['tries'] or (at - ld['port'] <= PRESS_RETRY_FRAMES and few))
                                    and ld['tries'] < UNTIL_TAKEN_TRIES):
                                ld['tries'] += 1
                                for b in ld['buttons']:
                                    held.discard(b)
                                    if b not in DIRECTIONS:
                                        pad.set(b, False)
                                apply_directions()
                                time.sleep(PAD_SETTLE)
                                advance()
                                for b in ld['buttons']:
                                    held.add(b)
                                    if b not in DIRECTIONS:
                                        pad.set(b, True)
                                apply_directions()
                                time.sleep(PAD_SETTLE)
                                advance()
                                pad_as_script(ld)  # a button the script has released since: a tap, not left down (426)
                                # three frames of PCSX2 for the same port frame (the one that differed and the two
                                # of the press): its lag, the port's frame `at` played again (14/12, test 407: +2 only,
                                # the port's frame moved on each time)
                                base_pcsx2 += 3
                                # where PCSX2 is now, by its whole check blocks against the port's frames after the press
                                found = find_port_frame(ld['port'] + 1, ld['port'] + UNTIL_TAKEN_SPAN)
                                if found is not None:
                                    base_pcsx2, base_port = frame_now(), found + 1
                                    ld['done'] = True
                                    pad_as_script(ld)
                                    lines.append(f'press at the port\'s frame {ld["port"]}: taken by PCSX2\'s game after '
                                                 f'{ld["tries"]} more press(es): its state the port\'s of frame {found} (all frames with that '
                                                 f'state: {found_all[:20]})')
                                # the later presses spaced from here (14/12, test 410: they came late, PCSX2 already
                                # past their frames)
                                gate_ref = (locate(anchors, base_port + frame_now() - base_pcsx2)[0],
                                            base_port + frame_now() - base_pcsx2, frame_now())
                                if ld['tries'] == 1:
                                    lines.append(f'press at the port\'s frame {ld["port"]} ({"+".join(ld["buttons"])}) '
                                                 f'not taken by PCSX2\'s game (it differed after {at}): pressed again '
                                                 'until taken (an aid to PCSX2: its disc reads slower than the port\'s); '
                                                 f'what differed: {str(why)[:300]}')
                                continue
                            if ld and ld['tries']:
                                lines.append(f'press at the port\'s frame {ld["port"]}: pressed again {ld["tries"]} '
                                             'time(s), still not the port\'s state')
                            # The press of this moment not taken by the game on its frame: tried again from the state
                            # saved a frame before it, pressed a frame earlier, then a frame later
                            ps = press_state
                            if not (ps and ps['n'] == n and at - ps['port'] <= PRESS_RETRY_FRAMES and ps['tries'] < 2):
                                raise
                            ps['tries'] += 1
                            if not load_state(ps['pcsx2']):
                                lines.append(f'press at the port\'s frame {ps["port"]}: PCSX2\'s state not loaded back')
                                raise
                            held.clear()
                            held.update(ps['held'])
                            for b in ps['buttons']:
                                if b not in DIRECTIONS and b not in ps['held']:
                                    pad.set(b, False)
                            apply_directions()
                            time.sleep(PAD_SETTLE)

                            def press_now():
                                for b in ps['buttons']:
                                    held.add(b)
                                    if b in DIRECTIONS:
                                        apply_directions()
                                    else:
                                        pad.set(b, True)
                                time.sleep(PAD_SETTLE)

                            first = ps['port'] - 1  # the port's frame PCSX2 is about to play once loaded back
                            if ps['tries'] == 1:  # a frame earlier
                                press_now()
                            else:  # a frame later
                                for f in (first, first + 1):
                                    if (f - 1) in random_frames:
                                        give_random(random_frames[f - 1], None)
                                    advance()
                                first += 2
                                press_now()
                            base_pcsx2, base_port = frame_now(), first
                            gate_ref = (locate(anchors, first)[0], first, frame_now())
                            lines.append(f'press at the port\'s frame {ps["port"]} not taken on its frame (PCSX2 '
                                         f'differed after {at}): tried again a frame '
                                         + ('earlier' if ps['tries'] == 1 else 'later'))
                            continue
                        if last_down and last_down['tries'] and not last_down.get('done'):
                            last_down['done'] = True  # taken: not pressed again for a later divergence (test 417)
                            pad_as_script(last_down)
                            # the match's later presses a frame later in PCSX2 (test 416: the press at 1313 reached
                            # PCSX2's game a frame before the port's after the lining on the clock)
                            pad_late['on'] = PAD_LATE_AFTER_RETRY
                            lines.append(f'press at the port\'s frame {last_down["port"]}: taken by PCSX2\'s game after '
                                         f'{last_down["tries"]} more press(es), the same state as the port\'s from its '
                                         f'frame {at}')
                        # a frame before the frame ahead of a press of a match: PCSX2's state kept, to try it again
                        if (not getattr(args, 'no_press_retry', False) and at + 2 == stop and n + 1 < len(order)
                                and lined_now()
                                and any(kind == 'down' for kind, _ in todo[order[n + 1]])):
                            if saving['on'] and save_state():
                                press_state = {'n': n + 1, 'pcsx2': frame_now(), 'port': stop, 'tries': 0,
                                               'held': set(held),
                                               'buttons': [w for kind, w in todo[order[n + 1]] if kind == 'down']}
                            elif saving['on']:
                                saving['on'] = False
                                lines.append('PCSX2: its state could not be saved (SaveStateToSlot): presses not tried again')
                        if shift:
                            base_pcsx2 += shift
                            # the later presses spaced from here: PCSX2 now about to play the port's frame `ahead`
                            ahead = at + 1 + max(-shift, 0)
                            gate_ref = (locate(anchors, ahead)[0], ahead, frame_now())
                    if lined_now():
                        # PCSX2 now about to play the port's frame base_port + (frame_now() - base_pcsx2): the next
                        # presses spaced from there (14/12, test 411: after a press pressed again, they came late)
                        now_at = base_port + frame_now() - base_pcsx2
                        gate_ref = (locate(anchors, now_at)[0], now_at, frame_now())
                    followed['frames'] += steps
                spent = time.monotonic() - started
                left = spent / (n + 1) * (len(order) - n - 1)
                # What the report says, as it comes (14/12: read only at the end, half an hour later)
                if len(lines) > shown:
                    print('\n' + '\n'.join(f'  {line}' for line in lines[shown:]), flush=True)
                    shown = len(lines)
                print(f'\rPCSX2: {n + 1}/{len(order)} moments (frame {frame_now()}), about {left / 60:.0f} min left   ',
                      end='', flush=True)
        except Diverged as e:
            at, d = e.args
            tstate = args.__dict__.get('_trace_state') or {}
            if tstate.get('on'):  # (20/12, A046: the trace never read, the run stopped at the word's difference)
                try:
                    pine.trace_clear()
                except RuntimeError:
                    pass
                tstate['on'], tstate['done'] = False, True
                import insn_trace
                lines.extend(insn_trace.analyze(tstate['path']))
            os.makedirs(os.path.join(run, 'ram'), exist_ok=True)
            with open(os.path.join(run, 'ram', f'pcsx2_diverged_{at}.bin'), 'wb') as fh:
                fh.write(pine.read_block(0, 32 * 1024 * 1024))
            message = (f'DIVERGED at the port\'s frame {at}: {d}; PCSX2 at its frame {frame_now()}, its '
                       f'memory in ram/pcsx2_diverged_{at}.bin (the port\'s: port.py --ram {at - 1})')
            lines.append(message)
            print('\n' + message, flush=True)
            args._diverged = (run, at)
            args._diverged_words = [int(x, 16) for x in re.findall(r'0x([0-9a-f]+)', d.split(':', 1)[1] if ':' in d else d)
                                    if int(x, 16) >= 0x100000][1:13]  # the block's address first, then its words
            taint = phase_seen.get('taint')
            # (20/12, A019) also those of the last CP_SUSPECT frames before it and after a long wait for a phase
            # (21/12) a checkpoint saved in place (cp_clean) kept when the divergence is words apart, not the
            # clock: a tracing's later steps resume from it, the difference reproduced after it
            dropped = [f for f in cp_written if (f >= at - CP_SUSPECT or (taint is not None and f >= taint))
                       and not (f in cp_clean and f < at and 'clock' not in d)]
            for f in dropped:  # written past the divergence: not a state to resume from
                for ext in ('p2s', 'ram', 'pickle'):
                    try:
                        os.remove(os.path.join(cp_dir, f'{f}.{ext}'))
                    except OSError:
                        pass
            if dropped:
                lines.append(f'checkpoints near or after the divergence dropped: {", ".join(map(str, dropped))}')
            r_at = getattr(args, '_resumed_at', None)
            tries = int(os.environ.get('BENCH_CP_RETRY', '0'))
            # (20/12, A029: 0x4d9910 apart 252 frames after the checkpoint at 1168, a real difference, the checkpoint
            # dropped all the same) only when out of step in time (the match's clock), not for words apart
            # (21/12, 0-cause-auto-4ba010-1885: resumed at 1809, stopped at 1810 on 15 words, the pads apart at once) words
            # apart within 5 frames of the resume: a bad checkpoint too
            if r_at is not None and tries < 3 and (('clock' in d and at - r_at <= CP_SUSPECT) or 0 <= at - r_at <= 5):
                # (20/12, A019: resumed at 1514, out of step at 1570) a checkpoint PCSX2 leaves the port from soon
                # after: a bad one; dropped, the test made again from the one before it
                for ext in ('p2s', 'ram', 'pickle'):
                    try:
                        os.remove(os.path.join(cp_dir, f'{r_at}.{ext}'))
                    except OSError:
                        pass
                print(f'  (out of step {at - r_at} frame(s) after the checkpoint at {r_at}: that checkpoint dropped, '
                      'the test made again from an earlier one)', flush=True)
                try:
                    pcsx2.terminate()
                except Exception:
                    pass
                if probe.APPIMAGE == probe.BENCH_APPIMAGE:
                    end_bench_pcsx2()
                os.environ['BENCH_CP_RETRY'] = str(tries + 1)
                os.execv(sys.executable, [sys.executable] + sys.argv)
        except BadResume as e:
            bad = e.args[0]
            for ext in ('p2s', 'ram', 'pickle'):
                try:
                    os.remove(os.path.join(cp_dir, f'{bad}.{ext}'))
                except OSError:
                    pass
            print(f'  (words apart within 5 frames of the checkpoint at {bad}: that checkpoint dropped, the test made '
                  'again from an earlier one)', flush=True)
            try:
                pcsx2.terminate()
            except Exception:
                pass
            if probe.APPIMAGE == probe.BENCH_APPIMAGE:
                end_bench_pcsx2()
            os.environ['BENCH_CP_RETRY'] = str(int(os.environ.get('BENCH_CP_RETRY', '0')) + 1)
            os.execv(sys.executable, [sys.executable] + sys.argv)
        except Stuck as e:
            message = f'STOPPED: {e} -- PCSX2 hung or paused'
            try:  # what it was doing: its memory, its screen word, a picture
                os.makedirs(os.path.join(run, 'ram'), exist_ok=True)
                with open(os.path.join(run, 'ram', 'pcsx2_stuck.bin'), 'wb') as fh:
                    fh.write(pine.read_block(0, 32 * 1024 * 1024))
                message += (f'; its screen word 0x{pine.read32(scene_word):x}, its memory in ram/pcsx2_stuck.bin, its '
                            'phase words ' + ' '.join(f'0x{pine.read32(a):x}' for a, _ in PHASES)
                            + '; its picture in shots/ (99999)')
                shot(99999, now=True)
            except Exception as why:  # noqa: BLE001 (a hung PCSX2 may not answer)
                message += f' (its memory not read: {why})'
            lines.append(message)
            print('\n' + message, flush=True)
        except Desync as e:
            k, now = e.args
            scene = seen[-1][1] if seen else 0
            message = (f'STOPPED: PCSX2 left the recording at moment {moment_n + 1}/{len(order)}: the screen 0x'
                       f'{anchors[k][1]:x} (the port\'s frame {anchors[k][0]}) never came; PCSX2 at its frame {now}, '
                       f'screen 0x{scene:x}')
            lines.append(message)
            print('\n' + message, flush=True)
        print(flush=True)
        if getattr(args, 'auto_resume', False):  # the outcome kept for the next --auto-resume
            auto_path, auto = args._auto
            diverged = getattr(args, '_diverged', None)
            auto['diverged'] = diverged[1] if diverged else None
            auto['since_full'] = 0 if resume_n == 0 else auto['since_full'] + 1  # from the boot: a whole run
            if resume_n == 0:
                auto['full_diverged'] = auto['diverged']
            elif (auto['diverged'] and auto.get('full_diverged')
                  and auto['diverged'] < auto['full_diverged'] - EARLIER_SLACK):
                # a resumed run diverging before the whole run did: its checkpoint suspect, a whole run next
                auto['since_full'] = FULL_EVERY
                lines.append(f'--auto-resume: diverged at {auto["diverged"]}, before the last whole run '
                             f'({auto["full_diverged"]}): the next run a whole one')
            os.makedirs(os.path.dirname(auto_path), exist_ok=True)
            with open(auto_path, 'w') as fh:
                json.dump(auto, fh)
        if resynced['moments']:
            lines.append(f'floats resynced from the port at {resynced["moments"]} moments: {resynced["words"]} words '
                         f'({resynced["words"] // resynced["moments"]} a time)')
        if counters and counters[0]:
            lines.append(f'match presses on the match\'s clock: {counted["ok"]} on time, {counted["moved"]} moved '
                         f'(PCSX2 behind), {counted["unsure"]} with PCSX2 ahead')
        if random_frames:
            lines.append(f'random state followed frame by frame: {followed["frames"]} frames')
            if random_once['held']:
                lines.append(f'random state: given once (a starting condition); words apart after it, never given: '
                             f'{random_once["held"]} in all')
            for kind, t in sorted(TOLERATED.items()):
                lines.append(f'left out of the comparison, {kind}: {t["words"]} word(s) at {len(t["frames"])} frame(s); '
                             'first: ' + ', '.join(f'0x{a:x} at {f} (PCSX2 {u:08x}, the port {v:08x})'
                                                   for f, a, u, v in t['examples'][:4]))
            if NOTED_WORDS:
                lines.append(f'NOTED (a word apart, all else the same, the run going on): {len(NOTED_WORDS)}, first: '
                             + ', '.join(f'0x{a:x} at {f} (PCSX2 {u}, the port {v})' for f, a, u, v in NOTED_WORDS[:6]))
            if FLOATS_GIVEN['words']:
                lines.append(f'AID (--give-floats): {FLOATS_GIVEN["words"]} float word(s) a few last bits apart written '
                             'from the port\'s')
            for o_address, o_size, o_name in OBSERVE_BLOCKS:
                rec = OBSERVED.get(o_address)
                if rec:
                    f0, i, u, v = rec['first']
                    lags = ', '.join(f'{lag:+d}: {n}' for lag, n in sorted(rec['lags'].items()))
                    lines.append(f'OBSERVED (compared, never given) 0x{o_address:x} {o_name}: apart at {rec["frames"]} '
                                 f'frame(s), first at {f0} (0x{o_address + i:x}: PCSX2 {u}, the port {v})'
                                 + (f'; PCSX2\'s the port\'s of another frame (lag: count) {lags}' if lags else ''))
                else:
                    lines.append(f'OBSERVED (compared, never given) 0x{o_address:x} {o_name}: the same at every frame')
            if ADVANCE_T['n']:
                n = ADVANCE_T['n']
                lines.append(f'advance timing ({n} frames, ms a frame): press {1000 * ADVANCE_T["tap"] / n:.1f}, until the '
                             f'game\'s counter moved {1000 * ADVANCE_T["counter"] / n:.1f}, until PCSX2 paused again '
                             f'{1000 * ADVANCE_T["pause"] / n:.1f}')
            if kept['count']:
                lines.append(f'DIFFERENCES: {kept["count"]} (the run went on with the port\'s values each time), at the '
                             f'port\'s frames ' + ', '.join(str(f) for f in kept['frames'][:60])
                             + (' ...' if len(kept['frames']) > 60 else ''))
                if kept.get('timing'):
                    lines.append(f'DIFFERENCES of timing (PCSX2 1 to 3 frames ahead or behind, its values the '
                                 f'port\'s of such a frame): {len(kept["timing"])}; the others: '
                                 f'{kept["count"] - len(kept["timing"])}, at the port\'s frames '
                                 + ', '.join(str(f) for f in kept['frames'] if f not in kept['timing'][:]) [:600])
                # (19/12, A2: 969/970, the round's end reached a frame apart, its sounds timed in real time in PCSX2,
                # every word after it then apart until the next phase; not in the trace runs, PCSX2 slower there) the
                # differences from PHASE_NEAR_BEFORE frames before a phase change of the port's match to
                # PHASE_NEAR_AFTER after it, told apart from the others
                phases = sorted(getattr(args, '_phase_ram', {}) or [])
                near = [f for f in kept['frames']
                        if any(-PHASE_NEAR_BEFORE <= f - g <= PHASE_NEAR_AFTER for g in phases)]
                if phases and near:
                    rest = [f for f in kept['frames'] if f not in near]
                    lines.append(f'DIFFERENCES near a phase change of the match (its moment, by sounds and reads, '
                                 f'another in PCSX2): {len(near)}; the others: {len(rest)}'
                                 + (', at the port\'s frames ' + ', '.join(str(f) for f in rest[:60]) if rest else ''))
                if kept.get('clock'):
                    lines.append(f'DIFFERENCES of the clock (words the port changes when its clock alone drifts): '
                                 f'{len(kept["clock"])}, at the port\'s frames '
                                 + ', '.join(str(f) for f in kept['clock'][:60]))
        if getattr(args, '_padread', None) and args._padread[4]['written']:
            lines.append(f'padread: the port\'s pad bytes written before {args._padread[4]["written"]} of PCSX2\'s frames')
        if menu_stats['frames']:
            lines.append(f'A0, the menus frame by frame: {menu_stats["frames"]} frames compared, {menu_stats["same"]} with '
                         f'cursor words the same, {menu_stats["apart"]} apart; PCSX2\'s menu logic off by (frames: count) '
                         + ', '.join(f'{d:+d}: {n}' for d, n in sorted(menu_stats['shifted'].items())))
            if menu_stats.get('per_screen'):
                lines.append('A0, frames with cursor words apart by screen: ' + ', '.join(
                    f'0x{anchors[k][1]:x}: {n}' for k, n in sorted(menu_stats['per_screen'].items())))
        if random_draw:
            lines.append(f'DRAWS: {draw_count["same"]} the same as the port\'s, {draw_count["other"]} different '
                         f'(written over with the port\'s)')
        pine.close()
    finally:
        pad.close()
        control.close()
        pcsx2.terminate()
        try:
            pcsx2.wait(15)
        except subprocess.TimeoutExpired:
            pcsx2.kill()
        if probe.APPIMAGE == probe.BENCH_APPIMAGE:
            # (20/12, 9975-999972: the AppImage's own PCSX2 process outlived its launcher, the next test's PCSX2 then
            # failed to open its Vulkan device) every process of the bench's AppImage gone before the test ends
            end_bench_pcsx2()
        if compositor:
            compositor.close()
        if restore:
            # PCSX2 writes its settings back when it quits, from the AppImage's own process (still running once the
            # launcher is gone): waited for, then the settings put back (14/12: put back too soon, they were written
            # over with this run's).
            deadline = time.monotonic() + 30
            while time.monotonic() < deadline and subprocess.run(['pgrep', '-f', '-i', 'pcsx2'], capture_output=True).returncode == 0:
                time.sleep(0.5)
            time.sleep(1)
            probe.set_ini(probe.INI, {sec: {k: v for k, v in kv.items() if v is not None} for sec, kv in restore.items()})
            for sec, kv in restore.items():
                for k, v in kv.items():
                    if v is None:
                        probe.unset_ini(probe.INI, sec, k)
    return run, taken, seen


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


STALL_DUMP = 600


def main():
    import argparse
    _stall_watchdog()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('name', help='the record (games/<game>/records/NAME, made by port.py --record NAME)')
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
    parser.add_argument('--pcsx2-record-pad', type=int, default=0,
                        help="with --pcsx2-record: the player's pad, by its SDL index (0: the first pad SDL sees)")
    parser.add_argument('--pcsx2-record-seconds', type=float,
                        help='with --pcsx2-record: PCSX2 closed after this many seconds (a check of the command)')
    parser.add_argument('--visible', action='store_true', help='the windows shown')
    parser.add_argument('--follow-all', action='store_true',
                        help="the random state given to PCSX2 at every frame from the first press given it to the end "
                             "(default: FOLLOW_AFTER frames after each): slower, for a match whose computer draws as it "
                             "fights")
    parser.add_argument('--match', type=int, nargs='?', const=0, default=None,
                        help="PCSX2's memory compared with the port's (the words the game changes there) at the "
                             "presses given the random state and before the screenshots, from the port's frame given "
                             "(default: the last screen): which port frame PCSX2 is on, and how alike they are")
    parser.add_argument('--pcsx2-env', action='append', metavar='NAME=VALUE',
                        help='(28/12) an environment variable for PCSX2 (the fork\'s bench switches, e.g. '
                             'PCSX2_BENCH_IOP_PC=219-229: the IOP\'s pc in the event log over those vsyncs)')
    parser.add_argument('--pcsx2-set', action='append', metavar='SECTION/KEY=VALUE',
                        help="one of PCSX2's settings for this run only (PCSX2.ini; put back after), e.g. "
                             "EmuCore/CPU/VU0.Roundmode=0")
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
    parser.add_argument('--no-menu-check', action='store_true',
                        help='no comparison of the game\'s data at the menus\' presses (A0)')
    parser.add_argument('--trust-counters', action='store_true',
                        help='a press whose game counters and screen count disagree: the counters taken (A452)')
    parser.add_argument('--no-press-retry', action='store_true',
                        help='no savestate before a match\'s presses, no press tried again')
    parser.add_argument('--no-cache', action='store_true',
                        help='the port\'s passes made again, not taken from runs/<game>/port_cache.json')
    parser.add_argument('--field-per-frame', action='store_true',
                        help='the port\'s frames never more than one field (port.py --field-per-frame; 14/12: the port '
                             'counted 2 fields at the match\'s load, PCSX2 one, the game\'s time a field apart)')
    parser.add_argument('--freerun-advance', action='store_true',
                        help="with --freerun N: the N frames by PCSX2's frame advance, nothing else between")
    parser.add_argument('--no-mtvu', action='store_true', help="(kept for old commands: MTVU is always off now)")
    parser.add_argument('--mtvu', action='store_true',
                        help="PCSX2's VU1 thread (MTVU) on (26/12: off by default, its state not in saved states)")
    parser.add_argument('--fast', type=int, default=0, metavar='N',
                        help="the fast mode (C6): from a checkpoint, PCSX2 runs on its own, paused every N of its "
                             "frames (under 57) for a comparison with the port's memory; nothing given")
    parser.add_argument('--freerun', type=int, default=0, metavar='N',
                        help="with --resume-at: PCSX2 let run on its own N frames from the checkpoint, its frame counter "
                             "and the pad's read count noted at each change, nothing compared")
    parser.add_argument('--state-search', action='store_true',
                        help="(30/12) the follow's IOP and sound memory apart at PCSX2's states: the first vsync apart "
                             "narrowed (every 100 vsyncs, then each)")
    parser.add_argument('--trace-memory', action='store_true',
                        help="(bench, a test of the tracing) the follow's tracing by the memories even where the frames "
                             "and fields are apart")
    parser.add_argument('--trace-from-boot', action='store_true',
                        help="(bench) the follow's tracing: the port's window from its boot, not from the follow's states")
    parser.add_argument('--until', type=int, default=0, metavar='FRAME',
                        help="PCSX2 stopped after the port's frame FRAME, the comparison made up to there: a test on one "
                             "question in minutes, not the whole recording (0, the default: to the end)")
    parser.add_argument('--stop-on-divergence', type=int, default=0, metavar='FRAMES',
                        help="stop as soon as PCSX2's match clock is this many frames or more from the port's (the "
                             "match went otherwise), PCSX2's memory kept there: a test ended in minutes, not half an "
                             "hour (0, the default: never)")
    parser.add_argument('--resync', type=int, default=0, metavar='FRAMES',
                        help="from the last screen on, every FRAMES frames: PCSX2's floats that differ from the port's in "
                             "their last bits only set to the port's (the FPU's rounding differs between PCSX2 and the "
                             "console): a long match compared further")
    parser.add_argument('--dump-shots', action='store_true',
                        help="with --dumps: PCSX2's picture at each memory too (it plays a frame: the run after it a "
                             "frame on until lined up again)")
    parser.add_argument('--dumps', help="FRAME[,...]: PCSX2's whole memory at these port frames (run/ram/pcsx2_at_F.bin) "
                                        "and the port's at the end of the frame before (run 2's ram/ram_<F-1>.bin)")
    parser.add_argument('--state-dumps', action='store_true',
                        help="the game's whole memory kept on both sides at the first frame of each screen that follows "
                             "a press (the port's run 2: ram/ram_<frame>.bin; PCSX2's run: ram/pcsx2_<port's frame>.bin, "
                             "read through PINE) and just before each press the random state is given at (the port: "
                             "ram/ram_<press - 1>.bin; PCSX2: ram/pcsx2_press_<press>.bin): to find what differs")
    parser.add_argument('--press-until-taken', action='store_true',
                        help="a press of the match PCSX2's game did not take (still reading the disc) pressed again "
                             "until it does, its lag caught up (an aid to PCSX2, said in the report)")
    parser.add_argument('--resume-at', type=int, metavar='F',
                        help="PCSX2 started from the last checkpoint at or before the port's frame F (made by an earlier "
                             "run with the same program and options), not from the boot")
    parser.add_argument('--no-checkpoints', action='store_true', help='no checkpoint written')
    parser.add_argument('--no-undo-overshoot', action='store_true',
                        help="PCSX2 past a press's frame (an advance that played two frames) left so, not taken back")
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
    parser.add_argument('--pcsx2-shot-later', type=int, default=0, metavar='1',
                        help="PCSX2's screenshot asked once the frame is played (its memory read then), taken a frame later")
    parser.add_argument('--padread', action='store_true', help="state.txt's padread line used even commented out")
    parser.add_argument('--padread-shift', type=int, default=0, metavar='N',
                        help="padread: the port's pad bytes of the frame N after the one PCSX2 plays (a test)")
    parser.add_argument('--fast-return', action='store_true',
                        help='--fast-handover: back to the fast mode after a phase change, once the match\'s clock runs')
    parser.add_argument('--fast-give', action='store_true',
                        help='--fast: at a check apart, the port\'s words of that frame given to PCSX2 (as the detailed mode)')
    parser.add_argument('--fast-random-probe', action='store_true',
                        help='--fast-give: one frame played after each pause, the random state compared (a diagnosis)')
    parser.add_argument('--extra-skip', action='append', metavar='ADDR',
                        help='a game function made to return at once on both sides, beside state.txt\'s skip lines (hex)')
    parser.add_argument('--fast-handover', action='store_true',
                        help='--fast: stopped before the port\'s next phase change, the detailed mode going on from there')
    parser.add_argument('--fast-settle', action='store_true',
                        help='--fast: one frame advance after each pause (a frame\'s end, not within one)')
    parser.add_argument('--fast-by-clock', action='store_true',
                        help='--fast: the port\'s frame of each check found by the match\'s clock, not the frame word')
    parser.add_argument('--padtable-shift', type=int, default=PADTABLE_SHIFT, metavar='N',
                        help="padtable: the clock's entry holds the port's pad bytes of the frame N later")
    parser.add_argument('--why-word', metavar='ADDR[:SIZE]',
                        help="at a stop, the port's last writes to this word (hex) instead of the first stopping one's")
    parser.add_argument('--cp-any-port-env', action='store_true',
                        help="checkpoints shared whatever --port-env (runs that only change the port, from one savestate)")
    parser.add_argument('--shot-paused', action='store_true',
                        help="PCSX2's screenshots asked once the frame is played, PCSX2 paused (its picture standing still)")
    parser.add_argument('--chain-origin', metavar='ADDR@FRAME',
                        help='(set by the bench) the word and frame a cause chain started from')
    parser.add_argument('--auto-base-diffs', metavar='ADDR,...',
                        help='(22/12) with --auto-timer: the words apart in the run without the timer given (a timer '
                             'that makes another word go apart is not kept)')
    parser.add_argument('--watch-read-no-hw', action='store_true',
                        help='(22/12) --pcsx2-watch-read without the hardware registers\' reads (a test)')
    parser.add_argument('--without-timer', metavar='ADDR[,ADDR...]',
                        help='(22/12) timers (state.txt, auto_timers.txt) not given in this run')
    parser.add_argument('--cause-writer', metavar='FN@FRAME',
                        help='(22/12) the chain on a scratchpad store apart: the words its writer FN read apart at FRAME '
                             '(with --trace-fn and --pcsx2-trace of it) followed')
    parser.add_argument('--cause-reg', metavar='REGS@FRAME:RA',
                        help='(22/12) the chain on a value passed in registers: the caller\'s code before RA (with '
                             '--pcsx2-trace and --trace-fn of it), the words it read apart followed')
    parser.add_argument('--store-regs', metavar='ADDR@FRAME:FN-END',
                        help='(21/12) the float registers at each store of a word around the port\'s frame FRAME, '
                             'PCSX2\'s (its trace of FN-END) and the port\'s (PS2X_WRITE_WATCH_REGS), the first store '
                             'apart named with its registers apart')
    parser.add_argument('--spr-writes', metavar='ADDR@FRAME',
                        help='(21/12) a scratchpad word written on both sides during the port\'s frame FRAME: its '
                             'stores in order, PCSX2\'s and the port\'s, set side by side; the first one apart named')
    parser.add_argument('--cycle-log', action='store_true',
                        help='(24/12) the EE\'s busy and idle cycles a vsync, in PCSX2 (cycles.log of its run) and the port '
                             '(PS2X_CYCLE_LOG: "[bench] vsync" lines of port.log)')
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
    parser.add_argument('--trace-fn', metavar='FN@FRAME',
                        help="the words function FN (hex, or all) read in the port's frame FRAME that were already "
                             "apart before it, by function (needs --dumps FRAME)")
    parser.add_argument('--trace', metavar='ADDR@FRAME',
                        help="the trace of a difference: who wrote ADDR (hex) in the port's frame FRAME, what it read "
                             "then, which of those words were already apart (needs --dumps FRAME)")
    parser.add_argument('--advance-wait-pause', action='store_true',
                        help="(the default since 18/12, kept for older commands) after a frame advance, wait until PCSX2 "
                             "is paused again (the frame done)")
    parser.add_argument('--no-limiter', action='store_true',
                        help="PCSX2's frame limiter off (a frame advanced as fast as the PC goes; a test option)")
    parser.add_argument('--no-vsync', action='store_true',
                        help="PCSX2's picture not waited on the screen's refresh (a test option, for speed)")
    parser.add_argument('--advance-press', type=float, default=None, metavar='S',
                        help="seconds the frame advance's button is held (default 0.02 since 18/12, 801/802)")
    parser.add_argument('--advance-fixed-wait', action='store_true',
                        help="the old way: a fixed 0.05 s after each frame advance")
    parser.add_argument('--pad-anchor-keep', type=int, default=None, metavar='N',
                        help="--pad-key read: at a phase change, the old anchor kept when its read for the frame is within "
                             "N reads of a new one (no load between); a test option")
    parser.add_argument('--no-sync-timers', action='store_true',
                        help='the game\'s time counters not given either (by default they are, like the random state)')
    parser.add_argument('--sync-timers', action='store_true',
                        help='without tolerance, the game\'s time counters (state.txt timers) still given: its time '
                             'the same on both sides, every float compared exactly')
    parser.add_argument('--tolerant', action='store_true',
                        help='the old tolerances (floats close, timers and load flags given, words noted): only to '
                             'compare with an old run; the default has none')
    parser.add_argument('--no-tolerance', action='store_true',
                        help='nothing left out (floats exact, no timer or load flag given, no float drift): every '
                             'difference seen; only two heap pointers of each side\'s allocations left out')
    parser.add_argument('--float-drift', type=float, default=None, metavar='REL',
                        help="floats of one sign at most REL apart (relative, e.g. 0.01) left out of the comparison as "
                             "drift, counted in the report: the differences left are the game's logic")
    parser.add_argument('--auto-check', metavar='ADDR@FRAME', help='(the bench\'s own steps) was ADDR apart up to FRAME')
    parser.add_argument('--auto-timer', action='store_true', help='(the bench\'s own steps) the given word kept as a timer if it helps')
    parser.add_argument('--auto-bisect', action='store_true', help='(the bench\'s own steps) the given words halved')
    parser.add_argument('--auto-fast', help='(the bench\'s own steps) the words still possible, the halving way')
    parser.add_argument('--auto-whole', help='(the bench\'s own steps) every float word given at first')
    parser.add_argument('--auto-need', help='(the bench\'s own steps) the words found needed so far')
    parser.add_argument('--auto-lo', help='(the bench\'s own steps) search bound')
    parser.add_argument('--auto-hi', help='(the bench\'s own steps) search bound')
    parser.add_argument('--auto-mid', help='(the bench\'s own steps) the start of the list given')
    parser.add_argument('--auto-set', help='(the bench\'s own steps) the words known to keep the word the same')
    parser.add_argument('--auto-n', help='(the bench\'s own steps) the pieces the set is cut into')
    parser.add_argument('--auto-i', help='(the bench\'s own steps) the piece taken away')
    parser.add_argument('--cycle-words', metavar='ADDR,...',
                        help="with --cycle-log: more words of the game (hexadecimal) written by PCSX2 at each vsync")
    parser.add_argument('--random-give-always', action='store_true',
                        help="(before 25/12) the port's random state written into PCSX2 at every give, not at the first only")
    parser.add_argument('--no-random-give', action='store_true',
                        help="(audit, 24/12) the port's random state and drawn opponent not written into PCSX2, only "
                             "the words apart counted: does the random state go apart by itself?")
    parser.add_argument('--random-give-start', action='store_true',
                        help="(before 26/12, not to be used: Harry) the port's random state written into PCSX2 at the "
                             "first press; by default nothing is given, the console's clock the same on both sides "
                             "from the boot instead (state.txt: the recording's seed, seed lines)")
    parser.add_argument('--give-words', metavar='ADDR[:BYTES],...',
                        help='words given from the port at each compared frame, as the timers (a test of a cause)')
    parser.add_argument('--give-floats', action='store_true',
                        help="a test: the floats a few last bits apart in the checked blocks written from the port's at "
                             "each frame (an aid, counted in the report)")
    parser.add_argument('--pad-key', choices=('clock', 'read', 'logic'), default=None,
                        help="padtable's key: clock (the match's clock, a held clock told apart: SC3's) or read (one pad "
                             "per read of the game, in order: games that skip reads while loading); state.txt "
                             "\"padkey read\" sets a game's default")
    parser.add_argument('--no-padtable', action='store_true', help="state.txt's padtable not used: the virtual pad (a test)")
    parser.add_argument('--no-phasestate', action='store_true', help="state.txt's phasestate not given (a test)")
    parser.add_argument('--phasestate', action='store_true',
                        help="(23/12) state.txt's phasestate given from the port at the fight's start (a test; off by default)")
    parser.add_argument('--phase-first', action='store_true',
                        help="the phase's state given also when PCSX2 got to a phase before the port (a test)")
    parser.add_argument('--no-keep-going', dest='keep_going', action='store_false',
                        help='stop at the first difference (by default: noted, the port\'s values given, the run goes on)')
    parser.add_argument('--clock-check', action='store_true',
                        help="the port's match once more with its clock drifting (PS2X_CLOCK_DRIFT, the bench's engine "
                             "build): a difference whose words the port changes under it alone is told as the game's "
                             "clock's (counted apart, still listed)")
    parser.add_argument('--clock-drift', type=int, default=589824, metavar='CYCLES',
                        help='EE cycles the clock runs ahead at each frame for --clock-check (default 589824, a tenth '
                             'of a frame)')
    parser.add_argument('--pcsx2-version', metavar='SHA',
                        help="with --bench-pcsx2: the bench PCSX2 of that commit (its release bench-<commit>), not the newest")
    parser.add_argument('--events', action='store_true',
                        help="with --bench-pcsx2: the disc's reads on both sides by frame, the first one at another "
                             "time told (a port pass of its own)")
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
    parser.add_argument('--bench-hotkey-shots', action='store_true',
                        help="with --bench-pcsx2: PCSX2's screenshots through its hotkey (not its PINE snapshot)")
    parser.add_argument('--bench-no-lockstep', action='store_true',
                        help="with --bench-pcsx2: frames advanced by pausing and resuming PCSX2 (not its lockstep)")
    parser.add_argument('--bench-snapshot', action='store_true',
                        help="with --bench-pcsx2: PCSX2's screenshots through its PINE op (not the hotkey)")
    parser.add_argument('--port-state-check', metavar='F',
                        help="with --port-follow: a state of the port made at frame F, the pass resumed from it compared "
                             "with the pass from the boot (the EE's memory 30 and 120 frames on)")
    parser.add_argument('--follow-run-on', action='store_true',
                        help="with --port-follow: the port runs its frames to the end, not stopped at the first difference")
    parser.add_argument('--port-full', action='store_true',
                        help="the port's passes played from the boot even with --resume-at (not from its state)")
    parser.add_argument('--bench-vpad', action='store_true',
                        help="with --bench-pcsx2: the game's presses still through the virtual pad (not its PINE op)")
    parser.add_argument('--bench-hotkeys', action='store_true',
                        help="with --bench-pcsx2: frames still advanced through the hotkey (not its PINE op)")
    parser.add_argument('--bench-pcsx2', action='store_true',
                        help="the bench's own PCSX2 (pcsx2/pcsx2-bench.AppImage, fetch_pcsx2.py) instead of the stock one")
    parser.add_argument('--serial-port', action='store_true',
                        help="the port's passes one after the other (by default run 3 and its sync test side by side)")
    parser.add_argument('--no-sync-test', action='store_true', help="without the port's second pass of the match (sync test)")
    parser.add_argument('--no-why', action='store_true', help="at a stop, without the port's pass finding who wrote the word")
    parser.add_argument('--cause-word', metavar='ADDR',
                        help="(the chain) the word a --cause-writer step follows the writer for: not followed again")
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
    global TRIAL
    TRIAL = bool(getattr(args, 'trial', False))
    # (31/12) the rules in front of every result: printed first in each test's output
    rules_ = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'RULES.txt')
    if os.path.isfile(rules_):
        print(''.join(l for l in open(rules_, encoding='utf-8') if not l.startswith('#')), end='', flush=True)
    # (31/12, A949-A954: trials rewrote the measured files when --trial was forgotten) a rule still on trial
    # (TRIAL_RULES: off in the engine, not in PS2X_PCSX2_LIKE) given with --port-env makes the run a trial by itself
    if not TRIAL and any(e.split('=', 1)[0] in TRIAL_RULES for e in (getattr(args, 'port_env', None) or [])):
        TRIAL = True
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
    global FLOAT_DRIFT, NO_TOLERANCE
    FLOAT_DRIFT = args.float_drift
    # (21/12, Harry: the tolerances out, by default) --tolerant only to see an old run's way again
    NO_TOLERANCE = not getattr(args, 'tolerant', False)
    global GAME_RAND
    GAME_RAND = any(e.startswith('PS2X_NO_NATIVE=') and 'libc' in e.split('=', 1)[1].split(',')
                    for e in (getattr(args, 'port_env', None) or []))
    if NO_TOLERANCE:
        FLOAT_DRIFT = None
    PADREAD_FORCE[0] = bool(getattr(args, 'padread', False))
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
                print(f'the bench\'s PCSX2 not fetched ({e}): the one installed used', flush=True)
        if not os.path.isfile(probe.BENCH_APPIMAGE):
            raise SystemExit(f"{probe.BENCH_APPIMAGE} missing (fetch_pcsx2.py)")
        probe.APPIMAGE = probe.BENCH_APPIMAGE
    if getattr(args, 'pcsx2_reference', False) or getattr(args, 'port_follow', False) or \
            getattr(args, 'follow_records', False) or getattr(args, 'known_causes', False):
        ref_lines = []
        state_txt = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
        args.skips = load_skips(state_txt)
        prune_runs(game['runs'])  # (29/12) the new circuit's runs cleaned as the old ones
        if getattr(args, 'known_causes', False):
            known_causes(args, game, ref_lines)
        elif getattr(args, 'follow_records', False):
            follow_all(args, game, ref_lines)
        elif getattr(args, 'port_follow', False):
            port_follow(args, game, ref_lines)
        else:
            pcsx2_reference(args, game, ref_lines)
        print('\n'.join(ref_lines), flush=True)
        return
    if getattr(args, 'pcsx2_record', False):
        # (29/12) a recording made in PCSX2: nothing of the port run, the comparisons' PCSX2 settings only
        state_txt = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
        args.skips, args.seeds = load_skips(state_txt), []
        args.pcsx2_record = args.name
        rec_lines = []
        pcsx2_replay(args, game, [], [], [], rec_lines, {}, '')
        print('\n'.join(rec_lines), flush=True)
        return
    _iop_lines = []
    iop_timing_env(args, game, _iop_lines)  # (29/12) the IOP rules' measured values (never set by hand)
    args._iop_lines = _iop_lines
    prune_runs(game['runs'])
    args.resync_ranges = load_resync(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    folder = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records', args.name)
    if not os.path.isdir(folder):
        raise SystemExit(f'no record: {folder} (port.py --record {args.name})')
    presses, screens = load_record(folder)
    anchors = anchors_of(screens)
    end = max([f + h for f, _, h in presses] + [screens[-1][0]]) + 120
    shots = shot_moments(anchors, end)
    downs = sorted({f for f, _, _ in presses})
    candidates = {f for i, f in enumerate(downs) if i == 0 or f - downs[i - 1] >= GATE_GAP}
    firsts = {next(f for f in downs if locate(anchors, f, strict=True)[0] == k) for k in
              {locate(anchors, f, strict=True)[0] for f in downs}}
    candidates |= firsts  # the first press on each screen: tested too (a still screen waits for its picture)
    # One rule for the menus (15/12, 0.5.0: the Solo book and the character select ready sooner in the port; each of
    # the three ways of placing a press (picture when still, the game's counters, the cursor's words) let some fall
    # before PCSX2 showed it): every press on a menu (a screen of few presses, not a match) waits until PCSX2 shows
    # what the port showed just before it; the counters and the cursor then only put it on its frame.
    menu_presses = {}
    for f in downs:
        menu_presses.setdefault(locate(anchors, f, strict=True)[0], []).append(f)
    menu_downs = {f for fs in menu_presses.values() if len(fs) <= MATCH_PRESSES for f in fs}
    candidates |= menu_downs
    out_dir = os.path.join(game['results'], f'replay_{args.name}')
    if os.path.isdir(out_dir):
        # (17/12) the previous results kept beside, not deleted: replay_<record>.<date of their run>, the newest
        # KEEP_RESULTS - 1 of them
        stamp = time.strftime('%Y%m%d-%H%M%S', time.localtime(os.path.getmtime(out_dir)))
        shutil.move(out_dir, f'{out_dir}.{stamp}')
        old = sorted(d for d in os.listdir(game['results']) if d.startswith(f'replay_{args.name}.'))
        for d in old[:-(KEEP_RESULTS - 1)] if KEEP_RESULTS > 1 else old:
            shutil.rmtree(os.path.join(game['results'], d), ignore_errors=True)
    os.makedirs(out_dir)
    args._record_end = end  # (29/12) the events' pass of a whole run (--full) goes as far
    lines = [f'record {args.name}: {len(presses)} presses, {len(anchors)} screens, {len(shots)} screenshots, up to the '
             f'port\'s frame {end}']
    print(lines[0], flush=True)

    args.skips = load_skips(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    args.seeds = load_seeds(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    args._record_folder = folder
    for extra in getattr(args, 'extra_skip', None) or []:
        # --extra-skip ADDR (19/12, 897-902: the random library's 0x154208, called at 0x12d600 with a count from the
        # performance counters and a timer, advances every generator by a number of steps PCSX2 and the port take
        # otherwise): a skip tried without changing state.txt (its own checkpoints, the option in their key)
        args.skips.append((int(extra, 16), 'extra'))
    if args.skips:
        lines.append('skipped on both sides (state.txt): ' + ', '.join(f'0x{a:x}' for a, _ in args.skips))
    # The port, twice (the same script both times: the runs must be the same).
    script_path = os.path.join(game['runs'], f'replay-{args.name}.txt')
    shutil.copy(os.path.join(folder, 'pad_script.txt'), script_path)
    print('the port, run 1 ...', flush=True)
    # The port's pictures at the presses that may wait, and STILL_BEFORE frames before them (a press on a screen standing
    # still, waiting for it, waits in PCSX2 too; one in a moving match keeps its frame).
    # and the frames beside each screenshot's, to tell which of the port's pictures PCSX2's shows (15/12)
    port_frames = sorted(set(shots) | {f + d for f in shots for d in SHOT_SPAN if d} | candidates
                         | {f - STILL_BEFORE for f in candidates if f > STILL_BEFORE}
                         | {f - 1 for f in args._user_dumps})  # --dumps: the port's picture there too
    run1, screens1 = port_replay(args, game, script_path, end, port_frames, f'replay-{args.name}-1')
    import shots as pictures
    gates = {}  # press frame -> (the port's picture just before it, its fixed parts)
    for f in sorted(candidates):
        a, b = (os.path.join(run1, 'shots', f'frame_{g}.png') for g in (f - STILL_BEFORE, f))
        if os.path.isfile(a) and os.path.isfile(b):
            before = pictures.frame_picture(a)
            at_press = pictures.frame_picture(b)
            mask, share = fixed_parts(before, at_press)
            if share >= (MENU_SHARE if f in menu_downs else FIXED_SHARE):
                gates[f] = (before, mask)
            elif f in menu_downs:  # a menu still fading in in the port too (15/12, the character select's first
                # direction): PCSX2 waits until its picture is as bright as the port's at the press (its fade done)
                from PIL import ImageStat
                gates[f] = ('light', ImageStat.Stat(at_press).mean[0])
    lines.append(f'presses that wait for PCSX2 to be there: {len(gates)} (' + ', '.join(str(f) for f in sorted(gates)) + ')')
    print(lines[-1], flush=True)
    # The game's random state (discover.py): the port's value just before each press on a menu (the first on each
    # screen, those that wait), given to PCSX2 at that press: the same draws (an opponent, a stage).
    random_state = load_state(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    pad_word = load_pad(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    padread = load_padread(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    padtable = load_padtable(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    args._padtick = load_padtick(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    args._padhold = load_padhold(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    args._padlogic = None
    _state = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
    if os.path.isfile(_state):
        for _line in open(_state, encoding='utf-8'):
            _m = re.match(r'padlogic\s+0x([0-9a-fA-F]+)', _line)
            if _m:
                args._padlogic = int(_m.group(1), 16)
    if args.pad_key is None:  # the game's own (state.txt "padkey clock|read"), else by the clock
        args.pad_key = 'clock'
        path = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
        if os.path.isfile(path):
            for line in open(path, encoding='utf-8'):
                m = re.match(r'padkey\s+(clock|read|logic)\b', line)
                if m:
                    args.pad_key = m.group(1)
    if padtable and not padread:
        padread = padtable[:3]  # the buffer watched in the port the same way
    decided = load_decided(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    if random_state and decided:
        random_state = random_state + [{'pointer': None, 'address': a, 'size': n} for a, n in decided]
    sync = sorted(set(firsts) | set(gates)) if random_state else []
    # A menu's cursor: the words that move with every direction on a screen and stay put between them (the port's
    # memory just before and CURSOR_AFTER frames after each), on screens with few directions (a menu, not a match).
    by_screen = {}
    for f, button, hold in presses:
        if button in DIRECTIONS:
            by_screen.setdefault(locate(anchors, f, strict=True)[0], []).append((f, button, hold))
    cursor_frames = set()
    for k, ds in by_screen.items():
        if 2 <= len(ds) <= CURSOR_PRESSES:
            cursor_frames |= cursor_samples(ds)
    if args.resync:  # from the last screen (a match) on, every RESYNC frames
        args.resync_frames = list(range(anchors[-1][0] + args.resync, end - 1, args.resync))
    print('the port, run 2 ...', flush=True)
    # the screens that come soon after a press (a menu's choice, a match after the character select): the random
    # state given at their first frame
    draws = load_draws(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    # The drawn words are given with the random state too (13/12: in an arena fight the computer's cursor walks at
    # random over the characters during the whole character select and its pick is drawn from where it stands: the
    # same random state with its cursor elsewhere still gave another opponent).
    if random_state and draws:
        random_state = random_state + [{'pointer': None, 'address': a, 'size': n} for a, n in draws]
    anchor_random = sorted(k for k in range(1, len(anchors)) if any(
        0 <= anchors[k][0] - f <= ANCHOR_AFTER_PRESS for f, _, _ in presses)) if random_state else []
    # the port's memory on every frame from the last press before such a screen to a little after its first frame:
    # when its draw happens (the drawn words change), and its random state just before
    draw_frames = {}
    if draws:
        for k in anchor_random:
            last = max(f for f, _, _ in presses if f <= anchors[k][0])
            draw_frames[k] = list(range(last, anchors[k][0] + DRAW_WINDOW + 1))
    follow_wanted = {g for f in sync for g in range(f - 1, f + FOLLOW_AFTER)}
    # --match: PCSX2's memory compared with the port's at moments from the last screen on (its presses given the random
    # state, the moments before its screenshots): which of the port's frames it is closest to (the port's memory at the
    # end of the frame before the moment, MATCH_SPAN frames either side), on the words the game changes there.
    match_moments = []
    if args.match is not None:
        start = args.match if args.match > 0 else anchors[-1][0]
        match_moments = sorted({f for f in sync if f >= start} | {f - 1 for f in shots if f - 1 >= start})
    match_ram = {g for m in match_moments for g in range(m - 1 - MATCH_SPAN, m + MATCH_SPAN)}
    # (18/12, C5: run 2 made again at every replay, ~37 s, its memories removed to spare the disk) what the replay
    # draws from run 2's memories (the draws, the menus' cursors, the counters, the random state at the presses, the
    # menus' data) kept beside it (derived.pkl.gz): the next replay with the same pass, the same replay.py and the same
    # options takes them from there, the port not run again. The same values to the byte: computed from the same
    # memories by the same code. Not with the options that read run 2's memories themselves.
    import gzip
    import hashlib
    import pickle
    derived_key = hashlib.sha1(open(os.path.abspath(__file__), 'rb').read() + repr((
        bool(getattr(args, 'no_menu_check', False)), bool(args.follow_all), getattr(args, '_data_region', None),
        state_lines(game))).encode()).hexdigest()
    derived_ok = not (args._user_dumps or args.resync_frames or args.match is not None or args.state_dumps
                      or getattr(args, 'no_cache', False))

    def derived_load(run):
        try:
            with gzip.open(os.path.join(run, 'derived.pkl.gz'), 'rb') as fh:
                data = pickle.load(fh)
            return data if data.get('key') == derived_key else None
        except (OSError, EOFError, pickle.UnpicklingError, AttributeError):
            return None
    run2, screens2 = port_replay(args, game, script_path, end, port_frames, f'replay-{args.name}-2',
                                 accept=(lambda run: derived_load(run) is not None) if derived_ok else None,
                                 ram=sorted({g for f in sync for g in (f - 3, f - 2, f - 1)} | cursor_frames
                                            | {anchors[k][0] for k in anchor_random}
                                            | {f for fs in draw_frames.values() for f in fs} | match_ram
                                            | {f - 1 for f in args._user_dumps}
                                            | {f - 1 for f in args.resync_frames}),
                                 watch=(random_words(random_state) if random_state else []) + (
                                     [(pad_word, 4)] if pad_word is not None else []) + (
                                     [(padread[1], padread[2])] if padread else []),
                                 watch_frames=[] if args.follow_all else [(f - 1, f + FOLLOW_AFTER) for f in sync])
    derived = derived_load(run2) if derived_ok else None
    derived_new = {'key': derived_key}
    if derived is not None:
        print('  (what the replay drew from run 2\'s memories kept: derived.pkl.gz)', flush=True)
    match_words = {}  # moment -> (offsets, {port frame: its values})
    base_ram = ({g for f in sync for g in (f - 3, f - 2, f - 1)} | cursor_frames
                | {anchors[k][0] for k in anchor_random} | {f for fs in draw_frames.values() for f in fs})
    for m in match_moments:
        frames = list(range(m - 1 - MATCH_SPAN, m + MATCH_SPAN))
        paths = [os.path.join(run2, 'ram', f'ram_{g}.bin') for g in frames]
        if not all(os.path.isfile(p) for p in paths):
            lines.append(f'match at the port\'s frame {m}: its memories missing')
            continue
        offsets, datas = dynamic_words(paths)
        match_words[m] = (offsets, {g: [d[o:o + 4] for o in offsets] for g, d in zip(frames, datas)})
        del datas
    for g in match_ram - base_ram:
        try:
            if g not in KEEP_RAM:
                os.remove(os.path.join(run2, 'ram', f'ram_{g}.bin'))
        except OSError:
            pass
    if match_moments:
        lines.append(f'memory matched at {len(match_words)} moments: '
                     + ', '.join(f'{m} ({len(match_words[m][0])} words)' for m in sorted(match_words)))
    args.resync_dir = os.path.join(run2, 'ram')
    args._port_pad = {f: int.from_bytes(blocks[pad_word][:4], 'little') for f, blocks in ranges_by_frame(run2).items()
                      if pad_word is not None and pad_word in blocks}
    args._padread = None
    if padread:
        call, buf, size = padread
        pad_bytes = {f: blocks[buf][:size] for f, blocks in ranges_by_frame(run2).items()
                     if buf in blocks and len(blocks[buf]) >= size}
        args._padread = (call, buf, size, pad_bytes, {'on': False, 'written': 0})
        args._padtable = None if getattr(args, 'no_padtable', False) else padtable
        args._padtable_bytes = pad_bytes
        if args._padtable or getattr(args, 'no_padtable', False):
            args._padread = None  # the table instead of the bench's writes between frames (or the virtual pad alone)
        lines.append(f'padread: the game\'s pad buffer 0x{buf:x} watched in the port at {len(pad_bytes)} frames')
    random_frames = random_by_frame(run2, random_state, None if args.follow_all else follow_wanted) \
        if random_state else {}
    lines.append(f'random state at every frame\'s end in the port\'s run 2: {len(random_frames)} frames')
    random_draw = {}
    mark = len(lines)
    for k, frames in ({} if derived is not None else draw_frames).items():
        previous = None
        for f in frames:
            path = os.path.join(run2, 'ram', f'ram_{f}.bin')
            if not os.path.isfile(path):
                continue
            with open(path, 'rb') as fh:
                memory = fh.read()
            values = [memory[a & 0x1FFFFFF:(a & 0x1FFFFFF) + n] for a, n in draws]
            if previous is not None and values != previous[1] and k not in random_draw:
                random_draw[k] = (draws, state_parts(previous[0], random_state), values, previous[1], f)
                lines.append(f'screen 0x{anchors[k][1]:x}: the port drew at its frame {f} ('
                             + ' '.join(v.hex() for v in previous[1]) + ' -> ' + ' '.join(v.hex() for v in values) + ')')
            if previous is not None and previous[0] != path and not previous[0].endswith(f'ram_{anchors[k][0]}.bin') \
                    and not any(previous[0].endswith(f'ram_{g}.bin') for g in KEEP_RAM):
                try:
                    os.remove(previous[0])
                except OSError:
                    pass
            previous = (path, values)
    if derived is not None:
        random_draw = derived['random_draw']
        lines.extend(derived['lines_draw'])
    derived_new['random_draw'], derived_new['lines_draw'] = random_draw, lines[mark:]
    try:
        layout = ps2_disc.game_memory(game.get('pcsx2', {}).get('iso', ''))
        static_end = layout['end']
        data_start = min((a for n, a, _ in layout['sections'] if n == '.data'), default=layout['start'])
    except (OSError, ValueError):
        static_end, data_start = None, 0x100000
    mark = len(lines)
    if derived is not None:
        cursors = derived['cursors']
        lines.extend(derived['lines_cursors'])
    else:
        cursors = find_cursors(run2, by_screen, lines, static_end, data_start)
    derived_new['cursors'], derived_new['lines_cursors'] = cursors, lines[mark:]
    if static_end:
        args._data_region = (data_start, static_end)  # the analysis at a stop: the game's data
    # The memory kept where no cursor was told apart (looked at by hand), removed elsewhere.
    found_frames = set()
    for k, ds in by_screen.items():
        if any(f in cursors for f, _, _ in ds):
            found_frames |= cursor_samples(ds)
    for f in found_frames - {f - 1 for f in sync}:
        try:
            if f not in KEEP_RAM:
                os.remove(os.path.join(run2, 'ram', f'ram_{f}.bin'))
        except OSError:
            pass
    # The game's counters just before each press given the random state (3 frames in a row in the port): PCSX2 put
    # on the frame whose counters are the port's, not on a picture close enough (13/12: in a match, a picture "close
    # and no longer getting closer" was 1 or 2 frames off, the poses already apart).
    clocks = dict(derived['clocks']) if derived is not None else {}
    derived_new['clocks'] = clocks
    for f in ([] if derived is not None else sync):
        paths = [os.path.join(run2, 'ram', f'ram_{g}.bin') for g in (f - 3, f - 2, f - 1)]
        if all(os.path.isfile(p) for p in paths):
            found = find_clocks(paths)
            if found:
                clocks[f] = found[:CLOCK_WORDS] if len(found) <= CLOCK_WORDS else found[::len(found) // CLOCK_WORDS + 1]
        for g in (f - 3, f - 2):
            try:
                if g not in KEEP_RAM:
                    os.remove(os.path.join(run2, 'ram', f'ram_{g}.bin'))
            except OSError:
                pass
    lines.append(f'the game\'s counters found before {len(clocks)} of {len(sync)} presses')
    # A match (a screen with more than MATCH_PRESSES presses): each of its presses put on the game's own counters, not
    # on the count of PCSX2's frames (13/12: PCSX2's match ran 2 frames behind the port's by its memory, the computer
    # then played otherwise). The counters found before its presses watched at every frame in a third run of the port.
    press_screens = {}
    for f, _, _ in presses:
        press_screens.setdefault(locate(anchors, f, strict=True)[0], []).append(f)
    match_screens = {k for k, fs in press_screens.items() if len(fs) > MATCH_PRESSES}
    match_clock = load_clock(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    check_blocks = load_checks(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    OBSERVE_BLOCKS[:] = load_observes(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    observe_watch = [(a, n) for a, n, _ in OBSERVE_BLOCKS]
    check_values = {}
    timer_blocks = load_timers(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    # (21/12) the game's load flags (state.txt "loaded"): a difference made only of them and of pointers set on one side
    # is a load's timing, not traced first
    LOADED_WORDS.clear()
    global TIMING_FILE
    TIMING_FILE = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'timing_words.txt')
    TIMING_WORDS.clear()
    if os.path.isfile(TIMING_FILE):
        for _l in open(TIMING_FILE, encoding='utf-8'):
            _m = re.match(r'0x([0-9a-fA-F]+)', _l.strip())
            if _m:
                TIMING_WORDS.add(int(_m.group(1), 16))
    _st = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')
    if os.path.isfile(_st):
        for _l in open(_st, encoding='utf-8'):
            _m = re.match(r'loaded\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)', _l)
            if _m:
                LOADED_WORDS.update(range(int(_m.group(1), 16), int(_m.group(1), 16) + int(_m.group(2), 16), 4))
    # (21/12, A118: without them, the fighters' time counters apart from 1382, after the 8 frames PCSX2 played on to
    # the phase of 1377, the camera then) the game's time counters given by default, like the random state: a sync of
    # the time the loads took, not a tolerance; --no-sync-timers to see them apart
    if False and NO_TOLERANCE and not getattr(args, 'no_sync_timers', False):
        # (23/12, Harry: the time counters of state.txt treated as the bench's own, choice B) never given: each one apart
        # is followed (--cause-when: when each side set it, where the shift began)
        # (21/12, 0-cause-then-4c0b90-1290: a float of the intro's animation apart by many last bits, its changes at
        # other frames: the game's time (its count of vertical blanks, PCSX2's loads longer) rather than a computation?)
        # the time counters given like the random state, every float compared exactly
        lines.append(f'--sync-timers: {len(timer_blocks)} time counter(s) of state.txt given (the game\'s time made the '
                     f'same), nothing else left out')
    else:
        # (21/12) no timer, no load flag given: each one's difference seen and traced like any other
        lines.append(f'--no-tolerance: {len(timer_blocks)} timer(s) of state.txt and the bench\'s own not given, no '
                     f'float left out, nothing noted, nothing left out')
        timer_blocks = []
    # (21/12) the time counters the bench found by itself (auto_timers, written by --auto-timer when giving the word
    # made the difference go): kept apart from state.txt, which the bench's updates replace
    if not NO_TOLERANCE or not getattr(args, 'no_sync_timers', False):
        # (21/12, A125: the timers found by the bench left out of the runs without tolerance, the chain finding them
        # again and again) given with the others
        # (23/12, Harry: choice B) the bench's own timers no longer given (auto_timers.txt emptied, never written)
        pass
    if getattr(args, 'without_timer', None):
        # (22/12) --without-timer ADDR,...: timers not given in this run (a test of whether a timer the bench kept
        # changes PCSX2's game: a word of its logic, not a time counter)
        drop = {int(x, 16) for x in args.without_timer.split(',') if x.strip()}
        timer_blocks = [t for t in timer_blocks if t[0] not in drop]
        lines.append(f'--without-timer: ' + ', '.join(f'0x{a:x}' for a in sorted(drop)) + ' not given in this run')
    for w in (getattr(args, 'give_words', None) or '').split(','):
        # (21/12) --give-words ADDR[:BYTES],...: words given from the port at each compared frame, as the timers, for one
        # run (a test of whether a word apart is the cause of a later difference)
        if w.strip():
            a_s, _, n_s = w.strip().partition(':')
            timer_blocks.append((int(a_s, 16), int(n_s, 16) if n_s else 4))
    vblank_words = load_vblank(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    global PHASES
    PHASES = load_phases(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt'))
    # the timers outside the check blocks: watched on their own (8-byte aligned)
    outside_timers = [(t & ~7, ((t & 7) + n + 7) // 8 * 8) for t, n in timer_blocks
                      if not any(b <= t < b + size for b, size in check_blocks)]
    vblank_values = {}
    clock_values = {}
    # (28/12, A688: a trace of PCSX2 up to the port's 18272 ran the port four times, 6 minutes each) a test that only
    # traces or watches PCSX2 (--pcsx2-trace, --pcsx2-watch-read) up to --until: no match clock, sync test or menus pass
    trace_only = bool((getattr(args, 'pcsx2_trace', None) or getattr(args, 'pcsx2_watch_read', None))
                      and getattr(args, 'until', None))
    if trace_only:
        args.no_menu_check = True
        args.no_sync_test = True
        print('a trace of PCSX2 alone (--until): the port\'s match clock, sync test and menus passes left out', flush=True)
    if match_clock and match_screens and not trace_only:
        # from the match screen's first frame (14/12: from its first press only, PCSX2 11 frames behind by its loads at
        # that press had no earlier frame of the port to be caught up to)
        first = min(anchors[k][0] for k in match_screens)
        a, size = match_clock
        print('the port, run 3 (the match\'s clock) ...', flush=True)
        watch3 = [(a & ~3, 4)] + check_blocks + [(w & ~7, 8) for w in vblank_words] + outside_timers + observe_watch
        # (20/12, Harry: the tests faster) the sync test's pass made at the same time as run 3, side by side
        sync_job = None
        if not getattr(args, 'no_sync_test', False) and check_blocks and not getattr(args, 'serial_port', False):
            import concurrent.futures
            pool = concurrent.futures.ThreadPoolExecutor(max_workers=1)
            sync_job = pool.submit(port_replay, args, game, script_path, end, shots, f'replay-{args.name}-3b',
                                   watch=watch3, watch_frames=[(first - 4, end)])
            pool.shutdown(wait=False)
        run3, _ = port_replay(args, game, script_path, end, shots, f'replay-{args.name}-3',
                              watch=watch3, watch_frames=[(first - 4, end)])
        for f, found in ranges_by_frame(run3).items():
            if check_blocks:
                check_values[f] = {b: found[b] for b, _ in check_blocks + outside_timers + observe_watch if b in found}
            if vblank_words and all((w & ~7) in found for w in vblank_words):
                vblank_values[f] = [int.from_bytes(found[w & ~7][w & 7:(w & 7) + 4], 'little') for w in vblank_words]
            if (a & ~3) in found:
                data = found[a & ~3]
                clock_values[f] = int.from_bytes(data[a & 3:(a & 3) + size], 'little')
        lines.append('match screens ' + ', '.join(f'0x{anchors[k][1]:x}' for k in sorted(match_screens))
                     + f': the clock 0x{a:x} watched at {len(clock_values)} frames')
        # Sync test (GGPO's, 16/12): the port's match twice, the same blocks frame by frame, before PCSX2 is blamed
        if not getattr(args, 'no_sync_test', False) and check_blocks:
            print('the port, run 3 again (sync test) ...', flush=True)
            if sync_job is not None:
                run3b, _ = sync_job.result()
            else:
                run3b, _ = port_replay(args, game, script_path, end, shots, f'replay-{args.name}-3b',
                                       watch=watch3, watch_frames=[(first - 4, end)])
            again = ranges_by_frame(run3b)
            first_apart = None
            for f in sorted(check_values):
                found = again.get(f, {})
                if any(found.get(b) is not None and found.get(b) != data for b, data in check_values[f].items()):
                    first_apart = f
                    break
            lines.append('sync test: the port\'s two passes of the match '
                         + (f'apart from its frame {first_apart}: the port itself not deterministic there'
                            if first_apart is not None else f'the same at all {len(check_values)} frames'))
        # Clock check (18/12, A1: the victory camera one frame apart, the game's wait for its frame timed on the
        # console's clock, T3): the port's match once more, its clock read running ahead (PS2X_CLOCK_DRIFT), the same
        # blocks watched; the words the port changes under that alone are the clock's. A difference with PCSX2 made of
        # such words only is told as the clock's, for any game: the port's time is the PC's, PCSX2's the console's
        # counted cycle by cycle, never the same numbers.
        args._clock_words = {}
        if getattr(args, 'clock_check', False) and check_blocks:
            print('the port, run 3c (its clock drifting: the clock check) ...', flush=True)
            saved_env = list(getattr(args, 'port_env', None) or [])
            try:
                args.port_env = saved_env + [f'PS2X_CLOCK_DRIFT={first - 4}:{args.clock_drift}']
                run3c, _ = port_replay(args, game, script_path, end, shots, f'replay-{args.name}-3c',
                                       watch=[(a & ~3, 4)] + check_blocks + [(w & ~7, 8) for w in vblank_words]
                                       + outside_timers + observe_watch,
                                       watch_frames=[(first - 4, end)])
            finally:
                args.port_env = saved_env
            drifted = ranges_by_frame(run3c)
            first_moved = None
            for f in sorted(check_values):
                moved = {}
                for b, data in check_values[f].items():
                    other = drifted.get(f, {}).get(b)
                    if other is None or other == data:
                        continue
                    words = {i for i in range(0, min(len(data), len(other)) - 3, 4) if data[i:i + 4] != other[i:i + 4]}
                    if words:
                        moved[b] = words
                if moved:
                    args._clock_words[f] = moved
                    first_moved = f if first_moved is None else first_moved
            lines.append(f'clock check (the port\'s clock {args.clock_drift} cycles ahead more at each frame from '
                         f'{first - 4}): '
                         + (f'its values moved at {len(args._clock_words)} frame(s), the first {first_moved}'
                            if args._clock_words else 'its values the same at every frame: nothing of the match on '
                                                      'the clock'))
        # The port's whole memory at each frame a phase word changes in the match (state.txt "phasestate"): what
        # PCSX2 is given when it reaches that phase later (check_state)
        # (23/12, Harry's choice B: nothing of the port's given to PCSX2) state.txt's phasestate given only on
        # --phasestate (a test); by default PCSX2 keeps its own state at the fight's start
        args._phase_state = ([] if getattr(args, 'no_phasestate', False) or not getattr(args, 'phasestate', False) else
                             load_phase_state(os.path.join(os.path.dirname(game['path']), game['game']['key'], 'state.txt')))
        args._phase_ram = {}
        phase_frames = set()
        for p_address, p_size in PHASES:
            before = None
            for f in sorted(check_values):
                value = None
                for b, data in check_values[f].items():
                    if b <= p_address < b + len(data):
                        value = data[p_address - b:p_address - b + p_size]
                if value is not None and before is not None and value != before:
                    phase_frames.add(f)
                before = value if value is not None else before
        if args._phase_state and phase_frames:
            print('the port, run 5 (its memory at the match\'s phase changes) ...', flush=True)
            run5, _ = port_replay(args, game, script_path, end, shots, f'replay-{args.name}-5', ram=sorted(phase_frames))
            args._phase_ram = {f: os.path.join(run5, 'ram', f'ram_{f}.bin') for f in phase_frames
                               if os.path.isfile(os.path.join(run5, 'ram', f'ram_{f}.bin'))}
            lines.append('the match\'s phase changes in the port: ' + ', '.join(str(f) for f in sorted(phase_frames))
                         + f' ({len(args._phase_ram)} memories kept)')
    random_at, random_anchor = {}, {}
    # A0 (14/12): the menus checked too, press by press: the game's data as the port had it before each press of the
    # screens before the match, compared with PCSX2's at the same press (menu_check)
    menu_refs = {}
    first_match = min((anchors[k][0] for k in match_screens), default=10 ** 9)
    # A0 frame by frame (15/12): the menus' own counters (MENU_COUNTERS) and their cursors' words at their address,
    # watched at every frame of the screens before the match in a port pass of their own; PCSX2 compared with them at
    # each frame it plays there (menu_frame_check), lined up on the screen's counter.
    menu_words = sorted(set(MENU_COUNTERS) | {a for c in (cursors or {}).values() for a in c['words'] if isinstance(a, int)})
    args._menu_frames = {}
    if menu_words and first_match < 10 ** 9 and not getattr(args, 'no_menu_check', False):
        print('the port, run 4 (the menus frame by frame) ...', flush=True)
        menu_start = min(anchors[k][0] for k in range(len(anchors)))
        run4, _ = port_replay(args, game, script_path, first_match, [], f'replay-{args.name}-4',
                              watch=[(a & ~3, 4) for a in menu_words], watch_frames=[(menu_start, first_match)])
        by_frame = ranges_by_frame(run4)
        args._menu_frames = {f: {a: int.from_bytes(v[a & 3:(a & 3) + 4] if len(v) >= 4 else v, 'little')
                                 for a in menu_words for b, v in [(a & ~3, blocks.get(a & ~3, b''))] if v}
                             for f, blocks in by_frame.items() if f < first_match}
        lines.append(f'A0, the menus frame by frame: {len(menu_words)} word(s) watched in the port at '
                     f'{len(args._menu_frames)} frames')
    d_lo, d_hi = getattr(args, '_data_region', None) or DATA_REGION
    if random_state and derived is not None:
        random_at, menu_refs, random_anchor = derived['random_at'], derived['menu_refs'], derived['random_anchor']
    if random_state:
        for f in ([] if derived is not None else sync):
            path = os.path.join(run2, 'ram', f'ram_{f - 1}.bin')
            if os.path.isfile(path) and f < first_match and not getattr(args, 'no_menu_check', False):
                with open(path, 'rb') as fh:
                    fh.seek(d_lo)
                    menu_refs[f] = fh.read(d_hi - d_lo)
            if os.path.isfile(path):
                random_at[f] = state_parts(path, random_state)
                # (26/12, A533: --cause-when at a press's frame found the port's memory before it removed here)
                if not args.state_dumps and f - 1 not in KEEP_RAM:
                    os.remove(path)
        for k in ([] if derived is not None else anchor_random):  # at the first frame of the screens reached by a press
            path = os.path.join(run2, 'ram', f'ram_{anchors[k][0]}.bin')
            if os.path.isfile(path):
                random_anchor[k] = state_parts(path, random_state)
                if k in random_draw:  # its draw is held and checked, never written over (a wrong draw stays visible)
                    random_anchor[k] = [(part, data) for part, data in random_anchor[k]
                                        if (part['address'], part['size']) not in draws]
                if not args.state_dumps and anchors[k][0] not in KEEP_RAM:
                    os.remove(path)
        lines.append('random state ' + ', '.join(describe_part(p) for p in random_state) +
                     f': given to PCSX2 at {len(random_at)} presses')
    derived_new.update(random_at=random_at, menu_refs=menu_refs, random_anchor=random_anchor)
    if derived_ok and derived is None:
        try:
            with gzip.open(os.path.join(run2, 'derived.pkl.gz'), 'wb', compresslevel=3) as fh:
                pickle.dump(derived_new, fh)
        except OSError as e:
            lines.append(f'(run 2\'s derived data not kept: {e})')
    elif not random_state:
        lines.append('random state not known (discover.py): PCSX2 draws its own')
    else:
        # (22/12: said "not known" when run 2's derived data was reused, the state given all the same)
        lines.append(f'random state given to PCSX2 at {len(random_at)} presses (run 2\'s derived data reused)')
    print(lines[-1], flush=True)
    same_screens = screens1 == screens2
    differ, absent = [], []
    for f in shots:
        a, b = (os.path.join(r, 'shots', f'frame_{f}.png') for r in (run1, run2))
        if not (os.path.isfile(a) or os.path.isfile(b)):
            absent.append(f)  # (20/12) outside the passes (resumed from a state, stopped at --until): not compared
        elif not (os.path.isfile(a) and os.path.isfile(b)) or open(a, 'rb').read() != open(b, 'rb').read():
            differ.append(f)
    n_shots = len(shots) - len(absent)
    determinism = ('the port\'s two runs: ' + ('the same screens' if same_screens else 'NOT the same screens') + '; '
                   + (f'{n_shots} of {n_shots} pictures the same to the bit' if not differ else
                      f'pictures differing at frames {differ}')
                   + (f' ({len(absent)} outside the passes)' if absent else ''))
    lines.append(determinism)
    print(determinism, flush=True)
    # A third run (the match's clock) told apart too: the port is not always the same (14/12: one run in four or five
    # went otherwise in the match, at another frame each time: a defect of the port, told here). The pictures compared
    # with PCSX2's are those two runs agree on.
    reference = run1
    if match_clock and match_screens and not trace_only:
        in_passes = [f for f in shots if f not in absent]

        def same(r1, r2):
            return all(os.path.isfile(os.path.join(r, 'shots', f'frame_{f}.png')) for r in (r1, r2) for f in in_passes) \
                and all(open(os.path.join(r1, 'shots', f'frame_{f}.png'), 'rb').read()
                        == open(os.path.join(r2, 'shots', f'frame_{f}.png'), 'rb').read() for f in in_passes)
        agree = {(1, 2): not differ, (1, 3): same(run1, run3), (2, 3): same(run2, run3)}
        if not all(agree.values()):
            odd = next((n for n in (1, 2, 3) if all(not v for k, v in agree.items() if n in k)
                        and any(v for k, v in agree.items() if n not in k)), None)
            lines.append('the port\'s pictures differ between runs ' + ', '.join(
                f'{a} and {b} {"agree" if v else "differ"}' for (a, b), v in agree.items())
                + (f' (run {odd}\'s: the other two are the reference)' if odd else '')
                + ': NOT DETERMINISTIC, to trace (29/12: two runs of the same build must give the same pictures; the '
                'captures are named by the picture\'s own frame since then, so a difference is the port\'s, not the capture\'s)')
            if odd == 1:
                reference = run2
            print(lines[-1], flush=True)
            # (19/12, E16, 961: run 1's 4042 and 4043 run 2's 4043 and 4044, 4044 the same: a picture now and then
            # captured a frame off, never the same frames twice) each picture taken from the two runs that agree on
            # it, into the reference's folder; told whether the odd one is a neighbouring frame's picture
            def pic(r, f):
                path = os.path.join(r, 'shots', f'frame_{f}.png')
                return open(path, 'rb').read() if os.path.isfile(path) else None
            fixed, off = [], []
            for f in shots:
                v = [pic(r, f) for r in (run1, run2, run3)]
                if None in v or v[0] == v[1] == v[2]:
                    continue
                maj = next((x for x in v if v.count(x) >= 2), None)
                if maj is None:
                    continue
                odd_i = next(i for i, x in enumerate(v) if x != maj)
                odd_r = (run1, run2, run3)[odd_i]
                if any(pic(odd_r, g) == maj for g in (f - 1, f + 1)) or any(
                        v[odd_i] == pic(r, g) for r in (run1, run2, run3) if r != odd_r for g in (f - 1, f + 1)):
                    off.append(f)
                if pic(reference, f) != maj:
                    with open(os.path.join(reference, 'shots', f'frame_{f}.png'), 'wb') as fh:
                        fh.write(maj)
                    fixed.append(f)
            if fixed or off:
                lines.append(f'the port\'s pictures: {len(fixed)} taken from the two runs agreeing on them '
                             f'({fixed[:12]}); a run\'s picture a neighbouring frame\'s at {off[:12]}: NOT DETERMINISTIC '
                             f'(a run a frame ahead or behind there), to trace')
                print(lines[-1], flush=True)
    rec_anchors = anchors_of(screens1)
    if [s for _, s in rec_anchors] != [s for _, s in anchors]:
        lines.append('the replay did not go through the recording\'s screens: ' +
                     ' '.join(f'0x{s:x}' for _, s in rec_anchors) + ' (recorded: ' +
                     ' '.join(f'0x{s:x}' for _, s in anchors) + ')')

    pad_trace = []
    print('PCSX2 ...', flush=True)
    args._press_frames = sorted({f for f, _, _ in presses})  # (21/12) loads happen after presses: the load check
    run_p, taken, seen = pcsx2_replay(args, game, presses, anchors, shots, lines, gates, os.path.join(reference, 'shots'),
                                      random_at, cursors, random_anchor, random_draw, random_frames, clocks,
                                      match_words, (match_clock, clock_values, match_screens), pad_word,
                                      pad_trace, (check_blocks, check_values, timer_blocks, vblank_words, vblank_values),
                                      (menu_refs, (d_lo, d_hi)) if menu_refs else None)
    if getattr(args, '_diverged', None) and getattr(args, '_lined', None):
        analyse_stop(args, game, script_path, lines, timer_blocks)
    if getattr(args, 'trace', None):
        trace_difference(args, game, script_path, lines, run_p, run2)
    if getattr(args, 'trace_fn', None):
        trace_reads(args, game, script_path, lines, run_p, run2)
    if getattr(args, 'spr_writes', None):
        spr_writes(args, game, script_path, lines, run_p, run2)
    if getattr(args, 'cause_when', None):
        cause_when(args, game, script_path, lines, run_p, run2)
    if getattr(args, 'cause_history', None):
        cause_history(args, lines, run_p, run2)
    if getattr(args, 'store_regs', None):
        store_regs(args, game, script_path, lines, run_p, run2)
    tpath_ = (getattr(args, '_trace_state', None) or {}).get('path')
    if tpath_ and os.path.isfile(tpath_):
        # (22/12, Harry: done by the bench, not by hand) the port's own arithmetic on PCSX2's traced operands
        import arith_check
        got = arith_check.check(tpath_, getattr(args, 'game', None))
        lines.extend(got)
        m_ = re.search(r'(\d+) apart', got[0]) if got and got[0].startswith('ARITH: the port') else None
        args._arith_apart = int(m_.group(1)) if m_ else None
    if getattr(args, 'cause', None):
        trace_cause(args, game, script_path, lines, run_p, run2, timer_blocks)
        auto_after_cause(args, game, lines)
    follow_register(args, lines)
    if getattr(args, 'auto_check', None):
        auto_check(args, game, lines)
    if getattr(args, 'events', False):
        events_beside(args, game, script_path, lines)
    cards_beside(run_p, run2, lines)
    if pad_word is not None and pad_trace:
        # The pad as the game saw it, both sides: its changes in order, and the frames between them (the same gaps:
        # each press reached the game at the same spacing; another gap: where the presses' timing went apart).
        port_pad = sorted((f, int.from_bytes(found[pad_word][:4], 'little'))
                          for f, found in ranges_by_frame(run2).items() if pad_word in found)
        first = pad_trace[0][0]
        pcsx2_changes = transitions(sorted(set(pad_trace)))
        port_changes = [c for c in transitions(port_pad)]
        if getattr(args, '_padreads', None):
            # (21/12) also in PCSX2's run folder: each run's own, a bad run's kept beside a good one's
            for d_ in (out_dir, run_p):
                with open(os.path.join(d_, 'padreads.txt'), 'w', encoding='utf-8') as fh:
                    fh.write('PCSX2 frame, pad seen by the game, the stub\'s read count, the game\'s logic count '
                             '(padlogic)\n')
                    fh.write('\n'.join(f'{f} {v:08x} {c} {r}' for f, v, c, r in args._padreads) + '\n')
                    rc_ = getattr(args, '_readcheck', [])
                    if rc_:
                        fh.write('reads checked (PCSX2 frame, read, the port\'s frame, right):\n'
                                 + '\n'.join(f'{f} {i} {g} {ok}' for f, i, g, ok in rc_) + '\n')
            rc = getattr(args, '_readcheck', [])
            if rc:
                wrong = [x for x in rc if x[3] is False]
                lines.append(f'pad reads checked: {len(rc)}, the port\'s bytes of the right frame at '
                             f'{sum(1 for x in rc if x[3])}, wrong at {len(wrong)}, unknown at '
                             f'{sum(1 for x in rc if x[3] is None)}' + (': ' + ', '.join(
                                 f'PCSX2 {f} read {i} (the port\'s {g})' for f, i, g, _ in wrong[:20]) if wrong else ''))
        with open(os.path.join(out_dir, 'pad.txt'), 'w', encoding='utf-8') as fh:
            fh.write('PCSX2 (its frame, pad):\n' + '\n'.join(f'{f} {v:08x}' for f, v in pcsx2_changes)
                     + '\nport (its frame, pad):\n' + '\n'.join(f'{f} {v:08x}' for f, v in port_changes) + '\n')
        # paired by value in order, from the port's change that has PCSX2's first value
        # From the match's lining up when there is one (15/12, test 536: paired from the menus, the first pair
        # already other buttons, the match's gaps never compared): each side's changes from there
        lined_port = getattr(args, '_lined', None)
        lined_pcsx2 = getattr(args, '_lined_pcsx2', None)
        if lined_port and lined_pcsx2:
            pcsx2_changes = [c for c in pcsx2_changes if c[0] >= lined_pcsx2] or pcsx2_changes
            port_changes = [c for c in port_changes if c[0] >= lined_port] or port_changes
        # Resumed from a checkpoint (16/12, test 605): PCSX2's trace starts there, so the port's too (paired from the
        # port's first change of the same value in the menus otherwise: 'not the same buttons' at once)
        resumed_at = getattr(args, '_resumed_at', None)
        if resumed_at:
            port_changes = [c for c in port_changes if c[0] >= resumed_at - 2] or port_changes
        start = next((i for i, (_, v) in enumerate(port_changes) if v == pcsx2_changes[0][1]), None)
        report = []
        if start is not None:
            for n, ((pf, pv), (qf, qv)) in enumerate(zip(pcsx2_changes, port_changes[start:])):
                if pv != qv:
                    report.append(f'pad change {n}: PCSX2 {pv:08x} at {pf}, the port {qv:08x} at {qf}: not the same '
                                  'buttons any more')
                    break
                if n:
                    gap_p, gap_q = pf - pcsx2_changes[n - 1][0], qf - port_changes[start + n - 1][0]
                    if gap_p != gap_q:
                        report.append(f'pad change {n} ({pv:08x}): {gap_p} frames after the one before in PCSX2, '
                                      f'{gap_q} in the port (the port\'s frame {qf})')
        # The divergence told apart (15/12): a press the game saw at another spacing than the port's game, before the
        # divergence, is the bench's (a press placed wrong), not the port's
        diverged = getattr(args, '_diverged', None)
        if diverged and report:
            lined_at = getattr(args, '_lined', None) or 0
            # both changes of the gap in the lined-up match (15/12, test 522: the match's first press, its gap from the
            # last menu press told as the bench's)
            before = [r for r in report if (m := re.search(r"(\d+) in the port \(the port's frame (\d+)\)", r))
                      and lined_at <= int(m.group(2)) - int(m.group(1)) and int(m.group(2)) <= diverged[1]]
            # (from the match's lining up only: in the menus a press waits for PCSX2's picture, its spacing another)
            if before:
                lines.append(f'THE BENCH, likely: a press reached PCSX2\'s game at another spacing than the port\'s '
                             f'before the divergence at {diverged[1]} ({before[-1]})')
        # (17/12, tests 727-733: PCSX2's frame advance makes the game read its pad twice in a frame then not at all,
        # its logic count still one a frame, 937 from the port's at 1600-1603; the pad above is seen once a frame, the
        # second read's: gaps 0/1 frame off and a press of one frame "lost" that the game did read) the reads' own
        # check is the one to trust; these gaps are the pad seen at PCSX2's frames
        lines.append(f'pad seen by the game at PCSX2\'s frames (not each read) from its frame {first}: '
                     f'{len(pcsx2_changes)} changes; '
                     + (f'{len(report)} gap(s) not the same (pad.txt)' if report else 'the same gaps as the port\'s'))
        lines += report[:40]
    pcsx2_scenes = ' '.join(f'0x{s:x}@{f}' for f, s in seen)
    lines.append(f'PCSX2\'s screens: {pcsx2_scenes}')

    # Side by side: PCSX2 and the port's run 1, at each moment.
    from PIL import Image, ImageDraw
    w, h = 640, 480
    for n, f in enumerate(shots, 1):
        port_path = os.path.join(reference, 'shots', f'frame_{f}.png')
        if f not in taken or not os.path.isfile(port_path):
            lines.append(f'screenshot {n} (port frame {f}): missing on a side')
            continue
        k, delta = locate(anchors, f)
        sheet = Image.new('RGB', (2 * w, h + 24), (25, 25, 25))
        d = ImageDraw.Draw(sheet)
        with Image.open(taken[f][1]) as im:
            sheet.paste(im.convert('RGB').resize((w, h)), (0, 24))
        # Which of the port's pictures at f - 4..f + 1 (SHOT_SPAN) PCSX2's is closest to (15/12: the poses a frame apart at 1547
        # with the port's captures right: PCSX2's screenshot may show another frame than the one its memory is at)
        closest, best = f, None
        try:
            from PIL import ImageChops, ImageStat
            with Image.open(taken[f][1]) as theirs:
                theirs = theirs.convert('L').resize((160, 120))
                scores = {}
                for g in [f + d for d in SHOT_SPAN]:
                    path_g = os.path.join(reference, 'shots', f'frame_{g}.png')
                    if not os.path.isfile(path_g):
                        continue
                    with Image.open(path_g) as mine:
                        scores[g] = ImageStat.Stat(ImageChops.difference(
                            theirs, mine.convert('L').resize((160, 120)))).mean[0]
                if scores:
                    g = min(scores, key=scores.get)  # the closest; f kept unless another is clearly closer
                    closest = g if f not in scores or scores[g] < scores[f] - 0.5 else f
                    best = scores[closest]
        except (OSError, ValueError):
            pass
        if closest != f:
            lines.append(f'screenshot at the port\'s frame {f}: PCSX2\'s picture closest to the port\'s frame {closest} '
                         f'(its picture {abs(closest - f)} frame(s) {"before" if closest < f else "after"} its memory\'s)')
        # (16/12, test 645 at 3647: the water and the camera a frame apart on the sheet) the port's picture set beside
        # PCSX2's is the one PCSX2's shows (its screenshot is taken while a frame is played: the picture of the frame
        # before or after its memory's); the memory is still compared at f, the sheet's title says both
        shown_path = os.path.join(reference, 'shots', f'frame_{closest}.png') if closest != f else port_path
        with Image.open(shown_path if os.path.isfile(shown_path) else port_path) as im:
            sheet.paste(im.convert('RGB').resize((w, h)), (w, 24))
        # In a match: which of the port's frames PCSX2's game was at when its screenshot was taken (the match's
        # clock, read then), beside the port's own frame: the same state, or so many frames apart (14/12: a pose
        # "a frame or two off" could not be told apart from the captures' own timing by eye)
        state = ''
        clock = taken[f][2] if len(taken[f]) > 2 else None
        memory = taken[f][3] if len(taken[f]) > 3 else None
        if memory is not None:
            # By the fighters' memory, not the clock (14/12: the clock the same, the poses not: the match had gone
            # otherwise already)
            n_differ, g = memory
            if n_differ == 0:
                state = ' - fighters\' memory the SAME as the port\'s'
            elif g is not None:
                state = f' - fighters\' memory the port\'s of frame {g} ({g - f:+d})'
            else:
                state = f' - fighters\' memory DIFFERENT ({n_differ} words; no port frame near it)'
            lines.append(f'screenshot at the port\'s frame {f}:{state[2:]}')
        elif clock is not None and f in clock_values and anchors[k][0] <= f:
            near = [g for g in range(f - 6, f + 7) if clock_values.get(g) == clock]
            if near:
                g = min(near, key=lambda x: abs(x - f))
                state = (' - same game state' if g == f else f' - game state of the port\'s frame {g} ({g - f:+d})')
                lines.append(f'screenshot at the port\'s frame {f}: PCSX2\'s clock {clock}, the port\'s {clock_values[f]}'
                             f'{state}')
            else:
                state = f' - clock {clock}, the port\'s {clock_values[f]}: NOT the same state'
                lines.append(f'screenshot at the port\'s frame {f}: PCSX2\'s clock {clock}, the port\'s '
                             f'{clock_values[f]}, none of its frames near it: the match went otherwise')
        if closest != f:
            state += f' - picture closest to the port\'s {closest}'
        d.text((6, 5), f'PCSX2 frame {taken[f][0]}{state}', fill=(255, 255, 0) if closest == f else (255, 160, 60))
        # The frame the port's picture really shows (port.py's shots/frames.json, lockstep: its own frame): another
        # one than asked said on the plate in red, so a pose a frame off is not taken for the game's (15/12)
        shown_frame = f
        try:
            with open(os.path.join(reference, 'shots', 'frames.json'), encoding='utf-8') as fh:
                shown_frame = json.load(fh).get(f'frame_{f}', f)
        except (OSError, ValueError):
            pass
        if shown_frame != f:
            d.text((w + 6, 5), f'port frame {shown_frame}, NOT {f} (screen 0x{anchors[k][1]:x} + {delta})',
                   fill=(255, 80, 80))
            lines.append(f'screenshot at the port\'s frame {f}: the port\'s picture is its frame {shown_frame}')
        elif closest != f:
            d.text((w + 6, 5), f'port frame {closest}: the picture PCSX2\'s shows (memories compared at {f})',
                   fill=(255, 160, 60))
        else:
            d.text((w + 6, 5), f'port frame {f} (screen 0x{anchors[k][1]:x} + {delta})', fill=(255, 255, 0))
        name = f'{n:02d}_screen{anchors[k][1]:x}_{delta}.png'
        sheet.save(os.path.join(out_dir, name))
        lines.append(f'screenshot {n}: {name}')
    lines.append(f'PCSX2 run: {run_p}\nport runs: {run1}, {run2}')
    with open(os.path.join(out_dir, 'replay.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    with open(os.path.join(out_dir, 'determinism.txt'), 'w', encoding='utf-8') as f:
        f.write(determinism + '\n')
    print('\n'.join(lines[1:]))
    print(f'written: {out_dir}')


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

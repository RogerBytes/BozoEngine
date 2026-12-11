"""The bench's routes: where to go in a game, written once for both runs (PCSX2's and the port's), anchored on the game's
own screens rather than on frame numbers (loads differ: the same press lands at different frames in each, and a screen
may take a press later in one than in the other).

A route is a text file, one command a line ('#' starts a comment):

    screen 0x6            wait until the game is on this screen (at once if it already is); "within N": give up
                          after N frames (default 3000)
    wait 30               let N game frames go by
    press START           press a button (held 6 frames), "press CROSS 10" held 10 frames
    press START until change
                          press, and press again every 30 frames until the screen changes (a screen that takes
                          presses only once it has loaded: sooner in the port than in PCSX2); "every N" and
                          "within N" (default 3000) after it: "press CROSS 10 until change every 20 within 600"
    shot title            a screenshot, named, in both runs
    shot title still      the same, once the picture has stopped changing (a fade, a load, an animation coming to
                          rest): screenshots taken one after the other until two in a row are nearly the same, the
                          last one kept; within 600 frames (the last one taken then, noted). Both runs show the same
                          moment that way, whatever their loads

The buttons: CROSS, CIRCLE, SQUARE, TRIANGLE, L1, R1, L2, R2, L3, R3, SELECT, START, UP, DOWN, LEFT, RIGHT.
PCSX2 follows a route live (probe.py reads the screen through PINE and presses with the virtual pad). The port has no
live reading yet: port.py finds each press's frame from the port's own log, run again after each new press
(deterministic: the frames before a press are the same every time), then writes the port's pad script. bench.py does
not use that search: the port follows what PCSX2 did (port.py --follow), so both show the same moments of the game.
"""
import re

BUTTONS = ['CROSS', 'CIRCLE', 'SQUARE', 'TRIANGLE', 'L1', 'R1', 'L2', 'R2', 'L3', 'R3', 'SELECT', 'START',
           'UP', 'DOWN', 'LEFT', 'RIGHT']
DEFAULT_HOLD = 6
DEFAULT_WITHIN = 3000
DEFAULT_EVERY = 30
STILL_WITHIN = 600   # frames a "shot ... still" waits at most for the picture to stop changing
STILL_STEP = 20      # frames between its screenshots in the port's run
STILL_CLEAR = 0.02   # two pictures are "nearly the same" when less than this share of them differs clearly


class RouteError(Exception):
    pass


def load(path):
    """The route's steps: ('screen', scene, within), ('wait', frames), ('press', button, held),
    ('press_until', button, held, every, within), ('shot', name, still)."""
    steps = []
    for number, raw in enumerate(open(path, encoding='utf-8'), 1):
        line = raw.split('#', 1)[0].split()
        if not line:
            continue
        word, args = line[0].lower(), line[1:]
        try:
            if word == 'screen':
                within = DEFAULT_WITHIN
                if len(args) == 3 and args[1].lower() == 'within':
                    within = int(args[2])
                elif len(args) != 1:
                    raise ValueError
                steps.append(('screen', int(args[0], 0), within))
            elif word == 'wait' and len(args) == 1:
                steps.append(('wait', int(args[0])))
            elif word == 'press' and args and args[0].upper() in BUTTONS:
                button, rest = args[0].upper(), [a.lower() for a in args[1:]]
                held = DEFAULT_HOLD
                if rest and rest[0].isdigit():
                    held = int(rest.pop(0))
                if not rest:
                    steps.append(('press', button, held))
                else:
                    if rest[:2] != ['until', 'change']:
                        raise ValueError
                    rest = rest[2:]
                    every, within = DEFAULT_EVERY, DEFAULT_WITHIN
                    while rest:
                        if len(rest) < 2 or rest[0] not in ('every', 'within'):
                            raise ValueError
                        if rest[0] == 'every':
                            every = int(rest[1])
                        else:
                            within = int(rest[1])
                        rest = rest[2:]
                    if every <= held:
                        raise ValueError
                    steps.append(('press_until', button, held, every, within))
            elif word == 'shot' and len(args) in (1, 2) and re.fullmatch(r'[A-Za-z0-9_-]+', args[0]):
                if len(args) == 2 and args[1].lower() != 'still':
                    raise ValueError
                steps.append(('shot', args[0], len(args) == 2))
            else:
                raise ValueError
        except ValueError:
            raise RouteError(f'{path}:{number}: not a route command: {raw.strip()}')
    if not steps:
        raise RouteError(f'{path}: no steps')
    return steps


def describe(step):
    kind = step[0]
    if kind == 'screen':
        return f'screen 0x{step[1]:x}'
    if kind == 'wait':
        return f'wait {step[1]}'
    if kind == 'press':
        return f'press {step[1]} {step[2]}'
    if kind == 'press_until':
        return f'press {step[1]} {step[2]} until change every {step[3]} within {step[4]}'
    return f'shot {step[1]}' + (' still' if len(step) > 2 and step[2] else '')


def resolve(steps, scenes, last_frame, rest=None):
    """The route laid on a run's screens (scenes: [(frame, scene)] in order, the run reaching last_frame): each step's
    frame, as far as the run allows. Returns (resolved, stop): resolved is [(step, frame)] for the steps placed (a
    "press until change" gives one ('press', button, held) entry per press, then its own entry at the change); stop is
    None when the whole route is placed, else why it stopped ('beyond' when the run did not go far enough,
    ('still', name, frame) for a "shot ... still" whose resting frame is not known yet, else a failure message).
    rest: the resting frame found for each "shot ... still" (the route goes on from there, as PCSX2's live run does:
    it waits for the picture to come to rest before the next step)."""
    def scene_at(frame):
        current = None
        for at, scene in scenes:
            if at > frame:
                break
            current = scene
        return current

    def screens_from(frame):
        return ', '.join(f'0x{s:x}@{a}' for a, s in scenes if a >= frame) or 'none'

    cursor = 0
    anchor = None  # the frame the last screen was found at (a screen step, a change)
    resolved = []
    for step in steps:
        kind = step[0]
        if kind == 'screen':
            target, within = step[1], step[2]
            if scene_at(cursor) == target:
                frame = cursor
            else:
                frame = next((at for at, scene in scenes if at > cursor and scene == target), None)
                if frame is None or frame > cursor + within:
                    if cursor + within > last_frame:
                        return resolved, 'beyond'
                    return resolved, (f'{describe(step)}: not reached within {within} frames after frame {cursor} '
                                      f'(the screens: {screens_from(cursor)})')
            cursor = anchor = frame
        elif kind == 'wait':
            cursor += step[1]
        elif kind == 'shot' and len(step) > 2 and step[2]:
            if not rest or step[1] not in rest:
                return resolved, ('still', step[1], cursor)
            cursor = max(cursor, rest[step[1]])
        elif kind == 'press_until':
            button, held, every, within = step[1:]
            # The screen before the press: a game takes a press in the frame it reads it, so the port's log can show
            # the change at the press's own frame (then the screen before it is the one before that change).
            start = cursor
            before = scene_at(cursor - 1) if cursor != anchor and any(at == cursor for at, _ in scenes) else scene_at(cursor)
            press = cursor
            while True:
                resolved.append((('press', button, held), press))
                change = next((at for at, scene in scenes if press <= at < press + every and scene != before), None)
                if change is not None:
                    cursor = anchor = change
                    break
                if press + every > last_frame:
                    return resolved, 'beyond'
                press += every
                if press > start + within:
                    return resolved, (f'{describe(step)}: the screen (0x{before or 0:x}) did not change within '
                                      f'{within} frames after frame {start} (the screens: {screens_from(start)})')
        resolved.append((step, cursor))
        if kind == 'press':
            cursor += step[2]
        if cursor > last_frame:
            return resolved, 'beyond'
    return resolved, None


class Live:
    """A route followed as a game runs (PCSX2): fed the frame and screen at each reading, it says what to do now."""

    def __init__(self, steps):
        self.steps = list(steps)
        self.index = 0
        self.since = None     # the frame the current step started at
        self.release = None   # (frame, button) of a press being held
        self.done = []        # (step, frame)
        self.ended = None     # the frame the last step ended at
        self.until = None     # a "press until change": [screen before, frame of the last press]

    def finished(self):
        return self.index >= len(self.steps) and self.release is None

    def update(self, frame, scene):
        """The actions due now: ('down', button), ('up', button), ('shot', name), ('still', name); RouteError when a screen does not
        come (or does not change) in time."""
        actions = []
        if self.release and frame >= self.release[0]:
            actions.append(('up', self.release[1]))
            self.release = None
        while self.index < len(self.steps):
            step = self.steps[self.index]
            if self.since is None:
                # A step starts where the last one ended (as resolve() lays them out), not when it is first looked at:
                # a screenshot that took a moment does not push the following waits back.
                self.since = self.ended if self.ended is not None else frame
            kind = step[0]
            if kind == 'press_until':
                button, held, every, within = step[1:]
                if self.until is None:
                    if self.release:
                        break
                    self.until = [scene, frame]
                    actions.append(('down', button))
                    self.release = (frame + held, button)
                    break
                if scene != self.until[0]:
                    if self.release:  # changed while still held: let go now
                        actions.append(('up', self.release[1]))
                        self.release = None
                    self.done.append((step, frame))
                    self.index += 1
                    self.since, self.until, self.ended = None, None, frame
                    continue
                if frame >= self.until[1] + every and not self.release:
                    if frame > self.since + within:
                        raise RouteError(f'{describe(step)}: the screen (0x{self.until[0]:x}) did not change within '
                                         f'{within} frames after frame {self.since}')
                    self.until[1] = frame
                    actions.append(('down', button))
                    self.release = (frame + held, button)
                break
            if self.release:
                break
            if kind == 'screen':
                if scene != step[1]:
                    if frame > self.since + step[2]:
                        raise RouteError(f'{describe(step)}: not reached within {step[2]} frames after frame {self.since}')
                    break
            elif kind == 'wait':
                if frame < self.since + step[1]:
                    break
            elif kind == 'press':
                actions.append(('down', step[1]))
                self.release = (frame + step[2], step[1])
            elif kind == 'shot':
                actions.append(('still' if step[2] else 'shot', step[1]))
            at = frame if kind == 'screen' else (self.since + step[1] if kind == 'wait' else frame)
            self.done.append((step, at))
            self.index += 1
            self.since = None
            self.ended = at + step[2] if kind == 'press' else at
            if kind == 'shot':
                # A screenshot takes a moment (PCSX2 writes it while the game goes on): what comes next is worked out
                # at the next reading, on the frame the game has reached by then. Else a press after it would be held
                # from a frame long past and let go at once (2026-12-11: CROSS and START were not taken).
                break
        return actions

"""The bench's routes: where to go in a game, written once for both runs (PCSX2's and the port's), anchored on the game's
own screens rather than on frame numbers (loads differ: the same press lands at different frames in each).

A route is a text file, one command a line ('#' starts a comment):

    screen 0x6            wait until the game is on this screen (at once if it already is); "within N": give up
                          after N frames (default 3000)
    wait 30               let N game frames go by
    press START           press a button (held 6 frames), "press CROSS 10" held 10 frames
    shot title            a screenshot, named, in both runs

The buttons: CROSS, CIRCLE, SQUARE, TRIANGLE, L1, R1, L2, R2, L3, R3, SELECT, START, UP, DOWN, LEFT, RIGHT.
PCSX2 follows a route live (probe.py reads the screen through PINE and presses with the virtual pad). The port has no
live reading yet: port.py finds each press's frame from the port's own log, run again after each new press
(deterministic: the frames before a press are the same every time), then writes the port's pad script.
"""
import re

BUTTONS = ['CROSS', 'CIRCLE', 'SQUARE', 'TRIANGLE', 'L1', 'R1', 'L2', 'R2', 'L3', 'R3', 'SELECT', 'START',
           'UP', 'DOWN', 'LEFT', 'RIGHT']
DEFAULT_HOLD = 6
DEFAULT_WITHIN = 3000


class RouteError(Exception):
    pass


def load(path):
    """The route's steps: ('screen', scene, within), ('wait', frames), ('press', button, held), ('shot', name)."""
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
            elif word == 'press' and len(args) in (1, 2) and args[0].upper() in BUTTONS:
                steps.append(('press', args[0].upper(), int(args[1]) if len(args) == 2 else DEFAULT_HOLD))
            elif word == 'shot' and len(args) == 1 and re.fullmatch(r'[A-Za-z0-9_-]+', args[0]):
                steps.append(('shot', args[0]))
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
    return f'shot {step[1]}'


def resolve(steps, scenes, last_frame):
    """The route laid on a run's screens (scenes: [(frame, scene)] in order, the run reaching last_frame): each step's
    frame, as far as the run allows. Returns (resolved, stop): resolved is [(step, frame)] for the steps placed; stop is
    None when the whole route is placed, else why it stopped ('beyond' when the run did not go far enough, else a
    failure message)."""
    def scene_at(frame):
        current = None
        for at, scene in scenes:
            if at > frame:
                break
            current = scene
        return current

    cursor = 0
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
                                      f'(the screens: {", ".join(f"0x{s:x}@{a}" for a, s in scenes if a >= cursor) or "none"})')
            cursor = frame
        elif kind == 'wait':
            cursor += step[1]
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

    def finished(self):
        return self.index >= len(self.steps) and self.release is None

    def update(self, frame, scene):
        """The actions due now: ('down', button), ('up', button), ('shot', name); RouteError when a screen does not
        come in time."""
        actions = []
        if self.release and frame >= self.release[0]:
            actions.append(('up', self.release[1]))
            self.release = None
        while self.index < len(self.steps) and self.release is None:
            step = self.steps[self.index]
            if self.since is None:
                # A step starts where the last one ended (as resolve() lays them out), not when it is first looked at:
                # a screenshot that took a moment does not push the following waits back.
                self.since = self.ended if self.ended is not None else frame
            kind = step[0]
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
                actions.append(('shot', step[1]))
            at = frame if kind == 'screen' else (self.since + step[1] if kind == 'wait' else frame)
            self.done.append((step, at))
            self.index += 1
            self.since = None
            self.ended = at + step[2] if kind == 'press' else at
        return actions

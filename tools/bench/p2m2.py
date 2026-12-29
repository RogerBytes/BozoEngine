"""(29/12, PCSX2 the reference) PCSX2's input recordings (.p2m2, its InputRecordingFile, version 1): the header, then
each frame's two pads (18 bytes each: two bytes of buttons, 0 = pressed, then the analog values)."""
import struct

HEADER = 1 + 50 + 255 + 255           # version, emulator, author, game
FRAMES_AT, UNDO_AT = HEADER, HEADER + 4
BLOCKS_AT = HEADER + 4 + 4 + 1        # total frames, undo count, from-savestate flag
PAD, FRAME = 18, 36
# the two button bytes, high bit first: as PCSX2's PadData reads them
BUTTONS = (('LEFT', 'DOWN', 'RIGHT', 'UP', 'START', 'R3', 'L3', 'SELECT'),
           ('SQUARE', 'CROSS', 'CIRCLE', 'TRIANGLE', 'R1', 'L1', 'R2', 'L2'))


def read(path, port=0):
    """(header dict, [set of the buttons held at each frame])"""
    data = open(path, 'rb').read()
    version = data[0]
    if version != 1:
        raise ValueError(f'{path}: input recording version {version}, 1 expected')
    text = lambda a, n: data[a:a + n].split(b'\0', 1)[0].decode('utf-8', 'replace')
    total, undo = struct.unpack_from('<II', data, FRAMES_AT)
    header = {'emulator': text(1, 50), 'author': text(51, 255), 'game': text(306, 255), 'frames': total,
              'undo': undo, 'from_state': bool(data[BLOCKS_AT - 1])}
    frames = []
    for f in range(total):
        at = BLOCKS_AT + f * FRAME + port * PAD
        if at + 2 > len(data):
            break
        held = set()
        if data[at] == 0 and data[at + 1] == 0:
            frames.append(held)  # no pad read yet (the boot's first frames): every bit 0, nothing pressed
            continue
        for byte, names in zip(data[at:at + 2], BUTTONS):
            for bit, name in enumerate(names):
                if not byte & (0x80 >> bit):
                    held.add(name)
        frames.append(held)
    return header, frames


def presses(frames):
    """[(frame, button, frames held)]: each button's presses, from the frame it goes down"""
    out, down = [], {}
    for f, held in enumerate(frames + [set()]):
        for b in held - set(down):
            down[b] = f
        for b in [b for b in down if b not in held]:
            start = down.pop(b)
            out.append((start, b, f - start))
    return sorted(out)


def raw(path, port=0):
    """[each frame's 18 bytes of the pad (bytes)], as PCSX2 keeps and replays them (Recording/PadData.cpp)"""
    data = open(path, 'rb').read()
    total = struct.unpack_from('<I', data, FRAMES_AT)[0]
    out = []
    for f in range(total):
        at = BLOCKS_AT + f * FRAME + port * PAD
        if at + PAD > len(data):
            break
        out.append(data[at:at + PAD])
    return out

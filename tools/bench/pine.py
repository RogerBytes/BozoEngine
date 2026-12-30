"""PINE client for PCSX2 (its IPC over a Unix socket): EE memory reads and writes, status, a block of memory read in
batches (many reads in one message, as the protocol allows: the 32 MiB of main memory in a few seconds).

PCSX2's PINE has no button presses: the bench presses through a virtual controller (later step).
The socket is $XDG_RUNTIME_DIR/pcsx2.sock for the default slot (28011), pcsx2.sock.<slot> otherwise.
"""
import os
import socket
import struct
import time

READ8, READ16, READ32, READ64 = 0, 1, 2, 3
WRITE8, WRITE16, WRITE32, WRITE64 = 4, 5, 6, 7
VERSION, SAVE_STATE, LOAD_STATE, TITLE, ID, UUID, GAME_VERSION, STATUS = 8, 9, 10, 11, 12, 13, 14, 15
# The bench's own PCSX2 (RogerBytes/pcsx2, branch bench-pine, 20/12/2026): whole memory through a file, exact frames
BENCH_DUMP_RAM, BENCH_LOAD_RAM, BENCH_FRAME_ADVANCE, BENCH_FRAME_COUNT = 0x20, 0x21, 0x22, 0x23
BENCH_DUMP_SCRATCH = 0x36
BENCH_SAVE_STATE_FILE, BENCH_LOAD_STATE_FILE = 0x24, 0x25
BENCH_WATCH, BENCH_WATCH_CLEAR, BENCH_WATCH_PC, BENCH_WATCH_READ = 0x2C, 0x2D, 0x2E, 0x2F
BENCH_PAD, BENCH_SNAPSHOT = 0x26, 0x27
BENCH_LOCKSTEP, BENCH_STEP, BENCH_HELD = 0x30, 0x31, 0x32
BENCH_TRACE, BENCH_TRACE_CLEAR, BENCH_EVENTS = 0x33, 0x34, 0x35
BENCH_RECORD_NEW, BENCH_RECORD_PLAY, BENCH_RECORD_STOP = 0x37, 0x38, 0x39  # (29/12) PCSX2's input recording
BENCH_DUMP_IOP, BENCH_DUMP_SPU, BENCH_DUMP_IOP_HW = 0x3A, 0x3B, 0x3C  # (30/12) the IOP's RAM, sound RAM, hardware page
DEFAULT_SLOT = 28011
STATUS_NAMES = {0: 'running', 1: 'paused', 2: 'shutdown'}


def socket_path(slot):
    base = os.environ.get('XDG_RUNTIME_DIR') or os.environ.get('TMPDIR') or '/tmp'
    path = os.path.join(base, 'pcsx2.sock')
    return path if slot == DEFAULT_SLOT else f'{path}.{slot}'


LAST_CALL = (None, 0.0)  # (op, time.monotonic()) of the last PINE call

class Pine:
    def __init__(self, slot=DEFAULT_SLOT, timeout=60.0):
        self.path = socket_path(slot)
        deadline = time.monotonic() + timeout
        while True:
            self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                self.sock.connect(self.path)
                break
            except OSError:
                self.sock.close()
                if time.monotonic() > deadline:
                    raise SystemExit(f'PINE: no PCSX2 at {self.path} after {timeout:.0f} s '
                                     '(is PINE on in its settings: Advanced, "Enable PINE"?)')
                time.sleep(0.2)

        self._bench = None

    def close(self):
        self.sock.close()

    def has_bench(self):
        """True when PCSX2 is the bench's own build (its opcodes answer); the stock one answers them as failed."""
        if self._bench is None:
            try:
                self._call(BENCH_FRAME_COUNT)
                self._bench = True
            except RuntimeError:
                self._bench = False
        return self._bench

    def _path(self, path):
        data = os.path.abspath(path).encode()
        return struct.pack('<I', len(data)) + data

    def frame_count(self):
        return struct.unpack('<I', self._call(BENCH_FRAME_COUNT)[:4])[0]

    def frame_advance(self, n=1):
        self._call(BENCH_FRAME_ADVANCE, struct.pack('<I', n))

    def dump_iop(self, path):
        """(30/12) the IOP's RAM (2 MB) written to path"""
        self._call(BENCH_DUMP_IOP, self._path(path))

    def dump_spu(self, path):
        """(30/12) the SPU2's sound RAM (2 MB) written to path"""
        self._call(BENCH_DUMP_SPU, self._path(path))

    def dump_iop_hw(self, path):
        """(30/12) the IOP's hardware registers page (64 KB at 0x1f800000) written to path"""
        self._call(BENCH_DUMP_IOP_HW, self._path(path))

    def dump_scratch(self, path):
        """(20/12, A1d) the EE's scratchpad (16 KB) to path (the bench PCSX2's op 0x36)."""
        self._call(BENCH_DUMP_SCRATCH, self._path(path))

    def dump_ram(self, path):
        self._call(BENCH_DUMP_RAM, self._path(path))

    def load_ram(self, address, path):
        self._call(BENCH_LOAD_RAM, struct.pack('<I', address) + self._path(path))

    def save_state_file(self, path):
        self._call(BENCH_SAVE_STATE_FILE, self._path(path))

    def load_state_file(self, path):
        self._call(BENCH_LOAD_STATE_FILE, self._path(path))
        # (28/12, A631: 0x47689c's stores 0x17-0x1d missing in PCSX2's watch log, the run's checkpoints loaded again
        # between them) the watches set again after a load: none lost
        watches, pc = list(getattr(self, '_watches', [])), getattr(self, '_watch_pc', None)
        if watches:
            self._call(BENCH_WATCH_CLEAR)
            for op, address, size, wpath in watches:
                self._call(op, struct.pack('<II', address, size) + self._path(wpath))
            if pc:
                self._call(BENCH_WATCH_PC, struct.pack('<II', *pc))

    def watch(self, address, size, path):
        """Every EE store into [address, address+size) logged to path ("frame F store PC ra RA watch START"),
        PCSX2 not paused (the bench's build)."""
        self._call(BENCH_WATCH, struct.pack('<II', address, size) + self._path(path))
        self._watches = getattr(self, '_watches', []) + [(BENCH_WATCH, address, size, path)]

    def pad(self, port, bind, value):
        """A pad binding set in PCSX2 at once (its DualShock2's input index, 0.0 to 1.0), as a press would."""
        self._call(BENCH_PAD, struct.pack('<IIf', port, bind, float(value)))

    def trace(self, lo, hi, f0, f1, path):
        """Each instruction in [lo, hi) logged to path before it runs, PCSX2's frames f0 to f1."""
        self._call(BENCH_TRACE, struct.pack('<IIII', lo, hi, f0, f1) + self._path(path))

    def events(self, path):
        """The bench's events (disc reads, DMA into EE RAM) by frame to path; '' ends them."""
        data = os.path.abspath(path).encode() if path else b''
        self._call(BENCH_EVENTS, struct.pack('<I', len(data)) + data)

    def record_new(self, path):
        """(29/12) PCSX2's input recording from power-on into path (.p2m2): the VM reset, each frame's pads written."""
        data = os.path.abspath(path).encode()
        self._call(BENCH_RECORD_NEW, struct.pack('<I', len(data)) + data)

    def record_play(self, path):
        """(29/12) PCSX2's input recording path played from power-on (the VM reset, its pads replayed frame by frame)."""
        data = os.path.abspath(path).encode()
        self._call(BENCH_RECORD_PLAY, struct.pack('<I', len(data)) + data)

    def record_stop(self):
        """(29/12) the input recording stopped (its file closed)."""
        self._call(BENCH_RECORD_STOP)

    def trace_clear(self):
        self._call(BENCH_TRACE_CLEAR)

    def lockstep(self, on):
        """The VM held at each vsync, running (on), or let run freely (off)."""
        self._call(BENCH_LOCKSTEP, struct.pack('<I', 1 if on else 0))

    def step(self, n=1):
        """N frames let through the lockstep hold."""
        self._call(BENCH_STEP, struct.pack('<I', n))

    def held(self):
        return struct.unpack('<I', self._call(BENCH_HELD)[:4])[0] == 1

    def snapshot(self, path):
        """The next presented frame's picture written to path (PNG), as the screenshot hotkey would."""
        self._call(BENCH_SNAPSHOT, self._path(path))

    def watch_read(self, address, size, path):
        """Every EE load from [address, address+size) logged to path (the same file as the stores' watch)."""
        self._call(BENCH_WATCH_READ, struct.pack('<II', address, size) + self._path(path))
        self._watches = getattr(self, '_watches', []) + [(BENCH_WATCH_READ, address, size, path)]

    def watch_pc(self, lo, hi):
        """Only the watched stores whose pc is in [lo, hi) logged (hi 0: all)."""
        self._call(BENCH_WATCH_PC, struct.pack('<II', lo, hi))
        self._watch_pc = (lo, hi)

    def watch_clear(self):
        self._call(BENCH_WATCH_CLEAR)
        self._watches, self._watch_pc = [], None

    def _recv(self, n):
        out = b''
        while len(out) < n:
            chunk = self.sock.recv(n - len(out))
            if not chunk:
                raise ConnectionError('PINE socket closed (PCSX2 ended?)')
            out += chunk
        return out

    def _call(self, op, args=b''):
        # (24/12, A275: the bench stood still 30 min, nothing said) the last PINE call and its time, for the watchdog
        global LAST_CALL
        LAST_CALL = (op, time.monotonic())
        self.sock.sendall(struct.pack('<IB', 5 + len(args), op) + args)
        size = struct.unpack('<I', self._recv(4))[0]
        body = self._recv(size - 4)
        if body[0] != 0:
            raise RuntimeError(f'PINE op {op} failed')
        return body[1:]

    def read_block(self, address, size, batch=16384):
        """size bytes from address (both multiples of 8), read 8 bytes at a time, `batch` reads a message (PCSX2 takes
        messages up to 650000 bytes and answers up to 450000: 16384 reads are 81924 bytes, their answer 131077)."""
        if size >= (1 << 20) and address == 0 and self.has_bench():
            # (20/12) the bench's PCSX2: the whole memory written to a file at once, not 4096 messages
            tmp = os.path.join(os.environ.get('XDG_RUNTIME_DIR') or '/tmp', f'sc3bench_ram_{os.getpid()}.bin')
            try:
                self.dump_ram(tmp)
                with open(tmp, 'rb') as fh:
                    return fh.read(size)
            finally:
                try:
                    os.remove(tmp)
                except OSError:
                    pass
        out = bytearray()
        end = address + size
        start = address
        while start < end:
            n = min(batch, (end - start) // 8)
            addresses = struct.pack(f'<{n}I', *range(start, start + n * 8, 8))
            message = bytearray(n * 5)
            message[0::5] = bytes([READ64]) * n
            for k in range(4):
                message[1 + k::5] = addresses[k::4]
            self.sock.sendall(struct.pack('<I', 4 + len(message)) + message)
            answer = struct.unpack('<I', self._recv(4))[0]
            body = self._recv(answer - 4)
            if body[0] != 0 or len(body) != 1 + n * 8:
                raise RuntimeError(f'PINE: reading {n * 8} bytes at 0x{start:x} failed')
            out += body[1:]
            start += n * 8
        return bytes(out)

    def read32(self, address):
        return struct.unpack('<I', self._call(READ32, struct.pack('<I', address)))[0]

    def write32(self, address, value):
        self._call(WRITE32, struct.pack('<II', address, value & 0xFFFFFFFF))

    def status(self):
        return struct.unpack('<I', self._call(STATUS))[0]

    def _text(self, op):
        data = self._call(op)
        return data[4:4 + struct.unpack('<I', data[:4])[0]].rstrip(b'\0').decode(errors='replace')

    def version(self):
        return self._text(VERSION)

    def game_uuid(self):
        """The disc's CRC as PCSX2 gives it (8 hex digits)."""
        return self._text(0xD)

    def slot_name(self, slot=1):
        """PCSX2's file name of a state slot ("SERIAL (CRC).NN.p2s"), as its hotkey writes it."""
        return f'{self.game_id()} ({self.game_uuid().upper()}).{slot:02d}.p2s'

    def game_id(self):
        return self._text(ID)


# PCSX2's DualShock2 input indexes (pcsx2/SIO/Pad/PadDualshock2.h, Inputs)
DS2_BIND = {'UP': 0, 'RIGHT': 1, 'DOWN': 2, 'LEFT': 3, 'TRIANGLE': 4, 'CIRCLE': 5, 'CROSS': 6, 'SQUARE': 7,
            'SELECT': 8, 'START': 9, 'L1': 10, 'L2': 11, 'R1': 12, 'R2': 13, 'L3': 14, 'R3': 15}
DS2_STICK = {0x00: (21, 19), 0x01: (18, 20), 0x03: (25, 23), 0x04: (22, 24)}  # axis: (negative's, positive's)


class PinePad:
    """(20/12) The game's pad through the bench PCSX2's PINE op: a press set on its CPU thread at once (the virtual
    pad's events are read by PCSX2 0 or 1 frame later). What is not a DualShock2 input (GUIDE: the screenshot hotkey)
    still goes through the virtual pad."""

    # (20/12, A013: a D-pad direction's release made on its axis's first name only, as the virtual pad's hat had it:
    # the other one left down in PCSX2) a direction pressed releases its opposite, a release releases both
    OPPOSITE = {'UP': 'DOWN', 'DOWN': 'UP', 'LEFT': 'RIGHT', 'RIGHT': 'LEFT'}

    def __init__(self, vpad, pine, port=0, log=None):
        self.vpad, self.pine, self.port = vpad, pine, port
        self.held = set()
        self.log = open(log, 'a') if log else None  # each op with PCSX2's frame (pad_ops.txt)

    def _pad(self, name, value):
        self.pine.pad(self.port, DS2_BIND[name], value)
        if self.log:
            try:
                f = self.pine.frame_count()
            except (OSError, RuntimeError):
                f = -1
            self.log.write(f'{f} {name} {value:g}\n')
            self.log.flush()

    def set(self, name, pressed):
        name = name.upper()
        if name in DS2_BIND:
            if name in self.OPPOSITE:
                other = self.OPPOSITE[name]
                if pressed or other in self.held:
                    self._pad(other, 0.0)
                    self.held.discard(other)
            self._pad(name, 1.0 if pressed else 0.0)
            (self.held.add if pressed else self.held.discard)(name)
        else:
            self.vpad.set(name, pressed)

    def stick(self, axis, value):
        if axis not in DS2_STICK:
            return self.vpad.stick(axis, value)
        neg, pos = DS2_STICK[axis]
        self.pine.pad(self.port, neg, min(1.0, -value / 32768.0) if value < 0 else 0.0)
        self.pine.pad(self.port, pos, min(1.0, value / 32767.0) if value > 0 else 0.0)

    def tap(self, name, seconds=0.1):
        import time
        self.set(name, True)
        time.sleep(seconds)
        self.set(name, False)

    def release_all(self):
        for name in list(self.held):
            try:
                self.set(name, False)
            except (OSError, RuntimeError):  # PCSX2 already closed (its socket gone): nothing held there any more
                self.held.discard(name)
        self.vpad.release_all()

    def close(self):
        self.release_all()
        self.vpad.close()

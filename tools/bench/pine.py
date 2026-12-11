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
DEFAULT_SLOT = 28011
STATUS_NAMES = {0: 'running', 1: 'paused', 2: 'shutdown'}


def socket_path(slot):
    base = os.environ.get('XDG_RUNTIME_DIR') or os.environ.get('TMPDIR') or '/tmp'
    path = os.path.join(base, 'pcsx2.sock')
    return path if slot == DEFAULT_SLOT else f'{path}.{slot}'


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

    def close(self):
        self.sock.close()

    def _recv(self, n):
        out = b''
        while len(out) < n:
            chunk = self.sock.recv(n - len(out))
            if not chunk:
                raise ConnectionError('PINE socket closed (PCSX2 ended?)')
            out += chunk
        return out

    def _call(self, op, args=b''):
        self.sock.sendall(struct.pack('<IB', 5 + len(args), op) + args)
        size = struct.unpack('<I', self._recv(4))[0]
        body = self._recv(size - 4)
        if body[0] != 0:
            raise RuntimeError(f'PINE op {op} failed')
        return body[1:]

    def read_block(self, address, size, batch=16384):
        """size bytes from address (both multiples of 8), read 8 bytes at a time, `batch` reads a message (PCSX2 takes
        messages up to 650000 bytes and answers up to 450000: 16384 reads are 81924 bytes, their answer 131077)."""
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

    def game_id(self):
        return self._text(ID)

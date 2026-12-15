"""A tiny PS2 program for the netplay loopback test: opens pad ports 1 and 2, then every frame reads both pads, folds
their buttons and sticks into a running hash in RAM and stores it in a table, waits for the next vblank (sceGsSyncV) and sleeps a millisecond (a blocking call: the dispatcher's safe point).
Two machines that saw the same inputs on the same frames end with the same RAM; one that saw a different input does not.

usage: loopback_fixture.py <outdir>      writes guest.elf and externals.txt (the library calls the program makes)
"""
import pathlib
import struct
import sys

BASE = 0x100000
PAD0, PAD1, STATE = 0x180000, 0x180100, 0x181000   # the pad buffers, the running hash (the counter follows it)
TABLE = 0x182000                                    # 256 words, a ring of the hash after each frame

R = {n: i for i, n in enumerate(
    'zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra'.split())}


class Asm:
    def __init__(self, base):
        self.base, self.words, self.labels, self.fix = base, [], {}, []

    def here(self):
        return self.base + 4 * len(self.words)

    def label(self, name):
        self.labels[name] = self.here()

    def emit(self, word):
        self.words.append(word & 0xFFFFFFFF)

    def i(self, op, rs, rt, imm):
        self.emit(op << 26 | R[rs] << 21 | R[rt] << 16 | (imm & 0xFFFF))

    def r(self, funct, rd, rs, rt, sa=0):
        self.emit(R[rs] << 21 | R[rt] << 16 | R[rd] << 11 | sa << 6 | funct)

    def lui(self, rt, imm): self.i(0x0F, 'zero', rt, imm)
    def ori(self, rt, rs, imm): self.i(0x0D, rs, rt, imm)
    def andi(self, rt, rs, imm): self.i(0x0C, rs, rt, imm)
    def addiu(self, rt, rs, imm): self.i(0x09, rs, rt, imm)
    def lw(self, rt, off, rs): self.i(0x23, rs, rt, off)
    def lhu(self, rt, off, rs): self.i(0x25, rs, rt, off)
    def sw(self, rt, off, rs): self.i(0x2B, rs, rt, off)
    def addu(self, rd, rs, rt): self.r(0x21, rd, rs, rt)
    def xor(self, rd, rs, rt): self.r(0x26, rd, rs, rt)
    def sll(self, rd, rt, sa): self.r(0x00, rd, 'zero', rt, sa)
    def srl(self, rd, rt, sa): self.r(0x02, rd, 'zero', rt, sa)
    def nop(self): self.emit(0)
    def jr_ra(self): self.emit(R['ra'] << 21 | 0x08)

    def li(self, rt, value):
        self.lui(rt, value >> 16)
        if value & 0xFFFF:
            self.ori(rt, rt, value & 0xFFFF)

    def jal(self, target):
        self.fix.append((len(self.words), target, 3))
        self.emit(0x0C000000)

    def j(self, target):
        self.fix.append((len(self.words), target, 2))
        self.emit(0x08000000)

    def done(self):
        for at, target, op in self.fix:
            address = self.labels[target] if isinstance(target, str) else target
            self.words[at] |= (address >> 2) & 0x03FFFFFF
        return b''.join(struct.pack('<I', w) for w in self.words)


def build():
    # The stubs the program calls: each a `jr ra; nop` the host replaces with its native library function.
    stubs = ['scePadInit', 'scePadPortOpen', 'scePadSetMainMode', 'scePadRead', 'sceGsSyncV', 'DelayThread']
    a = Asm(BASE)
    a.label('main')
    a.addiu('sp', 'sp', -32)
    a.jal('scePadInit'); a.addiu('a0', 'zero', 0)
    for port, buf in ((0, PAD0), (1, PAD1)):
        a.addiu('a0', 'zero', port); a.addiu('a1', 'zero', 0); a.li('a2', buf)
        a.jal('scePadPortOpen'); a.nop()
        a.addiu('a0', 'zero', port); a.addiu('a1', 'zero', 0); a.addiu('a2', 'zero', 1); a.addiu('a3', 'zero', 3)
        a.jal('scePadSetMainMode'); a.nop()
    a.label('loop')
    for port, buf in ((0, PAD0), (1, PAD1)):
        a.addiu('a0', 'zero', port); a.addiu('a1', 'zero', 0); a.li('a2', buf)
        a.jal('scePadRead'); a.nop()
    a.li('s0', PAD0)
    a.lw('t2', STATE - PAD0, 's0')
    for off in (2, 4, 6, 0x102, 0x104, 0x106):                 # buttons, right stick, left stick of both pads
        a.lhu('t0', off, 's0')
        a.sll('t3', 't2', 5); a.addu('t2', 't2', 't3')         # state = state * 33 ^ word
        a.xor('t2', 't2', 't0')
    a.addiu('t2', 't2', 0x1234)
    a.sw('t2', STATE - PAD0, 's0')
    a.lw('t4', STATE + 4 - PAD0, 's0')                         # the frame counter
    a.andi('t5', 't4', 0xFF); a.sll('t5', 't5', 2); a.addu('t5', 't5', 's0')
    a.sw('t2', TABLE - PAD0, 't5')
    a.addiu('t4', 't4', 1)
    a.sw('t4', STATE + 4 - PAD0, 's0')
    a.jal('sceGsSyncV'); a.addiu('a0', 'zero', 0)
    a.jal('DelayThread'); a.addiu('a0', 'zero', 1000)   # a wait the dispatcher sees (where a state may be taken)
    a.j('loop'); a.nop()
    for name in stubs:
        a.label(name)
        a.jr_ra(); a.nop()
    code = a.done()
    return code, a.labels, stubs


def image():
    code, labels, stubs = build()
    names = b'\0.text\0.strtab\0.symtab\0.shstrtab\0'
    strings, symbols = b'\0', bytes(16)
    funcs = ['main'] + stubs
    ends = sorted(labels[n] for n in funcs) + [BASE + len(code)]
    for name in funcs:
        start = labels[name]
        size = ends[ends.index(start) + 1] - start
        symbols += struct.pack('<IIIBBH', len(strings), start, size, 0x12, 0, 1)
        strings += name.encode() + b'\0'
    body = code + strings + symbols + names
    section_at = (0x100 + len(body) + 3) & ~3
    header = struct.pack('<16sHHIIIIIHHHHHH', b'\x7fELF\x01\x01\x01' + bytes(9), 2, 8, 1, labels['main'], 52, section_at, 0,
                         52, 32, 1, 40, 5, 4)
    ph = struct.pack('<8I', 1, 0x100, BASE, BASE, len(code), len(code), 5, 16)
    out = header + ph + bytes(0x100 - 84) + body
    out += bytes(section_at - len(out))
    sections = [[0] * 10, [1, 1, 6, BASE, 0x100, len(code), 0, 0, 4, 0],
                [7, 3, 0, 0, 0x100 + len(code), len(strings), 0, 0, 1, 0],
                [15, 2, 0, 0, 0x100 + len(code) + len(strings), len(symbols), 2, 1, 4, 16],
                [23, 3, 0, 0, 0x100 + len(code) + len(strings) + len(symbols), len(names), 0, 0, 1, 0]]
    return out + b''.join(struct.pack('<10I', *s) for s in sections), labels, stubs


if __name__ == '__main__':
    out = pathlib.Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    elf, labels, stubs = image()
    (out / 'guest.elf').write_bytes(elf)
    (out / 'externals.txt').write_text(''.join('stub 0x%x\n' % labels[n] for n in stubs))

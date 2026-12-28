"""The game's executable read from its PS2 disc image (ISO 9660: the file named by SYSTEM.CNF's BOOT2 line), and where it
lies in the console's memory (its ELF's loaded segments and sections): the part of the memory the bench compares, the
game's own data (its variables), the same in PCSX2 and in the port. Standard library only, from the formats' public
descriptions (ECMA-119, the ELF specification)."""
import re
import struct

SECTOR = 2048


def _directory(iso, lba, size):
    """A directory's entries: {NAME: (lba, size, is_dir)} (names without their ";1")."""
    iso.seek(lba * SECTOR)
    data = iso.read(size)
    out, at = {}, 0
    while at < len(data):
        length = data[at]
        if length == 0:  # the rest of this sector is padding
            at = (at // SECTOR + 1) * SECTOR
            continue
        extent, extent_size = struct.unpack_from('<I', data, at + 2)[0], struct.unpack_from('<I', data, at + 10)[0]
        flags, name_length = data[at + 25], data[at + 32]
        name = data[at + 33:at + 33 + name_length].decode('ascii', 'replace').split(';')[0].upper()
        if name not in ('\x00', '\x01'):
            out[name] = (extent, extent_size, bool(flags & 2))
        at += length
    return out


def read_file(path, name):
    """A file of the disc's root folder (or below it: "DIR/FILE"), or None."""
    with open(path, 'rb') as iso:
        iso.seek(16 * SECTOR)
        volume = iso.read(SECTOR)
        if volume[1:6] != b'CD001':
            raise ValueError(f'{path}: not an ISO 9660 image')
        root = volume[156:156 + 34]
        lba, size = struct.unpack_from('<I', root, 2)[0], struct.unpack_from('<I', root, 10)[0]
        entries = _directory(iso, lba, size)
        parts = name.replace('\\', '/').strip('/').upper().split('/')
        for i, part in enumerate(parts):
            if part not in entries:
                return None
            lba, size, is_dir = entries[part]
            if i < len(parts) - 1:
                if not is_dir:
                    return None
                entries = _directory(iso, lba, size)
        iso.seek(lba * SECTOR)
        return iso.read(size)


def walk(path):
    """Every file of the disc: [(NAME with its folders, lba, size)] (28/12: the IOP modules read for their code)."""
    out = []
    with open(path, 'rb') as iso:
        iso.seek(16 * SECTOR)
        volume = iso.read(SECTOR)
        if volume[1:6] != b'CD001':
            raise ValueError(f'{path}: not an ISO 9660 image')
        root = volume[156:156 + 34]
        todo = [('', struct.unpack_from('<I', root, 2)[0], struct.unpack_from('<I', root, 10)[0])]
        while todo:
            prefix, lba, size = todo.pop()
            for name, (l, s, d) in _directory(iso, lba, size).items():
                if d:
                    todo.append((prefix + name + '/', l, s))
                else:
                    out.append((prefix + name, l, s))
    return sorted(out)


def boot_elf(path):
    """(the executable's name, its bytes), from SYSTEM.CNF's BOOT2 line."""
    config = read_file(path, 'SYSTEM.CNF')
    if config is None:
        raise ValueError(f'{path}: no SYSTEM.CNF')
    m = re.search(rb'BOOT2\s*=\s*cdrom0:\\?([^;\r\n]+)', config)
    if not m:
        raise ValueError(f'{path}: no BOOT2 line in SYSTEM.CNF')
    name = m.group(1).decode('ascii').replace('\\', '/')
    elf = read_file(path, name)
    if elf is None:
        raise ValueError(f'{path}: {name} not found')
    return name, elf


def elf_layout(elf):
    """(start, end) of the loaded segments (8-byte aligned), and the allocated sections [(name, address, size)]."""
    if elf[:4] != b'\x7fELF' or elf[4] != 1 or elf[5] != 1:
        raise ValueError('not a 32-bit little-endian ELF')
    phoff, shoff = struct.unpack_from('<II', elf, 0x1C)
    phentsize, phnum, shentsize, shnum, shstrndx = struct.unpack_from('<HHHHH', elf, 0x2A)
    segments = []
    for i in range(phnum):
        kind, _, vaddr, _, _, memsz = struct.unpack_from('<IIIIII', elf, phoff + i * phentsize)
        if kind == 1 and memsz:
            segments.append((vaddr, vaddr + memsz))
    if not segments:
        raise ValueError('no loaded segment')
    sections = []
    if shoff and shnum and shstrndx < shnum:
        names_offset = struct.unpack_from('<I', elf, shoff + shstrndx * shentsize + 16)[0]
        for i in range(shnum):
            name, _, flags, addr, _, size = struct.unpack_from('<IIIIII', elf, shoff + i * shentsize)
            if flags & 2 and size:
                end = elf.index(b'\0', names_offset + name)
                sections.append((elf[names_offset + name:end].decode('ascii', 'replace'), addr, size))
    start = min(a for a, _ in segments) & ~7
    end = (max(b for _, b in segments) + 7) & ~7
    return (start, end), sorted(sections, key=lambda s: s[1])


def elf_crc(elf):
    """PCSX2's number for a game's executable (the name of its .pnach files): every 32-bit little-endian word of the
    file XORed together."""
    crc = 0
    for (word,) in struct.iter_unpack('<I', elf[:len(elf) // 4 * 4]):
        crc ^= word
    return crc


def elf_words(elf, address, count):
    """The executable's `count` words at a memory address (from its loaded segments), or None."""
    phoff = struct.unpack_from('<I', elf, 0x1C)[0]
    phentsize, phnum = struct.unpack_from('<HH', elf, 0x2A)
    for i in range(phnum):
        kind, offset, vaddr, _, filesz, _ = struct.unpack_from('<IIIIII', elf, phoff + i * phentsize)
        if kind == 1 and vaddr <= address and address + 4 * count <= vaddr + filesz:
            at = offset + address - vaddr
            return list(struct.unpack_from(f'<{count}I', elf, at))
    return None


def game_memory(iso_path):
    """{'elf': name, 'start', 'end', 'sections': [[name, address, size]]} for the disc's game."""
    name, elf = boot_elf(iso_path)
    (start, end), sections = elf_layout(elf)
    return {'elf': name, 'start': start, 'end': end, 'sections': [list(s) for s in sections]}

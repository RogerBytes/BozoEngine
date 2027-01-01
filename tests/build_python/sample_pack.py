"""build_python_same_bytes: a small pack of the kind a port's build scripts write, with what may differ between
interpreters put in on purpose: zlib streams, struct records, floats rounded as a texture or mesh pack rounds them, math
functions, dict and set iteration (PyPy and CPython order sets differently, and str hashes are random per run: a pack
sorts them, as here), work spread over a pool of processes with results coming back in any order (sorted back). The
same bytes are expected from every interpreter the engine may choose (tests/build_python/same_bytes.cmake)."""
import json
import math
import multiprocessing
import struct
import sys
import zlib


def block(seed):
    x = seed * 2654435761 % (1 << 32)
    data = bytearray()
    for _ in range(4096):
        x = (x * 1103515245 + 12345) % (1 << 31)
        data += struct.pack('<I', x)
    floats = [((x >> k) & 0xFFFF) / 65535.0 * 3.14159 for k in range(16)]
    packed = struct.pack('<16f', *floats) + struct.pack('<16e', *floats)
    # the math functions a pack uses (angles, normals, gamma, mip levels), in doubles and rounded to floats
    maths = [f(v) for v in floats for f in (math.sin, math.cos, math.tan, math.exp, math.sqrt, math.atan,
                                             lambda t: math.log(t + 1.0), lambda t: math.pow(t, 2.2),
                                             lambda t: math.atan2(t, 1.5), lambda t: math.hypot(t, 0.5))]
    packed += struct.pack('<%dd' % len(maths), *maths) + struct.pack('<%df' % len(maths), *maths)
    packed += struct.pack('<dqq', math.fsum(maths), round(sum(floats) * 1000), math.floor(maths[-1] * 1e6))
    packed += ('%.17g %r %.6f' % (maths[0], floats[1], maths[2])).encode()
    return seed, zlib.compress(bytes(data), 9) + packed + struct.pack('<d', sum(floats) / 7.0)


def names(seed):
    # a dict filled in order and a set of names and numbers: the dict read in its own order (the same everywhere), the
    # sets read sorted (their own order is the interpreter's, and the names' hashes change from run to run)
    table = {}
    for k in range(64):
        table['entry_%03d_%d' % ((k * 37 + seed) % 64, seed)] = (k * k) ^ seed
    seen = {v % 97 for v in table.values()} | {'tex_%d' % (v % 13) for v in table.values()}
    numbers = sorted(v for v in seen if isinstance(v, int))
    words = sorted(v for v in seen if isinstance(v, str))
    return seed, json.dumps({'table': table, 'numbers': numbers, 'words': words}, sort_keys=False).encode()


def main():
    with multiprocessing.Pool(2) as pool:
        blocks = sorted(pool.map(block, range(32)), key=lambda b: (len(b[1]), b[0]))
        # results in the order they come back (any order), put back in the seeds' order
        tables = sorted(pool.imap_unordered(names, range(16)))
    with open(sys.argv[1], 'wb') as f:
        for seed, body in blocks + tables:
            f.write(struct.pack('<II', seed, len(body)) + body)


if __name__ == '__main__':
    main()

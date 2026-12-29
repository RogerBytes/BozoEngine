// SPDX-License-Identifier: MIT
// The bench IOP's DMA registers written a halfword at a time, as the sound library does: BCR's block size at +4,
// then its block count alone at +6 (both kept), a halfword read back, and a DICR halfword write that leaves the flags
// it does not cover alone.
#include "iop_bus.h"
#include "iop_dma.h"

#include <cstdio>

using namespace bozo::bench_iop;

int main()
{
    int fails = 0;
    const auto check = [&](bool ok, const char *what) {
        std::printf("%s: %s\n", ok ? "OK" : "FAIL", what);
        fails += ok ? 0 : 1;
    };
    MemoryBus bus;
    bus.log = nullptr;
    Dma dma(bus, [] {});
    dma.write(0x1f8010c4, 2, 0x10);
    dma.write(0x1f8010c6, 2, 0x20);
    uint32_t v = 0;
    dma.read(0x1f8010c4, 4, v);
    check(v == 0x00200010u, "BCR from two halfwords: 0x00200010");
    check(dma.channel(4).tadr == 0, "TADR untouched");
    dma.read(0x1f8010c6, 2, v);
    check((v & 0xFFFFu) == 0x20u, "the block count read alone");
    dma.write(0x1f8010f4, 4, 0x00840000u); // channel 2's interrupt enabled, the master enable
    dma.complete(2);
    dma.read(0x1f8010f4, 4, v);
    check((v & 0x04000000u) && (v & 0x80000000u), "channel 2's flag and the master flag set");
    dma.write(0x1f8010f4, 2, 0x0000u); // the low half only
    dma.read(0x1f8010f4, 4, v);
    check((v & 0x04000000u) != 0, "a low-half write keeps the flag");
    dma.write(0x1f8010f6, 2, 0x0484u); // the flag acknowledged, the enables kept
    dma.read(0x1f8010f4, 4, v);
    check(!(v & 0x04000000u) && (v & 0x00840000u) == 0x00840000u, "a high-half write acknowledges it");
    return fails ? 1 : 0;
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/ps1/recomp.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    uint32_t bios(uint32_t function, uint32_t a0, uint32_t a1, uint32_t size)
    {
        Ctx c{};
        c.r[9] = function;
        c.r[4] = a0;
        c.r[5] = a1;
        c.r[6] = size;
        rt_call(&c, 0xA0);
        return c.r[2];
    }

    void check(bool ok, const char *what)
    {
        if (ok) return;
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

int main()
{
    constexpr uint32_t src = 0xA0210003, dst = 0x807FFFFC;
    wr32(src, 0x44332211);
    check(bios(0x2A, dst, src, 4) == dst && rd32(dst) == 0x44332211, "copy to end of RAM");
    check(bios(0x2E, dst, 0x144, 4) == dst + 3, "last byte, low eight bits, original alias");
    check(bios(0x2E, dst, 0x44, 3) == 0, "search bound");
    check(bios(0x2E, dst, 0x11, 0) == 0, "empty search");
    check(bios(0x2A, dst, src + 1, 0) == dst && rd8(dst) == 0x11, "empty copy");

    bios(0x2A, 0x80010004, src, 3);
    check(rd32(src) == 0x11111111, "forward stores through overlapping RAM mirrors");
    constexpr uint32_t wrap = 0x801FFFFE;
    bios(0x2A, wrap, src, 4);
    check(rd16(wrap) == 0x1111 && rd16(0) == 0x1111, "destination wraps");
    wr16(0, 0x6655);
    bios(0x2A, src, wrap, 4);
    check(rd32(src) == 0x66551111, "source wraps");
    check(bios(0x2E, wrap, 0x55, 4) == wrap + 2, "search across mirror boundary");

    constexpr uint32_t scratch = 0x1F800000, mask = 0x1F801074;
    bios(0x2A, scratch, src, 4);
    check(rd32(scratch) == rd32(src), "scratchpad copy");
    bios(0x2A, mask, scratch + 3, 1);
    check(rd8(mask) == 0x66 && bios(0x2E, mask, 0x66, 1) == mask, "interrupt mask I/O");

    g_watchLo = 0x210004;
    g_watchLen = 1;
    bios(0x2A, src, dst, 4);
    check(rd32(src) == rd32(dst), "watched copy");
}

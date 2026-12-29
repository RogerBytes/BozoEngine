// SPDX-License-Identifier: MIT
// The bench IOP's idle loop counted at once (Iop::idleSkip) leaves the IOP exactly as running it turn by turn: the BIOS
// booted for 150 PAL fields (vblanks raised, the IOP run 2048 EE cycles at a time, as engine_link does) both ways, then
// the cycle, the pc, the interrupts taken and the whole RAM compared. Its argument: the BIOS image.
#include "iop.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace bozo::bench_iop;

namespace
{
    struct Result
    {
        uint64_t cycle, interrupts;
        uint32_t pc;
        std::vector<uint8_t> ram;
        double seconds;
    };

    Result boot(const std::vector<uint8_t> &bios, bool skip)
    {
        Iop iop(bios, EeSide{});
        iop.idleSkip = skip;
        const uint64_t field = 737280ull * Iop::kEeCyclesPerIopCycle;
        const auto t0 = std::chrono::steady_clock::now();
        uint64_t ee = 0;
        for (int v = 0; v < 150; ++v)
            for (uint64_t c = 0; c < field; c += 2048)
            {
                ee += 2048;
                iop.advanceTo(ee);
                if (c == 0)
                    iop.vblank(true);
                if (c == 2048 * 32)
                    iop.vblank(false);
            }
        return {iop.cycle(), iop.interruptsTaken(), iop.pc(), iop.ram(),
                std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()};
    }
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: idle_skip_test <BIOS image>\n");
        return 2;
    }
    std::ifstream f(argv[1], std::ios::binary);
    const std::vector<uint8_t> bios((std::istreambuf_iterator<char>(f)), {});
    const Result a = boot(bios, false), b = boot(bios, true);
    const bool same = a.cycle == b.cycle && a.pc == b.pc && a.interrupts == b.interrupts && a.ram == b.ram;
    std::printf("%s: idle loop skipped (%.2f s) and run (%.2f s): cycle %llu, pc 0x%08x, %llu interrupts, RAM %s\n",
                same ? "OK" : "FAIL", b.seconds, a.seconds, static_cast<unsigned long long>(b.cycle), b.pc,
                static_cast<unsigned long long>(b.interrupts), a.ram == b.ram ? "the same" : "different");
    return same ? 0 : 1;
}

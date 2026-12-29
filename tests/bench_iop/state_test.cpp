// SPDX-License-Identifier: MIT
// The bench IOP's save state: the BIOS booted 60 PAL fields, its state saved, then 60 fields more; a fresh IOP given the
// state and run the same 60 fields ends the same (cycle, pc, interrupts taken, the whole RAM). Its argument: the BIOS.
#include "iop.h"

#include "bozo/state.h"

#include <cstdio>
#include <fstream>
#include <iterator>

using namespace bozo::bench_iop;

namespace
{
    constexpr uint64_t kField = 737280ull * Iop::kEeCyclesPerIopCycle;

    void fields(Iop &iop, uint64_t &ee, int n)
    {
        for (int v = 0; v < n; ++v)
            for (uint64_t c = 0; c < kField; c += 2048)
            {
                ee += 2048;
                iop.advanceTo(ee);
                if (c == 0)
                    iop.vblank(true);
                if (c == 2048 * 32)
                    iop.vblank(false);
            }
    }
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: state_test <BIOS image>\n");
        return 2;
    }
    std::ifstream f(argv[1], std::ios::binary);
    const std::vector<uint8_t> bios((std::istreambuf_iterator<char>(f)), {});
    Iop a(bios, EeSide{});
    a.setLog(nullptr);
    uint64_t eeA = 0;
    fields(a, eeA, 60);
    bozo::state::Archive saved;
    a.serialize(saved);
    fields(a, eeA, 60);

    Iop b(bios, EeSide{});
    b.setLog(nullptr);
    bozo::state::Archive load(saved.data());
    b.serialize(load);
    uint64_t eeB = eeA - 60 * kField;
    fields(b, eeB, 60);

    const bool same = a.cycle() == b.cycle() && a.pc() == b.pc() && a.interruptsTaken() == b.interruptsTaken() &&
                      a.ram() == b.ram() && load.atEnd();
    std::printf("%s: state of %zu bytes; after 60 more fields: cycle %llu / %llu, pc 0x%08x / 0x%08x, interrupts %llu / %llu, RAM %s\n",
                same ? "OK" : "FAIL", saved.data().size(), static_cast<unsigned long long>(a.cycle()),
                static_cast<unsigned long long>(b.cycle()), a.pc(), b.pc(),
                static_cast<unsigned long long>(a.interruptsTaken()), static_cast<unsigned long long>(b.interruptsTaken()),
                a.ram() == b.ram() ? "the same" : "different");
    return same ? 0 : 1;
}

// SPDX-License-Identifier: MIT
// A bench build (BOZO_BENCH) with the bench's models off (no PS2X_BENCH_IPU, no PS2X_BENCH_IOP): the IPU's registers
// and channels answer as in a normal build, the bench's IPU stays off.
#include "bozo/libs/io.h"
#include "../../runtime/bench_ipu/ipu_device.h"

#include <cstdio>
#include <cstdlib>

int main()
{
    int fails = 0;
    const auto check = [&](bool ok, const char *what) {
        std::printf("%s: %s\n", ok ? "OK" : "FAIL", what);
        fails += ok ? 0 : 1;
    };
    const char *e = std::getenv("PS2X_BENCH_IPU");
    if (e && *e == '1')
    {
        std::printf("SKIP: PS2X_BENCH_IPU is set in this environment\n");
        return 0;
    }
    check(!bozo::bench_ipu::enabled(), "the bench's IPU off");
    check(!bozo::bench_ipu::attached(), "nothing attached");
    // the engine's own answers (runtime/libs/io.cpp): IPU_CTRL read and written, IPU_CMD read, not written, 32 bits
    using bozo::libs::ioKnown;
    check(ioKnown(0x10002010u, 4, false) && ioKnown(0x10002010u, 4, true), "IPU_CTRL: the engine's");
    check(ioKnown(0x10002000u, 4, false) && !ioKnown(0x10002000u, 4, true), "IPU_CMD: the engine's");
    check(!ioKnown(0x10002000u, 8, false), "no 64-bit IPU access (the bench's only)");
    return fails ? 1 : 0;
}

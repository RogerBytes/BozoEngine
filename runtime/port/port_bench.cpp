// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The port API's part only the comparison bench uses (bozo/port.h): the clocks a port's own
// overrides answer as the bench sets them, the game's seed logged and given. Built with BOZO_BENCH only; a player's build
// has port.h's inline versions (no drift, no line count, the game's own seed).
#include "bozo/port.h"
#include "bozo/ee/dispatcher.h"
#include "bozo/ee/kernel.h"
#include "bozo/bench_env.h"

#include <cstdio>
#include <cstdlib>

namespace bozo::port
{
    ee::Dispatcher &dispatcher(Runtime *rt);
    ee::Kernel &kernel(Runtime *rt);

    uint64_t clockDrift(Runtime *rt) { return dispatcher(rt).clockOffset(); }
    bool hsyncLines(Runtime *rt) { return kernel(rt).hsyncTimeline(); }
    // the clock the game reads: the EE's plus the drift the bench gives (the clock offset less the boot's own time)
    static uint64_t readClock(Runtime *rt)
    {
        return dispatcher(rt).now() + dispatcher(rt).clockOffset() - kernel(rt).bootClock();
    }
    std::optional<uint32_t> givenArgument(uint32_t function)
    {
        const char *list = bench::env("PS2X_ARG_SET");
        for (const char *p = list; p && *p;)
        {
            char *end = nullptr;
            const unsigned long f = std::strtoul(p, &end, 16);
            if (end == p || *end != ':')
                break;
            const unsigned long v = std::strtoul(end + 1, &end, 16);
            if (f == function)
                return static_cast<uint32_t>(v);
            p = *end == ',' ? end + 1 : end;
        }
        return std::nullopt;
    }

    void seedHook(uint8_t *rdram, R5900Context *ctx, Runtime *rt)
    {
        const uint32_t address = ctx->pc; // an override is reached with ctx->pc at its address
        static bool done = false;
        if (!done)
        {
            done = true;
            const char *logged = bench::env("PS2X_SEED_LOG");
            if (const auto given = givenArgument(address))
            {
                std::fprintf(stderr, "[bench] seed %#x given %#x (the game's own %#x)\n", address, *given, getRegU32(ctx, 4));
                setRegU32(ctx, 4, *given);
            }
            if (logged && std::strtoul(logged, nullptr, 16) == address)
                std::fprintf(stderr, "[bench] seed %#x a0 %#x\n", address, getRegU32(ctx, 4));
        }
        if (RecompiledFunction own = rt->functions.generated(address))
            own(rdram, ctx, rt);
    }

    uint64_t lineTimer(Runtime *rt) { return kernel(rt).hblanksAt(readClock(rt)) - kernel(rt).bootT3Lines(); }
    uint64_t cyclesToNextHblank(Runtime *rt)
    {
        const uint64_t at = readClock(rt), next = kernel(rt).nextHblankAt(at);
        return next > at ? next - at : 1;
    }
}

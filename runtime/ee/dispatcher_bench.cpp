// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The dispatcher's part only the comparison bench uses: the kernel calls' times measured on
// PCSX2 (PS2X_KERNEL_TIMED), the kernel calls' and the clocks' logs. Built with BOZO_BENCH only; a player's build has
// the empty inline members in dispatcher.h.
#include "bozo/ee/dispatcher.h"
#include "bozo/bench_seam.h"
#include "bozo/bench_env.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <utility>

namespace bozo::ee
{
    // (31/12) the syscall number of a kernel call reached by its function (kernelEntry), as the console's kernel takes
    // it (the low byte of the number, a negative one negated): the PS2X_KERNEL_TIMED table's key
    static int32_t syscallOfKernelCall(KernelCall call)
    {
        static const std::map<KernelCall, int32_t> back = [] {
            std::map<KernelCall, int32_t> m;
            for (int32_t n = -255; n <= 255; ++n)
            {
                const KernelCall c = kernelCallBySyscall(n);
                if (c != KernelCall::None && (!m.count(c) || n > 0))
                    m[c] = n;
            }
            return m;
        }();
        auto it = back.find(call);
        return it == back.end() ? 0 : it->second;
    }

    static uint32_t kernelCallCycles(int32_t number)
    {
        // (31/12) read once: PS2X_KERNEL_TIMED=1 and PS2X_KERNEL_CYCLES given (the bench's measure, never by hand)
        static const std::array<uint32_t, 256> table = [] {
            std::array<uint32_t, 256> t{};
            const char *on = bench::env("PS2X_KERNEL_TIMED");
            const char *values = bench::env("PS2X_KERNEL_CYCLES");
            if (!on || *on != '1' || !values)
                return t;
            for (const char *p = values; *p;)
            {
                char *end = nullptr;
                const unsigned long call = std::strtoul(p, &end, 10);
                if (end == p || *end != ':')
                    break;
                const unsigned long cycles = std::strtoul(end + 1, &end, 10);
                if (call < 256)
                    t[call] = static_cast<uint32_t>(cycles);
                p = *end == ',' ? end + 1 : end;
            }
            std::fprintf(stderr, "[bench] kernel calls timed (PS2X_KERNEL_TIMED): %s\n", values);
            return t;
        }();
        const uint32_t call = number < 0 ? static_cast<uint8_t>(-number) : static_cast<uint8_t>(number);
        return table[call];
    }

    void Dispatcher::chargeKernelCall(R5900Context *ctx, int32_t number)
    {
        // (31/12, bench: PS2X_KERNEL_LOG=<from>-<to>, EE cycles) each kernel call in that window, beside PCSX2's
        // "ksys" lines (BENCH_KERNEL_TIMES): which calls the port makes that the console does not, or more often
        static const std::pair<uint64_t, uint64_t> window = [] {
            const char *w = bench::env("PS2X_KERNEL_LOG");
            unsigned long long a = 0, b = 0;
            if (!w || std::sscanf(w, "%llu-%llu", &a, &b) != 2)
                return std::pair<uint64_t, uint64_t>{1, 0};
            return std::pair<uint64_t, uint64_t>{a, b};
        }();
        const uint64_t at = now(ctx);
        bench::countKernelCall(number < 0 ? static_cast<uint32_t>(-number) : static_cast<uint32_t>(number)); // bozo/bench_seam.h
        if (at >= window.first && at <= window.second)
            std::fprintf(stderr, "[bench] ksys 0x%x ra 0x%x cycle %llu\n",
                         number < 0 ? static_cast<uint8_t>(-number) : static_cast<uint8_t>(number), ctx->r[31].uw[0],
                         static_cast<unsigned long long>(at));
        // (31/12, bench: PS2X_KERNEL_TIMED, in PS2X_PCSX2_LIKE) the console's kernel runs each call as code, the
        // native one at no cost: each call's time measured on PCSX2 (PS2X_KERNEL_CYCLES) charged as the call starts
        if (const uint32_t cost = kernelCallCycles(number))
            setNow(ctx, at + cost);
    }

    void Dispatcher::chargeKernelCallOf(KernelCall call, R5900Context *ctx)
    {
        if (const int32_t number = syscallOfKernelCall(call))
            chargeKernelCall(ctx, number);
    }

    // (30/12, bench: PS2X_CLOCK_READ_LOG=<n>) the first n reads of the EE's clocks (COP0 Count, the performance
    // counters) logged with their pc and the EE cycle: the game's seed made from them set beside PCSX2's (its trace)
    uint32_t Dispatcher::clockRead(const R5900Context *ctx, const char *what, uint32_t value) const
    {
        static long left = [] { const char *e = bench::env("PS2X_CLOCK_READ_LOG"); return e && *e ? std::atol(e) : 0L; }();
        if (left > 0)
        {
            --left;
            std::fprintf(stderr, "[bench] clock read %s pc 0x%x value 0x%x cycle %llu pccr 0x%x\n", what, ctx->pc, value,
                         static_cast<unsigned long long>(now(ctx)), pccr_);
        }
        return value;
    }
}

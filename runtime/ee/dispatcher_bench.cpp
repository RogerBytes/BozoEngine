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

    // (29/12, bench: PS2X_EE_DI=1, A760) the EE's interrupts held back while the running context's EIE is off, as on
    // the console: SC3 calls its DI wrapper (0x445a68: mfc0 Status, di, wait for EIE to read 0) then, 4.85 million cycles
    // later, its EI wrapper (0x445ab8: ei at 0x445ac4); PCSX2 took the vblank of vsync 162 at 0x445ac8, right after the
    // ei (pcsx2/R5900.cpp _cpuEventTest_Shared: cpuIntsEnabled tests EIE, IE, EXL, ERL). Here di and ei changed the
    // Status only: the handlers ran at the vblank, inside the game's DI section.
    bool Dispatcher::interruptsHeld(const Thread *t) const
    {
        static const bool on = [] { const char *e = bench::env("PS2X_EE_DI"); return e && *e == '1'; }();
        if (!on || !t || t->depth() != 0)
            return false;
        const uint32_t status = t == current_ && inGuest_ ? rt_.cop0Status : t->frames.front()->status;
        return (status & kStatusEIE) == 0;
    }

    void Dispatcher::benchSyncVInstalled(uint32_t old, uint32_t pc, uint32_t gp)
    {
        // (29/12, bench: PS2X_SYNCV_INSTALL_PENDING=1, measured in A752) libgraph's sceGsSyncVCallback on the PS2 adds
        // its handler to INTC cause 2 (VBLANK_S) and enables the cause (PCSX2's events: AddIntcHandler(2, 0x12cf40)
        // then EnableIntc(2) at vsync 148, INTC_MASK 0x1803 -> 0x1807). The cause was masked, its INTC_STAT bit raised
        // by every vblank since the boot (INTC_STAT 0xc; pcsx2/Hw.cpp hwIntcIrq sets it whatever the mask), so the
        // handler runs at once, 3,342 EE cycles after the enable, then at each vblank: SC3's frame counter 0x473e08
        // goes 0 -> 2 in that vsync. Here: the callback's first run comes at once too when one is set where there was
        // none. (A753: "and a vblank has passed" never held: the port starts the game at its first field, before any
        // vblank, the console after the BIOS's 148; the status bit is raised by then on the console, always.)
        {
            // (29/12, the bench's steps, A785: libgraph's AddIntcHandler(2, ...) a step of PCSX2's, none here) the
            // native install told as that step, beside PCSX2's "add 2"
            static const bool cycleLog = bench::env("PS2X_CYCLE_LOG") != nullptr;
            if (cycleLog && !old && pc)
                std::fprintf(stderr, "[bench] intc 2 handler 0x%x added cycle %llu (sceGsSyncVCallback, native)\n", pc,
                             static_cast<unsigned long long>(kernel_.lastCycle()));
        }
        static const bool pending = [] { const char *e = bench::env("PS2X_SYNCV_INSTALL_PENDING"); return e && *e == '1'; }();
        if (pending && !old && pc)
        {
            QueuedHandler h;
            h.kind = kInvokeGsCallback;
            h.pc = pc;
            h.a[0] = 2;
            h.gp = gp;
            kernel_.queue(h);
        }
    }

    bool Dispatcher::benchSyncVAtVblank()
    {
        // (28/12, bench: PS2X_SYNCV_AT_VBLANK=1) the sync-V callback at each vblank's start whatever the port asks, as
        // libgraph's handler runs it on the PS2. SC3 (A679 beside A676): its callback (0x12cf40) marks the lines at the
        // vblank (T3, the mark its frame's wait counts from); run at the port's frame end instead (0.5 field after the
        // vblank), the game started its frame clock 0.53 million cycles late, its budget's wait ran past the next
        // vblank, and its loader saw each read's end a field before PCSX2's game.
        static const bool forced = [] { const char *e = bench::env("PS2X_SYNCV_AT_VBLANK"); return e && *e == '1'; }();
        return forced;
    }
}

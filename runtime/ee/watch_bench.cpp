// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The bench's memory watches (PS2X_WRITE_WATCH, PS2X_READ_WATCH_FN, ops_mem.h): built with
// BOZO_BENCH only; in a player's build ops_mem.h has no watch at all.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "bozo/bench_env.h"
#include "bozo/ops_mem.h"

namespace bozo
{
    // PS2X_WRITE_WATCH=<address>:<bytes> (hexadecimal; the bench, tools/bench): see ops_mem.h. Read once at start-up.
    void readWatchedWork(R5900Context *ctx, uint32_t addr, uint32_t size, const void *value);
    void writeWatchedWork(R5900Context *ctx, uint32_t addr, uint32_t size, uint64_t value);
    static uint64_t g_readWatchFirst = 0, g_readWatchLast = 0;
    static uint32_t g_readWatchFnSet = 0;
    static uint32_t g_readWatchLo = 0, g_readWatchHi = 0; // PS2X_READ_WATCH_FN=<lo>-<hi>:...: ctx->pc in [lo, hi]
    // PS2X_CAUSE=<frame> (decimal; the bench's tracing of a difference's cause, tools/bench replay.py --cause): on that
    // frame every load kept in a ring (the last kCauseRing), printed before each write of PS2X_WRITE_WATCH: what the
    // game read up to that write, its called functions' reads included, in one pass of the port
    static uint64_t g_causeFrame = 0;
    static bool g_causeRec = false;
    struct CauseRead { uint32_t addr, size, pc, w[4]; };
    static constexpr size_t kCauseRing = 16384;
    static std::vector<CauseRead> g_causeRing;
    static size_t g_causeNext = 0, g_causeCount = 0;

    namespace
    {
        const bool writeWatchRead = [] {
            g_readWatchedHook = &readWatchedWork;
            g_writeWatchedHook = &writeWatchedWork;
            if (const char *e = bench::env("PS2X_WRITE_WATCH"))
            {
                char *end = nullptr;
                const unsigned long at = std::strtoul(e, &end, 16);
                if (end != e && *end == ':')
                {
                    g_writeWatchAt = static_cast<uint32_t>(at);
                    g_writeWatchBytes = static_cast<uint32_t>(std::strtoul(end + 1, nullptr, 16));
                    std::fprintf(stderr, "[bench] writes to 0x%08x (+0x%x bytes) logged (PS2X_WRITE_WATCH)\n",
                                 g_writeWatchAt, g_writeWatchBytes);
                }
            }
            if (const char *e = bench::env("PS2X_CAUSE"))
            {
                g_causeFrame = std::strtoull(e, nullptr, 10);
                g_causeRing.resize(kCauseRing);
                std::fprintf(stderr, "[bench] the loads of frame %llu kept for the writes watched (PS2X_CAUSE)\n",
                             static_cast<unsigned long long>(g_causeFrame));
            }
            // PS2X_READ_WATCH_FN=<function>:<first>-<last> (see ops_mem.h): armed by benchFrameEnd on those frames only
            if (const char *e = bench::env("PS2X_READ_WATCH_FN"))
            {
                char *end = nullptr;
                unsigned long fn = std::strtoul(e, &end, 16);
                // <lo>-<hi>:<first>-<last> (17/12): every read made with ctx->pc (a function's entry or the label after
                // a call returned) in [lo, hi], a function's body whatever label it runs under
                if (end != e && *end == '-')
                {
                    g_readWatchLo = static_cast<uint32_t>(fn);
                    g_readWatchHi = static_cast<uint32_t>(std::strtoul(end + 1, &end, 16));
                    fn = 0xFFFFFFFFul;
                }
                if (std::strncmp(e, "all:", 4) == 0)
                {
                    fn = 0xFFFFFFFFul;
                    end = const_cast<char *>(e) + 3;
                }
                if (end != e && *end == ':')
                {
                    g_readWatchFnSet = static_cast<uint32_t>(fn);
                    g_readWatchFirst = std::strtoull(end + 1, &end, 10);
                    g_readWatchLast = *end == '-' ? std::strtoull(end + 1, nullptr, 10) : g_readWatchFirst;
                    std::fprintf(stderr, "[bench] reads of function 0x%08x logged on frames %llu-%llu (PS2X_READ_WATCH_FN)\n",
                                 g_readWatchFnSet, static_cast<unsigned long long>(g_readWatchFirst),
                                 static_cast<unsigned long long>(g_readWatchLast));
                }
            }
            return true;
        }();
    }

    // The host's frame end (free_host.cpp): the frame the next one is, the read watch armed on its frames.
    void benchFrameEnd(uint64_t frames)
    {
        g_benchFrame = frames;
        g_readWatchFn = (g_readWatchFnSet && frames >= g_readWatchFirst && frames <= g_readWatchLast) ? g_readWatchFnSet : 0;
        g_causeRec = g_causeFrame != 0 && frames == g_causeFrame;
        if (g_causeRec)
        {
            g_readWatchFn = 0xFFFFFFFFu;
            g_causeNext = g_causeCount = 0;
        }
    }

    void readWatchedWork(R5900Context *ctx, uint32_t addr, uint32_t size, const void *value)
    {
        if (g_causeRec)
        {
            CauseRead &r = g_causeRing[g_causeNext];
            r.addr = addr;
            r.size = size;
            r.pc = ctx->pc;
            std::memset(r.w, 0, sizeof r.w);
            std::memcpy(r.w, value, size < 16 ? size : 16);
            g_causeNext = (g_causeNext + 1) % kCauseRing;
            ++g_causeCount;
            if (!g_readWatchFnSet || g_benchFrame < g_readWatchFirst || g_benchFrame > g_readWatchLast)
                return;
        }
        if (g_readWatchHi != 0 && (ctx->pc < g_readWatchLo || ctx->pc > g_readWatchHi))
            return;
        uint32_t w[4] = {};
        std::memcpy(w, value, size < 16 ? size : 16);
        std::fprintf(stderr, "[bench] read 0x%08x size %u value 0x%08x %08x %08x %08x frame %llu by function 0x%08x vsync %llu\n",
                     addr, size, w[0], w[1], w[2], w[3], static_cast<unsigned long long>(g_benchFrame), ctx->pc,
                     static_cast<unsigned long long>(g_benchVsync));
    }

    void writeWatchedWork(R5900Context *ctx, uint32_t addr, uint32_t size, uint64_t value)
    {
        if (g_causeRec && g_causeCount)
        {
            const size_t n = g_causeCount < kCauseRing ? g_causeCount : kCauseRing;
            if (g_causeCount > kCauseRing)
                std::fprintf(stderr, "[bench] cause reads: %zu before this write, the last %zu kept\n", g_causeCount, n);
            for (size_t i = 0; i < n; ++i)
            {
                const CauseRead &r = g_causeRing[(g_causeNext + kCauseRing - n + i) % kCauseRing];
                std::fprintf(stderr, "[bench] cause read 0x%08x size %u value 0x%08x %08x %08x %08x by 0x%08x\n", r.addr,
                             r.size, r.w[0], r.w[1], r.w[2], r.w[3], r.pc);
            }
            g_causeNext = g_causeCount = 0;
        }
        std::fprintf(stderr, "[bench] write 0x%08x size %u value 0x%llx by function 0x%08x from 0x%08x frame %llu vsync %llu\n",
                     addr, size, static_cast<unsigned long long>(value), ctx->pc, ctx->r[31].uw[0],
                     static_cast<unsigned long long>(g_benchFrame), static_cast<unsigned long long>(g_benchVsync));
        // PS2X_WRITE_WATCH_REGS=1 (the bench, 21/12: a value written from a register its function got from its caller,
        // the function's loads all the same on both sides) the float registers and the FPU accumulator at the write,
        // beside PCSX2's own trace of the same store (its "fpr" field)
        static const bool regs = [] { const char *e = bench::env("PS2X_WRITE_WATCH_REGS"); return e && *e == '1'; }();
        if (regs)
        {
            std::fprintf(stderr, "[bench] write regs acc %08x fpr", ctx->facc);
            for (int i = 0; i < 32; ++i)
            {
                uint32_t u;
                std::memcpy(&u, &ctx->f[i], 4);
                std::fprintf(stderr, " %08x", u);
            }
            std::fprintf(stderr, "\n");
        }
    }

    void writeWatchedNative(R5900Context *ctx, uint32_t addr, uint32_t size)
    {
        std::fprintf(stderr, "[bench] native write 0x%08x size %u (a library call at 0x%08x, from 0x%08x) frame %llu\n", addr,
                     size, ctx->pc, ctx->r[31].uw[0], static_cast<unsigned long long>(g_benchFrame));
    }
}

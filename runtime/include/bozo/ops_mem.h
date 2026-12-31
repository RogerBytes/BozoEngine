// Guest memory accesses for recompiled code (r5900.md "Loads and stores"). Little-endian, like the R5900.
//
// Fast path: an address below kRamSize (32 MB, or what the port gives its game: BOZO_EE_RAM_MB) is main RAM, read or
// written in place. Everything else (the KSEG0/KSEG1 and
// uncached mirrors of RAM, the scratchpad at 0x70000000, I/O) goes through the runtime's bozo_memory_slow, and if no
// memory is behind the address, to bozo_io_read/write.
//
// Alignment: the console raises an address error for a misaligned lh/lw/ld/sh/sw/sd; games do not rely on it and the
// recompiled code simply performs the access at the address given. lq/sq (and lqc2/sqc2) ignore the low 4 bits of the
// address, as the hardware does.
#pragma once

#include "bozo/ram_size.h"
#include "bozo/runtime_api.h"

#include <cstring>

#if defined(__GNUC__)
#define BOZO_LIKELY(x) __builtin_expect(!!(x), 1)
#define BOZO_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define BOZO_INLINE inline __attribute__((always_inline))
#define BOZO_NOINLINE inline __attribute__((noinline))
#else
#define BOZO_LIKELY(x) (x)
#define BOZO_UNLIKELY(x) (x)
#define BOZO_INLINE inline
#define BOZO_NOINLINE inline
#endif

namespace bozo
{

    // The physical address behind a guest virtual address, for the runtime's slow path: KSEG0 (0x80000000) and KSEG1
    // (0xA0000000) map onto the low 512 MB; on the EE, 0x20000000 and 0x30000000 are uncached and uncached-accelerated
    // views of RAM. The scratchpad (0x70000000) has no physical address: the runtime checks it before calling this.
    inline uint32_t physicalAddress(uint32_t addr)
    {
        if (addr >= 0x80000000u && addr < 0xC0000000u)
            return addr & 0x1FFFFFFFu;
        if (addr >= 0x20000000u && addr < 0x40000000u)
            return addr & 0x0FFFFFFFu; // RAM aliases at 0x20000000/0x30000000
        return addr;
    }

    template <typename T>
    BOZO_INLINE T loadRaw(const uint8_t *p)
    {
        T v;
        std::memcpy(&v, p, sizeof(T));
        return v;
    }
    template <typename T>
    BOZO_INLINE void storeRaw(uint8_t *p, T v)
    {
        std::memcpy(p, &v, sizeof(T));
    }

    template <typename T>
    inline T loadSlow(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr)
    {
        if (uint8_t *p = bozo_memory_slow(rdram, rt, addr, sizeof(T), false))
            return loadRaw<T>(p);
        return static_cast<T>(bozo_io_read(ctx, rt, addr, sizeof(T)));
    }
    template <typename T>
    inline void storeSlow(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, T v)
    {
        if (uint8_t *p = bozo_memory_slow(rdram, rt, addr, sizeof(T), true))
            storeRaw<T>(p, v);
        else
            bozo_io_write(ctx, rt, addr, sizeof(T), static_cast<uint64_t>(v));
    }

    // The scratchpad (16 KB at 0x70000000) lies right after RAM in the runtime's flat block (GuestMemory, runtime.h:
    // kFlatScratchpadOffset, kRamSize), and rdram is that block's start: reached in place as RAM is, instead of two
    // calls an access (bozo_memory_slow, GuestMemory::flatOffset). The same bytes either way.
    constexpr uint32_t kScratchpadAt = 0x70000000u, kScratchpadSize = 0x4000u, kScratchpadInFlat = kRamSize;

    // the bench's frame and vblank-end counts, for its logs (0 and unused in a player's build)
    inline uint64_t g_benchFrame = 1;
    inline uint64_t g_benchVsync = 0;
#if BOZO_BENCH
    // Bench option (PS2X_READ_WATCH_FN=<function>:<first frame>-<last frame>, hexadecimal then decimal; off without it):
    // each load the guest function makes (ctx->pc, set at its entry) during those frames logged with its value: what a
    // function read when it wrote a word that differs (tools/bench, the trace of a difference). <function> "all": every
    // load of those frames, with the block it is in (ctx->pc), the writes of PS2X_WRITE_WATCH between them.
    inline uint32_t g_readWatchFn = 0;
    // The watches' work (ee/dispatcher.cpp), set when a watch is on; a program without the dispatcher (the tests) has
    // none and never reaches them (the watches stay 0)
    inline void (*g_readWatchedHook)(R5900Context *, uint32_t, uint32_t, const void *) = nullptr;
    inline void (*g_writeWatchedHook)(R5900Context *, uint32_t, uint32_t, uint64_t) = nullptr;
    inline void readWatched(R5900Context *ctx, uint32_t addr, uint32_t size, const void *value)
    {
        if (g_readWatchedHook)
            g_readWatchedHook(ctx, addr, size, value);
    }
    void benchFrameEnd(uint64_t frames);
#else
    // (31/12, the bench's seam) a player's build: no watch, every check below a constant false
    constexpr uint32_t g_readWatchFn = 0;
    inline void readWatched(R5900Context *, uint32_t, uint32_t, const void *) {}
    inline void benchFrameEnd(uint64_t) {}
#endif

    template <typename T>
    BOZO_INLINE T load(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr)
    {
        if (BOZO_UNLIKELY(g_readWatchFn != 0 && (ctx->pc == g_readWatchFn || g_readWatchFn == 0xFFFFFFFFu)))
        {
            T v{};
            if (addr <= kRamSize - sizeof(T))
                v = loadRaw<T>(rdram + addr);
            else if (addr - kScratchpadAt <= kScratchpadSize - sizeof(T)) // (22/12) the scratchpad's value too
                v = loadRaw<T>(rdram + kScratchpadInFlat + (addr - kScratchpadAt));
            readWatched(ctx, addr, sizeof(T), &v);
        }
        if (BOZO_LIKELY(addr <= kRamSize - sizeof(T)))
            return loadRaw<T>(rdram + addr);
        if (BOZO_LIKELY(addr - kScratchpadAt <= kScratchpadSize - sizeof(T)))
            return loadRaw<T>(rdram + kScratchpadInFlat + (addr - kScratchpadAt));
        return loadSlow<T>(rdram, ctx, rt, addr);
    }
#if BOZO_BENCH
    // Bench option (PS2X_WRITE_WATCH=<address>:<bytes>, hexadecimal; off without it): each store into that range logged
    // with the guest function storing it (ctx->pc, set at function entry) and its caller ($ra): who writes a word.
    inline uint32_t g_writeWatchAt = 0, g_writeWatchBytes = 0;
    inline void writeWatched(R5900Context *ctx, uint32_t addr, uint32_t size, uint64_t value)
    {
        if (g_writeWatchedHook)
            g_writeWatchedHook(ctx, addr, size, value);
    }
    void writeWatchedNative(R5900Context *ctx, uint32_t addr, uint32_t size); // a native library's write (memcpy…)
#else
    constexpr uint32_t g_writeWatchAt = 0, g_writeWatchBytes = 0;
    inline void writeWatched(R5900Context *, uint32_t, uint32_t, uint64_t) {}
    inline void writeWatchedNative(R5900Context *, uint32_t, uint32_t) {}
#endif

    template <typename T>
    BOZO_INLINE void store(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, T v)
    {
        if (BOZO_UNLIKELY(g_writeWatchBytes && addr + sizeof(T) > g_writeWatchAt && addr < g_writeWatchAt + g_writeWatchBytes))
        {
            uint64_t bits = 0;
            std::memcpy(&bits, &v, sizeof(T));
            writeWatched(ctx, addr, sizeof(T), bits);
        }
        if (BOZO_LIKELY(addr <= kRamSize - sizeof(T)))
            storeRaw<T>(rdram + addr, v);
        else if (BOZO_LIKELY(addr - kScratchpadAt <= kScratchpadSize - sizeof(T)))
            storeRaw<T>(rdram + kScratchpadInFlat + (addr - kScratchpadAt), v);
        else
            storeSlow<T>(rdram, ctx, rt, addr, v);
    }

    // 128-bit: the address's low 4 bits are ignored.
    inline void load128(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, void *out)
    {
        addr &= ~15u;
        if (BOZO_UNLIKELY(g_readWatchFn != 0 && (ctx->pc == g_readWatchFn || g_readWatchFn == 0xFFFFFFFFu)))
        {
            // (22/12, 0x1c56ac: its inputs loaded from the scratchpad by lqc2, not logged) the scratchpad's quadwords too
            if (addr < kRamSize)
                readWatched(ctx, addr, 16u, rdram + addr);
            else if (addr - kScratchpadAt < kScratchpadSize)
                readWatched(ctx, addr, 16u, rdram + kScratchpadInFlat + (addr - kScratchpadAt));
        }
        if (BOZO_LIKELY(addr < kRamSize))
        {
            std::memcpy(out, rdram + addr, 16);
            return;
        }
        if (BOZO_LIKELY(addr - kScratchpadAt < kScratchpadSize))
        {
            std::memcpy(out, rdram + kScratchpadInFlat + (addr - kScratchpadAt), 16);
            return;
        }
        if (uint8_t *p = bozo_memory_slow(rdram, rt, addr, 16, false))
        {
            std::memcpy(out, p, 16);
            return;
        }
        uint64_t v[2];
        bozo_io_read128(ctx, rt, addr, v);
        std::memcpy(out, v, 16);
    }
    inline void store128(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, const void *in)
    {
        addr &= ~15u;
        if (BOZO_UNLIKELY(g_writeWatchBytes && addr + 16u > g_writeWatchAt && addr < g_writeWatchAt + g_writeWatchBytes))
        {
            // (19/12, 933: the camera's quadword stores logged with their first word, not the watched one's) the
            // watched word inside the quadword, at its own address
            uint32_t at = g_writeWatchAt > addr ? (g_writeWatchAt & ~3u) : addr;
            uint32_t w;
            std::memcpy(&w, static_cast<const uint8_t *>(in) + (at - addr), 4);
            writeWatched(ctx, at, 16u, w);
        }
        if (BOZO_LIKELY(addr < kRamSize))
        {
            std::memcpy(rdram + addr, in, 16);
            return;
        }
        if (BOZO_LIKELY(addr - kScratchpadAt < kScratchpadSize))
        {
            std::memcpy(rdram + kScratchpadInFlat + (addr - kScratchpadAt), in, 16);
            return;
        }
        if (uint8_t *p = bozo_memory_slow(rdram, rt, addr, 16, true))
        {
            std::memcpy(p, in, 16);
            return;
        }
        uint64_t v[2];
        std::memcpy(v, in, 16);
        bozo_io_write128(ctx, rt, addr, v);
    }

    // ---- Unaligned word and doubleword access (lwl/lwr/swl/swr, ldl/ldr/sdl/sdr), little-endian ----------------------
    // k = the address's offset in its aligned word (or doubleword). The "left" forms move the most significant bytes
    // of the register, the "right" forms the least significant ones.

    // The merges, apart from the memory they read and write (decomp/call.h runs them on a native block's word too).
    // mem: the aligned word (doubleword) the access falls in; k: the address's offset in it.
    namespace unaligned
    {
        // lwl: the new 64-bit register value (the merged word, sign-extended).
        inline uint64_t lwl(uint32_t mem, uint32_t k, uint64_t old)
        {
            const uint32_t shift = 24u - 8u * k;
            const uint32_t keep = 0x00FFFFFFu >> (8u * k); // the register's bytes not replaced
            const uint32_t merged = (mem << shift) | (static_cast<uint32_t>(old) & keep);
            return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(merged)));
        }
        // lwr: when the whole word is loaded (k = 0) the result is sign-extended; otherwise the register's upper 32
        // bits are kept (r5900.md, open question Q4).
        inline uint64_t lwr(uint32_t mem, uint32_t k, uint64_t old)
        {
            if (k == 0)
                return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(mem)));
            const uint32_t keep = ~(0xFFFFFFFFu >> (8u * k));
            const uint32_t merged = (mem >> (8u * k)) | (static_cast<uint32_t>(old) & keep);
            return (old & 0xFFFFFFFF00000000ull) | merged;
        }
        // swl / swr: the word to store back.
        inline uint32_t swl(uint32_t mem, uint32_t k, uint64_t value)
        {
            const uint32_t keep = k == 3u ? 0u : (0xFFFFFF00u << (8u * k));
            return (static_cast<uint32_t>(value) >> (24u - 8u * k)) | (mem & keep);
        }
        inline uint32_t swr(uint32_t mem, uint32_t k, uint64_t value)
        {
            const uint32_t keep = k == 0u ? 0u : (0xFFFFFFFFu >> (32u - 8u * k));
            return (static_cast<uint32_t>(value) << (8u * k)) | (mem & keep);
        }
        inline uint64_t ldl(uint64_t mem, uint32_t k, uint64_t old)
        {
            const uint64_t keep = 0x00FFFFFFFFFFFFFFull >> (8u * k);
            return (mem << (56u - 8u * k)) | (old & keep);
        }
        inline uint64_t ldr(uint64_t mem, uint32_t k, uint64_t old)
        {
            if (k == 0)
                return mem;
            const uint64_t keep = ~(~0ull >> (8u * k));
            return (mem >> (8u * k)) | (old & keep);
        }
        inline uint64_t sdl(uint64_t mem, uint32_t k, uint64_t value)
        {
            const uint64_t keep = k == 7u ? 0ull : (0xFFFFFFFFFFFFFF00ull << (8u * k));
            return (value >> (56u - 8u * k)) | (mem & keep);
        }
        inline uint64_t sdr(uint64_t mem, uint32_t k, uint64_t value)
        {
            const uint64_t keep = k == 0u ? 0ull : (~0ull >> (64u - 8u * k));
            return (value << (8u * k)) | (mem & keep);
        }
    }

    inline uint64_t lwl(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, uint64_t old)
    {
        return unaligned::lwl(load<uint32_t>(rdram, ctx, rt, addr & ~3u), addr & 3u, old);
    }
    inline uint64_t lwr(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, uint64_t old)
    {
        return unaligned::lwr(load<uint32_t>(rdram, ctx, rt, addr & ~3u), addr & 3u, old);
    }
    inline void swl(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, uint64_t value)
    {
        const uint32_t a = addr & ~3u;
        store<uint32_t>(rdram, ctx, rt, a, unaligned::swl(load<uint32_t>(rdram, ctx, rt, a), addr & 3u, value));
    }
    inline void swr(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, uint64_t value)
    {
        const uint32_t a = addr & ~3u;
        store<uint32_t>(rdram, ctx, rt, a, unaligned::swr(load<uint32_t>(rdram, ctx, rt, a), addr & 3u, value));
    }
    inline uint64_t ldl(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, uint64_t old)
    {
        return unaligned::ldl(load<uint64_t>(rdram, ctx, rt, addr & ~7u), addr & 7u, old);
    }
    inline uint64_t ldr(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, uint64_t old)
    {
        return unaligned::ldr(load<uint64_t>(rdram, ctx, rt, addr & ~7u), addr & 7u, old);
    }
    inline void sdl(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, uint64_t value)
    {
        const uint32_t a = addr & ~7u;
        store<uint64_t>(rdram, ctx, rt, a, unaligned::sdl(load<uint64_t>(rdram, ctx, rt, a), addr & 7u, value));
    }
    inline void sdr(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t addr, uint64_t value)
    {
        const uint32_t a = addr & ~7u;
        store<uint64_t>(rdram, ctx, rt, a, unaligned::sdr(load<uint64_t>(rdram, ctx, rt, a), addr & 7u, value));
    }
}

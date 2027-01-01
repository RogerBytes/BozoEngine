// SPDX-License-Identifier: MIT
// The bench's IPU: see ipu_device.h.
//
// The device: its register file (0x10002000-0x1000203f), its 8-quadword input and output FIFOs, the bit window over
// the input (two quadwords, BP/IFC/FP as IPU_BP shows them), its commands, and DMA channels 3 (from the IPU, normal
// mode) and 4 (to it, chain mode). A command that waits (on input, on room in the output, on the output channel)
// is a coroutine, resumed by the events that can end the wait: the IPU's own process event, the channels' events,
// a write to the input FIFO. The events and their delays are the ones the bench's reference gives (in EE cycles).
#include "ipu_device.h"
#include "ipu_vlc.h"

#include <algorithm>
#include <array>
#include <coroutine>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <utility>

namespace bozo::bench_ipu
{
    namespace
    {
        // ---- A command's coroutine ----

        struct Job
        {
            struct promise_type
            {
                Job get_return_object() { return Job{std::coroutine_handle<promise_type>::from_promise(*this)}; }
                std::suspend_always initial_suspend() noexcept { return {}; }
                std::suspend_always final_suspend() noexcept { return {}; }
                void return_void() {}
                void unhandled_exception() { std::terminate(); }
                // (01/01/2027, M2c) the coroutines' frames from free lists by size (a few per macroblock, each a heap
                // allocation and free before): kept for the next of the same size, never given back (the game thread's)
                static constexpr size_t kGrain = 64, kLists = 64;
                static std::vector<void *> &freeList(size_t n)
                {
                    static std::vector<void *> lists[kLists];
                    return lists[(n + kGrain - 1) / kGrain - 1];
                }
                static void *operator new(size_t n)
                {
                    if (n == 0 || n > kGrain * kLists)
                        return ::operator new(n);
                    auto &list = freeList(n);
                    if (list.empty())
                        return ::operator new((n + kGrain - 1) / kGrain * kGrain);
                    void *p = list.back();
                    list.pop_back();
                    return p;
                }
                static void operator delete(void *p, size_t n)
                {
                    if (n == 0 || n > kGrain * kLists)
                        ::operator delete(p);
                    else
                        freeList(n).push_back(p);
                }
            };

            Job() = default;
            explicit Job(std::coroutine_handle<promise_type> h) : handle(h) {}
            Job(Job &&other) noexcept : handle(std::exchange(other.handle, {})) {}
            Job &operator=(Job &&other) noexcept
            {
                if (this != &other)
                {
                    reset();
                    handle = std::exchange(other.handle, {});
                }
                return *this;
            }
            Job(const Job &) = delete;
            Job &operator=(const Job &) = delete;
            ~Job() { reset(); }

            void reset()
            {
                if (handle)
                    handle.destroy();
                handle = {};
            }
            explicit operator bool() const { return static_cast<bool>(handle); }
            // Runs to its next wait; true once it has ended
            bool step()
            {
                handle.resume();
                return handle.done();
            }

            std::coroutine_handle<promise_type> handle;
        };

        using Wait = std::suspend_always;

        // ---- Fixed values ----

        constexpr uint32_t kKeyBase = 0x1B000000u; // the native deadlines' keys: kKeyBase + the event's number
        // The events (their numbers are the keys' low part)
        constexpr int kEvFromIpu = 3, kEvToIpu = 4, kEvProcess = 19;
        constexpr uint32_t kIntcIpu = 8;
        constexpr int kCycleScale = 2;          // a quadword moved by DMA counts 2 EE cycles
        constexpr uint32_t kStallMark = 0x9999; // channel 4 parked until the IPU asks for data
        constexpr uint32_t kNoCommand = 0xFFFFFFFFu;

        // The register file's words (0x10002000 + 4 * index)
        enum Reg : int { kCmdData = 0, kCmdBusy = 1, kCtrl = 4, kBp = 8, kTop = 12, kTopBusy = 13 };

        // IPU_CTRL's fields
        constexpr uint32_t kIfc = 0, kOfc = 4, kCbp = 8, kIdp = 16, kPct = 24;
        constexpr uint32_t kEcd = 1u << 14, kScd = 1u << 15, kAs = 1u << 20, kIvf = 1u << 21, kQst = 1u << 22,
                           kMp1 = 1u << 23, kRst = 1u << 30, kBusy = 1u << 31;

        // The commands (IPU_CMD's top 4 bits)
        enum Command : uint32_t { kBclr = 0, kIdec, kBdec, kVdec, kFdec, kSetIq, kSetVq, kCsc, kPack, kSetTh };

        // The DMA tags' identifiers
        enum Tag : uint32_t { kRefe = 0, kCnt, kNext, kRef, kRefs, kCall, kRet, kEnd };

        bool logOn()
        {
            static const bool on = [] {
                const char *e = std::getenv("PS2X_BENCH_IPU_LOG");
                return e && *e == '1';
            }();
            return on;
        }

        uint32_t loadLe32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
        uint32_t loadBe32(const uint8_t *p) { return static_cast<uint32_t>(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

        uint32_t field(uint32_t word, uint32_t shift, uint32_t width) { return (word >> shift) & ((1u << width) - 1); }
        void setField(uint32_t &word, uint32_t shift, uint32_t width, uint32_t value)
        {
            const uint32_t mask = ((1u << width) - 1) << shift;
            word = (word & ~mask) | ((value << shift) & mask);
        }

        // ---- The picture arithmetic ----

        // The 8-point inverse DCT of the decoder (a fixed-point Chen-Wang factorisation, 11-bit cosines): one row
        // or one column, its eight frequencies in natural order, written back as eight samples. The row pass keeps
        // 8 fraction bits less than the column pass (rounding 128 >> 8, then 65536 >> 17).
        constexpr int kC1 = 2841, kC2 = 2676, kC3 = 2408, kC5 = 1609, kC6 = 1108, kC7 = 565; // 2048*sqrt2*cos(k*pi/16)

        // The rotation x*c_a + y*c_b in the shared-product form the decoder computes it in
        void rotate(int x, int y, int cs, int cl, int &plus, int &minus)
        {
            const int shared = cs * (x + y);
            plus = shared + (cl - cs) * y;
            minus = shared - (cl + cs) * x;
        }

        template <bool kColumn>
        void idct8(int16_t *v, int step)
        {
            const int f0 = v[0], f1 = v[step], f2 = v[2 * step], f3 = v[3 * step], f4 = v[4 * step], f5 = v[5 * step],
                      f6 = v[6 * step], f7 = v[7 * step];
            // even half: frequencies 0, 4 (exact) and 2, 6 (rotated)
            const int base = (f0 << 11) + (kColumn ? 65536 : 128);
            const int sum04 = base + (f4 << 11), dif04 = base - (f4 << 11);
            int e26p = 0, e26m = 0;
            rotate(f6, f2, kC6, kC2, e26p, e26m);
            const int e0 = sum04 + e26p, e1 = dif04 + e26m, e2 = dif04 - e26m, e3 = sum04 - e26p;
            // odd half: frequencies 1, 7 and 3, 5 rotated, then the middle pair turned by 45 degrees (181/256)
            int o17p = 0, o17m = 0, o35p = 0, o35m = 0;
            rotate(f7, f1, kC7, kC1, o17p, o17m);
            rotate(f3, f5, kC3, kC5, o35p, o35m);
            const int o0 = o17p + o35p, o3 = o17m + o35m;
            int u = o17p - o35p, w = o17m - o35m, o1 = 0, o2 = 0;
            if (kColumn)
            {
                u >>= 8;
                w >>= 8;
                o1 = (u + w) * 181;
                o2 = (u - w) * 181;
            }
            else
            {
                o1 = ((u + w) * 181) >> 8;
                o2 = ((u - w) * 181) >> 8;
            }
            constexpr int shift = kColumn ? 17 : 8;
            v[0] = static_cast<int16_t>((e0 + o0) >> shift);
            v[step] = static_cast<int16_t>((e1 + o1) >> shift);
            v[2 * step] = static_cast<int16_t>((e2 + o2) >> shift);
            v[3 * step] = static_cast<int16_t>((e3 + o3) >> shift);
            v[4 * step] = static_cast<int16_t>((e3 - o3) >> shift);
            v[5 * step] = static_cast<int16_t>((e2 - o2) >> shift);
            v[6 * step] = static_cast<int16_t>((e1 - o1) >> shift);
            v[7 * step] = static_cast<int16_t>((e0 - o0) >> shift);
        }

        void inverseDct(int16_t (&b)[64])
        {
            for (int row = 0; row < 64; row += 8)
            {
                int16_t *r = b + row;
                bool acZero = true;
                for (int k = 1; k < 8; ++k)
                    acZero = acZero && r[k] == 0;
                if (acZero) // a flat row: its DC scaled to the row pass's output
                {
                    const int16_t flat = static_cast<int16_t>(static_cast<uint16_t>(r[0] << 3));
                    std::fill(r, r + 8, flat);
                    continue;
                }
                idct8<false>(r, 1);
            }
            for (int col = 0; col < 8; ++col)
                idct8<true>(b + col, 8);
        }

        uint8_t clamp8(int v) { return static_cast<uint8_t>(v < 0 ? 0 : v > 255 ? 255 : v); }

        // ---- The macroblocks ----

        struct Mb8
        {
            uint8_t y[16 * 16], cb[8 * 8], cr[8 * 8];
        };
        struct Mb16
        {
            int16_t y[16 * 16], cb[8 * 8], cr[8 * 8];
        };
        struct Rgb32
        {
            uint8_t p[16 * 16 * 4]; // r, g, b, a
        };
        struct Rgb16
        {
            uint16_t p[16 * 16]; // r 0-4, g 5-9, b 10-14, a 15
        };
        static_assert(sizeof(Mb8) == 384 && sizeof(Mb16) == 768 && sizeof(Rgb32) == 1024 && sizeof(Rgb16) == 512);

        class Device
        {
        public:
            Host host;
            uint64_t now = 0;

            // ---- Registers and channels ----
            uint32_t regs[16] = {};
            struct Channel
            {
                uint32_t chcr = 0, madr = 0, qwc = 0, tadr = 0;
                bool started() const { return chcr & 0x100u; }
                uint32_t mode() const { return (chcr >> 2) & 3u; }
                bool tagIrqEnabled() const { return chcr & 0x80u; }
                uint32_t tagId() const { return (chcr >> 28) & 7u; }
                bool tagIrq() const { return chcr >> 31; }
            } from, to; // channel 3, channel 4
            uint32_t sts = 0, stallAddress = 0;

            void reset()
            {
                std::memset(regs, 0, sizeof regs);
                from = {};
                to = {};
                pending = stalled = 0;
                toCycles = 0;
                window = {};
                inQ = {};
                outQ = {};
                inHead = inTail = outHead = outTail = 0;
                wantData = waitFrom = waitTo = false;
                current = kNoCommand;
                job.reset();
                dec = Decoder{};
                pattern = 0;
                toLoading = false;
                toEnded = true;
            }

            // ---- The EE's events ----
            uint32_t pending = 0, stalled = 0, toCycles = 0;

            void post(int ev, int64_t cycles)
            {
                if (cycles < 4 && !(stalled & (1u << ev)))
                    cycles = 0;
                pending |= 1u << ev;
                if (ev == kEvToIpu)
                    toCycles = static_cast<uint32_t>(cycles);
                const uint64_t due = now + static_cast<uint64_t>(cycles < 0 ? 0 : cycles);
                host.schedule(kKeyBase + static_cast<uint32_t>(ev), due, [this, ev](uint64_t at) {
                    if (!(pending & (1u << ev)))
                        return;
                    pending &= ~(1u << ev);
                    now = at;
                    if (logOn())
                        std::fprintf(stderr, "[bench-ipu] event %d at %llu\n", ev, static_cast<unsigned long long>(at));
                    fire(ev);
                });
            }
            void postOnce(int ev, int64_t cycles)
            {
                if (!(pending & (1u << ev)))
                    post(ev, cycles);
            }
            void drop(int ev)
            {
                pending &= ~(1u << ev);
                if (host.cancel)
                    host.cancel(kKeyBase + static_cast<uint32_t>(ev));
            }
            void stall(int ev, bool on)
            {
                if (on)
                    stalled |= 1u << ev;
                else
                    stalled &= ~(1u << ev);
            }
            void fire(int ev)
            {
                if (ev == kEvFromIpu)
                    fromEvent();
                else if (ev == kEvToIpu)
                    toEvent();
                else if (ev == kEvProcess)
                    process();
            }

            void intc()
            {
                if (logOn())
                    std::fprintf(stderr, "[bench-ipu] intc %u at %llu\n", kIntcIpu, static_cast<unsigned long long>(now));
                host.intcIrq(kIntcIpu);
            }
            void dmac(uint32_t channel)
            {
                if (logOn())
                    std::fprintf(stderr, "[bench-ipu] dmac %u at %llu\n", channel, static_cast<unsigned long long>(now));
                host.dmacIrq(channel);
            }

            uint32_t &ctrl() { return regs[kCtrl]; }
            bool busy() { return ctrl() & kBusy; }

            // ---- The FIFOs ----
            using Qword = std::array<uint8_t, 16>;
            std::array<Qword, 8> inQ{}, outQ{};
            uint32_t inHead = 0, inTail = 0, outHead = 0, outTail = 0;
            bool wantData = false, waitFrom = false, waitTo = false;

            uint32_t outCount() { return field(ctrl(), kOfc, 4); }

            // Up to n quadwords in; how many went
            uint32_t pushIn(const uint8_t *src, uint32_t n)
            {
                const uint32_t room = 8 - window.ifc, k = std::min(n, room);
                for (uint32_t i = 0; i < k; ++i, inTail = (inTail + 1) & 7)
                    std::memcpy(inQ[inTail].data(), src + 16 * i, 16);
                window.ifc += k;
                if (window.ifc == 8)
                    wantData = false;
                return k;
            }
            // A quadword out of the input FIFO into the bit window; asks channel 4 for more when it runs low
            bool popIn(uint8_t *dst)
            {
                if (window.ifc <= 1)
                {
                    wantData = true;
                    if (to.started() && toCycles == kStallMark)
                        post(kEvToIpu, std::min(8u, to.qwc));
                    if (window.ifc == 0)
                        return false;
                }
                std::memcpy(dst, inQ[inHead].data(), 16);
                inHead = (inHead + 1) & 7;
                --window.ifc;
                return true;
            }
            void clearIn()
            {
                inQ = {};
                window.ifc = 0;
                setField(ctrl(), kIfc, 4, 0);
                inHead = inTail = 0;
                wantData = true;
                if (to.started() && toCycles == kStallMark)
                    post(kEvToIpu, 4);
            }
            uint32_t pushOut(const uint8_t *src, uint32_t n)
            {
                const uint32_t k = std::min(n, 8 - outCount());
                if (k == 0)
                    return 0;
                for (uint32_t i = 0; i < k; ++i, outTail = (outTail + 1) & 7)
                    std::memcpy(outQ[outTail].data(), src + 16 * i, 16);
                setField(ctrl(), kOfc, 4, outCount() + k);
                if (from.started())
                    post(kEvFromIpu, 1);
                return k;
            }
            void popOut(uint8_t *dst, uint32_t n)
            {
                setField(ctrl(), kOfc, 4, outCount() - n);
                for (uint32_t i = 0; i < n; ++i, outHead = (outHead + 1) & 7)
                    std::memcpy(dst + 16 * i, outQ[outHead].data(), 16);
            }
            void clearOut()
            {
                outQ = {};
                setField(ctrl(), kOfc, 4, 0);
                outHead = outTail = 0;
            }

            // ---- The bit window: two quadwords of the input, the bit position in the first (BP), how many of the
            // two hold data (FP), the input FIFO's count (IFC) ----
            struct Window
            {
                uint8_t buf[32] = {};
                uint32_t bp = 0, fp = 0, ifc = 0;
            } window;

            // Room for n more bits past BP, taken from the FIFO; false (the IPU waits on its input) when it runs out
            bool have(uint32_t n)
            {
                while (window.fp * 128 < window.bp + n)
                {
                    if (!popIn(window.buf + 16 * window.fp))
                    {
                        waitTo = true;
                        return false;
                    }
                    ++window.fp;
                }
                return true;
            }
            // BP moved on n bits (the window refilled first, as far as it can); past the first quadword, the second
            // takes its place
            void skip(uint32_t n)
            {
                have(n);
                window.bp += n;
                if (window.bp < 128)
                    return;
                window.bp -= 128;
                if (window.fp == 2)
                {
                    std::memcpy(window.buf, window.buf + 16, 16);
                    window.fp = 1;
                }
                else
                    window.fp = popIn(window.buf) ? 1 : 0;
            }
            void byteAlign()
            {
                window.bp = (window.bp + 7) & ~7u;
                skip(0);
            }
            // The next n bits (1-32), not consumed; read from the window as it stands
            uint32_t look(uint32_t n)
            {
                const uint32_t word = loadBe32(window.buf + window.bp / 8) << (window.bp & 7);
                return word >> (32 - n);
            }
            int32_t lookSigned(uint32_t n)
            {
                const int32_t word = static_cast<int32_t>(loadBe32(window.buf + window.bp / 8) << (window.bp & 7));
                return word >> (32 - n);
            }
            uint32_t take(uint32_t n)
            {
                const uint32_t v = look(n);
                skip(n);
                return v;
            }
            // The next bytes of the stream (from BP, any bit offset), optionally consumed; false when the input lacks
            bool bytes(uint8_t *dst, uint32_t count, bool consume)
            {
                if (!have(8 * count))
                    return false;
                const uint8_t *src = window.buf + window.bp / 8;
                const uint32_t s = window.bp & 7;
                for (uint32_t k = 0; k < count; ++k)
                    dst[k] = s ? static_cast<uint8_t>(src[k] << s | src[k + 1] >> (8 - s)) : src[k];
                if (consume)
                    skip(8 * count);
                return true;
            }
            bool word32(uint32_t &value)
            {
                uint8_t b[4];
                if (!bytes(b, 4, false))
                    return false;
                value = loadBe32(b);
                return true;
            }

            // ---- The decoder's state ----
            struct Decoder
            {
                int16_t block[64] = {};
                uint8_t niq[64] = {}, iq[64] = {};
                Mb8 mb8{};
                Mb16 mb16{};
                Rgb32 rgb32{};
                Rgb16 rgb16{};
                uint16_t clut[16] = {};
                uint8_t indices[128] = {};
                uint16_t threshold[2] = {};
                int16_t dc[3] = {};
                int quantizer = 0, codingType = 0, dcPrecision = 0, framePredFrameDct = 0, qScaleType = 0, intraVlc = 0,
                    alternateScan = 0, mpeg1 = 0, sgn = 0, dte = 0, ofm = 0, modes = 0, dcReset = 0, pattern = 0;
                // the macroblock on its way out
                const uint8_t *out = nullptr;
                uint32_t outLeft = 0;
            } dec;
            uint32_t pattern = 0; // CBP as IPU_CTRL shows it
            // A decode's output first waits for the process event once (then not again until the command ends)
            bool bdecFirstOut = true, idecFirstOut = true;

            void resetDc()
            {
                const int16_t v = static_cast<int16_t>(128 << dec.dcPrecision);
                dec.dc[0] = dec.dc[1] = dec.dc[2] = v;
            }
            void setOut(const void *data, uint32_t qwords)
            {
                dec.out = static_cast<const uint8_t *>(data);
                dec.outLeft = qwords;
            }
            // As much of the macroblock as the output FIFO takes; how many quadwords went
            uint32_t sendOut()
            {
                const uint32_t n = pushOut(dec.out, dec.outLeft);
                dec.out += 16 * n;
                dec.outLeft -= n;
                return n;
            }
            // The output channel can't take a decoded macroblock now
            bool outputHeld() { return !from.started() || outCount() != 0 || from.qwc == 0; }

            // ---- Decoding ----

            int dcDifference(bool luma)
            {
                const vlc::Entry &e = (luma ? vlc::dcSizeLuma() : vlc::dcSizeChroma())(look(16));
                skip(e.length);
                const int size = e.a;
                if (size == 0)
                    return 0;
                int diff = static_cast<int>(take(static_cast<uint32_t>(size)));
                if (!(diff & (1 << (size - 1))))
                    diff -= (1 << size) - 1;
                return diff;
            }

            const uint8_t *scanOrder() const { return dec.alternateScan ? vlc::kAlternate : vlc::kZigZag; }

            static void saturate(int &v)
            {
                if (v < -2048)
                    v = -2048;
                else if (v > 2047)
                    v = 2047;
            }

            // An intra block (cc: 0 luma, 1 Cb, 2 Cr) into 8-bit samples
            Job intraBlock(int cc, uint8_t *dest, int stride)
            {
                while (!have(16))
                    co_await Wait{};
                dec.dc[cc] = static_cast<int16_t>(dec.dc[cc] + dcDifference(cc == 0));
                dec.block[0] = static_cast<int16_t>(dec.dc[cc] << (3 - dec.dcPrecision));

                const bool b15 = dec.intraVlc && !dec.mpeg1;
                const vlc::Table &codes = b15 ? vlc::coefficientsIntra() : vlc::coefficients();
                const uint8_t *scan = scanOrder();
                for (int i = 1;; ++i)
                {
                    while (!have(16))
                        co_await Wait{};
                    const vlc::Entry &e = codes(look(16));
                    if (e.length == 0)
                        break;
                    skip(e.length);
                    if (e.a == vlc::kEndOfBlock)
                        break;
                    const bool escape = e.a == vlc::kEscape;
                    i += escape ? static_cast<int>(take(6)) : e.a;
                    if (i >= 64)
                        break;
                    while (!have(16))
                        co_await Wait{};
                    const int weight = dec.quantizer * dec.iq[i];
                    int v = 0;
                    if (escape && !dec.mpeg1)
                    {
                        v = (lookSigned(12) * weight) >> 4;
                        skip(12);
                    }
                    else if (escape)
                    {
                        v = lookSigned(8);
                        skip(8);
                        if (!(v & 0x7f))
                            v = static_cast<int>(take(8)) + 2 * v;
                        v = (v * weight) >> 4;
                        v = (v + ~(v >> 31)) | 1;
                    }
                    else
                    {
                        v = (e.b * weight) >> 4;
                        if (dec.mpeg1)
                            v = (v - 1) | 1;
                        const int sign = lookSigned(1);
                        v = (v ^ sign) - sign;
                        skip(1);
                    }
                    saturate(v);
                    dec.block[scan[i]] = static_cast<int16_t>(v);
                }
                inverseDct(dec.block);
                for (int y = 0; y < 8; ++y)
                    for (int x = 0; x < 8; ++x)
                        dest[y * stride + x] = clamp8(dec.block[y * 8 + x]);
                std::memset(dec.block, 0, sizeof dec.block);
            }

            // A non-intra block into 16-bit samples
            Job interBlock(int16_t *dest, int stride)
            {
                std::memset(dec.block, 0, sizeof dec.block);
                const uint8_t *scan = scanOrder();
                for (int i = 0;; ++i)
                {
                    while (!have(16))
                        co_await Wait{};
                    const vlc::Entry &e = (i == 0 ? vlc::coefficientsFirst() : vlc::coefficients())(look(16));
                    if (e.length == 0)
                        break;
                    skip(e.length);
                    if (e.a == vlc::kEndOfBlock)
                        break;
                    const bool escape = e.a == vlc::kEscape;
                    i += escape ? static_cast<int>(take(6)) : e.a;
                    if (i >= 64)
                        break;
                    while (!have(16))
                        co_await Wait{};
                    const int weight = dec.quantizer * dec.niq[i];
                    int v = 0;
                    if (escape && !dec.mpeg1)
                    {
                        v = ((2 * (lookSigned(12) + lookSigned(1)) + 1) * weight) >> 5;
                        skip(12);
                    }
                    else if (escape)
                    {
                        v = lookSigned(8);
                        skip(8);
                        if (!(v & 0x7f))
                            v = static_cast<int>(take(8)) + 2 * v;
                        v = ((2 * (v + (v >> 31)) + 1) * weight) / 32;
                        v = (v + ~(v >> 31)) | 1;
                    }
                    else
                    {
                        const int sign = lookSigned(1);
                        v = ((2 * e.b + 1) * weight) >> 5;
                        v = (v ^ sign) - sign;
                        skip(1);
                    }
                    saturate(v);
                    dec.block[scan[i]] = static_cast<int16_t>(v);
                }
                inverseDct(dec.block);
                for (int y = 0; y < 8; ++y)
                    std::memcpy(dest + y * stride, dec.block + y * 8, 16);
                std::memset(dec.block, 0, sizeof dec.block);
            }

            // The macroblock_type (and what follows it in a frame picture) as VDEC answers it
            int macroblockModes()
            {
                using namespace vlc;
                switch (dec.codingType)
                {
                case 1: // I
                {
                    if (look(2) == 0)
                        return 0;
                    const Entry &e = typeI()(look(16));
                    skip(e.length);
                    int m = e.a;
                    if (!dec.framePredFrameDct)
                        m |= static_cast<int>(take(1)) * kDctInterlaced;
                    return m;
                }
                case 2: // P
                {
                    if (look(6) == 0)
                        return 0;
                    const Entry &e = typeP()(look(16));
                    skip(e.length);
                    int m = e.a;
                    if (dec.framePredFrameDct)
                    {
                        if (m & kForward)
                            m |= kMotionFrame;
                        return m;
                    }
                    if (m & kForward)
                        m |= static_cast<int>(take(2)) * 64;
                    if (m & (kIntra | kPattern))
                        m |= static_cast<int>(take(1)) * kDctInterlaced;
                    return m;
                }
                case 3: // B
                {
                    if (look(6) == 0)
                        return 0;
                    const Entry &e = typeB()(look(16));
                    skip(e.length);
                    int m = e.a;
                    if (dec.framePredFrameDct)
                        m |= kMotionFrame;
                    else
                    {
                        if (!(m & kIntra))
                            m |= static_cast<int>(take(2)) * 64;
                        if (m & (kIntra | kPattern))
                            m |= static_cast<int>(take(1)) * kDctInterlaced;
                    }
                    return m | e.length << 16;
                }
                case 4: // D
                    if (take(1) == 0)
                        return 0;
                    return kIntra | 1 << 16;
                default:
                    return 0;
                }
            }

            // YCbCr (mb8) to RGBA (rgb32), with IPU_CTRL's thresholds on the alpha, then the sign flip of IDEC's SGN
            void colourConvert(bool sgn)
            {
                // (01/01/2027, M2c) the same sums from tables of each sample's term, made once (the products of a byte)
                struct Terms
                {
                    int16_t luma[256], red[256], greenCr[256], greenCb[256], blue[256];
                    Terms()
                    {
                        for (int v = 0; v < 256; ++v)
                        {
                            const int c = v - 128;
                            luma[v] = static_cast<int16_t>((0x95 * std::max(0, v - 16)) >> 6);
                            red[v] = static_cast<int16_t>((0xcc * c) >> 6);
                            greenCr[v] = static_cast<int16_t>((-0x68 * c) >> 6);
                            greenCb[v] = static_cast<int16_t>((-0x32 * c) >> 6);
                            blue[v] = static_cast<int16_t>((0x102 * c) >> 6);
                        }
                    }
                };
                static const Terms t;
                for (int y = 0; y < 16; ++y)
                {
                    const uint8_t *row = dec.mb8.y + y * 16, *crRow = dec.mb8.cr + (y >> 1) * 8, *cbRow = dec.mb8.cb + (y >> 1) * 8;
                    uint8_t *p = dec.rgb32.p + 4 * (y * 16);
                    for (int x = 0; x < 16; ++x, p += 4)
                    {
                        const int luma = t.luma[row[x]] + 1;
                        const uint8_t cr = crRow[x >> 1], cb = cbRow[x >> 1];
                        p[0] = clamp8((luma + t.red[cr]) >> 1);
                        p[1] = clamp8((luma + t.greenCr[cr] + t.greenCb[cb]) >> 1);
                        p[2] = clamp8((luma + t.blue[cb]) >> 1);
                        p[3] = 0x80;
                    }
                }
                const int t0 = dec.threshold[0], t1 = dec.threshold[1];
                if (t0 > 0 || t1 > 0)
                {
                    for (int k = 0; k < 256; ++k)
                    {
                        uint8_t *p = dec.rgb32.p + 4 * k;
                        const auto below = [p](int t) { return p[0] < t && p[1] < t && p[2] < t; };
                        if (t0 > 0 && below(t0))
                            std::memset(p, 0, 4);
                        else if (below(t1))
                            p[3] = 0x40;
                    }
                    // (with a threshold set, the reference leaves the samples' signs as they are)
                    return;
                }
                if (sgn)
                    for (int k = 0; k < 256; ++k)
                        for (int c = 0; c < 3; ++c)
                            dec.rgb32.p[4 * k + c] ^= 0x80;
            }

            // RGBA to RGB 5:5:5 (+ the alpha bit for 0x40), with the 4x4 ordered dither when DTE is set
            void toRgb16(bool dither)
            {
                static constexpr int kDither[4][4] = {{-4, 0, -3, 1}, {2, -2, 3, -1}, {-3, 1, -4, 0}, {3, -1, 2, -2}};
                for (int y = 0; y < 16; ++y)
                    for (int x = 0; x < 16; ++x)
                    {
                        const uint8_t *p = dec.rgb32.p + 4 * (y * 16 + x);
                        const int d = dither ? kDither[y & 3][x & 3] : 0;
                        const uint32_t r = clamp8(p[0] + d) >> 3, g = clamp8(p[1] + d) >> 3, b = clamp8(p[2] + d) >> 3;
                        dec.rgb16.p[y * 16 + x] = static_cast<uint16_t>(r | g << 5 | b << 10 | (p[3] == 0x40 ? 0x8000u : 0u));
                    }
            }

            // Each 5:5:5 colour to its nearest VQ table entry (squared distance over the three channels, the first
            // entry of equals kept), two 4-bit indices a byte, the left pixel in the low nibble
            void quantiseToClut()
            {
                const auto channels = [](uint16_t c) { return std::array<int, 3>{c & 31, (c >> 5) & 31, (c >> 10) & 31}; };
                const auto nearest = [&](uint16_t colour) {
                    const std::array<int, 3> want = channels(colour);
                    uint8_t found = 0;
                    int least = -1;
                    for (uint8_t entry = 0; entry < 16; ++entry)
                    {
                        const std::array<int, 3> have = channels(dec.clut[entry]);
                        int d2 = 0;
                        for (int ch = 0; ch < 3; ++ch)
                            d2 += (want[ch] - have[ch]) * (want[ch] - have[ch]);
                        if (least < 0 || d2 < least)
                        {
                            least = d2;
                            found = entry;
                        }
                    }
                    return found;
                };
                for (int p = 0; p < 256; p += 2)
                    dec.indices[p / 2] = static_cast<uint8_t>(nearest(dec.rgb16.p[p + 1]) << 4 | nearest(dec.rgb16.p[p]));
            }

            // After a slice: the next start code found (SCD) or not (ECD) where the stream holds a zero byte,
            // looked for again from the start each time the input runs out
            Job findStartCode()
            {
                for (;;)
                {
                    uint8_t next = 0;
                    if (!bytes(&next, 1, false))
                    {
                        co_await Wait{};
                        continue;
                    }
                    bool ranOut = false;
                    if (next == 0)
                    {
                        byteAlign();
                        for (;;)
                        {
                            if (!have(24))
                            {
                                ranOut = true;
                                break;
                            }
                            const uint32_t code = look(24);
                            if (code != 0)
                            {
                                ctrl() |= code == 1 ? kScd : kEcd;
                                break;
                            }
                            skip(8);
                        }
                    }
                    if (!ranOut)
                        co_return;
                    co_await Wait{};
                }
            }

            Job readTop()
            {
                while (!word32(regs[kTop]))
                    co_await Wait{};
            }

            // A child coroutine run inside a command's: each of its waits is the command's
#define BENCH_IPU_RUN(child)                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        Job sub_ = (child);                                                                                            \
        while (!sub_.step())                                                                                           \
            co_await Wait{};                                                                                           \
    } while (0)
            // The same, but each time the command is taken up again it first waits while the output is held
#define BENCH_IPU_RUN_HELD(child)                                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
        Job sub_ = (child);                                                                                            \
        while (!sub_.step())                                                                                           \
        {                                                                                                              \
            co_await Wait{};                                                                                           \
            while (outputHeld())                                                                                       \
            {                                                                                                          \
                waitFrom = true;                                                                                       \
                co_await Wait{};                                                                                       \
            }                                                                                                          \
        }                                                                                                              \
    } while (0)

            // BDEC: one macroblock's blocks out as 16-bit samples
            Job runBdec()
            {
                if (dec.dcReset)
                    resetDc();
                ctrl() &= ~kEcd;
                regs[kTop] = 0;
                dec.mb8 = {};
                dec.mb16 = {};
                while (!have(32))
                    co_await Wait{};
                while (outputHeld())
                {
                    waitFrom = true;
                    co_await Wait{};
                }
                const bool fieldDct = dec.modes & vlc::kDctInterlaced;
                if (dec.modes & vlc::kIntra)
                {
                    dec.pattern = 0x3F;
                    const int off = fieldDct ? 16 : 128, stride = fieldDct ? 32 : 16;
                    uint8_t *y = dec.mb8.y;
                    BENCH_IPU_RUN_HELD(intraBlock(0, y, stride));
                    BENCH_IPU_RUN_HELD(intraBlock(0, y + 8, stride));
                    BENCH_IPU_RUN_HELD(intraBlock(0, y + off, stride));
                    BENCH_IPU_RUN_HELD(intraBlock(0, y + off + 8, stride));
                    BENCH_IPU_RUN_HELD(intraBlock(1, dec.mb8.cb, 8));
                    BENCH_IPU_RUN_HELD(intraBlock(2, dec.mb8.cr, 8));
                    const uint8_t *s = reinterpret_cast<const uint8_t *>(&dec.mb8);
                    int16_t *d = reinterpret_cast<int16_t *>(&dec.mb16);
                    for (size_t k = 0; k < sizeof(Mb8); ++k)
                        d[k] = s[k];
                }
                else if (dec.modes & vlc::kPattern)
                {
                    const vlc::Entry &e = vlc::blockPattern()(look(16));
                    skip(e.length);
                    dec.pattern = e.a;
                    const int off = fieldDct ? 16 : 128, stride = fieldDct ? 32 : 16;
                    int16_t *y = dec.mb16.y;
                    if (dec.pattern & 0x20)
                        BENCH_IPU_RUN_HELD(interBlock(y, stride));
                    if (dec.pattern & 0x10)
                        BENCH_IPU_RUN_HELD(interBlock(y + 8, stride));
                    if (dec.pattern & 0x08)
                        BENCH_IPU_RUN_HELD(interBlock(y + off, stride));
                    if (dec.pattern & 0x04)
                        BENCH_IPU_RUN_HELD(interBlock(y + off + 8, stride));
                    if (dec.pattern & 0x02)
                        BENCH_IPU_RUN_HELD(interBlock(dec.mb16.cb, 8));
                    if (dec.pattern & 0x01)
                        BENCH_IPU_RUN_HELD(interBlock(dec.mb16.cr, 8));
                }
                ctrl() &= ~kScd;
                pattern = static_cast<uint32_t>(dec.pattern);
                setOut(&dec.mb16, sizeof(Mb16) / 16);

                if (bdecFirstOut)
                {
                    bdecFirstOut = false;
                    waitFrom = waitTo = false;
                    postOnce(kEvProcess, 64);
                    co_await Wait{};
                }
                uint32_t sent = sendOut();
                while (dec.outLeft)
                {
                    waitFrom = true;
                    co_await Wait{};
                    sent = sendOut();
                }
                if (sent)
                {
                    waitFrom = true;
                    co_await Wait{};
                }
                BENCH_IPU_RUN(findStartCode());
                BENCH_IPU_RUN(readTop());
                bdecFirstOut = true;
            }

            // IDEC: a slice of intra macroblocks, each converted to RGB on the way out
            Job runIdec()
            {
                resetDc();
                regs[kTop] = 0;
                ctrl() &= ~kEcd;
                while (!have(32))
                    co_await Wait{};
                for (;;)
                {
                    while (outputHeld())
                    {
                        waitFrom = true;
                        co_await Wait{};
                    }
                    dec.modes = macroblockModes();
                    if (dec.modes & vlc::kQuant)
                    {
                        const uint32_t code = take(5);
                        dec.quantizer = dec.qScaleType ? vlc::kNonLinearScale[code] : static_cast<int>(code << 1);
                    }
                    dec.pattern = 0x3F;
                    dec.mb8 = {};
                    dec.rgb32 = {};
                    const bool fieldDct = dec.modes & vlc::kDctInterlaced;
                    const int off = fieldDct ? 16 : 128, stride = fieldDct ? 32 : 16;
                    uint8_t *y = dec.mb8.y;
                    BENCH_IPU_RUN_HELD(intraBlock(0, y, stride));
                    BENCH_IPU_RUN_HELD(intraBlock(0, y + 8, stride));
                    BENCH_IPU_RUN_HELD(intraBlock(0, y + off, stride));
                    BENCH_IPU_RUN_HELD(intraBlock(0, y + off + 8, stride));
                    BENCH_IPU_RUN_HELD(intraBlock(1, dec.mb8.cb, 8));
                    BENCH_IPU_RUN_HELD(intraBlock(2, dec.mb8.cr, 8));
                    colourConvert(dec.sgn);
                    if (dec.ofm == 0)
                        setOut(&dec.rgb32, sizeof(Rgb32) / 16);
                    else
                    {
                        toRgb16(dec.dte);
                        setOut(&dec.rgb16, sizeof(Rgb16) / 16);
                    }

                    if (idecFirstOut)
                    {
                        idecFirstOut = false;
                        waitFrom = waitTo = false;
                        postOnce(kEvProcess, 64);
                        co_await Wait{};
                        while (outputHeld())
                        {
                            waitFrom = true;
                            co_await Wait{};
                        }
                    }
                    uint32_t sent = sendOut();
                    while (dec.outLeft)
                    {
                        waitFrom = true;
                        co_await Wait{};
                        while (outputHeld())
                        {
                            waitFrom = true;
                            co_await Wait{};
                        }
                        sent = sendOut();
                    }
                    int skipped = 0;
                    if (sent)
                    {
                        waitFrom = true;
                        co_await Wait{};
                    }
                    idecFirstOut = true;

                    // the next macroblock's address increment: escapes and stuffing taken, the slice ends at any
                    // other code that isn't one
                    const vlc::Entry *increment = nullptr;
                    for (;;)
                    {
                        while (!have(16))
                            co_await Wait{};
                        const vlc::Entry &e = vlc::addressIncrement()(look(16));
                        if (e.length != 0 && e.a <= 33)
                        {
                            increment = &e;
                            break;
                        }
                        if (e.length != 0 && e.a == 34)
                        {
                            skipped += 33;
                            skip(11);
                            continue;
                        }
                        if (e.length != 0 && e.a == 35)
                        {
                            skip(11);
                            continue;
                        }
                        break;
                    }
                    if (!increment)
                        break;
                    skip(increment->length);
                    skipped += increment->a - 1;
                    if (skipped)
                        resetDc();
                    while (!have(16))
                        co_await Wait{};
                }
                ctrl() &= ~kScd;
                pattern = static_cast<uint32_t>(dec.pattern);
                BENCH_IPU_RUN(findStartCode());
                BENCH_IPU_RUN(readTop());
            }

            Job runVdec(uint32_t command)
            {
                while (!have(32))
                    co_await Wait{};
                int32_t data = 0;
                switch ((command >> 26) & 3)
                {
                case 0: // macroblock_address_increment
                {
                    dec.mpeg1 = (ctrl() & kMp1) != 0;
                    const vlc::Entry &e = vlc::addressIncrement()(look(16));
                    if (e.length != 0 && e.a <= 33)
                    {
                        skip(e.length);
                        data = e.a | e.length << 16;
                    }
                    else if (e.length != 0 && e.a == 34)
                    {
                        skip(11);
                        data = 0xb0023;
                    }
                    else if (e.length != 0 && e.a == 35 && dec.mpeg1)
                    {
                        skip(11);
                        data = 0xb0022;
                    }
                    break;
                }
                case 1: // macroblock_type
                {
                    dec.framePredFrameDct = 1;
                    const int type = static_cast<int>(field(ctrl(), kPct, 3));
                    dec.codingType = type > 0 ? type : 1;
                    data = macroblockModes();
                    break;
                }
                case 2: // motion_code
                    if (look(16) & 0x8000)
                    {
                        skip(1);
                        data = 0x10000;
                    }
                    else
                    {
                        const vlc::Entry &e = vlc::motionCode()(look(16));
                        skip(e.length);
                        const int sign = lookSigned(1);
                        skip(1);
                        data = ((e.a ^ sign) - sign) | e.length << 16;
                    }
                    break;
                default: // dmvector
                {
                    const vlc::Entry &e = vlc::dualPrime()(look(16));
                    skip(e.length);
                    data = e.a | e.length << 16;
                    break;
                }
                }
                regs[kCmdData] = static_cast<uint32_t>(data);
                if (data == 0)
                    ctrl() |= kEcd;
                else
                    ctrl() &= ~kEcd;
                BENCH_IPU_RUN(readTop());
            }

            Job runFdec()
            {
                while (!word32(regs[kCmdData]))
                    co_await Wait{};
                regs[kTop] = regs[kCmdData];
            }

            Job runTable(uint8_t *dst, uint32_t qwordsHalf)
            {
                for (uint32_t k = 0; k < qwordsHalf; ++k)
                    while (!bytes(dst + 8 * k, 8, true))
                        co_await Wait{};
            }

            Job runCsc(uint32_t command)
            {
                const uint32_t count = command & 0x7ff;
                const bool dither = (command >> 26) & 1, rgb16 = (command >> 27) & 1;
                for (uint32_t m = 0; m < count; ++m)
                {
                    BENCH_IPU_RUN(runTable(reinterpret_cast<uint8_t *>(&dec.mb8), sizeof(Mb8) / 8));
                    colourConvert(false);
                    if (rgb16)
                        toRgb16(dither);
                    const uint8_t *data = rgb16 ? reinterpret_cast<const uint8_t *>(&dec.rgb16) : dec.rgb32.p;
                    const uint32_t total = rgb16 ? 32 : 64;
                    uint32_t done = 0;
                    for (;;)
                    {
                        done += pushOut(data + 16 * done, total - done);
                        if (done == total)
                            break;
                        waitFrom = true;
                        co_await Wait{};
                    }
                }
            }

            Job runPack(uint32_t command)
            {
                const uint32_t count = command & 0x7ff;
                const bool dither = (command >> 26) & 1, rgb16 = (command >> 27) & 1;
                for (uint32_t m = 0; m < count; ++m)
                {
                    BENCH_IPU_RUN(runTable(dec.rgb32.p, sizeof(Rgb32) / 8));
                    toRgb16(dither);
                    if (!rgb16)
                        quantiseToClut();
                    const uint8_t *data = rgb16 ? reinterpret_cast<const uint8_t *>(&dec.rgb16) : dec.indices;
                    const uint32_t total = rgb16 ? 32 : 8;
                    uint32_t done = 0;
                    for (;;)
                    {
                        done += pushOut(data + 16 * done, total - done);
                        if (done == total)
                            break;
                        waitFrom = true;
                        co_await Wait{};
                    }
                }
            }
#undef BENCH_IPU_RUN
#undef BENCH_IPU_RUN_HELD

            // ---- Commands ----
            uint32_t current = kNoCommand;
            Job job;

            uint32_t currentCommand() const { return current >> 28; }

            void command(uint32_t v)
            {
                ctrl() &= ~(kEcd | kScd);
                job.reset();
                current = v;
                const uint32_t cmd = v >> 28;
                const uint32_t forward = v & 0x3f;
                switch (cmd)
                {
                case kBclr:
                    clearIn();
                    window = {};
                    window.bp = v & 0x7f;
                    regs[kCmdBusy] = 0;
                    intc();
                    ctrl() &= ~kBusy;
                    return;
                case kSetTh:
                    dec.threshold[0] = static_cast<uint16_t>(v & 0x1ff);
                    dec.threshold[1] = static_cast<uint16_t>((v >> 16) & 0x1ff);
                    intc();
                    ctrl() &= ~kBusy;
                    return;
                case kIdec:
                    skip(forward);
                    setField(ctrl(), kPct, 3, 1);
                    dec.codingType = 1;
                    loadPictureFields();
                    dec.quantizer = static_cast<int>((v >> 16) & 0x1f);
                    dec.framePredFrameDct = !((v >> 24) & 1);
                    dec.sgn = (v >> 25) & 1;
                    dec.dte = (v >> 26) & 1;
                    dec.ofm = (v >> 27) & 1;
                    dec.dcReset = 1;
                    regs[kTopBusy] = 0x80000000u;
                    job = runIdec();
                    break;
                case kBdec:
                {
                    skip(forward);
                    dec.codingType = 1;
                    loadPictureFields();
                    const uint32_t qsc = (v >> 16) & 0x1f;
                    dec.quantizer = dec.qScaleType ? vlc::kNonLinearScale[qsc] : static_cast<int>(qsc << 1);
                    dec.modes = ((v >> 25) & 1 ? vlc::kDctInterlaced : 0) | ((v >> 27) & 1 ? vlc::kIntra : vlc::kPattern);
                    dec.dcReset = (v >> 26) & 1;
                    dec.mb8 = {};
                    dec.mb16 = {};
                    regs[kTopBusy] = 0x80000000u;
                    job = runBdec();
                    break;
                }
                case kVdec:
                    skip(forward);
                    regs[kCmdBusy] = regs[kTopBusy] = 0x80000000u;
                    job = runVdec(v);
                    break;
                case kFdec:
                    skip(forward);
                    regs[kCmdBusy] = regs[kTopBusy] = 0x80000000u;
                    job = runFdec();
                    break;
                case kSetIq:
                    skip(forward);
                    job = runTable((v >> 27) & 1 ? dec.niq : dec.iq, 8);
                    break;
                case kSetVq:
                    job = runTable(reinterpret_cast<uint8_t *>(dec.clut), 4);
                    break;
                case kCsc:
                    job = runCsc(v);
                    break;
                case kPack:
                    job = runPack(v);
                    break;
                default: // not a command: ends at once
                    break;
                }
                ctrl() |= kBusy;
                if (cmd == kIdec || cmd == kBdec)
                {
                    waitFrom = waitTo = false;
                    postOnce(kEvProcess, 64);
                }
                else
                    work();
            }

            void loadPictureFields()
            {
                dec.mpeg1 = (ctrl() & kMp1) != 0;
                dec.qScaleType = (ctrl() & kQst) != 0;
                dec.intraVlc = (ctrl() & kIvf) != 0;
                dec.alternateScan = (ctrl() & kAs) != 0;
                dec.dcPrecision = static_cast<int>(field(ctrl(), kIdp, 2));
            }

            // The command taken up where it waits; its end
            void work()
            {
                if (job && !job.step())
                    return;
                job.reset();
                const uint32_t cmd = currentCommand();
                if (cmd == kIdec || cmd == kBdec || cmd == kVdec || cmd == kFdec)
                {
                    regs[kTopBusy] = 0;
                    regs[kCmdBusy] = 0;
                }
                ctrl() &= ~kBusy;
                intc();
            }
            void process()
            {
                if (busy())
                    work();
            }

            void softReset()
            {
                clearIn();
                clearOut();
                window = {};
                pattern = 0;
                dec.threshold[0] = dec.threshold[1] = 0;
                if (!dec.dcPrecision)
                    resetDc();
                ctrl() &= 0x7F33F00u;
                regs[kTop] = 0;
                current = kNoCommand;
                job.reset();
                regs[kCmdBusy] = 0;
                regs[kCmdData] = 0;
                intc();
            }

            // ---- Registers ----

            void peekCommandData()
            {
                const uint32_t cmd = currentCommand();
                if (cmd == kVdec || cmd == kFdec)
                    return;
                uint32_t v = 0;
                if (word32(v))
                    regs[kCmdData] = v;
            }

            uint64_t readRegister(uint32_t a, uint32_t size)
            {
                const uint32_t index = (a & 0x3f) >> 2;
                if (size == 8)
                {
                    if (index == kCmdData)
                        peekCommandData();
                    const uint32_t i = index & ~1u;
                    return regs[i] | static_cast<uint64_t>(regs[i + 1]) << 32;
                }
                switch (index)
                {
                case kCmdData:
                    peekCommandData();
                    return regs[kCmdData];
                case kCtrl:
                    setField(ctrl(), kIfc, 4, window.ifc);
                    setField(ctrl(), kCbp, 6, pattern);
                    return ctrl();
                case kBp:
                    regs[kBp] = (window.bp & 0x7f) | window.ifc << 8 | window.fp << 16;
                    return regs[kBp];
                default:
                    return regs[index];
                }
            }

            void writeRegister(uint32_t a, uint32_t size, uint64_t value)
            {
                const uint32_t index = (a & 0x3f) >> 2;
                if (index == kCmdData)
                {
                    command(static_cast<uint32_t>(value));
                    return;
                }
                if (size == 8)
                {
                    const uint32_t i = index & ~1u;
                    regs[i] = static_cast<uint32_t>(value);
                    regs[i + 1] = static_cast<uint32_t>(value >> 32);
                    return;
                }
                if (index == kCtrl)
                {
                    const uint32_t v = static_cast<uint32_t>(value);
                    ctrl() = (v & 0x47f30000u) | (ctrl() & 0x8000ffffu);
                    if (field(ctrl(), kIdp, 2) == 3) // not a precision: 9 bits
                        setField(ctrl(), kIdp, 2, 1);
                    if (ctrl() & kRst)
                        softReset();
                    return;
                }
                regs[index] = static_cast<uint32_t>(value);
            }

            // ---- DMA ----

            uint8_t *memory(uint32_t address)
            {
                const uint32_t a = (address & 0x80000000u) ? (0x70000000u | (address & 0x3ff0u)) : (address & 0x01fffff0u);
                return host.memory(a);
            }

            bool toLoading = false; // channel 4 is moving a tag's data
            bool toEnded = true;    // channel 4's chain ends after it

            // A source chain's step after a tag: the addresses moved on as the tag says; true when the chain ends
            static bool followTag(Channel &c, uint32_t id)
            {
                switch (id)
                {
                case kRefe:
                    c.tadr += 16;
                    return true;
                case kCnt:
                    c.madr = c.tadr + 16;
                    c.tadr = c.madr;
                    return false;
                case kNext:
                {
                    const uint32_t next = c.madr;
                    c.madr = c.tadr + 16;
                    c.tadr = next;
                    return false;
                }
                case kRef:
                case kRefs:
                    c.tadr += 16;
                    return false;
                case kEnd:
                    c.madr = c.tadr + 16;
                    return true;
                default:
                    return true;
                }
            }

            uint32_t toMove()
            {
                const uint32_t n = pushIn(memory(to.madr), to.qwc);
                to.madr += n << 4;
                to.qwc -= n;
                if (to.started() && to.mode() == 1 && to.tagId() == kCnt)
                    to.tadr = to.madr;
                if (!to.qwc)
                    toLoading = false;
                return n;
            }

            void toRun()
            {
                if (!to.started() || to.mode() == 2)
                {
                    stall(kEvToIpu, true);
                    return;
                }
                if (!wantData)
                {
                    toCycles = kStallMark;
                    stall(kEvToIpu, true);
                    if (waitTo)
                    {
                        waitTo = false;
                        postOnce(kEvProcess, 4 * kCycleScale);
                    }
                    return;
                }
                int tagCycles = 0, moved = 0;
                if (!toLoading)
                {
                    const uint8_t *tag = memory(to.tadr);
                    const uint32_t lo = loadLe32(tag), hi = loadLe32(tag + 4);
                    to.chcr = (to.chcr & 0xffffu) | (lo & 0xffff0000u);
                    to.qwc = lo & 0xffffu;
                    to.madr = hi;
                    tagCycles += 1;
                    toEnded = followTag(to, (lo >> 28) & 7);
                    if (to.tagIrqEnabled() && (lo >> 31))
                        toEnded = true;
                    if (to.qwc)
                        toLoading = true;
                }
                if (toLoading)
                    moved += static_cast<int>(toMove());
                if (moved == 0 || (toEnded && !toLoading))
                {
                    moved = std::max(4, moved) + tagCycles;
                    postOnce(kEvToIpu, moved * kCycleScale);
                }
                else
                {
                    toCycles = kStallMark;
                    stall(kEvToIpu, true);
                }
                if (waitTo && window.ifc >= 1)
                {
                    waitTo = false;
                    postOnce(kEvProcess, moved * kCycleScale);
                }
            }

            void toStart()
            {
                stall(kEvToIpu, false);
                if (to.mode() == 1)
                {
                    if (to.qwc == 0)
                    {
                        toLoading = false;
                        toEnded = false;
                    }
                    else
                    {
                        toLoading = true;
                        toEnded = to.tagId() == kRefe || to.tagId() == kEnd || (to.tagIrq() && to.tagIrqEnabled());
                    }
                }
                else
                {
                    toLoading = true;
                    toEnded = true;
                }
                toRun();
            }

            void toEvent()
            {
                if (!toEnded || toLoading)
                {
                    toRun();
                    return;
                }
                to.chcr &= ~0x100u;
                dmac(4);
                stall(kEvToIpu, false);
            }

            void fromRun()
            {
                if (!outCount())
                {
                    if (waitFrom)
                    {
                        waitFrom = false;
                        process();
                    }
                    stall(kEvFromIpu, true);
                    return;
                }
                if (!from.started() || (pending & (1u << kEvFromIpu)) || from.qwc == 0)
                {
                    if (waitFrom)
                    {
                        waitFrom = false;
                        postOnce(kEvProcess, static_cast<int64_t>(outCount()) * kCycleScale);
                    }
                    return;
                }
                const uint32_t n = std::min(from.qwc, outCount());
                popOut(memory(from.madr), n);
                from.madr += n << 4;
                from.qwc -= n;
                if (sts == 3)
                    stallAddress = from.madr;
                if (!from.qwc)
                    post(kEvFromIpu, n * kCycleScale);
                stall(kEvFromIpu, true);
                if (busy() && waitFrom)
                {
                    waitFrom = false;
                    postOnce(kEvProcess, n * kCycleScale);
                }
            }

            void fromStart()
            {
                if (sts == 3)
                    stallAddress = from.madr;
                stall(kEvFromIpu, false);
                fromRun();
                if (from.qwc == 0x10000) // a normal transfer started with no count, nothing to move: it ends
                {
                    from.qwc = 0;
                    from.chcr &= ~0x100u;
                    dmac(3);
                }
            }

            void fromEvent()
            {
                if (from.qwc > 0)
                {
                    fromRun();
                    return;
                }
                from.chcr &= ~0x100u;
                dmac(3);
                stall(kEvFromIpu, false);
            }

            Channel *channelAt(uint32_t a, uint32_t &reg)
            {
                const uint32_t base = a & ~0x3fu;
                if ((a & 0xfu) != 0 || (base != 0x1000B000u && base != 0x1000B400u))
                    return nullptr;
                reg = (a & 0x30u) >> 4;
                return base == 0x1000B000u ? &from : &to;
            }

            void writeChannel(Channel &c, uint32_t reg, uint32_t size, uint32_t v)
            {
                const uint32_t old = reg == 0 ? c.chcr : reg == 1 ? c.madr : reg == 2 ? c.qwc : c.tadr;
                if (size < 4)
                {
                    const uint32_t mask = size == 1 ? 0xffu : 0xffffu;
                    v = (old & ~mask) | (v & mask);
                }
                if (reg == 1)
                    c.madr = v;
                else if (reg == 2)
                    c.qwc = v & 0xffffu;
                else if (reg == 3)
                    c.tadr = v;
                else
                {
                    const int ev = &c == &from ? kEvFromIpu : kEvToIpu;
                    if (c.started()) // a running channel takes only a stop
                    {
                        if (!(v & 0x100u))
                        {
                            c.chcr &= ~0x100u;
                            drop(ev);
                        }
                        return;
                    }
                    c.chcr = v;
                    if (c.mode() == 3)
                        c.chcr = (c.chcr & ~0xcu) | (1u << 2);
                    if (c.started() && c.mode() == 0 && c.qwc == 0)
                        c.qwc = 0x10000;
                    if (c.started())
                    {
                        if (&c == &from)
                            fromStart();
                        else
                            toStart();
                    }
                }
            }
        };

        Device &device()
        {
            static Device d;
            return d;
        }
        bool g_attached = false;
    }

    bool enabled()
    {
        static const bool on = [] {
            const char *e = std::getenv("PS2X_BENCH_IPU");
            return e && *e == '1';
        }();
        return on;
    }

    void attach(Host host)
    {
        Device &d = device();
        d.host = std::move(host);
        d.reset();
        g_attached = true;
    }

    bool attached() { return g_attached; }

    bool owns(uint32_t address)
    {
        const uint32_t a = address & 0x1FFFFFFFu;
        uint32_t reg = 0;
        return (a & ~0x3fu) == 0x10002000u || device().channelAt(a, reg) != nullptr;
    }

    uint64_t read(uint32_t address, uint32_t size, uint64_t cycle)
    {
        Device &d = device();
        const uint32_t a = address & 0x1FFFFFFFu;
        d.now = cycle;
        uint32_t reg = 0;
        uint64_t v = 0;
        if (Device::Channel *c = d.channelAt(a, reg))
            v = reg == 0 ? c->chcr : reg == 1 ? c->madr : reg == 2 ? c->qwc : c->tadr;
        else
            v = d.readRegister(a, size);
        if (logOn())
            std::fprintf(stderr, "[bench-ipu] read %08x/%u = %llx at %llu\n", address, size, static_cast<unsigned long long>(v),
                         static_cast<unsigned long long>(cycle));
        return v;
    }

    void write(uint32_t address, uint32_t size, uint64_t value, uint64_t cycle)
    {
        if (logOn())
            std::fprintf(stderr, "[bench-ipu] write %08x/%u = %llx at %llu\n", address, size, static_cast<unsigned long long>(value),
                         static_cast<unsigned long long>(cycle));
        Device &d = device();
        const uint32_t a = address & 0x1FFFFFFFu;
        d.now = cycle;
        uint32_t reg = 0;
        if (Device::Channel *c = d.channelAt(a, reg))
            d.writeChannel(*c, reg, size, static_cast<uint32_t>(value));
        else
            d.writeRegister(a, size, value);
    }

    void fifoRead(uint32_t address, uint64_t value[2], uint64_t cycle)
    {
        Device &d = device();
        d.now = cycle;
        uint8_t q[16] = {};
        if ((address & 0x1FFFFFF0u) == 0x10007000u && d.outCount() > 0)
            d.popOut(q, 1);
        std::memcpy(&value[0], q, 8);
        std::memcpy(&value[1], q + 8, 8);
        if (logOn())
            std::fprintf(stderr, "[bench-ipu] fifo read %08x = %016llx%016llx at %llu\n", address, static_cast<unsigned long long>(value[1]),
                         static_cast<unsigned long long>(value[0]), static_cast<unsigned long long>(cycle));
    }

    void fifoWrite(uint32_t address, const uint64_t value[2], uint64_t cycle)
    {
        Device &d = device();
        d.now = cycle;
        if (logOn())
            std::fprintf(stderr, "[bench-ipu] fifo write %08x = %016llx%016llx at %llu\n", address, static_cast<unsigned long long>(value[1]),
                         static_cast<unsigned long long>(value[0]), static_cast<unsigned long long>(cycle));
        if ((address & 0x1FFFFFF0u) != 0x10007010u)
            return;
        uint8_t q[16];
        std::memcpy(q, &value[0], 8);
        std::memcpy(q + 8, &value[1], 8);
        if (d.pushIn(q, 1) > 0 && d.busy())
        {
            d.waitFrom = d.waitTo = false;
            d.postOnce(kEvProcess, 2 * kCycleScale);
        }
    }

    void dctrl(uint32_t value) { device().sts = (value >> 4) & 3u; }
    uint32_t stadr() { return device().stallAddress; }
}

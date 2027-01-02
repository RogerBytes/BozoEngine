// SPDX-License-Identifier: MIT
// The bench's IOP devices: the interrupt controller (I_STAT 0x1f801070, I_MASK 0x1f801074, I_CTRL 0x1f801078), the
// root counters (0-2 at 0x1f801100, 3-5 at 0x1f801480: count, mode, target; 16 bits for 0-2, 32 for 3-5), and the SIF
// registers (0x1d000000-0x1d000070), from the public PS2 and PS1 hardware notes. Everything else in the register
// space is kept as storage and logged once.
#include "iop_devices.h"
#include <cstdlib>

#include <algorithm>
#include <x86intrin.h>

namespace bozo::bench_iop
{
    Devices::Devices(MemoryBus &bus)
        : dma(bus, [this] { raise(kDma); }), cdvd(bus, dma, [this] { raise(kCdvd); }),
          spu2(bus, dma, [this] { raise(kSpu); }), sio2(bus, dma, [this] { raise(kSio2); }), bus_(bus)
    {
        dma.clock = &now_;
        dma.scheduled = [this] { nextDue = 0; };
        dma.timed = [] { const char *e = std::getenv("PS2X_SIF_DMA_TIMED"); return e && *e == '1'; }();
        dma.deviceStarted = [this](int channel) {
            if (channel == 3)
                cdvd.dmaStarted();
            else if (channel == 11 || channel == 12)
                sio2.dmaStarted(channel, now_);
            else
                spu2.dmaStarted(channel, now_);
        };
        // (bench, profile) the TSC ticks each register's accesses take, everything they set off included
        bus.deviceRead = [this](uint32_t a, uint32_t bytes, uint32_t &v) {
            if (!accessCount)
                return read(a, bytes, v);
            const uint64_t t = __rdtsc();
            const bool r = read(a, bytes, v);
            (*accessCount)[a] += __rdtsc() - t;
            return r;
        };
        bus.deviceWrite = [this](uint32_t a, uint32_t bytes, uint32_t v) {
            if (!accessCount)
                return write(a, bytes, v);
            const uint64_t t = __rdtsc();
            const bool r = write(a, bytes, v);
            (*accessCount)[a | 0x80000000u] += __rdtsc() - t;
            return r;
        };
        bus.irq = [this] { return irqPending(); };
        bus.irqStat = &istat_;
        bus.irqMask = &imask_;
        bus.irqCtrl = &ictrl_;
    }

    namespace
    {
        // A counter's base: 0-2 at 0x1f801100 + 0x10 n, 3-5 at 0x1f801480 + 0x10 (n - 3); -1 if not a counter register
        int counterIndex(uint32_t a)
        {
            if (a >= 0x1f801100u && a < 0x1f801130u)
                return static_cast<int>((a - 0x1f801100u) >> 4);
            if (a >= 0x1f801480u && a < 0x1f8014b0u)
                return 3 + static_cast<int>((a - 0x1f801480u) >> 4);
            return -1;
        }
    }

    void Devices::advance(uint64_t cycle, bool blockEnd)
    {
        now_ = cycle;
        if (profile)
        {
            uint64_t t = __rdtsc();
            cdvd.advance(cycle, blockEnd);
            uint64_t u = __rdtsc();
            ticksIn[0] += u - t;
            spu2.advance(cycle);
            t = __rdtsc();
            ticksIn[1] += t - u;
            sio2.advance(cycle);
            u = __rdtsc();
            ticksIn[2] += u - t;
        }
        else
        {
            cdvd.advance(cycle, blockEnd);
            spu2.advance(cycle);
            sio2.advance(cycle);
        }
        dma.advance(cycle);
        const uint64_t countersFrom = profile ? __rdtsc() : 0;
        for (size_t n = 0; n < counters_.size(); ++n)
        {
            Counter &c = counters_[n];
            if (cycle <= c.last)
                continue;
            uint64_t elapsed = cycle - c.last + c.rest;
            c.last = cycle;
            // the prescaler (mode bits 9-10 on 0-2: /8 for counter 2; bits 13-14 on 3-5: 1, /8, /16, /256): the
            // processor's clock otherwise (the hblank and pixel-clock sources are not modelled yet)
            uint64_t div = 1;
            if (n == 2 && (c.mode & 0x200u))
                div = 8;
            if (n >= 3)
            {
                static constexpr uint64_t kDiv[4] = {1, 8, 16, 256};
                div = kDiv[(c.mode >> 13) & 3u];
            }
            const uint64_t ticks = elapsed / div;
            c.rest = elapsed % div;
            if (!ticks)
                continue;
            const uint64_t wrap = n < 3 ? 0x10000ull : 0x100000000ull;
            const uint64_t before = c.count;
            uint64_t after = before + ticks;
            const bool targetIrq = (c.mode & 0x10u) != 0, overflowIrq = (c.mode & 0x20u) != 0;
            bool hit = false;
            if (c.target > before && c.target <= after)
            {
                c.mode |= 0x800u; // reached its target
                hit = hit || targetIrq;
                if (c.mode & 0x8u) // reset at the target
                    after = c.target ? (after - c.target) % c.target : 0;
            }
            if (after >= wrap)
            {
                c.mode |= 0x1000u; // overflowed
                hit = hit || overflowIrq;
                after %= wrap;
            }
            c.count = after;
            if (hit && (c.mode & 0x400u)) // the interrupt line armed
            {
                static constexpr Irq kLine[6] = {kTimer0, kTimer1, kTimer2, kTimer3, kTimer4, kTimer5};
                raise(kLine[n]);
                if (!(c.mode & 0x40u)) // one shot: disarmed until the mode is written again
                    c.mode &= ~0x400u;
            }
        }
        if (profile)
            ticksIn[3] += __rdtsc() - countersFrom;
    }

    uint64_t Devices::nextEvent() const
    {
        uint64_t next = std::min({cdvd.nextEvent(), spu2.nextEvent(), sio2.nextEvent(), dma.nextEvent()});
        // a counter's interrupt: the cycle its count reaches its target or wraps, when that interrupt is on and armed
        for (size_t n = 0; n < counters_.size(); ++n)
        {
            const Counter &c = counters_[n];
            if (!(c.mode & 0x400u) || !(c.mode & 0x30u))
                continue;
            uint64_t div = 1;
            if (n == 2 && (c.mode & 0x200u))
                div = 8;
            if (n >= 3)
            {
                static constexpr uint64_t kDiv[4] = {1, 8, 16, 256};
                div = kDiv[(c.mode >> 13) & 3u];
            }
            const uint64_t wrap = n < 3 ? 0x10000ull : 0x100000000ull;
            uint64_t ticks = ~0ull;
            if ((c.mode & 0x10u) && c.target > c.count)
                ticks = c.target - c.count;
            if ((c.mode & 0x20u) && wrap > c.count)
                ticks = std::min(ticks, wrap - c.count);
            if (ticks == ~0ull)
                continue;
            const uint64_t cycles = ticks * div > c.rest ? ticks * div - c.rest : 1;
            next = std::min(next, c.last + cycles);
        }
        return next;
    }

    bool Devices::counterRead(uint32_t a, uint32_t &v)
    {
        const int n = counterIndex(a);
        if (n < 0)
            return false;
        Counter &c = counters_[static_cast<size_t>(n)];
        switch (a & 0xFu)
        {
        case 0x0: v = static_cast<uint32_t>(c.count); return true;
        case 0x4:
            v = c.mode;
            c.mode &= ~0x1800u; // reading the mode clears its reached and overflowed flags
            return true;
        case 0x8: v = c.target; return true;
        default: v = 0; return true;
        }
    }

    bool Devices::counterWrite(uint32_t a, uint32_t v)
    {
        const int n = counterIndex(a);
        if (n < 0)
            return false;
        Counter &c = counters_[static_cast<size_t>(n)];
        switch (a & 0xFu)
        {
        case 0x0: c.count = v; return true;
        case 0x4:
            c.mode = (v & 0x3FFFu & ~0x1800u) | 0x400u; // a mode write resets the count and arms the interrupt
            c.count = 0;
            c.rest = 0;
            return true;
        case 0x8: c.target = v; return true;
        default: return true;
        }
    }

    void Devices::note(uint32_t a, bool write, uint32_t v)
    {
        if (log && noted_.insert(a).second)
            std::fprintf(log, "[bench-iop] register 0x%08x kept as storage (first %s 0x%x)\n", a, write ? "write" : "read", v);
    }

    bool Devices::read(uint32_t a, uint32_t bytes, uint32_t &v)
    {
        if (clock)
            advance(*clock); // the devices as they are at this instruction
        if (dma.read(a, bytes, v) || cdvd.read(a, v) || spu2.read(a, bytes, v, now_) || sio2.read(a, bytes, v))
            return true;
        if (counterRead(a, v))
            return true;
        switch (a)
        {
        case 0x1f801070: v = istat_; return true;
        case 0x1f801074: v = imask_; return true;
        case 0x1f801078: // reading I_CTRL returns it and turns the controller's output off (the kernel's lock)
            v = ictrl_;
            ictrl_ = 0;
            return true;
        case 0x1d000000: v = mscom; return true;
        case 0x1d000010: v = smcom; return true;
        case 0x1d000020: v = msflg; return true;
        case 0x1d000030: v = smflg; return true;
        case 0x1d000040: v = sifCtrl; return true;
        default: break;
        }
        if (a >= 0x1f400000u && a < 0x1f900000u)
        {
            const auto it = plain_.find(a);
            v = it != plain_.end() ? it->second : 0u;
            note(a, false, v);
            return true;
        }
        if (a >= 0x1d000000u && a < 0x1d000100u)
        {
            const auto it = plain_.find(a);
            v = it != plain_.end() ? it->second : 0u;
            note(a, false, v);
            return true;
        }
        return false;
    }

    bool Devices::write(uint32_t a, uint32_t bytes, uint32_t v)
    {
        if (clock)
            advance(*clock);
        nextDue = 0; // what is written may move the next event
        if (dma.write(a, bytes, v) || cdvd.write(a, v) || spu2.write(a, bytes, v, now_) || sio2.write(a, bytes, v))
            return true;
        if (counterWrite(a, v))
            return true;
        switch (a)
        {
        case 0x1f801070: istat_ &= v; return true; // writing 0 acknowledges a line
        case 0x1f801074: imask_ = v; return true;
        case 0x1f801078: ictrl_ = v & 1u; return true;
        case 0x1d000010: smcom = v; return true;
        case 0x1d000020: msflg &= ~v; return true; // the IOP clears the EE's flags it has seen
        case 0x1d000030: smflg |= v; return true;  // the IOP sets its own flags for the EE
        case 0x1d000040: sifCtrl = v; return true;
        default: break;
        }
        if ((a >= 0x1f400000u && a < 0x1f900000u) || (a >= 0x1d000000u && a < 0x1d000100u))
        {
            plain_[a] = v;
            note(a, true, v);
            return true;
        }
        return false;
    }
}

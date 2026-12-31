// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The I/O's part only the comparison bench uses: the devices its models answer for given the
// engine's host link (bozo/bench_seam.h). Built with BOZO_BENCH only; a player's
// build has io.h's inline versions (no device, no digest).
#include "bozo/libs/io.h"
#include "bozo/libs/libraries.h"
#include "bozo/ee/dispatcher.h"
#include "bozo/bench_seam.h"
#include "bozo/bench_env.h"
#include "bozo/ops_mem.h"
#include "bozo/ee/kernel.h"

#include <cstdio>
#include <cstring>
#include <functional>

namespace bozo::libs
{
    // (31/12, the bench's seam: bozo/bench_seam.h) the bench's device answering at `a` (its IPU and channels 3/4, the
    // IOP's SIF), given the engine's host link on its first use; nullptr in a player's game. EE cycles only across it.
    bench::Device *benchDevice(Libraries &l, uint32_t a)
    {
        if (!bench::wanted())
            return nullptr;
        bench::Device *d = bench::device(a);
        if (d && !bench::attached() && l.dispatcher())
        {
            Libraries *lib = &l;
            bench::HostLink h;
            h.memory = [lib](uint32_t address) { return lib->dispatcher()->runtime().memory.hostPointer(address, 16); };
            h.schedule = [lib](uint32_t key, uint64_t cycle, std::function<void(uint64_t)> fn) {
                lib->dispatcher()->kernel().scheduleNative(key, cycle, std::move(fn));
            };
            h.cancel = [lib](uint32_t key) { lib->dispatcher()->kernel().cancelDeadline(key); };
            h.dmacIrq = [lib](uint32_t ch) {
                lib->io.stat |= 1u << ch;
                lib->io.cpcondDone |= 1u << ch;
                lib->dispatcher()->kernel().irq(true, ch);
            };
            h.intcIrq = [lib](uint32_t cause) { lib->dispatcher()->kernel().irq(false, cause); };
            h.clockOffset = [lib] { return lib->dispatcher()->clockOffset(); };
            bench::attach(std::move(h));
        }
        return d && (bench::attached() || !d->needsLink()) ? d : nullptr;
    }


    uint32_t benchTimerCount(Libraries &l, int n, const IoState::Timer &t, uint64_t cycle, uint32_t count)
    {
        const uint32_t start = t.start;
        // (30/12, bench: PS2X_HSYNC_PCSX2=1) on the horizontal blank's clock, the blanks the reference's line
        // count gives between the count's base and now (the console's lines since power-on); T3 never written by
        // the game counts from where the BIOS started it (PS2X_BOOT_T3_LINES, measured by the bench)
        if ((t.mode & 3u) == 3u && l.dispatcher() && l.dispatcher()->kernel().hsyncTimeline())
        {
            ee::Kernel &k = l.dispatcher()->kernel();
            const uint64_t boot = k.bootClock();
            const uint64_t now = cycle >= boot ? cycle - boot : 0, base = t.base >= boot ? t.base - boot : 0;
            const uint64_t from = (n == 3 && t.base == 0 && t.start == 0) ? k.bootT3Lines() : k.hblanksAt(base);
            count = static_cast<uint32_t>((start + k.hblanksAt(now) - from) & 0xFFFFu);
        }
        return count;
    }

    void benchTimerRead(int n, const IoState::Timer &t, uint64_t cycle, uint32_t count)
    {
        // (30/12, bench: PS2X_CLOCK_READ_LOG=<n>) a timer's count read, as the EE's clocks are (dispatcher.cpp)
        static long budget[4] = {-1, -1, -1, -1}; // each timer's own n reads (T0's polls do not use up T3's)
        if (budget[n] < 0)
        {
            const char *e = bench::env("PS2X_CLOCK_READ_LOG");
            budget[n] = e && *e ? std::atol(e) : 0L;
        }
        if (budget[n] > 0)
        {
            --budget[n];
            std::fprintf(stderr, "[bench] clock read T%d value 0x%x cycle %llu mode 0x%x base %llu start 0x%x\n", n, count,
                         static_cast<unsigned long long>(cycle), t.mode, static_cast<unsigned long long>(t.base), t.start);
        }
    }
}

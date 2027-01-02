// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The kernel's part only the comparison bench uses: its rules at the boot (PCSX2's way of
// counting the fields, the BIOS's time before the game), the vblank's length as PCSX2 counts it, its cycle logs. Built
// with BOZO_BENCH only; a player's build has the empty inline members in kernel.h.
#include "bozo/ee/kernel.h"
#include "bozo/bench_env.h"
#include "bozo/ops_mem.h"

#include <cstdio>
#include <cstdlib>

namespace bozo::ee
{
    namespace
    {
        constexpr uint64_t kVblankLength = 147'456ull;
        constexpr uint64_t kEeClock = 294'912'000ull;
        uint64_t fieldCycles(uint32_t numerator, uint32_t denominator)
        {
            return numerator ? kEeClock * denominator / numerator : 0;
        }
        // (29/12, bench: PS2X_VBLANK_PCSX2=1, in PS2X_PCSX2_LIKE; A834) the vblank's length as PCSX2 counts it
        // (Counters.cpp vSyncInfoCalc, interlaced): a frame (two fields) in 1/10000 cycles at the mode's frame rate,
        // a scanline of it, 24.5 scanlines in PAL, 22.5 otherwise, in its float arithmetic. PAL: 462,422 cycles,
        // against 147,456 here: SC3's main thread sets its scene (0x4f3808) inside PCSX2's vblank of vsync 434 (its
        // frame counted at the vblank's end), after this one's end (its scene a frame late).
        uint64_t pcsx2Vblank(uint64_t field, uint32_t lines)
        {
            constexpr double clock = 294'912'000.0;
            const bool pal = lines == 625;
            const double fps = pal ? 25.0 : (field == 4'915'200ull ? 30.0 : 59.94 / 2.0);
            const uint64_t frame = static_cast<uint64_t>(clock * 10000ull / fps);
            const uint64_t scanline = frame / lines;
            const uint64_t blank = static_cast<uint64_t>(static_cast<float>(scanline) * (pal ? 24.5f : 22.5f));
            return blank / 10000u;
        }
    }

    void Kernel::benchBootRules()
    {
        // (29/12, bench: PS2X_FIELD_UNSET_60=1, A780: PCSX2's vsyncs 4,915,200 EE cycles apart in the boot, the port's
        // 4,920,115) PCSX2's vertical frequency before SetGsCrt (GS_VideoMode::Uninitialized): 60.00 exactly
        // (pcsx2/Counters.cpp GetVerticalFrequency)
        if (const char *e = bench::env("PS2X_FIELD_UNSET_60"); e && *e == '1')
            fieldCycles_ = fieldCycles(60, 1);
        // (25/12, bench: PS2X_PS2_IDS=1) the interrupt handlers numbered as the PS2's BIOS does: the game's first
        // AddIntcHandler gets 4 in PCSX2 (0x46CD00 at frame 3, A429), 1 here
        if (const char *e = bench::env("PS2X_PS2_IDS"); e && *e == '1')
            nextIntcHandler_ = 4;
    }

    void Kernel::benchBootPhase()
    {
        // (29/12, bench: PS2X_BOOT_VBLANK_PHASE, A781) the port has no BIOS: its game starts at cycle 0, PCSX2's after
        // its BIOS, at its own place in a field. The first vblank's cycle, measured by the bench (the next vblank after
        // the game's first common step, both sides), so that the game's steps fall at the same place in their fields
        if (const char *e = bench::env("PS2X_BOOT_VBLANK_PHASE"); e && *e)
            if (const uint64_t v = std::strtoull(e, nullptr, 10); v > 0 && v <= fieldCycles_)
                nextStart_ = v;
    }

    void Kernel::benchBootClocks()
    {
        fieldPerFrame_ = bench::env("PS2X_FIELD_PER_FRAME") != nullptr;
        // (30/12, bench: PS2X_HSYNC_PCSX2=1) the lines counted from the console's power-on as the reference counts them:
        // the BIOS's time before the game (PS2X_BOOT_CLOCK, measured by the bench) run through at the video mode the
        // console starts in (the reference's before any is set: the frame rate PS2X_FIELD_UNSET_60 gives, 525 lines,
        // interlaced), each of its vertical blanks a field apart, on the same phase as the game's first one
        if (const char *e = bench::env("PS2X_BOOT_CLOCK"); e && *e)
            bootClock_ = std::strtoull(e, nullptr, 10);
        if (const char *e = bench::env("PS2X_BOOT_T3_LINES"); e && *e)
            bootT3Lines_ = std::strtoull(e, nullptr, 10);
        if (const char *e = bench::env("PS2X_HSYNC_PCSX2"); e && *e == '1')
        {
            hsyncOn_ = true;
            hsync_.setMode(0, fieldCycles_ == fieldCycles(60, 1) ? 30.0 : 59.94 / 2.0, 525, true);
            const uint64_t first = nextStart_ + bootClock_;
            for (uint64_t v = first % fieldCycles_; v < first; v += fieldCycles_)
                hsync_.vsyncStart(v);
        }
    }

    void Kernel::benchLogIntcTaken(bool dmac, uint32_t cause)
    {
            // (29/12, bench: PS2X_CYCLE_LOG) each INTC cause taken, with its handlers, for the start's vblank (A748-A749)
            static const bool cycleLog = bench::env("PS2X_CYCLE_LOG") != nullptr;
            if (cycleLog && !dmac)
            {
                unsigned n_ = 0;
                for (const InterruptHandler &h : intc_[cause & 15u])
                    n_ += h.enabled ? 1u : 0u;
                std::fprintf(stderr, "[bench] intc %u taken (%u handler(s)) cycle %llu\n", cause, n_,
                             static_cast<unsigned long long>(lastCycle_));
            }
    }

    void Kernel::benchLogHandlerAdded(bool dmac, uint32_t cause, uint32_t pc)
    {
            static const bool cycleLog = bench::env("PS2X_CYCLE_LOG") != nullptr;
            if (cycleLog && !dmac)
                std::fprintf(stderr, "[bench] intc %u handler 0x%x added cycle %llu\n", cause, pc,
                             static_cast<unsigned long long>(lastCycle_));
    }

    void Kernel::benchLogIntcSwitch(bool dmac, uint32_t cause, bool on)
    {
            // (24/12, bench: PS2X_CYCLE_LOG, A247: 64 vblanks of the kernel not counted by the game during a load) the
            // INTC causes turned on and off, with the cycle
            static const bool cycleLog = bench::env("PS2X_CYCLE_LOG") != nullptr;
            if (cycleLog && !dmac)
                std::fprintf(stderr, "[bench] intc %u %s cycle %llu ra 0x%x\n", cause, on ? "on" : "off",
                             static_cast<unsigned long long>(lastCycle_), benchCallerRa);
    }

    void Kernel::benchLogVsync()
    {
        // (24/12, bench: PS2X_CYCLE_LOG=1) each vblank's cycle and the cycles the dispatcher idled since the one before
        // (every thread waiting: Dispatcher::idleUntilEvent), to set beside PCSX2's (its BENCH_CYCLE_LOG)
        static const bool cycleLog = bench::env("PS2X_CYCLE_LOG") != nullptr;
        if (cycleLog)
        {
            std::fprintf(stderr, "[bench] vsync %llu cycle %llu idle %llu\n",
                         static_cast<unsigned long long>(vblankCount_ + 1), static_cast<unsigned long long>(lastCycle_),
                         static_cast<unsigned long long>(benchIdleCycles));
            benchIdleCycles = 0;
        }
    }

    uint64_t Kernel::vblankLength() const
    {
        static const bool pcsx2 = [] {
            const char *e = bench::env("PS2X_VBLANK_PCSX2");
            return e && *e == '1';
        }();
        return pcsx2 ? pcsx2Vblank(fieldCycles_, lines_) : kVblankLength;
    }


    uint64_t Kernel::hblanksAt(uint64_t at) { return hsync_.hblanks(at + bootClock_); }
    uint64_t Kernel::nextHblankAt(uint64_t at) { return hsync_.nextHblank(at + bootClock_) - bootClock_; }

    bool Kernel::holdVblank() const
    {
        if (!fieldPerFrame_ || !frameThread_ || vblanksThisFrame_ == 0)
            return false;
        const auto it = threads_.find(frameThread_);
        if (it == threads_.end())
            return false;
        const Thread &t = *it->second;
        const bool waitsForVblank = (t.state == ThreadState::Waiting || t.state == ThreadState::WaitSuspended) &&
                                    t.waitReason == kWaitVblank;
        return !waitsForVblank;
    }

    bool Kernel::benchFieldRateKeep()
    {
        // (29/12, bench: PS2X_FIELD_RATE_KEEP=1, A825) the vblank already on its way keeps its time: PCSX2 changes the
        // field's length from the next segment on (Counters.cpp UpdateVSyncRate: the running segment's end kept,
        // startCycle += old delta - new delta). Before the vblank (the field drawn), its start stays; in the vblank,
        // its end stays and the next start comes the new field after this vblank's start (as below). SC3 sets PAL
        // in the field of vsync 148: PCSX2's next vblank 2.06 M cycles on, the port's 5.06 M (the field stretched),
        // its vblank handler once less in that field (the game's counter 1, not 2)
        static const bool keep = [] {
            const char *e = bench::env("PS2X_FIELD_RATE_KEEP");
            return e && *e == '1';
        }();
        return keep;
    }

    void Kernel::benchLogFieldRate(uint32_t numerator, uint32_t denominator, bool drawing, uint64_t c, uint64_t before)
    {
        // (bench, rule 5) each change of the field's length, where it fell and what it did to the next vblank
        std::fprintf(stderr, "[bench] field rate %u/%u at cycle %llu (%s): field %llu -> %llu, next vblank %llu -> %llu\n",
                     numerator, denominator, static_cast<unsigned long long>(lastCycle_),
                     drawing ? "drawing" : "in the vblank", static_cast<unsigned long long>(fieldCycles_),
                     static_cast<unsigned long long>(c), static_cast<unsigned long long>(before),
                     static_cast<unsigned long long>(nextStart_));
    }
}

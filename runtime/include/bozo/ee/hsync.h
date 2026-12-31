// SPDX-License-Identifier: MIT
// (30/12, bench: PS2X_HSYNC_PCSX2=1, in PS2X_PCSX2_LIKE) The console's horizontal blanks as the bench's reference
// counts them, for what the game reads of them (timer 3 on the horizontal blank's clock, a port's own line count):
// a line split into a drawn part and a blank (83.68 % drawn), each line's length from the video mode (a frame of two
// fields at the mode's frame rate, in 1/10000 cycles, over its lines), the fractions dropped collected and added once
// a field at the vertical blank's start, the next line's start counted from the line before without them. Counted from
// the console's power-on: the port's EE starts at its game, the BIOS's time before it given (Kernel::bootClock).
// The cycles here are the console's (the port's EE cycle plus the boot's).
#pragma once

#include <cstdint>

namespace bozo::ee
{
#if BOZO_BENCH
    class HsyncTimeline
    {
      public:
        // The video mode: frames a second (two fields each), lines a frame, interlaced or not; from `at` on.
        void setMode(uint64_t at, double framesPerSecond, uint32_t lines, bool interlaced);
        // A vertical blank's start at `at`: the field's collected fractions added to the line on its way.
        void vsyncStart(uint64_t at);
        // The horizontal blanks started at or before `at`.
        uint64_t hblanks(uint64_t at);
        // The next horizontal blank's start after `at`.
        uint64_t nextHblank(uint64_t at);
        bool started() const { return started_; }

      private:
        void advance(uint64_t at);
        bool started_ = false, blank_ = false;
        uint64_t start_ = 0, delta_ = 0, count_ = 0;
        uint64_t render_ = 0, blankLen_ = 0, error_ = 0;
    };
#else
    // (31/12, the bench's seam) a player's build: no line count kept (hsync.cpp is the bench's only)
    class HsyncTimeline
    {
      public:
        void setMode(uint64_t, double, uint32_t, bool) {}
        void vsyncStart(uint64_t) {}
        uint64_t hblanks(uint64_t) { return 0; }
        uint64_t nextHblank(uint64_t at) { return at; }
        bool started() const { return false; }
    };
#endif
}

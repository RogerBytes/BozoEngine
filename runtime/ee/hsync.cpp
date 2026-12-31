// SPDX-License-Identifier: MIT
#include "bozo/ee/hsync.h"

namespace bozo::ee
{
    void HsyncTimeline::setMode(uint64_t at, double framesPerSecond, uint32_t lines, bool interlaced)
    {
        if (started_)
            advance(at);
        constexpr double kClock = 294'912'000.0;
        // in 1/10000 cycles: a frame, a line of it, its drawn part and its blank. A line is 858 pixel clocks, 718 of
        // them drawn and 140 blank (the GS's video timing, both standards); the drawn part a single-precision product,
        // as the reference rounds it
        constexpr float kDrawnOfLine = static_cast<float>(718.0 / 858.0);
        const uint64_t frame = static_cast<uint64_t>(kClock * 10000.0 / framesPerSecond);
        const uint64_t line = frame / lines;
        uint64_t drawn = static_cast<uint64_t>(static_cast<float>(line) * kDrawnOfLine);
        uint64_t blank = line - drawn;
        if (!interlaced)
        {
            drawn /= 2;
            blank /= 2;
        }
        const uint64_t lost = drawn % 10000u + blank % 10000u;
        render_ = drawn / 10000u + lost / 10000u;
        blankLen_ = blank / 10000u;
        error_ = (lost % 10000u) * (lines / (interlaced ? 2u : 1u)) / 10000u;
        if (!started_)
        {
            // at power-on: a drawn part of no length on its way (the timings not set yet when the count starts)
            started_ = true;
            start_ = at;
            delta_ = 0;
            blank_ = false;
        }
    }

    void HsyncTimeline::advance(uint64_t at)
    {
        while (render_ + blankLen_ && start_ + delta_ <= at)
        {
            if (!blank_)
            {
                start_ += render_; // a blank starts: counted from the line's start, without the fractions added
                delta_ = blankLen_;
                blank_ = true;
                ++count_;
            }
            else
            {
                start_ += blankLen_;
                delta_ = render_;
                blank_ = false;
            }
        }
    }

    void HsyncTimeline::vsyncStart(uint64_t at)
    {
        if (!started_)
            return;
        advance(at);
        delta_ += error_;
    }

    uint64_t HsyncTimeline::hblanks(uint64_t at)
    {
        advance(at);
        return count_;
    }

    uint64_t HsyncTimeline::nextHblank(uint64_t at)
    {
        advance(at);
        // the blank's start the line on its way leads to: its drawn part's end
        return blank_ ? start_ + blankLen_ + render_ : start_ + delta_;
    }
}

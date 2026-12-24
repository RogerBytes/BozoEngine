// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The EE clock's lag behind the host's time (FreeOptions::hostTimeClock), and how a frame end pays it back.
//
// The sound is made on the EE clock. A frame that runs long (a load) leaves the clock behind, and with it the output
// queue short by as much: unpaid, the next long frame runs the queue dry. Paid in one go, the mixer runs past what a
// game's streamed music has ready (a ring of some 40 ms its EE code refills, once a frame at best) and plays stale
// halves of it. So the lag is paid over the next frames, half a field each: the ring keeps up, the queue fills again.
//
//  - A lag that comes and goes (a game drawing every other frame: 24 ms, then 1 ms) is not owed: what counts is the
//    least lag of the last kWindow frames (above kSurelyOwed, no such cadence: all of it).
//  - A game that stays below its rate owes more every frame: the share paid grows by half a field a frame, up to
//    kMostPaid, until it holds.
//  - A stall longer than the output queue has been heard as silence already: beyond kMostOwed the time is forgiven
//    (paid, it would come after the silence and overfill the queue).
//  - A display a hair under the rate (59.94 Hz) is not a lag: up to kDrift of a field a frame is left to the output's
//    own rate control (app::AudioDevice).
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace bozo::host
{
    class HostClock
    {
    public:
        static constexpr size_t kWindow = 4;        // frames
        static constexpr double kShare = 0.5;       // fields paid a frame
        static constexpr double kMostPaid = 4.0;    // fields a frame, at most, when the lag keeps growing
        static constexpr double kMostOwed = 4.0;    // fields
        static constexpr double kLeastOwed = 0.25;  // fields: below it, jitter
        static constexpr double kSurelyOwed = 1.5;  // fields: no cadence makes this much, paid from the first frame
        static constexpr double kDrift = 0.002;     // fields a frame

        // A frame ended: `host` fields of the host's time went by and the EE clock moved by `ee`. Returns the fields to
        // charge the EE clock with now.
        double frame(double host, double ee)
        {
            lag_ = std::clamp(lag_ + host - ee, -2.0, kMostOwed);
            if (lag_ > 0.0)
                lag_ = std::max(0.0, lag_ - kDrift);
            recent_[next_] = lag_;
            next_ = (next_ + 1) % kWindow;
            // Frames in a row that ran long raise the share; the first (a load) does not.
            const bool longFrame = host - ee > kShare * 0.5;
            share_ = longFrame && wasLong_ ? std::min(share_ + kShare, kMostPaid) : kShare;
            wasLong_ = longFrame;
            const double owed = lag_ >= kSurelyOwed ? lag_ : *std::min_element(recent_.begin(), recent_.end());
            if (owed < kLeastOwed)
                return 0.0;
            const double paid = std::min(owed, share_);
            lag_ -= paid;
            for (double &lag : recent_)
                lag -= paid;
            return paid;
        }
        // The frame just counted is held `fields` more for what its EE clock leapt (FreeOptions::holdLeaps): the leap is
        // no longer ahead of the host's time. The caller leaves the hold out of the next frame's host time: counted there,
        // it would be charged as lag, whose sound would hold the next frame, and so on.
        void held(double fields)
        {
            lag_ = std::min(0.0, lag_ + fields);
            recent_[(next_ + kWindow - 1) % kWindow] = lag_;
        }
        double lag() const { return lag_; }

    private:
        double lag_ = 0.0;
        double share_ = kShare;
        bool wasLong_ = false;
        std::array<double, kWindow> recent_{};
        size_t next_ = 0;
    };
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The rate the output queue plays at (app::AudioDevice), from where the queue sits against its target. Two parts:
//
//  - The drift: a device whose clock is off (a virtual device, Elgato Wave Link's, takes another device's clock:
//    Steambot's 0.1.2 skipped in every line of dialogue on one) keeps the queue off its target, and the drift follows
//    that slowly (a queue 50% off moves it 0.015% a second at 30 pushes a second, up to 2%): a steady speed, learnt in
//    the first seconds, no pitch change anyone hears from one moment to the next.
//  - The level: proportional, on the level smoothed over a second or two (one late frame barely moves it), a queue 75%
//    off its target plays 0.3% faster or slower. A late frame's dip costs no pitch: a dry queue is refilled
//    (AudioDevice::push), not caught up by the ratio (1% there let music go off-key for a second, Steambot #141).
#pragma once

#include <algorithm>

namespace bozo::app
{
    class QueueRate
    {
    public:
        static constexpr double kSmoothing = 0.02;  // the level's, a push
        static constexpr double kLearn = 0.00001;   // the drift's share of the error, a push
        static constexpr double kMostDrift = 0.02;
        static constexpr double kPull = 0.004;      // the level's share of the error
        static constexpr double kMostPull = 0.003;

        // A push: the queue's level halfway between it and the next (frames).
        void pushed(double level) { level_ = level_ < 0 ? level : level_ + kSmoothing * (level - level_); }

        // The ratio to play at now. `learn` off: what the queue does says nothing about the device's clock.
        double follow(double target, bool learn)
        {
            const double error = (level_ - target) / target;
            if (learn)
                drift_ = std::clamp(drift_ + error * kLearn, -kMostDrift, kMostDrift);
            return 1.0 + drift_ + std::clamp(error * kPull, -kMostPull, kMostPull);
        }

        // The device waits for the queue to fill again: its level starts over, the drift is kept.
        void restart() { level_ = -1; }

        double level() const { return level_; } // frames; below 0: no push yet
        double drift() const { return drift_; } // a fraction: +0.005 plays 0.5% faster

    private:
        double level_ = -1;
        double drift_ = 0;
    };
}

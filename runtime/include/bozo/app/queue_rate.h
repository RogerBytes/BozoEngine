// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The rate the output queue plays at (app::AudioDevice), from where the queue sits against its target. Two parts:
//
//  - The drift: a device whose clock is off (a virtual device, Elgato Wave Link's, takes another device's clock:
//    Steambot's 0.1.2 skipped in every line of dialogue on one) keeps the queue off its target, and the drift follows
//    that slowly (a queue 50% off moves it 0.015% a second at 30 pushes a second, up to 2%): a steady speed, learnt in
//    the first seconds, no pitch change anyone hears from one moment to the next. A surplus already playing out (a
//    burst of sound at the start or after a load) is not learnt: it takes the level's part many seconds, and the
//    drift learnt from them took the queue on down to 20 ms for as long again, dry at the next late frame (Champions
//    of Norrath).
//  - The level: proportional, on the level smoothed over a second or two (one late frame barely moves it), a queue 75%
//    off its target plays 0.3% faster or slower. A late frame's dip costs no pitch: a dry queue is refilled
//    (AudioDevice::push), not caught up by the ratio (1% there let music go off-key for a second, Steambot #141).
#pragma once

#include <algorithm>
#include <cstddef>

namespace bozo::app
{
    // What the paused queue takes of a push of `count` frames, and whether the device starts then: at the target, half a
    // push over it (the level is taken halfway between two) and what the device takes at once. More is left out, a
    // boot's first push held 130 ms.
    struct QueueFill
    {
        size_t skipped = 0; // the push's oldest frames
        bool full = false;
    };
    inline QueueFill fillQueue(double queued, size_t count, double target, double deviceFrames, int rate)
    {
        const double full = target + std::min<double>(static_cast<double>(count), rate / 30.0) / 2.0 + deviceFrames;
        const double over = queued + static_cast<double>(count) - full;
        return {over > 0 ? std::min(count, static_cast<size_t>(over)) : 0u, over >= 0};
    }

    class QueueRate
    {
    public:
        static constexpr double kSmoothing = 0.02;  // the level's, a push
        static constexpr double kLearn = 0.00001;   // the drift's share of the error, a push
        static constexpr double kMostDrift = 0.02;
        static constexpr double kPull = 0.004;      // the level's share of the error
        static constexpr double kMostPull = 0.003;

        // A push: the queue's level halfway between it and the next (frames).
        void pushed(double level)
        {
            const double before = level_ < 0 ? level : level_;
            level_ = before + kSmoothing * (level - before);
            falling_ = level_ < before;
        }

        // The ratio to play at now. `learn` off: what the queue does says nothing about the device's clock.
        double follow(double target, bool learn)
        {
            const double error = (level_ - target) / target;
            if (learn && !(error > 0 && falling_))
                drift_ = std::clamp(drift_ + error * kLearn, -kMostDrift, kMostDrift);
            return 1.0 + drift_ + std::clamp(error * kPull, -kMostPull, kMostPull);
        }

        // The device starts, or waits for the queue to fill again: the level starts over, the drift is kept.
        void restart() { level_ = -1; }

        double level() const { return level_; } // frames; below 0: no push yet
        double drift() const { return drift_; } // a fraction: +0.005 plays 0.5% faster

    private:
        double level_ = -1;
        double drift_ = 0;
        bool falling_ = false;
    };
}

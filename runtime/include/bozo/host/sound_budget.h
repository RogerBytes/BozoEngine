// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Real time: how much of the sound a frame made is given out, held to the host's time.
//
// A budget of samples grows with the host's time (48 kHz) and every output spends it. A frame whose EE clock leapt (a
// wait of several fields: a load's) brings the sound of the whole leap, while the host lived the frame's own time only.
//
//  - A port that does not hold such frames: a frame gives at most the budget plus a quarter field (the frames' own
//    jitter), the leap's surplus is cut. Streamed music jumps ahead by as much at every such wait.
//  - A port that holds them (FreeOptions::holdLeaps): all of the sound is given, and the frame lasts until the host's
//    time has caught up (holdSeconds, for app::FramePacer::hold), as it does on the console. Only what is beyond
//    kMostHeld is cut.
#pragma once

#include <algorithm>
#include <cstddef>

namespace bozo::host
{
    class SoundBudget
    {
    public:
        static constexpr double kRate = 48000.0;           // the mixer's
        static constexpr double kField = 800.0;            // samples, 60 fields a second
        static constexpr double kJitter = kField / 4.0;    // samples given over the budget
        static constexpr double kMostHeld = 30.0 * kField; // samples the host may be behind (half a second)

        // The host's time went on by `samples`; the budget never holds more than `most` nor owes more than `least`.
        void grow(double samples, double most)
        {
            budget_ = std::clamp(budget_ + samples, owes_ ? -kMostHeld : -kField, most);
        }

        // `n` samples were made. Returns how many of them are given out (the rest is the surplus).
        size_t give(size_t n, bool holdLeaps)
        {
            const auto allowed = [&](double over) {
                const double room = budget_ + over;
                return room > 0.0 ? std::min(n, static_cast<size_t>(room)) : size_t(0);
            };
            size_t given = allowed(kJitter);
            // Up to 5 % too much is drift (the caller resamples it); more is a leap.
            if (given < n && holdLeaps && (n - given) * 20u > n)
            {
                given = allowed(kMostHeld);
                owes_ = true;
            }
            budget_ -= static_cast<double>(given);
            return given;
        }

        // A frame ended: the seconds the host's time is behind the sound given out, when a leap made it so. The next
        // frame starts even.
        double holdSeconds()
        {
            const double owed = owes_ && budget_ < 0.0 ? -budget_ / kRate : 0.0;
            owes_ = budget_ < -kField;   // held or not, what is owed stays counted until the host's time has passed
            return owed;
        }

        double budget() const { return budget_; }

    private:
        double budget_ = 0.0;
        bool owes_ = false;
    };
}

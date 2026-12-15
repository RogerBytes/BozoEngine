// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The mixer's sound meter (the settings window's Debug tab, a port's checks): the loudest sample the mixer wrote since
// the last read, all the sound (output) and the cores' sound data inputs alone (input: the music a game streams as PCM).
// take() gives the peak since the last take, then 0: a silence that should not be (music stopped, all sound gone) shows
// as 0 while the game runs. A compare per mixed block.
#pragma once

#include <atomic>

namespace bozo::audio::meter
{
    inline std::atomic<int> output{0}, input{0};

    inline void raise(std::atomic<int> &peak, int value)
    {
        int now = peak.load(std::memory_order_relaxed);
        while (value > now && !peak.compare_exchange_weak(now, value, std::memory_order_relaxed))
        {
        }
    }

    inline int take(std::atomic<int> &peak) { return peak.exchange(0, std::memory_order_relaxed); }
}

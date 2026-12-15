// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Measures a port's settings window may turn on and off while the game runs (a Debug tab, for instance): each is -1
// until the window sets it, the environment's variable then deciding as before (read once); 0 off, 1 on. Off, a
// measure costs the test of its flag (an atomic load a frame).
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>

namespace bozo::app::debug
{
    inline std::atomic<int> frameStats{-1}; // PS2X_FRAME_STATS: the frame pacer's [frame] lines
    inline std::atomic<int> audioStats{-1}; // AudioOptions::stats: the sound queue's [audio] lines
    inline std::atomic<int> latency{-1};    // BOZO_LATENCY: [latency], the pad's read to the frame's end and the press to picture

    // The flag's choice, or the environment's (`fromEnvironment`, read once by the caller) when unset.
    inline bool on(const std::atomic<int> &flag, bool fromEnvironment)
    {
        const int value = flag.load(std::memory_order_relaxed);
        return value < 0 ? fromEnvironment : value != 0;
    }

    // [latency]'s flag: the settings window's choice, else BOZO_LATENCY (not 0).
    inline bool latencyOn()
    {
        static const bool fromEnvironment = [] {
            const char *e = std::getenv("BOZO_LATENCY");
            return e && *e && *e != '0';
        }();
        return on(latency, fromEnvironment);
    }

    // The press to picture latency (with [latency]): a button pressed (the window's event, at the event's own time) ->
    // the game's first pad read that sees it (the frame it builds) -> that frame done -> the first present of its
    // picture. One press followed at a time; steady-clock nanoseconds.
    inline std::atomic<int64_t> pressNs{0};
    inline std::atomic<uint64_t> pressFrame{0}; // the game frame that read it; 0: not read yet
    inline std::atomic<int64_t> pressReadNs{0}, pressDoneNs{0};
    inline int64_t nowNs()
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
}

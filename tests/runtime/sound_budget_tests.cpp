// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// SoundBudget: the sound given out when a frame's EE clock leaps past the host's time, cut or held.
#include "bozo/host/host_clock.h"
#include "bozo/host/sound_budget.h"

#include <cmath>
#include <cstdio>

namespace
{
    int g_failures = 0;
    void check(bool ok, const char *what)
    {
        if (!ok)
        {
            std::fprintf(stderr, "FAIL: %s\n", what);
            ++g_failures;
        }
    }
    constexpr double kMost = 5 * 800.0;
}

int main()
{
    using bozo::host::SoundBudget;
    {   // Steady frames: all of it, nothing held.
        SoundBudget b;
        size_t given = 0;
        double held = 0;
        for (int i = 0; i < 600; ++i)
        {
            b.grow(800.0, kMost);
            given += b.give(800, true);
            held += b.holdSeconds();
        }
        check(given == 600u * 800u && held == 0.0, "steady frames are given whole and not held");
    }
    {   // A wait of three fields in a frame the host made in one: cut without holding (as before).
        SoundBudget b;
        b.grow(800.0, kMost);
        check(b.give(2400, false) == 1000u && b.holdSeconds() == 0.0, "cut to the budget and a quarter field");
    }
    {   // Held: all of it, the frame two fields longer; the next frame is even.
        SoundBudget b;
        b.grow(800.0, kMost);
        check(b.give(2400, true) == 2400u, "a held leap keeps its sound");
        const double hold = b.holdSeconds();
        check(std::fabs(hold - 2.0 / 60.0) < 1e-6, "held for the fields the host did not live");
        b.grow(hold * 48000.0 + 800.0, kMost);
        check(b.give(800, true) == 800u && b.holdSeconds() == 0.0, "the frame after is even");
    }
    {   // A leap given in two outputs (a stall's, then the frame's).
        SoundBudget b;
        b.grow(400.0, kMost);
        check(b.give(1600, true) == 1600u, "the stall's part");
        b.grow(400.0, kMost);
        check(b.give(1600, true) == 1600u, "the frame's part");
        check(std::fabs(b.holdSeconds() - 2400.0 / 48000.0) < 1e-6, "held for both");
    }
    {   // The host was late before (a long frame): the leap makes up for it, nothing to hold.
        SoundBudget b;
        b.grow(1600.0, kMost);
        check(b.give(800, true) == 800u && b.holdSeconds() == 0.0, "a long frame");
        b.grow(800.0, kMost);
        check(b.give(1600, true) == 1600u && b.holdSeconds() == 0.0, "its lag absorbs the leap");
    }
    {   // Drift stays the caller's to resample.
        SoundBudget b;
        b.grow(600.0, kMost);
        const size_t given = b.give(820, true);
        check(given == 800u && b.holdSeconds() == 0.0, "up to 5 % is not a leap");
    }
    {   // A leap past half a second: the rest is cut.
        SoundBudget b;
        b.grow(800.0, kMost);
        check(b.give(48000, true) == 24800u, "never more than kMostHeld");
        check(std::fabs(b.holdSeconds() - 0.5) < 1e-6, "held half a second at most");
    }
    // With the host clock, as FreeHost::endFrame runs them: a leap of five fields is held once. The held time counted as
    // the host's lag was charged to the EE clock, whose sound held the next frame, for good (a boot at half speed).
    for (const double work : {0.1, 0.9})
    {
        SoundBudget b;
        bozo::host::HostClock c;
        double heldFields = 0, made = 0, hostFields = 0, hold = 0;
        int heldFrames = 0;
        for (int i = 0; i < 400; ++i)
        {
            const double host = i == 50 || i == 51 ? 1.0 + work / 2 : 1.0, ee = i == 100 ? 5.0 : 1.0;
            const double fields = ee + c.frame(host, ee); // the hold left out
            hostFields += host + hold;
            b.grow((host + hold) * 800.0, kMost);
            made += static_cast<double>(b.give(static_cast<size_t>(fields * 800.0), true)) / 800.0;
            hold = b.holdSeconds() * 60.0;
            if (hold > 0.0)
            {
                c.held(hold);
                ++heldFrames;
                heldFields += hold;
            }
        }
        check(heldFrames == 1 && heldFields > 2.5 && heldFields <= 4.01, "a leap is held once");
        check(std::fabs(made - hostFields) < 1.5, "the sound keeps the host's time");
    }
    if (g_failures == 0)
        std::puts("sound budget: ok");
    return g_failures != 0;
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// HostClock: what a frame end charges the EE clock for the host's time, on patterns of frames (fields, 1/60 s).
#include "bozo/host/host_clock.h"
#include <cmath>
#include <cstdio>
#include <source_location>
#include <stdexcept>
#include <string>
using bozo::host::HostClock;
namespace
{
    void check(bool v, std::source_location at = std::source_location::current())
    {
        if (!v)
            throw std::runtime_error("host clock assertion at line " + std::to_string(at.line()));
    }
    // `frames` frames of `host` fields, the EE clock moving a field each: what is charged, and the most in one frame.
    struct Paid
    {
        double sum = 0, most = 0;
    };
    Paid run(HostClock &c, int frames, double host)
    {
        Paid p;
        for (int i = 0; i < frames; ++i)
        {
            const double paid = c.frame(host, 1.0);
            check(paid >= 0.0);
            p.sum += paid;
            p.most = std::max(p.most, paid);
        }
        return p;
    }
}
int main()
{
    try
    {
        { // On time, a hair under the rate (59.94 Hz), ahead: nothing.
            HostClock c;
            check(run(c, 1000, 1.0).sum == 0.0);
            check(run(c, 20000, 1.001).sum == 0.0);
            check(run(c, 100, 0.5).sum == 0.0);
        }
        { // A picture every other frame (24 ms, 1 ms): its own cadence, nothing owed.
            HostClock c;
            for (int i = 0; i < 1000; ++i)
                check(c.frame(i & 1 ? 0.06 : 1.44, 1.0) < 0.26);
            check(c.lag() < 0.6);
        }
        { // One frame of 55 ms (a map load): all of it back, half a field a frame at most, within a quarter second.
            HostClock c;
            run(c, 60, 1.0);
            double sum = c.frame(3.3, 1.0);
            const Paid p = run(c, 14, 1.0);
            sum += p.sum;
            check(p.most <= HostClock::kShare && std::fabs(sum - 2.3) <= HostClock::kLeastOwed + 0.05);
            check(run(c, 600, 1.0).sum < 0.05);
        }
        { // Again and again, each a lag of less than two fields: none is left unpaid.
            HostClock c;
            double sum = 0;
            for (int i = 0; i < 10; ++i)
                sum += c.frame(2.5, 1.0) + run(c, 20, 1.0).sum;
            check(sum > 14.0 && sum < 15.1);
        }
        { // Two seconds: only what the output queue could hold.
            HostClock c;
            double sum = c.frame(120.0, 1.0);
            const Paid p = run(c, 30, 1.0);
            check(sum + p.sum <= HostClock::kMostOwed && sum + p.sum > HostClock::kMostOwed - 0.5 && p.most <= HostClock::kShare);
        }
        for (const double host : {1.02, 1.11, 1.5, 2.0, 3.0, 4.0}) // below the rate for good: the host's time kept
        {
            HostClock c;
            run(c, 200, host);
            const Paid p = run(c, 400, host);
            check(std::fabs(p.sum / 400 - (host - 1.0)) < 0.01);
        }
        std::puts("host clock: on time, uneven cadence, a load, repeated hitches, a long stall and steady slowness passed");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}

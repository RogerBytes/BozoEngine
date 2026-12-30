// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// QueueRate and fillQueue: the output queue on a simulated device (512 frames taken at a time), given a game's own pushes.
#include "bozo/app/queue_rate.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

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

    constexpr double kTarget = 2400.0, kMs = 48.0, kDevice = 512.0;

    struct Push
    {
        double at; // s
        size_t frames;
    };

    // Champions of Norrath from its boot into a level, 60 pushes a second: the pushes that are not a field's 800 frames
    // or that move off the ones before (ms, kept by the pushes after): a burst at the start, then the loads.
    constexpr struct { int push, late, frames; } kRecorded[] = {
        {0, 0, 6347}, {1, -10, 519}, {2, -23, 161}, {3, -36, 195}, {4, -48, 204}, {5, -61, 188}, {6, -61, 778},
        {7, -61, 27}, {8, -61, 773}, {306, -61, 1363}, {307, -61, 33}, {308, -61, 654}, {628, -61, 1494},
        {629, -61, 27}, {630, -61, 772}, {631, -61, 774}, {633, -61, 1641}, {634, -45, 447}, {636, -45, 1999},
        {637, -45, 1}, {638, -45, 439}, {695, -34, 2339}, {696, -43, 91}, {697, -43, 696}, {698, -43, 1096},
        {699, -43, 91}, {700, -43, 336}, {918, -43, 822}, {919, -43, 780}, {922, -43, 1793}, {923, -43, 95},
        {924, -43, 95}, {1090, -43, 2082}, {1091, -43, 99}, {1092, -43, 123}, {1154, -43, 740}, {1170, -43, 1123},
        {1171, -43, 1879}, {1172, -43, 27}, {1173, -43, 771}, {1174, -43, 775}, {1176, -43, 1669}, {1177, -28, 464},
        {1179, -28, 1951}, {1180, -28, 1}, {1181, -28, 615}, {1184, -28, 1272}, {1185, -28, 329}, {1186, -28, 1718},
        {1187, -11, 754}, {1190, -11, 1653}, {1191, -11, 1}, {1192, -11, 150}, {1193, -11, 1271}, {1194, -11, 331},
        {1195, -11, 1371}, {1196, -11, 231}, {1198, -11, 2245}, {1199, -11, 1}, {1200, -11, 413}, {1226, -11, 1943},
        {1227, -11, 1}, {1228, -11, 270}, {1235, -11, 1739}, {1236, 5, 663}, {1240, 5, 1408}, {1241, 5, 193},
        {1247, 5, 910}, {1248, 5, 692}, {1254, 5, 2009}, {1255, 5, 1}, {1256, 5, 392}, {1258, 5, 2132},
        {1259, 22, 364},
    };

    std::vector<Push> steady(int seconds)
    {
        std::vector<Push> pushes;
        for (int i = 0; i < seconds * 60; ++i)
            pushes.push_back({i / 60.0, 800u});
        return pushes;
    }

    std::vector<Push> recorded(int seconds)
    {
        std::vector<Push> pushes = steady(seconds);
        size_t next = 0;
        int late = 0;
        for (size_t i = 0; i < pushes.size(); ++i)
        {
            if (next < std::size(kRecorded) && kRecorded[next].push == static_cast<int>(i))
            {
                late = kRecorded[next].late;
                pushes[i].frames = static_cast<size_t>(kRecorded[next++].frames);
            }
            pushes[i].at += late / 1000.0;
        }
        return pushes;
    }

    struct Run
    {
        double lowest = 1e9, highest = 0; // the queue's smoothed level in ms, from `settled` s on
        double startMs = 0;               // what the queue held when the device started
        double drift = 0;
        int dry = 0;
    };

    // `clock`: how much faster than the game the device plays (a fraction). `startMs` 0: the queue fills from empty.
    Run play(const std::vector<Push> &pushes, double clock, int settled, double startMs = 0)
    {
        bozo::app::QueueRate rate;
        Run run;
        run.startMs = startMs;
        const double period = kDevice / 48000.0 / (1.0 + clock);
        double queue = startMs * kMs, taken = 0, ratio = 1;
        bool started = startMs > 0;
        for (const Push &push : pushes)
        {
            size_t count = push.frames;
            if (started)
                for (; taken + period <= push.at; taken += period)
                {
                    run.dry += queue < kDevice * ratio;
                    queue = std::max(0.0, queue - kDevice * ratio);
                }
            bozo::app::QueueFill fill;
            if (!started)
            {
                fill = bozo::app::fillQueue(queue, count, kTarget, kDevice, 48000);
                count -= fill.skipped;
                rate.restart();
            }
            rate.pushed(queue + static_cast<double>(count) / 2.0);
            queue += static_cast<double>(count);
            if (fill.full)
            {
                started = true;
                taken = push.at;
                run.startMs = queue / kMs;
                queue -= kDevice;
            }
            if (!started)
                continue;
            ratio = rate.follow(kTarget, true);
            if (push.at >= settled)
            {
                run.lowest = std::min(run.lowest, rate.level() / kMs);
                run.highest = std::max(run.highest, rate.level() / kMs);
            }
        }
        run.drift = rate.drift();
        return run;
    }
}

int main()
{
    {
        const Run r = play(recorded(60), 0, 0);
        check(r.startMs > 60 && r.startMs < 85, "a boot's burst does not fill the queue past its target");
        check(r.dry == 0 && r.lowest > 30, "a game's loads leave the queue its lead");
        check(r.highest < 75, "nor pile up in it");
        check(r.drift > -0.0015 && r.drift < 0.0015, "nor pass for the device's clock");
    }
    for (const double start : {80.0, 100.0, 120.0})
    {
        const Run r = play(steady(90), 0, 0, start);
        check(r.dry == 0 && r.lowest > 35, "a surplus plays out without taking the queue far under its target");
    }
    for (const double clock : {0.001, -0.001, 0.005, -0.005})
    {
        const Run r = play(steady(240), clock, 180);
        check(r.lowest > 40 && r.highest < 65, "a device off its clock is followed");
        check(r.drift < -clock + 0.0008 && r.drift > -clock - 0.0008, "its drift is learnt");
    }
    {
        using bozo::app::fillQueue;
        check(!fillQueue(0, 800, kTarget, kDevice, 48000).full, "one push does not start the device");
        check(fillQueue(3000, 1, kTarget, kDevice, 48000).full, "a full queue starts it on the smallest push");
        const auto burst = fillQueue(0, 6347, kTarget, kDevice, 48000);
        check(burst.full && burst.skipped == 6347u - 3712u, "a burst keeps its newest frames, up to the target");
        const auto beyond = fillQueue(9000, 100, kTarget, kDevice, 48000);
        check(beyond.full && beyond.skipped == 100u, "no more is skipped than was pushed");
    }
    if (!g_failures)
        std::puts("queue_rate: ok");
    return g_failures ? 1 : 0;
}

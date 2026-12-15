// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The Debug tab's parts with no window: the measures' flags (live_debug.h), the mixer's meter (audio/meter.h) and a
// port's rows (settings_tabs.h).
#include "bozo/app/live_debug.h"
#include "bozo/app/settings_tabs.h"
#include "bozo/audio/meter.h"

#include <cstdio>

int main()
{
    namespace debug = bozo::app::debug;
    namespace meter = bozo::audio::meter;

    // The latency: the window's choice over BOZO_LATENCY (not set here).
    if (debug::latencyOn())
        return 1;
    debug::latency.store(1);
    if (!debug::latencyOn())
        return 2;
    debug::latency.store(0);
    if (debug::latencyOn())
        return 3;

    // The meter: the loudest since the last take, then 0.
    meter::raise(meter::output, 1200);
    meter::raise(meter::output, 300);
    if (meter::take(meter::output) != 1200 || meter::take(meter::output) != 0 || meter::take(meter::input) != 0)
        return 4;

    // A port's rows: kept, replaced by a second registration, gone with an empty one.
    int drawn = 0;
    bozo::app::ui::registerDebugOptions([&] { drawn += 1; });
    bozo::app::ui::registerDebugOptions([&] { drawn += 10; });
    if (auto rows = bozo::app::ui::debugOptions(); !rows || (rows(), drawn != 10))
        return 5;
    bozo::app::ui::registerDebugOptions({});
    if (bozo::app::ui::debugOptions())
        return 6;

    std::puts("debug tab: latency flag, mixer meter, a port's rows");
    return 0;
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// AudioDevice on SDL's dummy driver: the device starts at every latency an option can ask for.
#include "bozo/app/audio_device.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

int main()
{
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    int failures = 0;
    for (const double latency : {50.0, 130.0, 145.0, 200.0})
        for (const size_t frames : {size_t{800}, size_t{1600}})
        {
            bozo::app::AudioOptions options;
            options.latencyMs = latency;
            bozo::app::AudioDevice device(options);
            if (!device.open())
                return 1;
            const std::vector<int16_t> push(frames * 2u);
            for (size_t pushed = 0; pushed < 24000u; pushed += frames)
                device.push(push.data(), frames);
            const auto filled = device.stats();
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            device.push(push.data(), frames);
            const auto after = device.stats();
            if (after.maxQueueMs <= 0.0 || after.dropped != filled.dropped)
            {
                std::fprintf(stderr, "FAIL: at %.0f ms, %zu frames a push, the device never starts\n", latency, frames);
                ++failures;
            }
        }
    if (!failures)
        std::puts("audio_device: ok");
    return failures ? 1 : 0;
}

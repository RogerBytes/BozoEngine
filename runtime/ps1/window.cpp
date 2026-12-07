// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The PS1 target in BozoEngine's window (bozo/ps1/window.h).
#include "bozo/ps1/window.h"

#include <atomic>
#include <memory>
#include <vector>

#include "bozo/app/audio_device.h"
#include "bozo/app/device_pad.h"
#include "bozo/app/frame_pacer.h"
#include "bozo/app/window.h"
#include "bozo/libs/pad.h"
#include "bozo/render/renderer.h"
#include "bozo/render/texture.h"

namespace bozo::ps1
{
    int runWindowed(const Program &program, Options options, const WindowRun &window)
    {
        app::DevicePad devices;
        app::FramePacer pacer;
        pacer.setCap(60);
        pacer.setPaced(window.paced);
        std::atomic<bool> stop{false};

        render::Renderer &renderer = render::Renderer::instance();
        renderer.setEnabled(true);
        renderer.setPresentsAlone(true); // the window shows only the published picture

        uint64_t version = 0;
        options.stop = &stop;
        options.pad = [&](uint64_t frame)
        {
            libs::PadInputState state;
            devices.read(static_cast<uint32_t>(frame), 0, state);
            return state.buttons; // libs::PadButton's order is the PS1 digital pad's
        };
        // The sound: the VBlank's samples (44.1 kHz) to the device, which converts them to its own rate.
        app::AudioOptions audioOptions;
        audioOptions.rate = static_cast<int>(kAudioRate);
        app::AudioDevice audio(audioOptions);
        if (window.sound && audio.open())
        {
            auto port = options.onAudio;
            options.onAudio = [&audio, port](const int16_t *frames, size_t count)
            {
                audio.push(frames, count);
                if (port) port(frames, count);
            };
        }
        options.onVBlank = [&](uint64_t, const Picture &picture)
        {
            // The displayed area as the screen: GS-style coordinates of the picture's own pixels.
            render::Screen screen;
            screen.originX = 0.0f;
            screen.originY = 0.0f;
            screen.width = static_cast<float>(picture.width);
            screen.height = static_cast<float>(picture.height);
            auto texture = std::make_shared<render::Texture>();
            texture->width = picture.width;
            texture->height = picture.height;
            texture->version = ++version;
            if (picture.enabled)
                texture->rgba.assign(picture.rgba, picture.rgba + static_cast<size_t>(picture.width) * picture.height);
            else
                texture->rgba.assign(static_cast<size_t>(picture.width) * picture.height, 0x80000000u); // display off: black
            renderer.setBackdrop(std::move(texture), screen, 0.0f, 0.0f, screen.width, screen.height, true);
            renderer.beginFrame(screen);
            renderer.endFrame();
            pacer.frameEnd();
        };

        app::WindowOptions windowOptions;
        windowOptions.title = window.title;
        windowOptions.hidden = window.hidden;
        windowOptions.quitAfterFrames = window.quitAfterFrames;
        windowOptions.aspect = 4.0f / 3.0f;
        windowOptions.captureDir = window.captureDir;
        windowOptions.captureFrames = window.captureFrames;
        windowOptions.captureScene = !window.captureFrames.empty();
        app::Game game;
        game.run = [&] { return run(program, options); };
        game.stop = [&] { stop.store(true); };
        game.framesEnded = [] { return frames(); };
        const int code = app::runWindow(windowOptions, game, &devices);
        audio.close();
        return code;
    }
}

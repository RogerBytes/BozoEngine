// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The real-time platform layer's sound output (phase 4, milestone M3): an SDL3 audio stream at 48 kHz stereo 16-bit
// on the default playback device. The game's thread pushes what the mixer made on the EE clock (the free host's
// onAudio, once a game frame); the device plays it a short, steady time later.
//
// The EE clock and the PC's clock drift apart (an NTSC field is 1/59.94 s, the frames are held to 60.0 a second; the
// sound card's crystal is its own, a virtual device's is another device's), so the stream's frequency ratio follows the
// queue: a drift learnt slowly from where the queue sits (a device that runs fast or slow: a steady speed, up to 2%),
// and the queue's smoothed level, at most 0.3% either way (5 cents, a pitch change no one hears; 1% let a queue that
// a few slow frames had drained play a sixth of a semitone flat for a second, music going off-key, issue Steambot
// #141). A summary line goes to the log each minute. What arrives while the queue is far beyond the target (the game
// ran ahead of real time) is dropped. When the queue runs dry (the game fell behind real time: a slow frame, a load),
// the device plays silence, the underrun is counted, and the device is paused until the queue is back at its target:
// one short gap, not silence in each device period until the ratio has filled it again (a crackle, Steambot #137).
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

namespace bozo::app
{
    struct AudioOptions
    {
        // The queue's target (the device's own buffer comes on top), its level halfway between two pushes: a push comes
        // once a game frame, so at 30 frames a second the queue saws 33 ms around it. At 32 ms it ran dry at each frame
        // more than 15 ms late.
        double latencyMs = 50.0;
        uint32_t deviceFrames = 512; // the device's buffer asked of SDL (frames at 48 kHz: 10.7 ms)
        double maxQueueMs = 150.0; // beyond this, what is pushed is dropped until the queue is back at its target
        bool stats = false;        // every 2 s on stderr: queue, latency, ratio, underruns, drops
        int rate = 48000;          // what push() is given: frames a second (the device converts)
    };

    class AudioDevice
    {
    public:
        explicit AudioDevice(const AudioOptions &options = {});
        ~AudioDevice();
        AudioDevice(const AudioDevice &) = delete;
        AudioDevice &operator=(const AudioDevice &) = delete;

        // Initialises SDL's audio and opens the default playback device (paused until the queue reaches its target).
        // False (and nothing plays) when there is no device.
        bool open();
        // Closes the device. Safe after SDL_Quit (the device is gone with it).
        void close();
        bool isOpen() const;

        // Any thread: interleaved stereo frames at the options' rate (48 kHz unless set).
        void push(const int16_t *frames, size_t count);

        struct Stats
        {
            uint64_t pushed = 0, dropped = 0;  // frames
            uint64_t underruns = 0;            // device requests the queue could not fill
            uint64_t missing = 0;              // frames of silence those requests got
            uint64_t refills = 0;              // times the queue ran dry and the device waited for it to fill again
            double queueMs = 0, minQueueMs = 0, maxQueueMs = 0; // the queue now, and its range since the device started
            double deviceMs = 0;               // the device's buffer
            double ratio = 1;                  // the stream's frequency ratio now
            double drift = 0;                  // its slow part, the device's clock against the game's (a fraction)
        };
        Stats stats() const;

        struct State;

    private:
        AudioOptions m_options;
        std::unique_ptr<State> m_state;
    };
}

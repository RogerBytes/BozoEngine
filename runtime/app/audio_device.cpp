// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// See bozo/app/audio_device.h.
#include "bozo/app/audio_device.h"
#include "bozo/app/live_debug.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>

namespace bozo::app
{
    namespace
    {
        constexpr int kFrameBytes = 4; // stereo 16-bit
        double ms(double frames, int rate) { return frames * 1000.0 / rate; }
    }

    struct AudioDevice::State
    {
        SDL_AudioStream *stream = nullptr;
        std::atomic<bool> started{false};
        double level = -1;  // the queue's smoothed level (frames)
        float ratio = 1.0f;
        double drift = 0; // the device's clock against the game's, learnt from the queue (a fraction: +0.005 plays 0.5% faster)
        bool dropping = false;
        std::atomic<uint64_t> underruns{0}, missing{0};
        mutable std::mutex mutex; // the counters below (the game's thread and stats())
        uint64_t pushed = 0, dropped = 0;
        double queueMs = 0, minQueueMs = 1e9, maxQueueMs = 0, deviceMs = 0;
        std::chrono::steady_clock::time_point nextStats = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        uint64_t lastUnderruns = 0, lastDropped = 0;
        uint64_t seenUnderruns = 0, refills = 0; // underruns already looked at by push(); dry queues refilled
        // The minute's summary in the log (always: a player's report then shows the sound without SBC_AUDIO_STATS).
        std::chrono::steady_clock::time_point nextSummary = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        uint64_t summaryUnderruns = 0, summaryRefills = 0, summaryDropped = 0;
        float summaryLow = 2.0f, summaryHigh = 0.0f;
    };

    namespace
    {
        // The device's thread asks for data: what the queue cannot give (additional_amount) is an underrun.
        void SDLCALL request(void *user, SDL_AudioStream *, int additional, int)
        {
            auto *s = static_cast<AudioDevice::State *>(user);
            if (additional > 0 && s->started)
            {
                s->underruns.fetch_add(1, std::memory_order_relaxed);
                s->missing.fetch_add(static_cast<uint64_t>(additional / kFrameBytes), std::memory_order_relaxed);
            }
        }
    }

    AudioDevice::AudioDevice(const AudioOptions &options) : m_options(options), m_state(std::make_unique<State>()) {}

    AudioDevice::~AudioDevice() { close(); }

    bool AudioDevice::isOpen() const { return m_state->stream != nullptr; }

    bool AudioDevice::open()
    {
        if (m_state->stream)
            return true;
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        {
            std::fprintf(stderr, "[audio] SDL audio: %s\n", SDL_GetError());
            return false;
        }
        const std::string frames = std::to_string(m_options.deviceFrames);
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, frames.c_str());
        const SDL_AudioSpec spec{SDL_AUDIO_S16LE, 2, m_options.rate};
        m_state->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, request, m_state.get());
        if (!m_state->stream)
        {
            std::fprintf(stderr, "[audio] no playback device: %s\n", SDL_GetError());
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            return false;
        }
        SDL_AudioSpec device{};
        int deviceFrames = 0;
        if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(m_state->stream), &device, &deviceFrames) && device.freq > 0)
            m_state->deviceMs = deviceFrames * 1000.0 / device.freq;
        std::fprintf(stderr, "[audio] %s: %d Hz, %d channels, a %d-frame buffer (%.1f ms); queue target %.0f ms\n",
                     SDL_GetAudioDeviceName(SDL_GetAudioStreamDevice(m_state->stream)), device.freq, device.channels,
                     deviceFrames, m_state->deviceMs, m_options.latencyMs);
        return true;
    }

    void AudioDevice::close()
    {
        if (!m_state->stream)
            return;
        // After SDL_Quit the stream is already gone.
        if (SDL_WasInit(SDL_INIT_AUDIO))
        {
            SDL_DestroyAudioStream(m_state->stream);
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
        }
        m_state->stream = nullptr;
        m_state->started = false;
    }

    void AudioDevice::push(const int16_t *frames, size_t count)
    {
        State &s = *m_state;
        if (!s.stream || !count)
            return;
        const double target = m_options.latencyMs * m_options.rate / 1000.0;
        const double queued = SDL_GetAudioStreamQueued(s.stream) / static_cast<double>(kFrameBytes);
        std::lock_guard<std::mutex> lock(s.mutex);
        s.pushed += count;
        // The game ran ahead of real time (a burst after a stall, the boot before the frames are held to their rate):
        // what comes while the queue is beyond its limit is dropped, so the latency comes back at once instead of
        // over the seconds the ratio would take.
        if (ms(queued, m_options.rate) > m_options.maxQueueMs || (s.dropping && ms(queued, m_options.rate) > m_options.latencyMs))
        {
            s.dropping = true;
            s.dropped += count;
            return;
        }
        s.dropping = false;
        // Run dry since the last push (the device asked for more than the queue held, and it holds less than a device
        // buffer now): paused until the queue is back at its target, below. The device would otherwise play the little
        // each push brings and silence for the rest, at every push, until the ratio had slowly filled the queue.
        if (const uint64_t underruns = s.underruns.load(std::memory_order_relaxed); underruns != s.seenUnderruns)
        {
            s.seenUnderruns = underruns;
            if (s.started && queued < m_options.deviceFrames)
            {
                SDL_PauseAudioStreamDevice(s.stream);
                s.started = false;
                s.level = -1;
                ++s.refills;
            }
        }
        SDL_PutAudioStreamData(s.stream, frames, static_cast<int>(count * kFrameBytes));
        // The level halfway between two pushes (a push comes once a frame: the queue saws between them).
        const double level = queued + count / 2.0;
        s.level = s.level < 0 ? level : s.level + 0.02 * (level - s.level);
        if (!s.started && queued + count >= target)
        {
            SDL_ResumeAudioStreamDevice(s.stream);
            s.started = true;
            if (!s.refills)
            {
                s.minQueueMs = 1e9;
                s.maxQueueMs = 0;
            }
        }
        if (s.started)
        {
            s.queueMs = ms(queued, m_options.rate);
            s.minQueueMs = std::min(s.minQueueMs, ms(queued, m_options.rate));
            s.maxQueueMs = std::max(s.maxQueueMs, ms(queued + count, m_options.rate));
            // Two parts. The drift: a device whose clock is off (a virtual device, Elgato Wave Link's, takes another
            // device's clock: Steambot's 0.1.2 skipped in every line of dialogue on one) keeps the queue off its target,
            // and the drift follows that slowly (a queue 50% off moves it 0.015% a second at 30 pushes a second, up to
            // 2%): a steady speed, learnt in the first seconds, no pitch change anyone hears from one moment to the next.
            // Then the level: proportional, on the level smoothed over a second or two (one late frame barely moves it), a
            // queue 75% off its target plays 0.3% faster or slower. A late frame's dip costs no pitch: a dry queue is
            // refilled (above), not caught up by the ratio (1% there let music go off-key for a second, Steambot #141).
            const double error = (s.level - target) / target;
            if (!s.dropping)
                s.drift = std::clamp(s.drift + error * 0.00001, -0.02, 0.02);
            const float ratio = static_cast<float>(1.0 + s.drift + std::clamp(error * 0.004, -0.003, 0.003));
            s.summaryLow = std::min(s.summaryLow, ratio);
            s.summaryHigh = std::max(s.summaryHigh, ratio);
            if (std::fabs(ratio - s.ratio) > 0.0001f)
            {
                SDL_SetAudioStreamFrequencyRatio(s.stream, ratio);
                s.ratio = ratio;
            }
        }
        if (const auto now = std::chrono::steady_clock::now(); debug::on(debug::audioStats, m_options.stats) && now >= s.nextStats)
        {
            s.nextStats = now + std::chrono::seconds(2);
            const uint64_t underruns = s.underruns.load(std::memory_order_relaxed);
            std::fprintf(stderr,
                         "[audio] queue %.1f ms (%.1f-%.1f), device %.1f ms, ratio %.4f, underruns %llu (+%llu), dropped %llu "
                         "frames (+%llu), refilled %llu times, drift %+.3f%%\n",
                         ms(std::max(s.level, 0.0), m_options.rate), s.minQueueMs, s.maxQueueMs, s.deviceMs, s.ratio,
                         static_cast<unsigned long long>(underruns), static_cast<unsigned long long>(underruns - s.lastUnderruns),
                         static_cast<unsigned long long>(s.dropped), static_cast<unsigned long long>(s.dropped - s.lastDropped),
                         static_cast<unsigned long long>(s.refills), s.drift * 100.0);
            s.lastUnderruns = underruns;
            s.lastDropped = s.dropped;
        }
        if (const auto now = std::chrono::steady_clock::now(); s.started && now >= s.nextSummary)
        {
            s.nextSummary = now + std::chrono::seconds(60);
            const uint64_t underruns = s.underruns.load(std::memory_order_relaxed);
            std::fprintf(stderr,
                         "[audio] the last minute: queue %.1f ms, ratio %.4f-%.4f (drift %+.3f%%), underruns %llu, refilled %llu "
                         "times, dropped %llu frames\n",
                         ms(std::max(s.level, 0.0), m_options.rate), s.summaryLow, s.summaryHigh, s.drift * 100.0,
                         static_cast<unsigned long long>(underruns - s.summaryUnderruns),
                         static_cast<unsigned long long>(s.refills - s.summaryRefills),
                         static_cast<unsigned long long>(s.dropped - s.summaryDropped));
            s.summaryUnderruns = underruns;
            s.summaryRefills = s.refills;
            s.summaryDropped = s.dropped;
            s.summaryLow = 2.0f;
            s.summaryHigh = 0.0f;
        }
    }

    AudioDevice::Stats AudioDevice::stats() const
    {
        const State &s = *m_state;
        Stats out;
        std::lock_guard<std::mutex> lock(s.mutex);
        out.pushed = s.pushed;
        out.dropped = s.dropped;
        out.underruns = s.underruns.load(std::memory_order_relaxed);
        out.missing = s.missing.load(std::memory_order_relaxed);
        out.refills = s.refills;
        out.queueMs = s.level < 0 ? 0 : ms(s.level, m_options.rate);
        out.minQueueMs = s.minQueueMs > 1e8 ? 0 : s.minQueueMs;
        out.maxQueueMs = s.maxQueueMs;
        out.deviceMs = s.deviceMs;
        out.ratio = s.ratio;
        out.drift = s.drift;
        return out;
    }
}

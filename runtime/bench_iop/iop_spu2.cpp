// SPDX-License-Identifier: MIT
// The bench's IOP sound processor: see iop_spu2.h.
//
// The device's arithmetic, from the public notes on the PlayStation sound processors (nocash's psx-spx for the
// voices, the ADPCM format, the envelopes, the noise generator and the Gaussian interpolation; the PS2's own register
// map for its two cores, its effects area and its AutoDMA); PCSX2's source read as documentation for the timing and
// the rounding of the bench's reference, so that what the IOP's sound driver reads back is what it reads there:
//   - a tick every 768 IOP cycles (48 kHz); a transfer moves a halfword every 24 IOP cycles, 256 at a time;
//   - the effects' input and output resampled by a 39-tap half-band filter, its products rounded to 16 bits and its
//     sums saturated, summed in 16 lanes then folded (the reference's vector unit's order).
#include "iop_spu2.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace bozo::bench_iop
{
    namespace
    {
        // ---- fixed values ----

        constexpr uint32_t kTickCycles = 768;    // IOP cycles a tick (48 kHz)
        constexpr uint32_t kHalfwordCycles = 24; // IOP cycles a transferred halfword
        constexpr uint32_t kSoundMask = 0xFFFFFu;  // sound memory: 1 M halfwords
        constexpr uint32_t kBlockMask = 0xFFFF8u;  // an ADPCM block's first halfword (blocks are 8 halfwords)
        constexpr uint32_t kIopMask = 0x1FFFFFu;   // IOP memory: 2 MB
        constexpr uint32_t kMadrMask = 0x00FFFFFFu;
        constexpr int32_t kMin16 = -0x8000, kMax16 = 0x7FFF;

        // The places in sound memory the cores read and write each tick (halfword addresses, 0x200 each)
        constexpr uint32_t kInputArea = 0x2000;          // + 0x400 a core: the AutoDMA's input, left then right
        constexpr uint32_t kVoiceOut[2][2] = {{0x400, 0x600}, {0xC00, 0xE00}}; // voices 1 and 3's samples, by core
        constexpr uint32_t kCoreOut[2] = {0x1000, 0x1800}; // + 0x200 each: the dry left, dry right, wet left, wet right
        constexpr uint32_t kMixOut[2] = {0x800, 0xA00};    // core 0's output after its master volume, left and right

        // The ADPCM predictors (psx-spx): the two past samples' weights, in 64ths
        constexpr int32_t kWeightLast[16] = {0, 60, 115, 98, 122};
        constexpr int32_t kWeightBeforeLast[16] = {0, 0, -52, -55, -60};

        // The noise generator's timer: the four steps of its fraction and the fraction's wrap
        constexpr uint16_t kNoiseStep[4] = {0, 84, 140, 180};
        constexpr uint16_t kNoiseWrap = 210;

        bool spuLogOn()
        {
            static const bool on = std::getenv("PS2X_BENCH_IOP_SPULOG") != nullptr;
            return on;
        }

        int32_t sat16(int32_t x) { return std::min(std::max(x, kMin16), kMax16); }
        // a 15-bit fraction applied (volumes, the effects' coefficients)
        int32_t scale15(int32_t value, int32_t fraction) { return (value * fraction) >> 15; }

        // the vector unit's 16-bit operations the effects' filter is computed with
        int16_t roundedProduct(int16_t a, int16_t b) { return static_cast<int16_t>((static_cast<int32_t>(a) * b + 0x4000) >> 15); }
        int16_t saturatedSum(int16_t a, int16_t b) { return static_cast<int16_t>(sat16(a + b)); }

        // ---- the Gaussian interpolation ----

        // 256 phases of four weights, built from nocash's formula for the console's table (a windowed sinc, scaled
        // so that each phase's weights sum to 0x7F80), each phase's error shared out over its four weights.
        std::array<std::array<int16_t, 4>, 256> buildGauss()
        {
            constexpr int kPoints = 512;
            const double pi = std::acos(-1.0);
            double curve[kPoints];
            double total = 0;
            for (int n = 0; n < kPoints; ++n)
            {
                const double x = n + 0.5;
                const double sinc = std::sin(pi * x * 2.048 / 1024) / x;
                const double window = (std::cos(pi * x * 2.000 / 1023) - 1) * 0.50 + (std::cos(pi * x * 4.000 / 1023) - 1) * 0.08 + 1.0;
                curve[kPoints - 1 - n] = sinc * window;
            }
            for (double v : curve)
                total += v;
            const double toTable = 0x7f80 * 128 / total;
            for (double &v : curve)
                v *= toTable;
            std::array<std::array<int16_t, 4>, 256> gauss{};
            for (int p = 0; p < 256; ++p)
            {
                const double w[4] = {curve[p], curve[p + 256], curve[511 - p], curve[255 - p]};
                const double error = (w[0] + w[1] + w[2] + w[3] - 0x7f80) / 4;
                for (int k = 0; k < 4; ++k)
                    gauss[static_cast<size_t>(255 - p)][static_cast<size_t>(k)] = static_cast<int16_t>(std::round(w[k] - error));
            }
            return gauss;
        }

        const std::array<std::array<int16_t, 4>, 256> &gaussTable()
        {
            static const auto table = buildGauss();
            return table;
        }

        // ---- the effects' resampling filter ----

        // The half-band low-pass (39 taps, every other one zero but the centre), for the effects' 2:1 decimation;
        // the interpolation back uses it at twice the gain (its taps doubled, saturated). Padded to 48 taps.
        struct Fir
        {
            std::array<int16_t, 48> taps{};
        };
        constexpr Fir makeDown()
        {
            Fir f;
            constexpr int16_t half[10] = {-1, 2, -10, 35, -103, 266, -616, 1332, -2960, 10246}; // taps 0, 2, ..., 18
            for (int k = 0; k < 10; ++k)
                f.taps[static_cast<size_t>(2 * k)] = f.taps[static_cast<size_t>(38 - 2 * k)] = half[k];
            f.taps[19] = 16384;
            return f;
        }
        constexpr Fir kDecimate = makeDown();
        constexpr Fir kInterpolate = [] {
            Fir f;
            for (size_t k = 0; k < 39; ++k)
                f.taps[k] = static_cast<int16_t>(std::clamp(kDecimate.taps[k] * 2, kMin16, kMax16));
            return f;
        }();

        // 48 samples against the taps: three rows of 16 lanes added lane by lane, the 16 lanes then folded to 8, to
        // 4 (pairs), to 2, to 1, saturating at each step
        int16_t firFilter(const int16_t *samples, const Fir &f)
        {
            int16_t lane[16];
            for (int k = 0; k < 16; ++k)
            {
                int16_t sum = roundedProduct(samples[k], f.taps[static_cast<size_t>(k)]);
                sum = saturatedSum(sum, roundedProduct(samples[k + 16], f.taps[static_cast<size_t>(k + 16)]));
                lane[k] = saturatedSum(sum, roundedProduct(samples[k + 32], f.taps[static_cast<size_t>(k + 32)]));
            }
            int16_t eight[8];
            for (int k = 0; k < 8; ++k)
                eight[k] = saturatedSum(lane[k], lane[k + 8]);
            int16_t four[4];
            for (int k = 0; k < 4; ++k)
                four[k] = saturatedSum(eight[2 * k], eight[2 * k + 1]);
            return saturatedSum(saturatedSum(four[0], four[1]), saturatedSum(four[2], four[3]));
        }

        // ---- volumes and envelopes ----

        // One step of a slide (a sweeping volume or an envelope's phase), as psx-spx describes it: a counter that
        // overflows at 0x8000 (its increment from the rate's shift), the level's increment from the rate's step,
        // exponential slides slower above 0x6000 going up and proportional to the level going down.
        struct Slide
        {
            uint32_t counterStep;
            int32_t levelStep;
        };
        Slide slideRate(int shift, int step, bool exponential, bool decreasing, int32_t level)
        {
            Slide s{0x8000u >> std::max(0, shift - 11), step * (1 << std::max(0, 11 - shift))};
            if (exponential && !decreasing && level > 0x6000)
                s.counterStep >>= 2;
            if (exponential && decreasing)
                s.levelStep = static_cast<int16_t>((s.levelStep * level) >> 15);
            return s;
        }
    }

    const std::array<std::array<int16_t, 4>, 256> &Spu2::interpolationTable() { return gaussTable(); }

    void Spu2::VolumeSlide::set(uint16_t v)
    {
        reg = v;
        if ((v & 0x8000u) == 0) // a fixed level: the value written, doubled
            value = static_cast<int16_t>(static_cast<uint16_t>(v << 1));
    }

    void Spu2::VolumeSlide::update()
    {
        if ((reg & 0x8000u) == 0)
            return;
        const int rate = reg & 3, shift = (reg >> 2) & 31;
        const bool negative = (reg >> 12) & 1, decreasing = (reg >> 13) & 1, exponential = (reg >> 14) & 1;
        const int step = decreasing ? ~(7 - rate) : 7 - rate;
        Slide s = slideRate(shift, step, exponential, decreasing, value);
        const bool fastest = rate == 3 || shift == 0x1f;
        if (!fastest && s.counterStep == 0)
            s.counterStep = 1;
        counter += s.counterStep;
        if (negative && !(exponential && decreasing))
            s.levelStep = -s.levelStep;
        if (counter < 0x8000)
            return;
        counter = 0;
        int32_t lowest = kMin16, highest = kMax16;
        if (decreasing && !exponential)
        {
            lowest = negative ? kMin16 : 0;
            highest = negative ? 0 : kMax16;
        }
        else if (decreasing)
            lowest = 0;
        value = std::clamp<int32_t>(value + s.levelStep, lowest, highest);
    }

    bool Spu2::Envelope::step()
    {
        // ADSR1: sustain level (0-3), decay shift (4-7), attack step (8-9), attack shift (10-14), attack exponential
        // (15); ADSR2: release shift (0-4), release exponential (5), sustain step (6-7), sustain shift (8-12),
        // sustain decreasing (14), sustain exponential (15)
        const auto bits = [](uint16_t r, int at, int width) { return static_cast<int>((r >> at) & ((1u << width) - 1)); };
        bool decreasing = true, exponential = true;
        int shift = 0, stepValue = -8;
        int32_t goal = 0;
        if (phase == 1) // attack, up to the top
        {
            decreasing = false;
            exponential = bits(adsr1, 15, 1);
            shift = bits(adsr1, 10, 5);
            stepValue = 7 - bits(adsr1, 8, 2);
            goal = kMax16;
        }
        else if (phase == 2) // decay, exponential, down to the sustain level
        {
            shift = bits(adsr1, 4, 4);
            goal = (bits(adsr1, 0, 4) + 1) << 11;
        }
        else if (phase == 3) // sustain, either way, until the key is released
        {
            decreasing = bits(adsr2, 14, 1);
            exponential = bits(adsr2, 15, 1);
            shift = bits(adsr2, 8, 5);
            stepValue = 7 - bits(adsr2, 6, 2);
            if (decreasing)
                stepValue = static_cast<int8_t>(~stepValue);
        }
        else // release, down to zero
        {
            exponential = bits(adsr2, 5, 1);
            shift = bits(adsr2, 0, 5);
        }
        const Slide s = slideRate(shift, stepValue, exponential, decreasing, value);
        counter += std::max<uint32_t>(1, s.counterStep);
        if (counter >= 0x8000)
        {
            counter = 0;
            value = std::clamp<int32_t>(value + s.levelStep, 0, kMax16);
        }
        if (phase == 3)
            return value != 0;
        const bool reached = decreasing ? value <= goal : value >= goal;
        if (reached)
            ++phase;
        return phase <= 4;
    }

    // ---- the device ------------------------------------------------------------------------------------------------

    Spu2::Spu2(MemoryBus &bus, Dma &dma, std::function<void()> irq) : bus_(bus), dma_(dma), irq_(std::move(irq))
    {
        // what the BIOS leaves: a silent looping block at 0x2800 (the idle voices' start) and another at 0xe870
        for (uint32_t i = 0; i < 8; ++i)
        {
            sound_[0x2800 + i] = 0x0707;
            sound_[0xe870 + i] = 0x0707;
        }
        for (size_t n = 0; n < cores_.size(); ++n)
        {
            Core &core = cores_[n];
            for (auto *gate : {&core.dryL, &core.dryR, &core.wetL, &core.wetR})
                gate->fill(-1);
            if (n == 0) // core 0 has no external input
            {
                core.extWetL = 0;
                core.extWetR = 0;
            }
            core.mmix = n == 0 ? 0xFF0 : 0xFFC;
            core.fxStart = n == 0 ? 0xEFFF8 : 0xFFFF8;
            core.fxEnd = n == 0 ? 0xEFFFF : 0xFFFFF;
        }
    }

    void Spu2::note(const char *what, unsigned value)
    {
        const unsigned key = (static_cast<unsigned>(what[0]) << 20) ^ value;
        if (log && noted_.insert(key).second)
            std::fprintf(log, "[bench-iop] SPU2 %s 0x%x: not modelled\n", what, value);
    }

    // A core's interrupt: raised once (S/PDIF info's bit for the core), while the core has its interrupt on
    void Spu2::irqCall(int c)
    {
        const uint16_t flag = static_cast<uint16_t>(4u << c);
        if (cores_[static_cast<size_t>(c)].irqEnable && !(spdifInfo_ & flag))
        {
            spdifInfo_ |= flag;
            irq_();
        }
    }

    // ---- time ------------------------------------------------------------------------------------------------------

    void Spu2::timeUpdate(uint64_t cycle)
    {
        if (cycle < lastClock_)
            return;
        // at most 4800 ticks are caught up (a long silence of the IOP)
        constexpr uint64_t kCatchUp = static_cast<uint64_t>(kTickCycles) * 4800u;
        if (cycle - lastClock_ > kCatchUp)
            lastClock_ = cycle - kCatchUp;
        while (cycle - lastClock_ >= kTickCycles)
        {
            lastClock_ += kTickCycles;
            const auto begun = profile ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
            tick();
            if (profile)
                tickSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count();
        }
        checkDma(0, cycle);
        checkDma(1, cycle);
    }

    void Spu2::advance(uint64_t cycle)
    {
        for (uint64_t next = nextEvent(); next <= cycle; next = nextEvent())
            timeUpdate(next);
    }

    void Spu2::checkDma(int c, uint64_t cycle)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        if (core.dmaCounter <= 0 || cycle <= core.lastClock)
            return;
        const uint64_t elapsed = std::min<uint64_t>(cycle - core.lastClock, static_cast<uint64_t>(core.dmaCounter));
        core.dmaCounter -= static_cast<int32_t>(elapsed);
        core.lastClock = cycle;
        auto &channel = dma_.channel(c == 0 ? 4 : 7);
        if (!core.adma) // the channel's address follows the transfer (two cycles a byte)
            channel.madr = (channel.madr + static_cast<uint32_t>(elapsed) / 2u) & kMadrMask;
        if (core.dmaCounter > 0)
            return;
        for (int i = 0; i < 2; ++i)
        {
            if (!irqDma_[i])
                continue;
            irqDma_[i] = false;
            irqCall(i);
        }
        const uint16_t autoBit = static_cast<uint16_t>(1u << c);
        if ((core.admaCtrl & autoBit) != autoBit && core.readSize != 0)
        {
            if (core.dmaRead)
                finishDmaRead(c);
            else
                finishDmaWrite(c);
        }
        if (core.dmaCounter <= 0)
        {
            channel.madr = channel.tadr;
            dmaInterrupt(c);
        }
    }

    void Spu2::dmaInterrupt(int c)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        if (core.dmaMode != 0)
            core.statx |= 0x80;
        core.statx &= static_cast<uint16_t>(~0x400u);
        core.tsa = core.activeTsa;
        const int channel = c == 0 ? 4 : 7;
        if (dma_.busy(channel))
            dma_.complete(channel);
    }

    // ---- the voices --------------------------------------------------------------------------------------------------

    // A voice's address touched: the cores' interrupts at it
    void Spu2::outputWrite(uint32_t a, int16_t v)
    {
        for (int i = 0; i < 2; ++i)
            if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa == a)
                irqCall(i);
        memWrite(a, v);
    }

    void Spu2::startVoices(int c, uint32_t mask)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        core.endx &= ~mask;
        for (int v = 0; v < 24; ++v)
        {
            if (((mask >> v) & 1u) == 0)
                continue;
            Voice &voice = core.voices[static_cast<size_t>(v)];
            if (voice.start & 7u) // a start inside a block: the next block's
                voice.start = ((voice.start + 0xFFFF8u) + 0x8u);
            voice.env.attack();
            voice.loopMode = 0;
            voice.loopFlags = 0;
            voice.sp = 0;
            voice.next = voice.start | 1u;
            voice.prev1 = 0;
            voice.prev2 = 0;
            voice.blockDecoded = false;
            voice.fifoRead = 0;
            voice.fifoWrite = 0;
            if (log && spuLogOn())
                std::fprintf(log, "[bench-iop] SPU2 key on: core %d, voice %d, from 0x%x, pitch 0x%x (tick %u)\n", c, v,
                             voice.start * 2u, voice.pitch, cycles_);
        }
    }

    void Spu2::nextAddress(int c, int v)
    {
        Voice &voice = cores_[static_cast<size_t>(c)].voices[static_cast<size_t>(v)];
        for (int i = 0; i < 2; ++i)
            if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa == voice.next)
                irqCall(i);
        voice.next = (voice.next + 1u) & kSoundMask;
    }

    // The block's header read (its flags: loop end 1, loop repeat 2, loop start 4); a loop start marks the
    // voice's loop unless the loop address was written
    void Spu2::blockHeader(int c, int v)
    {
        Voice &voice = cores_[static_cast<size_t>(c)].voices[static_cast<size_t>(v)];
        const uint32_t block = voice.next & kBlockMask;
        for (int i = 0; i < 2; ++i)
            if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa == block)
                irqCall(i);
        voice.loopFlags = static_cast<int8_t>(mem(block) >> 8);
        if ((voice.loopFlags & 4) != 0 && voice.loopMode == 0)
            voice.loopStart = block;
    }

    // Four samples more for the voice's queue (once it has room): its block decoded the first time (28 samples from
    // 14 bytes, a nibble each, shifted and predicted from the two before, psx-spx's ADPCM), then the block's next
    // quarter queued; the address moves on, and at the block's end the loop flags are acted on.
    void Spu2::decodeSamples(int c, int v)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        Voice &voice = core.voices[static_cast<size_t>(v)];
        blockHeader(c, v);
        if (static_cast<int32_t>(voice.fifoWrite - voice.fifoRead) > 12)
            return;
        if (voice.env.phase > 0)
        {
            if (!voice.blockDecoded)
            {
                const uint32_t block = voice.next & kBlockMask;
                const int32_t header = mem(block);
                const int shift = 16 + (header & 0xF);
                const int32_t w1 = kWeightLast[(header >> 4) & 0xF], w2 = kWeightBeforeLast[(header >> 4) & 0xF];
                const auto predict = [&](uint32_t nibble, int32_t last, int32_t beforeLast) {
                    const int32_t raw = static_cast<int32_t>(nibble << 28) >> shift;
                    return sat16(raw + ((w1 * last + w2 * beforeLast + 32) >> 6));
                };
                for (uint32_t n = 0; n < 28; ++n)
                {
                    const uint16_t word = static_cast<uint16_t>(mem(block + 1u + n / 4u));
                    const uint32_t nibble = (word >> (4u * (n % 4u))) & 0xFu;
                    const int32_t sample = predict(nibble, voice.prev1, voice.prev2);
                    voice.block[n] = static_cast<int16_t>(sample);
                    voice.prev2 = voice.prev1;
                    voice.prev1 = sample;
                }
                voice.blockDecoded = true;
            }
            const uint32_t quarter = (voice.next % 8u) - 1u; // the halfword after the header: 0 to 6
            for (uint32_t k = 0; k < 4; ++k)
                voice.fifo[(voice.fifoWrite + k) % 32u] = voice.block[4u * quarter + k];
        }
        voice.fifoWrite += 4;
        nextAddress(c, v);
        if ((voice.next & 7u) != 0)
            return;
        // the block ended
        if (voice.loopFlags & 1)
        {
            core.endx |= 1u << v;
            voice.next = voice.loopStart;
            if ((voice.loopFlags & 2) == 0) // end without repeat: silence
            {
                voice.env.value = 0;
                voice.env.phase = 0;
            }
        }
        nextAddress(c, v);
        voice.blockDecoded = false;
    }

    int32_t Spu2::interpolate(const Voice &voice) const
    {
        const auto &weights = gaussTable()[static_cast<size_t>((voice.sp >> 4) & 0xFF)];
        int32_t sum = 0;
        for (uint32_t k = 0; k < 4; ++k)
            sum += (weights[k] * voice.fifo[(voice.fifoRead + k) % 32u]) >> 15;
        return sum;
    }

    // The noise generator (psx-spx): a timer whose period halves with each step of the noise clock's shift, its
    // fraction from the clock's step; at each period a bit shifted in, the inverse of the parity of bits 15, 12,
    // 11 and 10.
    void Spu2::updateNoise(Core &core)
    {
        const uint32_t period = (0x8000u >> (core.noiseClock >> 2)) << 16;
        const uint16_t fraction = kNoiseStep[core.noiseClock & 3];
        core.noiseCount += 0x10000u + fraction;
        if ((core.noiseCount & 0xFFFFu) >= kNoiseWrap)
            core.noiseCount += 0x10000u - fraction;
        if (core.noiseCount < period)
            return;
        while (core.noiseCount >= period)
            core.noiseCount -= period;
        const uint32_t o = core.noiseOut;
        const uint32_t parity = ((o >> 15) ^ (o >> 12) ^ (o >> 11) ^ (o >> 10)) & 1u;
        core.noiseOut = (o << 1) | (parity ^ 1u);
    }

    void Spu2::mixVoice(int c, int v, int32_t &l, int32_t &r)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        Voice &voice = core.voices[static_cast<size_t>(v)];
        voice.volL.update();
        voice.volR.update();
        decodeSamples(c, v);
        l = 0;
        r = 0;
        int32_t sample = 0;
        if (voice.env.phase > 0)
        {
            sample = voice.noise ? static_cast<int16_t>(core.noiseOut) : interpolate(voice);
            if (!voice.env.step())
            {
                voice.env.value = 0;
                voice.env.phase = 0;
            }
            sample = scale15(sample, voice.env.value);
            voice.outX = sample;
            l = scale15(sample, voice.volL.value);
            r = scale15(sample, voice.volR.value);
        }
        // the pitch, modulated by the voice before (its last sample) when PMON says so
        int32_t pitch = voice.pitch;
        if (voice.modulated && v != 0)
        {
            const uint32_t factor = static_cast<uint32_t>(32768 + core.voices[static_cast<size_t>(v - 1)].outX);
            pitch = std::clamp(static_cast<int32_t>(static_cast<uint32_t>(voice.pitch) * factor) >> 15, 0, 0x3fff);
        }
        voice.sp += std::min(pitch, 0x3FFF);
        voice.fifoRead += static_cast<uint32_t>(voice.sp >> 12);
        voice.sp &= 0xFFF;
        if (v == 1 || v == 3) // voices 1 and 3 written out (their samples after the envelope)
            outputWrite(kVoiceOut[c][v == 1 ? 0 : 1] + outPos_, static_cast<int16_t>(sample));
    }

    // ---- the effects -------------------------------------------------------------------------------------------------

    // A place in the effects area: the offset from the area's moving start (a halfword every second tick), wrapped
    uint32_t Spu2::revbIndex(const Core &c, int32_t offset) const
    {
        const uint32_t first = c.fxStart & 0x3FFFFFu, last = (c.fxEnd & 0x3FFFFFu) | 0xFFFFu;
        const uint32_t length = last - first + 1u;
        return (first + ((cycles_ >> 1) + static_cast<uint32_t>(offset)) % length) & kSoundMask;
    }

    // The reverb (psx-spx's algorithm, on one side each tick: left on even ticks, right on odd), its input decimated
    // and its output interpolated by the half-band filter
    void Spu2::reverb(int ci, int32_t inL, int32_t inR, int32_t &outL, int32_t &outR)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        outL = 0;
        outR = 0;
        if (c.fxStart >= c.fxEnd)
            return;
        const int16_t sideIn[2] = {static_cast<int16_t>(sat16(inL)), static_cast<int16_t>(sat16(inR))};
        for (int side = 0; side < 2; ++side) // a ring of 64, written twice so that 39 samples always lie in a row
        {
            c.downBuf[static_cast<size_t>(side)][c.revbPos] = sideIn[side];
            c.downBuf[static_cast<size_t>(side)][c.revbPos | 64] = sideIn[side];
        }
        const size_t side = cycles_ & 1u; // 0 left, 1 right
        // the registers (fxAddr): APF1/APF2 sizes 0-1, then the pairs (left, right): SAME dst 2, COMB1 4, COMB2 6,
        // SAME src 8, DIFF dst 10, COMB3 12, COMB4 14, DIFF src 16 (taken crossed), APF1 dst 18, APF2 dst 20
        const auto reg = [&](size_t leftIndex) { return c.fxAddr[leftIndex + side]; };
        const auto at = [&](uint32_t offset) { return revbIndex(c, static_cast<int32_t>(offset)); };
        const uint32_t sameSrc = at(reg(8)), sameDst = at(reg(2)), samePrv = at(reg(2) - 1u);
        const uint32_t diffSrc = at(c.fxAddr[17u - side]), diffDst = at(reg(10)), diffPrv = at(reg(10) - 1u);
        const uint32_t comb[4] = {at(reg(4)), at(reg(6)), at(reg(12)), at(reg(14))};
        const uint32_t apf1Src = at(reg(18) - c.fxAddr[0]), apf1Dst = at(reg(18));
        const uint32_t apf2Src = at(reg(20) - c.fxAddr[1]), apf2Dst = at(reg(20));
        // an interrupt at any place the effects touch, when the effects run and IRQA lies in their area
        if (c.fxEnable)
            for (int i = 0; i < 2; ++i)
            {
                const Core &o = cores_[static_cast<size_t>(i)];
                if (!o.irqEnable || o.irqa < c.fxStart || o.irqa > c.fxEnd)
                    continue;
                const uint32_t touched[] = {sameSrc, diffSrc, sameDst, diffDst, samePrv, diffPrv, comb[0], comb[1], comb[2], comb[3],
                                            apf1Dst, apf1Src, apf2Dst, apf2Src};
                if (std::find(std::begin(touched), std::end(touched), o.irqa) != std::end(touched))
                    irqCall(i);
            }
        // fxVol: IIR_VOL 0, COMB1-4 1-4, WALL 5, APF1 6, APF2 7, IN_COEF left 8, right 9
        const auto &k = c.fxVol;
        const int32_t input = scale15(k[8 + side], firFilter(&c.downBuf[side][(c.revbPos - 39u) & 63u], kDecimate));
        const auto reflect = [&](uint32_t src, uint32_t prev) {
            return scale15(k[0], input + scale15(k[5], mem(src)) - mem(prev)) + mem(prev);
        };
        const int32_t same = reflect(sameSrc, samePrv);
        const int32_t diff = reflect(diffSrc, diffPrv);
        int32_t wet = 0;
        for (size_t n = 0; n < 4; ++n)
            wet += scale15(k[1 + n], mem(comb[n]));
        const int32_t apf1 = wet - scale15(k[6], mem(apf1Src));
        wet = mem(apf1Src) + scale15(k[6], apf1);
        const int32_t apf2 = wet - scale15(k[7], mem(apf2Src));
        wet = mem(apf2Src) + scale15(k[7], apf2);
        if (c.fxEnable)
        {
            memWrite(sameDst, static_cast<int16_t>(sat16(same)));
            memWrite(diffDst, static_cast<int16_t>(sat16(diff)));
            memWrite(apf1Dst, static_cast<int16_t>(sat16(apf1)));
            memWrite(apf2Dst, static_cast<int16_t>(sat16(apf2)));
        }
        // the side's output into the interpolation ring, the other side's a zero
        const int16_t sideOut = static_cast<int16_t>(sat16(wet));
        for (uint32_t copy : {c.revbPos, c.revbPos | 64u})
        {
            c.upBuf[side][copy] = sideOut;
            c.upBuf[side ^ 1u][copy] = 0;
        }
        c.revbPos = (c.revbPos + 1u) & 63u;
        const uint32_t from = (c.revbPos - 39u) & 63u;
        outL = firFilter(&c.upBuf[0][from], kInterpolate);
        outR = firFilter(&c.upBuf[1][from], kInterpolate);
    }

    // ---- the input areas (AutoDMA) ------------------------------------------------------------------------------------

    // The streamed input copied from IOP memory into the core's input area, a half (0x100 halfwords) at a time,
    // left half then right half, up to 0x200 halfwords (0x100 when starting on the right)
    void Spu2::admaReadBuffer(int ci)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        if (c.inputPos == 0xFFFF)
            return;
        uint32_t half = c.inputPos & 0x100u;
        bool left = (c.inputPos & 0x80u) == 0;
        c.admaCtrl &= 0x3;
        int remaining = static_cast<int>(std::min<uint32_t>(c.inputLeft, 0x200u));
        if (!left)
            remaining = std::min(remaining, 0x100);
        const uint32_t area = kInputArea + (static_cast<uint32_t>(ci) << 10);
        for (; remaining > 0; remaining -= 0x100)
        {
            half = left ? (half & ~0x200u) : (half | 0x200u);
            for (uint32_t i = 0; i < 0x100; ++i)
                sound_[(area + half + i) & kSoundMask] = bus_.read16((c.dmaPtr + 2u * (c.inputProgress + i)) & kIopMask);
            c.inputTransferred += 0x200;
            c.inputLeft -= 0x100;
            c.inputProgress += 0x100;
            c.inputPos += 0x80;
            left = !left;
        }
        if ((c.inputPos & 0x80u) == 0)
            c.inputPos = 0xFFFF;
    }

    void Spu2::readInput(int ci, int32_t &l, int32_t &r)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        const uint32_t area = kInputArea + (static_cast<uint32_t>(ci) << 10);
        uint32_t pos = outPos_;
        for (int i = 0; i < 2; ++i) // IRQA in either half (bit 9 ignored)
            if (cores_[static_cast<size_t>(i)].irqEnable && area + pos == (cores_[static_cast<size_t>(i)].irqa & 0xFFFFFDFFu))
                irqCall(i);
        l = 0;
        r = 0;
        if (ci == 1 || (playMode_ & 2) == 0)
        {
            l = mem(area + pos);
            r = mem(area + 0x200u + pos);
        }
        auto &channel = dma_.channel(ci == 0 ? 4 : 7);
        if (c.inputTransferred != 0) // the channel's address follows, 0x180 bytes a tick
        {
            const uint32_t step = std::min<uint32_t>(c.inputTransferred, 0x180);
            c.inputTransferred -= step;
            channel.madr = (channel.madr + step) & kMadrMask;
            if (c.inputTransferred == 0 && c.inputLeft == 0)
                dmaInterrupt(ci);
        }
        if (ci == 0 && playMode_ == 2)
            pos = (pos * 2) & 0x1FF;
        if ((pos & 0x7Fu) != 0) // only at the quarters of the area
            return;
        if (pos == 0x100)
            c.inputPos = 0;
        else if (pos == 0)
            c.inputPos = 0x100;
        if (c.inputLeft >= 0x100)
        {
            admaReadBuffer(ci);
            c.adma = true;
            if (c.inputLeft < 0x100)
                c.inputLeft = 0;
        }
        else if (c.admaCtrl & (ci + 1))
            c.admaCtrl |= static_cast<uint16_t>(~3u);
    }

    // ---- the cores' mixes ---------------------------------------------------------------------------------------------

    void Spu2::mixCore(int ci, int32_t dryL, int32_t dryR, int32_t wetL, int32_t wetR, int32_t inL, int32_t inR,
                       int32_t extL, int32_t extR, int32_t &outL, int32_t &outR)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        c.masterL.update();
        c.masterR.update();
        updateNoise(c);
        const int32_t voices[4] = {sat16(dryL), sat16(dryR), sat16(wetL), sat16(wetR)};
        for (uint32_t n = 0; n < 4; ++n) // the voices' four sums written out
            outputWrite(kCoreOut[ci] + 0x200u * n + outPos_, static_cast<int16_t>(voices[n]));
        // each source's gate (MMIX, all bits or none) into the dry and the wet mixes
        const int32_t toDryL = (inL & c.inpDryL) + (voices[0] & c.sndDryL) + (extL & c.extDryL);
        const int32_t toDryR = (inR & c.inpDryR) + (voices[1] & c.sndDryR) + (extR & c.extDryR);
        const int32_t toWetL = (inL & c.inpWetL) + (voices[2] & c.sndWetL) + (extL & c.extWetL);
        const int32_t toWetR = (inR & c.inpWetR) + (voices[3] & c.sndWetR) + (extR & c.extWetR);
        int32_t fxL = 0, fxR = 0;
        reverb(ci, toWetL, toWetR, fxL, fxR);
        outL = toDryL + scale15(fxL, c.fxVolL);
        outR = toDryR + scale15(fxR, c.fxVolR);
    }

    void Spu2::tick()
    {
        ++cycles_;
        for (int c = 0; c < 2; ++c) // the keys: off first, then on
        {
            Core &core = cores_[static_cast<size_t>(c)];
            for (int v = 0; v < 24 && core.keyOff; ++v)
                if ((core.keyOff >> v) & 1u)
                {
                    core.voices[static_cast<size_t>(v)].env.release();
                    if (log && spuLogOn())
                        std::fprintf(log, "[bench-iop] SPU2 key off: core %d, voice %d (tick %u)\n", c, v, cycles_);
                }
            core.keyOff = 0;
            if (core.keyOn)
                startVoices(c, core.keyOn);
            core.keyOn = 0;
        }
        // the input areas, after each core's input volume (core 1's not read in the 24-bit mode)
        int32_t input[2][2] = {};
        for (int c = 0; c < 2; ++c)
        {
            if (c == 1 && (playMode_ & 8))
                continue;
            readInput(c, input[c][0], input[c][1]);
            input[c][0] = scale15(input[c][0], cores_[static_cast<size_t>(c)].inpVolL);
            input[c][1] = scale15(input[c][1], cores_[static_cast<size_t>(c)].inpVolR);
        }
        // the voices, gated into each core's four sums (dry and wet, left and right)
        int32_t sums[2][4] = {};
        for (int c = 0; c < 2; ++c)
        {
            Core &core = cores_[static_cast<size_t>(c)];
            for (size_t v = 0; v < 24; ++v)
            {
                int32_t l = 0, r = 0;
                mixVoice(c, static_cast<int>(v), l, r);
                sums[c][0] += l & core.dryL[v];
                sums[c][1] += r & core.dryR[v];
                sums[c][2] += l & core.wetL[v];
                sums[c][3] += r & core.wetR[v];
            }
        }
        // core 0, its output (after its master volume) written out and fed to core 1 as its external input
        int32_t ext[2] = {};
        mixCore(0, sums[0][0], sums[0][1], sums[0][2], sums[0][3], input[0][0], input[0][1], 0, 0, ext[0], ext[1]);
        if (playMode_ & 4)
            ext[0] = ext[1] = 0;
        else
        {
            ext[0] = scale15(sat16(ext[0]), cores_[0].masterL.value);
            ext[1] = scale15(sat16(ext[1]), cores_[0].masterR.value);
        }
        outputWrite(kMixOut[0] + outPos_, static_cast<int16_t>(ext[0]));
        outputWrite(kMixOut[1] + outPos_, static_cast<int16_t>(ext[1]));
        const int32_t extL = scale15(ext[0], cores_[1].extVolL), extR = scale15(ext[1], cores_[1].extVolR);
        int32_t outL = 0, outR = 0;
        mixCore(1, sums[1][0], sums[1][1], sums[1][2], sums[1][3], input[1][0], input[1][1], extL, extR, outL, outR);
        // the final output: core 1's mix after its master volume, as the console's DAC takes it
        if (!soundOpened_)
        {
            soundOpened_ = true;
            if (const char *path = std::getenv("PS2X_BENCH_IOP_SOUND"); path && *path)
                soundFile_ = std::fopen(path, "wb");
        }
        if (soundFile_)
        {
            const int16_t pair[2] = {static_cast<int16_t>(sat16(scale15(sat16(outL), cores_[1].masterL.value))),
                                     static_cast<int16_t>(sat16(scale15(sat16(outR), cores_[1].masterR.value)))};
            std::fwrite(pair, sizeof(pair), 1, soundFile_);
        }
        ++samples_;
        if (playMode_ & 8)
            note("the 24-bit PCM input (S/PDIF out bit 2)", 8);
        outPos_ = (outPos_ + 1u) & 0x1FFu;
    }

    // ---- transfers -----------------------------------------------------------------------------------------------------

    // The part of a transfer done now: up to 0x100 halfwords more than the time left would move (all that is left
    // if less), split where it passes the end of sound memory (the rest from address 0); the cores whose IRQA lies
    // in it flagged for the transfer's end. `move(soundAddress, iopAddress, count)` copies one piece.
    template <typename Move>
    uint32_t Spu2::transferPiece(int ci, uint32_t &iopAddress, Move move)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        const uint32_t ahead = 0x100u + static_cast<uint32_t>(std::abs(c.dmaCounter / static_cast<int32_t>(kHalfwordCycles)));
        uint32_t end = c.activeTsa + std::min<uint32_t>(c.readSize, ahead);
        uint32_t wrapped = 0;
        if (end > 0x100000u)
        {
            wrapped = end - 0x100000u;
            end = 0x100000u;
        }
        move(c.activeTsa, iopAddress, end - c.activeTsa);
        uint32_t stop = end;
        const auto flag = [&](uint32_t low, uint32_t high, bool around) {
            for (int i = 0; i < 2; ++i)
            {
                const Core &o = cores_[static_cast<size_t>(i)];
                if (o.irqEnable && (around ? (o.irqa > low || o.irqa < high) : (o.irqa > low && o.irqa < high)))
                    irqDma_[i] = true;
            }
        };
        if (wrapped)
        {
            const uint32_t began = c.activeTsa;
            iopAddress += 2u * (end - c.activeTsa);
            c.readSize -= end - c.activeTsa;
            c.activeTsa = 0;
            move(0, iopAddress, wrapped);
            stop = wrapped & kSoundMask;
            flag(began, stop, true);
        }
        else
            flag(c.activeTsa, stop, false);
        iopAddress += 2u * (stop - c.activeTsa);
        c.readSize -= stop - c.activeTsa;
        return stop;
    }

    void Spu2::finishDmaWrite(int ci)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        c.dmaCounter = static_cast<int32_t>(c.readSize);
        const uint32_t stop = transferPiece(ci, c.dmaPtr, [this](uint32_t to, uint32_t from, uint32_t count) {
            for (uint32_t i = 0; i < count; ++i)
                sound_[(to + i) & kSoundMask] = bus_.read16((from + 2u * i) & kIopMask);
        });
        c.dmaCounter = (c.dmaCounter - static_cast<int32_t>(c.readSize)) * static_cast<int32_t>(kHalfwordCycles);
        c.activeTsa = stop & kSoundMask;
        c.tsa = c.activeTsa;
    }

    void Spu2::finishDmaRead(int ci)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        const uint32_t stop = transferPiece(ci, c.dmaReadPtr, [this](uint32_t from, uint32_t to, uint32_t count) {
            for (uint32_t i = 0; i < count; ++i)
                bus_.write16((to + 2u * i) & kIopMask, sound_[(from + i) & kSoundMask]);
        });
        c.dmaCounter = static_cast<int32_t>(c.readSize ? std::min<uint32_t>(c.readSize, 0x100u) * kHalfwordCycles : kHalfwordCycles);
        c.activeTsa = stop & kSoundMask;
        c.tsa = c.activeTsa;
    }

    void Spu2::dmaWrite(int ci, uint32_t madr, uint32_t size, uint64_t cycle)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        auto &channel = dma_.channel(ci == 0 ? 4 : 7);
        c.dmaPtr = madr;
        if (size < 2) // nothing to move: the channel ends after a halfword's time
        {
            c.statx &= static_cast<uint16_t>(~0x80u);
            c.dmaCounter = static_cast<int32_t>(kHalfwordCycles);
            c.lastClock = cycle;
            return;
        }
        c.activeTsa = c.tsa & kSoundMask;
        const uint16_t autoBit = static_cast<uint16_t>(ci + 1);
        if ((c.admaCtrl & autoBit) != autoBit)
        {
            // a plain transfer: busy (STATX bit 10) while it runs, its first part moved at once
            c.readSize = size;
            c.dmaRead = false;
            c.dmaCounter = 0;
            c.lastClock = cycle;
            channel.tadr = (madr + size * 2u) & kMadrMask;
            for (int pass = 0; pass < 2; ++pass)
            {
                c.statx = static_cast<uint16_t>((c.statx & ~0x80u) | 0x400u);
                if (pass == 0)
                    finishDmaWrite(ci);
            }
            return;
        }
        // AutoDMA: the streamed input, taken a half-buffer at a time as the cores play it
        if (log && spuLogOn())
            std::fprintf(log, "[bench-iop] SPU2 AutoDMA: core %d, %u bytes (IOP cycle %llu)\n", ci, size * 2u,
                         static_cast<unsigned long long>(cycle));
        if (admaStarted)
            admaStarted(ci, cycle);
        c.inputProgress = 0;
        channel.tadr = (madr + size * 2u) & kMadrMask;
        if (size >= 256)
        {
            c.inputLeft = size;
            if (c.inputPos != 0xFFFF)
                admaReadBuffer(ci);
            c.adma = true;
        }
        else
        {
            c.inputLeft = 0;
            c.dmaCounter = static_cast<int32_t>(size * kHalfwordCycles);
            c.lastClock = cycle;
        }
    }

    void Spu2::dmaReadStart(int ci, uint32_t madr, uint32_t size, uint64_t cycle)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        c.dmaReadPtr = madr;
        c.activeTsa = c.tsa & kSoundMask;
        c.readSize = size;
        c.dmaRead = true;
        c.lastClock = cycle;
        c.dmaCounter = static_cast<int32_t>(std::min<uint32_t>(size, 0x100u) * kHalfwordCycles);
        c.statx = static_cast<uint16_t>((c.statx & ~0x80u) | 0x400u);
        dma_.channel(ci == 0 ? 4 : 7).tadr = (madr + size * 2u) & kMadrMask;
    }

    void Spu2::dmaStarted(int channel, uint64_t cycle)
    {
        timeUpdate(cycle);
        const auto &ch = dma_.channel(channel);
        const int core = channel == 7 ? 1 : 0;
        const uint32_t halfwords = (ch.bcr >> 16) * (ch.bcr & 0xFFFFu) * 2u; // blocks of words
        if (log && spuLogOn())
        {
            static uint64_t count = 0;
            if (++count <= 40 || count % 2000 == 0)
                std::fprintf(log, "[bench-iop] SPU2 transfer %llu: channel %d, CHCR 0x%08x, BCR 0x%08x, MADR 0x%06x, ADMAS 0x%x, "
                                  "TSA 0x%x (IOP cycle %llu)\n",
                             static_cast<unsigned long long>(count), channel, ch.chcr, ch.bcr, ch.madr,
                             cores_[static_cast<size_t>(core)].admaCtrl, cores_[static_cast<size_t>(core)].tsa,
                             static_cast<unsigned long long>(cycle));
        }
        if (ch.chcr == 0x01000201u) // to the device
            dmaWrite(core, ch.madr, halfwords, cycle);
        else if (ch.chcr == 0x01000200u) // from it
            dmaReadStart(core, ch.madr, halfwords, cycle);
        else
            note("DMA started with this CHCR", ch.chcr);
    }

    // ---- registers ---------------------------------------------------------------------------------------------------

    namespace
    {
        uint16_t low16(uint32_t v) { return static_cast<uint16_t>(v); }
        uint16_t high16(uint32_t v) { return static_cast<uint16_t>(v >> 16); }
        void putLow(uint32_t &x, uint16_t v) { x = (x & 0xFFFF0000u) | v; }
        void putHigh(uint32_t &x, uint16_t v) { x = (x & 0x0000FFFFu) | (static_cast<uint32_t>(v) << 16); }

        // A 32-bit register made of two halfwords: its high half at `high`, its low half 2 bytes after
        struct Pair
        {
            uint32_t high;
            uint32_t Spu2::Core::*field;
        };
        // the core's address registers whose high half comes first (IRQA, TSA, the effects area's start)
        constexpr Pair kHighFirst[] = {{0x19C, &Spu2::Core::irqa}, {0x1A8, &Spu2::Core::tsa}, {0x2E0, &Spu2::Core::fxStart}};
        // the voice masks, low half first (PMON, NON, the four VMIX gates, KON, KOFF, ENDX)
        struct LowFirst
        {
            uint32_t low;
            uint32_t Spu2::Core::*field;
        };
        constexpr LowFirst kLowFirst[] = {{0x180, &Spu2::Core::pmon},  {0x184, &Spu2::Core::non},    {0x188, &Spu2::Core::vmixl},
                                          {0x18C, &Spu2::Core::vmixel}, {0x190, &Spu2::Core::vmixr}, {0x194, &Spu2::Core::vmixer},
                                          {0x1A0, &Spu2::Core::keyOn}, {0x1A4, &Spu2::Core::keyOff}, {0x340, &Spu2::Core::endx}};
    }

    // The data port: the halfword at the transfer address, IRQA tested, the address moved on
    uint16_t Spu2::dataPort(Core &c, const uint16_t *write)
    {
        c.activeTsa = c.tsa;
        for (int i = 0; i < 2; ++i)
            if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa == c.activeTsa)
                irqCall(i);
        uint16_t value = 0;
        if (write)
            memWrite(c.activeTsa, static_cast<int16_t>(*write));
        else
            value = static_cast<uint16_t>(mem(c.activeTsa));
        c.activeTsa = (c.activeTsa + 1u) & kSoundMask;
        c.tsa = c.activeTsa;
        return value;
    }

    uint16_t Spu2::readReg(uint32_t offset, uint64_t cycle)
    {
        const uint32_t o = offset & 0x7FEu;
        if (o < 0x760u) // a core's registers (core 1 at +0x400)
        {
            Core &c = cores_[(o & 0x400u) ? 1 : 0];
            const uint32_t r = o & 0x3FEu;
            if (r == 0x1AC)
                return dataPort(c, nullptr);
            timeUpdate(cycle);
            if (r < 0x180) // a voice's eight: VOLL, VOLR, PITCH, ADSR1, ADSR2, ENVX, VOLXL, VOLXR
            {
                const Voice &v = c.voices[r / 16];
                const uint16_t values[8] = {v.volL.reg, v.volR.reg, v.pitch, v.env.adsr1, v.env.adsr2,
                                            low16(static_cast<uint32_t>(v.env.value)), low16(static_cast<uint32_t>(v.volL.value)),
                                            low16(static_cast<uint32_t>(v.volR.value))};
                return values[(r % 16) / 2];
            }
            if (r >= 0x1C0 && r < 0x2E0) // a voice's addresses: SSA, LSAX, NAX (high half first)
            {
                const Voice &v = c.voices[(r - 0x1C0) / 12];
                const uint32_t addresses[3] = {v.start, v.loopStart, v.next};
                const uint32_t n = ((r - 0x1C0) % 12) / 2;
                return (n & 1) ? low16(addresses[n / 2]) : high16(addresses[n / 2]);
            }
            if (r >= 0x2E4 && r < 0x33C) // the effects' addresses (high half first)
            {
                const uint32_t v = c.fxAddr[(r - 0x2E4) / 4];
                return (r & 2) ? low16(v) : high16(v);
            }
            for (const Pair &p : kHighFirst)
                if (r == p.high || r == p.high + 2)
                    return r == p.high ? high16(c.*p.field) : low16(c.*p.field);
            for (const LowFirst &p : kLowFirst)
                if (r == p.low || r == p.low + 2)
                    return r == p.low ? low16(c.*p.field) : high16(c.*p.field);
            switch (r)
            {
            case 0x198: return c.mmix;
            case 0x19A: return c.attr;
            case 0x1B0: return c.admaCtrl;
            case 0x33C: return high16(c.fxEnd);
            case 0x33E: return low16(c.fxEnd);
            case 0x344: return c.statx;
            default: return raw(o);
            }
        }
        timeUpdate(cycle);
        if (o < 0x7B0) // the cores' volumes (core 1 at +0x28)
        {
            const Core &k = cores_[o >= 0x788 ? 1 : 0];
            const uint32_t x = (o - 0x760u) % 0x28u;
            const auto s = [](int32_t v) { return low16(static_cast<uint32_t>(v)); };
            if (x >= 0x14)
                return static_cast<uint16_t>(k.fxVol[(x - 0x14) / 2]);
            const uint16_t values[10] = {k.masterL.reg, k.masterR.reg, s(k.fxVolL),         s(k.fxVolR),         s(k.extVolL),
                                         s(k.extVolR),  s(k.inpVolL),  s(k.inpVolR),        s(k.masterL.value), s(k.masterR.value)};
            return values[x / 2];
        }
        switch (o) // the S/PDIF block
        {
        case 0x7C0: return spdifOut_;
        case 0x7C2: return spdifInfo_;
        case 0x7C6: return spdifMode_;
        case 0x7C8: return spdifMedia_;
        case 0x7CC: return spdifProtect_;
        default: return raw(o);
        }
    }

    void Spu2::writeReg(uint32_t offset, uint16_t value)
    {
        const uint32_t o = offset & 0x7FEu;
        if (o < 0x760u)
        {
            const int ci = (o & 0x400u) ? 1 : 0;
            writeCoreReg(cores_[static_cast<size_t>(ci)], ci, o & 0x3FEu, o, value);
            return;
        }
        if (o < 0x7B0)
        {
            Core &k = cores_[o >= 0x788 ? 1 : 0];
            const uint32_t x = (o - 0x760u) % 0x28u;
            const int16_t v = static_cast<int16_t>(value);
            switch (x)
            {
            case 0x00: k.masterL.set(value); break;
            case 0x02: k.masterR.set(value); break;
            case 0x04: k.fxVolL = v; break;
            case 0x06: k.fxVolR = v; break;
            case 0x08: k.extVolL = v; break;
            case 0x0A: k.extVolR = v; break;
            case 0x0C: k.inpVolL = v; break;
            case 0x0E: k.inpVolR = v; break;
            case 0x10: case 0x12: break; // the master volumes' current values: read only
            default: k.fxVol[(x - 0x14) / 2] = v; break;
            }
            return;
        }
        uint16_t *spdif = o == 0x7C0 ? &spdifOut_ : o == 0x7C2 ? &spdifInfo_ : o == 0x7C6 ? &spdifMode_
                        : o == 0x7C8 ? &spdifMedia_ : o == 0x7CC ? &spdifProtect_ : nullptr;
        if (!spdif)
        {
            raw(o) = value;
            return;
        }
        *spdif = value;
        // the play mode from the S/PDIF output settings: 24-bit input 8; bypass 2 or 4; else 1 or 0
        if (spdifOut_ & 0x4)
            playMode_ = 8;
        else if (spdifOut_ & 0x100)
            playMode_ = (spdifMode_ & 0x2) ? 2 : 4;
        else
            playMode_ = (spdifOut_ & 0x20) ? 1 : 0;
    }

    void Spu2::writeCoreReg(Core &c, int ci, uint32_t r, uint32_t o, uint16_t value)
    {
        if (r < 0x180)
        {
            Voice &v = c.voices[r / 16];
            switch ((r % 16) / 2)
            {
            case 0: v.volL.set(value); break;
            case 1: v.volR.set(value); break;
            case 2: v.pitch = value; break;
            case 3: v.env.adsr1 = value; break;
            case 4: v.env.adsr2 = value; break;
            case 5: v.env.value = value; break;
            default: break; // VOLXL, VOLXR: read only
            }
            return;
        }
        if (r >= 0x1C0 && r < 0x2E0)
        {
            // SSA, LSAX, NAX: 20-bit halfword addresses, a block's first (NAX: the halfword after the header)
            Voice &v = c.voices[(r - 0x1C0) / 12];
            const uint32_t n = ((r - 0x1C0) % 12) / 2;
            uint32_t &address = n < 2 ? v.start : n < 4 ? v.loopStart : v.next;
            if (n & 1)
                address = (address & 0x0F0000u) | (value & 0xFFF8u);
            else
                address = (static_cast<uint32_t>(value & 0x0F) << 16) | (address & 0xFFF8u);
            if (n >= 4)
                address |= 1u;
            else if (n >= 2)
                v.loopMode = 1;
            return;
        }
        if (r >= 0x2E4 && r < 0x33C)
        {
            uint32_t &x = c.fxAddr[(r - 0x2E4) / 4];
            if (r & 2)
                putLow(x, value);
            else
                putHigh(x, value);
            return;
        }
        // the voices' bit masks: PMON (from voice 1), NON, the four VMIX gates
        const auto perVoice = [&](uint32_t &reg, bool high, auto apply) {
            const uint32_t before = reg;
            if (high)
                putHigh(reg, value);
            else
                putLow(reg, value);
            const int first = high ? 16 : 0, count = high ? 8 : 16;
            for (int b = 0; b < count; ++b)
                apply(first + b, ((value >> b) & 1) != 0, before != reg);
        };
        const auto gate = [&](std::array<int32_t, 24> &g) {
            return [&g](int voice, bool on, bool changed) {
                if (changed)
                    g[static_cast<size_t>(voice)] = on ? -1 : 0;
            };
        };
        switch (r)
        {
        case 0x180: case 0x182:
            perVoice(c.pmon, r == 0x182, [&](int voice, bool on, bool) {
                if (voice != 0)
                    c.voices[static_cast<size_t>(voice)].modulated = on;
            });
            return;
        case 0x184: case 0x186:
            perVoice(c.non, r == 0x186, [&](int voice, bool on, bool) { c.voices[static_cast<size_t>(voice)].noise = on; });
            return;
        case 0x188: case 0x18A: perVoice(c.vmixl, r == 0x18A, gate(c.dryL)); return;
        case 0x18C: case 0x18E: perVoice(c.vmixel, r == 0x18E, gate(c.wetL)); return;
        case 0x190: case 0x192: perVoice(c.vmixr, r == 0x192, gate(c.dryR)); return;
        case 0x194: case 0x196: perVoice(c.vmixer, r == 0x196, gate(c.wetR)); return;
        case 0x198: // MMIX: the sources' gates, bit 0 the external input's wet right ... bit 11 the voices' dry left
        {
            const uint32_t bits = value & (ci == 0 ? 0xFF0u : 0xFFFu);
            int32_t *gates[12] = {&c.extWetR, &c.extWetL, &c.extDryR, &c.extDryL, &c.inpWetR, &c.inpWetL,
                                  &c.inpDryR, &c.inpDryL, &c.sndWetR, &c.sndWetL, &c.sndDryR, &c.sndDryL};
            for (uint32_t b = 0; b < 12; ++b)
                *gates[b] = ((bits >> b) & 1u) ? -1 : 0;
            c.mmix = value;
            return;
        }
        case 0x19A: // ATTR: the DMA mode (4-5), the interrupt (6), the effects (7), the noise clock (8-13)
        {
            const bool irqWas = c.irqEnable;
            const uint8_t dmaWas = c.dmaMode;
            c.dmaMode = static_cast<uint8_t>((value >> 4) & 3);
            c.irqEnable = (value >> 6) & 1;
            c.fxEnable = (value >> 7) & 1;
            c.noiseClock = static_cast<uint8_t>((value >> 8) & 0x3F);
            c.attr = value;
            if (c.dmaMode == 0 && !(c.statx & 0x400))
                c.statx &= static_cast<uint16_t>(~0x80u);
            else if (dmaWas == 0 && c.dmaMode != 0)
                c.statx |= 0x80;
            c.activeTsa = c.tsa;
            if (irqWas && !c.irqEnable) // the interrupt off: its flag cleared
                spdifInfo_ &= static_cast<uint16_t>(~(4u << ci));
            return;
        }
        case 0x19C: putHigh(c.irqa, value); return;
        case 0x19E: putLow(c.irqa, value); return;
        case 0x1A0: putLow(c.keyOn, value); return;
        case 0x1A2: putHigh(c.keyOn, value); return;
        case 0x1A4: putLow(c.keyOff, value); return;
        case 0x1A6: putHigh(c.keyOff, value); return;
        case 0x1A8: putHigh(c.tsa, value); return;
        case 0x1AA: putLow(c.tsa, value); return;
        case 0x1AC: dataPort(c, &value); return;
        case 0x1B0: // ADMAS: the cores' AutoDMA; turned off, its input areas cleared
            if (value == 32767)
            {
                note("ADMAS 32767 (the PS1 mode)", value);
                return;
            }
            c.admaCtrl = value;
            if ((value & 3) == 0 && c.adma)
            {
                c.adma = false;
                c.inputLeft = 0;
                c.dmaCounter = 0;
                c.inputTransferred = 0;
                const uint32_t area = kInputArea + (static_cast<uint32_t>(ci) << 10);
                std::fill(sound_.begin() + area, sound_.begin() + area + 0x400u, 0);
            }
            return;
        case 0x2E0: putHigh(c.fxStart, value); return;
        case 0x2E2: putLow(c.fxStart, value); return;
        case 0x33C: putHigh(c.fxEnd, value); return;
        case 0x33E: return; // the effects area's end: its low half not written
        case 0x340: c.endx &= 0xFF0000u; return; // ENDX: cleared by a write
        case 0x342: c.endx &= 0xFFFFu; return;
        case 0x344: c.statx = value; return;
        default: raw(o) = value; return;
        }
    }

    bool Spu2::read(uint32_t address, uint32_t bytes, uint32_t &value, uint64_t cycle)
    {
        if (address < 0x1f900000u || address >= 0x1f900800u)
            return false;
        const uint32_t o = address - 0x1f900000u;
        value = readReg(o, cycle);
        if (bytes == 4)
            value |= static_cast<uint32_t>(readReg(o + 2u, cycle)) << 16;
        return true;
    }

    bool Spu2::write(uint32_t address, uint32_t bytes, uint32_t value, uint64_t cycle)
    {
        if (address < 0x1f900000u || address >= 0x1f900800u)
            return false;
        const uint32_t o = address - 0x1f900000u;
        timeUpdate(cycle);
        writeReg(o, static_cast<uint16_t>(value));
        if (bytes == 4)
            writeReg(o + 2u, static_cast<uint16_t>(value >> 16));
        return true;
    }
}

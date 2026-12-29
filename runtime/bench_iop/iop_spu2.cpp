// SPDX-License-Identifier: MIT
// The bench's IOP sound processor: see iop_spu2.h. The figures are the hardware's (public notes) as PCSX2 uses them:
// a tick every 768 IOP cycles (48 kHz), 24 IOP cycles a halfword of DMA, 256 halfwords a block, the ADPCM predictors,
// the 4-point Gaussian interpolation (its table built from the published formula), the effects' 39-tap resampling
// filters, computed as PCSX2's AVX2 build does (rounded 16-bit products, saturating sums).
#include "iop_spu2.h"

#include <chrono>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace bozo::bench_iop
{
    namespace
    {
        bool spuLogOn()
        {
            static const bool on = std::getenv("PS2X_BENCH_IOP_SPULOG") != nullptr;
            return on;
        }
    }

    namespace
    {
        constexpr uint32_t kTick = 768, kCyclesPerHalfword = 24;
        constexpr int32_t kPredict[16][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};

        int32_t clampMix(int32_t x) { return std::clamp(x, -0x8000, 0x7FFF); }
        int32_t applyVolume(int32_t data, int32_t volume) { return (volume * data) >> 15; }
        int16_t mulhrs(int16_t a, int16_t b) { return static_cast<int16_t>((static_cast<int32_t>(a) * b + 0x4000) >> 15); }
        int16_t adds(int16_t a, int16_t b) { return static_cast<int16_t>(std::clamp(a + b, -0x8000, 0x7FFF)); }

        const std::array<std::array<int16_t, 4>, 256> &interpolation();
    }

    const std::array<std::array<int16_t, 4>, 256> &Spu2::interpolationTable() { return interpolation(); }

    namespace
    {
        // The interpolation table: the 4-point Gaussian kernel (nocash's notes), 256 phases.
        const std::array<std::array<int16_t, 4>, 256> &interpolation()
        {
            static const auto table = [] {
                std::array<std::array<int16_t, 4>, 256> out{};
                double t[512];
                const double pi = 3.14159265358979323846;
                for (int n = 0; n < 512; ++n)
                {
                    const double k = 0.5 + n;
                    const double s = std::sin(pi * k * 2.048 / 1024);
                    const double tt = (std::cos(pi * k * 2.000 / 1023) - 1) * 0.50;
                    const double u = (std::cos(pi * k * 4.000 / 1023) - 1) * 0.08;
                    t[511 - n] = s * (tt + u + 1.0) / k;
                }
                double sum = 0;
                for (double v : t)
                    sum += v;
                const double scale = 0x7f80 * 128 / sum;
                for (double &v : t)
                    v *= scale;
                for (int phase = 0; phase < 256; ++phase)
                {
                    const double d = (t[phase] + t[phase + 256] + t[511 - phase] + t[255 - phase] - 0x7f80) / 4;
                    out[255 - phase] = {static_cast<int16_t>(std::round(t[phase] - d)), static_cast<int16_t>(std::round(t[phase + 256] - d)),
                                        static_cast<int16_t>(std::round(t[511 - phase] - d)), static_cast<int16_t>(std::round(t[255 - phase] - d))};
                }
                return out;
            }();
            return table;
        }

        // The effects' half-band resampling filter (39 taps; the upsampler's at twice the gain)
        constexpr std::array<int16_t, 48> kDown = {-1, 0, 2, 0, -10, 0, 35, 0, -103, 0, 266, 0, -616, 0, 1332, 0, -2960, 0, 10246, 16384,
                                                   10246, 0, -2960, 0, 1332, 0, -616, 0, 266, 0, -103, 0, 35, 0, -10, 0, 2, 0, -1};
        constexpr std::array<int16_t, 48> kUp = [] {
            std::array<int16_t, 48> u{};
            for (int i = 0; i < 39; ++i)
                u[i] = static_cast<int16_t>(std::clamp(kDown[i] * 2, -0x8000, 0x7FFF));
            return u;
        }();

        // 48 taps in three rows of 16 lanes, summed lane by lane, the halves folded, then pairs, as a 256-bit
        // vector unit does (saturating at each step)
        int16_t filter(const int16_t *s, const std::array<int16_t, 48> &c)
        {
            int16_t acc[16];
            for (int k = 0; k < 16; ++k)
                acc[k] = adds(adds(mulhrs(s[k], c[k]), mulhrs(s[k + 16], c[k + 16])), mulhrs(s[k + 32], c[k + 32]));
            int16_t a[8];
            for (int k = 0; k < 8; ++k)
                a[k] = adds(acc[k], acc[k + 8]);
            const int16_t b0 = adds(a[0], a[1]), b1 = adds(a[2], a[3]), b2 = adds(a[4], a[5]), b3 = adds(a[6], a[7]);
            return adds(adds(b0, b1), adds(b2, b3));
        }
    }

    // ---- volumes and envelopes -------------------------------------------------------------------------------------

    void Spu2::VolumeSlide::set(uint16_t v)
    {
        reg = v;
        if (!(reg & 0x8000u)) // not sliding: the level as written
            value = static_cast<int16_t>(static_cast<uint16_t>(v << 1));
    }

    void Spu2::VolumeSlide::update()
    {
        if (!(reg & 0x8000u))
            return;
        const int stepBits = reg & 3, shift = (reg >> 2) & 31;
        const bool phase = (reg >> 12) & 1, decr = (reg >> 13) & 1, exp = (reg >> 14) & 1;
        int32_t step = 7 - stepBits;
        if (decr)
            step = ~step;
        uint32_t counterInc = 0x8000u >> std::max(0, shift - 11);
        int32_t levelInc = step * (1 << std::max(0, 11 - shift));
        if (exp)
        {
            if (!decr && value > 0x6000)
                counterInc >>= 2;
            if (decr)
                levelInc = static_cast<int16_t>((levelInc * value) >> 15);
        }
        if (stepBits != 3 && shift != 0x1f)
            counterInc = std::max<uint32_t>(1, counterInc);
        counter += counterInc;
        if (!(exp && decr))
            levelInc = phase ? -levelInc : levelInc;
        if (counter >= 0x8000)
        {
            counter = 0;
            if (!decr)
                value = std::clamp<int32_t>(value + levelInc, -0x8000, 0x7FFF);
            else
            {
                int32_t low = phase ? -0x8000 : 0, high = phase ? 0 : 0x7FFF;
                if (exp)
                {
                    low = 0;
                    high = 0x7FFF;
                }
                value = std::clamp<int32_t>(value + levelInc, low, high);
            }
        }
    }

    bool Spu2::Envelope::step()
    {
        const uint32_t r = adsr1 | (static_cast<uint32_t>(adsr2) << 16);
        const uint32_t sustainLevel = r & 15, decayShift = (r >> 4) & 15, attackStep = (r >> 8) & 3,
                       attackShift = (r >> 10) & 31, attackExp = (r >> 15) & 1, releaseShift = (r >> 16) & 31,
                       releaseExp = (r >> 21) & 1, sustainStep = (r >> 22) & 3, sustainShift = (r >> 24) & 31,
                       sustainDecr = (r >> 30) & 1, sustainExp = (r >> 31) & 1;
        bool decr = false, exp = false;
        int shift = 0, stepv = 0;
        int32_t target = 0;
        switch (phase)
        {
        case 1: decr = false; exp = attackExp; shift = static_cast<int>(attackShift); stepv = 7 - static_cast<int>(attackStep); target = 0x7FFF; break;
        case 2: decr = true; exp = true; shift = static_cast<int>(decayShift); stepv = -8; target = static_cast<int32_t>((sustainLevel + 1) << 11); break;
        case 3:
            decr = sustainDecr;
            exp = sustainExp;
            shift = static_cast<int>(sustainShift);
            stepv = 7 - static_cast<int>(sustainStep);
            if (decr)
                stepv = static_cast<int8_t>(~stepv);
            target = 0;
            break;
        default: decr = true; exp = releaseExp; shift = static_cast<int>(releaseShift); stepv = -8; target = 0; break;
        }
        uint32_t counterInc = 0x8000u >> std::max(0, shift - 11);
        int32_t levelInc = stepv * (1 << std::max(0, 11 - shift));
        if (exp)
        {
            if (!decr && value > 0x6000)
                counterInc >>= 2;
            if (decr)
                levelInc = static_cast<int16_t>((levelInc * value) >> 15);
        }
        counterInc = std::max<uint32_t>(1, counterInc);
        counter += counterInc;
        if (counter >= 0x8000)
        {
            counter = 0;
            value = std::clamp<int32_t>(value + levelInc, 0, 0x7FFF);
        }
        if (phase == 3)
            return value != 0;
        if ((!decr && value >= target) || (decr && value <= target))
            ++phase;
        return phase <= 4;
    }

    // ---- the device ------------------------------------------------------------------------------------------------

    Spu2::Spu2(MemoryBus &bus, Dma &dma, std::function<void()> irq) : bus_(bus), dma_(dma), irq_(std::move(irq))
    {
        // the voices locked by the BIOS (a loop block at 0x2800), and its loop left at 0xe870
        for (uint32_t i = 0; i < 8; ++i)
            sound_[0x2800 + i] = sound_[0xe870 + i] = 0x0707;
        for (int c = 0; c < 2; ++c)
        {
            Core &core = cores_[static_cast<size_t>(c)];
            core.dryL.fill(-1);
            core.dryR.fill(-1);
            core.wetL.fill(-1);
            core.wetR.fill(-1);
            if (c == 0)
                core.extWetL = core.extWetR = 0;
            core.mmix = c ? 0xFFC : 0xFF0;
            core.fxStart = c ? 0xFFFF8 : 0xEFFF8;
            core.fxEnd = c ? 0xFFFFF : 0xEFFFF;
        }
    }

    void Spu2::note(const char *what, unsigned value)
    {
        if (log && noted_.insert((static_cast<unsigned>(what[0]) << 20) ^ value).second)
            std::fprintf(log, "[bench-iop] SPU2 %s 0x%x: not modelled\n", what, value);
    }

    void Spu2::irqCall(int c)
    {
        if (!(spdifInfo_ & (4u << c)) && cores_[static_cast<size_t>(c)].irqEnable)
        {
            spdifInfo_ |= static_cast<uint16_t>(4u << c);
            irq_();
        }
    }

    void Spu2::outputWrite(uint32_t a, int16_t v)
    {
        for (int i = 0; i < 2; ++i)
            if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa == a)
                irqCall(i);
        memWrite(a, v);
    }

    // ---- time ------------------------------------------------------------------------------------------------------

    void Spu2::timeUpdate(uint64_t cycle)
    {
        if (cycle < lastClock_)
            return;
        uint64_t d = cycle - lastClock_;
        if (d > static_cast<uint64_t>(kTick) * 4800u)
        {
            d = static_cast<uint64_t>(kTick) * 4800u;
            lastClock_ = cycle - d;
        }
        while (d >= kTick)
        {
            d -= kTick;
            lastClock_ += kTick;
            if (profile)
            {
                const auto t0 = std::chrono::steady_clock::now();
                tick();
                tickSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            }
            else
                tick();
        }
        checkDma(0, cycle);
        checkDma(1, cycle);
    }

    void Spu2::advance(uint64_t cycle)
    {
        for (;;)
        {
            uint64_t next = lastClock_ + kTick;
            for (const Core &c : cores_)
                if (c.dmaCounter > 0)
                    next = std::min(next, c.lastClock + static_cast<uint64_t>(c.dmaCounter));
            if (next > cycle)
                break;
            timeUpdate(next);
        }
    }

    void Spu2::checkDma(int c, uint64_t cycle)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        if (core.dmaCounter <= 0 || cycle <= core.lastClock)
            return;
        const uint32_t amount = static_cast<uint32_t>(std::min<uint64_t>(cycle - core.lastClock, static_cast<uint32_t>(core.dmaCounter)));
        core.dmaCounter -= static_cast<int32_t>(amount);
        core.lastClock = cycle;
        auto &ch = dma_.channel(c ? 7 : 4);
        if (!core.adma)
            ch.madr = (ch.madr + amount / 2u) & 0x00FFFFFFu;
        if (core.dmaCounter > 0)
            return;
        for (int i = 0; i < 2; ++i)
            if (irqDma_[i])
            {
                irqDma_[i] = false;
                irqCall(i);
            }
        const uint16_t bit = static_cast<uint16_t>(1u << c);
        if ((core.admaCtrl & bit) != bit && core.readSize)
        {
            if (core.dmaRead)
                finishDmaRead(c);
            else
                finishDmaWrite(c);
        }
        if (core.dmaCounter <= 0)
        {
            ch.madr = ch.tadr;
            dmaInterrupt(c);
        }
    }

    void Spu2::dmaInterrupt(int c)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        if (core.dmaMode)
            core.statx |= 0x80;
        core.statx &= static_cast<uint16_t>(~0x400u);
        core.tsa = core.activeTsa;
        const int channel = c ? 7 : 4;
        if (dma_.busy(channel))
            dma_.complete(channel);
    }

    // ---- the tick ----------------------------------------------------------------------------------------------------

    void Spu2::startVoices(int c, uint32_t mask)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        core.endx &= ~mask;
        for (int v = 0; v < 24; ++v)
        {
            if (!((mask >> v) & 1u))
                continue;
            Voice &vc = core.voices[static_cast<size_t>(v)];
            if (vc.start & 7u)
                vc.start = (vc.start + 0xFFFF8u) + 0x8u;
            vc.env.attack();
            vc.loopMode = 0;
            vc.sp = 0;
            vc.loopFlags = 0;
            vc.next = vc.start | 1u;
            vc.prev1 = vc.prev2 = 0;
            vc.blockDecoded = false;
            vc.fifoRead = vc.fifoWrite = 0;
            if (log && spuLogOn())
                std::fprintf(log, "[bench-iop] keyon core %d voice %d start 0x%x pitch 0x%x tick %u\n", c, v, vc.start * 2u,
                             vc.pitch, cycles_);
        }
    }

    void Spu2::nextAddress(int c, int v)
    {
        Voice &vc = cores_[static_cast<size_t>(c)].voices[static_cast<size_t>(v)];
        for (int i = 0; i < 2; ++i)
            if (cores_[static_cast<size_t>(i)].irqEnable && vc.next == cores_[static_cast<size_t>(i)].irqa)
                irqCall(i);
        vc.next = (vc.next + 1u) & 0xFFFFFu;
    }

    void Spu2::blockHeader(int c, int v)
    {
        Voice &vc = cores_[static_cast<size_t>(c)].voices[static_cast<size_t>(v)];
        for (int i = 0; i < 2; ++i)
            if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa == (vc.next & 0xFFFF8u))
                irqCall(i);
        vc.loopFlags = static_cast<int8_t>(mem(vc.next & 0xFFFF8u) >> 8);
        if ((vc.loopFlags & 4) && !vc.loopMode)
            vc.loopStart = vc.next & 0xFFFF8u;
    }

    void Spu2::decodeSamples(int c, int v)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        Voice &vc = core.voices[static_cast<size_t>(v)];
        blockHeader(c, v);
        if (static_cast<int32_t>(vc.fifoWrite - vc.fifoRead) > 12)
            return;
        if (vc.env.phase > 0)
        {
            if (!vc.blockDecoded)
            {
                // the block's 28 samples (its header: the shift and the predictor; then 14 bytes, two nibbles each)
                const uint32_t base = vc.next & 0xFFFF8u;
                const int32_t header = mem(base);
                const int shift = (header & 0xF) + 16, id = (header >> 4) & 0xF;
                const int32_t p1 = kPredict[id][0], p2 = kPredict[id][1];
                for (int i = 0; i < 14; ++i)
                {
                    const uint16_t word = static_cast<uint16_t>(mem(base + 1u + static_cast<uint32_t>(i / 2)));
                    const uint8_t byte = static_cast<uint8_t>((i & 1) ? word >> 8 : word);
                    const int32_t lo = static_cast<int32_t>(static_cast<uint32_t>(byte) << 28);
                    int32_t pcm = (lo >> shift) + ((p1 * vc.prev1 + p2 * vc.prev2 + 32) >> 6);
                    pcm = std::clamp(pcm, -0x8000, 0x7FFF);
                    const int32_t hi = static_cast<int32_t>((static_cast<uint32_t>(byte) << 24) & 0xF0000000u);
                    int32_t pcm2 = (hi >> shift) + ((p1 * pcm + p2 * vc.prev1 + 32) >> 6);
                    pcm2 = std::clamp(pcm2, -0x8000, 0x7FFF);
                    vc.block[static_cast<size_t>(2 * i)] = static_cast<int16_t>(pcm);
                    vc.block[static_cast<size_t>(2 * i + 1)] = static_cast<int16_t>(pcm2);
                    vc.prev2 = pcm;
                    vc.prev1 = pcm2;
                }
                vc.blockDecoded = true;
            }
            const int index = static_cast<int>((vc.next % 8u) - 1u) * 4;
            for (int i = 0; i < 4; ++i)
                vc.fifo[(vc.fifoWrite + static_cast<uint32_t>(i)) % 32u] = vc.block[static_cast<size_t>(index + i)];
        }
        vc.fifoWrite += 4;
        nextAddress(c, v);
        if ((vc.next & 7u) == 0)
        {
            if (vc.loopFlags & 1)
            {
                core.endx |= 1u << v;
                vc.next = vc.loopStart;
                if (!(vc.loopFlags & 2))
                {
                    vc.env.value = 0;
                    vc.env.phase = 0;
                }
            }
            nextAddress(c, v);
            vc.blockDecoded = false;
        }
    }

    int32_t Spu2::interpolate(const Voice &vc) const
    {
        const auto &t = interpolation()[static_cast<size_t>((vc.sp & 0x0FF0) >> 4)];
        int32_t out = 0;
        for (uint32_t i = 0; i < 4; ++i)
            out += (t[i] * vc.fifo[(vc.fifoRead + i) % 32u]) >> 15;
        return out;
    }

    void Spu2::updateNoise(Core &c)
    {
        static constexpr uint8_t kAdd[64] = {1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
                                             0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1};
        static constexpr uint16_t kFreq[5] = {0, 84, 140, 180, 210};
        uint32_t level = 0x8000u >> (c.noiseClock >> 2);
        level <<= 16;
        c.noiseCount += 0x10000u;
        c.noiseCount += kFreq[c.noiseClock & 3];
        if ((c.noiseCount & 0xFFFFu) >= kFreq[4])
        {
            c.noiseCount += 0x10000u;
            c.noiseCount -= kFreq[c.noiseClock & 3];
        }
        if (c.noiseCount >= level)
        {
            while (c.noiseCount >= level)
                c.noiseCount -= level;
            c.noiseOut = (c.noiseOut << 1) | kAdd[(c.noiseOut >> 10) & 63];
        }
    }

    void Spu2::mixVoice(int c, int v, int32_t &l, int32_t &r)
    {
        Core &core = cores_[static_cast<size_t>(c)];
        Voice &vc = core.voices[static_cast<size_t>(v)];
        vc.volL.update();
        vc.volR.update();
        decodeSamples(c, v);
        l = r = 0;
        int32_t value = 0;
        if (vc.env.phase > 0)
        {
            value = vc.noise ? static_cast<int16_t>(core.noiseOut) : interpolate(vc);
            if (!vc.env.step())
            {
                vc.env.value = 0;
                vc.env.phase = 0;
            }
            value = applyVolume(value, vc.env.value);
            vc.outX = value;
            l = applyVolume(value, vc.volL.value);
            r = applyVolume(value, vc.volR.value);
        }
        // the pitch (modulated by the voice before when PMON says so), and the samples it consumes
        int32_t pitch;
        if (!vc.modulated || v == 0)
            pitch = vc.pitch;
        else
        {
            const int32_t product = static_cast<int32_t>(static_cast<uint32_t>(vc.pitch) *
                                                         static_cast<uint32_t>(32768 + core.voices[static_cast<size_t>(v - 1)].outX));
            pitch = std::clamp(product >> 15, 0, 0x3fff);
        }
        pitch = std::min(pitch, 0x3FFF);
        vc.sp += pitch;
        vc.fifoRead += static_cast<uint32_t>(vc.sp >> 12);
        vc.sp &= 0xFFF;
        if (v == 1)
            outputWrite((c == 0 ? 0x400u : 0xC00u) + outPos_, static_cast<int16_t>(value));
        else if (v == 3)
            outputWrite((c == 0 ? 0x600u : 0xE00u) + outPos_, static_cast<int16_t>(value));
    }

    uint32_t Spu2::revbIndex(const Core &c, int32_t offset) const
    {
        const uint32_t start = c.fxStart & 0x3FFFFFu, end = (c.fxEnd & 0x3FFFFFu) | 0xFFFFu;
        uint32_t x = ((cycles_ >> 1) + static_cast<uint32_t>(offset)) % ((end - start) + 1u);
        x += start;
        return x & 0xFFFFFu;
    }

    void Spu2::reverb(int ci, int32_t inL, int32_t inR, int32_t &outL, int32_t &outR)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        outL = outR = 0;
        if (c.fxStart >= c.fxEnd)
            return;
        inL = clampMix(inL);
        inR = clampMix(inR);
        c.downBuf[0][c.revbPos] = static_cast<int16_t>(inL);
        c.downBuf[1][c.revbPos] = static_cast<int16_t>(inR);
        c.downBuf[0][c.revbPos | 64] = static_cast<int16_t>(inL);
        c.downBuf[1][c.revbPos | 64] = static_cast<int16_t>(inR);
        const bool right = cycles_ & 1u;
        const auto &a = c.fxAddr;
        // a: APF1_SIZE, APF2_SIZE, SAME_L_DST, SAME_R_DST, COMB1_L, COMB1_R, COMB2_L, COMB2_R, SAME_L_SRC,
        // SAME_R_SRC, DIFF_L_DST, DIFF_R_DST, COMB3_L, COMB3_R, COMB4_L, COMB4_R, DIFF_L_SRC, DIFF_R_SRC, APF1_L_DST,
        // APF1_R_DST, APF2_L_DST, APF2_R_DST
        const auto s = [](uint32_t v) { return static_cast<int32_t>(v); };
        const uint32_t sameSrc = revbIndex(c, s(right ? a[9] : a[8]));
        const uint32_t sameDst = revbIndex(c, s(right ? a[3] : a[2]));
        const uint32_t samePrv = revbIndex(c, s(right ? a[3] - 1u : a[2] - 1u));
        const uint32_t diffSrc = revbIndex(c, s(right ? a[16] : a[17]));
        const uint32_t diffDst = revbIndex(c, s(right ? a[11] : a[10]));
        const uint32_t diffPrv = revbIndex(c, s(right ? a[11] - 1u : a[10] - 1u));
        const uint32_t comb1 = revbIndex(c, s(right ? a[5] : a[4]));
        const uint32_t comb2 = revbIndex(c, s(right ? a[7] : a[6]));
        const uint32_t comb3 = revbIndex(c, s(right ? a[13] : a[12]));
        const uint32_t comb4 = revbIndex(c, s(right ? a[15] : a[14]));
        const uint32_t apf1Src = revbIndex(c, s(right ? a[19] - a[0] : a[18] - a[0]));
        const uint32_t apf1Dst = revbIndex(c, s(right ? a[19] : a[18]));
        const uint32_t apf2Src = revbIndex(c, s(right ? a[21] - a[1] : a[20] - a[1]));
        const uint32_t apf2Dst = revbIndex(c, s(right ? a[21] : a[20]));
        for (int i = 0; i < 2; ++i)
        {
            const Core &o = cores_[static_cast<size_t>(i)];
            if (c.fxEnable && o.irqEnable && o.irqa >= c.fxStart && o.irqa <= c.fxEnd)
                for (uint32_t x : {sameSrc, diffSrc, sameDst, diffDst, samePrv, diffPrv, comb1, comb2, comb3, comb4, apf1Dst,
                                   apf1Src, apf2Dst, apf2Src})
                    if (o.irqa == x)
                    {
                        irqCall(i);
                        break;
                    }
        }
        const auto mul = [](int32_t x, int32_t y) { return (x * y) >> 15; };
        // fxVol: IIR_VOL, COMB1, COMB2, COMB3, COMB4, WALL, APF1, APF2, IN_COEF_L, IN_COEF_R
        const auto &fv = c.fxVol;
        const int32_t in = mul(right ? fv[9] : fv[8],
                               filter(&c.downBuf[right ? 1 : 0][(c.revbPos - 39u) & 63u], kDown));
        const int32_t same = mul(fv[0], in + mul(fv[5], mem(sameSrc)) - mem(samePrv)) + mem(samePrv);
        const int32_t diff = mul(fv[0], in + mul(fv[5], mem(diffSrc)) - mem(diffPrv)) + mem(diffPrv);
        int32_t out = mul(fv[1], mem(comb1)) + mul(fv[2], mem(comb2)) + mul(fv[3], mem(comb3)) + mul(fv[4], mem(comb4));
        const int32_t apf1 = out - mul(fv[6], mem(apf1Src));
        out = mem(apf1Src) + mul(fv[6], apf1);
        const int32_t apf2 = out - mul(fv[7], mem(apf2Src));
        out = mem(apf2Src) + mul(fv[7], apf2);
        if (c.fxEnable)
        {
            memWrite(sameDst, static_cast<int16_t>(clampMix(same)));
            memWrite(diffDst, static_cast<int16_t>(clampMix(diff)));
            memWrite(apf1Dst, static_cast<int16_t>(clampMix(apf1)));
            memWrite(apf2Dst, static_cast<int16_t>(clampMix(apf2)));
        }
        out = clampMix(out);
        c.upBuf[right ? 1 : 0][c.revbPos] = static_cast<int16_t>(out);
        c.upBuf[right ? 0 : 1][c.revbPos] = 0;
        c.upBuf[right ? 1 : 0][c.revbPos | 64] = static_cast<int16_t>(out);
        c.upBuf[right ? 0 : 1][c.revbPos | 64] = 0;
        c.revbPos = (c.revbPos + 1u) & 63u;
        const uint32_t i = (c.revbPos - 39u) & 63u;
        outL = filter(&c.upBuf[0][i], kUp);
        outR = filter(&c.upBuf[1][i], kUp);
    }

    void Spu2::admaReadBuffer(int ci)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        uint32_t spos = c.inputPos & 0x100u;
        bool leftBuffer = !(c.inputPos & 0x80u);
        if (c.inputPos == 0xFFFF)
            return;
        c.admaCtrl &= 0x3;
        int size = static_cast<int>(std::min<uint32_t>(c.inputLeft, 0x200u));
        if (!leftBuffer)
            size = std::min(size, 0x100);
        while (size > 0)
        {
            spos = leftBuffer ? (spos & ~0x200u) : (spos | 0x200u);
            for (uint32_t i = 0; i < 0x100; ++i)
                sound_[(0x2000u + (static_cast<uint32_t>(ci) << 10) + spos + i) & 0xFFFFFu] =
                    bus_.read16((c.dmaPtr + 2u * (c.inputProgress + i)) & 0x1FFFFFu);
            c.inputTransferred += 0x200;
            c.inputLeft -= 0x100;
            c.inputProgress += 0x100;
            leftBuffer = !leftBuffer;
            size -= 0x100;
            c.inputPos += 0x80;
        }
        if (!(c.inputPos & 0x80u))
            c.inputPos = 0xFFFF;
    }

    void Spu2::readInput(int ci, int32_t &l, int32_t &r)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        l = r = 0;
        uint32_t index = outPos_;
        for (int i = 0; i < 2; ++i)
            if (cores_[static_cast<size_t>(i)].irqEnable &&
                (0x2000u + (static_cast<uint32_t>(ci) << 10) + index) == (cores_[static_cast<size_t>(i)].irqa & 0xFFFFFDFFu))
                irqCall(i);
        if (ci == 1 || !(playMode_ & 2))
        {
            l = mem(0x2000u + (static_cast<uint32_t>(ci) << 10) + index);
            r = mem(0x2200u + (static_cast<uint32_t>(ci) << 10) + index);
        }
        auto &ch = dma_.channel(ci ? 7 : 4);
        if (c.inputTransferred)
        {
            const uint32_t amount = std::min<uint32_t>(c.inputTransferred, 0x180);
            c.inputTransferred -= amount;
            ch.madr = (ch.madr + amount) & 0x00FFFFFFu;
            if (!c.inputTransferred && !c.inputLeft)
                dmaInterrupt(ci);
        }
        if (playMode_ == 2 && ci == 0)
            index = (index * 2) & 0x1FF;
        if (index == 0x100 || index == 0x0 || index == 0x80 || index == 0x180)
        {
            if (index == 0x100)
                c.inputPos = 0;
            else if (index == 0)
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
    }

    void Spu2::mixCore(int ci, int32_t dryL, int32_t dryR, int32_t wetL, int32_t wetR, int32_t inL, int32_t inR,
                       int32_t extL, int32_t extR, int32_t &outL, int32_t &outR)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        c.masterL.update();
        c.masterR.update();
        updateNoise(c);
        dryL = clampMix(dryL);
        dryR = clampMix(dryR);
        wetL = clampMix(wetL);
        wetR = clampMix(wetR);
        outputWrite((ci == 0 ? 0x1000u : 0x1800u) + outPos_, static_cast<int16_t>(dryL));
        outputWrite((ci == 0 ? 0x1200u : 0x1A00u) + outPos_, static_cast<int16_t>(dryR));
        outputWrite((ci == 0 ? 0x1400u : 0x1C00u) + outPos_, static_cast<int16_t>(wetL));
        outputWrite((ci == 0 ? 0x1600u : 0x1E00u) + outPos_, static_cast<int16_t>(wetR));
        const int32_t tdL = (inL & c.inpDryL) + (dryL & c.sndDryL) + (extL & c.extDryL);
        const int32_t tdR = (inR & c.inpDryR) + (dryR & c.sndDryR) + (extR & c.extDryR);
        const int32_t twL = (inL & c.inpWetL) + (wetL & c.sndWetL) + (extL & c.extWetL);
        const int32_t twR = (inR & c.inpWetR) + (wetR & c.sndWetR) + (extR & c.extWetR);
        int32_t rvL, rvR;
        reverb(ci, twL, twR, rvL, rvR);
        outL = tdL + applyVolume(rvL, c.fxVolL);
        outR = tdR + applyVolume(rvR, c.fxVolR);
    }

    void Spu2::tick()
    {
        ++cycles_;
        for (int c = 0; c < 2; ++c)
        {
            Core &core = cores_[static_cast<size_t>(c)];
            if (core.keyOff)
            {
                for (int v = 0; v < 24; ++v)
                    if ((core.keyOff >> v) & 1u)
                    {
                        core.voices[static_cast<size_t>(v)].env.release();
                        if (log && spuLogOn())
                            std::fprintf(log, "[bench-iop] keyoff core %d voice %d tick %u\n", c, v, cycles_);
                    }
                core.keyOff = 0;
            }
            if (core.keyOn)
            {
                startVoices(c, core.keyOn);
                core.keyOn = 0;
            }
        }
        int32_t in0L, in0R, in1L = 0, in1R = 0;
        readInput(0, in0L, in0R);
        in0L = applyVolume(in0L, cores_[0].inpVolL);
        in0R = applyVolume(in0R, cores_[0].inpVolR);
        if (!(playMode_ & 8))
        {
            readInput(1, in1L, in1R);
            in1L = applyVolume(in1L, cores_[1].inpVolL);
            in1R = applyVolume(in1R, cores_[1].inpVolR);
        }
        int32_t mix[2][4] = {};
        for (int c = 0; c < 2; ++c)
        {
            Core &core = cores_[static_cast<size_t>(c)];
            for (int v = 0; v < 24; ++v)
            {
                int32_t l, r;
                mixVoice(c, v, l, r);
                mix[c][0] += l & core.dryL[static_cast<size_t>(v)];
                mix[c][1] += r & core.dryR[static_cast<size_t>(v)];
                mix[c][2] += l & core.wetL[static_cast<size_t>(v)];
                mix[c][3] += r & core.wetR[static_cast<size_t>(v)];
            }
        }
        int32_t extL, extR;
        mixCore(0, mix[0][0], mix[0][1], mix[0][2], mix[0][3], in0L, in0R, 0, 0, extL, extR);
        if (playMode_ & 4)
            extL = extR = 0;
        else
        {
            extL = applyVolume(clampMix(extL), cores_[0].masterL.value);
            extR = applyVolume(clampMix(extR), cores_[0].masterR.value);
        }
        outputWrite(0x800u + outPos_, static_cast<int16_t>(extL));
        outputWrite(0xA00u + outPos_, static_cast<int16_t>(extR));
        extL = applyVolume(extL, cores_[1].extVolL);
        extR = applyVolume(extR, cores_[1].extVolR);
        int32_t outL, outR;
        mixCore(1, mix[1][0], mix[1][1], mix[1][2], mix[1][3], in1L, in1R, extL, extR, outL, outR);
        if (playMode_ & 8)
            note("the 24-bit PCM input (S/PDIF out bit 2)", 8);
        outPos_ = (outPos_ + 1u) & 0x1FFu;
    }

    // ---- DMA ---------------------------------------------------------------------------------------------------------

    void Spu2::finishDmaWrite(int ci)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        c.dmaCounter = static_cast<int32_t>(c.readSize);
        uint32_t end1 = c.activeTsa + std::min<uint32_t>(c.readSize, 0x100u + static_cast<uint32_t>(std::abs(c.dmaCounter / static_cast<int32_t>(kCyclesPerHalfword)))),
                 end2 = 0;
        if (end1 > 0x100000u)
        {
            end2 = end1 - 0x100000u;
            end1 = 0x100000u;
        }
        const auto copy = [&](uint32_t to, uint32_t count) {
            for (uint32_t i = 0; i < count; ++i)
                sound_[(to + i) & 0xFFFFFu] = bus_.read16((c.dmaPtr + 2u * i) & 0x1FFFFFu);
        };
        copy(c.activeTsa, end1 - c.activeTsa);
        uint32_t tda;
        if (end2 > 0)
        {
            const uint32_t start = c.activeTsa;
            tda = end1;
            c.dmaPtr += 2u * (tda - c.activeTsa);
            c.readSize -= tda - c.activeTsa;
            c.activeTsa = 0;
            copy(0, end2);
            tda = end2 & 0xFFFFFu;
            for (int i = 0; i < 2; ++i)
                if (cores_[static_cast<size_t>(i)].irqEnable && (cores_[static_cast<size_t>(i)].irqa > start || cores_[static_cast<size_t>(i)].irqa < tda))
                    irqDma_[i] = true;
        }
        else
        {
            tda = end1;
            for (int i = 0; i < 2; ++i)
                if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa > c.activeTsa && cores_[static_cast<size_t>(i)].irqa < tda)
                    irqDma_[i] = true;
        }
        c.dmaPtr += 2u * (tda - c.activeTsa);
        c.readSize -= tda - c.activeTsa;
        c.dmaCounter = (c.dmaCounter - static_cast<int32_t>(c.readSize)) * static_cast<int32_t>(kCyclesPerHalfword);
        c.activeTsa = tda & 0xFFFFFu;
        c.tsa = c.activeTsa;
    }

    void Spu2::finishDmaRead(int ci)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        uint32_t end1 = c.activeTsa + std::min<uint32_t>(c.readSize, 0x100u + static_cast<uint32_t>(std::abs(c.dmaCounter / static_cast<int32_t>(kCyclesPerHalfword)))),
                 end2 = 0;
        if (end1 > 0x100000u)
        {
            end2 = end1 - 0x100000u;
            end1 = 0x100000u;
        }
        const auto copy = [&](uint32_t from, uint32_t count) {
            for (uint32_t i = 0; i < count; ++i)
                bus_.write16((c.dmaReadPtr + 2u * i) & 0x1FFFFFu, sound_[(from + i) & 0xFFFFFu]);
        };
        copy(c.activeTsa, end1 - c.activeTsa);
        uint32_t tda;
        if (end2 > 0)
        {
            const uint32_t start = c.activeTsa;
            tda = end1;
            c.dmaReadPtr += 2u * (tda - c.activeTsa);
            c.readSize -= tda - c.activeTsa;
            c.activeTsa = 0;
            copy(0, end2);
            tda = end2 & 0xFFFFFu;
            for (int i = 0; i < 2; ++i)
                if (cores_[static_cast<size_t>(i)].irqEnable && (cores_[static_cast<size_t>(i)].irqa > start || cores_[static_cast<size_t>(i)].irqa < tda))
                    irqDma_[i] = true;
        }
        else
        {
            tda = end1;
            for (int i = 0; i < 2; ++i)
                if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa > c.activeTsa && cores_[static_cast<size_t>(i)].irqa < tda)
                    irqDma_[i] = true;
        }
        c.dmaReadPtr += 2u * (tda - c.activeTsa);
        c.readSize -= tda - c.activeTsa;
        c.dmaCounter = static_cast<int32_t>(c.readSize ? std::min<uint32_t>(c.readSize, 0x100u) * kCyclesPerHalfword : kCyclesPerHalfword);
        c.activeTsa = tda & 0xFFFFFu;
        c.tsa = c.activeTsa;
    }

    void Spu2::dmaWrite(int ci, uint32_t madr, uint32_t size, uint64_t cycle)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        auto &ch = dma_.channel(ci ? 7 : 4);
        c.dmaPtr = madr;
        if (size < 2)
        {
            c.statx &= static_cast<uint16_t>(~0x80u);
            c.dmaCounter = static_cast<int32_t>(kCyclesPerHalfword);
            c.lastClock = cycle;
            return;
        }
        c.activeTsa = c.tsa & 0xFFFFFu;
        if ((c.admaCtrl & (ci + 1)) == (ci + 1))
        {
            // AutoDMA: the streamed input, taken a half-buffer at a time as the cores play it
            if (log && spuLogOn())
                std::fprintf(log, "[bench-iop] adma core %d bytes %u iop %llu\n", ci, size * 2u, static_cast<unsigned long long>(cycle));
            if (admaStarted)
                admaStarted(ci, cycle);
            c.inputProgress = 0;
            ch.tadr = (madr + size * 2u) & 0x00FFFFFFu;
            if ((c.admaCtrl & (ci + 1)) == 0)
            {
                c.activeTsa = 0x2000u + (static_cast<uint32_t>(ci) << 10);
                c.dmaCounter = static_cast<int32_t>(size * kCyclesPerHalfword);
                c.lastClock = cycle;
            }
            else if (size >= 256)
            {
                c.inputLeft = size;
                if (c.inputPos != 0xFFFF)
                    admaReadBuffer(ci);
                c.adma = true;
            }
            else
            {
                c.inputLeft = 0;
                c.dmaCounter = static_cast<int32_t>(size * kCyclesPerHalfword);
                c.lastClock = cycle;
            }
        }
        else
        {
            c.readSize = size;
            c.dmaRead = false;
            c.dmaCounter = 0;
            c.lastClock = cycle;
            c.statx &= static_cast<uint16_t>(~0x80u);
            c.statx |= 0x400;
            ch.tadr = (madr + size * 2u) & 0x00FFFFFFu;
            finishDmaWrite(ci);
            c.statx &= static_cast<uint16_t>(~0x80u);
            c.statx |= 0x400;
        }
    }

    void Spu2::dmaReadStart(int ci, uint32_t madr, uint32_t size, uint64_t cycle)
    {
        Core &c = cores_[static_cast<size_t>(ci)];
        c.dmaReadPtr = madr;
        c.activeTsa = c.tsa & 0xFFFFFu;
        c.readSize = size;
        c.dmaRead = true;
        c.lastClock = cycle;
        c.dmaCounter = static_cast<int32_t>(std::min<uint32_t>(size, 0x100u) * kCyclesPerHalfword);
        c.statx &= static_cast<uint16_t>(~0x80u);
        c.statx |= 0x400;
        dma_.channel(ci ? 7 : 4).tadr = (madr + size * 2u) & 0x00FFFFFFu;
    }

    void Spu2::dmaStarted(int channel, uint64_t cycle)
    {
        timeUpdate(cycle);
        const auto &ch = dma_.channel(channel);
        const int core = channel == 7 ? 1 : 0;
        const uint32_t halfwords = (ch.bcr >> 16) * (ch.bcr & 0xFFFFu) * 2u;
        if (log && spuLogOn())
        {
            static uint64_t started = 0;
            if (++started <= 40 || started % 2000 == 0)
                std::fprintf(log, "[bench-iop] spu dma #%llu ch%d chcr 0x%08x bcr 0x%08x madr 0x%06x admas 0x%x tsa 0x%x iop %llu\n",
                             static_cast<unsigned long long>(started), channel, ch.chcr, ch.bcr, ch.madr,
                             cores_[static_cast<size_t>(core)].admaCtrl, cores_[static_cast<size_t>(core)].tsa,
                             static_cast<unsigned long long>(cycle));
        }
        switch (ch.chcr)
        {
        case 0x01000201: dmaWrite(core, ch.madr, halfwords, cycle); break;
        case 0x01000200: dmaReadStart(core, ch.madr, halfwords, cycle); break;
        default: note("DMA started with this CHCR", ch.chcr); break;
        }
    }

    // ---- registers ---------------------------------------------------------------------------------------------------

    uint16_t Spu2::readReg(uint32_t offset, uint64_t cycle)
    {
        const uint32_t o = offset & 0x7FEu;
        const bool coreArea = o < 0x760u;
        const int ci = coreArea && (o & 0x400u) ? 1 : 0;
        Core &c = cores_[static_cast<size_t>(ci)];
        const uint32_t r = coreArea ? (o & 0x3FEu) : o;
        if (coreArea && r == 0x1AC)
        {
            // the data port: the transfer address's halfword (IRQA tested), the address moved on
            c.activeTsa = c.tsa;
            for (int i = 0; i < 2; ++i)
                if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa == c.activeTsa)
                    irqCall(i);
            const uint16_t v = static_cast<uint16_t>(mem(c.activeTsa));
            c.activeTsa = (c.activeTsa + 1u) & 0xFFFFFu;
            c.tsa = c.activeTsa;
            return v;
        }
        timeUpdate(cycle);
        const auto lo = [](uint32_t v) { return static_cast<uint16_t>(v); };
        const auto hi = [](uint32_t v) { return static_cast<uint16_t>(v >> 16); };
        if (coreArea)
        {
            if (r < 0x180)
            {
                const Voice &v = c.voices[r / 16];
                switch ((r % 16) / 2)
                {
                case 0: return v.volL.reg;
                case 1: return v.volR.reg;
                case 2: return v.pitch;
                case 3: return v.env.adsr1;
                case 4: return v.env.adsr2;
                case 5: return lo(static_cast<uint32_t>(v.env.value));
                case 6: return lo(static_cast<uint32_t>(v.volL.value));
                default: return lo(static_cast<uint32_t>(v.volR.value));
                }
            }
            if (r >= 0x1C0 && r < 0x2E0)
            {
                const Voice &v = c.voices[(r - 0x1C0) / 12];
                switch (((r - 0x1C0) % 12) / 2)
                {
                case 0: return hi(v.start);
                case 1: return lo(v.start);
                case 2: return hi(v.loopStart);
                case 3: return lo(v.loopStart);
                case 4: return hi(v.next);
                default: return lo(v.next);
                }
            }
            if (r >= 0x2E4 && r < 0x33C)
            {
                const uint32_t v = c.fxAddr[(r - 0x2E4) / 4];
                return (r & 2) ? lo(v) : hi(v);
            }
            switch (r)
            {
            case 0x180: return lo(c.pmon);
            case 0x182: return hi(c.pmon);
            case 0x184: return lo(c.non);
            case 0x186: return hi(c.non);
            case 0x188: return lo(c.vmixl);
            case 0x18A: return hi(c.vmixl);
            case 0x18C: return lo(c.vmixel);
            case 0x18E: return hi(c.vmixel);
            case 0x190: return lo(c.vmixr);
            case 0x192: return hi(c.vmixr);
            case 0x194: return lo(c.vmixer);
            case 0x196: return hi(c.vmixer);
            case 0x198: return c.mmix;
            case 0x19A: return c.attr;
            case 0x19C: return hi(c.irqa);
            case 0x19E: return lo(c.irqa);
            case 0x1A0: return lo(c.keyOn);
            case 0x1A2: return hi(c.keyOn);
            case 0x1A4: return lo(c.keyOff);
            case 0x1A6: return hi(c.keyOff);
            case 0x1A8: return hi(c.tsa);
            case 0x1AA: return lo(c.tsa);
            case 0x1B0: return c.admaCtrl;
            case 0x2E0: return hi(c.fxStart);
            case 0x2E2: return lo(c.fxStart);
            case 0x33C: return hi(c.fxEnd);
            case 0x33E: return lo(c.fxEnd);
            case 0x340: return lo(c.endx);
            case 0x342: return hi(c.endx);
            case 0x344: return c.statx;
            default: return raw(o);
            }
        }
        if (o < 0x7B0)
        {
            const int cc = o >= 0x788 ? 1 : 0;
            const Core &k = cores_[static_cast<size_t>(cc)];
            const uint32_t x = o - 0x760u - 0x28u * static_cast<uint32_t>(cc);
            switch (x)
            {
            case 0x00: return k.masterL.reg;
            case 0x02: return k.masterR.reg;
            case 0x04: return lo(static_cast<uint32_t>(k.fxVolL));
            case 0x06: return lo(static_cast<uint32_t>(k.fxVolR));
            case 0x08: return lo(static_cast<uint32_t>(k.extVolL));
            case 0x0A: return lo(static_cast<uint32_t>(k.extVolR));
            case 0x0C: return lo(static_cast<uint32_t>(k.inpVolL));
            case 0x0E: return lo(static_cast<uint32_t>(k.inpVolR));
            case 0x10: return lo(static_cast<uint32_t>(k.masterL.value));
            case 0x12: return lo(static_cast<uint32_t>(k.masterR.value));
            default: return static_cast<uint16_t>(k.fxVol[(x - 0x14) / 2]);
            }
        }
        switch (o)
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
        const bool coreArea = o < 0x760u;
        const int ci = coreArea && (o & 0x400u) ? 1 : 0;
        Core &c = cores_[static_cast<size_t>(ci)];
        const uint32_t r = coreArea ? (o & 0x3FEu) : o;
        const auto setLo = [](uint32_t &x, uint16_t v) { x = (x & 0xFFFF0000u) | v; };
        const auto setHi = [](uint32_t &x, uint16_t v) { x = (x & 0x0000FFFFu) | (static_cast<uint32_t>(v) << 16); };
        if (coreArea)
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
                default: break;
                }
                return;
            }
            if (r >= 0x1C0 && r < 0x2E0)
            {
                Voice &v = c.voices[(r - 0x1C0) / 12];
                switch (((r - 0x1C0) % 12) / 2)
                {
                case 0: v.start = (static_cast<uint32_t>(value & 0x0F) << 16) | (v.start & 0xFFF8u); break;
                case 1: v.start = (v.start & 0x0F0000u) | (value & 0xFFF8u); break;
                case 2:
                    v.loopMode = 1;
                    v.loopStart = (static_cast<uint32_t>(value & 0x0F) << 16) | (v.loopStart & 0xFFF8u);
                    break;
                case 3:
                    v.loopMode = 1;
                    v.loopStart = (v.loopStart & 0x0F0000u) | (value & 0xFFF8u);
                    break;
                case 4: v.next = (static_cast<uint32_t>(value & 0x0F) << 16) | (v.next & 0xFFF8u) | 1u; break;
                default: v.next = (v.next & 0x0F0000u) | (value & 0xFFF8u) | 1u; break;
                }
                return;
            }
            if (r >= 0x2E4 && r < 0x33C)
            {
                uint32_t &x = c.fxAddr[(r - 0x2E4) / 4];
                if (r & 2)
                    setLo(x, value);
                else
                    setHi(x, value);
                return;
            }
            const auto gates = [&](uint32_t &reg, std::array<int32_t, 24> &gate, bool high) {
                const uint32_t before = reg;
                if (high)
                    setHi(reg, value);
                else
                    setLo(reg, value);
                if (before == reg)
                    return;
                const int first = high ? 16 : 0, last = high ? 24 : 16;
                for (int v = first, bit = 1; v < last; ++v, bit <<= 1)
                    gate[static_cast<size_t>(v)] = (value & bit) ? -1 : 0;
            };
            switch (r)
            {
            case 0x180:
                for (int v = 1; v < 16; ++v)
                    c.voices[static_cast<size_t>(v)].modulated = (value >> v) & 1;
                setLo(c.pmon, value);
                return;
            case 0x182:
                for (int v = 0; v < 8; ++v)
                    c.voices[static_cast<size_t>(v + 16)].modulated = (value >> v) & 1;
                setHi(c.pmon, value);
                return;
            case 0x184:
                for (int v = 0; v < 16; ++v)
                    c.voices[static_cast<size_t>(v)].noise = (value >> v) & 1;
                setLo(c.non, value);
                return;
            case 0x186:
                for (int v = 0; v < 8; ++v)
                    c.voices[static_cast<size_t>(v + 16)].noise = (value >> v) & 1;
                setHi(c.non, value);
                return;
            case 0x188: gates(c.vmixl, c.dryL, false); return;
            case 0x18A: gates(c.vmixl, c.dryL, true); return;
            case 0x18C: gates(c.vmixel, c.wetL, false); return;
            case 0x18E: gates(c.vmixel, c.wetL, true); return;
            case 0x190: gates(c.vmixr, c.dryR, false); return;
            case 0x192: gates(c.vmixr, c.dryR, true); return;
            case 0x194: gates(c.vmixer, c.wetR, false); return;
            case 0x196: gates(c.vmixer, c.wetR, true); return;
            case 0x198:
            {
                const uint32_t vx = value & (ci == 0 ? 0xFF0u : 0xFFFu);
                const auto g = [&](uint32_t bit) { return (vx & bit) ? -1 : 0; };
                c.extWetR = g(0x001);
                c.extWetL = g(0x002);
                c.extDryR = g(0x004);
                c.extDryL = g(0x008);
                c.inpWetR = g(0x010);
                c.inpWetL = g(0x020);
                c.inpDryR = g(0x040);
                c.inpDryL = g(0x080);
                c.sndWetR = g(0x100);
                c.sndWetL = g(0x200);
                c.sndDryR = g(0x400);
                c.sndDryL = g(0x800);
                c.mmix = value;
                return;
            }
            case 0x19A: // ATTR
            {
                const bool irqBefore = c.irqEnable;
                const uint8_t dmaBefore = c.dmaMode;
                c.dmaMode = (value >> 4) & 3;
                c.irqEnable = (value >> 6) & 1;
                c.fxEnable = (value >> 7) & 1;
                c.noiseClock = (value >> 8) & 0x3F;
                c.attr = value;
                if (!c.dmaMode && !(c.statx & 0x400))
                    c.statx &= static_cast<uint16_t>(~0x80u);
                else if (!dmaBefore && c.dmaMode)
                    c.statx |= 0x80;
                c.activeTsa = c.tsa;
                if (c.irqEnable != irqBefore && !c.irqEnable)
                    spdifInfo_ &= static_cast<uint16_t>(~(4u << ci));
                return;
            }
            case 0x19C: setHi(c.irqa, value); return;
            case 0x19E: setLo(c.irqa, value); return;
            case 0x1A0: setLo(c.keyOn, value); return;
            case 0x1A2: setHi(c.keyOn, value); return;
            case 0x1A4: setLo(c.keyOff, value); return;
            case 0x1A6: setHi(c.keyOff, value); return;
            case 0x1A8: setHi(c.tsa, value); return;
            case 0x1AA: setLo(c.tsa, value); return;
            case 0x1AC: // the data port
                c.activeTsa = c.tsa;
                for (int i = 0; i < 2; ++i)
                    if (cores_[static_cast<size_t>(i)].irqEnable && cores_[static_cast<size_t>(i)].irqa == c.activeTsa)
                        irqCall(i);
                memWrite(c.activeTsa, static_cast<int16_t>(value));
                c.activeTsa = (c.activeTsa + 1u) & 0xFFFFFu;
                c.tsa = c.activeTsa;
                return;
            case 0x1B0: // ADMAS
                if (value == 32767)
                {
                    note("ADMAS 32767 (the PS1 mode)", value);
                    return;
                }
                c.admaCtrl = value;
                if (!(value & 3) && c.adma)
                {
                    c.adma = false;
                    c.inputLeft = 0;
                    c.dmaCounter = 0;
                    c.inputTransferred = 0;
                    for (uint32_t i = 0; i < 0x200; ++i)
                    {
                        sound_[0x2000u + (static_cast<uint32_t>(ci) << 10) + i] = 0;
                        sound_[0x2200u + (static_cast<uint32_t>(ci) << 10) + i] = 0;
                    }
                }
                return;
            case 0x2E0: setHi(c.fxStart, value); return;
            case 0x2E2: setLo(c.fxStart, value); return;
            case 0x33C: setHi(c.fxEnd, value); return;
            case 0x33E: return; // not written (PCSX2's table: nothing there)
            case 0x340: c.endx &= 0xFF0000u; return;
            case 0x342: c.endx &= 0xFFFFu; return;
            case 0x344: c.statx = value; return;
            default: raw(o) = value; return;
            }
        }
        if (o < 0x7B0)
        {
            const int cc = o >= 0x788 ? 1 : 0;
            Core &k = cores_[static_cast<size_t>(cc)];
            const uint32_t x = o - 0x760u - 0x28u * static_cast<uint32_t>(cc);
            switch (x)
            {
            case 0x00: k.masterL.set(value); return;
            case 0x02: k.masterR.set(value); return;
            case 0x04: k.fxVolL = static_cast<int16_t>(value); return;
            case 0x06: k.fxVolR = static_cast<int16_t>(value); return;
            case 0x08: k.extVolL = static_cast<int16_t>(value); return;
            case 0x0A: k.extVolR = static_cast<int16_t>(value); return;
            case 0x0C: k.inpVolL = static_cast<int16_t>(value); return;
            case 0x0E: k.inpVolR = static_cast<int16_t>(value); return;
            case 0x10: case 0x12: return; // the current master volumes: read only
            default: k.fxVol[(x - 0x14) / 2] = static_cast<int16_t>(value); return;
            }
        }
        switch (o)
        {
        case 0x7C0: spdifOut_ = value; break;
        case 0x7C2: spdifInfo_ = value; break;
        case 0x7C6: spdifMode_ = value; break;
        case 0x7C8: spdifMedia_ = value; break;
        case 0x7CC: spdifProtect_ = value; break;
        default: raw(o) = value; return;
        }
        // the play mode from the S/PDIF output settings
        if (spdifOut_ & 0x4)
            playMode_ = 8;
        else if (spdifOut_ & 0x100)
            playMode_ = (spdifMode_ & 0x2) ? 2 : 4;
        else
            playMode_ = (spdifOut_ & 0x20) ? 1 : 0;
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

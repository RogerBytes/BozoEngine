// SPDX-License-Identifier: MIT
// The bench's IOP sound processor (bench-only): the SPU2's two cores, from the public notes on the PlayStation sound
// processors and the PS2's register map; PCSX2's source (pcsx2/SPU2) read as documentation for its behaviour and
// timing, no passage of it copied (iop_spu2.cpp):
//   - the registers at 0x1f900000-0x1f9007ff (each core's 24 voices, its mixing, its effects area, its transfer
//     registers; then the master and effect volumes, the S/PDIF block) and the 2 MB of sound memory;
//   - the 48 kHz tick (768 IOP cycles): keys on and off, each voice's ADPCM blocks decoded and their loop flags
//     followed (ENDX), its pitch, its envelope (ADSR), its interpolated sample and volume, the cores' mixes, the
//     effects (reverb) with their work area, the cores' outputs written to sound memory, the input areas the
//     AutoDMA fills;
//   - the interrupt (the IOP's line 9) when the address in IRQA is touched by a voice, a transfer, the effects, an
//     output or an input area;
//   - DMA channels 4 and 7 (to and from sound memory, 24 IOP cycles a halfword, a block of 256 at a time) and the
//     AutoDMA (the streamed sound of films), with their channels' completion.
// The sound itself is computed (the cores' output into sound memory, as the console does) but not played.
#pragma once
#include "iop_bus.h"
#include "iop_dma.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <set>
#include <vector>

namespace bozo::state
{
    class Archive;
}

namespace bozo::bench_iop
{
    class Spu2
    {
      public:
        // (bench) its state, both ways (iop_state.cpp)
        void serialize(state::Archive &a);
        // `irq` raises the IOP's SPU line (I_STAT bit 9).
        Spu2(MemoryBus &bus, Dma &dma, std::function<void()> irq);

        bool read(uint32_t address, uint32_t bytes, uint32_t &value, uint64_t cycle);
        bool write(uint32_t address, uint32_t bytes, uint32_t value, uint64_t cycle);
        // The sound processor's time up to the processor's cycle `cycle`: its ticks, its transfers' progress.
        void advance(uint64_t cycle);
        // the next tick or transfer's end, as advance() takes them
        double tickSeconds = 0; // (bench, PS2X_BENCH_IOP_PROFILE) host time in the ticks
        std::function<void(int core, uint64_t cycle)> admaStarted; // an AutoDMA transfer begun (its core, its cycle)
        bool profile = false;
        static constexpr uint64_t kTickCycles = 768; // a 48 kHz tick, in IOP cycles
        uint64_t nextEvent() const
        {
            uint64_t next = lastClock_ + kTickCycles;
            for (const Core &c : cores_)
                if (c.dmaCounter > 0)
                    next = std::min(next, c.lastClock + static_cast<uint64_t>(c.dmaCounter));
            return next;
        }
        // DMA channel 4 or 7 started (the transfer's direction from CHCR).
        void dmaStarted(int channel, uint64_t cycle);

        FILE *log = stderr;
        uint64_t ticks() const { return cycles_; }
        static const std::array<std::array<int16_t, 4>, 256> &interpolationTable();

        struct VolumeSlide
        {
            uint16_t reg = 0;
            uint32_t counter = 0;
            int32_t value = 0;
            void set(uint16_t v);
            void update();
        };
        struct Envelope
        {
            uint16_t adsr1 = 0, adsr2 = 0;
            uint32_t counter = 0;
            int32_t value = 0;
            uint8_t phase = 0; // 0 stopped, 1 attack, 2 decay, 3 sustain, 4 release
            bool step();       // false: the envelope has ended
            void attack()
            {
                phase = 1;
                counter = 0;
                value = 0;
            }
            void release()
            {
                if (phase != 0)
                {
                    phase = 4;
                    counter = 0;
                }
            }
        };
        struct Voice
        {
            VolumeSlide volL, volR;
            Envelope env;
            uint16_t pitch = 0x3FFF;
            uint32_t loopStart = 0x2800, start = 0x2800, next = 0x2801;
            int32_t prev1 = 0, prev2 = 0;
            bool modulated = false, noise = false;
            int8_t loopMode = 0, loopFlags = 0;
            int32_t sp = 0, outX = 0;
            bool blockDecoded = false;
            std::array<int16_t, 28> block{};
            std::array<int32_t, 32> fifo{};
            uint32_t fifoWrite = 0, fifoRead = 0;
        };
        struct Core
        {
            std::array<Voice, 24> voices;
            std::array<int32_t, 24> dryL{}, dryR{}, wetL{}, wetR{}; // the voices' gates (-1: on)
            // the core's gates: input, voices, external, to the dry and wet mixes
            int32_t inpDryL = -1, inpDryR = -1, sndDryL = -1, sndDryR = -1, extDryL = 0, extDryR = 0;
            int32_t inpWetL = -1, inpWetR = -1, sndWetL = -1, sndWetR = -1, extWetL = -1, extWetR = -1;
            VolumeSlide masterL, masterR;
            int32_t extVolL = 0x7FFF, extVolR = 0x7FFF, inpVolL = 0x7FFF, inpVolR = 0x7FFF, fxVolL = 0, fxVolR = 0;
            uint32_t irqa = 0x800, tsa = 0, activeTsa = 0;
            bool irqEnable = false, fxEnable = false, adma = false;
            uint8_t dmaMode = 0, noiseClock = 0;
            uint32_t noiseCount = 0, noiseOut = 0;
            uint16_t admaCtrl = 0;
            int32_t dmaCounter = 0;
            uint64_t lastClock = 0;
            uint32_t inputLeft = 0, inputTransferred = 0, inputPos = 0x100, inputProgress = 0;
            uint32_t pmon = 0, non = 0, vmixl = 0xFFFFFF, vmixr = 0xFFFFFF, vmixel = 0xFFFFFF, vmixer = 0xFFFFFF;
            uint32_t endx = 0xFFFFFF;
            uint16_t mmix = 0, statx = 0x80, attr = 0;
            uint32_t keyOn = 0, keyOff = 0;
            // the effects
            uint32_t fxStart = 0, fxEnd = 0;
            std::array<uint32_t, 22> fxAddr{}; // APF1_SIZE .. APF2_R_DST, in register order
            std::array<int16_t, 10> fxVol{};   // IIR_VOL, COMB1..4, WALL, APF1, APF2, IN_COEF_L, IN_COEF_R
            std::array<std::array<int16_t, 128>, 2> downBuf{}, upBuf{};
            uint32_t revbPos = 0;
            // the DMA in progress
            uint32_t readSize = 0;
            bool dmaRead = false, dmaPtrSet = false;
            uint32_t dmaPtr = 0, dmaReadPtr = 0; // IOP addresses
        };

        // (bench) the 2 MB of sound memory, as PCSX2's _spu2mem (the tracing's whole state)
        const std::vector<uint16_t> &soundMemory() const { return sound_; }
        // (30/12, bench: PS2X_BENCH_IOP_SOUND=<path>) the final mix's 48 kHz samples made so far, each written to the
        // file as signed 16-bit left then right (core 1's output after its master volume), set beside PCSX2's
        // (BENCH_SOUND_FILE) by the bench
        uint64_t samples() const { return samples_; }
      private:
        uint16_t &raw(uint32_t offset) { return regs_[(offset & 0x7FEu) >> 1]; }
        int16_t mem(uint32_t a) const { return static_cast<int16_t>(sound_[a & 0xFFFFFu]); }
        void memWrite(uint32_t a, int16_t v) { sound_[a & 0xFFFFFu] = static_cast<uint16_t>(v); }
        void outputWrite(uint32_t a, int16_t v); // a core's output into sound memory (IRQA tested)
        void irqCall(int core);
        void timeUpdate(uint64_t cycle);
        void checkDma(int core, uint64_t cycle);
        void tick();
        void mixVoice(int core, int voice, int32_t &l, int32_t &r);
        void decodeSamples(int core, int voice);
        void blockHeader(int core, int voice);
        void nextAddress(int core, int voice);
        int32_t interpolate(const Voice &v) const;
        void updateNoise(Core &c);
        void mixCore(int core, int32_t dryL, int32_t dryR, int32_t wetL, int32_t wetR, int32_t inL, int32_t inR,
                     int32_t extL, int32_t extR, int32_t &outL, int32_t &outR);
        void reverb(int core, int32_t inL, int32_t inR, int32_t &outL, int32_t &outR);
        uint32_t revbIndex(const Core &c, int32_t offset) const;
        void readInput(int core, int32_t &l, int32_t &r);
        void admaReadBuffer(int core);
        void startVoices(int core, uint32_t mask);
        // transfers
        void dmaWrite(int core, uint32_t madr, uint32_t halfwords, uint64_t cycle);
        void dmaReadStart(int core, uint32_t madr, uint32_t halfwords, uint64_t cycle);
        void finishDmaWrite(int core);
        void finishDmaRead(int core);
        template <typename Move>
        uint32_t transferPiece(int core, uint32_t &iopAddress, Move move);
        uint16_t dataPort(Core &c, const uint16_t *write); // TSA's halfword read (write null) or written
        void writeCoreReg(Core &c, int core, uint32_t reg, uint32_t offset, uint16_t value);
        void dmaInterrupt(int core);
        uint16_t readReg(uint32_t offset, uint64_t cycle);
        void writeReg(uint32_t offset, uint16_t value);
        void note(const char *what, unsigned value);

        MemoryBus &bus_;
        Dma &dma_;
        std::function<void()> irq_;
        std::array<Core, 2> cores_;
        std::vector<uint16_t> sound_ = std::vector<uint16_t>(0x100000, 0);
        std::array<uint16_t, 0x400> regs_{}; // registers kept as written (the ones without a meaning here)
        uint16_t spdifOut_ = 0, spdifInfo_ = 0, spdifMode_ = 0, spdifMedia_ = 0, spdifProtect_ = 0;
        int playMode_ = 0;
        bool irqDma_[2] = {false, false};
        uint64_t lastClock_ = 0; // the tick clock: the IOP cycle of the last tick
        uint32_t cycles_ = 0;    // ticks run
        uint32_t outPos_ = 0;
        uint64_t samples_ = 0;
        std::FILE *soundFile_ = nullptr;
        bool soundOpened_ = false;
        std::set<unsigned> noted_;
    };
}

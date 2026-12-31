// SPDX-License-Identifier: MIT
// The bench's IOP DMA controller (bench-only), written from the public PS1 DMA notes and the PS2 additions: fourteen
// channels (0-6 at 0x1f801080 + 0x10 n, 7-13 at 0x1f801500 + 0x10 (n - 7); each MADR, BCR, CHCR and the PS2's TADR),
// the priority and interrupt registers of both groups (DPCR/DICR at 0x1f8010f0/f4, DPCR2/DICR2 at 0x1f801570/74), and
// the two SIF channels the EE talks through: 9 (SIF0, IOP to EE) and 10 (SIF1, EE to IOP).
//
// SIF0 reads its chain from IOP memory: per transfer, four words at TADR (the source address with bit 31 = last and
// bit 30 = interrupt, the word count, then the EE's destination tag) followed by the data at the source address.
// SIF1 reads its chain from the FIFO the EE fills: four words of tag (destination address, bit 31 or bit 30 = last,
// the word count, two words the IOP ignores), then the data. The other channels (CDVD, SPU2, SIO2, DEV9) are not
// modelled yet: a start is logged once and the channel stays busy.
//
// Transfers are immediate for now; their duration is to be measured against PCSX2 by the bench.
#pragma once
#include "iop_bus.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <functional>
#include <set>
#include <vector>

namespace bozo::state
{
    class Archive;
}

namespace bozo::bench_iop
{
    class Dma
    {
      public:
        // (bench) its state, both ways (iop_state.cpp)
        void serialize(state::Archive &a);
        std::array<uint64_t, 14> finished{}; // (bench) transfers ended per channel, for the timeline
        uint64_t sif1Words = 0, sif1Calls = 0, sif1Loops = 0; // (bench, profile) words the SIF1 channel took, its runs, their turns
        // `raiseIrq` raises the interrupt controller's DMA line (I_STAT bit 3).
        Dma(MemoryBus &bus, std::function<void()> raiseIrq);

        // A DMA register read or written (true when the address is one).
        bool read(uint32_t address, uint32_t &value) const;
        bool write(uint32_t address, uint32_t value);
        // A byte or halfword access (a BCR's block count written alone, at +6): the register's word, the bytes shifted
        // into place; the rest of the word kept (a DICR's flags not acknowledged by the bytes not written)
        bool read(uint32_t address, uint32_t bytes, uint32_t &value) const;
        bool write(uint32_t address, uint32_t bytes, uint32_t value);

        // The EE's side of SIF1: the words the EE's DMA puts in the FIFO; the IOP's channel 10 takes them while armed.
        void eeSend(const uint32_t *words, size_t count);
        // The EE's side of SIF0: each transfer the IOP sends, with the EE's tag (its low and high words) and the data.
        std::function<void(uint32_t eeTagLo, uint32_t eeTagHi, std::vector<uint32_t> data)> eeReceive;
        // Whether the EE's SIF0 channel takes a transfer now (not set: always). When it does not, the IOP's channel 9
        // waits, busy, with its chain where it stopped; eeSif0Resume() goes on once the EE has armed its channel again.
        std::function<bool()> eeSif0Ready;
        void eeSif0Resume()
        {
            if (busy(9))
                sif0();
        }

        bool busy(int channel) const { return (ch_[static_cast<size_t>(channel)].chcr & kStart) != 0; }
        // (31/12, bench: PS2X_SIF_DMA_TIMED, in PS2X_PCSX2_LIKE) the SIF channels' ends some IOP cycles after their
        // data moved, as on the console (the bus moves a word a cycle one way, four the other), not at once: the
        // channel busy and its interrupt raised then. The cycle given by `clock`, the ends by advance().
        bool timed = false;
        const uint64_t *clock = nullptr;
        std::function<void()> scheduled; // a later end set: the devices' next event computed again
        void advance(uint64_t cycle);
        uint64_t nextEvent() const;
        size_t sif1Queued() const { return sif1Fifo_.size(); }
        FILE *log = stderr;

        static constexpr uint32_t kStart = 0x01000000u; // CHCR's start/busy bit
        std::array<uint64_t, 14> due_{};  // (31/12) a channel's timed end (0: none)
        uint64_t sifWords_[2] = {};       // (31/12) the words SIF0 and SIF1 moved since their start
        void finishLater(int n, uint64_t cycles);

        struct Channel
        {
            uint32_t madr = 0, bcr = 0, chcr = 0, tadr = 0;
        };
        // A device's channel (the device moves the data itself: the CDVD drive on channel 3)
        Channel &channel(int n) { return ch_[static_cast<size_t>(n)]; }
        // (bench) the controller's own registers, as written and updated (the tracing's whole state)
        uint32_t dpcr() const { return dpcr_; }
        uint32_t dpcr2() const { return dpcr2_; }
        uint32_t dicrValue() const { return dicr_; }
        uint32_t dicr2Value() const { return dicr2_; }
        // A device's transfer done: the channel's busy bit cleared, its interrupt raised
        void complete(int n) { finish(n); }
        // A channel the DMA controller does not move itself was started (its device takes it from there)
        std::function<void(int channel)> deviceStarted;

      private:
        static int channelAt(uint32_t address); // -1 if not a channel register
        void start(int n);
        void finish(int n);
        void sif0();
        void sif1();
        void raiseIf(uint32_t &dicr, int bit, bool always);

        std::array<Channel, 14> ch_{};
        uint32_t dpcr_ = 0, dicr_ = 0, dpcr2_ = 0, dicr2_ = 0;
        std::deque<uint32_t> sif1Fifo_;
        // SIF1's transfer in progress: words still to write, and whether its tag ended the chain
        uint32_t sif1Left_ = 0;
        bool sif1InTransfer_ = false, sif1Last_ = false;
        bool sif0Running_ = false, sif1Running_ = false;
        std::set<int> noted_;
        MemoryBus &bus_;
        std::function<void()> raiseIrq_;
    };
}

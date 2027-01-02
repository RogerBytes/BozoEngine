// SPDX-License-Identifier: MIT
// The bench's IOP devices (bench-only), written from the public PS2/PS1 hardware notes: the interrupt controller, the
// six root counters, the DMA controller's registers, the memory and bus control registers, and the SIF registers the
// IOP shares with the EE. Each grows as the BIOS's boot and the game ask for more; a register not modelled yet is kept
// as plain storage and logged once (the boot shows which one it waits on).
#pragma once
#include "iop_bus.h"
#include "iop_cdvd.h"
#include "iop_dma.h"
#include "iop_sio2.h"
#include "iop_spu2.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <set>

namespace bozo::state
{
    class Archive;
}

namespace bozo::bench_iop
{
    class Devices
    {
      public:
        // (bench) its state, both ways (iop_state.cpp)
        void serialize(state::Archive &a);
        // The IOP's interrupt lines (I_STAT bits)
        enum Irq : uint32_t
        {
            kVblankStart = 0,
            kSbus = 1,
            kCdvd = 2,
            kDma = 3,
            kTimer0 = 4,
            kTimer1 = 5,
            kTimer2 = 6,
            kSio0 = 7,
            kSio1 = 8,
            kSpu = 9,
            kPio = 10,
            kVblankEnd = 11,
            kDvd = 12,
            kPcmcia = 13,
            kTimer3 = 14,
            kTimer4 = 15,
            kTimer5 = 16,
            kSio2 = 17,
        };

        explicit Devices(MemoryBus &bus);

        void raise(Irq line)
        {
            istat_ |= 1u << line;
            ++raised[line & 31u]; // (31/12, the bench's activity per field: each IOP interrupt line raised)
        }
        uint32_t raised[32] = {};
        uint32_t istat() const { return istat_; }
        uint32_t imask() const { return imask_; }
        bool irqPending() const { return (ictrl_ & 1u) && (istat_ & imask_); }
        // The counters run on the processor's clock (or its prescalers): advanced to `cycle`.
        // blockEnd: the processor at a block's end (the drive's events wait for one under PS2X_CD_EVENTS_AT_BLOCKS; a
        // register access or the EE's side brings the rest along, never the drive's events)
        void advance(uint64_t cycle, bool blockEnd = false);
        // The first cycle after `now` at which a device does something the processor can see without asking (an
        // interrupt, a transfer's end): the processor runs up to it without advancing the devices at each instruction.
        // A register read or written brings the devices up to the processor's cycle (`clock`) first, and a write makes
        // the next event computed again (nextDue = 0), so the devices are seen as if advanced at every instruction.
        uint64_t nextEvent() const;
        // Brings the devices to `cycle` when an event is due there, and finds the next one
        void sync(uint64_t cycle, bool blockEnd = true)
        {
            if (cycle >= nextDue)
            {
                ++syncs;
                advance(cycle, blockEnd);
                nextDue = nextEvent();
            }
        }
        const uint64_t *clock = nullptr; // the processor's cycle, for a register access
        std::map<uint32_t, uint64_t> *accessCount = nullptr; // (bench, profile) register accesses by address
        uint64_t nextDue = 0;
        uint64_t syncs = 0; // (bench, profile) device advances at an event
        bool profile = false;
        uint64_t ticksIn[5] = {}; // (bench, profile) TSC ticks in the drive, the sound, the ports, the counters, reads/writes

        // The SIF registers' EE side (the host sets what the EE writes)
        uint32_t msflg = 0, mscom = 0;
        uint32_t smflg = 0, smcom = 0, sifCtrl = 0;
        // The DMA controller (its interrupts on line 3)
        Dma dma;
        // The disc drive (its interrupts on line 2, its sectors on DMA channel 3)
        Cdvd cdvd;
        // The sound processor (its interrupt on line 9, its transfers on DMA channels 4 and 7)
        Spu2 spu2;
        // The controller ports (the pad, the memory card; their interrupt on line 17, DMA channels 11 and 12)
        Sio2 sio2;
        FILE *log = stderr;

      private:
        bool read(uint32_t address, uint32_t bytes, uint32_t &value);
        bool write(uint32_t address, uint32_t bytes, uint32_t value);
        bool counterRead(uint32_t address, uint32_t &value);
        bool counterWrite(uint32_t address, uint32_t value);
        void note(uint32_t address, bool write, uint32_t value);

        struct Counter
        {
            uint64_t count = 0;   // the count, in the counter's own ticks
            uint32_t mode = 0;    // its mode register
            uint32_t target = 0;  // its target
            uint64_t last = 0;    // the processor cycle it was last brought up to
            uint64_t rest = 0;    // processor cycles not yet a tick
        };
        std::array<Counter, 6> counters_{};
        uint32_t istat_ = 0, imask_ = 0, ictrl_ = 0;
        std::map<uint32_t, uint32_t> plain_; // registers kept as storage only
        std::set<uint32_t> noted_;
        uint64_t now_ = 0; // the processor's cycle the devices were last brought to
        MemoryBus &bus_;
    };
}

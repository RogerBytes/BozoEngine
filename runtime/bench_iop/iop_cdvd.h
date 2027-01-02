// SPDX-License-Identifier: MIT
// The bench's IOP disc drive (bench-only): the CDVD controller's registers at 0x1f402004-0x1f40203f, as the public PS2
// notes describe them, written for the bench; PCSX2's source (CDVD.cpp) read as documentation for its behaviour and
// timing values, no passage of it copied; results checked identical by tests:
//   - N commands (0x04, parameters in 0x05): nop, reset, standby, stop, pause, seek, the CD, CDDA and DVD reads, the
//     table of contents, the disc key, the spindle; their end raises the IOP's line 2 (I_STAT bit 2) with the reason in
//     0x08 (acknowledged by writing it back);
//   - S commands (0x16, parameters in 0x17, results read from 0x18): the mechanism's version, the clock, the NVM, the
//     region parameters, the console's configuration blocks, the authentication steps (answered as done);
//   - the drive's time, in IOP cycles: spin-up, full and fast seeks, rotational latency, a sector's read time from the
//     spindle setting (CLV or CAV, x1 to x24), the 16-sector read-ahead, and each sector handed to DMA channel 3.
// The disc comes from a sector provider (the engine's disc image); the NVM from the image PCSX2 keeps beside its BIOS.
#pragma once
#include "iop_bus.h"
#include "iop_dma.h"

#include <array>
#include <cstdlib>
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
    struct Disc
    {
        // A 2048-byte sector of the disc image (false: none there)
        std::function<bool(uint32_t lsn, uint8_t *out)> read;
        uint32_t sectors = 0; // the image's size, in sectors
        bool dvd = true;
        int dualType = 0;         // 0: one layer, 1: parallel tracks, 2: opposite tracks
        uint32_t layer1Start = 0; // the second layer's first sector
        // The sector after the boot ELF (SYSTEM.CNF's BOOT2), 0 if unknown: the console's BIOS has read the ELF before
        // the game runs, so the drive starts there, spinning (PCSX2's first read of the game seeks from there)
        uint32_t bootEnd = 0;
    };

    class Cdvd
    {
      public:
        // (bench) its state, both ways (iop_state.cpp)
        void serialize(state::Archive &a);
        // (30/12, bench) the drive as it is: its sector, spinning, spindle setting, read-ahead (sectors buffered, the next
        // ready at an IOP cycle, -1 none), a sector's read time and the rotation's
        struct DriveState
        {
            uint32_t current = 0, spindle = 0, buffered = 0, readTime = 0, rotation = 0;
            bool spinning = false;
            int64_t sectorReadyAt = -1;
        };
        DriveState drive() const
        {
            return {current_, spindle_, buffered_, readTime_, rotation_, spinning_,
                    due_[kSectorReady] ? static_cast<int64_t>(due_[kSectorReady]) : -1};
        }
        // `irq` raises the IOP's CDVD line (I_STAT bit 2).
        Cdvd(MemoryBus &bus, Dma &dma, std::function<void()> irq);

        // The disc in the drive, already spun up and paused (the console has read it at its boot: SYSTEM.CNF, the game).
        void insert(Disc disc);
        // The console's NVM (1 KB), its configuration and region blocks as PCSX2 keeps them (its .nvm beside the BIOS).
        std::vector<uint8_t> nvm = std::vector<uint8_t>(1024, 0);
        // The console was fast-booted (PCSX2's -fastboot: the second configuration block's bit 0x80 set when read).
        bool fastBooted = true;
        // The mechanism's version (the BIOS's .mec beside it; PCSX2's default without one)
        uint32_t mechaVersion = 0x00020603;
        // The clock's start (BCD-free values; the clock then runs with the vblanks): PCSX2's at the game's start.
        struct Clock
        {
            uint8_t second = 0, minute = 0, hour = 0, day = 1, month = 1, year = 0;
        } clock;

        bool read(uint32_t address, uint32_t &value);
        bool write(uint32_t address, uint32_t value);
        // The drive's events up to the processor's cycle `cycle`.
        // (02/01/2027, PS2X_CD_EVENTS_AT_BLOCKS, on trial) PCSX2's way (its documentation: the IOP's events tested
        // when a block of code ends, each handler timing what it schedules from that moment): the drive's events run
        // only at a block's end (blockEnd), and what they schedule counts from there, not from their due cycle
        void advance(uint64_t cycle, bool blockEnd = true);
        static bool eventsAtBlocks();
        // the next event's cycle (~0: none)
        uint64_t nextEvent() const
        {
            uint64_t n = ~0ull;
            for (uint64_t d : due_)
                if (d && d < n)
                    n = d;
            return n;
        }
        // DMA channel 3 started (the drive hands over a sector it was holding for it).
        void dmaStarted();
        // A vblank: the clock counts a second every `fieldsPerSecond` of them.
        void vblank(double fieldsPerSecond);

        FILE *log = stderr;

      private:
        enum Event
        {
            kAction,      // a command's end (seek, standby, stop, an error)
            kRead,        // a read's next step
            kSectorReady, // the read-ahead's next sector buffered
            kEvents
        };
        enum Action
        {
            kNone,
            kSeek,
            kStandby,
            kStop,
            kError
        };
        void schedule(Event e, uint64_t cycles)
        {
            due_[e] = now_ + (cycles ? cycles : 1);
            setAt_[e] = now_;
            interval_[e] = cycles ? cycles : 1;
        }
        // (31/12, bench: PS2X_CD_WAIT_PCSX2, A965) the wait for the drive's next sector as PCSX2 reckons it when it
        // times a sector's hand-over (its documentation: the cycles since that event was set, plus its interval, the
        // values kept once it has fired), not the cycles truly left: a hand-over then comes up to a sector later
        uint64_t sectorWait() const
        {
            static const bool pcsx2 = [] { const char *e = std::getenv("PS2X_CD_WAIT_PCSX2"); return e && *e == '1'; }();
            return pcsx2 ? (now_ - setAt_[kSectorReady]) + interval_[kSectorReady] : remaining(kSectorReady);
        }
        void cancel(Event e) { due_[e] = 0; }
        uint64_t remaining(Event e) const { return due_[e] > now_ ? due_[e] - now_ : 0; }
        void setIrq(uint8_t reason = 1u << 1);
        void setReady(uint8_t ready) { ready_ = ready | 0x08u | 0x04u; } // MECHA_INIT and DEV9CON always set
        void setStatus(uint8_t status)
        {
            status_ = status;
            sticky_ |= status;
        }
        void nCommand(uint8_t command);
        void sCommand(uint8_t command);
        bool startRead(uint8_t command);
        uint32_t startSeek(uint32_t sector, bool dvdMode, bool toClv);
        float radialPosition() const;
        uint32_t rotationTime(bool dvdMode) const;
        uint32_t blockReadTime(bool dvdMode) const;
        void actionEvent();
        void readEvent();
        void sectorReadyEvent();
        bool handSector(); // a sector to DMA channel 3 (false: the channel not ready for it)
        void cancelReadAhead()
        {
            buffered_ = 0;
            cancel(kSectorReady);
        }
        bool isDvd() const { return disc_.dvd; }
        void note(const char *what, unsigned value);

        MemoryBus &bus_;
        Dma &dma_;
        std::function<void()> irq_;
        Disc disc_;
        bool engaged_ = false;

        uint64_t now_ = 0;
        std::array<uint64_t, kEvents> due_{};
        std::array<uint64_t, kEvents> setAt_{}, interval_{}; // (31/12) each event's last setting: when, for how long

        // the registers
        uint8_t nCommand_ = 0, ready_ = 0, error_ = 0, intrStat_ = 0, status_ = 0x01, sticky_ = 0, sCommand_ = 0;
        uint8_t sReady_ = 0x40, decSet_ = 0, howTo_ = 0;
        std::array<uint8_t, 16> nParams_{}, sParams_{}, sResult_{};
        unsigned nParamCount_ = 0, sParamCount_ = 0, sResultCount_ = 0, sResultPos_ = 0;
        std::array<uint8_t, 16> key_{};
        uint8_t keyXor_ = 0;

        // the drive
        Action action_ = kNone;
        bool spinning_ = false, reading_ = false, seekDone_ = false, waitingDma_ = false, abort_ = false;
        uint32_t current_ = 0, seekTo_ = 0, sectorCount_ = 0, buffered_ = 0;
        uint32_t speed_ = 4, spindle_ = 0, blockSize_ = 2064, readTime_ = 0, rotation_ = 0;
        std::vector<uint8_t> sector_ = std::vector<uint8_t>(2048, 0);
        bool sectorRead_ = false;

        // the configuration blocks being read or written (S 0x40-0x43)
        uint8_t configMode_ = 0, configArea_ = 0, configBlocks_ = 0, configIndex_ = 0;
        double clockFields_ = 0;

        std::set<unsigned> noted_;
    };
}

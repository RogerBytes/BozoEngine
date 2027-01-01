// SPDX-License-Identifier: MIT
// The engine's one link to the bench's IOP (bench-only). Off unless PS2X_BENCH_IOP names a PS2 BIOS image; then the
// IOP boots from it and the game's own SIF library talks to it: the EE kernel's SIF system calls, the SIF registers
// (0x1000f200-0x1000f260) and the DMAC interrupts of SIF0 and SIF1 are answered here, the IOP is run in step with the
// EE's cycles (every kStepCycles, and before each SIF call), and the vblanks reach it.
//
// The game's libraries that talk to the IOP must then be left to the game's own code (PS2X_NO_NATIVE with sif, pad,
// cd, mc, snd): their natives answer without an IOP.
#pragma once

#include "bozo/bench_seam.h"
#include "iop.h"
#include "bozo/state.h"

#include <cstdint>
#include <cstdio>
#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>

struct R5900Context;

namespace bozo::ee
{
    class Dispatcher;
}

namespace bozo::bench_iop
{
    class EngineLink
    {
      public:
        static constexpr uint64_t kStepCycles = 2048;      // the EE cycles between two runs of the IOP
        static constexpr uint32_t kDeadlineKey = 0x8B000000u; // the kernel deadline that runs it
        static constexpr uint32_t kDeadlineKind = 0x8B10u;    // its kind in a save state (rebuilt by nativeRebuild)
        // The console's video standard from its BIOS (ROMVER's region: E, Europe, or C, China, are PAL consoles): what
        // the game's libgraph takes for its default mode (sceGsResetGraph's mode 0), as on the console
        bool palConsole() const { return pal_; }
        std::string romVersion() const { return romver_; }
        // (30/12, A864) the console's OSD settings (GetOsdConfigParam) as PCSX2 reads them from its NVM
        // (BiosTools.cpp ReadOSDConfigParames: config1 + 0xF, the 1.70+ layout): language, screen type, time zone
        uint32_t osdConfigFromNvm() const;
        // The IOP in the host's save states (FreeHost::stateSections)
        state::Section stateSection();

        // nullptr when PS2X_BENCH_IOP is not set. `dmacStatus` sets the channel's D_STAT bit (the host's DMA state)
        // before its interrupt is raised; `disc` gives the game's disc (asked once, when the IOP is made).
        // PS2X_BENCH_IOP_NVM=<file>: the console's NVM (PCSX2's .nvm beside its BIOS); zeros without it (logged).
        // The pad in port 1 at a vblank, as the bench's input gives it
        struct PadSample
        {
            uint16_t buttons = 0; // the game's bits (1 = pressed): select, L3, R3, start, up, right, down, left, L2,
                                  // R2, L1, R1, triangle, circle, cross, square
            uint8_t rx = 0x7f, ry = 0x7f, lx = 0x7f, ly = 0x7f;
            std::array<uint8_t, 12> pressure{}; // right, left, up, down, triangle, circle, cross, square, L1, R1, L2, R2
        };
        static std::unique_ptr<EngineLink> fromEnvironment(ee::Dispatcher &d, std::function<void(uint32_t)> dmacStatus,
                                                           std::function<Disc()> disc, std::function<PadSample()> pad = {});

        bool handles(int32_t syscallNumber) const;
        void syscall(int32_t number, R5900Context *ctx);
        bool ioRead(uint32_t address, uint64_t &value);
        bool ioWrite(uint32_t address, uint64_t value);

        EngineLink(ee::Dispatcher &d, const std::vector<uint8_t> &bios, std::function<void(uint32_t)> dmacStatus, Disc disc);
        std::function<PadSample()> pad;
        ~EngineLink();

      private:
        // (31/12, the bench's seam) the SIF's registers (0x1000f200-0x1000f260) behind the seam, while this link lives
        class SifDevice final : public bench::Device
        {
        public:
            explicit SifDevice(EngineLink &l) : l_(l) {}
            bool owns(uint32_t a) const override { return a >= 0x1000f200u && a <= 0x1000f260u && !(a & 0xFu); }
            uint64_t load(uint32_t a, uint32_t, uint64_t) override
            {
                uint64_t v = 0;
                l_.ioRead(a, v);
                return v;
            }
            void store(uint32_t a, uint32_t, uint64_t v, uint64_t) override { l_.ioWrite(a, v); }
            bool needsLink() const override { return false; } // the link has the dispatcher already

        private:
            EngineLink &l_;
        };
        SifDevice sifDevice_{*this};

        void schedule(uint64_t from);
        std::function<void(uint64_t)> run(); // the deadline's work: the IOP run up to it, the next one set
        static void vblankStart(uint64_t);
        static void vblankEnd();

        ee::Dispatcher &d_;
        std::function<void(uint32_t)> dmacStatus_;
        std::unique_ptr<Iop> iop_;
        uint64_t calls_ = 0;
        bool profile_ = false, detail_ = false;
        bool pal_ = false;
        std::string romver_;
        std::FILE *log_ = nullptr; // the IOP's log (buffered, written at each vblank)
        double iopSeconds_ = 0;
        uint64_t iopTicks_ = 0, ticksSince_ = 0; // (01/01/2027, M2c) the light profile's TSC ticks in the IOP, since profileSince_
        uint64_t runs_ = 0;
        std::map<uint32_t, uint64_t> pcCount_, accessCount_;
        std::chrono::steady_clock::time_point profileSince_{};
    };
}

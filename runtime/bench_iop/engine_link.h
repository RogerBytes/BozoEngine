// SPDX-License-Identifier: MIT
// The engine's one link to the bench's IOP (bench-only). Off unless PS2X_BENCH_IOP names a PS2 BIOS image; then the
// IOP boots from it and the game's own SIF library talks to it: the EE kernel's SIF system calls, the SIF registers
// (0x1000f200-0x1000f260) and the DMAC interrupts of SIF0 and SIF1 are answered here, the IOP is run in step with the
// EE's cycles (every kStepCycles, and before each SIF call), and the vblanks reach it.
//
// The game's libraries that talk to the IOP must then be left to the game's own code (PS2X_NO_NATIVE with sif, pad,
// cd, mc, snd): their natives answer without an IOP.
#pragma once
#include "iop.h"

#include <cstdint>
#include <functional>
#include <memory>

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

        // nullptr when PS2X_BENCH_IOP is not set. `dmacStatus` sets the channel's D_STAT bit (the host's DMA state)
        // before its interrupt is raised; `disc` gives the game's disc (asked once, when the IOP is made).
        // PS2X_BENCH_IOP_NVM=<file>: the console's NVM (PCSX2's .nvm beside its BIOS); zeros without it (logged).
        static std::unique_ptr<EngineLink> fromEnvironment(ee::Dispatcher &d, std::function<void(uint32_t)> dmacStatus,
                                                           std::function<Disc()> disc);

        bool handles(int32_t syscallNumber) const;
        void syscall(int32_t number, R5900Context *ctx);
        bool ioRead(uint32_t address, uint64_t &value);
        bool ioWrite(uint32_t address, uint64_t value);

        EngineLink(ee::Dispatcher &d, const std::vector<uint8_t> &bios, std::function<void(uint32_t)> dmacStatus, Disc disc);
        ~EngineLink();

      private:
        void schedule(uint64_t from);
        static void vblankStart(uint64_t);
        static void vblankEnd();

        ee::Dispatcher &d_;
        std::function<void(uint32_t)> dmacStatus_;
        std::unique_ptr<Iop> iop_;
        uint64_t calls_ = 0;
    };
}

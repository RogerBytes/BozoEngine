// SPDX-License-Identifier: MIT
// The bench's IOP processor (bench-only, never part of a player's game): a MIPS R3000A as documented for the
// PlayStation's CPU, which the PS2's IOP is (the "psx-spx" hardware notes and the MIPS R3000 manual). Written from that
// documentation; the bench checks its timing against PCSX2's events. Its memory and devices are the host's (Bus).
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>

namespace bozo::state
{
    class Archive;
}

namespace bozo::bench_iop
{
    // The memory and devices the processor sees: physical addresses (the segment bits already removed).
    class Bus
    {
      public:
        virtual ~Bus() = default;
        virtual uint32_t read32(uint32_t address) = 0;
        virtual uint16_t read16(uint32_t address) = 0;
        virtual uint8_t read8(uint32_t address) = 0;
        virtual void write32(uint32_t address, uint32_t value) = 0;
        virtual void write16(uint32_t address, uint16_t value) = 0;
        virtual void write8(uint32_t address, uint8_t value) = 0;
        // An interrupt line to the processor (COP0 Cause bit 10, the IOP's interrupt controller's output)
        virtual bool interruptPending() = 0;
        // Memory the processor may read and write directly (RAM, mirrored by `fastRamMask` under 8 MB) and read directly
        // (the ROM at `fastRomBase`), without the calls above: the same bytes, only quicker. Null: every access a call.
        uint8_t *fastRam = nullptr;
        uint32_t fastRamMask = 0;
        const uint8_t *fastRom = nullptr;
        uint32_t fastRomBase = 0, fastRomBytes = 0;
        // (01/01/2027, M2c) the interrupt controller's registers read in place (I_STAT, I_MASK, I_CTRL), when the bus has
        // them: the line asked at every instruction without a virtual call and a std::function (interruptPending else)
        const uint32_t *irqStat = nullptr, *irqMask = nullptr, *irqCtrl = nullptr;
        bool irqLine()
        {
            if (irqStat)
                return (*irqCtrl & 1u) && (*irqStat & *irqMask);
            return interruptPending();
        }
    };

    class Cpu
    {
      public:
        // (bench) its state, both ways (iop_state.cpp)
        void serialize(state::Archive &a);
        explicit Cpu(Bus &bus) : bus_(bus)
        {
            reset();
            const char *m = std::getenv("PS2X_IOP_MULDIV_CYCLES"), *b = std::getenv("PS2X_IOP_BLOCK_INTERRUPTS");
            mulDivCycles_ = m && *m == '1';
            blockInterrupts_ = b && *b == '1';
        }

        void reset();
        // (02/01/2027, PS2X_CD_EVENTS_AT_BLOCKS) the block ends computed without PS2X_IOP_BLOCK_INTERRUPTS too, and
        // whether the last instruction ended one (a branch's delay slot, an exception): where the drive's events run
        bool trackBlocks = false;
        bool atBlockEnd() const { return atBlockEnd_; }
        // Runs until `cycles` have passed (the processor's own clock, 36.864 MHz); returns the cycles run.
        uint64_t run(uint64_t cycles);
        // One instruction; its cycles.
        uint32_t step();
        // The kernel's idle loop (`j .` or `b .` with a nop in its delay slot, in RAM or ROM): nothing but time passes
        // there until an interrupt, so `cycles` of it (rounded down to whole turns) are counted at once, the processor
        // left exactly as running them would. False when the processor is not at such a loop's jump, an interrupt can
        // be taken now, or a load is in flight.
        bool skipIdle(uint64_t cycles)
        {
            if (branchTaken_ || loadReg_ || cycles < 2 || (pc & 3u))
                return false;
            if ((cop0[kSr] & 1u) && (cop0[kSr] & 0x400u) && bus_.irqLine())
                return false;
            const uint8_t *p = direct(physical(pc));
            if (!p || nextPc_ != pc + 4u)
                return false;
            uint32_t op, slot;
            std::memcpy(&op, p, 4);
            std::memcpy(&slot, p + 4, 4);
            const bool jumpSelf = (op >> 26) == 2u && (((pc & 0xF0000000u) | ((op & 0x03FFFFFFu) << 2)) == pc);
            const bool branchSelf = op == 0x1000FFFFu; // beq $0, $0, .
            if (!(jumpSelf || branchSelf) || slot != 0)
                return false;
            cycle += cycles & ~1ull;
            skipped += cycles & ~1ull;
            return true;
        }

        uint32_t gpr[32] = {};
        uint32_t hi = 0, lo = 0;
        uint32_t pc = 0;
        uint32_t cop0[32] = {};
        uint64_t cycle = 0; // cycles since the reset
        uint64_t interruptsTaken = 0; // (bench) interrupts taken, for the timeline
        uint64_t steps = 0, skipped = 0; // (bench, profile) instructions run, idle cycles counted at once
        FILE *faultLog = stderr; // where unexpected exceptions are logged (nullptr: not logged)

        // COP0 registers' numbers
        static constexpr uint32_t kBadVaddr = 8, kSr = 12, kCause = 13, kEpc = 14, kPrid = 15;

      private:
        enum Exception : uint32_t
        {
            kInterrupt = 0,
            kAddressLoad = 4,
            kAddressStore = 5,
            kBusInstruction = 6,
            kBusData = 7,
            kSyscall = 8,
            kBreak = 9,
            kReserved = 10,
            kCopUnusable = 11,
            kOverflow = 12,
        };
        void raise(Exception code, uint32_t badAddress = 0);
        void execute(uint32_t op);
        void branchTo(uint32_t target);
        uint32_t load32(uint32_t address);
        void setReg(uint32_t r, uint32_t value);

        static uint32_t physical(uint32_t address) { return address & 0x1FFFFFFFu; }
        // a physical address's word, halfword or byte: RAM and ROM read in place, the rest through the bus
        const uint8_t *direct(uint32_t phys) const
        {
            if (phys < 0x00800000u && bus_.fastRam)
                return bus_.fastRam + (phys & bus_.fastRamMask);
            if (phys - bus_.fastRomBase < bus_.fastRomBytes && bus_.fastRom)
                return bus_.fastRom + (phys - bus_.fastRomBase);
            return nullptr;
        }
        uint32_t rd32(uint32_t phys)
        {
            if (const uint8_t *p = direct(phys))
            {
                uint32_t v;
                std::memcpy(&v, p, 4);
                return v;
            }
            return bus_.read32(phys);
        }
        uint16_t rd16(uint32_t phys)
        {
            if (const uint8_t *p = direct(phys))
            {
                uint16_t v;
                std::memcpy(&v, p, 2);
                return v;
            }
            return bus_.read16(phys);
        }
        uint8_t rd8(uint32_t phys)
        {
            if (const uint8_t *p = direct(phys))
                return *p;
            return bus_.read8(phys);
        }
        void wr32(uint32_t phys, uint32_t v)
        {
            if (phys < 0x00800000u && bus_.fastRam)
                std::memcpy(bus_.fastRam + (phys & bus_.fastRamMask), &v, 4);
            else
                bus_.write32(phys, v);
        }
        void wr16(uint32_t phys, uint16_t v)
        {
            if (phys < 0x00800000u && bus_.fastRam)
                std::memcpy(bus_.fastRam + (phys & bus_.fastRamMask), &v, 2);
            else
                bus_.write16(phys, v);
        }
        void wr8(uint32_t phys, uint8_t v)
        {
            if (phys < 0x00800000u && bus_.fastRam)
                bus_.fastRam[phys & bus_.fastRamMask] = v;
            else
                bus_.write8(phys, v);
        }
        bool isolated() const { return (cop0[kSr] & 0x10000u) != 0; } // SR.IsC: stores go to the cache, not memory

        Bus &bus_;
        uint32_t nextPc_ = 0;      // the instruction after the current one (a branch's delay slot)
        uint32_t currentPc_ = 0;   // the instruction executing
        bool inDelaySlot_ = false; // the current instruction is a branch's delay slot
        bool branchTaken_ = false; // the current instruction is a branch: its target set
        // (31/12, bench) the console's IOP as PCSX2 runs it (its documentation): PS2X_IOP_MULDIV_CYCLES, a multiply 7
        // cycles more and a divide 40; PS2X_IOP_BLOCK_INTERRUPTS, an interrupt taken only where a block of code ends
        // (after a branch's delay slot, or an exception), not between any two instructions
        bool mulDivCycles_ = false, blockInterrupts_ = false;
        uint32_t extraCycles_ = 0;
        bool branchInFlight_ = false, atBlockEnd_ = true;
        // The R3000A's load delay: a load's value reaches its register after the next instruction
        uint32_t loadReg_ = 0, loadValue_ = 0;
        uint32_t pendingReg_ = 0, pendingValue_ = 0;
        unsigned faultsLogged_ = 0;
    };
}

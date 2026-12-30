// SPDX-License-Identifier: MIT
// The bench's IOP (bench-only): the processor, its memory and its devices, booted from a PS2 BIOS and run at the
// IOP's clock (the EE's divided by 8), with the EE's side of the SIF as the EE's kernel provides it: the SIF system
// calls (sceSifSetDma, sceSifDmaStat, sceSifSetDChain, sceSifGetReg, sceSifSetReg) and the EE's SIF0 channel, which
// writes what the IOP sends into the EE's memory and raises the EE's DMAC interrupt 5.
//
// The engine reaches the bench's IOP only through this class: it gives the EE's memory and its DMAC interrupt, says
// where the EE's time is (advanceTo), and sends the vblanks.
#pragma once
#include "iop_bus.h"
#include "iop_cpu.h"
#include "iop_devices.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

namespace bozo::state
{
    class Archive;
}

namespace bozo::bench_iop
{
    // What the bench's IOP needs from the EE's side
    struct EeSide
    {
        // the EE's memory (physical addresses)
        std::function<void(uint32_t address, const void *data, uint32_t bytes)> write;
        std::function<void(uint32_t address, void *data, uint32_t bytes)> read;
        // the EE's DMAC interrupt for a channel (5: SIF0, 6: SIF1)
        std::function<void(uint32_t channel)> dmacIrq;
    };

    class Iop
    {
      public:
        // (bench) its state, both ways (iop_state.cpp)
        void serialize(state::Archive &a);
        static constexpr uint32_t kEeCyclesPerIopCycle = 8; // 294.912 MHz / 36.864 MHz

        Iop(const std::vector<uint8_t> &bios, EeSide ee);

        // The kernel's idle loop counted at once rather than run turn by turn (Cpu::skipIdle): the same state either
        // way (tests/bench_iop/idle_skip_test). PS2X_BENCH_IOP_NO_IDLE_SKIP=1 turns it off.
        bool idleSkip = std::getenv("PS2X_BENCH_IOP_NO_IDLE_SKIP") == nullptr;
        bool profile = false;
        bool sifLogData = false; // (bench) PS2X_BENCH_IOP_SIFLOG=2: the SIF0's data packets in the log too
        uint64_t ticksIn[4] = {}; // (bench, profile) TSC ticks in: syncs, idle skips, instructions, the run's last advance

        // Runs the IOP up to the EE's cycle `eeCycle`.
        void advanceTo(uint64_t eeCycle);
        // The vblank's start and end lines (I_STAT bits 0 and 11).
        void vblank(bool start)
        {
            catchUp();
            devices_.raise(start ? Devices::kVblankStart : Devices::kVblankEnd);
            if (start)
                devices_.cdvd.vblank(fieldsPerSecond);
        }
        // The devices brought to the processor's cycle, their next event found again: before the EE's side looks at
        // them or changes them (a run leaves them at their last event; the processor's own accesses bring them along)
        void catchUp()
        {
            devices_.advance(cpu_.cycle);
            devices_.nextDue = 0;
        }
        double fieldsPerSecond = 50.0; // the vblanks a second (the console's clock counts its seconds with them)

        // The EE kernel's SIF services
        struct Transfer
        {
            uint32_t source, dest, bytes, attributes;
        };
        uint32_t setDma(const Transfer *transfers, uint32_t count); // the transfer's id (0: refused)
        int32_t dmaStat(uint32_t id) const;                         // -1: finished
        void setDChain();                                           // the EE's SIF0 channel armed (chain, TIE)
        uint32_t getReg(uint32_t reg) const;
        void setReg(uint32_t reg, uint32_t value);

        Cdvd &cdvd() { return devices_.cdvd; }
        Sio2 &sio2() { return devices_.sio2; }
        // ROM1 and ROM2 (0x1E000000, 0x1E400000), 4 MB each at most
        void loadRom12(const std::vector<uint8_t> &rom1, const std::vector<uint8_t> &rom2)
        {
            std::copy(rom1.begin(), rom1.begin() + std::min<size_t>(rom1.size(), MemoryBus::kRom1Bytes), bus_->rom12.begin());
            std::copy(rom2.begin(), rom2.begin() + std::min<size_t>(rom2.size(), MemoryBus::kRom1Bytes),
                      bus_->rom12.begin() + MemoryBus::kRom1Bytes);
        }
        uint64_t cycle() const { return cpu_.cycle; }
        uint32_t reg(int r) const { return cpu_.gpr[r]; }
        uint64_t interruptsTaken() const { return cpu_.interruptsTaken; }
        Spu2 &spu2() { return devices_.spu2; }
        Devices &devices() { return devices_; }
        Cpu &cpu() { return cpu_; }
        const std::array<uint64_t, 14> &dmaFinished() const { return devices_.dma.finished; }
        uint32_t dicr() { uint32_t v = 0; devices_.dma.read(0x1f8010f4, v); return v; }
        uint32_t dicr2() { uint32_t v = 0; devices_.dma.read(0x1f801574, v); return v; }
        uint32_t sr() const { return cpu_.cop0[12]; }
        uint32_t epc() const { return cpu_.cop0[14]; }
        const std::vector<uint8_t> &ram() const { return bus_->ram; }
        uint32_t istat() const { return devices_.istat(); }
        uint32_t imask() const { return devices_.imask(); }
        uint32_t pc() const { return cpu_.pc; }
        FILE *log = stderr;
        FILE *sifLog = nullptr; // PS2X_BENCH_IOP_SIFLOG: each SIF command packet, both ways (cid and its first words)
        // Every part's log to `f` (the SIF packets' too when PS2X_BENCH_IOP_SIFLOG is set)
        void setLog(FILE *f)
        {
            log = f;
            if (sifLog)
                sifLog = f;
            bus_->log = f;
            cpu_.faultLog = f;
            devices_.log = f;
            devices_.dma.log = f;
            devices_.cdvd.log = f;
            devices_.spu2.log = f;
            devices_.sio2.log = f;
        }

      private:
        void receive(uint32_t tagLo, uint32_t tagHi, std::vector<uint32_t> data);

        std::unique_ptr<MemoryBus> bus_;
        Devices devices_;
        Cpu cpu_;
        EeSide ee_;
        bool eeSif0Armed_ = false;
        uint32_t dmaId_ = 0;
        uint32_t softRegs_[32] = {}; // the EE kernel's own SIF registers (0x80000000 + n)
    };
}

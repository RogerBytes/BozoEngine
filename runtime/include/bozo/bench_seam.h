// SPDX-License-Identifier: MIT
// (31/12, the bench's seam: TheBozos/BozoEngine issue #441) The one place the engine lets the comparison bench's models
// answer for a piece of the console (runtime/bench_ipu: the IPU and its DMA channels 3/4; runtime/bench_iop: the IOP).
// In a player's build (BOZO_BENCH off) everything here is an inline stub: no model is compiled, device() is always
// null and the engine answers as it always does.
//
// One rule of time across the seam: every cycle given to a device, or by it, is the EE's own (Dispatcher::now, the
// clock the kernel's deadlines run on). A device that needs the clock the game reads (the EE's plus the console's time
// since power-on, PS2X_BOOT_CLOCK) asks HostLink::clockOffset itself. (A973: the IPU's events were given the game's
// clock and set on the kernel's: each came 406 M cycles late, the intro film stalled.)
#pragma once

#include "bozo/bench_env.h"
#include "bozo/state.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>

struct R5900Context;
namespace bozo::ee
{
    class Dispatcher;
}

namespace bozo::bench
{
    // What the engine gives a device: the EE's memory, its native deadlines, its interrupts, the clock offset
    struct HostLink
    {
        std::function<uint8_t *(uint32_t address)> memory;      // 16 bytes readable and writable (bit 31: scratchpad)
        std::function<void(uint32_t key, uint64_t eeCycle, std::function<void(uint64_t eeDue)> fn)> schedule;
        std::function<void(uint32_t key)> cancel;
        std::function<void(uint32_t channel)> dmacIrq;           // D_STAT's bit set, the DMAC interrupt raised
        std::function<void(uint32_t cause)> intcIrq;             // INTC_STAT's bit set, the INTC interrupt raised
        std::function<uint64_t()> clockOffset;                   // the game's clock minus the EE's
    };

    // A piece of the console a bench model answers for: its registers, its FIFOs, its DMA channels' registers
    class Device
    {
    public:
        virtual ~Device() = default;
        virtual bool owns(uint32_t address) const = 0;            // a physical address (0x1fffffff mask)
        virtual uint64_t load(uint32_t address, uint32_t size, uint64_t eeCycle) = 0;
        virtual void store(uint32_t address, uint32_t size, uint64_t value, uint64_t eeCycle) = 0;
        virtual bool fifo(uint32_t, bool, uint64_t[2], uint64_t) { return false; } // a quadword at its FIFO
        virtual void dmacControl(uint32_t) {}                      // D_CTRL written
        virtual bool needsLink() const { return true; }            // answers only once the host link is given
    };

    // (31/12) the bench's IOP (PS2X_BENCH_IOP=<BIOS image>): what the engine gives it, what it gives back
    struct IopDisc
    {
        std::function<bool(uint32_t lsn, uint8_t *out)> read; // a 2048-byte sector (false: none there)
        uint32_t sectors = 0;
        int dualType = 0;         // 0: one layer, 1: parallel tracks, 2: opposite tracks
        uint32_t layer1Start = 0;
        uint32_t bootEnd = 0;     // the sector after the boot ELF (SYSTEM.CNF's BOOT2), where the BIOS left the drive
    };
    struct IopPad // the pad in port 1 at a vblank, from the bench's input
    {
        uint16_t buttons = 0;
        uint8_t rx = 0x7f, ry = 0x7f, lx = 0x7f, ly = 0x7f;
        std::array<uint8_t, 12> pressure{};
    };
    struct IopHost
    {
        std::function<void(uint32_t channel)> dmacStatus; // D_STAT's bit set for a SIF channel
        std::function<IopDisc()> disc;
        std::function<IopPad()> pad;
    };
    struct IopAttached
    {
        bool palConsole = false;   // the console's video standard from its BIOS
        uint32_t osdConfig = 0;    // the OSD settings from its NVM
        state::Section section;    // the IOP in the host's save states
    };

#if BOZO_BENCH
    // The bench's IOP booted (PS2X_BENCH_IOP names a BIOS image): the dispatcher's SIF system calls given to it
    std::optional<IopAttached> attachIop(ee::Dispatcher &d, IopHost host);
    // A device the bench asked for (its PS2X_BENCH_* variable) exists: the engine gives it a host link (once)
    bool wanted();
    void attach(HostLink link);
    bool attached();
    // The device answering at `address`, or nullptr
    Device *device(uint32_t address);
    // A device its owner keeps (the IOP's SIF registers): added while it lives
    void add(Device *d);
    void remove(Device *d);
    // (31/12) the field's activity the bench compares with PCSX2's (its "act" and "ksys counts" lines, PS2X_KERNEL_LOG):
    // each kernel call and each INTC / DMAC cause raised, counted here and printed at each vertical blank's start
    void countKernelCall(uint32_t number);
    void countInterrupt(bool dmac, uint32_t cause);
    void fieldStart(uint64_t vblank, uint32_t dmacEnabled); // dmacEnabled: the DMAC causes the game enabled
#else
    inline std::optional<IopAttached> attachIop(ee::Dispatcher &, IopHost) { return std::nullopt; }
    inline void countKernelCall(uint32_t) {}
    inline void countInterrupt(bool, uint32_t) {}
    inline void fieldStart(uint64_t, uint32_t) {}
    inline bool wanted() { return false; }
    inline void attach(HostLink) {}
    inline bool attached() { return false; }
    inline Device *device(uint32_t) { return nullptr; }
    inline void add(Device *) {}
    inline void remove(Device *) {}
#endif
}

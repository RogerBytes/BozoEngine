// SPDX-License-Identifier: MIT
// (bench only: PS2X_BENCH_IPU=1) The EE's IPU (the PS2's MPEG decoder) and its two DMA channels (3 from it, 4 to
// it): a game's own film player (Sofdec) run whole, its pictures decoded by the IPU's commands as the hardware
// manuals describe them (registers 0x10002000-0x10002030, FIFOs 0x10007000/0x10007010, the eight commands), the
// codes from the MPEG-2 standard (ISO/IEC 13818-2, annex B), at the pace the bench's reference (PCSX2) gives them.
// Written for the bench (ipu_device.cpp, ipu_vlc.cpp), compiled only with BOZO_BENCH=ON (CMake); the engine's
// registers answer here while it is on.
#pragma once

#include <cstdint>
#include <functional>

namespace bozo::bench_ipu
{
    struct Host
    {
        // The EE's memory at an address (RAM, or the scratchpad with bit 31), 16 bytes readable and writable
        std::function<uint8_t *(uint32_t address)> memory;
        // A native event at an EE cycle under a key (a key holds one pending event: setting it again replaces it)
        std::function<void(uint32_t key, uint64_t cycle, std::function<void(uint64_t due)> fn)> schedule;
        std::function<void(uint32_t key)> cancel;
        std::function<void(uint32_t channel)> dmacIrq; // D_STAT's bit set, the DMAC interrupt raised
        std::function<void(uint32_t cause)> intcIrq;   // INTC_STAT's bit set, the INTC interrupt raised
    };

#if BOZO_BENCH
    // PS2X_BENCH_IPU=1
    bool enabled();
    void attach(Host host);
    bool attached();
    // The IPU's registers (0x10002000-0x10002030) and channels 3 and 4 (CHCR, MADR, QWC, TADR)
    bool owns(uint32_t address);
    uint64_t read(uint32_t address, uint32_t size, uint64_t cycle);
    void write(uint32_t address, uint32_t size, uint64_t value, uint64_t cycle);
    // The FIFOs' quadword: 0x10007000 (out, read), 0x10007010 (in, written)
    void fifoRead(uint32_t address, uint64_t value[2], uint64_t cycle);
    void fifoWrite(uint32_t address, const uint64_t value[2], uint64_t cycle);
    // D_CTRL's STS (the stall source; fromIPU sets D_STADR), D_STADR as the IPU leaves it
    void dctrl(uint32_t value);
    uint32_t stadr();
#else
    // Not in this build (BOZO_BENCH off): the engine's own registers answer, nothing of the bench is compiled
    inline bool enabled() { return false; }
    inline void attach(Host) {}
    inline bool attached() { return false; }
    inline bool owns(uint32_t) { return false; }
    inline uint64_t read(uint32_t, uint32_t, uint64_t) { return 0; }
    inline void write(uint32_t, uint32_t, uint64_t, uint64_t) {}
    inline void fifoRead(uint32_t, uint64_t value[2], uint64_t) { value[0] = value[1] = 0; }
    inline void fifoWrite(uint32_t, const uint64_t[2], uint64_t) {}
    inline void dctrl(uint32_t) {}
    inline uint32_t stadr() { return 0; }
#endif
}

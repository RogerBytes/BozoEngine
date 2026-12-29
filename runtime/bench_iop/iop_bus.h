// SPDX-License-Identifier: MIT
// The bench's IOP memory map (bench-only): 2 MB of RAM, the BIOS ROM, the 1 KB scratchpad, and the hardware registers,
// as the PS2's IOP sees them (public PS2 hardware notes). A register no device answers yet is logged once and reads 0:
// the boot shows which devices the IOP's code needs next.
#pragma once
#include "iop_cpu.h"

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
    class MemoryBus : public Bus
    {
      public:
        // (bench) its state, both ways (iop_state.cpp)
        void serialize(state::Archive &a);
        static constexpr uint32_t kRamBytes = 2u * 1024u * 1024u;
        static constexpr uint32_t kRomBase = 0x1FC00000u, kRomBytes = 4u * 1024u * 1024u;
        static constexpr uint32_t kScratchBase = 0x1F800000u, kScratchBytes = 1024u;
        static constexpr uint32_t kRom1Base = 0x1E000000u, kRom1Bytes = 4u * 1024u * 1024u;

        MemoryBus() : ram(kRamBytes, 0), rom(kRomBytes, 0), scratch(kScratchBytes, 0)
        {
            fastRam = ram.data();
            fastRamMask = kRamBytes - 1;
            fastRom = rom.data();
            fastRomBase = kRomBase;
            fastRomBytes = kRomBytes;
        }
        MemoryBus(const MemoryBus &) = delete; // the processor keeps pointers into its memory
        MemoryBus &operator=(const MemoryBus &) = delete;

        std::vector<uint8_t> ram, rom, scratch;
        std::vector<uint8_t> rom12 = std::vector<uint8_t>(2u * kRom1Bytes, 0); // ROM1 then ROM2, 4 MB each
        // The devices: a register read or written outside RAM, ROM and the scratchpad (return true when answered)
        std::function<bool(uint32_t address, uint32_t bytes, uint32_t &value)> deviceRead;
        std::function<bool(uint32_t address, uint32_t bytes, uint32_t value)> deviceWrite;
        std::function<bool()> irq;
        FILE *log = stderr;

        uint32_t read32(uint32_t a) override { return read(a, 4); }
        uint16_t read16(uint32_t a) override { return static_cast<uint16_t>(read(a, 2)); }
        uint8_t read8(uint32_t a) override { return static_cast<uint8_t>(read(a, 1)); }
        void write32(uint32_t a, uint32_t v) override { write(a, 4, v); }
        void write16(uint32_t a, uint16_t v) override { write(a, 2, v); }
        void write8(uint32_t a, uint8_t v) override { write(a, 1, v); }
        bool interruptPending() override { return irq && irq(); }

      private:
        uint8_t *at(uint32_t a, uint32_t bytes)
        {
            // RAM mirrored over its first 8 MB (2 MB, four times)
            if (a < 0x00800000u)
                return &ram[a & (kRamBytes - 1)];
            if (a >= kRomBase && a + bytes <= kRomBase + kRomBytes)
                return &rom[a - kRomBase];
            if (a >= kScratchBase && a + bytes <= kScratchBase + kScratchBytes)
                return &scratch[a - kScratchBase];
            // ROM1 (the DVD player's, 0x1E000000) and ROM2 (0x1E400000): the BIOS's extra images, zeros where none
            if (a >= kRom1Base && a + bytes <= kRom1Base + 2u * kRom1Bytes)
                return &rom12[a - kRom1Base];
            return nullptr;
        }
        uint32_t read(uint32_t a, uint32_t bytes)
        {
            if (const uint8_t *p = at(a, bytes))
            {
                uint32_t v = 0;
                for (uint32_t i = 0; i < bytes; ++i)
                    v |= static_cast<uint32_t>(p[i]) << (8 * i);
                return v;
            }
            uint32_t v = 0;
            if (deviceRead && deviceRead(a, bytes, v))
                return v;
            unknown(a, bytes, false, 0);
            return 0;
        }
        void write(uint32_t a, uint32_t bytes, uint32_t v)
        {
            if ((a >= kRomBase && a < kRomBase + kRomBytes) || (a >= kRom1Base && a < kRom1Base + 2u * kRom1Bytes))
                return; // the ROMs
            if (uint8_t *p = at(a, bytes))
            {
                for (uint32_t i = 0; i < bytes; ++i)
                    p[i] = static_cast<uint8_t>(v >> (8 * i));
                return;
            }
            if (deviceWrite && deviceWrite(a, bytes, v))
                return;
            unknown(a, bytes, true, v);
        }
        void unknown(uint32_t a, uint32_t bytes, bool write, uint32_t v)
        {
            if (seen_.insert(a).second && log)
                std::fprintf(log, "[bench-iop] no device at 0x%08x (%u bytes, %s%s0x%x)\n", a, bytes,
                             write ? "write" : "read", write ? " " : "", write ? v : 0u);
        }
        std::set<uint32_t> seen_;
    };
}

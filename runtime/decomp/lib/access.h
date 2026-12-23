// SPDX-License-Identifier: MIT
// Guest memory for the routines written from generated code (sdk_libmpeg.cpp, cxxrt_gcc.cpp, ...: TMB's, in the
// lifter's form): every load and store the original makes, as the generated code makes it (bozo::load/store through
// the memory map), but through Call only (docs/specs/shared-decomp.md, section 5):
//
// - RAM (its uncached and kernel mirrors) and the scratchpad: Call::read and Call::write (each store reported to the
//   port; a native block found through the port's g_nativeAt);
// - anything else, a device register (the IPU's IPU_CMD/IPU_CTRL/IPU_TOP and FIFOs, the DMAC's channels): the port's
//   io hooks (Call::ioRead, ioWrite, ioRead128, ioWrite128; by default the engine's memory map, as the generated code
//   reaches them).
//
// The address decides at run time, as in the generated code: a routine reaches a register through a pointer it was
// given as well as through a constant.
#pragma once

#include "bozo/decomp/call.h"

#include <cstdint>

namespace bozo::decomp::lib::access
{
    inline uint64_t sx(uint32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); }
    inline int64_t sd(uint64_t v) { return static_cast<int64_t>(v); }

    // RAM or the scratchpad (what Call's views reach), after folding the mirrors as bozo::decomp::at does.
    inline bool isMemory(uint32_t address, uint32_t size)
    {
        uint32_t a = address;
        if (a >= 0x20000000u && a < 0x40000000u)
            a &= 0x0FFFFFFFu;
        else if (a >= 0x80000000u && a < 0xC0000000u)
            a &= 0x1FFFFFFFu;
        if (a + size <= bozo::kRamSize && a + size >= a)
            return true;
        return a - bozo::kScratchpadAt <= bozo::kScratchpadSize - size;
    }

    // lb/lbu/lh/lhu/lw/lwu/ld/lwc1 (T: the access's width) and sb/sh/sw/sd/swc1.
    template <typename T>
    inline T ld(const Call &call, uint32_t address)
    {
        if (isMemory(address, sizeof(T)))
            return call.read<T>(address);
        return static_cast<T>(call.ioRead(address, sizeof(T)));
    }
    template <typename T>
    inline void st(const Call &call, uint32_t address, T value)
    {
        if (isMemory(address, sizeof(T)))
            call.write<T>(address, value);
        else
            call.ioWrite(address, sizeof(T), static_cast<uint64_t>(value));
    }
    // lq and sq: the 16 bytes at the address with its low 4 bits cleared.
    inline void ld128(const Call &call, uint32_t address, void *out)
    {
        if (isMemory(address & ~15u, 16))
            call.readQuad(address, out);
        else
            call.ioRead128(address & ~15u, out);
    }
    inline void st128(const Call &call, uint32_t address, const void *in)
    {
        if (isMemory(address & ~15u, 16))
            call.writeQuad(address, in);
        else
            call.ioWrite128(address & ~15u, in);
    }
}

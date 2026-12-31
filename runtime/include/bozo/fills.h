// SPDX-License-Identifier: MIT
// Guest RAM filled by a device after the call that asked for it. With the bench's IOP (PS2X_BENCH_IOP) a game's own
// disc library reads as the console does: sceCdRead returns at once and the sectors come later, by SIF DMA from the
// IOP. A port that looks at what was read (a pack of replacements found by the data it was made from) asks here to be
// told once every byte of the buffer has come, instead of looking at it when sceCdRead returns.
#pragma once

#include <cstdint>
#include <functional>

namespace bozo::fills
{
#if BOZO_BENCH
    // Whether a device in this run writes the EE's RAM later than the call that asked for it (the bench's IOP).
    // False: whatever a call reads is in memory when it returns (BozoEngine's own libraries).
    bool deviceWrites();
    void setDeviceWrites(bool on);
    // `done` called once, when every byte of [address, address + bytes) of the EE's RAM has been written by the
    // device since this call (any RAM address: kseg0, uncached or not). Nothing happens without deviceWrites().
    void watch(uint32_t address, uint32_t bytes, std::function<void()> done);
    // A device's write of the EE's RAM (the bench's IOP: each SIF0 transfer).
    void wrote(uint32_t address, uint32_t bytes);
#else
    // (31/12, the bench's seam) a player's build: no device writes later than its call (fills.cpp is the bench's only)
    inline bool deviceWrites() { return false; }
    inline void setDeviceWrites(bool) {}
    inline void watch(uint32_t, uint32_t, std::function<void()>) {}
    inline void wrote(uint32_t, uint32_t) {}
#endif
}

// SPDX-License-Identifier: MIT
// The EE's main RAM size: the console's 32 MB, or more when the port asks for it (CMake BOZO_EE_RAM_MB: 64 or 128, as a
// development kit's 128). The game's own addresses stay below 32 MB; the rest is the port's, for what it adds beside
// the game (more players, their models). Every user of the size (the generated code's fast path, the flat space, save
// states, netplay's hashes and transfers) takes it from here.
#pragma once

#include <cstdint>

#ifndef BOZO_EE_RAM_MB
#define BOZO_EE_RAM_MB 32
#endif
static_assert(BOZO_EE_RAM_MB == 32 || BOZO_EE_RAM_MB == 64 || BOZO_EE_RAM_MB == 128, "BOZO_EE_RAM_MB: 32, 64 or 128");

namespace bozo
{
    constexpr uint32_t kRamSize = uint32_t(BOZO_EE_RAM_MB) * 1024u * 1024u;
    constexpr uint32_t kRamMask = kRamSize - 1u;          // a RAM address taken modulo its size
    constexpr uint32_t kConsoleRamSize = 0x2000000u;      // the console's 32 MB: the game's own addresses
}

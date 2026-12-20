// SPDX-License-Identifier: MIT
// The engine's entry points a shared routine reaches through Port's defaults (kernel calls, COP0, interrupts, I/O
// registers, VU0's control registers, a thread's leave): the decomp tests link no runtime, so they are answered here, the same in every
// run. Included once per test executable.
#pragma once

#include "bozo/context.h"

#include <cstdint>

namespace
{
    uint32_t g_answers = 0;
    uint8_t g_wild[0x10000];
}
void bozo_syscall(uint8_t *, R5900Context *ctx, Runtime *, uint32_t code)
{
    ctx->r[2].ud[0] = (code + ctx->r[3].uw[0] + ++g_answers) % 3;
}
uint32_t bozo_cop0_read(R5900Context *, Runtime *, uint32_t reg) { return reg * 0x1001u; }
void bozo_cop0_write(R5900Context *, Runtime *, uint32_t, uint32_t) {}
void bozo_set_interrupts(uint8_t *, R5900Context *, Runtime *, bool) {}
void bozo_break(uint8_t *, R5900Context *, Runtime *, uint32_t) {}
void bozo_leave(uint8_t *, R5900Context *ctx, Runtime *, uint32_t pc)
{
    ctx->leaving = 1;
    ctx->pc = pc;
}
uint8_t *bozo_memory_slow(uint8_t *, Runtime *, uint32_t address, uint32_t, bool) { return g_wild + (address & 0xFFF0u); }
uint64_t bozo_io_read(R5900Context *, Runtime *, uint32_t address, uint32_t) { return address * 3u; }
void bozo_io_write(R5900Context *, Runtime *, uint32_t, uint32_t, uint64_t) {}
void bozo_io_write128(R5900Context *, Runtime *, uint32_t, const uint64_t *) {}
void bozo_io_read128(R5900Context *, Runtime *, uint32_t address, uint64_t *out) { out[0] = out[1] = address; }
uint32_t bozo_vu0_control_read(R5900Context *, Runtime *, uint32_t reg) { return reg * 0x101u; }
void bozo_vu0_control_write(R5900Context *, Runtime *, uint32_t, uint32_t) {}

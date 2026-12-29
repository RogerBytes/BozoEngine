// SPDX-License-Identifier: MIT
// The bench IOP processor: an interrupt arriving between a jump and its delay slot. EPC must be the jump with BD set
// (the return runs the jump again); with EPC on the delay slot the jump's target would be lost and the code would run
// on past the loop (what made the BIOS's idle thread fall into the next function).
#include "iop_bus.h"
#include "iop_cpu.h"
#include <cstdio>
using namespace bozo::bench_iop;
int main()
{
    MemoryBus bus;
    bus.log = nullptr;
    bool line = false;
    bus.irq = [&] { return line; };
    const uint32_t prog[] = {0x0BF00000u, 0u}; // j 0xBFC00000 (itself); nop
    for (unsigned i = 0; i < 2; i++)
        for (int b = 0; b < 4; b++)
            bus.rom[i * 4 + b] = (prog[i] >> (8 * b)) & 0xFF;
    Cpu c(bus);
    c.cop0[Cpu::kSr] = 0x00400401u; // BEV, IM2, IEc
    c.step();                       // the jump: its delay slot is next
    line = true;
    c.step(); // the interrupt, taken before the delay slot
    const bool ok = c.cop0[Cpu::kEpc] == 0xBFC00000u && (c.cop0[Cpu::kCause] & 0x80000000u) && c.pc == 0xBFC00180u;
    std::printf("epc=%08x cause=%08x pc=%08x %s\n", c.cop0[Cpu::kEpc], c.cop0[Cpu::kCause], c.pc, ok ? "OK" : "FAIL");
    return ok ? 0 : 1;
}

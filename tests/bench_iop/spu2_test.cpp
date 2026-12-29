// SPDX-License-Identifier: MIT
// The bench IOP's sound processor: the interpolation table (its checksum against the published table), a voice
// playing two ADPCM blocks to its end (ENDX set, the envelope stopped), the interrupt when the voice reaches IRQA,
// and a DMA channel 4 transfer of 512 halfwords ending after 512 x 24 IOP cycles in two blocks.
#include "iop_bus.h"
#include "iop_dma.h"
#include "iop_spu2.h"

#include <cstdio>

using namespace bozo::bench_iop;

int main()
{
    int fails = 0;
    const auto check = [&](bool ok, const char *what) {
        std::printf("%s: %s\n", ok ? "OK" : "FAIL", what);
        fails += ok ? 0 : 1;
    };
    uint32_t h = 0;
    for (const auto &row : Spu2::interpolationTable())
        for (int16_t v : row)
            h = h * 31u + static_cast<uint16_t>(v);
    check(h == 0xc861c9c0u, "the interpolation table");

    MemoryBus bus;
    bus.log = nullptr;
    int irqs = 0;
    Dma dma(bus, [] {});
    dma.log = nullptr;
    Spu2 spu(bus, dma, [&] { ++irqs; });
    spu.log = nullptr;
    uint64_t cycle = 0;
    const auto w = [&](uint32_t reg, uint16_t v) { spu.write(0x1f900000u + reg, 2, v, cycle); };
    const auto r = [&](uint32_t reg) {
        uint32_t v = 0;
        spu.read(0x1f900000u + reg, 2, v, cycle);
        return v;
    };
    // two blocks at 0x5000: the first plain, the second with the loop-end flag (no loop: the voice stops)
    w(0x1A8, 0x0000);
    w(0x1AA, 0x5000);
    for (int i = 0; i < 16; ++i)
        w(0x1AC, i == 8 ? 0x0100 : static_cast<uint16_t>(i == 0 ? 0x0000 : 0x1111 * (i & 7)));
    w(0x19C, 0x0000);
    w(0x19E, 0x5008); // IRQA: the second block
    w(0x19A, 0x0040); // ATTR: the interrupt on
    w(0x1C0, 0x0000);
    w(0x1C2, 0x5000); // voice 0's start
    w(0x004, 0x1000); // pitch: a sample a tick
    w(0x006, 0x00FF); // ADSR1: a fast attack
    w(0x008, 0x1FC0); // ADSR2
    w(0x1A0, 0x0001); // key on voice 0
    for (cycle = 0; cycle < 768u * 200u; cycle += 768u)
        spu.advance(cycle);
    check((r(0x340) & 1u) != 0, "ENDX set at the voice's end");
    check(r(0x00A) == 0, "the envelope stopped (ENVX 0)");
    check(irqs >= 1, "the interrupt at IRQA");
    check((r(0x7C2) & 4u) != 0, "the interrupt's core in the S/PDIF info");

    // DMA channel 4, 512 halfwords from IOP RAM to sound memory at 0x10000
    for (uint32_t i = 0; i < 1024; i += 2)
        bus.write16(0x40000u + i, static_cast<uint16_t>(i / 2));
    w(0x1A8, 0x0001);
    w(0x1AA, 0x0000);
    dma.deviceStarted = [&](int ch) { spu.dmaStarted(ch, cycle); };
    const uint64_t start = cycle;
    dma.write(0x1f8010f0u, 0x00080000u);   // DPCR: channel 4 on
    dma.write(0x1f8010c0u, 0x40000u);      // MADR
    dma.write(0x1f8010c4u, 0x00100010u);   // BCR: 16 blocks of 16 words
    dma.write(0x1f8010c8u, 0x01000201u);   // CHCR: to the device, start
    spu.advance(start + 512u * 24u - 1u);
    const bool busyBefore = dma.busy(4);
    spu.advance(start + 512u * 24u);
    check(busyBefore && !dma.busy(4), "DMA 4 done at 512 x 24 cycles");
    w(0x1A8, 0x0001);
    w(0x1AA, 0x01FF);
    check(r(0x1AC) == 0x1FF, "the transferred data in sound memory");
    return fails ? 1 : 0;
}

// SPDX-License-Identifier: MIT
// The bench's IOP, booted alone from a PS2 BIOS (bench-only, a development check): the processor runs the BIOS's IOP
// reset code and logs each hardware register it reaches that no device answers yet, and where it stops.
//   boot_test <bios.bin> [cycles]
#include "iop_bus.h"
#include "iop_cpu.h"
#include "iop_devices.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>

using namespace bozo::bench_iop;

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "boot_test <bios.bin> [cycles]\n");
        return 2;
    }
    MemoryBus bus;
    std::ifstream f(argv[1], std::ios::binary);
    std::vector<uint8_t> bios((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (bios.empty())
    {
        std::fprintf(stderr, "no BIOS read from %s\n", argv[1]);
        return 1;
    }
    std::copy(bios.begin(), bios.begin() + std::min<size_t>(bios.size(), bus.rom.size()), bus.rom.begin());
    Devices devices(bus);
    if (const char *e = std::getenv("IOP_MSFLG"))
        devices.msflg = static_cast<uint32_t>(std::strtoul(e, nullptr, 0));
    Cpu cpu(bus);
    const uint64_t cycles = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 50'000'000ull;
    std::map<uint32_t, uint64_t> hot; // where the processor spends its time (a loop waiting on a device)
    for (uint64_t i = 0; i < cycles; ++i)
    {
        if ((i & 0xFFFFF) == 0)
            ++hot[cpu.pc];
        cpu.step();
        devices.advance(cpu.cycle);
    }
    std::fprintf(stderr, "[bench-iop] after %llu cycles: pc 0x%08x, sr 0x%08x, cause 0x%08x\n",
                 static_cast<unsigned long long>(cpu.cycle), cpu.pc, cpu.cop0[Cpu::kSr], cpu.cop0[Cpu::kCause]);
    for (const auto &[pc, n] : hot)
        if (n > 2)
            std::fprintf(stderr, "[bench-iop] pc 0x%08x sampled %llu times (code %08x)\n", pc, static_cast<unsigned long long>(n),
                         bus.read32(pc & 0x1FFFFFFFu));
    if (const char *e = std::getenv("IOP_DUMP"))
    {
        std::ofstream o(e, std::ios::binary);
        o.write(reinterpret_cast<const char *>(bus.ram.data()), static_cast<std::streamsize>(bus.ram.size()));
    }
    std::fprintf(stderr, "[bench-iop] SIF: smflg 0x%x smcom 0x%x\n", devices.smflg, devices.smcom);
    return 0;
}

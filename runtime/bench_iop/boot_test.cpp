// SPDX-License-Identifier: MIT
// The bench's IOP, booted alone from a PS2 BIOS (bench-only, a development check): the processor runs the BIOS's IOP
// reset code and logs each hardware register it reaches that no device answers yet, and where it stops.
//   boot_test <bios.bin> [cycles]
// IOP_MSFLG sets the EE's SIF flags (0x10000: the EE's SIF is up, as the EE's kernel sets it at its boot).
// IOP_SIFTEST=1 then plays the EE's side of the SIF command layer once the IOP's is up: the EE's set-up command
// (SIF_CMD_INIT_CMD) and an RPC bind to the BIOS's LOADFILE server (0x80000006), and logs what the IOP sends back.
// IOP_DUMP=<file> writes the IOP's RAM at the end.
#include "iop_bus.h"
#include "iop_cpu.h"
#include "iop_devices.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <vector>

using namespace bozo::bench_iop;

namespace
{
    struct Machine
    {
        MemoryBus bus;
        Devices devices{bus};
        Cpu cpu{bus};
        // IOP_TRACE=<from>:<count>: every instruction in that cycle range (a development aid)
        uint64_t traceFrom = ~0ull, traceTo = 0;
        uint64_t timeline = 0; // IOP_TIMELINE=<n>: where the processor is every n cycles
        std::map<uint32_t, uint64_t> hot; // where the processor spends its time (a loop waiting on a device)

        void run(uint64_t cycles)
        {
            devices.clock = &cpu.cycle;
            devices.nextDue = 0;
            for (uint64_t i = 0; i < cycles; ++i)
            {
                if ((cpu.cycle & 0xFFFFF) == 0)
                    ++hot[cpu.pc];
                if (timeline && cpu.cycle % timeline == 0)
                    std::fprintf(stderr, "[timeline] %llu pc %08x ra %08x sp %08x istat %s\n", static_cast<unsigned long long>(cpu.cycle),
                                 cpu.pc, cpu.gpr[31], cpu.gpr[29], "");
                if (cpu.cycle >= traceFrom && cpu.cycle < traceTo)
                    std::fprintf(stderr, "[trace] %llu pc %08x op %08x v0 %08x a0 %08x a1 %08x sp %08x ra %08x sr %08x\n",
                                 static_cast<unsigned long long>(cpu.cycle), cpu.pc, bus.read32(cpu.pc & 0x1FFFFFFFu),
                                 cpu.gpr[2], cpu.gpr[4], cpu.gpr[5], cpu.gpr[29], cpu.gpr[31], cpu.cop0[Cpu::kSr]);
                devices.sync(cpu.cycle);
                cpu.step();
            }
            devices.advance(cpu.cycle);
        }
        // Runs until `done` holds (checked every 64k cycles) or `limit` cycles have passed; true if it held.
        template <class F> bool runUntil(F done, uint64_t limit)
        {
            for (uint64_t n = 0; n < limit; n += 0x10000)
            {
                if (done())
                    return true;
                run(0x10000);
            }
            return done();
        }
        // The EE sends one SIF command packet to the IOP's command buffer `iopBuf` (the packet's last transfer: the
        // IOP's tag ends the chain, as the EE's sceSifSendCmd asks with SIF_DMA_INT_O and SIF_DMA_ERT).
        void eeSendCmd(uint32_t iopBuf, std::vector<uint32_t> packet)
        {
            while (packet.size() % 4)
                packet.push_back(0);
            std::vector<uint32_t> words = {(iopBuf & 0x00FFFFFFu) | 0xC0000000u, static_cast<uint32_t>(packet.size()), 0, 0};
            words.insert(words.end(), packet.begin(), packet.end());
            devices.dma.eeSend(words.data(), words.size());
        }
    };

    // A SIF command header: psize (bits 0-7) and dsize (8-31), the extra data's destination, the command id, opt
    std::vector<uint32_t> header(uint32_t psize, uint32_t cid) { return {psize & 0xFFu, 0u, cid, 0u}; }
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "boot_test <bios.bin> [cycles]\n");
        return 2;
    }
    auto m = std::make_unique<Machine>();
    std::ifstream f(argv[1], std::ios::binary);
    std::vector<uint8_t> bios((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (bios.empty())
    {
        std::fprintf(stderr, "no BIOS read from %s\n", argv[1]);
        return 1;
    }
    std::copy(bios.begin(), bios.begin() + std::min<size_t>(bios.size(), m->bus.rom.size()), m->bus.rom.begin());
    if (const char *e = std::getenv("IOP_TRACE"))
    {
        char *end = nullptr;
        m->traceFrom = std::strtoull(e, &end, 0);
        m->traceTo = m->traceFrom + (end && *end == ':' ? std::strtoull(end + 1, nullptr, 0) : 1000);
    }
    if (const char *e = std::getenv("IOP_TIMELINE"))
        m->timeline = std::strtoull(e, nullptr, 0);
    if (const char *e = std::getenv("IOP_DISC")) // a made-up DVD of that many sectors (each filled with its number)
    {
        Disc disc;
        disc.sectors = static_cast<uint32_t>(std::strtoul(e, nullptr, 0));
        disc.read = [](uint32_t lsn, uint8_t *out) {
            for (int i = 0; i < 2048; ++i)
                out[i] = static_cast<uint8_t>(lsn + i);
            return true;
        };
        m->devices.cdvd.insert(disc);
        setenv("PS2X_BENCH_IOP_CDLOG", "1", 1);
    }
    if (const char *e = std::getenv("IOP_MSFLG"))
        m->devices.msflg = static_cast<uint32_t>(std::strtoul(e, nullptr, 0));
    const uint64_t cycles = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 50'000'000ull;

    int status = 0;
    if (std::getenv("IOP_SIFTEST"))
    {
        constexpr uint32_t kEePktBuf = 0x00100000u, kEeClient = 0x00100400u; // the EE's buffers (EE addresses)
        std::vector<std::pair<std::pair<uint32_t, uint32_t>, std::vector<uint32_t>>> received;
        m->devices.dma.eeReceive = [&](uint32_t lo, uint32_t hi, std::vector<uint32_t> data) {
            std::fprintf(stderr, "[bench-iop] SIF0 to the EE: tag %08x_%08x (%u qwords to 0x%08x%s), %zu words:", hi, lo,
                         lo & 0xFFFFu, hi, (lo & 0x80000000u) ? ", interrupt" : "", data.size());
            for (size_t i = 0; i < data.size() && i < 12; ++i)
                std::fprintf(stderr, " %08x", data[i]);
            std::fprintf(stderr, "\n");
            received.push_back({{lo, hi}, std::move(data)});
        };
        // 1. the IOP's command layer is up (SIF_STAT_CMDINIT), its buffer in SMCOM
        if (!m->runUntil([&] { return (m->devices.smflg & 0x20000u) != 0; }, cycles))
        {
            std::fprintf(stderr, "[bench-iop] SIFTEST: the IOP's command layer never came up (smflg 0x%x)\n", m->devices.smflg);
            return 1;
        }
        const uint32_t iopBuf = m->devices.smcom;
        std::fprintf(stderr, "[bench-iop] SIFTEST: command layer up at cycle %llu, buffer 0x%x, SIF1 armed: %s\n",
                     static_cast<unsigned long long>(m->cpu.cycle), iopBuf, m->devices.dma.busy(10) ? "yes" : "no");
        // 2. SIF_CMD_INIT_CMD (0x80000002), opt 0: the EE's receive buffer
        auto init = header(20, 0x80000002u);
        init.push_back(kEePktBuf);
        m->eeSendCmd(iopBuf, init);
        m->run(std::getenv("IOP_WAIT") ? std::strtoull(std::getenv("IOP_WAIT"), nullptr, 10) : 1'000'000ull);
        // 2b. SIF_CMD_INIT_CMD, opt 1: the EE's RPC layer is up (the IOP's RPC servers wait for it)
        auto rpcInit = header(20, 0x80000002u);
        rpcInit[3] = 1;
        rpcInit.push_back(kEePktBuf);
        m->eeSendCmd(iopBuf, rpcInit);
        m->run(1'000'000);
        // 3. the IOP's boot ends (SIF_STAT_BOOTEND, 0x40000): its modules' servers are registered
        if (!m->runUntil([&] { return (m->devices.smflg & 0x40000u) != 0; }, cycles))
            std::fprintf(stderr, "[bench-iop] SIFTEST: the IOP's boot never ended (smflg 0x%x)\n", m->devices.smflg);
        std::fprintf(stderr, "[bench-iop] SIFTEST: boot ended at cycle %llu\n", static_cast<unsigned long long>(m->cpu.cycle));
        // 4. SIF_CMD_RPC_BIND (0x80000009) to LOADFILE (0x80000006): rec_id, pkt_addr, rpc_id, cd, sid
        auto bind = header(36, 0x80000009u);
        const char *sidEnv = std::getenv("IOP_SID");
        const uint32_t sid = sidEnv ? static_cast<uint32_t>(std::strtoul(sidEnv, nullptr, 0)) : 0x80000006u;
        bind.insert(bind.end(), {0u, kEePktBuf + 0x200u, 1u, kEeClient, sid});
        m->eeSendCmd(iopBuf, bind);
        auto bound = [&] {
            for (const auto &r : received)
                if (r.second.size() > 2 && r.second[2] == 0x80000008u)
                    return &r.second;
            return static_cast<const std::vector<uint32_t> *>(nullptr);
        };
        const bool answered = m->runUntil([&] { return bound() != nullptr; }, 50'000'000ull);
        if (!answered)
        {
            std::fprintf(stderr, "[bench-iop] SIFTEST: no answer to the bind (pc 0x%08x, SIF1 queued %zu, SIF1 busy %d)\n",
                         m->cpu.pc, m->devices.dma.sif1Queued(), m->devices.dma.busy(10));
            status = 1;
        }
        else
        {
            const auto &d = *bound();
            // the answer: SIF_CMD_RPC_END (0x80000008) with the server's address (word 9) for the client (word 7)
            const bool ok = d.size() >= 10 && d[2] == 0x80000008u && d[7] == kEeClient && d[9] != 0;
            std::fprintf(stderr, "[bench-iop] SIFTEST: %s (cid 0x%08x, client 0x%08x, server 0x%08x)\n",
                         ok ? "bind answered" : "unexpected answer", d.size() > 2 ? d[2] : 0, d.size() > 7 ? d[7] : 0,
                         d.size() > 9 ? d[9] : 0);
            status = ok ? 0 : 1;
        }
    }
    else
        m->run(cycles);

    std::fprintf(stderr, "[bench-iop] after %llu cycles: pc 0x%08x, sr 0x%08x, cause 0x%08x\n",
                 static_cast<unsigned long long>(m->cpu.cycle), m->cpu.pc, m->cpu.cop0[Cpu::kSr], m->cpu.cop0[Cpu::kCause]);
    for (const auto &[pc, n] : m->hot)
        if (n > 2)
            std::fprintf(stderr, "[bench-iop] pc 0x%08x sampled %llu times (code %08x)\n", pc, static_cast<unsigned long long>(n),
                         m->bus.read32(pc & 0x1FFFFFFFu));
    if (const char *e = std::getenv("IOP_DUMP"))
    {
        std::ofstream o(e, std::ios::binary);
        o.write(reinterpret_cast<const char *>(m->bus.ram.data()), static_cast<std::streamsize>(m->bus.ram.size()));
    }
    std::fprintf(stderr, "[bench-iop] SIF: smflg 0x%x smcom 0x%x\n", m->devices.smflg, m->devices.smcom);
    return status;
}

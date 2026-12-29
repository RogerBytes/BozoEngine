// SPDX-License-Identifier: MIT
// The bench's IOP through its EE-side services only (the engine's view): the EE's SIF command and RPC set-up and an
// RPC bind, played as the EE's libraries do it with the kernel's SIF calls (sceSifSetDChain, sceSifGetReg,
// sceSifSetDma) and the DMAC interrupt of SIF0. The bind to the BIOS's LOADFILE server must come back with the
// server's address.
//   iop_sif_test <bios.bin>
#include "iop.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

using namespace bozo::bench_iop;

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "iop_sif_test <bios.bin>\n");
        return 2;
    }
    std::ifstream f(argv[1], std::ios::binary);
    const std::vector<uint8_t> bios((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (bios.empty())
        return 2;

    std::vector<uint8_t> ee(32u << 20, 0);
    constexpr uint32_t kPktBuf = 0x00100000u, kSend = 0x00101000u, kClient = 0x00100400u;
    std::vector<uint32_t> cids; // the commands the IOP sent, in order
    Iop *iopPtr = nullptr;
    EeSide side;
    side.write = [&](uint32_t a, const void *d, uint32_t n) {
        if (a + n > ee.size()) { std::printf("SIF0 write outside the EE memory: 0x%08x (%u bytes)\n", a, n); return; }
        std::memcpy(&ee[a], d, n);
    };
    side.read = [&](uint32_t a, void *d, uint32_t n) { std::memcpy(d, &ee[a], n); };
    side.dmacIrq = [&](uint32_t ch) {
        if (ch != 5)
            return;
        // the EE's command handler: the packet in its buffer, then the channel armed again
        uint32_t cid = 0;
        std::memcpy(&cid, &ee[kPktBuf + 8], 4);
        cids.push_back(cid);
        iopPtr->setDChain();
    };
    Iop iop(bios, side);
    iop.log = nullptr;
    iopPtr = &iop;
    iop.setDChain();

    uint64_t ee_cycle = 0;
    auto runUntil = [&](auto done, uint64_t limit) {
        for (uint64_t n = 0; n < limit && !done(); n += 80000)
            iop.advanceTo(ee_cycle += 80000);
        return done();
    };
    auto send = [&](std::vector<uint32_t> pkt) {
        std::memcpy(&ee[kSend], pkt.data(), 4 * pkt.size());
        const Iop::Transfer t{kSend, iop.getReg(2), static_cast<uint32_t>(4 * pkt.size()), 0x44u}; // ERT | INT_O
        iop.setDma(&t, 1);
    };
    if (!runUntil([&] { return (iop.getReg(4) & 0x20000u) != 0; }, 400'000'000ull))
    {
        std::printf("FAIL: the IOP's command layer never came up\n");
        return 1;
    }
    send({20u, 0u, 0x80000002u, 0u, kPktBuf}); // SIF_CMD_INIT_CMD, opt 0
    runUntil([] { return false; }, 8'000'000ull);
    send({20u, 0u, 0x80000002u, 1u, kPktBuf}); // opt 1: the RPC layer
    runUntil([] { return false; }, 8'000'000ull);
    send({36u, 0u, 0x80000009u, 0u, 0u, kPktBuf + 0x200u, 1u, kClient, 0x80000006u}); // bind LOADFILE
    const bool answered = runUntil([&] { return !cids.empty() && cids.back() == 0x80000008u; }, 400'000'000ull);
    uint32_t sd = 0, cd = 0;
    std::memcpy(&cd, &ee[kPktBuf + 28], 4);
    std::memcpy(&sd, &ee[kPktBuf + 36], 4);
    const bool ok = answered && cd == kClient && sd != 0;
    std::printf("commands from the IOP:");
    for (uint32_t c : cids)
        std::printf(" %08x", c);
    std::printf("\nbind: client %08x server %08x (IOP cycle %llu) %s\n", cd, sd, static_cast<unsigned long long>(iop.cycle()),
                ok ? "OK" : "FAIL");
    return ok ? 0 : 1;
}

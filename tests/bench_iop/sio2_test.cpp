// SPDX-License-Identifier: MIT
// The bench IOP's controller ports: a digital pad poll on port 1 (mode 0x41, 0x5a, the buttons), the same on port 2
// (nothing there: 0xff, port 2 missing in the status), and the memory card's geometry on port 1 (512-byte pages,
// 16-page blocks, the card's page count and their XOR), with the interrupt raised at the transfer's start.
#include "iop_bus.h"
#include "iop_dma.h"
#include "iop_sio2.h"

#include <cstdio>
#include <vector>

using namespace bozo::bench_iop;

int main()
{
    int fails = 0;
    const auto check = [&](bool ok, const char *what) {
        std::printf("%s: %s\n", ok ? "OK" : "FAIL", what);
        fails += ok ? 0 : 1;
    };
    MemoryBus bus;
    bus.log = nullptr;
    Dma dma(bus, [] {});
    int irqs = 0;
    Sio2 sio(bus, dma, [&] { ++irqs; });
    const char *cardPath = "/tmp/sio2_test_card.ps2";
    {
        std::FILE *f = std::fopen(cardPath, "wb");
        std::vector<char> zeros(8650752, 0);
        std::fwrite(zeros.data(), zeros.size(), 1, f);
        std::fclose(f);
    }
    check(sio.openCard(cardPath), "the card opened");
    const auto exchange = [&](uint32_t port, std::vector<uint8_t> bytes) {
        sio.write(0x1f808200u, 4, port | (static_cast<uint32_t>(bytes.size()) << 8));
        for (uint8_t b : bytes)
            sio.write(0x1f808260u, 1, b);
        sio.write(0x1f808268u, 4, 1);
        std::vector<uint8_t> out;
        for (size_t i = 0; i < bytes.size(); ++i)
        {
            uint32_t v = 0;
            sio.read(0x1f808264u, 1, v);
            out.push_back(static_cast<uint8_t>(v));
        }
        return out;
    };
    auto pad = exchange(0, {0x01, 0x42, 0x00, 0x00, 0x00});
    check(pad == std::vector<uint8_t>{0xff, 0x41, 0x5a, 0xff, 0xff}, "a digital pad poll on port 1");
    check(irqs == 1, "the interrupt at the transfer's start");
    sio.write(0x1f808280u, 4, 1);
    auto none = exchange(1, {0x01, 0x42, 0x00, 0x00, 0x00});
    uint32_t stat = 0;
    sio.read(0x1f80826cu, 4, stat);
    check(none == std::vector<uint8_t>{0xff, 0xff, 0xff, 0xff, 0xff} && (stat & 0x2D000u) == 0x2D000u, "nothing on port 2");
    auto specs = exchange(0, {0x81, 0x26, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    // 16384 pages: 00 40 00 00; XOR 0x12 ^ 0x40 = 0x52
    check(specs == std::vector<uint8_t>{0x00, 0x00, 0x2b, 0x00, 0x02, 0x10, 0x00, 0x00, 0x40, 0x00, 0x00, 0x52}, "the card's geometry");
    std::remove(cardPath);
    return fails ? 1 : 0;
}

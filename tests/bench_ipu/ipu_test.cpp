// SPDX-License-Identifier: MIT
// The bench's IPU (BOZO_BENCH): FDEC reads the stream's next 32 bits without taking them; BDEC decodes an intra
// macroblock whose six blocks hold only a zero DC difference (the DC predictors reset to 128) into 384 samples of 128,
// handed out through channel 3; its end raises the IPU's interrupt (INTC 8).
#include "../../runtime/bench_ipu/ipu_device.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

using namespace bozo::bench_ipu;

namespace
{
    std::vector<uint8_t> ram(1u << 20);
    std::map<std::pair<uint64_t, uint64_t>, std::pair<uint32_t, std::function<void(uint64_t)>>> events;
    std::map<uint32_t, std::pair<uint64_t, uint64_t>> byKey;
    uint64_t order = 0, now = 0;
    int intc = 0, dmac3 = 0;

    void runUntil(uint64_t until)
    {
        while (!events.empty() && events.begin()->first.first <= until)
        {
            auto it = events.begin();
            const uint64_t due = it->first.first;
            auto fn = it->second.second;
            byKey.erase(it->second.first);
            events.erase(it);
            now = due;
            fn(due);
        }
        now = until;
    }

    struct Bits
    {
        std::vector<uint8_t> bytes;
        uint32_t n = 0;
        void put(const char *s)
        {
            for (; *s; ++s, ++n)
            {
                if (n % 8 == 0)
                    bytes.push_back(0);
                if (*s == '1')
                    bytes.back() |= static_cast<uint8_t>(0x80u >> (n % 8));
            }
        }
    };
}

int main()
{
    int fails = 0;
    const auto check = [&](bool ok, const char *what) {
        std::printf("%s: %s\n", ok ? "OK" : "FAIL", what);
        fails += ok ? 0 : 1;
    };
#ifdef _WIN32
    _putenv("PS2X_BENCH_IPU=1");
#else
    setenv("PS2X_BENCH_IPU", "1", 1);
#endif
    check(enabled(), "on with PS2X_BENCH_IPU=1");
    Host host;
    host.memory = [](uint32_t a) { return ram.data() + (a & 0xFFFF0u); };
    host.schedule = [](uint32_t key, uint64_t due, std::function<void(uint64_t)> fn) {
        if (auto old = byKey.find(key); old != byKey.end())
        {
            events.erase(old->second);
            byKey.erase(old);
        }
        const auto id = std::make_pair(due, order++);
        events[id] = {key, std::move(fn)};
        byKey[key] = id;
    };
    host.cancel = [](uint32_t key) {
        if (auto old = byKey.find(key); old != byKey.end())
        {
            events.erase(old->second);
            byKey.erase(old);
        }
    };
    host.dmacIrq = [](uint32_t ch) { dmac3 += ch == 3; };
    host.intcIrq = [](uint32_t cause) { intc += cause == 8; };
    attach(host);

    // the stream: a 32-bit word FDEC sees, then the macroblock: per luma block the DC size code 100 (size 0) and the
    // end of block 10, per chroma block 00 and 10; then ones (no start code follows)
    Bits s;
    s.put("10100101101001011010010110100101"); // 0xA5A5A5A5
    for (int b = 0; b < 4; ++b)
        s.put("10010");
    for (int b = 0; b < 2; ++b)
        s.put("0010");
    while (s.bytes.size() < 64)
        s.put("1");
    write(0x10002010, 4, 0, now);          // CTRL: MPEG-2, IDP 0
    write(0x10002000, 4, 0x00000000, now); // BCLR
    for (size_t q = 0; q < s.bytes.size(); q += 16)
    {
        uint64_t v[2];
        std::memcpy(v, s.bytes.data() + q, 16);
        fifoWrite(0x10007010, v, now);
    }
    write(0x10002000, 4, 0x40000000, now); // FDEC
    runUntil(now + 100);
    check(static_cast<uint32_t>(read(0x10002000, 4, now)) == 0xA5A5A5A5u, "FDEC: the next 32 bits");
    check((read(0x10002010, 4, now) & 0x80000000u) == 0, "FDEC done (CTRL busy clear)");

    // channel 3: the 48 quadwords of the macroblock at 0x1000
    write(0x1000B010, 4, 0x1000, now);
    write(0x1000B020, 4, 48, now);
    write(0x1000B000, 4, 0x100, now);
    const int intcBefore = intc;
    write(0x10002000, 4, 0x2C000020, now); // BDEC: skip the 32 bits, intra, DC reset, QSC 0
    runUntil(now + 1000000);
    bool flat = true;
    for (int k = 0; k < 384; ++k)
    {
        int16_t v;
        std::memcpy(&v, ram.data() + 0x1000 + 2 * k, 2);
        flat = flat && v == 128;
    }
    check(flat, "BDEC: 384 samples of 128");
    check(dmac3 == 1, "channel 3 ended once");
    check(intc > intcBefore && (read(0x10002010, 4, now) & 0x80000000u) == 0, "BDEC done, INTC 8 raised");
    return fails ? 1 : 0;
}

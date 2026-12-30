// SPDX-License-Identifier: MIT
#include "bozo/fills.h"

#include "bozo/ram_size.h"

#include <algorithm>
#include <deque>
#include <vector>

namespace bozo::fills
{
    namespace
    {
        constexpr uint32_t kGrain = 16; // the SIF's unit: a quadword

        struct Watch
        {
            uint32_t start = 0, bytes = 0, missing = 0;
            std::vector<bool> filled; // a flag a quadword
            std::function<void()> done;
        };

        bool g_on = false;
        std::deque<Watch> g_watches;
        constexpr size_t kMostWatches = 256; // reads never filled (a read the game gave up on) are dropped, oldest first

        bool ramOffset(uint32_t address, uint32_t &offset)
        {
            const uint32_t physical = address & 0x1FFFFFFFu; // kseg0/kseg1 and the uncached views of RAM
            if (physical >= kRamSize)
                return false;
            offset = physical;
            return true;
        }
    }

    bool deviceWrites() { return g_on; }

    void setDeviceWrites(bool on)
    {
        g_on = on;
        if (!on)
            g_watches.clear();
    }

    void watch(uint32_t address, uint32_t bytes, std::function<void()> done)
    {
        uint32_t start = 0;
        if (!g_on || !bytes || !done || !ramOffset(address, start) || bytes > kRamSize - start)
            return;
        Watch w;
        w.start = start;
        w.bytes = bytes;
        w.missing = (bytes + kGrain - 1) / kGrain;
        w.filled.assign(w.missing, false);
        w.done = std::move(done);
        g_watches.push_back(std::move(w));
        if (g_watches.size() > kMostWatches)
            g_watches.pop_front();
    }

    void wrote(uint32_t address, uint32_t bytes)
    {
        uint32_t start = 0;
        if (g_watches.empty() || !bytes || !ramOffset(address, start))
            return;
        const uint64_t end = static_cast<uint64_t>(start) + bytes;
        std::vector<std::function<void()>> ended;
        for (auto it = g_watches.begin(); it != g_watches.end();)
        {
            Watch &w = *it;
            const uint64_t from = std::max<uint64_t>(start, w.start), to = std::min<uint64_t>(end, uint64_t(w.start) + w.bytes);
            if (from < to)
                for (uint64_t q = (from - w.start) / kGrain; q <= (to - 1 - w.start) / kGrain; ++q)
                    if (!w.filled[q])
                    {
                        w.filled[q] = true;
                        --w.missing;
                    }
            if (w.missing == 0)
            {
                ended.push_back(std::move(w.done));
                it = g_watches.erase(it);
            }
            else
                ++it;
        }
        for (auto &done : ended) // after the list is settled: a callback may watch again
            done();
    }
}

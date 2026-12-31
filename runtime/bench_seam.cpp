// SPDX-License-Identifier: MIT
// (31/12, the bench's seam: bozo/bench_seam.h, TheBozos/BozoEngine issue #441) The registry of the bench's devices
// behind the seam: the IPU (runtime/bench_ipu/ipu_seam.cpp, made when PS2X_BENCH_IPU=1) and the IOP's SIF registers
// (runtime/bench_iop/engine_link.cpp, added when PS2X_BENCH_IOP names a BIOS). Compiled only with BOZO_BENCH=ON.
#include "bozo/bench_seam.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace bozo::bench
{
    // The IPU's side (ipu_seam.cpp)
    bool ipuWanted();
    Device *ipuDevice();
    void ipuAttach(const HostLink &link);

    namespace
    {
        std::vector<Device *> g_devices; // added by their owners (not owned here)
        bool g_attached = false;
    }

    bool wanted() { return ipuWanted() || !g_devices.empty(); }

    void attach(HostLink link)
    {
        if (g_attached || !wanted())
            return;
        g_attached = true;
        ipuAttach(link);
    }

    bool attached() { return g_attached; }

    Device *device(uint32_t address)
    {
        for (Device *d : g_devices)
            if (d->owns(address))
                return d;
        if (Device *ipu = ipuDevice(); ipu && (ipu->owns(address) || address == 0x10007000u || address == 0x10007010u))
            return ipu;
        return nullptr;
    }

    void add(Device *d)
    {
        if (std::find(g_devices.begin(), g_devices.end(), d) == g_devices.end())
            g_devices.push_back(d);
    }

    void remove(Device *d) { g_devices.erase(std::remove(g_devices.begin(), g_devices.end(), d), g_devices.end()); }

    namespace
    {
        std::array<uint32_t, 256> g_kernelCalls{};
        std::array<uint32_t, 32> g_intc{}, g_dmac{};
        bool countsOn()
        {
            static const bool on = [] { const char *e = std::getenv("PS2X_KERNEL_LOG"); return e && std::strcmp(e, "counts") == 0; }();
            return on;
        }
    }

    void countKernelCall(uint32_t number) { ++g_kernelCalls[number & 0xFFu]; }
    void countInterrupt(bool dmac, uint32_t cause) { ++(dmac ? g_dmac : g_intc)[cause & 31u]; }

    void fieldStart(uint64_t vblank, uint32_t dmacEnabled)
    {
        if (countsOn())
        {
            char line[2048];
            int n = std::snprintf(line, sizeof line, "[bench] ksys counts vsync %llu", static_cast<unsigned long long>(vblank));
            for (size_t k = 0; k < g_kernelCalls.size() && n < static_cast<int>(sizeof line) - 24; ++k)
                if (g_kernelCalls[k])
                    n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " %zx:%u", k, g_kernelCalls[k]);
            std::fprintf(stderr, "%s\n", line);
            n = std::snprintf(line, sizeof line, "[bench] act vsync %llu intc", static_cast<unsigned long long>(vblank));
            for (size_t k = 0; k < 32; ++k)
                if (g_intc[k])
                    n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " %zu:%u", k, g_intc[k]);
            n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " dmac");
            for (size_t k = 0; k < 32; ++k)
                if (g_dmac[k])
                    n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " %zu:%u", k, g_dmac[k]);
            // (31/12, Harry: the VIF and GIF set aside only while the game does not use them) the DMAC causes the game
            // has enabled (its handlers run on them)
            n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " enabled 0x%x", dmacEnabled);
            std::fprintf(stderr, "%s\n", line);
        }
        g_kernelCalls.fill(0);
        g_intc.fill(0);
        g_dmac.fill(0);
    }
}

// SPDX-License-Identifier: MIT
// (31/12, the bench's seam: bozo/bench_seam.h, TheBozos/BozoEngine issue #441) The registry of the bench's devices
// behind the seam: the IPU (runtime/bench_ipu/ipu_seam.cpp, made when PS2X_BENCH_IPU=1) and the IOP's SIF registers
// (runtime/bench_iop/engine_link.cpp, added when PS2X_BENCH_IOP names a BIOS). Compiled only with BOZO_BENCH=ON.
#include "bozo/bench_seam.h"

#include <algorithm>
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
}

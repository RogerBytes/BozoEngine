// SPDX-License-Identifier: MIT
// (31/12, the bench's seam, bozo/bench_seam.h) The bench's devices behind the seam: the IPU and its DMA channels 3/4
// (PS2X_BENCH_IPU=1). Compiled only with BOZO_BENCH=ON. Every cycle here is the EE's own (the seam's one rule of time).
#include "bozo/bench_seam.h"
#include "ipu_device.h"

#include <cstdio>
#include <cstdlib>
#include <memory>

namespace bozo::bench
{
    namespace
    {
        class IpuDevice final : public Device
        {
        public:
            bool owns(uint32_t a) const override { return bench_ipu::owns(a); }
            uint64_t load(uint32_t a, uint32_t size, uint64_t ee) override { return bench_ipu::read(a, size, ee); }
            void store(uint32_t a, uint32_t size, uint64_t v, uint64_t ee) override { bench_ipu::write(a, size, v, ee); }
            bool fifo(uint32_t a, bool store, uint64_t value[2], uint64_t ee) override
            {
                if (a != 0x10007000u && a != 0x10007010u)
                    return false;
                if (store)
                    bench_ipu::fifoWrite(a, value, ee);
                else
                    bench_ipu::fifoRead(a, value, ee);
                return true;
            }
            void dmacControl(uint32_t v) override { bench_ipu::dctrl(v); }
        };

        HostLink g_link;
        bool g_attached = false;
        std::unique_ptr<IpuDevice> g_ipu;
    }

    bool wanted() { return bench_ipu::enabled(); }

    void attach(HostLink link)
    {
        if (g_attached || !wanted())
            return;
        g_link = std::move(link);
        g_attached = true;
        bench_ipu::Host h;
        h.memory = g_link.memory;
        // (31/12, the bench's own check, R28) PS2X_BENCH_TEST_IPU_LATE=1 puts back A973's fault: the IPU's events set the
        // console's time since power-on late (as when they were given the game's clock): the bench must find the IPU
        static const bool late = std::getenv("PS2X_BENCH_TEST_IPU_LATE") != nullptr;
        h.schedule = [](uint32_t key, uint64_t cycle, std::function<void(uint64_t)> fn) {
            g_link.schedule(key, cycle + (late ? g_link.clockOffset() : 0), std::move(fn));
        };
        h.cancel = g_link.cancel;
        h.dmacIrq = g_link.dmacIrq;
        h.intcIrq = g_link.intcIrq;
        bench_ipu::attach(std::move(h));
        std::fprintf(stderr, "[bench] the IPU is the bench's (PS2X_BENCH_IPU), through the seam\n");
    }

    bool attached() { return g_attached; }

    Device *device(uint32_t address)
    {
        if (!g_ipu && wanted())
            g_ipu = std::make_unique<IpuDevice>(); // answers from the start; its host link comes with attach()
        if (g_ipu && (g_ipu->owns(address) || address == 0x10007000u || address == 0x10007010u))
            return g_ipu.get();
        return nullptr;
    }
}

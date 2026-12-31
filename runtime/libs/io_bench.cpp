// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The I/O's part only the comparison bench uses: the devices its models answer for given the
// engine's host link (bozo/bench_seam.h). Built with BOZO_BENCH only; a player's
// build has io.h's inline versions (no device, no digest).
#include "bozo/libs/io.h"
#include "bozo/libs/libraries.h"
#include "bozo/ee/dispatcher.h"
#include "bozo/bench_seam.h"
#include "bozo/bench_env.h"
#include "bozo/ops_mem.h"

#include <cstdio>
#include <cstring>
#include <functional>

namespace bozo::libs
{
    // (31/12, the bench's seam: bozo/bench_seam.h) the bench's device answering at `a` (its IPU and channels 3/4, the
    // IOP's SIF), given the engine's host link on its first use; nullptr in a player's game. EE cycles only across it.
    bench::Device *benchDevice(Libraries &l, uint32_t a)
    {
        if (!bench::wanted())
            return nullptr;
        bench::Device *d = bench::device(a);
        if (d && !bench::attached() && l.dispatcher())
        {
            Libraries *lib = &l;
            bench::HostLink h;
            h.memory = [lib](uint32_t address) { return lib->dispatcher()->runtime().memory.hostPointer(address, 16); };
            h.schedule = [lib](uint32_t key, uint64_t cycle, std::function<void(uint64_t)> fn) {
                lib->dispatcher()->kernel().scheduleNative(key, cycle, std::move(fn));
            };
            h.cancel = [lib](uint32_t key) { lib->dispatcher()->kernel().cancelDeadline(key); };
            h.dmacIrq = [lib](uint32_t ch) {
                lib->io.stat |= 1u << ch;
                lib->io.cpcondDone |= 1u << ch;
                lib->dispatcher()->kernel().irq(true, ch);
            };
            h.intcIrq = [lib](uint32_t cause) { lib->dispatcher()->kernel().irq(false, cause); };
            h.clockOffset = [lib] { return lib->dispatcher()->clockOffset(); };
            bench::attach(std::move(h));
        }
        return d && (bench::attached() || !d->needsLink()) ? d : nullptr;
    }

}

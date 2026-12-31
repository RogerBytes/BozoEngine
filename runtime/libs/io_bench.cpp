// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The I/O's part only the comparison bench uses: the devices its models answer for given the
// engine's host link (bozo/bench_seam.h), the transfers' digests of its event log. Built with BOZO_BENCH only; a player's
// build has io.h's inline versions (no device, no digest).
#include "bozo/libs/io.h"
#include "bozo/libs/libraries.h"
#include "bozo/libs/bench_dma_digest.h"
#include "bozo/ee/dispatcher.h"
#include "bozo/bench_seam.h"
#include "bozo/bench_env.h"
#include "bozo/ops_mem.h"

#include <cstdio>
#include <cstring>
#include <functional>

namespace bozo::libs
{
    // PS2X_EVENT_LOG=1 (the bench, 20/12, E13): a GIF or VIF1 transfer's digest when the game starts it (the
    // drawings, the models, the textures in them), set beside PCSX2's (its fork's event log, the same walk)
    void benchDmaDigest(Libraries &l, uint32_t ch, bool chain, uint32_t madr, uint32_t qwc, uint32_t tadr)
    {
        static const bool on = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && *v == '1'; }();
        if (!on || (ch != 1 && ch != 2) || !l.dispatcher())
            return;
        auto &mem = l.dispatcher()->runtime().memory;
        auto read = [&mem](uint32_t a, uint8_t *out) {
            if (a & 0x80000000u)
            {
                std::memcpy(out, mem.scratchpad() + (a & 0x3FF0u), 16);
                return true;
            }
            std::memcpy(out, mem.ram() + (a & 0x01FFFFF0u), 16);
            return true;
        };
        const bench_dma::Digest d = bench_dma::walk(read, chain, madr, qwc, tadr, ch == 2);
        const char *name = ch == 2 ? "gif" : "vif1";
        std::fprintf(stderr, "[bench] event draw %s qwords %u tags %u hash %016llx frame %llu\n", name, d.qwords, d.tags,
                     static_cast<unsigned long long>(d.hash), static_cast<unsigned long long>(bozo::g_benchFrame));
        for (const auto &im : d.images)
            std::fprintf(stderr, "[bench] event texture %s qwords %u hash %016llx frame %llu\n", name, im.second,
                         static_cast<unsigned long long>(im.first), static_cast<unsigned long long>(bozo::g_benchFrame));
    }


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

// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The window's bench part (bozo/app/window_bench.h). Built with BOZO_BENCH only.
#include "bozo/app/window_bench.h"
#include "bozo/bench_env.h"
#include "bozo/ee/kernel.h"
#include "bozo/render/renderer.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>

namespace bozo::app::benchwin
{
    // PS2X_LOCKSTEP=1 (15/12): lockstep without a host asking for it, so each --capture-frames picture is named by its
    // own frame (unpaced, a frame's picture published before it ended came out under the frame before)
    bool lockstep()
    {
        const char *v = bench::env("PS2X_LOCKSTEP");
        return v && *v == '1';
    }

    // PS2X_LOCKSTEP_HOLD=1 (E16): in lockstep, the game's next frame waits for the window's present of the one before
    // (Renderer::setPresentHold): a capture of a frame is that frame's own picture, never the next one's
    bool presentHold()
    {
        const char *v = bench::env("PS2X_LOCKSTEP_HOLD");
        return v && *v == '1';
    }

    // (30/12, A873: the films' pictures black in the sheets, the game's frame count still during a film)
    // PS2X_CAPTURE_PUBLISHES=<n,...>: the first picture presented once the renderer's publishes reach each n
    // (publish_<n>.png in the capture folder): a moment the game side counts (each vblank's line says its count)
    std::vector<uint64_t> capturePublishes()
    {
        std::vector<uint64_t> out;
        if (const char *e = bench::env("PS2X_CAPTURE_PUBLISHES"))
            for (const char *p = e; *p;)
            {
                char *end = nullptr;
                const unsigned long long n = std::strtoull(p, &end, 10);
                if (end == p)
                    break;
                out.push_back(n);
                p = *end == ',' ? end + 1 : end;
            }
        std::sort(out.begin(), out.end());
        return out;
    }

    void captures(render::Renderer &renderer, uint64_t ask, bool asked, uint64_t seen, const std::vector<uint64_t> &publishes,
                  size_t &next, const std::string &captureDir, const std::function<void(const std::string &)> &capture)
    {
        if (asked)
        {
            static const std::string askDir = [] {
                const char *e = bench::env("PS2X_CAPTURE_AT_DIR");
                return std::string(e ? e : ".");
            }();
            capture(askDir + "/" + renderer.benchCaptureName);
            renderer.benchCaptureMade.store(ask, std::memory_order_release);
        }
        while (next < publishes.size() && seen >= publishes[next])
        {
            char name[64];
            std::snprintf(name, sizeof(name), "publish_%06llu.png", static_cast<unsigned long long>(publishes[next]));
            capture(captureDir + "/" + name);
            if (seen != publishes[next])
                std::fprintf(stderr, "[bench] capture: the picture of publish %llu presented with %llu published\n",
                             static_cast<unsigned long long>(publishes[next]), static_cast<unsigned long long>(seen));
            ++next;
        }
    }

    // (31/12, A969-A972: a pass waiting for a frame the game never ends during a film, stopped only by its timeout)
    // PS2X_QUIT_AFTER_VBLANKS: closed once this many vblanks have begun, frames or not
    bool quitNow()
    {
        static const uint64_t after = [] {
            const char *e = bench::env("PS2X_QUIT_AFTER_VBLANKS");
            return e ? std::strtoull(e, nullptr, 10) : 0ull;
        }();
        return after && ee::benchVblanksBegun.load(std::memory_order_relaxed) >= after;
    }
}

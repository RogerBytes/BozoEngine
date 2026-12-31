// SPDX-License-Identifier: MIT
// (31/12, the bench's seam) The window's part only the comparison bench uses: lockstep and its hold asked by the bench,
// its captures at a moment the game side counts, its stop after a number of vblanks. app/window_bench.cpp, built with
// BOZO_BENCH only; a player's build has the inline versions below (nothing asked, nothing captured).
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace bozo::render
{
    class Renderer;
}

namespace bozo::app::benchwin
{
#if BOZO_BENCH
    bool lockstep();    // PS2X_LOCKSTEP
    bool presentHold(); // PS2X_LOCKSTEP_HOLD
    std::vector<uint64_t> capturePublishes(); // PS2X_CAPTURE_PUBLISHES
    // after a present: a picture the game side asked for (PS2X_CAPTURE_AT_WORD, into PS2X_CAPTURE_AT_DIR) and those at
    // a number of publishes, each written by `capture`
    void captures(render::Renderer &renderer, uint64_t ask, bool asked, uint64_t seen, const std::vector<uint64_t> &publishes,
                  size_t &next, const std::string &captureDir, const std::function<void(const std::string &)> &capture);
    bool quitNow(); // PS2X_QUIT_AFTER_VBLANKS
#else
    inline bool lockstep() { return false; }
    inline bool presentHold() { return false; }
    inline std::vector<uint64_t> capturePublishes() { return {}; }
    inline void captures(render::Renderer &, uint64_t, bool, uint64_t, const std::vector<uint64_t> &, size_t &,
                         const std::string &, const std::function<void(const std::string &)> &) {}
    inline bool quitNow() { return false; }
#endif
}

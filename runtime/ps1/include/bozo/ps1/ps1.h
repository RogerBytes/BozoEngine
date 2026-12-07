// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The PS1 target (docs/ps1-target.md): what a port sees. The port binds its game's library functions to the natives
// below by address and runs its lifted program, headless or in the window (bozo/ps1/window.h).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "bozo/ps1/recomp.h"

namespace bozo::ps1
{
    // The natives a port binds (bind below) to the addresses of its game's own library functions. Each takes the
    // guest's arguments from a0-a3 and the stack and answers in v0, as the library function does.
    namespace native
    {
        // libcd (runtime/ps1/libcd.cpp): reads and CD-DA play over the player's .cue/.bin
        void CdInit(Ctx *c);
        void CdControl(Ctx *c);
        void CdControlF(Ctx *c);
        void CdSync(Ctx *c);
        void CdReady(Ctx *c);
        void CdRead(Ctx *c);
        void CdReadSync(Ctx *c);
        // libetc / libpad (runtime/ps1/runtime.cpp)
        void StartPAD(Ctx *c);
        void VSync(Ctx *c);
        // libgpu's driver (runtime/ps1/libgpu.cpp): the table of functions libgpu's public calls reach the hardware
        // through. libgpu itself stays the game's code; these answer what it asks of the GPU.
        void GpuQueue(Ctx *c);       // (func, param, size, arg): runs func(param, arg) now
        void GpuClear(Ctx *c);       // (rect, rgb): ClearImage
        void GpuControl(Ctx *c);     // (word): a display control command
        void GpuControlRead(Ctx *c); // (n): the last display control command n's low byte
        void GpuPacket(Ctx *c);      // (words, n): primitives
        void GpuDrawList(Ctx *c);    // (list): an ordering table's primitives
        void GpuLoadImage(Ctx *c);   // (rect, p)
        void GpuStoreImage(Ctx *c);  // (rect, p)
        void GpuClearList(Ctx *c);   // (ot, n): an empty ordering table
        void GpuInfo(Ctx *c);        // (n): the GPU's information n
        void GpuReset(Ctx *c);       // (mode)
        void GpuSync(Ctx *c);        // (mode)
        void GpuRunQueue(Ctx *c);    // ()
        void GpuStatus(Ctx *c);      // ()
    }

    // Answers calls to `addr` (any segment's address of a function in RAM) with `fn` instead of the lifted code.
    void bind(uint32_t addr, Fn fn, const char *name);

    // The lifted executable: its function table (tools/ps1/ps1_lift.py's <prefix>_table, sorted by address) and the
    // addresses its calls reach through the dispatcher (<prefix>_routed: the lift's --externals). A native bound to an
    // address the lift did not route would be bypassed by direct calls: run() refuses to start then.
    struct Program
    {
        const FuncEntry *table = nullptr;
        unsigned count = 0;
        const uint32_t *routed = nullptr;
        unsigned routedCount = 0;
    };

    // What one VBlank shows: the displayed area of picture memory as RGBA (R in the low byte, alpha 0x80), rows of
    // width. Valid during the onVBlank call only.
    struct Picture
    {
        const uint32_t *rgba = nullptr;
        uint32_t width = 0, height = 0;
        bool enabled = false; // the display is on (SetDispMask)
    };

    struct Options
    {
        std::string cue;                   // the player's disc image
        std::string exe;                   // the executable on the disc (empty: SYSTEM.CNF's BOOT)
        uint32_t stack = 0x801FFFF0u;      // the stack pointer the program starts with (SYSTEM.CNF's STACK)
        std::string outDir;                // the log and the per-frame records (a scratch folder; empty: stderr, none)
        uint32_t frameLimit = 0;           // stop after this many VBlanks (0: none)
        int32_t ticksPerVBlank = 20000;    // lifted-code checkpoints between VBlanks
        // Called at each VBlank (the game thread), after the frame's events: the picture to show. A window presents and
        // paces here; null: nothing shown.
        std::function<void(uint64_t frame, const Picture &picture)> onVBlank;
        // The pad in port 1 at each VBlank: PS1 digital pad buttons, bit set = pressed (bozo::libs::PadButton's order).
        // Null: no buttons (or the PS1_PAD script).
        std::function<uint16_t(uint64_t frame)> pad;
        // Set from any thread: the run ends at the next VBlank.
        std::atomic<bool> *stop = nullptr;
    };

    // Loads the executable from the disc, runs it from its entry point until it stops (frameLimit, stop, or a fault),
    // and returns the exit code: 0 stopped as asked, otherwise a fault (the log says which).
    int run(const Program &program, const Options &options);

    // The VBlanks so far (any thread).
    uint64_t frames();
}

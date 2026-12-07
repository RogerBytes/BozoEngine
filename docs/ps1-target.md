# The PS1 target

BozoEngine's second machine: PlayStation games recompiled to native code, beside the PS2 (EE) machine and sharing
its platform layer (the window, the pads, frame pacing, the present path). Nothing in the EE runtime, the
recompiler or the EE libraries changes for it. A PS2 port links exactly what it linked before.

The first game is Ninja: Shadow of Darkness (SLUS-00435). Its port lives in the game's own repository and builds
BozoEngine as a subdirectory, as the PS2 ports do. This document describes the engine side. The game's notes
(`docs/RECOMP_NOTES.md` in the port) describe what is particular to that game.

Clean room, as for the rest of the engine. The hardware facts come from psx-spx (nocash) only. No emulator source
was read, translated or copied. No BIOS image is used. The library semantics described here come from observing
the game's own calls (arguments, the memory they change, what callers expect) and from psx-spx.

## 1. Layers

| Layer | Where | What |
|---|---|---|
| Lifter | `tools/ps1/` | R3000A (MIPS I + GTE) to C++, one function per guest function. Python, moved from the proof of concept as it is. An R3000A profile in bozo-recomp comes later and is checked against this lifter's output. |
| CPU runtime | `runtime/ps1/cpu.cpp`, `bozo/ps1/recomp.h` | the guest context, the memory map, the dispatcher, non-local returns, code modules loaded at run time |
| Kernel | `runtime/ps1/kernel.cpp` | the BIOS's A0/B0/C0 functions answered natively, events, the interrupt chain, the VBlank |
| GTE | `runtime/ps1/gte.cpp` | the geometry coprocessor's registers and commands |
| libetc | `runtime/ps1/libetc.cpp` | VSync, the pads (StartPAD / the pad buffers) |
| libcd | `runtime/ps1/libcd.cpp`, `disc.cpp` | CdInit, CdControl(F), CdSync, CdReady, CdRead(Sync), over a model of the drive's position (CD-DA play, reports) read from the player's .cue/.bin |
| libgpu | `runtime/ps1/libgpu.cpp` | ResetGraph, SetDispMask, DrawSync, ClearImage, LoadImage, StoreImage, MoveImage, ClearOTagR, DrawPrim, PutDrawEnv, DrawOTagEnv, PutDispEnv: each answered at the call, its primitives handed to a backend |
| Soft backend | `runtime/ps1/soft_gpu.cpp` | the first backend: a software rasteriser over a 1024 x 512 16-bit picture memory |
| Presenting | `runtime/ps1/present.cpp` (BOZO_APP) | the displayed area as RGBA, published through `Renderer::setBackdrop` each VSync; the pads from `app::DevicePad` |

## 2. Answering at the call

The rule is the engine's: the game's library calls are answered, the hardware is not emulated. For the PS1 that
means the following.

- **The game binds its library functions by address.** A port lists which guest function is which library call
  (`ps1::bind(0x80058150, ps1::libgpu::DrawOTagEnv)`). The dispatcher answers a bound address natively before any
  lifted code. The lifter routes every call to a bound address through the dispatcher (`--externals`).
- **libgpu.**
  - DrawOTagEnv / DrawPrim walk the guest's packets in RAM and hand each primitive to the backend.
  - LoadImage / StoreImage / MoveImage / ClearImage copy rectangles of picture memory directly.
  - PutDrawEnv / PutDispEnv set the drawing area, offset, texture window and display area from the guest's
    DRAWENV / DISPENV.
  - DrawSync returns 0 at once, since everything is drawn when it is asked for.
  - Nothing goes through DMA or the GPU's ports.
- **VSync.** Each VSync the game asks for is a display frame:
  - the VBlank goes to the game's interrupt handlers, which count it;
  - the pads are read;
  - the drive moves 1/60 s;
  - the picture is published, and the frame is held to 60 a second in a window.
  - A loop that never calls VSync (a load) still gets a VBlank every 20,000 checkpoints of lifted code.
- **What is not answered yet** still reaches the register stand-ins left from the proof of concept. This covers
  libspu/libsnd (sound, muted for now) and the root counters. Each register access is logged once, so the list of
  what remains is visible in every run. A GPU, DMA2 or DMA6 access is reported as an error: libgpu is answered
  entirely.

## 3. The CPU runtime

- One context: `r[32]`, `hi`, `lo`. GTE state is in `gte.cpp`.
- **Memory.** 2 MB of RAM, mirrored through KUSEG/KSEG0/KSEG1, and the 1 KB scratchpad.
- **Calls.**
  - A `jal` to a known function is a direct C++ call.
  - `jalr`, jump tables that leave the function, and calls into code loaded at run time go through the dispatcher.
- **Non-local returns.** A function may return somewhere other than where it was called from (a `jr` through a copy
  of `ra`, a `j` into another function's epilogue). The runtime handles this as follows:
  - Each call records where control actually returned (`Ctx::ret`).
  - Each caller checks it against the return address it expected.
  - If they differ, the caller unwinds to the frame that expects it.
- **Code modules.** Overlays such as a level's code, read from the disc at run time, are lifted at offset 0 against
  a module base. They are registered with a few identity words. The dispatcher recognises a module where the game
  first calls its entry.

## 4. Presenting and pacing

`present.cpp` runs the game on `app::runWindow`'s game thread. At each VSync it takes the following steps.

1. It converts the displayed area of picture memory to RGBA. It uses 15-bit or 24-bit colour, as the DISPENV says.
   Alpha is 0x80, which is opaque for the renderer.
2. It publishes the picture with `Renderer::setBackdrop` (held, so a load keeps the last picture).
3. It holds the frame to 60 Hz with `app::FramePacer`.
4. It reads the pad through `libs::PadInput` (`app::DevicePad`). The bit order of `libs::PadButton` is the PS1's
   digital pad order. The pad buffer gets the PS1's active-low bytes.

Headless, the same steps run without the window. A run can also write the displayed area or all of picture memory
as PNG at given frames, to scratch folders only.

## 5. Order of work

1. The proof of concept's runtime moves in, unchanged in behaviour. Its per-frame records must still match.
2. libgpu answered at the call, then the GPU and DMA2/DMA6 register paths removed.
3. VSync answered natively.
4. The window: picture, pad, pacing. The first game is playable through its first level, without sound.
5. Later:
   - libspu/libsnd natively (sound);
   - the OpenGL backend for libgpu (higher resolutions);
   - the R3000A profile in bozo-recomp;
   - save states.

## 6. Tests

- `ps1_soft_gpu`: the rasteriser's output for a fixed set of primitives (flat, shaded, textured with 4/8/15-bit
  pages, semi-transparency, rectangles, lines, fills, copies) against hashes. This is a regression test, not a
  hardware truth.
- `ps1_libgpu`: an ordering table built in a synthetic RAM, walked by DrawOTagEnv, and checked against the
  primitives the backend received.
- `ps1_lifter`: the Python lifter run on hand-assembled MIPS (delay slots, `ra` tricks, jump tables), with the C++
  it emits compiled and run.

A game's own runs (per-frame hashes through its menus and levels) live in its port, which has the disc.

# Spec: the comparison bench's models (BOZO_BENCH)

The comparison bench (`tools/bench`) runs a port and PCSX2 side by side, the same recorded inputs on both, and
compares them frame by frame. To compare them exactly, the port must spend the console's time wherever a game waits
on the IOP (module loading, padman, cdvdman, sound) and must decode its films as the console does. This spec describes
the two hardware models the bench uses for that, how they are built and switched on, how they meet the engine's time,
and how they were written. Up for review before any pull request (PLAN.md section 6).

The models are for the bench only. They are not built in a normal build, they never reach a player's game, and nothing
in the game's menus reaches them.

## 1. Build and activation

- **CMake option `BOZO_BENCH`, off by default** (like `BOZO_APP`, `BOZO_PS1`, `BOZO_BUILD_TOOLS`). Off, none of the
  models' sources are compiled, `BOZO_BENCH` is not defined, and the engine is exactly a normal build. A port turns it
  on for its bench builds only, with a pinned engine release (SoulCaliburIII_Recomp: `scripts/sc3_build.py --bench`).
- **Targets**, each in its own directory: `bozo_bench_iop` (`runtime/bench_iop/`) and `bozo_bench_ipu`
  (`runtime/bench_ipu/`). The engine reaches them in three places only: the free host (`host/free_host.cpp`: the IOP
  model's creation, its SIF registers, its syscalls), the EE's device registers (`libs/io.cpp`: the IPU's registers and
  its two DMA channels) and the inline no-op stubs of `bench_ipu/ipu_device.h` when the option is off.
- **At run time** (with the option on), each model is off unless the bench sets its variable:
  `PS2X_BENCH_IOP=<BIOS image>` for the IOP, `PS2X_BENCH_IPU=1` for the IPU. Without them the bench build behaves as a
  normal build (section 6).
- **The BIOS** is the bench user's own: the same image they give PCSX2, which the comparison needs anyway. Nothing of it
  is in the engine, the port or the bench, and nothing is redistributed. Its NVM, ROM1 and ROM2 come from the files
  PCSX2 keeps beside it.

## 2. The IOP model

With `PS2X_BENCH_IOP`, the free host runs an IOP beside the recompiled EE code:

- **The processor**: an R3000A interpreter (the IOP's MIPS I, public documentation), with its COP0, its interrupt
  controller, its timers and its DMA controller.
- **The software**: the console's own. The BIOS boots, loads its modules (the IOP kernel, SIFMAN, SIFCMD, ...) and then
  the game's (`sceSifLoadModule` from the disc: padman, cdvdman, the sound driver, ...). So the IOP's answers and their
  time are the console's software running on a model of its hardware.
- **The devices**: the SIF (its registers and DMA channels 9, 10, 11 joined to the EE's channels 5, 6, 7), the CDVD
  drive (N and S commands, seek and read timing, from the engine's disc image), the SIO2 (a DualShock 2 fed from the
  bench's recorded pad bytes, an 8 MB memory card image), the SPU2 (both cores, the sound computed into sound memory but
  not played: its registers, transfers and interrupts are what the sound driver waits on).
- **What changes in the port**: the EE side's services that the engine normally answers natively (`sif`, `pad`, `cd`,
  `mc`, `snd`, listed in `PS2X_NO_NATIVE`) are left to the game's own code, which talks to the IOP model through the
  SIF as on the console. So, with the model on, it is not only the timing that differs: the IOP's answers come from the
  console's own modules instead of the engine's native libraries. The recompiled game code and the rest of the runtime
  are the same.

### 2.1 Its time

- The IOP runs at the EE's clock divided by 8 (36.864 MHz), on the EE's host thread: a kernel deadline every 2,048 EE
  cycles (`EngineLink::kStepCycles`) runs it up to the EE's cycle; a SIF register access runs it up to the access first.
- The vblank's start and end lines reach the IOP's interrupt controller at the EE's vblanks.
- Nothing reads the host's clock: two runs with the same inputs are the same, cycle for cycle (save states include the
  whole IOP).

### 2.2 The seam in the normal build (to be decided with this review)

The engine's IOP time today is 989SND's clock (`snd989.h`: `iopClock()`, `iopAt()`, as `iop-timing.md` describes).
Proposed: a small interface in the normal build, "the IOP's time at EE cycle E", whose default implementation is
today's (989SND's P = (H - pending) / 8 with its vblank catch-up and lead), and which the bench's IOP model replaces
when it runs. 989SND's callers (`libs/snd.cpp`, the mixer's pacing) read the IOP time through it instead of from
`Snd989` directly; nothing else changes and the default is bit-for-bit today's. No second clock is added. This is not
written yet: its exact shape (an interface on `Libraries`, or a function pointer set by the free host) is for the
review to decide.

### 2.3 Why it runs the IOP's code rather than latency tables

The bench first did it with tables: the waits measured on PCSX2 (module loading, the loader's gaps, padman's answers,
CDVD calls) and replayed in the port as rules. Those values depend on what the IOP is doing at the time (the modules
already loaded, the drive's head position and spindle speed, the sound driver's work), so a table is right in the
context it was measured in and wrong in the next. With the rules, the port stayed within 0.2 field of PCSX2 up to the
first game frame, and not exactly.

With the model running the console's modules (Soulcalibur III PAL), the two start-up films are exact against PCSX2:
no difference in the game's frame counter or screens over 3,700 vsyncs, the film player's state changing at the same
counter values on both sides through vsync 18,144, and the RPC calls between the EE and the IOP the same in number and
order up to vsync 18,400. The first difference left is at vsync 18,461 (a streamed disc read cut at another place),
under investigation.

A table-driven model is smaller and closer to PLAN.md's "no hardware model" rule; the bench's results say it cannot be
exact. Since the model is only in bench builds and the BIOS is required for the comparison anyway (PCSX2 needs it), the
proposal is to keep the execution model, isolated as described in section 1.

## 3. The IPU model

The EE's IPU (the MPEG decoder) and its DMA channels 3 (from the IPU) and 4 (to it), with `PS2X_BENCH_IPU=1`. It lets
the bench run a game's own film player (SC3's Sofdec, through Sony's libmpeg) instead of the engine's native movie
path, so that the films' timing (the player's states, its disc reads, its waits on the IPU) is the console's.

- Registers IPU_CMD, IPU_CTRL, IPU_BP, IPU_TOP (0x10002000-0x10002030), 32 and 64 bits; the FIFOs by quadword
  (0x10007000 out, 0x10007010 in); the two channels' registers and their start, stop and end, normal and chain modes.
- The commands BCLR, IDEC, BDEC, VDEC, FDEC, SETIQ, SETVQ, CSC, PACK, SETTH; the bit window over the input
  (two quadwords, BP, IFC, FP); the variable-length codes of the MPEG-2 standard (ISO/IEC 13818-2, annex B); the
  inverse DCT, the colour conversion, the dither and the VQ.
- Its time: the EE events (process, channel steps) on the kernel's native deadlines, in EE cycles, as the bench's
  reference paces them, so that the film player sees the console's waits.
- A command that waits (on its input, on room in its output, on channel 3) is a C++20 coroutine taken up by the events
  that end the wait.

## 4. The checks

- **CI, job `bench-models`**: a build with `BOZO_BENCH=ON`, the engine's whole test suite run on it with the models
  off (the same tests as the normal jobs, the same results), plus `bench_off` (the IPU's registers answered by the
  engine as in a normal build, the bench's IPU off without its variable), the models' unit tests (`bench_ipu`,
  `bench_iop_cpu`, `_dma`, `_irq_delay`, `_sio2`, `_spu2`). The tests that boot a BIOS take an image and are not in CI.
- **The bench itself**: the comparisons above (section 2.3), the films exact with the IPU model.

## 5. Provenance

- Written for the engine under its licence (MIT), from the hardware's public documentation: the R3000A and the IOP's
  devices (nocash's psx-spx for the PS1 parts the IOP shares: the processor, the SPU's voices, ADPCM, envelopes,
  noise, Gaussian interpolation), the PS2's register maps, and the MPEG-2 standard for the IPU's codes.
- PCSX2's source (GPL) was read as documentation of the behaviour and the timing the bench has to match (the bench
  compares against PCSX2), and PCSX2 was used for the comparisons. No passage of its code is in the models.
- A first working version of the IPU model contained PCSX2's IPU files copied as they were. It was replaced by the
  version described here (compared with it on about 1,600 random scenarios: registers, events, interrupts and decoded
  pictures identical) and removed from the branch's history before any pull request. The IOP's drive timing, pad and
  sound processor were rewritten the same way (tests comparing old and new: identical results). A comparison of the
  models' sources with PCSX2's (shared sequences of 14 tokens) finds nothing in common but constants (the standard's
  tables, the hardware's coefficients) and common idioms.
- This work is done with AI assistance.

## 6. Open points for the review, and the proposals

1. **The seam's shape** (section 2.2). Proposed: a single optional function in the engine, empty by default; empty,
   the IOP's time is computed exactly as today (989SND's clock); the bench sets it when its IOP model runs.
2. **Running the console's IOP code in bench builds** (section 2.3). Proposed: the model executes IOP code, for the
   exactness the bench needs; the alternative is a table-driven model, accepting that the bench is then not exact.
3. **The IPU model's option** (section 3). Proposed: under the same `BOZO_BENCH` option as the IOP model, since both
   are bench-only.

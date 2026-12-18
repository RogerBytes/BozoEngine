# Spec: shared library decomps (`bozo::decomp`)

Status: draft, 2026-12-18. Owners: the TMB, DC (Dark Cloud, SDK 2.1.x) and VP2S (Silmeria USA, SDK 3.0.x) decomps.

## 1. Why

Every PS2 game statically links the same libraries: Sony's SDK (libkernel, libcdvd, sifcmd/sifrpc, libpad, libmc,
libipu, libmpeg, libvu0), newlib (libc, libm, stdio, mallocr, dtoa/mprec), libgcc (libgcc2, fp-bit/dp-bit soft float)
and the C++ runtime (tinfo, exception/eh, new, stl). Each port's decomp has been hand-writing its own copy with that
game's addresses baked in: DC has about 540 such routines, TMB has about 450 still lifted. Written once in the engine,
a routine serves every game whose code is the same.

This is not the native library layer (`libraries.md`): that answers a call at its level, natively, and is checked
against call logs. A shared decomp routine is the original function hand-written, exact to the generated code
(registers, memory, EE cycles, checkpoints and resumes), and is checked by each port's decomp check like its own
routines.

## 2. Matching a function: the masked signature

A shared routine carries the signature of the original function it was written from:

- the function's instruction words, from its entry to its end (the length is part of the signature);
- with the fields that depend on where the game was linked masked to 0:
  - `jal`/`j` targets (the low 26 bits);
  - `lui` immediates, and the 16-bit immediate of every `addiu`/`ori`/load/store whose base register holds a `lui`
    value at that point (the `%hi`/`%lo` pairs to globals; found by a forward scan of the function's basic blocks);
  - the immediate of every load/store/`addiu` whose base is `$gp` (gp-relative globals);
- hashed (64-bit FNV-1a over the masked words, then the length).

Two games with the same library code at different addresses get the same signature. A different SDK version (any
other instruction differs) gets another signature and keeps its own lifted or hand-written code.

## 3. References: the game's addresses without a symbol table

Every masked field is a **reference**, numbered in the order the scan meets them. At bind time the binder decodes the
game's real value of each one from the game's own bytes (a `jal` target, a `%hi`/`%lo` pair combined, `$gp` plus an
offset) and gives the routine the table. The routine body never names an address; it asks:

- `call.ref(n)`: the address of global n (for example newlib's `_impure_ptr`, the ctype table);
- `call.callee(n)`: the routine the n-th `jal` calls;
- the routine's own labels and resume points as offsets from its entry: `call.at(offset)`.

No symbol table is needed, so stripped games and static functions work (DC ships no symbols for most statics).

## 4. Binding

`bozo::decomp::bindShared(elf, text)` finds candidates two ways:

1. by name, when the ELF has a symbol for the function: hash the function at that symbol, look the hash up;
2. by scan, for stripped code: every function entry the port's lifter already knows (its routine list) is hashed and
   looked up.

Signatures are taken from the ELF's original image, never from a patched one (VP2S patches some main-image sites:
`native.patches`). Only an exact signature match binds. The result is a list of (address, shared routine, reference table) that the
port's decomp core installs like its own routines (`TMB_ROUTINE`, `DC_ROUTINE`). A port's own hand-written routine
at the same address wins over a shared one. `TMB_DECOMP_SHARED=0` (and the DC/VP2S equivalents) turns sharing off for
a check.

## 5. The `Call` API

`bozo/decomp/call.h` holds the API the routines use, the common part of TMB's and DC's (they share an ancestor):
`arg`, `ret`, `leave*`, `reg`, `move`, `open`/`close`/`open64`/`close64`, `checkpoint`, `callSite`, `callGuest`,
`tailCall`, `jumpGuest`, `left`, the VU0 and FPU helpers, plus `ref`/`callee`/`at`. Each port's core implements the
few hooks the engine cannot (`checkpoint`, `callGuest`, the resume table) behind one interface, so a shared routine
runs inside any port's decomp unchanged.

**Writes into guest RAM.** A port that moves game state out of RAM (VP2S's native records) must hear of every range a
shared routine writes (memcpy, memset, a disc read into a buffer): `Call` reports each store range through the port's
`wrote(address, size)` hook, batched per routine call, before the routine returns. Ports that need nothing leave it
empty.

Exactness rules, learned the hard way:

- **tail calls** are made as the generated code makes them: the frame popped, then an uncharged direct call (no
  checkpoint, no 8 cycles). A normal call charges cycles the original does not, and can return with `sp` a frame low
  (DC found 21 such sites, only by calling the routines directly);
- leave VU0 registers (vf/vi/ACC/Q) exactly as the original does: a whole-register store elsewhere can carry a
  leftover `w` into RAM (DC's MulMatrix);
- an indirect jump (`jr` through a register that is not a return) is a thread stop in the engine: call `bozo_jump`
  first, as the lifted code does, or the dispatcher's timing shifts (VP2S);
- `addiu` sign-extends: `%hi` is the rounded half (TMB's prep string addresses).

## 6. Layout

- `runtime/include/bozo/decomp/call.h`, `shared.h` (the registry, `SHARED_ROUTINE(name, signature, kind, result)`)
- `runtime/decomp/bind.cpp` (signatures, the reference decoder, `bindShared`)
- `runtime/decomp/lib/<library>.cpp`: the routines, one file per library and version (`newlib_libc.cpp`,
  `libgcc2.cpp`, `fpbit.cpp`, `sdk_libkernel_2110.cpp`...)
- `tools/decomp_sig.py <elf> [<symbol|address>...]`: prints signatures and references; with `--match`, which shared
  routines bind in that ELF.

## 7. Verification

- the engine's tests: the signature and reference decoder on the three games' ELFs (golden lists);
- each port: its decomp check (on/off/check) with sharing on must give the same hashes as before; a shared routine
  is checked against the generated original like any routine;
- coverage: routines no game reaches are checked by direct calls (DC's warp `call`; a harness of random states).

## 8. Plan

1. The API, the signature/reference code and the binder, with tests (this PR).
2. Seed the library from DC's hand-written copies (clib, syslib, cxxrt, vector), addresses turned into references.
3. Bind them in TMB: report which match TMB's ELF; hand-write the rest TMB needs (TMB's SDK is later than DC's 2.1.x).
4. Each decomp moves its own copies of matched routines out of its tree, port by port, when its owner says so.

# Spec: shared library decomps (`bozo::decomp`)

Status: steps 1 and 2 implemented, 2026-12-18; step 3 (TMB's remaining library functions), 2026-12-19; step 4 (the library functions TMB had written by hand), 2026-12-20. Owners: the TMB, DC (Dark Cloud, SDK 2.1.x) and VP2S (Silmeria USA, SDK 3.0.x) decomps.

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
- the function's jump tables (`.rodata` switch tables of absolute label addresses: vfprintf's, dtoa's), each entry
  rebased to the function's entry, so that a table's order is part of the signature;
- hashed: 64-bit FNV-1a over the masked words (each 4 bytes, little-endian), then each jump table's rebased words
  (in the order of their `jr`s), then the length in bytes (4 bytes, little-endian).

The scan (`runtime/decomp/bind.cpp`, and `tools/decomp_sig.py` written again from it: both must give the same hashes):

- basic blocks: leaders at the entry, every branch target inside the function, after every branch's or jump's delay
  slot, and every case of a jump table found; a forward dataflow over them (a register's state at a block's entry is
  the meet of its predecessors': two different `lui`s still count as a `%hi`, anything else forgets it) to a fixed
  point;
- a register holds a `%hi` after `lui`; it stays one through a move (`addu`/`daddu`/`or` with `$zero`) and through
  `addu`/`daddu` with a register that holds nothing followed (an array index added: `lui at; addu at, at, v0; lw v0,
  %lo(x)(at)`); `addiu`/`ori` from it completes the address (no longer a `%hi`: a later `lw t, 4(a0)` is a field
  offset, not masked); any other write forgets it;
- a `jal`/`jalr` forgets the caller-saved registers (all but s0-s7, gp, sp, fp) after its delay slot (a `%lo` in the
  delay slot, `jal f; addiu a0, a0, %lo(x)`, is still one);
- a jump table: a `jr` (not through ra) of a word loaded from a `%hi`/`%lo` address plus an index; its length is the
  immediate of the nearest `sltiu` in the 64 instructions before the `jr` (the switch's bound check), or, with none,
  the words from the table's start that are labels of the function, up to the first that is not. A table whose
  entries are not all labels of the function leaves the scan incomplete: it never binds.

A `lui`/`ori` (or `lui`/`addiu`) pair that makes a constant (`0x7fffffff`, a float) is masked like an address: the
scan cannot tell them apart. The constant is then a reference like a global's (its value decoded the same way).

Two games with the same library code at different addresses get the same signature. A different SDK version (any
other instruction differs) gets another signature and keeps its own lifted or hand-written code.

## 3. References: the game's addresses without a symbol table

Every masked field is a **reference**, numbered in one sequence in the order of the instructions that hold them. At
bind time the binder decodes the game's real value of each one from the game's own bytes and gives the routine the
table. The kinds:

- `global`: a `%lo` use (the `addiu`/`ori`/load/store from a `%hi`), the address its `lui` and it make (one reference
  per use: two loads of one global are two references; the `lui` itself is not numbered);
- `hi`: a `lui` that no `%lo` use completes (a float constant, a 64 KB-aligned address): its immediate << 16;
- `gp`: a load, store or `addiu` from `$gp`: gp + offset (gp: the ELF's `_gp`, or what its entry code loads; 0 when
  unknown, the bare offset; a game with no gp never binds a function that has one: section 4);
- `callee`: a `jal`'s target; `tail`: a `j`'s target outside the function (a tail call); `label`: a `j`'s target
  inside it.

`tools/decomp_sig.py <elf> <function>` prints the numbered list. The routine body never names an address; it asks:

- `call.ref(n)`: reference n's value (for example newlib's `_impure_ptr`, the ctype table);
- `call.hi(n)` and `call.lo(n)`: a `global`'s `%hi` (the value its `lui` holds, imm << 16: `Reference::hi`) and `%lo`
  (value - `%hi`), for a routine that keeps the original's two instructions and what they leave in the `lui`'s
  register (`lui s0, %hi(x)` ... `lw v0, %lo(x)(s0)`); a `hi`'s `call.hi(n)` is its value;
- `call.callee(n)`: reference n, which must be a `callee` or a `tail`: the routine it calls;
- `call.tailForm(n)`: a `tail` reference's form in this port (section 4), and `call.tailCallRef(n)`, the tail call
  made in that form;
- the routine's own labels and resume points as offsets from its entry: `call.at(offset)` (and `call.fromOffset()`,
  where it was resumed).

No symbol table is needed, so stripped games and static functions work (DC ships no symbols for most statics).

**Every masked field is read through the table, constants included.** A routine never writes a masked field's value
as a literal: not an address, not a callee, and not a constant the scan masked with them (SyncDCache's `hi`
0x00010000 and its `global` 0xffffffc0 are `call.ref(n)`, never typed in). A literal is right in the game the routine
was written from and silently wrong in the next game whose signature matches (another SDK build with the same code
and other constants, or another address). The same holds for what the routine leaves in the temporaries (the `lui`'s
register holds `%hi` of the reference, computed from `call.ref(n)`). The engine's test helper
`tests/decomp/shared_check.h` (`checkFollowsTable`) runs a routine under two reference tables of one signature and
checks that its effects follow the table: an oracle per table, and, reference by reference, that taking only that
reference's value from the other table changes the routine's effects (one that changes nothing was not read: a
literal stands in for it). Every routine of the library is run through it with two tables (two games', or a game's
and one with every reference moved).

## 4. Binding

`bozo::decomp::bindShared(image, candidates, options)` hashes each candidate (address, size) and looks the signature
up. The port gives the candidates, from either source:

1. the ELF's function symbols (the symbol's address and size);
2. for stripped code, every function the port's lifter already knows (its routine list, with each one's extent).

Signatures are taken from the ELF's original image, never from a patched one (`Image`: its loaded segments and gp).
Only an exact signature match binds (hash and length), and only when the scan is complete (its jump tables read).
The result is a list of `Binding`s (address, size, shared routine, references, jump tables, patched sites) sorted by
address, that the port's decomp core installs like its own routines (`TMB_ROUTINE`, `DC_ROUTINE`).

The options:

- **the port's own wins**: `skip` holds the addresses of the port's hand-written routines and of everything it replaces
  or overrides (`TMB_REPLACED`, DC's 110 `DC_REPLACED`, its native overrides): never bound;
- **patches inside library code**: a port may patch sites of the original image (DC: `bozo_native_instruction` at
  0x121264, 0x121278, 0x121334 and 0x12134c from `dc_native.patches`; VP2S: `native.patches`). `patched` holds the
  sites the port patches and supplies through `Port::native`. A routine binds over such a site only if it declares it
  (`SHARED_NATIVE(name, offsets...)`) and calls `call.native(offset)` there, as the lifted code calls
  `bozo_native_instruction`; `call.native` is false (the routine does the original instruction) where the port
  patches nothing;
- **tail-call forms**: the generated code makes a tail call one of two ways: a direct call of the target's generated
  function then a return, or `bozo_tail_call(rdram, ctx, rt, target)` (the lifter's form for a jump to an override or
  external: the dispatcher runs it with `rt->tailCall` set, which the target can see). The bytes cannot tell them
  apart. `tailCallSites` holds the port's `bozo_tail_call` sites, as (at, target), `at` being the `j`'s own address or
  the entry of the function holding it (as the port parses them from its generated sources: DC's `sceResetttyinit`
  at 0x114790 tail-calls 0x1159e8 through `bozo_tail_call`, and about 45 more in DC's libraries). Each bound `tail`
  reference that matches one is recorded as `TailForm::dispatcher` in the `Binding`, every other as
  `TailForm::direct`; the routine makes it with `call.tailCallRef(n)`, which passes the form to
  `Port::tailCall(call, callee, form)`. A site inside a bound function that matches none of its tail references is
  noted;
- **one routine, many names**: the registry is keyed by signature, and one routine binds at every candidate whose
  signature matches, each binding with its own references (several functions of one game share one body: DC's
  close/ioctl/lseek, open/stat/unlink, `_read_r`/`_write_r`/`_lseek_r`, InvalidDCache/SyncDCache, the 8-byte stubs);
- two different routines registering one signature are a mistake in the library: `sharedRegistryErrors()` reports
  them (a port calls it at startup and fails on any; the engine's test checks the library), and the binder binds
  neither;
- **no gp**: a game built `-G0` (VP2S) sets up no gp, and r28 is an ordinary register there: a load or `addiu` from it
  is not a global, and masking it would bind a routine that reads another address. With `noGp`, or the image's gp 0
  (none or unknown), a candidate whose references include a `gp` one never binds (a note says so);
- `notes`: why each matching candidate did not bind, and the tail-call sites that matched nothing.

`TMB_DECOMP_SHARED=0` (and the DC/VP2S equivalents) turns sharing off for a check.

## 5. The `Call` API

`bozo/decomp/call.h` holds the API the routines use, the common part of TMB's and DC's (they share an ancestor):
`arg`, `ret`, `leave*`, `reg`, `move`, `open`/`close`/`open64`/`close64`, `checkpoint`, `callSite`, `callGuest`,
`tailCall`, `jumpGuest`, `jump`, `native`, `returnTo`, `left`, the guest memory views (`at`, `Ptr`, `Vec4`, `Mat4`),
the FPU and VU0 arithmetic (`bozo/decomp/ps2float.h`), plus `ref`/`callee`/`at(offset)`. Each port's core implements
the hooks the engine cannot behind one interface, `bozo::decomp::Port`, so a shared routine runs inside any port's
decomp unchanged:

- `checkpoint(call, cycles, pc)`, `callGuest(call, cycles, callee, site)`, `tailCall(call, callee, form)` (the form
  from the binding: a direct call of the callee's generated function, or `bozo_tail_call`), `jumpGuest(call,
  callee)`, `jump(call, target)` (a `jr` through a register: `bozo_jump`), `native(call, pc)`
  (`bozo_native_instruction`), `wrote(address, size)`;
- **the native-address hook**, `bozo::decomp::g_nativeAt`: DC's and TMB's decomps move blocks of game state out of the
  32 MB into native storage (DC's moved records, TMB's moved blocks; VP2S's native records), and those blocks are
  redirected through this hook. The port sets it once at startup to a function that, given a RAM address (its
  uncached and kernel mirrors already folded) and a size, returns the native home of those bytes while the block is
  moved, else null. Every guest view a shared routine uses (`at`, `load`/`store`, `lq`/`sq`, `Ptr`, `Call::read`,
  `write`, `copy`, `fill`, the frames' saves) goes through `at()`, which asks the hook first, so a shared routine
  never knows which blocks a port moved. A port that moves nothing leaves it null.

**Resumes.** The labels a routine runs on from after a stop inside it (each call's return address that can stop, each
loop head whose back edge has a checkpoint) are entry offsets in shared form (`SHARED_RESUMES(name, offsets...)`).
The port's resume table maps the game address (entry + offset) to (routine, offset), beside its checkpoint hooks;
`call.from` is then that game address (`call.fromOffset()` the offset).

**Checks.** A shared routine keeps the port's check and its sampling (DC checks the first 64 calls, then every 256th):
the check policy stays the port's.

**Writes into guest RAM.** A port that moves game state out of RAM (VP2S's native records) must hear of every range a
shared routine writes (memcpy, memset, a disc read into a buffer): `Call` reports each store range through the port's
`wrote(address, size)` hook, batched per routine call, before the routine returns. Ports that need nothing leave it
empty. A routine reaches guest memory only through `Call`, and every store `Call` makes is reported as it is made:
`call.mem<T>(address)` (the value in place: read on conversion, written and reported on assignment, compound
assignment or increment; the libraries' `word`/`half`/`byte`/`dword` helpers return it), `write`, `writeQuad`, `copy`,
`fill`, `*call.quad(i)` / `*call.ptr<T>(i)` (a `Mem` too: `->` only reads), the unaligned stores (`swl`/`swr`/`sdl`/
`sdr`: the aligned word or doubleword) and the frames' saves (`open`, `open64`). The library's sources never name
`call.ram`, `call.rt`, a `Ptr`, `sq` or `at()` (`decomp_lib` checks it). `Call` reports the batch before any guest
call, tail call, jump, syscall, break or `ei`/`di` (the callee may read what was written), and the port's core calls
`call.flushWrites()` after the body.

**The engine's entry points.** The original's `syscall`, `break`, `mfc0`/`mtc0`, `ei`/`di`, the `lw`/`sw` of a hardware
register (INTC_STAT) and `cfc2`/`ctc2` of VU0's control registers are made through `Call` (`syscall`, `breakpoint`,
`cop0Read`, `cop0Write`, `setInterrupts`, `ioRead32`, `ioWrite32`, `vu0ControlRead`, `vu0ControlWrite`), which asks the
port's hooks of the same names. A device register of any width (libmpeg's and libipu's IPU_CMD, IPU_CTRL, IPU_TOP and
FIFOs, the DMAC's channels: `lb`...`ld`, `sb`...`sd`, `lq`/`sq`) goes through `ioRead`/`ioWrite`/`ioRead128`/
`ioWrite128` (a write reports the batch first: it may start a transfer that reads it); the routines written from TMB's
generated code reach memory through `runtime/decomp/lib/access.h`, which decides by the address at run time, as the
generated code does (RAM and the scratchpad through `read`/`write`, anything else through those hooks). The generated
code's way out of an inlined self-recursion while a native override runs guest code (`ctx->outcall`: STL's `_M_erase`)
is `leaveThread(pc)` (`bozo_leave`). Their defaults call the engine exactly as the generated code does (`bozo_syscall`,
`bozo_break`, `bozo_cop0_read`/`write`, `bozo_set_interrupts`, `bozo::load`/`store` through the memory map,
`bozo::vu0::readControl`/`writeControl`); a port overrides one to observe or redirect it. The routine sets `ctx->pc`
first where the generated code does.

Exactness rules, learned the hard way:

- **tail calls** are made as the generated code makes them: the frame popped, then an uncharged direct call (no
  checkpoint, no 8 cycles), in the form the generated code uses at that site (`call.tailCallRef(n)`: direct, or
  `bozo_tail_call`). A normal call charges cycles the original does not, and can return with `sp` a frame low
  (DC found 21 such sites, only by calling the routines directly);
- leave VU0 registers (vf/vi/ACC/Q) exactly as the original does: a whole-register store elsewhere can carry a
  leftover `w` into RAM (DC's MulMatrix);
- leave the temporaries as the original does too (at, v1, t0-t9, HI/LO: `leave`, `leaveHiLo`): the checks compare
  every GPR at return;
- an indirect jump (`jr` through a register that is not a return) is a thread stop in the engine: call `bozo_jump`
  first, as the lifted code does, or the dispatcher's timing shifts (VP2S);
- `addiu` sign-extends: `%hi` is the rounded half (TMB's prep string addresses).

## 6. Layout

- `runtime/include/bozo/decomp/call.h` (`Call`, `Port`, `Binding`), `ps2float.h`, `shared.h` (the registry,
  `SHARED_ROUTINE(name, SHARED_SIG(hash, length), kind, result, refKinds)`, `SHARED_RESUMES`, `SHARED_NATIVE`,
  `SHARED_WAITS`; `scanFunction`, `bindShared`). `refKinds` spells the kinds of the references the body was written
  for, one letter each in order (`g` global, `h` hi, `p` gp, `c` callee, `t` tail, `l` label: `refKinds(scan.refs)`);
  a candidate whose scan gives other kinds never binds to it (a note says so))
- `runtime/decomp/bind.cpp` (signatures, the reference decoder, `bindShared`): CMake target `bozo_decomp`
- `runtime/decomp/lib/<library>.cpp`: the routines, in an OBJECT library (CMake target `bozo_decomp_lib`) so that
  their static registrations are linked in (a static library would drop them). Seeded from DC (step 2) in DC's four
  groups: `clib.cpp` (newlib, libm, libgcc's soft float and 64-bit division, the CodeWarrior exception runtime, crt0),
  `sdk_2110.cpp` (Sony's SDK 2.1.x libraries), `cxxrt_cw.cpp` (the CodeWarrior C++ runtime), `libvu0.cpp` (libvu0
  and the vector helpers DC links with it, `vector.h`); to be split per library and version as other SDKs come in.
  Each routine's comment names the DC function it was written from and the TMB and VP2S functions it matches
  (`docs/shared-decomp-matches.md`). Step 3 adds the routines written from TMB's code, one file per library:
  `sdk_libmpeg.cpp` (libmpeg 2100: mpeg.c, mpc.c, csc.c), `sdk_libipu.cpp`, `sdk_liblgdev.cpp` (Logitech's wheel
  client), `sdk_libcdvd.cpp` and `sdk_libpad.cpp` (2130), `sdk_libkernel.cpp` (crt0, glue.c, thread.c),
  `cxxrt_gcc.cpp` (GCC 2.9x's exception.cc, tinfo.cc, tinfo2.cc, new1.cc, new2.cc), `stl_gcc.cpp` (stl_alloc.h and
  TMB's map instantiations), `libgcc2.cpp`, `newlib.cpp` (powf, rint, `_vfprintf_r`), with `access.h`; a name DC's
  files already use is suffixed with the version (`sceCdPause_2130`, `exit_gcc`)
- `tools/decomp_sig.py <elf> [<symbol|address[:size]>...]`: prints signatures and references; `--all`, every function
  symbol's; with `--match <file>` (lines `<hash> <length> <name>`), which signatures bind in that ELF; `--words`, a
  bare word sequence.

## 7. Verification

- the engine's tests (`tests/decomp/decomp_sig_tests.cpp`, ctest `decomp_sig`): masking, references, jump tables and
  the binder's rules on hand-made MIPS sequences, with `decomp_sig.py`'s hashes (one routine bound at two functions,
  tail-call forms by site, the no-gp rule, the registry's duplicate check, and `checkFollowsTable` passing a routine
  that reads every
  field through the table and catching one with SyncDCache's constants typed in); with `-DBOZO_TEST_ELF=<elf>`,
  `decomp_sig_elf` (TMB's library functions' golden signatures, when it is TMB's US ELF) and `decomp_sig_python`
  (every function symbol hashed by `bind.cpp` and `decomp_sig.py`: the same lines);
- the library's test (`tests/decomp/decomp_lib_tests.cpp`, ctest `decomp_lib`: the registry has no mistakes and every
  routine its `refKinds`; the sources reach memory and the engine only through `Call`; samples (memmove, memclr,
  `_sprintf_r`, the VU0 matrix and vector routines) run on poisoned memory report exactly the bytes they change); with `-DBOZO_TEST_ELF=<TMB's SCUS_971.01>`, `decomp_lib_tmb`: every routine written from TMB binds in TMB's ELF at
  the function it was written from (its kinds), TMB's binding count, every one of them through `checkFollowsTable`
  under TMB's table and TMB's with every reference moved, and its stores reported; with
  `-DBOZO_TEST_ELF_DC=<DC's SCUS_971.11>`, `decomp_lib_dc`: every routine written from DC binds in DC's
  ELF (with DC's `bozo_tail_call` sites, its start-up code as candidates) with the kinds its body was written for, the
  count that binds in TMB's (`BOZO_TEST_ELF`), every routine over 8 random states under DC's table with each byte it
  changes in a range it reported (`Port::wrote`), and every routine through `checkFollowsTable` under DC's table and
  TMB's (where it binds there) or DC's with every reference moved, over 32 random states: a reference that no state
  shows read must be read through the table in the routine's source (`call.ref(n)`, `hi`, `lo`, `callee`,
  `tailCallRef`), the static half of the rule for paths random states do not reach;
- the oracle per game is the port's differential check against its generated code. Step 2 ran every routine that
  binds in TMB against TMB's lifted original of the function it binds (`tools/tmb_decomp_lift.py` on TMB's generated
  code, the TMB harness's random states, forced stops and resumes);
- each port: its decomp check (on/off/check) with sharing on must give the same hashes as before; a shared routine
  is checked against the generated original like any routine;
- coverage: routines no game reaches are checked by direct calls (DC's warp `call`; a harness of random states).

## 8. Plan

1. The API, the signature/reference code and the binder, with tests (this PR).
2. Seed the library from DC's hand-written copies (clib, syslib, cxxrt, vector), addresses turned into references
   (done: 492 routines, `docs/shared-decomp-matches.md`).
3. Bind them in TMB: report which match TMB's ELF; hand-write the rest TMB needs (TMB's SDK is later than DC's 2.1.x)
   (done: 173 routines for TMB's 199 remaining library functions, `docs/shared-decomp-matches.md`, "Step 3").
4. Each decomp moves its own copies of matched routines out of its tree, port by port, when its owner says so.

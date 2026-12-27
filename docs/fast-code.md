# Fast code: the game's code without the compiler

`bozo-recomp` writes a game's code as C++, tens of MB of it. Compiling that C++ was most of every port's build: 224 to
4,025 s of processor time, and up to 600 MB for each file being compiled. `bozo-fastcode` (`recompiler/fastcode/`) turns
the same C++ into an object file in a few seconds, with the same results.

## How it works

The 9 million statements of twelve games are fewer than 3,000 different ones once their registers and constants are
taken out. For each game:

1. `translate.cpp` reads the generated files back. A statement becomes a *shape* (`BZ_D(Ra) = bozo::sx32(BZ_W(Rb) + Kc);`)
   and its operands (2, 4, 0x10). A game has 600 to 900 shapes.
2. `pieces.cpp` compiles one small function per shape with GCC, from the engine's own headers (`-O2`, about 2 s). It
   compiles them twice, with other values for every operand: the bytes that differ are the operands. Each must be the
   operand plus the same number both times, and every operand must be found, or the shape is refused.
3. `main.cpp` lays each function out: its statements' pieces one after the other, their operands filled in.
4. `object.cpp` writes the object file, with what an exception needs to pass (COFF on Windows, ELF on Linux).

A shape is also refused when the compiler gives an error on it: the build goes on without it (`refused.txt` says why).

The compiler still gets `rest.cpp`: the function tables, any function with a refused shape, and the busy functions.

The pieces are made from the headers at build time. An instruction the engine changes or adds needs nothing here.

## In a port

```cmake
bozo_add_game_code(kuon_game BUSY recomp/kuon_busy.txt ${kuon_sources})
```

in place of `add_library(kuon_game STATIC ${kuon_sources})`; everything after it stays as it was. It takes the files
bozo-recomp wrote (`<prefix>_NNN.cpp`, `<prefix>_table.cpp`) and files that include them inside a namespace (Jade Cocoon
2's overlay batches). Other sources in the list go through the compiler as before.

`-DBOZO_FAST_CODE=OFF` gives the whole code to the compiler. So does a compiler other than GCC, or a PC that is not
x86-64.

## Speed of the game

A statement's piece reads its registers from the context and writes them back; the compiler keeps values in the PC's
registers over many statements. The recompiled code is therefore slower, about 1.4 times in Amplitude, where it is 12%
of the program's work. Three runs of a 9,000-frame song could not tell the two builds apart (70 to 75 s of processor
time with the compiler, 66 to 73 s with pieces). A game that spends more of its time in recompiled code may show it.

`BUSY` (optional) names a file listing the functions the game spends its time in, one address or name per line; the
compiler makes those. Take them from a profile (`bozo/app/profiler.h`) of the scenes that cost the most.

## Checks

- `instructions_fast` (ctest) runs every instruction case of `tests/instr` through pieces, by the functions and by their
  resume entries, and throws a stop through them.
- A port: the same headless run with `BOZO_FAST_CODE` on and off gives the same `--dump-ram`. Start both from empty
  memory cards.

## Rules for the pieces

- `-O2` and flags that keep the platform's calling convention. The pieces' object also holds copies of the engine's
  inline functions, and the linker may give those to the rest of the program.
- `rdram` is in r12, `ctx` in rbx, `rt` in r13 and the function's locals at rbp - 8 (`layout.h`). A piece uses no other
  register its caller expects back, except those the frame saves: a stop leaves from the middle of a piece.
- The sample operands have the sign and alignment the compiler may not rely on: one letter per sign class, zero kept in
  the shape, and no sample a multiple of 4.

# vu0_round: how the PS2 rounds float add, sub and mul (FPU and VU0)

A small test to run on a real PS2. It runs a few additions, subtractions and multiplications on the EE's FPU
(`add.s`, `sub.s`, `mul.s`) and on the VU0 in macro mode (`vadd`, `vsub`, `vmul`), with operands picked so that
the usual rounding rules give different results, and prints every result as a hex word.

Why: the runtime's float rules (`docs/specs/r5900.md`) were settled from reference captures of another port, not
from the console. For the FPU, published hardware results exist (ps2autotests, `tests/cpu/ee_fpu`); for the VU0's
add and mul, none that we could find.

## Build

With the ps2dev toolchain (the official Docker image is enough):

    docker run --rm -v "$PWD":/src -w /src ps2dev/ps2dev:latest make

This gives `vu0_round.elf`. `cases.h` and `expected.md` come from `cases.py` (`python3 cases.py`), kept in the
repository so the build does not need Python.

## Run

Any way of starting an ELF on the console works, for example uLaunchELF (from FreeMcBoot) with the ELF on a USB
stick, or ps2link. The results are printed on screen (and on stdout with ps2link). A photo of the screen is enough.

## Reading the results

`expected.md` lists, for each case, the result under each rule: to nearest (even), toward zero, and (add and sub
only) the FPU's rule in `r5900.md` (one guard bit, then toward zero). Each column of the screen (FPU, VU0) should
match one rule for every case. The FPU column also checks the test itself against ps2autotests: case 11
(`mul 1.0, 0x3fffffff`) should print `3ffffffe` there.

Cases 13 to 15 run, on the VU0 only, the accumulator sequence of a game's interpolation (`vmula`, `vmsuba`,
`vmadd`); `expected.md` gives a model of it (each step rounded by the rule).

Case 8 comes from a game (Soulcalibur III, PAL): a squared distance between the fighters, where the port and
PCSX2 drift apart by one step.

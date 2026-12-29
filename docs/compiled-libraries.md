# Compiled libraries

A release's archive has, beside the sources, the engine and SDL3 already compiled: `compiled/windows-x64/` and
`compiled/linux-x64/`. A port that pins the release and builds with matching settings takes them. It has nothing to do
for that: the targets keep their names, sources that have an object give way to it, and SDL3's own configuration (which
takes longer than its compilation) does not run.

Whole build of MotoGP 4 with its window, processor time, on one PC:

| | Compiled by the port | From the release |
|---|---|---|
| Configuration (SDL3's checks) | 71 s | 3 s |
| SDL3 | 117 s | 0 s |
| The engine, its tools, Dear ImGui | 272 s | 5 s |
| The game's own code | 157 s | 152 s |

## When they are taken

All of these, or the engine is compiled as before; the configuration says which and why (`BozoEngine: ...`).

- GCC, at least the version they were made with (`compiled/<platform>/made_with.cmake`), for the UCRT on Windows, and a
  glibc at least as new on Linux.
- A Release build (`-O3 -DNDEBUG`) with no compiler options added for the whole project.
- Every source and header of the engine is the release's (`inputs.sha256`). An edited file is noticed at the next build,
  and then all of it is compiled: a header may be in any object.

`BOZO_EE_RAM_MB` other than 32: SDL3, Dear ImGui, the recompiler and what does not see the size are taken, the rest is
compiled. FFmpeg's two users (`mpeg_ffmpeg.cpp`, `ipu_stream.cpp`) are always compiled, against the PC's FFmpeg.

A port that gives one of the engine's targets compiler options or definitions of its own (`target_compile_options` after
`add_subdirectory`) has that target compiled, and the others taken. The configuration names it; with CMake before 3.19
the options go unheard. In 0.7.112 they did with any CMake.

`-DBOZO_COMPILED=OFF` compiles everything. A checkout has no `compiled/`, so it always does.

## How they are made

`.github/workflows/compiled.yml`, for each platform: the release's source archive is unpacked and built
(`tools/release/compiled.sh`, `BOZO_MAKE_COMPILED`), then unpacked again beside the result, and the engine's tests are
built on it and run (not the `gpu` ones, which need a graphics card: run `compiled.sh` on a PC for those). The release waits for both platforms. On Windows the compiler is the one of the ports' build kits
(`tools/release/toolchain.sha256`): move it when the kits move, never before them, or their builds compile everything
again.

A target added to the engine is compiled by the ports until `bozo_compiled()` names it (`cmake/compiled.cmake`); one
that sees `bozo_runtime_headers` goes with `RAM`.

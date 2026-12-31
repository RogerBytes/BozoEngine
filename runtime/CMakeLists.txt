# BozoEngine's runtime (bozo/runtime.h): guest memory, the function table and overrides, the runtime_api.h entry points
# recompiled code calls, routed to a RuntimeServices implementation; the EE kernel and the dispatcher (bozo/ee/); the
# per-frame reference record (bozo/reference.h); the native libraries (bozo/libs/).
add_library(bozo_runtime_core STATIC
  core/fills.cpp
  core/frame_waits.cpp
  core/precise_sleep.cpp
  core/runtime_core.cpp
  core/state.cpp
  ee/hsync.cpp
  ee/kernel.cpp
  ee/dispatcher.cpp
  ee/host_stack.cpp
  harness/reference.cpp)
target_link_libraries(bozo_runtime_core PUBLIC bozo_runtime_headers)
target_compile_options(bozo_runtime_core PRIVATE -Wall -Wextra)

# Shared decomp routines (bozo/decomp/, docs/specs/shared-decomp.md): masked signatures, the reference decoder and the
# binder a port's decomp core uses. Header-only beyond bind.cpp; the routines themselves (decomp/lib/) are an OBJECT
# library, so that their static registrations are linked in (a static library would drop them).
add_library(bozo_decomp STATIC
  decomp/bind.cpp)
target_link_libraries(bozo_decomp PUBLIC bozo_runtime_headers)
target_compile_options(bozo_decomp PRIVATE -Wall -Wextra)

add_library(bozo_decomp_lib OBJECT
  decomp/lib/clib.cpp
  decomp/lib/sdk_2110.cpp
  decomp/lib/cxxrt_cw.cpp
  decomp/lib/libvu0.cpp
  # step 3: written from TMB's code
  decomp/lib/sdk_libmpeg.cpp
  decomp/lib/sdk_libipu.cpp
  decomp/lib/sdk_liblgdev.cpp
  decomp/lib/sdk_libcdvd.cpp
  decomp/lib/sdk_libpad.cpp
  decomp/lib/sdk_libkernel.cpp
  decomp/lib/cxxrt_gcc.cpp
  decomp/lib/stl_gcc.cpp
  decomp/lib/libgcc2.cpp
  decomp/lib/newlib.cpp)
target_link_libraries(bozo_decomp_lib PUBLIC bozo_decomp)
target_compile_options(bozo_decomp_lib PRIVATE -Wall -Wextra -Wno-unused-label -Wno-unused-variable
  -Wno-unused-function -ffp-contract=off -fno-strict-aliasing)

# The native sound mixer and libsd at its API (bozo/audio/, docs/specs/libraries.md section 15.14). The interpolation
# computes in single precision, never fused (the samples must stay the reference's).
add_library(bozo_audio STATIC
  audio/mixer.cpp
  audio/port_stream.cpp
  audio/libsd.cpp
  audio/audio_state.cpp
  audio/wav.cpp)
target_include_directories(bozo_audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(bozo_audio PUBLIC bozo_runtime_core) # save states' archive (audio_state.cpp)
target_compile_options(bozo_audio PRIVATE -Wall -Wextra -ffp-contract=off -fno-strict-aliasing)

# The native libraries (bozo/libs/, docs/specs/libraries.md): the game's library calls answered natively.
add_library(bozo_libs STATIC
  native/compiled_libraries.cpp
  libs/libraries.cpp
  libs/libraries_state.cpp
  libs/libc.cpp
  libs/libm.cpp
  libs/gs.cpp
  libs/pad.cpp
  libs/pad2.cpp
  libs/timer.cpp
  libs/mc.cpp
  libs/mc_image.cpp
  libs/cd.cpp
  libs/vu0.cpp
  libs/io.cpp
  libs/mpeg.cpp
  libs/mpeg_ffmpeg.cpp
  libs/ipu_stream.cpp
  libs/sif.cpp
  libs/snd.cpp
  libs/snd989.cpp)
target_link_libraries(bozo_libs PUBLIC bozo_runtime_core bozo_audio)
if(BOZO_BENCH)
# (31/12) The bench's seam (bozo/bench_seam.h): the registry of the devices the bench's models answer for.
add_library(bozo_bench_seam STATIC
  bench_seam.cpp)
# the core's bench parts (the memory watches of ops_mem.h, the kernel's and the dispatcher's): in the core itself, bench
# builds only
target_sources(bozo_runtime_core PRIVATE ee/watch_bench.cpp ee/kernel_bench.cpp ee/dispatcher_bench.cpp)
target_sources(bozo_libs PRIVATE libs/io_bench.cpp) # the I/O's bench part (its devices' host link, its digests)
target_compile_features(bozo_bench_seam PRIVATE cxx_std_20)
target_link_libraries(bozo_bench_seam PUBLIC bozo_runtime_headers)
target_link_libraries(bozo_libs PUBLIC bozo_bench_seam)
target_link_libraries(bozo_runtime_core PUBLIC bozo_bench_seam) # the kernel's and the dispatcher's activity counts
# The bench's IPU (runtime/bench_ipu, bench-only: off unless PS2X_BENCH_IPU=1): the IPU and its DMA channels, written
# for the bench from the hardware's description and the MPEG-2 standard's tables, for a game's own film player.
add_library(bozo_bench_ipu STATIC
  bench_ipu/ipu_device.cpp
  bench_ipu/ipu_vlc.cpp
  bench_ipu/ipu_seam.cpp)
target_compile_features(bozo_bench_ipu PRIVATE cxx_std_20)
target_compile_options(bozo_bench_ipu PRIVATE -Wall -Wextra)
target_link_libraries(bozo_bench_ipu PRIVATE bozo_runtime_headers)
target_link_libraries(bozo_bench_ipu PUBLIC bozo_bench_seam)
target_link_libraries(bozo_bench_seam PRIVATE bozo_bench_ipu)
target_link_libraries(bozo_libs PRIVATE bozo_bench_ipu)
endif()
target_compile_options(bozo_libs PRIVATE -Wall -Wextra)

# The native renderer (bozo/render/: moved from the team's fork code, phase 4): its game side (frames published, their
# draw lists hashed), its present side on OpenGL 3.3 core (present_gl.cpp; the functions loaded at run time through
# gl.h's table, so this library needs no GL headers or libraries: headless builds never present), and the offline
# packs' loaders.
add_library(bozo_render STATIC
  render/renderer.cpp
  render/present_gl.cpp
  render/gl.cpp
  render/texture_pack.cpp
  render/texture_upscale.cpp
  render/texture_replace.cpp
  render/pcsx2_names.cpp
  render/block_decode.cpp
  render/png_read.cpp
  render/png_write.cpp
  render/texture_dump.cpp
  render/worker_priority.cpp
  render/mesh_pack.cpp
  render/mapped_file.cpp
  render/mesh_draw.cpp)
target_link_libraries(bozo_render PUBLIC bozo_runtime_headers)
target_compile_options(bozo_render PRIVATE -Wall -Wextra)

option(BOZO_USE_LIBDEFLATE "Use an installed libdeflate for mesh pack CRCs when available" OFF)
if(BOZO_USE_LIBDEFLATE)
  find_package(libdeflate CONFIG QUIET)
  if(TARGET libdeflate::libdeflate_static)
    set(bozo_crc_library libdeflate::libdeflate_static)
  elseif(TARGET libdeflate::libdeflate_shared)
    set(bozo_crc_library libdeflate::libdeflate_shared)
  else()
    set(bozo_crc_library "")
    message(STATUS "libdeflate unavailable, using built-in mesh pack CRCs")
  endif()
  if(bozo_crc_library)
    target_link_libraries(bozo_render PRIVATE ${bozo_crc_library})
    set_source_files_properties(render/mesh_pack.cpp PROPERTIES COMPILE_DEFINITIONS BOZO_HAVE_LIBDEFLATE)
  endif()
endif()

# The port API (bozo/port.h): what a game port's overrides build on (phase 4), and translation files
# (bozo/text/translation.h).
add_library(bozo_port STATIC
  port/port.cpp
  text/translation.cpp)
target_link_libraries(bozo_port PUBLIC bozo_libs)
if(BOZO_BENCH)
  target_sources(bozo_port PRIVATE port/port_bench.cpp) # the port API's bench part (the seam)
endif()
target_compile_options(bozo_port PRIVATE -Wall -Wextra)

find_package(Threads REQUIRED)

if(BOZO_BENCH)
# The bench's IOP (runtime/bench_iop, bench-only: off unless PS2X_BENCH_IOP names a BIOS image): an IOP processor
# and its devices, written from the public hardware notes, that the game's own SIF library talks to.
add_library(bozo_bench_iop STATIC
  bench_iop/iop_cpu.cpp
  bench_iop/iop_devices.cpp
  bench_iop/iop_dma.cpp
  bench_iop/iop_cdvd.cpp
  bench_iop/iop_state.cpp
  bench_iop/iop_spu2.cpp
  bench_iop/iop_sio2.cpp
  bench_iop/iop.cpp
  bench_iop/engine_link.cpp)
target_link_libraries(bozo_bench_iop PUBLIC bozo_runtime_headers bozo_bench_seam bozo_runtime_core) # fills (the IOP's writes into EE memory)
target_compile_options(bozo_bench_iop PRIVATE -Wall -Wextra)
endif()

# The free host (bozo/host/free_host.h): the game with no call log, every out-call answered by BozoEngine.
add_library(bozo_host STATIC
  host/free_host.cpp)
target_link_libraries(bozo_host PUBLIC bozo_port bozo_render bozo_libs bozo_runtime_core bozo_recomp_lib)
if(BOZO_BENCH)
  target_sources(bozo_host PRIVATE host/free_host_bench.cpp) # the bench's part of the host (the seam)
  target_link_libraries(bozo_host PUBLIC bozo_bench_iop)
endif()
target_compile_options(bozo_host PRIVATE -Wall -Wextra)
# The VU0 programs compute in single precision rounded toward zero, as the reference does: the host's float operations
# under that rounding mode, never folded or fused (libs/vu0.cpp).
set_source_files_properties(libs/vu0.cpp PROPERTIES COMPILE_OPTIONS "-frounding-math;-ffp-contract=off")
# The Universal CRT's float sine and cosine (libs/libm.cpp): plain double operations, never fused.
set_source_files_properties(libs/libm.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")

# Online co-op (bozo/net/, docs/netplay.md): the transport and the session over plain UDP sockets (bozo_net: no game, no
# host, so a later bozo::net transport can reuse it), and its glue to the free host (bozo_netplay).
add_library(bozo_net STATIC
  net/wire.cpp
  net/lz.cpp
  net/udp.cpp
  net/input_queue.cpp
  net/transfer.cpp
  net/session.cpp
  net/netinput.cpp
  net/invite.cpp)
target_link_libraries(bozo_net PUBLIC bozo_libs bozo_runtime_core Threads::Threads ${CMAKE_DL_LIBS})
if(WIN32)
  target_link_libraries(bozo_net PUBLIC ws2_32)
endif()
target_compile_options(bozo_net PRIVATE -Wall -Wextra)
add_library(bozo_netplay STATIC net/lockstep.cpp)
target_link_libraries(bozo_netplay PUBLIC bozo_net bozo_host)
target_compile_definitions(bozo_netplay PRIVATE BOZO_ENGINE_VERSION="${PROJECT_VERSION}")
target_compile_options(bozo_netplay PRIVATE -Wall -Wextra)

# Invite codes (bozo/net/invite.h, docs/netplay.md): wyrmyon's UDP bridge (MarcDownHQ/wyrmyon, crates/link-udp, MIT),
# prebuilt by .github/workflows/wyrmyon.yml and pinned here by URL and SHA-256, fetched at configure (or from
# FETCHCONTENT_SOURCE_DIR_WYRMYON). A port calls bozo_add_invites(<target>) to put it beside a program that links
# bozo_netplay. BOZO_INVITES=OFF, or a platform it is not built for: no invite codes, address play only.
option(BOZO_INVITES "Ship wyrmyon's UDP bridge beside netplay programs (invite codes)" ON)
set(bozo_wyrmyon_platform "")
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64|amd64)$")
  if(WIN32)
    set(bozo_wyrmyon_platform windows-x64)
    set(bozo_wyrmyon_lib wyrmyon_link_udp.dll)
    set(bozo_wyrmyon_url https://github.com/TheBozos/BozoEngine/releases/download/wyrmyon-v0.11.0/wyrmyon-link-udp-v0.11.0-windows-x64.tar.gz)
    set(bozo_wyrmyon_sha256 b31bd1edfd463653ca9095e97c205960f5c042b82db6b0c9f245a64afaeff942)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(bozo_wyrmyon_platform linux-x64)
    set(bozo_wyrmyon_lib libwyrmyon_link_udp.so)
    set(bozo_wyrmyon_url https://github.com/TheBozos/BozoEngine/releases/download/wyrmyon-v0.11.0/wyrmyon-link-udp-v0.11.0-linux-x64.tar.gz)
    set(bozo_wyrmyon_sha256 d188cd5557b07d673e4c6bf799fc12f203be9313192665b757ab82b64a8db933)
  endif()
endif()
set(BOZO_WYRMYON_LIB "" CACHE INTERNAL "")
if(BOZO_INVITES AND bozo_wyrmyon_platform)
  include(FetchContent)
  FetchContent_Declare(wyrmyon
    URL ${bozo_wyrmyon_url}
    URL_HASH SHA256=${bozo_wyrmyon_sha256}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(wyrmyon)
  if(EXISTS "${wyrmyon_SOURCE_DIR}/${bozo_wyrmyon_lib}")
    set(BOZO_WYRMYON_LIB "${wyrmyon_SOURCE_DIR}/${bozo_wyrmyon_lib}" CACHE INTERNAL "")
  else()
    message(WARNING "BozoEngine: no ${bozo_wyrmyon_lib} in ${wyrmyon_SOURCE_DIR}: no invite codes")
  endif()
endif()
function(bozo_add_invites target)
  if(BOZO_WYRMYON_LIB)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${BOZO_WYRMYON_LIB}" "$<TARGET_FILE_DIR:${target}>"
      COMMENT "wyrmyon's UDP bridge beside ${target} (invite codes)")
  endif()
endfunction()

# The sampling profiler (bozo/app/profiler.h): no SDL3, so a headless program and the tests link it too.
add_library(bozo_profiler STATIC app/profiler.cpp)
target_include_directories(bozo_profiler PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(bozo_profiler PRIVATE -Wall -Wextra)
target_link_libraries(bozo_profiler PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

# Mods' hooks (bozo/app/observe.h): the engine's events, the settings window's focus, the pads before the game reads
# them. No SDL3: a port's runtime and a headless program link it too; bozo_ui and bozo_app bring it.
add_library(bozo_observe STATIC app/observe.cpp)
target_include_directories(bozo_observe PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(bozo_observe PRIVATE -Wall -Wextra)
target_link_libraries(bozo_observe PUBLIC Threads::Threads)

# The real-time platform layer (bozo/app/: window.h, device_pad.h, input_bindings.h, app.h, png.h) on SDL3, static,
# pinned to release 3.4.20 (zlib licence). Downloaded at configure unless FETCHCONTENT_SOURCE_DIR_SDL3 names a source
# tree of that release.
if(BOZO_APP)
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL ${BOZO_MAKE_COMPILED} CACHE BOOL "" FORCE)
  set(SDL_AUDIO ON CACHE BOOL "" FORCE)  # the audio device (milestone M3)
  set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
  set(SDL_GPU OFF CACHE BOOL "" FORCE)
  set(SDL_RENDER OFF CACHE BOOL "" FORCE)
  set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz
    URL_HASH SHA256=f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
  bozo_compiled_sdl(bozo_have_sdl)
  if(NOT bozo_have_sdl)
    FetchContent_MakeAvailable(SDL3)
  endif()

  # Dear ImGui (MIT licence), pinned to v1.92.7-docking (commit b1bcb12a, the version the fork's TMB used), for the
  # settings window (F2) and the overlay (F3), through ImGui's own SDL3 and OpenGL 3 backends. Downloaded at configure
  # unless FETCHCONTENT_SOURCE_DIR_IMGUI names a source tree of that commit (the TMB build kit's deps/imgui-src).
  # bozo_ui: ImGui's core and the settings window's tab list (bozo/app/settings_tabs.h), without SDL3, so a port's
  # runtime can draw a tab of its own and still link into a headless program; bozo_app adds the backends.
  FetchContent_Declare(imgui
    URL https://github.com/ocornut/imgui/archive/b1bcb12a624af7509894c8e77dd47416997777fa.tar.gz
    URL_HASH SHA256=123926eb22d4990dea06bec0739d92f7790c8ee505b3d903fe2de7e5940f2c27
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
  FetchContent_MakeAvailable(imgui) # no CMakeLists.txt of its own: only fetched
  bozo_compiled_imgui(${imgui_SOURCE_DIR})
  add_library(bozo_ui STATIC
    app/settings_tabs.cpp
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp)
  target_include_directories(bozo_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${imgui_SOURCE_DIR})
  target_compile_definitions(bozo_ui PUBLIC BOZO_SETTINGS_UI IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
  target_link_libraries(bozo_ui PUBLIC bozo_observe)

  add_library(bozo_app STATIC
    app/window.cpp
    app/device_pad.cpp
    app/input_bindings.cpp
    app/app.cpp
    app/audio_device.cpp
    app/video_settings.cpp
    app/panel.cpp
    app/profiler_tab.cpp
    app/memcard_tab.cpp
    app/reshade_bridge.cpp
    app/dxgi_present.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
  if(BOZO_BENCH)
    target_sources(bozo_app PRIVATE app/window_bench.cpp) # the window's bench part (the seam)
  endif()
  # The settings window's Online co-op tab (bozo/net/netplay_tab.h): a port that links bozo_netplay adds it.
  add_library(bozo_netplay_ui STATIC net/netplay_tab.cpp)
  target_link_libraries(bozo_netplay_ui PUBLIC bozo_netplay bozo_ui)
  target_compile_options(bozo_netplay_ui PRIVATE -Wall -Wextra)
  target_include_directories(bozo_app PRIVATE ${imgui_SOURCE_DIR}/backends)
  target_link_libraries(bozo_app PUBLIC bozo_render bozo_libs bozo_ui bozo_profiler bozo_observe SDL3::SDL3-static)
  target_compile_options(bozo_app PRIVATE -Wall -Wextra)
  set_source_files_properties(${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
                              ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp PROPERTIES COMPILE_OPTIONS "-w")
endif()

# libmpeg's video decoder (libraries.md section 9): FFmpeg's libavcodec (mpeg2video) and libavutil, optional. Found in
# BOZO_FFMPEG_ROOT (a folder with include/ and lib/: the TMB build kit's static FFmpeg 9.0.2), else through pkg-config.
# Without it libmpeg stays answered from a log.
option(BOZO_REQUIRE_FFMPEG "Fail configuration without native movie decoding" OFF)
set(BOZO_FFMPEG_ROOT "" CACHE PATH "FFmpeg folder (include/, lib/) for libmpeg's decoder")
set(BOZO_FFMPEG_FOUND OFF)
if(BOZO_FFMPEG_ROOT)
  find_library(BOZO_AVCODEC avcodec PATHS ${BOZO_FFMPEG_ROOT}/lib NO_DEFAULT_PATH)
  find_library(BOZO_AVUTIL avutil PATHS ${BOZO_FFMPEG_ROOT}/lib NO_DEFAULT_PATH)
  if(BOZO_AVCODEC AND BOZO_AVUTIL)
    target_include_directories(bozo_libs PRIVATE ${BOZO_FFMPEG_ROOT}/include)
    target_link_libraries(bozo_libs PUBLIC ${BOZO_AVCODEC} ${BOZO_AVUTIL})
    if(WIN32)
      target_link_libraries(bozo_libs PUBLIC bcrypt ole32 user32)
    endif()
    set(BOZO_FFMPEG_FOUND ON)
  endif()
else()
  find_package(PkgConfig QUIET)
  if(PKG_CONFIG_FOUND)
    pkg_check_modules(BOZO_FFMPEG IMPORTED_TARGET libavcodec libavutil)
    if(BOZO_FFMPEG_FOUND)
      target_link_libraries(bozo_libs PUBLIC PkgConfig::BOZO_FFMPEG)
    endif()
  endif()
endif()
if(BOZO_FFMPEG_FOUND)
  set_source_files_properties(libs/mpeg_ffmpeg.cpp libs/ipu_stream.cpp PROPERTIES COMPILE_DEFINITIONS BOZO_HAVE_FFMPEG)
  message(STATUS "libmpeg: FFmpeg found (native movies)")
else()
  if(BOZO_REQUIRE_FFMPEG)
    message(FATAL_ERROR "Native libmpeg needs FFmpeg: set BOZO_FFMPEG_ROOT or install libavcodec/libavutil for pkg-config")
  endif()
  message(STATUS "libmpeg: no FFmpeg (movies answered from a log)")
endif()

# Taken compiled from a release's compiled/ when it suits (cmake/compiled.cmake).
bozo_compiled(RAM bozo_runtime_core bozo_decomp bozo_audio bozo_libs bozo_render bozo_port bozo_host bozo_net bozo_netplay
  bozo_netplay_ui bozo_app)
bozo_compiled(bozo_profiler bozo_observe bozo_ui)

# The PS1 target (docs/ps1-target.md), opt-in.
if(BOZO_PS1)
  add_subdirectory(ps1)
endif()

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The PS1 target's runtime: what its parts tell each other (not for ports).
#pragma once

#include <cstddef>
#include <cstdint>

#include "bozo/ps1/recomp.h"

// GTE (gte.cpp)
uint32_t gte_read_data(Ctx *c, uint32_t r);
void gte_write_data(Ctx *c, uint32_t r, uint32_t v);
uint32_t gte_read_ctrl(Ctx *c, uint32_t r);
void gte_write_ctrl(Ctx *c, uint32_t r, uint32_t v);
void gte_command(Ctx *c, uint32_t cmd);
void gte_reset();
uint32_t gte_state_hash();

// The soft backend (soft_gpu.cpp): picture memory, the rasteriser, the display area, PNG output
void gpu_packet(const uint32_t *p, size_t n);
void gpu_image_word(uint32_t w);
uint32_t gpu_read();
void gpu_gp1(uint32_t v);
uint32_t gpu_vram_hash();
bool gpu_write_png(const char *path, bool wholeVram);
uint32_t gpu_texpage(); // the drawing mode (E1's bits 0-10, as GPUSTAT shows them)
// The displayed area as RGBA (R low, alpha 0x80) into out (at least 1024 x 512 words): its size; false when the display
// is off.
bool gpu_display_rgba(uint32_t *out, uint32_t &width, uint32_t &height);

// The primitive stream (runtime.cpp): words of primitives in GP0's format, split into packets (an image transfer's
// words after its packet) for the backend, counted in the per-frame record; and an ordering table drawn
void gp0_write(uint32_t w);
void gpu_note_draw_list();

// libcd (libcd.cpp): the drive's play position and reports, each VBlank
void libcd_vblank(Ctx *c);
// libcd's CD-DA (libcd.cpp): up to `frames` stereo samples of the playing track for this VBlank (0 when none plays)
size_t libcd_audio(int16_t *out, size_t frames);

// libspu (libspu.cpp): the mixer from the run's start, each VBlank's samples, the frame record's digest of them, and
// libcd's set-up of the CD's sound input (native CdInit)
namespace bozo::ps1 { struct LibspuData; struct Options; }
void spu_start(const bozo::ps1::LibspuData &data);
void spu_vblank();
uint64_t spu_audio_hash();
void spu_cd_reset();
const int16_t *spu_last_frames(size_t &count); // the last VBlank's samples (tests)
uint16_t spu_note_pitch(uint32_t centerNote, uint32_t centerFine, uint32_t note, uint32_t fine); // libspu's note to pitch

// The runtime (runtime.cpp): a DMA channel's end interrupt, a kernel event delivered, the run's options
void dma_complete(int ch);
void rt_deliver_event(Ctx *c, uint32_t cls, uint32_t spec);
const bozo::ps1::Options *rt_options();

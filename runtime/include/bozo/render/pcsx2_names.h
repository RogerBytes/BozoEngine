// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The names PCSX2 gives a game's textures in its texture dumps and replacement packs, so that a pack made for PCSX2 is
// taken as it is (texture_replace.h). A name holds what the GS reads, not the decoded picture:
//   <texture>[-<palette>][-r<width>x<height>]-<format>   (hex, but the region's size)
// - texture: XXH3-64 of the texture's data. A 32-bit, 8-bit or 4-bit texture at least a block each way: its GS blocks
//   (256 bytes each) as they are in the local memory, row by row of blocks. Any other (smaller than a block, or a format
//   that leaves some of the memory's bits to others: 24 and 16 bits, the H formats): its texels row by row, an index a
//   byte with a palette, else RGBA8 with TEXA applied.
// - palette: XXH3-64 of the 16 or 256 colours as RGBA8, in the order of the indices; indexed formats only.
// - r<width>x<height>: the part a REGION_CLAMP or REGION_REPEAT draw reads, when it reads a part.
// - format: PSM, TW << 6, TH << 10 and, for 24 and 16 bits, TA0 << 15, AEM << 23, TA1 << 24. (Bit 14 was TCC in older
//   versions' names: ignored.)
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace bozo::render
{
    struct Pcsx2Name
    {
        uint64_t texture = 0, palette = 0;
        uint32_t regionWidth = 0, regionHeight = 0;
        uint32_t format = 0;

        // From a file's name without its extension; false when it is not one of these (a mip level's "-mip1" included).
        static bool parse(std::string_view stem, Pcsx2Name &out);
        std::string text() const;
        // One number for it, for Texture::pcsx2: never 0.
        uint64_t key() const;
        // The format field of a TEX0 and TEXA.
        static uint32_t formatOf(uint64_t tex0, uint64_t texa);
        // Whether a texture of this TEX0 is hashed by its blocks as they are in the memory (else by its texels).
        static bool hashedByBlocks(uint64_t tex0);
    };
}

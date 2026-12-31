// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Block-compressed images (DDS files' BC1, BC2, BC3 and BC7) decoded to RGBA8 on the CPU: for a texture replacement whose
// blocks the GPU cannot take as they are (texture_replace.h: no whole mip chain, or a format not used there). Written from
// the formats' public specifications (EXT_texture_compression_s3tc, ARB_texture_compression_bptc).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace bozo::render
{
    enum class BlockFormat : uint8_t
    {
        Bc1, // 8 bytes a block, alpha 0 or 255
        Bc2, // 16 bytes, 4-bit alpha
        Bc3, // 16 bytes, interpolated alpha
        Bc7, // 16 bytes
    };
    constexpr size_t blockBytes(BlockFormat format) { return format == BlockFormat::Bc1 ? 8u : 16u; }
    // The bytes a width x height image takes.
    constexpr size_t blocksSize(BlockFormat format, uint32_t width, uint32_t height)
    {
        return ((size_t(width) + 3u) / 4u) * ((size_t(height) + 3u) / 4u) * blockBytes(format);
    }
    // One block's 16 texels, row by row, R in the low byte.
    void decodeBlock(BlockFormat format, const uint8_t *block, uint32_t out[16]);
    // An image of them; false when `size` is less than blocksSize.
    bool decodeBlocks(BlockFormat format, const uint8_t *blocks, size_t size, uint32_t width, uint32_t height, std::vector<uint32_t> &rgba);
}

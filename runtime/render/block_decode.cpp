// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// BC1, BC2, BC3 and BC7 blocks to RGBA8 (bozo/render/block_decode.h).
#include "bozo/render/block_decode.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace bozo::render
{
    namespace
    {
        // BC7's partitions (2 bits a texel, texel 0 the lowest) and anchor texels, by partition number: tables P2, P3, A2,
        // A3a and A3b of ARB_texture_compression_bptc.
        constexpr uint32_t kTwo[64] = {
            0x50505050, 0x40404040, 0x54545454, 0x54505040, 0x50404000, 0x55545450, 0x55545040, 0x54504000,
            0x50400000, 0x55555450, 0x55544000, 0x54400000, 0x55555440, 0x55550000, 0x55555500, 0x55000000,
            0x55150100, 0x00004054, 0x15010000, 0x00405054, 0x00004050, 0x15050100, 0x05010000, 0x40505054,
            0x00404050, 0x05010100, 0x14141414, 0x05141450, 0x01155440, 0x00555500, 0x15014054, 0x05414150,
            0x44444444, 0x55005500, 0x11441144, 0x05055050, 0x05500550, 0x11114444, 0x41144114, 0x44111144,
            0x15055054, 0x01055040, 0x05041050, 0x05455150, 0x14414114, 0x50050550, 0x41411414, 0x00141400,
            0x00041504, 0x00105410, 0x10541000, 0x04150400, 0x50410514, 0x41051450, 0x05415014, 0x14054150,
            0x41050514, 0x41505014, 0x40011554, 0x54150140, 0x50505500, 0x00555050, 0x15151010, 0x54540404,
        };
        constexpr uint32_t kThree[64] = {
            0xaa685050, 0x6a5a5040, 0x5a5a4200, 0x5450a0a8, 0xa5a50000, 0xa0a05050, 0x5555a0a0, 0x5a5a5050,
            0xaa550000, 0xaa555500, 0xaaaa5500, 0x90909090, 0x94949494, 0xa4a4a4a4, 0xa9a59450, 0x2a0a4250,
            0xa5945040, 0x0a425054, 0xa5a5a500, 0x55a0a0a0, 0xa8a85454, 0x6a6a4040, 0xa4a45000, 0x1a1a0500,
            0x0050a4a4, 0xaaa59090, 0x14696914, 0x69691400, 0xa08585a0, 0xaa821414, 0x50a4a450, 0x6a5a0200,
            0xa9a58000, 0x5090a0a8, 0xa8a09050, 0x24242424, 0x00aa5500, 0x24924924, 0x24499224, 0x50a50a50,
            0x500aa550, 0xaaaa4444, 0x66660000, 0xa5a0a5a0, 0x50a050a0, 0x69286928, 0x44aaaa44, 0x66666600,
            0xaa444444, 0x54a854a8, 0x95809580, 0x96969600, 0xa85454a8, 0x80959580, 0xaa141414, 0x96960000,
            0xaaaa1414, 0xa05050a0, 0xa0a5a5a0, 0x96000000, 0x40804080, 0xa9a8a9a8, 0xaaaaaa44, 0x2a4a5254,
        };
        constexpr uint8_t kAnchorTwo[64] = {
            15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
            15, 2, 8, 2, 2, 8, 8, 15, 2, 8, 2, 2, 8, 8, 2, 2,
            15, 15, 6, 8, 2, 8, 15, 15, 2, 8, 2, 2, 2, 15, 15, 6,
            6, 2, 6, 8, 15, 15, 2, 2, 15, 15, 15, 15, 15, 2, 2, 15,
        };
        constexpr uint8_t kAnchorThreeB[64] = {
            3, 3, 15, 15, 8, 3, 15, 15, 8, 8, 6, 6, 6, 5, 3, 3,
            3, 3, 8, 15, 3, 3, 6, 10, 5, 8, 8, 6, 8, 5, 15, 15,
            8, 15, 3, 5, 6, 10, 8, 15, 15, 3, 15, 5, 15, 15, 15, 15,
            3, 15, 5, 5, 5, 8, 5, 10, 5, 10, 8, 13, 15, 12, 3, 3,
        };
        constexpr uint8_t kAnchorThreeC[64] = {
            15, 8, 8, 3, 15, 15, 3, 8, 15, 15, 15, 15, 15, 15, 15, 8,
            15, 8, 15, 3, 15, 8, 15, 8, 3, 15, 6, 10, 15, 15, 10, 8,
            15, 3, 15, 10, 10, 8, 9, 10, 6, 15, 8, 15, 3, 6, 6, 8,
            15, 3, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 3, 15, 15, 8,
        };

        struct Mode
        {
            uint8_t subsets, partitionBits, rotationBits, selectionBits, colourBits, alphaBits, endpointP, sharedP, indexBits, secondBits;
        };
        constexpr Mode kModes[8] = {
            {3, 4, 0, 0, 4, 0, 1, 0, 3, 0}, {2, 6, 0, 0, 6, 0, 0, 1, 3, 0}, {3, 6, 0, 0, 5, 0, 0, 0, 2, 0}, {2, 6, 0, 0, 7, 0, 1, 0, 2, 0},
            {1, 0, 2, 1, 5, 6, 0, 0, 2, 3}, {1, 0, 2, 0, 7, 8, 0, 0, 2, 2}, {1, 0, 0, 0, 7, 7, 1, 0, 4, 0}, {2, 6, 0, 0, 5, 5, 1, 0, 2, 0},
        };
        constexpr uint8_t kWeights2[4] = {0, 21, 43, 64};
        constexpr uint8_t kWeights3[8] = {0, 9, 18, 27, 37, 46, 55, 64};
        constexpr uint8_t kWeights4[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
        const uint8_t *weights(uint32_t bits) { return bits == 2u ? kWeights2 : bits == 3u ? kWeights3 : kWeights4; }

        struct Bits
        {
            uint64_t low, high;
            uint32_t take(uint32_t n)
            {
                if (n == 0u)
                    return 0u;
                const uint32_t v = static_cast<uint32_t>(low & ((uint64_t(1) << n) - 1u));
                low = low >> n | high << (64u - n);
                high >>= n;
                return v;
            }
        };

        void decodeBc7(const uint8_t *block, uint32_t out[16])
        {
            uint32_t mode = 0;
            while (mode < 8u && !(block[0] >> mode & 1u))
                ++mode;
            if (mode == 8u) // reserved
            {
                std::fill_n(out, 16, 0u);
                return;
            }
            const Mode &m = kModes[mode];
            Bits bits{};
            std::memcpy(&bits.low, block, 8);
            std::memcpy(&bits.high, block + 8, 8);
            bits.take(mode + 1u);
            const uint32_t partition = bits.take(m.partitionBits), rotation = bits.take(m.rotationBits), selection = bits.take(m.selectionBits);
            const uint32_t ends = m.subsets * 2u;
            uint32_t end[6][4] = {}; // subset * 2 + endpoint; R, G, B, A
            for (uint32_t c = 0; c < 3u; ++c)
                for (uint32_t e = 0; e < ends; ++e)
                    end[e][c] = bits.take(m.colourBits);
            for (uint32_t e = 0; e < ends; ++e)
                end[e][3] = bits.take(m.alphaBits);
            uint32_t p[6] = {};
            if (m.endpointP)
                for (uint32_t e = 0; e < ends; ++e)
                    p[e] = bits.take(1);
            else if (m.sharedP)
                for (uint32_t e = 0; e < ends; e += 2u)
                    p[e] = p[e + 1u] = bits.take(1);
            const uint32_t extra = m.endpointP | m.sharedP;
            for (uint32_t e = 0; e < ends; ++e)
                for (uint32_t c = 0; c < 4u; ++c)
                {
                    const uint32_t own = c < 3u ? m.colourBits : m.alphaBits;
                    if (own == 0u)
                    {
                        end[e][c] = 255u;
                        continue;
                    }
                    const uint32_t n = own + extra, v = (extra ? end[e][c] << 1 | p[e] : end[e][c]) << (8u - n);
                    end[e][c] = v | v >> n;
                }
            uint8_t subset[16] = {};
            const uint32_t shape = m.subsets == 2u ? kTwo[partition] : m.subsets == 3u ? kThree[partition] : 0u;
            for (uint32_t i = 0; i < 16u; ++i)
                subset[i] = static_cast<uint8_t>(shape >> (2u * i) & 3u);
            const auto anchor = [&](uint32_t i) {
                return i == 0u || (m.subsets == 2u && i == kAnchorTwo[partition]) ||
                       (m.subsets == 3u && (i == kAnchorThreeB[partition] || i == kAnchorThreeC[partition]));
            };
            uint32_t first[16], second[16] = {};
            for (uint32_t i = 0; i < 16u; ++i)
                first[i] = bits.take(m.indexBits - (anchor(i) ? 1u : 0u));
            if (m.secondBits)
                for (uint32_t i = 0; i < 16u; ++i)
                    second[i] = bits.take(m.secondBits - (i == 0u ? 1u : 0u));
            const bool swapped = selection != 0u, two = m.secondBits != 0u;
            const uint32_t *colourIndex = swapped ? second : first, *alphaIndex = two && !swapped ? second : first;
            const uint8_t *colourWeights = weights(swapped ? m.secondBits : m.indexBits);
            const uint8_t *alphaWeights = weights(two && !swapped ? m.secondBits : m.indexBits);
            for (uint32_t i = 0; i < 16u; ++i)
            {
                const uint32_t *a = end[subset[i] * 2u], *b = end[subset[i] * 2u + 1u];
                const uint32_t wc = colourWeights[colourIndex[i]], wa = alphaWeights[alphaIndex[i]];
                uint32_t v[4];
                for (uint32_t c = 0; c < 4u; ++c)
                {
                    const uint32_t w = c < 3u ? wc : wa;
                    v[c] = ((64u - w) * a[c] + w * b[c] + 32u) >> 6;
                }
                if (rotation)
                    std::swap(v[3], v[rotation - 1u]);
                out[i] = v[0] | v[1] << 8 | v[2] << 16 | v[3] << 24;
            }
        }

        // The colours of a BC1 block (BC2's and BC3's second half: always four colours there).
        void decodeColours(const uint8_t *block, bool fourOnly, uint32_t out[16])
        {
            const uint32_t c0 = block[0] | block[1] << 8, c1 = block[2] | block[3] << 8;
            const auto expand = [](uint32_t c, uint32_t v[3]) {
                const uint32_t r = c >> 11 & 31u, g = c >> 5 & 63u, b = c & 31u;
                v[0] = r << 3 | r >> 2;
                v[1] = g << 2 | g >> 4;
                v[2] = b << 3 | b >> 2;
            };
            uint32_t a[3], b[3], colours[4] = {0, 0, 0, 0};
            expand(c0, a);
            expand(c1, b);
            const bool four = fourOnly || c0 > c1;
            for (uint32_t c = 0; c < 3u; ++c)
            {
                colours[0] |= a[c] << (8u * c);
                colours[1] |= b[c] << (8u * c);
                colours[2] |= (four ? (2u * a[c] + b[c]) / 3u : (a[c] + b[c]) / 2u) << (8u * c);
                colours[3] |= (four ? (a[c] + 2u * b[c]) / 3u : 0u) << (8u * c);
            }
            for (uint32_t i = 0; i < 4u; ++i)
                colours[i] |= i < 3u || four ? 0xff000000u : 0u;
            for (uint32_t i = 0; i < 16u; ++i)
                out[i] = colours[block[4u + i / 4u] >> (2u * (i & 3u)) & 3u];
        }
    }

    void decodeBlock(BlockFormat format, const uint8_t *block, uint32_t out[16])
    {
        if (format == BlockFormat::Bc7)
            return decodeBc7(block, out);
        if (format == BlockFormat::Bc1)
            return decodeColours(block, false, out);
        decodeColours(block + 8, true, out);
        if (format == BlockFormat::Bc2)
        {
            for (uint32_t i = 0; i < 16u; ++i)
                out[i] = (out[i] & 0xffffffu) | (block[i / 2u] >> (4u * (i & 1u)) & 15u) * 17u << 24;
            return;
        }
        uint32_t alpha[8] = {block[0], block[1]};
        if (alpha[0] > alpha[1])
            for (uint32_t i = 1; i < 7u; ++i)
                alpha[i + 1u] = ((7u - i) * alpha[0] + i * alpha[1]) / 7u;
        else
        {
            for (uint32_t i = 1; i < 5u; ++i)
                alpha[i + 1u] = ((5u - i) * alpha[0] + i * alpha[1]) / 5u;
            alpha[6] = 0u;
            alpha[7] = 255u;
        }
        uint64_t index = 0;
        std::memcpy(&index, block + 2, 6);
        for (uint32_t i = 0; i < 16u; ++i)
            out[i] = (out[i] & 0xffffffu) | alpha[index >> (3u * i) & 7u] << 24;
    }

    bool decodeBlocks(BlockFormat format, const uint8_t *blocks, size_t size, uint32_t width, uint32_t height, std::vector<uint32_t> &rgba)
    {
        if (size < blocksSize(format, width, height))
            return false;
        rgba.resize(static_cast<size_t>(width) * height);
        for (uint32_t y = 0; y < height; y += 4u)
            for (uint32_t x = 0; x < width; x += 4u, blocks += blockBytes(format))
            {
                uint32_t texels[16];
                decodeBlock(format, blocks, texels);
                const uint32_t w = std::min(4u, width - x), h = std::min(4u, height - y);
                for (uint32_t row = 0; row < h; ++row)
                    std::copy_n(texels + row * 4u, w, rgba.data() + static_cast<size_t>(y + row) * width + x);
            }
        return true;
    }
}

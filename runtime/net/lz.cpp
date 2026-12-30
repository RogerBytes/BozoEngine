// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/net/lz.h"

#include <algorithm>
#include <cstring>

namespace bozo::net::lz
{
    namespace
    {
        constexpr size_t kMinMatch = 4, kHashBits = 16, kMaxOffset = 65535, kLastLiterals = 5, kEndMargin = 12;

        inline uint32_t read32(const uint8_t *p)
        {
            uint32_t v;
            std::memcpy(&v, p, 4);
            return v;
        }
        inline uint32_t hash4(uint32_t v) { return (v * 2654435761u) >> (32 - kHashBits); }

        void putLength(std::vector<uint8_t> &out, size_t n) // the part of a length past the token's 15
        {
            while (n >= 255)
            {
                out.push_back(255);
                n -= 255;
            }
            out.push_back(static_cast<uint8_t>(n));
        }
    }

    std::vector<uint8_t> compress(const uint8_t *data, size_t size)
    {
        std::vector<uint8_t> out;
        out.reserve(size / 3 + 64);
        std::vector<uint32_t> table(size_t{1} << kHashBits, 0xFFFFFFFFu);
        size_t anchor = 0, i = 0;
        const size_t limit = size > kEndMargin ? size - kEndMargin : 0;
        while (i < limit)
        {
            const uint32_t h = hash4(read32(data + i));
            const uint32_t candidate = table[h];
            table[h] = static_cast<uint32_t>(i);
            if (candidate != 0xFFFFFFFFu && i - candidate <= kMaxOffset && read32(data + candidate) == read32(data + i))
            {
                size_t length = kMinMatch;
                const size_t maxLength = size - kLastLiterals - i;
                while (length < maxLength && data[candidate + length] == data[i + length])
                    ++length;
                const size_t literals = i - anchor;
                const size_t matchPart = length - kMinMatch;
                out.push_back(static_cast<uint8_t>((literals >= 15 ? 15 : literals) << 4 | (matchPart >= 15 ? 15 : matchPart)));
                if (literals >= 15)
                    putLength(out, literals - 15);
                out.insert(out.end(), data + anchor, data + i);
                const size_t offset = i - candidate;
                out.push_back(static_cast<uint8_t>(offset));
                out.push_back(static_cast<uint8_t>(offset >> 8));
                if (matchPart >= 15)
                    putLength(out, matchPart - 15);
                // A few positions inside the match enter the table too (so long repeats are found again).
                for (size_t k = i + 1; k < i + length && k < limit; k += 8)
                    table[hash4(read32(data + k))] = static_cast<uint32_t>(k);
                i += length;
                anchor = i;
            }
            else
                ++i;
        }
        // The last literals.
        const size_t literals = size - anchor;
        out.push_back(static_cast<uint8_t>((literals >= 15 ? 15 : literals) << 4));
        if (literals >= 15)
            putLength(out, literals - 15);
        out.insert(out.end(), data + anchor, data + size);
        return out;
    }

    bool decompress(const uint8_t *packed, size_t packedSize, uint8_t *out, size_t outSize)
    {
        size_t in = 0, o = 0;
        const auto length = [&](size_t base, bool &ok) {
            size_t n = base;
            if (base == 15)
                for (;;)
                {
                    if (in >= packedSize)
                    {
                        ok = false;
                        return n;
                    }
                    const uint8_t b = packed[in++];
                    n += b;
                    if (b != 255)
                        break;
                    if (n > outSize + packedSize)
                    {
                        ok = false;
                        return n;
                    }
                }
            return n;
        };
        while (in < packedSize)
        {
            const uint8_t token = packed[in++];
            bool ok = true;
            const size_t literals = length(token >> 4, ok);
            if (!ok || literals > packedSize - in || literals > outSize - o)
                return false;
            if (literals) // (an empty output has no address to give memcpy)
                std::memcpy(out + o, packed + in, literals);
            in += literals;
            o += literals;
            if (in == packedSize) // the last sequence has no match
                break;
            if (packedSize - in < 2)
                return false;
            const size_t offset = packed[in] | (static_cast<size_t>(packed[in + 1]) << 8);
            in += 2;
            const size_t matchLength = length(token & 15, ok) + kMinMatch;
            if (!ok || offset == 0 || offset > o || matchLength > outSize - o)
                return false;
            if (matchLength < 64)
                for (size_t k = 0; k < matchLength; ++k)
                    out[o + k] = out[o + k - offset];
            else if (offset == 1)
                std::memset(out + o, out[o - 1], matchLength);
            else
            {
                const size_t start = o - offset;
                for (size_t copied = 0; copied < matchLength;)
                {
                    const size_t count = std::min(offset + copied, matchLength - copied);
                    std::memcpy(out + o + copied, out + start, count);
                    copied += count;
                }
            }
            o += matchLength;
        }
        return o == outSize;
    }
}

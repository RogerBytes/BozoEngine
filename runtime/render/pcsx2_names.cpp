// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// PCSX2's texture names (bozo/render/pcsx2_names.h).
#include "bozo/render/pcsx2_names.h"

#include "bozo/hash.h"

#include <charconv>
#include <cstdio>

namespace bozo::render
{
    namespace
    {
        template <typename T>
        bool number(std::string_view text, T &out, int base)
        {
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out, base);
            return !text.empty() && error == std::errc{} && end == text.data() + text.size();
        }
        bool indexed(uint32_t psm) { return psm == 0x13u || psm == 0x14u || psm == 0x1bu || psm == 0x24u || psm == 0x2cu; }
        bool usesTexa(uint32_t psm) { return psm == 0x01u || psm == 0x31u || psm == 0x02u || psm == 0x0au || psm == 0x32u || psm == 0x3au; }
    }

    bool Pcsx2Name::parse(std::string_view stem, Pcsx2Name &out)
    {
        std::string_view parts[4];
        size_t count = 0;
        for (;;)
        {
            const size_t dash = stem.find('-');
            if (count == 4u)
                return false;
            parts[count++] = stem.substr(0, dash);
            if (dash == std::string_view::npos)
                break;
            stem.remove_prefix(dash + 1u);
        }
        Pcsx2Name name;
        if (count < 2u || parts[count - 1u].size() != 8u || !number(parts[count - 1u], name.format, 16) || !number(parts[0], name.texture, 16))
            return false;
        name.format &= ~(1u << 14);
        size_t at = 1;
        if (at < count - 1u && !parts[at].starts_with('r') && !number(parts[at++], name.palette, 16))
            return false;
        if (at < count - 1u)
        {
            const std::string_view region = parts[at++];
            const size_t x = region.find('x');
            if (!region.starts_with('r') || x == std::string_view::npos || !number(region.substr(1, x - 1u), name.regionWidth, 10) ||
                !number(region.substr(x + 1u), name.regionHeight, 10))
                return false;
        }
        if (at != count - 1u || indexed(name.format & 0x3fu) != (count > 2u && !parts[1].starts_with('r')))
            return false;
        out = name;
        return true;
    }

    std::string Pcsx2Name::text() const
    {
        char part[48];
        std::snprintf(part, sizeof(part), "%llx", static_cast<unsigned long long>(texture));
        std::string out = part;
        if (indexed(format & 0x3fu))
        {
            std::snprintf(part, sizeof(part), "-%llx", static_cast<unsigned long long>(palette));
            out += part;
        }
        if (regionWidth != 0u || regionHeight != 0u)
        {
            std::snprintf(part, sizeof(part), "-r%ux%u", regionWidth, regionHeight);
            out += part;
        }
        std::snprintf(part, sizeof(part), "-%08x", format);
        return out + part;
    }

    uint64_t Pcsx2Name::key() const
    {
        const uint64_t fields[4] = {texture, palette, uint64_t(regionWidth) << 32 | regionHeight, format};
        const uint64_t key = hash::xxh64(fields, sizeof(fields), 0x50435358324e414dull);
        return key ? key : 1u;
    }

    uint32_t Pcsx2Name::formatOf(uint64_t tex0, uint64_t texa)
    {
        const uint32_t psm = static_cast<uint32_t>(tex0 >> 20) & 0x3fu;
        uint32_t format = static_cast<uint32_t>(tex0 >> 20) & 0x3fffu; // PSM, TW, TH as TEX0 has them
        if (usesTexa(psm))
            format |= static_cast<uint32_t>(texa & 0xffu) << 15 | static_cast<uint32_t>(texa >> 15 & 1u) << 23 |
                      static_cast<uint32_t>(texa >> 32 & 0xffu) << 24;
        return format;
    }

    bool Pcsx2Name::hashedByBlocks(uint64_t tex0)
    {
        const uint32_t psm = static_cast<uint32_t>(tex0 >> 20) & 0x3fu;
        const uint32_t width = 1u << (tex0 >> 26 & 15u), height = 1u << (tex0 >> 30 & 15u);
        switch (psm)
        {
        case 0x00: case 0x30: return width >= 8u && height >= 8u;
        case 0x13: return width >= 16u && height >= 16u;
        case 0x14: return width >= 32u && height >= 16u;
        default: return false;
        }
    }
}

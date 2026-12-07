// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Read-only access to the player's .cue/.bin (track 1, raw MODE2/2352 sectors) and its ISO 9660 file system.
// For the PS1 target's libcd and its loader.
#include "disc.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>
#include <cctype>

static FILE *g_bin;
static std::vector<std::string> g_trackFiles;

bool disc_open(const std::string &cue)
{
    FILE *f = std::fopen(cue.c_str(), "rb");
    if (!f)
        return false;
    std::string dir = cue.substr(0, cue.find_last_of("/\\") + 1);
    char line[1024];
    while (std::fgets(line, sizeof line, f))
    {
        const char *p = std::strstr(line, "FILE \"");
        if (!p)
            continue;
        p += 6;
        const char *q = std::strchr(p, '"');
        if (q)
            g_trackFiles.push_back(dir + std::string(p, q));
    }
    std::fclose(f);
    if (g_trackFiles.empty())
        return false;
    g_bin = std::fopen(g_trackFiles[0].c_str(), "rb");
    return g_bin != nullptr;
}

size_t disc_track_count() { return g_trackFiles.size(); }

bool disc_read_raw(uint32_t lba, uint8_t out[2352])
{
    if (_fseeki64(g_bin, (int64_t)lba * 2352, SEEK_SET) != 0)
        return false;
    return std::fread(out, 1, 2352, g_bin) == 2352;
}

bool disc_read_user(uint32_t lba, uint8_t out[2048])
{
    uint8_t raw[2352];
    if (!disc_read_raw(lba, raw))
        return false;
    std::memcpy(out, raw + 24, 2048); // mode 2 form 1: 12 sync + 4 header + 8 subheader
    return true;
}

static bool read_extent(uint32_t lba, uint32_t size, std::vector<uint8_t> &out)
{
    out.resize((size + 2047) / 2048 * 2048);
    for (uint32_t i = 0; i < out.size() / 2048; ++i)
        if (!disc_read_user(lba + i, out.data() + i * 2048))
            return false;
    out.resize(size);
    return true;
}

static uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

bool disc_find(const std::string &path, uint32_t &lba, uint32_t &size)
{
    uint8_t pvd[2048];
    if (!disc_read_user(16, pvd) || std::memcmp(pvd + 1, "CD001", 5) != 0)
        return false;
    uint32_t dlba = le32(pvd + 156 + 2), dsize = le32(pvd + 156 + 10);
    std::string rest = path;
    std::transform(rest.begin(), rest.end(), rest.begin(), [](unsigned char ch) { return ch == '/' ? '\\' : std::toupper(ch); });
    while (!rest.empty() && rest[0] == '\\')
        rest.erase(0, 1);
    while (true)
    {
        const size_t cut = rest.find('\\');
        std::string part = rest.substr(0, cut);
        const bool last = cut == std::string::npos;
        if (last && part.find(';') == std::string::npos)
            part += ";1";
        std::vector<uint8_t> dir;
        if (!read_extent(dlba, dsize, dir))
            return false;
        bool found = false;
        for (size_t off = 0; off < dir.size();)
        {
            const uint8_t len = dir[off];
            if (len == 0)
            {
                off = (off / 2048 + 1) * 2048;
                continue;
            }
            std::string name((const char *)&dir[off + 33], dir[off + 32]);
            if (name == part)
            {
                dlba = le32(&dir[off + 2]);
                dsize = le32(&dir[off + 10]);
                found = true;
                break;
            }
            off += len;
        }
        if (!found)
            return false;
        if (last)
        {
            lba = dlba;
            size = dsize;
            return true;
        }
        rest = rest.substr(cut + 1);
    }
}

bool disc_read_file(const std::string &path, std::vector<uint8_t> &out)
{
    uint32_t lba, size;
    return disc_find(path, lba, size) && read_extent(lba, size, out);
}

// Absolute LBA of track k's INDEX 01 (k from 1): one .bin per track, each audio file starting with its 2-second
// pregap (INDEX 01 at 00:02:00 in this dump's .cue), the data track's at 00:00:00.
uint32_t disc_track_start(size_t k)
{
    uint64_t lba = 0;
    for (size_t i = 0; i + 1 < k && i < g_trackFiles.size(); ++i)
    {
        FILE *f = std::fopen(g_trackFiles[i].c_str(), "rb");
        if (!f) return 0;
        _fseeki64(f, 0, SEEK_END);
        lba += (uint64_t)_ftelli64(f) / 2352;
        std::fclose(f);
    }
    return (uint32_t)lba + (k >= 2 ? 150 : 0);
}

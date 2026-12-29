// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// A disc image whose drive went away and came back (a handheld's memory card after the PC slept): the open file is dead,
// the reads go on from the image opened again.
#include "bozo/libs/cd.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

using bozo::libs::DiscImage;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

// The descriptor the next file opened gets.
static int nextDescriptor()
{
#ifdef _WIN32
    const int d = _dup(2);
    _close(d);
#else
    const int d = dup(2);
    close(d);
#endif
    return d;
}

// The system's file under it gone, as a removed drive leaves it.
static void lose(int descriptor)
{
#ifdef _WIN32
    CloseHandle(reinterpret_cast<HANDLE>(_get_osfhandle(descriptor)));
#else
    close(descriptor);
#endif
}

static std::string image(const char *name, uint8_t mark)
{
    const std::string path = (std::filesystem::temp_directory_path() / name).string();
    std::vector<uint8_t> bytes(32u * 2048u, mark);
    bytes[16u * 2048u] = 1;
    std::memcpy(bytes.data() + 16u * 2048u + 1u, "CD001", 5);
    std::FILE *f = std::fopen(path.c_str(), "wb");
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    return path;
}

int main()
{
    const std::string path = image("bozo_reopen_a.iso", 0x5A), other = image("bozo_reopen_b.iso", 0xA5);
    {
        DiscImage disc;
        std::string error;
        const int first = nextDescriptor();
        CHECK(disc.open(path, error));
        const int second = nextDescriptor();
        const uint32_t laid = disc.addImage(other);
        CHECK(laid == 32u);
        uint8_t sector[2048] = {};
        CHECK(disc.read(20, 1, sector) && sector[0] == 0x5A);
        lose(first);
        std::memset(sector, 0, sizeof(sector));
        CHECK(disc.read(31, 1, sector) && sector[0] == 0x5A && sector[2047] == 0x5A);
        CHECK(disc.isOpen() && disc.sectors() == 32u);
        CHECK(disc.read(5, 1, sector) && sector[9] == 0x5A);
        lose(second);
        CHECK(disc.read(laid + 3u, 1, sector) && sector[0] == 0xA5);
        // Past the image's end the disc reads as zeros, without opening anything again.
        CHECK(disc.read(200, 1, sector) && sector[0] == 0u);
    }
    std::filesystem::remove(path);
    std::filesystem::remove(other);
    std::fprintf(stderr, failures ? "FAILED\n" : "disc reopen: ok\n");
    return failures ? 1 : 0;
}

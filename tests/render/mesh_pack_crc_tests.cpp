#include "bozo/render/mesh_pack.h"

#include <cstdint>
#include <cstdio>

namespace
{
    uint32_t reference(const uint8_t *data, size_t size, uint32_t seed = 0)
    {
        uint32_t crc = ~seed;
        for (size_t i = 0; i < size; ++i)
        {
            crc ^= data[i];
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
        return ~crc;
    }
}

int main()
{
    int failures = 0;
    const uint8_t check[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    if (const uint32_t got = bozo::render::packs::crc32(check, sizeof(check)); got != 0xCBF43926u)
    {
        std::printf("FAIL \"123456789\": 0x%08x, expected 0xcbf43926\n", got);
        ++failures;
    }
    uint8_t buffer[32];
    for (size_t i = 0; i < sizeof(buffer); ++i)
        buffer[i] = static_cast<uint8_t>(i * 37u + 11u);
    for (size_t offset = 0; offset < 8; ++offset)
        for (size_t size = 0; size <= 17; ++size)
        {
            const uint32_t got = bozo::render::packs::crc32(buffer + offset, size);
            const uint32_t want = reference(buffer + offset, size);
            if (got != want)
            {
                std::printf("FAIL offset %zu size %zu: 0x%08x, expected 0x%08x\n", offset, size, got, want);
                ++failures;
            }
        }
    // In pieces: each piece continues the CRC of the ones before.
    for (size_t split = 0; split <= sizeof(buffer); ++split)
    {
        const uint32_t got = bozo::render::packs::crc32(buffer + split, sizeof(buffer) - split, bozo::render::packs::crc32(buffer, split));
        const uint32_t want = reference(buffer, sizeof(buffer));
        if (got != want)
        {
            std::printf("FAIL split at %zu: 0x%08x, expected 0x%08x\n", split, got, want);
            ++failures;
        }
    }
    constexpr uint32_t seed = 0x12345678u;
    if (bozo::render::packs::crc32(nullptr, 0, seed) != seed)
    {
        std::printf("FAIL empty piece changed the running CRC\n");
        ++failures;
    }
    uint8_t large[65536 + 32];
    for (size_t i = 0; i < sizeof(large); ++i)
        large[i] = static_cast<uint8_t>((i * 37u) ^ (i >> 7));
    for (size_t offset = 0; offset < 16; ++offset)
    {
        const uint8_t *data = large + offset;
        const size_t size = sizeof(large) - offset;
        const uint32_t first = bozo::render::packs::crc32(data, 8191, seed);
        const uint32_t got = bozo::render::packs::crc32(data + 8191, size - 8191, first);
        const uint32_t want = reference(data, size, seed);
        if (got != want)
        {
            std::printf("FAIL seeded offset %zu: 0x%08x, expected 0x%08x\n", offset, got, want);
            ++failures;
        }
    }
    if (failures)
        return 1;
    std::printf("mesh pack crc32: all tests passed\n");
    return 0;
}

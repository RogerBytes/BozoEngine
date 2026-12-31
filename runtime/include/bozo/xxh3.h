// XXH3 (64 bits, no seed), written from the public xxHash specification (doc/xxhash_spec.md there). Apart from hash.h, which
// the recompiled code's pieces are made with (docs/fast-code.md): a change there makes them all again.
#pragma once

#include "bozo/hash.h"

namespace bozo::hash
{
    namespace detail
    {
        constexpr uint64_t kMx1 = 0x165667919E3779F9ull, kMx2 = 0x9FB21C651E98DF25ull;
        inline constexpr uint8_t kSecret[192] = {
            0xb8, 0xfe, 0x6c, 0x39, 0x23, 0xa4, 0x4b, 0xbe, 0x7c, 0x01, 0x81, 0x2c, 0xf7, 0x21, 0xad, 0x1c,
            0xde, 0xd4, 0x6d, 0xe9, 0x83, 0x90, 0x97, 0xdb, 0x72, 0x40, 0xa4, 0xa4, 0xb7, 0xb3, 0x67, 0x1f,
            0xcb, 0x79, 0xe6, 0x4e, 0xcc, 0xc0, 0xe5, 0x78, 0x82, 0x5a, 0xd0, 0x7d, 0xcc, 0xff, 0x72, 0x21,
            0xb8, 0x08, 0x46, 0x74, 0xf7, 0x43, 0x24, 0x8e, 0xe0, 0x35, 0x90, 0xe6, 0x81, 0x3a, 0x26, 0x4c,
            0x3c, 0x28, 0x52, 0xbb, 0x91, 0xc3, 0x00, 0xcb, 0x88, 0xd0, 0x65, 0x8b, 0x1b, 0x53, 0x2e, 0xa3,
            0x71, 0x64, 0x48, 0x97, 0xa2, 0x0d, 0xf9, 0x4e, 0x38, 0x19, 0xef, 0x46, 0xa9, 0xde, 0xac, 0xd8,
            0xa8, 0xfa, 0x76, 0x3f, 0xe3, 0x9c, 0x34, 0x3f, 0xf9, 0xdc, 0xbb, 0xc7, 0xc7, 0x0b, 0x4f, 0x1d,
            0x8a, 0x51, 0xe0, 0x4b, 0xcd, 0xb4, 0x59, 0x31, 0xc8, 0x9f, 0x7e, 0xc9, 0xd9, 0x78, 0x73, 0x64,
            0xea, 0xc5, 0xac, 0x83, 0x34, 0xd3, 0xeb, 0xc3, 0xc5, 0x81, 0xa0, 0xff, 0xfa, 0x13, 0x63, 0xeb,
            0x17, 0x0d, 0xdd, 0x51, 0xb7, 0xf0, 0xda, 0x49, 0xd3, 0x16, 0x55, 0x26, 0x29, 0xd4, 0x68, 0x9e,
            0x2b, 0x16, 0xbe, 0x58, 0x7d, 0x47, 0xa1, 0xfc, 0x8f, 0xf8, 0xb8, 0xd1, 0x7a, 0xd0, 0x31, 0xce,
            0x45, 0xcb, 0x3a, 0x8f, 0x95, 0x16, 0x04, 0x28, 0xaf, 0xd7, 0xfb, 0xca, 0xbb, 0x4b, 0x40, 0x7e,
        };
        inline uint64_t mulFold(uint64_t a, uint64_t b) // the low half of the 128-bit product xor its high half
        {
#ifdef __SIZEOF_INT128__
            const unsigned __int128 p = static_cast<unsigned __int128>(a) * b;
            return static_cast<uint64_t>(p) ^ static_cast<uint64_t>(p >> 64);
#else
            const uint64_t al = a & 0xffffffffu, ah = a >> 32, bl = b & 0xffffffffu, bh = b >> 32;
            const uint64_t ll = al * bl, hl = ah * bl, lh = al * bh, hh = ah * bh;
            const uint64_t mid = (ll >> 32) + (hl & 0xffffffffu) + lh;
            return (mid << 32 | (ll & 0xffffffffu)) ^ (hh + (hl >> 32) + (mid >> 32));
#endif
        }
        inline uint64_t swap64(uint64_t v)
        {
            v = (v & 0x00ff00ff00ff00ffull) << 8 | (v >> 8 & 0x00ff00ff00ff00ffull);
            v = (v & 0x0000ffff0000ffffull) << 16 | (v >> 16 & 0x0000ffff0000ffffull);
            return v << 32 | v >> 32;
        }
        inline uint64_t avalanche64(uint64_t v)
        {
            v = (v ^ v >> 33) * kP2;
            v = (v ^ v >> 29) * kP3;
            return v ^ v >> 32;
        }
        inline uint64_t avalanche3(uint64_t v)
        {
            v = (v ^ v >> 37) * kMx1;
            return v ^ v >> 32;
        }
        inline uint64_t mix16(const uint8_t *p, const uint8_t *secret)
        {
            return mulFold(rd64(p) ^ rd64(secret), rd64(p + 8) ^ rd64(secret + 8));
        }
        inline void accumulate(uint64_t acc[8], const uint8_t *stripe, const uint8_t *secret)
        {
            for (int i = 0; i < 8; ++i)
            {
                const uint64_t in = rd64(stripe + 8 * i), value = in ^ rd64(secret + 8 * i);
                acc[i ^ 1] += in;
                acc[i] += (value & 0xffffffffu) * (value >> 32);
            }
        }
    }

    // XXH3 (64 bits) of `len` bytes, no seed, the default secret (little-endian host).
    inline uint64_t xxh3_64(const void *data, size_t len)
    {
        using namespace detail;
        const uint8_t *const p = static_cast<const uint8_t *>(data);
        if (len == 0)
            return avalanche64(rd64(kSecret + 56) ^ rd64(kSecret + 64));
        if (len <= 3)
        {
            const uint32_t in = uint32_t(p[len - 1]) | uint32_t(len) << 8 | uint32_t(p[0]) << 16 | uint32_t(p[len >> 1]) << 24;
            return avalanche64(uint64_t(rd32(kSecret) ^ rd32(kSecret + 4)) ^ in);
        }
        if (len <= 8)
        {
            uint64_t v = (rd64(kSecret + 8) ^ rd64(kSecret + 16)) ^ (uint64_t(rd32(p + len - 4)) | uint64_t(rd32(p)) << 32);
            v ^= rotl(v, 49) ^ rotl(v, 24);
            v *= kMx2;
            v ^= (v >> 35) + len;
            v *= kMx2;
            return v ^ v >> 28;
        }
        if (len <= 16)
        {
            const uint64_t low = rd64(kSecret + 24) ^ rd64(kSecret + 32) ^ rd64(p);
            const uint64_t high = rd64(kSecret + 40) ^ rd64(kSecret + 48) ^ rd64(p + len - 8);
            return avalanche3(len + swap64(low) + high + mulFold(low, high));
        }
        if (len <= 240)
        {
            uint64_t acc = len * kP1;
            if (len <= 128)
            {
                for (size_t i = 0; i <= (len - 1) >> 5; ++i)
                    acc += mix16(p + 16 * i, kSecret + 32 * i) + mix16(p + len - 16 * i - 16, kSecret + 32 * i + 16);
                return avalanche3(acc);
            }
            for (size_t i = 0; i < 8; ++i)
                acc += mix16(p + 16 * i, kSecret + 16 * i);
            acc = avalanche3(acc);
            for (size_t i = 8; i < len >> 4; ++i)
                acc += mix16(p + 16 * i, kSecret + 16 * (i - 8) + 3);
            return avalanche3(acc + mix16(p + len - 16, kSecret + 119));
        }
        uint64_t acc[8] = {0xC2B2AE3Du, kP1, kP2, kP3, kP4, 0x85EBCA77u, kP5, 0x9E3779B1u};
        const size_t blocks = (len - 1) / 1024; // the whole blocks before the last (16 stripes of 64 bytes each)
        for (size_t b = 0; b < blocks; ++b)
        {
            for (size_t n = 0; n < 16; ++n)
                accumulate(acc, p + 1024 * b + 64 * n, kSecret + 8 * n);
            for (int i = 0; i < 8; ++i)
                acc[i] = (acc[i] ^ acc[i] >> 47 ^ rd64(kSecret + 128 + 8 * i)) * 0x9E3779B1u;
        }
        const uint8_t *const last = p + 1024 * blocks;
        for (size_t n = 0, stripes = (len - 1024 * blocks - 1) / 64; n < stripes; ++n)
            accumulate(acc, last + 64 * n, kSecret + 8 * n);
        accumulate(acc, p + len - 64, kSecret + 121);
        uint64_t result = len * kP1;
        for (int i = 0; i < 4; ++i)
            result += mulFold(acc[2 * i] ^ rd64(kSecret + 11 + 16 * i), acc[2 * i + 1] ^ rd64(kSecret + 19 + 16 * i));
        return avalanche3(result);
    }
}

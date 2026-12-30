// SPDX-License-Identifier: MIT
// The bench's IPU (bench-only): the variable-length codes the IPU decodes, from the MPEG-2 video standard (ISO/IEC
// 13818-2, annex B: tables B-1, B-2 to B-4, B-9 to B-15), each as its bit string, and the fixed tables of the
// standard (the zig-zag and alternate scans, the non-linear quantiser scale). Looked up through 16-bit windows.
#pragma once

#include <array>
#include <cstdint>

namespace bozo::bench_ipu::vlc
{
    // A code's decoding: its length in bits (0: no code there) and its two values
    struct Entry
    {
        uint8_t length = 0;
        int16_t a = 0, b = 0;
    };

    // A table of codes up to 16 bits, indexed by the next 16 bits of the stream
    struct Table
    {
        std::array<Entry, 65536> at{};
        const Entry &operator()(uint32_t next16) const { return at[next16 & 0xFFFFu]; }
    };

    // The DCT coefficient tables' runs for the two special codes
    constexpr int16_t kEndOfBlock = 64, kEscape = 65;

    const Table &addressIncrement();  // B-1: a = the increment (1-33), b = 0; escape a = 34, stuffing a = 35
    const Table &typeI();             // B-2: a = the macroblock's modes
    const Table &typeP();             // B-3
    const Table &typeB();             // B-4
    const Table &blockPattern();      // B-9: a = the coded block pattern (0-63)
    const Table &motionCode();        // B-10: a = the magnitude (0-16), without its sign bit
    const Table &dualPrime();         // B-11: a = -1, 0 or 1
    const Table &dcSizeLuma();        // B-12: a = dct_dc_size_luminance
    const Table &dcSizeChroma();      // B-13: a = dct_dc_size_chrominance
    const Table &coefficientsFirst(); // B-14, a non-intra block's first coefficient: a = run, b = level
    const Table &coefficients();      // B-14: a = run (64 the end of block, 65 the escape), b = level
    const Table &coefficientsIntra(); // B-15 (intra_vlc_format): the same

    // The macroblock modes' bits (the IPU's VDEC answers them so)
    enum Modes : int
    {
        kIntra = 1,
        kPattern = 2,
        kBackward = 4,
        kForward = 8,
        kQuant = 16,
        kDctInterlaced = 32,
        kMotionFrame = 128, // frame motion (motion_type 2, at bit 6)
    };

    extern const uint8_t kZigZag[64];
    extern const uint8_t kAlternate[64];
    extern const uint8_t kNonLinearScale[32];
}

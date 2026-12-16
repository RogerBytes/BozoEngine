// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// A byte-oriented LZ compressor in the LZ4 block layout (token, literals, 16-bit offset, match), written from the
// published format description, for the save state sent when a session starts: 32 MB of EE RAM, mostly zeros and
// repeats, goes in a few megabytes. No dependency, a few hundred MB/s.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace bozo::net::lz
{
    std::vector<uint8_t> compress(const uint8_t *data, size_t size);
    // Fills `out` (its size is the decompressed size, known from the offer); false when `packed` is malformed or does not
    // fill exactly out.size() bytes. Never reads or writes outside either buffer.
    bool decompress(const uint8_t *packed, size_t packedSize, uint8_t *out, size_t outSize);
}

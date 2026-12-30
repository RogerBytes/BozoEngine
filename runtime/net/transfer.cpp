// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/net/transfer.h"

#include "bozo/hash.h"

#include <algorithm>
#include <cstring>

namespace bozo::net
{
    void StateSender::begin(std::vector<uint8_t> packed, uint64_t rawBytes, uint32_t frame)
    {
        packed_ = std::move(packed);
        offer_ = OfferBody{};
        offer_.rawBytes = rawBytes;
        offer_.packedBytes = static_cast<uint32_t>(packed_.size());
        offer_.chunkBytes = kChunkBytes;
        offer_.chunks = static_cast<uint32_t>((packed_.size() + kChunkBytes - 1) / kChunkBytes);
        offer_.checksum = hash::xxh64(packed_.data(), packed_.size(), 0x5eed);
        offer_.frame = frame;
        active_ = true;
        base_ = 0;
        attempt_ = 0;
        acked_.assign(offer_.chunks, 0);
        sentAt_.assign(offer_.chunks, 0);
        lastMs_ = 0;
        budget_ = 0;
    }

    void StateSender::onAck(const AckBody &a)
    {
        if (!active_)
            return;
        if (a.done)
        {
            base_ = offer_.chunks;
            return;
        }
        if (a.attempt < attempt_)
            return; // from before the receiver started over
        if (a.attempt > attempt_)
        {
            attempt_ = a.attempt;
            base_ = 0;
            std::fill(acked_.begin(), acked_.end(), uint8_t{0});
            std::fill(sentAt_.begin(), sentAt_.end(), uint64_t{0});
        }
        const uint32_t base = std::min(a.base, offer_.chunks);
        for (uint32_t i = 0; i < base; ++i)
            acked_[i] = 1;
        for (uint32_t i = 0; i < 64; ++i)
            if ((a.mask >> i) & 1u)
            {
                const uint64_t at = static_cast<uint64_t>(a.base) + 1 + i;
                if (at < offer_.chunks)
                    acked_[at] = 1;
            }
        while (base_ < offer_.chunks && acked_[base_])
            ++base_;
    }

    void StateSender::due(uint64_t nowMs, uint32_t retryMs, uint32_t bytesPerSecond, std::vector<uint32_t> &out)
    {
        if (!active_ || done())
            return;
        if (bytesPerSecond)
        {
            // A token bucket, at most 50 ms of burst.
            const uint64_t since = lastMs_ ? nowMs - lastMs_ : 0;
            budget_ = std::min(budget_ + static_cast<double>(since) * bytesPerSecond / 1000.0, bytesPerSecond * 0.05 + kChunkBytes);
            if (!lastMs_)
                budget_ = kChunkBytes * 8;
        }
        lastMs_ = nowMs;
        // The window: a receiver's bitmap covers base + 1 .. base + 64, so nothing further is useful.
        const uint32_t end = static_cast<uint32_t>(std::min<uint64_t>(offer_.chunks, static_cast<uint64_t>(base_) + 65));
        for (uint32_t i = base_; i < end; ++i)
        {
            if (acked_[i])
                continue;
            if (sentAt_[i] != 0 && nowMs - sentAt_[i] < retryMs)
                continue;
            if (bytesPerSecond && budget_ < kChunkBytes)
                break;
            budget_ -= kChunkBytes;
            sentAt_[i] = nowMs ? nowMs : 1;
            out.push_back(i);
        }
    }

    const uint8_t *StateSender::chunk(uint32_t index, size_t &size) const
    {
        if (index >= offer_.chunks)
            return nullptr;
        const size_t at = static_cast<size_t>(index) * kChunkBytes;
        size = std::min<size_t>(kChunkBytes, packed_.size() - at);
        return packed_.data() + at;
    }

    bool StateReceiver::sane(const OfferBody &o)
    {
        return o.chunkBytes >= 64 && o.chunkBytes <= kMaxDatagram - 32 && o.rawBytes <= (1ull << 30) &&
               o.packedBytes <= (1u << 29) &&
               o.chunks == (static_cast<uint64_t>(o.packedBytes) + o.chunkBytes - 1) / o.chunkBytes;
    }

    bool StateReceiver::begin(const OfferBody &o)
    {
        if (!sane(o))
            return false;
        if (active_ && offer_.checksum == o.checksum && offer_.packedBytes == o.packedBytes && offer_.frame == o.frame &&
            (!complete() || verify()))
            return true; // the same one again (the offer is repeated until the first chunk comes)
        offer_ = o;
        active_ = true;
        packed_.assign(o.packedBytes, 0);
        got_.assign(o.chunks, 0);
        have_ = 0;
        base_ = 0;
        attempt_ = 0;
        return true;
    }

    bool StateReceiver::restart()
    {
        if (!active_ || attempt_ >= kMaxRestarts)
            return false;
        ++attempt_;
        std::fill(got_.begin(), got_.end(), uint8_t{0});
        have_ = 0;
        base_ = 0;
        return true;
    }

    bool StateReceiver::onChunk(uint32_t index, const uint8_t *data, size_t size)
    {
        if (!active_ || index >= offer_.chunks)
            return false;
        const size_t at = static_cast<size_t>(index) * offer_.chunkBytes;
        const size_t expect = std::min<size_t>(offer_.chunkBytes, packed_.size() - at);
        if (size != expect || got_[index])
            return false;
        std::memcpy(packed_.data() + at, data, size);
        got_[index] = 1;
        ++have_;
        while (base_ < offer_.chunks && got_[base_])
            ++base_;
        return true;
    }

    bool StateReceiver::verify() const
    {
        return complete() && hash::xxh64(packed_.data(), packed_.size(), 0x5eed) == offer_.checksum;
    }

    AckBody StateReceiver::ack(bool done) const
    {
        AckBody a;
        a.done = done;
        a.attempt = attempt_;
        a.base = base_;
        for (uint32_t i = 0; i < 64; ++i)
        {
            const uint64_t at = static_cast<uint64_t>(base_) + 1 + i;
            if (at < offer_.chunks && got_[at])
                a.mask |= 1ull << i;
        }
        return a;
    }
}

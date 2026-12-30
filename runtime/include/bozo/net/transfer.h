// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// A big blob (the host's compressed save state) over UDP: chunks sent in a window at a steady rate, the receiver
// acknowledging a base and a 64-chunk bitmap, the sender repeating what is not acknowledged after a timeout. Neither
// side touches a socket or a clock (the caller gives the time), so loss and reordering are tested alone.
#pragma once

#include "bozo/net/wire.h"

#include <cstdint>
#include <vector>

namespace bozo::net
{
    class StateSender
    {
    public:
        static constexpr uint32_t kChunkBytes = 1024;
        // Starts sending `packed` (the offer's frame and raw size are the caller's).
        void begin(std::vector<uint8_t> packed, uint64_t rawBytes, uint32_t frame);
        OfferBody offer() const { return offer_; }
        void setPlayers(uint8_t players) { offer_.players = players; } // the epoch's players, told in the offer
        void setNames(const std::array<std::string, 4> &names) { offer_.names = names; }
        bool active() const { return active_; }
        bool done() const { return active_ && base_ >= offer_.chunks; }
        void onAck(const AckBody &a);
        // The chunks to (re)send at `nowMs`: not acknowledged, inside the window, never sent or unanswered for
        // `retryMs`, within the rate (bytes a second, 0: no limit). Fills `out` with indices.
        void due(uint64_t nowMs, uint32_t retryMs, uint32_t bytesPerSecond, std::vector<uint32_t> &out);
        const uint8_t *chunk(uint32_t index, size_t &size) const;
        uint32_t acknowledged() const { return base_; }
        void cancel() { active_ = false; packed_.clear(); }

    private:
        std::vector<uint8_t> packed_;
        OfferBody offer_;
        bool active_ = false;
        uint32_t base_ = 0; // chunks before it are acknowledged
        uint8_t attempt_ = 0; // the receiver's
        std::vector<uint8_t> acked_;
        std::vector<uint64_t> sentAt_; // 0: never
        uint64_t lastMs_ = 0;
        double budget_ = 0;
    };

    class StateReceiver
    {
    public:
        // Takes an offer (false: it is absurd or the same transfer is already coming in, which is kept).
        bool begin(const OfferBody &o);
        bool active() const { return active_; }
        // A chunk of the transfer; true when it was new.
        bool onChunk(uint32_t index, const uint8_t *data, size_t size);
        bool complete() const { return active_ && have_ == offer_.chunks; }
        // Whether the bytes, joined, are what the offer's checksum says.
        bool verify() const;
        // Complete, but not what the checksum says: every chunk is asked for again (the acknowledgements' `attempt` tells
        // the sender). False after kMaxRestarts of them: it is not the link.
        static constexpr uint8_t kMaxRestarts = 3;
        bool restart();
        AckBody ack(bool done = false) const;
        const std::vector<uint8_t> &packed() const { return packed_; }
        const OfferBody &offer() const { return offer_; }
        uint32_t held() const { return have_; }
        void cancel() { active_ = false; packed_.clear(); got_.clear(); have_ = 0; }
        static bool sane(const OfferBody &o);

    private:
        OfferBody offer_;
        bool active_ = false;
        std::vector<uint8_t> packed_, got_;
        uint32_t have_ = 0, base_ = 0;
        uint8_t attempt_ = 0;
    };
}

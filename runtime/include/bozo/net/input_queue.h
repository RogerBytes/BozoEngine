// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The pad inputs of a lockstep session, by player and game frame: a ring that the session's thread fills with what the
// remote player sent and the game's thread with the local player's, and the game reads at frame F. The game does not pass
// frame F until every active player's input for F is here (has()). No sockets: the buffering and the stall rule are
// tested alone (tests/net/net_tests.cpp).
#pragma once

#include "bozo/net/wire.h"

#include <array>
#include <cstdint>
#include <mutex>

namespace bozo::net
{
    class InputQueue
    {
    public:
        static constexpr uint32_t kRing = 256; // frames kept per player: more than any delay plus the packets in flight

        // A new epoch: frames from `start` on, input delayed by `delay` frames: the first `delay` frames (start ..
        // start + delay - 1) of every active player are neutral on both sides, so nothing has to arrive for them. Active
        // players are the pad slots 0-3 given in `active` (a bit each).
        void reset(uint32_t start, uint32_t delay, uint32_t active);

        // An input for `frame` of `player` (a duplicate or a frame the ring no longer holds is ignored). True when new.
        bool put(int player, uint32_t frame, const PadWire &w);
        bool has(int player, uint32_t frame) const;
        // `frame`'s input, or (when missing) the newest earlier one, else neutral: what a frame the session abandoned reads.
        PadWire get(int player, uint32_t frame) const;
        // The first frame of `player` not received yet (everything before it is, in a row): the ack sent to the peer.
        uint32_t nextMissing(int player) const;
        // The newest frame received of the player (start - 1 when none).
        uint32_t newest(int player) const;
        // Every active player has `frame`: the game may run it.
        bool ready(uint32_t frame) const;
        // The frames [from, nextMissing-of-nobody) of `player` that exist, to send: copies `frame`'s input; false if gone.
        bool copy(int player, uint32_t frame, PadWire &out) const { return has(player, frame) ? (out = get(player, frame), true) : false; }

        uint32_t delay() const { return delay_; }
        uint32_t start() const { return start_; }
        bool active(int player) const { return player >= 0 && player < 4 && (active_ & (1u << player)) != 0; }

    private:
        struct Slot
        {
            uint32_t frame = 0;
            bool valid = false;
            PadWire pad;
        };
        struct Player
        {
            std::array<Slot, kRing> ring{};
            uint32_t contiguous = 0; // the first frame not received in a row
            uint32_t newest = 0;
            bool any = false;
        };
        bool hasLocked(int player, uint32_t frame) const;
        void advance(Player &p);
        mutable std::mutex mutex_;
        std::array<Player, 4> players_{};
        uint32_t start_ = 0, delay_ = 0, active_ = 0;
    };
}

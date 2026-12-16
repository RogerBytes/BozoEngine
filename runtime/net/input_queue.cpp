// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/net/input_queue.h"

namespace bozo::net
{
    void InputQueue::reset(uint32_t start, uint32_t delay, uint32_t active)
    {
        std::lock_guard lock(mutex_);
        start_ = start;
        delay_ = delay;
        active_ = active;
        for (int i = 0; i < 4; ++i)
        {
            Player &p = players_[static_cast<size_t>(i)];
            p = Player{};
            p.contiguous = start;
            if (!(active & (1u << i)))
                continue;
            for (uint32_t f = start; f < start + delay; ++f)
            {
                Slot &s = p.ring[f % kRing];
                s.frame = f, s.valid = true, s.pad = neutralWire();
            }
            p.contiguous = start + delay;
            p.newest = start + delay - (delay ? 1 : 0);
            p.any = delay != 0;
        }
    }

    void InputQueue::advance(Player &p)
    {
        for (;;)
        {
            const Slot &s = p.ring[p.contiguous % kRing];
            if (!s.valid || s.frame != p.contiguous)
                break;
            ++p.contiguous;
        }
    }

    bool InputQueue::put(int player, uint32_t frame, const PadWire &w)
    {
        std::lock_guard lock(mutex_);
        if (player < 0 || player > 3 || !(active_ & (1u << player)))
            return false;
        Player &p = players_[static_cast<size_t>(player)];
        // Before the epoch, already passed (the ring would wrap onto live frames), or absurdly far ahead: not ours.
        if (frame < start_ || frame < p.contiguous || frame - p.contiguous >= kRing)
            return false;
        Slot &s = p.ring[frame % kRing];
        if (s.valid && s.frame == frame)
            return false;
        s.frame = frame, s.valid = true, s.pad = w;
        if (!p.any || frame > p.newest)
            p.newest = frame, p.any = true;
        if (frame == p.contiguous)
            advance(p);
        return true;
    }

    bool InputQueue::hasLocked(int player, uint32_t frame) const
    {
        if (player < 0 || player > 3)
            return false;
        const Slot &s = players_[static_cast<size_t>(player)].ring[frame % kRing];
        return s.valid && s.frame == frame && (active_ & (1u << player));
    }

    bool InputQueue::has(int player, uint32_t frame) const
    {
        std::lock_guard lock(mutex_);
        return hasLocked(player, frame);
    }

    PadWire InputQueue::get(int player, uint32_t frame) const
    {
        std::lock_guard lock(mutex_);
        if (hasLocked(player, frame))
            return players_[static_cast<size_t>(player)].ring[frame % kRing].pad;
        if (player >= 0 && player < 4 && (active_ & (1u << player)))
        {
            // Hold the newest earlier input (looking back a few frames at most).
            for (uint32_t back = 1; back <= 16 && back <= frame; ++back)
                if (hasLocked(player, frame - back))
                    return players_[static_cast<size_t>(player)].ring[(frame - back) % kRing].pad;
        }
        return neutralWire();
    }

    uint32_t InputQueue::nextMissing(int player) const
    {
        std::lock_guard lock(mutex_);
        return player >= 0 && player < 4 ? players_[static_cast<size_t>(player)].contiguous : 0;
    }

    uint32_t InputQueue::newest(int player) const
    {
        std::lock_guard lock(mutex_);
        if (player < 0 || player > 3)
            return 0;
        const Player &p = players_[static_cast<size_t>(player)];
        return p.any ? p.newest : start_ - 1;
    }

    bool InputQueue::ready(uint32_t frame) const
    {
        std::lock_guard lock(mutex_);
        for (int i = 0; i < 4; ++i)
            if ((active_ & (1u << i)) && !hasLocked(i, frame))
                return false;
        return true;
    }
}

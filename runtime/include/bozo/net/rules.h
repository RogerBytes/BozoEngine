// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// What the rest of the engine (and a port) needs to know about online co-op, with nothing to link: whether a netplay
// session is live (docs/netplay.md, "Rules while a session is live"). Header only.
#pragma once

#include <array>
#include <atomic>
#include <mutex>
#include <string>

// Ports test for this to use playerMask() / playerCount() / localPlayer() (engines from 0.7.69: up to four players).
#define BOZO_NET_PLAYER_MASK 1

namespace bozo::net
{
    namespace detail
    {
        inline std::atomic<bool> &liveFlag() noexcept
        {
            static std::atomic<bool> live{false};
            return live;
        }
    }

    namespace detail
    {
        inline std::atomic<int> &remoteSlotValue() noexcept
        {
            static std::atomic<int> slot{-1};
            return slot;
        }
    }

    // Any thread: a lockstep session is running (both players' games are being held to the same frames). While it is:
    // no fast forward, no pause, no frame cap change, no cheats, no state load but the host's (a synchronised one).
    // A port's own code that changes what the game computes (cheats, debug keys, a speed option) checks this.
    inline bool live() noexcept { return detail::liveFlag().load(std::memory_order_acquire); }
    inline void setLive(bool on) noexcept { detail::liveFlag().store(on, std::memory_order_release); }

    // The pad player (0-3: port 1 slot 0 is 0, port 2's pad 1, a multitap's slots 0-3) the other player of the session
    // controls, -1 outside a session. A port's override that wants that player's input reads
    // libraries().pad.peek(remotePlayer(), libraries().framesEnded): the same on both machines at every frame.
    // Any thread: this machine is the guest of a live session (its F5 and F7 do nothing: the host's states are the
    // session's, bozo/net/lockstep.h).
    namespace detail
    {
        inline std::atomic<bool> &guestFlag() noexcept
        {
            static std::atomic<bool> guest{false};
            return guest;
        }
    }
    inline bool guest() noexcept { return live() && detail::guestFlag().load(std::memory_order_acquire); }
    inline void setGuest(bool on) noexcept { detail::guestFlag().store(on, std::memory_order_release); }

    inline int remotePlayer() noexcept { return detail::remoteSlotValue().load(std::memory_order_acquire); }
    inline void setRemotePlayer(int player) noexcept { detail::remoteSlotValue().store(player, std::memory_order_release); }

    // Every player of the live session, a bit per pad slot (0x3: players 1 and 2; up to four), 0 outside one, and the
    // slot this machine plays (-1 outside one). The same on every machine from the frame the session's epoch starts, so a
    // port that hands parts of the game to players reads them each frame (a player who leaves starts a new epoch without
    // it). Any thread.
    namespace detail
    {
        inline std::atomic<unsigned> &playerMaskValue() noexcept
        {
            static std::atomic<unsigned> mask{0};
            return mask;
        }
        inline std::atomic<int> &localSlotValue() noexcept
        {
            static std::atomic<int> slot{-1};
            return slot;
        }
    }
    inline unsigned playerMask() noexcept { return live() ? detail::playerMaskValue().load(std::memory_order_acquire) : 0u; }
    inline int playerCount() noexcept
    {
        int n = 0;
        for (unsigned m = playerMask(); m; m &= m - 1)
            ++n;
        return n;
    }
    inline int localPlayer() noexcept { return live() ? detail::localSlotValue().load(std::memory_order_acquire) : -1; }
    inline void setPlayers(unsigned mask, int local) noexcept
    {
        detail::playerMaskValue().store(mask, std::memory_order_release);
        detail::localSlotValue().store(local, std::memory_order_release);
    }

    // The name each player chose (the Online co-op tab's "Your name", --net-name), by pad slot: "" for none or outside a
    // session. The same on every machine from the epoch's start; for what a port shows only (labels), never for what the
    // game computes. Any thread. (BOZO_NET_PLAYER_NAMES: engines from 0.7.75.)
#define BOZO_NET_PLAYER_NAMES 1
    namespace detail
    {
        struct Names
        {
            std::mutex m;
            std::array<std::string, 4> names;
        };
        inline Names &namesValue()
        {
            static Names n;
            return n;
        }
    }
    inline std::string playerName(int slot)
    {
        if (!live() || slot < 0 || slot > 3)
            return {};
        auto &n = detail::namesValue();
        std::lock_guard lock(n.m);
        return n.names[static_cast<size_t>(slot)];
    }
    inline void setPlayerNames(const std::array<std::string, 4> &names)
    {
        auto &n = detail::namesValue();
        std::lock_guard lock(n.m);
        n.names = names;
    }
}

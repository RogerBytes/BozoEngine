// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Invite codes (docs/netplay.md): the host shows a short code and the others type it, with no address and no
// forwarded port. wyrmyon's UDP bridge (MarcDownHQ/wyrmyon, crates/link-udp, MIT) pairs the machines over the public
// magic-wormhole mailbox and links them over iroh: directly through the routers when they let it, through a relay when
// not, encrypted either way. The session's datagrams cross it unchanged: the host's Session listens on a loopback port
// the bridge feeds, a guest's Session talks to a loopback port the bridge opens.
//
// The bridge is a shared library beside the executable (wyrmyon_link_udp.dll, libwyrmyon_link_udp.so), loaded the first
// time a code is asked for; without it, invite codes are unavailable and address play still works.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace bozo::net
{
    struct InviteStatus
    {
        enum Phase { Waiting, Linked, Ended } phase = Waiting;
        int linked = 0;       // channels up (a guest: 0 or 1)
        bool relayed = false; // one of them goes through a relay
        std::string text;     // the bridge's last news
    };

    class Invite
    {
    public:
        ~Invite();
        Invite(const Invite &) = delete;
        Invite &operator=(const Invite &) = delete;

        // Whether the bridge library can be loaded (`why` when not).
        static bool available(std::string &why);
        // A host whose guests reach 127.0.0.1:port. `game`: the game's tag (a code of another game is refused).
        static std::unique_ptr<Invite> host(const std::string &game, uint16_t port, std::string &error);
        // A guest of the host with this code.
        static std::unique_ptr<Invite> join(const std::string &game, const std::string &code, std::string &error);

        std::string code() const;  // the host's code
        uint16_t port() const;     // a guest's loopback port once linked (0 before)
        InviteStatus status() const;

        // Whether text the player typed is an invite code rather than an address ("4817263-word-word").
        static bool looksLikeCode(const std::string &text);

    private:
        explicit Invite(void *bridge) : bridge_(bridge) {}
        void *bridge_ = nullptr;
    };
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Online co-op for the free host (docs/netplay.md): a lockstep session between two machines running the same game, the
// only thing on the wire the controllers. This is the glue between a net::Session and a host::FreeHost:
//   - the host's state, taken at the dispatcher's safe point, goes to the guest, who loads it; both start on that frame;
//   - the game's frame end publishes the local pad `delay` frames ahead and stalls until the other player's input for the
//     frame is here (never a spin: Session::waitFrame);
//   - every `hashInterval` frames both hash EE RAM and the port's named sections and compare; a mismatch is reported and
//     the host sends its state again;
//   - while the session is live the game runs by the rules (no fast forward, no pause, no cheats, memory cards in
//     memory, state loads only by the host and sent to both).
// Online is off until a player starts a session: no socket is opened before host() or join().
#pragma once

#include "bozo/host/free_host.h"
#include "bozo/net/invite.h"
#include "bozo/net/netinput.h"
#include "bozo/net/rules.h"
#include "bozo/net/session.h"

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Ports test for this to set NetplayOptions::waiting (engines from 0.7.73).
#define BOZO_NET_WAITING 1

namespace bozo::net
{
    struct NetplayOptions
    {
        std::string gameTag;       // FreeOptions::gameTag
        std::string portVersion;   // the port's own version ("0.9.0"); both sides must have the same
        uint64_t buildHash = 0;    // the port's build identity; 0: the running executable's hash
        // The port's state sections whose bytes are compared between the machines as well as EE RAM (host-only state, like
        // a texture cache, is never named).
        std::vector<std::string> hashSections;
        // A number the port computes from the state its game depends on that lives outside EE RAM and outside a named
        // section (a native generator's draws, a host-side stream): compared with the sections at every hash, from the
        // game's thread at the same frame on every machine. Same on two machines that hold the same game state.
        std::function<uint64_t()> portDigest;
        std::function<uint32_t()> frameRate; // frames a second the game is held to (60 when unset)
        std::string cardFolder;    // where the session's memory cards are exported (empty: nowhere)
        std::function<void(const std::string &)> notify; // a line for the player (app::notify)
        // While the game is held for the session (the state on its way, another player's inputs late): a line for the
        // player (app::showWaiting; a literal), nullptr when it goes on. Called from the game's thread, twice a frame.
        std::function<void(const char *)> waiting;
        bool autoRepair = true;    // the host resends its state at a desync
        bool hold = false;         // the game waits at its first frame end until the session is on (tests)
        uint8_t holdPlayers = 0;   // with hold, the host: until this many players are in (0: the first guest is enough)
        // The players the game takes (2-4, the host included): a host refuses more. A game with four-player play (or a
        // port that gives guests parts of a one-player game) says 4.
        uint8_t maxPlayers = 2;
        // The file that keeps the player's name between runs (one line of UTF-8; empty: not kept). The Online co-op tab
        // edits it; a session started without a name of its own (--net-name, HostSettings::name) takes it.
        std::string nameFile;
    };

    struct HostSettings
    {
        uint16_t port = 7777;
        uint8_t delay = 3;         // frames of input delay (1-15)
        uint8_t slot = 0;          // the host's pad slot
        uint16_t hashInterval = 60;
        // An invite code (bozo/net/invite.h) instead of a forwarded port: the session listens on a free loopback port
        // the code's bridge feeds (`port` unused). False: the others join the address and `port`.
        bool invite = false;
        std::string name;          // the player's name, shown to the others (playerName)
    };
    struct JoinSettings
    {
        std::string address;       // "1.2.3.4:7777", or the host's invite code ("4817263-word-word")
        uint8_t slot = 1;          // the pad slot the guest asks for
        std::string name;          // the player's name, shown to the others (playerName)
    };

    struct LockstepStatus
    {
        bool hasSession = false;
        bool live = false;         // inputs flow, the rules are on
        SessionStatus session;
        std::string message;       // the last thing worth telling the player (also after the session ended)
        bool autoRepair = true;
        std::string exportedCards; // where the session's memory cards were written, when they were
        // Invite codes: whether this side uses one (host or guest), the host's code to give, a guest still waiting for its
        // link (no session yet), and the bridge's state.
        bool hasInvite = false;
        std::string inviteCode;
        bool inviting = false;
        InviteStatus invite;
    };

    class Lockstep final : public host::SyncHooks
    {
    public:
        Lockstep(host::FreeHost &host, NetplayOptions options);
        ~Lockstep() override;

        // The player starts a session (any thread). False with `error` (a port in use, an address that is not one).
        bool startHost(const HostSettings &settings, std::string &error);
        bool startJoin(const JoinSettings &settings, std::string &error);
        // Leaves the session (any thread): the others are told. The host leaving ends it for everyone; a guest leaving, the
        // host and the other guests go on from a new state without it.
        void leave();
        // Host: sends the state again now (the Resync button).
        void resync();
        void setAutoRepair(bool on) { autoRepair_ = on; }
        // The player's name (any thread): shown to the others from the next session's start (playerName). Kept in
        // NetplayOptions::nameFile.
        std::string name() const;
        void setName(const std::string &name);
        // Tests: the datagrams this session sends are dropped / reordered at these percentages.
        void setTestLoss(unsigned dropPercent, unsigned reorderPercent) { testLoss_ = dropPercent, testReorder_ = reorderPercent; }
        // Tests: this machine flips a byte of EE RAM once, when this many frames have ended (the desync detector must find
        // it and the host's state repair it). 0: never.
        void setTestCorruption(uint64_t frame) { testCorruptAt_ = frame; }
        // Writes the session's memory cards to <cardFolder>/netplay/<time>/mc0, mc1 (game thread or a quiet game); the
        // folder in `folder`.
        bool exportCards(std::string &folder);
        LockstepStatus status() const;
        // The pad slot the remote player controls, -1 when there is no live session (the same as net::remotePlayer()).
        int remoteSlot() const { return remotePlayer(); }

        // host::SyncHooks
        void frameEnded(uint64_t frames) override;
        void safePoint() override;
        bool allowLoad(const std::string &path) override;
        void loaded() override;

        // At the end of a headless run (the game's thread finished): lets the other side take the last inputs, then leaves.
        void finish();

    private:
        std::shared_ptr<Session> session() const;
        void attach(std::shared_ptr<Session> s);
        void enter(Session &s);        // lockstep mode on: the host's switches, the pad source, the cards
        void teardown(const std::string &why);
        bool finished(Session &s, uint64_t frame) const; // ended, with no frame left to play
        void hostGiveState(Session &s);
        void guestTakeState(Session &s);
        void startEpoch(Session &s, uint32_t frame);
        void say(const std::string &line);
        uint32_t frameRate() const { return options_.frameRate ? options_.frameRate() : 60u; }
        bool joinAddress(const JoinSettings &settings, std::string &error);
        void stopJoiner();

        host::FreeHost &host_;
        NetplayOptions options_;
        mutable std::mutex m_;
        std::shared_ptr<Session> session_;
        std::shared_ptr<Invite> invite_; // under m_
        std::thread joiner_;             // a guest's wait for its invite's link (the player's thread starts and ends it)
        std::atomic<bool> joinCancel_{false}, joining_{false};
        std::string message_, exported_;
        std::atomic<bool> autoRepair_{true}, live_{false};
        mutable std::mutex nameM_;
        std::string name_;
        // The game's thread only:
        InputQueue *queue_ = nullptr; // the session's
        std::unique_ptr<NetInput> netInput_;
        libs::PadInput *previousInput_ = nullptr;
        bool entered_ = false, isHost_ = false;
        bool played_ = false; // an epoch began since enter(): the cards are the session's
        uint32_t nextLocal_ = 0;
        uint32_t interval_ = 60;
        int64_t hashDue_ = -1;
        bool waitingSafe_ = false;
        unsigned testLoss_ = 0, testReorder_ = 0;
        uint64_t testCorruptAt_ = 0;
    };

    // The command line's part (--net-host, --net-join ...): a port's argument loop hands each argument to consume().
    //   --net-host [port]   host a session on that UDP port (7777)
    //   --net-join addr     join the host at addr (1.2.3.4:7777), or with its invite code (4817263-word-word)
    //   --net-invite [file] host with an invite code instead of a forwarded port; the code is written to `file` (or
    //                       printed)
    //   --net-delay n       input delay in frames (3)       --net-slot n   the pad slot to play (host 0, guest 1)
    //   --net-hash n        frames between state hashes (60)
    //   --net-hold          hold the game at its first frame until the session is on (headless runs, tests)
    //   --net-players n     with --net-hold, the host: until n players (itself included) are in
    //   --net-corrupt n     test: flip a byte of EE RAM on this machine at frame n (the detector must report it)
    //   --net-loss p[,r]    test: drop p% of the datagrams, delay r% of them (also BOZO_NET_TEST_LOSS)
    struct CommandLine
    {
        enum Mode { None, Host, Join } mode = None;
        std::string address;
        std::string inviteFile;
        HostSettings host;
        JoinSettings join;
        bool hold = false;
        uint8_t holdPlayers = 0;
        unsigned loss = 0, reorder = 0;
        uint64_t corruptAt = 0;
        std::string problem; // the first option whose value is not a number it takes: start() refuses with it
        bool consume(const std::string &arg, const std::function<std::string()> &value);
        // Starts what was asked (after the Lockstep exists, before the game runs). True when none was asked.
        bool start(Lockstep &lockstep, std::string &error) const;
    };

    // The running executable's hash (cached): the default build identity.
    uint64_t executableHash();
    std::string platformName();
}

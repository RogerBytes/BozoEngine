// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// A netplay session over UDP between a host and up to three guests (a star: every guest talks to the host only, the host
// relays every player's inputs to the others): the handshake (the builds must match), the pad inputs by frame (small
// redundant packets, loss and reordering tolerated), the round trip, the save state that starts it (host to guest, in
// chunks), the periodic state hashes both sides compare, and the stall: the game's thread waits in waitFrame() until
// every player's input for its frame is here (a condition variable with a timeout, never a spin).
//
// One thread of its own does the receiving and the timers; the game's thread calls publishLocal() and waitFrame() once a
// frame. Nothing here knows the game: the glue to the free host is net::Lockstep (docs/netplay.md).
#pragma once

#include "bozo/net/input_queue.h"
#include "bozo/net/transfer.h"
#include "bozo/net/udp.h"
#include "bozo/net/wire.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace bozo::net
{
    struct SessionConfig
    {
        bool host = true;
        uint16_t port = 0;           // host: the UDP port to listen on; guest: the local port (0: any)
        std::string remote;          // guest: the host's "address:port"
        bool loopbackOnly = false;   // tests: bind 127.0.0.1 only
        BuildId build;
        uint8_t delay = 3;           // host: input delay in frames (the guest takes the host's)
        uint16_t hashInterval = 60;  // host: frames between state hashes (the guest takes the host's)
        uint8_t hostSlot = 0;        // host: its pad slot (0-3)
        uint8_t wantedSlot = 1;      // guest: the pad slot it asks for (the host may give another)
        uint8_t maxPlayers = 2;      // host: the players the game takes, the host included (2-4); more are refused
        std::string name;
        uint32_t timeoutMs = 10000;  // a peer silent this long is gone
        uint32_t stateBytesPerSecond = 4000000; // the state's chunks go at this rate (0: unlimited)
        unsigned testLoss = 0, testReorder = 0; // percent of datagrams dropped / reordered (tests, BOZO_NET_TEST_LOSS)
        uint32_t testSeed = 1;
    };

    enum class SessionState
    {
        Idle,
        Listening,     // host: waiting for the first guest
        Connecting,    // guest: Hello sent, no answer yet
        Accepted,      // the handshake is done: the host's state is next
        Transferring,  // the host's state is on its way (or being loaded)
        Running,       // inputs flow
        Ended,         // over: status().text says why
    };
    const char *name(SessionState s);

    struct Desync
    {
        uint32_t frame = 0;
        HashRecord local, remote;
        bool ram = false, sections = false; // which differ
    };

    struct PeerStatus
    {
        Endpoint address;
        uint8_t slot = 1;           // its pad slot
        std::string name;
        double rttMs = 0;
        bool playing = false;       // in the current epoch (false: its state is on its way)
    };

    struct SessionStatus
    {
        SessionState state = SessionState::Idle;
        std::string text;           // a line for the player: what is going on, or why it ended
        bool ended = false, failed = false; // failed: ended by an error, not by a Bye
        bool host = false;
        uint8_t localSlot = 0, remoteSlot = 1, delay = 3; // remoteSlot: the first other player
        uint8_t players = 0;        // the pad slots of the current epoch (a bit each)
        std::vector<PeerStatus> peers; // the host: its guests; a guest: the host
        uint16_t epoch = 0;
        Endpoint peer;              // the first peer (a guest: the host)
        uint16_t port = 0;          // the local UDP port
        double rttMs = 0;           // the round trip, smoothed (the slowest peer's)
        uint64_t stalls = 0;        // frames that had to wait for the other player
        double stalledMs = 0;       // the time they waited
        uint64_t sent = 0, received = 0, badPackets = 0;
        uint32_t desyncs = 0, repairs = 0;
        bool desynced = false;      // a mismatch not repaired yet
        Desync lastDesync;
        uint32_t lastMatchedFrame = 0; // the newest frame whose hashes matched
        float transfer = 0;         // 0-1 while the state is being sent or received
        BuildId peerBuild;
        uint32_t frame = 0;         // the newest frame the game published
    };

    enum class Wait { Ready, Interrupted, Ended, Aborted };

    class Session
    {
    public:
        Session() = default;
        ~Session() { stop("closed"); }
        Session(const Session &) = delete;
        Session &operator=(const Session &) = delete;

        // Opens the socket and starts the thread (the first thing that touches the network). False with `error`.
        bool start(const SessionConfig &config, std::string &error);
        // Sends a Bye and ends (the thread is joined). Safe to call twice, from any thread but the session's.
        void stop(const std::string &reason);

        SessionStatus status() const;
        SessionState state() const;
        bool running() const { return state() == SessionState::Running; }
        bool ended() const { return state() == SessionState::Ended; }
        const SessionConfig &config() const { return config_; }

        // Called on the session's thread when the game's thread has something to do at its next safe point (the host has
        // a guest to give the state to, the guest's state is coming, a desync, the end): wake it. Set before start().
        std::function<void()> onAttention;

        // ---- the game's thread ----
        InputQueue &inputs() { return queue_; }
        uint16_t hashInterval() const { return hashIntervalNow_.load(); } // the host's, once accepted
        uint8_t localSlot() const { return localSlot_.load(); }
        uint8_t remoteSlot() const { return remoteSlot_.load(); }
        // The pad slots of the current epoch (a bit each): every machine of the session plays exactly these.
        uint8_t players() const { return players_.load(); }
        // Each pad slot's player's name ("" none) in the current epoch: the same on every machine.
        std::array<std::string, 4> names() const;

        // A new epoch starts at `frame` (the first frame both sides run from the state): the queue is reset (the first
        // `delay` frames neutral), the hashes forgotten, the state Running.
        void beginEpoch(uint32_t frame);
        // This peer's input for `frame` (the pad `delay` frames ahead of the game's): stored, and sent at once.
        void publishLocal(uint32_t frame, const libs::PadInputState &pad);
        // Stalls until every player's input for `frame` is here. Interrupted: a state transfer or a desync wants the safe
        // point (the caller lets the game run on to it); Ended: the session is over; Aborted: abort() said so.
        Wait waitFrame(uint32_t frame, const std::function<bool()> &abort);
        // The state hash of the game at `frame` (a multiple of the interval), to compare with the peer's.
        void submitHash(const HashRecord &h);
        bool takeDesync(Desync &out); // the newest mismatch, once

        // Waits (up to timeoutMs) until something wants the game's safe point (a state to give or to take) or the session
        // ended: for a game that is held until the session is on.
        bool waitAttention(int timeoutMs);
        // Waits (up to timeoutMs) until the peer has acknowledged every frame published, so a Bye cannot overtake the last
        // inputs the other side still needs (the end of a run); the host also until each guest holds the other guests'
        // inputs it relays (a guest short of them played its last frames alone).
        bool flush(int timeoutMs);

        // ---- the host ----
        // A guest is waiting for a state (the first one, a repair, or the host loaded one).
        bool needsState() const { return needState_.load(); }
        // Gives the guest a state: `raw` the archive's bytes at `frame`; compressed here. Begins a new epoch (the old one's
        // packets are stale). False when no guest is there.
        bool offerState(const std::vector<uint8_t> &raw, uint32_t frame);
        // Every chunk is acknowledged and the guest loaded it (ended: the transfer failed, with why in status().text).
        // Restart: a guest left or failed during the transfer, the others are still there: give a new state (the epoch's
        // players changed).
        enum class Delivery { Pending, Done, Failed, Restart };
        // Waits up to timeoutMs for the outcome.
        Delivery delivery(std::string &why, int timeoutMs);
        // Asks for a state again (the host's desync repair, F7, the Resync button).
        void requestState(const std::string &reason);

        // ---- the guest ----
        bool stateIncoming() const { return incoming_.load(); }
        // Waits up to timeoutMs for the state to be complete: its bytes (decompressed, verified) and its frame. False when
        // not yet (call again at the next safe point, or give up when ended()), or when it was corrupt (failed set).
        bool takeState(std::vector<uint8_t> &raw, uint32_t &frame, int timeoutMs, bool &failed);
        // The state was loaded (ok) or not: the host is told; ok starts the epoch (call beginEpoch next).
        void stateLoaded(bool ok, const std::string &why);

    private:
        // Someone this machine talks to: the host's guests, or a guest's host.
        struct Peer
        {
            Endpoint address;
            BuildId build;
            std::string name;
            uint8_t slot = 1;
            bool inEpoch = false;          // plays the current epoch (its state was delivered)
            uint64_t lastHeard = 0, lastSent = 0, lastOffer = 0, lastAlive = 0;
            std::array<uint32_t, 4> ack{}; // per player: the first frame of that player it lacks
            Link link;
            uint64_t linkAt = 0;
            double rtt = 0;
            bool rttAny = false;
            uint32_t hashAck = 0;          // the newest of our hashes it has
            uint32_t myHashAck = 0;        // the newest of its hashes we have
            std::map<uint32_t, HashRecord> hashes; // its hashes, not compared yet
            std::set<uint32_t> compared;   // our hashes compared with its
            StateSender sender;            // the host: the state on its way to it
            bool delivered = false, failed = false;
            std::string why;
        };

        void loop();
        void handle(const Endpoint &from, const uint8_t *data, size_t size, uint64_t now);
        void tick(uint64_t now);
        void sendInputLocked(Peer &p, uint64_t now);
        void end(const std::string &text, bool failed, bool tellPeer);
        void send(Peer &p, const std::vector<uint8_t> &datagram);
        void sendAll(const std::vector<uint8_t> &datagram);
        void dropPeer(size_t index, const std::string &text, bool tellIt); // the host: a guest left
        Peer *find(const Endpoint &from);
        uint32_t heldThrough(int player) const; // the first frame of `player` this machine does not hold
        void attention();
        void compare(); // hashes, under the lock
        Header header(Type t) const { return Header{t, sessionId_, epoch_}; }
        uint32_t nowMs() const;

        SessionConfig config_;
        UdpSocket socket_;
        std::thread thread_;
        std::atomic<bool> stopping_{false};
        mutable std::mutex m_;
        std::condition_variable cv_;

        SessionState state_ = SessionState::Idle;
        std::string text_;
        bool failed_ = false, started_ = false;
        std::vector<std::unique_ptr<Peer>> peers_; // a guest: one, the host
        uint32_t sessionId_ = 0;
        uint16_t epoch_ = 0;
        std::atomic<uint8_t> localSlot_{0}, remoteSlot_{1}, players_{0};
        uint8_t delay_ = 3;
        uint16_t hashInterval_ = 60;
        std::atomic<uint16_t> hashIntervalNow_{60};
        uint64_t lastHello_ = 0, startedAt_ = 0, lastAck_ = 0;

        InputQueue queue_;
        uint32_t localNewest_ = 0;  // the newest frame we published
        bool localAny_ = false;
        uint64_t stalls_ = 0, sent_ = 0, received_ = 0, bad_ = 0;
        double stalledMs_ = 0;

        std::map<uint32_t, HashRecord> localHashes_;
        uint32_t lastMatched_ = 0, desyncs_ = 0, repairs_ = 0;
        bool desynced_ = false, desyncTaken_ = true;
        Desync lastDesync_;

        std::atomic<bool> needState_{false}, incoming_{false};
        uint8_t offerPlayers_ = 0;  // the host: the players of the epoch being given
        std::array<std::string, 4> offerNames_, incomingNames_, names_;
        bool restart_ = false;      // the host: a guest of the transfer left, give the state again
        // The host: a guest who left while playing: its inputs still play up to this frame (the first it lacks), then
        // a new epoch without it begins (0: no one left).
        std::array<uint32_t, 4> cut_{};
        StateReceiver receiver_;
        bool takeReady_ = false, takeCorrupt_ = false;
        uint16_t incomingEpoch_ = 0;
        uint8_t incomingPlayers_ = 0;
        uint64_t lastResync_ = 0;
        std::string requestReason_;
    };
}

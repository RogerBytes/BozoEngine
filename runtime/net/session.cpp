// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/net/session.h"

#include "bozo/net/lz.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>

namespace bozo::net
{
    const char *name(SessionState s)
    {
        switch (s)
        {
        case SessionState::Idle: return "idle";
        case SessionState::Listening: return "waiting for a player";
        case SessionState::Connecting: return "connecting";
        case SessionState::Accepted: return "connected";
        case SessionState::Transferring: return "sending the state";
        case SessionState::Running: return "playing";
        case SessionState::Ended: return "ended";
        }
        return "?";
    }

    namespace
    {
        // The host's clock for the network's timers only (round trips, retries): never the game's.
        uint64_t steadyMs()
        {
            static const auto base = std::chrono::steady_clock::now();
            return 1000 + static_cast<uint64_t>(
                              std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - base).count());
        }

        // Milliseconds since a stamp. The game thread stamps too (a state offer, the start of play), after the network thread
        // read its own now: that stamp is then later than now, and an unsigned now - at would be ~585 million years of silence.
        uint64_t elapsed(uint64_t now, uint64_t at) { return now > at ? now - at : 0; }
    }

    uint32_t Session::nowMs() const { return static_cast<uint32_t>(steadyMs()); }

    namespace
    {
        uint8_t bitCount(uint8_t m)
        {
            uint8_t n = 0;
            for (; m; m &= static_cast<uint8_t>(m - 1))
                ++n;
            return n;
        }
    }

    bool Session::start(const SessionConfig &config, std::string &error)
    {
        if (started_)
        {
            error = "the session already started";
            return false;
        }
        config_ = config;
        if (config_.delay < 1)
            config_.delay = 1;
        if (config_.delay > 15)
            config_.delay = 15;
        if (config_.hostSlot > 3 || config_.wantedSlot > 3)
        {
            error = "pad slots are 0-3";
            return false;
        }
        config_.maxPlayers = std::clamp<uint8_t>(config_.maxPlayers, 2, 4);
        if (config_.hashInterval < 8)
            config_.hashInterval = 8;
        Endpoint hostAddress;
        if (!config_.host)
        {
            std::string e;
            if (!Endpoint::parse(config_.remote, 0, hostAddress, e))
            {
                error = "the host's address: " + e;
                return false;
            }
        }
        if (!socket_.open(config_.port, config_.loopbackOnly, error))
            return false;
        if (!config_.testLoss && !config_.testReorder)
            if (const char *env = std::getenv("BOZO_NET_TEST_LOSS"); env && *env)
            {
                unsigned drop = 0, reorder = 0;
                if (std::sscanf(env, "%u,%u", &drop, &reorder) >= 1)
                    config_.testLoss = drop, config_.testReorder = reorder;
            }
        if (config_.testLoss || config_.testReorder)
            socket_.simulate(config_.testLoss, config_.testReorder, config_.testSeed);
        std::random_device rd;
        sessionId_ = config_.host ? ((rd() ^ static_cast<uint32_t>(steadyMs() * 2654435761u)) | 1u) : 0u;
        delay_ = config_.delay;
        hashInterval_ = config_.hashInterval;
        hashIntervalNow_ = hashInterval_;
        localSlot_ = config_.host ? config_.hostSlot : config_.wantedSlot;
        remoteSlot_ = config_.host ? config_.wantedSlot : config_.hostSlot;
        {
            std::lock_guard lock(m_);
            startedAt_ = steadyMs();
            peers_.clear();
            if (!config_.host)
            {
                auto p = std::make_unique<Peer>();
                p->address = hostAddress;
                p->slot = config_.hostSlot;
                p->lastHeard = startedAt_;
                peers_.push_back(std::move(p));
            }
            state_ = config_.host ? SessionState::Listening : SessionState::Connecting;
            text_ = config_.host ? "Waiting for the other players on UDP port " + std::to_string(socket_.port())
                                 : "Connecting to " + hostAddress.text();
            started_ = true;
        }
        thread_ = std::thread([this] { loop(); });
        return true;
    }

    void Session::stop(const std::string &reason)
    {
        if (!started_)
            return;
        {
            std::lock_guard lock(m_);
            if (state_ != SessionState::Ended)
            {
                if (state_ != SessionState::Listening && state_ != SessionState::Connecting)
                    for (int i = 0; i < 2; ++i)
                        sendAll(encodeText(header(Type::Bye), reason));
                state_ = SessionState::Ended;
                text_ = "The session was closed.";
            }
        }
        stopping_ = true;
        cv_.notify_all();
        if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id())
            thread_.join();
        socket_.close();
        started_ = false;
    }

    SessionStatus Session::status() const
    {
        std::lock_guard lock(m_);
        SessionStatus s;
        s.state = state_;
        s.text = text_;
        s.ended = state_ == SessionState::Ended;
        s.failed = failed_;
        s.host = config_.host;
        s.localSlot = localSlot_;
        s.remoteSlot = remoteSlot_;
        s.players = players_;
        s.delay = delay_;
        s.epoch = epoch_;
        s.port = socket_.port();
        for (const auto &p : peers_)
        {
            PeerStatus ps;
            ps.address = p->address;
            ps.slot = p->slot;
            ps.name = p->name;
            ps.rttMs = p->rtt;
            ps.playing = p->inEpoch;
            s.peers.push_back(ps);
            s.rttMs = std::max(s.rttMs, p->rtt);
            if (s.transfer == 0 && p->sender.active() && p->sender.offer().chunks && !p->delivered)
                s.transfer = static_cast<float>(p->sender.acknowledged()) / static_cast<float>(p->sender.offer().chunks);
        }
        if (!peers_.empty())
        {
            s.peer = peers_.front()->address;
            s.peerBuild = peers_.front()->build;
        }
        s.stalls = stalls_;
        s.stalledMs = stalledMs_;
        s.sent = sent_;
        s.received = received_;
        s.badPackets = bad_;
        s.desyncs = desyncs_;
        s.repairs = repairs_;
        s.desynced = desynced_;
        s.lastDesync = lastDesync_;
        s.lastMatchedFrame = lastMatched_;
        s.frame = localAny_ ? localNewest_ : 0;
        if (receiver_.active() && receiver_.offer().chunks)
            s.transfer = static_cast<float>(receiver_.held()) / static_cast<float>(receiver_.offer().chunks);
        return s;
    }

    SessionState Session::state() const
    {
        std::lock_guard lock(m_);
        return state_;
    }

    void Session::attention()
    {
        if (onAttention)
            onAttention();
    }

    void Session::send(Peer &p, const std::vector<uint8_t> &datagram)
    {
        if (p.address.valid() && socket_.send(p.address, datagram.data(), datagram.size()))
            ++sent_;
    }

    void Session::sendAll(const std::vector<uint8_t> &datagram)
    {
        for (auto &p : peers_)
            send(*p, datagram);
    }

    Session::Peer *Session::find(const Endpoint &from)
    {
        for (auto &p : peers_)
            if (p->address == from)
                return p.get();
        return nullptr;
    }

    uint32_t Session::heldThrough(int player) const
    {
        // (the lock is held) The first frame of `player` not held in a row: ours are published in order.
        if (player == localSlot_)
            return localAny_ ? localNewest_ + 1 : queue_.start();
        return queue_.nextMissing(player);
    }

    void Session::end(const std::string &text, bool failed, bool tellPeer)
    {
        // (the lock is held)
        if (state_ == SessionState::Ended)
            return;
        if (tellPeer && state_ != SessionState::Listening && state_ != SessionState::Connecting)
            for (int i = 0; i < 2; ++i)
                sendAll(encodeText(header(Type::Bye), text));
        state_ = SessionState::Ended;
        text_ = text;
        failed_ = failed;
        needState_ = false;
        incoming_ = false;
        cv_.notify_all();
        attention();
    }

    void Session::dropPeer(size_t index, const std::string &text, bool tellIt)
    {
        // (the lock is held; the host) A guest left. The last one ends the session as with two players (what it sent
        // still plays). With others left, what it sent still plays too (the host goes on relaying it); at the first
        // frame it lacks, they go on from a new state without it (its inputs end at the same frame everywhere only that
        // way: waitFrame).
        if (index >= peers_.size())
            return;
        Peer &p = *peers_[index];
        if (tellIt)
            for (int i = 0; i < 2; ++i)
                send(p, encodeText(header(Type::Bye), text));
        const bool wasPlaying = p.inEpoch, inTransfer = p.sender.active() && !p.delivered;
        const std::string who = "Player " + std::to_string(p.slot + 1);
        if (peers_.size() == 1)
        {
            end(text, false, false);
            return;
        }
        if (wasPlaying && state_ == SessionState::Running)
            cut_[p.slot & 3] = std::max(queue_.nextMissing(p.slot), queue_.start() + delay_);
        peers_.erase(peers_.begin() + static_cast<std::ptrdiff_t>(index));
        remoteSlot_ = peers_.front()->slot;
        text_ = who + " left: " + text;
        if (inTransfer)
            restart_ = true;
        cv_.notify_all();
        attention();
    }

    // ---- the thread ----

    void Session::loop()
    {
        std::vector<uint8_t> buffer(2048);
        Endpoint from;
        while (!stopping_.load())
        {
            const int n = socket_.receive(from, buffer.data(), buffer.size(), 2);
            const uint64_t now = steadyMs();
            if (n < 0)
            {
                std::lock_guard lock(m_);
                end("The network socket failed.", true, false);
                break;
            }
            if (n > 0)
                handle(from, buffer.data(), static_cast<size_t>(n), now);
            tick(now);
        }
    }

    void Session::tick(uint64_t now)
    {
        std::lock_guard lock(m_);
        switch (state_)
        {
        case SessionState::Idle:
        case SessionState::Ended:
        case SessionState::Listening:
            return;
        case SessionState::Connecting:
        {
            Peer &host = *peers_.front();
            if (elapsed(now, startedAt_) > 12000)
            {
                end("No answer from " + host.address.text() + ": check the address, the host's port forwarding and its firewall.", true,
                    false);
                return;
            }
            if (elapsed(now, lastHello_) >= 300)
            {
                lastHello_ = now;
                HelloBody b;
                b.build = config_.build;
                b.wantedSlot = config_.wantedSlot;
                b.name = config_.name;
                send(host, encode(Header{Type::Hello, 0, 0}, b));
            }
            return;
        }
        default:
            break;
        }
        for (size_t i = 0; i < peers_.size(); ++i)
            if (elapsed(now, peers_[i]->lastHeard) > config_.timeoutMs)
            {
                const std::string text = (config_.host ? "Player " + std::to_string(peers_[i]->slot + 1) : std::string("The other player")) +
                                         " stopped answering (" + std::to_string(config_.timeoutMs / 1000) + " s without a packet).";
                if (config_.host)
                {
                    const bool last = peers_.size() == 1;
                    dropPeer(i, text, true);
                    if (last)
                    {
                        failed_ = true;
                        return;
                    }
                    --i;
                    continue;
                }
                end(text, true, false);
                return;
            }
        for (auto &pp : peers_)
        {
            Peer &p = *pp;
            if (p.sender.active() && !p.delivered)
            {
                std::vector<uint32_t> due;
                p.sender.due(now, std::max<uint32_t>(120, static_cast<uint32_t>(p.rtt * 2.5)), config_.stateBytesPerSecond, due);
                for (uint32_t i : due)
                {
                    size_t size = 0;
                    const uint8_t *c = p.sender.chunk(i, size);
                    if (c)
                        send(p, encodeChunk(Header{Type::StateChunk, sessionId_, epoch_}, i, c, size));
                }
                // The offer is repeated until something is acknowledged (its first datagram may be lost).
                if (p.sender.acknowledged() == 0 && elapsed(now, p.lastOffer) >= 250)
                {
                    p.lastOffer = now;
                    send(p, encode(header(Type::StateOffer), p.sender.offer()));
                }
            }
        }
        if (!config_.host && receiver_.active() && incoming_ && elapsed(now, lastAck_) >= 25)
        {
            lastAck_ = now;
            send(*peers_.front(), encode(Header{Type::StateAck, sessionId_, incomingEpoch_}, receiver_.ack()));
        }
        if (state_ == SessionState::Running)
            for (auto &pp : peers_)
            {
                Peer &p = *pp;
                if (!p.inEpoch)
                    continue;
                // Something it lacks that we hold: repeat every 12 ms; else a keepalive every 100 ms.
                bool lacking = false;
                for (int s = 0; s < 4 && !lacking; ++s)
                    if ((players_ & (1u << s)) && s != p.slot && (config_.host || s == localSlot_))
                        lacking = p.ack[static_cast<size_t>(s)] < heldThrough(s);
                if ((lacking && elapsed(now, p.lastSent) >= 12) || elapsed(now, p.lastSent) >= 100)
                    sendInputLocked(p, now);
            }
        // Whoever has no inputs to exchange yet says it is there: the host waiting for a safe moment to give its state (a
        // movie), or for the others to load it, sends nothing else, and a peer silent for timeoutMs is dropped.
        for (auto &pp : peers_)
        {
            Peer &p = *pp;
            if ((state_ == SessionState::Running && p.inEpoch) || elapsed(now, p.lastAlive) < 100)
                continue;
            p.lastAlive = now;
            send(p, encodeText(header(Type::Alive), ""));
        }
    }

    void Session::sendInputLocked(Peer &p, uint64_t now)
    {
        // (the lock is held) One INPUT to `p`: the frames it lacks of every player we give it (a guest: its own; the host:
        // every player's but the receiver's), what we hold of the players it gives us, our newest hashes.
        if (!p.inEpoch)
            return;
        InputBody b;
        b.link.sentMs = static_cast<uint32_t>(now);
        b.link.echoMs = p.link.sentMs;
        b.link.echoAgeMs = p.linkAt ? static_cast<uint16_t>(std::min<uint64_t>(elapsed(now, p.linkAt), 65535)) : 0;
        b.hashAck = p.myHashAck;
        const uint8_t players = players_;
        for (int s = 0; s < 4; ++s)
        {
            if (!(players & (1u << s)) || s == localSlot_)
                continue;
            if (config_.host ? s == p.slot : true) // the players this peer gives us
            {
                b.ackMask = static_cast<uint8_t>(b.ackMask | (1u << s));
                b.ack[static_cast<size_t>(s)] = queue_.nextMissing(s);
            }
        }
        for (int s = 0; s < 4; ++s)
        {
            if (!(players & (1u << s)) || s == p.slot || (!config_.host && s != localSlot_))
                continue;
            InputBlock blk;
            blk.player = static_cast<uint8_t>(s);
            blk.first = std::max(p.ack[static_cast<size_t>(s)], queue_.start());
            const uint32_t held = heldThrough(s);
            for (uint32_t f = blk.first; f < held && blk.frames.size() < kMaxInputFrames; ++f)
            {
                PadWire w;
                if (!queue_.copy(s, f, w))
                    break;
                blk.frames.push_back(w);
            }
            b.blocks.push_back(std::move(blk));
        }
        for (auto it = localHashes_.rbegin(); it != localHashes_.rend() && b.hashes.size() < 4; ++it)
            if (it->first > p.hashAck)
                b.hashes.push_back(it->second);
        p.lastSent = now;
        send(p, encode(header(Type::Input), b));
    }

    void Session::handle(const Endpoint &from, const uint8_t *data, size_t size, uint64_t now)
    {
        Header h;
        Reader r(nullptr, 0);
        std::lock_guard lock(m_);
        if (!decodeHeader(data, size, h, r))
        {
            ++bad_;
            return;
        }
        if (state_ == SessionState::Ended)
            return;
        ++received_;
        if (h.type == Type::Hello)
        {
            HelloBody b;
            if (!config_.host || !decode(r, b))
                return;
            AcceptBody a;
            a.build = config_.build;
            a.hostSlot = localSlot_;
            a.delay = delay_;
            a.hashInterval = hashInterval_;
            if (Peer *known = find(from)) // a repeated Hello: the Accept was lost
            {
                a.guestSlot = known->slot;
                a.peers = static_cast<uint8_t>(peers_.size() + 1);
                send(*known, encode(Header{Type::Accept, sessionId_, 0}, a));
                return;
            }
            const auto refuse = [&](const std::string &why)
            {
                RefuseBody f;
                f.build = config_.build;
                f.reason = why;
                const auto d = encode(Header{Type::Refuse, sessionId_, 0}, f);
                socket_.send(from, d.data(), d.size());
            };
            if (peers_.size() + 1 >= config_.maxPlayers)
            {
                refuse(config_.maxPlayers == 2 ? "this session already has its two players"
                                               : "this session is full (" + std::to_string(config_.maxPlayers) + " players)");
                return;
            }
            std::string why;
            if (!config_.build.compatible(b.build, why))
            {
                refuse(why);
                text_ = "Refused a player: " + why;
                return;
            }
            uint8_t taken = static_cast<uint8_t>(1u << localSlot_);
            for (const auto &p : peers_)
                taken = static_cast<uint8_t>(taken | (1u << p->slot));
            uint8_t slot = b.wantedSlot;
            if (slot > 3 || (taken & (1u << slot)))
                for (slot = 0; slot < 4 && (taken & (1u << slot)); ++slot)
                {
                }
            auto p = std::make_unique<Peer>();
            p->address = from;
            p->build = b.build;
            p->name = b.name;
            p->slot = slot;
            p->lastHeard = now;
            a.guestSlot = slot;
            a.peers = static_cast<uint8_t>(peers_.size() + 2);
            send(*p, encode(Header{Type::Accept, sessionId_, 0}, a));
            if (peers_.empty())
                remoteSlot_ = slot;
            peers_.push_back(std::move(p));
            if (state_ == SessionState::Listening)
                state_ = SessionState::Accepted;
            if (state_ == SessionState::Transferring)
                restart_ = true; // a state is on its way to the others: give it to everyone, this one included
            text_ = "Player " + std::to_string(slot + 1) + " joined from " + from.text() + (b.name.empty() ? "" : " (" + b.name + ")") +
                    ". Sending the state.";
            if (!needState_.exchange(true))
                requestReason_ = "a player joined";
            cv_.notify_all();
            attention();
            return;
        }
        Peer *pp = find(from);
        if (!pp)
            return; // not who we play with
        Peer &p = *pp;
        if (h.type == Type::Accept)
        {
            AcceptBody a;
            if (config_.host || state_ != SessionState::Connecting || !decode(r, a))
                return;
            std::string why;
            if (!a.build.compatible(config_.build, why))
            {
                end("Not the same build as the host: " + why, true, true);
                return;
            }
            sessionId_ = h.session;
            p.build = a.build;
            p.slot = a.hostSlot;
            localSlot_ = a.guestSlot;
            remoteSlot_ = a.hostSlot;
            delay_ = std::clamp<uint8_t>(a.delay, 1, 15);
            hashInterval_ = a.hashInterval;
            hashIntervalNow_ = hashInterval_;
            state_ = SessionState::Accepted;
            text_ = "Connected to " + p.address.text() + ". Waiting for the host's state.";
            p.lastHeard = now;
            cv_.notify_all();
            return;
        }
        if (h.type == Type::Refuse)
        {
            RefuseBody f;
            if (config_.host || !decode(r, f))
                return;
            end("The host refused the join: " + f.reason, true, false);
            return;
        }
        if (h.session != sessionId_)
            return;
        p.lastHeard = now;
        switch (h.type)
        {
        case Type::Bye:
        {
            std::string why;
            decodeText(r, why);
            if (config_.host)
            {
                for (size_t i = 0; i < peers_.size(); ++i)
                    if (peers_[i].get() == pp)
                    {
                        dropPeer(i, peers_.size() == 1 ? "The other player left" + (why.empty() ? std::string() : " (" + why + ")") + "."
                                                       : why.empty() ? std::string("left") : why,
                                 false);
                        break;
                    }
                return;
            }
            end("The host left" + (why.empty() ? std::string() : " (" + why + ")") + ".", false, false);
            return;
        }
        case Type::Input:
        {
            InputBody b;
            if (config_.host && h.epoch == epoch_ && epoch_ != 0 && state_ == SessionState::Transferring && p.sender.active() &&
                !p.delivered)
            {
                // The guest is already playing this epoch: it loaded the state and its done acknowledgement was lost.
                p.delivered = true;
                cv_.notify_all();
                return;
            }
            if (h.epoch != epoch_ || state_ != SessionState::Running || !p.inEpoch || !decode(r, b))
                return;
            p.link = b.link;
            p.linkAt = now;
            if (b.link.echoMs)
            {
                const int32_t sample = static_cast<int32_t>(static_cast<uint32_t>(now) - b.link.echoMs - b.link.echoAgeMs);
                if (sample >= 0 && sample < 20000)
                {
                    p.rtt = p.rttAny ? p.rtt * 0.9 + sample * 0.1 : sample;
                    p.rttAny = true;
                }
            }
            for (int s = 0; s < 4; ++s)
                if (b.ackMask & (1u << s))
                    p.ack[static_cast<size_t>(s)] = std::max(p.ack[static_cast<size_t>(s)], std::min(b.ack[static_cast<size_t>(s)], heldThrough(s)));
            for (const InputBlock &blk : b.blocks)
            {
                // The host takes from a guest only its own player; a guest takes every player but its own from the host.
                if (config_.host ? blk.player != p.slot : blk.player == localSlot_)
                    continue;
                for (size_t i = 0; i < blk.frames.size(); ++i)
                    queue_.put(blk.player, blk.first + static_cast<uint32_t>(i), blk.frames[i]);
            }
            p.hashAck = std::max(p.hashAck, b.hashAck);
            for (const HashRecord &rec : b.hashes)
                if (p.hashes.find(rec.frame) == p.hashes.end() && rec.frame > lastMatched_)
                {
                    p.hashes[rec.frame] = rec;
                    p.myHashAck = std::max(p.myHashAck, rec.frame);
                }
            compare(); // (also what the peer's acknowledgement of our hashes lets go)
            cv_.notify_all();
            return;
        }
        case Type::StateOffer:
        {
            OfferBody o;
            if (config_.host || !decode(r, o))
                return;
            if (h.epoch == epoch_ && epoch_ != 0) // loaded already, the done acknowledgement was lost
            {
                AckBody a;
                a.done = true;
                send(p, encode(header(Type::StateAck), a));
                return;
            }
            if (h.epoch < epoch_)
                return;
            if (!(incoming_ && incomingEpoch_ == h.epoch))
            {
                if (!(o.players & (1u << localSlot_)) || !receiver_.begin(o))
                    return;
                incoming_ = true;
                // The same state offered again (another player joined meanwhile) is kept: already whole, no chunk comes.
                takeReady_ = receiver_.verify();
                takeCorrupt_ = false;
                incomingEpoch_ = h.epoch;
                incomingPlayers_ = o.players;
                incomingNames_ = o.names;
                state_ = SessionState::Transferring;
                text_ = "Receiving the host's state";
                // Inputs of the old epoch are over.
                attention();
            }
            lastAck_ = 0;
            cv_.notify_all();
            return;
        }
        case Type::StateChunk:
        {
            ChunkBody c;
            if (config_.host || !decode(r, c))
                return;
            if (h.epoch == epoch_ && epoch_ != 0)
            {
                if (elapsed(now, lastAck_) >= 25)
                {
                    lastAck_ = now;
                    AckBody a;
                    a.done = true;
                    send(p, encode(header(Type::StateAck), a));
                }
                return;
            }
            if (!incoming_ || h.epoch != incomingEpoch_)
                return;
            receiver_.onChunk(c.index, c.data, c.size);
            if (receiver_.complete() && !takeReady_)
            {
                if (receiver_.verify())
                {
                    takeReady_ = true;
                    cv_.notify_all();
                }
                else if (!receiver_.restart()) // corrupt: every chunk again, a few times
                {
                    takeCorrupt_ = true;
                    cv_.notify_all();
                }
            }
            return;
        }
        case Type::StateAck:
        {
            AckBody a;
            if (!config_.host || h.epoch != epoch_ || !p.sender.active() || !decode(r, a))
                return;
            p.sender.onAck(a);
            if (a.done)
            {
                p.delivered = true;
                cv_.notify_all();
            }
            return;
        }
        case Type::StateFail:
        {
            std::string why;
            if (!config_.host || h.epoch != epoch_ || !decodeText(r, why))
                return;
            p.failed = true;
            p.why = why;
            p.sender.cancel();
            cv_.notify_all();
            return;
        }
        case Type::Resync:
        {
            std::string why;
            if (!config_.host || h.epoch != epoch_ || state_ != SessionState::Running || !decodeText(r, why))
                return;
            if (elapsed(now, lastResync_) < 2000)
                return;
            lastResync_ = now;
            requestReason_ = "player " + std::to_string(p.slot + 1) + " asked: " + why;
            if (!needState_.exchange(true))
            {
                cv_.notify_all();
                attention();
            }
            return;
        }
        default:
            return;
        }
    }

    void Session::compare()
    {
        // (the lock is held) Hashes at the same frame from us and a peer: equal ones are done with, unequal ones a desync.
        // The host compares with every guest, a guest with the host.
        for (auto &pp : peers_)
        {
            Peer &p = *pp;
            for (auto it = p.hashes.begin(); it != p.hashes.end();)
            {
                const auto mine = localHashes_.find(it->first);
                if (mine == localHashes_.end())
                {
                    ++it;
                    continue;
                }
                if (p.compared.count(it->first)) // a repeat of a hash already compared
                {
                    it = p.hashes.erase(it);
                    continue;
                }
                const HashRecord &a = mine->second, &b = it->second;
                if (a.ram == b.ram && a.sections == b.sections)
                    lastMatched_ = std::max(lastMatched_, it->first);
                else
                {
                    Desync d;
                    d.frame = it->first;
                    d.local = a, d.remote = b;
                    d.ram = a.ram != b.ram, d.sections = a.sections != b.sections;
                    lastDesync_ = d;
                    ++desyncs_;
                    desynced_ = true;
                    desyncTaken_ = false;
                    if (!config_.host && state_ == SessionState::Running && epoch_ != 0)
                        send(p, encodeText(header(Type::Resync), "state hashes differ at frame " + std::to_string(d.frame)));
                    attention();
                }
                // Ours stays (and goes on being sent) until the peer says it has it: the peer may not have ours yet.
                p.compared.insert(it->first);
                it = p.hashes.erase(it);
            }
            while (p.hashes.size() > 32) // old unpaired ones (a peer that never sent that frame's hash): a bounded memory
                p.hashes.erase(p.hashes.begin());
        }
        // Ours go once every playing peer has it and compared it.
        for (auto it = localHashes_.begin(); it != localHashes_.end();)
        {
            bool done = true;
            for (const auto &p : peers_)
                if (p->inEpoch && !(it->first <= p->hashAck && p->compared.count(it->first)))
                    done = false;
            if (done)
            {
                for (auto &p : peers_)
                    p->compared.erase(it->first);
                it = localHashes_.erase(it);
            }
            else
                ++it;
        }
        while (localHashes_.size() > 32)
        {
            for (auto &p : peers_)
                p->compared.erase(localHashes_.begin()->first);
            localHashes_.erase(localHashes_.begin());
        }
    }

    // ---- the game's thread ----

    std::array<std::string, 4> Session::names() const
    {
        std::lock_guard lock(m_);
        return names_;
    }

    void Session::beginEpoch(uint32_t frame)
    {
        std::lock_guard lock(m_);
        if (state_ == SessionState::Ended)
            return;
        const uint8_t players = config_.host ? offerPlayers_ : incomingPlayers_;
        players_ = players;
        names_ = config_.host ? offerNames_ : incomingNames_;
        queue_.reset(frame, delay_, players);
        localNewest_ = frame + delay_ - 1;
        localAny_ = true;
        localHashes_.clear();
        for (auto &p : peers_)
        {
            p->ack.fill(frame + delay_);
            p->hashes.clear();
            p->compared.clear();
            p->myHashAck = 0;
            p->hashAck = 0;
            p->inEpoch = config_.host ? (players & (1u << p->slot)) != 0 : true;
        }
        lastMatched_ = frame;
        if (desynced_)
            ++repairs_;
        desynced_ = false;
        desyncTaken_ = true; // a mismatch found before this state (another guest's of the same frame) is repaired too
        state_ = SessionState::Running;
        text_ = bitCount(players) > 2 ? "Playing (" + std::to_string(bitCount(players)) + " players)" : "Playing";
        const uint64_t now = steadyMs();
        // The peers' inputs may already be on their way: it is fine, the queue takes them from `frame` on.
        for (auto &p : peers_)
        {
            p->lastHeard = now;
            sendInputLocked(*p, now);
        }
        cv_.notify_all();
    }

    void Session::publishLocal(uint32_t frame, const libs::PadInputState &pad)
    {
        std::lock_guard lock(m_);
        if (state_ != SessionState::Running)
            return;
        queue_.put(localSlot_, frame, toWire(pad));
        if (!localAny_ || frame > localNewest_)
            localNewest_ = frame, localAny_ = true;
        const uint64_t now = steadyMs();
        for (auto &p : peers_)
            sendInputLocked(*p, now);
    }

    bool Session::waitAttention(int timeoutMs)
    {
        std::unique_lock lock(m_);
        cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                     [&] { return needState_.load() || incoming_.load() || state_ == SessionState::Ended; });
        return needState_.load() || incoming_.load() || state_ == SessionState::Ended;
    }

    bool Session::flush(int timeoutMs)
    {
        std::unique_lock lock(m_);
        return cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                            [&]
                            {
                                if (state_ != SessionState::Running || !localAny_)
                                    return true;
                                for (const auto &p : peers_)
                                {
                                    if (!p->inEpoch)
                                        continue;
                                    if (p->ack[localSlot_] <= localNewest_)
                                        return false;
                                    // The host also relays the other guests' inputs: a guest that has not got them
                                    // all would play its last frames alone, off the others' bytes.
                                    if (config_.host)
                                        for (int s = 0; s < 4; ++s)
                                            if ((players_ & (1u << s)) && s != p->slot && s != localSlot_ &&
                                                p->ack[static_cast<size_t>(s)] < heldThrough(s))
                                                return false;
                                }
                                return true;
                            });
    }

    Wait Session::waitFrame(uint32_t frame, const std::function<bool()> &abort)
    {
        std::unique_lock lock(m_);
        bool waited = false;
        const auto began = std::chrono::steady_clock::now();
        Wait result;
        for (;;)
        {
            if (state_ == SessionState::Ended)
            {
                // A peer that left after the last frame it played: what it sent before still counts.
                result = queue_.ready(frame) && frame < localNewest_ + 1 ? Wait::Ready : Wait::Ended;
                break;
            }
            if (needState_.load() || incoming_.load())
            {
                result = Wait::Interrupted;
                break;
            }
            bool cut = false;
            for (int s = 0; s < 4; ++s)
                if (cut_[static_cast<size_t>(s)] && frame >= cut_[static_cast<size_t>(s)])
                {
                    // A guest who left: its last input has played, the others go on from a new state without it.
                    requestReason_ = "player " + std::to_string(s + 1) + " left";
                    cut = true;
                }
            if (cut)
            {
                cut_.fill(0);
                needState_ = true;
                result = Wait::Interrupted;
                break;
            }
            if (state_ == SessionState::Running && queue_.ready(frame))
            {
                result = Wait::Ready;
                break;
            }
            if (state_ != SessionState::Running)
            {
                // Between epochs (a transfer in progress): the game goes to its safe point.
                result = Wait::Interrupted;
                break;
            }
            if (abort && abort())
            {
                result = Wait::Aborted;
                break;
            }
            waited = true;
            cv_.wait_for(lock, std::chrono::milliseconds(15));
        }
        if (waited)
        {
            ++stalls_;
            stalledMs_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        }
        return result;
    }

    void Session::submitHash(const HashRecord &h)
    {
        std::lock_guard lock(m_);
        if (state_ != SessionState::Running)
            return;
        localHashes_[h.frame] = h;
        compare();
    }

    bool Session::takeDesync(Desync &out)
    {
        std::lock_guard lock(m_);
        if (desyncTaken_)
            return false;
        desyncTaken_ = true;
        out = lastDesync_;
        return true;
    }

    // ---- the host ----

    bool Session::offerState(const std::vector<uint8_t> &raw, uint32_t frame)
    {
        {
            std::lock_guard lock(m_);
            if (!config_.host || peers_.empty() || state_ == SessionState::Ended || state_ == SessionState::Listening)
                return false;
        }
        std::vector<uint8_t> packed = lz::compress(raw.data(), raw.size());
        std::lock_guard lock(m_);
        if (state_ == SessionState::Ended || peers_.empty())
            return false;
        if (state_ == SessionState::Running)
            requestReason_.clear();
        ++epoch_;
        if (epoch_ == 0)
            ++epoch_;
        // Every guest takes the same state: the epoch's players are the host and every guest there now.
        uint8_t players = static_cast<uint8_t>(1u << localSlot_);
        for (const auto &p : peers_)
            players = static_cast<uint8_t>(players | (1u << p->slot));
        offerPlayers_ = players;
        offerNames_ = {};
        offerNames_[localSlot_ & 3] = cleanName(config_.name);
        for (const auto &p : peers_)
            offerNames_[p->slot & 3] = cleanName(p->name);
        restart_ = false;
        cut_.fill(0);
        const uint64_t now = steadyMs();
        for (auto &pp : peers_)
        {
            Peer &p = *pp;
            p.sender.begin(packed, raw.size(), frame);
            p.sender.setPlayers(players);
            p.sender.setNames(offerNames_);
            p.delivered = false;
            p.failed = false;
            p.why.clear();
            p.inEpoch = false;
            p.lastOffer = now;
            p.lastHeard = now;
            send(p, encode(header(Type::StateOffer), p.sender.offer()));
        }
        needState_ = false;
        state_ = SessionState::Transferring;
        text_ = "Sending the state (" + std::to_string(peers_.front()->sender.offer().packedBytes >> 10) + " KB" +
                (peers_.size() > 1 ? " to " + std::to_string(peers_.size()) + " players)" : ")");
        return true;
    }

    Session::Delivery Session::delivery(std::string &why, int timeoutMs)
    {
        std::unique_lock lock(m_);
        const auto settled = [&]
        {
            if (state_ == SessionState::Ended || restart_)
                return true;
            for (const auto &p : peers_)
                if (p->failed || !p->delivered)
                    return p->failed;
            return true;
        };
        cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs), settled);
        if (state_ == SessionState::Ended)
        {
            why = text_;
            return Delivery::Failed;
        }
        for (size_t i = 0; i < peers_.size(); ++i)
            if (peers_[i]->failed)
            {
                const std::string text = "the state did not load for player " + std::to_string(peers_[i]->slot + 1) + ": " + peers_[i]->why;
                if (peers_.size() == 1)
                {
                    why = peers_[i]->why;
                    return Delivery::Failed;
                }
                dropPeer(i, text, true);
                restart_ = true;
                break;
            }
        if (restart_)
        {
            restart_ = false;
            if (peers_.empty() || state_ == SessionState::Ended)
            {
                why = text_;
                return Delivery::Failed;
            }
            return Delivery::Restart;
        }
        for (const auto &p : peers_)
            if (!p->delivered)
                return Delivery::Pending;
        return Delivery::Done;
    }

    void Session::requestState(const std::string &reason)
    {
        std::lock_guard lock(m_);
        if (!config_.host || state_ == SessionState::Ended || peers_.empty())
            return;
        requestReason_ = reason;
        if (!needState_.exchange(true))
        {
            cv_.notify_all();
            attention();
        }
    }

    // ---- the guest ----

    bool Session::takeState(std::vector<uint8_t> &raw, uint32_t &frame, int timeoutMs, bool &failed)
    {
        failed = false;
        std::vector<uint8_t> packed;
        OfferBody offer;
        {
            std::unique_lock lock(m_);
            cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] { return takeReady_ || takeCorrupt_ || state_ == SessionState::Ended; });
            failed = takeCorrupt_ && state_ != SessionState::Ended;
            if (failed || !takeReady_ || state_ == SessionState::Ended)
                return false;
            packed = receiver_.packed();
            offer = receiver_.offer();
        }
        raw.assign(static_cast<size_t>(offer.rawBytes), 0);
        if (!lz::decompress(packed.data(), packed.size(), raw.data(), raw.size()))
        {
            failed = true;
            return false;
        }
        frame = offer.frame;
        return true;
    }

    void Session::stateLoaded(bool ok, const std::string &why)
    {
        std::lock_guard lock(m_);
        if (state_ == SessionState::Ended || !incoming_ || peers_.empty())
            return;
        Peer &host = *peers_.front();
        if (ok)
        {
            epoch_ = incomingEpoch_;
            AckBody a;
            a.done = true;
            send(host, encode(header(Type::StateAck), a));
            text_ = "State loaded";
        }
        else
        {
            send(host, encodeText(Header{Type::StateFail, sessionId_, incomingEpoch_}, why));
            text_ = "The host's state did not load: " + why;
        }
        incoming_ = false;
        takeReady_ = takeCorrupt_ = false;
        receiver_.cancel();
    }
}

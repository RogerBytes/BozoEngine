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
    }

    uint32_t Session::nowMs() const { return static_cast<uint32_t>(steadyMs()); }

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
        if (config_.hostSlot > 3 || config_.wantedSlot > 3 || (!config_.host && config_.wantedSlot == config_.hostSlot && false))
        {
            error = "pad slots are 0-3";
            return false;
        }
        if (config_.hashInterval < 8)
            config_.hashInterval = 8;
        if (!config_.host)
        {
            std::string e;
            if (!Endpoint::parse(config_.remote, 0, peer_, e))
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
            lastHeard_ = startedAt_;
            state_ = config_.host ? SessionState::Listening : SessionState::Connecting;
            text_ = config_.host ? "Waiting for the other player on UDP port " + std::to_string(socket_.port())
                                 : "Connecting to " + peer_.text();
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
                if (peer_.valid() && state_ != SessionState::Listening && state_ != SessionState::Connecting)
                    for (int i = 0; i < 2; ++i)
                        send(encodeText(header(Type::Bye), reason));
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
        s.delay = delay_;
        s.epoch = epoch_;
        s.peer = peer_;
        s.port = socket_.port();
        s.rttMs = rtt_;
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
        s.peerBuild = peerBuild_;
        s.frame = localAny_ ? localNewest_ : 0;
        if (sender_.active() && sender_.offer().chunks)
            s.transfer = static_cast<float>(sender_.acknowledged()) / static_cast<float>(sender_.offer().chunks);
        else if (receiver_.active() && receiver_.offer().chunks)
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

    void Session::send(const std::vector<uint8_t> &datagram)
    {
        if (peer_.valid() && socket_.send(peer_, datagram.data(), datagram.size()))
            ++sent_;
    }

    void Session::end(const std::string &text, bool failed, bool tellPeer)
    {
        // (the lock is held)
        if (state_ == SessionState::Ended)
            return;
        if (tellPeer && peer_.valid() && state_ != SessionState::Listening && state_ != SessionState::Connecting)
            for (int i = 0; i < 2; ++i)
                send(encodeText(header(Type::Bye), text));
        state_ = SessionState::Ended;
        text_ = text;
        failed_ = failed;
        needState_ = false;
        incoming_ = false;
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
            if (now - startedAt_ > 12000)
            {
                end("No answer from " + peer_.text() + ": check the address, the host's port forwarding and its firewall.", true, false);
                return;
            }
            if (now - lastHello_ >= 300)
            {
                lastHello_ = now;
                HelloBody b;
                b.build = config_.build;
                b.wantedSlot = config_.wantedSlot;
                b.name = config_.name;
                send(encode(Header{Type::Hello, 0, 0}, b));
            }
            return;
        default:
            break;
        }
        if (now - lastHeard_ > config_.timeoutMs)
        {
            end("The other player stopped answering (" + std::to_string(config_.timeoutMs / 1000) + " s without a packet).", true, false);
            return;
        }
        if (sender_.active() && !delivered_)
        {
            std::vector<uint32_t> due;
            sender_.due(now, std::max<uint32_t>(120, static_cast<uint32_t>(rtt_ * 2.5)), config_.stateBytesPerSecond, due);
            for (uint32_t i : due)
            {
                size_t size = 0;
                const uint8_t *p = sender_.chunk(i, size);
                if (p)
                    send(encodeChunk(Header{Type::StateChunk, sessionId_, epoch_}, i, p, size));
            }
            // The offer is repeated until something is acknowledged (its first datagram may be lost).
            if (sender_.acknowledged() == 0 && now - lastOffer_ >= 250)
            {
                lastOffer_ = now;
                send(encode(header(Type::StateOffer), sender_.offer()));
            }
        }
        if (receiver_.active() && incoming_ && now - lastAck_ >= 25)
        {
            lastAck_ = now;
            send(encode(Header{Type::StateAck, sessionId_, incomingEpoch_}, receiver_.ack()));
        }
        if (state_ == SessionState::Running)
        {
            const bool lacking = localAny_ && peerAck_ <= localNewest_;
            if ((lacking && now - lastSent_ >= 12) || now - lastSent_ >= 100)
            {
                std::vector<std::vector<uint8_t>> out;
                sendInputLocked(out, now);
            }
        }
    }

    void Session::sendInputLocked(std::vector<std::vector<uint8_t>> &out, uint64_t now)
    {
        // (the lock is held) One INPUT: our frames the peer lacks (from its ack on), what we have of its, our newest hashes.
        InputBody b;
        b.link.sentMs = static_cast<uint32_t>(now);
        b.link.echoMs = peerLink_.sentMs;
        b.link.echoAgeMs = peerLinkAt_ ? static_cast<uint16_t>(std::min<uint64_t>(now - peerLinkAt_, 65535)) : 0;
        b.ack = queue_.nextMissing(remoteSlot_);
        b.hashAck = myHashAck_;
        b.first = std::max(peerAck_, queue_.start());
        if (localAny_)
            for (uint32_t f = b.first; f <= localNewest_ && b.frames.size() < kMaxInputFrames; ++f)
            {
                PadWire w;
                if (!queue_.copy(localSlot_, f, w))
                    break;
                b.frames.push_back(w);
            }
        for (auto it = localHashes_.rbegin(); it != localHashes_.rend() && b.hashes.size() < 4; ++it)
            if (it->first > peerHashAck_)
                b.hashes.push_back(it->second);
        lastSent_ = now;
        send(encode(header(Type::Input), b));
        (void)out;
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
            if (peer_.valid() && !(peer_ == from))
            {
                RefuseBody f;
                f.build = config_.build;
                f.reason = "this session already has its two players";
                const auto d = encode(Header{Type::Refuse, sessionId_, 0}, f);
                socket_.send(from, d.data(), d.size());
                return;
            }
            AcceptBody a;
            a.build = config_.build;
            a.hostSlot = localSlot_;
            a.delay = delay_;
            a.hashInterval = hashInterval_;
            if (peer_ == from) // a repeated Hello: the Accept was lost
            {
                a.guestSlot = remoteSlot_;
                send(encode(Header{Type::Accept, sessionId_, 0}, a));
                return;
            }
            std::string why;
            if (!config_.build.compatible(b.build, why))
            {
                RefuseBody f;
                f.build = config_.build;
                f.reason = why;
                const auto d = encode(Header{Type::Refuse, sessionId_, 0}, f);
                socket_.send(from, d.data(), d.size());
                text_ = "Refused a player: " + why;
                return;
            }
            uint8_t slot = b.wantedSlot <= 3 && b.wantedSlot != localSlot_ ? b.wantedSlot : (localSlot_ == 1 ? 2 : 1);
            peer_ = from;
            peerBuild_ = b.build;
            remoteSlot_ = slot;
            a.guestSlot = slot;
            state_ = SessionState::Accepted;
            text_ = "A player joined from " + from.text() + (b.name.empty() ? "" : " (" + b.name + ")") + ". Sending the state.";
            lastHeard_ = now;
            send(encode(Header{Type::Accept, sessionId_, 0}, a));
            needState_ = true;
            cv_.notify_all();
            attention();
            return;
        }
        if (!(from == peer_))
            return; // not who we play with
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
            peerBuild_ = a.build;
            localSlot_ = a.guestSlot;
            remoteSlot_ = a.hostSlot;
            delay_ = std::clamp<uint8_t>(a.delay, 1, 15);
            hashInterval_ = a.hashInterval;
            hashIntervalNow_ = hashInterval_;
            state_ = SessionState::Accepted;
            text_ = "Connected to " + peer_.text() + ". Waiting for the host's state.";
            lastHeard_ = now;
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
        lastHeard_ = now;
        switch (h.type)
        {
        case Type::Bye:
        {
            std::string why;
            decodeText(r, why);
            end("The other player left" + (why.empty() ? std::string() : " (" + why + ")") + ".", false, false);
            return;
        }
        case Type::Input:
        {
            InputBody b;
            if (config_.host && h.epoch == epoch_ && epoch_ != 0 && state_ == SessionState::Transferring && sender_.active() &&
                !delivered_)
            {
                // The guest is already playing this epoch: it loaded the state and its done acknowledgement was lost.
                delivered_ = true;
                cv_.notify_all();
                return;
            }
            if (h.epoch != epoch_ || state_ != SessionState::Running || !decode(r, b))
                return;
            peerLink_ = b.link;
            peerLinkAt_ = now;
            if (b.link.echoMs)
            {
                const int32_t sample = static_cast<int32_t>(static_cast<uint32_t>(now) - b.link.echoMs - b.link.echoAgeMs);
                if (sample >= 0 && sample < 20000)
                {
                    rtt_ = rttAny_ ? rtt_ * 0.9 + sample * 0.1 : sample;
                    rttAny_ = true;
                }
            }
            if (localAny_)
                peerAck_ = std::max(peerAck_, std::min(b.ack, localNewest_ + 1));
            for (size_t i = 0; i < b.frames.size(); ++i)
                queue_.put(remoteSlot_, b.first + static_cast<uint32_t>(i), b.frames[i]);
            peerHashAck_ = std::max(peerHashAck_, b.hashAck);
            bool news = false;
            for (const HashRecord &rec : b.hashes)
                if (remoteHashes_.find(rec.frame) == remoteHashes_.end() && rec.frame > lastMatched_)
                {
                    remoteHashes_[rec.frame] = rec;
                    myHashAck_ = std::max(myHashAck_, rec.frame);
                    news = true;
                }
            compare(); // (also what the peer's acknowledgement of our hashes lets go)
            (void)news;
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
                send(encode(header(Type::StateAck), a));
                return;
            }
            if (h.epoch < epoch_)
                return;
            if (!(incoming_ && incomingEpoch_ == h.epoch))
            {
                if (!receiver_.begin(o))
                    return;
                incoming_ = true;
                takeReady_ = false;
                incomingEpoch_ = h.epoch;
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
                if (now - lastAck_ >= 25)
                {
                    lastAck_ = now;
                    AckBody a;
                    a.done = true;
                    send(encode(header(Type::StateAck), a));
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
                else
                    receiver_.cancel(), receiver_.begin(receiver_.offer()); // corrupt: start the transfer over
            }
            return;
        }
        case Type::StateAck:
        {
            AckBody a;
            if (!config_.host || h.epoch != epoch_ || !sender_.active() || !decode(r, a))
                return;
            sender_.onAck(a);
            if (a.done)
            {
                delivered_ = true;
                cv_.notify_all();
            }
            return;
        }
        case Type::StateFail:
        {
            std::string why;
            if (!config_.host || h.epoch != epoch_ || !decodeText(r, why))
                return;
            deliveryFailed_ = true;
            deliveryWhy_ = why;
            sender_.cancel();
            cv_.notify_all();
            return;
        }
        case Type::Resync:
        {
            std::string why;
            if (!config_.host || h.epoch != epoch_ || state_ != SessionState::Running || !decodeText(r, why))
                return;
            if (now - lastResync_ < 2000)
                return;
            lastResync_ = now;
            requestReason_ = "the guest asked: " + why;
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
        // (the lock is held) Hashes at the same frame from both sides: equal ones are done with, unequal ones a desync.
        for (auto it = remoteHashes_.begin(); it != remoteHashes_.end();)
        {
            const auto mine = localHashes_.find(it->first);
            if (mine == localHashes_.end())
            {
                ++it;
                continue;
            }
            if (comparedLocal_.count(it->first)) // a repeat of a hash already compared
            {
                it = remoteHashes_.erase(it);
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
                    send(encodeText(header(Type::Resync), "state hashes differ at frame " + std::to_string(d.frame)));
                attention();
            }
            // Ours stays (and goes on being sent) until the peer says it has it: the peer may not have ours yet.
            comparedLocal_.insert(it->first);
            it = remoteHashes_.erase(it);
        }
        for (auto it = localHashes_.begin(); it != localHashes_.end();)
            if (it->first <= peerHashAck_ && comparedLocal_.count(it->first))
            {
                comparedLocal_.erase(it->first);
                it = localHashes_.erase(it);
            }
            else
                ++it;
        // Old unpaired ones (a peer that never sent that frame's hash): a bounded memory.
        while (localHashes_.size() > 32)
            localHashes_.erase(localHashes_.begin());
        while (remoteHashes_.size() > 32)
            remoteHashes_.erase(remoteHashes_.begin());
    }

    // ---- the game's thread ----

    void Session::beginEpoch(uint32_t frame)
    {
        std::lock_guard lock(m_);
        if (state_ == SessionState::Ended)
            return;
        queue_.reset(frame, delay_, (1u << localSlot_) | (1u << remoteSlot_));
        peerAck_ = frame + delay_;
        localNewest_ = frame + delay_ - 1;
        localAny_ = true;
        localHashes_.clear();
        comparedLocal_.clear();
        remoteHashes_.clear();
        myHashAck_ = 0;
        peerHashAck_ = 0;
        lastMatched_ = frame;
        if (desynced_)
            ++repairs_;
        desynced_ = false;
        state_ = SessionState::Running;
        text_ = "Playing";
        lastHeard_ = steadyMs();
        // The peer's inputs may already be on their way: it is fine, the queue takes them from `frame` on.
        std::vector<std::vector<uint8_t>> out;
        sendInputLocked(out, steadyMs());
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
        std::vector<std::vector<uint8_t>> out;
        sendInputLocked(out, steadyMs());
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
                            [&] { return state_ != SessionState::Running || !localAny_ || peerAck_ > localNewest_; });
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
            if (!config_.host || !peer_.valid() || state_ == SessionState::Ended || state_ == SessionState::Listening)
                return false;
        }
        std::vector<uint8_t> packed = lz::compress(raw.data(), raw.size());
        std::lock_guard lock(m_);
        if (state_ == SessionState::Ended)
            return false;
        if (state_ == SessionState::Running)
            requestReason_.clear();
        ++epoch_;
        if (epoch_ == 0)
            ++epoch_;
        sender_.begin(std::move(packed), raw.size(), frame);
        delivered_ = false;
        deliveryFailed_ = false;
        deliveryWhy_.clear();
        needState_ = false;
        state_ = SessionState::Transferring;
        text_ = "Sending the state (" + std::to_string(sender_.offer().packedBytes >> 10) + " KB)";
        lastOffer_ = steadyMs();
        lastHeard_ = steadyMs();
        send(encode(header(Type::StateOffer), sender_.offer()));
        return true;
    }

    Session::Delivery Session::delivery(std::string &why, int timeoutMs)
    {
        std::unique_lock lock(m_);
        cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                     [&] { return delivered_ || deliveryFailed_ || state_ == SessionState::Ended; });
        if (delivered_)
            return Delivery::Done;
        if (deliveryFailed_)
        {
            why = deliveryWhy_;
            return Delivery::Failed;
        }
        if (state_ == SessionState::Ended)
        {
            why = text_;
            return Delivery::Failed;
        }
        return Delivery::Pending;
    }

    void Session::requestState(const std::string &reason)
    {
        std::lock_guard lock(m_);
        if (!config_.host || state_ == SessionState::Ended || !peer_.valid())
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
            cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] { return takeReady_ || state_ == SessionState::Ended; });
            if (!takeReady_ || state_ == SessionState::Ended)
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
        if (state_ == SessionState::Ended || !incoming_)
            return;
        if (ok)
        {
            epoch_ = incomingEpoch_;
            AckBody a;
            a.done = true;
            send(encode(header(Type::StateAck), a));
            text_ = "State loaded";
        }
        else
        {
            send(encodeText(Header{Type::StateFail, sessionId_, incomingEpoch_}, why));
            text_ = "The host's state did not load: " + why;
        }
        incoming_ = false;
        takeReady_ = false;
        receiver_.cancel();
    }
}

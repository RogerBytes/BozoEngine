// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/net/lockstep.h"

#include "bozo/hash.h"
#include "bozo/net/rules.h"

#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <limits>
#include <system_error>
#include <thread>
#include <type_traits>

#if defined(_WIN32)
#include <windows.h>
#endif

#ifndef BOZO_ENGINE_VERSION
#define BOZO_ENGINE_VERSION "dev"
#endif

namespace bozo::net
{
    std::string platformName()
    {
#if defined(_WIN32)
        const char *os = "windows";
#elif defined(__APPLE__)
        const char *os = "macos";
#else
        const char *os = "linux";
#endif
#if defined(__x86_64__) || defined(_M_X64)
        const char *arch = "x64";
#elif defined(__aarch64__) || defined(_M_ARM64)
        const char *arch = "arm64";
#else
        const char *arch = "other";
#endif
        return std::string(os) + "-" + arch;
    }

    uint64_t executableHash()
    {
        static const uint64_t value = [] {
            std::filesystem::path path;
#if defined(_WIN32)
            wchar_t buffer[32768];
            const DWORD n = GetModuleFileNameW(nullptr, buffer, 32768);
            if (n > 0 && n < 32768)
                path = std::wstring(buffer, n);
#else
            std::error_code ec;
            path = std::filesystem::read_symlink("/proc/self/exe", ec);
#endif
            std::ifstream in(path, std::ios::binary);
            if (!in)
                return uint64_t{0};
            hash::Xxh64 hasher(0xb07ull);
            char chunk[64 * 1024];
            while (in)
            {
                in.read(chunk, sizeof chunk);
                hasher.update(chunk, static_cast<size_t>(in.gcount()));
            }
            return in.eof() && !in.bad() ? hasher.digest() : uint64_t{0};
        }();
        return value;
    }

    Lockstep::Lockstep(host::FreeHost &host, NetplayOptions options) : host_(host), options_(std::move(options))
    {
        autoRepair_ = options_.autoRepair;
        host_.sync = this;
        if (!options_.nameFile.empty())
        {
            std::ifstream in(std::filesystem::u8path(options_.nameFile), std::ios::binary);
            std::string line;
            if (in && std::getline(in, line))
                name_ = cleanName(line);
        }
    }

    std::string Lockstep::name() const
    {
        std::lock_guard lock(nameM_);
        return name_;
    }

    void Lockstep::setName(const std::string &name)
    {
        const std::string clean = cleanName(name);
        {
            std::lock_guard lock(nameM_);
            if (clean == name_)
                return;
            name_ = clean;
        }
        if (options_.nameFile.empty())
            return;
        std::error_code ec;
        const auto path = std::filesystem::u8path(options_.nameFile);
        std::filesystem::create_directories(path.parent_path(), ec);
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << clean << '\n';
    }

    Lockstep::~Lockstep()
    {
        stopJoiner();
        finish();
        {
            std::lock_guard lock(m_);
            invite_.reset();
        }
        if (host_.sync == this)
            host_.sync = nullptr;
    }

    std::shared_ptr<Session> Lockstep::session() const
    {
        std::lock_guard lock(m_);
        return session_;
    }

    void Lockstep::say(const std::string &line)
    {
        {
            std::lock_guard lock(m_);
            message_ = line;
        }
        std::fprintf(stderr, "[netplay] %s\n", line.c_str());
        if (options_.notify)
            options_.notify(line);
    }

    // ---- the player's side ----

    void Lockstep::attach(std::shared_ptr<Session> s)
    {
        s->onAttention = [this] { host_.requestSafePoint(); };
        std::lock_guard lock(m_);
        session_ = std::move(s);
        exported_.clear();
    }

    namespace
    {
        BuildId buildOf(const NetplayOptions &o, uint32_t cap)
        {
            BuildId b;
            b.game = o.gameTag;
            b.engine = BOZO_ENGINE_VERSION;
            b.port = o.portVersion;
            b.platform = platformName();
            b.hash = o.buildHash ? o.buildHash : executableHash();
            b.cap = cap;
            return b;
        }
    }

    bool Lockstep::startHost(const HostSettings &settings, std::string &error)
    {
        if (session())
        {
            error = "a session is already open: leave it first";
            return false;
        }
        SessionConfig c;
        c.host = true;
        c.port = settings.invite ? 0 : settings.port;
        c.loopbackOnly = settings.invite; // only the bridge reaches it
        c.delay = settings.delay;
        c.hostSlot = settings.slot;
        c.name = cleanName(settings.name.empty() ? name() : settings.name);
        c.hashInterval = settings.hashInterval;
        c.maxPlayers = options_.maxPlayers;
        c.build = buildOf(options_, frameRate());
        c.testLoss = testLoss_, c.testReorder = testReorder_;
        auto s = std::make_shared<Session>();
        s->onAttention = [this] { host_.requestSafePoint(); };
        if (!s->start(c, error))
            return false;
        if (settings.invite)
        {
            std::shared_ptr<Invite> invite = Invite::host(options_.gameTag, s->status().port, error);
            if (!invite)
            {
                s->stop("no invite");
                return false;
            }
            attach(s);
            {
                std::lock_guard lock(m_);
                invite_ = std::move(invite);
            }
            // (Never the code itself in a log line: the tab shows it.)
            say(std::string("Hosting with an invite code: waiting for the other player") +
                (options_.maxPlayers > 2 ? "s (up to " + std::to_string(options_.maxPlayers) + " players)." : "."));
            host_.requestSafePoint();
            return true;
        }
        attach(s);
        say("Hosting on UDP port " + std::to_string(s->status().port) + ": waiting for the other player" +
            (options_.maxPlayers > 2 ? "s (up to " + std::to_string(options_.maxPlayers) + " players)." : "."));
        host_.requestSafePoint();
        return true;
    }

    bool Lockstep::startJoin(const JoinSettings &settings, std::string &error)
    {
        if (session() || joining_.load())
        {
            error = "a session is already open: leave it first";
            return false;
        }
        if (!Invite::looksLikeCode(settings.address))
            return joinAddress(settings, error);
        // An invite code: the bridge links to the host first (seconds), then the session joins its loopback port.
        std::shared_ptr<Invite> invite = Invite::join(options_.gameTag, settings.address, error);
        if (!invite)
            return false;
        stopJoiner();
        {
            std::lock_guard lock(m_);
            invite_ = invite;
        }
        joinCancel_ = false;
        joining_ = true;
        say("Connecting to the host with the invite code");
        joiner_ = std::thread([this, invite, settings] {
            const auto start = std::chrono::steady_clock::now();
            while (!joinCancel_.load())
            {
                if (const uint16_t port = invite->port())
                {
                    JoinSettings local = settings;
                    local.address = "127.0.0.1:" + std::to_string(port);
                    std::string why;
                    if (!joinAddress(local, why))
                        say(why);
                    else
                        say("Linked to the host: joining"); // (not the bridge's loopback address)
                    break;
                }
                const InviteStatus st = invite->status();
                if (st.phase == InviteStatus::Ended)
                {
                    say(st.text);
                    break;
                }
                if (std::chrono::steady_clock::now() - start > std::chrono::seconds(90))
                {
                    say("The host did not answer: check the code, and that the host is still waiting");
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            if (!session())
            {
                std::lock_guard lock(m_);
                if (invite_ == invite)
                    invite_.reset();
            }
            joining_ = false;
        });
        return true;
    }

    void Lockstep::stopJoiner()
    {
        joinCancel_ = true;
        if (joiner_.joinable() && joiner_.get_id() != std::this_thread::get_id())
            joiner_.join();
    }

    bool Lockstep::joinAddress(const JoinSettings &settings, std::string &error)
    {
        SessionConfig c;
        c.host = false;
        c.remote = settings.address;
        c.wantedSlot = settings.slot;
        c.name = cleanName(settings.name.empty() ? name() : settings.name);
        c.build = buildOf(options_, frameRate());
        c.testLoss = testLoss_, c.testReorder = testReorder_;
        auto s = std::make_shared<Session>();
        s->onAttention = [this] { host_.requestSafePoint(); };
        if (!s->start(c, error))
            return false;
        attach(s);
        say("Joining " + settings.address);
        host_.requestSafePoint();
        return true;
    }

    void Lockstep::leave()
    {
        if (joining_.load())
        {
            stopJoiner();
            if (!session())
            {
                std::lock_guard lock(m_);
                invite_.reset();
                message_ = "You left before the host answered.";
            }
        }
        if (auto s = session())
        {
            s->stop("left");
            host_.requestSafePoint(); // the game's thread finishes the teardown
        }
    }

    void Lockstep::resync()
    {
        if (auto s = session(); s && s->config().host)
            s->requestState("the host asked");
    }

    LockstepStatus Lockstep::status() const
    {
        LockstepStatus st;
        std::shared_ptr<Session> s;
        {
            std::lock_guard lock(m_);
            s = session_;
            st.message = message_;
            st.exportedCards = exported_;
            if (invite_)
            {
                st.hasInvite = true;
                st.inviteCode = invite_->code();
                st.invite = invite_->status();
            }
        }
        st.inviting = joining_.load();
        st.hasSession = s != nullptr;
        if (s)
            st.session = s->status();
        st.live = live_.load();
        st.autoRepair = autoRepair_.load();
        return st;
    }

    bool Lockstep::exportCards(std::string &folder)
    {
        if (options_.cardFolder.empty())
            return false;
        const std::time_t t = std::time(nullptr);
        char stamp[32];
        std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&t));
        const std::filesystem::path dir = std::filesystem::path(options_.cardFolder) / "netplay" / stamp;
        size_t files = 0;
        for (size_t p = 0; p < host_.libraries().mc.cards.size(); ++p)
            files += host_.libraries().mc.cards[p].exportTo((dir / ("mc" + std::to_string(p))).string());
        if (!files)
            return false;
        folder = dir.string();
        std::lock_guard lock(m_);
        exported_ = folder;
        return true;
    }

    // ---- the game's thread ----

    void Lockstep::enter(Session &s)
    {
        if (entered_)
            return;
        isHost_ = s.config().host;
        host_.setLockstep(true);
        libs::PadState &pad = host_.libraries().pad;
        if (!netInput_ || queue_ != &s.inputs())
        {
            queue_ = &s.inputs();
            netInput_ = std::make_unique<NetInput>(*queue_);
        }
        previousInput_ = pad.input;
        netInput_->setLocal(previousInput_, 0);
        netInput_->setSlots(s.localSlot(), s.remoteSlot());
        pad.input = netInput_.get();
        entered_ = true;
    }

    void Lockstep::teardown(const std::string &why)
    {
        std::shared_ptr<Session> s;
        {
            std::lock_guard lock(m_);
            s = std::move(session_);
        }
        SessionStatus st;
        if (s)
            st = s->status();
        if (entered_)
        {
            host_.libraries().pad.input = previousInput_;
            // The session's cards, before the player's own come back. Not only when live: a session may end while a state is
            // on its way or waits for a safe moment.
            std::string folder;
            if (played_ && exportCards(folder))
                std::fprintf(stderr, "[netplay] the session's memory cards were written to %s\n", folder.c_str());
            host_.setLockstep(false, played_);
            entered_ = played_ = false;
        }
        live_ = false;
        setLive(false);
        setGuest(false);
        setRemotePlayer(-1);
        setPlayers(0, -1);
        setPlayerNames({});
        hashDue_ = -1;
        waitingSafe_ = false;
        if (s)
            s->stop("closed");
        if (s && st.sent)
            std::fprintf(stderr,
                         "[netplay] session: %llu packets sent, %llu received, %llu bad; rtt %.1f ms; %llu stalled frames (%.0f ms); "
                         "hashes matched through frame %u; %u desyncs, %u repairs\n",
                         static_cast<unsigned long long>(st.sent), static_cast<unsigned long long>(st.received),
                         static_cast<unsigned long long>(st.badPackets), st.rttMs, static_cast<unsigned long long>(st.stalls),
                         st.stalledMs, st.lastMatchedFrame, st.desyncs, st.repairs);
        // The invite's bridge closes a moment after the session, so that its last datagrams (a guest's Leave) still cross.
        std::shared_ptr<Invite> invite;
        {
            std::lock_guard lock(m_);
            invite = std::move(invite_);
        }
        if (invite)
            std::thread([invite = std::move(invite)]() mutable {
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
                invite.reset();
            }).detach();
        const std::string text = !st.text.empty() && st.ended ? st.text : why;
        say("Online session over: " + (text.empty() ? why : text));
    }

    void Lockstep::startEpoch(Session &s, uint32_t frame)
    {
        interval_ = s.hashInterval(); // the host's (the guest is told in the Accept)
        s.beginEpoch(frame);
        nextLocal_ = frame + s.inputs().delay();
        hashDue_ = -1;
        live_ = played_ = true;
        netInput_->setSlots(s.localSlot(), s.remoteSlot());
        setRemotePlayer(s.remoteSlot());
        setPlayers(s.players(), s.localSlot());
        setPlayerNames(s.names());
        setGuest(!s.config().host);
        setLive(true);
        waitingSafe_ = false;
        int count = 0;
        for (unsigned m = s.players(); m; m &= m - 1)
            ++count;
        say("Online co-op: playing (you are player " + std::to_string(s.localSlot() + 1) +
            (count > 2 ? " of " + std::to_string(count) : std::string()) + ", delay " + std::to_string(s.inputs().delay()) + " frames).");
    }

    namespace
    {
        // The player's waiting line for as long as a scope holds the game.
        struct Held
        {
            const std::function<void(const char *)> &waiting;
            Held(const std::function<void(const char *)> &w, const char *text) : waiting(w) { if (waiting) waiting(text); }
            ~Held() { if (waiting) waiting(nullptr); }
        };
    }

    void Lockstep::hostGiveState(Session &s)
    {
        if (const std::string why = host_.whyUnsaveable(); !why.empty())
        {
            // A movie or a native call is running. Asked again at every safe point, not once a frame: a game may have
            // something half-way at each frame's end.
            if (!waitingSafe_)
                say("Waiting for a safe moment to send the state (" + why + ").");
            waitingSafe_ = true;
            host_.requestSafePoint();
            return;
        }
        waitingSafe_ = false;
        enter(s); // (not while it waited: until the first epoch the game is the player's own, its saves too)
        live_ = false;
        const uint32_t frame = static_cast<uint32_t>(host_.framesEnded());
        state::Archive a;
        try
        {
            a = host_.captureState();
        }
        catch (const std::exception &e)
        {
            s.stop("the state could not be saved");
            teardown(std::string("the state could not be saved: ") + e.what());
            return;
        }
        const Held held(options_.waiting, "Syncing with the other players");
        for (bool offered = false;;)
        {
            if (!offered)
            {
                // Again after a Restart: a guest joined or left while the state was on its way (the same state, the same
                // frame: the game has not moved).
                if (!s.offerState(a.data(), frame))
                {
                    teardown("the other player is gone");
                    return;
                }
                say(s.status().peers.size() > 1 ? "Sending the state to the other players." : "Sending the state to the other player.");
                offered = true;
            }
            std::string why;
            const Session::Delivery d = s.delivery(why, 50);
            if (d == Session::Delivery::Done)
                break;
            if (d == Session::Delivery::Restart)
            {
                offered = false;
                continue;
            }
            if (d == Session::Delivery::Failed)
            {
                teardown(why.empty() ? "the other player did not get the state" : why);
                return;
            }
            if (host_.stopping())
            {
                teardown("the game stopped");
                return;
            }
        }
        // Both machines run from this frame, from this very state.
        startEpoch(s, frame);
    }

    void Lockstep::guestTakeState(Session &s)
    {
        if (const std::string why = host_.whyUnsaveable(); !why.empty())
        {
            // A movie or a native call is running: the game goes on (not held to the other player) to a safe moment
            // where it can take the state; its backup of itself needs one too. Asked again at every safe point.
            if (!waitingSafe_)
                say("Waiting for a safe moment to load the host's state (" + why + ").");
            waitingSafe_ = true;
            host_.requestSafePoint();
            live_ = false;
            return;
        }
        waitingSafe_ = false;
        enter(s); // (as in hostGiveState)
        say("Receiving the host's state.");
        const Held held(options_.waiting, "Syncing with the host");
        std::vector<uint8_t> raw;
        uint32_t frame = 0;
        for (;;)
        {
            bool failed = false;
            if (s.takeState(raw, frame, 50, failed))
                break;
            if (failed)
            {
                s.stateLoaded(false, "the state is corrupt");
                teardown("the host's state arrived corrupt");
                return;
            }
            if (s.ended())
            {
                teardown("");
                return;
            }
            if (host_.stopping())
            {
                teardown("the game stopped");
                return;
            }
        }
        state::Archive archive(std::move(raw));
        std::string error;
        live_ = false;
        if (!host_.restoreState(archive, error))
        {
            s.stateLoaded(false, error);
            teardown("the host's state did not load: " + error);
            return;
        }
        s.stateLoaded(true, "");
        if (static_cast<uint32_t>(host_.framesEnded()) != frame)
            std::fprintf(stderr, "[netplay] warning: the state is for frame %u, the game is at %llu\n", frame,
                         static_cast<unsigned long long>(host_.framesEnded()));
        startEpoch(s, static_cast<uint32_t>(host_.framesEnded()));
    }

    bool Lockstep::finished(Session &s, uint64_t frame) const
    {
        // The other player left: the frames whose inputs arrived still play in lockstep, so both machines end on the same
        // bytes. A session that ended before it was on (a refused join, a host that never answered) has no such frames, and
        // its input queue, with no player in it, is always ready: it is over at once.
        return s.ended() && (!live_.load() || !s.inputs().ready(static_cast<uint32_t>(frame)));
    }

    void Lockstep::safePoint()
    {
        auto s = session();
        if (!s)
            return;
        if (finished(*s, host_.framesEnded()))
        {
            teardown("");
            return;
        }
        const SessionState state = s->state();
        if (state == SessionState::Listening || state == SessionState::Connecting)
            return;
        if (s->config().host)
        {
            if (s->needsState())
            {
                hostGiveState(*s);
                return;
            }
        }
        else if (s->stateIncoming())
        {
            guestTakeState(*s);
            return;
        }
        if (!live_.load())
            return;
        Desync d;
        if (s->takeDesync(d))
        {
            char text[200];
            std::snprintf(text, sizeof text, "Desync at frame %u: %s differ (mine %016llx, theirs %016llx).", d.frame,
                          d.ram ? (d.sections ? "EE RAM and the port's state" : "EE RAM") : "the port's state",
                          static_cast<unsigned long long>(d.ram ? d.local.ram : d.local.sections),
                          static_cast<unsigned long long>(d.ram ? d.remote.ram : d.remote.sections));
            say(text);
            if (s->config().host && autoRepair_.load())
            {
                s->requestState("desync");
                hostGiveState(*s);
                return;
            }
        }
        const uint64_t frames = host_.framesEnded();
        if (testCorruptAt_ && frames >= testCorruptAt_)
        {
            host_.eeRam()[0x00100000u] ^= 0x5Au;
            testCorruptAt_ = 0;
            say("Test: a byte of EE RAM was changed on purpose.");
        }
        if (hashDue_ >= 0 && static_cast<uint64_t>(hashDue_) == frames)
        {
            HashRecord h;
            h.frame = static_cast<uint32_t>(frames);
            h.ram = host_.hashMemory();
            h.sections = host_.hashSections(options_.hashSections);
            if (options_.portDigest)
            {
                const uint64_t digest = options_.portDigest();
                h.sections = hash::xxh64(&digest, sizeof digest, h.sections);
            }
            if (std::getenv("BOZO_NET_HASHLOG"))
                std::fprintf(stderr, "[hash] %u %016llx\n", h.frame, static_cast<unsigned long long>(h.ram));
            s->submitHash(h);
        }
        hashDue_ = -1;
    }

    void Lockstep::frameEnded(uint64_t frames)
    {
        auto s = session();
        if (!s)
            return;
        if (finished(*s, frames))
        {
            host_.requestSafePoint();
            return;
        }
        if (!live_.load())
        {
            if (waitingSafe_)
                host_.requestSafePoint();
            if (options_.hold && !entered_ && !waitingSafe_)
            {
                // Held until the session is on: wait for the state to give or take (or the end), a few ms at a time; a host
                // asked for more players waits until they are all in, so every one starts at the same frame.
                const auto ready = [&]
                {
                    if (!s->waitAttention(50))
                        return false;
                    if (s->ended() || !s->config().host || s->status().peers.size() + 1 >= options_.holdPlayers)
                        return true;
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    return false;
                };
                while (!host_.stopping() && !ready())
                {
                }
                host_.requestSafePoint();
            }
            return;
        }
        const uint32_t delay = s->inputs().delay();
        while (nextLocal_ <= frames + delay)
        {
            s->publishLocal(nextLocal_, netInput_->sampleLocal(nextLocal_));
            ++nextLocal_;
        }
        if (interval_ && frames % interval_ == 0)
        {
            hashDue_ = static_cast<int64_t>(frames);
            host_.requestSafePoint();
        }
        Wait w = Wait::Ready;
        {
            const Held held(options_.waiting, "Waiting for the other players");
            w = s->waitFrame(static_cast<uint32_t>(frames), [this] { return host_.stopping(); });
        }
        if (w == Wait::Ended || w == Wait::Interrupted)
            host_.requestSafePoint();
    }

    bool Lockstep::allowLoad(const std::string &)
    {
        auto s = session();
        if (!s || !(entered_ || live_.load()))
            return true;
        if (!s->config().host)
        {
            say("Only the host can load a state during an online session.");
            return false;
        }
        return true;
    }

    void Lockstep::loaded()
    {
        auto s = session();
        if (s && s->config().host && s->state() != SessionState::Listening)
            s->requestState("the host loaded a state");
    }

    void Lockstep::finish()
    {
        auto s = session();
        if (!s)
            return;
        if (s->running())
            s->flush(3000);
        teardown("the game ended");
    }

    // ---- the command line ----

    bool CommandLine::consume(const std::string &arg, const std::function<std::string()> &value)
    {
        const auto number = [&](const std::string &text, auto &out)
        {
            std::remove_reference_t<decltype(out)> n{};
            const char *const end = text.data() + text.size();
            if (const auto [at, bad] = std::from_chars(text.data(), end, n); bad == std::errc{} && at == end)
                out = n;
            else if (problem.empty())
                problem = arg + " takes a number up to " + std::to_string(std::numeric_limits<decltype(n)>::max()) + ", not \"" + text + "\"";
        };
        if (arg == "--net-host")
        {
            mode = Host;
            const std::string v = value();
            if (!v.empty())
                number(v, host.port);
        }
        else if (arg == "--net-join")
        {
            mode = Join;
            address = value();
        }
        else if (arg == "--net-invite")
        {
            mode = Host;
            host.invite = true;
            inviteFile = value();
        }
        else if (arg == "--net-delay")
            number(value(), host.delay);
        else if (arg == "--net-name")
            host.name = join.name = value();
        else if (arg == "--net-slot")
        {
            number(value(), host.slot);
            join.slot = host.slot;
        }
        else if (arg == "--net-hash")
            number(value(), host.hashInterval);
        else if (arg == "--net-hold")
            hold = true;
        else if (arg == "--net-players")
            number(value(), holdPlayers);
        else if (arg == "--net-corrupt")
            number(value(), corruptAt);
        else if (arg == "--net-loss")
        {
            const std::string v = value();
            std::sscanf(v.c_str(), "%u,%u", &loss, &reorder);
        }
        else
            return false;
        return true;
    }

    bool CommandLine::start(Lockstep &lockstep, std::string &error) const
    {
        if (!problem.empty())
        {
            error = problem;
            return false;
        }
        lockstep.setTestLoss(loss, reorder);
        lockstep.setTestCorruption(corruptAt);
        if (mode == Host)
        {
            if (!lockstep.startHost(host, error))
                return false;
            if (host.invite)
            {
                const std::string code = lockstep.status().inviteCode;
                if (inviteFile.empty())
                    std::printf("Invite code: %s\n", code.c_str());
                else if (std::ofstream out(inviteFile); out)
                    out << code << "\n";
                std::fflush(stdout);
            }
            return true;
        }
        if (mode == Join)
        {
            JoinSettings j = join;
            j.address = address;
            return lockstep.startJoin(j, error);
        }
        return true;
    }
}

// Online co-op's parts that need no game (bozo/net/, docs/netplay.md): the wire format and what a bad packet does, the
// state compressor, the input buffer and its stall rule, the state transfer under loss, the session between two peers
// over loopback sockets (handshake, refusal, inputs under loss, the stall, a state and the hash check), and NetInput.
#include "bozo/net/input_queue.h"
#include "bozo/net/invite.h"
#include "bozo/net/lz.h"
#include "bozo/net/netinput.h"
#include "bozo/net/session.h"
#include "bozo/net/transfer.h"
#include "bozo/net/wire.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <thread>

using namespace bozo;
using namespace bozo::net;

namespace
{
    int failures = 0;
    void check(bool ok, const char *what)
    {
        if (!ok)
        {
            std::printf("FAIL: %s\n", what);
            ++failures;
        }
    }

    PadWire pad(uint16_t buttons, uint8_t lx = 0x80)
    {
        PadWire w;
        w.buttons = buttons;
        w.lx = lx;
        return w;
    }

    // ---- wire ----

    BuildId build(const char *game = "TEST")
    {
        BuildId b;
        b.game = game;
        b.engine = "1.2.3";
        b.port = "0.1";
        b.platform = "windows-x64";
        b.hash = 0x1122334455667788ull;
        return b;
    }

    void wire()
    {
        // The pad on the wire: pressure only when it is not what the buttons give.
        libs::PadInputState s;
        s.connected = true;
        s.buttons = libs::kPadCross | libs::kPadR1;
        s.lx = 0x10;
        for (int i = 0; i < 12; ++i)
            s.pressure[static_cast<size_t>(i)] = (s.buttons & libs::kPadPressureOrder[i]) ? 0xFF : 0;
        PadWire w = toWire(s);
        check(!w.custom, "pressure from the buttons alone is not sent");
        libs::PadInputState back = fromWire(w);
        check(back.buttons == s.buttons && back.lx == 0x10 && back.pressure == s.pressure && back.connected, "pad round trip");
        s.pressure[3] = 0x77;
        w = toWire(s);
        check(w.custom, "other pressures are sent");
        check(fromWire(w).pressure == s.pressure, "custom pressure round trip");

        // An INPUT with two players' frames (the host relays) and hashes.
        InputBody in;
        in.link = {123456, 654321, 17};
        in.ackMask = 0x6;
        in.ack = {0, 900, 905, 0};
        in.hashAck = 840;
        in.blocks.resize(2);
        in.blocks[0].player = 0, in.blocks[0].first = 1000;
        in.blocks[1].player = 3, in.blocks[1].first = 998;
        for (uint32_t i = 0; i < 10; ++i)
            in.blocks[0].frames.push_back(pad(static_cast<uint16_t>(i * 3), static_cast<uint8_t>(i)));
        for (uint32_t i = 0; i < 4; ++i)
            in.blocks[1].frames.push_back(pad(static_cast<uint16_t>(i * 5 + 1), static_cast<uint8_t>(i)));
        in.blocks[0].frames[4].custom = true;
        in.blocks[0].frames[4].pressure = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
        in.hashes = {{960, 0xAAAAull, 0xBBBBull}, {1020, 1, 2}};
        const Header h{Type::Input, 0xCAFEF00Du, 7};
        const std::vector<uint8_t> bytes = encode(h, in);
        check(bytes.size() <= kMaxDatagram, "an input fits a datagram");
        Header h2;
        InputBody out;
        {
            Reader body(nullptr, 0);
            check(decodeHeader(bytes.data(), bytes.size(), h2, body), "header decodes");
            check(h2.type == Type::Input && h2.session == 0xCAFEF00Du && h2.epoch == 7, "header fields");
            check(decode(body, out), "input decodes");
        }
        check(out.link.sentMs == 123456 && out.link.echoMs == 654321 && out.link.echoAgeMs == 17 && out.ackMask == 0x6 &&
                  out.ack == in.ack && out.hashAck == 840 && out.blocks.size() == 2 && out.blocks[0].player == 0 &&
                  out.blocks[0].first == 1000 && out.blocks[0].frames == in.blocks[0].frames && out.blocks[1].player == 3 &&
                  out.blocks[1].first == 998 && out.blocks[1].frames == in.blocks[1].frames && out.hashes == in.hashes,
              "input fields round trip");
        {
            // Three players' full backlogs share one datagram: each gets frames, none is starved.
            InputBody big;
            big.blocks.resize(3);
            for (int k = 0; k < 3; ++k)
            {
                big.blocks[static_cast<size_t>(k)].player = static_cast<uint8_t>(k + 1);
                for (uint32_t i = 0; i < kMaxInputFrames; ++i)
                {
                    PadWire w = pad(static_cast<uint16_t>(i), 1);
                    w.custom = true;
                    big.blocks[static_cast<size_t>(k)].frames.push_back(w);
                }
            }
            big.hashes = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {10, 11, 12}};
            const std::vector<uint8_t> bb = encode(Header{Type::Input, 1, 1}, big);
            Reader r(nullptr, 0);
            Header hb2;
            InputBody back;
            check(bb.size() <= kMaxDatagram && decodeHeader(bb.data(), bb.size(), hb2, r) && decode(r, back), "a full backlog fits");
            bool shared = back.blocks.size() == 3 && back.hashes.size() == 4;
            for (const InputBlock &b : back.blocks)
                shared = shared && b.frames.size() >= 8;
            check(shared, "every player's frames go in it, and the hashes");
        }

        // The handshake bodies.
        HelloBody hello;
        hello.build = build();
        hello.wantedSlot = 2;
        hello.name = "guest";
        const std::vector<uint8_t> hb = encode(Header{Type::Hello, 0, 0}, hello);
        Reader hr(nullptr, 0);
        Header hh;
        HelloBody hello2;
        check(decodeHeader(hb.data(), hb.size(), hh, hr) && decode(hr, hello2) && hello2.build == hello.build &&
                  hello2.wantedSlot == 2 && hello2.name == "guest",
              "hello round trip");

        // A datagram that is not ours, or cut anywhere, or with its bytes flipped, never decodes into garbage or crashes.
        std::vector<uint8_t> bad = bytes;
        bad[0] ^= 0xFF;
        Reader br(nullptr, 0);
        check(!decodeHeader(bad.data(), bad.size(), h2, br), "a wrong magic is dropped");
        check(!decodeHeader(bytes.data(), 5, h2, br), "a short header is dropped");
        int decoded = 0;
        for (size_t n = 0; n < bytes.size(); ++n)
        {
            Reader r(nullptr, 0);
            InputBody x;
            if (decodeHeader(bytes.data(), n, h2, r) && decode(r, x))
                ++decoded;
        }
        check(decoded == 0, "an input cut anywhere does not decode");
        std::mt19937 rng(5);
        for (int i = 0; i < 4000; ++i)
        {
            std::vector<uint8_t> f = bytes;
            for (int k = 0; k < 3; ++k)
                f[rng() % f.size()] = static_cast<uint8_t>(rng());
            Reader r(nullptr, 0);
            InputBody x;
            if (decodeHeader(f.data(), f.size(), h2, r) && decode(r, x))
                check(x.blocks.size() <= 4 && x.hashes.size() <= 8, "a flipped packet stays bounded");
        }

        // Builds that may not play together say why.
        std::string why;
        check(build().compatible(build(), why), "the same build plays");
        BuildId other = build("OTHER");
        check(!build().compatible(other, why) && why.find("OTHER") != std::string::npos, "another game is refused, by name");
        other = build();
        other.engine = "9.9";
        check(!build().compatible(other, why) && why.find("9.9") != std::string::npos, "another engine is refused");
        other = build();
        other.port = "0.2";
        check(!build().compatible(other, why), "another port version is refused");
        other = build();
        other.platform = "linux-x64";
        check(!build().compatible(other, why), "another platform is refused");
        other = build();
        other.hash = 1;
        check(!build().compatible(other, why), "another executable is refused");
        other = build();
        other.cap = 50;
        check(!build().compatible(other, why), "another frame rate is refused");
    }

    // ---- lz ----

    void compressor()
    {
        std::mt19937 rng(9);
        const auto roundTrip = [&](const std::vector<uint8_t> &data, const char *what)
        {
            const std::vector<uint8_t> packed = lz::compress(data.data(), data.size());
            std::vector<uint8_t> out(data.size());
            check(lz::decompress(packed.data(), packed.size(), out.data(), out.size()) && out == data, what);
            return packed.size();
        };
        check(roundTrip(std::vector<uint8_t>(1 << 20, 0), "zeros") < 8000, "zeros compress");
        for (size_t period : {1u, 2u, 3u, 7u, 64u, 257u})
            for (size_t length : {63u, 64u, 65u, 127u, 128u, 129u, 4099u})
            {
                std::vector<uint8_t> data(period + length + 5);
                for (size_t i = 0; i < data.size(); ++i)
                    data[i] = static_cast<uint8_t>(1 + i % period);
                roundTrip(data, "repeated patterns with full and partial matches");
            }
        const uint8_t run[] = {0x3f, 1, 2, 3, 3, 0, 100, 0x50, 4, 5, 6, 7, 8};
        std::vector<uint8_t> shortOutput(121, 0xad);
        check(!lz::decompress(run, sizeof(run), shortOutput.data(), shortOutput.size()) && shortOutput[3] == 0xad,
              "reject an oversized match before writing it");
        std::vector<uint8_t> noise(100000);
        for (auto &b : noise)
            b = static_cast<uint8_t>(rng());
        roundTrip(noise, "noise");
        std::vector<uint8_t> mixed;
        for (int i = 0; i < 5000; ++i)
        {
            const size_t n = rng() % 40;
            for (size_t k = 0; k < n; ++k)
                mixed.push_back(static_cast<uint8_t>(rng() % 5));
            for (size_t k = 0; k < n * 3; ++k)
                mixed.push_back(static_cast<uint8_t>(k));
        }
        roundTrip(mixed, "mixed");
        roundTrip({}, "empty");
        roundTrip({1}, "one byte");
        // Corrupt or truncated input never reads or writes outside the buffers; it fails or yields other bytes.
        const std::vector<uint8_t> packed = lz::compress(mixed.data(), mixed.size());
        for (int i = 0; i < 3000; ++i)
        {
            std::vector<uint8_t> f(packed.begin(), packed.begin() + static_cast<long>(rng() % (packed.size() + 1)));
            if (!f.empty() && i % 2)
                f[rng() % f.size()] ^= static_cast<uint8_t>(1 + rng() % 255);
            std::vector<uint8_t> out(mixed.size());
            lz::decompress(f.data(), f.size(), out.data(), out.size());
        }
        std::vector<uint8_t> small(10);
        check(!lz::decompress(packed.data(), packed.size(), small.data(), small.size()), "a state larger than announced fails");
    }

    // ---- input buffer ----

    void inputQueue()
    {
        InputQueue q;
        q.reset(100, 3, 0b11); // players 0 and 1, frames 100-102 neutral
        check(q.ready(100) && q.ready(102), "the delayed frames are ready at once");
        check(!q.ready(103), "no input for frame 103 yet: the game stalls");
        check(q.put(0, 103, pad(1)), "put a new frame");
        check(!q.put(0, 103, pad(2)), "a duplicate is ignored");
        check(q.get(0, 103).buttons == 1, "and does not replace the first");
        check(!q.ready(103), "one player's input is not enough");
        check(q.put(1, 104, pad(5)) && !q.ready(103), "frames out of order wait for the missing one");
        check(q.nextMissing(1) == 103, "the ack names the first missing frame");
        check(q.put(1, 103, pad(4)) && q.ready(103), "both players' frames: ready");
        check(q.nextMissing(1) == 105 && q.nextMissing(0) == 104, "the ack moves past the frames in a row");
        check(q.get(1, 104).buttons == 5 && q.get(1, 103).buttons == 4, "inputs are by frame");
        check(q.get(1, 110).buttons == 5, "a missing frame holds the newest earlier input");
        check(q.newest(1) == 104, "newest");
        check(!q.active(2) && q.active(1), "active players");
        // The ring wraps: a long run keeps only the recent frames.
        InputQueue r;
        r.reset(0, 2, 0b11);
        for (uint32_t f = 2; f < 2000; ++f)
        {
            r.put(0, f, pad(static_cast<uint16_t>(f)));
            r.put(1, f, pad(static_cast<uint16_t>(f * 2)));
            check(r.ready(f), "ready as frames arrive");
        }
        check(r.get(0, 1999).buttons == 1999 && r.get(1, 1999).buttons == (3998 & 0xFFFF), "wrap: the newest frames are held");
        check(!r.has(0, 5), "wrap: an old frame is gone");
        check(!r.put(0, 5, pad(9)), "wrap: an old frame is not taken again");
        // A new epoch starts clean.
        r.reset(5000, 3, 0b11);
        check(r.ready(5002) && !r.ready(5003) && r.nextMissing(0) == 5003, "reset: the new epoch's delay frames only");
    }

    // ---- state transfer ----

    void transfer()
    {
        std::mt19937 rng(11);
        std::vector<uint8_t> raw(300000);
        for (size_t i = 0; i < raw.size(); ++i)
            raw[i] = static_cast<uint8_t>((i * 7) ^ (rng() % 3));
        std::vector<uint8_t> packed = lz::compress(raw.data(), raw.size());
        StateSender tx;
        StateReceiver rx;
        tx.begin(packed, raw.size(), 4242);
        check(rx.begin(tx.offer()), "an offer is taken");
        uint64_t now = 1000;
        int rounds = 0;
        // 30% of the chunks and of the acknowledgements are lost, some chunks come twice and out of order.
        while (!rx.complete() || !tx.done())
        {
            ++rounds;
            check(rounds < 20000, "the transfer finishes");
            if (rounds >= 20000)
                break;
            std::vector<uint32_t> due;
            tx.due(now, 40, 0, due);
            std::shuffle(due.begin(), due.end(), rng);
            for (uint32_t i : due)
            {
                if (rng() % 100 < 30)
                    continue;
                size_t n = 0;
                const uint8_t *p = tx.chunk(i, n);
                rx.onChunk(i, p, n);
                if (rng() % 100 < 20)
                    rx.onChunk(i, p, n);
            }
            if (rng() % 100 >= 30)
                tx.onAck(rx.ack(rx.complete()));
            now += 10;
        }
        check(rx.complete() && rx.verify(), "every chunk arrived and the checksum holds");
        std::vector<uint8_t> out(raw.size());
        check(lz::decompress(rx.packed().data(), rx.packed().size(), out.data(), out.size()) && out == raw, "the state is whole");
        // A corrupt chunk is caught by the checksum.
        StateReceiver bad;
        bad.begin(tx.offer());
        for (uint32_t i = 0; i < tx.offer().chunks; ++i)
        {
            size_t n = 0;
            const uint8_t *p = tx.chunk(i, n);
            std::vector<uint8_t> copy(p, p + n);
            if (i == 3)
                copy[0] ^= 1;
            bad.onChunk(i, copy.data(), copy.size());
        }
        check(bad.complete() && !bad.verify(), "a flipped byte fails the checksum");
        // It then asks for everything again, and the sender, which had it all acknowledged, sends it again.
        const auto deliver = [](StateSender &from, StateReceiver &to, uint64_t at, bool corrupt) {
            for (int round = 0; round < 200 && !to.complete(); ++round, at += 50)
            {
                std::vector<uint32_t> due;
                from.due(at, 40, 0, due);
                for (uint32_t i : due)
                {
                    size_t n = 0;
                    const uint8_t *p = from.chunk(i, n);
                    std::vector<uint8_t> copy(p, p + n);
                    copy[0] ^= corrupt && i == 0;
                    to.onChunk(i, copy.data(), n);
                }
                from.onAck(to.ack());
            }
            return to.complete();
        };
        StateSender again;
        StateReceiver retry;
        again.begin(packed, raw.size(), 4242);
        retry.begin(again.offer());
        check(deliver(again, retry, 1000, true) && !retry.verify() && again.done(), "a corrupt state, all acknowledged");
        const AckBody stale = retry.ack();
        check(retry.restart() && !retry.complete(), "the receiver starts over");
        again.onAck(retry.ack());
        again.onAck(stale);
        check(!again.done() && again.acknowledged() == 0, "so does the sender, whatever comes late from before");
        check(deliver(again, retry, 100000, false) && retry.verify(), "and the state is whole");
        for (int i = 1; i < StateReceiver::kMaxRestarts; ++i)
            check(retry.restart(), "a few times");
        check(!retry.restart(), "but not for ever");
        OfferBody absurd = tx.offer();
        absurd.chunks = 0xFFFFFFF0u;
        check(!StateReceiver::sane(absurd), "an absurd offer is refused before anything is allocated");
        // The rate limit holds the chunks back.
        StateSender slow;
        slow.begin(packed, raw.size(), 1);
        std::vector<uint32_t> first;
        slow.due(5000, 500, 100000, first);
        std::vector<uint32_t> second;
        slow.due(5010, 500, 100000, second);
        check(first.size() < slow.offer().chunks && first.size() + second.size() < 40, "the sender keeps to its rate");

        // Players' names ride in the offer, cleaned: control characters out, cut at a character's start.
        OfferBody named = tx.offer();
        named.players = 0x7;
        named.names = {"Alice", "", std::string("B\x01ob"), ""};
        std::vector<uint8_t> datagram = encode(Header{Type::StateOffer, 1, 1}, named);
        Header h;
        Reader body(nullptr, 0);
        OfferBody back;
        check(decodeHeader(datagram.data(), datagram.size(), h, body) && decode(body, back) && back.names[0] == "Alice" &&
                  back.names[1].empty() && back.names[2] == "Bob" && back.players == 0x7,
              "names arrive with the offer");
        std::string e;
        for (int i = 0; i < 12; ++i)
            e += "\xC3\xA9"; // e acute, 2 bytes each: 24 bytes
        check(cleanName(e + "\xC3\xA9") == e, "a name is cut to 24 bytes");
        check(cleanName("x" + e) == "x" + e.substr(0, 22), "never inside a character");
        check(cleanName("  Bob  ") == "Bob", "spaces around a name go");
    }

    // ---- the session ----

    SessionConfig hostConfig()
    {
        SessionConfig c;
        c.host = true;
        c.port = 0;
        c.loopbackOnly = true;
        c.build = build();
        c.delay = 3;
        c.hashInterval = 8;
        return c;
    }
    SessionConfig guestConfig(uint16_t port)
    {
        SessionConfig c;
        c.host = false;
        c.remote = "127.0.0.1:" + std::to_string(port);
        c.loopbackOnly = true;
        c.build = build();
        c.wantedSlot = 1;
        return c;
    }
    bool until(const std::function<bool()> &done, int ms)
    {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (!done())
        {
            if (std::chrono::steady_clock::now() > end)
                return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return true;
    }

    // A host and a guest connected, the state given and loaded, both Running from `frame`.
    struct Pair
    {
        Session host, guest;
        bool start(unsigned loss, unsigned reorder, uint32_t frame, const std::vector<uint8_t> &state)
        {
            std::string error;
            SessionConfig hc = hostConfig();
            hc.testLoss = loss, hc.testReorder = reorder, hc.testSeed = 3;
            if (!host.start(hc, error))
                return std::printf("host: %s\n", error.c_str()), false;
            SessionConfig gc = guestConfig(host.status().port);
            gc.testLoss = loss, gc.testReorder = reorder, gc.testSeed = 4;
            if (!guest.start(gc, error))
                return std::printf("guest: %s\n", error.c_str()), false;
            if (!until([&] { return host.needsState() && guest.status().state == SessionState::Accepted; }, 8000))
                return std::printf("no handshake: %s / %s\n", host.status().text.c_str(), guest.status().text.c_str()), false;
            if (!host.offerState(state, frame))
                return false;
            std::vector<uint8_t> got;
            uint32_t at = 0;
            bool failed = false;
            for (int i = 0; i < 400 && !guest.takeState(got, at, 50, failed); ++i)
                if (failed)
                    return false;
            if (got != state || at != frame)
                return std::printf("the state differs\n"), false;
            guest.stateLoaded(true, "");
            guest.beginEpoch(frame);
            std::string why;
            for (int i = 0; i < 200 && host.delivery(why, 50) == Session::Delivery::Pending; ++i)
            {
            }
            if (host.delivery(why, 0) != Session::Delivery::Done)
                return std::printf("not delivered: %s\n", why.c_str()), false;
            host.beginEpoch(frame);
            return true;
        }
    };

    // A host and n-1 guests (the host relays): every machine must see every other player's exact inputs, frame by frame.
    struct Group
    {
        Session host;
        std::array<Session, 3> guests;
        int n = 0;
        bool give(uint32_t frame, const std::vector<uint8_t> &state, std::vector<int> who)
        {
            if (!host.offerState(state, frame))
                return std::printf("no offer\n"), false;
            for (int g : who)
            {
                std::vector<uint8_t> got;
                uint32_t at = 0;
                bool failed = false;
                // (A state of an older offer may still be there until the new offer arrives: its frame differs.)
                for (int i = 0; i < 400 && !(guests[static_cast<size_t>(g)].takeState(got, at, 50, failed) && at == frame); ++i)
                    if (failed)
                        return false;
                if (got != state || at != frame)
                    return std::printf("guest %d: the state differs\n", g), false;
                guests[static_cast<size_t>(g)].stateLoaded(true, "");
                guests[static_cast<size_t>(g)].beginEpoch(frame);
            }
            std::string why;
            Session::Delivery d = Session::Delivery::Pending;
            for (int i = 0; i < 200 && (d = host.delivery(why, 50)) == Session::Delivery::Pending; ++i)
            {
            }
            if (d != Session::Delivery::Done)
                return std::printf("not delivered (%d): %s\n", static_cast<int>(d), why.c_str()), false;
            host.beginEpoch(frame);
            return true;
        }
        bool start(int players, unsigned loss, unsigned reorder, uint32_t frame, const std::vector<uint8_t> &state)
        {
            n = players;
            std::string error;
            SessionConfig hc = hostConfig();
            hc.maxPlayers = 4;
            hc.testLoss = loss, hc.testReorder = reorder, hc.testSeed = 3;
            if (!host.start(hc, error))
                return std::printf("host: %s\n", error.c_str()), false;
            std::vector<int> who;
            for (int g = 0; g < n - 1; ++g)
            {
                SessionConfig gc = guestConfig(host.status().port);
                gc.testLoss = loss, gc.testReorder = reorder, gc.testSeed = 4 + static_cast<uint32_t>(g);
                gc.wantedSlot = 1; // all ask for player 2: the host gives the next free slots
                if (!guests[static_cast<size_t>(g)].start(gc, error))
                    return std::printf("guest: %s\n", error.c_str()), false;
                // One at a time, so the slots are 2, 3, 4 in order.
                if (!until([&] { return guests[static_cast<size_t>(g)].status().state == SessionState::Accepted; }, 8000))
                    return std::printf("no handshake for guest %d\n", g), false;
                who.push_back(g);
            }
            if (!until([&] { return host.needsState() && host.status().peers.size() == static_cast<size_t>(n - 1); }, 8000))
                return false;
            return give(frame, state, who);
        }
    };

    // Plays frames [from, from + count) on every listed machine at once; each records every player's input of the frame.
    bool playTogether(std::vector<Session *> machines, uint32_t from, uint32_t count)
    {
        std::vector<std::vector<std::array<uint16_t, 4>>> seen(machines.size());
        const auto play = [&](size_t m)
        {
            Session &me = *machines[m];
            const uint32_t d = me.inputs().delay();
            const uint8_t mine = me.localSlot();
            uint32_t next = from + d;
            for (uint32_t f = from; f < from + count; ++f)
            {
                while (next <= f + d)
                {
                    libs::PadInputState s;
                    s.connected = true;
                    s.buttons = static_cast<uint16_t>((next * (mine + 3)) & 0xFFFF);
                    me.publishLocal(next, s);
                    ++next;
                }
                if (me.waitFrame(f, nullptr) != Wait::Ready)
                    return;
                std::array<uint16_t, 4> row{};
                for (int p = 0; p < 4; ++p)
                    row[static_cast<size_t>(p)] = me.inputs().active(p) ? me.inputs().get(p, f).buttons : uint16_t{0xFFFF};
                seen[m].push_back(row);
            }
            me.flush(3000);
        };
        std::vector<std::thread> threads;
        for (size_t m = 1; m < machines.size(); ++m)
            threads.emplace_back(play, m);
        play(0);
        for (auto &t : threads)
            t.join();
        const uint8_t players = machines[0]->players();
        for (size_t m = 0; m < machines.size(); ++m)
        {
            if (seen[m].size() != count || machines[m]->players() != players)
                return std::printf("machine %zu ran %zu of %u frames\n", m, seen[m].size(), count), false;
            for (uint32_t i = 0; i < count; ++i)
                for (int p = 0; p < 4; ++p)
                {
                    const uint32_t f = from + i;
                    const uint16_t want = !(players & (1u << p)) ? uint16_t{0xFFFF}
                                          : i < machines[m]->inputs().delay() ? uint16_t{0}
                                                                              : static_cast<uint16_t>((f * (p + 3)) & 0xFFFF);
                    if (seen[m][i][static_cast<size_t>(p)] != want)
                        return std::printf("machine %zu frame %u player %d: %04x, not %04x\n", m, f, p,
                                           seen[m][i][static_cast<size_t>(p)], want),
                               false;
                }
        }
        return true;
    }

    void group(int players, unsigned loss, unsigned reorder, const char *label)
    {
        Group g;
        const std::vector<uint8_t> state(30000, 9);
        check(g.start(players, loss, reorder, 200, state), label);
        std::vector<Session *> all{&g.host};
        for (int i = 0; i < players - 1; ++i)
            all.push_back(&g.guests[static_cast<size_t>(i)]);
        uint8_t mask = 0;
        for (Session *s : all)
            mask = static_cast<uint8_t>(mask | (1u << s->localSlot()));
        check(mask == ((1u << players) - 1) && g.host.players() == mask, "the players take slots 1 to n");
        check(playTogether(all, 200, 300), "every machine saw every player's exact inputs (relayed by the host)");
        if (players < 3)
            return;
        // The last guest leaves: the others are still there. What it sent still plays (frames up to 502, its delay ahead);
        // at the first frame it lacks the host wants a new epoch without it.
        Session &last = g.guests[static_cast<size_t>(players - 2)];
        const uint8_t gone = last.localSlot();
        last.stop("left");
        // (Over a lossy link both Byes may be lost: the host then finds out at its 10 s timeout.)
        check(until([&] { return g.host.status().peers.size() == static_cast<size_t>(players - 2); }, 15000), "the host drops the guest who left");
        Wait w = Wait::Ready;
        uint32_t stoppedAt = 0;
        for (uint32_t f = 500; f < 520 && w == Wait::Ready; ++f)
        {
            libs::PadInputState s;
            g.host.publishLocal(f + g.host.inputs().delay(), s);
            const auto began = std::chrono::steady_clock::now();
            w = g.host.waitFrame(f, [&] { return std::chrono::steady_clock::now() - began > std::chrono::seconds(3); });
            stoppedAt = f;
        }
        check(w == Wait::Interrupted && g.host.needsState() && stoppedAt == 500 + g.host.inputs().delay(),
              "its inputs play to their end, then the host asks for a new epoch");
        check(!g.host.ended(), "and the session goes on");
        std::vector<int> rest;
        for (int i = 0; i < players - 2; ++i)
            rest.push_back(i);
        check(g.give(600, state, rest), "the others take the new state");
        check(g.host.players() == (mask & ~(1u << gone)), "the new epoch is without the player who left");
        all.pop_back();
        check(playTogether(all, 600, 120), "and they play on together");
    }

    void groupJoinsAndRefusals()
    {
        // Two players only (the default): a third is refused with the old reason.
        {
            Pair p;
            check(p.start(0, 0, 0, std::vector<uint8_t>(500, 1)), "a pair");
            Session third;
            std::string error;
            check(third.start(guestConfig(p.host.status().port), error), "a third starts");
            check(until([&] { return third.ended(); }, 5000) && third.status().text.find("two players") != std::string::npos,
                  "a third player is refused by a two-player session");
        }
        // Four at most.
        Group g;
        const std::vector<uint8_t> state(20000, 4);
        check(g.start(4, 0, 0, 100, state), "four players");
        Session fifth;
        std::string error;
        check(fifth.start(guestConfig(g.host.status().port), error), "a fifth starts");
        check(until([&] { return fifth.ended(); }, 5000) && fifth.status().text.find("full") != std::string::npos,
              "a fifth player is refused");
        // A guest who leaves while the state is on its way: the host is told to give it again (Restart).
        Group h;
        check(h.start(3, 0, 0, 100, state), "three players");
        check(h.host.offerState(std::vector<uint8_t>(400000, 5), 300), "a second state");
        h.guests[1].stop("left");
        std::string why;
        Session::Delivery d = Session::Delivery::Pending;
        for (int i = 0; i < 100 && (d = h.host.delivery(why, 50)) == Session::Delivery::Pending; ++i)
        {
        }
        check(d == Session::Delivery::Restart, "a guest leaving during a transfer restarts it");
        check(h.give(301, state, {0}), "and the one left takes the new state");
        check(h.host.players() == 0x3 && playTogether({&h.host, &h.guests[0]}, 301, 60), "two play on");
    }

    // A guest that has the whole state but has not loaded it yet (it waits for a safe moment) when another player joins: the
    // same state is offered again, and it can still take it.
    void joinWhileAStateWaits()
    {
        const std::vector<uint8_t> state(20000, 8);
        Session host;
        std::array<Session, 2> guests;
        std::string error;
        SessionConfig hc = hostConfig();
        hc.maxPlayers = 4;
        check(host.start(hc, error) && guests[0].start(guestConfig(host.status().port), error), "late join: started");
        check(until([&] { return host.needsState() && guests[0].status().state == SessionState::Accepted; }, 5000), "late join: one guest");
        std::vector<uint8_t> got;
        uint32_t at = 0;
        const auto take = [&](Session &g) {
            bool failed = false;
            got.clear();
            for (int i = 0; i < 60 && !g.takeState(got, at, 50, failed) && !failed; ++i)
            {
            }
            return got == state;
        };
        check(host.offerState(state, 70) && take(guests[0]), "late join: the first guest has the state");
        check(guests[1].start(guestConfig(host.status().port), error), "late join: a second guest");
        std::string why;
        Session::Delivery d = Session::Delivery::Pending;
        for (int i = 0; i < 100 && (d = host.delivery(why, 50)) == Session::Delivery::Pending; ++i)
        {
        }
        check(d == Session::Delivery::Restart && host.offerState(state, 70), "late join: the state is offered again");
        check(take(guests[1]), "late join: the second guest has it"); // (the new offer reached the first one too by then)
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        check(take(guests[0]), "late join: the first guest still has it");
        for (Session &g : guests)
        {
            g.stateLoaded(true, "");
            g.beginEpoch(70);
        }
        for (int i = 0; i < 100 && (d = host.delivery(why, 50)) == Session::Delivery::Pending; ++i)
        {
        }
        check(d == Session::Delivery::Done, "late join: delivered to both");
    }

    // A host that is not ours: it gives slots that do not exist, then a state whose bytes are not its checksum's.
    void badHost()
    {
        UdpSocket host;
        std::string error;
        check(host.open(0, true, error), "bad host: a socket");
        Session guest;
        check(guest.start(guestConfig(host.port()), error), "bad host: the guest starts");
        Endpoint from;
        std::array<uint8_t, 2048> buffer{};
        // The next datagram of `type` (nothing decoded past its header), within 3 s.
        const auto next = [&](Type type, Header &h, Reader &r) {
            const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(3);
            while (std::chrono::steady_clock::now() < end)
            {
                const int n = host.receive(from, buffer.data(), buffer.size(), 50);
                if (n > 0 && decodeHeader(buffer.data(), static_cast<size_t>(n), h, r) && h.type == type)
                    return true;
            }
            return false;
        };
        const auto send = [&](const std::vector<uint8_t> &d) { host.send(from, d.data(), d.size()); };
        Header h;
        Reader r(nullptr, 0);
        check(next(Type::Hello, h, r), "bad host: the guest asks");
        const Header accept{Type::Accept, 77, 0};
        AcceptBody a;
        a.build = build();
        a.delay = 3;
        a.hashInterval = 8;
        a.peers = 2;
        for (const auto &[hostSlot, guestSlot] : {std::pair<int, int>{0, 32}, {200, 1}, {1, 1}})
        {
            a.hostSlot = static_cast<uint8_t>(hostSlot), a.guestSlot = static_cast<uint8_t>(guestSlot);
            send(encode(accept, a));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        check(guest.status().state == SessionState::Connecting, "slots that do not exist are not taken");
        a.hostSlot = 0, a.guestSlot = 1;
        send(encode(accept, a));
        check(until([&] { return guest.status().state == SessionState::Accepted; }, 3000), "good ones are");

        const std::vector<uint8_t> raw(100, 3);
        StateSender sender;
        sender.begin(lz::compress(raw.data(), raw.size()), raw.size(), 40);
        sender.setPlayers(0x3);
        check(sender.offer().chunks == 1, "bad host: a state of one chunk");
        send(encode(Header{Type::StateOffer, 77, 1}, sender.offer()));
        size_t size = 0;
        const uint8_t *chunk = sender.chunk(0, size);
        std::vector<uint8_t> bad(chunk, chunk + size);
        bad[0] ^= 1;
        bool failed = false;
        std::vector<uint8_t> got;
        uint32_t at = 0;
        for (int attempt = 1; attempt <= StateReceiver::kMaxRestarts + 1; ++attempt)
        {
            send(encodeChunk(Header{Type::StateChunk, 77, 1}, 0, bad.data(), bad.size()));
            if (attempt > StateReceiver::kMaxRestarts)
                break;
            AckBody ack;
            check(until([&] { return next(Type::StateAck, h, r) && decode(r, ack) && ack.attempt == attempt; }, 3000) && ack.base == 0,
                  "a corrupt state is asked for again");
        }
        for (int i = 0; i < 40 && !failed; ++i)
            if (guest.takeState(got, at, 50, failed))
                break;
        check(failed, "and given up when it never comes right");
    }

    // A machine may wait for its safe moment (a movie, a long load) far longer than the time a silent peer is given up
    // after: nobody drops anybody meanwhile.
    void longWaits()
    {
        const uint32_t timeout = 600;
        const auto wait = [&] { std::this_thread::sleep_for(std::chrono::milliseconds(3 * timeout)); };
        const std::vector<uint8_t> state(20000, 6);
        Session host;
        std::array<Session, 2> guests;
        std::string error;
        SessionConfig hc = hostConfig();
        hc.maxPlayers = 4;
        hc.timeoutMs = timeout;
        check(host.start(hc, error), "waits: the host starts");
        for (Session &g : guests)
        {
            SessionConfig gc = guestConfig(host.status().port);
            gc.timeoutMs = timeout;
            check(g.start(gc, error) && until([&] { return g.status().state == SessionState::Accepted; }, 5000), "waits: a guest is in");
        }
        const auto allIn = [&] { return !host.ended() && host.status().peers.size() == 2 && !guests[0].ended() && !guests[1].ended(); };
        wait();
        check(allIn(), "the host may take long to give its state");
        check(host.offerState(state, 100), "waits: the state is offered");
        const auto take = [&](Session &g)
        {
            std::vector<uint8_t> got;
            uint32_t at = 0;
            bool failed = false;
            for (int i = 0; i < 100 && !g.takeState(got, at, 50, failed) && !failed && !g.ended(); ++i)
            {
            }
            return got == state && at == 100;
        };
        check(take(guests[0]) && take(guests[1]), "waits: the state is there");
        wait();
        check(allIn(), "the guests may take long to load it");
        guests[0].stateLoaded(true, "");
        guests[0].beginEpoch(100);
        wait();
        check(allIn(), "a guest that loaded it waits for one that did not");
        guests[1].stateLoaded(true, "");
        guests[1].beginEpoch(100);
        std::string why;
        Session::Delivery d = Session::Delivery::Pending;
        for (int i = 0; i < 100 && (d = host.delivery(why, 50)) == Session::Delivery::Pending; ++i)
        {
        }
        check(d == Session::Delivery::Done, "waits: delivered");
        if (d != Session::Delivery::Done || !allIn())
            return;
        host.beginEpoch(100);
        check(playTogether({&host, &guests[0], &guests[1]}, 100, 60), "and all three play");
    }

    void handshake()
    {
        {
            Session host, guest;
            std::string error;
            check(host.start(hostConfig(), error), "the host starts");
            SessionConfig gc = guestConfig(host.status().port);
            gc.build = build("OTHER");
            check(guest.start(gc, error), "the guest starts");
            check(until([&] { return guest.ended(); }, 5000), "a guest of another game is refused");
            const SessionStatus s = guest.status();
            check(s.text.find("OTHER") != std::string::npos || s.text.find("TEST") != std::string::npos, "the refusal names the games");
            check(!host.ended(), "and the host keeps waiting");
        }
        {
            Session guest;
            std::string error;
            SessionConfig gc = guestConfig(1); // nobody there
            gc.timeoutMs = 1000;
            check(guest.start(gc, error), "a guest of nobody starts");
            guest.stop("test");
            check(guest.ended(), "and stops at once");
        }
        {
            Session s;
            std::string error;
            SessionConfig gc = guestConfig(0);
            gc.remote = "not an address at all :";
            check(!s.start(gc, error) && !error.empty(), "a bad address is refused with a reason");
        }
        {
            // A port in use.
            Session a, b;
            std::string error;
            check(a.start(hostConfig(), error), "a host");
            SessionConfig hc = hostConfig();
            hc.port = a.status().port;
            check(!b.start(hc, error) && !error.empty(), "a second host on the same port is refused with a reason");
        }
    }

    void inputsOverLoss(unsigned loss, unsigned reorder, const char *label)
    {
        Pair p;
        std::vector<uint8_t> state(50000, 7);
        check(p.start(loss, reorder, 500, state), label);
        const uint32_t frames = 400;
        std::vector<uint16_t> seenByHost, seenByGuest;
        const auto play = [&](Session &me, uint8_t mySlot, uint8_t peerSlot, std::vector<uint16_t> &seen)
        {
            const uint32_t d = me.inputs().delay();
            for (uint32_t f = 500; f < 500 + d; ++f)
                ; // the delayed frames are neutral
            uint32_t next = 500 + d;
            for (uint32_t f = 500; f < 500 + frames; ++f)
            {
                while (next <= f + d)
                {
                    libs::PadInputState s;
                    s.connected = true;
                    s.buttons = static_cast<uint16_t>((next * (mySlot + 3)) & 0xFFFF);
                    me.publishLocal(next, s);
                    ++next;
                }
                if (me.waitFrame(f, nullptr) != Wait::Ready)
                    return;
                seen.push_back(me.inputs().get(peerSlot, f).buttons);
            }
            me.flush(3000);
        };
        std::thread t([&] { play(p.guest, p.guest.localSlot(), p.guest.remoteSlot(), seenByGuest); });
        play(p.host, p.host.localSlot(), p.host.remoteSlot(), seenByHost);
        t.join();
        check(seenByHost.size() == frames && seenByGuest.size() == frames, "every frame ran");
        bool hostOk = seenByHost.size() == frames, guestOk = seenByGuest.size() == frames;
        for (uint32_t i = 3; i < frames && hostOk && guestOk; ++i)
        {
            const uint32_t f = 500 + i;
            hostOk = seenByHost[i] == static_cast<uint16_t>((f * (p.guest.localSlot() + 3)) & 0xFFFF);
            guestOk = seenByGuest[i] == static_cast<uint16_t>((f * (p.host.localSlot() + 3)) & 0xFFFF);
        }
        check(hostOk, "the host saw the guest's exact inputs, frame by frame");
        check(guestOk, "the guest saw the host's exact inputs, frame by frame");
        const SessionStatus hs = p.host.status();
        check(!hs.ended && hs.received > 0, "the session stayed up");
    }

    void stall()
    {
        Pair p;
        check(p.start(0, 0, 0, std::vector<uint8_t>(1000, 1)), "pair for the stall");
        // The guest publishes nothing: the host's game waits at frame 3, the first frame it needs the guest's input for.
        std::atomic<bool> released{false};
        std::atomic<int> result{-1};
        std::thread t(
            [&]
            {
                for (uint32_t f = 3; f < 4; ++f)
                    p.host.publishLocal(f, libs::PadInputState{});
                result = static_cast<int>(p.host.waitFrame(3, nullptr));
                released = true;
            });
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        check(!released.load(), "the game stalls while the other player's input is missing");
        libs::PadInputState s;
        s.connected = true;
        p.guest.publishLocal(3, s);
        check(until([&] { return released.load(); }, 3000) && result == static_cast<int>(Wait::Ready), "and goes on when it arrives");
        t.join();
        check(p.host.status().stalls >= 1, "the stall is counted");
        // abort() leaves a wait that would never end.
        std::atomic<bool> stop{false};
        std::thread u([&] { stop = false; });
        u.join();
        std::atomic<int> r2{-1};
        std::thread w([&] { r2 = static_cast<int>(p.host.waitFrame(50, [&] { return stop.load(); })); });
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
        stop = true;
        w.join();
        check(r2 == static_cast<int>(Wait::Aborted), "the wait can be aborted");
        // The peer leaving ends the wait.
        std::atomic<int> r3{-1};
        std::thread v([&] { r3 = static_cast<int>(p.host.waitFrame(60, nullptr)); });
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        p.guest.stop("closed");
        v.join();
        check(r3 == static_cast<int>(Wait::Ended), "the peer leaving ends the wait");
        check(until([&] { return p.host.ended(); }, 3000), "the host sees the Bye");
    }

    void hashes()
    {
        Pair p;
        check(p.start(0, 0, 0, std::vector<uint8_t>(1000, 1)), "pair for the hashes");
        // Feed both sides frames so inputs flow, and submit hashes: equal ones match, a differing one is a desync.
        const auto pump = [&](Session &me, uint32_t upTo)
        {
            for (uint32_t f = 3; f <= upTo; ++f)
                me.publishLocal(f, libs::PadInputState{});
        };
        pump(p.host, 40);
        pump(p.guest, 40);
        p.host.submitHash({8, 0x1111, 0x2222});
        p.guest.submitHash({8, 0x1111, 0x2222});
        const bool matched = until([&] { return p.host.status().lastMatchedFrame == 8 && p.guest.status().lastMatchedFrame == 8; }, 3000);
        if (!matched)
            std::printf("  epochs %u/%u, host rx %llu bad %llu, guest rx %llu bad %llu\n", p.host.status().epoch, p.guest.status().epoch,
                        (unsigned long long)p.host.status().received, (unsigned long long)p.host.status().badPackets,
                        (unsigned long long)p.guest.status().received, (unsigned long long)p.guest.status().badPackets);
        if (!matched)
            std::printf("  host matched %u desynced %d state %s, guest matched %u desynced %d state %s\n", p.host.status().lastMatchedFrame,
                        p.host.status().desynced, name(p.host.status().state), p.guest.status().lastMatchedFrame,
                        p.guest.status().desynced, name(p.guest.status().state));
        check(matched, "equal hashes match on both sides");
        p.host.submitHash({16, 0x1111, 0x2222});
        p.guest.submitHash({16, 0x9999, 0x2222});
        check(until([&] { return p.host.status().desynced && p.guest.status().desynced; }, 3000), "a differing hash is a desync on both");
        Desync d;
        check(p.host.takeDesync(d) && d.frame == 16 && d.ram && !d.sections, "the report names the frame and what differs");
        check(until([&] { return p.host.needsState(); }, 3000), "the guest's Resync makes the host owe a state");
        check(p.host.status().desyncs == 1, "counted once");
    }

    void bigState()
    {
        Pair p;
        std::mt19937 rng(21);
        std::vector<uint8_t> state(4 << 20);
        for (size_t i = 0; i < state.size(); ++i)
            state[i] = (i % 97 == 0) ? static_cast<uint8_t>(rng()) : static_cast<uint8_t>(i >> 12);
        check(p.start(15, 10, 1234, state), "a 4 MB state is delivered under loss and reordering");
        check(p.host.status().state == SessionState::Running && p.guest.status().state == SessionState::Running, "both running after it");
    }

    // An offer stamps the peers' clocks from the game thread, while the network thread may wait for the lock with an older
    // now: the silence check must not read that as ~585 million years without a packet (it ended DC's sessions at once).
    // Offers back to back keep the lock busy, so the network thread often holds a now older than the latest stamp.
    void offerRace()
    {
        Pair p;
        check(p.start(0, 0, 50, std::vector<uint8_t>(1000, 1)), "a session to offer states in");
        const std::vector<uint8_t> state(4096, 7);
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
        int offers = 0;
        bool ended = false;
        while (!ended && std::chrono::steady_clock::now() < until)
        {
            p.host.offerState(state, 100 + static_cast<uint32_t>(offers++));
            ended = p.host.status().state == SessionState::Ended;
        }
        if (ended)
            std::printf("  ended at offer %d: %s\n", offers, p.host.status().text.c_str());
        check(!ended, "the host lives through state offers back to back");
    }

    // ---- NetInput ----

    void netInput()
    {
        struct Local final : libs::PadInput
        {
            void read(uint32_t, int player, libs::PadInputState &out) override
            {
                out = {};
                out.connected = player == 0;
                out.buttons = libs::kPadCircle;
                last = player;
            }
            void rumble(int player, bool, uint8_t) override { rumbled = player; }
            int last = -1, rumbled = -1;
        } local;
        InputQueue q;
        q.reset(10, 2, 0b101); // players 0 and 2
        NetInput n(q);
        n.setLocal(&local, 0);
        n.setSlots(0, 2);
        const libs::PadInputState mine = n.sampleLocal(12);
        check(mine.connected && mine.buttons == libs::kPadCircle && local.last == 0, "the local pad is read from the real source");
        q.put(0, 12, toWire(mine));
        libs::PadInputState t = {};
        t.connected = true;
        t.buttons = libs::kPadCross;
        q.put(2, 12, toWire(t));
        libs::PadInputState got;
        n.read(12, 0, got);
        check(got.connected && got.buttons == libs::kPadCircle, "player 1 reads the local queue entry");
        n.read(12, 2, got);
        check(got.connected && got.buttons == libs::kPadCross, "the remote player's pad is connected and reads its input");
        n.read(12, 1, got);
        check(!got.connected && got.buttons == 0, "another slot has no controller");
        n.rumble(2, true, 9);
        check(local.rumbled == -1, "the remote player's motors are not ours");
        n.rumble(0, true, 9);
        check(local.rumbled == 0, "ours are");
        // A pad that is the first of the port is there even when the game never polled it: slot 2 reads without a port open.
        libs::PadState pads;
        pads.input = &n;
        const libs::PadInputState peeked = pads.peek(2, 12);
        check(peeked.buttons == libs::kPadCross, "PadState::peek gives a player's input without the game polling it");
    }
}

namespace
{
    // Invite codes: what the join field takes for a code; without the bridge beside this test, unavailable with a reason;
    // with it, a host gets a code (against a mailbox that is not there: no public server is reached).
    void invites()
    {
        check(Invite::looksLikeCode("4817263-guitarist-revenge") && Invite::looksLikeCode("7-a-b"), "codes are codes");
        check(!Invite::looksLikeCode("203.0.113.5:7777") && !Invite::looksLikeCode("host.example:7777") &&
                  !Invite::looksLikeCode("") && !Invite::looksLikeCode("4817263") && !Invite::looksLikeCode("-word"),
              "addresses are not codes");
        std::string why;
        if (!Invite::available(why))
        {
            check(why.find("wyrmyon_link_udp") != std::string::npos, "an unavailable bridge names its library");
            std::string error;
            check(!Invite::host("game", 7777, error) && error == why, "no host without the bridge");
            check(!Invite::join("game", "1-a-b", error) && error == why, "no join without the bridge");
            return;
        }
#if defined(_WIN32)
        _putenv_s("WYRMYON_RELAY_URL", "ws://127.0.0.1:9/v1");
        _putenv_s("WYRMYON_IROH_RELAYS", "disabled");
#else
        setenv("WYRMYON_RELAY_URL", "ws://127.0.0.1:9/v1", 1);
        setenv("WYRMYON_IROH_RELAYS", "disabled", 1);
#endif
        std::string error;
        auto host = Invite::host("game", 7777, error);
        check(host && Invite::looksLikeCode(host->code()), "a host gets a code");
        check(host && host->port() == 0 && host->status().phase != InviteStatus::Linked, "a host has no guest yet");
        check(!Invite::join("game", "not a code", error) && !error.empty(), "a join refuses what is not a code");
        auto guest = Invite::join("game", "1234567-some-words", error);
        check(guest != nullptr, "a join with a code starts");
        for (int i = 0; guest && i < 200 && guest->status().phase != InviteStatus::Ended; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        check(guest && guest->status().phase == InviteStatus::Ended && !guest->status().text.empty(),
              "a join with no mailbox ends, saying why");
    }
}

int main()
{
    try
    {
        wire();
        compressor();
        inputQueue();
        transfer();
        handshake();
        longWaits();
        inputsOverLoss(0, 0, "a clean link");
        inputsOverLoss(25, 15, "a link losing 25% and reordering 15%");
        group(3, 0, 0, "three players on a clean link");
        group(4, 0, 0, "four players on a clean link");
        group(4, 20, 10, "four players losing 20% and reordering 10%");
        groupJoinsAndRefusals();
        joinWhileAStateWaits();
        badHost();
        stall();
        hashes();
        bigState();
        offerRace();
        netInput();
        invites();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL: exception %s\n", e.what());
        return 1;
    }
    if (failures)
        std::printf("%d failures\n", failures);
    else
        std::printf("net tests: all passed\n");
    return failures ? 1 : 0;
}

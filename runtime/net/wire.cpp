// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/net/wire.h"

#include <algorithm>

namespace bozo::net
{
    void Writer::str(const std::string &s)
    {
        const size_t n = std::min<size_t>(s.size(), 255);
        u8(static_cast<uint8_t>(n));
        bytes(s.data(), n);
    }

    std::string Reader::str()
    {
        const size_t n = u8();
        const uint8_t *p = bytes(n);
        return p ? std::string(reinterpret_cast<const char *>(p), n) : std::string();
    }

    // ---- pads ----

    PadWire toWire(const libs::PadInputState &s)
    {
        PadWire w;
        w.connected = s.connected;
        w.buttons = s.buttons;
        w.lx = s.lx, w.ly = s.ly, w.rx = s.rx, w.ry = s.ry;
        // The pressures a pad with only buttons reports: full for each pressed button, in kPadPressureOrder.
        bool derived = true;
        for (int i = 0; i < 12; ++i)
            if (s.pressure[static_cast<size_t>(i)] != ((s.buttons & libs::kPadPressureOrder[i]) ? 0xFF : 0x00))
                derived = false;
        w.custom = !derived;
        if (w.custom)
            w.pressure = s.pressure;
        return w;
    }

    libs::PadInputState fromWire(const PadWire &w)
    {
        libs::PadInputState s;
        s.connected = w.connected;
        s.buttons = w.buttons;
        s.lx = w.lx, s.ly = w.ly, s.rx = w.rx, s.ry = w.ry;
        for (int i = 0; i < 12; ++i)
            s.pressure[static_cast<size_t>(i)] = w.custom ? w.pressure[static_cast<size_t>(i)]
                                                          : ((w.buttons & libs::kPadPressureOrder[i]) ? 0xFF : 0x00);
        return s;
    }

    PadWire neutralWire()
    {
        PadWire w;
        w.connected = true;
        return w;
    }

    void put(Writer &w, const PadWire &p)
    {
        w.u8(static_cast<uint8_t>((p.connected ? 1 : 0) | (p.custom ? 2 : 0)));
        w.u16(p.buttons);
        w.u8(p.lx), w.u8(p.ly), w.u8(p.rx), w.u8(p.ry);
        if (p.custom)
            w.bytes(p.pressure.data(), 12);
    }

    bool get(Reader &r, PadWire &p)
    {
        const uint8_t flags = r.u8();
        p.connected = (flags & 1) != 0;
        p.custom = (flags & 2) != 0;
        p.buttons = r.u16();
        p.lx = r.u8(), p.ly = r.u8(), p.rx = r.u8(), p.ry = r.u8();
        p.pressure = {};
        if (p.custom)
        {
            const uint8_t *q = r.bytes(12);
            if (q)
                std::copy(q, q + 12, p.pressure.begin());
        }
        return r.ok();
    }

    // ---- the build ----

    bool BuildId::operator==(const BuildId &o) const
    {
        return game == o.game && engine == o.engine && port == o.port && platform == o.platform && hash == o.hash &&
               cap == o.cap && protocol == o.protocol;
    }

    // Called as host.compatible(guest, why): the texts name them in that order.
    bool BuildId::compatible(const BuildId &o, std::string &why) const
    {
        const auto pair = [](const std::string &a, const std::string &b) { return " (host " + a + ", guest " + b + ")"; };
        if (protocol != o.protocol)
            why = "the netplay protocol differs" + pair(std::to_string(protocol), std::to_string(o.protocol));
        else if (game != o.game)
            why = "not the same game" + pair(game, o.game);
        else if (engine != o.engine)
            why = "different BozoEngine versions" + pair(engine, o.engine);
        else if (platform != o.platform)
            why = "different platforms" + pair(platform, o.platform) + ": version 1 plays only the same one";
        else if (port != o.port)
            why = "different port versions" + pair(port, o.port);
        else if (hash != o.hash)
            why = "different builds of the game (the executables differ)";
        else if (cap != o.cap)
            why = "different frame rates" + pair(std::to_string(cap), std::to_string(o.cap));
        else
            return true;
        return false;
    }

    void put(Writer &w, const BuildId &b)
    {
        w.u8(b.protocol);
        w.str(b.game), w.str(b.engine), w.str(b.port), w.str(b.platform);
        w.u64(b.hash);
        w.u32(b.cap);
    }

    bool get(Reader &r, BuildId &b)
    {
        b.protocol = r.u8();
        b.game = r.str(), b.engine = r.str(), b.port = r.str(), b.platform = r.str();
        b.hash = r.u64();
        b.cap = r.u32();
        return r.ok();
    }

    // ---- packets ----

    namespace
    {
        Writer start(const Header &h)
        {
            Writer w;
            w.u16(kMagic);
            w.u8(kProtocol);
            w.u8(static_cast<uint8_t>(h.type));
            w.u32(h.session);
            w.u16(h.epoch);
            return w;
        }
    }

    bool decodeHeader(const uint8_t *p, size_t n, Header &h, Reader &body)
    {
        if (n < kHeaderBytes || n > 65535)
            return false;
        Reader r(p, n);
        if (r.u16() != kMagic || r.u8() != kProtocol)
            return false;
        const uint8_t type = r.u8();
        if (type < static_cast<uint8_t>(Type::Hello) || type > static_cast<uint8_t>(Type::Bye))
            return false;
        h.type = static_cast<Type>(type);
        h.session = r.u32();
        h.epoch = r.u16();
        body = Reader(p + kHeaderBytes, n - kHeaderBytes);
        return true;
    }

    std::vector<uint8_t> encode(const Header &h, const HelloBody &b)
    {
        Writer w = start(h);
        put(w, b.build);
        w.u8(b.wantedSlot);
        w.str(b.name);
        return std::move(w.buf);
    }
    bool decode(Reader &r, HelloBody &b)
    {
        get(r, b.build);
        b.wantedSlot = r.u8();
        b.name = r.str();
        return r.ok();
    }

    std::vector<uint8_t> encode(const Header &h, const AcceptBody &b)
    {
        Writer w = start(h);
        put(w, b.build);
        w.u8(b.hostSlot), w.u8(b.guestSlot), w.u8(b.delay), w.u16(b.hashInterval), w.u8(b.peers);
        return std::move(w.buf);
    }
    bool decode(Reader &r, AcceptBody &b)
    {
        get(r, b.build);
        b.hostSlot = r.u8(), b.guestSlot = r.u8(), b.delay = r.u8(), b.hashInterval = r.u16(), b.peers = r.u8();
        return r.ok();
    }

    std::vector<uint8_t> encode(const Header &h, const RefuseBody &b)
    {
        Writer w = start(h);
        put(w, b.build);
        w.str(b.reason);
        return std::move(w.buf);
    }
    bool decode(Reader &r, RefuseBody &b)
    {
        get(r, b.build);
        b.reason = r.str();
        return r.ok();
    }

    std::vector<uint8_t> encode(const Header &h, const InputBody &b)
    {
        Writer w = start(h);
        w.u32(b.link.sentMs), w.u32(b.link.echoMs), w.u16(b.link.echoAgeMs);
        w.u32(b.ack), w.u32(b.hashAck), w.u32(b.first);
        // Frames as many as fit (the receiver acks what it got and the next packet goes on from there), the hashes after.
        const size_t hashBytes = 1 + std::min<size_t>(b.hashes.size(), 4) * 20;
        const size_t count = std::min<size_t>(b.frames.size(), kMaxInputFrames);
        const size_t countAt = w.buf.size();
        w.u8(0);
        size_t written = 0;
        for (; written < count; ++written)
        {
            Writer one;
            put(one, b.frames[written]);
            if (w.buf.size() + one.buf.size() + hashBytes > kMaxDatagram)
                break;
            w.bytes(one.buf.data(), one.buf.size());
        }
        w.buf[countAt] = static_cast<uint8_t>(written);
        const size_t hashes = std::min<size_t>(b.hashes.size(), 4);
        w.u8(static_cast<uint8_t>(hashes));
        for (size_t i = 0; i < hashes; ++i)
            w.u32(b.hashes[i].frame), w.u64(b.hashes[i].ram), w.u64(b.hashes[i].sections);
        return std::move(w.buf);
    }
    bool decode(Reader &r, InputBody &b)
    {
        b.link.sentMs = r.u32(), b.link.echoMs = r.u32(), b.link.echoAgeMs = r.u16();
        b.ack = r.u32(), b.hashAck = r.u32(), b.first = r.u32();
        const size_t count = r.u8();
        if (count > kMaxInputFrames)
            return false;
        b.frames.clear();
        for (size_t i = 0; i < count; ++i)
        {
            PadWire p;
            if (!get(r, p))
                return false;
            b.frames.push_back(p);
        }
        const size_t hashes = r.u8();
        if (hashes > 4)
            return false;
        b.hashes.clear();
        for (size_t i = 0; i < hashes; ++i)
        {
            HashRecord h;
            h.frame = r.u32(), h.ram = r.u64(), h.sections = r.u64();
            b.hashes.push_back(h);
        }
        return r.ok();
    }

    std::vector<uint8_t> encode(const Header &h, const OfferBody &b)
    {
        Writer w = start(h);
        w.u64(b.rawBytes), w.u32(b.packedBytes), w.u32(b.chunks), w.u32(b.chunkBytes), w.u64(b.checksum), w.u32(b.frame);
        return std::move(w.buf);
    }
    bool decode(Reader &r, OfferBody &b)
    {
        b.rawBytes = r.u64(), b.packedBytes = r.u32(), b.chunks = r.u32(), b.chunkBytes = r.u32(), b.checksum = r.u64(),
        b.frame = r.u32();
        return r.ok();
    }

    std::vector<uint8_t> encodeChunk(const Header &h, uint32_t index, const uint8_t *data, size_t size)
    {
        Writer w = start(h);
        w.u32(index);
        w.u16(static_cast<uint16_t>(size));
        w.bytes(data, size);
        return std::move(w.buf);
    }
    bool decode(Reader &r, ChunkBody &b)
    {
        b.index = r.u32();
        b.size = r.u16();
        b.data = r.bytes(b.size);
        return r.ok() && b.size <= kMaxDatagram;
    }

    std::vector<uint8_t> encode(const Header &h, const AckBody &b)
    {
        Writer w = start(h);
        w.u32(b.base), w.u64(b.mask), w.u8(b.done ? 1 : 0);
        return std::move(w.buf);
    }
    bool decode(Reader &r, AckBody &b)
    {
        b.base = r.u32(), b.mask = r.u64(), b.done = r.u8() != 0;
        return r.ok();
    }

    std::vector<uint8_t> encodeText(const Header &h, const std::string &text)
    {
        Writer w = start(h);
        w.str(text);
        return std::move(w.buf);
    }
    bool decodeText(Reader &r, std::string &text)
    {
        text = r.str();
        return r.ok();
    }
}

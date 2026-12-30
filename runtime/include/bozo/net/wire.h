// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Netplay's packets (docs/netplay.md, "The wire"): small UDP datagrams, little-endian, a 10 byte header then a body by
// type. Encoding and decoding only, no sockets, so the format is tested alone. A decoder never reads past the datagram
// and never trusts a count: a bad packet is dropped (decode returns false).
#pragma once

#include "bozo/libs/pad.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace bozo::net
{
    constexpr uint16_t kMagic = 0xB07E;
    constexpr uint8_t kProtocol = 3; // 2: up to four players, the host relays every player's inputs; 3: players' names
    constexpr size_t kNameBytes = 24; // a player's name: at most this many bytes of UTF-8 (longer ones are cut)
    // A name as it goes on the wire: control characters dropped, cut to kNameBytes at a character's start.
    std::string cleanName(const std::string &name);
    constexpr size_t kMaxDatagram = 1200; // below every path MTU worth supporting (IPv6's minimum is 1280)
    constexpr size_t kHeaderBytes = 10;
    constexpr uint32_t kMaxInputFrames = 64; // frames one INPUT packet carries at most

    enum class Type : uint8_t
    {
        Hello = 1,      // guest -> host: who I am (the build) and what I want
        Accept,         // host -> guest: you are in (the build, slots, delay)
        Refuse,         // host -> guest: you are not, and why
        Input,          // both: pad inputs by frame, what I have received, the state hashes (also the keepalive)
        StateOffer,     // host -> guest: a save state follows (size, chunks, checksum)
        StateChunk,     // host -> guest: one piece of it
        StateAck,       // guest -> host: which pieces I have; done when all of them
        StateFail,      // guest -> host: the state did not load
        Resync,         // guest -> host: send me your state again (a desync, a failed load)
        Bye,            // both: the session ends
        Alive,          // both: still here (a machine waiting for its safe moment has nothing else to say); an empty text
    };

    struct Header
    {
        Type type = Type::Input;
        uint32_t session = 0; // the host's random session number (0 in a Hello)
        uint16_t epoch = 0;   // counts the state transfers: packets of an older epoch are stale
    };

    class Writer
    {
    public:
        void u8(uint8_t v) { buf.push_back(v); }
        void u16(uint16_t v) { u8(static_cast<uint8_t>(v)), u8(static_cast<uint8_t>(v >> 8)); }
        void u32(uint32_t v) { u16(static_cast<uint16_t>(v)), u16(static_cast<uint16_t>(v >> 16)); }
        void u64(uint64_t v) { u32(static_cast<uint32_t>(v)), u32(static_cast<uint32_t>(v >> 32)); }
        void bytes(const void *p, size_t n)
        {
            const auto *b = static_cast<const uint8_t *>(p);
            buf.insert(buf.end(), b, b + n);
        }
        void str(const std::string &s); // a byte of length (at most 255) then the bytes
        std::vector<uint8_t> buf;
    };

    class Reader
    {
    public:
        Reader(const uint8_t *p, size_t n) : p_(p), n_(n) {}
        uint8_t u8() { return need(1) ? p_[pos_++] : uint8_t{0}; }
        uint16_t u16() { const uint16_t a = u8(); return static_cast<uint16_t>(a | (u8() << 8)); }
        uint32_t u32() { const uint32_t a = u16(); return a | (static_cast<uint32_t>(u16()) << 16); }
        uint64_t u64() { const uint64_t a = u32(); return a | (static_cast<uint64_t>(u32()) << 32); }
        std::string str();
        // The next n bytes (null when fewer are left, which also fails the reader).
        const uint8_t *bytes(size_t n)
        {
            if (!need(n))
                return nullptr;
            const uint8_t *r = p_ + pos_;
            pos_ += n;
            return r;
        }
        size_t left() const { return ok_ ? n_ - pos_ : 0; }
        bool ok() const { return ok_; }

    private:
        bool need(size_t n)
        {
            if (!ok_ || n_ - pos_ < n)
                ok_ = false;
            return ok_;
        }
        const uint8_t *p_;
        size_t n_, pos_ = 0;
        bool ok_ = true;
    };

    // What a pad reports at one frame, as it travels: the buttons, the sticks, and the twelve pressures only when they are
    // not what the buttons alone give (every pressed button at full pressure: ScriptInput, a keyboard).
    struct PadWire
    {
        bool connected = true;
        uint16_t buttons = 0;
        uint8_t lx = 0x80, ly = 0x80, rx = 0x80, ry = 0x80;
        bool custom = false;               // pressure follows
        std::array<uint8_t, 12> pressure{};
        bool operator==(const PadWire &o) const
        {
            return connected == o.connected && buttons == o.buttons && lx == o.lx && ly == o.ly && rx == o.rx && ry == o.ry &&
                   custom == o.custom && (!custom || pressure == o.pressure);
        }
    };
    PadWire toWire(const libs::PadInputState &s);
    libs::PadInputState fromWire(const PadWire &w);
    // A pad with nothing pressed, centred: what a frame with no input is.
    PadWire neutralWire();
    void put(Writer &w, const PadWire &p);
    bool get(Reader &r, PadWire &p);

    // Who a peer is: sessions only join games of the same build (docs/netplay.md, "Handshake").
    struct BuildId
    {
        std::string game;     // the port's game tag (FreeOptions::gameTag)
        std::string engine;   // BozoEngine's version
        std::string port;     // the port's own version string
        std::string platform; // "windows-x64", "linux-x64" ...
        uint64_t hash = 0;    // the executable's hash (or the port's own build hash)
        uint32_t cap = 60;    // the frame rate the game's frames are held to (it is part of the simulation's step)
        uint8_t protocol = kProtocol;
        // Whether `other` can play with this one; else why not, for the player to read.
        bool compatible(const BuildId &other, std::string &why) const;
        bool operator==(const BuildId &o) const;
    };
    void put(Writer &w, const BuildId &b);
    bool get(Reader &r, BuildId &b);

    struct HashRecord
    {
        uint32_t frame = 0;     // the frames ended when it was taken
        uint64_t ram = 0;       // EE RAM, scratchpad
        uint64_t sections = 0;  // the state sections the port named
        bool operator==(const HashRecord &o) const { return frame == o.frame && ram == o.ram && sections == o.sections; }
    };

    // The measurements every INPUT carries: the sender's clock (milliseconds, wraps), the newest of the peer's it has
    // seen and how long ago, so each side reads the round trip without a ping of its own.
    struct Link
    {
        uint32_t sentMs = 0, echoMs = 0;
        uint16_t echoAgeMs = 0;
    };

    struct HelloBody
    {
        BuildId build;
        uint8_t wantedSlot = 1; // the pad slot (player 0-3) the guest wants
        std::string name;
    };
    struct AcceptBody
    {
        BuildId build;
        uint8_t hostSlot = 0, guestSlot = 1, delay = 3;
        uint16_t hashInterval = 60;
        uint8_t peers = 2;
    };
    struct RefuseBody
    {
        BuildId build;
        std::string reason;
    };
    // One player's frames in an INPUT: a guest sends its own, the host every player's but the receiver's (it relays).
    struct InputBlock
    {
        uint8_t player = 0;       // the pad slot 0-3
        uint32_t first = 0;       // the frame of frames[0]
        std::vector<PadWire> frames;
    };
    struct InputBody
    {
        Link link;
        uint32_t hashAck = 0;     // the newest hash frame of yours I have (0: none)
        uint8_t ackMask = 0;      // the players whose frames I take from you (a bit each)
        std::array<uint32_t, 4> ack{}; // for each of them: the first frame I do not have yet
        std::vector<InputBlock> blocks; // at most 4
        std::vector<HashRecord> hashes;
    };
    struct OfferBody
    {
        uint64_t rawBytes = 0;
        uint32_t packedBytes = 0, chunks = 0, chunkBytes = 0;
        uint64_t checksum = 0; // of the packed bytes
        uint32_t frame = 0;    // the game frame the state is at (both sides start from it)
        uint8_t players = 0;   // the pad slots of the epoch it starts (a bit each): every machine plays these
        std::array<std::string, 4> names; // each pad slot's player's name ("" none), the same on every machine
    };
    struct ChunkBody
    {
        uint32_t index = 0;
        const uint8_t *data = nullptr; // into the datagram
        size_t size = 0;
    };
    struct AckBody
    {
        uint32_t base = 0;  // every chunk before it is held
        uint64_t mask = 0;  // bit i: chunk base + 1 + i is held
        bool done = false;  // the state is complete and loaded
        uint8_t attempt = 0; // counts the receiver's fresh starts: it held every chunk, but the checksum was wrong
    };

    std::vector<uint8_t> encode(const Header &h, const HelloBody &b);
    std::vector<uint8_t> encode(const Header &h, const AcceptBody &b);
    std::vector<uint8_t> encode(const Header &h, const RefuseBody &b);
    std::vector<uint8_t> encode(const Header &h, const InputBody &b);
    std::vector<uint8_t> encode(const Header &h, const OfferBody &b);
    std::vector<uint8_t> encodeChunk(const Header &h, uint32_t index, const uint8_t *data, size_t size);
    std::vector<uint8_t> encode(const Header &h, const AckBody &b);
    std::vector<uint8_t> encodeText(const Header &h, const std::string &text); // StateFail, Resync, Bye

    // The header of a datagram, and a Reader on its body; false for anything that is not ours or is malformed.
    bool decodeHeader(const uint8_t *p, size_t n, Header &h, Reader &body);
    bool decode(Reader &r, HelloBody &b);
    bool decode(Reader &r, AcceptBody &b);
    bool decode(Reader &r, RefuseBody &b);
    bool decode(Reader &r, InputBody &b);
    bool decode(Reader &r, OfferBody &b);
    bool decode(Reader &r, ChunkBody &b);
    bool decode(Reader &r, AckBody &b);
    bool decodeText(Reader &r, std::string &text);
}

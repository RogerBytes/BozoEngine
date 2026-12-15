// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Plain UDP sockets over IPv4 (Winsock or BSD sockets), the whole of netplay's transport: no connection, no TCP, no
// library. Kept apart from the session so a later bozo::net transport can reuse it. Nothing here opens a socket until
// open() is called, and the engine calls it only when the player starts a session.
#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>

namespace bozo::net
{
    struct Endpoint
    {
        uint32_t ip = 0;   // host order, 127.0.0.1 = 0x7F000001
        uint16_t port = 0;
        bool operator==(const Endpoint &o) const { return ip == o.ip && port == o.port; }
        bool valid() const { return port != 0; }
        std::string text() const; // "192.168.1.20:7777"
        // "1.2.3.4:5000", "host.name:5000" (resolved: IPv4), or "1.2.3.4" with `defaultPort`; false with `error`.
        static bool parse(const std::string &text, uint16_t defaultPort, Endpoint &out, std::string &error);
    };

    class UdpSocket
    {
    public:
        UdpSocket() = default;
        ~UdpSocket() { close(); }
        UdpSocket(const UdpSocket &) = delete;
        UdpSocket &operator=(const UdpSocket &) = delete;

        // Binds `port` on every interface (0: any free port), or on 127.0.0.1 only when `loopbackOnly`.
        bool open(uint16_t port, bool loopbackOnly, std::string &error);
        void close();
        bool isOpen() const { return handle_ != kInvalid; }
        uint16_t port() const { return port_; }

        // Any thread. False when the system refused it (the datagram is then lost like any other).
        bool send(const Endpoint &to, const uint8_t *data, size_t size);
        // Waits up to timeoutMs (0: only what is there) for a datagram: its size, 0 when none came, -1 when the socket is
        // closed or failed. Never blocks past the timeout, never spins.
        int receive(Endpoint &from, uint8_t *buffer, size_t capacity, int timeoutMs);

        // For the tests (and BOZO_NET_TEST_LOSS): this many percent of sent datagrams are dropped, and of those that go,
        // this many percent are delayed behind the next one (reordered), from a fixed seed.
        void simulate(unsigned dropPercent, unsigned reorderPercent, uint32_t seed);
        uint64_t sent() const { return sent_; }
        uint64_t dropped() const { return dropped_; }

    private:
#if defined(_WIN32)
        using Handle = uintptr_t;
        static constexpr Handle kInvalid = ~static_cast<Handle>(0);
#else
        using Handle = int;
        static constexpr Handle kInvalid = -1;
#endif
        Handle handle_ = kInvalid;
        uint16_t port_ = 0;
        unsigned dropPercent_ = 0, reorderPercent_ = 0;
        uint32_t rng_ = 1;
        uint64_t sent_ = 0, dropped_ = 0;
        std::mutex sendMutex_; // send() runs on the game's thread and the session's
        struct Held
        {
            Endpoint to;
            uint8_t data[1500];
            size_t size = 0;
            bool full = false;
        } held_;
        bool rawSend(const Endpoint &to, const uint8_t *data, size_t size);
        unsigned random() { rng_ ^= rng_ << 13, rng_ ^= rng_ >> 17, rng_ ^= rng_ << 5; return rng_; }
    };
}

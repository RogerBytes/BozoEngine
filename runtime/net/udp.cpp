// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/net/udp.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <mutex>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace bozo::net
{
    namespace
    {
#if defined(_WIN32)
        // WSAStartup once, for the process (a few sessions in a run share it).
        bool startSockets(std::string &error)
        {
            static std::once_flag once;
            static int result = 0;
            std::call_once(once, [] {
                WSADATA data;
                result = WSAStartup(MAKEWORD(2, 2), &data);
            });
            if (result != 0)
                error = "Winsock did not start (" + std::to_string(result) + ")";
            return result == 0;
        }
        int lastError() { return WSAGetLastError(); }
        constexpr int kWouldBlock = WSAEWOULDBLOCK;
#else
        bool startSockets(std::string &) { return true; }
        int lastError() { return errno; }
        constexpr int kWouldBlock = EWOULDBLOCK;
#endif

        sockaddr_in toAddress(const Endpoint &e)
        {
            sockaddr_in a{};
            a.sin_family = AF_INET;
            a.sin_port = htons(e.port);
            a.sin_addr.s_addr = htonl(e.ip);
            return a;
        }
    }

    std::string Endpoint::text() const
    {
        char buffer[40];
        std::snprintf(buffer, sizeof buffer, "%u.%u.%u.%u:%u", (ip >> 24) & 255, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255,
                      static_cast<unsigned>(port));
        return buffer;
    }

    bool Endpoint::parse(const std::string &text, uint16_t defaultPort, Endpoint &out, std::string &error)
    {
        std::string host = text, portText;
        // Trim blanks (a pasted address often carries them).
        while (!host.empty() && (host.back() == ' ' || host.back() == '\r' || host.back() == '\n'))
            host.pop_back();
        while (!host.empty() && host.front() == ' ')
            host.erase(host.begin());
        const size_t colon = host.rfind(':');
        if (colon != std::string::npos)
        {
            portText = host.substr(colon + 1);
            host.resize(colon);
        }
        unsigned long port = defaultPort;
        if (!portText.empty())
        {
            char *end = nullptr;
            port = std::strtoul(portText.c_str(), &end, 10);
            if (*end || port == 0 || port > 65535)
            {
                error = "'" + portText + "' is not a port (1-65535)";
                return false;
            }
        }
        if (port == 0)
        {
            error = "no port in '" + text + "'";
            return false;
        }
        if (host.empty())
        {
            error = "no address";
            return false;
        }
        if (!startSockets(error))
            return false;
        addrinfo hints{}, *found = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found)
        {
            error = "cannot find '" + host + "' (IPv4 addresses and names only)";
            return false;
        }
        out.ip = ntohl(reinterpret_cast<sockaddr_in *>(found->ai_addr)->sin_addr.s_addr);
        out.port = static_cast<uint16_t>(port);
        freeaddrinfo(found);
        return true;
    }

    bool UdpSocket::open(uint16_t port, bool loopbackOnly, std::string &error)
    {
        close();
        if (!startSockets(error))
            return false;
        const auto s = static_cast<Handle>(::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP));
        if (s == kInvalid)
        {
            error = "no socket (error " + std::to_string(lastError()) + ")";
            return false;
        }
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(port);
        a.sin_addr.s_addr = htonl(loopbackOnly ? 0x7F000001u : 0u);
        if (::bind(s, reinterpret_cast<sockaddr *>(&a), sizeof a) != 0)
        {
            error = "cannot use UDP port " + std::to_string(port) + " (error " + std::to_string(lastError()) + "): is another copy running?";
#if defined(_WIN32)
            ::closesocket(s);
#else
            ::close(s);
#endif
            return false;
        }
#if defined(_WIN32)
        // A datagram sent to a closed port makes Windows fail the next receive with a reset: not an error for us.
        DWORD off = 0, bytes = 0;
        WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, nullptr, 0, &bytes, nullptr, nullptr);
#endif
        socklen_t len = sizeof a;
        ::getsockname(s, reinterpret_cast<sockaddr *>(&a), &len);
        port_ = ntohs(a.sin_port);
        handle_ = s;
        return true;
    }

    void UdpSocket::close()
    {
        if (handle_ == kInvalid)
            return;
#if defined(_WIN32)
        ::closesocket(handle_);
#else
        ::close(handle_);
#endif
        handle_ = kInvalid;
        port_ = 0;
    }

    void UdpSocket::simulate(unsigned dropPercent, unsigned reorderPercent, uint32_t seed)
    {
        dropPercent_ = dropPercent, reorderPercent_ = reorderPercent;
        rng_ = seed ? seed : 1;
    }

    bool UdpSocket::rawSend(const Endpoint &to, const uint8_t *data, size_t size)
    {
        const sockaddr_in a = toAddress(to);
        return ::sendto(handle_, reinterpret_cast<const char *>(data), static_cast<int>(size), 0,
                        reinterpret_cast<const sockaddr *>(&a), sizeof a) == static_cast<int>(size);
    }

    bool UdpSocket::send(const Endpoint &to, const uint8_t *data, size_t size)
    {
        if (handle_ == kInvalid || size > sizeof held_.data)
            return false;
        std::lock_guard lock(sendMutex_);
        ++sent_;
        if (dropPercent_ || reorderPercent_)
        {
            if (random() % 100 < dropPercent_)
            {
                ++dropped_;
                return true;
            }
            // Reordering: this datagram waits for the next one to go first.
            if (held_.full)
            {
                const bool ok = rawSend(to, data, size);
                rawSend(held_.to, held_.data, held_.size);
                held_.full = false;
                return ok;
            }
            if (random() % 100 < reorderPercent_)
            {
                held_.to = to;
                std::memcpy(held_.data, data, size);
                held_.size = size;
                held_.full = true;
                return true;
            }
        }
        return rawSend(to, data, size);
    }

    int UdpSocket::receive(Endpoint &from, uint8_t *buffer, size_t capacity, int timeoutMs)
    {
        if (handle_ == kInvalid)
            return -1;
#if defined(_WIN32)
        WSAPOLLFD p{};
        p.fd = handle_;
        p.events = POLLRDNORM;
        const int ready = WSAPoll(&p, 1, timeoutMs);
#else
        pollfd p{};
        p.fd = handle_;
        p.events = POLLIN;
        const int ready = ::poll(&p, 1, timeoutMs);
#endif
        if (ready < 0)
            return lastError() == EINTR ? 0 : -1;
        if (ready == 0)
            return 0;
        sockaddr_in a{};
        socklen_t len = sizeof a;
        const int n = static_cast<int>(::recvfrom(handle_, reinterpret_cast<char *>(buffer), static_cast<int>(capacity), 0,
                                                  reinterpret_cast<sockaddr *>(&a), &len));
        if (n < 0)
            return lastError() == kWouldBlock || lastError() == EINTR ? 0 : (isOpen() ? 0 : -1);
        from.ip = ntohl(a.sin_addr.s_addr);
        from.port = ntohs(a.sin_port);
        return n;
    }
}

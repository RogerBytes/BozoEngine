// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Invite codes over wyrmyon's UDP bridge (bozo/net/invite.h), its C interface loaded at run time.
#include "bozo/net/invite.h"

#include <cctype>
#include <filesystem>
#include <mutex>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace bozo::net
{
    namespace
    {
        // The two sides must agree on these (wyrmyon's appid and offer): a new incompatible use changes the offer.
        constexpr const char *kAppId = "github.com/TheBozos/BozoEngine/netplay";
        std::string offer(const std::string &game) { return "bozo-netplay-v1:" + game; }

        struct Api
        {
            void *(*host)(const char *, const char *, uint16_t) = nullptr;
            void *(*join)(const char *, const char *, const char *, char *, size_t) = nullptr;
            size_t (*code)(const void *, char *, size_t) = nullptr;
            uint16_t (*port)(const void *) = nullptr;
            int (*status)(const void *, int *, int *, char *, size_t) = nullptr;
            void (*close)(void *) = nullptr;
            std::string error;
            bool ok() const { return close != nullptr; }
        };

        std::filesystem::path executableDirectory()
        {
#if defined(_WIN32)
            wchar_t buffer[32768];
            const DWORD n = GetModuleFileNameW(nullptr, buffer, 32768);
            return n > 0 && n < 32768 ? std::filesystem::path(std::wstring(buffer, n)).parent_path() : std::filesystem::path();
#else
            std::error_code ec;
            return std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
#endif
        }

        const Api &api()
        {
            static Api a;
            static std::once_flag once;
            std::call_once(once, [] {
#if defined(_WIN32)
                const std::filesystem::path path = executableDirectory() / "wyrmyon_link_udp.dll";
                HMODULE lib = LoadLibraryW(path.wstring().c_str());
                auto find = [&](const char *name) { return reinterpret_cast<void *>(GetProcAddress(lib, name)); };
#else
                const std::filesystem::path path = executableDirectory() / "libwyrmyon_link_udp.so";
                void *lib = dlopen(path.string().c_str(), RTLD_NOW | RTLD_LOCAL);
                auto find = [&](const char *name) { return dlsym(lib, name); };
#endif
                if (!lib)
                {
                    a.error = "Invite codes need " + path.filename().string() + " beside the game";
                    return;
                }
                Api loaded;
                loaded.host = reinterpret_cast<decltype(loaded.host)>(find("wyrmyon_udp_host"));
                loaded.join = reinterpret_cast<decltype(loaded.join)>(find("wyrmyon_udp_join"));
                loaded.code = reinterpret_cast<decltype(loaded.code)>(find("wyrmyon_udp_code"));
                loaded.port = reinterpret_cast<decltype(loaded.port)>(find("wyrmyon_udp_port"));
                loaded.status = reinterpret_cast<decltype(loaded.status)>(find("wyrmyon_udp_status"));
                loaded.close = reinterpret_cast<decltype(loaded.close)>(find("wyrmyon_udp_close"));
                if (!loaded.host || !loaded.join || !loaded.code || !loaded.port || !loaded.status || !loaded.close)
                {
                    a.error = path.filename().string() + " is not the expected version";
                    return;
                }
                a = loaded;
            });
            return a;
        }
    }

    Invite::~Invite()
    {
        if (bridge_)
            api().close(bridge_);
    }

    bool Invite::available(std::string &why)
    {
        why = api().error;
        return api().ok();
    }

    std::unique_ptr<Invite> Invite::host(const std::string &game, uint16_t port, std::string &error)
    {
        if (!available(error))
            return nullptr;
        void *bridge = api().host(kAppId, offer(game).c_str(), port);
        if (!bridge)
        {
            error = "Could not start the invite";
            return nullptr;
        }
        return std::unique_ptr<Invite>(new Invite(bridge));
    }

    std::unique_ptr<Invite> Invite::join(const std::string &game, const std::string &code, std::string &error)
    {
        if (!available(error))
            return nullptr;
        char why[256] = "";
        void *bridge = api().join(kAppId, offer(game).c_str(), code.c_str(), why, sizeof why);
        if (!bridge)
        {
            error = why;
            return nullptr;
        }
        return std::unique_ptr<Invite>(new Invite(bridge));
    }

    std::string Invite::code() const
    {
        char buffer[128] = "";
        api().code(bridge_, buffer, sizeof buffer);
        return buffer;
    }

    uint16_t Invite::port() const { return api().port(bridge_); }

    InviteStatus Invite::status() const
    {
        InviteStatus s;
        int linked = 0, relayed = 0;
        char text[256] = "";
        const int phase = api().status(bridge_, &linked, &relayed, text, sizeof text);
        s.phase = phase > 0 ? InviteStatus::Linked : phase < 0 ? InviteStatus::Ended : InviteStatus::Waiting;
        s.linked = linked;
        s.relayed = relayed != 0;
        s.text = text;
        return s;
    }

    bool Invite::looksLikeCode(const std::string &text)
    {
        // A code starts with its number and a dash ("4817263-guitarist-revenge"); an address never has a dash there.
        size_t digits = 0;
        while (digits < text.size() && std::isdigit(static_cast<unsigned char>(text[digits])))
            ++digits;
        return digits > 0 && digits < text.size() && text[digits] == '-';
    }
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Mods' hooks (bozo/app/observe.h): the listeners and filters, called outside the lock (one may register another).
#include "bozo/app/observe.h"

#include <atomic>
#include <cstring>
#include <mutex>
#include <utility>
#include <vector>

namespace bozo::app::observe
{
    namespace
    {
        template <typename F>
        struct List
        {
            std::atomic<bool> any{false};
            std::vector<std::pair<F, void *>> entries;
        };

        std::mutex g_mutex;
        List<EventListener> g_events;
        List<FocusListener> g_focus;
        List<PadFilter> g_pads;

        template <typename F>
        void add(List<F> &list, F f, void *user)
        {
            if (!f)
                return;
            std::lock_guard<std::mutex> lock(g_mutex);
            list.entries.emplace_back(f, user);
            list.any.store(true, std::memory_order_release);
        }

        template <typename F>
        std::vector<std::pair<F, void *>> copy(const List<F> &list)
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            return list.entries;
        }

        // The last focus reported: the listeners hear only a change.
        std::mutex g_lastMutex;
        std::string g_last[6];
        bool g_lastAny = false;
    }

    void addEventListener(EventListener listener, void *user) { add(g_events, listener, user); }
    void addFocusListener(FocusListener listener, void *user) { add(g_focus, listener, user); }
    void addPadFilter(PadFilter filter, void *user) { add(g_pads, filter, user); }

    void event(const char *kind, const std::string &text)
    {
        if (!kind)
            return;
        if (std::strcmp(kind, "settings") == 0)
        {
            std::lock_guard<std::mutex> lock(g_lastMutex);
            g_lastAny = false;
        }
        if (!g_events.any.load(std::memory_order_acquire))
            return;
        for (const auto &[listener, user] : copy(g_events))
            listener(kind, text.c_str(), user);
    }

    void focusLost()
    {
        std::lock_guard<std::mutex> lock(g_lastMutex);
        g_lastAny = false;
    }

    void focus(const Focus &focus)
    {
        if (!g_focus.any.load(std::memory_order_acquire))
            return;
        const char *fields[6] = {focus.section, focus.heading, focus.label, focus.value, focus.part, focus.description};
        {
            std::lock_guard<std::mutex> lock(g_lastMutex);
            bool same = g_lastAny;
            for (int i = 0; i < 6 && same; ++i)
                same = g_last[i] == (fields[i] ? fields[i] : "");
            if (same)
                return;
            for (int i = 0; i < 6; ++i)
                g_last[i] = fields[i] ? fields[i] : "";
            g_lastAny = true;
        }
        Focus told;
        const char **out[6] = {&told.section, &told.heading, &told.label, &told.value, &told.part, &told.description};
        for (int i = 0; i < 6; ++i)
            *out[i] = fields[i] ? fields[i] : "";
        for (const auto &[listener, user] : copy(g_focus))
            listener(told, user);
    }

    void filterPad(int player, libs::PadInputState &state)
    {
        if (!g_pads.any.load(std::memory_order_acquire))
            return;
        for (const auto &[filter, user] : copy(g_pads))
            filter(player, state, user);
    }
}

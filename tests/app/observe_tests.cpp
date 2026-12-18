// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Mods' hooks (bozo/app/observe.h): an event reaches every listener with its own user pointer; a focus listener hears
// a change once and not an identical report; the pad filters run in order, each on the state the one before left.
#include "bozo/app/observe.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
    namespace observe = bozo::app::observe;

    int failures = 0;

    void check(bool ok, const char *what)
    {
        if (!ok)
        {
            std::fprintf(stderr, "observe: %s\n", what);
            ++failures;
        }
    }

    struct Heard
    {
        std::vector<std::string> lines;
    };

    void onEvent(const char *kind, const char *text, void *user)
    {
        static_cast<Heard *>(user)->lines.push_back(std::string(kind) + "=" + text);
    }

    void onFocus(const observe::Focus &focus, void *user)
    {
        static_cast<Heard *>(user)->lines.push_back(std::string(focus.section) + "|" + focus.heading + "|" + focus.label + "|" +
                                                     focus.value + "|" + focus.part + "|" + focus.description);
    }

    void first(int player, bozo::libs::PadInputState &state, void *user)
    {
        static_cast<std::vector<int> *>(user)->push_back(1 + player * 10);
        state.buttons |= bozo::libs::kPadSelect | bozo::libs::kPadCross;
    }

    void second(int player, bozo::libs::PadInputState &state, void *user)
    {
        static_cast<std::vector<int> *>(user)->push_back(2 + player * 10 + ((state.buttons & bozo::libs::kPadSelect) ? 100 : 0));
        state.buttons &= static_cast<uint16_t>(~bozo::libs::kPadSelect);
        state.lx = 0;
    }
}

int main()
{
    // Nothing registered: reports go nowhere.
    observe::event("notice", "before");
    bozo::libs::PadInputState idle;
    observe::filterPad(0, idle);
    check(idle.buttons == 0 && idle.lx == 0x80, "a pad changed with no filter");

    Heard a, b;
    observe::addEventListener(onEvent, &a);
    observe::addEventListener(onEvent, &b);
    observe::event("notice", "Slot 3: empty");
    observe::event("pause", "on");
    const std::vector<std::string> events = {"notice=Slot 3: empty", "pause=on"};
    check(a.lines == events, "the first listener's events");
    check(b.lines == events, "the second listener's events");

    Heard focused;
    observe::addFocusListener(onFocus, &focused);
    observe::Focus focus;
    focus.section = "Video";
    focus.heading = "Display";
    focus.label = "Mode";
    focus.value = "Windowed";
    focus.part = "selected";
    focus.description = "F11 also switches.";
    observe::focus(focus);
    std::string label = "Mode", value = "Windowed"; // the same text elsewhere
    focus.label = label.c_str();
    focus.value = value.c_str();
    observe::focus(focus);
    observe::focus(focus);
    check(focused.lines.size() == 1u, "an identical focus heard again");
    focus.value = "Fullscreen";
    focus.part = "choice";
    observe::focus(focus);
    observe::focus(focus);
    focus.label = "Resolution";
    observe::focus(focus);
    focus.description = nullptr;
    observe::focus(focus);
    const std::vector<std::string> foci = {"Video|Display|Mode|Windowed|selected|F11 also switches.",
                                           "Video|Display|Mode|Fullscreen|choice|F11 also switches.",
                                           "Video|Display|Resolution|Fullscreen|choice|F11 also switches.",
                                           "Video|Display|Resolution|Fullscreen|choice|"};
    check(focused.lines == foci, "the focus changes heard once each");
    // The settings window opened again: the same control told again.
    observe::event("settings", "open");
    observe::focus(focus);
    check(focused.lines.size() == 5u && focused.lines.back() == foci.back(), "the focus not told again after the settings window opened");
    // The focus left for a control that reports nothing, then came back: told again.
    observe::focusLost();
    observe::focus(focus);
    check(focused.lines.size() == 6u && focused.lines.back() == foci.back(), "the focus not told again after it came back");

    std::vector<int> order;
    observe::addPadFilter(first, &order);
    observe::addPadFilter(second, &order);
    bozo::libs::PadInputState state;
    observe::filterPad(2, state);
    check((order == std::vector<int>{21, 122}), "the filters' order, or the second not given the first's state");
    check(state.buttons == bozo::libs::kPadCross && state.lx == 0, "the filtered state");

    if (failures)
        return 1;
    std::puts("observe: events, focus changes and pad filters");
    return 0;
}

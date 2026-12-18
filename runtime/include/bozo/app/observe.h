// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// What a mod (a screen reader's, say) follows without patching the engine: the engine's own actions as they happen,
// the settings window's focused control, and the pads before the game reads them. Register from the port's install
// (any thread, before or after the window opens); listeners are called on the thread that reports, the window's (a
// notice: whichever thread called notify). With nothing registered, a report costs an atomic load. In bozo_observe
// (no SDL3, no ImGui): a headless program links it too.
#pragma once

#include "bozo/libs/pad.h"

#include <string>

namespace bozo::app::observe
{
    // An event: its kind and its text, both valid during the call only.
    // - "notice": each notify() line ("Slot 3: empty").
    // - "settings": the settings window "open" / "closed" (F2, the Guide button, its close button).
    // - "overlay": the frame rate counter (F3) "on" / "off".
    // - "window": the window's new mode, "fullscreen", "borderless" or "windowed" (F11, Alt+Enter, the Video tab).
    // - "speed": the game's speed while fast forward is held ("3x", "250%", "unlimited"), "normal" when let go.
    // - "pause": the Pause key "on" / "off". "frame-advance": a frame advanced while paused (F10), "".
    // - "capture": F8's sequence "started", then "done: <folder>". "screenshot": F12's file, its path.
    // - "burst": F9's capture burst "on" / "off".
    using EventListener = void (*)(const char *kind, const char *text, void *user);
    void addEventListener(EventListener listener, void *user);
    // Reports one (the engine, or a port's own).
    void event(const char *kind, const std::string &text);

    // The control with the keyboard's or the gamepad's focus. The strings are valid during the call only.
    struct Focus
    {
        const char *section = "";     // the settings window's section (tab) name, "" outside one (the sections list)
        const char *heading = "";     // the last ui::heading above the control, "" if none
        const char *label = "";       // the row's label; a control alone: its own text
        const char *value = "";       // the control's value as shown ("On", "1920 x 1080", "75%", "Enter"); in a row, a button's text
        const char *part = "";        // "switch", "checkbox", "choice", "selected" (the chosen choice or radio button), "previous",
                                      // "next", "button", "key", "slider", "radio", "section", "text"
        const char *description = ""; // the row's description, "" if none
    };
    using FocusListener = void (*)(const Focus &focus, void *user);
    void addFocusListener(FocusListener listener, void *user);
    // Reported by the focused control each frame; the listeners are called when it, or its value, changed since the
    // last report (and again after the settings window opens).
    void focus(const Focus &focus);
    // The focus moved to a control that reports nothing: the next report is heard even if it repeats the last.
    void focusLost();

    // May change a player's (0-3) live input before the game reads it.
    using PadFilter = void (*)(int player, libs::PadInputState &state, void *user);
    void addPadFilter(PadFilter filter, void *user);
    // Runs every filter, in registration order.
    void filterPad(int player, libs::PadInputState &state);
}

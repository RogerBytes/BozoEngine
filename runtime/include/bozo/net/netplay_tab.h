// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The "Online co-op" tab of the settings window (F2): Host / Join, the player's pad slot, the input delay, ping, the
// session's state and its desync report, Resync and the session's memory cards. In bozo_netplay_ui (bozo_netplay and
// bozo_ui: built with the window). Online stays off, and no socket is opened, until the player presses Host or Join.
#pragma once

#include "bozo/net/lockstep.h"

namespace bozo::net
{
    // Registers the tab (bozo::app::ui::registerTab, any thread, once). `lockstep` outlives the window.
    void registerNetplayTab(Lockstep &lockstep);
}

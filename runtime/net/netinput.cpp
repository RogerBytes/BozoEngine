// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
#include "bozo/net/netinput.h"

namespace bozo::net
{
    libs::PadInputState NetInput::sampleLocal(uint32_t frame)
    {
        libs::PadInputState st;
        if (local_)
            local_->read(frame, devicePlayer_, st);
        st.connected = true;
        return st;
    }

    void NetInput::read(uint32_t frame, int player, libs::PadInputState &out)
    {
        out = libs::PadInputState{};
        if (player != localSlot_ && player != remoteSlot_)
            return; // no controller: a player the session does not have
        out = fromWire(queue_.get(player, frame));
        out.connected = true; // a session's player always has a controller (the multitap's slots included)
    }

    void NetInput::rumble(int player, bool small, uint8_t large)
    {
        // Only this machine's own player feels its game's vibration.
        if (local_ && player == localSlot_)
            local_->rumble(devicePlayer_, small, large);
    }
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The pad source of a netplay session: a PadInput like ScriptInput and RecordInput, answering the game's reads by frame
// from the session's input queue, both players' inputs delayed by the session's delay. The local player's pad is read
// from the real source (the PC's devices, or a script in a headless run) once a frame, `delay` frames ahead, and
// travels like the remote player's. A frame the queue lacks (one the session abandoned: a state transfer is replacing
// the game) repeats the last input; frames the game runs for real always have theirs (the stall, Session::waitFrame).
#pragma once

#include "bozo/libs/pad.h"
#include "bozo/net/input_queue.h"

namespace bozo::net
{
    class NetInput final : public libs::PadInput
    {
    public:
        explicit NetInput(InputQueue &queue) : queue_(queue) {}

        // The real pad source and the device player it gives the local player's input (0: the keyboard and first gamepad).
        void setLocal(libs::PadInput *local, int devicePlayer = 0)
        {
            local_ = local;
            devicePlayer_ = devicePlayer;
        }
        // The pad slots (0-3) of the local player and the first other one (every player of the session's epoch reads its
        // input from the queue).
        void setSlots(int local, int remote)
        {
            localSlot_ = local;
            remoteSlot_ = remote;
        }
        int localSlot() const { return localSlot_; }
        int remoteSlot() const { return remoteSlot_; }

        // The local player's pad for `frame` (read from the real source now, when the game is `delay` frames before it).
        libs::PadInputState sampleLocal(uint32_t frame);

        void read(uint32_t frame, int player, libs::PadInputState &out) override;
        void rumble(int player, bool small, uint8_t large) override;

    private:
        InputQueue &queue_;
        libs::PadInput *local_ = nullptr;
        int devicePlayer_ = 0, localSlot_ = 0, remoteSlot_ = 1;
    };
}

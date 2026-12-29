// libpad as the native runtime answers it: DualShock 2 controllers in ports 1 and 2, and with a multitap in port 1
// (the game's sceMtap library, answered by its port, sets PadState::multitap) four players on that port's slots. Their
// state comes from an input source: a frame-keyed script (the reference runs' format) or the PC's devices.
// Spec: docs/specs/libraries.md section 6.
#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace bozo::libs
{
    // The DualShock 2's buttons, bit n set when pressed (the order of the pad data's button halfword).
    enum PadButton : uint16_t
    {
        kPadSelect = 1u << 0, kPadL3 = 1u << 1, kPadR3 = 1u << 2, kPadStart = 1u << 3,
        kPadUp = 1u << 4, kPadRight = 1u << 5, kPadDown = 1u << 6, kPadLeft = 1u << 7,
        kPadL2 = 1u << 8, kPadR2 = 1u << 9, kPadL1 = 1u << 10, kPadR1 = 1u << 11,
        kPadTriangle = 1u << 12, kPadCircle = 1u << 13, kPadCross = 1u << 14, kPadSquare = 1u << 15,
    };

    // The pressure bytes' order in the pad data, the DualShock 2's: right, left, up, down, triangle, circle, cross,
    // square, L1, R1, L2, R2. (The reference put L2 before R1; MotoGP 4's layout tables pair byte 17 with R1's button,
    // 18 with L2's and 19 with R2's: libraries.md section 6.)
    constexpr uint16_t kPadPressureOrder[12] = {kPadRight, kPadLeft, kPadUp,   kPadDown, kPadTriangle, kPadCircle,
                                                kPadCross, kPadSquare, kPadL1, kPadR1,   kPadL2,       kPadR2};

    // What a player's controller reports at one read.
    struct PadInputState
    {
        // Whether the player has a controller. The pads in ports 1 and 2 are always there; this decides only for the
        // multitap's slots 2-4 (players 2-4).
        bool connected = false;
        uint16_t buttons = 0;                    // PadButton bits
        uint8_t rx = 0x80, ry = 0x80, lx = 0x80, ly = 0x80;
        std::array<uint8_t, 12> pressure{};      // kPadPressureOrder; 0-255
    };

    // Where controller state comes from, by player (0-3). `frame` is the game frames ended so far.
    class PadInput
    {
    public:
        virtual ~PadInput() = default;
        virtual void read(uint32_t frame, int player, PadInputState &out) = 0;
        // The vibration the game sets (scePadSetActDirect through scePadSetActAlign): the small motor (on / off) and
        // the large one (0-255), for the PC controller's rumble.
        virtual void rumble(int /*player*/, bool /*small*/, uint8_t /*large*/) {}
    };

    // The player a socket is (libraries.md section 6): with the multitap, port 1's slots are players 1-4 and port 2
    // has no player (its pad is there, idle); without, port 1 slot 0 is player 1 and port 2 slot 0 player 2. -1: none.
    // With the multitap in port 2 (multitapPort 1): port 1 slot 0 is player 1, port 2's slots 0-2 players 2-4.
    int padPlayer(int port, int slot, bool multitap, int multitapPort = 0);

    // A frame-keyed script: "frame:BUTTON/frames" entries separated by commas (harness.md section 1); the button is
    // held for reads at frames [frame, frame + frames). Buttons: CROSS CIRCLE SQUARE TRIANGLE L1 R1 L2 R2 UP DOWN
    // LEFT RIGHT START SELECT L3 R3. Player 1 always has a controller; players 2-4 only when they have a script (as
    // the reference's PS2X_PAD2_SCRIPT..PS2X_PAD4_SCRIPT). The D-pad also moves the left stick to its end (as the
    // reference's input does) and every button pressed reports full pressure. Sticks alone, with no button bit and no
    // pressure: LUP LDOWN LLEFT LRIGHT (left stick) and RUP RDOWN RLEFT RRIGHT (right stick) push that stick to its end;
    // they override the D-pad's push on the same axis (a game that reads the D-pad apart can be given stick moves).
    class ScriptInput final : public PadInput
    {
    public:
        // Parses `text` as player `player`'s script (0-3); false with `error` on a malformed entry.
        bool load(int player, const std::string &text, std::string &error);
        void read(uint32_t frame, int player, PadInputState &out) override;

    private:
        struct Press
        {
            uint32_t from = 0, until = 0;
            uint16_t button = 0;
            uint8_t axis = 0, value = 0x80; // a stick entry: axis 1-4 (lx, ly, rx, ry) pushed to value; 0: a button
            // (29/12, the bench: PCSX2's recordings replayed exactly) "frame:RAW=<36 hex digits>/n": the pad's 18 bytes
            // as PCSX2's input recording keeps them (pcsx2/Recording/PadData.cpp: the two button bytes, 0 = pressed;
            // the right stick x, y; the left stick x, y; the 12 pressures right, left, up, down, triangle, circle,
            // cross, square, L1, R1, L2, R2), the whole pad set from them while it lasts
            bool raw = false;
            std::array<uint8_t, 18> bytes{};
        };
        std::map<int, std::vector<Press>> presses_;
    };

    // Hot-reloaded native test input. Each valid file update starts a script at frame zero;
    // e.g. "0:CROSS/6" presses Cross for six game frames. Invalid partial writes keep the last script.
    class LiveScriptInput final : public PadInput {
    public:
        explicit LiveScriptInput(std::string path) : path_(std::move(path)) {}
        void read(uint32_t frame,int player,PadInputState &out) override;
    private:
        std::string path_,lastText_;
        ScriptInput script_;
        uint32_t lastFrame_=UINT32_MAX,origin_=0;
    };

    // Player 1's buttons written as a ScriptInput script while a person plays (a run to replay: a test, a bug report):
    // each press from the frame the game first read it down to the frame it read it up, "frame:BUTTON/frames" entries
    // (flushed as each press ends, the presses still held written at close). While it records, the game is given
    // exactly what the script will give it again: player 1's buttons sampled once a frame (at the frame's first read:
    // a press the device brought between two reads of a frame would be seen by the later ones only), the sticks
    // centred but for the D-pad's push, full pressure, no other player. The D-pad and the buttons only, not the sticks.
    class RecordInput final : public PadInput
    {
    public:
        explicit RecordInput(PadInput *inner) : inner_(inner) {}
        RecordInput(const RecordInput &) = delete;
        RecordInput &operator=(const RecordInput &) = delete;
        ~RecordInput() override { close(); }
        // Starts writing to `path`; false with `error` when the file cannot be made (the input then passes through).
        bool open(const std::string &path, std::string &error);
        bool recording() const { return file_ != nullptr; }
        void read(uint32_t frame, int player, PadInputState &out) override;
        void rumble(int player, bool small, uint8_t large) override { inner_->rumble(player, small, large); }
        void close();

    private:
        void write(int bit, uint32_t until);
        PadInput *inner_;
        std::FILE *file_ = nullptr;
        uint16_t held_ = 0;
        uint32_t since_[16] = {};
        uint32_t last_ = 0;
        bool any_ = false, sampled_ = false;
        PadInputState latched_{};
    };

    struct PadState
    {
        PadInput *input = nullptr; // null: the pads in ports 1 and 2 connected and idle, no multitap slot used
        // A player's controller as the game would read it at `frame` (the Libraries' framesEnded), whether or not the game
        // ever opened that port: for a port's override that needs a player's input (a second player the port added to a
        // single-player game, a remote player in a netplay session: bozo::net::remotePlayer()). Disconnected and idle
        // when there is no input source or the player has no controller.
        PadInputState peek(int player, uint32_t frame) const
        {
            PadInputState st;
            if (input && player >= 0 && player < 4)
                input->read(frame, player, st);
            else
                st.connected = false;
            return st;
        }
        // A measure (BOZO_LATENCY): when the game last read player 1's pad (steady clock, nanoseconds), 0: not yet.
        bool measureLatency = false;
        uint16_t latencyButtons = 0; // player 1's buttons at the last read the latency saw (a new press: one not in them)
        int64_t lastReadNs = 0;
        // (29/12, the bench: PCSX2's recording followed by the port) PS2X_PAD_CLOCK=ADDRESS (hexadecimal): the pad
        // script keyed by that game word's value at the end of the frame before (the game's own frame counter), not by
        // the port's frames ended; the host sets clockKey at each frame's end. Off: framesEnded, as before.
        bool clockOn = false;
        uint32_t clockAddress = 0, clockKey = 0;
        uint32_t scriptKey(uint32_t framesEnded) const { return clockOn ? clockKey : framesEnded; }

        struct Port
        {
            bool open = false;
            uint32_t dmaBuffer = 0;     // scePadPortOpen's buffer
            bool analog = false;        // main mode (set by scePadSetMainMode)
            bool locked = false;
            bool pressureMode = false;  // scePadEnterPressMode
            bool busy = false;          // a mode command in progress
            uint32_t commandFrame = 0;  // the frame it was given in
            uint8_t align[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff}; // scePadSetActAlign (0xff: no motor)
            uint8_t direct[6] = {};     // scePadSetActDirect: the motor levels
            int32_t reqState = 0;       // scePadSetReqState
            // (bench, PS2X_PAD_PCSX2) the IOP pad driver's timeline: the frame the port was opened, the frame the
            // last scePadSetMainMode was given (-1: none)
            int64_t openFrame = -1, modeFrame = -1;
        };
        std::array<std::array<Port, 4>, 2> ports{};
        bool initialized = false;
        uint64_t reads = 0;
        std::array<std::array<uint64_t, 4>, 2> socketReads{}; // the reads that found a controller, by port and slot
        // A multitap opened (sceMtapPortOpen) in multitapPort. In port 1: players 2-4 on its slots 1-3, port 2's pad
        // idle; in port 2: players 2-4 on its slots 0-2.
        bool multitap = false;
        // Whether sceMtapPortOpen finds a multitap in multitapPort (a port or the settings can unplug it).
        bool multitapAttached = true;
        // The port it is plugged in, 0 or 1: the one the game looks at, set by its port before the game runs (MotoGP 4
        // opens port 2's). Not in the save states.
        int multitapPort = 0;
        // libpad2 (pad2.cpp): its sockets, by number, each on a port and slot.
        struct Pad2Socket
        {
            int32_t port = 0, slot = 0;
        };
        std::map<int32_t, Pad2Socket> pad2Sockets;
        int32_t pad2Next = 0;
    };
}

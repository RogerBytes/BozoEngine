// libpad (libraries.md section 6): the DualShock 2 controllers in ports 1 and 2 and a multitap's slots, answered as the
// reference does in its deterministic runs, their buttons from a PadInput (a frame-keyed script in the checks, the PC's
// devices in a window).
#include "bozo/ops_mem.h"
#include <tuple>
#include "bozo/libs/libraries.h"
#include "bozo/app/live_debug.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace bozo::libs
{
    // ---- ScriptInput ---------------------------------------------------------------------------------------------

    namespace
    {
        void applyButtons(PadInputState &out)
        {
            // The D-pad moves the left stick to its end; every pressed button reports full pressure.
            if (out.buttons & kPadLeft)
                out.lx = 0x00;
            if (out.buttons & kPadRight)
                out.lx = 0xFF;
            if (out.buttons & kPadUp)
                out.ly = 0x00;
            if (out.buttons & kPadDown)
                out.ly = 0xFF;
            for (int i = 0; i < 12; ++i)
                out.pressure[static_cast<size_t>(i)] = (out.buttons & kPadPressureOrder[i]) ? 0xFF : 0x00;
        }

        uint16_t buttonByName(const std::string &n)
        {
            static const std::pair<const char *, uint16_t> names[] = {
                {"SELECT", kPadSelect}, {"L3", kPadL3}, {"R3", kPadR3}, {"START", kPadStart}, {"UP", kPadUp},
                {"RIGHT", kPadRight}, {"DOWN", kPadDown}, {"LEFT", kPadLeft}, {"L2", kPadL2}, {"R2", kPadR2},
                {"L1", kPadL1}, {"R1", kPadR1}, {"TRIANGLE", kPadTriangle}, {"CIRCLE", kPadCircle},
                {"CROSS", kPadCross}, {"SQUARE", kPadSquare}};
            for (const auto &[name, bit] : names)
                if (n == name)
                    return bit;
            return 0;
        }

        // A stick-only entry: the axis (1 lx, 2 ly, 3 rx, 4 ry) and the end it is pushed to; {0, 0x80} when not one.
        std::pair<uint8_t, uint8_t> stickByName(const std::string &n)
        {
            static const std::tuple<const char *, uint8_t, uint8_t> names[] = {
                {"LLEFT", 1, 0x00}, {"LRIGHT", 1, 0xFF}, {"LUP", 2, 0x00}, {"LDOWN", 2, 0xFF},
                {"RLEFT", 3, 0x00}, {"RRIGHT", 3, 0xFF}, {"RUP", 4, 0x00}, {"RDOWN", 4, 0xFF}};
            for (const auto &[name, axis, value] : names)
                if (n == name)
                    return {axis, value};
            return {0, 0x80};
        }
    }

    int padPlayer(int port, int slot, bool multitap, int multitapPort)
    {
        if (multitap && multitapPort == 1)
            return port == 0 ? (slot == 0 ? 0 : -1) : port == 1 && slot >= 0 && slot < 3 ? slot + 1 : -1;
        if (port == 0)
            return multitap ? (slot >= 0 && slot < 4 ? slot : -1) : (slot == 0 ? 0 : -1);
        return port == 1 && slot == 0 && !multitap ? 1 : -1;
    }

    bool ScriptInput::load(int player, const std::string &text, std::string &error)
    {
        std::vector<Press> &list = presses_[player];
        size_t at = 0;
        while (at < text.size())
        {
            size_t end = text.find_first_of(",\r\n", at);
            if (end == std::string::npos)
                end = text.size();
            const std::string e = text.substr(at, end - at);
            at = end + 1;
            if (e.empty())
                continue;
            const size_t colon = e.find(':'), slash = e.find('/');
            if (colon == std::string::npos || slash == std::string::npos || slash < colon)
            {
                error = "malformed pad script entry '" + e + "'";
                return false;
            }
            Press p;
            p.from = static_cast<uint32_t>(std::strtoul(e.substr(0, colon).c_str(), nullptr, 10));
            const std::string name = e.substr(colon + 1, slash - colon - 1);
            if (name.rfind("RAW=", 0) == 0)
            {
                const std::string hex = name.substr(4);
                if (hex.size() != 36 || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
                {
                    error = "malformed raw pad entry '" + e + "'";
                    return false;
                }
                for (size_t i = 0; i < 18; ++i)
                    p.bytes[i] = static_cast<uint8_t>(std::strtoul(hex.substr(i * 2, 2).c_str(), nullptr, 16));
                p.raw = true;
                const uint64_t n = std::strtoull(e.substr(slash + 1).c_str(), nullptr, 10);
                p.until = static_cast<uint32_t>(std::min<uint64_t>(p.from + n, 0xFFFFFFFFull));
                list.push_back(p);
                continue;
            }
            p.button = buttonByName(name);
            std::tie(p.axis, p.value) = stickByName(name);
            const uint64_t n = std::strtoull(e.substr(slash + 1).c_str(), nullptr, 10);
            p.until = static_cast<uint32_t>(std::min<uint64_t>(p.from + n, 0xFFFFFFFFull));
            if (!p.button && !p.axis)
            {
                error = "unknown button in pad script entry '" + e + "'";
                return false;
            }
            list.push_back(p);
        }
        return true;
    }

    void ScriptInput::read(uint32_t frame, int player, PadInputState &out)
    {
        out = PadInputState{};
        auto it = presses_.find(player);
        out.connected = player == 0 || it != presses_.end();
        if (it == presses_.end())
            return;
        for (const Press &p : it->second)
            if (p.raw && frame >= p.from && frame < p.until)
            {
                const auto &b = p.bytes;
                out.buttons = static_cast<uint16_t>(~(b[0] | (b[1] << 8)) & 0xFFFFu);
                out.rx = b[2];
                out.ry = b[3];
                out.lx = b[4];
                out.ly = b[5];
                for (size_t i = 0; i < 12; ++i)
                    out.pressure[i] = b[6 + i];
                return;
            }
        for (const Press &p : it->second)
            if (frame >= p.from && frame < p.until)
                out.buttons |= p.button;
        applyButtons(out);
        // Stick entries after the D-pad: they win on their axis.
        for (const Press &p : it->second)
            if (p.axis && frame >= p.from && frame < p.until)
                (p.axis == 1 ? out.lx : p.axis == 2 ? out.ly : p.axis == 3 ? out.rx : out.ry) = p.value;
    }

    // ---- RecordInput ---------------------------------------------------------------------------------------------

    bool RecordInput::open(const std::string &path, std::string &error)
    {
        close();
        file_ = std::fopen(path.c_str(), "wb");
        if (!file_)
            error = "cannot write the pad record " + path;
        held_ = 0, last_ = 0, any_ = false, sampled_ = false;
        return file_ != nullptr;
    }

    void RecordInput::read(uint32_t frame, int player, PadInputState &out)
    {
        if (!file_)
        {
            inner_->read(frame, player, out);
            return;
        }
        if (player != 0)
        {
            out = PadInputState{};
            return;
        }
        if (frame == last_ && sampled_)
        {
            out = latched_;
            return;
        }
        PadInputState device;
        inner_->read(frame, player, device);
        latched_ = PadInputState{};
        latched_.connected = true;
        latched_.buttons = device.buttons;
        applyButtons(latched_);
        sampled_ = true;
        last_ = frame;
        out = latched_;
        for (int bit = 0; bit < 16; ++bit)
        {
            const uint16_t mask = static_cast<uint16_t>(1u << bit);
            if ((device.buttons & mask) && !(held_ & mask))
                since_[bit] = frame;
            else if (!(device.buttons & mask) && (held_ & mask))
                write(bit, frame);
        }
        held_ = device.buttons;
    }

    void RecordInput::write(int bit, uint32_t until)
    {
        static const char *const names[16] = {"SELECT", "L3",  "R3", "START", "UP", "RIGHT", "DOWN",   "LEFT",
                                              "L2",     "R2",  "L1", "R1",    "TRIANGLE", "CIRCLE", "CROSS", "SQUARE"};
        const uint32_t frames = until > since_[bit] ? until - since_[bit] : 1u;
        std::fprintf(file_, "%s%u:%s/%u", any_ ? "," : "", since_[bit], names[bit], frames);
        std::fflush(file_);
        any_ = true;
    }

    void RecordInput::close()
    {
        if (!file_)
            return;
        for (int bit = 0; bit < 16; ++bit)
            if (held_ & (1u << bit))
                write(bit, last_ + 1u);
        std::fprintf(file_, "\n");
        std::fclose(file_);
        file_ = nullptr;
    }

    void LiveScriptInput::read(uint32_t frame, int player, PadInputState &out)
    {
        if (frame != lastFrame_)
        {
            lastFrame_ = frame;
            std::ifstream file(path_, std::ios::binary);
            if (file)
            {
                const std::string text{std::istreambuf_iterator<char>(file), {}};
                if (text != lastText_)
                {
                    ScriptInput candidate;
                    std::string error;
                    if (candidate.load(0, text, error))
                    {
                        script_ = std::move(candidate);
                        lastText_ = text;
                        origin_ = frame;
                        if (std::getenv("BOZO_TRACE_PAD"))
                            std::fprintf(stderr, "[pad] live script frame %u: %s\n", frame, text.c_str());
                    }
                }
            }
        }
        script_.read(frame - origin_, player, out);
    }

    // ---- libpad --------------------------------------------------------------------------------------------------

    namespace
    {
        PadState::Port *port(Libraries &l, Guest &g)
        {
            const uint32_t p = g.arg(0), s = g.arg(1);
            return p < 2 && s < 4 ? &l.pad.ports[p][s] : nullptr;
        }

        // A socket's controller: the pads in ports 1 and 2 are always there (idle when no player is on them: port 2's
        // behind a multitap); a multitap slot has one when its player has an input.
        PadInputState current(Libraries &l, int p, int s)
        {
            PadInputState st;
            const int player = padPlayer(p, s, l.pad.multitap, l.pad.multitapPort);
            if (player >= 0 && l.pad.input)
                l.pad.input->read(l.pad.scriptKey(l.framesEnded), player, st);
            st.connected = (s == 0 && (p == 0 || p == 1)) || (player >= 0 && st.connected);
            return st;
        }

        // A mode command (scePadSetMainMode, scePadEnterPressMode) keeps the pad busy (state 5, EXECCMD) in the frame
        // it is given and the next; it is stable (6) from the one after.
        bool busy(Libraries &l, PadState::Port &pt)
        {
            if (pt.busy && l.framesEnded > pt.commandFrame + 1)
                pt.busy = false;
            return pt.busy;
        }

        void command(Libraries &l, PadState::Port &pt)
        {
            pt.busy = true;
            pt.commandFrame = l.framesEnded;
        }

        // (29/12, bench: PS2X_PAD_RPC_TIMES="scePadInit:C,scePadPortOpen:C,...", A787) on the console these calls send
        // their requests to the IOP's padman (sceSifCallRpc, waiting for its answer): PCSX2's boot, its ten requests
        // between two of the game's steps, 2.7 M EE cycles, none here. Each call's wait, measured by the bench on the
        // reference (the request's SIF1 packet to its answer's SIF0 transfer, paired with the port's own calls): the
        // calling thread blocked that long, others running, as on the console
        void padRpcTime(Libraries &l, Guest &g, const char *name, int32_t result)
        {
            static const std::vector<std::pair<std::string, uint64_t>> times = [] {
                std::vector<std::pair<std::string, uint64_t>> v;
                const char *e = std::getenv("PS2X_PAD_RPC_TIMES");
                std::string s = e ? e : "";
                size_t at = 0;
                while (at < s.size())
                {
                    const size_t comma = s.find(',', at), end = comma == std::string::npos ? s.size() : comma;
                    const std::string item = s.substr(at, end - at);
                    const size_t colon = item.find(':');
                    if (colon != std::string::npos)
                        v.emplace_back(item.substr(0, colon), std::strtoull(item.c_str() + colon + 1, nullptr, 10));
                    at = end + 1;
                }
                return v;
            }();
            for (const auto &[n, cycles] : times)
                if (n == name && cycles)
                {
                    blockForCycles(l, g, cycles, result);
                    return;
                }
        }

        void init(Libraries &l, Guest &g)
        {
            l.pad.initialized = true;
            g.ret(1);
            padRpcTime(l, g, "scePadInit", 1);
        }

        void copyName(Guest &g, const char *const *names, uint32_t count)
        {
            const uint32_t i = g.arg(0);
            const std::string name = i < count ? names[i] : "";
            g.write(g.arg(1), name.c_str(), static_cast<uint32_t>(name.size() + 1));
        }

        void stateIntToStr(Libraries &, Guest &g)
        {
            static const char *const names[] = {"DISCONNECT", "", "FINDCTP1", "", "", "EXECCMD", "STABLE", "ERROR"};
            copyName(g, names, 8);
        }

        void reqIntToStr(Libraries &, Guest &g)
        {
            static const char *const names[] = {"COMPLETE", "FAILED", "BUSY", "ERROR"};
            copyName(g, names, 4);
        }

        void getDmaStr(Libraries &l, Guest &g)
        {
            const PadState::Port *pt = port(l, g);
            g.retU(pt && pt->open ? pt->dmaBuffer : 0);
        }

        void getFrameCount(Libraries &l, Guest &g)
        {
            const PadState::Port *pt = port(l, g);
            g.retU(pt && pt->open ? l.framesEnded : 0);
        }

        void setReqState(Libraries &l, Guest &g)
        {
            if (PadState::Port *pt = port(l, g))
                pt->reqState = g.sarg(2);
            g.ret(1);
        }

        void infoComb(Libraries &, Guest &g) { g.ret(0); }

        void setButtonInfo(Libraries &l, Guest &g)
        {
            if (PadState::Port *pt = port(l, g))
                command(l, *pt);
            g.ret(1);
        }

        void exitPressMode(Libraries &l, Guest &g)
        {
            if (PadState::Port *pt = port(l, g))
            {
                pt->pressureMode = false;
                command(l, *pt);
            }
            g.ret(1);
        }

        void setVrefParam(Libraries &, Guest &g) { g.ret(1); }
        void getPortMax(Libraries &, Guest &g) { g.ret(2); }
        void getModVersion(Libraries &, Guest &g) { g.ret(0x400); }
        void setWarningLevel(Libraries &, Guest &g) { g.ret(0); }

        // scePadPortOpen(port, slot, buffer): every slot opens (1), the multitap's too.
        void portOpen(Libraries &l, Guest &g)
        {
            if (PadState::Port *pt = port(l, g))
            {
                pt->open = true;
                pt->dmaBuffer = g.arg(2);
                pt->openFrame = static_cast<int64_t>(l.framesEnded);
                pt->modeFrame = -1;
            }
            g.ret(1);
            padRpcTime(l, g, "scePadPortOpen", 1);
        }

        void portClose(Libraries &l, Guest &g)
        {
            if (PadState::Port *pt = port(l, g))
                pt->open = false;
            g.ret(1);
        }

        void end(Libraries &l, Guest &g)
        {
            l.pad.initialized = false;
            g.ret(1);
        }

        // Whether `port` is the one the multitap is plugged in.
        bool multitapIn(const Libraries &l, uint32_t port) { return port == static_cast<uint32_t>(l.pad.multitapPort); }

        void getSlotMax(Libraries &l, Guest &g)
        {
            g.ret(multitapIn(l, g.arg(0)) && l.pad.multitap ? 4 : g.arg(0) <= 1u ? 1 : 0);
        }


        // (25/12, bench: PS2X_PAD_PCSX2=1, A419) the IOP pad driver as PCSX2 runs it, one command a frame: from the frame
        // after scePadPortOpen, a read (FINDPAD), ten frames of configuration (0x43, 0x45-0x4D, 0x43: the driver finding
        // the controller's modes), then reads (stable, digital); after scePadSetMainMode, three frames (0x43, 0x44, 0x43:
        // the mode changed), two reads in the new mode, and ten frames of configuration again. The states during the
        // configuration (2 then 5) are not measured: hypothesis (doc 14).
        bool pcsx2Pad()
        {
            static const bool on = [] { const char *e = std::getenv("PS2X_PAD_PCSX2"); return e && *e == '1'; }();
            return on;
        }
        // The driver's state for a port now: 1 finding the pad, 2 its first configuration, 5 a mode change or its
        // configuration after, 6 stable; `analog`: the mode the reads have.
        int32_t driverState(Libraries &l, const PadState::Port &pt, bool &analog)
        {
            const int64_t f = static_cast<int64_t>(l.framesEnded);
            analog = false;
            if (pt.openFrame < 0)
                return 6;
            const int64_t d = f - pt.openFrame;
            if (d < 2)
                return 1;
            if (d < 12)
                return 2;
            if (pt.modeFrame < 0 || f <= pt.modeFrame)
                return 6;
            const int64_t m = f - pt.modeFrame;
            analog = m > 3 ? pt.analog : false;
            if (m <= 3)
                return 5;
            if (m <= 5)
                return 6;
            if (m <= 15)
                return 5;
            return 6;
        }
        // scePadGetState(port, slot): 6 (stable), 5 (executing a command), 0 (nothing there: a slot without a multitap,
        // or a multitap slot whose player has no controller).
        void getState(Libraries &l, Guest &g)
        {
            PadState::Port *pt = port(l, g);
            if (!pt || !current(l, static_cast<int>(g.arg(0)), static_cast<int>(g.arg(1))).connected)
            {
                g.ret(0);
                return;
            }
            if (pcsx2Pad())
            {
                bool analog = false;
                g.ret(driverState(l, *pt, analog));
                return;
            }
            g.ret(busy(l, *pt) ? 5 : 6);
        }

        // scePadGetReqState: the last request completed (0), or what scePadSetReqState set.
        void getReqState(Libraries &l, Guest &g)
        {
            const PadState::Port *pt = port(l, g);
            g.ret(pt ? pt->reqState : 0);
        }

        // (25/12, bench: PS2X_EVENT_LOG=1) the pad library's mode calls with their frame, beside PCSX2's (doc 14: 0x47339C)
        void padEvent(const char *what, Guest &g, int32_t ret)
        {
            static const bool eventLog = [] { const char *v = std::getenv("PS2X_EVENT_LOG"); return v && *v == '1'; }();
            if (eventLog)
                std::fprintf(stderr, "[bench] event pad %s a0 %u a1 %u a2 %u a3 %u ret %d frame %llu\n", what, g.arg(0),
                             g.arg(1), g.arg(2), g.arg(3), ret, static_cast<unsigned long long>(bozo::g_benchFrame));
        }

        // scePadInfoMode(port, slot, term, offset): the current or extended ID (1, 2): 7 (DualShock 2, analog) once
        // scePadSetMainMode has set analog mode, 4 (digital) before; the mode table (4): its size at offset -1 (2),
        // then 4 and 7.
        void infoMode(Libraries &l, Guest &g)
        {
            PadState::Port *pt = port(l, g);
            const int32_t term = static_cast<int32_t>(g.arg(2)), offset = static_cast<int32_t>(g.arg(3));
            if (!pt)
            {
                g.ret(0);
                return;
            }
            bool analog = pt->analog && !busy(l, *pt);
            if (pcsx2Pad())
                driverState(l, *pt, analog);
            if (term == 1)
                padEvent("infomode", g, analog ? 7 : 4);
            switch (term)
            {
            case 1:
            case 2: g.ret(analog ? 7 : 4); break;
            case 3: g.ret(analog ? 1 : 0); break; // the current mode table entry
            case 4: g.ret(offset == -1 ? 2 : offset == 0 ? 4 : offset == 1 ? 7 : 0); break;
            default: g.ret(0); break;
            }
        }

        void setMainMode(Libraries &l, Guest &g)
        {
            padEvent("setmainmode", g, 1);
            if (PadState::Port *pt = port(l, g))
            {
                if (pcsx2Pad())
                {
                    // (A422: the game asks every frame until the reads are analog) a mode command is taken only from a
                    // stable pad, not while the driver is still finding it or busy with one
                    bool analogNow = false;
                    if (driverState(l, *pt, analogNow) != 6 || (pt->modeFrame >= 0 && analogNow == (g.arg(2) == 1)))
                    {
                        padEvent("setmainmode-refused", g, 0);
                        g.ret(0);
                        return;
                    }
                }
                pt->analog = g.arg(2) == 1;
                pt->locked = g.arg(3) == 3;
                pt->modeFrame = static_cast<int64_t>(l.framesEnded);
                command(l, *pt);
            }
            g.ret(1);
        }

        // scePadInfoAct(port, slot, actuator, term): two actuators (at actuator -1); their details are not asked.
        void infoAct(Libraries &, Guest &g) { g.ret(static_cast<int32_t>(g.arg(2)) == -1 ? 2 : 0); }

        void setActAlign(Libraries &l, Guest &g)
        {
            if (PadState::Port *pt = port(l, g))
                for (int i = 0; i < 6; ++i)
                    pt->align[i] = g.read8(g.arg(2) + static_cast<uint32_t>(i));
            g.ret(1);
        }

        void setActDirect(Libraries &l, Guest &g)
        {
            if (PadState::Port *pt = port(l, g))
            {
                for (int i = 0; i < 6; ++i)
                    pt->direct[i] = g.read8(g.arg(2) + static_cast<uint32_t>(i));
                // The motors the alignment gives each byte: 0 the small one (on / off), 1 the large one (0-255).
                const int player = padPlayer(static_cast<int>(g.arg(0)), static_cast<int>(g.arg(1)), l.pad.multitap,
                                             l.pad.multitapPort);
                if (l.pad.input && player >= 0)
                {
                    bool small = false;
                    uint8_t large = 0;
                    for (int i = 0; i < 6; ++i)
                    {
                        if (pt->align[i] == 0)
                            small = small || pt->direct[i] != 0;
                        else if (pt->align[i] == 1)
                            large = std::max(large, pt->direct[i]);
                    }
                    l.pad.input->rumble(player, small, large);
                }
            }
            g.ret(1);
        }

        void infoPressMode(Libraries &, Guest &g) { g.ret(1); }

        void enterPressMode(Libraries &l, Guest &g)
        {
            if (PadState::Port *pt = port(l, g))
            {
                pt->pressureMode = true;
                command(l, *pt);
            }
            g.ret(1);
        }

        // scePadRead(port, slot, data): the pad data (status 0, the mode ID, the buttons active low, then in analog
        // mode the sticks, in pressure mode the twelve pressures). Returns 1.
        void read(Libraries &l, Guest &g)
        {
            PadState::Port *pt = port(l, g);
            const PadInputState st = current(l, static_cast<int>(g.arg(0)), static_cast<int>(g.arg(1)));
            if (!pt || !st.connected)
            {
                g.ret(0);
                return;
            }
            ++l.pad.reads;
            ++l.pad.socketReads[g.arg(0)][g.arg(1)];
            if (g.arg(0) == 0u && g.arg(1) == 0u && app::debug::on(app::debug::latency, l.pad.measureLatency))
            {
                l.pad.lastReadNs = app::debug::nowNs();
                // The press to picture latency: the first read that sees a new button down takes the press waiting (the
                // frame being built: the one after the last ended).
                if ((st.buttons & ~l.pad.latencyButtons) != 0 && app::debug::pressNs.load(std::memory_order_relaxed) != 0 &&
                    app::debug::pressFrame.load(std::memory_order_relaxed) == 0)
                {
                    app::debug::pressReadNs.store(l.pad.lastReadNs, std::memory_order_relaxed);
                    app::debug::pressDoneNs.store(0, std::memory_order_relaxed);
                    app::debug::pressFrame.store(static_cast<uint64_t>(l.framesEnded) + 1u, std::memory_order_release);
                }
                l.pad.latencyButtons = static_cast<uint16_t>(st.buttons);
            }
            uint8_t d[20] = {};
            const uint16_t released = static_cast<uint16_t>(~st.buttons);
            d[0] = 0;
            d[2] = static_cast<uint8_t>(released);
            d[3] = static_cast<uint8_t>(released >> 8);
            uint32_t bytes = 4;
            d[1] = 0x41;
            bool readAnalog = pt->analog;
            if (pcsx2Pad() && driverState(l, *pt, readAnalog) != 6)
            {
                // (A419) no reading until the driver has the pad: PCSX2's 0x47339C stays 0 until then
                padEvent("read-notready", g, 0);
                g.ret(0);
                return;
            }
            if (readAnalog)
            {
                d[1] = pt->pressureMode ? 0x79 : 0x73;
                d[4] = st.rx;
                d[5] = st.ry;
                d[6] = st.lx;
                d[7] = st.ly;
                // (27/12, bench, A571: the game's pad buffer 0x4733a4 0x7f7f7f7f in PCSX2, 0x80808080 here, at the
                // boot already) PCSX2's DualShock 2 has its sticks at rest at 0x7f (Pad::ANALOG_NEUTRAL_POSITION,
                // PadTypes.h), the port at 0x80: with PS2X_PAD_PCSX2 a stick at rest reads as PCSX2's
                if (pcsx2Pad())
                    for (int i = 4; i < 8; ++i)
                        if (d[i] == 0x80u)
                            d[i] = 0x7fu;
                bytes = 8;
                if (pt->pressureMode)
                {
                    for (int i = 0; i < 12; ++i)
                        d[8 + i] = st.pressure[static_cast<size_t>(i)];
                    bytes = 20;
                }
            }
            g.write(g.arg(2), d, bytes);
            {
                // (31/12, rule 26: the pad's buffer and the read's call found by hand, 15/12) the game's call site and
                // buffer of each new (caller, buffer) pair of scePadRead, for autostate.py's pad and padread lines
                static const bool padLog = [] { const char *v = std::getenv("PS2X_KERNEL_LOG"); return v && *v; }();
                static uint64_t seen[8] = {};
                const uint64_t key = (static_cast<uint64_t>(g.context()->r[31].uw[0]) << 32) | g.arg(2);
                if (padLog && g.arg(0) == 0u && g.arg(1) == 0u)
                {
                    bool found = false;
                    for (uint64_t &k : seen)
                        if (k == key || k == 0)
                        {
                            found = k == key;
                            if (!found)
                                k = key;
                            break;
                        }
                    if (!found)
                        std::fprintf(stderr, "[bench] padread call %#x buffer %#x bytes %u frame %llu\n",
                                     g.context()->r[31].uw[0] - 8u, g.arg(2), bytes,
                                     static_cast<unsigned long long>(bozo::g_benchFrame));
                }
            }
            {
                static uint8_t lastMode[8] = {};
                const uint32_t k = (g.arg(0) & 3) * 2 + (g.arg(1) & 1);
                if (lastMode[k] != d[1])
                {
                    lastMode[k] = d[1];
                    padEvent("readmode", g, d[1]);
                }
            }
            g.ret(1);
        }

        // libmtap: one multitap, in PadState::multitapPort. sceMtapGetModVersion: MTAPMAN 3.0, the major version sceMtapInit
        // expects.
        void mtapInit(Libraries &, Guest &g) { g.ret(1); }
        void mtapPortOpen(Libraries &l, Guest &g)
        {
            const bool open = l.pad.multitapAttached && multitapIn(l, g.arg(0));
            if (open)
                l.pad.multitap = true;
            g.ret(open ? 1 : 0);
        }
        void mtapPortClose(Libraries &l, Guest &g)
        {
            if (multitapIn(l, g.arg(0)))
                l.pad.multitap = false;
            g.ret(1);
        }
        void mtapGetConnection(Libraries &l, Guest &g) { g.ret(multitapIn(l, g.arg(0)) && l.pad.multitap ? 1 : 0); }
        void mtapChangeThreadPriority(Libraries &, Guest &g) { g.ret(1); }
        void mtapGetModVersion(Libraries &, Guest &g) { g.ret(0x0300); }
    }

    void addPad(std::vector<Function> &out)
    {
        out.push_back({"sceMtapInit", kPad, mtapInit});
        out.push_back({"sceMtapPortOpen", kPad, mtapPortOpen});
        out.push_back({"sceMtapPortClose", kPad, mtapPortClose});
        out.push_back({"sceMtapGetConnection", kPad, mtapGetConnection});
        out.push_back({"sceMtapChangeThreadPriority", kPad, mtapChangeThreadPriority});
        out.push_back({"sceMtapGetModVersion", kPad, mtapGetModVersion});
        out.push_back({"scePadInit", kPad, init});
        out.push_back({"scePadInit2", kPad, init});
        out.push_back({"scePadStateIntToStr", kPad, stateIntToStr});
        out.push_back({"scePadReqIntToStr", kPad, reqIntToStr});
        out.push_back({"scePadGetDmaStr", kPad, getDmaStr});
        out.push_back({"scePadGetFrameCount", kPad, getFrameCount});
        out.push_back({"scePadSetReqState", kPad, setReqState});
        out.push_back({"scePadInfoComb", kPad, infoComb});
        out.push_back({"scePadSetButtonInfo", kPad, setButtonInfo});
        out.push_back({"scePadExitPressMode", kPad, exitPressMode});
        out.push_back({"scePadSetVrefParam", kPad, setVrefParam});
        out.push_back({"scePadGetPortMax", kPad, getPortMax});
        out.push_back({"scePadGetModVersion", kPad, getModVersion});
        out.push_back({"scePadSetWarningLevel", kPad, setWarningLevel});
        out.push_back({"scePadPortOpen", kPad, portOpen});
        out.push_back({"scePadPortClose", kPad, portClose});
        out.push_back({"scePadEnd", kPad, end});
        out.push_back({"scePadGetSlotMax", kPad, getSlotMax});
        out.push_back({"scePadGetState", kPad, getState});
        out.push_back({"scePadGetReqState", kPad, getReqState});
        out.push_back({"scePadInfoMode", kPad, infoMode});
        out.push_back({"scePadSetMainMode", kPad, setMainMode});
        out.push_back({"scePadInfoAct", kPad, infoAct});
        out.push_back({"scePadSetActAlign", kPad, setActAlign});
        out.push_back({"scePadSetActDirect", kPad, setActDirect});
        out.push_back({"scePadInfoPressMode", kPad, infoPressMode});
        out.push_back({"scePadEnterPressMode", kPad, enterPressMode});
        out.push_back({"scePadRead", kPad, read});
    }
}

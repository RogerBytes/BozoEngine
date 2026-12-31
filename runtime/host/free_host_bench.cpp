// SPDX-License-Identifier: MIT
// (31/12, the bench's seam: TheBozos/BozoEngine issue #441) The free host's part that only the comparison bench uses:
// its settings at the start, the IOP it attaches, its watches, dumps and save states at each frame's end. Built only
// with BOZO_BENCH; a player's build has the empty inline versions in free_host.h.
#include "bozo/host/free_host.h"
#include "bozo/bench_seam.h"
#include "bozo/bench_env.h"
#include "bozo/ops_mem.h"
#include "bozo/render/renderer.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace bozo::host
{
    namespace
    {
        // PS2X_NO_NATIVE=<libraries> (the bench): the libraries left to the game's own code, as a mask
        uint32_t noNativeLibrariesOf()
        {
            static const uint32_t mask = [] {
                uint32_t m = 0;
                if (const char *e = bench::env("PS2X_NO_NATIVE"))
                    if (!libs::parseLibraries(e, m))
                        m = 0;
                return m;
            }();
            return mask;
        }
    }

    namespace
    {
        // (29/12, the bench) PS2X_PCSX2_LIKE=1: every rule of the engine that imitates PCSX2 on at once, each one still
        // set apart when given (=0 turns one off: the bench's known causes). Off, the game keeps its own speed-ups
        // (loads at the PC's pace, native libraries): nothing here runs. A new rule is added to this list when made.
        void applyPcsx2Like()
        {
            const char *on = bench::env("PS2X_PCSX2_LIKE");
            if (!on || *on != '1')
                return;
            static const char *const kRules[] = {
                "PS2X_PS2_IDS",          "PS2X_SYNCV_AT_VBLANK", "PS2X_SYNCV_INSTALL_PENDING", "PS2X_EE_DI",
                "PS2X_FIELD_UNSET_60",   "PS2X_FIELD_RATE_KEEP", "PS2X_NO_FRAME_PAD",     "PS2X_SYNCV_WAIT",
                "PS2X_VBLANK_PCSX2",     "PS2X_HSYNC_PCSX2",     "PS2X_SIF_DMA_TIMED",    "PS2X_CD_WAIT_PCSX2"};  // (31/12, A949-A951) PS2X_KERNEL_TIMED not in it: worse (first difference at vsync 433)
            for (const char *rule : kRules)
            {
                if (std::getenv(rule))
                    continue;
#ifdef _WIN32
                _putenv_s(rule, "1");
#else
                setenv(rule, "1", 0);
#endif
            }
            std::fprintf(stderr, "[bench] PS2X_PCSX2_LIKE: the rules that imitate PCSX2 on\n");
        }
        // at the program's start, before main: every rule's first read (the kernel's, the libraries') comes after
        [[maybe_unused]] const bool s_pcsx2Like = (applyPcsx2Like(), true);
    }

    // the libraries PS2X_NO_NATIVE leaves to the game's own code, as a mask
    uint32_t benchNoNativeLibraries() { return noNativeLibrariesOf(); }

    void FreeHost::benchEndOfFrame()
    {
        // PS2X_VBLANK_LOG=1 (the bench, tools/bench): each frame's end with the vblanks the kernel counted by then (the
        // console's time, what the game's animations follow), read only: the bench lines the port's frames up on
        // PCSX2's by that time. Off by default.
        static const bool vblankLog = [] { const char *v = bench::env("PS2X_VBLANK_LOG"); return v && *v == '1'; }();
        if (vblankLog)
            std::fprintf(stderr, "[bench] frame %llu vblanks %llu\n", static_cast<unsigned long long>(stats_.frames),
                         static_cast<unsigned long long>(d_->kernel().vblankCount()));
        // PS2X_WATCH=<address>[,<address>...] (hexadecimal; the bench, tools/bench): these 32-bit words of the game's
        // memory at each frame's end, read only ("[bench] frame N watch 0xADDRESS=0xVALUE ..."): the game's state set
        // beside PCSX2's (its random state, a menu's cursor). PS2X_POKE=<frame>:<address>=<value>[,...] (frame decimal,
        // address and value hexadecimal): written into the game's memory at the end of that frame (the bench: a state
        // given as PCSX2 had it, a play recorded there replayed here). Nothing without them.
        static const std::vector<uint32_t> watchAt = [] {
            std::vector<uint32_t> at;
            if (const char *e = bench::env("PS2X_WATCH"))
                for (const char *p = e; *p;)
                {
                    char *end = nullptr;
                    const unsigned long a = std::strtoul(p, &end, 16);
                    if (end == p)
                        break;
                    at.push_back(static_cast<uint32_t>(a) & (kRamSize - 4));
                    p = *end == ',' ? end + 1 : end;
                }
            return at;
        }();
        struct Poke { uint64_t frame; uint32_t address, value; };
        static const std::vector<Poke> pokes = [] {
            std::vector<Poke> out;
            if (const char *e = bench::env("PS2X_POKE"))
                for (const char *p = e; *p;)
                {
                    char *end = nullptr;
                    Poke k{};
                    k.frame = std::strtoull(p, &end, 10);
                    if (end == p || *end != ':')
                        break;
                    k.address = static_cast<uint32_t>(std::strtoul(end + 1, &end, 16)) & (kRamSize - 4);
                    if (*end != '=')
                        break;
                    k.value = static_cast<uint32_t>(std::strtoul(end + 1, &end, 16));
                    out.push_back(k);
                    p = *end == ',' ? end + 1 : end;
                }
            std::sort(out.begin(), out.end(), [](const Poke &a, const Poke &b) { return a.frame < b.frame; });
            return out;
        }();
        static size_t pokeNext = 0;
        if (!watchAt.empty() || pokeNext < pokes.size())
        {
            uint8_t *mem = d_->runtime().memory.ram();
            while (pokeNext < pokes.size() && stats_.frames >= pokes[pokeNext].frame)
            {
                const Poke &k = pokes[pokeNext++];
                uint32_t before = 0;
                std::memcpy(&before, mem + k.address, 4);
                std::memcpy(mem + k.address, &k.value, 4);
                std::fprintf(stderr, "[bench] frame %llu poke 0x%08x=0x%08x (was 0x%08x)\n",
                             static_cast<unsigned long long>(stats_.frames), k.address, k.value, before);
            }
            // PS2X_WATCH_FRAMES=<first>-<last>[,...] (the bench): the watched words written on these frames only (a
            // line of hundreds of words at every frame slowed the port down to a few frames a second).
            static const std::vector<std::pair<uint64_t, uint64_t>> watchFrames = [] {
                std::vector<std::pair<uint64_t, uint64_t>> out;
                if (const char *e = bench::env("PS2X_WATCH_FRAMES"))
                    for (const char *p = e; *p;)
                    {
                        char *end = nullptr;
                        const uint64_t a = std::strtoull(p, &end, 10);
                        if (end == p)
                            break;
                        uint64_t b = a;
                        if (*end == '-')
                            b = std::strtoull(end + 1, &end, 10);
                        out.emplace_back(a, b);
                        p = *end == ',' ? end + 1 : end;
                    }
                return out;
            }();
            const bool watchNow = watchFrames.empty() ||
                                  std::any_of(watchFrames.begin(), watchFrames.end(), [&](const auto &r) {
                                      return stats_.frames >= r.first && stats_.frames <= r.second;
                                  });
            if (!watchAt.empty() && watchNow)
            {
                std::string line = std::format("[bench] frame {} watch", stats_.frames);
                for (const uint32_t a : watchAt)
                {
                    uint32_t v = 0;
                    std::memcpy(&v, mem + a, 4);
                    line += std::format(" 0x{:08x}=0x{:08x}", a, v);
                }
                std::fprintf(stderr, "%s\n", line.c_str());
            }
        }
        // PS2X_RAND_STATE=1 (the bench, tools/bench): the native rand's state (libs::Rand, the port's answer to the
        // game's rand: kept here, not in the game's memory, whose copy stays at 1) at each frame's end, read only
        // ("[bench] frame N rand 0x<state>"): given to PCSX2 in the game's memory as the port has it. Nothing without it.
        static const bool randStateLog = [] { const char *v = bench::env("PS2X_RAND_STATE"); return v && *v == '1'; }();
        if (randStateLog)
            std::fprintf(stderr, "[bench] frame %llu rand 0x%016llx\n", static_cast<unsigned long long>(stats_.frames),
                         static_cast<unsigned long long>(libraries().rand.state));
        // PS2X_RAND_POKE=<frame>:<state>[,...] (frame decimal, state hexadecimal; the bench): the native rand's state
        // set at the end of that frame (what the game draws from changed on purpose, to find when a draw is made).
        struct RandPoke { uint64_t frame, state; };
        static const std::vector<RandPoke> randPokes = [] {
            std::vector<RandPoke> out;
            if (const char *e = bench::env("PS2X_RAND_POKE"))
                for (const char *p = e; *p;)
                {
                    char *end = nullptr;
                    RandPoke k{};
                    k.frame = std::strtoull(p, &end, 10);
                    if (end == p || *end != ':')
                        break;
                    k.state = std::strtoull(end + 1, &end, 16);
                    out.push_back(k);
                    p = *end == ',' ? end + 1 : end;
                }
            std::sort(out.begin(), out.end(), [](const RandPoke &a, const RandPoke &b) { return a.frame < b.frame; });
            return out;
        }();
        static size_t randPokeNext = 0;
        while (randPokeNext < randPokes.size() && stats_.frames >= randPokes[randPokeNext].frame)
        {
            const RandPoke &k = randPokes[randPokeNext++];
            std::fprintf(stderr, "[bench] frame %llu rand poke 0x%016llx (was 0x%016llx)\n",
                         static_cast<unsigned long long>(stats_.frames), static_cast<unsigned long long>(k.state),
                         static_cast<unsigned long long>(libraries().rand.state));
            libraries().rand.state = k.state;
        }
        // PS2X_CLOCK_DRIFT=<frame>:<cycles> (decimal; the bench, tools/bench): from the end of that frame on, that many
        // EE cycles more at each frame's end in what the game reads of the console's clocks (the timers' counts, COP0
        // Count): its time measured runs ahead, its logic's own clock (vblanks, alarms) unchanged. A difference with
        // PCSX2 whose words the port changes under it is the game's clock's doing (the bench's clock check). Nothing
        // without it.
        // (cycles signed: a negative drift, the clock read running behind; still growing, a frame being ~5.9 M cycles)
        static const std::pair<uint64_t, int64_t> clockDrift = [] {
            std::pair<uint64_t, int64_t> out{0, 0};
            if (const char *e = bench::env("PS2X_CLOCK_DRIFT"))
            {
                char *end = nullptr;
                out.first = std::strtoull(e, &end, 10);
                out.second = end && *end == ':' ? std::strtoll(end + 1, nullptr, 10) : 0;
            }
            return out;
        }();
        if (clockDrift.second && stats_.frames >= clockDrift.first)
            d_->addClockOffset(clockDrift.second);
        // PS2X_WATCH_RANGES=<address>:<bytes>[,...] (hexadecimal; the bench): these bytes of the game's memory at each
        // frame's end, read only, as one hexadecimal run per range ("[bench] frame N range 0xADDRESS <hex>"); with
        // PS2X_WATCH_FRAMES, on those frames only. Cheaper than PS2X_WATCH for a block (a random state of 2.7 KB).
        struct WatchRange { uint32_t address, bytes; };
        static const std::vector<WatchRange> watchRanges = [] {
            std::vector<WatchRange> out;
            if (const char *e = bench::env("PS2X_WATCH_RANGES"))
                for (const char *p = e; *p;)
                {
                    char *end = nullptr;
                    WatchRange r{};
                    r.address = static_cast<uint32_t>(std::strtoul(p, &end, 16)) & (kRamSize - 1);
                    if (end == p || *end != ':')
                        break;
                    r.bytes = static_cast<uint32_t>(std::strtoul(end + 1, &end, 16));
                    if (r.address + r.bytes > kRamSize)
                        r.bytes = kRamSize - r.address;
                    out.push_back(r);
                    p = *end == ',' ? end + 1 : end;
                }
            return out;
        }();
        if (!watchRanges.empty())
        {
            static const std::vector<std::pair<uint64_t, uint64_t>> rangeFrames = [] {
                std::vector<std::pair<uint64_t, uint64_t>> out;
                if (const char *e = bench::env("PS2X_WATCH_FRAMES"))
                    for (const char *p = e; *p;)
                    {
                        char *end = nullptr;
                        const uint64_t a = std::strtoull(p, &end, 10);
                        if (end == p)
                            break;
                        uint64_t b = a;
                        if (*end == '-')
                            b = std::strtoull(end + 1, &end, 10);
                        out.emplace_back(a, b);
                        p = *end == ',' ? end + 1 : end;
                    }
                return out;
            }();
            const bool now = rangeFrames.empty() || std::any_of(rangeFrames.begin(), rangeFrames.end(), [&](const auto &r) {
                                 return stats_.frames >= r.first && stats_.frames <= r.second;
                             });
            if (now)
            {
                static const char digits[] = "0123456789abcdef";
                const uint8_t *mem = d_->runtime().memory.ram();
                std::string line;
                for (const WatchRange &r : watchRanges)
                {
                    line.assign(std::format("[bench] frame {} range 0x{:08x} ", stats_.frames, r.address));
                    line.reserve(line.size() + 2 * r.bytes + 1);
                    for (uint32_t i = 0; i < r.bytes; ++i)
                    {
                        line.push_back(digits[mem[r.address + i] >> 4]);
                        line.push_back(digits[mem[r.address + i] & 15]);
                    }
                    line.push_back('\n');
                    std::fwrite(line.data(), 1, line.size(), stderr);
                }
            }
        }
        // (19/12, the cause tracing's control, test 911: a word poked at a frame's end missing from that frame's dump,
        // taken before the pokes) after the pokes and the watches: the memory the watches report
        // PS2X_RAM_DUMP=<frame>[,<frame>...] (the bench, tools/bench: the game's memory set beside PCSX2's at the same
        // moment): the EE's main memory (32 MiB, laid out as on the console) written raw when each of these frames ends,
        // to PS2X_RAM_DUMP_DIR/ram_<frame>.bin (the current folder without it).
        static const std::vector<uint64_t> ramDumpAt = [] {
            std::vector<uint64_t> at;
            if (const char *e = bench::env("PS2X_RAM_DUMP"))
                for (const char *p = e; *p;)
                {
                    char *end = nullptr;
                    const uint64_t f = std::strtoull(p, &end, 10);
                    if (end == p)
                        break;
                    at.push_back(f);
                    p = *end == ',' ? end + 1 : end;
                }
            std::sort(at.begin(), at.end());
            at.erase(std::unique(at.begin(), at.end()), at.end());
            return at;
        }();
        static size_t ramDumpNext = 0;
        while (ramDumpNext < ramDumpAt.size() && stats_.frames >= ramDumpAt[ramDumpNext])
        {
            const uint64_t asked = ramDumpAt[ramDumpNext++];
            const char *dir = bench::env("PS2X_RAM_DUMP_DIR");
            const std::string name = std::format("{}ram_{}.bin", dir && *dir ? std::string(dir) + "/" : std::string(), asked);
            bool written = false;
            if (std::FILE *f = std::fopen(name.c_str(), "wb"))
            {
                written = std::fwrite(d_->runtime().memory.ram(), 1, kRamSize, f) == kRamSize;
                written = std::fclose(f) == 0 && written;
            }
            std::fprintf(stderr, "[bench] ram frame %llu (asked %llu): %s%s\n", static_cast<unsigned long long>(stats_.frames),
                         static_cast<unsigned long long>(asked), name.c_str(), written ? "" : " NOT WRITTEN");
            // (20/12, A1d) the scratchpad (16 KB) beside it: scratch_<frame>.bin, set beside PCSX2's (its PINE op 0x36)
            const std::string sname = std::format("{}scratch_{}.bin", dir && *dir ? std::string(dir) + "/" : std::string(), asked);
            if (std::FILE *f = std::fopen(sname.c_str(), "wb"))
            {
                std::fwrite(d_->runtime().memory.scratchpad(), 1, 0x4000, f);
                std::fclose(f);
            }
        }
    }

    void FreeHost::benchFrameSave()
    {
        // (29/12, the bench: a tracing starts near its difference) PS2X_SAVE_STATE_EVERY=N with PS2X_SAVE_STATE_DIR: the
        // state every N frames ended, as <dir>/frame_F.bin
        {
            static const uint64_t every = [] { const char *e = bench::env("PS2X_SAVE_STATE_EVERY"); return e && *e ? std::strtoull(e, nullptr, 10) : 0ull; }();
            static const std::string dir = [] { const char *e = bench::env("PS2X_SAVE_STATE_DIR"); return std::string(e ? e : ""); }();
            if (every && !dir.empty() && stats_.frames % every == 0)
                requestSave(dir + "/frame_" + std::to_string(stats_.frames) + ".bin");
        }
    }

    void FreeHost::benchSetUp()
    {
        // (30/12, bench, A859) PS2X_STALL_FIELDS=<n>: the stall's length (0: never), for the game's own film player,
        // whose film (2 112 fields, the intro 14 600) ends no frame of the port's
        if (const char *e = bench::env("PS2X_STALL_FIELDS"); e && *e)
            opt_.stallFields = static_cast<uint32_t>(std::strtoul(e, nullptr, 10));
        // (29/12, bench: PS2X_SYNCV_WAIT=1, in PS2X_PCSX2_LIKE; A832) sceGsSyncV waits for the next vblank, as libgraph's
        // does on the console: SC3 calls it 3 times at its start, PCSX2's game waited ~2.5 fields there (1.8 M IOP
        // cycles before its bind to 0x80000001); answered at once (and the frames no longer filled to a field) the
        // port ran 2.4 fields ahead, its DI section over vsync 158's vblank
        if (const char *e = bench::env("PS2X_SYNCV_WAIT"); e && *e == '1')
            libs_.syncVWaitsForVblank = true;
        // (29/12, bench: PS2X_WATCH_AT_VBLANK=1 with PS2X_WATCH) the watched words at each vblank's start, before its
        // handlers ("[bench] vblank N frame F watch 0xA=0xV ..."): the port's fields beside PCSX2's vsyncs, a port frame
        // of a load spanning several (A755: the game's counter 2 -> 12 in the port's frame 3)
        if (const char *e = bench::env("PS2X_WATCH_AT_VBLANK"); e && *e == '1')
        {
            static FreeHost *self = nullptr;
            self = this;
            // (29/12, A830) written at the vblank's END: PCSX2 counts its frames at VSyncEnd (Counters.cpp), its frame v
            // ends after vsync v's start and its handlers (SC3's vblank handler bumps 0x473e08 there: PCSX2's frame 148
            // ends with 2, the port's start of vblank 66 showed 1, the handler not run yet). The vblank's number: the
            // starts so far, as before.
            {
                static char buffer[1 << 20];
                std::setvbuf(stderr, buffer, _IOFBF, sizeof buffer);
            }
            ee::Kernel::benchVblankEndHook = [] {
                const uint64_t vblank = self && self->d_ ? self->d_->kernel().vblankCount() : 0;
                static const std::vector<uint32_t> at = [] {
                    std::vector<uint32_t> v;
                    if (const char *w = bench::env("PS2X_WATCH"))
                        for (const char *p = w; *p;)
                        {
                            char *end = nullptr;
                            const unsigned long a = std::strtoul(p, &end, 16);
                            if (end == p)
                                break;
                            v.push_back(static_cast<uint32_t>(a) & 0x1FFFFFCu);
                            p = *end == ',' ? end + 1 : end;
                        }
                    return v;
                }();
                if (!self || !self->d_)
                    return;
                const uint8_t *ram = self->d_->runtime().memory.ram();
                std::string line = "[bench] vblank " + std::to_string(vblank) + " frame " +
                                   std::to_string(self->stats_.frames) + " watch";
                char buf[40];
                for (uint32_t a : at)
                {
                    uint32_t val = 0;
                    std::memcpy(&val, ram + a, 4);
                    std::snprintf(buf, sizeof buf, " 0x%x=0x%x", a, val);
                    line += buf;
                }
                // (30/12, bench: a difference made on purpose, to test the bench's tracing) PS2X_POKE=<addr>:<value>@<vblank>
                // (hex address and value, decimal vblank): the game's word written at that vblank's end, once
                {
                    static const auto poke = [] {
                        struct
                        {
                            uint32_t addr = 0, value = 0;
                            uint64_t at = 0;
                            bool on = false;
                        } r;
                        if (const char *e = bench::env("PS2X_POKE"); e && *e)
                        {
                            char *end = nullptr;
                            r.addr = static_cast<uint32_t>(std::strtoul(e, &end, 16)) & 0x1FFFFFCu;
                            if (*end == ':')
                                r.value = static_cast<uint32_t>(std::strtoul(end + 1, &end, 16));
                            if (*end == '@')
                                r.at = std::strtoull(end + 1, &end, 10), r.on = true;
                        }
                        return r;
                    }();
                    if (poke.on && vblank == poke.at)
                    {
                        std::memcpy(self->d_->runtime().memory.ram() + poke.addr, &poke.value, 4);
                        std::fprintf(stderr, "[bench] poke: 0x%x = 0x%x at vblank %llu (PS2X_POKE)\n", poke.addr, poke.value,
                                     static_cast<unsigned long long>(vblank));
                    }
                }
                // (30/12, bench, A883: the follow's states by frames ended, none during a film, the cause's passes run
                // through a whole film from the last one) PS2X_SAVE_STATE_EVERY_VBLANKS=N with PS2X_SAVE_STATE_DIR: a
                // state asked every N vblanks, as <dir>/frame_F_v_V.bin (taken at the next safe point)
                {
                    static const uint64_t everyV = [] {
                        const char *e = bench::env("PS2X_SAVE_STATE_EVERY_VBLANKS");
                        return e && *e ? std::strtoull(e, nullptr, 10) : 0ull;
                    }();
                    static const std::string stateDir = [] {
                        const char *e = bench::env("PS2X_SAVE_STATE_DIR");
                        return std::string(e ? e : "");
                    }();
                    if (everyV && !stateDir.empty() && vblank && vblank % everyV == 0)
                        self->requestSave(stateDir + "/frame_" + std::to_string(self->stats_.frames) + "_v_" +
                                          std::to_string(vblank) + ".bin");
                }
                // (30/12, A873) the renderer's publishes so far: the sheets' captures by moment (PS2X_CAPTURE_PUBLISHES)
                line += " pub " + std::to_string(render::Renderer::instance().publishes());
                std::fprintf(stderr, "%s\n", line.c_str());
                // (30/12, bench) PS2X_CAPTURE_AT_WORD=<address>:<value,...> (hex): the window's picture at the first
                // vblank end where the word holds each value (counter_<value>.png in PS2X_CAPTURE_AT_DIR), the game held
                // there until it is written (the sheets taken in the follow's own pass). The host's wait only: nothing
                // of the console's time moves meanwhile.
                static const auto asked = [] {
                    std::pair<uint32_t, std::set<uint32_t>> r{0, {}};
                    const char *e = bench::env("PS2X_CAPTURE_AT_WORD");
                    if (!e || !*e)
                        return r;
                    char *end = nullptr;
                    r.first = static_cast<uint32_t>(std::strtoul(e, &end, 16)) & 0x1FFFFFCu;
                    for (const char *p = (*end == ':') ? end + 1 : end; *p;)
                    {
                        char *e2 = nullptr;
                        const unsigned long v = std::strtoul(p, &e2, 16);
                        if (e2 == p)
                            break;
                        r.second.insert(static_cast<uint32_t>(v));
                        p = *e2 == ',' ? e2 + 1 : e2;
                    }
                    return r;
                }();
                static std::set<uint32_t> taken;
                static uint64_t asks = 0;
                if (!asked.second.empty())
                {
                    uint32_t val = 0;
                    std::memcpy(&val, ram + asked.first, 4);
                    if (asked.second.count(val) && taken.insert(val).second)
                    {
                        render::Renderer &r = render::Renderer::instance();
                        std::snprintf(r.benchCaptureName, sizeof r.benchCaptureName, "counter_%x.png", val);
                        r.benchCaptureAsk.store(++asks, std::memory_order_release);
                        const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                        while (r.benchCaptureMade.load(std::memory_order_acquire) != asks &&
                               std::chrono::steady_clock::now() < limit)
                            std::this_thread::sleep_for(std::chrono::microseconds(200));
                        std::fprintf(stderr, "[bench] capture: counter 0x%x at vblank %llu, %llu published: %s\n", val,
                                     static_cast<unsigned long long>(vblank),
                                     static_cast<unsigned long long>(r.publishes()),
                                     r.benchCaptureMade.load(std::memory_order_acquire) == asks ? "taken" : "NOT TAKEN (5 s)");
                    }
                }
                // (30/12, A858: 98.6% of the game thread in WriteFile, a write per line of the bench's logs under Wine)
                // stderr buffered once the watch runs, written out at each vblank's end
                std::fflush(stderr);
            };
        }
        if (const char *clock = bench::env("PS2X_PAD_CLOCK"); clock && *clock)
        {
            libs_.pad.clockOn = true;
            libs_.pad.clockAddress = static_cast<uint32_t>(std::strtoul(clock, nullptr, 16)) & 0x1FFFFFCu;
            std::fprintf(stderr, "[bench] pad script keyed by the game word 0x%08x\n", libs_.pad.clockAddress);
        }
    }

    void FreeHost::benchAttachIop(ee::Dispatcher &d)
    {
        // PS2X_BENCH_IOP=<BIOS image> (the bench only, through its seam: bozo/bench_seam.h; nothing in a player's build):
        // the game's SIF talks to an IOP booted from that BIOS
        bench::IopHost iopHost;
        iopHost.dmacStatus = [this](uint32_t channel) { libs_.io.stat |= 1u << channel; };
        iopHost.disc = [this] {
            bench::IopDisc disc;
            std::string error;
            if (!libs_.cd.disc.isOpen() && !libs_.cd.imagePath.empty())
                libs_.cd.disc.open(libs_.cd.imagePath, error);
            if (!libs_.cd.disc.isOpen())
                return disc;
            disc.sectors = libs_.cd.disc.sectors();
            uint32_t layer1 = 0;
            if (libs_.cd.disc.layer1Start(layer1))
            {
                disc.dualType = 1;
                disc.layer1Start = layer1;
            }
            disc.read = [this](uint32_t lsn, uint8_t *out) { return libs_.cd.disc.read(lsn, 1, out); };
            // where the BIOS left the drive: the sector after the boot ELF named by SYSTEM.CNF's BOOT2
            uint32_t lbn = 0, bytes = 0;
            if (libs_.cd.disc.findFile("SYSTEM.CNF", lbn, bytes) && bytes && bytes < 4096)
            {
                std::vector<uint8_t> cnf((bytes + 2047u) / 2048u * 2048u, 0);
                libs_.cd.disc.read(lbn, static_cast<uint32_t>(cnf.size() / 2048u), cnf.data());
                const std::string text(cnf.begin(), cnf.begin() + bytes);
                const size_t boot = text.find("BOOT2");
                const size_t colon = boot == std::string::npos ? boot : text.find(':', boot);
                if (colon != std::string::npos)
                {
                    size_t end = text.find_first_of("\r\n", colon);
                    std::string path = text.substr(colon + 1, end == std::string::npos ? end : end - colon - 1);
                    while (!path.empty() && (path.front() == '\\' || path.front() == '/' || path.front() == ' '))
                        path.erase(path.begin());
                    uint32_t elfLbn = 0, elfBytes = 0;
                    if (libs_.cd.disc.findFile(path, elfLbn, elfBytes))
                        disc.bootEnd = elfLbn + (elfBytes + 2047u) / 2048u;
                    std::fprintf(stderr, "[bench-iop] boot ELF %s: sectors %u to %u (the drive starts after it)\n",
                                 path.c_str(), elfLbn, disc.bootEnd);
                }
            }
            return disc;
        };
        iopHost.pad = [this] {
            // the pad in port 1 from the bench's input (the pad script), at the game frames ended
            bench::IopPad p;
            if (libs_.pad.input)
            {
                libs::PadInputState st;
                libs_.pad.input->read(libs_.pad.scriptKey(libs_.framesEnded), 0, st);
                p.buttons = st.buttons;
                p.rx = st.rx;
                p.ry = st.ry;
                p.lx = st.lx;
                p.ly = st.ly;
                p.pressure = st.pressure;
            }
            return p;
        };
        if (std::optional<bench::IopAttached> iop = bench::attachIop(d, std::move(iopHost)))
        {
            // the console's standard from its BIOS: libgraph's default mode (sceGsResetGraph mode 0), PAL on a PAL
            // console (29/12, A826: SC3 PAL asks mode 0; the port took NTSC's 59.94 Hz fields, PCSX2 PAL's 50)
            libs_.palConsole = iop->palConsole;
            // (30/12, A864: the language PCSX2's console has, read from its NVM; the port's own 1 made the game read its
            // texts at another place on the disc) the OSD settings from the same NVM, as PCSX2 gives them
            d.osdConfig = iop->osdConfig;
            std::fprintf(stderr, "[bench] the OSD settings from the console's NVM: 0x%08x (language %u, screen %u)\n",
                         d.osdConfig, (d.osdConfig >> 16) & 0x1Fu, (d.osdConfig >> 1) & 3u);
            // its whole state in the save states (the bench's port states start a tracing near its difference)
            sections_.add(std::move(iop->section));
            // (30/12, bench: PS2X_BOOT_CLOCK=<cycles>; A919-A922) the console's clocks as they stand when the game
            // starts: its BIOS ran before it (T3 counting lines, COP0 Count), the port's EE starts at the game. The
            // cycles before the game, measured on PCSX2 by the bench (boot_clock.txt), added to what the game reads of
            // the clocks (the same offset PS2X_CLOCK_DRIFT moves)
            if (const char *e = bench::env("PS2X_BOOT_CLOCK"); e && *e)
            {
                const int64_t boot = std::strtoll(e, nullptr, 10);
                d.addClockOffset(boot);
                std::fprintf(stderr, "[bench] boot clock %lld cycles (a line %llu cycles)\n", static_cast<long long>(boot),
                             static_cast<unsigned long long>(d.kernel().hblank()));
            }
        }
    }

    void FreeHost::padClockSample()
    {
        if (!libs_.pad.clockOn)
            return;
        const uint8_t *ram = d_->runtime().memory.ram();
        uint32_t v = 0;
        std::memcpy(&v, ram + libs_.pad.clockAddress, 4);
        libs_.pad.clockKey = v;
    }

    bool benchLeftToGame(const std::string &name, uint32_t address, uint32_t library)
    {
        // PS2X_NO_NATIVE=<libraries> ("libm,libc"...): those libraries' functions left to the game's own code (16/12:
        // libm answers the sine and cosine kernels with another C runtime's bits than the game's own fdlibm, which
        // PCSX2 runs)
        static const uint32_t skip = benchNoNativeLibraries();
        if (!(skip & library))
            return false;
        std::fprintf(stderr, "[bench] %s left to the game's own code (PS2X_NO_NATIVE) at %#x\n", name.c_str(), address);
        return true;
    }

    void benchBound(const std::string &name, uint32_t address, const libs::Function *f)
    {
        if (!f)
        {
            if (bench::env("PS2X_EVENT_LOG"))
                std::fprintf(stderr, "[bench] kernel call %s at 0x%x answered natively\n", name.c_str(), address);
        }
        else if (bench::env("PS2X_NO_NATIVE"))
            std::fprintf(stderr, "[bench] %s answered natively (library %s) at %#x\n", name.c_str(),
                         libs::libraryName(f->library), address);
    }

    void FreeHost::benchLibraryCall(const libs::Function &f, R5900Context *ctx)
    {
        // (29/12, the bench's steps, A786: PCSX2's ten padman requests between two of the game's steps, 2.7 M EE
        // cycles; none here, libpad native) each native libpad call but the per-frame reads, with its EE cycle
        static const bool ev = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
        const std::string_view nm(f.name);
        if (ev && (static_cast<uint32_t>(f.library) & static_cast<uint32_t>(libs::kPad)) && nm != "scePadRead" &&
            nm != "scePadGetState" && nm != "scePadGetReqState" && nm != "scePadGetFrameCount")
            std::fprintf(stderr, "[bench] event padcall %s ee %llu\n", f.name,
                         static_cast<unsigned long long>(d_->now(ctx)));
    }

    void FreeHost::benchFrameCycles(R5900Context *ctx, uint64_t frame)
    {
        // (24/12, bench: PS2X_CYCLE_LOG) the EE cycles the frame took before its end (the period's hold aside)
        static const bool cycleLog = bench::env("PS2X_CYCLE_LOG") != nullptr;
        if (cycleLog && ctx && d_->currentDepth() == 0)
            std::fprintf(stderr, "[bench] frame %llu cycles %llu\n", static_cast<unsigned long long>(frame + 1),
                         static_cast<unsigned long long>(d_->now(ctx) - lastFrameCycle_));
    }

    bool FreeHost::benchNoFramePad()
    {
        // (29/12, bench: PS2X_NO_FRAME_PAD=1, in PS2X_PCSX2_LIKE; A828) no frame filled up to a field: the console has no
        // such fill, its game waits for its vblank itself. Filled, the EE's clock leapt over the vblank (SC3's frame 2:
        // 91 cycles filled to 4.92 M), taken at the leap's end, 2.8 M cycles late: the game's vblank handler once less
        // in vsync 148 (its counter 1, PCSX2's 2)
        static const bool noPad = [] {
            const char *e = bench::env("PS2X_NO_FRAME_PAD");
            return e && *e == '1';
        }();
        return noPad;
    }
}

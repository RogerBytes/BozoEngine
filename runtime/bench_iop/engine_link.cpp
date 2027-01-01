// SPDX-License-Identifier: MIT
// The engine's link to the bench's IOP: see engine_link.h.
#include "engine_link.h"

#include "bozo/fills.h"

#include <algorithm>
#include <chrono>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
#include <x86intrin.h>
#include <map>

#include "bozo/ee/dispatcher.h"
#include "bozo/runtime.h"
#include "bozo/libs/cd.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

namespace bozo::bench_iop
{
    namespace
    {
        EngineLink *g_link = nullptr; // the kernel's vblank hooks are plain functions
        void (*g_previousVblank)(uint64_t) = nullptr; // a hook set before the link (kept, run first)
        void (*g_previousVblankEnd)() = nullptr;      // the same at the vblank's end (the bench's watched words)
        std::string biosPath_;        // the BIOS image's path (its companions are found beside it)

        uint32_t arg(const R5900Context *ctx, int i) { return ctx->r[4 + i].uw[0]; }
        void ret(R5900Context *ctx, int32_t v)
        {
            ctx->r[2].sd[0] = v;
            ctx->r[2].ud[1] = 0;
        }
    }

    std::unique_ptr<EngineLink> EngineLink::fromEnvironment(ee::Dispatcher &d, std::function<void(uint32_t)> dmacStatus,
                                                            std::function<Disc()> disc, std::function<PadSample()> pad)
    {
        const char *path = std::getenv("PS2X_BENCH_IOP");
        if (!path || !*path)
            return nullptr;
        std::ifstream f(path, std::ios::binary);
        const std::vector<uint8_t> bios((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (bios.size() < 0x400000u)
        {
            std::fprintf(stderr, "[bench-iop] PS2X_BENCH_IOP: no 4 MB BIOS image read from %s: the IOP is off\n", path);
            return nullptr;
        }
        std::fprintf(stderr, "[bench-iop] the IOP boots from %s\n", path);
        biosPath_ = path;
        auto link = std::make_unique<EngineLink>(d, bios, std::move(dmacStatus), disc ? disc() : Disc{});
        link->pad = std::move(pad);
        return link;
    }

    EngineLink::EngineLink(ee::Dispatcher &d, const std::vector<uint8_t> &bios, std::function<void(uint32_t)> dmacStatus,
                           Disc disc)
        : d_(d), dmacStatus_(std::move(dmacStatus))
    {
        bench::add(&sifDevice_); // the SIF's registers answer through the bench's seam
        // ROMVER, from the BIOS's ROMDIR (16-byte entries: name, extended size, size; the files laid out from the
        // image's start, each to 16 bytes): "0200EC20040614", the region its fifth letter
        for (size_t p = 0; p + 6 <= bios.size() && p < 0x10000; p += 16)
            if (std::memcmp(&bios[p], "RESET\0", 6) == 0)
            {
                size_t at = 0;
                for (size_t e = p; e + 16 <= bios.size(); e += 16)
                {
                    char name[11] = {};
                    std::memcpy(name, &bios[e], 10);
                    if (!name[0])
                        break;
                    uint32_t size = 0;
                    std::memcpy(&size, &bios[e + 12], 4);
                    if (std::strcmp(name, "ROMVER") == 0 && at + 14 <= bios.size())
                    {
                        romver_.assign(reinterpret_cast<const char *>(&bios[at]), 14);
                        pal_ = romver_[4] == 'E' || romver_[4] == 'C';
                        break;
                    }
                    at += (static_cast<size_t>(size) + 15u) & ~static_cast<size_t>(15);
                }
                break;
            }
        std::fprintf(stderr, "[bench-iop] ROMVER %s: a %s console\n", romver_.empty() ? "not found" : romver_.c_str(),
                     pal_ ? "PAL" : "NTSC");
        EeSide side;
        side.write = [this](uint32_t a, const void *data, uint32_t n) {
            if (uint8_t *p = d_.runtime().memory.hostPointer(a, n))
            {
                std::memcpy(p, data, n);
                fills::wrote(a, n); // (30/12, A904-A910) a port told when a read's buffer has come (bozo/fills.h)
            }
            else
                std::fprintf(stderr, "[bench-iop] SIF0 to 0x%08x (%u bytes): outside the EE's memory\n", a, n);
        };
        side.read = [this](uint32_t a, void *data, uint32_t n) {
            if (const uint8_t *p = d_.runtime().memory.hostPointer(a, n))
                std::memcpy(data, p, n);
            else
                std::memset(data, 0, n);
        };
        side.dmacIrq = [this](uint32_t channel) {
            if (dmacStatus_)
                dmacStatus_(channel);
            d_.kernel().irq(true, channel);
        };
        iop_ = std::make_unique<Iop>(bios, std::move(side));
        fills::setDeviceWrites(true);
        std::fprintf(stderr, "[bench-iop] the disc: %u sectors%s\n", disc.sectors, disc.dualType ? ", two layers" : "");
        iop_->cdvd().insert(std::move(disc));
        // the BIOS's companions, as PCSX2 finds them beside its BIOS (same name, another extension): the NVM, the
        // mechanism's version, ROM1 and ROM2
        const auto companion = [&](const char *extension) {
            std::string p = biosPath_;
            const size_t dot = p.find_last_of('.');
            p = (dot == std::string::npos ? p : p.substr(0, dot)) + "." + extension;
            std::ifstream in(p, std::ios::binary);
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::fprintf(stderr, "[bench-iop] %s: %s (%zu bytes)\n", extension, bytes.empty() ? "none" : p.c_str(), bytes.size());
            return bytes;
        };
        std::vector<uint8_t> nvm = companion("NVM");
        if (const char *e = std::getenv("PS2X_BENCH_IOP_NVM"); e && *e)
        {
            std::ifstream n(e, std::ios::binary);
            nvm.assign(std::istreambuf_iterator<char>(n), std::istreambuf_iterator<char>());
        }
        if (nvm.size() >= 1024)
            std::copy(nvm.begin(), nvm.begin() + 1024, iop_->cdvd().nvm.begin());
        else
            std::fprintf(stderr, "[bench-iop] no NVM: the console's configuration reads as zeros\n");
        if (const auto mec = companion("mec"); mec.size() >= 4)
            iop_->cdvd().mechaVersion = mec[0] | (mec[1] << 8) | (mec[2] << 16) | (static_cast<uint32_t>(mec[3]) << 24);
        iop_->loadRom12(companion("ROM1"), companion("ROM2"));
        // the memory card: the same image PCSX2 is given (the bench writes it afresh for each pass)
        if (const char *card = std::getenv("PS2X_BENCH_IOP_CARD"); card && *card)
            std::fprintf(stderr, "[bench-iop] memory card: %s%s\n", card, iop_->sio2().openCard(card) ? "" : " (not opened)");
        else
            std::fprintf(stderr, "[bench-iop] no memory card (PS2X_BENCH_IOP_CARD)\n");
        // the IOP's log: stderr's own descriptor, fully buffered and written at each vblank (under Wine each write to
        // the bench's pipe is a system call: 8 a SIF line, about 3 s a second of the game's time in A815)
        if (std::FILE *f = fdopen(dup(fileno(stderr)), "w"))
        {
            std::setvbuf(f, nullptr, _IOFBF, 1u << 20);
            log_ = f;
            iop_->setLog(f);
        }
        else
            log_ = stderr;
        // PS2X_BENCH_IOP_PROFILE=1: the IOP's time and its detail (the TSC around each instruction and device, each
        // register access counted: heavy, a pass twice as slow); =light (01/01/2027, M2c, B063-B065 slowed by the detail
        // the bench turned on for its PORT TIME line): only the host's time in the IOP against the fields'
        const char *profileEnv = std::getenv("PS2X_BENCH_IOP_PROFILE");
        profile_ = profileEnv != nullptr;
        const bool detail = profile_ && std::strcmp(profileEnv, "light") != 0;
        detail_ = detail;
        iop_->spu2().profile = detail;
        if (detail)
        {
            iop_->devices().accessCount = &accessCount_;
            iop_->devices().profile = true;
            iop_->profile = true;
        }
        profileSince_ = std::chrono::steady_clock::now();
        ticksSince_ = __rdtsc();
        g_link = this;
        // a hook already there (the bench's watched words, PS2X_WATCH_AT_VBLANK) kept, run first
        g_previousVblank = ee::Kernel::benchVblankHook;
        g_previousVblankEnd = ee::Kernel::benchVblankEndHook;
        ee::Kernel::benchVblankHook = &EngineLink::vblankStart;
        ee::Kernel::benchVblankEndHook = &EngineLink::vblankEnd;
        // the IOP's deadline rebuilt from a save state (the kernel keeps its kind), other kinds left to the libraries
        {
            auto previous = d_.kernel().nativeRebuild;
            d_.kernel().nativeRebuild = [this, previous](uint32_t kind, const std::array<uint32_t, 3> &args) {
                if (kind == kDeadlineKind)
                    return run();
                return previous ? previous(kind, args) : std::function<void(uint64_t)>{};
            };
        }
        schedule(0);
    }

    uint32_t EngineLink::osdConfigFromNvm() const
    {
        const auto &nvm = iop_->cdvd().nvm;
        // (30/12, A904: the port in English, PCSX2 in French) the second configuration block, at 0x2B0 on BIOS v1.70 and
        // later (the same block the mechacon's configuration reads give, iop_cdvd.cpp), 0x300 before; 0x280 was read
        // here, an empty part of this NVM, and the language came out 0. Its settings start at its byte 0xF.
        const bool newLayout = romver_.size() >= 4 && std::stoi(romver_.substr(0, 4)) >= 170;
        const uint8_t *p = nvm.data() + (newLayout ? 0x2B0 : 0x300) + 0xF;
        uint32_t c = p[1] & 0x1Fu;                    // SPDIF, screen type, video output, the Japanese switch
        c |= static_cast<uint32_t>(p[0]) << 5;        // the PS1 driver's settings
        c |= static_cast<uint32_t>((p[2] & 0xE0u) >> 5) << 13; // the OSD's version
        c |= static_cast<uint32_t>(p[2] & 0x1Fu) << 16;        // the language
        c |= (static_cast<uint32_t>(p[4]) | (static_cast<uint32_t>(p[3] & 0x7u) << 8)) << 21; // the time zone offset
        return c;
    }

    EngineLink::~EngineLink()
    {
        bench::remove(&sifDevice_);
        if (log_ && log_ != stderr)
        {
            if (iop_)
                iop_->setLog(stderr);
            std::fclose(log_);
            log_ = nullptr;
        }
        fills::setDeviceWrites(false);
        if (g_link == this)
        {
            g_link = nullptr;
            ee::Kernel::benchVblankHook = g_previousVblank;
            ee::Kernel::benchVblankEndHook = g_previousVblankEnd;
        }
    }

    void EngineLink::schedule(uint64_t from)
    {
        d_.kernel().scheduleNative(kDeadlineKey, from + kStepCycles, kDeadlineKind, {}, run());
    }

    std::function<void(uint64_t)> EngineLink::run()
    {
        return [this](uint64_t due) {
            if (profile_)
            {
                // (01/01/2027, M2c) the TSC, not the host's clock: two clock reads a run (about 2 900 runs a field) were
                // a system call each under Wine; the ticks are turned into seconds every 50 vblanks by the wall's
                const uint64_t t0 = __rdtsc();
                iop_->advanceTo(due);
                iopTicks_ += __rdtsc() - t0;
            }
            else
                iop_->advanceTo(due);
            if (detail_)
            {
                ++pcCount_[iop_->pc()];
                ++runs_;
            }
            schedule(due);
        };
    }

    state::Section EngineLink::stateSection()
    {
        state::Section s;
        s.name = "bench-iop";
        s.serialize = [this](state::Archive &a) {
            iop_->catchUp();
            iop_->serialize(a);
        };
        // a state made without the bench IOP cannot go on with it (the IOP would start from its reset)
        s.absent = [] { throw state::Error("save state: made without the bench IOP (PS2X_BENCH_IOP)"); };
        return s;
    }

    namespace
    {
        // (bench, 30/12) the IOP's RAM and the SPU2's sound memory written as <dir>/iop_<tag>.bin and spu_<tag>.bin
        void dumpIopState(Iop &iop, const std::string &dir, const std::string &tag)
        {
            // the IOP's hardware page as PCSX2 keeps it (iopHw, 0x1f800000-0x1f80ffff): the interrupt controller's
            // and the DMA controller's registers at their own addresses, the rest left zero (only these compared)
            {
                std::vector<uint8_t> hw(0x10000, 0);
                const auto put = [&hw](uint32_t at, uint32_t v) { std::memcpy(&hw[at], &v, 4); };
                Devices &dv = iop.devices();
                put(0x1070, dv.istat());
                put(0x1074, dv.imask());
                for (int n = 0; n < 14; ++n)
                {
                    const uint32_t base = n < 7 ? 0x1080u + 0x10u * static_cast<uint32_t>(n) : 0x1500u + 0x10u * static_cast<uint32_t>(n - 7);
                    const Dma::Channel &c = dv.dma.channel(n);
                    put(base, c.madr);
                    put(base + 4, c.bcr);
                    put(base + 8, c.chcr);
                    put(base + 12, c.tadr);
                }
                put(0x10F0, dv.dma.dpcr());
                put(0x10F4, iop.dicr());
                put(0x1570, dv.dma.dpcr2());
                put(0x1574, iop.dicr2());
                if (std::FILE *f = std::fopen((dir + "/hw_" + tag + ".bin").c_str(), "wb"))
                {
                    std::fwrite(hw.data(), hw.size(), 1, f);
                    std::fclose(f);
                }
            }
            if (std::FILE *f = std::fopen((dir + "/iop_" + tag + ".bin").c_str(), "wb"))
            {
                std::fwrite(iop.ram().data(), iop.ram().size(), 1, f);
                std::fclose(f);
            }
            if (std::FILE *f = std::fopen((dir + "/spu_" + tag + ".bin").c_str(), "wb"))
            {
                const auto &sound = iop.spu2().soundMemory();
                std::fwrite(sound.data(), sizeof(uint16_t), sound.size(), f);
                std::fclose(f);
            }
        }

        // (bench, 30/12: when the IOP's state starts to differ) PS2X_STATE_DUMP_AT_WORD=<word>:<v>@<k>=<tag>,... with
        // PS2X_STATE_DUMP_DIR: at the vblank's end where the game's word holds v for the k-th vblank in a row (from 0),
        // the next vblank's start is dumped as <tag> (the moment PCSX2's states of the same vsync are taken)
        struct DumpAtWord
        {
            uint32_t word = 0;
            std::map<std::pair<uint32_t, uint32_t>, std::string> at;
            std::string dir, pending;
            uint32_t last = 0xFFFFFFFFu, run = 0;
        };
        DumpAtWord &dumpAtWord()
        {
            static DumpAtWord d = [] {
                DumpAtWord r;
                const char *e = std::getenv("PS2X_STATE_DUMP_AT_WORD");
                const char *dir = std::getenv("PS2X_STATE_DUMP_DIR");
                if (!e || !*e || !dir || !*dir)
                    return r;
                r.dir = dir;
                char *end = nullptr;
                r.word = static_cast<uint32_t>(std::strtoul(e, &end, 16)) & 0x1FFFFFCu;
                for (const char *p = *end == ':' ? end + 1 : end; *p;)
                {
                    char *e2 = nullptr;
                    const uint32_t v = static_cast<uint32_t>(std::strtoul(p, &e2, 16));
                    if (e2 == p || *e2 != '@')
                        break;
                    const uint32_t k = static_cast<uint32_t>(std::strtoul(e2 + 1, &e2, 10));
                    std::string tag;
                    if (*e2 == '=')
                        for (++e2; *e2 && *e2 != ','; ++e2)
                            tag += *e2;
                    r.at[{v, k}] = tag;
                    p = *e2 == ',' ? e2 + 1 : e2;
                }
                return r;
            }();
            return d;
        }
    }

    void EngineLink::vblankStart(uint64_t vblank)
    {
        // the IOP's lines written every 50 vblanks in one write (each write to the bench's pipe costs under Wine: a
        // flush at every vblank still took 4 s over 877 frames in A818); the bench reads them once the pass has ended
        if (g_link && g_link->log_ && vblank % 50 == 0)
        {
            std::fflush(stderr); // the bench's own lines of these vblanks first, as when stderr was written at each one
            std::fflush(g_link->log_);
        }
        if (g_previousVblank)
            g_previousVblank(vblank);
        if (!g_link)
            return;
        g_link->iop_->advanceTo(g_link->d_.kernel().lastCycle());
        // (30/12) the sound's samples at the vblank's start: where each field starts in PS2X_BENCH_IOP_SOUND's file
        static const bool sound = [] { const char *e = std::getenv("PS2X_BENCH_IOP_SOUND"); return e && *e; }();
        if (sound && g_link->log_)
            std::fprintf(g_link->log_, "[bench-iop] vblank %llu snd %llu\n", static_cast<unsigned long long>(vblank),
                         static_cast<unsigned long long>(g_link->iop_->spu2().samples()));
        // (31/12, R28) the field's IOP interrupt lines raised, beside PCSX2's "iop" part of its act lines
        if (g_link->log_)
        {
            Devices &dv_ = g_link->iop_->devices();
            std::fprintf(g_link->log_, "[bench-iop] act vblank %llu iop", static_cast<unsigned long long>(vblank));
            for (int k = 0; k < 32; ++k)
                if (dv_.raised[k])
                    std::fprintf(g_link->log_, " %d:%u", k, dv_.raised[k]);
            std::fprintf(g_link->log_, "\n");
            std::fill(std::begin(dv_.raised), std::end(dv_.raised), 0u);
        }
        if (DumpAtWord &dw = dumpAtWord(); !dw.pending.empty())
        {
            dumpIopState(*g_link->iop_, dw.dir, dw.pending);
            // (30/12, A916: Quick Play's opponent another one at vsync 19186) the EE's memory at the same moment with
            // PS2X_STATE_DUMP_EE=1, the game's random state compared at PCSX2's states (ee_<tag>.bin, 32 MB)
            static const bool ee = [] { const char *e = std::getenv("PS2X_STATE_DUMP_EE"); return e && *e == '1'; }();
            if (ee)
                if (std::FILE *f = std::fopen((dw.dir + "/ee_" + dw.pending + ".bin").c_str(), "wb"))
                {
                    std::fwrite(g_link->d_.runtime().memory.ram(), 0x2000000, 1, f);
                    std::fclose(f);
                }
            dw.pending.clear();
        }
        // (bench, 30/12: the tracing's whole state, not chosen pieces) PS2X_BENCH_IOP_DUMP_AT=<lo>-<hi>:<dir>: the IOP's
        // RAM at each vblank's start in [lo, hi], as <dir>/iop_v<vblank>.bin (beside PCSX2's iopMemory.bin, its states)
        {
            static const auto at = [] {
                struct
                {
                    uint64_t lo = 0, hi = 0;
                    std::string dir;
                } r;
                const char *e = std::getenv("PS2X_BENCH_IOP_DUMP_AT");
                if (!e || !*e)
                    return r;
                char *end = nullptr;
                r.lo = std::strtoull(e, &end, 10);
                if (*end == '-')
                    r.hi = std::strtoull(end + 1, &end, 10);
                if (*end == ':')
                    r.dir = end + 1;
                return r;
            }();
            if (!at.dir.empty() && vblank >= at.lo && vblank <= at.hi)
            {
                dumpIopState(*g_link->iop_, at.dir, "v" + std::to_string(vblank));
                // the EE's memory too (32 MB), at the same moment (the window's whole state)
                if (std::FILE *f = std::fopen((at.dir + "/ee_v" + std::to_string(vblank) + ".bin").c_str(), "wb"))
                {
                    std::fwrite(g_link->d_.runtime().memory.ram(), 0x2000000, 1, f);
                    std::fclose(f);
                }
            }
        }
        // (bench) PS2X_BENCH_IOP_TIMELINE=<n>: every n vblanks, where the IOP is; PS2X_BENCH_IOP_DUMP=<file>: its RAM
        // written there each time (the last one kept: the IOP's state where a run stopped)
        static const uint64_t every = [] {
            const char *e = std::getenv("PS2X_BENCH_IOP_TIMELINE");
            return e ? std::strtoull(e, nullptr, 0) : 0ull;
        }();
        // (bench) PS2X_BENCH_IOP_PROFILE=1: every 50 vblanks, the host's time in the IOP (and in its sound ticks) and in
        // the rest, against the console's 50 fields
        if (g_link->profile_ && vblank % 50 == 0)
        {
            EngineLink &l = *g_link;
            const auto now = std::chrono::steady_clock::now();
            const double wall = std::chrono::duration<double>(now - l.profileSince_).count();
            const uint64_t ticksNow = __rdtsc();
            if (ticksNow > l.ticksSince_)
                l.iopSeconds_ = wall * static_cast<double>(l.iopTicks_) / static_cast<double>(ticksNow - l.ticksSince_);
            const double spu = l.iop_->spu2().tickSeconds;
            std::fprintf(g_link->log_, "[bench-iop] profile vblank %llu: %.2f s for 50 fields, the IOP %.2f s (its sound ticks %.2f s), the rest %.2f s\n",
                         static_cast<unsigned long long>(vblank), wall, l.iopSeconds_, spu, wall - l.iopSeconds_);
            if (l.detail_) // (=light: the line above only)
            {
            const auto top = [](std::map<uint32_t, uint64_t> &m, const char *what) {
                std::vector<std::pair<uint64_t, uint32_t>> v;
                for (const auto &[k, n] : m)
                    v.push_back({n, k});
                std::sort(v.rbegin(), v.rend());
                std::fprintf(g_link->log_, "[bench-iop]   %s:", what);
                for (size_t i = 0; i < v.size() && i < 10; ++i)
                    std::fprintf(g_link->log_, " 0x%08x %llu", v[i].second, static_cast<unsigned long long>(v[i].first));
                std::fprintf(g_link->log_, "\n");
                m.clear();
            };
            std::fprintf(g_link->log_, "[bench-iop]   instructions run %llu, idle cycles skipped %llu, runs %llu, sync calls %llu\n",
                         static_cast<unsigned long long>(l.iop_->cpu().steps), static_cast<unsigned long long>(l.iop_->cpu().skipped),
                         static_cast<unsigned long long>(l.runs_), static_cast<unsigned long long>(l.iop_->devices().syncs));
            {
                Iop &i = *l.iop_;
                Devices &dv = i.devices();
                std::fprintf(g_link->log_, "[bench-iop]   TSC millions: syncs %llu (drive %llu, sound %llu, ports %llu, counters %llu), idle skips %llu, instructions %llu, last advances %llu\n",
                             static_cast<unsigned long long>(i.ticksIn[0] / 1000000), static_cast<unsigned long long>(dv.ticksIn[0] / 1000000),
                             static_cast<unsigned long long>(dv.ticksIn[1] / 1000000), static_cast<unsigned long long>(dv.ticksIn[2] / 1000000),
                             static_cast<unsigned long long>(dv.ticksIn[3] / 1000000), static_cast<unsigned long long>(i.ticksIn[1] / 1000000),
                             static_cast<unsigned long long>(i.ticksIn[2] / 1000000), static_cast<unsigned long long>(i.ticksIn[3] / 1000000));
                std::fprintf(g_link->log_, "[bench-iop]   SIF1: %llu runs, %llu turns, %llu words, FIFO now %zu words\n",
                             static_cast<unsigned long long>(dv.dma.sif1Calls), static_cast<unsigned long long>(dv.dma.sif1Loops),
                             static_cast<unsigned long long>(dv.dma.sif1Words), dv.dma.sif1Queued());
                dv.dma.sif1Calls = dv.dma.sif1Loops = dv.dma.sif1Words = 0;
                for (auto &t : i.ticksIn) t = 0;
                for (auto &t : dv.ticksIn) t = 0;
            }
            l.iop_->cpu().steps = l.iop_->cpu().skipped = 0;
            l.runs_ = 0;
            l.iop_->devices().syncs = 0;
            top(l.pcCount_, "pc at the runs' ends");
            top(l.accessCount_, "TSC ticks by register (writes: bit 31)");
            }
            l.iopSeconds_ = 0;
            l.iopTicks_ = 0;
            l.iop_->spu2().tickSeconds = 0;
            l.profileSince_ = now;
            l.ticksSince_ = ticksNow;
        }
        if (every && vblank % every == 0)
        {
            Iop &i = *g_link->iop_;
            static uint64_t lastTaken = 0;
            std::fprintf(g_link->log_, "[bench-iop] vblank %llu: iop cycle %llu pc 0x%08x ra 0x%08x sp 0x%08x epc 0x%08x sr 0x%08x istat 0x%x imask 0x%x interrupts +%llu\n",
                         static_cast<unsigned long long>(vblank), static_cast<unsigned long long>(i.cycle()), i.pc(), i.reg(31),
                         i.reg(29), i.epc(), i.sr(), i.istat(), i.imask(),
                         static_cast<unsigned long long>(i.interruptsTaken() - lastTaken));
            lastTaken = i.interruptsTaken();
            static std::array<uint64_t, 14> lastDma{};
            std::fprintf(g_link->log_, "[bench-iop]   dicr 0x%08x dicr2 0x%08x, transfers ended since:", i.dicr(), i.dicr2());
            for (size_t n = 0; n < 14; ++n)
                if (i.dmaFinished()[n] != lastDma[n])
                    std::fprintf(g_link->log_, " ch%zu +%llu", n, static_cast<unsigned long long>(i.dmaFinished()[n] - lastDma[n]));
            std::fprintf(g_link->log_, "\n");
            lastDma = i.dmaFinished();
            if (const char *dump = std::getenv("PS2X_BENCH_IOP_DUMP"); dump && *dump)
                if (std::FILE *f = std::fopen(dump, "wb"))
                {
                    std::fwrite(i.ram().data(), i.ram().size(), 1, f);
                    std::fclose(f);
                }
        }
        if (g_link->pad)
        {
            // the pad as PCSX2's DualShock 2 holds it: its button word (0 = pressed), its pressures by input number
            const PadSample p = g_link->pad();
            const uint32_t on = static_cast<uint16_t>(~p.buttons);
            const uint32_t word = ((on & 0xFFu) << 8) | (on >> 8);
            std::array<uint8_t, 14> pressure{};
            static constexpr int kInput[12] = {1, 3, 0, 2, 4, 5, 6, 7, 10, 12, 11, 13};
            for (int i = 0; i < 12; ++i)
                pressure[static_cast<size_t>(kInput[i])] = p.pressure[static_cast<size_t>(i)];
            g_link->iop_->sio2().setPad(word, p.lx, p.ly, p.rx, p.ry, pressure);
        }
        g_link->iop_->vblank(true);
    }

    void EngineLink::vblankEnd()
    {
        if (g_previousVblankEnd)
            g_previousVblankEnd();
        if (!g_link)
            return;
        if (DumpAtWord &dw = dumpAtWord(); !dw.at.empty())
        {
            uint32_t v = 0;
            if (const uint8_t *p = g_link->d_.runtime().memory.hostPointer(dw.word, 4))
                std::memcpy(&v, p, 4);
            dw.run = v == dw.last ? dw.run + 1 : 0;
            dw.last = v;
            if (auto it = dw.at.find({v, dw.run}); it != dw.at.end())
            {
                dw.pending = it->second;
                dw.at.erase(it);
            }
        }
        g_link->iop_->advanceTo(g_link->d_.kernel().lastCycle());
        g_link->iop_->vblank(false);
    }

    bool EngineLink::handles(int32_t n) const
    {
        switch (n < 0 ? -n : n)
        {
        case 0x6b: // sceSifStopDma
        case 0x76: // sceSifDmaStat
        case 0x77: // sceSifSetDma
        case 0x78: // sceSifSetDChain
            return true;
        case 0x79: // sceSifSetReg
        case 0x7a: // sceSifGetReg
            return n > 0;
        default:
            return false;
        }
    }

    void EngineLink::syscall(int32_t number, R5900Context *ctx)
    {
        iop_->advanceTo(d_.now(ctx));
        ++calls_;
        switch (number < 0 ? -number : number)
        {
        case 0x6b:
            std::fprintf(stderr, "[bench-iop] sceSifStopDma: not modelled\n");
            ret(ctx, 0);
            break;
        case 0x76: ret(ctx, iop_->dmaStat(arg(ctx, 0))); break;
        case 0x77:
        {
            const uint32_t list = arg(ctx, 0), count = arg(ctx, 1);
            std::vector<Iop::Transfer> t(count > 32 ? 32 : count);
            for (uint32_t i = 0; i < t.size(); ++i)
                if (const uint8_t *p = d_.runtime().memory.hostPointer(list + 16u * i, 16))
                    std::memcpy(&t[i], p, 16);
            ret(ctx, static_cast<int32_t>(iop_->setDma(t.data(), static_cast<uint32_t>(t.size()))));
            break;
        }
        case 0x78:
            iop_->setDChain();
            ret(ctx, 0);
            break;
        case 0x79:
            iop_->setReg(arg(ctx, 0), arg(ctx, 1));
            ret(ctx, 0);
            break;
        case 0x7a: ret(ctx, static_cast<int32_t>(iop_->getReg(arg(ctx, 0)))); break;
        default: break;
        }
    }

    bool EngineLink::ioRead(uint32_t address, uint64_t &value)
    {
        const uint32_t a = address & 0x1FFFFFFFu;
        if (a < 0x1000f200u || a > 0x1000f260u || (a & 0xFu))
            return false;
        static constexpr uint32_t kReg[7] = {1, 2, 3, 4, 5, 0, 0};
        const uint32_t reg = kReg[(a - 0x1000f200u) >> 4];
        value = reg ? iop_->getReg(reg) : 0;
        return true;
    }

    bool EngineLink::ioWrite(uint32_t address, uint64_t value)
    {
        const uint32_t a = address & 0x1FFFFFFFu;
        if (a < 0x1000f200u || a > 0x1000f260u || (a & 0xFu))
            return false;
        static constexpr uint32_t kReg[7] = {1, 2, 3, 4, 5, 0, 0};
        if (const uint32_t reg = kReg[(a - 0x1000f200u) >> 4])
            iop_->setReg(reg, static_cast<uint32_t>(value));
        return true;
    }
}

namespace bozo::bench
{
    // (31/12, the bench's seam) the bench's IOP behind the seam: made from the environment, kept here for the run
    std::optional<IopAttached> attachIop(ee::Dispatcher &d, IopHost host)
    {
        static std::unique_ptr<bench_iop::EngineLink> link;
        auto discFn = [h = host.disc]() {
            bench_iop::Disc disc;
            if (!h)
                return disc;
            const IopDisc i = h();
            disc.read = i.read;
            disc.sectors = i.sectors;
            disc.dualType = i.dualType;
            disc.layer1Start = i.layer1Start;
            disc.bootEnd = i.bootEnd;
            return disc;
        };
        auto padFn = [h = host.pad]() {
            bench_iop::EngineLink::PadSample p;
            if (h)
            {
                const IopPad i = h();
                p.buttons = i.buttons;
                p.rx = i.rx;
                p.ry = i.ry;
                p.lx = i.lx;
                p.ly = i.ly;
                p.pressure = i.pressure;
            }
            return p;
        };
        link = bench_iop::EngineLink::fromEnvironment(d, host.dmacStatus, discFn, padFn);
        if (!link)
            return std::nullopt;
        bench_iop::EngineLink *l = link.get();
        d.benchSyscallHandles = [l](int32_t n) { return l->handles(n); };
        d.benchSyscall = [l](int32_t n, R5900Context *ctx) { l->syscall(n, ctx); };
        IopAttached a;
        a.palConsole = l->palConsole();
        a.osdConfig = l->osdConfigFromNvm();
        a.section = l->stateSection();
        return a;
    }
}

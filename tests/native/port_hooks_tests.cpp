// A port's VU0 microprograms and its audio stream through the free host; no game code.
#include "bozo/audio/port_stream.h"
#include "bozo/ee/dispatcher.h"
#include "bozo/host/free_host.h"
#include "bozo/port.h"
#include "bozo/state.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{
    int failures = 0;
    uint32_t lastCall = 0;

    void expect(bool ok, const char *what)
    {
        if (!ok)
        {
            std::printf("FAILED: %s\n", what);
            ++failures;
        }
    }

    void put32(std::vector<uint8_t> &out, size_t at, uint32_t v) { std::memcpy(out.data() + at, &v, 4); }
    void put16(std::vector<uint8_t> &out, size_t at, uint16_t v) { std::memcpy(out.data() + at, &v, 2); }

    std::vector<uint8_t> elfImage()
    {
        constexpr uint32_t kBase = 0x100000, kCodeAt = 0x54, kBytes = 16;
        std::vector<uint8_t> out(kCodeAt + kBytes);
        const uint8_t ident[8] = {0x7F, 'E', 'L', 'F', 1, 1, 1, 0};
        std::memcpy(out.data(), ident, sizeof ident);
        put16(out, 16, 2);
        put16(out, 18, 8);
        put32(out, 20, 1);
        put32(out, 24, kBase);
        put32(out, 28, 52);
        put16(out, 40, 52);
        put16(out, 42, 32);
        put16(out, 44, 1);
        put16(out, 46, 40);
        put32(out, 52, 1);
        put32(out, 56, kCodeAt);
        put32(out, 60, kBase);
        put32(out, 64, kBase);
        put32(out, 68, kBytes);
        put32(out, 72, kBytes);
        put32(out, 76, 5);
        put32(out, 80, 4);
        return out;
    }

    void programA(uint8_t *, R5900Context *ctx, Runtime *) { lastCall = 0xA + ctx->r[4].uw[0]; }
    void programB(uint8_t *, R5900Context *, Runtime *) { lastCall = 0xB; }
    bool site(uint8_t *, R5900Context *, Runtime *, uint32_t pc) { return pc == 0x100004; }
}

int main()
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "bozo_port_hooks_tests";
    std::filesystem::create_directories(dir);
    const std::filesystem::path elf = dir / "game.elf";
    {
        const std::vector<uint8_t> image = elfImage();
        std::ofstream out(elf, std::ios::binary);
        out.write(reinterpret_cast<const char *>(image.data()), static_cast<std::streamsize>(image.size()));
    }
    bozo::host::FreeOptions options;
    options.elf = elf.string();
    // The native instruction sites: with the port's graphics native, or alone (nativeSites).
    for (int kind = 0; kind < 3; ++kind)
    {
        bozo::port::Registry registry;
        if (kind == 1)
            registry.nativeGraphics(site);
        if (kind == 2)
            registry.nativeSites(site);
        bozo::host::FreeHost host(options);
        bozo::ee::Dispatcher d(host);
        std::string error;
        expect(host.setUp(d, nullptr, 0, &registry, error), "set up with sites");
        R5900Context ctx;
        uint8_t *ram = d.runtime().memory.ram();
        expect(host.nativeInstruction(ram, &ctx, &d.runtime(), 0x100004) == (kind != 0), "the port's site is asked");
        expect(!host.nativeInstruction(ram, &ctx, &d.runtime(), 0x100008), "a site it declines stays the game's");
        expect(host.nativeGraphics() == (kind == 1), "only nativeGraphics makes the graphics native");
    }
    {
        bozo::port::Registry registry;
        registry.vu0Program(0x40, programA);
        registry.vu0Program(0x80, programB);
        registry.vu0Program(0x80, programA);
        registry.vu0Program(0x80, programB);
        expect(registry.vu0Programs().size() == 2, "one program per entry");

        registry.registerRoutine(0x100100, programA);
        registry.registerFunction(0x100104, programB);
        expect(registry.find(0x100100) == programA, "a routine is an override");
        expect(registry.isRoutine(0x100100), "registerRoutine marks it");
        expect(!registry.isRoutine(0x100104), "registerFunction does not");
        registry.registerFunction(0x100100, programB);
        expect(registry.find(0x100100) == programB && !registry.isRoutine(0x100100),
               "a later registerFunction makes it an ordinary override");
        registry.registerRoutine(0x100104, programA);
        expect(registry.isRoutine(0x100104) && registry.functions().size() == 2, "and back, one entry per address");

        bozo::host::FreeHost host(options);
        bozo::ee::Dispatcher d(host);
        std::string error;
        expect(host.setUp(d, nullptr, 0, &registry, error), "set up");
        R5900Context ctx;
        ctx.r[4].uw[0] = 3;
        const uint32_t pc = ctx.pc = 0x100000;
        host.vu0Microprogram(d, &ctx, 0x40);
        expect(lastCall == 0xD, "the port's program runs, on the calling context");
        expect(ctx.pc == pc, "and pc stays");
        host.vu0Microprogram(d, &ctx, 0x80);
        expect(lastCall == 0xB, "a later registration replaces");
        // vcallms from generated code: the port's program at once, the clock's limit as it was.
        const uint64_t before = host.stats().vu0Calls;
        ctx.cycleLimit = 12345;
        ctx.r[4].uw[0] = 5;
        bozo_vu0_callms(d.runtime().memory.ram(), &ctx, &d.runtime(), 0x40);
        expect(lastCall == 0xF && ctx.pc == pc, "a call from generated code runs the port's program");
        bozo_vu0_callms(d.runtime().memory.ram(), &ctx, &d.runtime(), 0x80);
        expect(lastCall == 0xB, "each entry its own");
        expect(ctx.cycleLimit == 12345 && host.stats().vu0Calls == before + 2, "nothing between, and counted");

        expect(!host.cop0Condition(d, &ctx), "by default no completed transfer means BC0T is not taken");

        auto &memory = d.runtime().memory;
        for (int i = 0; i < 32; ++i)
            memory.ram()[0x100200 + i] = static_cast<uint8_t>(0x80 + i);
        const auto store = [&](uint32_t address, uint64_t value)
        {
            const uint64_t words[2] = {value, 0};
            host.ioWrite(d, &ctx, address, 4, words);
        };
        store(0x1000D480, 0x70000100);
        store(0x1000D410, 0x100200);
        store(0x1000D420, 2);
        store(0x1000D400, 0x181);
        expect(memory.scratchpad()[0x100 + 31] == 0x80 + 31, "a store to CHCR copies to the scratchpad");
        store(0x1000D080, 0x70000100);
        store(0x1000D010, 0x100300);
        store(0x1000D020, 2);
        store(0x1000D000, 0x180);
        expect(memory.ram()[0x100300 + 31] == 0x80 + 31, "and from it");
        // Interleave (MOD 2): D_SQWC's TQWC qwords moved, its SQWC skipped in memory, the scratchpad side unbroken.
        for (int i = 0; i < 6 * 16; ++i)
            memory.ram()[0x100400 + i] = static_cast<uint8_t>(i / 16 + 1);
        store(0x1000E030, (2u << 16) | 1u); // TQWC 2, SQWC 1
        store(0x1000D480, 0x70000200);
        store(0x1000D410, 0x100400);
        store(0x1000D420, 4);
        store(0x1000D400, 0x108);
        const uint8_t *spr = memory.scratchpad() + 0x200;
        expect(spr[0] == 1 && spr[16] == 2 && spr[32] == 4 && spr[48] == 5,
               "an interleaved copy to the scratchpad takes 2 qwords, skips 1, takes 2");
        store(0x1000D080, 0x70000200);
        store(0x1000D010, 0x100600);
        store(0x1000D020, 4);
        store(0x1000D000, 0x108);
        const uint8_t *ram = memory.ram() + 0x100600;
        expect(ram[0] == 1 && ram[16] == 2 && ram[32] == 0 && ram[48] == 4 && ram[64] == 5,
               "and from it, leaving the skipped qwords as they were");
        store(0x1000E030, 0); // TQWC 0: one run of QWC
        store(0x1000D480, 0x70000300);
        store(0x1000D410, 0x100400);
        store(0x1000D420, 3);
        store(0x1000D400, 0x108);
        expect(memory.scratchpad()[0x300 + 32] == 3, "TQWC 0 moves QWC in one run");

        bool faulted = false;
        try
        {
            host.vu0Microprogram(d, &ctx, 0x278);
        }
        catch (const bozo::ee::EndRun &)
        {
            faulted = true;
        }
        expect(faulted, "a port with programs has no others, TMB's neither");

        // A state loads over a running one that cannot be saved itself: a queued handler with an opaque completion
        // (mid-battle in VP2S, issue #30: the load's own checks ended the game).
        {
            auto &libs = host.libraries();
            bozo::state::Archive saved;
            libs.serialize(saved);
            libs.queueHandler(bozo::ee::QueuedHandler{}, [](bozo::libs::Libraries &, bozo::libs::Guest &) {});
            expect(!libs.unsaveable().empty(), "an opaque handler end cannot be saved");
            bool refused = false;
            try
            {
                bozo::state::Archive again;
                libs.serialize(again);
            }
            catch (const std::exception &)
            {
                refused = true;
            }
            expect(refused, "a save refuses it");
            bozo::state::Archive file(saved.data());
            libs.serialize(file);
            expect(libs.unsaveable().empty(), "a load drops it");

            // A handler whose end belongs to a timer that is not there: the load refuses the state.
            for (const uint32_t slot : {127u, 128u})
            {
                libs.queueHandler(bozo::ee::QueuedHandler{}, bozo::libs::Resume{bozo::libs::kResumeTimerHandlerEnd, {slot, 0, 0}});
                bozo::state::Archive with;
                libs.serialize(with);
                bozo::state::Archive reading(with.data());
                bool loaded = true;
                try
                {
                    libs.serialize(reading);
                }
                catch (const bozo::state::Error &)
                {
                    loaded = false;
                }
                expect(loaded == (slot == 127u), "a timer's handler end: its timer exists");
                bozo::state::Archive back(saved.data());
                libs.serialize(back);
            }
        }

        const int16_t frames[4] = {100, -100, 200, -200};
        expect(bozo::port::audioStream(&d.runtime()).push(frames, 2) == 2, "the port pushes through the runtime");
        expect(host.libraries().portStream.queued() == 2, "to the libraries' stream");
    }
    {
        bozo::port::Registry registry;
        bozo::host::FreeHost host(options);
        bozo::ee::Dispatcher d(host);
        std::string error;
        expect(host.setUp(d, nullptr, 0, &registry, error), "set up without programs");
        R5900Context ctx;
        lastCall = 0;
        host.vu0Microprogram(d, &ctx, 0x278);
        expect(lastCall == 0, "no port program: the built-in table answers");
    }
    {
        bozo::port::Registry registry;
        registry.transfersAlwaysDone();
        bozo::host::FreeHost host(options);
        bozo::ee::Dispatcher d(host);
        std::string error;
        expect(host.setUp(d, nullptr, 0, &registry, error), "set up, transfers always done");
        R5900Context ctx;
        expect(host.cop0Condition(d, &ctx), "a port's transfers are always done");
        expect(host.stats().ioSites.empty(), "BC0 is profiled only when asked");
    }
    {
        bozo::port::Registry registry;
        registry.transfersAlwaysDone();
        bozo::host::FreeOptions profiled = options;
        profiled.profileIo = true;
        bozo::host::FreeHost host(profiled);
        bozo::ee::Dispatcher d(host);
        std::string error;
        expect(host.setUp(d, nullptr, 0, &registry, error), "set up, profiling");
        R5900Context ctx;
        ctx.pc = 0x123450;
        host.cop0Condition(d, &ctx);
        host.cop0Condition(d, &ctx);
        const auto &sites = host.stats().ioSites;
        const auto site = sites.find({0x123450u, bozo::host::kCop0ConditionSite});
        expect(site != sites.end() && site->second[0] == 2, "BC0 is counted by site as reads of its pseudo address");
    }
    {
        // A quick load of an empty slot: the file is missing, nothing changed, the run goes on with a message.
        bozo::port::Registry registry;
        bozo::host::FreeHost host(options);
        bozo::ee::Dispatcher d(host);
        std::string error;
        expect(host.setUp(d, nullptr, 0, &registry, error), "set up, loading a missing state");
        bool reported = false, reportedOk = true;
        host.onStateMessage = [&](bool ok, const std::string &)
        {
            reported = true;
            reportedOk = ok;
        };
        host.requestLoad((dir / "no such slot.state").string());
        bool ended = false;
        try
        {
            d.safePoint();
        }
        catch (const bozo::ee::EndRun &)
        {
            ended = true;
        }
        expect(!ended, "a missing state file does not end the run");
        expect(reported && !reportedOk, "it is reported as failed");
        expect(host.endReason().empty(), "with no end reason");
    }
    {
        const auto cwd = std::filesystem::current_path();
        std::filesystem::current_path(dir);
        const auto set = [](const char *key, const char *value) {
#ifdef _WIN32
            _putenv_s(key, value);
#else
            setenv(key, value, 1);
#endif
        };
        set("BOZO_STATE_BENCH", "2");
        set("BOZO_STATE_HASH", "2");
        set("BOZO_STATE_DUMP", "2");
        set("BOZO_LATENCY", "1");
        options.saveStateFrame = 2;
        for (int run = 0; run < 3; ++run)
        {
            options.saveState = run == 2 ? "state_2.bin" : "player.state";
            bozo::host::FreeHost host(options);
            bozo::ee::Dispatcher d(host);
            std::string error;
            expect(host.setUp(d, nullptr, 0, nullptr, error), "set up measurements");
            int snapshots = 0;
            host.stateSections()->add({"test", [&](bozo::state::Archive &) { ++snapshots; }, {}});
            R5900Context ctx{};
            host.libraries().pad.lastReadNs = 1;
            host.frameEnd(&d.runtime(), &ctx);
            expect(host.libraries().pad.lastReadNs == 0, "a read contributes to only one frame");
            host.frameEnd(&d.runtime(), &ctx);
            d.safePoint();
            // The last run deliberately collides with the diagnostics filename.
            const auto saved = bozo::state::readFile(options.saveState, options.gameTag);
            expect(!saved.data().empty(), "measurements leave a readable player save");
            expect(std::filesystem::exists("state_2.bin"), "the dump runs alongside the player save");
            expect(snapshots == 2, "benchmark and player save both serialize the host");
            d.safePoint();
            expect(snapshots == 2, "no repeat at an unrelated safe point");
            host.frameEnd(&d.runtime(), &ctx);
            d.safePoint();
            expect(snapshots == 3, "second benchmark frame");
            std::filesystem::remove("player.state");
            std::filesystem::remove("state_2.bin");
        }
        std::filesystem::current_path(cwd);
    }
    std::filesystem::remove_all(dir);
    if (failures == 0)
        std::printf("port hooks tests passed\n");
    return failures == 0 ? 0 : 1;
}

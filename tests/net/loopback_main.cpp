// The netplay loopback test's game (tests/net/loopback_test.py runs two of these): the tiny program of
// loopback_fixture.py on the free host with online co-op's command line, no window, no sound. It prints one line per
// run (frames, the program's hash) and can write EE RAM for the comparison.
#include "bozo/ee/dispatcher.h"
#include "bozo/host/free_host.h"
#include "bozo/net/lockstep.h"
#include "bozo/port.h"
#include "bozo/state.h"

#include "netguest_functions.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

int main(int argc, char **argv)
{
    bozo::host::FreeOptions opt;
    opt.quiet = true;
    opt.sound = false;
    opt.gameTag = "NETGUEST";
    std::string dumpRam, portVersion = "loopback-1", saveAfter;
    uint64_t busyFrom = ~0ull; // no state can be taken or loaded from this frame on
    bozo::net::CommandLine net;
    bool joinAgain = false;
    uint32_t busyMs = 0;   // no state can be taken or loaded for this long (a movie)
    bool safeLate = false; // nor ever at a frame's first safe point (something is half-way at each frame's end)
    for (int k = 1; k < argc; ++k)
    {
        const std::string a = argv[k];
        const auto value = [&]() -> std::string { return k + 1 < argc ? std::string(argv[++k]) : std::string(); };
        if (a == "--elf")
            opt.elf = value();
        else if (a == "--frames")
            opt.frames = static_cast<uint32_t>(std::stoul(value()));
        else if (a == "--pad-script")
            opt.padScript = value();
        else if (a == "--dump-ram")
            dumpRam = value();
        else if (a == "--port-version")
            portVersion = value();
        else if (a == "--join-again")
            joinAgain = true;
        else if (a == "--busy-ms")
            busyMs = static_cast<uint32_t>(std::stoul(value()));
        else if (a == "--busy-from")
            busyFrom = std::stoull(value());
        else if (a == "--card-dir")
            opt.cardDir = value();
        else if (a == "--save-after") // a file saved on the first card once the session is over
            saveAfter = value();
        else if (a == "--safe-late")
            safeLate = true;
        else if (net.consume(a, value))
        {
        }
        else
        {
            std::fprintf(stderr, "usage: bozo-net-loopback-guest --elf guest.elf [--frames n] [--pad-script file] [--dump-ram file] "
                                 "[--port-version v] [--join-again] [--busy-ms n] [--safe-late] [--net-host port | --net-join addr] [--net-hold] [--net-delay n] "
                                 "[--net-loss p,r] [--net-corrupt frame]\n");
            return 2;
        }
    }
    if (opt.elf.empty())
        return 2;
    bozo::host::FreeHost host(opt);
    bozo::ee::Dispatcher d(host);
    d.setFunctions(netguest_function_table, netguest_function_count, netguest_resume_table, netguest_resume_count);
    std::string error;
    if (!host.setUp(d, netguest_external_table, netguest_external_count, nullptr, error))
    {
        std::fprintf(stderr, "setUp: %s\n", error.c_str());
        return 2;
    }
    if (busyMs || safeLate || busyFrom != ~0ull)
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(busyMs);
        host.stateSections()->add({"busy", [](bozo::state::Archive &) {},
                                   [&host, until, safeLate, busyFrom, frame = ~0ull, asked = 0u]() mutable -> std::string {
                                       if (std::chrono::steady_clock::now() < until)
                                       {
                                           std::this_thread::sleep_for(std::chrono::milliseconds(50)); // few frames meanwhile
                                           return "busy";
                                       }
                                       if (host.framesEnded() >= busyFrom)
                                       {
                                           if (host.lockstep())
                                               std::fprintf(stderr, "busy in lockstep\n");
                                           return "busy";
                                       }
                                       if (frame != host.framesEnded())
                                           frame = host.framesEnded(), asked = 0;
                                       return safeLate && asked++ == 0 ? "half-way" : "";
                                   }});
    }
    bozo::net::NetplayOptions options;
    options.gameTag = opt.gameTag;
    options.portVersion = portVersion;
    options.hold = net.hold;
    options.cardFolder = opt.cardDir;
    options.holdPlayers = net.holdPlayers;
    bozo::net::Lockstep lockstep(host, options);
    if (!net.start(lockstep, error))
    {
        std::fprintf(stderr, "netplay: %s\n", error.c_str());
        return 2;
    }
    // --join-again: once the session is over, the player joins once more, from another thread as the settings window does.
    std::atomic<bool> done{false};
    std::thread again;
    if (joinAgain)
        again = std::thread([&] {
            for (auto st = lockstep.status(); st.hasSession && !st.session.ended && !done; st = lockstep.status())
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            std::this_thread::sleep_for(std::chrono::milliseconds(500)); // the game plays some frames more
            std::string why;
            if (!done)
                std::fprintf(stderr, "join again: %s\n", net.start(lockstep, why) ? "started" : why.c_str());
        });
    const uint64_t frames = host.run();
    done = true;
    if (again.joinable())
        again.join();
    lockstep.finish();
    if (!saveAfter.empty())
    {
        bozo::libs::McState &mc = host.libraries().mc;
        if (!mc.formatted) // the program has no card call: what its first one would do
            mc.makeReal(mc.hostDirectory, mc.date, false);
        mc.cards[0].create(saveAfter, false, mc.date).data = {1, 2, 3};
        mc.cards[0].changed(saveAfter);
    }
    uint32_t hash = 0, counter = 0;
    std::memcpy(&hash, d.runtime().memory.ram() + 0x181000, 4);
    std::memcpy(&counter, d.runtime().memory.ram() + 0x181004, 4);
    if (!dumpRam.empty())
        if (FILE *f = std::fopen(dumpRam.c_str(), "wb"))
        {
            std::fwrite(d.runtime().memory.ram(), 1, 0x2000000u, f);
            std::fclose(f);
        }
    std::printf("end: %llu frames, program frame %u, hash %08x, %s\n", static_cast<unsigned long long>(frames), counter, hash,
                host.endReason().empty() ? "every thread ended" : host.endReason().c_str());
    return host.endReason().rfind("FAULT", 0) == 0 ? 1 : 0;
}

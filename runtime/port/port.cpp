// The port API. See bozo/port.h and docs/specs/kernel.md section 3b.
#include "bozo/port.h"
#include <cstdio>
#include <cstdlib>

#include "bozo/ee/dispatcher.h"
#include "bozo/libs/libraries.h"

#include <algorithm>
#include <atomic>
#include <format>
#include <set>
#include "bozo/bench_env.h"

namespace bozo::port
{
    namespace
    {
        const Port *g_port = nullptr;
    }

    void Registry::registerFunction(uint32_t address, Function fn)
    {
        for (BozoFunctionEntry &e : functions_)
            if (e.address == address)
            {
                e.function = fn;
                return;
            }
        functions_.push_back({address, fn});
    }

    void Registry::vu0Program(uint32_t entry, Function fn)
    {
        for (BozoFunctionEntry &e : vu0Programs_)
            if (e.address == entry)
            {
                e.function = fn;
                return;
            }
        vu0Programs_.push_back({entry, fn});
    }

    Function Registry::find(uint32_t address) const
    {
        for (const BozoFunctionEntry &e : functions_)
            if (e.address == address)
                return e.function;
        return nullptr;
    }

    void setPort(const Port *p) { g_port = p; }
    const Port *port() { return g_port; }

    std::vector<uint32_t> undeclared(const Registry &registry, const BozoExternalEntry *table, size_t count)
    {
        std::set<uint32_t> declared;
        for (size_t i = 0; i < count; ++i)
            declared.insert(table[i].address);
        std::vector<uint32_t> out;
        for (const BozoFunctionEntry &e : registry.functions())
            if (!declared.count(e.address))
                out.push_back(e.address);
        return out;
    }

    ee::Dispatcher &dispatcher(Runtime *rt) { return *static_cast<ee::Dispatcher *>(rt->services); }
    ee::Kernel &kernel(Runtime *rt) { return dispatcher(rt).kernel(); }
    Host &host(Runtime *rt) { return *rt->port; }
    libs::Libraries &libraries(Runtime *rt) { return rt->port->libraries(); }
    audio::PortStream &audioStream(Runtime *rt) { return rt->port->libraries().portStream; }
    uint8_t *scratchpad(Runtime *rt) { return rt->memory.scratchpad(); }
    bool deterministic(Runtime *rt) { return !rt->port || rt->port->deterministic(); }
    bool realTime(Runtime *rt) { return rt->port && rt->port->realTime(); }

    uint64_t now(Runtime *rt) { return dispatcher(rt).now(); }
    uint64_t clockDrift(Runtime *rt) { return dispatcher(rt).clockOffset(); }
    bool hsyncLines(Runtime *rt) { return kernel(rt).hsyncTimeline(); }
    // the clock the game reads: the EE's plus the drift the bench gives (the clock offset less the boot's own time)
    static uint64_t readClock(Runtime *rt)
    {
        return dispatcher(rt).now() + dispatcher(rt).clockOffset() - kernel(rt).bootClock();
    }
    std::optional<uint32_t> givenArgument(uint32_t function)
    {
        const char *list = bench::env("PS2X_ARG_SET");
        for (const char *p = list; p && *p;)
        {
            char *end = nullptr;
            const unsigned long f = std::strtoul(p, &end, 16);
            if (end == p || *end != ':')
                break;
            const unsigned long v = std::strtoul(end + 1, &end, 16);
            if (f == function)
                return static_cast<uint32_t>(v);
            p = *end == ',' ? end + 1 : end;
        }
        return std::nullopt;
    }

    void seedHook(uint8_t *rdram, R5900Context *ctx, Runtime *rt)
    {
        const uint32_t address = ctx->pc; // an override is reached with ctx->pc at its address
        static bool done = false;
        if (!done)
        {
            done = true;
            const char *logged = bench::env("PS2X_SEED_LOG");
            if (const auto given = givenArgument(address))
            {
                std::fprintf(stderr, "[bench] seed %#x given %#x (the game's own %#x)\n", address, *given, getRegU32(ctx, 4));
                setRegU32(ctx, 4, *given);
            }
            if (logged && std::strtoul(logged, nullptr, 16) == address)
                std::fprintf(stderr, "[bench] seed %#x a0 %#x\n", address, getRegU32(ctx, 4));
        }
        if (RecompiledFunction own = rt->functions.generated(address))
            own(rdram, ctx, rt);
    }

    uint64_t lineTimer(Runtime *rt) { return kernel(rt).hblanksAt(readClock(rt)) - kernel(rt).bootT3Lines(); }
    uint64_t cyclesToNextHblank(Runtime *rt)
    {
        const uint64_t at = readClock(rt), next = kernel(rt).nextHblankAt(at);
        return next > at ? next - at : 1;
    }

    void accountCycles(Runtime *rt, R5900Context *ctx, uint64_t cycles)
    {
        // As a checkpoint would, it takes the timer-poll cycles pending, which the time charged here covers (match1p
        // #17538393: a frame end charging a field leaves none pending after its T0 read; #17541951, charging nothing,
        // leaves its 512).
        ee::Dispatcher &d = dispatcher(rt);
        if (cycles == 0)
            return;
        d.setTimerPending(0);
        d.setNow(ctx, d.now(ctx) + cycles);
    }

    uint64_t vblankCount(Runtime *rt) { return kernel(rt).vblankCount(); }

    int32_t currentThread(Runtime *rt)
    {
        const ee::Thread *t = dispatcher(rt).currentThread();
        return t ? t->id : 0;
    }

    uint32_t currentPriority(Runtime *rt)
    {
        const ee::Thread *t = dispatcher(rt).currentThread();
        return t ? t->priority : 0;
    }

    int32_t changePriority(Runtime *rt, int32_t thread, uint32_t priority, uint32_t &old)
    {
        const int32_t r = kernel(rt).changePriority(thread, priority, false);
        if (r < 0)
            return r;
        old = static_cast<uint32_t>(r);
        return 0;
    }

    int32_t rotateReadyQueue(Runtime *rt, uint32_t priority) { return kernel(rt).rotateReadyQueue(priority, false); }

    bool transfer(Runtime *rt, R5900Context *ctx)
    {
        ee::Dispatcher &d = dispatcher(rt);
        if (!d.kernel().transfer(false))
            return false;
        d.leave(ctx, ctx->pc);
        return true;
    }

    uint32_t ioRead32(Runtime *rt, R5900Context *ctx, uint32_t address)
    {
        libs::IoState &io = libraries(rt).io;
        io.hostAccess = true;
        const uint32_t v = static_cast<uint32_t>(bozo_io_read(ctx, rt, address, 4));
        io.hostAccess = false;
        return v;
    }

    void ioWrite32(Runtime *rt, R5900Context *ctx, uint32_t address, uint32_t value)
    {
        libs::IoState &io = libraries(rt).io;
        io.hostAccess = true;
        bozo_io_write(ctx, rt, address, 4, value);
        io.hostAccess = false;
    }

    void frameEnd(Runtime *rt, R5900Context *ctx) { rt->port->frameEnd(rt, ctx); }

    void callLibrary(Runtime *rt, R5900Context *ctx, uint32_t address)
    {
        if (!rt->port->callLibrary(rt, ctx, address))
            static_cast<ee::Dispatcher *>(rt->services)->host().fault(dispatcher(rt), ctx,
                std::format("an override calls the library at 0x{:x}, which nothing native answers", address));
    }
}

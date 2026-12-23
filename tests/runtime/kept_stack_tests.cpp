// Native code that waits in the middle (kernel.md section 3c): two threads each hold values in C++ locals over a WaitSema
// that blocks, and find them again; a thread ended while it waits so is started again; a run's end crosses the stacks.
#include "bozo/ee/dispatcher.h"
#include <cstdio>
#include <stdexcept>
#include <string>
using namespace bozo::ee;

namespace
{
    constexpr uint32_t kWait = 0x200000, kSignal = 0x200010, kTerminate = 0x200020, kStart = 0x200030;
    Dispatcher *g_d = nullptr;
    int g_sema[2], g_worker = 0, g_doomed = 0;
    std::string g_log;
    int g_switches = 0;

    void check(bool ok, const char *what)
    {
        if (!ok)
            throw std::runtime_error(what);
    }
    struct Done
    {
    };
    struct TestHost final : Host
    {
        void libraryCall(Dispatcher &, R5900Context *, uint32_t) override { throw std::runtime_error("library"); }
        void vu0Microprogram(Dispatcher &, R5900Context *, uint32_t) override { throw std::runtime_error("VU"); }
        void ioRead(Dispatcher &, R5900Context *, uint32_t, uint32_t, uint64_t[2]) override { throw std::runtime_error("IO"); }
        void ioWrite(Dispatcher &, R5900Context *, uint32_t, uint32_t, const uint64_t[2]) override { throw std::runtime_error("IO"); }
        void fault(Dispatcher &, R5900Context *, const std::string &s) override { throw std::runtime_error(s); }
        void idle(Dispatcher &, uint64_t, uint64_t) override { throw Done{}; }
    };
    // A kernel call from native code whose locals must live on: the call's return point is `back`.
    void kernelCall(uint8_t *ram, R5900Context *ctx, Runtime *rt, uint32_t entry, int32_t a0, uint32_t back)
    {
        ctx->r[4].sd[0] = a0;
        ctx->r[31].uw[0] = back;
        g_d->keepStack(true);
        bozo_call_indirect(ram, ctx, rt, entry);
        g_d->keepStack(false);
        check(ctx->pc == back, "the call did not come back to its return point");
    }
    void first(uint8_t *ram, R5900Context *ctx, Runtime *rt)
    {
        volatile int local = 41; // on this host stack only
        g_log += 'a';
        kernelCall(ram, ctx, rt, kWait, g_sema[0], 0x100010);
        check(local == 41, "a local was lost over the wait");
        check(g_d->currentThread()->id == 1, "another thread runs on the stack");
        g_log += 'd';
        local = 42;
        kernelCall(ram, ctx, rt, kSignal, g_sema[1], 0x100018); // the worker has the lower priority: it goes on after
        kernelCall(ram, ctx, rt, kTerminate, g_doomed, 0x100020);
        kernelCall(ram, ctx, rt, kStart, g_doomed, 0x100028);
        kernelCall(ram, ctx, rt, kWait, g_sema[0], 0x100030); // never signalled again: the run ends idle
        check(false, "a wait nobody ends came back");
    }
    void second(uint8_t *ram, R5900Context *ctx, Runtime *rt)
    {
        volatile int local = 7;
        g_log += 'b';
        kernelCall(ram, ctx, rt, kSignal, g_sema[0], 0x100110); // the first thread runs at once
        check(local == 7, "a local was lost over the switch");
        g_log += 'e';
        kernelCall(ram, ctx, rt, kWait, g_sema[1], 0x100118);
        g_log += 'f';
        check(g_d->unsaveable() != "", "guest code runs: no state can be taken");
        kernelCall(ram, ctx, rt, kWait, g_sema[1], 0x100120);
        check(false, "a wait nobody ends came back");
    }
    void doomed(uint8_t *ram, R5900Context *ctx, Runtime *rt)
    {
        g_log += 'c';
        kernelCall(ram, ctx, rt, kWait, g_sema[1], 0x100210);
        check(false, "a terminated thread went on");
    }
} // namespace

int main()
{
    try
    {
        TestHost host;
        Dispatcher d(host);
        g_d = &d;
        d.keepStacks = true;
        d.stackSwitched = [](uint64_t (&words)[8], bool leaving) {
            if (leaving)
                words[3] = 0x1234;
            else
                check(words[3] == 0x1234, "the port's words were lost");
            ++g_switches;
        };
        const BozoFunctionEntry functions[] = {{0x100000, first}, {0x100100, second}, {0x100200, doomed}};
        const BozoResumeEntry resumes[] = {{0x100000, 0x100080, first}, {0x100100, 0x100180, second}, {0x100200, 0x100280, doomed}};
        d.setFunctions(functions, 3, resumes, 3);
        d.bindKernelCall(kWait, KernelCall::WaitSema);
        d.bindKernelCall(kSignal, KernelCall::SignalSema);
        d.bindKernelCall(kTerminate, KernelCall::TerminateThread);
        d.bindKernelCall(kStart, KernelCall::StartThread);
        d.boot(0x100000, 0x1fff000);
        for (int &s : g_sema)
            s = d.kernel().createSema(0, 10, 0, 0);
        g_doomed = d.kernel().createThread(0x100200, 0x190000, 0x1000, 2, 0, 0, 0);
        g_worker = d.kernel().createThread(0x100100, 0x180000, 0x1000, 3, 0, 0, 0);
        d.kernel().startThread(g_worker, 0, false);
        d.kernel().startThread(g_doomed, 0, false);
        try
        {
            d.run();
            check(false, "the run did not end");
        }
        catch (const Done &)
        {
        }
        std::printf("order %s, %d switches\n", g_log.c_str(), g_switches);
        check(g_log == "acbdcef" || g_log == "acbdcfe" || g_log == "acbdce", "the threads ran in another order");
        check(!d.unsaveable().empty(), "a state would lose the waiting stacks");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}

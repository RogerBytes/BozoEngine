// A game's critical section (di ... ei): Dispatcher::holdInterruptsOff keeps other threads out of it. No game code.
#include "bozo/ee/dispatcher.h"
#include "bozo/recomp.h"

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace bozo::ee;

namespace
{
    struct Done
    {
    };

    struct TestHost final : Host
    {
        unsigned ended = 0;
        void libraryCall(Dispatcher &, R5900Context *, uint32_t) override { throw std::runtime_error("library"); }
        void vu0Microprogram(Dispatcher &, R5900Context *, uint32_t) override { throw std::runtime_error("VU"); }
        void ioRead(Dispatcher &, R5900Context *, uint32_t, uint32_t, uint64_t[2]) override { throw std::runtime_error("IO"); }
        void ioWrite(Dispatcher &, R5900Context *, uint32_t, uint32_t, const uint64_t[2]) override { throw std::runtime_error("IO"); }
        void fault(Dispatcher &, R5900Context *, const std::string &s) override { throw std::runtime_error(s); }
        void threadEnded(Dispatcher &, Thread &) override
        {
            if (++ended == 2)
                throw Done{};
        }
        void idle(Dispatcher &, uint64_t, uint64_t) override { throw std::runtime_error("unexpected idle"); }
    };

    Dispatcher *dispatcher = nullptr;
    int worker = 0;
    int step = 0, steps = 0; // the main thread's place in its section, and the section's length
    std::string order;

    // The main thread: di, a loop of checkpoints in which an interrupt's handler wakes the worker (of a higher
    // priority), ei, and a loop after it.
    void mainThread(uint8_t *ram, R5900Context *ctx, Runtime *rt)
    {
        if (step == 0)
        {
            bozo_set_interrupts(ram, ctx, rt, false);
            order += "[";
        }
        while (step < steps)
        {
            if (++step == 3)
            {
                dispatcher->kernel().wakeupThread(worker, true);
                ctx->cycleLimit = 0; // (an event's time has come)
            }
            if (bozo::checkpoint(ram, ctx, rt, 32, 0x100010u))
                return;
        }
        if (step == steps)
        {
            order += "]";
            bozo_set_interrupts(ram, ctx, rt, true);
        }
        while (step < steps + 4)
        {
            ++step;
            if (bozo::checkpoint(ram, ctx, rt, 32, 0x100010u))
                return;
        }
        order += "m";
        ctx->pc = 0;
    }

    void workerThread(uint8_t *ram, R5900Context *ctx, Runtime *rt)
    {
        if (ctx->pc == 0x100100)
        {
            ctx->r[31].uw[0] = 0x100108;
            bozo_call_indirect(ram, ctx, rt, 0x200000); // SleepThread
            throw std::runtime_error("SleepThread did not stop");
        }
        order += "w";
        ctx->pc = 0;
    }

    std::string run(bool hold, int length)
    {
        TestHost host;
        Dispatcher d(host);
        dispatcher = &d;
        step = 0;
        steps = length;
        order.clear();
        const BozoFunctionEntry functions[] = {{0x100000, mainThread}, {0x100100, workerThread}};
        const BozoResumeEntry resumes[] = {{0x100000, 0x100020, mainThread}, {0x100100, 0x100110, workerThread}};
        d.setFunctions(functions, 2, resumes, 2);
        d.bindKernelCall(0x200000, KernelCall::SleepThread);
        d.holdInterruptsOff = hold;
        d.boot(0x100000, 0x1fff000);
        d.kernel().changePriority(1, 10, false);
        worker = d.kernel().createThread(0x100100, 0x180000, 0x1000, 1, 0, 0, 0);
        d.kernel().startThread(worker, 0, false);
        try
        {
            d.run();
        }
        catch (const Done &)
        {
        }
        return order;
    }

    int failures = 0;
    void expect(const std::string &got, const char *want, const char *what)
    {
        if (got == want)
            return;
        std::printf("FAILED: %s: %s, not %s\n", what, got.c_str(), want);
        ++failures;
    }
}

int main()
{
    try
    {
        expect(run(false, 100), "[w]m", "off: the worker runs inside the section");
        expect(run(true, 100), "[]wm", "on: it waits for ei, and runs at once then");
        expect(run(true, 10000), "[w]m", "on: a section longer than a time slice does not hold for ever");
    }
    catch (const std::exception &e)
    {
        std::printf("FAILED: %s\n", e.what());
        return 1;
    }
    if (!failures)
        std::puts("interrupts off: ok");
    return failures != 0;
}

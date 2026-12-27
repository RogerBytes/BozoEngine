// bozo-instr-tests: runs every instruction test case's recompiled code on a fresh context and guest RAM, and checks
// the results. Exit code 0 when all pass.
//
//   bozo-instr-tests [substring]   (only the cases whose name contains it)
#include "cases.h"

#include "instr_functions.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>

using namespace itest;

int main(int argc, char **argv)
{
    const char *filter = argc > 1 ? argv[1] : nullptr;
    const auto &cases = allCases();
    // RAM then the scratchpad, one block as the runtime's GuestMemory (runtime.h, kFlatScratchpadOffset): the generated
    // code reaches the scratchpad in place, right after RAM.
    constexpr uint32_t kScratchpadInFlat = bozo::kScratchpadInFlat;
    std::unique_ptr<uint8_t[]> ram(new uint8_t[kScratchpadInFlat + sizeof(Runtime::scratchpad)]);
    auto rt = std::make_unique<Runtime>();
    int passed = 0, failed = 0, stopped = 0;
    // Each case through its function, then through its resume entry (the dispatcher's way in, at ctx->pc).
    for (size_t run = 0; run < cases.size() * 2; ++run)
    {
        const size_t i = run / 2;
        const bool resumed = run % 2;
        const Case &c = cases[i];
        if (filter && c.name.find(filter) == std::string::npos)
            continue;
        const Env e = envFor(i);
        std::fill(ram.get(), ram.get() + kScratchpadInFlat + sizeof(Runtime::scratchpad), uint8_t(0));
        *rt = Runtime();
        rt->table = instr_function_table;
        rt->tableSize = instr_function_count;
        auto ctx = std::make_unique<R5900Context>();
        for (const auto &[addr, word] : c.data)
            wr32(ram.get(), addr, word);
        ctx->r[31].ud[0] = kReturnSentinel;
        c.setup(*ctx, ram.get(), *rt);

        const BozoFunctionEntry *end = instr_function_table + instr_function_count;
        const BozoFunctionEntry *fn = std::lower_bound(instr_function_table, end, e.base,
                                                       [](const BozoFunctionEntry &x, uint32_t a) { return x.address < a; });
        Checker k(c.name);
        if (fn == end || fn->address != e.base)
            k.eq("function in the table", 0, 1);
        else
        {
            std::memcpy(ram.get() + kScratchpadInFlat, rt->scratchpad, sizeof(rt->scratchpad));
            if (resumed)
            {
                const BozoResumeEntry *r = std::find_if(instr_resume_table, instr_resume_table + instr_resume_count,
                                                        [&](const BozoResumeEntry &x) { return e.base >= x.start && e.base < x.end; });
                ctx->pc = e.base;
                r->resume(ram.get(), ctx.get(), rt.get());
            }
            else
                fn->function(ram.get(), ctx.get(), rt.get());
            std::memcpy(rt->scratchpad, ram.get() + kScratchpadInFlat, sizeof(rt->scratchpad));
            c.check(k, *ctx, ram.get(), *rt);
            for (const auto &ev : rt->events)
                if (ev.rfind("unimplemented", 0) == 0 || ev.rfind("unknown-target", 0) == 0)
                    k.eq(("unexpected runtime event: " + ev).c_str(), 0, 1);
            k.eq("r0", ctx->r[0].ud[0] | ctx->r[0].ud[1], 0);
            // A stop thrown from inside passes through the recompiled functions.
            if (std::any_of(rt->events.begin(), rt->events.end(), [](const std::string &ev) { return ev.starts_with("syscall"); }))
            {
                auto again = std::make_unique<R5900Context>();
                again->r[31].ud[0] = kReturnSentinel;
                c.setup(*again, ram.get(), *rt);
                rt->stopAtSyscall = true;
                bool caught = false;
                try
                {
                    fn->function(ram.get(), again.get(), rt.get());
                }
                catch (const StopTest &)
                {
                    caught = true;
                }
                k.eq("a stop passes", caught, 1);
                ++stopped;
            }
        }
        if (k.failures() == 0)
            ++passed;
        else
            ++failed;
    }
    std::printf("instruction tests: %d passed, %d failed, %d stops\n", passed, failed, stopped);
    return failed == 0 && (filter || stopped) ? 0 : 1;
}

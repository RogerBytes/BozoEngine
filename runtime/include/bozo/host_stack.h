// A host stack of its own that code can run on and be switched away from (Windows fibers, ucontext elsewhere): the
// dispatcher keeps one where native code waits in the middle (docs/specs/kernel.md section 3c).
#pragma once

#include <functional>

namespace bozo
{
    class HostStack
    {
    public:
        // The calling thread's own stack, to come back to. One a thread at a time.
        HostStack();
        // A new stack: `body` runs on it at the first switchTo and must switch away at its end, never return.
        explicit HostStack(std::function<void()> body);
        // A stack that is not running: what lives on it is dropped, not unwound.
        ~HostStack();
        HostStack(const HostStack &) = delete;
        HostStack &operator=(const HostStack &) = delete;
        // Leaves the running stack where it is (`from`) and goes on on this one.
        void switchTo(HostStack &from);

        std::function<void()> body;

    private:
        void *handle_ = nullptr; // the fiber, or the ucontext_t
        void *memory_ = nullptr; // ucontext: the stack's pages
        bool thread_ = false;    // the thread's own
    };
}

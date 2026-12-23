#include "bozo/host_stack.h"

#include <cstdint>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/mman.h>
#include <ucontext.h>
#endif

namespace bozo
{
    namespace
    {
        constexpr size_t kStackBytes = 16u << 20; // reserved; pages are taken as they are touched
        void runBody(void *self)
        {
            static_cast<HostStack *>(self)->body();
            std::abort(); // a body switches away, it does not return
        }
    }

#ifdef _WIN32
    HostStack::HostStack() : thread_(true)
    {
        handle_ = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
        if (!handle_)
            throw std::runtime_error("the thread cannot switch host stacks");
    }
    HostStack::HostStack(std::function<void()> b) : body(std::move(b))
    {
        handle_ = CreateFiberEx(1u << 16, kStackBytes, FIBER_FLAG_FLOAT_SWITCH, [](void *self) { runBody(self); }, this);
        if (!handle_)
            throw std::bad_alloc();
    }
    HostStack::~HostStack()
    {
        if (thread_)
            ConvertFiberToThread();
        else
            DeleteFiber(handle_);
    }
    void HostStack::switchTo(HostStack &) { SwitchToFiber(handle_); }
#else
    HostStack::HostStack() : handle_(new ucontext_t{}), thread_(true) {}
    HostStack::HostStack(std::function<void()> b) : body(std::move(b))
    {
        memory_ = mmap(nullptr, kStackBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (memory_ == MAP_FAILED)
            throw std::bad_alloc();
        auto *c = new ucontext_t{};
        handle_ = c;
        getcontext(c);
        c->uc_stack.ss_sp = memory_;
        c->uc_stack.ss_size = kStackBytes;
        c->uc_link = nullptr;
        // makecontext's arguments are ints: the pointer in two halves.
        const auto self = reinterpret_cast<uintptr_t>(this);
        makecontext(c, reinterpret_cast<void (*)()>(+[](unsigned high, unsigned low) {
                        runBody(reinterpret_cast<void *>(static_cast<uintptr_t>(high) << 32 | low));
                    }),
                    2, static_cast<unsigned>(self >> 32), static_cast<unsigned>(self));
    }
    HostStack::~HostStack()
    {
        delete static_cast<ucontext_t *>(handle_);
        if (memory_)
            munmap(memory_, kStackBytes);
    }
    void HostStack::switchTo(HostStack &from)
    {
        swapcontext(static_cast<ucontext_t *>(from.handle_), static_cast<ucontext_t *>(handle_));
    }
#endif
}

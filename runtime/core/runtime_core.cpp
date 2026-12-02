// BozoEngine's runtime core: runtime_api.h on top of guest memory, the function table and the services interface.
// See bozo/runtime.h.
#include "bozo/runtime.h"

#include "bozo/ops_mem.h"
#include "bozo/port.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <stdexcept>

bool bozo_native_instruction(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t pc)
{
    return rt->port && rt->port->nativeInstruction(rdram, ctx, rt, pc);
}

namespace bozo
{
    GuestMemory::GuestMemory() : flat_(new uint8_t[kFlatBytes]) { std::memset(flat_.get(), 0, kFlatBytes); }

    int64_t GuestMemory::flatOffset(uint32_t address, uint32_t size)
    {
        if (address >= kScratchpadBase && address - kScratchpadBase + uint64_t(size) <= kScratchpadBytes)
            return kFlatScratchpadOffset + (address - kScratchpadBase);
        if (address >= kVu0DataBase && address - kVu0DataBase + uint64_t(size) <= kVu0DataBytes)
            return kFlatVu0Offset + (address - kVu0DataBase);
        const uint32_t phys = physicalAddress(address);
        if (uint64_t(phys) + size <= kRamSize)
            return kFlatRamOffset + phys;
        return -1;
    }

    const BozoResumeEntry *FunctionTable::resumeEntry(uint32_t pc) const
    {
        bool reserved = false;
        const Module *module = moduleAt(pc, reserved);
        const BozoResumeEntry *resume = module ? module->resume : resume_;
        const size_t count = module ? module->resumeCount : resumeCount_;
        if ((!module && reserved) || !count)
            return nullptr;
        const BozoResumeEntry *end = resume + count;
        const BozoResumeEntry *it =
            std::upper_bound(resume, end, pc, [](uint32_t a, const BozoResumeEntry &e) { return a < e.start; });
        if (it == resume)
            return nullptr;
        --it;
        return pc < it->end ? it : nullptr;
    }

    RecompiledFunction FunctionTable::generated(uint32_t address) const
    {
        bool reserved = false;
        const Module *module = moduleAt(address, reserved);
        const BozoFunctionEntry *table = module ? module->functions : table_;
        const size_t count = module ? module->count : count_;
        if ((!module && reserved) || !count)
            return nullptr;
        const BozoFunctionEntry *end = table + count;
        const BozoFunctionEntry *it =
            std::lower_bound(table, end, address, [](const BozoFunctionEntry &e, uint32_t a) { return e.address < a; });
        return it != end && it->address == address ? it->function : nullptr;
    }

    void FunctionTable::addModule(uint32_t start, uint32_t end, const uint8_t *resident,
                                 std::vector<uint8_t> identity, const BozoFunctionEntry *functions, size_t count,
                                 const BozoResumeEntry *resume, size_t resumeCount)
    {
        if (start >= end || !resident || identity.empty() || identity.size() > uint64_t(end) - start ||
            (count && !functions) || (resumeCount && !resume))
            throw std::invalid_argument("invalid native module registration");
        uint32_t inner = end;
        for (Module &other : modules_)
        {
            if (other.start > start && other.start < end)
                inner = std::min(inner, other.start);
            if (start > other.start && start < other.end)
                other.inner = std::min(other.inner, start);
        }
        modules_.push_back({start, end, inner, resident, std::move(identity), functions, count, resume, resumeCount});
        modulesLow_ = std::min(modulesLow_, start);
        modulesHigh_ = std::max(modulesHigh_, end);
        lastModule_ = nullptr; // the vector may have moved
    }

    const FunctionTable::Module *FunctionTable::moduleAt(uint32_t address, bool &reserved) const
    {
        if (address < modulesLow_ || address >= modulesHigh_)
            return nullptr;
        // The modules found last, most recent first, asked before the whole list (the module found last alone, kept in the
        // header, missed at each switch: a game's frame goes back and forth between a few modules, and each miss scanned
        // every module, comparing the identity of each one loaded over the same addresses). Kept here, so the header's
        // layout stays; reset when the module list changes (its storage or its size).
        struct Recent
        {
            const FunctionTable *table = nullptr;
            const Module *data = nullptr;
            size_t size = 0;
            std::array<const Module *, 4> modules{};
        };
        thread_local Recent recent;
        if (recent.table != this || recent.data != modules_.data() || recent.size != modules_.size())
            recent = Recent{this, modules_.data(), modules_.size(), {}};
        if (const Module *last = lastModule_; last && recent.modules[0] != last)
            recent.modules[0] = last; // the header's slot (set by the full scan below, cleared on change) stays the first
        for (size_t i = 0; i < recent.modules.size(); ++i)
        {
            const Module *candidate = recent.modules[i];
            if (!candidate)
                break;
            if (address >= candidate->start && address < candidate->inner &&
                std::memcmp(candidate->resident, candidate->identity.data(), candidate->identity.size()) == 0)
            {
                for (size_t j = i; j > 0; --j)
                    recent.modules[j] = recent.modules[j - 1];
                recent.modules[0] = candidate;
                lastModule_ = candidate;
                reserved = true;
                return candidate;
            }
        }
        const Module *active = nullptr;
        for (const Module &module : modules_)
        {
            if (address < module.start || address >= module.end)
                continue;
            reserved = true;
            if (std::memcmp(module.resident, module.identity.data(), module.identity.size()) != 0)
                continue;
            // Two resident modules over the address: the higher one was loaded over the other's tail.
            if (active && active->start == module.start)
                throw std::runtime_error("ambiguous native module identity");
            if (!active || module.start > active->start)
                active = &module;
        }
        if (active)
        {
            size_t at = recent.modules.size() - 1;
            for (size_t i = 0; i < recent.modules.size(); ++i)
                if (recent.modules[i] == active)
                {
                    at = i;
                    break;
                }
            for (size_t j = at; j > 0; --j)
                recent.modules[j] = recent.modules[j - 1];
            recent.modules[0] = active;
            lastModule_ = active;
        }
        return active;
    }

    void FunctionTable::setOverride(uint32_t address, RecompiledFunction fn)
    {
        auto it = std::lower_bound(overrides_.begin(), overrides_.end(), address,
                                   [](const BozoFunctionEntry &e, uint32_t a) { return e.address < a; });
        if (it != overrides_.end() && it->address == address)
            it->function = fn;
        else
            overrides_.insert(it, BozoFunctionEntry{address, fn});
    }

    RecompiledFunction FunctionTable::override(uint32_t address) const
    {
        auto it = std::lower_bound(overrides_.begin(), overrides_.end(), address,
                                   [](const BozoFunctionEntry &e, uint32_t a) { return e.address < a; });
        return it != overrides_.end() && it->address == address ? it->function : nullptr;
    }
}

using bozo::GuestMemory;

void bozo_call_indirect(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t target)
{
    if (RecompiledFunction o = rt->functions.override(target))
    {
        ctx->pc = target;
        o(rdram, ctx, rt);
        // It returned to its caller (what a tail call's caller returns to), unless a stop was deferred inside a native
        // out-call: the context's pc then says where the thread goes on, and the callers return up to the out-call.
        if (!rt->stopDeferred)
            ctx->pc = ctx->r[31].uw[0];
        return;
    }
    if (RecompiledFunction f = rt->functions.generated(target))
    {
        f(rdram, ctx, rt);
        return;
    }
    rt->services->unknownTarget(rdram, ctx, rt, target);
}

void bozo_tail_call(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t target)
{
    rt->tailCall = true;
    bozo_call_indirect(rdram, ctx, rt, target);
    rt->tailCall = false;
}

void bozo_yield(uint8_t *rdram, R5900Context *ctx, Runtime *rt) { rt->services->yield(rdram, ctx, rt); }
void bozo_leave(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t pc) { rt->services->leaveAt(rdram, ctx, rt, pc); }
bool bozo_jump(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t target)
{
    return rt->services->jump(rdram, ctx, rt, target);
}
void bozo_resume_failed(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t pc)
{
    rt->services->resumeFailed(rdram, ctx, rt, pc);
}

void bozo_syscall(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t code) { rt->services->syscall(rdram, ctx, rt, code); }
void bozo_break(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t code) { rt->services->breakpoint(rdram, ctx, rt, code); }
void bozo_trap(uint8_t *rdram, R5900Context *ctx, Runtime *rt) { rt->services->trap(rdram, ctx, rt); }
void bozo_unimplemented(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t word)
{
    rt->services->unimplemented(rdram, ctx, rt, word);
}

uint32_t bozo_cop0_read(R5900Context *ctx, Runtime *rt, uint32_t reg)
{
    if (reg == bozo::kCop0Status)
        return rt->cop0Status;
    return rt->services->cop0Read(ctx, rt, reg);
}
void bozo_cop0_write(R5900Context *ctx, Runtime *rt, uint32_t reg, uint32_t value)
{
    if (reg == bozo::kCop0Status)
        rt->cop0Status = value;
    else
        rt->services->cop0Write(ctx, rt, reg, value);
}
void bozo_set_interrupts(uint8_t *rdram, R5900Context *ctx, Runtime *rt, bool enabled)
{
    rt->cop0Status = enabled ? (rt->cop0Status | bozo::kStatusEIE) : (rt->cop0Status & ~bozo::kStatusEIE);
    rt->services->interruptsChanged(rdram, ctx, rt, enabled);
}
bool bozo_cop0_condition(R5900Context *ctx, Runtime *rt) { return rt->services->cop0Condition(ctx, rt); }
void bozo_eret(uint8_t *rdram, R5900Context *ctx, Runtime *rt) { rt->services->eret(rdram, ctx, rt); }

uint8_t *bozo_vu0_memory(Runtime *rt) { return rt->memory.vu0Data(); }
void bozo_vu0_callms(uint8_t *rdram, R5900Context *ctx, Runtime *rt, uint32_t address)
{
    rt->services->vu0CallMicroprogram(rdram, ctx, rt, address);
}
uint32_t bozo_vu0_control_read(R5900Context *ctx, Runtime *rt, uint32_t reg) { return rt->services->vu0ControlRead(ctx, rt, reg); }
void bozo_vu0_control_write(R5900Context *ctx, Runtime *rt, uint32_t reg, uint32_t value)
{
    rt->services->vu0ControlWrite(ctx, rt, reg, value);
}

uint8_t *bozo_memory_slow(uint8_t *, Runtime *rt, uint32_t address, uint32_t size, bool)
{
    return rt->memory.hostPointer(address, size);
}
uint64_t bozo_io_read(R5900Context *ctx, Runtime *rt, uint32_t address, uint32_t size)
{
    uint64_t v[2] = {0, 0};
    rt->services->ioRead(ctx, rt, address, size, v);
    return v[0];
}
namespace bozo::port
{
    namespace
    {
        std::atomic<StorePatch> g_storePatch{nullptr};
    }
    void setStorePatch(StorePatch patch) { g_storePatch.store(patch, std::memory_order_release); }
    StorePatch storePatch() { return g_storePatch.load(std::memory_order_acquire); }
}

void bozo_io_write(R5900Context *ctx, Runtime *rt, uint32_t address, uint32_t size, uint64_t value)
{
    const uint64_t v[2] = {value, 0};
    rt->services->ioWrite(ctx, rt, address, size, v);
}
void bozo_io_read128(R5900Context *ctx, Runtime *rt, uint32_t address, uint64_t out[2])
{
    rt->services->ioRead(ctx, rt, address, 16, out);
}
void bozo_io_write128(R5900Context *ctx, Runtime *rt, uint32_t address, const uint64_t value[2])
{
    rt->services->ioWrite(ctx, rt, address, 16, value);
}

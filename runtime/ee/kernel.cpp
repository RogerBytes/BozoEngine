// BozoEngine's EE kernel. See bozo/ee/kernel.h and docs/specs/kernel.md.
#include "bozo/ops_mem.h"
#include "bozo/ee/kernel.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "bozo/runtime.h"

#include <bit>

#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace bozo::ee
{
    namespace
    {
        constexpr uint64_t kEeClock = 294'912'000ull;
        // The vblank (INTC cause 2) starts every field; its end (cause 3) follows 147,456 EE cycles later (half a
        // millisecond: the reference's model, from the boot log's idle stretches).
        constexpr uint64_t kVblankLength = 147'456ull;
        // (29/12, bench: PS2X_VBLANK_PCSX2=1, in PS2X_PCSX2_LIKE; A834) the vblank's length as PCSX2 counts it
        // (Counters.cpp vSyncInfoCalc, interlaced): a frame (two fields) in 1/10000 cycles at the mode's frame rate,
        // a scanline of it, 24.5 scanlines in PAL, 22.5 otherwise, in its float arithmetic. PAL: 462,422 cycles,
        // against 147,456 here: SC3's main thread sets its scene (0x4f3808) inside PCSX2's vblank of vsync 434 (its
        // frame counted at the vblank's end), after this one's end (its scene a frame late).
        uint64_t pcsx2Vblank(uint64_t field, uint32_t lines)
        {
            constexpr double clock = 294'912'000.0;
            const bool pal = lines == 625;
            const double fps = pal ? 25.0 : (field == 4'915'200ull ? 30.0 : 59.94 / 2.0);
            const uint64_t frame = static_cast<uint64_t>(clock * 10000ull / fps);
            const uint64_t scanline = frame / lines;
            const uint64_t blank = static_cast<uint64_t>(static_cast<float>(scanline) * (pal ? 24.5f : 22.5f));
            return blank / 10000u;
        }
        constexpr uint32_t kIntcVblankStart = 2, kIntcVblankEnd = 3;
        constexpr uint32_t kAlarmKeys = 0x80000000u; // the deadline keys alarms own

        uint64_t fieldCycles(uint32_t numerator, uint32_t denominator)
        {
            return numerator ? kEeClock * denominator / numerator : 0;
        }
    }

    const char *opName(uint32_t op)
    {
        static const char *const names[] = {
            "?", "queue", "block", "wake", "irq", "task", "event", "create", "start", "exit", "terminate", "priority",
            "rotate", "suspend", "resume", "wakeup", "cancel-wakeup", "release-wait", "sema-create", "sema-delete",
            "signal", "poll-sema", "wait-sema", "flag-create", "flag-delete", "flag-set", "flag-clear", "flag-poll",
            "flag-wait", "alarm-set", "alarm-cancel", "handler-add", "handler-remove", "handler-enable", "cause-enable",
            "vsync-flag", "gs-vsync-callback", "field-rate", "thread-setup", "transfer", "deadline-set", "deadline-cancel"};
        return op < kOpCount ? names[op] : "?";
    }

    Kernel::Kernel()
    {
        fieldCycles_ = fieldCycles(60000, 1001); // NTSC until the game sets its field rate
        // (29/12, bench: PS2X_FIELD_UNSET_60=1, A780: PCSX2's vsyncs 4,915,200 EE cycles apart in the boot, the port's
        // 4,920,115) PCSX2's vertical frequency before SetGsCrt (GS_VideoMode::Uninitialized): 60.00 exactly
        // (pcsx2/Counters.cpp GetVerticalFrequency)
        if (const char *e = std::getenv("PS2X_FIELD_UNSET_60"); e && *e == '1')
            fieldCycles_ = fieldCycles(60, 1);
        // (25/12, bench: PS2X_PS2_IDS=1) the interrupt handlers numbered as the PS2's BIOS does: the game's first
        // AddIntcHandler gets 4 in PCSX2 (0x46CD00 at frame 3, A429), 1 here
        if (const char *e = std::getenv("PS2X_PS2_IDS"); e && *e == '1')
            nextIntcHandler_ = 4;
        // (29/12, bench: PS2X_BOOT_INTC=1, measured in A748) the INTC as the BIOS hands it to the game in PCSX2: the
        // vblank causes masked, their status bits already raised. PCSX2 sets INTC_STAT's bit at every vblank whatever
        // the mask (pcsx2/Hw.cpp hwIntcIrq, Counters.cpp VBLANK_S/VBLANK_E); masked, nothing acknowledges it. A748's
        // trace: the game's vblank handler (0x12cf40, called on the kernel's stack) ran at EE cycle 725,389,348, then at
        // 727,453,019 and every 5,898,240 (one PAL field) after: its first run was no vblank but the cause enabled by
        // the game, taken at once because already raised (the game's counter 0x473e08 going 0 -> 2 in vsync 148);
        // here both causes started unmasked, nothing was pending, the first run came at the next vblank.
        if (const char *e = std::getenv("PS2X_BOOT_INTC"); e && *e == '1')
        {
            intcMask_ &= ~((1u << 2) | (1u << 3));
            intcPending_ |= (1u << 2) | (1u << 3);
        }
        nextStart_ = fieldCycles_;
        // (29/12, bench: PS2X_BOOT_VBLANK_PHASE, A781) the port has no BIOS: its game starts at cycle 0, PCSX2's after
        // its BIOS, at its own place in a field. The first vblank's cycle, measured by the bench (the next vblank after
        // the game's first common step, both sides), so that the game's steps fall at the same place in their fields
        if (const char *e = std::getenv("PS2X_BOOT_VBLANK_PHASE"); e && *e)
            if (const uint64_t v = std::strtoull(e, nullptr, 10); v > 0 && v <= fieldCycles_)
                nextStart_ = v;
        nextEnd_ = nextStart_ + vblankLength();
        fieldPerFrame_ = std::getenv("PS2X_FIELD_PER_FRAME") != nullptr;
        // (30/12, bench: PS2X_HSYNC_PCSX2=1) the lines counted from the console's power-on as the reference counts them:
        // the BIOS's time before the game (PS2X_BOOT_CLOCK, measured by the bench) run through at the video mode the
        // console starts in (the reference's before any is set: the frame rate PS2X_FIELD_UNSET_60 gives, 525 lines,
        // interlaced), each of its vertical blanks a field apart, on the same phase as the game's first one
        if (const char *e = std::getenv("PS2X_BOOT_CLOCK"); e && *e)
            bootClock_ = std::strtoull(e, nullptr, 10);
        if (const char *e = std::getenv("PS2X_BOOT_T3_LINES"); e && *e)
            bootT3Lines_ = std::strtoull(e, nullptr, 10);
        if (const char *e = std::getenv("PS2X_HSYNC_PCSX2"); e && *e == '1')
        {
            hsyncOn_ = true;
            hsync_.setMode(0, fieldCycles_ == fieldCycles(60, 1) ? 30.0 : 59.94 / 2.0, 525, true);
            const uint64_t first = nextStart_ + bootClock_;
            for (uint64_t v = first % fieldCycles_; v < first; v += fieldCycles_)
                hsync_.vsyncStart(v);
        }
    }

    uint64_t Kernel::hblanksAt(uint64_t at) { return hsync_.hblanks(at + bootClock_); }
    uint64_t Kernel::nextHblankAt(uint64_t at) { return hsync_.nextHblank(at + bootClock_) - bootClock_; }

    bool Kernel::holdVblank() const
    {
        if (!fieldPerFrame_ || !frameThread_ || vblanksThisFrame_ == 0)
            return false;
        const auto it = threads_.find(frameThread_);
        if (it == threads_.end())
            return false;
        const Thread &t = *it->second;
        const bool waitsForVblank = (t.state == ThreadState::Waiting || t.state == ThreadState::WaitSuspended) &&
                                    t.waitReason == kWaitVblank;
        return !waitsForVblank;
    }

    void Kernel::emit(uint32_t op, std::initializer_list<uint32_t> args, uint64_t wide)
    {
        OpEvent e;
        e.op = op;
        e.origin = origin_;
        e.depth = depth_;
        e.originCall = origin_ == kOriginCall ? originCall_ : kNoCall;
        e.wide = wide;
        for (uint32_t a : args)
            if (e.argc < 16)
                e.args[e.argc++] = a;
        e.thread = running_;
        (observer_ ? observer_ : &defaultObserver_)->op(e);
    }

    Thread *Kernel::thread(int32_t id)
    {
        auto it = threads_.find(id);
        return it == threads_.end() ? nullptr : it->second.get();
    }

    // The ready queues hold the ready threads; the running thread is outside them (calllog: a thread that gives way
    // goes to the tail of its queue, behind the threads already there).
    void Kernel::noteQueue(uint32_t p)
    {
        const uint64_t bit = 1ull << (p & 63u);
        if (ready_[p].empty())
            readyMask_[p >> 6] &= ~bit;
        else
            readyMask_[p >> 6] |= bit;
    }

    int32_t Kernel::firstReady() const
    {
        // The lowest non-empty queue, by the mask of non-empty queues (the dispatcher asks at every pick, and at every
        // transfer: scanning 128 queues was ~2.5% of a 1P match's game thread).
        if (readyMask_[0])
            return ready_[std::countr_zero(readyMask_[0])].front();
        if (readyMask_[1])
            return ready_[64 + std::countr_zero(readyMask_[1])].front();
        return 0;
    }

    int32_t Kernel::best() const
    {
        const int32_t head = firstReady();
        if (running_ > 0)
            if (const Thread *r = threads_.count(running_) ? threads_.at(running_).get() : nullptr;
                r && r->state == ThreadState::Running)
            {
                if (!head || threads_.at(head)->priority >= r->priority)
                    return running_;
            }
        return head;
    }

    bool Kernel::sliceContender() const
    {
        auto it = threads_.find(running_);
        if (running_ <= 0 || it == threads_.end() || it->second->state != ThreadState::Running)
            return false;
        const uint32_t p = it->second->priority % kPriorities; // any non-empty queue at p or below
        if (p < 64)
            return (readyMask_[0] & (p == 63 ? ~0ull : (2ull << p) - 1u)) != 0;
        return readyMask_[0] != 0 || (readyMask_[1] & (p == 127 ? ~0ull : (2ull << (p - 64)) - 1u)) != 0;
    }

    void Kernel::runOrder(std::vector<int32_t> &out) const
    {
        out.clear();
        out.push_back(running_);
        for (const auto &q : ready_)
            for (int32_t id : q)
                out.push_back(id);
    }

    namespace
    {
        void freshContext(Frame &f)
        {
            f.ctx = R5900Context();
            f.ctx.vu0_q_bits = kOne;
            f.status = kFreshStatus;
            f.keep = 0;
            f.stack.reset(); // what waited on it when the thread was ended is gone
            f.last.fill(0);
            f.ran = false;
            f.parkedStack = 0;
        }
    }

    void Kernel::boot(uint32_t entry, uint32_t sp)
    {
        auto t = std::make_unique<Thread>();
        t->id = 1;
        t->state = ThreadState::Running;
        t->priority = t->initPriority = 0;
        auto f = std::make_unique<Frame>();
        freshContext(*f);
        f->ctx.r[29].ud[0] = sp;
        f->ctx.pc = entry;
        f->ctx.vu0_r = kOne;
        t->frames.push_back(std::move(f));
        running_ = 1;
        threads_[1] = std::move(t);
    }

    void Kernel::makeReady(Thread &t)
    {
        t.state = ThreadState::Ready;
        ready_[t.priority % kPriorities].push_back(t.id);
        noteQueue(t.priority % kPriorities);
    }

    void Kernel::removeFromQueue(Thread &t)
    {
        auto &q = ready_[t.priority % kPriorities];
        q.erase(std::remove(q.begin(), q.end(), t.id), q.end());
        noteQueue(t.priority % kPriorities);
    }

    void Kernel::deschedule(bool toTail)
    {
        if (running_ == 0)
            return;
        if (Thread *t = thread(running_); t && t->state == ThreadState::Running)
        {
            t->state = ThreadState::Ready;
            if (!t->pseudo)
            {
                auto &q = ready_[t->priority % kPriorities];
                if (toTail)
                    q.push_back(t->id);
                else
                    q.push_front(t->id);
                noteQueue(t->priority % kPriorities);
            }
        }
        running_ = 0;
    }

    // (28/12, bench: PS2X_THREAD_LOG=<first>-<last> frames) the threads the kernel switches to (priority, entry) and
    // those that block (reason, object): the order the game's threads run in a frame, set beside PCSX2's
    static bool benchThreadLog()
    {
        static const std::pair<uint64_t, uint64_t> span = [] {
            const char *e = std::getenv("PS2X_THREAD_LOG");
            if (!e || !*e)
                return std::pair<uint64_t, uint64_t>{1, 0};
            char *end = nullptr;
            const uint64_t a = std::strtoull(e, &end, 10);
            return std::pair<uint64_t, uint64_t>{a, *end == '-' ? std::strtoull(end + 1, nullptr, 10) : a};
        }();
        return bozo::g_benchFrame >= span.first && bozo::g_benchFrame <= span.second;
    }

    void Kernel::setRunning(int32_t id)
    {
        if (running_ == id)
            return;
        deschedule(false); // preempted: it runs again before the threads of its priority
        running_ = id;
        ++picks_;
        if (benchThreadLog())
            if (const Thread *l = thread(id))
                std::fprintf(stderr, "[bench] thread %d prio %u entry 0x%x pc 0x%x ra 0x%x cycle %llu frame %llu vsync %llu\n", id,
                             l->priority, l->entry, l->frames.empty() ? 0u : l->frames[0]->ctx.pc,
                             l->frames.empty() ? 0u : l->frames[0]->ctx.r[31].uw[0], static_cast<unsigned long long>(lastCycle_),
                             static_cast<unsigned long long>(bozo::g_benchFrame),
                             static_cast<unsigned long long>(bozo::g_benchVsync));
        if (Thread *t = thread(id); t && (t->state == ThreadState::Ready || t->pseudo))
        {
            removeFromQueue(*t);
            t->state = ThreadState::Running;
        }
    }

    // ---- Threads -----------------------------------------------------------------------------------------------

    int32_t Kernel::createThread(uint32_t entry, uint32_t stack, uint32_t stackSize, uint32_t priority, uint32_t gp,
                                 uint32_t attr, uint32_t option)
    {
        int32_t id = 2;
        if (!threads_.empty())
            id = std::max(id, threads_.rbegin()->first + 1);
        id = std::max(id, nextThreadId_);
        nextThreadId_ = id + 1;
        emit(kOpCreate, {static_cast<uint32_t>(id), entry, stack, stackSize, priority, gp, attr, option});
        auto t = std::make_unique<Thread>();
        t->id = id;
        t->entry = entry;
        t->stack = stack;
        t->stackSize = stackSize;
        t->priority = t->initPriority = priority;
        t->gp = gp;
        t->attr = attr;
        t->option = option;
        t->frames.push_back(std::make_unique<Frame>());
        threads_[id] = std::move(t);
        return id;
    }

    int32_t Kernel::startThread(int32_t id, uint32_t arg, bool interruptSafe)
    {
        Thread *t = thread(id);
        if (!t || t->state != ThreadState::Dormant)
            return -405; // KE_NOT_DORMANT
        emit(kOpStart, {static_cast<uint32_t>(id), arg, interruptSafe ? 1u : 0u});
        t->arg = arg;
        t->wakeupCount = 0;
        t->priority = t->initPriority;
        t->frames.resize(1);
        Frame &f = *t->frames[0];
        freshContext(f);
        f.ctx.r[4].sd[0] = static_cast<int32_t>(arg);
        f.ctx.r[28].sd[0] = static_cast<int32_t>(t->gp);
        f.ctx.r[29].sd[0] = static_cast<int32_t>(t->stack + t->stackSize);
        f.ctx.pc = t->entry;
        makeReady(*t);
        return id;
    }

    void Kernel::exitThread(int32_t id, bool deleted)
    {
        Thread *t = thread(id);
        if (!t)
            return;
        emit(kOpExit, {static_cast<uint32_t>(id), deleted ? 1u : 0u});
        removeFromQueue(*t);
        t->state = ThreadState::Dormant;
        if (running_ == id)
            running_ = 0;
        if (deleted)
            eraseThread(id); // ExitDeleteThread: the dispatcher is still in the thread's frame
    }

    int32_t Kernel::terminateThread(int32_t id, bool deleted, bool interruptSafe)
    {
        Thread *t = thread(id);
        if (!t)
            return -407; // KE_UNKNOWN_THID (match4p #11334755: TerminateThread of a thread that was never made)
        if (t->state == ThreadState::Dormant)
            return -413; // KE_DORMANT (calllog: TerminateThread of a thread that has ended)
        emit(kOpTerminate, {static_cast<uint32_t>(id), deleted ? 1u : 0u, interruptSafe ? 1u : 0u});
        removeFromQueue(*t);
        t->state = ThreadState::Dormant;
        dropHandlers(*t); // (an iTerminateThread from a handler stacked on the thread: its frame is being run)
        if (running_ == id)
            running_ = 0;
        if (deleted)
            eraseThread(id);
        return 0; // calllog: TerminateThread returns 0
    }

    int32_t Kernel::deleteThread(int32_t id, bool)
    {
        Thread *t = thread(id);
        if (!t)
            return -407; // KE_UNKNOWN_THID (match4p #11334756)
        if (t->state != ThreadState::Dormant)
            return -405;
        emit(kOpTerminate, {static_cast<uint32_t>(id), 1u});
        eraseThread(id);
        return 0; // calllog: DeleteThread returns 0
    }

    void Kernel::eraseThread(int32_t id)
    {
        const auto it = threads_.find(id);
        if (it == threads_.end())
            return;
        retiredThreads_.push_back(std::move(it->second));
        threads_.erase(it);
    }

    void Kernel::dropHandlers(Thread &t)
    {
        while (t.frames.size() > 1)
        {
            retiredFrames_.push_back(std::move(t.frames.back()));
            t.frames.pop_back();
        }
    }

    int32_t Kernel::changePriority(int32_t id, uint32_t priority, bool interruptSafe)
    {
        emit(kOpPriority, {static_cast<uint32_t>(id), priority, interruptSafe ? 1u : 0u});
        Thread *t = thread(id == 0 ? running_ : id);
        if (!t)
            return -406;
        const int32_t old = static_cast<int32_t>(t->priority);
        if (t->state == ThreadState::Ready)
        {
            removeFromQueue(*t);
            t->priority = priority;
            ready_[priority % kPriorities].push_back(t->id);
            noteQueue(priority % kPriorities);
        }
        else
            t->priority = priority;
        return old;
    }

    int32_t Kernel::rotateReadyQueue(uint32_t priority, bool interruptSafe)
    {
        emit(kOpRotate, {priority, interruptSafe ? 1u : 0u});
        // Rotating the running thread's own priority: it gives way at the next transfer, to the tail of its queue
        // (even when it is alone there: the dispatcher then picks it again). Another priority: the head of that
        // queue goes to its tail.
        if (Thread *t = thread(running_); t && t->state == ThreadState::Running && t->priority == priority % kPriorities)
            switchRequested_ = true;
        else if (auto &q = ready_[priority % kPriorities]; q.size() > 1)
        {
            q.push_back(q.front());
            q.pop_front();
        }
        // 0 (KE_OK), as the reference answers it (boot #228421: v0 0 after the rotations TMB makes, all through its
        // switchThread override; none has v0 the priority).
        return 0;
    }

    int32_t Kernel::sleepThread()
    {
        Thread *t = thread(running_);
        if (!t || t->depth() != 0)
            return -1; // SleepThread is a thread-context operation.
        if (t->wakeupCount != 0)
            t->wakeupCount = static_cast<int32_t>(static_cast<uint32_t>(t->wakeupCount) - 1u);
        else
            block(t->id, kWaitSleep, 0, 0, 0, false, 0, 0);
        return 0;
    }

    int32_t Kernel::wakeupThread(int32_t id, bool interruptSafe)
    {
        if (id == 0 || id == running_)
            return -406; // KE_ILLEGAL_THID: the SDK wrapper disallows self wakeup.
        Thread *t = thread(id);
        if (!t)
            return -407; // KE_UNKNOWN_THID
        if (t->state == ThreadState::Dormant)
            return -413; // KE_DORMANT
        emit(kOpWakeup, {static_cast<uint32_t>(id), interruptSafe ? 1u : 0u});
        Nested n(*this);
        if ((t->state == ThreadState::Waiting || t->state == ThreadState::WaitSuspended) &&
            t->waitReason == kWaitSleep)
            wake(id, 0, false, kWaitSleep);
        else
            t->wakeupCount = static_cast<int32_t>(static_cast<uint32_t>(t->wakeupCount) + 1u);
        return id; // SDK ABI returns the target id on success.
    }

    int32_t Kernel::cancelWakeupThread(int32_t id, bool interruptSafe)
    {
        Thread *t = thread(id == 0 ? running_ : id);
        if (!t)
            return -407;
        emit(kOpCancelWakeup, {static_cast<uint32_t>(id), interruptSafe ? 1u : 0u});
        const int32_t count = t->wakeupCount;
        t->wakeupCount = 0;
        return count;
    }

    int32_t Kernel::suspendThread(int32_t id, bool interruptSafe)
    {
        if (id == 0 || id == running_)
            return -406; // KE_ILLEGAL_THID
        Thread *t = thread(id);
        if (!t)
            return -407; // KE_UNKNOWN_THID
        if (t->state == ThreadState::Dormant)
            return -413; // KE_DORMANT
        emit(kOpSuspend, {static_cast<uint32_t>(id), interruptSafe ? 1u : 0u});
        if (t->state == ThreadState::Ready)
        {
            removeFromQueue(*t);
            t->state = ThreadState::Suspended;
        }
        else if (t->state == ThreadState::Waiting)
            t->state = ThreadState::WaitSuspended;
        return id;
    }

    int32_t Kernel::resumeThread(int32_t id, bool interruptSafe)
    {
        if (id == 0 || id == running_)
            return -406; // KE_ILLEGAL_THID
        Thread *t = thread(id);
        if (!t)
            return -407; // KE_UNKNOWN_THID
        if (t->state != ThreadState::Suspended && t->state != ThreadState::WaitSuspended)
            return -415; // KE_NOT_SUSPEND
        emit(kOpResume, {static_cast<uint32_t>(id), interruptSafe ? 1u : 0u});
        if (t->state == ThreadState::WaitSuspended)
            t->state = ThreadState::Waiting;
        else
            makeReady(*t);
        return id;
    }

    void Kernel::block(int32_t id, uint32_t reason, uint32_t object, uint32_t bits, uint32_t mode, bool completion,
                       uint64_t token, int32_t fixedResult)
    {
        emit(kOpBlock, {static_cast<uint32_t>(id), reason, object, bits, mode, completion ? 1u : 0u}, token);
        if (benchThreadLog())
            std::fprintf(stderr, "[bench] block thread %d reason %u object 0x%x cycle %llu frame %llu vsync %llu\n", id, reason, object,
                         static_cast<unsigned long long>(lastCycle_),
                         static_cast<unsigned long long>(bozo::g_benchFrame), static_cast<unsigned long long>(bozo::g_benchVsync));
        Thread *t = thread(id);
        if (!t)
            return;
        removeFromQueue(*t);
        t->state = ThreadState::Waiting;
        t->waitReason = reason;
        t->waitObject = object;
        t->flagBits = bits;
        t->flagMode = mode;
        t->waitToken = token;
        t->fixedResult = fixedResult;
        t->waitCompletion = completion;
        if (running_ == id)
            running_ = 0;
    }

    void Kernel::wake(int32_t id, uint32_t result, bool completion, uint32_t reason)
    {
        emit(kOpWake, {static_cast<uint32_t>(id), result, completion ? 1u : 0u, reason});
        Thread *t = thread(id);
        if (!t || (t->state != ThreadState::Waiting && t->state != ThreadState::WaitSuspended))
            return;
        const bool suspended = t->state == ThreadState::WaitSuspended;
        if (reason == kWaitSemaphore)
            if (Semaphore *s = sema(static_cast<int32_t>(t->waitObject)))
                s->waiters.erase(std::remove(s->waiters.begin(), s->waiters.end(), id), s->waiters.end());
        t->top().ctx.r[2].sd[0] = static_cast<int32_t>(result);
        t->waitReason = kWaitNone;
        t->completionDue = completion;
        if (suspended)
            t->state = ThreadState::Suspended;
        else
            makeReady(*t);
    }

    // ---- Semaphores ----------------------------------------------------------------------------------------------

    Semaphore *Kernel::sema(int32_t id)
    {
        auto it = semas_.find(id);
        return it == semas_.end() ? nullptr : &it->second;
    }

    int32_t Kernel::createSema(int32_t init, int32_t max, uint32_t attr, uint32_t option)
    {
        emit(kOpSemaCreate, {static_cast<uint32_t>(init), static_cast<uint32_t>(max), attr, option});
        const int32_t id = nextSemaId_++;
        Semaphore &s = semas_[id];
        s.id = id;
        s.count = s.init = init;
        s.max = max;
        s.attr = attr;
        s.option = option;
        return id;
    }

    int32_t Kernel::deleteSema(int32_t id, bool interruptSafe)
    {
        // The operation is made (and logged) for an unknown id too (match4p #11334775-6: DeleteSema(8) a second time,
        // -408 with its sema-delete operation).
        emit(kOpSemaDelete, {static_cast<uint32_t>(id), interruptSafe ? 1u : 0u});
        Semaphore *s = sema(id);
        if (!s)
            return -408; // KE_UNKNOWN_SEMID
        const std::deque<int32_t> waiters = s->waiters;
        semas_.erase(id);
        Nested n(*this);
        for (int32_t w : waiters)
            wake(w, static_cast<uint32_t>(-425), false, kWaitSemaphore); // KE_WAIT_DELETE
        return id;
    }

    int32_t Kernel::signalSema(int32_t id, bool interruptSafe)
    {
        Semaphore *s = sema(id);
        if (!s)
            return -408;
        emit(kOpSignal, {static_cast<uint32_t>(id), interruptSafe ? 1u : 0u});
        if (!s->waiters.empty())
        {
            const int32_t w = s->waiters.front();
            Nested n(*this);
            wake(w, static_cast<uint32_t>(id), false, kWaitSemaphore);
        }
        else
            ++s->count;
        return id;
    }

    int32_t Kernel::waitSema(int32_t id)
    {
        Semaphore *s = sema(id);
        if (!s)
            return -408;
        emit(kOpWaitSema, {static_cast<uint32_t>(id)});
        if (s->count > 0)
        {
            --s->count;
            return id;
        }
        s->waiters.push_back(running_);
        Nested n(*this);
        block(running_, kWaitSemaphore, static_cast<uint32_t>(id), 0, 0, false, 0, 0);
        return id;
    }

    int32_t Kernel::pollSema(int32_t id)
    {
        Semaphore *s = sema(id);
        if (!s)
            return -408;
        emit(kOpPollSema, {static_cast<uint32_t>(id)});
        if (s->count > 0)
        {
            --s->count;
            return id;
        }
        return -419; // KE_SEMA_ZERO
    }

    // ---- Interrupts --------------------------------------------------------------------------------------------

    void Kernel::irq(bool dmac, uint32_t cause)
    {
        const uint32_t bit = 1u << (cause & 31u);
        ++(dmac ? benchDmacRaised : benchIntcRaised)[cause & 31u];
        const bool enabled = ((dmac ? dmacMask_ : intcMask_) & bit) != 0;
        emit(kOpIrq, {dmac ? 1u : 0u, cause, enabled ? 1u : 0u});
        if (!enabled)
        {
            static const bool cycleLog = std::getenv("PS2X_CYCLE_LOG_DI") != nullptr; // (30/12) as the di/ei lines
            if (cycleLog && !dmac && ((intcPending_ & bit) != 0))
                std::fprintf(stderr, "[bench] intc %u merged (pending, masked) cycle %llu\n", cause,
                             static_cast<unsigned long long>(lastCycle_));
            (dmac ? dmacPending_ : intcPending_) |= bit;
            return;
        }
        Nested n(*this);
        {
            // (29/12, bench: PS2X_CYCLE_LOG) each INTC cause taken, with its handlers, for the start's vblank (A748-A749)
            static const bool cycleLog = std::getenv("PS2X_CYCLE_LOG") != nullptr;
            if (cycleLog && !dmac)
            {
                unsigned n_ = 0;
                for (const InterruptHandler &h : intc_[cause & 15u])
                    n_ += h.enabled ? 1u : 0u;
                std::fprintf(stderr, "[bench] intc %u taken (%u handler(s)) cycle %llu\n", cause, n_,
                             static_cast<unsigned long long>(lastCycle_));
            }
        }
        for (const InterruptHandler &h : (dmac ? dmac_ : intc_)[cause & 15u])
            if (h.enabled)
            {
                QueuedHandler q;
                q.kind = kInvokeInterrupt;
                q.pc = h.pc;
                q.a[0] = cause;
                q.a[1] = h.arg;
                q.gp = h.gp;
                queue(q);
            }
    }

    int32_t Kernel::addHandler(bool dmac, uint32_t cause, uint32_t pc, int32_t next, uint32_t arg, uint32_t gp, uint32_t sp)
    {
        emit(kOpHandlerAdd, {dmac ? 1u : 0u, cause, pc, static_cast<uint32_t>(next), arg, gp, sp});
        {
            static const bool cycleLog = std::getenv("PS2X_CYCLE_LOG") != nullptr;
            if (cycleLog && !dmac)
                std::fprintf(stderr, "[bench] intc %u handler 0x%x added cycle %llu\n", cause, pc,
                             static_cast<unsigned long long>(lastCycle_));
        }
        InterruptHandler h;
        h.id = dmac ? nextDmacHandler_++ : nextIntcHandler_++;
        h.cause = cause;
        h.pc = pc;
        h.arg = arg;
        h.gp = gp;
        h.sp = sp;
        auto &list = (dmac ? dmac_ : intc_)[cause & 15u];
        if (next == 0)
            list.insert(list.begin(), h);
        else
            list.push_back(h);
        return h.id;
    }

    int32_t Kernel::removeHandler(bool dmac, uint32_t cause, int32_t id)
    {
        emit(kOpHandlerRemove, {dmac ? 1u : 0u, cause, static_cast<uint32_t>(id)});
        auto &list = (dmac ? dmac_ : intc_)[cause & 15u];
        const auto before = list.size();
        list.erase(std::remove_if(list.begin(), list.end(), [&](const InterruptHandler &h) { return h.id == id; }),
                   list.end());
        // 0 whether or not it was there (match4p #11334761: the movie player torn down a second time removes its
        // DMAC handler 9 again; the reference answers 0).
        (void)before;
        return 0;
    }

    int32_t Kernel::causeEnable(bool dmac, uint32_t cause, bool on)
    {
        const uint32_t bit = 1u << (cause & 31u);
        uint32_t &mask = dmac ? dmacMask_ : intcMask_;
        const bool was = (mask & bit) != 0;
        emit(kOpCauseEnable, {dmac ? 1u : 0u, cause, on ? 1u : 0u});
        {
            // (24/12, bench: PS2X_CYCLE_LOG, A247: 64 vblanks of the kernel not counted by the game during a load) the
            // INTC causes turned on and off, with the cycle
            static const bool cycleLog = std::getenv("PS2X_CYCLE_LOG") != nullptr;
            if (cycleLog && !dmac)
                std::fprintf(stderr, "[bench] intc %u %s cycle %llu\n", cause, on ? "on" : "off",
                             static_cast<unsigned long long>(lastCycle_));
        }
        mask = on ? (mask | bit) : (mask & ~bit);
        uint32_t &pending = dmac ? dmacPending_ : intcPending_;
        if (on && !was && (pending & bit))
        {
            pending &= ~bit;
            KernelObserver *o = observer_ ? observer_ : &defaultObserver_;
            if (!dmac || o->dmacStatusSet(cause))
            {
                Nested n(*this);
                irq(dmac, cause);
            }
        }
        (void)was;
        return 0; // calllog: EnableIntc/Dmac and DisableIntc/Dmac return 0 in every TMB record
    }

    void Kernel::queue(const QueuedHandler &h, int32_t thread)
    {
        QueuedHandler q = h;
        q.sequence = ++sequence_; // counted from 1
        if (thread)
            handlerThreads_[q.sequence] = thread;
        emit(kOpQueue,
             {q.kind, q.pc, q.a[0], q.a[1], q.a[2], q.a[3], q.gp, q.sp, q.ra, q.completion ? 1u : 0u,
              static_cast<uint32_t>(q.sequence), static_cast<uint32_t>(q.tag)},
             q.tag);
        queued_.push_back(q);
    }

    void Kernel::parkThreadStack(uint32_t sp)
    {
        Thread *on = thread(running_);
        Thread *owner = on && on->pseudo ? thread(1) : on;
        if (!on || !owner || on->frames.empty() || !sp || on->top().parkedStack ||
            sp != on->top().ctx.r[29].uw[0] || !owner->stack || !owner->stackSize ||
            uint64_t(sp) < owner->stack || uint64_t(sp) > uint64_t(owner->stack) + owner->stackSize)
            throw std::runtime_error("native work-stack switch requires a live owned stack pointer");
        const auto offset = GuestMemory::flatOffset(owner->stack, owner->stackSize);
        if (offset < 0 || uint64_t(offset) + owner->stackSize > kFlatScratchpadOffset)
            throw std::runtime_error("native work-stack declaration is outside RAM");
        on->top().parkedStack = sp;
    }

    void Kernel::resumeThreadStack(uint32_t sp)
    {
        Thread *on = thread(running_);
        if (!on || on->frames.empty() || !sp || on->top().parkedStack != sp)
            throw std::runtime_error("native work-stack return does not match its parked pointer");
        on->top().parkedStack = 0;
    }

    uint32_t Kernel::ownedHandlerStack(const Thread &on) const
    {
        const auto main = threads_.find(1);
        const Thread *owner = on.pseudo ? (main == threads_.end() ? nullptr : main->second.get()) : &on;
        if (!owner || owner->pseudo || !owner->stack || !owner->stackSize ||
            uint64_t(owner->stack) + owner->stackSize > 0x100000000ull)
            throw std::runtime_error("native handler requires a declared thread stack");
        const uint64_t begin = owner->stack, end = begin + owner->stackSize;
        const auto offset = GuestMemory::flatOffset(owner->stack, owner->stackSize);
        if (offset < 0 || uint64_t(offset) + owner->stackSize > kFlatScratchpadOffset)
            throw std::runtime_error("native handler stack declaration is outside RAM");
        const auto contains = [&](uint32_t sp) { return sp >= begin && sp <= end; };
        const auto liveStack = [&](const Thread &thread) -> uint32_t {
            for (auto it = thread.frames.rbegin(); it != thread.frames.rend(); ++it)
            {
                const auto &frame = **it;
                  const auto sp = frame.parkedStack ? frame.parkedStack : frame.ctx.r[29].uw[0];
                if (contains(sp))
                {
                    if (uint64_t(sp) < begin + kHandlerCallAreaBytes + 16)
                        throw std::runtime_error("native handler has no owned stack headroom");
                    return (sp - kHandlerCallAreaBytes) & ~15u;
                }
                // Do not fall back above an automatic frame that overflowed.
                if (frame.sp && contains(frame.sp))
                    throw std::runtime_error("native handler context left its owned stack");
            }
            return 0;
        };
        if (const auto sp = liveStack(on))
            return sp;
        // The dispatcher finishes an active pseudo-handler before scheduling
        // ready user threads. Its idle invocation can borrow below the main
        // thread's parked frame; nested invocations use their live frame above.
        if (on.pseudo)
            if (const auto sp = liveStack(*owner))
                return sp;
        std::ostringstream message;
        message << "native handler has no live owned stack frame: thread=" << on.id
                << " owner=" << owner->id << std::hex << " bounds=" << begin << ".." << end;
        for (const auto &frame : owner->frames)
            message << " sp=" << frame->ctx.r[29].uw[0] << " entry-sp=" << frame->sp
                    << " pc=" << frame->ctx.pc;
        throw std::runtime_error(message.str());
    }

    Frame &Kernel::stackOn(Thread &on, const QueuedHandler &h)
    {
        const uint32_t nativeStack = !h.sp && ownedHandlerStacks_ ? ownedHandlerStack(on) : 0;
        if (!ownedHandlerStacks_ && on.handlerSlot < 0)
            on.handlerSlot = handlerSlots_++;
        auto f = std::make_unique<Frame>();
        freshContext(*f);
        f->kind = h.kind;
        f->pc = h.pc;
        for (int i = 0; i < 4; ++i)
            f->a[i] = h.a[i];
        f->gp = h.gp;
        f->sp = h.sp ? h.sp : ownedHandlerStacks_ ? nativeStack
                                                : kHandlerStackTop - static_cast<uint32_t>(on.handlerSlot) * kHandlerStackBytes;
        f->ra = h.ra;
        f->completion = h.completion;
        f->sequence = h.sequence;
        f->tag = h.tag;
        for (int i = 0; i < 4; ++i)
            if (h.aHigh[i])
                f->ctx.r[4 + i].ud[0] = (static_cast<uint64_t>(h.aHigh[i]) << 32) | f->a[i];
            else
                f->ctx.r[4 + i].sd[0] = static_cast<int32_t>(f->a[i]);
        f->ctx.r[28].sd[0] = static_cast<int32_t>(f->gp);
        f->ctx.r[29].sd[0] = static_cast<int32_t>(f->sp);
        f->ctx.r[31].sd[0] = static_cast<int32_t>(f->ra);
        f->ctx.pc = f->pc;
        on.frames.push_back(std::move(f));
        return *on.frames.back();
    }

    bool Kernel::handlerQueuedFor(int32_t thread) const
    {
        if (handlerThreads_.empty())
            return !queued_.empty();
        for (const QueuedHandler &h : queued_)
        {
            const auto it = handlerThreads_.find(h.sequence);
            if (it == handlerThreads_.end() || it->second == thread)
                return true;
        }
        return false;
    }

    Frame &Kernel::stackHandler(Thread &on)
    {
        auto at = queued_.begin();
        if (!handlerThreads_.empty())
            for (; at != queued_.end(); ++at)
            {
                const auto it = handlerThreads_.find(at->sequence);
                if (it == handlerThreads_.end() || it->second == on.id)
                    break;
            }
        if (at == queued_.end())
            throw std::runtime_error("no queued handler may run on this thread");
        const QueuedHandler h = *at;
        Frame &frame = stackOn(on, h);
        handlerThreads_.erase(h.sequence);
        queued_.erase(at);
        return frame;
    }

    Thread &Kernel::pseudoThread()
    {
        for (auto &[id, t] : threads_)
            if (t->pseudo && t->frames.size() == 1)
                return *t;
        auto t = std::make_unique<Thread>();
        t->id = nextPseudo_--;
        t->pseudo = true;
        t->state = ThreadState::Dormant;
        t->frames.push_back(std::make_unique<Frame>());
        Thread &r = *t;
        threads_[r.id] = std::move(t);
        return r;
    }

    void Kernel::endHandler(Thread &t)
    {
        if (t.frames.size() > 1)
            t.frames.pop_back();
        if (t.pseudo && t.frames.size() == 1 && running_ == t.id)
            running_ = 0;
    }

    // ---- Setup ---------------------------------------------------------------------------------------------------

    void Kernel::fieldRate(uint32_t numerator, uint32_t denominator)
    {
        emit(kOpFieldRate, {numerator, denominator});
        if (const uint64_t c = fieldCycles(numerator, denominator))
        {
            // The next vblank a field of the new length after the last one: counted from the start (vblanks x the
            // field), a change after many fields of another length moved it far off (Shinobido at 60: NTSC's fields
            // for minutes, then PAL's for a movie put the next vblank 16 s away, the movie's sound waiting for it).
            // (29/12, bench: PS2X_FIELD_RATE_KEEP=1, A825) the vblank already on its way keeps its time: PCSX2 changes the
            // field's length from the next segment on (Counters.cpp UpdateVSyncRate: the running segment's end kept,
            // startCycle += old delta - new delta). Before the vblank (the field drawn), its start stays; in the vblank,
            // its end stays and the next start comes the new field after this vblank's start (as below). SC3 sets PAL
            // in the field of vsync 148: PCSX2's next vblank 2.06 M cycles on, the port's 5.06 M (the field stretched),
            // its vblank handler once less in that field (the game's counter 1, not 2)
            static const bool keep = [] {
                const char *e = std::getenv("PS2X_FIELD_RATE_KEEP");
                return e && *e == '1';
            }();
            const bool drawing = nextStart_ <= nextEnd_;
            const uint64_t before = nextStart_;
            if (c != fieldCycles_ && nextStart_ >= fieldCycles_ && !(keep && drawing))
                nextStart_ = nextStart_ - fieldCycles_ + c;
            const bool keepDrawing = keep && drawing;
            // (bench, rule 5) each change of the field's length, where it fell and what it did to the next vblank
            if (keep)
                std::fprintf(stderr, "[bench] field rate %u/%u at cycle %llu (%s): field %llu -> %llu, next vblank %llu -> %llu\n",
                             numerator, denominator, static_cast<unsigned long long>(lastCycle_),
                             drawing ? "drawing" : "in the vblank", static_cast<unsigned long long>(fieldCycles_),
                             static_cast<unsigned long long>(c), static_cast<unsigned long long>(before),
                             static_cast<unsigned long long>(nextStart_));
            fieldCycles_ = c;
            lines_ = numerator / denominator < 55 ? 625 : 525;
            if (hsyncOn_) // (30/12) the lines' new length from the mode's change (interlaced: the bench's games)
                hsync_.setMode(lastCycle_ + bootClock_, lines_ == 625 ? 25.0 : 59.94 / 2.0, lines_, true);
            // the vblank to come takes the new mode's length (PCSX2: the next segment's length from the new timing)
            if (keepDrawing)
                nextEnd_ = nextStart_ + vblankLength();
        }
    }

    uint32_t Kernel::threadSetup(uint32_t stack, uint32_t stackSize, uint32_t gp)
    {
        emit(kOpThreadSetup, {stack, stackSize, gp});
        // A stack of -1 (the SDK crt0's default `_stack`, Shinobido's) asks the kernel for the end of RAM: the stack is
        // the stackSize bytes below 32 MB. Without it the stack pointer is -1 + size, an odd address in the program.
        if (stack == 0xffffffffu && stackSize != 0u && stackSize < kRamTop)
            stack = kRamTop - stackSize;
        if (Thread *self = thread(running_)) {
            // A size of 0 (Twisted Metal: Black's crt0) gives the stack's top only: the stack pointer starts there and
            // the stack grows below it, undeclared. The owned handler stacks need bounds, so it is taken as the
            // kUndeclaredStackBytes below that top. The call's result (the stack pointer) is unchanged.
            const bool undeclared = stackSize == 0u && stack != 0xffffffffu && stack >= kUndeclaredStackBytes;
            self->stack = undeclared ? stack - kUndeclaredStackBytes : stack;
            self->stackSize = undeclared ? kUndeclaredStackBytes : stackSize;
            self->gp = gp;
        }
        return stack + stackSize;
    }

    bool Kernel::transfer(bool interruptSafe)
    {
        const bool give = !interruptSafe && running_ > 0 && (switchRequested_ || best() != running_);
        if (!interruptSafe)
            switchRequested_ = false;
        if (give)
            deschedule(true);
        emit(kOpTransfer, {interruptSafe ? 1u : 0u});
        return give;
    }

    void Kernel::replay(uint32_t op, const uint32_t *a, uint32_t argc, uint64_t wide)
    {
        auto arg = [&](uint32_t i) { return i < argc ? a[i] : 0u; };
        switch (op)
        {
        case kOpQueue:
        {
            QueuedHandler q;
            q.kind = static_cast<uint16_t>(arg(0));
            q.pc = arg(1);
            for (uint32_t i = 0; i < 4; ++i)
                q.a[i] = arg(2 + i);
            q.gp = arg(6);
            q.sp = arg(7);
            q.ra = arg(8);
            q.completion = arg(9) != 0;
            q.tag = wide;
            queue(q);
            break;
        }
        case kOpBlock:
            block(static_cast<int32_t>(arg(0)), arg(1), arg(2), arg(3), arg(4), arg(5) != 0, wide,
                  static_cast<int32_t>(arg(3)));
            break;
        case kOpWake: wake(static_cast<int32_t>(arg(0)), arg(1), arg(2) != 0, arg(3)); break;
        case kOpIrq: irq(arg(0) != 0, arg(1)); break;
        case kOpCreate: createThread(arg(1), arg(2), arg(3), arg(4), arg(5), arg(6), arg(7)); break;
        case kOpStart: startThread(static_cast<int32_t>(arg(0)), arg(1), arg(2) != 0); break;
        case kOpExit: exitThread(static_cast<int32_t>(arg(0)), arg(1) != 0); break;
        case kOpTerminate:
            if (arg(1))
                deleteThread(static_cast<int32_t>(arg(0)), false);
            else
                terminateThread(static_cast<int32_t>(arg(0)), false, arg(2) != 0);
            break;
        case kOpPriority: changePriority(static_cast<int32_t>(arg(0)), arg(1), arg(2) != 0); break;
        case kOpRotate: rotateReadyQueue(arg(0), arg(1) != 0); break;
        case kOpWakeup: wakeupThread(static_cast<int32_t>(arg(0)), arg(1) != 0); break;
        case kOpCancelWakeup: cancelWakeupThread(static_cast<int32_t>(arg(0)), arg(1) != 0); break;
        case kOpSuspend: suspendThread(static_cast<int32_t>(arg(0)), arg(1) != 0); break;
        case kOpResume: resumeThread(static_cast<int32_t>(arg(0)), arg(1) != 0); break;
        case kOpSemaCreate:
            createSema(static_cast<int32_t>(arg(0)), static_cast<int32_t>(arg(1)), arg(2), arg(3));
            break;
        case kOpSemaDelete: deleteSema(static_cast<int32_t>(arg(0)), arg(1) != 0); break;
        case kOpSignal: signalSema(static_cast<int32_t>(arg(0)), arg(1) != 0); break;
        case kOpPollSema: pollSema(static_cast<int32_t>(arg(0))); break;
        case kOpWaitSema: waitSema(static_cast<int32_t>(arg(0))); break;
        case kOpHandlerAdd:
            addHandler(arg(0) != 0, arg(1), arg(2), static_cast<int32_t>(arg(3)), arg(4), arg(5), arg(6));
            break;
        case kOpHandlerRemove: removeHandler(arg(0) != 0, arg(1), static_cast<int32_t>(arg(2))); break;
        case kOpCauseEnable: causeEnable(arg(0) != 0, arg(1), arg(2) != 0); break;
        case kOpFieldRate: fieldRate(arg(0), arg(1)); break;
        case kOpThreadSetup: threadSetup(arg(0), arg(1), arg(2)); break;
        case kOpTransfer: transfer(arg(0) != 0); break;
        case kOpDeadlineSet:
        {
            QueuedHandler h;
            h.kind=static_cast<uint16_t>(arg(1)); h.pc=arg(2);
            for(uint32_t i=0;i<4;++i) h.a[i]=arg(3+i);
            h.gp=arg(7); h.sp=arg(8); h.ra=arg(9); h.completion=arg(10)!=0;
            h.tag=static_cast<uint64_t>(arg(11)) | (static_cast<uint64_t>(arg(12))<<32);
            scheduleDeadline(arg(0),wide,h);
            break;
        }
        case kOpDeadlineCancel: cancelDeadline(arg(0)); break;
        case kOpAlarmSet: setAlarm(wide, arg(0), arg(1), arg(2), arg(3) != 0); break;
        case kOpAlarmCancel: releaseAlarm(static_cast<int32_t>(arg(0)), arg(1) != 0); break;
        default:
            // Not used by TMB (alarms, event flags, suspend/resume...): recorded as made, no effect yet.
            {
                OpEvent e;
                e.op = op;
                e.origin = origin_;
                e.depth = depth_;
                e.originCall = origin_ == kOriginCall ? originCall_ : kNoCall;
                e.wide = wide;
                e.argc = std::min<uint32_t>(argc, 16);
                for (uint32_t i = 0; i < e.argc; ++i)
                    e.args[i] = a[i];
                e.thread = running_;
                (observer_ ? observer_ : &defaultObserver_)->op(e);
            }
            break;
        }
    }

    // ---- Events --------------------------------------------------------------------------------------------------

    void Kernel::raise(bool dmac, uint32_t cause) { irq(dmac, cause); }

    std::atomic<uint64_t> benchVblanksBegun{0};

    void Kernel::vblankStart()
    {
        benchVblanksBegun.store(vblankCount_ + 1, std::memory_order_relaxed);
        // (24/12, bench: PS2X_CYCLE_LOG=1) each vblank's cycle and the cycles the dispatcher idled since the one before
        // (every thread waiting: Dispatcher::idleUntilEvent), to set beside PCSX2's (its BENCH_CYCLE_LOG)
        static const bool cycleLog = std::getenv("PS2X_CYCLE_LOG") != nullptr;
        if (cycleLog)
        {
            std::fprintf(stderr, "[bench] vsync %llu cycle %llu idle %llu\n",
                         static_cast<unsigned long long>(vblankCount_ + 1), static_cast<unsigned long long>(lastCycle_),
                         static_cast<unsigned long long>(benchIdleCycles));
            benchIdleCycles = 0;
        }
        static const bool kernelCounts = [] { const char *e = std::getenv("PS2X_KERNEL_LOG"); return e && std::strcmp(e, "counts") == 0; }();
        if (kernelCounts)
        {
            char line[2048];
            int n = std::snprintf(line, sizeof line, "[bench] ksys counts vsync %llu", static_cast<unsigned long long>(vblankCount_ + 1));
            for (size_t k = 0; k < benchKernelCalls.size() && n < static_cast<int>(sizeof line) - 24; ++k)
                if (benchKernelCalls[k])
                    n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " %zx:%u", k, benchKernelCalls[k]);
            std::fprintf(stderr, "%s\n", line);
            benchKernelCalls.fill(0);
            // (31/12) the field's INTC and DMAC causes raised, as PCSX2's bench lines "act" (the follow's activity)
            n = std::snprintf(line, sizeof line, "[bench] act vsync %llu intc", static_cast<unsigned long long>(vblankCount_ + 1));
            for (size_t k = 0; k < 32; ++k)
                if (benchIntcRaised[k])
                    n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " %zu:%u", k, benchIntcRaised[k]);
            n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " dmac");
            for (size_t k = 0; k < 32; ++k)
                if (benchDmacRaised[k])
                    n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " %zu:%u", k, benchDmacRaised[k]);
            std::fprintf(stderr, "%s\n", line);
            benchIntcRaised.fill(0);
            benchDmacRaised.fill(0);
        }
        if (hsyncOn_) // the field's fractions of a line added at its vertical blank's start
            hsync_.vsyncStart(nextStart_ + bootClock_);
        ++vblankCount_;
        ++vblanksThisFrame_;
        if (benchVblankHook)
            benchVblankHook(vblankCount_);
        if (held_)
        {
            // A held vblank (PS2X_FIELD_PER_FRAME), now: the next one on its own schedule, its end a vblank's length later.
            held_ = false;
            nextStart_ = heldStart_ + fieldCycles_;
            if (nextStart_ <= lastCycle_)
                nextStart_ = lastCycle_ + 1;
            nextEnd_ = lastCycle_ + vblankLength();
        }
        else
            nextStart_ += fieldCycles_; // a field after this one ((vblanks + 1) x the field while its length never changed)
        // Threads waiting for this vblank, by thread id (calllog: not in the order they blocked).
        std::vector<int32_t> woken;
        for (const auto &[id, t] : threads_)
            if (t->state == ThreadState::Waiting && t->waitReason == kWaitVblank && vblankCount_ > t->waitToken)
                woken.push_back(id);
        for (int32_t id : woken)
        {
            Thread *t = thread(id);
            const uint32_t result =
                t->fixedResult == -1 ? ((vblankCount_ & 1u) ^ 1u) : static_cast<uint32_t>(t->fixedResult);
            wake(id, result, t->waitCompletion, kWaitVblank);
        }
        raise(false, kIntcVblankStart);
        if (vblankHandler_.pc)
            queue(vblankHandler_);
    }

    uint64_t Kernel::vblankLength() const
    {
        static const bool pcsx2 = [] {
            const char *e = std::getenv("PS2X_VBLANK_PCSX2");
            return e && *e == '1';
        }();
        return pcsx2 ? pcsx2Vblank(fieldCycles_, lines_) : kVblankLength;
    }

    void Kernel::vblankEnd()
    {
        nextEnd_ = nextStart_ + vblankLength();
        ++bozo::g_benchVsync; // PCSX2 counts its frames here (Counters.cpp VSyncEnd): the bench's logs, on its count
        if (benchVblankEndHook)
            benchVblankEndHook();
        raise(false, kIntcVblankEnd);
    }

    uint64_t Kernel::nextEvent() const
    {
        uint64_t next=std::min(nextStart_,nextEnd_);
        for(const auto &[key,deadline]:deadlines_)
            next=std::min(next,deadline.cycle);
        return next;
    }

    void Kernel::scheduleDeadline(uint32_t key,uint64_t cycle,const QueuedHandler &h)
    {
        if(cycle==~0ull || !h.pc)
            throw std::invalid_argument("native deadline requires a finite cycle and callback");
        emit(kOpDeadlineSet,{key,h.kind,h.pc,h.a[0],h.a[1],h.a[2],h.a[3],h.gp,h.sp,h.ra,
                            h.completion?1u:0u,static_cast<uint32_t>(h.tag),static_cast<uint32_t>(h.tag>>32)},cycle);
        deadlines_[key]={cycle,h,{}};
    }

    void Kernel::scheduleNative(uint32_t key,uint64_t cycle,std::function<void(uint64_t)> fn)
    {
        if(cycle==~0ull || !fn)
            throw std::invalid_argument("native deadline requires a finite cycle and callback");
        deadlines_[key]={cycle,{},std::move(fn)};
    }

    bool Kernel::cancelDeadline(uint32_t key)
    {
        emit(kOpDeadlineCancel,{key});
        return deadlines_.erase(key)!=0;
    }

    int32_t Kernel::setAlarm(uint64_t due, uint32_t pc, uint32_t arg, uint32_t gp, bool interruptSafe)
    {
        emit(kOpAlarmSet, {pc, arg, gp, interruptSafe ? 1u : 0u}, due);
        for (int32_t id = 0; id < kAlarms; ++id)
        {
            const uint32_t key = kAlarmKeys | static_cast<uint32_t>(id);
            if (deadlines_.count(key))
                continue;
            QueuedHandler h;
            h.kind = kInvokeAlarm;
            h.pc = pc;
            h.a[0] = static_cast<uint32_t>(id);
            h.a[1] = static_cast<uint32_t>((due / hblank()) & 0xFFFFu);
            h.a[2] = arg;
            h.gp = gp;
            Nested n(*this);
            scheduleDeadline(key, due, h);
            return id;
        }
        return -1;
    }

    int32_t Kernel::releaseAlarm(int32_t id, bool interruptSafe)
    {
        emit(kOpAlarmCancel, {static_cast<uint32_t>(id), interruptSafe ? 1u : 0u});
        if (id < 0 || id >= kAlarms)
            return -1;
        Nested n(*this);
        return cancelDeadline(kAlarmKeys | static_cast<uint32_t>(id)) ? 0 : -1;
    }

    void Kernel::processEvents(uint64_t cycle)
    {
        lastCycle_ = cycle;
        while (nextEvent() <= cycle)
            processNextEvent();
    }

    void Kernel::processNextEvent()
    {
        auto first=deadlines_.end();
        for(auto it=deadlines_.begin();it!=deadlines_.end();++it)
            if(first==deadlines_.end() || it->second.cycle<first->second.cycle)
                first=it;
        // Existing field events win equal-cycle ties; callback ties use key order.
        if(first!=deadlines_.end() && first->second.cycle<std::min(nextStart_,nextEnd_))
        {
            const uint64_t due=first->second.cycle;
            const auto handler=first->second.handler;
            const auto native=first->second.native;
            deadlines_.erase(first);
            Nested n(*this);
            if(native)
                native(due);
            else
                queue(handler);
            return;
        }
        if (nextStart_ <= nextEnd_)
        {
            if (!held_ && holdVblank())
            {
                if (!heldOnce_)
                {
                    heldOnce_ = true;
                    std::fprintf(stderr, "[bench] field-per-frame: a vblank held (a second in a frame of thread %d)\n",
                                 frameThread_);
                }
                held_ = true;
                heldStart_ = nextStart_;
                nextStart_ += 4 * fieldCycles_;
                nextEnd_ = ~0ull;
                return;
            }
            vblankStart();
        }
        else
            vblankEnd();
    }
}

namespace bozo::ee
{
    void Kernel::scheduleNative(uint32_t key, uint64_t cycle, uint32_t kind, std::array<uint32_t, 3> args,
                                std::function<void(uint64_t)> fn)
    {
        scheduleNative(key, cycle, std::move(fn));
        deadlines_[key].nativeKind = kind;
        deadlines_[key].nativeArgs = args;
    }

    // ---- Save states ----
    void io(state::Archive &a, QueuedHandler &h)
    {
        state::fields(a, h.kind, h.pc, h.a, h.gp, h.sp, h.ra, h.aHigh, h.completion, h.sequence, h.tag);
    }
    void io(state::Archive &a, Frame &f)
    {
        state::pod(a, f.ctx);
        state::pod(a, f.last);
        state::fields(a, f.status, f.ran, f.parkedStack, f.kind, f.pc, f.a, f.gp, f.sp, f.ra, f.completion, f.sequence,
                      f.tag);
    }
    void io(state::Archive &a, Thread &t)
    {
        state::fields(a, t.id, t.state, t.priority, t.initPriority, t.entry, t.stack, t.stackSize, t.gp, t.attr, t.option,
                      t.arg, t.waitReason, t.waitObject, t.flagBits, t.flagMode, t.waitToken, t.fixedResult,
                      t.waitCompletion, t.completionDue, t.wakeupCount, t.pseudo, t.handlerSlot, t.frames);
    }
    void io(state::Archive &a, InterruptHandler &h)
    {
        state::fields(a, h.id, h.cause, h.pc, h.arg, h.gp, h.sp, h.enabled);
    }
    void io(state::Archive &a, Semaphore &s)
    {
        state::fields(a, s.id, s.count, s.max, s.init, s.attr, s.option, s.waiters);
    }

    std::string Kernel::unsaveable() const
    {
        if (depth_)
            return "inside a kernel operation";
        for (const auto &[key, d] : deadlines_)
            if (d.native && !d.nativeKind)
                return "a native deadline (key 0x" + std::to_string(key) + ") has no saveable kind";
        return {};
    }

    void Kernel::serialize(state::Archive &a)
    {
        a.begin("kernel");
        state::fields(a, vblankHandler_, origin_, originCall_, threads_, ready_, readyMask_, running_, switchRequested_,
                      picks_, nextPseudo_, handlerSlots_, ownedHandlerStacks_, nextThreadId_, nextSemaId_,
                      nextIntcHandler_, nextDmacHandler_, semas_, intc_, dmac_, nextHandlerId_, intcMask_, dmacMask_,
                      intcPending_, dmacPending_, queued_, sequence_, vblankCount_, fieldCycles_, lines_, nextStart_,
                      nextEnd_);
        uint64_t n = state::count(a, deadlines_.size());
        if (!a.loading())
            for (auto &[key, d] : deadlines_)
            {
                uint32_t k = key;
                state::fields(a, k, d.cycle, d.handler, d.nativeKind, d.nativeArgs);
            }
        else
        {
            deadlines_.clear();
            for (uint64_t i = 0; i < n; ++i)
            {
                uint32_t key = 0;
                Deadline d;
                state::fields(a, key, d.cycle, d.handler, d.nativeKind, d.nativeArgs);
                if (d.nativeKind)
                {
                    if (!nativeRebuild)
                        throw state::Error("save state: a native deadline but no rebuilder");
                    d.native = nativeRebuild(d.nativeKind, d.nativeArgs);
                    if (!d.native)
                        throw state::Error("save state: unknown native deadline kind " + std::to_string(d.nativeKind));
                }
                deadlines_[key] = std::move(d);
            }
        }
        if (fieldPerFrame_) // PS2X_FIELD_PER_FRAME's state, in its states only (a reload the same as the run it came from)
            state::fields(a, held_, frameThread_, vblanksThisFrame_, lastCycle_, heldStart_);
        // Added after the format above: a state saved before it has no thread-bound handlers.
        if (!a.loading() || a.sectionLeft())
        {
            a.begin("handlerThreads");
            state::fields(a, handlerThreads_);
            a.end();
        }
        else
            handlerThreads_.clear();
        a.end();
        if (a.loading())
            checkLoaded();
    }

    // What the kernel relies on without looking: every thread under its own id with a context, ready ids that exist, a
    // field length to divide by. The mask of the queues is the queues'.
    void Kernel::checkLoaded()
    {
        for (const auto &[id, t] : threads_)
        {
            state::require(t && t->id == id && !t->frames.empty(), "a thread without its context");
            state::require(t->state <= ThreadState::WaitSuspended, "a thread in an unknown state");
            for (const auto &f : t->frames)
                state::require(f != nullptr, "a thread without its context");
        }
        for (uint32_t p = 0; p < kPriorities; ++p)
        {
            for (const int32_t id : ready_[p])
                state::require(threads_.contains(id), "a ready thread that does not exist");
            noteQueue(p);
        }
        state::require(lines_ != 0 && fieldCycles_ <= (1ull << 32) && hblank() != 0, "a field length out of range");
    }
}

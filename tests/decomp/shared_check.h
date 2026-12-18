// SPDX-License-Identifier: MIT
// A test helper for shared decomp routines (docs/specs/shared-decomp.md section 5, "every masked field through the
// table"): runs a routine under two reference tables of one signature and checks that its effects follow the table.
//
// A routine that writes a masked field as a literal (SyncDCache's `hi` 0x00010000 or its `global` 0xffffffc0 typed in
// instead of call.ref(n)) is right in the game it was written from and wrong in the next one. Its effects then do not
// follow the table, which this finds two ways:
//
//   - the oracle: `expect(binding, effects)` holds under each table (the test computes what the original does from
//     that binding's references);
//   - sensitivity: for every reference the two tables give different values (labels aside), the routine run under
//     the first table with only that reference taken from the second has other effects than under the first. A
//     reference that changes nothing was not read: a literal stands in for it.
#pragma once

#include "bozo/decomp/shared.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace bozo::decomp::testing
{
    // What a run did: guest calls and jumps (in order), and the state it left.
    struct Event
    {
        enum Kind
        {
            checkpoint,
            callGuest,
            tailCall,
            jumpGuest,
            jump,
            native,
        } kind;
        uint32_t target; // the callee, the jump's target, the checkpoint's or native site's pc
        TailForm form = TailForm::direct;
        bool operator==(const Event &o) const { return kind == o.kind && target == o.target && form == o.form; }
    };

    struct Effects
    {
        std::unique_ptr<uint8_t, void (*)(void *)> ram{nullptr, std::free}; // the flat memory after the run
        std::unique_ptr<R5900Context> ctx;
        std::vector<Event> events;
        uint32_t read32(uint32_t address) const { return load<uint32_t>(ram.get(), address); }
    };

    // A port that records what the routine asks of it and never stops the thread (each call returns at once), but at
    // its kMaxCheckpoints-th checkpoint (a wait that random state never ends): there the thread leaves, the same in
    // every run.
    class RecordingPort : public Port
    {
    public:
        static constexpr uint32_t kMaxCheckpoints = 1u << 16;
        std::vector<Event> events;
        uint32_t checkpoints = 0;
        bool checkpoint(const Call &call, uint32_t, uint32_t pc) override
        {
            log(Event::checkpoint, pc);
            if (++checkpoints < kMaxCheckpoints)
                return false;
            call.ctx->leaving = 1;
            call.ctx->pc = pc;
            return true;
        }
        bool callGuest(const Call &, uint32_t, uint32_t callee, uint32_t) override { return log(Event::callGuest, callee); }
        bool tailCall(const Call &, uint32_t callee, TailForm form) override
        {
            events.push_back({Event::tailCall, callee, form});
            return false;
        }
        bool jumpGuest(const Call &, uint32_t callee) override { return log(Event::jumpGuest, callee); }
        bool jump(const Call &, uint32_t target) override { return log(Event::jump, target); }
        bool native(const Call &, uint32_t pc) override { return log(Event::native, pc); }

    private:
        bool log(Event::Kind k, uint32_t target)
        {
            events.push_back({k, target});
            return false;
        }
    };

    // The state before a run: arguments, registers, RAM (the same for both tables; it may place data at the
    // binding's globals: call.ref(n)).
    using Setup = std::function<void(const Call &call)>;
    using Expect = std::function<bool(const Binding &binding, const Effects &effects)>;

    inline Effects runShared(const SharedRoutine &routine, const Binding &binding, const Setup &setup)
    {
        Effects e;
        e.ram.reset(static_cast<uint8_t *>(std::calloc(1, bozo::kRamSize + bozo::kScratchpadSize)));
        e.ctx = std::make_unique<R5900Context>();
        RecordingPort port;
        Call call;
        call.ram = e.ram.get();
        call.ctx = e.ctx.get();
        call.rt = nullptr;
        call.port = &port;
        call.binding = &binding;
        e.ctx->r[29].ud[0] = 0x01F00000; // a stack
        if (setup)
            setup(call);
        port.events.clear();
        routine.body(call);
        call.flushWrites();
        e.events = std::move(port.events);
        return e;
    }

    inline bool sameEffects(const Effects &a, const Effects &b)
    {
        if (std::memcmp(a.ram.get(), b.ram.get(), bozo::kRamSize + bozo::kScratchpadSize) != 0)
            return false;
        if (std::memcmp(a.ctx->r, b.ctx->r, sizeof a.ctx->r) != 0 || a.ctx->hi != b.ctx->hi || a.ctx->lo != b.ctx->lo ||
            std::memcmp(a.ctx->fu, b.ctx->fu, sizeof a.ctx->fu) != 0 || a.ctx->fcr31 != b.ctx->fcr31 ||
            std::memcmp(a.ctx->vu0_vf, b.ctx->vu0_vf, sizeof a.ctx->vu0_vf) != 0 || a.ctx->pc != b.ctx->pc)
            return false;
        return a.events == b.events;
    }

    // The routine under tables `one` and `two` (the same routine bound at two places, or in two games, with
    // different values in its references): the problems found, one line each (empty: its effects follow the table).
    inline std::vector<std::string> checkFollowsTable(const SharedRoutine &routine, const Binding &one,
                                                      const Binding &two, const Setup &setup, const Expect &expect)
    {
        std::vector<std::string> problems;
        char line[256];
        if (one.refs.size() != two.refs.size())
        {
            problems.push_back("the two tables are not of one signature");
            return problems;
        }
        const Effects first = runShared(routine, one, setup);
        if (expect && !expect(one, first))
            problems.push_back("its effects under the first table are not the original's");
        if (expect && !expect(two, runShared(routine, two, setup)))
            problems.push_back("its effects under the second table are not the original's");
        for (size_t n = 0; n < one.refs.size(); ++n)
        {
            const Reference &r = one.refs[n];
            if (r.kind == RefKind::label || (r.value == two.refs[n].value && r.form == two.refs[n].form))
                continue;
            Binding mixed = one;
            mixed.refs[n].value = two.refs[n].value;
            mixed.refs[n].form = two.refs[n].form;
            if (sameEffects(first, runShared(routine, mixed, setup)))
            {
                std::snprintf(line, sizeof line,
                              "reference %zu (at +0x%x) changes nothing: the routine does not read it (a literal?)", n,
                              r.offset);
                problems.push_back(line);
            }
        }
        return problems;
    }
}

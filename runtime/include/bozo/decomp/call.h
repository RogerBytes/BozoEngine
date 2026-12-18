// SPDX-License-Identifier: MIT
// Shared decomp routines (docs/specs/shared-decomp.md): how a hand-written library routine reaches the game's memory
// and registers, whichever port's decomp runs it.
//
// This is the common part of TMB's and DC's decomp harness (tmb/decomp/guest.h, dc/decomp/guest.h: they share an
// ancestor). What only a port can do (its checkpoints, its guest calls and jumps, its resume table, its native patches,
// the RAM it keeps natively) goes through `Port`, which the port's decomp core implements once. A shared routine never
// names a game address: its globals, callees and labels come from the binding (`ref`, `callee`, `at`), decoded from the
// game's own code when it was bound (bozo/decomp/shared.h, runtime/decomp/bind.cpp).
#pragma once

#include "bozo/context.h"
#include "bozo/decomp/ps2float.h"
#include "bozo/ops_mem.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace bozo::decomp
{
    // ---- Guest memory ---------------------------------------------------------------------------------------------
    // The native-address hook. A port that moves blocks of guest RAM out of the 32 MB into native storage (DC's moved
    // records, TMB's moved blocks, VP2S's native records) sets this once at startup: given a RAM address (mirrors
    // already folded) and a size, it returns the native home of those bytes while the block is moved, else null.
    // Every guest view a shared routine uses (at, load/store, lq/sq, Ptr, Call::read/write/copy/fill, open/close)
    // goes through at(), which asks this hook first: a moved block is redirected here, and a shared routine never
    // needs to know which blocks a port moved. Null hook: everything is in guest RAM.
    using NativeAt = uint8_t *(*)(uint32_t address, uint32_t size);
    inline NativeAt g_nativeAt = nullptr;

    // The guest's flat memory: RAM at 0, its uncached and kernel mirrors folded onto it, the scratchpad after it.
    // Anything else (hardware registers) is never reached through a view: a routine touching it stays recompiled.
    inline uint8_t *at(uint8_t *ram, uint32_t address, uint32_t size)
    {
        uint32_t a = address;
        if (a >= 0x20000000u && a < 0x40000000u) // uncached (0x2...) and uncached-accelerated (0x3...) mirrors
            a &= 0x0FFFFFFFu;
        else if (a >= 0x80000000u && a < 0xC0000000u) // kseg0 / kseg1
            a &= 0x1FFFFFFFu;
        if (g_nativeAt)
            if (uint8_t *p = g_nativeAt(a, size))
                return p;
        if (a + size <= bozo::kRamSize && a + size >= a)
            return ram + a;
        if (a - bozo::kScratchpadAt <= bozo::kScratchpadSize - size)
            return ram + bozo::kScratchpadInFlat + (a - bozo::kScratchpadAt);
        std::abort(); // not RAM: a decompiled routine must not get here (the recompiled one handles devices)
    }

    // lq and sq: the 16 bytes at the address with its low 4 bits cleared.
    inline void lq(uint8_t *ram, uint32_t address, void *out) { std::memcpy(out, at(ram, address & ~15u, 16), 16); }
    inline void sq(uint8_t *ram, uint32_t address, const void *in) { std::memcpy(at(ram, address & ~15u, 16), in, 16); }

    // A value of type T at a guest address (a global, a field), read or written in place.
    template <typename T>
    inline T load(uint8_t *ram, uint32_t address)
    {
        T v;
        std::memcpy(&v, at(ram, address, sizeof(T)), sizeof(T));
        return v;
    }
    template <typename T>
    inline void store(uint8_t *ram, uint32_t address, T v)
    {
        std::memcpy(at(ram, address, sizeof(T)), &v, sizeof(T));
    }

    // A guest pointer: the 32-bit address, typed. `->` and `*` reach the view over the bytes.
    template <typename T>
    struct Ptr
    {
        uint8_t *ram;
        uint32_t address;
        T *get() const { return reinterpret_cast<T *>(at(ram, address, sizeof(T))); }
        T *operator->() const { return get(); }
        T &operator*() const { return *get(); }
        explicit operator bool() const { return address != 0; }
    };

    // A VU0 vector (16 bytes, aligned) and sceVu0FMATRIX (four rows).
    struct alignas(16) Vec4
    {
        float x, y, z, w;
        float &operator[](int i) { return (&x)[i]; }
        float operator[](int i) const { return (&x)[i]; }
    };
    static_assert(sizeof(Vec4) == 16);
    struct alignas(16) Mat4
    {
        Vec4 row[4];
    };
    static_assert(sizeof(Mat4) == 64);

    // ---- The binding ----------------------------------------------------------------------------------------------
    // A reference: a field of the original's code that depends on where the game was linked (spec section 3), its
    // value decoded from the game's bytes. Numbered in the order of the instructions that hold them.
    enum class RefKind : uint8_t
    {
        global, // a %hi/%lo pair (lui, then addiu/ori/a load or store from it): the address (or constant) it makes
        hi,     // a lui whose value no %lo use completes (a float constant, a 64 KB-aligned address): imm << 16
        gp,     // a load, store or addiu from $gp: gp + offset
        callee, // a jal's target
        tail,   // a j's target outside the function (a tail call)
        label,  // a j's target inside the function
    };
    // How the port's generated code makes a tail call (a `tail` reference): the bytes cannot tell, the port's lifter
    // decided (BindOptions::tailCallSites).
    enum class TailForm : uint8_t
    {
        direct,     // a direct call of the target's generated function, then return
        dispatcher, // bozo_tail_call(rdram, ctx, rt, target): through the dispatcher, with rt->tailCall set
    };
    struct Reference
    {
        RefKind kind;
        uint32_t offset; // the instruction's offset from the function's entry
        uint32_t value;
        // global: the value its lui holds (imm << 16); hi: the value; else 0. A routine sets the lui's register with
        // Call::hi and completes the address with Call::lo, as the original's two instructions do.
        uint32_t hi = 0;
        TailForm form = TailForm::direct; // a `tail` reference's form in this port (direct for every other kind)
    };
    // A jump table found in the function (its words are part of the signature, rebased to the entry).
    struct JumpTable
    {
        uint32_t jumpOffset; // the jr's offset
        uint32_t address;    // the table's (the game's .rodata)
        std::vector<uint32_t> targets; // entry-relative label offsets, in the table's order
    };

    struct SharedRoutine;
    // One shared routine bound at one address of one game: what bindShared returns, and what the port keeps for as
    // long as it is installed (Call points at it).
    struct Binding
    {
        uint32_t address = 0; // the function's entry
        uint32_t size = 0;    // its length in bytes
        const SharedRoutine *routine = nullptr;
        std::vector<Reference> refs;
        std::vector<JumpTable> tables;
        // The routine's native sites (SHARED_NATIVE) the port patches here: entry-relative offsets.
        std::vector<uint32_t> patched;
    };

    struct Call;

    // ---- What the port's decomp core implements ---------------------------------------------------------------------
    // One instance per port, given to every Call. Each hook is the port's own (TMB's install.cpp, DC's install.cpp):
    // the shared routine calls it at the same place the port's own routines call theirs.
    class Port
    {
    public:
        virtual ~Port() = default;
        // One of the original's checkpoints: its cycles charged; true when the thread leaves here (ctx->pc = pc).
        virtual bool checkpoint(const Call &call, uint32_t cycles, uint32_t pc) = 0;
        // A call to guest code as the original makes it (jal callee; return address `site`): the call site's
        // checkpoint, then the callee on the thread's context (or the check's copy). True: the thread left.
        virtual bool callGuest(const Call &call, uint32_t cycles, uint32_t callee, uint32_t site) = 0;
        // A tail call as the generated code makes one (the frame already popped; j callee): no checkpoint, no cycles;
        // the callee returns to ra. `form` is how this port's generated code makes it at this site: a direct call of
        // the callee's generated function, or bozo_tail_call (the dispatcher, rt->tailCall set). True: the thread left.
        virtual bool tailCall(const Call &call, uint32_t callee, TailForm form) = 0;
        // A jump to guest code that does not come back (a fall-through into the next function, a j the generated
        // code makes a dispatch): the callee returns to this routine's caller; the port sets call.jumped. True: the
        // thread left in it.
        virtual bool jumpGuest(const Call &call, uint32_t callee) = 0;
        // A jr through a register that is not a return (a jump table's, a computed tail call), after its checkpoint:
        // bozo_jump. True: the dispatcher took it over (the routine returns at once); false: the routine jumps in place
        // (call.at(offset) of the label).
        virtual bool jump(const Call &call, uint32_t target) = 0;
        // A site the port patches (bozo_native_instruction at pc). True: the native operation is done; false: the
        // routine performs the original instruction.
        virtual bool native(const Call &call, uint32_t pc) = 0;
        // Guest RAM a shared routine wrote (memcpy, memset, a disc read into a buffer), batched per routine call and
        // reported before it returns (Call::flushWrites): for a port that keeps game state out of RAM. Default: none.
        virtual void wrote(uint32_t address, uint32_t size)
        {
            (void)address;
            (void)size;
        }
    };

    // ---- Call ----------------------------------------------------------------------------------------------------
    // The calling convention (the EE ABI as GCC and CodeWarrior use it), as a routine sees it: integer and pointer
    // arguments in a0-a3 then t0-t3, floats in f12-f19, results in v0 (and v1) or f0; s0-s7, fp, gp, sp, ra and f20-f31
    // survive a call.
    struct Call
    {
        uint8_t *ram;
        R5900Context *ctx;
        Runtime *rt;
        Port *port = nullptr;
        const Binding *binding = nullptr;
        // Where the routine starts: 0 at its entry, else one of its labels (SHARED_RESUMES, as game addresses: the
        // entry plus the offset) where the thread runs on after a stop inside it.
        uint32_t from = 0;

        // ---- The binding: the game's addresses ----
        uint32_t entry() const { return binding->address; }
        // A label of the routine (a resume point, a loop head, a jump table's case) as a game address.
        uint32_t at(uint32_t offset) const { return binding->address + offset; }
        // Where the routine starts, as an offset from its entry (0 at its entry).
        uint32_t fromOffset() const { return from ? from - binding->address : 0; }
        // Reference n's value (spec section 3): a global's address, a constant, gp + offset, a callee.
        uint32_t ref(uint32_t n) const
        {
            if (n >= binding->refs.size())
                std::abort(); // the routine asks for a reference its signature does not have
            return binding->refs[n].value;
        }
        // Reference n's %hi (its lui's value: imm << 16) and %lo (value - %hi: the addiu's sign-extended immediate, the
        // ori's or the load's), for a routine that keeps the original's two instructions (lui at; lw v0, %lo(x)(at)).
        // Reference n must be a global or a hi.
        uint32_t hi(uint32_t n) const
        {
            if (n >= binding->refs.size() ||
                (binding->refs[n].kind != RefKind::global && binding->refs[n].kind != RefKind::hi))
                std::abort();
            return binding->refs[n].hi;
        }
        uint32_t lo(uint32_t n) const { return ref(n) - hi(n); }
        // Reference n, which must be a jal's or a tail call's target: the routine it calls.
        uint32_t callee(uint32_t n) const
        {
            if (n >= binding->refs.size() ||
                (binding->refs[n].kind != RefKind::callee && binding->refs[n].kind != RefKind::tail))
                std::abort();
            return binding->refs[n].value;
        }
        // Reference n's tail-call form in this port (n must be a `tail`): direct or bozo_tail_call.
        TailForm tailForm(uint32_t n) const
        {
            if (n >= binding->refs.size() || binding->refs[n].kind != RefKind::tail)
                std::abort();
            return binding->refs[n].form;
        }

        // ---- Arguments and results ----
        uint32_t arg(int i) const { return ctx->r[(i < 4 ? 4 : 8) + (i & 3)].uw[0]; }
        // All 64 bits of an argument register (what a 64-bit compare or move of it sees).
        uint64_t arg64(int i) const { return ctx->r[(i < 4 ? 4 : 8) + (i & 3)].ud[0]; }
        float farg(int i) const { return ctx->f[12 + i]; }
        uint32_t fargBits(int i) const { return ctx->fu[12 + i]; }
        template <typename T>
        Ptr<T> ptr(int i) const { return Ptr<T>{ram, arg(i)}; }
        // A 128-bit vector at an argument's address, as lq/sq reach it: the address's low 4 bits are ignored.
        Ptr<Vec4> quad(int i) const { return Ptr<Vec4>{ram, arg(i) & ~15u}; }

        // A value at a guest address: read, written (the write reported to the port, as `wrote`).
        template <typename T>
        T read(uint32_t address) const { return load<T>(ram, address); }
        template <typename T>
        void write(uint32_t address, T v) const
        {
            store<T>(ram, address, v);
            wrote(address, sizeof(T));
        }
        void readQuad(uint32_t address, void *out) const { lq(ram, address, out); }
        void writeQuad(uint32_t address, const void *in) const
        {
            sq(ram, address, in);
            wrote(address & ~15u, 16);
        }
        // Bytes copied or filled in guest RAM (memcpy, memset), reported. A routine writing through a view (Ptr,
        // quad) reports the range itself with `wrote`.
        void copy(uint32_t to, uint32_t from, uint32_t size) const
        {
            for (uint32_t i = 0; i < size; ++i) // byte by byte: the regions may overlap, or cross a native block
                *bozo::decomp::at(ram, to + i, 1) = *bozo::decomp::at(ram, from + i, 1);
            wrote(to, size);
        }
        void fill(uint32_t to, uint8_t value, uint32_t size) const
        {
            for (uint32_t i = 0; i < size; ++i)
                *bozo::decomp::at(ram, to + i, 1) = value;
            wrote(to, size);
        }

        // Results: written as the original's instructions write them (addiu/lw sign-extend into the 64-bit register).
        void ret(uint32_t v) const { ctx->r[2].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); }
        void retBits(uint32_t bits) const { ctx->fu[0] = bits; }
        void retFloat(float f) const { std::memcpy(&ctx->fu[0], &f, 4); }
        uint32_t returnAddress() const { return ctx->r[31].uw[0]; }

        // The temporaries the original leaves (at, v1, t0-t9, HI/LO, the FPU's, VU0's): the checks compare every
        // register at return, and a dead one can reach memory. Kept apart, in a block of their own at the routine's
        // end.
        void leave(int r, uint32_t v) const { ctx->r[r].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); }
        void leave64(int r, uint64_t v) const { ctx->r[r].ud[0] = v; }
        void leaveQuad(int r, const void *q) const { std::memcpy(&ctx->r[r], q, 16); }
        void leaveCopy(int to, int from) const { ctx->r[to] = ctx->r[from]; } // a 128-bit move (paddub/por)
        void leaveF(int f, float v) const { std::memcpy(&ctx->fu[f], &v, 4); }
        void leaveFBits(int f, uint32_t bits) const { ctx->fu[f] = bits; }
        // HI and LO as mult/div leave them (64 bits each, sign-extended from 32 as the EE writes them).
        void leaveHiLo(uint32_t hi, uint32_t lo) const
        {
            ctx->hi = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(hi)));
            ctx->lo = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(lo)));
        }
        // The FPU's condition bit (FCR31.C), as a c.*.s compare leaves it.
        void leaveCondition(bool c) const { ctx->fcr31 = c ? (ctx->fcr31 | (1u << 23)) : (ctx->fcr31 & ~(1u << 23)); }
        // A VU0 register the original leaves for a later routine to read.
        void leaveVf(int vf, const void *q) const { std::memcpy(&ctx->vu0_vf[vf], q, 16); }
        void readVf(int vf, void *q) const { std::memcpy(q, &ctx->vu0_vf[vf], 16); }
        uint32_t sp() const { return ctx->r[29].uw[0]; }
        // A global the game addresses from gp: gp + offset, the offset as in the instruction.
        uint32_t gpRelative(int16_t offset) const { return ctx->r[28].uw[0] + static_cast<uint32_t>(static_cast<int32_t>(offset)); }

        // ---- Frames ----
        struct Save
        {
            int reg;
            uint32_t offset;
        };
        // The original's prologue (addiu sp, sp, -size; sq saves) and epilogue (lq back; addiu sp, sp, size).
        void open(uint32_t size, std::initializer_list<Save> saves) const
        {
            const uint32_t sp = this->sp() - size;
            ctx->r[29].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(sp)));
            for (const Save &s : saves)
                std::memcpy(bozo::decomp::at(ram, sp + s.offset, 16), &ctx->r[s.reg], 16);
        }
        void close(uint32_t size, std::initializer_list<Save> saves) const
        {
            const uint32_t sp = this->sp();
            for (const Save &s : saves)
                std::memcpy(&ctx->r[s.reg], bozo::decomp::at(ram, sp + s.offset, 16), 16);
            ctx->r[29].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(sp + size)));
        }
        // The same with doubleword saves (sd/ld: 8 bytes a register).
        void open64(uint32_t size, std::initializer_list<Save> saves) const
        {
            const uint32_t sp = this->sp() - size;
            ctx->r[29].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(sp)));
            for (const Save &s : saves)
                std::memcpy(bozo::decomp::at(ram, sp + s.offset, 8), &ctx->r[s.reg].ud[0], 8);
        }
        void close64(uint32_t size, std::initializer_list<Save> saves) const
        {
            const uint32_t sp = this->sp();
            for (const Save &s : saves)
                std::memcpy(&ctx->r[s.reg].ud[0], bozo::decomp::at(ram, sp + s.offset, 8), 8);
            ctx->r[29].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(sp + size)));
        }
        // A register's value (its low 32 bits; all 64 for reg64): what a routine resumed at a label reads back.
        uint32_t reg(int r) const { return ctx->r[r].uw[0]; }
        uint64_t reg64(int r) const { return ctx->r[r].ud[0]; }
        // A register set as a 64-bit move leaves it (daddu/or with zero: the source's 64 bits).
        void move(int to, int from) const { ctx->r[to].ud[0] = ctx->r[from].ud[0]; }

        // ---- Stopping where the original stops (the port's hooks) ----
        // At each checkpoint the routine has the registers, sp and its frame as the original has them at that pc;
        // when the thread leaves (true) it returns at once, changing nothing more, and runs on from the guest state
        // alone: in the original, or in the routine again (`from`) at a label it declares with SHARED_RESUMES.
        bool checkpoint(uint32_t cycles, uint32_t pc) const { return port->checkpoint(*this, cycles, pc); }
        // A call of the original's (jal callee, return address site): ra set, its checkpoint before the callee (the
        // arguments already set). True: the thread leaves before the callee.
        bool callSite(uint32_t cycles, uint32_t callee, uint32_t site) const
        {
            ctx->r[31].ud[0] = site;
            return checkpoint(cycles, callee);
        }
        bool callGuest(uint32_t cycles, uint32_t callee, uint32_t site) const { return port->callGuest(*this, cycles, callee, site); }
        // The tail call of reference n (a `tail`), in the form this port's generated code makes it at that site.
        bool tailCallRef(uint32_t n) const { return port->tailCall(*this, callee(n), tailForm(n)); }
        bool tailCall(uint32_t callee, TailForm form) const { return port->tailCall(*this, callee, form); }
        bool jumpGuest(uint32_t callee) const { return port->jumpGuest(*this, callee); }
        bool jump(uint32_t target) const { return port->jump(*this, target); }
        // A site of the original the port may patch (declared with SHARED_NATIVE): true when the port did the native
        // operation; false, the routine does the original instruction (no patch there in this port).
        bool native(uint32_t offset) const
        {
            for (uint32_t p : binding->patched)
                if (p == offset)
                    return port->native(*this, at(offset));
            return false;
        }
        // A return to `pc` that is not ra's value now: the thread goes on there.
        void returnTo(uint32_t pc) const
        {
            ctx->pc = pc;
            jumped = true;
        }
        // Set by jumpGuest and returnTo: ctx->pc is already the return (the port's install leaves it as it is).
        mutable bool jumped = false;
        bool left() const { return ctx->leaving != 0; }

        // ---- Writes reported to the port ----
        // A range of guest RAM written; merged with the last range when they touch. The port's core calls flushWrites
        // after the body (and before a guest call, so the callee sees them reported in order).
        void wrote(uint32_t address, uint32_t size) const
        {
            if (size == 0)
                return;
            if (writeCount > 0)
            {
                Range &last = writes[writeCount - 1];
                if (address <= last.address + last.size && address + size >= last.address)
                {
                    const uint32_t lo = address < last.address ? address : last.address;
                    const uint32_t hi = address + size > last.address + last.size ? address + size : last.address + last.size;
                    last = {lo, hi - lo};
                    return;
                }
            }
            if (writeCount == kWriteBatch)
                flushWrites();
            writes[writeCount++] = {address, size};
        }
        void flushWrites() const
        {
            for (uint32_t i = 0; i < writeCount; ++i)
                port->wrote(writes[i].address, writes[i].size);
            writeCount = 0;
        }

    private:
        struct Range
        {
            uint32_t address, size;
        };
        static constexpr uint32_t kWriteBatch = 8;
        mutable Range writes[kWriteBatch]{};
        mutable uint32_t writeCount = 0;
    };
}

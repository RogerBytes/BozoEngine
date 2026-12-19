// SPDX-License-Identifier: MIT
// Shared decomp routines (docs/specs/shared-decomp.md): the registry of hand-written library routines, each carrying
// the masked signature of the original function it was written from, and the binder that finds them in a game.
//
//   SHARED_ROUTINE(memcpy_newlib, SHARED_SIG(0xe6760d24b80dff8dull, 0xb0), leaf, v0, "")
//   {
//       call.copy(call.arg(0), call.arg(1), call.arg(2));
//       call.ret(call.arg(0));
//   }
//
// The body sees `call` (bozo::decomp::Call). `name` is an identifier (its string is the routine's name in reports);
// two routines in one file need two names (one per library version: memcpy_2110, memcpy_3000). Its labels are offsets
// from the entry (SHARED_RESUMES), as is everything else: the game's addresses come from the binding. The last
// argument is the kinds of the references the body was written for, one letter each in their order (refKinds: g
// global, h hi, p gp, c callee, t tail, l label): a function whose scan gives others never binds to it.
#pragma once

#include "bozo/decomp/call.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace bozo::decomp
{
    // What the routine does besides RAM and its results, for the port's differential check (as the ports' own).
    enum class Kind
    {
        leaf,  // touches only RAM/scratchpad and registers; calls nothing (its loops may have checkpoints)
        calls, // calls other routines, at the original's call sites (Call::callGuest, tailCall)
    };
    // What the routine returns: the result registers a caller reads after it (the others are temporaries).
    enum class Result
    {
        none, // void
        v0,   // an int or a pointer (v0; v1 stays a temporary)
        v0v1, // a 64-bit int (v0 and v1)
        f0,   // a float
    };

    // A function's masked signature (spec section 2): FNV-1a 64 over its masked words, its jump tables' rebased
    // words, then its length; and the length in bytes.
    struct Signature
    {
        uint64_t hash = 0;
        uint32_t length = 0;
        bool operator==(const Signature &o) const { return hash == o.hash && length == o.length; }
    };

    struct SharedRoutine
    {
        const char *name;
        Signature signature;
        Kind kind;
        Result result;
        void (*body)(const Call &call);
        SharedRoutine *next = nullptr;
        // Its labels where the thread runs on after a stop inside it (SHARED_RESUMES): entry-relative offsets. The
        // port's resume table maps entry + offset to (routine, offset); Call::from is then entry + offset.
        const uint32_t *resumes = nullptr;
        uint32_t resumeCount = 0;
        // The sites where a port may patch the original (SHARED_NATIVE): entry-relative offsets, where the body asks
        // Call::native.
        const uint32_t *nativeSites = nullptr;
        uint32_t nativeSiteCount = 0;
        // It waits for a frame (SHARED_WAITS): the port's check runs it unchecked, as its own such routines.
        bool waits = false;
        // The kinds of the references the body was written for (refKinds), or null: not checked.
        const char *refKinds = nullptr;
    };

    // Every routine of the engine's library, in no particular order (each SHARED_ROUTINE adds itself before main()).
    SharedRoutine *sharedRoutines();
    struct AddShared
    {
        explicit AddShared(SharedRoutine &routine);
    };
    struct AddSharedResumes
    {
        template <size_t N>
        AddSharedResumes(SharedRoutine &routine, const uint32_t (&offsets)[N])
        {
            routine.resumes = offsets;
            routine.resumeCount = static_cast<uint32_t>(N);
        }
    };
    struct AddSharedNative
    {
        template <size_t N>
        AddSharedNative(SharedRoutine &routine, const uint32_t (&offsets)[N])
        {
            routine.nativeSites = offsets;
            routine.nativeSiteCount = static_cast<uint32_t>(N);
        }
    };
    struct MarkSharedWaits
    {
        explicit MarkSharedWaits(SharedRoutine &routine) { routine.waits = true; }
    };

    // ---- Signatures and binding (runtime/decomp/bind.cpp) ---------------------------------------------------------
    // The game's original image (never a patched one): its loaded segments, and its gp (the _gp symbol, or what its
    // entry code loads; 0 when none or unknown: a scan then gives gp references the bare offset, and bindShared binds no
    // function that has one).
    struct Segment
    {
        uint32_t address;
        const uint8_t *bytes;
        uint32_t size;
    };
    struct Image
    {
        std::vector<Segment> segments;
        // 0: none (a -G0 game such as VP2S, or unknown): then no function with gp references binds (BindOptions::noGp).
        uint32_t gp = 0;
        // The word at an address, if a segment holds all 4 bytes.
        bool word(uint32_t address, uint32_t &out) const;
    };

    // A function's signature with what the scan found (references in instruction order, jump tables).
    struct Scan
    {
        Signature signature;
        std::vector<Reference> refs;
        std::vector<JumpTable> tables;
        // False when a jr through a table load had no table the scan could read (it never binds).
        bool complete = true;
        bool ok = false; // the function's words are all in the image
    };
    // The function at [address, address + size) (size: the ELF symbol's, or the port's lifter routine list's).
    Scan scanFunction(const Image &image, uint32_t address, uint32_t size);
    // The signature of bare words (entry at 0, no image beyond them): the tests' and the tool's --words.
    Scan scanWords(const uint32_t *words, size_t count);

    // A scan's reference kinds as SHARED_ROUTINE's last argument spells them: g global, h hi, p gp, c callee, t tail,
    // l label, one letter per reference in their order.
    std::string refKinds(const std::vector<Reference> &refs);

    // A function the port's lifter or ELF knows: a candidate for binding.
    struct Candidate
    {
        uint32_t address;
        uint32_t size;
    };
    // A tail call the port's lifter emitted as bozo_tail_call (rather than a direct call of the target's generated
    // function): `at` is the j's own address or the entry of the function holding it, `target` the j's target (as
    // the port finds them in its generated sources: `bozo_tail_call(rdram, ctx, rt, 0x1159e8u)` in the function at
    // 0x114790).
    struct TailCallSite
    {
        uint32_t at;
        uint32_t target;
    };
    struct BindOptions
    {
        // The port's own routines (TMB_ROUTINE, DC_ROUTINE) and the addresses it replaces or overrides (TMB_REPLACED,
        // DC_REPLACED, its native overrides): never bound (the port's own wins).
        std::vector<uint32_t> skip;
        // The sites the port patches in the original image (bozo_native_instruction: dc_native.patches,
        // native.patches) and supplies through Port::native. A routine with such a site binds only if it declares it
        // (SHARED_NATIVE).
        std::vector<uint32_t> patched;
        // The port's bozo_tail_call sites. A bound function's `tail` reference that matches one gets
        // TailForm::dispatcher; every other one is direct.
        std::vector<TailCallSite> tailCallSites;
        // The game has no gp (built -G0, as VP2S: r28 is an ordinary register there). With this, or with the image's
        // gp 0 (unknown), a candidate whose references include a gp one never binds (a note says so).
        bool noGp = false;
        // The routines to bind from; null: the engine's whole library (sharedRoutines()).
        const SharedRoutine *routines = nullptr;
        // Why candidates whose signature matched did not bind (a skip, an undeclared patch, an unresolved table, two
        // routines registering one signature), and tail-call sites that matched no tail reference of a bound
        // function, one line each, if given.
        std::vector<std::string> *notes = nullptr;
    };
    // The shared routines that bind in this image: each candidate whose signature matches a routine's exactly, with
    // its references and tables decoded from the image. One routine binds at every candidate with its signature (one
    // body under many names: close/ioctl/lseek, InvalidDCache/SyncDCache), each binding with its own references.
    // Sorted by address.
    std::vector<Binding> bindShared(const Image &image, const std::vector<Candidate> &candidates,
                                    const BindOptions &options = {});
    // The registry's mistakes, one line each (empty: none): two different routines registering one signature (the
    // binder then binds neither). A port calls it at startup and fails on any; the engine's tests check the library.
    // `routines`: null, the engine's whole library.
    std::vector<std::string> sharedRegistryErrors(const SharedRoutine *routines = nullptr);
}

#define BOZO_SHARED_CAT2(a, b) a##b
#define BOZO_SHARED_CAT(a, b) BOZO_SHARED_CAT2(a, b)
#define SHARED_SIG(hash, length) (::bozo::decomp::Signature{hash, length})
#define SHARED_ROUTINE(name, signature, kind, result, refKinds)                                                        \
    static void BOZO_SHARED_CAT(shared_routine_, name)(const ::bozo::decomp::Call &call);                             \
    static ::bozo::decomp::SharedRoutine BOZO_SHARED_CAT(shared_entry_, name){                                         \
        #name, signature, ::bozo::decomp::Kind::kind, ::bozo::decomp::Result::result,                                   \
        &BOZO_SHARED_CAT(shared_routine_, name), nullptr, nullptr, 0, nullptr, 0, false, refKinds};                   \
    static ::bozo::decomp::AddShared BOZO_SHARED_CAT(shared_add_, name){BOZO_SHARED_CAT(shared_entry_, name)};         \
    static void BOZO_SHARED_CAT(shared_routine_, name)([[maybe_unused]] const ::bozo::decomp::Call &call)

// The routine's labels where the thread runs on after a stop inside it (each call's return address, each loop head
// whose back edge has a checkpoint), as offsets from its entry. Written after the routine.
#define SHARED_RESUMES(name, ...)                                                                                      \
    static const uint32_t BOZO_SHARED_CAT(shared_resumes_, name)[] = {__VA_ARGS__};                                    \
    static ::bozo::decomp::AddSharedResumes BOZO_SHARED_CAT(shared_resumes_add_, name){                               \
        BOZO_SHARED_CAT(shared_entry_, name), BOZO_SHARED_CAT(shared_resumes_, name)}

// The sites (offsets from the entry) where a port may patch the original and the body asks Call::native.
#define SHARED_NATIVE(name, ...)                                                                                       \
    static const uint32_t BOZO_SHARED_CAT(shared_native_, name)[] = {__VA_ARGS__};                                     \
    static ::bozo::decomp::AddSharedNative BOZO_SHARED_CAT(shared_native_add_, name){                                 \
        BOZO_SHARED_CAT(shared_entry_, name), BOZO_SHARED_CAT(shared_native_, name)}

// A routine that waits for a frame.
#define SHARED_WAITS(name)                                                                                             \
    static ::bozo::decomp::MarkSharedWaits BOZO_SHARED_CAT(shared_waits_, name){BOZO_SHARED_CAT(shared_entry_, name)}

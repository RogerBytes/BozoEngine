// SPDX-License-Identifier: MIT
// Shared decomp signatures (runtime/decomp/bind.cpp, docs/specs/shared-decomp.md sections 2-4): masking and the
// reference decoder on hand-made MIPS sequences, the binder's rules, and (given a game's ELF) every function hashed as
// tools/decomp_sig.py hashes it. The golden hashes below were printed by tools/decomp_sig.py.
//
//   bozo-decomp-sig-tests                  the hand-made cases
//   bozo-decomp-sig-tests <elf>            the cases, then the ELF's known library functions (TMB's US ELF, if it is)
//   bozo-decomp-sig-tests --all <elf>      every function symbol as `decomp_sig.py <elf> --all` prints it
#include "bozo/decomp/shared.h"
#include "shared_check.h"
#include "engine_stubs.h"

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace bozo::decomp;

namespace
{
    int failures = 0;
    void check(bool v, const char *what)
    {
        if (!v)
        {
            std::fprintf(stderr, "FAIL: %s\n", what);
            ++failures;
        }
    }

    // ---- MIPS encoders -------------------------------------------------------------------------------------------
    enum : uint32_t
    {
        ZERO = 0, AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, S0 = 16, GP = 28, SP = 29, RA = 31
    };
    uint32_t imm(int32_t i) { return static_cast<uint32_t>(i) & 0xFFFF; }
    uint32_t lui(uint32_t rt, uint32_t i) { return 0x0Fu << 26 | rt << 16 | imm(i); }
    uint32_t addiu(uint32_t rt, uint32_t rs, int32_t i) { return 9u << 26 | rs << 21 | rt << 16 | imm(i); }
    uint32_t lw(uint32_t rt, int32_t o, uint32_t b) { return 0x23u << 26 | b << 21 | rt << 16 | imm(o); }
    uint32_t sd(uint32_t rt, int32_t o, uint32_t b) { return 0x3Fu << 26 | b << 21 | rt << 16 | imm(o); }
    uint32_t ld(uint32_t rt, int32_t o, uint32_t b) { return 0x37u << 26 | b << 21 | rt << 16 | imm(o); }
    uint32_t jal(uint32_t t) { return 3u << 26 | ((t >> 2) & 0x3FFFFFF); }
    uint32_t jr(uint32_t rs) { return rs << 21 | 8; }
    uint32_t addu(uint32_t rd, uint32_t rs, uint32_t rt) { return rs << 21 | rt << 16 | rd << 11 | 0x21; }
    uint32_t sll(uint32_t rd, uint32_t rt, uint32_t sa) { return rt << 16 | rd << 11 | sa << 6; }
    uint32_t sltiu(uint32_t rt, uint32_t rs, int32_t i) { return 0x0Bu << 26 | rs << 21 | rt << 16 | imm(i); }
    uint32_t slti(uint32_t rt, uint32_t rs, int32_t i) { return 0x0Au << 26 | rs << 21 | rt << 16 | imm(i); }
    uint32_t beq(uint32_t rs, uint32_t rt, int32_t o) { return 4u << 26 | rs << 21 | rt << 16 | imm(o); }
    uint32_t bne(uint32_t rs, uint32_t rt, int32_t o) { return 5u << 26 | rs << 21 | rt << 16 | imm(o); }
    uint32_t ori(uint32_t rt, uint32_t rs, uint32_t i) { return 0x0Du << 26 | rs << 21 | rt << 16 | (i & 0xFFFF); }
    uint32_t sw(uint32_t rt, int32_t o, uint32_t b) { return 0x2Bu << 26 | b << 21 | rt << 16 | imm(o); }
    uint32_t and_(uint32_t rd, uint32_t rs, uint32_t rt) { return rs << 21 | rt << 16 | rd << 11 | 0x24; }
    uint32_t or_(uint32_t rd, uint32_t rs, uint32_t rt) { return rs << 21 | rt << 16 | rd << 11 | 0x25; }
    uint32_t j(uint32_t t) { return 2u << 26 | ((t >> 2) & 0x3FFFFFF); }
    uint32_t hi(uint32_t a) { return ((a + 0x8000) >> 16) & 0xFFFF; } // %hi: the rounded half (addiu sign-extends)

    // A: a frame, a lui in s0 used after a call, a %lo in a jal's delay slot, a lui in t0 dead after a call (its
    // later addiu is a plain immediate), a gp-relative load.
    std::vector<uint32_t> seqA(uint32_t g1, uint32_t g2, uint32_t c, int32_t plain = 0x10)
    {
        return {addiu(SP, SP, -16), sd(RA, 0, SP), lui(S0, hi(g1)), lui(A0, hi(g2)), jal(c),
                addiu(A0, A0, static_cast<int32_t>(g2)), lw(V0, static_cast<int32_t>(g1), S0), lui(T0, hi(g2)), jal(c), 0,
                addiu(V1, T0, plain), lw(V1, 8, GP), ld(RA, 0, SP), jr(RA), addiu(SP, SP, 16)};
    }
    // B: a lui before a loop, the array's %lo inside it (an index added to the %hi base): across the back edge.
    std::vector<uint32_t> seqB(uint32_t t)
    {
        return {lui(V1, hi(t)), addu(V0, ZERO, ZERO), sll(A1, V0, 2), addu(A1, A1, V1), lw(A2, static_cast<int32_t>(t), A1),
                addiu(V0, V0, 1), slti(A3, V0, 8), bne(A3, ZERO, -6), 0, jr(RA), 0};
    }
    // C: a switch through a .rodata jump table of three cases.
    std::vector<uint32_t> seqC(uint32_t r)
    {
        return {sltiu(V0, A0, 3), beq(V0, ZERO, 10), sll(V0, A0, 2), lui(AT, hi(r)), addu(AT, AT, V0),
                lw(V0, static_cast<int32_t>(r), AT), jr(V0), 0, jr(RA), addiu(V0, ZERO, 1), jr(RA), addiu(V0, ZERO, 2),
                jr(RA), addiu(V0, ZERO, 0)};
    }

    // D: SyncDCache's shape: a lui/ori constant (a `global`: 0xffffffc0), a bare lui constant (a `hi`: 0x00010000),
    // a store to a global, then a tail call. Every one of them is masked: a reference.
    std::vector<uint32_t> seqD(uint32_t constant, uint32_t high, uint32_t g, uint32_t tail)
    {
        return {lui(V0, constant >> 16), ori(V0, V0, constant), and_(A0, A0, V0), lui(V1, high >> 16), or_(A0, A0, V1),
                lui(AT, hi(g)), sw(A0, static_cast<int32_t>(g), AT), j(tail), 0};
    }

    struct Placed
    {
        std::vector<uint32_t> code, table;
        Image image;
    };
    Placed place(uint32_t base, std::vector<uint32_t> code, uint32_t tableAt = 0, std::vector<uint32_t> table = {},
                 uint32_t gp = 0x4FEE70)
    {
        Placed p{std::move(code), std::move(table), {}};
        p.image.gp = gp;
        p.image.segments.push_back({base, reinterpret_cast<const uint8_t *>(p.code.data()),
                                    static_cast<uint32_t>(4 * p.code.size())});
        if (!p.table.empty())
            p.image.segments.push_back({tableAt, reinterpret_cast<const uint8_t *>(p.table.data()),
                                        static_cast<uint32_t>(4 * p.table.size())});
        return p;
    }
    Scan scanAt(const Placed &p, uint32_t base) { return scanFunction(p.image, base, static_cast<uint32_t>(4 * p.code.size())); }

    bool refIs(const Scan &s, size_t n, RefKind k, uint32_t offset, uint32_t value)
    {
        return n < s.refs.size() && s.refs[n].kind == k && s.refs[n].offset == offset && s.refs[n].value == value;
    }

    void handMade()
    {
        // A, linked at two places with different globals and callee: one signature, each game's references.
        const Placed a1 = place(0x100000, seqA(0x4F1234, 0x4F9ABC, 0x200000));
        const Placed a2 = place(0x300040, seqA(0x51FFF0, 0x5280A0, 0x123450));
        const Scan s1 = scanAt(a1, 0x100000), s2 = scanAt(a2, 0x300040);
        check(s1.ok && s1.complete, "A scans");
        check(s1.signature.hash == 0x98a7320624640993ull && s1.signature.length == 0x3c, "A: decomp_sig.py's hash");
        check(s1.signature == s2.signature, "A: the same signature linked elsewhere");
        check(s1.refs.size() == 6 && s2.refs.size() == 6, "A: six references");
        check(refIs(s1, 0, RefKind::callee, 0x10, 0x200000) && refIs(s2, 0, RefKind::callee, 0x10, 0x123450), "A #0 jal");
        check(refIs(s1, 1, RefKind::global, 0x14, 0x4F9ABC) && refIs(s2, 1, RefKind::global, 0x14, 0x5280A0),
              "A #1 %lo in the jal's delay slot");
        check(refIs(s1, 2, RefKind::global, 0x18, 0x4F1234) && refIs(s2, 2, RefKind::global, 0x18, 0x51FFF0),
              "A #2 %lo from s0 after the call");
        check(refIs(s1, 3, RefKind::hi, 0x1C, 0x500000) && refIs(s2, 3, RefKind::hi, 0x1C, 0x530000),
              "A #3 a lui no %lo completes (t0 is dead after the call)");
        check(refIs(s1, 5, RefKind::gp, 0x2C, 0x4FEE78), "A #5 gp + 8");
        const Placed a3 = place(0x100000, seqA(0x4F1234, 0x4F9ABC, 0x200000, 0x14));
        check(scanAt(a3, 0x100000).signature.hash == 0x8c630aa2b499b757ull, "A: an unmasked immediate changes the hash");
        const std::vector<uint32_t> w = seqA(0x4F1234, 0x4F9ABC, 0x200000);
        const Scan s0 = scanWords(w.data(), w.size());
        check(s0.signature == s1.signature && refIs(s0, 5, RefKind::gp, 0x2C, 8), "A: bare words (gp unknown: the offset)");

        // B: the %lo inside the loop is masked.
        const Placed b1 = place(0x100000, seqB(0x4F9ABC)), b2 = place(0x200000, seqB(0x401000));
        const Scan t1 = scanAt(b1, 0x100000), t2 = scanAt(b2, 0x200000);
        check(t1.signature.hash == 0xc596f118957b784full && t1.signature == t2.signature, "B: decomp_sig.py's hash, both");
        check(t1.refs.size() == 1 && refIs(t1, 0, RefKind::global, 0x10, 0x4F9ABC) &&
                  refIs(t2, 0, RefKind::global, 0x10, 0x401000),
              "B: the array, %hi from before the loop");

        // C: the jump table's words are in the signature, rebased.
        const Placed c1 = place(0x100000, seqC(0x4F0000), 0x4F0000, {0x100020, 0x100028, 0x100030});
        const Placed c2 = place(0x180020, seqC(0x5F8010), 0x5F8010, {0x180040, 0x180048, 0x180050});
        const Placed c3 = place(0x100000, seqC(0x4F0000), 0x4F0000, {0x100028, 0x100020, 0x100030});
        const Placed c4 = place(0x100000, seqC(0x4F0000));
        const Scan u1 = scanAt(c1, 0x100000), u2 = scanAt(c2, 0x180020), u3 = scanAt(c3, 0x100000), u4 = scanAt(c4, 0x100000);
        check(u1.complete && u1.signature.hash == 0x5277e6a5772910b6ull && u1.signature == u2.signature,
              "C: decomp_sig.py's hash, linked elsewhere");
        check(u1.tables.size() == 1 && u1.tables[0].jumpOffset == 0x18 && u1.tables[0].address == 0x4F0000 &&
                  u1.tables[0].targets == std::vector<uint32_t>{0x20, 0x28, 0x30} && u2.tables[0].address == 0x5F8010,
              "C: the table decoded");
        check(u3.signature.hash == 0x204c77e339600d36ull, "C: another case order, another signature");
        check(!u4.complete && u4.signature.hash == 0x8f8854a6b9d4076eull, "C: no table in the image: incomplete");

        // The binder.
        static SharedRoutine routineA{"seqA", s1.signature, Kind::calls, Result::v0, nullptr};
        static SharedRoutine routineC{"seqC", u1.signature, Kind::leaf, Result::v0, nullptr, &routineA};
        // A game with A at 0x100000 and C at 0x140000.
        const Placed c5 = place(0x140000, seqC(0x4F0000), 0x4F0000, {0x140020, 0x140028, 0x140030});
        Image game = a1.image;
        game.segments = {a1.image.segments[0], c5.image.segments[0], c5.image.segments[1]};
        const std::vector<Candidate> cands{{0x140000, 0x38}, {0x100000, 0x3c}, {0x100000, 0x3c}, {0x100004, 0x38}};
        BindOptions o;
        o.routines = &routineC;
        std::vector<std::string> notes;
        o.notes = &notes;
        std::vector<Binding> bound = bindShared(game, cands, o);
        check(bound.size() == 2 && bound[0].address == 0x100000 && bound[0].routine == &routineA &&
                  bound[1].address == 0x140000 && bound[1].routine == &routineC,
              "bind: both, sorted; a repeated candidate and one inside A bind nothing");
        check(bound.size() == 2 && bound[0].refs.size() == 6 && bound[0].refs[0].value == 0x200000 &&
                  bound[1].tables.size() == 1 && bound[1].tables[0].targets[1] == 0x28,
              "bind: references and tables");
        o.skip = {0x140000};
        bound = bindShared(game, cands, o);
        check(bound.size() == 1 && bound[0].address == 0x100000 && notes.size() == 1, "bind: the port's own wins");
        o.skip.clear();
        o.patched = {0x100018};
        bound = bindShared(game, cands, o);
        check(bound.size() == 1 && bound[0].address == 0x140000, "bind: a patched site the routine does not declare");
        static const uint32_t sites[] = {0x18};
        routineA.nativeSites = sites;
        routineA.nativeSiteCount = 1;
        bound = bindShared(game, cands, o);
        check(bound.size() == 2 && bound[0].patched == std::vector<uint32_t>{0x18}, "bind: a declared native site");
        static SharedRoutine twin{"twin", s1.signature, Kind::calls, Result::v0, nullptr, &routineC};
        o.routines = &twin;
        bound = bindShared(game, cands, o);
        check(bound.size() == 1 && bound[0].address == 0x140000, "bind: two routines registering one signature: neither");
        const std::vector<std::string> errors = sharedRegistryErrors(&twin);
        check(errors.size() == 1 && errors[0].find("twin") != std::string::npos &&
                  errors[0].find("seqA") != std::string::npos,
              "registry: two routines registering one signature are an error");
        check(sharedRegistryErrors(&routineC).empty(), "registry: one routine per signature is fine");
        check(sharedRegistryErrors().empty(), "registry: the engine's library has no two routines on one signature");

        // One routine, many names: A twice in one game (two functions with one body, as close/ioctl/lseek), each
        // bound with its own references.
        const Placed a4 = place(0x300040, seqA(0x51FFF0, 0x5280A0, 0x123450));
        Image twice = a1.image;
        twice.segments = {a1.image.segments[0], a4.image.segments[0]};
        BindOptions one;
        one.routines = &routineA;
        routineA.nativeSites = nullptr;
        routineA.nativeSiteCount = 0;
        bound = bindShared(twice, {{0x300040, 0x3c}, {0x100000, 0x3c}}, one);
        check(bound.size() == 2 && bound[0].routine == &routineA && bound[1].routine == &routineA &&
                  bound[0].address == 0x100000 && bound[1].address == 0x300040 && bound[0].refs[0].value == 0x200000 &&
                  bound[1].refs[0].value == 0x123450 && bound[1].refs[1].value == 0x5280A0,
              "bind: one routine at every function with its signature, each with its own references");

        // A game with no gp (built -G0, as VP2S: r28 an ordinary register): A's `lw v1, 8(gp)` is no global there, so
        // A never binds, with the image's gp 0 or with noGp; C (no gp reference) still does.
        Image noGp = game;
        noGp.gp = 0;
        BindOptions g;
        g.routines = &routineC;
        std::vector<std::string> gpNotes;
        g.notes = &gpNotes;
        bound = bindShared(noGp, cands, g);
        check(bound.size() == 1 && bound[0].address == 0x140000 && gpNotes.size() == 1 &&
                  gpNotes[0].find("no gp") != std::string::npos,
              "bind: gp 0: a function with gp references does not bind, with a note");
        gpNotes.clear();
        g.noGp = true;
        bound = bindShared(game, cands, g);
        check(bound.size() == 1 && bound[0].address == 0x140000 && gpNotes.size() == 1,
              "bind: noGp: a function with gp references does not bind, with a note");
        g.noGp = false;
        bound = bindShared(game, cands, g);
        check(bound.size() == 2, "bind: with a gp, both bind");
    }

    // ---- Tail-call forms, and every masked field read through the table ----------------------------------------
    // D's body as it must be written: every masked field (the constants too) from the table. (Plain functions, not
    // SHARED_ROUTINE: they stay out of the engine's registry.)
    void seqDGood(const Call &call)
    {
        const uint32_t x = (call.arg(0) & call.ref(0)) | call.ref(1);
        call.leave(V0, call.ref(0));
        call.leave(V1, call.ref(1));
        call.leave(AT, (call.ref(2) + 0x8000u) & 0xFFFF0000u);
        call.leave(A0, x);
        call.write<uint32_t>(call.ref(2), x);
        call.tailCallRef(3);
    }
    // The same with SyncDCache's constants typed in: right in the game it was written from only.
    void seqDLiteral(const Call &call)
    {
        const uint32_t x = (call.arg(0) & 0xFFFFFFC0u) | 0x00010000u;
        call.leave(V0, 0xFFFFFFC0u);
        call.leave(V1, 0x00010000u);
        call.leave(AT, (call.ref(2) + 0x8000u) & 0xFFFF0000u);
        call.leave(A0, x);
        call.write<uint32_t>(call.ref(2), x);
        call.tailCallRef(3);
    }

    void tablesAndTails()
    {
        // D in one game twice, with different constants, globals and tail targets.
        const Placed d1 = place(0x100000, seqD(0xFFFFFFC0, 0x00010000, 0x4F1234, 0x200000));
        const Placed d2 = place(0x300040, seqD(0xFFFEFF00, 0x00020000, 0x51FFF0, 0x123450));
        const Scan e1 = scanAt(d1, 0x100000), e2 = scanAt(d2, 0x300040);
        check(e1.ok && e1.complete && e1.signature == e2.signature && e1.signature.length == 0x24 &&
                  e1.signature.hash == 0x62aa31ed1555afcbull,
              "D: decomp_sig.py's hash, one signature for both");
        check(e1.refs.size() == 4 && refIs(e1, 0, RefKind::global, 0x04, 0xFFFFFFC0) &&
                  refIs(e1, 1, RefKind::hi, 0x0C, 0x00010000) && refIs(e1, 2, RefKind::global, 0x18, 0x4F1234) &&
                  refIs(e1, 3, RefKind::tail, 0x1C, 0x200000),
              "D: the constants are references (global 0xffffffc0, hi 0x00010000), the store's global, the tail");
        check(refIs(e2, 0, RefKind::global, 0x04, 0xFFFEFF00) && refIs(e2, 1, RefKind::hi, 0x0C, 0x00020000),
              "D: the other game's constants");

        static SharedRoutine routineD{"seqD", e1.signature, Kind::calls, Result::none, &seqDGood};
        Image game = d1.image;
        game.segments = {d1.image.segments[0], d2.image.segments[0]};
        const std::vector<Candidate> cands{{0x100000, 0x24}, {0x300040, 0x24}};
        BindOptions o;
        o.routines = &routineD;
        std::vector<std::string> notes;
        o.notes = &notes;

        // Tail forms: by the function's entry, by the j's own address; a site matching no tail reference is noted.
        std::vector<Binding> bound = bindShared(game, cands, o);
        check(bound.size() == 2 && bound[0].refs[3].form == TailForm::direct && bound[1].refs[3].form == TailForm::direct,
              "tail: direct unless the port says bozo_tail_call");
        o.tailCallSites = {{0x100000, 0x200000}, {0x300040 + 0x1C, 0x123450}, {0x300044, 0x999999}};
        bound = bindShared(game, cands, o);
        check(bound.size() == 2 && bound[0].refs[3].form == TailForm::dispatcher &&
                  bound[1].refs[3].form == TailForm::dispatcher,
              "tail: bozo_tail_call sites, by function entry and by the j's address");
        check(notes.size() == 1 && notes[0].find("0x00999999") != std::string::npos,
              "tail: a site matching no tail reference is noted");
        o.tailCallSites = {{0x100000, 0x200000}};
        bound = bindShared(game, cands, o);
        check(bound.size() == 2 && bound[0].refs[3].form == TailForm::dispatcher &&
                  bound[1].refs[3].form == TailForm::direct,
              "tail: the form is per site (one routine, two forms)");

        // The routine under both tables: the good one follows them, the literal one does not.
        using namespace bozo::decomp::testing;
        const Setup setup = [](const Call &call) { call.ctx->r[A0].ud[0] = 0x12345678; };
        const Expect expect = [](const Binding &b, const Effects &e) {
            const uint32_t x = (0x12345678u & b.refs[0].value) | b.refs[1].value;
            const std::vector<Event> tail{{Event::tailCall, b.refs[3].value, b.refs[3].form}};
            return e.read32(b.refs[2].value) == x && e.events == tail && e.ctx->r[V0].uw[0] == b.refs[0].value &&
                   e.ctx->r[V1].uw[0] == b.refs[1].value;
        };
        std::vector<std::string> problems = checkFollowsTable(routineD, bound[0], bound[1], setup, expect);
        for (const std::string &p : problems)
            std::fprintf(stderr, "  seqD_good: %s\n", p.c_str());
        check(problems.empty(), "every masked field through the table: a routine that reads them all follows it");
        routineD.body = &seqDLiteral;
        problems = checkFollowsTable(routineD, bound[0], bound[1], setup, expect);
        check(problems.size() == 3 && problems[0].find("second table") != std::string::npos &&
                  problems[1].find("reference 0 ") != std::string::npos &&
                  problems[2].find("reference 1 ") != std::string::npos,
              "every masked field through the table: the constants typed in are caught (the oracle, refs 0 and 1)");
    }

    // ---- A game's ELF ---------------------------------------------------------------------------------------------
    struct Elf
    {
        std::vector<uint8_t> data;
        Image image;
        std::vector<std::pair<std::string, std::pair<uint32_t, uint32_t>>> symbols; // name, (value, size): STT_FUNC
        std::map<uint32_t, std::pair<std::string, uint32_t>> functions; // as decomp_sig.py's functions()
    };
    template <typename T>
    T rd(const std::vector<uint8_t> &d, size_t o)
    {
        T v{};
        if (o + sizeof(T) <= d.size())
            std::memcpy(&v, d.data() + o, sizeof(T));
        return v;
    }
    bool loadElf(const char *path, Elf &e)
    {
        std::ifstream f(path, std::ios::binary);
        if (!f)
            return false;
        e.data.assign(std::istreambuf_iterator<char>(f), {});
        const auto &d = e.data;
        if (d.size() < 0x34 || std::memcmp(d.data(), "\x7f" "ELF\x01\x01", 6) != 0)
            return false;
        const uint32_t entry = rd<uint32_t>(d, 0x18), phoff = rd<uint32_t>(d, 0x1C), shoff = rd<uint32_t>(d, 0x20);
        const uint16_t phentsize = rd<uint16_t>(d, 0x2A), phnum = rd<uint16_t>(d, 0x2C), shentsize = rd<uint16_t>(d, 0x2E),
                       shnum = rd<uint16_t>(d, 0x30);
        for (uint32_t k = 0; k < phnum; ++k)
        {
            const size_t p = phoff + k * phentsize;
            const uint32_t type = rd<uint32_t>(d, p), off = rd<uint32_t>(d, p + 4), vaddr = rd<uint32_t>(d, p + 8),
                           filesz = rd<uint32_t>(d, p + 16);
            if (type == 1 && filesz && off + filesz <= d.size())
                e.image.segments.push_back({vaddr, d.data() + off, filesz});
        }
        for (uint32_t k = 0; k < shnum; ++k)
        {
            const size_t sh = shoff + k * shentsize;
            if (rd<uint32_t>(d, sh + 4) != 2) // SHT_SYMTAB
                continue;
            const uint32_t off = rd<uint32_t>(d, sh + 16), size = rd<uint32_t>(d, sh + 20), link = rd<uint32_t>(d, sh + 24);
            const uint32_t strOff = rd<uint32_t>(d, shoff + link * shentsize + 16);
            for (uint32_t m = 0; m < size / 16; ++m)
            {
                const size_t s = off + 16 * m;
                const uint32_t name = rd<uint32_t>(d, s), value = rd<uint32_t>(d, s + 4), sz = rd<uint32_t>(d, s + 8);
                const uint8_t info = rd<uint8_t>(d, s + 12);
                const char *n = reinterpret_cast<const char *>(d.data() + strOff + name);
                if (std::string(n) == "_gp")
                    e.image.gp = value;
                if ((info & 15) != 2 || !value)
                    continue;
                e.symbols.push_back({n, {value, sz}});
                auto it = e.functions.find(value);
                if (it == e.functions.end() || (sz && !it->second.second))
                    e.functions[value] = {n, sz};
            }
        }
        if (!e.image.gp) // the entry's lui gp / addiu (or ori) gp
        {
            uint32_t high = 0, w;
            bool haveHi = false;
            for (uint32_t i = 0; i < 64 && e.image.word(entry + 4 * i, w); ++i)
                if (w >> 16 == 0x3C1C)
                    high = (w & 0xFFFF) << 16, haveHi = true;
                else if (haveHi && (w >> 16 == 0x279C || w >> 16 == 0x379C))
                {
                    e.image.gp = w >> 16 == 0x379C ? (high | (w & 0xFFFF)) : high + static_cast<uint32_t>(static_cast<int16_t>(w));
                    break;
                }
        }
        return true;
    }
    uint32_t extent(const Elf &e, uint32_t address)
    {
        auto it = e.functions.find(address);
        if (it != e.functions.end() && it->second.second)
            return it->second.second;
        auto next = e.functions.upper_bound(address);
        return next == e.functions.end() ? 0 : next->first - address;
    }

    // decomp_sig.py --all's lines.
    int printAll(const char *path)
    {
        Elf e;
        if (!loadElf(path, e))
        {
            std::fprintf(stderr, "%s: not a 32-bit little-endian ELF\n", path);
            return 2;
        }
        for (const auto &[address, f] : e.functions)
        {
            const uint32_t size = extent(e, address);
            if (!size)
                continue;
            const Scan s = scanFunction(e.image, address, size);
            if (!s.ok)
                continue;
            std::printf("%016" PRIx64 " 0x%x %s 0x%08x\n", s.signature.hash, s.signature.length, f.first.c_str(), address);
        }
        return 0;
    }

    // TMB's US ELF (SCUS_971.01), if that is the one given: its library functions' signatures.
    void knownElf(const char *path)
    {
        Elf e;
        if (!loadElf(path, e))
        {
            check(false, "the ELF given loads");
            return;
        }
        struct Known
        {
            const char *name;
            uint32_t address;
            uint64_t hash;
            uint32_t length;
            size_t refs;
        };
        static const Known tmb[] = {
            {"atanf", 0x213530, 0xaec6382155833472ull, 0x2a8, 25},
            {"__ieee754_atan2f", 0x2146f0, 0xd8a97d03f37c88ddull, 0x2e8, 27},
            {"_fpadd_parts", 0x217d18, 0xa4bdd9e015866b80ull, 0x240, 1},
            {"__pack_f", 0x218f98, 0x00f277f67f46aa3aull, 0x10c, 6},
            {"__floatdidf", 0x217970, 0x821cacca9d4f3623ull, 0x98, 7},
            {"memcpy", 0x21d008, 0xe6760d24b80dff8dull, 0xb0, 0},
            {"_vfprintf_r", 0x21e408, 0x1401aed03aabcc7bull, 0x1518, 0},
        };
        auto it = e.functions.find(tmb[0].address);
        if (it == e.functions.end() || it->second.first != tmb[0].name || e.image.gp != 0x4FEE70)
        {
            std::printf("(not TMB's US ELF: its known functions skipped)\n");
            return;
        }
        for (const Known &k : tmb)
        {
            const Scan s = scanFunction(e.image, k.address, extent(e, k.address));
            char what[128];
            std::snprintf(what, sizeof what, "TMB %s: decomp_sig.py's signature", k.name);
            check(s.ok && s.complete && s.signature.hash == k.hash && s.signature.length == k.length &&
                      (k.refs == 0 || s.refs.size() == k.refs),
                  what);
        }
        const Scan v = scanFunction(e.image, 0x21e408, 0x1518);
        check(v.tables.size() == 1 && v.tables[0].address == 0x4f63c0 && v.tables[0].targets.size() == 89,
              "TMB _vfprintf_r: its switch table");
        const Scan atan = scanFunction(e.image, 0x213530, 0x2a8);
        check(refIs(atan, 11, RefKind::callee, 0xd8, 0x213998) && refIs(atan, 3, RefKind::global, 0x5c, 0x4f57f4),
              "TMB atanf: references");
    }
}

int main(int argc, char **argv)
{
    if (argc == 3 && std::strcmp(argv[1], "--all") == 0)
        return printAll(argv[2]);
    handMade();
    tablesAndTails();
    if (argc == 2)
        knownElf(argv[1]);
    if (failures)
    {
        std::fprintf(stderr, "%d failures\n", failures);
        return 1;
    }
    std::printf("decomp signatures: all passed\n");
    return 0;
}

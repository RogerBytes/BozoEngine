// SPDX-License-Identifier: MIT
// Shared decomp routines (bozo/decomp/shared.h, docs/specs/shared-decomp.md): the masked signature of a function, its
// references decoded from the game's bytes, and the binder. tools/decomp_sig.py is the same algorithm written again in
// Python: both must give the same hashes (tests/decomp/decomp_sig_tests.cpp).
#include "bozo/decomp/shared.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <unordered_map>

namespace bozo::decomp
{
    namespace
    {
        SharedRoutine *g_shared = nullptr;

        constexpr uint64_t kFnvOffset = 0xCBF29CE484222325ull, kFnvPrime = 0x100000001B3ull;
        constexpr uint32_t kMaxTable = 1024;  // a jump table's entries at most
        constexpr int kBoundWindow = 64;      // how far back from the jr its bound check (sltiu) is looked for

        uint64_t fnvWord(uint64_t h, uint32_t w)
        {
            for (int i = 0; i < 4; ++i)
                h = (h ^ ((w >> (8 * i)) & 0xFF)) * kFnvPrime;
            return h;
        }
        int32_t s16(uint32_t w) { return static_cast<int16_t>(w & 0xFFFF); }

        // What a register holds at a point of the forward scan.
        enum StateKind : uint8_t
        {
            UNV,   // not reached yet (the dataflow's top)
            NONE,  // nothing the scan follows
            LUI,   // a lui's value (idx: the lui)
            LUIX,  // a lui's value plus an index (a %hi base with an array index added)
            ADDR,  // a completed %hi/%lo address (idx: the %lo instruction)
            ADDRX, // that address plus an index
            TLOAD, // a word loaded from a table at such an address (idx: the instruction whose reference is the table)
        };
        struct State
        {
            uint8_t kind = UNV;
            int32_t idx = 0;
            bool operator==(const State &o) const { return kind == o.kind && idx == o.idx; }
            bool operator!=(const State &o) const { return !(*this == o); }
        };
        constexpr State kNone{NONE, 0};
        using Regs = std::array<State, 32>;

        State meet(State a, State b)
        {
            if (a.kind == UNV)
                return b;
            if (b.kind == UNV)
                return a;
            if (a == b)
                return a;
            if (a.kind == b.kind && (a.kind == LUI || a.kind == LUIX))
                return {a.kind, std::min(a.idx, b.idx)};
            return kNone;
        }

        enum class Branch
        {
            none,
            cond,
            always
        };
        Branch branch(uint32_t w)
        {
            const uint32_t op = w >> 26, rs = (w >> 21) & 31, rt = (w >> 16) & 31;
            if (op == 4)
                return rs == 0 && rt == 0 ? Branch::always : Branch::cond;
            if (op == 5 || op == 6 || op == 7 || (op >= 0x14 && op <= 0x17))
                return Branch::cond;
            if (op == 1 && (rt <= 3 || (rt >= 0x10 && rt <= 0x13)))
                return Branch::cond;
            if ((op == 0x10 || op == 0x11 || op == 0x12) && rs == 8)
                return Branch::cond;
            return Branch::none;
        }
        bool memOp(uint32_t op)
        {
            return op == 0x1A || op == 0x1B || op == 0x1E || op == 0x1F || (op >= 0x20 && op <= 0x2F) || op == 0x31 ||
                   op == 0x33 || op == 0x35 || op == 0x36 || op == 0x37 || op == 0x39 || op == 0x3D || op == 0x3E ||
                   op == 0x3F;
        }
        bool gprLoad(uint32_t op)
        {
            return op == 0x1A || op == 0x1B || op == 0x1E || (op >= 0x20 && op <= 0x27) || op == 0x37;
        }
        // The GPR an instruction writes (0: none).
        uint32_t dest(uint32_t w)
        {
            const uint32_t op = w >> 26, rs = (w >> 21) & 31, rt = (w >> 16) & 31, rd = (w >> 11) & 31, fn = w & 63;
            if (op == 0)
            {
                if (fn == 0x08 || fn == 0x0C || fn == 0x0D || fn == 0x0F || fn == 0x11 || fn == 0x13 || fn == 0x1A ||
                    fn == 0x1B || fn == 0x29 || (fn >= 0x30 && fn <= 0x36))
                    return 0;
                return rd;
            }
            if (op == 1)
                return rt >= 0x10 && rt <= 0x13 ? 31 : 0;
            if (op == 3)
                return 31;
            if ((op >= 8 && op <= 15) || op == 0x18 || op == 0x19 || gprLoad(op))
                return rt;
            if (op == 0x1C)
                return rd;
            if (op == 0x10 && rs == 0)
                return rt;
            if ((op == 0x11 || op == 0x12) && rs <= 2)
                return rt;
            return 0;
        }
        bool callerSaved(int r) { return r != 0 && !(r >= 16 && r <= 23) && r != 28 && r != 29 && r != 30; }

        // What the recording pass meets, in instruction order.
        enum class Event
        {
            lui,
            lo, // x: the lui
            gp,
            jal,
            j,
            jr, // x: the instruction whose reference is the table's address
        };
        struct Rec
        {
            Event kind;
            int i, x;
        };

        struct Scanner
        {
            const Image *image;
            uint32_t start, end;
            int n;
            std::vector<uint32_t> words;
            std::map<int, std::vector<int>> tableTargets; // jr -> target instructions
            std::map<int, bool> tableSeen;                // jr -> resolved
            std::map<int, JumpTable> tables;

            uint32_t jumpTarget(int i) const
            {
                return ((start + 4 * i + 4) & 0xF0000000u) | ((words[i] & 0x3FFFFFFu) << 2);
            }

            std::vector<std::pair<int, int>> blocks() const
            {
                std::set<int> lead{0};
                for (int i = 0; i < n; ++i)
                {
                    const uint32_t w = words[i], op = w >> 26;
                    if (branch(w) != Branch::none)
                    {
                        const int t = i + 1 + s16(w);
                        if (t >= 0 && t < n)
                            lead.insert(t);
                        lead.insert(i + 2);
                    }
                    else if (op == 2)
                    {
                        const uint32_t t = jumpTarget(i);
                        if (t >= start && t < end)
                            lead.insert(static_cast<int>((t - start) / 4));
                        lead.insert(i + 2);
                    }
                    else if (op == 0 && (w & 63) == 8)
                        lead.insert(i + 2);
                }
                for (const auto &[jr, ts] : tableTargets)
                    lead.insert(ts.begin(), ts.end());
                std::vector<int> l;
                for (int x : lead)
                    if (x >= 0 && x < n)
                        l.push_back(x);
                std::vector<std::pair<int, int>> b;
                for (size_t k = 0; k < l.size(); ++k)
                    b.push_back({l[k], k + 1 < l.size() ? l[k + 1] : n});
                return b;
            }

            std::vector<int> successors(int s, int e) const
            {
                std::vector<int> out;
                const int ctl = e - 2;
                if (ctl >= s)
                {
                    const uint32_t w = words[ctl], op = w >> 26;
                    const Branch k = branch(w);
                    if (k != Branch::none)
                    {
                        const int t = ctl + 1 + s16(w);
                        if (t >= 0 && t < n)
                            out.push_back(t);
                        if (k == Branch::cond && e < n)
                            out.push_back(e);
                        return out;
                    }
                    if (op == 2)
                    {
                        const uint32_t t = jumpTarget(ctl);
                        if (t >= start && t < end)
                            out.push_back(static_cast<int>((t - start) / 4));
                        return out;
                    }
                    if (op == 0 && (w & 63) == 8)
                    {
                        auto it = tableTargets.find(ctl);
                        if (it != tableTargets.end())
                            out = it->second;
                        return out;
                    }
                }
                if (e < n)
                    out.push_back(e);
                return out;
            }

            static void clobber(Regs &st)
            {
                for (int r = 1; r < 32; ++r)
                    if (callerSaved(r))
                        st[r] = kNone;
            }

            Regs runBlock(int s, int e, Regs st, std::vector<Rec> *rec) const
            {
                int pending = 0;
                for (int i = s; i < e; ++i)
                {
                    const uint32_t w = words[i], op = w >> 26, rs = (w >> 21) & 31, rt = (w >> 16) & 31,
                                   rd = (w >> 11) & 31, fn = w & 63;
                    int reg = -1;
                    State to = kNone;
                    if (op == 0x0F)
                    {
                        if (rec)
                            rec->push_back({Event::lui, i, 0});
                        reg = rt, to = {LUI, i};
                    }
                    else if (op == 0x09 || op == 0x19 || op == 0x0D)
                    {
                        const State b = st[rs];
                        if (b.kind == LUI || b.kind == LUIX)
                        {
                            if (rec)
                                rec->push_back({Event::lo, i, b.idx});
                            reg = rt, to = {static_cast<uint8_t>(b.kind == LUI ? ADDR : ADDRX), i};
                        }
                        else
                        {
                            if (rs == 28 && op != 0x0D && rec)
                                rec->push_back({Event::gp, i, 0});
                            reg = rt;
                        }
                    }
                    else if (memOp(op))
                    {
                        const State b = st[rs];
                        if (b.kind == LUI || b.kind == LUIX)
                        {
                            if (rec)
                                rec->push_back({Event::lo, i, b.idx});
                        }
                        else if (rs == 28 && rec)
                            rec->push_back({Event::gp, i, 0});
                        if (gprLoad(op))
                        {
                            reg = rt;
                            if (op == 0x23 && b.kind == LUIX)
                                to = {TLOAD, i};
                            else if (op == 0x23 && b.kind == ADDRX && s16(w) == 0)
                                to = {TLOAD, b.idx};
                        }
                    }
                    else if (op == 3)
                    {
                        if (rec)
                            rec->push_back({Event::jal, i, 0});
                        reg = 31;
                        pending = 2;
                    }
                    else if (op == 2)
                    {
                        if (rec)
                            rec->push_back({Event::j, i, 0});
                    }
                    else if (op == 0 && fn == 8)
                    {
                        if (rs != 31 && st[rs].kind == TLOAD && rec)
                            rec->push_back({Event::jr, i, st[rs].idx});
                    }
                    else if (op == 0 && fn == 9)
                    {
                        reg = rd;
                        pending = 2;
                    }
                    else if (op == 0 && (fn == 0x20 || fn == 0x21 || fn == 0x2C || fn == 0x2D || fn == 0x25))
                    {
                        const State a = st[rs], c = st[rt];
                        reg = rd;
                        if (rt == 0)
                            to = a;
                        else if (rs == 0)
                            to = c;
                        else if (fn != 0x25)
                        {
                            auto only = [&](uint8_t k) {
                                const bool ok = (a.kind == k || a.kind == NONE) && (c.kind == k || c.kind == NONE);
                                return ok && ((a.kind == k) != (c.kind == k));
                            };
                            if (only(LUI))
                                to = {LUIX, a.kind == LUI ? a.idx : c.idx};
                            else if (only(ADDR))
                                to = {ADDRX, a.kind == ADDR ? a.idx : c.idx};
                        }
                    }
                    else if (const uint32_t d = dest(w))
                        reg = static_cast<int>(d);
                    if (reg > 0)
                        st[reg] = to.kind == UNV ? kNone : to;
                    if (pending && --pending == 0)
                        clobber(st);
                }
                if (pending)
                    clobber(st);
                return st;
            }

            static Regs known(const Regs &in)
            {
                Regs r = in;
                for (State &s : r)
                    if (s.kind == UNV)
                        s = kNone;
                return r;
            }

            std::vector<Regs> dataflow(const std::vector<std::pair<int, int>> &b) const
            {
                std::unordered_map<int, size_t> index;
                for (size_t k = 0; k < b.size(); ++k)
                    index[b[k].first] = k;
                std::vector<Regs> ins(b.size());
                ins[0].fill(kNone);
                std::deque<size_t> work{0};
                std::vector<bool> queued(b.size(), false);
                queued[0] = true;
                while (!work.empty())
                {
                    const size_t k = work.front();
                    work.pop_front();
                    queued[k] = false;
                    const Regs out = runBlock(b[k].first, b[k].second, known(ins[k]), nullptr);
                    for (int t : successors(b[k].first, b[k].second))
                    {
                        const size_t j = index.at(t);
                        Regs merged;
                        for (int r = 0; r < 32; ++r)
                            merged[r] = meet(ins[j][r], out[r]);
                        if (merged != ins[j])
                        {
                            ins[j] = merged;
                            if (!queued[j])
                                work.push_back(j), queued[j] = true;
                        }
                    }
                }
                return ins;
            }

            // The address the %lo instruction i makes with its lui.
            uint32_t loValue(int i, int lui) const
            {
                const uint32_t w = words[i], hi = (words[lui] & 0xFFFF) << 16;
                return (w >> 26) == 0x0D ? (hi | (w & 0xFFFF)) : hi + static_cast<uint32_t>(s16(w));
            }

            Scan run()
            {
                Scan out;
                std::vector<Rec> events;
                for (int round = 0; round < 8; ++round)
                {
                    const auto b = blocks();
                    const auto ins = dataflow(b);
                    events.clear();
                    for (size_t k = 0; k < b.size(); ++k)
                        runBlock(b[k].first, b[k].second, known(ins[k]), &events);
                    bool found = false;
                    for (const Rec &r : events)
                    {
                        if (r.kind != Event::jr || tableSeen.count(r.i))
                            continue;
                        found = true;
                        tableSeen[r.i] = false;
                        bool haveBase = false;
                        uint32_t base = 0;
                        for (const Rec &l : events)
                            if (l.kind == Event::lo && l.i == r.x)
                                haveBase = true, base = loValue(l.i, l.x);
                        if (!haveBase)
                            continue;
                        uint32_t count = 0;
                        for (int j = r.i - 1; j >= 0 && j >= r.i - kBoundWindow; --j)
                            if ((words[j] >> 26) == 0x0B)
                            {
                                count = words[j] & 0xFFFF;
                                break;
                            }
                        auto label = [&](uint32_t t) { return t >= start && t < end && (t - start) % 4 == 0; };
                        std::vector<uint32_t> entries;
                        bool good = true;
                        if (count)
                        {
                            for (uint32_t m = 0; m < count && good; ++m)
                            {
                                uint32_t t = 0;
                                good = image->word(base + 4 * m, t) && label(t);
                                entries.push_back(t);
                            }
                        }
                        else // no bound check: the words that are labels of the function, up to the first that is not
                        {
                            uint32_t t = 0;
                            while (entries.size() < kMaxTable && image->word(base + 4 * static_cast<uint32_t>(entries.size()), t) &&
                                   label(t))
                                entries.push_back(t);
                            good = !entries.empty();
                        }
                        if (!good)
                            continue;
                        JumpTable table{4u * static_cast<uint32_t>(r.i), base, {}};
                        std::set<int> targets;
                        for (uint32_t t : entries)
                        {
                            table.targets.push_back(t - start);
                            targets.insert(static_cast<int>((t - start) / 4));
                        }
                        tables[r.i] = table;
                        tableSeen[r.i] = true;
                        tableTargets[r.i] = std::vector<int>(targets.begin(), targets.end());
                    }
                    if (!found)
                        break;
                }

                std::vector<uint32_t> masked = words;
                struct Ordered
                {
                    int i;
                    Reference ref;
                };
                std::vector<Ordered> refs;
                std::set<int> usedLui;
                for (const Rec &r : events)
                {
                    const uint32_t w = words[r.i], off = 4u * static_cast<uint32_t>(r.i);
                    switch (r.kind)
                    {
                    case Event::lui:
                        masked[r.i] = w & 0xFFFF0000u;
                        break;
                    case Event::lo:
                        masked[r.i] = w & 0xFFFF0000u;
                        usedLui.insert(r.x);
                        refs.push_back({r.i, {RefKind::global, off, loValue(r.i, r.x), (words[r.x] & 0xFFFF) << 16}});
                        break;
                    case Event::gp:
                        masked[r.i] = w & 0xFFFF0000u;
                        refs.push_back({r.i, {RefKind::gp, off, image->gp + static_cast<uint32_t>(s16(w))}});
                        break;
                    case Event::jal:
                    case Event::j:
                    {
                        masked[r.i] = w & 0xFC000000u;
                        const uint32_t t = jumpTarget(r.i);
                        const RefKind k = r.kind == Event::jal               ? RefKind::callee
                                          : (t >= start && t < end) ? RefKind::label
                                                                     : RefKind::tail;
                        refs.push_back({r.i, {k, off, t}});
                        break;
                    }
                    case Event::jr:
                        break;
                    }
                }
                for (const Rec &r : events)
                    if (r.kind == Event::lui && !usedLui.count(r.i))
                        refs.push_back({r.i, {RefKind::hi, 4u * static_cast<uint32_t>(r.i), (words[r.i] & 0xFFFF) << 16,
                                         (words[r.i] & 0xFFFF) << 16}});
                std::stable_sort(refs.begin(), refs.end(), [](const Ordered &a, const Ordered &b) { return a.i < b.i; });

                uint64_t h = kFnvOffset;
                for (uint32_t w : masked)
                    h = fnvWord(h, w);
                for (const auto &[jr, t] : tables)
                    for (uint32_t x : t.targets)
                        h = fnvWord(h, x);
                h = fnvWord(h, 4u * static_cast<uint32_t>(n));
                out.signature = {h, 4u * static_cast<uint32_t>(n)};
                for (const Ordered &o : refs)
                    out.refs.push_back(o.ref);
                for (const auto &[jr, t] : tables)
                    out.tables.push_back(t);
                for (const auto &[jr, ok] : tableSeen)
                    out.complete = out.complete && ok;
                out.ok = true;
                return out;
            }
        };
    }

    SharedRoutine *sharedRoutines() { return g_shared; }

    std::string refKinds(const std::vector<Reference> &refs)
    {
        std::string out;
        for (const Reference &r : refs)
            out += "ghpctl"[static_cast<int>(r.kind)];
        return out;
    }

    AddShared::AddShared(SharedRoutine &routine)
    {
        routine.next = g_shared;
        g_shared = &routine;
    }

    bool Image::word(uint32_t address, uint32_t &out) const
    {
        for (const Segment &s : segments)
            if (address >= s.address && address - s.address <= s.size && s.size - (address - s.address) >= 4)
            {
                std::memcpy(&out, s.bytes + (address - s.address), 4);
                return true;
            }
        return false;
    }

    Scan scanFunction(const Image &image, uint32_t address, uint32_t size)
    {
        Scanner s;
        s.image = &image;
        s.start = address;
        s.n = static_cast<int>(size / 4);
        s.end = address + 4u * static_cast<uint32_t>(s.n);
        s.words.resize(s.n);
        for (int i = 0; i < s.n; ++i)
            if (!image.word(address + 4u * static_cast<uint32_t>(i), s.words[i]))
                return {};
        if (s.n == 0)
            return {};
        return s.run();
    }

    Scan scanWords(const uint32_t *words, size_t count)
    {
        Image image;
        image.segments.push_back({0, reinterpret_cast<const uint8_t *>(words), static_cast<uint32_t>(4 * count)});
        return scanFunction(image, 0, static_cast<uint32_t>(4 * count));
    }

    std::vector<std::string> sharedRegistryErrors(const SharedRoutine *routines)
    {
        const SharedRoutine *list = routines ? routines : sharedRoutines();
        std::vector<std::string> errors;
        std::map<std::pair<uint64_t, uint32_t>, const SharedRoutine *> bySig;
        for (const SharedRoutine *r = list; r; r = r->next)
        {
            const auto key = std::make_pair(r->signature.hash, r->signature.length);
            auto [it, fresh] = bySig.emplace(key, r);
            if (fresh || it->second == r)
                continue;
            char line[256];
            std::snprintf(line, sizeof line, "%s and %s register one signature (%016llx, 0x%x)", it->second->name, r->name,
                          static_cast<unsigned long long>(r->signature.hash), r->signature.length);
            errors.push_back(line);
        }
        return errors;
    }

    std::vector<Binding> bindShared(const Image &image, const std::vector<Candidate> &candidates,
                                    const BindOptions &options)
    {
        const SharedRoutine *list = options.routines ? options.routines : sharedRoutines();
        auto note = [&](const char *fmt, uint32_t address, const char *name, const char *more = "") {
            if (!options.notes)
                return;
            char line[256];
            std::snprintf(line, sizeof line, fmt, address, name, more);
            options.notes->push_back(line);
        };
        // The registry, keyed by signature: one routine binds at every candidate with its signature (one body under
        // many names). Two different routines registering one signature are a mistake in the library
        // (sharedRegistryErrors): neither binds.
        std::map<std::pair<uint64_t, uint32_t>, const SharedRoutine *> bySig;
        std::set<std::pair<uint64_t, uint32_t>> twice;
        for (const SharedRoutine *r = list; r; r = r->next)
        {
            const auto key = std::make_pair(r->signature.hash, r->signature.length);
            auto [it, fresh] = bySig.emplace(key, r);
            if (!fresh && it->second != r)
                twice.insert(key);
        }
        // The port's bozo_tail_call sites, by (j address or function entry, target).
        std::set<std::pair<uint32_t, uint32_t>> tailSites;
        for (const TailCallSite &t : options.tailCallSites)
            tailSites.insert({t.at, t.target});
        std::set<std::pair<uint32_t, uint32_t>> tailSitesUsed;
        const std::set<uint32_t> skip(options.skip.begin(), options.skip.end());
        const std::set<uint32_t> patched(options.patched.begin(), options.patched.end());

        std::vector<Binding> out;
        std::set<uint32_t> done;
        for (const Candidate &c : candidates)
        {
            if (c.size < 4 || !done.insert(c.address).second)
                continue;
            Scan s = scanFunction(image, c.address, c.size);
            if (!s.ok)
                continue;
            const auto key = std::make_pair(s.signature.hash, s.signature.length);
            auto it = bySig.find(key);
            if (it == bySig.end())
                continue;
            const SharedRoutine *r = it->second;
            if (twice.count(key))
            {
                note("0x%08x %s: two shared routines have its signature%s", c.address, r->name);
                continue;
            }
            if (skip.count(c.address))
            {
                note("0x%08x %s: the port's own routine or override%s", c.address, r->name);
                continue;
            }
            if (!s.complete)
            {
                note("0x%08x %s: a jump table not found%s", c.address, r->name);
                continue;
            }
            // A game with no gp (built -G0, as VP2S: no gp set up, r28 an ordinary register): a load or addiu from
            // r28 is not a global, and masking it would bind a routine that reads another address.
            if (image.gp == 0 || options.noGp)
            {
                bool gpRef = false;
                for (const Reference &ref : s.refs)
                    gpRef = gpRef || ref.kind == RefKind::gp;
                if (gpRef)
                {
                    note("0x%08x %s: gp-relative references in a game with no gp (r28 an ordinary register)%s",
                         c.address, r->name);
                    continue;
                }
            }
            if (r->refKinds && refKinds(s.refs) != r->refKinds)
            {
                note("0x%08x %s: its references are not the routine's (%s)", c.address, r->name, refKinds(s.refs).c_str());
                continue;
            }
            Binding b;
            b.address = c.address;
            b.size = s.signature.length;
            b.routine = r;
            bool undeclared = false;
            for (auto p = patched.lower_bound(c.address); p != patched.end() && *p < c.address + b.size; ++p)
            {
                const uint32_t offset = *p - c.address;
                const bool declared = std::find(r->nativeSites, r->nativeSites + r->nativeSiteCount, offset) !=
                                      r->nativeSites + r->nativeSiteCount;
                if (!declared)
                    undeclared = true;
                b.patched.push_back(offset);
            }
            if (undeclared)
            {
                note("0x%08x %s: the port patches a site the routine does not declare (SHARED_NATIVE)%s", c.address,
                     r->name);
                continue;
            }
            b.refs = std::move(s.refs);
            b.tables = std::move(s.tables);
            for (Reference &ref : b.refs)
            {
                if (ref.kind != RefKind::tail)
                    continue;
                for (const uint32_t where : {c.address + ref.offset, c.address})
                    if (tailSites.count({where, ref.value}))
                    {
                        ref.form = TailForm::dispatcher;
                        tailSitesUsed.insert({where, ref.value});
                    }
            }
            out.push_back(std::move(b));
        }
        // A bozo_tail_call site inside a bound function that none of its tail references took: the port's list and
        // the scan disagree (a j the scan reads as a label, a site's address off by one instruction).
        for (const auto &site : tailSites)
        {
            if (tailSitesUsed.count(site))
                continue;
            for (const Binding &b : out)
                if (site.first >= b.address && site.first < b.address + b.size)
                {
                    char more[64];
                    std::snprintf(more, sizeof more, " (site 0x%08x -> 0x%08x)", site.first, site.second);
                    note("0x%08x %s: a bozo_tail_call site matches none of its tail references%s", b.address,
                         b.routine->name, more);
                    break;
                }
        }
        std::sort(out.begin(), out.end(), [](const Binding &a, const Binding &b) { return a.address < b.address; });
        return out;
    }
}

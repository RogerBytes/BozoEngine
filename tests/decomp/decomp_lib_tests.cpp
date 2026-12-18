// SPDX-License-Identifier: MIT
// The shared decomp library (runtime/decomp/lib/, docs/specs/shared-decomp.md): its registry, its bindings in the
// games it was written from and for, and every routine run through checkFollowsTable (shared_check.h).
//
//   bozo-decomp-lib-tests                              the registry (no two routines with one signature, each with
//                                                      its reference kinds)
//   bozo-decomp-lib-tests <DC elf> [<TMB elf>]         also: every routine binds in DC's ELF (SCUS_971.11), at the
//                                                      function it was written from, with the kinds of references its
//                                                      body was written for; how many bind in TMB's (SCUS_971.01); and
//                                                      every routine's effects follow its reference table, under DC's
//                                                      table and TMB's (where it binds there) or DC's with every
//                                                      reference moved
//
// The oracle (the routine is the original) is each port's differential check against its generated code; here only
// that the routine reads each reference from the table: run under DC's table, then with one reference's value taken
// from the other table, over several random states, the effects must change for every reference (labels aside). A
// reference no state changes anything with (a deep path of dtoa's, a kernel call's error return) must then be read
// through the table in the routine's source (BOZO_DECOMP_LIB_DIR: call.ref(n), hi, lo, callee or tailCallRef with its
// number); one that is neither is reported (a literal stands in for it).
#include "bozo/decomp/shared.h"
#include "shared_check.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace bozo::decomp;
using namespace bozo::decomp::testing;

// The engine's entry points a routine calls directly (kernel calls, COP0, interrupts, I/O registers): the test
// links no runtime, so they are answered here, the same in every run.
namespace
{
    uint32_t g_answers = 0;
    uint8_t g_wild[0x10000];
}
void bozo_syscall(uint8_t *, R5900Context *ctx, Runtime *, uint32_t code)
{
    ctx->r[2].ud[0] = (code + ctx->r[3].uw[0] + ++g_answers) % 3;
}
uint32_t bozo_cop0_read(R5900Context *, Runtime *, uint32_t reg) { return reg * 0x1001u; }
void bozo_set_interrupts(uint8_t *, R5900Context *, Runtime *, bool) {}
void bozo_break(uint8_t *, R5900Context *, Runtime *, uint32_t) {}
uint8_t *bozo_memory_slow(uint8_t *, Runtime *, uint32_t address, uint32_t, bool) { return g_wild + (address & 0xFFF0u); }
uint64_t bozo_io_read(R5900Context *, Runtime *, uint32_t address, uint32_t) { return address * 3u; }
void bozo_io_write(R5900Context *, Runtime *, uint32_t, uint32_t, uint64_t) {}
void bozo_io_write128(R5900Context *, Runtime *, uint32_t, const uint64_t *) {}
void bozo_io_read128(R5900Context *, Runtime *, uint32_t address, uint64_t *out) { out[0] = out[1] = address; }
uint32_t bozo_vu0_control_read(R5900Context *, Runtime *, uint32_t reg) { return reg * 0x101u; }
void bozo_vu0_control_write(R5900Context *, Runtime *, uint32_t, uint32_t) {}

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

    // ---- ELF (as tools/decomp_sig.py reads it) ----
    struct Elf
    {
        std::vector<uint8_t> data;
        Image image;
        std::map<uint32_t, std::pair<std::string, uint32_t>> functions; // address: name, symbol size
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
        const uint32_t phoff = rd<uint32_t>(d, 0x1C), shoff = rd<uint32_t>(d, 0x20);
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
                auto it = e.functions.find(value);
                if (it == e.functions.end() || (sz && !it->second.second))
                    e.functions[value] = {n, sz};
            }
        }
        return true;
    }
    std::vector<Candidate> candidates(const Elf &e)
    {
        std::vector<Candidate> out;
        for (auto it = e.functions.begin(); it != e.functions.end(); ++it)
        {
            uint32_t size = it->second.second;
            if (!size)
            {
                auto next = std::next(it);
                size = next == e.functions.end() ? 0 : next->first - it->first;
            }
            if (size)
                out.push_back({it->first, size});
        }
        return out;
    }

    // DC's bozo_tail_call sites in its library code (its generated sources: the j's address, the target).
    const std::vector<TailCallSite> kDcTailSites = {
        {0x111f58, 0x102818}, // __deregister_frame
        {0x109598, 0x114350}, // CB_DelayTh
        {0x109a30, 0x114330}, // cdvd_exit
        {0x117494, 0x115250}, // _request_call
        {0x10cc4c, 0x104698}, // sceDmaSendM
        {0x114794, 0x1159e8}, // sceResetttyinit
    };
    // How many of TMB's functions (SCUS_971.01's symbols) the library binds.
    constexpr size_t kTmbBindings = 432;

    // DC's start-up code has no function symbol (its lifter knows it): ENTRYPOINT, crt0's body, _exit, _root.
    const std::vector<Candidate> kDcStartup = {{0x100008, 0x10}, {0x100018, 0x98}, {0x1000b0, 0x8}, {0x1000b8, 0x8}};

    // The library's sources (BOZO_DECOMP_LIB_DIR): each routine's body, for the references no random state reaches.
    std::map<std::string, std::string> bodies()
    {
        std::map<std::string, std::string> out;
#ifdef BOZO_DECOMP_LIB_DIR
        for (const char *file : {"clib.cpp", "sdk_2110.cpp", "cxxrt_cw.cpp", "libvu0.cpp"})
        {
            std::ifstream f(std::string(BOZO_DECOMP_LIB_DIR) + "/" + file, std::ios::binary);
            const std::string text((std::istreambuf_iterator<char>(f)), {});
            const std::string mark = "SHARED_ROUTINE(";
            for (size_t at = text.find(mark); at != std::string::npos;)
            {
                const size_t next = text.find(mark, at + 1);
                const size_t comma = text.find(',', at);
                out[text.substr(at + mark.size(), comma - at - mark.size())] =
                    text.substr(at, (next == std::string::npos ? text.size() : next) - at);
                at = next;
            }
        }
#endif
        return out;
    }
    // The body reads reference n through the table (call.ref, hi, lo, callee, tailCallRef with n).
    bool readsInSource(const std::string &body, size_t n)
    {
        for (const char *accessor : {"call.ref(", "call.hi(", "call.lo(", "call.callee(", "call.tailCallRef("})
            if (body.find(accessor + std::to_string(n) + ")") != std::string::npos)
                return true;
        return false;
    }

    // ---- Random states ----
    uint64_t mix(uint64_t x)
    {
        x ^= x >> 33;
        x *= 0xff51afd7ed558ccdull;
        x ^= x >> 33;
        x *= 0xc4ceb9fe1a85ec53ull;
        x ^= x >> 33;
        return x;
    }
    // A word as the TMB harness makes them (zeros and ones, small numbers, RAM pointers, floats), and the values
    // that take a library routine's rarer paths: -1, negative numbers, any 32 bits.
    uint32_t value(uint64_t h)
    {
        switch (h % 14)
        {
        case 0: case 1: return 0;
        case 2: return 1;
        case 3: case 4: return static_cast<uint32_t>((h >> 8) % 64);
        case 5: case 6: case 7: return 0x100000u + static_cast<uint32_t>(((h >> 8) % 0x500000u) & ~15u);
        case 8: return 0xFFFFFFFFu;
        case 9: return static_cast<uint32_t>(-static_cast<int32_t>((h >> 8) % 64));
        case 10: case 11: return static_cast<uint32_t>(h >> 20);
        default:
        {
            float f = static_cast<float>(static_cast<int>((h >> 8) % 2000) - 1000) / 10.0f;
            uint32_t b;
            std::memcpy(&b, &f, 4);
            return b;
        }
        }
    }
    constexpr uint32_t kFillLo = 0x100000, kFillHi = 0x680000;
    Setup randomState(uint64_t seed)
    {
        return [seed](const Call &call) {
            uint64_t h = mix(seed);
            for (uint32_t p = kFillLo; p < kFillHi; p += 4)
            {
                h = mix(h);
                const uint32_t v = value(h);
                std::memcpy(call.ram + p, &v, 4);
            }
            for (uint32_t p = 0x1EFF000; p < 0x1F01000; p += 4)
            {
                h = mix(h);
                const uint32_t v = value(h);
                std::memcpy(call.ram + p, &v, 4);
            }
            for (int i = 1; i < 32; i++)
            {
                h = mix(h);
                call.ctx->r[i].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(value(h))));
                h = mix(h);
                call.ctx->r[i].ud[1] = h;
            }
            for (int i = 4; i < 8; i++)
            {
                h = mix(h);
                if (h % 10 < 7)
                    call.ctx->r[i].ud[0] = 0x100000u + ((h >> 8) % 0x500000u & ~15u);
            }
            for (int i = 0; i < 32; i++)
            {
                h = mix(h);
                call.ctx->fu[i] = value(h);
            }
            for (int i = 1; i < 32; i++)
                for (int k = 0; k < 4; k++)
                {
                    h = mix(h);
                    call.ctx->vu0_vf[i].u[k] = value(h);
                }
            h = mix(h);
            call.ctx->hi = h;
            call.ctx->lo = mix(h);
            call.ctx->r[29].ud[0] = 0x1F00000;
            call.ctx->r[31].ud[0] = 0x123450;
            g_answers = 0;
        };
    }
    // Wild addresses (a pointer the random state made, an I/O register through a view) reach a scratch buffer.
    uint8_t *wildAt(uint32_t address, uint32_t size)
    {
        if (address + size <= bozo::kRamSize && address + size >= address)
            return nullptr;
        if (address - bozo::kScratchpadAt <= bozo::kScratchpadSize - size)
            return nullptr;
        return g_wild + (address & 0x7FF0u);
    }

    // `two` for the references still to show read, `one` for the others (which checkFollowsTable then skips).
    Binding only(const Binding &one, const Binding &two, const std::set<size_t> &unread)
    {
        Binding b = two;
        for (size_t n = 0; n < b.refs.size(); ++n)
            if (!unread.count(n))
                b.refs[n] = one.refs[n];
        return b;
    }

    // DC's table with every reference moved: another game's addresses and constants.
    Binding moved(const Binding &b)
    {
        Binding m = b;
        for (Reference &r : m.refs)
        {
            const bool addiu = r.hi == ((r.value + 0x8000u) & 0xFFFF0000u);
            switch (r.kind)
            {
            case RefKind::global:
                r.value += 0x12340;
                r.hi = addiu ? (r.value + 0x8000u) & 0xFFFF0000u : r.value & 0xFFFF0000u;
                break;
            case RefKind::hi:
                r.value += 0x10000, r.hi = r.value;
                break;
            case RefKind::gp:
                r.value += 0x40;
                break;
            case RefKind::callee:
            case RefKind::tail:
                r.value += 0x1000;
                r.form = r.form == TailForm::direct && r.kind == RefKind::tail ? TailForm::dispatcher : r.form;
                break;
            case RefKind::label:
                break;
            }
        }
        return m;
    }
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // The registry.
    for (const std::string &e : sharedRegistryErrors())
        check(false, e.c_str());
    size_t routines = 0;
    for (const SharedRoutine *r = sharedRoutines(); r; r = r->next, ++routines)
        check(r->refKinds != nullptr, r->name);
    std::printf("%zu shared routines\n", routines);
    if (argc < 2)
        return failures ? 1 : 0;

    // Every routine binds in DC's ELF, with the reference kinds its body was written for.
    Elf dc;
    if (!loadElf(argv[1], dc))
    {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 2;
    }
    std::vector<std::string> notes;
    BindOptions options;
    options.notes = &notes;
    options.tailCallSites = kDcTailSites;
    std::vector<Candidate> dcCandidates = candidates(dc);
    dcCandidates.insert(dcCandidates.end(), kDcStartup.begin(), kDcStartup.end());
    const std::vector<Binding> inDc = bindShared(dc.image, dcCandidates, options);
    for (const std::string &n : notes)
        std::printf("DC note: %s\n", n.c_str());
    std::map<const SharedRoutine *, const Binding *> dcBinding;
    for (const Binding &b : inDc)
        dcBinding.emplace(b.routine, &b);
    for (const SharedRoutine *r = sharedRoutines(); r; r = r->next)
        if (!dcBinding.count(r))
        {
            char line[160];
            std::snprintf(line, sizeof line, "%s binds nowhere in DC's ELF", r->name);
            check(false, line);
        }
    std::printf("DC: %zu bindings of %zu routines\n", inDc.size(), dcBinding.size());

    std::map<const SharedRoutine *, const Binding *> tmbBinding;
    std::vector<Binding> inTmb;
    Elf tmb;
    if (argc > 2 && loadElf(argv[2], tmb))
    {
        notes.clear();
        BindOptions o;
        o.notes = &notes;
        inTmb = bindShared(tmb.image, candidates(tmb), o);
        for (const std::string &n : notes)
            std::printf("TMB note: %s\n", n.c_str());
        for (const Binding &b : inTmb)
            tmbBinding.emplace(b.routine, &b);
        std::printf("TMB: %zu bindings of %zu routines\n", inTmb.size(), tmbBinding.size());
        check(inTmb.size() == kTmbBindings, "TMB's bindings: not the expected count");
    }

    // Every routine's effects follow its table.
    const int states = std::getenv("BOZO_DECOMP_LIB_STATES") ? std::atoi(std::getenv("BOZO_DECOMP_LIB_STATES")) : 32;
    g_nativeAt = wildAt;
    const std::map<std::string, std::string> source = bodies();
    size_t checked = 0, refsChecked = 0, refsInSource = 0;
    for (const auto &[routine, one] : dcBinding)
    {
        const auto started = std::chrono::steady_clock::now();
        const auto t = tmbBinding.find(routine);
        const Binding two = t != tmbBinding.end() ? *t->second : moved(*one);
        // A reference is read if some state's run changes with it.
        std::set<size_t> unread;
        for (size_t n = 0; n < one->refs.size(); ++n)
            if (one->refs[n].kind != RefKind::label)
                unread.insert(n);
        for (int s = 0; s < states && !unread.empty(); ++s)
        {
            std::set<size_t> still;
            for (const std::string &p : checkFollowsTable(*routine, *one, only(*one, two, unread), randomState(0x5EED0000ull + s), nullptr))
            {
                size_t n;
                if (std::sscanf(p.c_str(), "reference %zu", &n) == 1)
                    still.insert(n);
                else
                    check(false, (std::string(routine->name) + ": " + p).c_str());
            }
            // Equal values in the two tables are not compared: those stay to the moved table's run.
            for (size_t n : unread)
                if (one->refs[n].value == two.refs[n].value && one->refs[n].form == two.refs[n].form)
                    still.insert(n);
            std::set<size_t> next;
            for (size_t n : unread)
                if (still.count(n))
                    next.insert(n);
            unread = next;
        }
        if (!unread.empty() && t != tmbBinding.end())
        {
            // TMB's table gives some references DC's values: those against the moved table.
            const Binding m = moved(*one);
            for (int s = 0; s < states && !unread.empty(); ++s)
            {
                std::set<size_t> still;
                for (const std::string &p : checkFollowsTable(*routine, *one, only(*one, m, unread), randomState(0x5EED0000ull + s), nullptr))
                {
                    size_t n;
                    if (std::sscanf(p.c_str(), "reference %zu", &n) == 1)
                        still.insert(n);
                }
                std::set<size_t> next;
                for (size_t n : unread)
                    if (still.count(n))
                        next.insert(n);
                unread = next;
            }
        }
        for (size_t n : unread)
        {
            // No state reached it: the body must read it through the table on the path the states did not take.
            const auto b = source.find(routine->name);
            if (b != source.end() && readsInSource(b->second, n))
            {
                ++refsInSource;
                continue;
            }
            char line[200];
            std::snprintf(line, sizeof line, "%s: reference %zu (+0x%x) changes nothing in %d states%s", routine->name,
                          n, one->refs[n].offset, states, source.empty() ? " (no sources to read)" : ", nor is it read");
            check(false, line);
        }
        ++checked;
        refsChecked += one->refs.size();
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        if (std::getenv("BOZO_DECOMP_LIB_VERBOSE"))
            std::printf("  %s: %zu references, %.1f s\n", routine->name, one->refs.size(), seconds);
    }
    std::printf("%zu routines (%zu references) through checkFollowsTable, %d states each: %zu references no state "
                "reached, each read through the table in its body\n",
                checked, refsChecked, states, refsInSource);
    if (failures)
        std::printf("%d failures\n", failures);
    return failures ? 1 : 0;
}

// SPDX-License-Identifier: MIT
// The shared decomp library (runtime/decomp/lib/, docs/specs/shared-decomp.md): its registry, its bindings in the
// games it was written from and for, and every routine run through checkFollowsTable (shared_check.h).
//
//   bozo-decomp-lib-tests                              the registry (no two routines with one signature, each with
//                                                      its reference kinds)
//   bozo-decomp-lib-tests <DC elf> [<TMB elf>]         also: every routine written from DC binds in DC's ELF
//                                                      (SCUS_971.11), at the function it was written from, with the
//                                                      kinds of references its body was written for; how many bind in
//                                                      TMB's (SCUS_971.01); and every routine's effects follow its
//                                                      reference table, under DC's table and TMB's (where it binds
//                                                      there) or DC's with every reference moved
//   bozo-decomp-lib-tests --tmb <TMB elf>              the routines written from TMB (step 3: sdk_libmpeg.cpp, ...) the
//                                                      same way: each binds in TMB's ELF with its kinds, its effects
//                                                      follow its table (TMB's, and TMB's with every reference moved),
//                                                      its stores are reported
//
// The oracle (the routine is the original) is each port's differential check against its generated code; here only
// that the routine reads each reference from the table: run under DC's table, then with one reference's value taken
// from the other table, over several random states, the effects must change for every reference (labels aside). A
// reference no state changes anything with (a deep path of dtoa's, a kernel call's error return) must then be read
// through the table in the routine's source (BOZO_DECOMP_LIB_DIR: call.ref(n), hi, lo, callee or tailCallRef with its
// number); one that is neither is reported (a literal stands in for it).
#include "bozo/decomp/ps2float.h"
#include "bozo/decomp/shared.h"
#include "shared_check.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace bozo::decomp;
using namespace bozo::decomp::testing;

#include "engine_stubs.h"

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
    constexpr size_t kTmbBindings = 708; // 432 of the routines written from DC, 276 of those written from TMB

    // DC's start-up code has no function symbol (its lifter knows it): ENTRYPOINT, crt0's body, _exit, _root.
    const std::vector<Candidate> kDcStartup = {{0x100008, 0x10}, {0x100018, 0x98}, {0x1000b0, 0x8}, {0x1000b8, 0x8}};

    // The library's sources, by the game their routines were written from: DC's (step 2) and TMB's (step 3).
    const std::vector<const char *> kDcSources = {"clib.cpp", "sdk_2110.cpp", "cxxrt_cw.cpp", "libvu0.cpp"};
    const std::vector<const char *> kTmbSources = {"sdk_libmpeg.cpp", "sdk_libipu.cpp", "sdk_liblgdev.cpp",
                                                   "sdk_libcdvd.cpp", "sdk_libpad.cpp", "sdk_libkernel.cpp",
                                                   "cxxrt_gcc.cpp", "stl_gcc.cpp", "libgcc2.cpp", "newlib.cpp"};
    // Each routine's game of origin ("DC", "TMB"), from the file that holds it (bodies() fills it).
    std::map<std::string, std::string> g_origin;

    // The library's sources (BOZO_DECOMP_LIB_DIR): each routine's body, for the references no random state reaches.
    std::map<std::string, std::string> bodies()
    {
        std::map<std::string, std::string> out;
#ifdef BOZO_DECOMP_LIB_DIR
        std::vector<std::pair<const char *, const char *>> files;
        for (const char *f : kDcSources)
            files.push_back({f, "DC"});
        for (const char *f : kTmbSources)
            files.push_back({f, "TMB"});
        for (const auto &[file, game] : files)
        {
            std::ifstream f(std::string(BOZO_DECOMP_LIB_DIR) + "/" + file, std::ios::binary);
            const std::string text((std::istreambuf_iterator<char>(f)), {});
            const std::string mark = "SHARED_ROUTINE(";
            for (size_t at = text.find(mark); at != std::string::npos;)
            {
                const size_t next = text.find(mark, at + 1);
                const size_t comma = text.find(',', at);
                const std::string name = text.substr(at + mark.size(), comma - at - mark.size());
                out[name] = text.substr(at, (next == std::string::npos ? text.size() : next) - at);
                g_origin[name] = game;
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

namespace
{
    // ---- Writes: every store reported (spec section 5) ----
    // The library's sources reach guest memory and the engine only through Call: no raw view, no `ram` or `rt`, no
    // direct engine call (a store made around Call would not be reported; an engine call around Port could not be
    // observed or redirected by a port).
    void sourcesUseCall()
    {
#ifdef BOZO_DECOMP_LIB_DIR
        const char *forbidden[] = {"call.ram", "call.rt", "Ptr<", "decomp::at(", "bozo::load<", "bozo::store<",
                                   "bozo_syscall", "bozo_break", "bozo_cop0", "bozo_set_interrupts", "bozo_io_",
                                   "bozo_memory_slow", "bozo::vu0::readControl", "bozo::vu0::writeControl", "bozo::lwl", "bozo::lwr", "bozo::ldl",
                                   "bozo::ldr", "bozo::swl", "bozo::swr", "bozo::sdl", "bozo::sdr", " lq(", " sq("};
        std::vector<const char *> files = kDcSources;
        files.insert(files.end(), kTmbSources.begin(), kTmbSources.end());
        files.push_back("vector.h");
        files.push_back("access.h");
        for (const char *file : files)
        {
            std::ifstream f(std::string(BOZO_DECOMP_LIB_DIR) + "/" + file, std::ios::binary);
            check(static_cast<bool>(f), file);
            std::string line;
            for (int n = 1; std::getline(f, line); ++n)
                for (const char *token : forbidden)
                    if (line.find(token) != std::string::npos)
                    {
                        char what[200];
                        std::snprintf(what, sizeof what, "%s:%d: %s outside Call", file, n, token);
                        check(false, what);
                    }
        }
#endif
    }

    const SharedRoutine *routineNamed(const char *name)
    {
        for (const SharedRoutine *r = sharedRoutines(); r; r = r->next)
            if (std::strcmp(r->name, name) == 0)
                return r;
        return nullptr;
    }
    // A binding made up from the routine's reference kinds (no ELF): globals in RAM, callees elsewhere.
    Binding madeUp(const SharedRoutine &r)
    {
        Binding b;
        b.address = 0x100000;
        b.size = r.signature.length;
        b.routine = &r;
        const std::string kinds = r.refKinds ? r.refKinds : "";
        for (size_t n = 0; n < kinds.size(); ++n)
        {
            Reference ref{RefKind::global, static_cast<uint32_t>(4 * n), 0};
            switch (kinds[n])
            {
            case 'g': ref.value = 0x380000 + 0x40 * static_cast<uint32_t>(n), ref.hi = (ref.value + 0x8000u) & 0xFFFF0000u; break;
            case 'h': ref.kind = RefKind::hi, ref.value = ref.hi = 0x3F800000; break;
            case 'p': ref.kind = RefKind::gp, ref.value = 0x390000 + 4 * static_cast<uint32_t>(n); break;
            case 'c': ref.kind = RefKind::callee, ref.value = 0x180000 + 0x40 * static_cast<uint32_t>(n); break;
            case 't': ref.kind = RefKind::tail, ref.value = 0x180000 + 0x40 * static_cast<uint32_t>(n); break;
            default: ref.kind = RefKind::label, ref.value = b.address + ref.offset; break;
            }
            b.refs.push_back(ref);
        }
        return b;
    }
    // A state in which every store changes the byte it writes: RAM and the stack 0xA5, every register's bytes small
    // (none 0xA5), then the routine's arguments and data.
    Setup poisoned(std::function<void(const Call &)> more)
    {
        return [more](const Call &call) {
            std::memset(call.ram + kFillLo, 0xA5, kFillHi - kFillLo);
            std::memset(call.ram + 0x1EFF000, 0xA5, 0x2000);
            for (int i = 1; i < 32; ++i)
                call.ctx->r[i].ud[0] = call.ctx->r[i].ud[1] = 0x0101010101010101ull * static_cast<uint64_t>(i);
            for (int i = 0; i < 32; ++i)
                call.ctx->fu[i] = 0x3F800000u + (static_cast<uint32_t>(i) << 16);
            call.ctx->r[29].ud[0] = 0x1F00000;
            call.ctx->r[31].ud[0] = 0x123450;
            more(call);
        };
    }
    void args(const Call &call, std::initializer_list<uint32_t> a)
    {
        int i = 0;
        for (uint32_t v : a)
            call.ctx->r[(i < 4 ? 4 : 8) + (i & 3)].ud[0] = v, ++i;
    }

    void matrixTransforms()
    {
        const SharedRoutine *apply = routineNamed("sceVu0ApplyMatrix");
        check(apply != nullptr, "sceVu0ApplyMatrix registered");
        if (!apply)
            return;
        alignas(16) uint8_t ram[256]{};
        R5900Context ctx{};
        Call call;
        call.ram = ram;
        call.ctx = &ctx;
        call.rt = nullptr;
        args(call, {0x10, 0x40, 0x80});
        const auto compare = [&](const Mat4 &m, const Vec4 &p)
        {
            std::memcpy(ram + 0x40, &m, sizeof(m));
            std::memcpy(ram + 0x80, &p, sizeof(p));
            apply->body(call);
            Vec4 expected;
            for (int i = 0; i < 4; ++i)
            {
                float acc = ps2::vu::mul(m.row[0][i], p.x);
                for (int j = 1; j < 4; ++j)
                    acc = ps2::vu::madd(acc, m.row[j][i], p[j]);
                expected[i] = acc;
            }
            return std::memcmp(ram + 0x10, &expected, sizeof(expected)) == 0;
        };
        Mat4 edge{};
        edge.row[0] = {1, -0.0f, ps2::value(0x7f800001), ps2::value(0x00ffffff)};
        edge.row[1] = {-1, -0.0f, 0, 0};
        check(compare(edge, {1, 1, 0, 0}), "VU0 matrix cancellation and exponent 255");
        edge.row[0].z = ps2::value(1);
        check(compare(edge, {0.5f, 0, 0, 0}), "VU0 matrix product underflow");
        std::mt19937 rng(0x121588);
        for (int n = 0; n < 10000; ++n)
        {
            const auto number = [&]() {
                return n % 2 ? ps2::value(rng()) : static_cast<float>(static_cast<int>(rng() % 2001) - 1000) / 37.0f;
            };
            const auto vec = [&]() { return Vec4{number(), number(), number(), number()}; };
            if (!compare(Mat4{{vec(), vec(), vec(), vec()}}, vec()))
            {
                check(false, "sceVu0ApplyMatrix differs from scalar VU0 arithmetic");
                return;
            }
        }
    }

    void bytes(const Call &call, uint32_t at, uint32_t n)
    {
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint8_t v = static_cast<uint8_t>(i * 7 + 1);
            call.ram[at + i] = v == 0xA5 ? 0x5A : v;
        }
    }
    void floats(const Call &call, uint32_t at, uint32_t n, float first)
    {
        for (uint32_t i = 0; i < n; ++i)
        {
            const float f = first + static_cast<float>(i);
            std::memcpy(call.ram + at + 4 * i, &f, 4);
        }
    }

    // Samples whose every store changes a byte: the reported ranges must be exactly the bytes that changed.
    // The unaligned loads and stores (lwl/lwr/ldl/ldr, swl/swr/sdl/sdr) reach a native block where the port moved one
    // (g_nativeAt), as every other access does: the same results as the engine's own on flat RAM, the guest bytes
    // left alone. They used to merge in flat RAM only, so a port that took its pages away (TMB's native blocks)
    // faulted on every std::map insert's unaligned pair store.
    uint8_t g_unalignedHome[16];
    uint8_t *unalignedAt(uint32_t address, uint32_t size)
    {
        return address >= 0x400000u && address + size <= 0x400010u ? g_unalignedHome + (address - 0x400000u) : nullptr;
    }
    void unalignedNative()
    {
        std::vector<uint8_t> moved(bozo::kRamSize + bozo::kScratchpadSize + 64), flat(moved.size());
        R5900Context ctx{};
        const NativeAt before = g_nativeAt;
        g_nativeAt = unalignedAt;
        int wrong = 0;
        for (uint32_t k = 0; k < 8; ++k)
            for (int op = 0; op < 8; ++op)
            {
                for (uint32_t i = 0; i < 16; ++i)
                    g_unalignedHome[i] = flat[0x400000 + i] = static_cast<uint8_t>(0x11 * (i + 1) + k);
                std::memset(moved.data() + 0x400000, 0xEE, 16);
                const uint32_t a = 0x400000u + k;
                const uint64_t old = 0x0123456789ABCDEFull, value = 0xF0E1D2C3B4A59687ull;
                Call c;
                c.ram = moved.data(), c.ctx = &ctx, c.rt = nullptr;
                uint64_t got = 0, want = 0;
                switch (op)
                {
                case 0: got = c.lwl(a, old), want = bozo::lwl(flat.data(), &ctx, nullptr, a, old); break;
                case 1: got = c.lwr(a, old), want = bozo::lwr(flat.data(), &ctx, nullptr, a, old); break;
                case 2: got = c.ldl(a, old), want = bozo::ldl(flat.data(), &ctx, nullptr, a, old); break;
                case 3: got = c.ldr(a, old), want = bozo::ldr(flat.data(), &ctx, nullptr, a, old); break;
                case 4: c.swl(a, value), bozo::swl(flat.data(), &ctx, nullptr, a, value); break;
                case 5: c.swr(a, value), bozo::swr(flat.data(), &ctx, nullptr, a, value); break;
                case 6: c.sdl(a, value), bozo::sdl(flat.data(), &ctx, nullptr, a, value); break;
                case 7: c.sdr(a, value), bozo::sdr(flat.data(), &ctx, nullptr, a, value); break;
                }
                bool ok = got == want && std::memcmp(g_unalignedHome, flat.data() + 0x400000, 16) == 0;
                for (uint32_t i = 0; i < 16; ++i)
                    ok = ok && moved[0x400000 + i] == 0xEE;
                wrong += !ok;
            }
        g_nativeAt = before;
        char line[128];
        std::snprintf(line, sizeof line, "unaligned accesses on a native block: %d of 64 differ", wrong);
        check(wrong == 0, line);
    }

    void writesExact()
    {
        struct Sample
        {
            const char *routine, *what;
            std::function<void(const Call &)> state;
            // 0: every store changes its bytes, so the reported bytes are exactly the changed ones. Else the reported
            // byte count (a float nudged keeps its sign and exponent bytes: those are stored unchanged).
            size_t reported = 0;
        };
        const std::vector<Sample> samples = {
            {"memmove", "memmove, apart", [](const Call &c) { bytes(c, 0x200000, 77), args(c, {0x300003, 0x200000, 77}); }},
            {"memmove", "memmove, overlapping upward", [](const Call &c) { bytes(c, 0x200000, 96), args(c, {0x200010, 0x200000, 80}); }},
            {"memmove", "memmove, overlapping downward", [](const Call &c) { bytes(c, 0x200000, 96), args(c, {0x1FFFF5, 0x200000, 64}); }},
            {"memclr", "memclr", [](const Call &c) { args(c, {0x300001, 33}); }},
            {"_sprintf_r", "_sprintf_r (its FILE on the stack, the string's end)",
             [](const Call &c) { args(c, {0x200000, 0x300000, 0x200100, 0x11, 0x22, 0x33, 0x44, 0x55}); }},
            {"sceVu0CopyMatrix", "sceVu0CopyMatrix", [](const Call &c) { floats(c, 0x200000, 16, 1.0f), args(c, {0x300000, 0x200000}); }},
            {"MulMatrix__FPA4_fPA4_fPA4_f", "MulMatrix",
             [](const Call &c) { floats(c, 0x200000, 32, 1.0f), args(c, {0x300000, 0x200000, 0x200040}); }},
            {"sceVu0InversMatrix", "sceVu0InversMatrix", [](const Call &c) { floats(c, 0x200000, 16, 2.0f), args(c, {0x300000, 0x200000}); }},
            {"sceVu0CopyVectorXYZ", "sceVu0CopyVectorXYZ", [](const Call &c) { floats(c, 0x200000, 3, 3.0f), args(c, {0x300004, 0x200000}); }},
            {"StretchBind2__FPfPfPf", "StretchBind2",
             [](const Call &c) {
                 floats(c, 0x300000, 8, 1.0f);
                 const float k[4] = {0.5f, 0.25f, 0.125f, 0.0f};
                 std::memcpy(c.ram + 0x200000, k, 16);
                 args(c, {0x300000, 0x300010, 0x200000});
             },
             24}, // x, y, z of a and of b
        };
        for (const Sample &s : samples)
        {
            const SharedRoutine *r = routineNamed(s.routine);
            if (!r)
            {
                check(false, (std::string(s.routine) + ": not in the library").c_str());
                continue;
            }
            const WriteCheck w = checkWrites(*r, madeUp(*r), poisoned(s.state));
            char line[256];
            std::snprintf(line, sizeof line, "writes: %s: %zu bytes changed, %zu reported (%zu missed, %zu reported unchanged)",
                          s.what, w.changed, w.reported, w.missed, w.unchanged);
            check(w.changed > 0 && w.missed == 0 && (s.reported ? w.reported == s.reported : w.unchanged == 0), line);
            if (std::getenv("BOZO_DECOMP_LIB_VERBOSE"))
                std::printf("  %s\n", line);
        }
    }
}

namespace
{
    using Bound = std::map<const SharedRoutine *, const Binding *>;

    // Every routine's effects follow its table: under `bound` (the game it was written from), and the other game's
    // table where it binds there too (`others`), else its own with every reference moved.
    void followTables(const Bound &bound, const Bound &others, const char *game,
                      const std::map<std::string, std::string> &source)
    {
        const int states = std::getenv("BOZO_DECOMP_LIB_STATES") ? std::atoi(std::getenv("BOZO_DECOMP_LIB_STATES")) : 32;
        size_t checked = 0, refsChecked = 0, refsInSource = 0;
        for (const auto &[routine, one] : bound)
        {
            const auto started = std::chrono::steady_clock::now();
            const auto t = others.find(routine);
            const Binding two = t != others.end() ? *t->second : moved(*one);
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
            if (!unread.empty() && t != others.end())
            {
                // The other game's table gives some references the same values: those against the moved table.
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
        std::printf("%s: %zu routines (%zu references) through checkFollowsTable, %d states each: %zu references no "
                    "state reached, each read through the table in its body\n",
                    game, checked, refsChecked, states, refsInSource);
    }

    // Every routine's stores reported: over random states, under the game's table, each byte the run changed lies in
    // a range the routine reported (Port::wrote).
    void writesReported(const Bound &bound, const char *game)
    {
        const int writeStates = std::getenv("BOZO_DECOMP_LIB_WRITE_STATES") ? std::atoi(std::getenv("BOZO_DECOMP_LIB_WRITE_STATES")) : 8;
        size_t changedTotal = 0, reportedTotal = 0, unchangedTotal = 0, runs = 0;
        for (const auto &[routine, one] : bound)
            for (int s = 0; s < writeStates; ++s)
            {
                const WriteCheck w = checkWrites(*routine, *one, randomState(0x3E17E000ull + s));
                ++runs;
                changedTotal += w.changed, reportedTotal += w.reported, unchangedTotal += w.unchanged;
                if (w.missed)
                {
                    char line[200];
                    std::snprintf(line, sizeof line, "%s (state %d): %zu changed bytes not reported (the first at 0x%x)",
                                  routine->name, s, w.missed, w.firstMissed);
                    check(false, line);
                }
            }
        std::printf("%s writes: %zu runs (%zu routines, %d states each): %zu bytes changed, all reported; %zu bytes reported, "
                    "%zu of them stores of the value already there\n",
                    game, runs, bound.size(), writeStates, changedTotal, reportedTotal, unchangedTotal);
    }

    // Where each routine was written from (its comment's "From DC 0x..." or "From TMB 0x..."), from the sources.
    std::map<std::string, uint32_t> writtenFrom()
    {
        std::map<std::string, uint32_t> out;
#ifdef BOZO_DECOMP_LIB_DIR
        std::vector<const char *> files = kDcSources;
        files.insert(files.end(), kTmbSources.begin(), kTmbSources.end());
        for (const char *file : files)
        {
            std::ifstream f(std::string(BOZO_DECOMP_LIB_DIR) + "/" + file, std::ios::binary);
            const std::string text((std::istreambuf_iterator<char>(f)), {});
            const std::string mark = "SHARED_ROUTINE(";
            for (size_t at = text.find(mark), last = 0; at != std::string::npos; last = at, at = text.find(mark, at + 1))
            {
                const size_t from = text.rfind("// From ", at);
                const size_t comma = text.find(',', at);
                if (from == std::string::npos || from < last)
                    continue;
                const size_t hex = text.find("0x", from);
                if (hex != std::string::npos && hex < at)
                    out[text.substr(at + mark.size(), comma - at - mark.size())] =
                        static_cast<uint32_t>(std::strtoul(text.c_str() + hex, nullptr, 16));
            }
        }
#endif
        return out;
    }

    // The routines written from TMB (step 3): each binds in TMB's ELF at the function it was written from (with the
    // kinds of references its body was written for: the binder binds no other), its effects follow its table, its
    // stores are reported.
    int tmbOnly(const char *path)
    {
        Elf tmb;
        if (!loadElf(path, tmb))
        {
            std::fprintf(stderr, "cannot read %s\n", path);
            return 2;
        }
        const std::map<std::string, std::string> source = bodies();
        const std::map<std::string, uint32_t> from = writtenFrom();
        std::vector<std::string> notes;
        BindOptions o;
        o.notes = &notes;
        const std::vector<Binding> inTmb = bindShared(tmb.image, candidates(tmb), o);
        for (const std::string &n : notes)
            std::printf("TMB note: %s\n", n.c_str());
        Bound tmbBinding, all;
        std::set<std::pair<const SharedRoutine *, uint32_t>> at;
        for (const Binding &b : inTmb)
        {
            at.insert({b.routine, b.address});
            const auto o2 = g_origin.find(b.routine->name);
            if (o2 != g_origin.end() && o2->second == "TMB")
                tmbBinding.emplace(b.routine, &b);
        }
        size_t written = 0;
        for (const SharedRoutine *r = sharedRoutines(); r; r = r->next)
        {
            const auto o2 = g_origin.find(r->name);
            if (o2 == g_origin.end() || o2->second != "TMB")
                continue;
            ++written;
            char line[200];
            const auto f = from.find(r->name);
            if (f == from.end())
                std::snprintf(line, sizeof line, "%s: no \"From TMB 0x...\" in its comment", r->name), check(false, line);
            else if (!at.count({r, f->second}))
                std::snprintf(line, sizeof line, "%s does not bind at TMB 0x%x, the function it was written from", r->name,
                              f->second),
                    check(false, line);
        }
        std::printf("TMB: %zu bindings in all; %zu of the %zu routines written from TMB bind (%zu bindings of them)\n",
                    inTmb.size(), tmbBinding.size(), written,
                    static_cast<size_t>(std::count_if(inTmb.begin(), inTmb.end(), [](const Binding &b) {
                        const auto o2 = g_origin.find(b.routine->name);
                        return o2 != g_origin.end() && o2->second == "TMB";
                    })));
        check(inTmb.size() == kTmbBindings, "TMB's bindings: not the expected count");
        g_nativeAt = wildAt;
        followTables(tmbBinding, Bound{}, "TMB", source);
        writesReported(tmbBinding, "TMB");
        if (failures)
            std::printf("%d failures\n", failures);
        return failures ? 1 : 0;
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
    sourcesUseCall();
    matrixTransforms();
    writesExact();
    unalignedNative();
    if (argc < 2)
        return failures ? 1 : 0;
    if (std::strcmp(argv[1], "--tmb") == 0)
        return argc > 2 ? tmbOnly(argv[2]) : 2;

    // Every routine written from DC binds in DC's ELF, with the reference kinds its body was written for.
    bodies();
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
        if (!dcBinding.count(r) && g_origin[r->name] != "TMB")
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

    // Every routine's effects follow its table, and its stores are reported.
    g_nativeAt = wildAt;
    followTables(dcBinding, tmbBinding, "DC", bodies());
    writesReported(dcBinding, "DC");
    if (failures)
        std::printf("%d failures\n", failures);
    return failures ? 1 : 0;
}

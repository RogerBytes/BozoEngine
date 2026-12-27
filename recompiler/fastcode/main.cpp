// bozo-fastcode: the C++ bozo-recomp generated, to an object file, without the C++ compiler going through it.
//
//   bozo-fastcode --compiler <g++> --out <dir> [-I<dir>] [-D<def>] [--busy <file>] <files...> | --list <file>
//
// Each kind of statement is compiled once (pieces.cpp); a function is its statements' pieces one after the other with
// their operands filled in. Writes <dir>/code.o, <dir>/pieces_a0.o and pieces_a1.o (the engine's inline functions the
// pieces call) and <dir>/rest.cpp: what is not a recompiled function, the functions listed as busy (the compiler's code runs
// faster) and any with a statement no piece can be made of, for the compiler. docs/fast-code.md.
#include "layout.h"
#include "object.h"
#include "pieces.h"
#include "translate.h"

#include "bozo/recomp.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>

using namespace bozo::fastcode;
using std::string;

namespace
{
    uint64_t digest(uint64_t h, std::string_view s)
    {
        for (const char c : s)
            h = (h ^ static_cast<uint8_t>(c)) * 0x100000001B3ull;
        return h;
    }

    // The functions' code, piece after piece.
    class Layout
    {
    public:
        Layout(const Unit &unit, const PieceSet &set, uint32_t enter, uint32_t failed)
            : u_(unit), set_(set), enter_(enter), failed_(failed), symbolOf_(set.symbols.size(), -1), calleeOf_(unit.callees.size(), -1)
        {
            out.constants = set.constants;
        }

        bool possible(const Function &f) const
        {
            if (f.entries.empty())
                return false;
            const auto known = [&](const Op &op) { return (op.kind != OpKind::Piece && op.kind != OpKind::Branch) || set_.pieces[op.shape].usable; };
            return std::all_of(f.ops.begin(), f.ops.end(), known) && std::all_of(f.locals.begin(), f.locals.end(), known);
        }

        void function(const Function &f)
        {
            places_.assign(f.labels, kNowhere);
            open(f.entries[0].symbol);
            enterAt(f.entries[0].address);
            run(f, f.locals);
            run(f, f.ops);
            epilogue();
            close();
            const std::vector<uint32_t> labels = places_;
            for (size_t k = 1; k < f.entries.size(); ++k)
            {
                open(f.entries[k].symbol);
                enterAt(f.entries[k].address);
                run(f, f.locals);
                byte({0xE9});
                patch(rel32(), labels[f.entries[k].label]);
                close();
            }
            resume(f, labels);
        }

        CodeObject out;
        uint64_t statements = 0;

    private:
        static constexpr uint32_t kNowhere = 0xFFFFFFFFu;

        uint32_t here() const { return static_cast<uint32_t>(out.text.size()); }
        void byte(std::initializer_list<uint8_t> l) { out.text.append(reinterpret_cast<const char *>(l.begin()), l.size()); }
        void word(uint32_t v) { out.text.append(reinterpret_cast<const char *>(&v), 4); }
        uint32_t rel32()
        {
            word(0);
            return here() - 4;
        }
        void patch(uint32_t at, uint32_t to)
        {
            const uint32_t d = to - at - 4;
            std::memcpy(&out.text[at], &d, 4);
        }
        void jumpTo(uint32_t at, uint32_t label) // the 4 bytes at `at` reach the label, or the epilogue
        {
            if (label != kReturn && places_[label] != kNowhere)
                patch(at, places_[label]);
            else
                later_.emplace_back(at, label);
        }
        int32_t symbol(const string &name, int32_t &known)
        {
            if (known < 0)
            {
                known = static_cast<int32_t>(out.symbols.size());
                out.symbols.push_back({name, -1});
            }
            return known;
        }

        void open(const string &name)
        {
            while (out.text.size() % 16)
                byte({0xCC});
            begin_ = here();
            define(name);
            out.text.append(reinterpret_cast<const char *>(kPrologue), sizeof(kPrologue));
        }
        void define(const string &name)
        {
            if (calleeIndex_.empty())
                for (size_t k = 0; k < u_.callees.size(); ++k)
                    calleeIndex_.emplace(u_.callees[k], k);
            int32_t own = -1;
            const auto it = calleeIndex_.find(name);
            out.symbols[static_cast<size_t>(symbol(name, it == calleeIndex_.end() ? own : calleeOf_[it->second]))].offset = begin_;
        }
        void epilogue() { out.text.append(reinterpret_cast<const char *>(kEpilogue), sizeof(kEpilogue)); }
        void close()
        {
            bool needed = false;
            for (const auto &[at, label] : later_)
                needed |= label == kReturn;
            const uint32_t end = here();
            if (needed)
                epilogue();
            for (const auto &[at, label] : later_)
                patch(at, label == kReturn ? end : places_[label]);
            later_.clear();
            out.functions.push_back({begin_, here()});
        }

        void enterAt(uint32_t address)
        {
            values_.assign(1, address);
            piece(set_.pieces[enter_], -1, 0, false);
        }

        void run(const Function &f, const std::vector<Op> &ops)
        {
            for (size_t k = 0; k < ops.size(); ++k)
            {
                const Op &op = ops[k];
                switch (op.kind)
                {
                case OpKind::Label:
                    places_[op.target] = here();
                    break;
                case OpKind::Goto:
                    if (k + 1 < ops.size() && ops[k + 1].kind == OpKind::Label && ops[k + 1].target == op.target)
                        break;
                    byte({0xE9});
                    jumpTo(rel32(), op.target);
                    break;
                case OpKind::Return:
                    epilogue();
                    break;
                case OpKind::Switch:
                    choose(f, op);
                    break;
                case OpKind::Piece:
                case OpKind::Branch:
                {
                    const Piece &p = set_.pieces[op.shape];
                    values_.assign(u_.values.begin() + op.firstValue, u_.values.begin() + op.firstValue + op.values);
                    ++statements;
                    // `if (c) { ... }`: Branch yes, Goto no, Label yes
                    if (op.kind == OpKind::Branch && k + 2 < ops.size() && ops[k + 1].kind == OpKind::Goto && ops[k + 2].kind == OpKind::Label &&
                        ops[k + 2].target == op.target)
                    {
                        piece(p, op.callee, ops[k + 1].target, true);
                        ++k;
                    }
                    else
                        piece(p, op.callee, op.target, false);
                    break;
                }
                }
            }
        }

        // `other`: where its jumps to taken go, the rest going on after it; `opposite`: taken goes on and the rest to `other`.
        void piece(const Piece &p, int32_t callee, uint32_t other, bool opposite)
        {
            const Piece::Link away = opposite ? Piece::Link::Next : Piece::Link::Taken;
            const uint32_t base = here();
            size_t size = p.code.size();
            const Piece::Reference *end = nullptr, *test = nullptr; // a last `jmp`, and a `jcc` just before it
            for (const Piece::Reference &r : p.references)
                if (r.link <= Piece::Link::Taken && r.offset + 4 == size && static_cast<uint8_t>(p.code[size - 5]) == 0xE9)
                    end = &r;
            if (end)
                for (const Piece::Reference &r : p.references)
                    if (r.link <= Piece::Link::Taken && r.link != end->link && r.offset + 9 == size && static_cast<uint8_t>(p.code[size - 11]) == 0x0F &&
                        (static_cast<uint8_t>(p.code[size - 10]) & 0xF0) == 0x80)
                        test = &r;
            bool flip = false;
            if (end && end->link != away)
                size -= 5; // goes on
            else if (end && test) // jcc on; jmp away: the opposite jcc away
                size -= 5, flip = true;
            out.text.append(p.code, 0, size);
            for (const Piece::Hole &h : p.holes)
            {
                const int64_t v = values_[h.operand] * h.scale + h.bias;
                std::memcpy(&out.text[base + h.offset], &v, h.size);
            }
            if (flip)
                out.text[base + size - 5] ^= 1;
            for (const Piece::Reference &r : p.references)
            {
                const uint32_t at = base + r.offset;
                if (at >= here())
                    continue;
                switch (r.link)
                {
                case Piece::Link::Next:
                case Piece::Link::Taken:
                    if ((r.link == away) != (flip && &r == test))
                        jumpTo(at, other);
                    else
                        patch(at, base + static_cast<uint32_t>(size));
                    break;
                case Piece::Link::Callee:
                    out.fixups.push_back({at, symbol(u_.callees[size_t(callee)], calleeOf_[size_t(callee)]), 0});
                    break;
                case Piece::Link::Constant:
                    out.fixups.push_back({at, -1, r.addend});
                    break;
                case Piece::Link::Symbol:
                    out.fixups.push_back({at, symbol(set_.symbols[r.symbol], symbolOf_[r.symbol]), r.addend});
                    break;
                }
            }
            if (!kWindows)
                return;
            for (const Piece::Reference &r : p.references) // COFF keeps the addend in the bytes
                if (r.link >= Piece::Link::Callee && base + r.offset < here())
                    std::memcpy(&out.text[base + r.offset], &r.addend, 4);
        }

        void choose(const Function &f, const Op &op)
        {
            byte({0x8B, 0x45, 0xF8}); // mov eax, [rbp - 8]: the local `target`
            const auto half = [&](auto &self, uint32_t a, uint32_t z) -> void {
                if (z - a <= 3)
                {
                    for (; a < z; ++a)
                    {
                        byte({0x3D});
                        word(f.cases[a].value);
                        byte({0x0F, 0x84});
                        jumpTo(rel32(), f.cases[a].label);
                    }
                    byte({0xE9});
                    ends_.push_back(rel32());
                    return;
                }
                const uint32_t m = (a + z) / 2;
                byte({0x3D});
                word(f.cases[m].value);
                byte({0x0F, 0x82});
                const uint32_t below = rel32();
                self(self, m, z);
                patch(below, here());
                self(self, a, m);
            };
            half(half, op.target, op.target + op.count);
            for (const uint32_t at : ends_)
                patch(at, here());
            ends_.clear();
        }

        // The dispatcher's way in at ctx->pc: a table of the function's labels, looked up by bozo_piece_find.
        void resume(const Function &f, const std::vector<uint32_t> &labels)
        {
            open(f.resumeSymbol);
            run(f, f.locals);
            const uint32_t pc = offsetof(R5900Context, pc);
            if (kWindows)
                byte({0x8B, 0x8B}); // mov ecx, [rbx + pc]
            else
                byte({0x8B, 0xBB}); // mov edi, [rbx + pc]
            word(pc);
            if (kWindows)
                byte({0x48, 0x8D, 0x15}); // lea rdx, [table]
            else
                byte({0x48, 0x8D, 0x35}); // lea rsi, [table]
            const uint32_t table = rel32();
            if (kWindows)
                byte({0x41, 0xB8}); // mov r8d, count
            else
                byte({0xBA}); // mov edx, count
            word(static_cast<uint32_t>(f.resume.size()));
            byte({0x48, 0x83, 0xEC, 0x28, 0xE8}); // sub rsp, 28h; call
            out.fixups.push_back({rel32(), symbol("bozo_piece_find", find_), 0});
            byte({0x48, 0x83, 0xC4, 0x28, 0x48, 0x85, 0xC0, 0x74, 0x02, 0xFF, 0xE0}); // add; test rax, rax; jz +2; jmp rax
            values_.clear();
            piece(set_.pieces[failed_], -1, 0, false);
            epilogue();
            close();
            while (out.text.size() % 4)
                byte({0xCC});
            const uint32_t at = here();
            patch(table, at);
            for (const auto &[address, label] : f.resume)
            {
                word(address);
                word(labels[label] - at);
            }
        }

        const Unit &u_;
        const PieceSet &set_;
        const uint32_t enter_, failed_;
        std::vector<int32_t> symbolOf_, calleeOf_;
        std::unordered_map<string, size_t> calleeIndex_;
        int32_t find_ = -1;
        uint32_t begin_ = 0;
        std::vector<uint32_t> places_, ends_;
        std::vector<std::pair<uint32_t, uint32_t>> later_;
        std::vector<int64_t> values_;
    };

    constexpr const char *kRest = R"(// Generated by bozo-fastcode: what is not translated piece by piece. Do not edit.
#include "bozo/recomp.h"
#include <cstddef>
extern "C" {
struct BozoPieceEntry { uint32_t pc; int32_t offset; };
inline __attribute__((used)) const char *bozo_piece_find(uint32_t pc, const BozoPieceEntry *table, uint32_t count)
{
    uint32_t a = 0, z = count;
    while (a < z)
    {
        const uint32_t m = (a + z) / 2;
        if (table[m].pc == pc)
            return reinterpret_cast<const char *>(table) + table[m].offset;
        if (table[m].pc < pc)
            a = m + 1;
        else
            z = m;
    }
    return nullptr;
}
// Only the compiled samples of the pieces name these.
inline __attribute__((used)) void bozo_piece_next() {}
inline __attribute__((used)) void bozo_piece_taken() {}
inline __attribute__((used)) void bozo_piece_callee(uint8_t *, R5900Context *, Runtime *) {}
}
)";

    int run(int argc, char **argv)
    {
        const auto t0 = std::chrono::steady_clock::now();
        CompilerOptions options;
        std::vector<string> files, dirs;
        std::set<uint32_t> busy;
        std::set<string> busyNames;
        for (int k = 1; k < argc; ++k)
        {
            const string a = argv[k];
            const auto next = [&] {
                if (++k >= argc)
                    throw std::runtime_error(a + " needs a value");
                return string(argv[k]);
            };
            if (a == "--compiler")
                options.compiler = next();
            else if (a == "--out")
                options.directory = next();
            else if (a == "--list") // a file naming the files, one per line
            {
                std::ifstream in(next());
                for (string line; std::getline(in, line);)
                    if (!line.empty())
                        files.push_back(line);
            }
            else if (a == "--busy") // functions for the compiler, one per line: their addresses or names, # comments
            {
                const string path = next();
                std::ifstream in(path);
                if (!in)
                    throw std::runtime_error("cannot open " + path);
                for (string line; std::getline(in, line);)
                    if (const size_t p = line.find_first_not_of(" \t\r"); p != line.npos && line[p] != '#')
                    {
                        const string word = line.substr(p, line.find_first_of(" \t\r#", p) - p);
                        if (word[0] >= '0' && word[0] <= '9')
                            busy.insert(static_cast<uint32_t>(std::stoul(word, nullptr, 0)));
                        else
                            busyNames.insert(mangled(word, ""));
                    }
            }
            else if (a.starts_with("-I"))
                dirs.push_back(a.substr(2)), options.flags.push_back(a);
            else if (a.starts_with("-D"))
                options.flags.push_back(a);
            else if (a.starts_with("-"))
                throw std::runtime_error("unknown option " + a);
            else
                files.push_back(a);
        }
        if (files.empty() || options.compiler.empty() || options.directory.empty())
        {
            std::fprintf(stderr, "usage: bozo-fastcode --compiler <g++> --out <dir> [-I<dir>] [-D<def>] [--busy <file>] <files...> | --list <file>\n");
            return 2;
        }

        Unit unit;
        for (const string &f : files)
            unit.read(f, dirs);
        const uint32_t enter = unit.shape("ctx->pc = Ka;"), failed = unit.shape("bozo_resume_failed(rdram, ctx, rt, ctx->pc);");
        const double read = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        // A piece depends on the engine's headers: their digest is in the pieces' stamp.
        uint64_t h = 0xCBF29CE484222325ull;
        for (const string &d : dirs)
            if (std::filesystem::exists(d + "/bozo/recomp.h"))
            {
                std::vector<string> headers;
                for (const auto &e : std::filesystem::directory_iterator(d + "/bozo"))
                    if (e.path().extension() == ".h")
                        headers.push_back(e.path().generic_string());
                std::sort(headers.begin(), headers.end());
                for (const string &p : headers)
                {
                    std::ifstream in(p, std::ios::binary);
                    h = digest(h, string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
                }
            }
        options.headers = std::format("{:x}", h);
        const PieceSet set = compilePieces(unit.shapes, options);
        for (const uint32_t needed : {enter, failed})
            if (!set.pieces[needed].usable)
                throw std::runtime_error("no piece for " + unit.shapes[needed] + "\n" + set.refusals);

        Layout layout(unit, set, enter, failed);
        string rest = kRest;
        size_t copied = 0, left = 0;
        for (size_t k = 0; k < unit.functions.size(); ++k)
        {
            Function &f = unit.functions[k];
            if (layout.possible(f) && !busy.count(f.address) && !busyNames.count(f.entries[0].symbol))
            {
                layout.function(f);
                f = {}; // done with it
                continue;
            }
            ++left;
            rest.append(unit.rest, copied, f.place - copied);
            copied = f.place;
            // Images loaded at the same address have bodies of the same name.
            string source = unit.source(f);
            for (size_t p = 0; (p = source.find("body_0x", p)) != source.npos; p += 7)
                source.replace(p, 5, std::format("body_{}_", k));
            rest += source;
        }
        rest.append(unit.rest, copied);
        std::ofstream(options.directory + "/refused.txt", std::ios::binary) << set.refusals;
        std::ofstream(options.directory + "/rest.cpp", std::ios::binary) << rest;
        writeObject(options.directory + "/code.o", layout.out);
        std::printf("fast code: %zu functions (%zu through the compiler), %llu statements from %zu shapes, %.1f MB, %.1f s (reading %.1f, pieces %.1f%s)\n",
                    unit.functions.size(), left, static_cast<unsigned long long>(layout.statements), unit.shapes.size(), double(layout.out.text.size()) / 1e6,
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), read, set.compileSeconds, set.reused ? ", kept" : "");
        const auto refusals = std::count(set.refusals.begin(), set.refusals.end(), '\n');
        if (refusals)
            std::printf("fast code: %d shapes without a piece: %s/refused.txt\n", static_cast<int>(refusals), options.directory.c_str());
        return 0;
    }
}

int main(int argc, char **argv)
{
    try
    {
        return run(argc, argv);
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "bozo-fastcode: %s\n", e.what());
        return 1;
    }
}

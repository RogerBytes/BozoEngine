#include "translate.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <unordered_set>

namespace bozo::fastcode
{
    using std::string;
    using std::string_view;

    namespace
    {
        bool digit(char c) { return c >= '0' && c <= '9'; }
        bool ident(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }
        [[noreturn]] void fail(const string &what) { throw std::runtime_error(what); }

        size_t closing(string_view s, size_t at)
        {
            const char open = s[at], close = open == '(' ? ')' : '}';
            int depth = 0;
            for (; at < s.size(); ++at)
                if (s[at] == open)
                    ++depth;
                else if (s[at] == close && --depth == 0)
                    return at;
            fail("unbalanced brackets");
        }

        bool isControl(string_view s)
        {
            for (const char *w : {"goto ", "return;", "const bool c = ", "const uint32_t target = ", "switch ("})
                if (s.find(w) != s.npos)
                    return true;
            return false;
        }
    }

    string mangled(const string &name, const string &scope)
    {
        if (name.starts_with("__builtin_")) // GCC keeps these names as they are
            return name;
        const string part = std::to_string(name.size()) + name;
        return (scope.empty() ? "_Z" + part : "_ZN" + std::to_string(scope.size()) + scope + part + "E") + "PhP12R5900ContextP7Runtime";
    }

    uint32_t Unit::shape(const string &text)
    {
        const auto [it, added] = shapeIndex_.try_emplace(text, static_cast<uint32_t>(shapes.size()));
        if (added)
            shapes.push_back(text);
        return it->second;
    }

    string Unit::source(const Function &f) const
    {
        std::ifstream in(files_[f.file], std::ios::binary);
        string s(f.end - f.begin, '\0');
        in.seekg(static_cast<std::streamoff>(f.begin));
        in.read(s.data(), static_cast<std::streamsize>(s.size()));
        return s;
    }

    // One function's body into operations.
    class Reader
    {
    public:
        Reader(Unit &unit, Function &f, const string &scope) : u_(unit), f_(f), scope_(scope), out_(&f.ops) {}

        void into(std::vector<Op> &ops) { out_ = &ops; }
        uint32_t named(const string &name)
        {
            const auto [it, added] = names_.try_emplace(name, f_.labels);
            if (added)
                ++f_.labels;
            return it->second;
        }
        void label(uint32_t l)
        {
            add(OpKind::Label, l);
            placed_.insert(l);
        }
        void finish()
        {
            for (Op &op : f_.ops)
                if ((op.kind == OpKind::Branch && op.target != kReturn) || op.kind == OpKind::Goto)
                    check(op.target);
            for (const Case &c : f_.cases)
                check(c.label);
        }
        void check(uint32_t l) const
        {
            if (!placed_.count(l))
                fail("a jump to a label that is not there");
        }

        void statements(string_view s)
        {
            size_t p = 0;
            const auto at = [&](string_view w) { return s.substr(p, w.size()) == w; };
            for (;;)
            {
                p = space(s, p);
                if (p >= s.size())
                    return;
                if (s[p] == '{')
                {
                    const size_t z = closing(s, p);
                    const string_view block = s.substr(p, z + 1 - p);
                    if (isControl(block))
                        statements(block.substr(1, block.size() - 2));
                    else
                        piece(block);
                    p = z + 1;
                }
                else if (at("if ("))
                {
                    const size_t z = closing(s, p + 3);
                    const string condition(s.substr(p + 4, z - p - 4));
                    const size_t b = space(s, z + 1);
                    size_t from = b, to, end;
                    if (s[b] == '{')
                        to = closing(s, b), from = b + 1, end = to + 1;
                    else if (s.substr(b, 8) == "switch (")
                        to = end = closing(s, s.find('{', b)) + 1;
                    else
                        to = end = s.find(';', b) + 1;
                    if (isControl(s.substr(from, to - from)))
                        conditional(condition, s.substr(from, to - from));
                    else
                        piece(s.substr(p, end - p));
                    p = end;
                }
                else if (at("switch (target)"))
                {
                    const size_t o = s.find('{', p), z = closing(s, o);
                    cases(s.substr(o + 1, z - o - 1));
                    p = z + 1;
                }
                else if (at("goto "))
                {
                    p += 5;
                    add(OpKind::Goto, named(word(s, p)));
                }
                else if (at("return;"))
                {
                    add(OpKind::Return);
                    p += 7;
                }
                else if (at("L_") && s.find(':', p) < s.find_first_of(" ;(=", p))
                {
                    label(named(word(s, p)));
                    ++p;
                }
                else
                    p = plain(s, p);
            }
        }

        void piece(string_view s) { operation(OpKind::Piece, s, 0); }

    private:
        static size_t space(string_view s, size_t p)
        {
            for (;;)
            {
                while (p < s.size() && (std::isspace(static_cast<unsigned char>(s[p])) || s[p] == ';'))
                    ++p;
                if (s.substr(p, 2) != "/*")
                    return p;
                p = s.find("*/", p);
                p = p == s.npos ? s.size() : p + 2;
            }
        }
        static string word(string_view s, size_t &p)
        {
            const size_t a = p;
            while (p < s.size() && ident(s[p]))
                ++p;
            return string(s.substr(a, p - a));
        }
        void add(OpKind kind, uint32_t target = 0)
        {
            Op op;
            op.kind = kind;
            op.target = target;
            out_->push_back(op);
        }

        // A statement up to its ';'. The locals are fields of the frame (stencils.cpp): a declaration assigns one.
        size_t plain(string_view s, size_t p)
        {
            size_t q = p;
            for (int depth = 0; q < s.size() && !(s[q] == ';' && depth == 0); ++q)
                depth += (s[q] == '(') - (s[q] == ')');
            if (q == s.size())
                fail("a statement without an end");
            const string_view st = s.substr(p, q + 1 - p);
            constexpr string_view test = "const bool c = ";
            if (st.starts_with(test))
            {
                const string_view condition = st.substr(test.size(), st.size() - test.size() - 1);
                const size_t n = space(s, q + 1);
                if (s.substr(n, 6) == "if (c)") // nothing between the test and its use: one branch
                {
                    const size_t b = space(s, n + 6);
                    const size_t z = closing(s, b);
                    conditional(string(condition), s.substr(b + 1, z - b - 1));
                    return z + 1;
                }
                piece("frame.c = " + string(condition) + ";");
                return q + 1;
            }
            for (const string_view decl : {"const uint32_t target = ", "const uint32_t entryRa = ", "bool recursed = ", "uint32_t innerDepth = "})
                if (st.starts_with(decl))
                {
                    piece(st.substr(decl.rfind(' ', decl.size() - 4) + 1));
                    return q + 1;
                }
            piece(st);
            return q + 1;
        }

        void conditional(const string &condition, string_view body)
        {
            const string c = "if (" + (condition == "c" ? string("frame.c") : condition) + ")";
            size_t p = space(body, 0);
            if (body.substr(p, 5) == "goto ") // nothing after it runs
            {
                p += 5;
                operation(OpKind::Branch, c, named(word(body, p)));
                return;
            }
            if (body.substr(p, 7) == "return;")
            {
                operation(OpKind::Branch, c, kReturn);
                return;
            }
            const uint32_t yes = f_.labels++, no = f_.labels++;
            operation(OpKind::Branch, c, yes);
            add(OpKind::Goto, no);
            label(yes);
            statements(body);
            label(no);
        }

        void cases(string_view s)
        {
            struct Body
            {
                uint32_t value;
                string_view text;
            };
            std::vector<Body> found;
            size_t p = 0;
            while ((p = space(s, p)) < s.size() && s.substr(p, 5) == "case ")
            {
                const size_t colon = s.find(':', p);
                size_t end = std::min(s.find("case 0x", colon), s.find("default:", colon));
                end = std::min(end, s.size());
                found.push_back({static_cast<uint32_t>(std::stoull(string(s.substr(p + 5, colon - p - 5)), nullptr, 0)), s.substr(colon + 1, end - colon - 1)});
                p = end;
            }
            if (p < s.size() && s.substr(p, 15) != "default: break;")
                fail("a switch this does not know");
            std::vector<Case> list;
            std::vector<std::pair<uint32_t, string_view>> bodies;
            for (const Body &b : found)
            {
                size_t q = space(b.text, 0);
                if (b.text.substr(q, 5) == "goto ")
                {
                    q += 5;
                    list.push_back({b.value, named(word(b.text, q))});
                }
                else
                {
                    bodies.emplace_back(f_.labels++, b.text);
                    list.push_back({b.value, bodies.back().first});
                }
            }
            std::sort(list.begin(), list.end(), [](const Case &a, const Case &b) { return a.value < b.value; });
            Op op;
            op.kind = OpKind::Switch;
            op.target = static_cast<uint32_t>(f_.cases.size());
            op.count = static_cast<uint32_t>(list.size());
            f_.cases.insert(f_.cases.end(), list.begin(), list.end());
            out_->push_back(op);
            if (bodies.empty())
                return;
            const uint32_t end = f_.labels++;
            add(OpKind::Goto, end);
            for (const auto &[l, text] : bodies) // each leaves by a goto or a return
            {
                label(l);
                statements(text);
            }
            label(end);
        }

        // The statement's shape and operands.
        void operation(OpKind kind, string_view s, uint32_t target)
        {
            Op op;
            op.kind = kind;
            op.target = target;
            op.firstValue = static_cast<uint32_t>(u_.values.size());
            string &key = key_;
            key.clear();
            struct Register
            {
                char kind;
                int number;
                unsigned letter;
            };
            Register registers[kMaxOperands];
            unsigned count = 0, values = 0;
            const auto operand = [&](char letter, int64_t v) {
                if (values >= kMaxOperands)
                    fail("too many operands");
                key += letter;
                key += static_cast<char>('a' + values++);
                u_.values.push_back(v);
            };
            const auto reg = [&](char letter, int n) {
                for (unsigned k = 0; k < count; ++k)
                    if (registers[k].kind == letter && registers[k].number == n)
                    {
                        key += letter;
                        key += static_cast<char>('a' + registers[k].letter);
                        return;
                    }
                registers[count++] = {letter, n, values};
                operand(letter, n);
            };
            const auto number = [&](size_t &p) {
                int n = 0;
                while (p < s.size() && digit(s[p]))
                    n = n * 10 + (s[p++] - '0');
                return n;
            };
            const char *const data = s.data();
            for (size_t p = 0; p < s.size();)
            {
                const char c = s[p];
                const bool start = p == 0 || !ident(data[p - 1]);
                if (c == 'B' && start && s.substr(p, 3) == "BZ_") // BZ_D(4), BZ_F(12), BZ_VF(3)
                {
                    size_t q = p + 3;
                    while (q < s.size() && s[q] >= 'A' && s[q] <= 'Z')
                        ++q;
                    if (q + 1 < s.size() && s[q] == '(' && digit(s[q + 1]))
                    {
                        const string_view which = s.substr(p + 3, q - p - 3);
                        key.append(data + p, q + 1 - p);
                        p = q + 1;
                        const int n = number(p);
                        reg(which == "F" ? 'F' : which == "VF" ? 'V' : 'R', n);
                        continue;
                    }
                }
                if (c == 'c' && start && s.substr(p, 8) == "ctx->vi[" && digit(s[p + 8]))
                {
                    p += 8;
                    key += "BZ_VI(";
                    reg('I', number(p));
                    key += ')';
                    ++p; // ]
                    continue;
                }
                if (c == '0' && start && s.substr(p, 2) == "0x")
                {
                    size_t q = p + 2;
                    uint64_t v = 0;
                    bool upper = false; // a mask the emitter wrote itself: part of the shape
                    for (; q < s.size() && std::isxdigit(static_cast<unsigned char>(s[q])); ++q)
                    {
                        upper |= s[q] >= 'A' && s[q] <= 'F';
                        v = v * 16 + static_cast<uint64_t>(digit(s[q]) ? s[q] - '0' : (s[q] | 32) - 'a' + 10);
                    }
                    size_t z = q;
                    while (z < s.size() && ident(s[z]))
                        ++z;
                    const string_view suffix = s.substr(q, z - q);
                    if (v == 0)
                        key.append(data + p, z - p);
                    else if (!upper && suffix == "u")
                        operand(v < 0x80000000u ? 'K' : 'H', static_cast<int64_t>(v));
                    else if (!upper && suffix == "ull")
                        operand(v <= 0x7FFFFFFFull ? 'P' : static_cast<int64_t>(v) == static_cast<int32_t>(v) ? 'N' : 'W', static_cast<int64_t>(v));
                    else
                        key.append(data + p, z - p);
                    p = z;
                    continue;
                }
                if (start && (digit(c) || (c == '-' && p + 1 < s.size() && digit(s[p + 1]))))
                {
                    size_t q = p + 1;
                    while (q < s.size() && digit(s[q]))
                        ++q;
                    if (const int64_t v = std::strtoll(data + p, nullptr, 10); v && s.substr(q, 2) == "ll")
                    {
                        operand(v < 0 ? 'M' : 'Q', v);
                        p = q + 2;
                        continue;
                    }
                    while (q < s.size() && ident(s[q]))
                        ++q;
                    key.append(data + p, q - p);
                    p = q;
                    continue;
                }
                size_t q = p + 1;
                if (ident(c))
                    while (q < s.size() && ident(s[q]))
                        ++q;
                key.append(data + p, q - p);
                p = q;
            }
            constexpr string_view tail = "(rdram, ctx, rt);";
            if (key.ends_with(tail) && !key.starts_with("bozo_") &&
                std::all_of(key.begin(), key.end() - static_cast<ptrdiff_t>(tail.size()), ident))
            {
                const string symbol = mangled(string(s.substr(0, s.size() - tail.size())), scope_);
                const auto [it, added] = u_.calleeIndex_.try_emplace(symbol, static_cast<uint32_t>(u_.callees.size()));
                if (added)
                    u_.callees.push_back(symbol);
                op.callee = static_cast<int32_t>(it->second);
                key = "CALLEE(rdram, ctx, rt);";
                u_.values.resize(op.firstValue);
                values = 0;
            }
            op.values = static_cast<uint8_t>(values);
            op.shape = u_.shape(key);
            out_->push_back(op);
        }

        Unit &u_;
        Function &f_;
        const string &scope_;
        std::vector<Op> *out_;
        std::unordered_map<string, uint32_t> names_;
        std::unordered_set<uint32_t> placed_;
        string key_;
    };

    void Unit::read(const string &path, const std::vector<string> &includeDirs, const string &scope)
    {
        namespace fs = std::filesystem;
        std::ifstream in(path, std::ios::binary);
        if (!in)
            fail("cannot open " + path);
        const string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        constexpr string_view start = "static void body_";
        const uint32_t file = static_cast<uint32_t>(files_.size());
        files_.push_back(path);

        // What is outside the functions, line by line: an included generated file is read in its place.
        string inner = scope;
        const auto outside = [&](string_view s) {
            while (!s.empty())
            {
                const size_t n = std::min(s.find('\n'), s.size() - 1) + 1;
                string line(s.substr(0, n));
                s.remove_prefix(n);
                if (line.starts_with("// "))
                    continue;
                if (line.starts_with("namespace "))
                    inner = line.substr(10, line.find_first_of("\r\n ", 10) - 10);
                else if (line.starts_with("}"))
                    inner = scope;
                else if (line.starts_with("#include \"") && line.find(".cpp\"") != line.npos)
                {
                    const string name = line.substr(10, line.find('"', 10) - 10);
                    fs::path found = fs::path(path).parent_path() / name;
                    for (size_t k = 0; !fs::exists(found) && k < includeDirs.size(); ++k)
                        found = fs::path(includeDirs[k]) / name;
                    read(found.string(), includeDirs, inner);
                    rest += '\n';
                    continue;
                }
                rest += line;
            }
        };

        size_t p = 0;
        for (size_t b; (b = text.find(start, p)) != text.npos;)
        {
            outside(string_view(text).substr(p, b - p));
            const size_t o = text.find('{', b), z = text.find("\n}\n", o) + 1;
            Function f;
            const string first = text.substr(b + start.size(), text.find('(', b + start.size()) - b - start.size());
            const uint32_t address = static_cast<uint32_t>(std::stoul(first, nullptr, 0));
            f.address = address;
            string body = text.substr(o + 1, z - o - 1);
            for (size_t c = 0; (c = body.find("//", c)) != body.npos;) // disassembly comments
                while (c < body.size() && body[c] != '\n')
                    body[c++] = ' ';
            // The functions after it: `void name(...) { body_0x...(rdram, ctx, rt, <entry>); }`
            std::vector<std::pair<string, uint32_t>> entries;
            size_t q = z + 2;
            while (text.compare(q, 5, "void ") == 0)
            {
                const size_t eol = std::min(text.find('\n', q), text.size());
                const string name = text.substr(q + 5, text.find('(', q) - q - 5);
                const size_t entry = text.find("rt, ", text.find('{', q)) + 4;
                if (text[entry] == 'c')
                    f.resumeSymbol = mangled(name, scope);
                else
                    entries.emplace_back(name, static_cast<uint32_t>(std::stoul(text.substr(entry, 12), nullptr, 0)));
                q = eol + 1;
            }
            f.file = file;
            f.begin = b;
            f.end = q;
            f.place = rest.size();
            p = q;
            const size_t firstValue = values.size();
            try
            {
                const string_view s = body;
                Reader reader(*this, f, scope);
                const size_t begin = s.find(';', s.find("ctx->pc = entry")) + 1;
                const size_t resume = s.find("if (BOZO_UNLIKELY(entry != 0))");
                if (begin == 0 || resume == s.npos || f.resumeSymbol.empty() || entries.empty())
                    fail("not a function bozo-recomp wrote");
                reader.into(f.locals);
                reader.statements(s.substr(begin, resume - begin));
                reader.into(f.ops);
                const size_t so = s.find('{', resume), sz = closing(s, so);
                const uint32_t top = f.labels++;
                reader.label(top);
                reader.statements(s.substr(sz + 1));
                f.resume.emplace_back(address, top);
                for (size_t c = so; (c = s.find("case ", c)) < sz; ++c)
                {
                    const uint32_t a = static_cast<uint32_t>(std::stoul(string(s.substr(c + 5, 12)), nullptr, 0));
                    if (a == address)
                        continue;
                    size_t g = s.find("goto ", c) + 5;
                    const size_t e = s.find(';', g);
                    f.resume.emplace_back(a, reader.named(string(s.substr(g, e - g))));
                }
                std::sort(f.resume.begin(), f.resume.end());
                for (const auto &[a, l] : f.resume)
                    reader.check(l);
                for (const auto &[name, at] : entries)
                {
                    const uint32_t a = at ? at : address;
                    const auto it = std::lower_bound(f.resume.begin(), f.resume.end(), std::pair(a, 0u));
                    if (it == f.resume.end() || it->first != a)
                        fail("an entry without a label");
                    f.entries.push_back({mangled(name, scope), a, it->second});
                }
                reader.finish();
            }
            catch (const std::exception &)
            {
                values.resize(firstValue);
                f.ops.clear(); // left to the compiler
                f.entries.clear();
            }
            f.ops.shrink_to_fit();
            functions.push_back(std::move(f));
        }
        outside(string_view(text).substr(p));
    }
}

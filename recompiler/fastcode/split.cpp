// bozo-split: a port's generated programs (a microprogram, or a block of one, to a function) divided by how much they run.
//
// GCC takes minutes over the largest of them, most of which a game hardly runs. The busy ones (--busy, by name) keep
// the compiler's full work in a file of their own; the others go to a second file, for cheap options, or give way to a
// body of the port's (--rare-body: "return pc | kInterpret"). CMake: bozo_split_programs (CMakeLists.txt here);
// docs/fast-code.md.
//
// A program is a function that is not static, its result type, name and parameters on one line and its opening brace
// alone on the next, at the indentation of the file's namespace. What comes before the first one (includes, using
// declarations, helpers: nothing that keeps a value of its own) goes to both files; what is between or after them (tables of the programs) to the busy one.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using std::string;
    using std::string_view;

    string read(const string &path)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in)
            throw std::runtime_error("cannot read " + path);
        string s{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        std::erase(s, '\r');
        return s;
    }

    // Written only when it changes: the file is not compiled again then.
    void write(const string &path, const string &text)
    {
        {
            std::ifstream in(path, std::ios::binary);
            if (in && string{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()} == text)
                return;
        }
        std::ofstream out(path, std::ios::binary);
        out << text;
        if (!out.flush())
            throw std::runtime_error("cannot write " + path);
    }

    // The place after a comment, string or character constant that starts at p; p itself when none does.
    size_t skip(const string &s, size_t p)
    {
        const auto end = [&](size_t at, size_t length) { return at == s.npos ? s.size() : at + length; };
        if (s.compare(p, 2, "//") == 0)
            return end(s.find('\n', p), 0);
        if (s.compare(p, 2, "/*") == 0)
            return end(s.find("*/", p + 2), 2);
        if (s[p] == '\'' && p && std::isalnum(static_cast<unsigned char>(s[p - 1])))
            return p; // a digit separator
        if (s[p] != '"' && s[p] != '\'')
            return p;
        for (size_t q = p + 1; q < s.size(); ++q)
            if (s[q] == '\\')
                ++q;
            else if (s[q] == s[p])
                return q + 1;
        return s.size();
    }

    // After the brace that closes the one at `open`.
    size_t closing(const string &s, size_t open)
    {
        int depth = 0;
        for (size_t p = open; p < s.size();)
        {
            if (const size_t q = skip(s, p); q != p)
            {
                p = q;
                continue;
            }
            depth += s[p] == '{' ? 1 : s[p] == '}' ? -1 : 0;
            ++p;
            if (!depth)
                return p;
        }
        throw std::runtime_error("a brace is not closed");
    }

    int depthAt(const string &s, size_t end)
    {
        int depth = 0;
        for (size_t p = 0; p < end;)
        {
            if (const size_t q = skip(s, p); q != p)
            {
                p = q;
                continue;
            }
            depth += s[p] == '{' ? 1 : s[p] == '}' ? -1 : 0;
            ++p;
        }
        return depth;
    }

    struct Program
    {
        string name, head; // head: "uint32_t name(...)"
        size_t begin, end;
    };

    std::vector<Program> programs(const string &s)
    {
        std::vector<Program> found;
        for (size_t line = 0; line < s.size();)
        {
            const size_t eol = std::min(s.find('\n', line), s.size());
            const string_view text = string_view(s).substr(line, eol - line);
            const size_t indent = std::min(text.find_first_not_of(' '), text.size());
            const string_view head = text.substr(indent);
            const size_t paren = head.find('(');
            const string brace = "\n" + string(indent, ' ') + "{\n";
            if (indent <= 8 && paren != head.npos && paren && head.back() == ')' && head.find(';') == head.npos && s.compare(eol, brace.size(), brace) == 0)
            {
                const size_t open = eol + brace.size() - 2;
                const auto begins = [&](std::initializer_list<string_view> words) {
                    return std::any_of(words.begin(), words.end(), [&](string_view w) { return head.starts_with(w); });
                };
                if (begins({"static ", "inline ", "template", "[["})) // a helper: what is in it is no program
                {
                    line = closing(s, open);
                    continue;
                }
                const size_t space = head.find_last_of(" *&", paren);
                if (space != head.npos && space + 1 < paren && !begins({"else ", "return "}))
                {
                    const size_t end = closing(s, open);
                    found.push_back({string(head.substr(space + 1, paren - space - 1)), string(head), line, end});
                    line = end;
                    continue;
                }
            }
            line = eol + 1;
        }
        return found;
    }

    // `pattern` with at most one *.
    bool matches(string_view pattern, string_view name)
    {
        const size_t star = pattern.find('*');
        if (star == pattern.npos)
            return pattern == name;
        const string_view before = pattern.substr(0, star), after = pattern.substr(star + 1);
        return name.size() >= before.size() + after.size() && name.starts_with(before) && name.ends_with(after);
    }

    int run(int argc, char **argv)
    {
        std::vector<string> busy, inputs;
        string out, rareBody;
        for (int k = 1; k < argc; ++k)
        {
            const string_view a = argv[k];
            const auto value = [&] {
                if (++k >= argc)
                    throw std::runtime_error(string(a) + " needs a value");
                return string(argv[k]);
            };
            if (a == "--busy")
                busy.push_back(value());
            else if (a == "--out")
                out = value();
            else if (a == "--rare-body")
                rareBody = value();
            else
                inputs.emplace_back(a);
        }
        if (out.empty() || inputs.empty())
            throw std::runtime_error("usage: bozo-split --out <folder> [--busy <name, or a pattern with one *>]... [--rare-body <statement, without its semicolon>] <file>...");
        std::filesystem::create_directories(out);
        std::vector<bool> used(busy.size());
        size_t busyCount = 0, count = 0;
        for (const string &input : inputs)
        {
            const string s = read(input), stem = out + "/" + std::filesystem::path(input).stem().string();
            const std::vector<Program> all = programs(s);
            const size_t first = all.empty() ? s.size() : all.front().begin;
            string declarations;
            for (const Program &p : all)
                declarations += p.head + ";\n";
            const string top = s.substr(0, first) + declarations;
            string busyText = top, rareText = top;
            size_t at = first;
            for (const Program &p : all)
            {
                bool isBusy = false;
                for (size_t k = 0; k < busy.size(); ++k)
                    if (matches(busy[k], p.name))
                        isBusy = used[k] = true;
                busyText += s.substr(at, p.begin - at);
                at = p.end;
                ++count;
                busyCount += isBusy;
                if (isBusy)
                    busyText += s.substr(p.begin, p.end - p.begin);
                else if (!rareBody.empty())
                    busyText += p.head + " { " + rareBody + "; }";
                else
                    rareText += s.substr(p.begin, p.end - p.begin) + "\n";
            }
            busyText += s.substr(at);
            write(stem + "_busy.cpp", busyText);
            if (rareBody.empty())
                write(stem + "_rare.cpp", rareText + string(static_cast<size_t>(std::max(0, depthAt(s, first))), '}') + "\n");
        }
        // A generator that renames a busy program would otherwise make the game slow, and nobody would know why.
        for (size_t k = 0; k < busy.size(); ++k)
            if (!used[k])
                throw std::runtime_error("no program is named " + busy[k]);
        std::printf("bozo-split: %zu programs, %zu busy\n", count, busyCount);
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
        std::fprintf(stderr, "bozo-split: %s\n", e.what());
        return 1;
    }
}

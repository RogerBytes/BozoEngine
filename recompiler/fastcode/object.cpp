#include "object.h"

#include "layout.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace bozo::fastcode
{
    using std::string;

    namespace
    {
        template <typename T> T get(const string &d, size_t at)
        {
            if (at + sizeof(T) > d.size())
                throw std::runtime_error("an object file cut short");
            T v;
            std::memcpy(&v, d.data() + at, sizeof(T));
            return v;
        }
        template <typename T> void put(string &d, T v) { d.append(reinterpret_cast<const char *>(&v), sizeof(T)); }
        string text(const string &d, size_t at) { return string(d.c_str() + at); }

        Object readCoff(const string &d)
        {
            Object o;
            const uint32_t sections = get<uint16_t>(d, 2), symbols = get<uint32_t>(d, 8), count = get<uint32_t>(d, 12), strings = symbols + count * 18;
            for (uint32_t k = 0; k < sections; ++k)
            {
                const size_t h = 20 + 40 * size_t(k);
                Section s;
                s.name = string(d.data() + h, strnlen(d.data() + h, 8));
                if (s.name.starts_with('/'))
                    s.name = text(d, strings + std::stoul(s.name.substr(1)));
                const uint32_t size = get<uint32_t>(d, h + 16), raw = get<uint32_t>(d, h + 20), rel = get<uint32_t>(d, h + 24);
                if (raw)
                    s.data = d.substr(raw, size);
                for (uint32_t r = 0; r < get<uint16_t>(d, h + 32); ++r)
                {
                    Relocation x{get<uint32_t>(d, rel + r * 10), get<uint32_t>(d, rel + r * 10 + 4), 0, get<uint16_t>(d, rel + r * 10 + 8) == 4};
                    if (x.relative)
                        x.addend = get<int32_t>(s.data, x.offset);
                    s.relocations.push_back(x);
                }
                o.sections.push_back(std::move(s));
            }
            for (uint32_t k = 0; k < count;)
            {
                const size_t at = symbols + 18 * size_t(k);
                Symbol s;
                s.name = get<uint32_t>(d, at) ? string(d.data() + at, strnlen(d.data() + at, 8)) : text(d, strings + get<uint32_t>(d, at + 4));
                s.value = get<uint32_t>(d, at + 8);
                s.section = get<int16_t>(d, at + 12) > 0 ? get<int16_t>(d, at + 12) - 1 : -1;
                s.global = d[at + 16] == 2;
                const uint32_t step = 1 + static_cast<uint8_t>(d[at + 17]);
                o.symbols.resize(k + step, s);
                k += step;
            }
            return o;
        }

        Object readElf(const string &d)
        {
            Object o;
            const uint64_t table = get<uint64_t>(d, 0x28);
            const uint32_t count = get<uint16_t>(d, 0x3C), namesIndex = get<uint16_t>(d, 0x3E);
            const auto field = [&](uint32_t k, size_t at) { return get<uint64_t>(d, table + 64 * uint64_t(k) + at); };
            for (uint32_t k = 0; k < count; ++k)
            {
                Section s;
                s.name = text(d, field(namesIndex, 0x18) + get<uint32_t>(d, table + 64 * uint64_t(k)));
                if (get<uint32_t>(d, table + 64 * uint64_t(k) + 4) != 8) // not NOBITS
                    s.data = d.substr(field(k, 0x18), field(k, 0x20));
                o.sections.push_back(std::move(s));
            }
            for (uint32_t k = 0; k < count; ++k)
            {
                const uint32_t type = get<uint32_t>(d, table + 64 * uint64_t(k) + 4), link = get<uint32_t>(d, table + 64 * uint64_t(k) + 0x28),
                               info = get<uint32_t>(d, table + 64 * uint64_t(k) + 0x2C);
                const string &t = o.sections[k].data;
                if (type == 2) // SYMTAB
                    for (size_t at = 0; at < t.size(); at += 24)
                    {
                        const uint16_t section = get<uint16_t>(t, at + 6);
                        o.symbols.push_back({o.sections[link].data.c_str() + get<uint32_t>(t, at), section && section < 0xFF00 ? section : -1,
                                             get<uint64_t>(t, at + 8), (static_cast<uint8_t>(t[at + 4]) >> 4) != 0});
                    }
                else if (type == 4) // RELA
                    for (size_t at = 0; at < t.size(); at += 24)
                    {
                        const uint32_t kind = get<uint32_t>(t, at + 8);
                        o.sections[info].relocations.push_back({static_cast<uint32_t>(get<uint64_t>(t, at)), get<uint32_t>(t, at + 12),
                                                                get<int64_t>(t, at + 16) + 4, kind == 2 || kind == 4}); // PC32, PLT32
                    }
            }
            return o;
        }

        void writeCoff(std::ofstream &out, const CodeObject &c)
        {
            constexpr uint32_t kSections = 4, kHeader = 20 + 40 * kSections;
            struct Head
            {
                const char *name;
                uint32_t size, data, relocations, count, flags;
            } head[kSections];
            // The code, first and by far the largest, is written from where it is: body is what follows it.
            const uint32_t kBody = kHeader + static_cast<uint32_t>(c.text.size());
            string body;
            const auto place = [&](unsigned k, const char *name, const string &data, uint32_t flags) {
                body.resize((body.size() + kBody + 15) / 16 * 16 - kBody);
                head[k] = {name, static_cast<uint32_t>(data.size()), kBody + static_cast<uint32_t>(body.size()), 0, 0, flags};
                body += data;
            };
            const auto relocations = [&](unsigned k, size_t count, auto each) {
                head[k].relocations = kBody + static_cast<uint32_t>(body.size());
                head[k].count = static_cast<uint32_t>(std::min<size_t>(count, 0xFFFF));
                if (count >= 0xFFFF) // the real count is in a first record
                {
                    head[k].flags |= 0x01000000;
                    put<uint32_t>(body, static_cast<uint32_t>(count + 1));
                    put<uint32_t>(body, 0);
                    put<uint16_t>(body, 0);
                }
                for (size_t r = 0; r < count; ++r)
                    each(r);
            };
            const auto relocation = [&](uint32_t offset, uint32_t symbol, uint16_t type) {
                put(body, offset);
                put(body, symbol);
                put(body, type);
            };
            head[0] = {".text", static_cast<uint32_t>(c.text.size()), kHeader, 0, 0, 0x60500020};
            relocations(0, c.fixups.size(), [&](size_t r) {
                const auto &f = c.fixups[r];
                relocation(f.offset, f.symbol < 0 ? 1 : kSections + static_cast<uint32_t>(f.symbol), 4);
            });
            place(1, ".rdata", c.constants, 0x40600040);
            place(2, ".xdata", string(reinterpret_cast<const char *>(kUnwindCodes), sizeof(kUnwindCodes)), 0x40300040);
            string pdata;
            for (const auto &f : c.functions)
            {
                put(pdata, f.begin);
                put(pdata, f.end);
                put<uint32_t>(pdata, 0);
            }
            place(3, ".pdata", pdata, 0x40300040);
            relocations(3, c.functions.size() * 3, [&](size_t r) { relocation(static_cast<uint32_t>(r * 4), r % 3 == 2 ? 2 : 0, 3); });

            string file;
            put<uint16_t>(file, 0x8664);
            put<uint16_t>(file, kSections);
            put<uint32_t>(file, 0);
            put<uint32_t>(file, kBody + static_cast<uint32_t>(body.size()));
            put<uint32_t>(file, kSections + static_cast<uint32_t>(c.symbols.size()));
            put<uint32_t>(file, 0);
            for (const Head &h : head)
            {
                char name[8] = {};
                std::memcpy(name, h.name, std::strlen(h.name));
                file.append(name, 8);
                put<uint64_t>(file, 0);
                for (const uint32_t v : {h.size, h.data, h.relocations, 0u})
                    put(file, v);
                put<uint32_t>(file, h.count);
                put(file, h.flags);
            }
            out << file << c.text << body;
            file.clear();
            string strings;
            const auto symbol = [&](const string &name, uint32_t value, uint16_t section, uint16_t type, uint8_t storage) {
                if (name.size() <= 8)
                    file += name + string(8 - name.size(), '\0');
                else
                {
                    put<uint32_t>(file, 0);
                    put<uint32_t>(file, static_cast<uint32_t>(strings.size()) + 4);
                    strings += name + '\0';
                }
                put(file, value);
                put(file, section);
                put(file, type);
                put(file, storage);
                put<uint8_t>(file, 0);
            };
            for (unsigned k = 0; k < kSections; ++k)
                symbol(head[k].name, 0, static_cast<uint16_t>(k + 1), 0, 3);
            for (const auto &s : c.symbols)
                symbol(s.name, s.offset < 0 ? 0 : static_cast<uint32_t>(s.offset), s.offset < 0 ? 0 : 1, 0x20, 2);
            put<uint32_t>(file, static_cast<uint32_t>(strings.size()) + 4);
            out << file << strings;
        }

        void writeElf(std::ofstream &out, const CodeObject &c)
        {
            // .eh_frame: one description of the frame, then each function's range.
            string frame(reinterpret_cast<const char *>(kFrameDescription), sizeof(kFrameDescription)), frameRelocations;
            for (const auto &f : c.functions)
            {
                put<uint32_t>(frame, 20);
                put<uint32_t>(frame, static_cast<uint32_t>(frame.size())); // back to the description, at 0
                put<uint64_t>(frameRelocations, frame.size());
                put<uint64_t>(frameRelocations, (1ull << 32) | 2); // section symbol 1 (.text), PC32
                put<int64_t>(frameRelocations, f.begin);
                put<uint32_t>(frame, 0);
                put<uint32_t>(frame, f.end - f.begin);
                put<uint64_t>(frame, 0); // no augmentation data, padding
            }
            string relocations, symbols(24, '\0'), strings(1, '\0');
            const auto symbol = [&](uint32_t name, uint8_t info, uint16_t section, uint64_t value) {
                put(symbols, name);
                put(symbols, info);
                put<uint8_t>(symbols, 0);
                put(symbols, section);
                put(symbols, value);
                put<uint64_t>(symbols, 0);
            };
            symbol(0, 3, 1, 0);
            symbol(0, 3, 2, 0);
            for (const auto &s : c.symbols)
            {
                symbol(static_cast<uint32_t>(strings.size()), s.offset < 0 ? 0x10 : 0x12, s.offset < 0 ? 0 : 1, s.offset < 0 ? 0 : static_cast<uint64_t>(s.offset));
                strings += s.name + '\0';
            }
            for (const auto &f : c.fixups)
            {
                put<uint64_t>(relocations, f.offset);
                put<uint64_t>(relocations, (f.symbol < 0 ? 2ull : static_cast<uint64_t>(f.symbol) + 3) << 32 | (f.symbol < 0 ? 2 : 4));
                put<int64_t>(relocations, int64_t(f.addend) - 4);
            }
            struct Out
            {
                const char *name;
                uint32_t type;
                uint64_t flags;
                const string *data;
                uint32_t link, info;
                uint64_t align, entry;
            };
            const string none;
            string names;
            const Out sections[] = {{"", 0, 0, &none, 0, 0, 0, 0},
                                    {".text", 1, 6, &c.text, 0, 0, 16, 0},
                                    {".rodata", 1, 2, &c.constants, 0, 0, 32, 0},
                                    {".eh_frame", 1, 2, &frame, 0, 0, 8, 0},
                                    {".rela.text", 4, 0x40, &relocations, 6, 1, 8, 24},
                                    {".rela.eh_frame", 4, 0x40, &frameRelocations, 6, 3, 8, 24},
                                    {".symtab", 2, 0, &symbols, 7, 3, 8, 24},
                                    {".strtab", 3, 0, &strings, 0, 0, 1, 0},
                                    {".note.GNU-stack", 1, 0, &none, 0, 0, 1, 0},
                                    {".shstrtab", 3, 0, &names, 0, 0, 1, 0}};
            for (const Out &s : sections)
                names += string(s.name) + '\0';
            string headers;
            uint64_t at = 64;
            uint32_t name = 0;
            std::vector<uint64_t> places;
            for (const Out &s : sections)
            {
                if (s.align)
                    at = (at + s.align - 1) / s.align * s.align;
                places.push_back(at);
                put(headers, name);
                put(headers, s.type);
                for (const uint64_t v : {s.flags, uint64_t(0), s.type ? at : 0, uint64_t(s.data->size())})
                    put(headers, v);
                put(headers, s.link);
                put(headers, s.info);
                put(headers, s.align);
                put(headers, s.entry);
                at += s.data->size();
                name += static_cast<uint32_t>(std::strlen(s.name)) + 1;
            }
            at = (at + 7) / 8 * 8;
            string file("\x7F" "ELF\2\1\1", 7);
            file.resize(16);
            put<uint16_t>(file, 1);
            put<uint16_t>(file, 62);
            put<uint32_t>(file, 1);
            put<uint64_t>(file, 0);
            put<uint64_t>(file, 0);
            put<uint64_t>(file, at);
            put<uint32_t>(file, 0);
            for (const uint16_t v : {64, 0, 0, 64, int(std::size(sections)), int(std::size(sections)) - 1})
                put(file, v);
            uint64_t written = file.size();
            out << file;
            const auto upTo = [&](uint64_t place) {
                out << string(place - written, '\0');
                written = place;
            };
            for (size_t k = 0; k < std::size(sections); ++k)
            {
                upTo(places[k]);
                out << *sections[k].data;
                written += sections[k].data->size();
            }
            upTo(at);
            out << headers;
        }
    }

    Object readObject(const string &path)
    {
        std::ifstream in(path, std::ios::binary);
        const string d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (d.starts_with("\x7F" "ELF"))
            return readElf(d);
        if (get<uint16_t>(d, 0) != 0x8664)
            throw std::runtime_error(path + " is not an x86-64 object file");
        return readCoff(d);
    }

    void writeObject(const string &path, const CodeObject &code)
    {
        std::ofstream out(path, std::ios::binary);
        if (kWindows)
            writeCoff(out, code);
        else
            writeElf(out, code);
        out.close();
        if (!out)
            throw std::runtime_error("cannot write " + path);
    }
}

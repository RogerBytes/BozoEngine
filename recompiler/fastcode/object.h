// Object files, just enough of them: reading the pieces the compiler made and writing the translated game code, for
// Windows (COFF) and Linux (ELF), both x86-64.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace bozo::fastcode
{
    struct Relocation
    {
        uint32_t offset;
        uint32_t symbol;
        int64_t addend; // the 4 bytes become (symbol + addend) - (their address + 4)
        bool relative;  // false: another kind, not understood
    };

    struct Section
    {
        std::string name;
        std::string data;
        std::vector<Relocation> relocations;
    };

    struct Symbol
    {
        std::string name;
        int section; // index into Object::sections, -1 undefined
        uint64_t value;
        bool global;
    };

    struct Object
    {
        std::vector<Section> sections;
        std::vector<Symbol> symbols; // indexed as the file's, auxiliary records included
    };

    Object readObject(const std::string &path);

    // The game code's object.
    struct CodeObject
    {
        std::string text, constants;
        struct Function
        {
            uint32_t begin, end;
        };
        std::vector<Function> functions; // each with the frame of layout.cpp, for the unwinder
        struct Definition
        {
            std::string name;
            int64_t offset; // in text, -1 undefined
        };
        std::vector<Definition> symbols;
        struct Fixup
        {
            uint32_t offset; // in text
            int32_t symbol;  // into symbols, -1 the constants
            int32_t addend;  // as Relocation::addend
        };
        std::vector<Fixup> fixups;
    };

    void writeObject(const std::string &path, const CodeObject &code);
}

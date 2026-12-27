// The pieces: each shape of statement the game uses, compiled once by the C++ compiler from the engine's own headers,
// with the places of its operands in the machine code found and checked.
#pragma once

#include "translate.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace bozo::fastcode
{
    struct Piece
    {
        struct Hole // these bytes hold operand * scale + bias
        {
            uint32_t offset;
            uint8_t size, operand;
            int32_t scale;
            int64_t bias;
        };
        enum class Link : uint8_t
        {
            Next,
            Taken,
            Callee,
            Constant,
            Symbol,
        };
        struct Reference
        {
            uint32_t offset;
            Link link;
            uint32_t symbol; // PieceSet::symbols
            int32_t addend;
        };
        std::string code;
        std::vector<Hole> holes;
        std::vector<Reference> references;
        bool usable = false;
    };

    struct PieceSet
    {
        std::unordered_map<std::string, uint32_t> index; // shape -> piece
        std::vector<Piece> pieces;
        std::vector<std::string> symbols;
        std::string constants;
        std::string refusals; // one line each
        double compileSeconds = 0;
        bool reused = false;
    };

    struct CompilerOptions
    {
        std::string compiler;
        std::vector<std::string> flags; // -I, -D
        std::string directory;          // where the sources and objects go: pieces_a.o.. (linked too: they hold the
                                        // engine's inline functions that pieces call)
        std::string headers;            // a digest of the engine's headers: other headers, other pieces
        unsigned parts = 2;
        bool verbose = false;
    };

    PieceSet compilePieces(const std::vector<std::string> &shapes, const CompilerOptions &options);
}

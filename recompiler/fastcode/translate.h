// The generated C++ (src/emitter.cpp) read back as a list of operations: each statement becomes a shape (its text with
// the operands taken out) and the operands' values. docs/fast-code.md.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bozo::fastcode
{
    // Where a conditional statement goes when its condition holds, and what an operation does.
    enum class OpKind : uint8_t
    {
        Piece,  // a statement: run it, go on
        Branch, // if (condition): go to `target`, or return when it is kReturn
        Label,  // `target` is here
        Goto,   // go to `target`
        Return,
        Switch, // on the local `target`: cases [target, target + count) of Function::cases, else go on
    };
    constexpr uint32_t kReturn = 0xFFFFFFFFu;

    struct Op
    {
        OpKind kind = OpKind::Piece;
        uint8_t values = 0;     // operand count
        uint32_t shape = 0;     // Unit::shapes
        uint32_t firstValue = 0; // Unit::values
        uint32_t target = 0;    // a label, or the first case
        uint32_t count = 0;     // cases
        int32_t callee = -1;    // Unit::callees: the function a CALLEE shape calls
    };

    struct Case
    {
        uint32_t value, label;
    };

    struct Entry
    {
        std::string symbol; // mangled
        uint32_t address;
        uint32_t label;
    };

    struct Function
    {
        uint32_t address = 0;
        std::vector<Op> locals; // the declarations before the entry switch: every way in runs them
        std::vector<Op> ops;
        std::vector<Case> cases;
        std::vector<Entry> entries;              // the function (first) and its extra entries
        std::string resumeSymbol;
        std::vector<std::pair<uint32_t, uint32_t>> resume; // guest address, label
        uint32_t labels = 0;
        uint32_t file = 0;                       // its C++ (Unit::source): for the compiler when it is not made from pieces
        size_t begin = 0, end = 0;
        size_t place = 0;                        // where that goes in Unit::rest
    };

    // The operand letters of a shape: a guest register (R general, F float, V vector, I vector integer), and constants
    // by how the host's instructions hold them and by their sign, which the compiler may use: K, H 32-bit (below and
    // from 0x80000000); P, N, W 64-bit (31-bit, sign-extended negative, whole); Q, M signed (positive, negative). Zero
    // stays in the text. Written kind then 'a', 'b'... in order; one register has one letter.
    struct Unit
    {
        std::vector<std::string> shapes;
        std::vector<int64_t> values;
        std::vector<std::string> callees;
        std::vector<Function> functions;
        std::string rest; // everything else of the files (includes, tables)

        // Reads a generated file; `scope` is the namespace it is included in ("" none).
        void read(const std::string &path, const std::vector<std::string> &includeDirs, const std::string &scope = {});

        uint32_t shape(const std::string &text);
        std::string source(const Function &f) const;

    private:
        std::vector<std::string> files_;
        std::unordered_map<std::string, uint32_t> shapeIndex_, calleeIndex_;
        friend class Reader;
    };

    // The C++ symbol of a recompiled function.
    std::string mangled(const std::string &name, const std::string &scope);

    // Is `c` an operand kind letter?
    constexpr bool isOperandKind(char c) { return std::string_view("RFVIKHPNWQM").find(c) != std::string_view::npos; }
    constexpr bool isRegisterKind(char c) { return std::string_view("RFVI").find(c) != std::string_view::npos; }
    constexpr unsigned kMaxOperands = 26;
}

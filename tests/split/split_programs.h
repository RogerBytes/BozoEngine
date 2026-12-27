#pragma once
#include <cstdint>

namespace split
{
    struct Program
    {
        uint32_t (*run)(uint32_t *vi, uint32_t pc);
        const uint32_t *words;
    };
    extern const Program kPrograms[];
    extern const uint32_t kProgramCount;
    uint32_t program_1(uint32_t *vi, uint32_t pc);
    uint32_t program_2_fast(uint32_t *vi, uint32_t pc);
}

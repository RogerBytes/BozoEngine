// Programs as the ports' generators write them, for bozo_split_programs (split_main.cpp calls them).
#include "split_programs.h"

namespace split
{
    // A helper before the first program: in both files.
    static uint32_t twice(uint32_t x)
    {
        return 2 * x;
    }

    uint32_t program_1(uint32_t *vi, uint32_t pc)
    {
        const char *text = "} not a brace"; // } nor this
        const char quote = '}'; /* nor } this */
        switch (pc)
        {
        case 0x0u: goto L_0;
        default: goto L_8;
        }
    L_0:
    {
        vi[1] = twice(vi[1]);
    }
    L_8:
    {
        vi[2] += 1'000 + static_cast<uint32_t>(text[0]) - static_cast<uint32_t>(quote);
    }
        return program_2_fast(vi, 1);
    }

    static const uint32_t words_program_1[] = {1u, 2u,};

    uint32_t program_2_fast(uint32_t *vi, uint32_t pc)
    {
        if (pc)
        {
            vi[3] = twice(21);
        }
        return pc;
    }

    template <class T> static uint32_t program_3_on(T *vi, uint32_t pc)
    {
        if (pc == 7)
        {
            return program_1(vi, 0);
        }
        return 3;
    }
    uint32_t program_3(uint32_t *vi, uint32_t pc) { return program_3_on(vi, pc); }

    const Program kPrograms[] = {{program_1, words_program_1}, {program_2_fast, nullptr}, {program_3, nullptr}};
    const uint32_t kProgramCount = 3;
}

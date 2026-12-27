// The programs of split_programs.cpp, split by bozo_split_programs: the same results as unsplit, or the rare ones'
// given body (RARE_BODY).
#include "split_programs.h"

#include <cstdio>

int main()
{
    uint32_t vi[4] = {0, 5, 7, 0};
    const uint32_t result = split::kPrograms[2].run(vi, 7);
#ifdef SPLIT_RARE_BODY // program_1 is "return 99"
    const bool right = result == 99 && vi[1] == 5 && vi[2] == 7 && vi[3] == 0 && split::kPrograms[1].run(vi, 1) == 1 && vi[3] == 42;
#else
    const bool right = result == 1 && vi[1] == 10 && vi[2] == 1007 && vi[3] == 42;
#endif
    if (!right || split::kProgramCount != 3 || split::kPrograms[0].words[1] != 2)
        return std::printf("split programs: wrong (%u: %u %u %u)\n", result, vi[1], vi[2], vi[3]), 1;
    return 0;
}

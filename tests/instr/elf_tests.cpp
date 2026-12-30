// The ELF loader's program headers (recompiler/src/elf.cpp): segments placed in one image, and those that cannot be.
#include "elf.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    struct Segment
    {
        uint32_t vaddr, fileSize, memSize;
    };

    std::vector<uint8_t> elf(const std::vector<Segment> &segments)
    {
        constexpr uint32_t kData = 0x200;
        std::vector<uint8_t> b(kData + 0x1000, 0x41);
        std::memset(b.data(), 0, kData);
        const auto put = [&](size_t at, uint32_t v, size_t n = 4) { std::memcpy(b.data() + at, &v, n); };
        std::memcpy(b.data(), "\x7f" "ELF", 4);
        b[4] = b[5] = 1;
        put(28, 52);
        put(42, 32, 2);
        put(44, static_cast<uint32_t>(segments.size()), 2);
        for (size_t i = 0; i < segments.size(); ++i)
        {
            const size_t at = 52 + 32 * i;
            put(at, 1);
            put(at + 4, kData);
            put(at + 8, segments[i].vaddr);
            put(at + 16, segments[i].fileSize);
            put(at + 20, segments[i].memSize);
        }
        return b;
    }
}

int main()
{
    int failures = 0;
    const auto check = [&](bool ok, const char *what) {
        if (!ok)
            std::fprintf(stderr, "FAIL: %s\n", what), ++failures;
    };
    {
        bozo::ElfFile f;
        check(f.parse(elf({{0x100000, 0x10, 0x20}, {0x100100, 0x1000, 0x1000}})), "two segments");
        check(f.imageBase() == 0x100000 && f.image().size() == 0x1100 && f.image()[0xF] == 0x41 && f.image()[0x10] == 0 &&
                  f.image()[0x10FF] == 0x41,
              "each at its address");
        check(f.contains(0x1010FC, 4) && !f.contains(0x1010FD, 4) && !f.contains(0x100004, 0xFFFFFFFFu), "what the image holds");
    }
    {
        bozo::ElfFile f;
        check(f.parse(elf({{0xFFFFF000u, 0x1000, 0x1000}})) && f.image().size() == 0x1000, "a segment up to the address space's end");
    }
    for (const Segment &past : {Segment{0xFFFFFFF0u, 0x1000, 0x1000}, Segment{0xFFFFFFF0u, 0x10, 0x11}})
    {
        bozo::ElfFile f;
        check(!f.parse(elf({{0xFFFFFF00u, 0x10, 0x10}, past})) && !f.error().empty(), "a segment past it is refused");
    }
    if (!failures)
        std::puts("elf segment tests passed");
    return failures ? 1 : 0;
}

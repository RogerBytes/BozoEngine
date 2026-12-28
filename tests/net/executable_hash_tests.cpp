#include "bozo/hash.h"
#include "bozo/net/lockstep.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

int main(int, char **argv)
{
    std::ifstream in(argv[0], std::ios::binary);
    std::vector<char> bytes(std::filesystem::file_size(argv[0]));
    if (!in.read(bytes.data(), static_cast<std::streamsize>(bytes.size())))
    {
        std::fprintf(stderr, "Could not read %s\n", argv[0]);
        return 1;
    }
    const auto expected = bozo::hash::xxh64(bytes.data(), bytes.size(), 0xb07ull);
    if (bozo::net::executableHash() != expected)
    {
        std::fprintf(stderr, "The netplay build hash differs from the one-shot hash of %s\n", argv[0]);
        return 1;
    }
    return 0;
}

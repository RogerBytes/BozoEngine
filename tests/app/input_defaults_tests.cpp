// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// input.ini written with the default bindings the first time they are read without one, so a player can edit it by
// hand without opening the Controls window first; a player's own input.ini left as it is. One case per process (the
// bindings are read once): no argument, a missing file; "existing", a file already there.
#include "bozo/app/input_bindings.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

namespace
{
    std::string read(const std::filesystem::path &path)
    {
        std::ifstream file(path);
        std::stringstream text;
        text << file.rdbuf();
        return text.str();
    }
}

int main(int argc, char **argv)
{
    namespace fs = std::filesystem;
    const bool existing = argc > 1 && std::strcmp(argv[1], "existing") == 0;
    const fs::path dir = fs::temp_directory_path() / (std::string("bozo-input-defaults-") + (existing ? "existing-" : "missing-") + std::to_string(getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path path = dir / "input.ini";
#ifdef _WIN32
    _putenv_s("PS2X_INPUT_CONFIG", path.string().c_str());
#else
    setenv("PS2X_INPUT_CONFIG", path.string().c_str(), 1);
#endif
    const std::string mine = "[player1]\ncross = key:SPACE\n";
    if (existing)
        std::ofstream(path) << mine;

    bozo::app::input::windowActions(0, bozo::app::input::Devices{}, nullptr);

    const std::string written = read(path);
    fs::remove_all(dir);
    if (existing)
    {
        if (written != mine)
        {
            std::fprintf(stderr, "the player's input.ini rewritten:\n%s\n", written.c_str());
            return 1;
        }
        std::puts("input_defaults: the player's input.ini kept");
        return 0;
    }
    for (const char *expected : {"[player1]", "[player4]", "[mouse]", "gamepad = auto"})
        if (written.find(expected) == std::string::npos)
        {
            std::fprintf(stderr, "input.ini without '%s':\n%s\n", expected, written.c_str());
            return 1;
        }
    std::puts("input_defaults: input.ini written with the defaults");
    return 0;
}

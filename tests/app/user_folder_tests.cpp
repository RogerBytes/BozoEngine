// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Where the player's data goes (bozo/app/app.h, chooseUserDirectory): the command line's folder, PS2X_USER_DIR's,
// portable.txt's, else the system's; one that cannot be written in is passed over and said.
#include "bozo/app/app.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace
{
    int failures = 0;
    void check(bool ok, const char *what)
    {
        if (!ok)
        {
            std::fprintf(stderr, "FAILED: %s\n", what);
            ++failures;
        }
    }
    void setEnv(const char *name, const std::string &value)
    {
#if defined(_WIN32)
        _putenv_s(name, value.c_str());
#else
        value.empty() ? unsetenv(name) : setenv(name, value.c_str(), 1);
#endif
    }
}

int main()
{
    using namespace bozo::app;
    const fs::path root = fs::absolute(fs::path("user_folder_test")).lexically_normal();
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "release" / "game");
    setEnv("PS2X_USER_DIR", "");
#if defined(_WIN32)
    setEnv("APPDATA", (root / "system").string());
#else
    setEnv("XDG_DATA_HOME", (root / "system").string());
#endif

    check(chooseUserDirectory().empty(), "a tool without an identity has no folder");
    Identity identity{"Test", "Test_Recomp", "Test_Recomp", "SLUS_000.00"};
    identity.portableIn = {(root / "release" / "game").string(), (root / "release").string()};
    setIdentity(identity);
    std::string problem;
    check(chooseUserDirectory(&problem) == root / "system" / "Test_Recomp", "the system's folder without portable.txt");
    check(fs::is_directory(root / "system" / "Test_Recomp"), "made on first use");

    const auto portable = [&](const std::string &text) { std::ofstream(root / "release" / "portable.txt", std::ios::binary) << text; };
    portable("");
    check(chooseUserDirectory(&problem) == root / "release" / "user", "an empty portable.txt: the folder user beside it");
    portable("\xEF\xBB\xBF# my games\r\n\r\n  ../data/shinobi  \r\nignored\r\n");
    check(chooseUserDirectory(&problem) == root / "data" / "shinobi", "a folder named from portable.txt's own");
    portable("\"" + (root / "elsewhere").string() + "\"");
    check(chooseUserDirectory(&problem) == root / "elsewhere", "a full path, in quotes");
    portable("donn\xC3\xA9" "es");
    check(chooseUserDirectory(&problem) == root / "release" / fs::path(u8"donn\u00e9es"), "a name in UTF-8");
    check(problem.empty(), "nothing to say about folders that work");

    // A folder that cannot be made (a file is in its way): the system's again, and it is said.
    std::ofstream(root / "file") << "x";
    portable("../file/data");
    check(chooseUserDirectory(&problem) == root / "system" / "Test_Recomp", "an unusable folder: the system's");
    check(problem.find("portable.txt") != std::string::npos, "and it is said");

    portable("");
    setEnv("PS2X_USER_DIR", (root / "env").string());
    check(chooseUserDirectory() == root / "env", "PS2X_USER_DIR before portable.txt");
    setUserDirectory(root / "asked");
    check(chooseUserDirectory() == root / "asked", "the command line's before PS2X_USER_DIR");
    setUserDirectory(root / "file");
    check(chooseUserDirectory() == root / "env", "the next one asked for when the first cannot be used");
    check(fs::is_empty(root / "env"), "nothing left by the check");

    fs::remove_all(root, ec);
    if (failures == 0)
        std::puts("the data folder is found");
    return failures ? 1 : 0;
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// PS1 save states (runtime.cpp, docs/ps1-target.md "Save states") on a lifted test program (tests/ps1/state_case.py)
// from a one-file disc, three calls deep in a VSync with a tail jump between. run() runs once a process, so ctest runs
// this in order:
//   save   DIR  40 VBlanks; a state saved at VBlank 10; each VBlank's words recorded into DIR/record.txt
//   load   DIR  the run starts from that state without frame logging: the VBlanks after it as recorded
//   reload DIR  a load asked at VBlank 25 (after one of a missing file, at 20, which fails and changes nothing): the
//               run goes back to the state and the VBlanks after it are again as recorded
//   refuse-SECTION DIR  the state with a value of that section changed to one the runtime cannot have: not loaded
#include "bozo/ps1/ps1.h"
#include "bozo/ps1/recomp.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "s_funcs.h"

extern const FuncEntry s_table[];
extern const unsigned s_table_size;
extern const uint32_t s_routed[];
extern const unsigned s_routed_size;

namespace
{
    struct Words
    {
        uint32_t turn, sum, s0;
        bool operator==(const Words &o) const { return turn == o.turn && sum == o.sum && s0 == o.s0; }
    };
    Words now() { return {rd32(0x80001000u), rd32(0x80001004u), rd32(0x80001008u)}; }

    void bindCase() { bozo::ps1::bind(0x80010098u, bozo::ps1::native::VSync, "VSync"); }

    int failures = 0;
    void check(bool ok, const char *what)
    {
        if (!ok)
        {
            std::fprintf(stderr, "FAIL: %s\n", what);
            ++failures;
        }
    }
}

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr, "usage: bozo-ps1-state-tests save|load|reload|refuse-SECTION DIR\n");
        return 2;
    }
    const std::string mode = argv[1], dir = argv[2];
    const std::string refuse = mode.rfind("refuse-", 0) == 0 ? mode.substr(7) : "";
    const std::string state = dir + "/case.state", recordPath = dir + "/state_record.txt";
    bozo::ps1::Program program;
    program.table = s_table;
    program.count = s_table_size;
    program.routed = s_routed;
    program.routedCount = s_routed_size;
    program.exe = "CASE.EXE";
    program.bind = bindCase;
    bozo::ps1::Options options;
    options.cue = dir + "/case.cue";
    if (mode != "load") options.outDir = dir;
    options.frameLimit = 40;
    options.stateTag = "state-case";

    std::map<uint32_t, Words> recorded; // the save run's, by VBlank
    uint32_t savedAt = 0;
    if (mode != "save")
    {
        FILE *f = std::fopen(recordPath.c_str(), "r");
        if (!f)
        {
            std::fprintf(stderr, "FAIL: no record (the save test runs first)\n");
            return 1;
        }
        unsigned fr, a, b, c;
        if (std::fscanf(f, "saved %u", &savedAt) != 1) savedAt = 0;
        while (std::fscanf(f, "%u %x %x %x", &fr, &a, &b, &c) == 4) recorded[fr] = {a, b, c};
        std::fclose(f);
        check(savedAt > 0 && recorded.size() == 40, "the save run's record");
    }

    std::vector<std::pair<uint32_t, Words>> seen; // this run's VBlanks, in order
    bool saved = false, loaded = false, missingFailed = false;
    size_t loadedFrom = 0; // seen's index of the first VBlank after the load
    options.onVBlank = [&](uint64_t frame, const bozo::ps1::Picture &)
    {
        seen.push_back({(uint32_t)frame, now()});
        if (mode == "save" && frame == 10)
            bozo::ps1::requestSaveState(state, [&](bool ok, const std::string &message) {
                saved = ok;
                savedAt = (uint32_t)bozo::ps1::frames();
                if (!ok) std::fprintf(stderr, "save: %s\n", message.c_str());
            });
        if (mode == "reload" && frame == 20)
            bozo::ps1::requestLoadState(dir + "/missing.state", [&](bool ok, const std::string &) { missingFailed = !ok; });
        if (mode == "reload" && frame == 25 && !loaded) // once: the run comes back through VBlank 25
            bozo::ps1::requestLoadState(state, [&](bool ok, const std::string &message) {
                loaded = ok;
                loadedFrom = seen.size();
                if (!ok) std::fprintf(stderr, "load: %s\n", message.c_str());
            });
    };
    if (mode == "load") options.loadState = state;
    if (!refuse.empty())
    {
        std::ifstream in(state, std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), {});
        const size_t name = bytes.find(std::string(1, (char)refuse.size()) + std::string(7, '\0') + refuse);
        const size_t at = name + 8 + refuse.size() + 8; // the section's first field
        check(name != std::string::npos, "the section in the state");
        if (name == std::string::npos) return 1;
        const auto put = [&](size_t offset, uint32_t v) { std::memcpy(&bytes[at + offset], &v, 4); };
        if (refuse == "gpu") put(1024 * 512 * 2 + 4, 200); // the texture window's mask, after picture memory and the page
        else if (refuse == "memcard") bytes[at] = 1, put(1, 5); // a file open in the sixth slot
        else if (refuse == "runtime") put(0, 5000);             // the calls to enter again
        options.loadState = dir + "/" + refuse + ".state";
        std::ofstream(options.loadState, std::ios::binary) << bytes;
        const int refused = bozo::ps1::run(program, options);
        check(refused == 9 && seen.empty(), "the run does not start from it");
        if (failures == 0) std::printf("ps1 save states (%s): refused\n", mode.c_str());
        return failures == 0 ? 0 : 1;
    }

    const int code = bozo::ps1::run(program, options);
    check(code == 0, "the run stops as asked");

    if (mode == "save")
    {
        check(saved && savedAt == 10, "the state saved at the VSync after VBlank 10");
        check(seen.size() == 40, "40 VBlanks");
        check(!seen.empty() && seen.back().second.turn == 39 && seen.back().second.s0 == 39, "a turn a VBlank (after C's first)");
        if (FILE *f = std::fopen(recordPath.c_str(), "w"))
        {
            std::fprintf(f, "saved %u\n", savedAt);
            for (auto &[frame, w] : seen) std::fprintf(f, "%u %x %x %x\n", frame, w.turn, w.sum, w.s0);
            std::fclose(f);
        }
        else
            check(false, "the record written");
    }
    else
    {
        size_t from = 0;
        if (mode == "reload")
        {
            check(missingFailed, "a missing state's load fails");
            check(loaded, "the state loaded at VBlank 25");
            from = loadedFrom;
            for (size_t k = 0; k < from && k < seen.size(); ++k)
                check(seen[k].first == k + 1 && seen[k].second == recorded[seen[k].first], "before the load, the run as recorded");
        }
        check(from < seen.size() && seen[from].first == savedAt + 1, "after the load, the VBlank after the state's");
        check(seen.size() - from == 40 - savedAt, "the VBlanks after the state's, to the limit");
        bool same = true;
        for (size_t k = from; k < seen.size(); ++k)
            same = same && recorded.count(seen[k].first) && seen[k].second == recorded[seen[k].first];
        check(same, "after the load: each VBlank's words as in the run that saved the state");
    }
    if (failures == 0) std::printf("ps1 save states (%s): all checks passed\n", mode.c_str());
    return failures == 0 ? 0 : 1;
}

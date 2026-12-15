// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// PS2 memory card images (bozo/libs/mc_image.h): cards built from sample saves read back with every page's ECC right,
// saves through a card folder and back, an import replacing a save (the old one kept), an export added to a card's
// own saves (the card kept as .bak), a card too full refused. A card file is not trusted: cards of other sizes, with
// fields, chains and folders out of bounds or looping, and saves whose names would leave the card's folder are refused,
// and cards with random bytes changed are read or refused without anything written outside the folder. A card file
// given as the first argument is read whole and built again from its saves (its ECC checked, the superblock and FAT the
// same).
#include "bozo/libs/mc_image.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>

using namespace bozo::libs;
using namespace bozo::libs::mcimage;
namespace fs = std::filesystem;

namespace
{
    int g_failures = 0;
    void check(bool ok, const char *what)
    {
        if (!ok)
        {
            std::printf("FAILED: %s\n", what);
            ++g_failures;
        }
    }

    bool same(std::vector<Entry> a, std::vector<Entry> b)
    {
        if (a.size() != b.size())
            return false;
        const auto byName = [](const Entry &x, const Entry &y) { return x.name < y.name; };
        std::sort(a.begin(), a.end(), byName);
        std::sort(b.begin(), b.end(), byName);
        for (size_t i = 0; i < a.size(); ++i)
        {
            if (a[i].name != b[i].name || a[i].directory != b[i].directory)
                return false;
            if (a[i].directory ? !same(a[i].children, b[i].children) : a[i].data != b[i].data)
                return false;
        }
        return true;
    }

    Entry file(const char *name, std::vector<uint8_t> data, const McDate &when)
    {
        Entry e;
        e.name = name;
        e.data = std::move(data);
        e.created = e.modified = when;
        return e;
    }

    void hostile(const std::vector<Entry> &sample, const std::vector<uint8_t> &image, const McDate &when);

    Entry folder(const char *name, std::vector<Entry> children, const McDate &when)
    {
        Entry e;
        e.name = name;
        e.directory = true;
        e.children = std::move(children);
        e.created = e.modified = when;
        return e;
    }

    std::vector<uint8_t> bytes(size_t n, uint32_t seed)
    {
        std::mt19937 random(seed);
        std::vector<uint8_t> out(n);
        for (uint8_t &b : out)
            b = uint8_t(random());
        return out;
    }

    // A built card's bytes: cluster `c` (two pages, each followed by its spare bytes), `offset` into its 1 KB.
    uint8_t *at(std::vector<uint8_t> &image, uint32_t c, uint32_t offset)
    {
        return image.data() + size_t(c * 2 + offset / kPage) * kRawPage + offset % kPage;
    }
    void put32(std::vector<uint8_t> &image, uint32_t c, uint32_t offset, uint32_t value)
    {
        for (int i = 0; i < 4; ++i)
            *at(image, c, offset + i) = uint8_t(value >> (8 * i));
    }
    // As buildCard lays a card out: the FAT from cluster 9, the files' clusters from 41, the root folder first.
    constexpr uint32_t kFat = 9, kData = 41, kUsed = 0x80000000;
    void setFat(std::vector<uint8_t> &image, uint32_t n, uint32_t value) { put32(image, kFat + n / 256, (n % 256) * 4, value); }

    bool refused(const std::vector<uint8_t> &image)
    {
        try
        {
            readCard(image);
        }
        catch (const CardError &)
        {
            return true;
        }
        return false;
    }

    // Every file and folder under `root`, as paths from it.
    std::vector<std::string> tree(const fs::path &root)
    {
        std::vector<std::string> out;
        std::error_code ec;
        for (auto it = fs::recursive_directory_iterator(root, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            out.push_back(fs::relative(it->path(), root, ec).generic_string());
        std::sort(out.begin(), out.end());
        return out;
    }

    void realCard(const char *path)
    {
        std::ifstream in(path, std::ios::binary);
        const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::vector<uint32_t> bad;
        const std::vector<Entry> saves = readCard(raw, &bad);
        std::printf("%s: %zu save(s), %zu page(s) with a wrong ECC\n", path, saves.size(), bad.size());
        check(bad.empty(), "a real card's ECC");
        const std::vector<uint8_t> built = buildCard(saves);
        check(std::memcmp(built.data(), raw.data(), 0x152) == 0, "a real card's superblock built again"); // (bytes past its fields: whatever formatted it)
        // The indirect FAT cluster as a card's formatting writes it.
        const size_t ifc = 8 * 2 * kRawPage;
        check(std::memcmp(built.data() + ifc, raw.data() + ifc, 2 * kRawPage) == 0, "a real card's indirect FAT built again");
        check(same(readCard(built), saves), "a real card's saves built again");
    }
}

namespace
{
    void hostile(const std::vector<Entry> &sample, const std::vector<uint8_t> &image, const McDate &when)
    {
        // Sizes: a card with its ECC or its pages alone; anything else is refused.
        check(refused({}) && refused(std::vector<uint8_t>(image.begin(), image.end() - 1)) &&
                  refused(std::vector<uint8_t>(kCardBytes + 1)) && refused(std::vector<uint8_t>(kCardBytes * 2)),
              "cards of other sizes refused");
        check(refused(std::vector<uint8_t>(kCardBytes, 0xFF)) && !formatted(std::vector<uint8_t>(kCardBytes, 0xFF)) && formatted(image),
              "an unformatted card refused");
        {
            const std::vector<uint8_t> plain = buildCard(sample, false);
            std::vector<uint32_t> bad{1};
            check(plain.size() == kCardBytesNoEcc && same(readCard(plain, &bad), sample) && bad.empty(), "a card without ECC read");
            check(refused(std::vector<uint8_t>(plain.begin(), plain.end() - 512)), "a truncated card without ECC refused");
        }

        // The superblock: alloc_offset, alloc_end, the root's cluster, the indirect FAT list.
        const std::pair<uint32_t, uint32_t> fields[] = {{0x34, 0xFFFFFFFF}, {0x34, 8192}, {0x38, 0xFFFFFFFF}, {0x38, 8152}, {0x3C, 8135},
                                                        {0x3C, 0x7FFFFFFF}, {0x50, 8192}, {0x50, 0xFFFFFFFE}, {0x28, 1024}};
        for (const auto &[offset, value] : fields)
        {
            std::vector<uint8_t> card = image;
            put32(card, 0, offset, value);
            check(refused(card), "a superblock field out of bounds refused");
        }
        {
            // A FAT cluster past the card (the indirect cluster's first entry), and a FAT too short for the chain.
            std::vector<uint8_t> card = image;
            put32(card, 8, 0, 0x00FFFFFF);
            check(refused(card), "a FAT cluster past the card refused");
            card = image;
            for (uint32_t i = 0; i < 256; ++i)
                put32(card, 8, i * 4, 0xFFFFFFFF);
            check(refused(card), "a card without a FAT refused");
        }

        // Chains: the root is clusters 0 and 1, the first save's folder 2 to 4, its icon.sys 5, its normal.ico 6 to 32.
        {
            std::vector<uint8_t> card = image;
            setFat(card, 6, kUsed | 6);
            check(refused(card), "a chain looping on itself refused");
            card = image;
            setFat(card, 7, kUsed | 6);
            check(refused(card), "a chain looping back refused");
            card = image;
            setFat(card, 6, kUsed | 9000);
            check(refused(card), "a chain leaving the card refused");
            card = image;
            setFat(card, 6, 0x7FFFFFFF);
            check(refused(card), "a chain into a free cluster refused");
            card = image;
            setFat(card, 6, 0xFFFFFFFF);
            check(refused(card), "a file longer than its chain refused");
            card = image;
            setFat(card, 6, kUsed | 5);
            check(refused(card), "two files sharing a cluster refused");
        }
        {
            // The same file with its second and third clusters swapped on the card: read the same.
            std::vector<uint8_t> card = image;
            for (uint32_t i = 0; i < kCluster; ++i)
                std::swap(*at(card, kData + 7, i), *at(card, kData + 8, i));
            setFat(card, 6, kUsed | 8);
            setFat(card, 8, kUsed | 7);
            setFat(card, 7, kUsed | 9);
            check(same(readCard(card), sample), "a fragmented file read");
        }

        // Folders: the first save's entry is the root's third (cluster 0, at 2 * 512).
        {
            std::vector<uint8_t> card = image;
            put32(card, kData, 2 * 512 + 0x10, 0);
            check(refused(card), "a folder holding the root refused");
            card = image;
            put32(card, kData, 2 * 512 + 0x10, 2);
            put32(card, kData + 2, 2 * 512, 0x8427);
            put32(card, kData + 2, 2 * 512 + 0x10, 2);
            check(refused(card), "a folder holding itself refused");
            card = image;
            put32(card, kData, 2 * 512 + 4, 0xFFFFFFFF);
            check(refused(card), "a folder of 4 billion entries refused");
            card = image;
            put32(card, kData, 4, 0xFFFFFFFF);
            check(refused(card), "a root of 4 billion entries refused");
            card = image;
            put32(card, kData + 2, 4 * 512 + 4, 0xFFFFFFF0);
            check(refused(card), "a file of 4 GB refused");
        }
        {
            // Three folders one in the other, the middle one's entries all the same inner folder: none nested too deep,
            // and as many walks as entries at each level (8 levels of 4094 would never end).
            const std::vector<Entry> files = {file("a", {1}, when), file("b", {2}, when), file("c", {3}, when)};
            std::vector<Entry> middle = {folder("INNER", files, when)};
            middle.insert(middle.end(), files.begin(), files.end());
            std::vector<uint8_t> card = buildCard({folder("OUTER", middle, when)});
            // The root is clusters 0 and 1, OUTER's folder 2 to 4 (6 entries), INNER's 5 to 7 (5 entries).
            check(same(readCard(card), {folder("OUTER", middle, when)}), "folders in folders read");
            for (uint32_t i = 3; i < 6; ++i)
            {
                put32(card, kData + 2, i * 512, 0x8427);
                put32(card, kData + 2, i * 512 + 4, 5);
                put32(card, kData + 2, i * 512 + 0x10, 5);
            }
            check(refused(card), "folders sharing a folder refused");
        }
        {
            // Folders in folders, ten deep, each in a cluster of its own.
            Entry deep = file("f", {1}, when);
            for (int i = 0; i < 10; ++i)
                deep = folder("d", {deep}, when);
            check(refused(buildCard({deep})), "folders nested too deep refused");
        }

        // Names: what a host folder cannot take, or would take somewhere else.
        const char *const bad[] = {"", ".", "..", "../evil", "..\\evil", "/evil", "a/b", "a\\b", "C:", "C:evil", "evil:stream", "CON", "con",
                                   "nul.txt", "Com1", "LPT9.dat", "AUX.", "trail.", "trail ", " lead", "tab\tname", "star*", "what?", "\"q\"",
                                   "<lt", "gt>", "pi|pe", "high\xE9", "del\x7F", "0123456789012345678901234567890X"};
        for (const char *name : bad)
            check(!hostName(name), name);
        check(!hostName(std::string("nul\0x", 5)), "a name with a zero byte");
        for (const char *name : {"BESLES-53312SC3", "icon.sys", "a b", "COM10", "CONSOLE", ".hidden", "x.y.z", "0123456789012345678901234567890"})
            check(hostName(name), name);
        check(nameText("a\x01\xE9z") == "a??z", "a name as text");

        const fs::path tmp = fs::temp_directory_path() / "bozo-mc-image-hostile";
        std::error_code ec;
        fs::remove_all(tmp, ec);
        const fs::path mc0 = tmp / "sandbox" / "port" / "mc0";
        fs::create_directories(mc0, ec);
        {
            // Saves named to leave the folder, at the top and inside a save: none written, the good one imported.
            std::vector<Entry> saves;
            for (const char *name : bad)
                saves.push_back(folder(name, {file("f", {1, 2, 3}, when)}, when));
            saves.push_back(folder("INSIDE", {file("ok", {1}, when), file("../../../evil", {1}, when)}, when));
            saves.push_back(folder("INSIDE2", {folder("sub", {file("..", {1}, when)}, when)}, when));
            saves.push_back(folder("TWICE", {file("Data", {1}, when), file("data", {2}, when)}, when));
            saves.push_back(folder("GOOD", {file("ok", {1}, when)}, when));
            saves.push_back(folder("good", {file("second", {1}, when)}, when));
            const ImportResult done = importSaves(saves, {}, mc0, "20261211-000002");
            check(done.imported == 1 && done.failed == saves.size() - 1 && done.lines.size() == saves.size(), "hostile saves refused, the good one imported");
            check(tree(tmp) == std::vector<std::string>{"sandbox", "sandbox/port", "sandbox/port/mc0", "sandbox/port/mc0/GOOD",
                                                         "sandbox/port/mc0/GOOD/ok"},
                  "nothing written outside the card's folder");

            // The same through a card: its names are whatever its bytes say.
            std::vector<uint8_t> card = buildCard({folder("PLACEHOLDER-AAAAAAAAAAAAAAAAAAA", {file("PLACEHOLDER-BBBBBBBBBBBBBBBBBBB", {9}, when)}, when)});
            std::memcpy(at(card, kData, 2 * 512 + 0x40), "../../evil\0", 11);
            std::vector<Entry> read = readCard(card);
            check(read.size() == 1 && read[0].name == "../../evil", "a card's name read as it is");
            check(importSaves(read, {}, mc0, "20261211-000003").failed == 1, "a card's save named to leave the folder refused");
            card = buildCard({folder("INCARD", {file("PLACEHOLDER-BBBBBBBBBBBBBBBBBBB", {9}, when)}, when)});
            std::memcpy(at(card, kData + 2, 2 * 512 + 0x40), "..\\..\\evil.dll\0", 16);
            read = readCard(card);
            check(read.size() == 1 && read[0].children.size() == 1 && read[0].children[0].name == "..\\..\\evil.dll", "a card's file name read as it is");
            check(importSaves(read, {}, mc0, "20261211-000004").failed == 1, "a card's file named to leave the folder refused");
            bool threw = false;
            try
            {
                writeSave(read[0], mc0);
            }
            catch (const CardError &)
            {
                threw = true;
            }
            check(threw && tree(tmp).size() == 5, "writeSave refuses it before writing");

            // A date no file takes.
            Entry dated = folder("DATED", {file("f", {1}, when)}, when);
            dated.modified.year = 65535;
            dated.children[0].modified.year = 1601;
            dated.children[0].modified.month = 13;
            check(importSaves({dated}, {}, mc0, "20261211-000005").imported == 1, "a save with dates out of range imported");
            const std::vector<SaveInfo> listed = listFolder(mc0);
            const auto good = std::find_if(listed.begin(), listed.end(), [](const SaveInfo &s) { return s.name == "GOOD"; });
            check(listed.size() == 2 && good != listed.end() && good->bytes == 1, "a folder listed without its bytes");
        }
        {
            // An import that cannot move the port's save aside leaves it; two saves of one name on the card.
            fs::create_directories(tmp / "sandbox" / "port" / "mc0.backup-20261211-000006" / "GOOD", ec);
            const Entry changed = folder("GOOD", {file("ok", {7, 7}, when)}, when);
            const ImportResult done = importSaves({changed}, {}, mc0, "20261211-000006");
            check(done.failed == 1 && done.imported == 0 && fs::file_size(mc0 / "GOOD" / "ok", ec) == 1 &&
                      !fs::exists(tmp / "sandbox" / "port" / "mc0.importing"),
                  "an import that cannot keep the port's save leaves it");
            const ImportResult twice = importSaves({changed, changed}, {}, mc0, "20261211-000007");
            check(twice.imported == 1 && twice.failed == 1 && fs::file_size(mc0 / "GOOD" / "ok", ec) == 2 &&
                      fs::file_size(tmp / "sandbox" / "port" / "mc0.backup-20261211-000007" / "GOOD" / "ok", ec) == 1,
                  "the second save of a name refused");
        }
        {
            // Exports that must leave the file as it is: a card with a broken chain, a card with no room, a file that
            // is no card (of a card's size or not).
            const auto bytesOf = [](const fs::path &p) {
                std::ifstream in(p, std::ios::binary);
                return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            };
            const auto write = [](const fs::path &p, const std::vector<uint8_t> &b) {
                std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
            };
            const auto exportRefused = [&](const fs::path &card) {
                const std::vector<uint8_t> before = bytesOf(card);
                bool threw = false;
                try
                {
                    exportSaves(mc0, card);
                }
                catch (const CardError &)
                {
                    threw = true;
                }
                return threw && bytesOf(card) == before && !fs::exists(card.string() + ".tmp") && !fs::exists(card.string() + ".bak");
            };
            std::vector<uint8_t> damaged = image;
            setFat(damaged, 6, kUsed | 6);
            write(tmp / "damaged.ps2", damaged);
            check(exportRefused(tmp / "damaged.ps2"), "a damaged card left as it is");
            write(tmp / "full.ps2", buildCard({folder("FULL", {file("f", std::vector<uint8_t>(size_t(kCluster) * 8128), when)}, when)}));
            check(exportRefused(tmp / "full.ps2"), "a card with no room left as it is");
            write(tmp / "big.ps2", std::vector<uint8_t>(kCardBytes + 528, 0xFF));
            check(exportRefused(tmp / "big.ps2"), "a file of another size left as it is");
            {
                std::ofstream sparse(tmp / "huge.ps2", std::ios::binary);
            }
            fs::resize_file(tmp / "huge.ps2", uintmax_t(64) << 20, ec);
            check(exportRefused(tmp / "huge.ps2"), "a huge file left as it is, unread");
            bool threw = false;
            try
            {
                readCardFile(tmp / "huge.ps2");
            }
            catch (const CardError &)
            {
                threw = true;
            }
            check(threw, "a huge file refused, unread");

            // A new card PCSX2 made (unformatted) takes the saves; a card without ECC keeps its form and its saves.
            write(tmp / "blank.ps2", std::vector<uint8_t>(kCardBytes, 0xFF));
            exportSaves(mc0, tmp / "blank.ps2");
            check(readCardFile(tmp / "blank.ps2").size() == 2 && fs::file_size(tmp / "blank.ps2.bak", ec) == kCardBytes, "an unformatted card takes the saves");
            write(tmp / "plain.ps2", buildCard(sample, false));
            exportSaves(mc0, tmp / "plain.ps2");
            check(fs::file_size(tmp / "plain.ps2", ec) == kCardBytesNoEcc && readCardFile(tmp / "plain.ps2").size() == 4 &&
                      bytesOf(tmp / "plain.ps2.bak") == buildCard(sample, false),
                  "an export to a card without ECC keeps its form");

            // A fragmented card keeps its own saves' bytes through an export.
            std::vector<uint8_t> card = image;
            for (uint32_t i = 0; i < kCluster; ++i)
                std::swap(*at(card, kData + 7, i), *at(card, kData + 8, i));
            setFat(card, 6, kUsed | 8);
            setFat(card, 8, kUsed | 7);
            setFat(card, 7, kUsed | 9);
            write(tmp / "fragmented.ps2", card);
            exportSaves(mc0, tmp / "fragmented.ps2");
            const std::vector<Entry> after = readCardFile(tmp / "fragmented.ps2");
            check(after.size() == 4 && same({after[0], after[1]}, sample), "a fragmented card's saves kept through an export");

            // A folder holding more than a card.
            write(mc0 / "GOOD" / "toobig", std::vector<uint8_t>(size_t(kCluster) * 8136));
            threw = false;
            try
            {
                readFolder(mc0);
            }
            catch (const CardError &)
            {
                threw = true;
            }
            check(threw, "a folder with more than a card holds refused");
        }
        fs::remove_all(tmp, ec);

        // Cards with random bytes changed where the layout lives (the superblock, the FATs, the folders): read or
        // refused, and what is read is imported into the folder or refused, never written elsewhere.
        {
            fs::create_directories(mc0, ec);
            const std::vector<uint8_t> small = buildCard({folder("SMALL-1", {file("a", bytes(1500, 5), when), file("b", bytes(40, 6), when)}, when),
                                                          folder("SMALL-2", {file("c", bytes(2100, 7), when)}, when)});
            std::mt19937 random(319);
            const uint32_t edges[] = {0, 1, 2, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFFFE, 8135, 8192, 4096, 0x8427, 0x8417};
            unsigned read = 0;
            for (int round = 0; round < 300; ++round)
            {
                std::vector<uint8_t> card = small;
                const int changes = 1 + int(random() % 6);
                for (int i = 0; i < changes; ++i)
                {
                    const uint32_t c = random() % 3 == 0 ? random() % 41 : kData + random() % 10;
                    const uint32_t offset = (random() % 256) * 4;
                    if (random() % 2)
                        put32(card, c, offset, edges[random() % std::size(edges)]);
                    else
                        *at(card, c, offset + random() % 4) = uint8_t(random());
                }
                try
                {
                    const std::vector<Entry> saves = readCard(card);
                    ++read;
                    importSaves(saves, {}, mc0, "20261211-0001" + std::to_string(round));
                }
                catch (const CardError &)
                {
                }
            }
            bool inside = true;
            for (const std::string &path : tree(tmp))
                inside &= path == "sandbox" || path == "sandbox/port" || path.rfind("sandbox/port/mc0", 0) == 0;
            check(inside && read > 0, "changed cards read or refused, nothing written outside the folder");
            fs::remove_all(tmp, ec);
        }
    }
}

int main(int argc, char **argv)
{
    // The ECC: an empty chunk's, and one with a single odd byte at index 5.
    {
        uint8_t chunk[128] = {}, out[3];
        chunkEcc(chunk, out);
        check(out[0] == 0x77 && out[1] == 0x7F && out[2] == 0x7F, "an empty chunk's ECC");
        chunk[5] = 0x01;
        chunkEcc(chunk, out);
        check(out[0] == 0x70 && out[1] == 0x05 && out[2] == 0x7A, "a one-byte chunk's ECC");
    }

    McDate when;
    when.year = 2026;
    when.month = 12;
    when.day = 6;
    when.hour = 3;
    when.minute = 0;
    when.second = 8;
    std::vector<uint8_t> icon(1024);
    for (size_t i = 0; i < icon.size(); ++i)
        icon[i] = uint8_t(i);
    const std::vector<Entry> sample = {
        folder("BESAMPLE-00001",
               {file("icon.sys", icon, when), file("normal.ico", bytes(26802, 1), when), file("BESAMPLE-00001", bytes(273408, 2), when)},
               when),
        folder("BESAMPLE-00002", {file("empty", {}, when), folder("sub", {file("deep", std::vector<uint8_t>(3000, 'x'), when)}, when)},
               when),
    };

    const std::vector<uint8_t> image = buildCard(sample);
    check(image.size() == kCardBytes, "a card's size");
    std::vector<uint32_t> bad;
    const std::vector<Entry> read = readCard(image, &bad);
    check(bad.empty(), "a built card's ECC");
    check(same(read, sample), "a built card read back");
    check(!read.empty() && read[0].name == "BESAMPLE-00001" && read[0].children.size() == 3 && read[0].children[0].name == "icon.sys",
          "the card's order");
    check(!read.empty() && dateText(read[0].modified) == "2026-12-06 03:00", "a save's date");
    check(!read.empty() && hostTime(read[0].modified) == std::time_t(1796493608), "a save's date on the host's clock");
    check(buildCard(read) == image, "the same saves, the same card");
    {
        // A folder's "." holds its parent's first cluster and its own entry there: the second save's folder is clusters
        // 300 and 301 (the root's fourth entry), its "sub" 302 and 303 (its own fourth).
        std::vector<uint8_t> card = image;
        const auto word = [&](uint32_t c, uint32_t offset) {
            const uint8_t *p = at(card, c, offset);
            return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
        };
        check(word(kData + 300, 0x10) == 0 && word(kData + 300, 0x14) == 3 && word(kData + 302, 0x10) == 300 && word(kData + 302, 0x14) == 3,
              "a folder's own entry");
    }

    const fs::path tmp = fs::temp_directory_path() / "bozo-mc-image-tests";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp / "port", ec);
    {
        // A card's saves into a port's card folder and back.
        const fs::path mc0 = tmp / "port" / "mc0";
        importSaves(read, {}, mc0, "20261211-000000");
        const std::vector<Entry> again = readFolder(mc0);
        check(same(again, sample), "card to folder and back");
        check(!again.empty() && dateText(again[0].modified) == "2026-12-06 03:00", "a save's date through a folder");
        check(buildCard(again) == buildCard(readFolder(mc0)), "the same folder, the same card");

        // An import of a save already there: the old one moved aside.
        std::vector<Entry> changed = {read[0]};
        changed[0].children[1].data = bytes(26802, 3);
        const ImportResult done = importSaves(changed, {"BESAMPLE-00001"}, mc0, "20261211-000001");
        check(done.lines.size() == 2 && done.imported == 1 && done.failed == 0, "an import's lines");
        const fs::path backup = tmp / "port" / "mc0.backup-20261211-000001" / "BESAMPLE-00001" / "normal.ico";
        check(fs::file_size(backup, ec) == 26802 && !fs::exists(tmp / "port" / "mc0.importing"), "the replaced save kept");
        check(same(readFolder(mc0), {changed[0], read[1]}), "the imported save in place");

        // An export to a new card, then added to a card holding another game's save.
        const fs::path card = tmp / "card.ps2";
        exportSaves(mc0, card);
        check(same(readCardFile(card), {changed[0], read[1]}), "an export to a new card");
        Entry other = folder("BASLUS-99999", {file("data", bytes(5000, 4), when)}, when);
        {
            const std::vector<uint8_t> otherCard = buildCard({other, read[1]});
            std::ofstream(card, std::ios::binary).write(reinterpret_cast<const char *>(otherCard.data()), otherCard.size());
        }
        exportSaves(mc0, card);
        check(same(readCardFile(card), {other, changed[0], read[1]}), "an export added to a card's own saves");
        check(same(readCardFile(card.string() + ".bak"), {other, read[1]}), "the card kept as .bak");

        // A file that is not a card is not overwritten.
        const fs::path text = tmp / "notes.ps2";
        std::ofstream(text) << "not a card";
        bool refused = false;
        try
        {
            exportSaves(mc0, text);
        }
        catch (const CardError &)
        {
            refused = true;
        }
        check(refused && fs::file_size(text, ec) == 10, "a file that is not a card kept");
    }
    fs::remove_all(tmp, ec);

    {
        bool refused = false;
        try
        {
            buildCard({folder("BIG", {file("f", std::vector<uint8_t>(size_t(kCluster) * 8135), when)}, when)});
        }
        catch (const CardError &)
        {
            refused = true;
        }
        check(refused, "saves too large for a card refused");
    }
    hostile(sample, image, when);
    check(productCode("SCES_533.12") == "SCES-53312" && productCode("SLUS_212.16") == "SLUS-21216" && productCode("main.elf").empty(),
          "a boot ELF's product code");

    if (argc > 1)
        realCard(argv[1]);

    std::printf(g_failures ? "%d failure(s)\n" : "mc_image: all passed\n", g_failures);
    return g_failures ? 1 : 0;
}

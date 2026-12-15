// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// PS2 memory card images and a port's card folders (bozo/libs/mc_image.h, libraries.md section 7.1).
#include "bozo/libs/mc_image.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <set>
#include <system_error>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace bozo::libs::mcimage
{
    namespace fs = std::filesystem;

    namespace
    {
        constexpr uint32_t kPagesPerBlock = 16;
        constexpr char kMagic[] = "Sony PS2 Memory Card Format ";
        constexpr char kVersion[] = "1.2.0.0";
        // A newly formatted card's layout: the indirect FAT cluster (8) lists the 32 FAT clusters (9 to 40); files from
        // cluster 41 (alloc_offset) on, 8135 clusters (alloc_end); the last two blocks are the backup blocks (1022
        // erased, 1023 zero).
        constexpr uint32_t kIfcCluster = 8, kFirstFat = 9, kFatClusters = 32;
        constexpr uint32_t kAllocOffset = 41, kAllocEnd = 8135;
        constexpr uint32_t kBackupBlock1 = 1023, kBackupBlock2 = 1022;
        constexpr uint8_t kCardType = 2, kCardFlags = 0x2B;

        constexpr uint32_t kFatFree = 0x7FFFFFFF, kFatLast = 0xFFFFFFFF, kFatUsed = 0x80000000;
        constexpr uint16_t kModeDir = 0x0020, kModeExists = 0x8000;
        constexpr uint16_t kDirMode = 0x8427, kFileMode = 0x8417, kRootParentMode = 0xA426;

        uint16_t get16(const uint8_t *p) { return uint16_t(p[0] | p[1] << 8); }
        uint32_t get32(const uint8_t *p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
        void put16(uint8_t *p, uint16_t v)
        {
            p[0] = uint8_t(v);
            p[1] = uint8_t(v >> 8);
        }
        void put32(uint8_t *p, uint32_t v)
        {
            for (int i = 0; i < 4; ++i)
                p[i] = uint8_t(v >> (8 * i));
        }

        // ECC: column parity bits 0, 1, 2 are the parities of the byte's bits (0, 2, 4, 6), (0, 1, 4, 5), (0, 1, 2, 3)
        // over the chunk, bits 4, 5, 6 those of (1, 3, 5, 7), (2, 3, 6, 7), (4, 5, 6, 7); the line parities xor the
        // indices of the bytes with an odd number of set bits, inverted (line 0) and as they are (line 1). All three
        // start at 0x77, 0x7F, 0x7F.
        struct EccTables
        {
            std::array<uint8_t, 256> column{}, odd{};
            EccTables()
            {
                const auto parity = [](unsigned v) { return uint8_t(std::popcount(v) & 1); };
                for (unsigned c = 0; c < 256; ++c)
                {
                    column[c] = uint8_t(parity(c & 0x55) | parity(c & 0x33) << 1 | parity(c & 0x0F) << 2 | parity(c & 0xAA) << 4 |
                                        parity(c & 0xCC) << 5 | parity(c & 0xF0) << 6);
                    odd[c] = parity(c);
                }
            }
        };
        const EccTables &ecc()
        {
            static const EccTables tables;
            return tables;
        }

        // Card dates: the console's clock, Japan time (UTC+9).
        constexpr std::chrono::hours kJapan{9};

        std::chrono::sys_seconds toSys(const McDate &d)
        {
            using namespace std::chrono;
            // A date no host file takes (a card's bytes are anyone's): 2000-01-01.
            const year_month_day ymd{year{d.year}, month{d.month}, day{d.day}};
            if (!ymd.ok() || d.year < 1980 || d.year > 2099 || d.hour > 23 || d.minute > 59 || d.second > 59)
                return sys_days(year{2000} / January / 1) - kJapan;
            return sys_days(ymd) + hours(d.hour) + minutes(d.minute) + seconds(d.second) - kJapan;
        }

        McDate fromSys(std::chrono::sys_seconds t)
        {
            using namespace std::chrono;
            const sys_seconds local = t + kJapan;
            const sys_days days = floor<std::chrono::days>(local);
            const year_month_day ymd{days};
            const hh_mm_ss<seconds> hms{local - days};
            McDate d;
            d.year = uint16_t(int(ymd.year()));
            d.month = uint8_t(unsigned(ymd.month()));
            d.day = uint8_t(unsigned(ymd.day()));
            d.hour = uint8_t(hms.hours().count());
            d.minute = uint8_t(hms.minutes().count());
            d.second = uint8_t(hms.seconds().count());
            return d;
        }

        McDate fileDate(const fs::path &p)
        {
            std::error_code ec;
            const fs::file_time_type t = fs::last_write_time(p, ec);
            if (ec)
                return nowOnCard();
            return fromSys(std::chrono::floor<std::chrono::seconds>(std::chrono::file_clock::to_sys(t)));
        }

        void setFileDate(const fs::path &p, const McDate &d)
        {
#ifdef _WIN32
            // A folder's too (the C library's time setting opens files only): FILE_FLAG_BACKUP_SEMANTICS.
            const HANDLE h = CreateFileW(p.wstring().c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                         nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
            if (h == INVALID_HANDLE_VALUE)
                return;
            // 100 ns units since 1601-01-01.
            const uint64_t ticks = (uint64_t(toSys(d).time_since_epoch().count()) + 11644473600ull) * 10000000ull;
            FILETIME written;
            written.dwLowDateTime = DWORD(ticks);
            written.dwHighDateTime = DWORD(ticks >> 32);
            SetFileTime(h, nullptr, nullptr, &written);
            CloseHandle(h);
#else
            std::error_code ec;
            fs::last_write_time(p, std::chrono::file_clock::from_sys(toSys(d)), ec);
#endif
        }

        // As McCard orders a kept card's files: the creation time where the host keeps one, else the write time.
        int64_t creationTime(const fs::path &p)
        {
#ifdef _WIN32
            WIN32_FILE_ATTRIBUTE_DATA data;
            if (GetFileAttributesExW(p.wstring().c_str(), GetFileExInfoStandard, &data))
                return static_cast<int64_t>(uint64_t(data.ftCreationTime.dwHighDateTime) << 32 | data.ftCreationTime.dwLowDateTime);
#endif
            std::error_code ec;
            return static_cast<int64_t>(fs::last_write_time(p, ec).time_since_epoch().count());
        }

        void readDate(const uint8_t *p, McDate &d)
        {
            d.second = p[1];
            d.minute = p[2];
            d.hour = p[3];
            d.day = p[4];
            d.month = p[5];
            d.year = get16(p + 6);
        }

        void writeDate(uint8_t *p, const McDate &d)
        {
            p[0] = 0;
            p[1] = d.second;
            p[2] = d.minute;
            p[3] = d.hour;
            p[4] = d.day;
            p[5] = d.month;
            put16(p + 6, d.year);
        }

        // A name a card's directory entry holds (32 bytes with its end).
        bool cardName(const std::string &name)
        {
            return !name.empty() && name != "." && name != ".." && name.size() <= 31 && name.find('/') == std::string::npos &&
                   name.find('\0') == std::string::npos;
        }

        std::string lowered(std::string name)
        {
            for (char &c : name)
                if (c >= 'A' && c <= 'Z')
                    c = char(c - 'A' + 'a');
            return name;
        }

        // Every name of a save's tree, before any of it is written.
        void checkHostNames(const Entry &entry, int depth = 0)
        {
            if (!hostName(entry.name))
                throw CardError("a name a host folder cannot take: " + nameText(entry.name));
            if (depth > 8)
                throw CardError("folders nested too deep");
            std::set<std::string> names;
            for (const Entry &child : entry.children)
            {
                checkHostNames(child, depth + 1);
                if (!names.insert(lowered(child.name)).second)
                    throw CardError("two entries named " + nameText(child.name) + " in " + nameText(entry.name));
            }
        }

        // A file's bytes, `most` at most (checked before it is read: the file may be anything).
        std::vector<uint8_t> readFile(const fs::path &path, uint64_t most)
        {
            std::error_code ec;
            const uintmax_t size = fs::file_size(path, ec);
            if (ec)
                throw CardError(path.string() + ": cannot be read");
            if (size > most)
                throw CardError(path.string() + ": " + std::to_string(size) + " bytes, more than a card holds");
            std::ifstream in(path, std::ios::binary);
            if (!in)
                throw CardError(path.string() + ": cannot be read");
            std::vector<uint8_t> out(static_cast<size_t>(size));
            in.read(reinterpret_cast<char *>(out.data()), static_cast<std::streamsize>(out.size()));
            out.resize(static_cast<size_t>(std::max<std::streamsize>(0, in.gcount())));
            return out;
        }

        void writeFile(const fs::path &path, const std::vector<uint8_t> &bytes)
        {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            out.close();
            if (!out)
                throw CardError(path.string() + ": cannot be written");
        }
    }

    std::string nameText(const std::string &name)
    {
        std::string out = name.substr(0, 32);
        for (char &c : out)
            if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7E)
                c = '?';
        return out;
    }

    uint64_t Entry::size() const
    {
        if (!directory)
            return data.size();
        uint64_t total = 0;
        for (const Entry &c : children)
            total += c.size();
        return total;
    }

    void chunkEcc(const uint8_t *chunk, uint8_t out[3])
    {
        const EccTables &t = ecc();
        uint8_t column = 0x77, line0 = 0x7F, line1 = 0x7F;
        for (unsigned i = 0; i < 128; ++i)
        {
            column ^= t.column[chunk[i]];
            if (t.odd[chunk[i]])
            {
                line0 ^= uint8_t(~i & 0x7F);
                line1 ^= uint8_t(i);
            }
        }
        out[0] = column;
        out[1] = line0 & 0x7F;
        out[2] = line1 & 0x7F;
    }

    void pageSpare(const uint8_t *page, uint8_t out[kSpare])
    {
        for (unsigned i = 0; i < 4; ++i)
            chunkEcc(page + i * 128, out + i * 3);
        std::memset(out + 12, 0, 4);
    }

    // ---- Reading a card ----

    std::vector<Entry> readCard(const std::vector<uint8_t> &raw, std::vector<uint32_t> *badPages)
    {
        if (raw.size() != kCardBytes && raw.size() != kCardBytesNoEcc)
            throw CardError(std::to_string(raw.size()) + " bytes: not an 8 MB card (" + std::to_string(kCardBytes) +
                            " bytes with its ECC, " + std::to_string(kCardBytesNoEcc) + " without)");
        const bool hasEcc = raw.size() == kCardBytes;
        const size_t stride = hasEcc ? kRawPage : kPage;
        const auto page = [&](uint32_t n) { return raw.data() + size_t(n) * stride; };

        if (badPages)
            badPages->clear();
        if (badPages && hasEcc)
        {
            uint8_t spare[kSpare];
            static const std::array<uint8_t, kSpare> erased = [] { std::array<uint8_t, kSpare> a; a.fill(0xFF); return a; }();
            for (uint32_t n = 2; n < kClusters * kPagesPerCluster; ++n)
            {
                const uint8_t *stored = page(n) + kPage;
                if (std::memcmp(stored, erased.data(), kSpare) == 0)
                    continue;
                pageSpare(page(n), spare);
                if (std::memcmp(stored, spare, 12) != 0)
                    badPages->push_back(n);
            }
        }

        const uint8_t *super = page(0);
        if (!formatted(raw))
            throw CardError("not a formatted PS2 card (no superblock)");
        if (get16(super + 0x28) != kPage || get16(super + 0x2A) != kPagesPerCluster)
            throw CardError("pages of another size: not supported");
        const uint32_t allocOffset = get32(super + 0x34), allocEnd = get32(super + 0x38), rootCluster = get32(super + 0x3C);
        if (allocOffset >= kClusters || allocEnd > kClusters - allocOffset)
            throw CardError("a superblock out of bounds");

        // A cluster's 1 KB (its two pages' data).
        std::vector<uint8_t> buffer(kCluster);
        const auto cluster = [&](uint32_t c) -> const std::vector<uint8_t> & {
            if (c >= kClusters)
                throw CardError("a cluster past the card");
            std::memcpy(buffer.data(), page(c * 2), kPage);
            std::memcpy(buffer.data() + kPage, page(c * 2 + 1), kPage);
            return buffer;
        };

        std::vector<uint32_t> ifc;
        for (unsigned i = 0; i < 32; ++i)
            if (const uint32_t c = get32(super + 0x50 + i * 4); c != 0 && c != kFatLast)
                ifc.push_back(c);
        if (ifc.empty())
            ifc.push_back(kIfcCluster);
        std::vector<uint32_t> fatClusters;
        for (const uint32_t c : ifc)
        {
            const std::vector<uint8_t> &b = cluster(c);
            for (unsigned i = 0; i < 256; ++i)
                if (const uint32_t f = get32(b.data() + i * 4); f != kFatLast)
                    fatClusters.push_back(f);
        }
        const auto fat = [&](uint32_t n) {
            if (n / 256 >= fatClusters.size())
                throw CardError("a FAT entry past the FAT");
            return get32(cluster(fatClusters[n / 256]).data() + (n % 256) * 4);
        };
        // A cluster belongs to one entry: a chain that loops, two entries sharing clusters or a folder holding itself
        // stop here, which bounds what a card can make this read (its clusters once, 2 entries a cluster).
        std::vector<bool> claimed(allocEnd, false);
        const auto readBytes = [&](uint32_t first, uint64_t length) {
            std::vector<uint8_t> out;
            for (uint32_t c = first; out.size() < length;)
            {
                if (c >= allocEnd)
                    throw CardError("a broken cluster chain");
                if (claimed[c])
                    throw CardError("a cluster used twice");
                claimed[c] = true;
                const std::vector<uint8_t> &b = cluster(allocOffset + c);
                out.insert(out.end(), b.begin(), b.end());
                const uint32_t next = fat(c);
                if (next == kFatLast)
                    break;
                if (!(next & kFatUsed))
                    throw CardError("a cluster chain running into a free cluster");
                c = next & 0x7FFFFFFF;
            }
            if (out.size() < length)
                throw CardError("a file longer than its clusters");
            out.resize(length);
            return out;
        };

        std::function<std::vector<Entry>(uint32_t, uint32_t, int)> walk = [&](uint32_t first, uint32_t count, int depth) {
            if (count > 4096)
                throw CardError("a folder with too many entries");
            const std::vector<uint8_t> dir = readBytes(first, uint64_t(count) * 512);
            std::vector<Entry> out;
            for (uint32_t i = 2; i < count; ++i)
            {
                const uint8_t *e = dir.data() + i * 512;
                const uint16_t mode = get16(e);
                if (!(mode & kModeExists))
                    continue;
                Entry entry;
                entry.mode = mode;
                entry.directory = (mode & kModeDir) != 0;
                const uint32_t length = get32(e + 4);
                readDate(e + 8, entry.created);
                readDate(e + 0x18, entry.modified);
                entry.attributes = get32(e + 0x20);
                const char *name = reinterpret_cast<const char *>(e + 0x40);
                entry.name.assign(name, strnlen(name, 32));
                const uint32_t firstCluster = get32(e + 0x10);
                if (entry.directory)
                {
                    if (depth > 8)
                        throw CardError("folders nested too deep");
                    if (length > 2)
                        entry.children = walk(firstCluster, length, depth + 1);
                }
                else if (length)
                    entry.data = readBytes(firstCluster, length);
                out.push_back(std::move(entry));
            }
            return out;
        };
        if (rootCluster >= allocEnd)
            throw CardError("a superblock out of bounds");
        const uint32_t rootCount = get32(cluster(allocOffset + rootCluster).data() + 4);
        return walk(rootCluster, rootCount, 0);
    }

    bool formatted(const std::vector<uint8_t> &image)
    {
        return image.size() >= sizeof kMagic - 1 && std::memcmp(image.data(), kMagic, sizeof kMagic - 1) == 0;
    }

    std::vector<Entry> readCardFile(const fs::path &path)
    {
        try
        {
            return readCard(readFile(path, kCardBytes));
        }
        catch (const CardError &e)
        {
            throw CardError(path.filename().string() + ": " + e.what());
        }
    }

    // ---- Writing a card ----

    std::vector<uint8_t> buildCard(const std::vector<Entry> &saves, bool withEcc)
    {
        std::vector<uint8_t> data(size_t(kClusters) * kCluster, 0); // the clusters' bytes, without the spare bytes
        std::vector<uint32_t> fatTable(kFatClusters * 256, kFatLast);
        std::fill(fatTable.begin(), fatTable.begin() + kAllocEnd, kFatFree);
        uint32_t nextFree = 0;

        // `bytes` given clusters of their own (at least one); their first, relative to alloc_offset.
        const auto allocate = [&](const uint8_t *bytes, size_t length) {
            const uint32_t count = std::max<uint32_t>(1, uint32_t((length + kCluster - 1) / kCluster));
            if (uint64_t(nextFree) + count > kAllocEnd)
                throw CardError("the saves do not fit on an 8 MB card");
            const uint32_t first = nextFree;
            nextFree += count;
            if (bytes && length)
                std::memcpy(data.data() + size_t(kAllocOffset + first) * kCluster, bytes, length);
            for (uint32_t i = 0; i < count; ++i)
                fatTable[first + i] = i == count - 1 ? kFatLast : kFatUsed | (first + i + 1);
            return first;
        };
        const auto dirEntry = [](uint8_t *e, uint16_t mode, uint32_t length, uint32_t first, uint32_t parentIndex,
                                 const std::string &name, const McDate &created, const McDate &modified, uint32_t attributes) {
            put16(e, mode);
            put32(e + 4, length);
            writeDate(e + 8, created);
            put32(e + 0x10, first);
            put32(e + 0x14, parentIndex);
            writeDate(e + 0x18, modified);
            put32(e + 0x20, attributes);
            std::memcpy(e + 0x40, name.data(), std::min<size_t>(name.size(), 31));
        };

        // A folder's entries (".", "..", then its children) written from cluster `first` (reserved by the caller). Its
        // "." names its place: its parent's first cluster and its own entry there.
        std::function<void(const std::vector<Entry> &, const McDate &, const McDate &, uint32_t, uint32_t, uint16_t, uint32_t)> writeDir =
            [&](const std::vector<Entry> &children, const McDate &created, const McDate &modified, uint32_t parentFirst, uint32_t ownIndex,
                uint16_t parentMode, uint32_t first) {
                std::vector<uint8_t> entries((children.size() + 2) * 512, 0);
                dirEntry(entries.data(), kDirMode, 0, parentFirst, ownIndex, ".", created, modified, 0);
                dirEntry(entries.data() + 512, parentMode, 0, 0, 0, "..", created, modified, 0);
                uint32_t index = 2;
                for (const Entry &child : children)
                {
                    uint8_t *e = entries.data() + size_t(index) * 512;
                    if (!cardName(child.name))
                        throw CardError("a name a card cannot take: " + nameText(child.name));
                    if (child.directory)
                    {
                        const uint32_t count = uint32_t(child.children.size() + 2);
                        const uint32_t childFirst = allocate(nullptr, size_t(count) * 512);
                        writeDir(child.children, child.created, child.modified, first, index, kDirMode, childFirst);
                        dirEntry(e, child.mode ? child.mode : kDirMode, count, childFirst, 0, child.name, child.created, child.modified,
                                 child.attributes);
                    }
                    else
                    {
                        const uint32_t childFirst = child.data.empty() ? kFatLast : allocate(child.data.data(), child.data.size());
                        dirEntry(e, child.mode ? child.mode : kFileMode, uint32_t(child.data.size()), childFirst, 0, child.name,
                                 child.created, child.modified, child.attributes);
                    }
                    ++index;
                }
                // Its clusters were reserved consecutively by the caller.
                std::memcpy(data.data() + size_t(kAllocOffset + first) * kCluster, entries.data(), entries.size());
            };

        // The root's dates: the latest save's (a card built from the same saves is the same bytes), now without one.
        McDate now = nowOnCard();
        if (!saves.empty())
        {
            now = saves.front().modified;
            for (const Entry &s : saves)
                if (toSys(s.modified) > toSys(now))
                    now = s.modified;
        }
        const uint32_t rootCount = uint32_t(saves.size() + 2);
        const uint32_t rootFirst = allocate(nullptr, size_t(rootCount) * 512);
        writeDir(saves, now, now, 0, 0, kRootParentMode, rootFirst);
        uint8_t *root = data.data() + size_t(kAllocOffset + rootFirst) * kCluster;
        std::memset(root, 0, 512);
        dirEntry(root, kDirMode, rootCount, 0, 0, ".", now, now, 0);

        // The superblock (cluster 0), the indirect FAT cluster, the FAT.
        uint8_t *sb = data.data();
        std::memcpy(sb, kMagic, sizeof kMagic - 1);
        std::memcpy(sb + sizeof kMagic - 1, kVersion, sizeof kVersion - 1);
        put16(sb + 0x28, kPage);
        put16(sb + 0x2A, kPagesPerCluster);
        put16(sb + 0x2C, kPagesPerBlock);
        put16(sb + 0x2E, 0xFF00);
        put32(sb + 0x30, kClusters);
        put32(sb + 0x34, kAllocOffset);
        put32(sb + 0x38, kAllocEnd);
        put32(sb + 0x3C, 0);
        put32(sb + 0x40, kBackupBlock1);
        put32(sb + 0x44, kBackupBlock2);
        put32(sb + 0x50, kIfcCluster);
        std::memset(sb + 0xD0, 0xFF, 32 * 4);
        sb[0x150] = kCardType;
        sb[0x151] = kCardFlags;
        uint8_t *ifc = data.data() + size_t(kIfcCluster) * kCluster;
        for (uint32_t i = 0; i < 256; ++i)
            put32(ifc + i * 4, i < kFatClusters ? kFirstFat + i : kFatLast);
        for (uint32_t i = 0; i < kFatClusters * 256; ++i)
            put32(data.data() + size_t(kFirstFat + i / 256) * kCluster + (i % 256) * 4, fatTable[i]);

        // The pages with their spare bytes; the second backup block erased.
        if (!withEcc)
        {
            std::memset(data.data() + size_t(kBackupBlock2) * kPagesPerBlock * kPage, 0xFF, size_t(kPagesPerBlock) * kPage);
            return data;
        }
        std::vector<uint8_t> out(kCardBytes);
        uint8_t zeroSpare[kSpare];
        {
            const std::vector<uint8_t> zero(kPage, 0);
            pageSpare(zero.data(), zeroSpare);
        }
        const uint32_t erasedFirst = kBackupBlock2 * kPagesPerBlock, erasedEnd = erasedFirst + kPagesPerBlock;
        for (uint32_t n = 0; n < kClusters * kPagesPerCluster; ++n)
        {
            uint8_t *o = out.data() + size_t(n) * kRawPage;
            if (n >= erasedFirst && n < erasedEnd)
            {
                std::memset(o, 0xFF, kRawPage);
                continue;
            }
            const uint8_t *p = data.data() + size_t(n) * kPage;
            std::memcpy(o, p, kPage);
            if (std::all_of(p, p + kPage, [](uint8_t b) { return b == 0; }))
                std::memcpy(o + kPage, zeroSpare, kSpare);
            else
                pageSpare(p, o + kPage);
        }
        return out;
    }

    // ---- A port's card folder ----

    namespace
    {
        constexpr uint64_t kFolderBytes = uint64_t(kAllocEnd) * kCluster;
        constexpr size_t kFolderEntries = size_t(kAllocEnd) * 2;

        struct Found
        {
            fs::path path;
            std::string name;
            int64_t created = 0;
            bool directory = false;
        };

        // A folder's files and folders in McCard's order (anything else it holds left out).
        std::vector<Found> scan(const fs::path &dir)
        {
            std::vector<Found> found;
            std::error_code ec;
            for (fs::directory_iterator it(dir, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
            {
                std::error_code kind;
                const bool directory = it->is_directory(kind);
                if (!directory && !it->is_regular_file(kind))
                    continue;
                if (found.size() >= kFolderEntries)
                    throw CardError(dir.string() + ": more entries than a card holds");
                found.push_back({it->path(), it->path().filename().string(), creationTime(it->path()), directory});
            }
            std::stable_sort(found.begin(), found.end(), [](const Found &a, const Found &b) {
                return a.created != b.created ? a.created < b.created : a.name < b.name;
            });
            return found;
        }
    }

    std::vector<Entry> readFolder(const fs::path &folder)
    {
        uint64_t bytes = 0;
        size_t entries = 0;
        std::function<std::vector<Entry>(const fs::path &, int)> walk = [&](const fs::path &dir, int depth) {
            if (depth > 8)
                throw CardError(dir.string() + ": folders nested too deep");
            std::vector<Entry> out;
            for (const Found &f : scan(dir))
            {
                if (++entries > kFolderEntries)
                    throw CardError(folder.string() + ": more entries than a card holds");
                Entry e;
                e.name = f.name;
                e.directory = f.directory;
                e.created = e.modified = fileDate(f.path);
                if (f.directory)
                    e.children = walk(f.path, depth + 1);
                else
                {
                    e.data = readFile(f.path, kFolderBytes - bytes);
                    bytes += e.data.size();
                }
                out.push_back(std::move(e));
            }
            return out;
        };
        std::error_code ec;
        if (!fs::is_directory(folder, ec))
            return {};
        return walk(folder, 0);
    }

    std::vector<SaveInfo> listFolder(const fs::path &folder)
    {
        size_t entries = 0;
        std::function<uint64_t(const fs::path &, int)> bytesOf = [&](const fs::path &dir, int depth) {
            uint64_t total = 0;
            if (depth > 8)
                return total;
            for (const Found &f : scan(dir))
            {
                if (++entries > kFolderEntries)
                    throw CardError(folder.string() + ": more entries than a card holds");
                std::error_code ec;
                if (f.directory)
                    total += bytesOf(f.path, depth + 1);
                else if (const uintmax_t size = fs::file_size(f.path, ec); !ec)
                    total += size;
            }
            return total;
        };
        std::vector<SaveInfo> out;
        std::error_code ec;
        if (!fs::is_directory(folder, ec))
            return out;
        for (const Found &f : scan(folder))
        {
            ++entries;
            SaveInfo info;
            info.name = f.name;
            info.modified = fileDate(f.path);
            if (f.directory)
                info.bytes = bytesOf(f.path, 1);
            else if (const uintmax_t size = fs::file_size(f.path, ec); !ec)
                info.bytes = size;
            out.push_back(std::move(info));
        }
        return out;
    }

    bool hostName(const std::string &name)
    {
        if (!cardName(name) || name.front() == ' ' || name.back() == ' ' || name.back() == '.')
            return false;
        for (const char c : name)
            if (c < 0x20 || c > 0x7E || std::strchr("\\/:*?\"<>|", c))
                return false;
        // A Windows device's name, whatever follows its first dot: "NUL", "con.sys", "COM1.dat".
        const std::string stem = lowered(name.substr(0, name.find('.')));
        static const char *const devices[] = {"con", "prn", "aux", "nul", "conin$", "conout$", "clock$"};
        for (const char *device : devices)
            if (stem == device)
                return false;
        return !(stem.size() == 4 && (stem.rfind("com", 0) == 0 || stem.rfind("lpt", 0) == 0) && stem[3] >= '0' && stem[3] <= '9');
    }

    namespace
    {
        void writeTree(const Entry &save, const fs::path &folder)
        {
            const fs::path path = folder / save.name;
            std::error_code ec;
            if (save.directory)
            {
                fs::create_directories(path, ec);
                if (ec)
                    throw CardError(path.string() + ": " + ec.message());
                for (const Entry &child : save.children) // in the card's order (a Windows host keeps it as creation times)
                    writeTree(child, path);
            }
            else
                writeFile(path, save.data);
            setFileDate(path, save.modified);
        }
    }

    void writeSave(const Entry &save, const fs::path &folder)
    {
        checkHostNames(save);
        writeTree(save, folder);
    }

    ImportResult importSaves(const std::vector<Entry> &cardSaves, const std::vector<std::string> &names, const fs::path &folder,
                             const std::string &stamp)
    {
        ImportResult result;
        std::error_code ec;
        fs::create_directories(folder, ec);
        if (!fs::is_directory(folder, ec))
            throw CardError(folder.string() + ": no such folder, and it cannot be made");
        const fs::path parent = folder.parent_path(), base = folder.filename();
        const fs::path backup = parent / (base.string() + ".backup-" + stamp);
        const fs::path staging = parent / (base.string() + ".importing");
        std::set<std::string> taken;
        for (const Entry &save : cardSaves)
        {
            if (!names.empty() && std::find(names.begin(), names.end(), save.name) == names.end())
                continue;
            const std::string name = nameText(save.name);
            try
            {
                if (!taken.insert(lowered(save.name)).second)
                    throw CardError("the card has two saves of this name");
                // Written whole beside the card's folder first, then moved in: a failure leaves the card as it was.
                fs::remove_all(staging, ec);
                fs::create_directories(staging, ec);
                if (ec)
                    throw CardError(staging.string() + ": " + ec.message());
                writeSave(save, staging);
                const fs::path target = folder / save.name, kept = backup / save.name;
                const bool replaces = fs::exists(fs::symlink_status(target, ec));
                if (replaces)
                {
                    fs::create_directories(backup, ec);
                    if (fs::exists(fs::symlink_status(kept, ec)))
                        throw CardError(kept.string() + " is there already");
                    fs::rename(target, kept, ec);
                    if (ec)
                        throw CardError("the port's save cannot be moved aside: " + ec.message());
                }
                fs::rename(staging / save.name, target, ec);
                if (ec)
                {
                    const std::string why = ec.message();
                    if (replaces)
                    {
                        fs::rename(kept, target, ec);
                        if (ec)
                            throw CardError(why + "; the port's save is now in " + backup.string());
                    }
                    throw CardError(why);
                }
                if (replaces)
                    result.lines.push_back("The port's " + name + " moved to " + backup.string());
                result.lines.push_back("Imported " + name);
                ++result.imported;
            }
            catch (const std::exception &e)
            {
                result.lines.push_back(name + " not imported: " + e.what());
                ++result.failed;
            }
        }
        fs::remove_all(staging, ec);
        fs::remove(backup, ec); // (made for a save that then stayed: empty)
        return result;
    }

    std::vector<std::string> exportSaves(const fs::path &folder, const fs::path &card)
    {
        std::vector<Entry> saves = readFolder(folder);
        if (saves.empty())
            throw CardError("no saves in " + folder.string());
        std::vector<std::string> written;
        for (const Entry &s : saves)
            written.push_back(s.name);
        std::error_code ec;
        bool withEcc = true;
        const bool existed = fs::exists(card, ec);
        if (existed)
        {
            // A card's size, or it is some other file: left as it is, unread.
            const uintmax_t size = fs::file_size(card, ec);
            if (ec || (size != kCardBytes && size != kCardBytesNoEcc))
                throw CardError(card.filename().string() + " is not an 8 MB PS2 memory card: left as it is");
            const std::vector<uint8_t> raw = readFile(card, kCardBytes);
            if (raw.size() != size)
                throw CardError(card.filename().string() + ": cannot be read");
            withEcc = raw.size() == kCardBytes;
            // An unformatted card (a new one PCSX2 made) takes the saves; a formatted one keeps its own, and is left
            // as it is when they cannot all be read (building it again would lose them).
            std::vector<Entry> kept;
            if (formatted(raw))
            {
                try
                {
                    kept = readCard(raw);
                }
                catch (const CardError &e)
                {
                    throw CardError(card.filename().string() + " is damaged (" + e.what() + "): left as it is");
                }
            }
            std::vector<Entry> merged;
            for (Entry &k : kept)
                if (std::find(written.begin(), written.end(), k.name) == written.end())
                    merged.push_back(std::move(k));
            for (Entry &s : saves)
                merged.push_back(std::move(s));
            saves = std::move(merged);
        }
        // Built before the file is touched: saves that do not fit leave the card, and an earlier .bak, as they are.
        const std::vector<uint8_t> image = buildCard(saves, withEcc);
        fs::path tmp = card, bak = card;
        tmp += ".tmp";
        bak += ".bak";
        if (existed)
        {
            fs::copy_file(card, bak, fs::copy_options::overwrite_existing, ec);
            if (ec || fs::file_size(bak, ec) != fs::file_size(card, ec))
                throw CardError(bak.string() + " cannot be written: the card is left as it is");
        }
        try
        {
            writeFile(tmp, image);
        }
        catch (const CardError &)
        {
            fs::remove(tmp, ec);
            throw;
        }
        fs::rename(tmp, card, ec);
        if (ec && existed)
        {
            // A host whose rename does not replace a file: the card goes first (its copy is <card>.bak).
            fs::remove(card, ec);
            fs::rename(tmp, card, ec);
            if (ec)
                throw CardError(card.string() + " cannot be replaced: the card as it was is " + bak.string() + ", the new one " +
                                tmp.string());
        }
        else if (ec)
        {
            fs::remove(tmp, ec);
            throw CardError(card.string() + ": cannot be written");
        }
        return written;
    }

    McDate nowOnCard()
    {
        return fromSys(std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
    }

    std::string dateText(const McDate &d)
    {
        char text[32];
        std::snprintf(text, sizeof text, "%04u-%02u-%02u %02u:%02u", unsigned(d.year), unsigned(d.month), unsigned(d.day),
                      unsigned(d.hour), unsigned(d.minute));
        return text;
    }

    std::time_t hostTime(const McDate &d)
    {
        return std::time_t(toSys(d).time_since_epoch().count());
    }

    std::string productCode(const std::string &bootElf)
    {
        // "SCES_533.12" -> "SCES-53312": four letters, then the digits.
        if (bootElf.size() < 6)
            return {};
        std::string letters = bootElf.substr(0, 4), digits;
        for (const char c : letters)
            if (c < 'A' || c > 'Z')
                return {};
        for (size_t i = 4; i < bootElf.size(); ++i)
            if (bootElf[i] >= '0' && bootElf[i] <= '9')
                digits += bootElf[i];
            else if (bootElf[i] != '_' && bootElf[i] != '.' && bootElf[i] != '-')
                break;
        return digits.size() == 5 ? letters + "-" + digits : std::string();
    }
}

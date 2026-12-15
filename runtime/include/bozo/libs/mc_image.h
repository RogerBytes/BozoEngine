// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// PS2 memory card images (an 8 MB card with its ECC, .ps2 as PCSX2 keeps its cards) and a port's card folders
// (libmc's host folder, McCard: <dir>/mc0, a save per folder): saves read from one, written to the other, both ways.
// Written from the card's published layout (superblock, two-level FAT, 512-byte directory entries, 16 spare bytes of
// ECC a page), no emulator's or other tool's code. Spec: docs/specs/libraries.md section 7.1. tools/memcard/
// ps2_memcard.py is the same in Python (the test bench's): both build the same bytes from the same saves.
#pragma once

#include "bozo/libs/mc.h"

#include <cstdint>
#include <ctime>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace bozo::libs::mcimage
{
    constexpr size_t kPage = 512, kSpare = 16, kRawPage = kPage + kSpare;
    constexpr uint32_t kClusters = 8192, kPagesPerCluster = 2, kCluster = kPage * kPagesPerCluster;
    constexpr size_t kCardBytes = size_t(kClusters) * kPagesPerCluster * kRawPage; // 8,650,752
    constexpr size_t kCardBytesNoEcc = size_t(kClusters) * kCluster;               // 8,388,608: the pages alone

    struct CardError : std::runtime_error
    {
        using std::runtime_error::runtime_error;
    };

    // A save (a folder in the card's root), a file of it, or a folder inside it. Dates are the card's: the console's
    // clock, Japan time.
    struct Entry
    {
        std::string name;
        bool directory = false;
        uint16_t mode = 0;      // 0: the usual one (a folder's 0x8427, a file's 0x8417)
        uint32_t attributes = 0;
        McDate created, modified;
        std::vector<uint8_t> data;     // a file's bytes
        std::vector<Entry> children;   // a folder's entries, in their order
        uint64_t size() const;         // a folder: its files' bytes
    };

    // The 3 ECC bytes of 128 data bytes, and a page's 16 spare bytes (4 of those, then 4 zero).
    void chunkEcc(const uint8_t *chunk, uint8_t out[3]);
    void pageSpare(const uint8_t *page, uint8_t out[kSpare]);

    // The card's saves (the root's entries, in their order), from an 8 MB card with its ECC (kCardBytes) or without
    // (kCardBytesNoEcc: the pages alone, as some tools dump a card). badPages: the pages whose ECC is wrong (page 1,
    // the superblock cluster's second page, left out: PCSX2's own cards keep bytes there under an empty page's ECC);
    // none without ECC. The file is not trusted: another size, a field or a cluster chain out of bounds, a cluster two entries share (a loop
    // among them), a folder too large or nested too deep is a CardError; no entry's name is checked here (writeSave
    // does).
    std::vector<Entry> readCard(const std::vector<uint8_t> &image, std::vector<uint32_t> *badPages = nullptr);
    std::vector<Entry> readCardFile(const std::filesystem::path &path);
    // Whether the bytes start with a formatted card's superblock.
    bool formatted(const std::vector<uint8_t> &image);
    // A newly formatted card holding these saves, with its ECC or without (CardError when they do not fit, or for a
    // name a card cannot hold).
    std::vector<uint8_t> buildCard(const std::vector<Entry> &saves, bool ecc = true);

    // A port's card folder (mc0): its saves, files in the order McCard lists them (creation time where the host keeps
    // one, else write time, then the name), dates from their write times. Missing folder: none. More bytes than a
    // card holds: CardError.
    std::vector<Entry> readFolder(const std::filesystem::path &folder);
    // The folder's saves without their bytes, in the same order (the settings window's list).
    struct SaveInfo
    {
        std::string name;
        uint64_t bytes = 0;
        McDate modified;
    };
    std::vector<SaveInfo> listFolder(const std::filesystem::path &folder);
    // Whether a host folder on any system takes the name as it is: printable ASCII, none of \ / : * ? " < > |, no
    // space at either end, no dot at the end, not a Windows device's name (CON, NUL, COM1 ...), 31 bytes at most.
    bool hostName(const std::string &name);
    // A save written as <folder>/<name>, its files' write times its dates. A name hostName refuses, its own or one
    // inside it, or two names in a folder that differ by case only: CardError, before anything is written.
    void writeSave(const Entry &save, const std::filesystem::path &folder);

    // The saves named (all when `names` is empty) copied from a card into a card folder, each written whole beside
    // the folder first, then moved in. A save already there is moved to <folder>.backup-<stamp> first (stamp:
    // "20261211-184959", the local time) and put back when the new one cannot take its place. A save that fails
    // leaves the others to be imported; `lines` says what was done and what was not, a line each.
    struct ImportResult
    {
        std::vector<std::string> lines;
        unsigned imported = 0, failed = 0;
    };
    ImportResult importSaves(const std::vector<Entry> &cardSaves, const std::vector<std::string> &names,
                             const std::filesystem::path &folder, const std::string &stamp);
    // The folder's saves written to a card file: added to its own saves when it is a card already (a save of the same
    // name replaced; the file kept as <card>.bak first, and its form, with ECC or without), a new formatted card
    // otherwise. A file of another size, a formatted card that cannot be read whole, and a card the saves do not fit
    // on are left as they are (CardError). Written whole to <card>.tmp, then renamed. Returns the saves written.
    std::vector<std::string> exportSaves(const std::filesystem::path &folder, const std::filesystem::path &card);

    // A card's name as text to show (its bytes may be anything): what is not printable ASCII as "?".
    std::string nameText(const std::string &name);
    // The current time on the card's clock (Japan time), and a card date as text ("2026-12-11 18:41").
    McDate nowOnCard();
    std::string dateText(const McDate &date);
    // The moment a card date names, as the host's clock counts it (to show in the player's own time).
    std::time_t hostTime(const McDate &date);
    // "SCES-53312" from a boot ELF's name ("SCES_533.12"), the code a game's save folders carry ("BESCES-53312SC3");
    // empty when it has none.
    std::string productCode(const std::string &bootElf);
}

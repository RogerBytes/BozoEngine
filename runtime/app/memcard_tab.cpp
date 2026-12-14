// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The settings window's Memory cards tab (F2): the port's two cards (libmc's host folders, mc0 and mc1) and their
// saves; a card's saves imported from a PS2 memory card image (.ps2, as PCSX2 keeps its cards) or exported to one
// (bozo/libs/mc_image.h). The files are picked in the system's own dialogs (SDL's). An import is done once the game has
// closed: the game holds its card in memory and writes it back as it saves, so a save replaced under it could be
// written over; the player confirms, the game closes, the saves are copied in, a message says so.
// A test's stand-ins for what it cannot click: PS2X_MEMCARD_PICK="import 1 <file>" (or "export 2 <file>") is the file a
// dialog would give for that card, taken once; PS2X_MEMCARD_CONFIRM=1 gives the import's confirmation.
#include "bozo/app/app.h"
#include "bozo/app/settings_tabs.h"
#include "bozo/app/window.h"
#include "bozo/libs/mc_image.h"

#include "imgui.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace bozo::app
{
    namespace
    {
        namespace fs = std::filesystem;
        namespace mci = bozo::libs::mcimage;

        // A file picked in a dialog (its callback may come on another thread).
        struct Picked
        {
            int card = -1;
            bool exporting = false;
            std::string path;
            bool failed = false;
        };
        std::mutex g_pickedMutex;
        Picked g_picked;
        bool g_dialogOpen = false; // (the window's thread)

        // The import confirmed, done once the game has closed.
        struct PendingImport
        {
            fs::path folder;
            std::vector<mci::Entry> saves;
            std::vector<std::string> names;
            std::string card;
        };
        std::mutex g_pendingMutex;
        bool g_hasPending = false;
        PendingImport g_pending;

        void SDLCALL dialogDone(void *data, const char *const *files, int)
        {
            const intptr_t tag = reinterpret_cast<intptr_t>(data);
            std::lock_guard<std::mutex> lock(g_pickedMutex);
            g_picked = {};
            g_picked.card = int(tag & 1);
            g_picked.exporting = (tag & 2) != 0;
            if (!files)
            {
                g_picked.failed = true;
                g_picked.path = SDL_GetError();
            }
            else if (*files)
                g_picked.path = *files;
        }

        const SDL_DialogFileFilter kFilters[] = {{"PS2 memory card (*.ps2)", "ps2;mcd;bin"}, {"All files", "*"}};

        struct CardView
        {
            std::vector<mci::SaveInfo> saves;
            std::string error;
        };

        void testPick()
        {
            static bool taken = false;
            if (taken)
                return;
            taken = true;
            const char *pick = std::getenv("PS2X_MEMCARD_PICK");
            const std::string text = pick ? pick : "";
            const bool exporting = text.rfind("export ", 0) == 0;
            if ((!exporting && text.rfind("import ", 0) != 0) || text.size() < 10 || (text[7] != '1' && text[7] != '2') || text[8] != ' ')
                return;
            std::lock_guard<std::mutex> lock(g_pickedMutex);
            g_picked = {};
            g_picked.card = text[7] - '1';
            g_picked.exporting = exporting;
            g_picked.path = text.substr(9);
        }

        bool testConfirm()
        {
            const char *confirm = std::getenv("PS2X_MEMCARD_CONFIRM");
            return confirm && *confirm == '1';
        }

        // Text at the right of a row, in the dim colour.
        void rowText(const std::string &text)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ui::rowWidth() - ImGui::CalcTextSize(text.c_str()).x));
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", text.c_str());
        }

        // Whether the port's card folder has a save of this name (a name no folder takes: it cannot).
        bool onCard(const fs::path &folder, const std::string &name)
        {
            std::error_code ec;
            return mci::hostName(name) && fs::exists(folder / name, ec);
        }

        std::string sizeText(uint64_t bytes)
        {
            char text[32];
            std::snprintf(text, sizeof text, "%.0f KB", double(bytes) / 1024.0);
            return text;
        }

        std::string localText(std::time_t moment, const char *format)
        {
            std::tm local{};
#ifdef _WIN32
            localtime_s(&local, &moment);
#else
            localtime_r(&moment, &local);
#endif
            char text[32];
            std::strftime(text, sizeof text, format, &local);
            return text;
        }

        std::string stampNow()
        {
            return localText(std::time(nullptr), "%Y%m%d-%H%M%S");
        }

        // A save's date in the player's own time (a card's dates are Japan time).
        std::string dateText(const libs::McDate &date)
        {
            return localText(mci::hostTime(date), "%Y-%m-%d %H:%M");
        }

        // The folder a dialog opens in: the last one a card file was picked in, else PCSX2's cards folder where one
        // is found (a dialog cannot open a hidden folder itself: Wine's shows none). Under Wine (Proton), the Linux
        // home is reached through its drive (WINEHOMEDIR: "\\??\\Z:\\home\\<user>").
        std::string g_lastFolder; // (the window's thread)

        std::string startFolder()
        {
            if (!g_lastFolder.empty())
                return g_lastFolder;
            std::vector<fs::path> homes;
            if (const char *home = std::getenv("HOME"); home && *home)
                homes.emplace_back(home);
#ifdef _WIN32
            if (const char *wine = std::getenv("WINEHOMEDIR"); wine && *wine)
            {
                std::string path = wine;
                if (path.rfind("\\??\\", 0) == 0)
                    path.erase(0, 4);
                homes.insert(homes.begin(), fs::path(path));
            }
            if (const char *home = std::getenv("HOME"); home && *home == '/') // a Linux home seen from Wine: drive Z:
                homes.push_back(fs::path("Z:" + std::string(home)));
            if (const char *profile = std::getenv("USERPROFILE"); profile && *profile)
                homes.emplace_back(fs::path(profile) / "Documents");
#endif
            std::vector<fs::path> candidates;
            if (const char *config = std::getenv("XDG_CONFIG_HOME"); config && *config)
                candidates.push_back(fs::path(config) / "PCSX2" / "memcards");
            for (const fs::path &home : homes)
            {
                candidates.push_back(home / ".config" / "PCSX2" / "memcards");                       // Linux (AppImage, packages)
                candidates.push_back(home / ".var" / "app" / "net.pcsx2.PCSX2" / "config" / "PCSX2" / "memcards"); // Flatpak
                candidates.push_back(home / "PCSX2" / "memcards");                                   // Windows (Documents)
            }
            std::error_code ec;
            for (const fs::path &c : candidates)
                if (fs::is_directory(c, ec))
                    return c.string();
            return {};
        }

        bool dialogsOff()
        {
            const char *quiet = std::getenv("PS2X_NO_DIALOGS");
            return quiet && *quiet == '1';
        }
    }

    void registerMemoryCardTab(const std::string &cardDirectory, std::function<void()> closeGame)
    {
        if (cardDirectory.empty())
            return;
        ui::registerTab("Memory cards", [cardDirectory, closeGame] {
            static CardView cards[2];
            static std::chrono::steady_clock::time_point listed{};
            static std::string status;
            static bool statusError = false;
            // The import being chosen: the card file's saves, which are ticked.
            static int importCard = -1;
            static std::string importPath;
            static std::vector<mci::Entry> importSaves;
            static std::vector<char> ticked;
            static bool importClosing = false;

            const fs::path root(cardDirectory);
            const auto folder = [&](int card) { return root / ("mc" + std::to_string(card)); };

            testPick();
            // The cards' saves, listed again every two seconds while the tab is open (the game writes them as it saves).
            const auto now = std::chrono::steady_clock::now();
            if (now - listed > std::chrono::seconds(2))
            {
                listed = now;
                for (int c = 0; c < 2; ++c)
                {
                    cards[c] = {};
                    try
                    {
                        cards[c].saves = mci::listFolder(folder(c));
                    }
                    catch (const std::exception &e)
                    {
                        cards[c].error = e.what();
                    }
                }
            }

            // A file picked in a dialog.
            Picked picked;
            {
                std::lock_guard<std::mutex> lock(g_pickedMutex);
                if (g_picked.card >= 0)
                {
                    picked = g_picked;
                    g_picked = {};
                }
            }
            if (picked.card >= 0)
            {
                g_dialogOpen = false;
                if (!picked.failed && !picked.path.empty())
                    g_lastFolder = fs::path(picked.path).parent_path().string();
                if (picked.failed)
                {
                    status = "The file dialog could not open: " + picked.path;
                    statusError = true;
                }
                else if (!picked.path.empty() && picked.exporting)
                {
                    fs::path target(picked.path);
                    if (!target.has_extension())
                        target += ".ps2";
                    std::error_code ec;
                    const bool existed = fs::exists(target, ec);
                    try
                    {
                        const std::vector<std::string> names = mci::exportSaves(folder(picked.card), target);
                        status = "Exported " + std::to_string(names.size()) + " save(s) to " + target.string() +
                                 (existed ? " (the card's other saves kept; the card as it was: " + target.filename().string() + ".bak)" : "");
                        statusError = false;
                        notify("Saves exported to " + target.filename().string());
                    }
                    catch (const std::exception &e)
                    {
                        status = std::string("Export failed: ") + e.what();
                        statusError = true;
                    }
                    std::fprintf(stderr, "[memory cards] %s\n", status.c_str());
                }
                else if (!picked.path.empty())
                {
                    try
                    {
                        importSaves = mci::readCardFile(picked.path);
                        if (importSaves.empty())
                            throw mci::CardError(fs::path(picked.path).filename().string() + " holds no saves");
                        importCard = picked.card;
                        importPath = picked.path;
                        // Ticked: this game's saves (the code its folders carry: "BESCES-53312SC3") and the ones the port's
                        // card has already (a save of another version of the game it plays); the others not, and never
                        // one whose name no folder takes.
                        const std::string code = mci::productCode(identity().bootElf);
                        ticked.assign(importSaves.size(), 0);
                        for (size_t i = 0; i < importSaves.size(); ++i)
                            ticked[i] = mci::hostName(importSaves[i].name) &&
                                        ((!code.empty() && importSaves[i].name.find(code) != std::string::npos) ||
                                         onCard(folder(picked.card), importSaves[i].name));
                        ImGui::OpenPopup("Import saves");
                        status.clear();
                    }
                    catch (const std::exception &e)
                    {
                        status = std::string("Import failed: ") + e.what();
                        statusError = true;
                    }
                }
            }

            ImGui::TextWrapped("Saves moved between this port's memory cards and a PS2 memory card file (.ps2, the cards PCSX2 "
                               "keeps). Importing closes the game first: start it again to play with the imported saves.");
            const ImGuiStyle &style = ImGui::GetStyle();
            for (int c = 0; c < 2; ++c)
            {
                ImGui::PushID(c);
                const std::string title = "Memory card " + std::to_string(c + 1);
                ui::heading(title.c_str());
                if (!cards[c].error.empty())
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", cards[c].error.c_str());
                else if (cards[c].saves.empty())
                {
                    ui::beginRow("No saves", nullptr);
                    ImGui::Dummy(ImVec2(1.0f, ImGui::GetFrameHeight()));
                    ui::endRow();
                }
                for (const mci::SaveInfo &save : cards[c].saves)
                {
                    ui::beginRow(save.name.c_str(), nullptr);
                    rowText(sizeText(save.bytes) + "    " + dateText(save.modified));
                    ui::endRow();
                }
                ui::beginRow("PS2 card file (.ps2)", "Import copies a card file's saves to this card (the game closes first). Export "
                                                    "writes this card's saves to a card file.");
                const float buttons = ImGui::CalcTextSize("Import...").x + ImGui::CalcTextSize("Export...").x + style.FramePadding.x * 4.0f +
                                      style.ItemSpacing.x;
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ui::rowWidth() - buttons));
                ImGui::BeginDisabled(g_dialogOpen || importClosing);
                if (ui::button("Import..."))
                {
                    g_dialogOpen = true;
                    const std::string start = startFolder();
                    SDL_ShowOpenFileDialog(dialogDone, reinterpret_cast<void *>(intptr_t(c)), nullptr, kFilters, 2,
                                           start.empty() ? nullptr : start.c_str(), false);
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(cards[c].saves.empty());
                if (ui::button("Export..."))
                {
                    g_dialogOpen = true;
                    const std::string start = startFolder();
                    SDL_ShowSaveFileDialog(dialogDone, reinterpret_cast<void *>(intptr_t(c | 2)), nullptr, kFilters, 2,
                                           start.empty() ? nullptr : start.c_str());
                }
                ImGui::EndDisabled();
                ImGui::EndDisabled();
                ui::endRow();
                ImGui::PopID();
            }
            if (!status.empty())
            {
                ImGui::Spacing();
                if (statusError)
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.45f, 0.4f, 1.0f));
                ImGui::TextWrapped("%s", status.c_str());
                if (statusError)
                    ImGui::PopStyleColor();
            }
            ImGui::Spacing();
            ImGui::TextDisabled("Folder: %s", root.string().c_str());

            // The import's confirmation: the card file's saves, this game's ticked.
            ImGui::SetNextWindowSize(ImVec2(560.0f * ImGui::GetStyle().FontScaleDpi, 0.0f), ImGuiCond_Appearing);
            if (ImGui::BeginPopupModal("Import saves", nullptr, ImGuiWindowFlags_NoSavedSettings))
            {
                ImGui::TextWrapped("%s, into memory card %d:", fs::path(importPath).filename().string().c_str(), importCard + 1);
                ImGui::Spacing();
                bool replaces = false, any = false;
                for (size_t i = 0; i < importSaves.size(); ++i)
                {
                    const mci::Entry &save = importSaves[i];
                    bool on = ticked[i] != 0;
                    const bool takes = mci::hostName(save.name), exists = onCard(folder(importCard), save.name);
                    const std::string label = mci::nameText(save.name) + "    " + sizeText(save.size()) + "    " + dateText(save.modified) +
                                              (!takes ? "    (a name a folder cannot take)" : exists ? "    (replaces the port's save)" : "") +
                                              "##" + std::to_string(i);
                    ImGui::BeginDisabled(!takes);
                    if (ui::checkbox(label.c_str(), &on))
                        ticked[i] = on;
                    ImGui::EndDisabled();
                    replaces |= on && exists;
                    any |= on;
                }
                ImGui::Spacing();
                ImGui::TextWrapped("Importing closes the game first, then copies the ticked saves to the card; start the game again afterwards.%s",
                                   replaces ? " A replaced save is kept in a backup folder beside the card's folder." : "");
                ImGui::Spacing();
                ImGui::BeginDisabled(!any);
                if (ui::button("Import and close the game", true) || (any && testConfirm()))
                {
                    {
                        std::lock_guard<std::mutex> lock(g_pendingMutex);
                        g_pending = {};
                        g_pending.folder = folder(importCard);
                        g_pending.card = importPath;
                        for (size_t i = 0; i < importSaves.size(); ++i)
                            if (ticked[i])
                                g_pending.names.push_back(importSaves[i].name);
                        g_pending.saves = std::move(importSaves);
                        g_hasPending = true;
                    }
                    importSaves.clear();
                    importClosing = true;
                    status = "Closing the game to import the saves...";
                    statusError = false;
                    std::fprintf(stderr, "[memory cards] closing the game to import saves from %s\n", importPath.c_str());
                    ImGui::CloseCurrentPopup();
                    closeGame();
                }
                ImGui::EndDisabled();
                ImGui::SameLine();
                if (ui::button("Cancel"))
                {
                    importSaves.clear();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        });
    }

    void finishMemoryCardImport(SDL_Window *window)
    {
        PendingImport pending;
        {
            std::lock_guard<std::mutex> lock(g_pendingMutex);
            if (!g_hasPending)
                return;
            pending = std::move(g_pending);
            g_hasPending = false;
        }
        std::string text;
        bool failed = false;
        try
        {
            const mci::ImportResult done = mci::importSaves(pending.saves, pending.names, pending.folder, stampNow());
            for (const std::string &line : done.lines)
                text += line + "\n";
            failed = done.failed != 0;
            if (failed)
                text += "\nA save not imported left the port's own as it was.";
            if (done.imported)
                text += "\nStart the game again to play with the imported save" + std::string(done.imported > 1 ? "s." : ".");
        }
        catch (const std::exception &e)
        {
            text = std::string("The import from ") + pending.card + " failed: " + e.what() + "\nNo save was changed.";
            failed = true;
        }
        std::fprintf(stderr, "[memory cards] %s\n", text.c_str());
        if (!dialogsOff())
            SDL_ShowSimpleMessageBox(failed ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, "Memory cards", text.c_str(), window);
    }
}

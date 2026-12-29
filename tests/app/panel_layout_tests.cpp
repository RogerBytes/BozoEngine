// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The settings window's place (runtime/app/panel_layout.h): centred until moved, kept in the file and inside the game's
// window, put back by a reset. Then a save state slot deleted (deleteStateSlot).
#include "../../runtime/app/panel_layout.h"
#include "bozo/app/app.h"
#include "bozo/app/window.h"

#include <cmath>
#include <cstdio>

namespace fs = std::filesystem;
using bozo::app::PanelLayout;
using bozo::app::PanelRect;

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
    bool near(const PanelRect &a, const PanelRect &b)
    {
        return std::fabs(a.x - b.x) < 0.6f && std::fabs(a.y - b.y) < 0.6f && std::fabs(a.w - b.w) < 0.6f && std::fabs(a.h - b.h) < 0.6f;
    }
}

int main()
{
    const fs::path root = fs::absolute("panel_layout_test");
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);
    const fs::path file = root / "settings_window.ini";

    const PanelRect full{0, 0, 1920, 1080}, small{0, 0, 960, 540};
    PanelLayout layout = PanelLayout::load(file);
    check(layout == PanelLayout{}, "no file: the default");
    check(near(layout.place(full, 1.0f), {460, 190, 1000, 700}), "the default is centred");
    check(near(layout.place(small, 1.0f), {28.8f, 21.6f, 902.4f, 496.8f}), "and fits a small window");

    layout.take({20, 30, 800, 600}, full, 1.0f);
    layout.dimming = 0;
    check(layout.save(file), "written");
    PanelLayout again = PanelLayout::load(file);
    check(again.dimming == 0 && again.moved, "read back");
    check(near(again.place(full, 1.0f), {20, 30, 800, 600}), "the same place");
    const PanelRect inSmall = again.place(small, 1.0f);
    check(inSmall.x >= 0 && inSmall.y >= 0 && inSmall.x + inSmall.w <= 960 && inSmall.y + inSmall.h <= 540, "whole in a smaller window");
    layout.take({1500, 900, 800, 600}, full, 1.0f);
    check(near(layout.place(full, 1.0f), {1120, 480, 800, 600}), "one left partly outside comes back whole");
    layout.take({100, 100, 1000, 800}, full, 1.0f);
    check(std::fabs(layout.place({0, 0, 3840, 2160}, 2.0f).w - 2000) < 1, "a size in the panel's units, at another scale");

    again.automaticReset = true;
    again.reset();
    check(again.isDefault() && again.automaticReset, "a reset keeps the switch");

    std::ofstream(file) << "dimming = 900\nwidth = nan\ncentre_x = x\nheight = 1e99\ncentre_y = -4\nautomatic_reset = on\nnoise\n";
    again = PanelLayout::load(file);
    check(!again.moved && again.dimming == 100 && again.automaticReset, "a damaged file: no wrong place");

    // A slot's state and picture deleted; another slot's kept.
    bozo::app::setUserDirectory(root / "user");
    bozo::app::setIdentity({"Test", "Test_Recomp", "", "SLUS_000.00"});
    for (int slot : {2, 3})
        for (const std::string &path : {bozo::app::stateSlotPath(slot), bozo::app::stateSlotPicturePath(slot)})
            std::ofstream(path) << "x";
    check(bozo::app::deleteStateSlot(2), "deleted");
    check(!fs::exists(bozo::app::stateSlotPath(2)) && !fs::exists(bozo::app::stateSlotPicturePath(2)), "both files gone");
    check(bozo::app::stateSlotSummary(2).ends_with(": empty"), "and its line empty");
    check(fs::exists(bozo::app::stateSlotPath(3)) && fs::exists(bozo::app::stateSlotPicturePath(3)), "the other slot untouched");
    check(!bozo::app::deleteStateSlot(2), "nothing left to delete");

    fs::remove_all(root, ec);
    if (failures == 0)
        std::puts("the settings window's place is kept");
    return failures ? 1 : 0;
}

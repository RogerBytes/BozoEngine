// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Where the settings window (F2) stands, how large it is and how dark the game behind it: the player's, kept from one
// opening to the next and from one run to the next (settings_window.ini in the user folder), or put back at each opening
// (automatic reset). The place is kept as the window's centre in fractions of the game's window and its size in the
// panel's own units (before the monitor's scale), so it fits another resolution; a layout never touched stays the
// default one, centred, whatever the window's size.
#pragma once

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

namespace bozo::app
{
    struct PanelRect
    {
        float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
        bool operator==(const PanelRect &) const = default;
    };

    struct PanelLayout
    {
        static constexpr int kDimming = 65; // the game's picture darkened by this much behind the panel, percent
        static constexpr float kWidth = 1000.0f, kHeight = 700.0f;       // the default size
        static constexpr float kMinWidth = 720.0f, kMinHeight = 400.0f;  // the smallest it can be made

        bool moved = false; // moved or resized by the player: the four below hold
        float centreX = 0.5f, centreY = 0.5f, width = kWidth, height = kHeight;
        int dimming = kDimming;
        bool automaticReset = false;

        bool operator==(const PanelLayout &) const = default;

        // The default place, size and darkness; the automatic reset's own switch stays as it is.
        void reset()
        {
            const bool kept = automaticReset;
            *this = PanelLayout{};
            automaticReset = kept;
        }
        bool isDefault() const { return !moved && dimming == kDimming; }

        // The largest and the smallest it can be in a game's window of this size (unit: the monitor's scale).
        static PanelRect limits(const PanelRect &area, float unit)
        {
            // x, y: the smallest width and height; w, h: the largest
            return {std::min(kMinWidth * unit, area.w * 0.94f), std::min(kMinHeight * unit, area.h * 0.92f), area.w, area.h};
        }

        // The window's rectangle in the game's window: wholly inside it.
        PanelRect place(const PanelRect &area, float unit) const
        {
            PanelRect r;
            r.w = std::min(kWidth * unit, area.w * 0.94f);
            r.h = std::min(kHeight * unit, area.h * 0.92f);
            if (!moved)
            {
                r.x = area.x + (area.w - r.w) * 0.5f;
                r.y = area.y + (area.h - r.h) * 0.5f;
                return r;
            }
            const PanelRect limit = limits(area, unit);
            r.w = std::clamp(width * unit, limit.x, limit.w);
            r.h = std::clamp(height * unit, limit.y, limit.h);
            r.x = std::clamp(area.x + area.w * centreX - r.w * 0.5f, area.x, area.x + area.w - r.w);
            r.y = std::clamp(area.y + area.h * centreY - r.h * 0.5f, area.y, area.y + area.h - r.h);
            return r;
        }

        // The player moved or resized it to this rectangle.
        void take(const PanelRect &r, const PanelRect &area, float unit)
        {
            if (area.w <= 0.0f || area.h <= 0.0f || unit <= 0.0f)
                return;
            moved = true;
            centreX = std::clamp((r.x + r.w * 0.5f - area.x) / area.w, 0.0f, 1.0f);
            centreY = std::clamp((r.y + r.h * 0.5f - area.y) / area.h, 0.0f, 1.0f);
            width = r.w / unit;
            height = r.h / unit;
        }

        // The file: a missing one, or a value that is not a number or out of bounds, leaves the default.
        static PanelLayout load(const std::filesystem::path &file)
        {
            PanelLayout layout;
            bool have[4] = {};
            std::ifstream in(file);
            for (std::string line; std::getline(in, line);)
            {
                const size_t equals = line.find('=');
                if (line.empty() || line[0] == '#' || equals == std::string::npos)
                    continue;
                const auto trim = [](std::string text)
                {
                    const size_t first = text.find_first_not_of(" \t\r"), last = text.find_last_not_of(" \t\r");
                    return first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
                };
                const std::string name = trim(line.substr(0, equals)), value = trim(line.substr(equals + 1));
                if (name == "automatic_reset")
                {
                    layout.automaticReset = value == "on" || value == "1";
                    continue;
                }
                float number = 0.0f;
                try
                {
                    number = std::stof(value);
                }
                catch (const std::exception &)
                {
                    continue;
                }
                if (!std::isfinite(number))
                    continue;
                if (name == "dimming")
                    layout.dimming = static_cast<int>(std::lround(std::clamp(number, 0.0f, 100.0f)));
                else if (name == "centre_x" && number >= 0.0f && number <= 1.0f)
                    layout.centreX = number, have[0] = true;
                else if (name == "centre_y" && number >= 0.0f && number <= 1.0f)
                    layout.centreY = number, have[1] = true;
                else if (name == "width" && number > 0.0f && number < 100000.0f)
                    layout.width = number, have[2] = true;
                else if (name == "height" && number > 0.0f && number < 100000.0f)
                    layout.height = number, have[3] = true;
            }
            layout.moved = have[0] && have[1] && have[2] && have[3];
            if (!layout.moved)
            {
                const PanelLayout standard;
                layout.centreX = standard.centreX;
                layout.centreY = standard.centreY;
                layout.width = standard.width;
                layout.height = standard.height;
            }
            return layout;
        }

        bool save(const std::filesystem::path &file) const
        {
            std::ofstream out(file, std::ios::trunc);
            out << "# The settings window (F2): its place and size (written when it is moved or resized), the game's darkness\n"
                   "# behind it in percent, and whether all of it goes back to the default each time the window opens.\n"
                << "automatic_reset = " << (automaticReset ? "on" : "off") << "\n"
                << "dimming = " << dimming << "\n";
            if (moved)
                out << "centre_x = " << centreX << "\ncentre_y = " << centreY << "\nwidth = " << width << "\nheight = " << height << "\n";
            return static_cast<bool>(out.flush());
        }
    };
}

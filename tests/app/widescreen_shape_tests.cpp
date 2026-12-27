// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).

// Widescreen's shape: widescreen = on / 16:9 / 16:10 / 21:9 / 32:9 / 48:9 / off in video.ini and PS2X_WIDESCREEN, saved back, and the shape
// widescreenAspect gives (16:10 and the ultrawide shapes only where the port offers them).
#include "bozo/app/video_settings.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{
    void set(const char *key, const char *value)
    {
#ifdef _WIN32
        _putenv_s(key, value);
#else
        setenv(key, value, 1);
#endif
    }
    bool near(float a, float b) { return std::fabs(a - b) < 1e-5f; }
}

int main()
{
    namespace video = bozo::app::video;
    bool on = false, tall = false;
    if (!video::parseWidescreen("16:10", on, tall) || !on || !tall)
        return 1;
    if (!video::parseWidescreen("off", on, tall) || on || !tall) // off keeps the shape
        return 2;
    if (!video::parseWidescreen("on", on, tall) || !on || tall) // on: 16:9, as before 16:10 existed
        return 3;
    if (!video::parseWidescreen("16:9", on, tall) || !on || tall || video::parseWidescreen("21:9", on, tall))
        return 4;

    int ultra = 0;
    if (!video::parseWidescreen("21:9", on, tall, ultra) || !on || ultra != 1 ||
        !video::parseWidescreen("48:9", on, tall, ultra) || ultra != 3 || !video::parseWidescreen("off", on, tall, ultra) ||
        on || ultra != 3 || !video::parseWidescreen("16:10", on, tall, ultra) || !on || ultra != 0 || !tall ||
        video::parseWidescreen("64:9", on, tall, ultra))
        return 13;

    video::Settings s;
    if (video::widescreenAspect(s) != 0.0f)
        return 5;
    s.widescreen = true;
    s.widescreenUltrawide = 2;
    if (!near(video::widescreenAspect(s), 16.0f / 9.0f)) // not offered: 16:9
        return 14;
    video::offerWidescreenUltrawide(true);
    if (!near(video::widescreenAspect(s), 32.0f / 9.0f))
        return 15;
    s.widescreenUltrawide = 1;
    if (!near(video::widescreenAspect(s), 64.0f / 27.0f))
        return 16;
    s.widescreenUltrawide = 0;
    video::offerWidescreenUltrawide(false);
    s.widescreen = false;
    s.widescreen = true;
    s.widescreen16x10 = true;
    if (!near(video::widescreenAspect(s), 16.0f / 9.0f)) // not offered: 16:9
        return 6;
    video::offerWidescreen16x10(true);
    if (!near(video::widescreenAspect(s), 1.6f))
        return 7;

    const auto path = std::filesystem::temp_directory_path() /
                      ("bozo-wide-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    set("PS2X_VIDEO_CONFIG", path.string().c_str());
    set("PS2X_WIDESCREEN", "");
    {
        std::ofstream f(path);
        f << "[video]\nwidescreen = 16:10\n";
    }
    video::loadAtStartup(640, 480);
    if (!video::current().widescreen || !video::current().widescreen16x10)
        return 8;
    video::edited().widescreen16x10 = false;
    if (!video::save())
        return 9;
    video::loadAtStartup(640, 480);
    const bool saved169 = video::current().widescreen && !video::current().widescreen16x10;
    video::edited().widescreen16x10 = true;
    video::save();
    set("PS2X_WIDESCREEN", "off");
    video::loadAtStartup(640, 480);
    const bool envOff = !video::current().widescreen;
    set("PS2X_WIDESCREEN", "");
    video::loadAtStartup(640, 480);
    const bool saved1610 = video::current().widescreen && video::current().widescreen16x10;
    video::edited().widescreenUltrawide = 2; // 32:9 saved and loaded back, the HUD within 16:9
    video::edited().widescreenHud16x9 = true;
    video::save();
    video::loadAtStartup(640, 480);
    const bool saved329 = video::current().widescreen && video::current().widescreenUltrawide == 2 && video::current().widescreenHud16x9;
    if (!saved329)
        return 17;

    // The HUD's shapes: those the picture has room for, the choice kept while it has not, saved by its ratio
    using Shapes = std::vector<int>;
    video::offerHudShapes(true);
    video::Settings h;
    if (!video::hudShapes(h).empty() || video::hudShape(h) != 0) // widescreen off: none
        return 18;
    h.widescreen = true;
    if (video::hudShapes(h) != Shapes{1, 3} || video::hudShape(h) != 3) // 16:9: 4:3 and itself
        return 19;
    h.widescreen16x10 = true;
    if (video::hudShapes(h) != Shapes{1, 2} || video::hudShape(h) != 2) // 16:10: 4:3 and itself
        return 20;
    video::offerWidescreenUltrawide(true);
    h.widescreenUltrawide = 3;
    if (video::hudShapes(h) != Shapes{1, 2, 3, 4, 5, 6} || video::hudShape(h) != 6) // 48:9: all of them
        return 21;
    video::setHudShape(h, 5);
    if (video::hudShape(h) != 5 || !near(video::hudShapeAspect(5), 32.0f / 9.0f))
        return 22;
    h.widescreenUltrawide = 1; // 21:9: no room for 32:9, its own
    if (video::hudShapes(h) != Shapes{1, 2, 3, 4} || video::hudShape(h) != 4)
        return 23;
    video::setHudShape(h, 4); // the picture's own: the edges, of a wider one too
    h.widescreenUltrawide = 2;
    if (h.widescreenHudShape != 0 || video::hudShape(h) != 5)
        return 24;
    video::edited().widescreenHud16x9 = false;
    video::setHudShape(video::edited(), 4); // 21:9 in the 32:9 picture
    video::save();
    video::loadAtStartup(640, 480);
    const bool saved219 = video::hudShape(video::current()) == 4;
    {
        std::ofstream f(path); // the file of a port that had the 16:9 choice alone
        f << "[video]\nwidescreen = 32:9\nwidescreen_hud = 16:9\n";
    }
    video::loadAtStartup(640, 480);
    const bool old169 = video::hudShape(video::current()) == 3 && video::current().widescreenHud16x9;
    std::filesystem::remove(path);
    if (!saved219)
        return 25;
    if (!old169)
        return 26;
    return saved169 ? envOff ? saved1610 ? 0 : 12 : 11 : 10;
}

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
    std::filesystem::remove(path);
    if (!saved329)
        return 17;
    return saved169 ? envOff ? saved1610 ? 0 : 12 : 11 : 10;
}

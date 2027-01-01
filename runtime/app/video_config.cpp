// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// video.ini's format (bozo/app/video_settings.h): reading and writing the file, the values' names and ranges. Apart
// from video_settings.cpp (the window, the renderer, F2) so a program without them, a port's own launcher, can compile
// this file (with render/texture_upscale.cpp and render/worker_priority.cpp, for the texture upscale names) and edit the
// same video.ini the Video tab does, with the same code.
#include "bozo/app/video_settings.h"

#include "bozo/render/renderer.h"
#include "bozo/render/texture_upscale.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string_view>

namespace bozo::app::video
{
    namespace
    {
        std::string trim(const std::string &text)
        {
            const size_t first = text.find_first_not_of(" \t\r");
            if (first == std::string::npos)
                return {};
            return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
        }
    }

    bool parseWindowMode(std::string_view text, WindowMode &mode)
    {
        if (text == "windowed")
            mode = WindowMode::Windowed;
        else if (text == "fullscreen")
            mode = WindowMode::Fullscreen;
        else if (text == "borderless")
            mode = WindowMode::Borderless;
        else
            return false;
        return true;
    }

    bool parseSwitch(std::string_view text, bool &on)
    {
        if (text == "on" || text == "1" || text == "true" || text == "yes")
            on = true;
        else if (text == "off" || text == "0" || text == "false" || text == "no")
            on = false;
        else
            return false;
        return true;
    }

    bool parseWindowSize(const char *text, int &width, int &height)
    {
        int w = 0, h = 0;
        if (std::sscanf(text, "%dx%d", &w, &h) != 2 || w < 160 || h < 120)
            return false;
        width = w;
        height = h;
        return true;
    }

    void sanitize(Settings &settings)
    {
        if (settings.frameRate >= render::Renderer::kFrameRateUnlimited)
            settings.frameRate = render::Renderer::kFrameRateUnlimited;
        else if (settings.frameRate > 0)
            settings.frameRate = std::clamp(settings.frameRate, 30, 1000);
        else if (settings.frameRate < 0)
            settings.frameRate = -1;
        settings.renderScale = std::clamp(settings.renderScale, 0.25f, 4.0f);
        settings.gsScale = std::clamp(settings.gsScale, 1, 4);
        if (settings.textureMemory != 0)
            settings.textureMemory = std::clamp(settings.textureMemory, 256, 65536);
        if (settings.textureUpscale.factor != 2u && settings.textureUpscale.factor != 4u)
            settings.textureUpscale.factor = 1u;
        if (settings.textureUpscale.filter != render::UpscaleFilter::Smooth)
            settings.textureUpscale.filter = render::UpscaleFilter::Edge;
        int smoothing = 0; // 0, 1, or a power of two up to 16
        for (int level : {16, 8, 4, 2, 1})
            if (settings.textureSmoothing >= level)
            {
                smoothing = level;
                break;
            }
        settings.textureSmoothing = smoothing;
        settings.antiAliasing = settings.antiAliasing >= 8 ? 8 : settings.antiAliasing >= 4 ? 4 : settings.antiAliasing >= 2 ? 2 : 0;
        if (settings.fastForward != 0)
            settings.fastForward = std::clamp(settings.fastForward, 200, 1000);
    }

    bool readConfigFile(const std::string &path, Settings &settings)
    {
        std::ifstream file(path);
        if (!file)
            return false;
        std::string line;
        while (std::getline(file, line))
        {
            line = trim(line.substr(0, line.find('#')));
            const size_t equal = line.find('=');
            if (line.empty() || line.front() == '[' || equal == std::string::npos)
                continue;
            const std::string name = trim(line.substr(0, equal)), value = trim(line.substr(equal + 1));
            if (name == "size")
                parseWindowSize(value.c_str(), settings.width, settings.height);
            else if (name == "mode")
                parseWindowMode(value, settings.mode);
            else if (name == "render_scale")
                settings.renderScale = static_cast<float>(std::atof(value.c_str()));
            else if (name == "gs_scale")
                settings.gsScale = std::atoi(value.c_str());
            else if (name == "frame_rate")
                parseFrameRate(value.c_str(), settings.frameRate);
            else if (name == "texture_upscale")
                render::parseUpscaleFactor(value, settings.textureUpscale.factor);
            else if (name == "texture_filter")
                render::parseUpscaleFilter(value, settings.textureUpscale.filter);
            else if (name == "texture_smoothing")
                parseTextureSmoothing(value, settings.textureSmoothing);
            else if (name == "anti_aliasing")
                parseAntiAliasing(value, settings.antiAliasing);
            else if (name == "sharp_pixels")
                parseSwitch(value, settings.sharpPixels);
            else if (name == "pixel_textures")
                parseSwitch(value, settings.pixelTextures);
            else if (name == "texture_pack")
                settings.texturePack = value;
            else if (name == "texture_memory")
                parseTextureMemory(value, settings.textureMemory);
            else if (name == "pause_in_background")
                parseSwitch(value, settings.pauseInBackground);
            else if (name == "widescreen")
                parseWidescreen(value, settings.widescreen, settings.widescreen16x10, settings.widescreenUltrawide);
            else if (name == "widescreen_hud")
            {
                settings.widescreenHud16x9 = value == "16:9";
                settings.widescreenHudShape = 0;
                for (int shape = 1; hudShapeName(shape); ++shape)
                    if (value == hudShapeName(shape))
                        settings.widescreenHudShape = shape;
            }
            else if (name == "fast_forward")
                parseFastForward(value, settings.fastForward);
            else if (name == "vsync")
                parseSwitch(value, settings.vsync);
        }
        return true;
    }

    bool writeConfigFile(const std::string &path, const Settings &s)
    {
        std::ofstream file(path, std::ios::trunc);
        if (!file)
            return false;
        char scale[32];
        std::snprintf(scale, sizeof(scale), "%g", s.renderScale);
        file << "# The window (the Video tab of the settings window, F2, writes this file; PS2X_WINDOW_SIZE, PS2X_WINDOW_MODE,\n"
                "# PS2X_RENDER_SCALE and PS2X_FRAME_RATE override it). size: the window's, or the full-screen video mode's.\n"
                "# mode: windowed, fullscreen (exclusive) or borderless (the monitor's size). render_scale: the 3D drawn at\n"
                "# that many times the window's size each way (0.25 to 4). gs_scale: the PS2Recomp build's GS renderer scale\n"
                "# (1 to 4; BozoEngine has no GS and keeps it as it is). frame_rate: game (60, each game frame shown once),\n"
                "# monitor (the monitor's refresh with vsync, the frames between the game's drawn interpolated, one game frame\n"
                "# later), a number (that many a second, interpolated, without vsync) or unlimited (as many as the PC draws,\n"
                "# interpolated, without vsync). texture_upscale: the game's textures\n"
                "# drawn from copies made 2x or 4x as large (off, 2x or 4x; PS2X_TEXTURE_UPSCALE), texture_filter: how they are\n"
                "# made (edge: sharp edges kept, smooth: bicubic; PS2X_TEXTURE_FILTER). texture_pack: a folder of texture\n"
                "# replacements, <identity>.png files the player made (off: none; unset: texture_pack in this folder when it\n"
                "# exists; PS2X_TEXTURE_PACK, PS2X_TEXTURE_PACK_RELOAD=1 to read changed files again while playing).\n"
                "# texture_memory: the pack's textures kept decoded in memory, in MB (256 to 65536; the least recently drawn\n"
                "# read again from the disk past it) or auto (512 MB, or what the game sets; PS2X_TEXTURE_MEMORY).\n"
                "# texture_smoothing: off (textures sampled as the console does), trilinear (levels made from them: distant\n"
                "# textures stop shimmering) or 2x .. 16x (trilinear with that much anisotropic filtering;\n"
                "# PS2X_TEXTURE_SMOOTHING). anti_aliasing: off, 2x, 4x or 8x (the 3D's edges smoothed with that many samples\n"
                "# a pixel, MSAA; PS2X_ANTI_ALIASING). sharp_pixels: on (the pictures the game samples point by point, a HUD\n"
                "# and menus, magnified evenly with sharp edges; PS2X_SHARP_PIXELS) or off (as the console).\n"
                "# pixel_textures: on (the 3D's textures unfiltered, their pixels showing; PS2X_PIXEL_TEXTURES) or off (as\n"
                "# the console). pause_in_background: on (the game held while another window has the focus or\n"
                "# this one is minimised) or off (it runs on; PS2X_PAUSE_IN_BACKGROUND). fast_forward: the game's speed while\n"
                "# fast forward is held (input.ini fast_forward; ` by default): 2x .. 10x or unlimited (as fast as the PC goes; PS2X_FAST_FORWARD).\n"
                "# widescreen: on (a 16:9 picture where the game can show more at the sides; PS2X_WIDESCREEN), 16:10 (that\n"
                "# shape, where the port offers it: a 1920x1200 screen filled), 21:9, 32:9, 48:9 (ultrawide, where the port\n"
                "# offers them) or off. widescreen_hud: edges (the HUD at the screen's edges) or 16:9 (within a 16:9 area in\n"
                "# the middle, in the ultrawide shapes); where the port offers them, any of 4:3, 16:10, 16:9, 21:9, 32:9, 48:9.\n"
                "# vsync: on waits for the monitor. Off may reduce latency but can cause tearing (PS2X_VSYNC).\n"
                "# Defaults to off in a detected Wayland session and on elsewhere. Applies at the game's frame rate.\n"
                "\n[video]\n"
             << "size = " << s.width << "x" << s.height << "\n"
             << "mode = " << modeName(s.mode) << "\n"
             << "render_scale = " << scale << "\n"
             << "gs_scale = " << s.gsScale << "\n"
             << "frame_rate = " << frameRateName(s.frameRate) << "\n"
             << "texture_upscale = " << render::upscaleFactorName(s.textureUpscale.factor) << "\n"
             << "texture_filter = " << render::upscaleFilterName(s.textureUpscale.filter) << "\n"
             << "texture_smoothing = " << textureSmoothingName(s.textureSmoothing) << "\n"
             << "anti_aliasing = " << antiAliasingName(s.antiAliasing) << "\n"
             << "sharp_pixels = " << (s.sharpPixels ? "on" : "off") << "\n"
             << "pixel_textures = " << (s.pixelTextures ? "on" : "off") << "\n"
             << "pause_in_background = " << (s.pauseInBackground ? "on" : "off") << "\n"
             << "fast_forward = " << fastForwardName(s.fastForward) << "\n"
             << "widescreen = "
             << (!s.widescreen ? "off" : ultrawideName(s.widescreenUltrawide) ? ultrawideName(s.widescreenUltrawide) : s.widescreen16x10 ? "16:10" : "on")
             << "\n";
        if (hudShapesOffered())
        {
            if (const char *shape = hudShapeName(s.widescreenHudShape))
                file << "widescreen_hud = " << shape << "\n";
        }
        else if (s.widescreenHud16x9)
            file << "widescreen_hud = 16:9\n";
        if (s.vsync != defaultVsync()) // written only when it differs from the system's default (unset: that default)
            file << "vsync = " << (s.vsync ? "on" : "off") << "\n";
        if (!s.texturePack.empty())
            file << "texture_pack = " << s.texturePack << "\n";
        if (s.textureMemory != 0) // written only when set (unset: auto)
            file << "texture_memory = " << textureMemoryName(s.textureMemory) << "\n";
        return static_cast<bool>(file);
    }

    bool parseFrameRate(const char *text, int &rate)
    {
        const std::string_view value(text);
        if (value == "game" || value == "60" || value == "0")
            rate = 0;
        else if (value == "monitor")
            rate = -1;
        else if (value == "unlimited" || value == "max")
            rate = render::Renderer::kFrameRateUnlimited;
        else if (const int n = std::atoi(text); n > 0)
            rate = n;
        else
            return false;
        return true;
    }

    std::string frameRateName(int rate)
    {
        return rate == 0 ? "game" : rate < 0 ? "monitor" : rate >= render::Renderer::kFrameRateUnlimited ? "unlimited" : std::to_string(rate);
    }

    bool parseFastForward(const std::string &text, int &percent)
    {
        if (text == "unlimited" || text == "0")
        {
            percent = 0;
            return true;
        }
        const int n = std::atoi(text.c_str()); // "3x" (atoi stops at the x) or a percent
        if (!text.empty() && (text.back() == 'x' || text.back() == 'X') && n >= 2 && n <= 10)
            percent = n * 100;
        else if (n >= 200 && n <= 1000)
            percent = n;
        else
            return false;
        return true;
    }

    std::string fastForwardName(int percent)
    {
        if (percent == 0)
            return "unlimited";
        return percent % 100 == 0 ? std::to_string(percent / 100) + "x" : std::to_string(percent);
    }

    bool parseTextureSmoothing(const std::string &text, int &level)
    {
        if (text == "off" || text == "0")
            level = 0;
        else if (text == "trilinear" || text == "1")
            level = 1;
        else if (const int n = std::atoi(text.c_str()); n >= 2 && n <= 16 && (n & (n - 1)) == 0)
            level = n; // "2x" .. "16x" (atoi stops at the x)
        else
            return false;
        return true;
    }

    std::string textureSmoothingName(int level)
    {
        return level <= 0 ? "off" : level == 1 ? "trilinear" : std::to_string(level) + "x";
    }

    bool parseTextureMemory(const std::string &text, int &megabytes)
    {
        if (text == "auto" || text == "0")
        {
            megabytes = 0;
            return true;
        }
        if (text.empty() || text.size() > 5 || text.find_first_not_of("0123456789") != std::string::npos)
            return false;
        const int n = std::atoi(text.c_str());
        if (n < 256 || n > 65536)
            return false;
        megabytes = n;
        return true;
    }

    std::string textureMemoryName(int megabytes) { return megabytes > 0 ? std::to_string(megabytes) : std::string("auto"); }

    bool parseAntiAliasing(const std::string &text, int &samples)
    {
        if (text == "off" || text == "0" || text == "1")
            samples = 0;
        else if (const int n = std::atoi(text.c_str()); n == 2 || n == 4 || n == 8)
            samples = n; // "2x" .. "8x" (atoi stops at the x)
        else
            return false;
        return true;
    }

    std::string antiAliasingName(int samples)
    {
        return samples < 2 ? "off" : std::to_string(samples) + "x";
    }

    const char *modeName(WindowMode mode)
    {
        switch (mode)
        {
        case WindowMode::Fullscreen:
            return "fullscreen";
        case WindowMode::Borderless:
            return "borderless";
        default:
            return "windowed";
        }
    }

    namespace
    {
        constexpr const char *kUltrawideNames[] = {"21:9", "32:9", "48:9"};
        constexpr float kUltrawideAspects[] = {64.0f / 27.0f, 32.0f / 9.0f, 48.0f / 9.0f}; // (21:9: 2560 x 1080)
    }
    const char *ultrawideName(int ultrawide) { return ultrawide >= 1 && ultrawide <= 3 ? kUltrawideNames[ultrawide - 1] : nullptr; }
    float ultrawideAspect(int ultrawide) { return ultrawide >= 1 && ultrawide <= 3 ? kUltrawideAspects[ultrawide - 1] : 0.0f; }
    namespace
    {
        std::atomic<bool> g_hudShapesOffered{false};
        constexpr const char *kHudShapeNames[] = {"4:3", "16:10", "16:9", "21:9", "32:9", "48:9"};
        constexpr float kHudShapeAspects[] = {4.0f / 3.0f, 16.0f / 10.0f, 16.0f / 9.0f, 64.0f / 27.0f, 32.0f / 9.0f, 48.0f / 9.0f};
        constexpr int kHudShapes = 6;
    }
    void offerHudShapes(bool offered) { g_hudShapesOffered.store(offered, std::memory_order_relaxed); }
    bool hudShapesOffered() { return g_hudShapesOffered.load(std::memory_order_relaxed); }
    const char *hudShapeName(int shape) { return shape >= 1 && shape <= kHudShapes ? kHudShapeNames[shape - 1] : nullptr; }
    float hudShapeAspect(int shape) { return shape >= 1 && shape <= kHudShapes ? kHudShapeAspects[shape - 1] : 0.0f; }
    bool parseWidescreen(std::string_view text, bool &on, bool &sixteenTen, int &ultrawide)
    {
        for (int u = 1; u <= 3; ++u)
            if (text == ultrawideName(u))
            {
                on = true, ultrawide = u;
                return true;
            }
        if (!parseWidescreen(text, on, sixteenTen))
            return false;
        if (on)
            ultrawide = 0;
        return true;
    }
    bool parseWidescreen(std::string_view text, bool &on, bool &sixteenTen)
    {
        if (text == "16:9")
            on = true, sixteenTen = false;
        else if (text == "16:10")
            on = true, sixteenTen = true;
        else if (bool value = false; parseSwitch(text, value))
            on = value, sixteenTen = value ? false : sixteenTen; // on: 16:9 (as before); off keeps the shape for later
        else
            return false;
        return true;
    }
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).

// video.ini's format on its own (video_config.cpp): readConfigFile / writeConfigFile, the file a launcher writes with
// them is the one the Video tab's save() writes, a hand-written file reads as the window's loading reads it, and
// sanitize keeps the values in their ranges.
#include "bozo/app/video_settings.h"
#include "bozo/render/renderer.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
    namespace video = bozo::app::video;
    int g_failures = 0;
    void check(const char *what, bool ok)
    {
        if (!ok)
        {
            ++g_failures;
            std::fprintf(stderr, "FAIL %s\n", what);
        }
    }
    void set(const char *key, const char *value)
    {
#ifdef _WIN32
        _putenv_s(key, value);
#else
        setenv(key, value, 1);
#endif
    }
    std::string read(const std::filesystem::path &file)
    {
        std::ifstream in(file, std::ios::binary);
        std::ostringstream s;
        s << in.rdbuf();
        return s.str();
    }
    void write(const std::filesystem::path &file, const std::string &text) { std::ofstream(file, std::ios::binary) << text; }
}

int main()
{
    const auto dir = std::filesystem::temp_directory_path() /
                     ("bozo-video-config-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);

    video::Settings s;
    s.width = 1280;
    s.height = 800;
    s.mode = video::WindowMode::Borderless;
    s.renderScale = 2.5f;
    s.gsScale = 3;
    s.frameRate = 120;
    s.textureUpscale.factor = 4;
    s.textureUpscale.filter = bozo::render::UpscaleFilter::Smooth;
    s.textureSmoothing = 8;
    s.antiAliasing = 4;
    s.sharpPixels = true;
    s.pixelTextures = true;
    s.texturePack = "off";
    s.textureMemory = 2048;
    s.pauseInBackground = true;
    s.fastForward = 500;
    s.widescreen = true;
    s.widescreen16x10 = true;
    s.vsync = !video::defaultVsync();

    // Written, read back over the defaults, written again: the same bytes and the same values.
    const auto a = dir / "a.ini", b = dir / "b.ini";
    check("write", video::writeConfigFile(a.string(), s));
    video::Settings r;
    check("read", video::readConfigFile(a.string(), r));
    check("round trip: values", r.width == 1280 && r.height == 800 && r.mode == video::WindowMode::Borderless &&
                                    r.renderScale == 2.5f && r.gsScale == 3 && r.frameRate == 120 &&
                                    r.textureUpscale.factor == 4 && r.textureUpscale.filter == bozo::render::UpscaleFilter::Smooth &&
                                    r.textureSmoothing == 8 && r.antiAliasing == 4 && r.sharpPixels && r.pixelTextures && r.texturePack == "off" &&
                                    r.textureMemory == 2048 && r.pauseInBackground && r.fastForward == 500 && r.widescreen &&
                                    r.widescreen16x10 && r.vsync == s.vsync);
    check("round trip: bytes", video::writeConfigFile(b.string(), r) && read(a) == read(b));

    // The Video tab's save() writes what writeConfigFile writes for the same settings.
    const auto saved = dir / "saved.ini";
    set("PS2X_VIDEO_CONFIG", saved.string().c_str());
    check("configPath follows PS2X_VIDEO_CONFIG", video::configPath() == saved.string());
    video::edited() = s;
    check("save", video::save());
    check("save() writes writeConfigFile's file", read(saved) == read(a));

    // A hand-written file: comments, a section, keys this version does not know, other spellings.
    const auto hand = dir / "hand.ini";
    write(hand, "# mine\n[video]\nsize = 1920x1080   # full HD\nmode = fullscreen\nframe_rate = max\nunknown = 7\n"
                "anti_aliasing = 2\ntexture_smoothing = trilinear\nsharp_pixels = yes\npixel_textures = 1\nwidescreen = 21:9\nvsync = 0\n"
                "texture_upscale = 2\nfast_forward = 3x\nrender_scale = 9\n");
    video::Settings h;
    check("hand: read", video::readConfigFile(hand.string(), h));
    check("hand: values", h.width == 1920 && h.height == 1080 && h.mode == video::WindowMode::Fullscreen &&
                              h.frameRate == bozo::render::Renderer::kFrameRateUnlimited && h.antiAliasing == 2 &&
                              h.textureSmoothing == 1 && h.sharpPixels && h.pixelTextures && h.widescreen && h.widescreenUltrawide == 1 &&
                              !h.vsync && h.textureUpscale.factor == 2 && h.fastForward == 300);
    check("hand: read as written (sanitize comes after)", h.renderScale == 9.0f);
    video::sanitize(h);
    check("sanitize: render scale at most 4", h.renderScale == 4.0f);

    // No file: false, the settings untouched.
    video::Settings none;
    none.width = 640;
    check("missing: false", !video::readConfigFile((dir / "missing.ini").string(), none) && none.width == 640);

    // The parse functions now public.
    video::WindowMode mode = video::WindowMode::Windowed;
    bool on = false;
    int w = 0, hh = 0;
    check("parseWindowMode", video::parseWindowMode("borderless", mode) && mode == video::WindowMode::Borderless &&
                                 !video::parseWindowMode("maximised", mode) && mode == video::WindowMode::Borderless);
    check("parseSwitch", video::parseSwitch("true", on) && on && video::parseSwitch("no", on) && !on && !video::parseSwitch("maybe", on));
    check("parseWindowSize", video::parseWindowSize("800x600", w, hh) && w == 800 && hh == 600 &&
                                 !video::parseWindowSize("100x100", w, hh) && w == 800);

    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    if (!g_failures)
        std::printf("video_config: all checks passed\n");
    return g_failures ? 1 : 0;
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// video.ini and the window's modes (bozo/app/video_settings.h). Moved from the team's ps2_video_settings.cpp (phase
// 4, milestone M4): the file's format, the environment, the sizes offered and the F11 switch are the fork's; the
// window and monitor calls are SDL3's (SDL_SetWindowFullscreenMode with a display mode for exclusive full screen, with
// none for the borderless one, which SDL3 calls desktop full screen); the GS scale and the frame rate are kept for the
// file only (no GS); the frame rate goes to the renderer (frames between the game's, phase 4 M4b).
#include "bozo/app/video_settings.h"

#include "bozo/app/app.h"
#include "bozo/app/observe.h"
#include "bozo/app/recomp_launcher.h"
#include "bozo/app/settings_tabs.h"
#include "bozo/render/renderer.h"
#include "bozo/render/texture_replace.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string_view>
#include <chrono>
#include <thread>

namespace bozo::app::video
{
    namespace
    {
        Settings g_current;
        Settings g_edited;
        SDL_Window *g_window = nullptr;
        WindowMode g_lastFull = WindowMode::Borderless; // where F11 / Alt+Enter go from the window
        bool g_applyPending = false;                    // requestApply(): at the next frameUpdate, between two frames
        bool g_bigPictureBorderless = false;            // RecompLauncher's Big Picture made a windowed game borderless
        // shared() and post(): the only state another thread touches, under this lock.
        std::mutex g_sharedLock;
        Shared g_shared;
        std::optional<std::pair<Settings, bool>> g_posted;

        // The window's thread, each time g_current or the window changes: shared()'s copy.
        void publish()
        {
            Shared copy;
            copy.applied = g_current;
            copy.open = g_window != nullptr;
            if (copy.open)
            {
                copy.resolutions = resolutions();
                copy.monitor = monitorSize();
                copy.monitorRefresh = monitorRefresh();
            }
            const std::lock_guard lock(g_sharedLock);
            g_shared = std::move(copy);
        }


        // Keep the player's factor for when the pack is turned off. A port may register after startup.
        bool g_disableUpscaleWithPack = false;
        void applyUpscale(const Settings &settings)
        {
            g_disableUpscaleWithPack = ui::upscaleOffWithTexturePack();
            auto upscale = settings.textureUpscale;
            if (g_disableUpscaleWithPack && !texturePackFolder(settings.texturePack).empty())
                upscale.factor = 1;
            render::Renderer::instance().setTextureUpscale(upscale);
        }

        // The texture pack's memory: a size set, the replacements' budget; auto, the budget the engine or the port had before
        // the first size was set (g_autoBudget, taken then), given back.
        size_t g_autoBudget = 0;
        void applyTextureMemory(int megabytes)
        {
            auto &replacements = render::TextureReplacements::instance();
            if (megabytes > 0)
            {
                if (g_autoBudget == 0)
                    g_autoBudget = replacements.budget();
                replacements.setBudget(static_cast<size_t>(megabytes) << 20);
            }
            else if (g_autoBudget != 0)
                replacements.setBudget(g_autoBudget);
            std::fprintf(stderr, "[video] texture pack memory %zu MB (%s)\n", replacements.budget() >> 20,
                         megabytes > 0 ? "set" : "auto");
        }

        // The replacements' folder from the setting ("" the user folder's texture_pack if it exists, "off" none), and with
        // PS2X_TEXTURE_PACK_RELOAD=1 a thread that lists it again every 2 s (changed files drawn again: development).
        void applyTexturePack(const std::string &setting)
        {
            const std::string folder = texturePackFolder(setting);
            render::TextureReplacements::instance().setFolder(folder);
            const char *reload = std::getenv("PS2X_TEXTURE_PACK_RELOAD");
            static bool s_watching = false;
            if (!folder.empty() && reload && *reload == '1' && !s_watching)
            {
                s_watching = true;
                std::thread([]
                            {
                                for (;;)
                                {
                                    std::this_thread::sleep_for(std::chrono::seconds(2));
                                    if (render::TextureReplacements::instance().rescan())
                                        std::fprintf(stderr, "[render] texture replacements changed: drawn again\n");
                                }
                            })
                    .detach();
            }
        }

        SDL_DisplayID display()
        {
            const SDL_DisplayID id = g_window ? SDL_GetDisplayForWindow(g_window) : 0;
            return id ? id : SDL_GetPrimaryDisplay();
        }

        void applyWindow(const Settings &from, const Settings &to)
        {
            if (!g_window)
                return;
            // Back to a plain window first (SDL restores the size and place it had).
            if (SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN)
            {
                SDL_SetWindowFullscreen(g_window, false);
                SDL_SyncWindow(g_window);
            }
            switch (to.mode)
            {
            case WindowMode::Windowed:
            {
                int w = 0, h = 0;
                SDL_GetWindowSize(g_window, &w, &h);
                if (w != to.width || h != to.height)
                {
                    SDL_SetWindowSize(g_window, to.width, to.height);
                    if (from.mode == WindowMode::Windowed || from.width != to.width || from.height != to.height)
                        SDL_SetWindowPosition(g_window, SDL_WINDOWPOS_CENTERED_DISPLAY(display()), SDL_WINDOWPOS_CENTERED_DISPLAY(display()));
                }
                break;
            }
            case WindowMode::Fullscreen:
            {
                // The monitor's mode for the chosen size (pickFullscreenMode).
                const SDL_DisplayMode *desktop = SDL_GetDesktopDisplayMode(display());
                int count = 0;
                SDL_DisplayMode **listed = SDL_GetFullscreenDisplayModes(display(), &count);
                std::vector<DisplayModeChoice> modes;
                for (int i = 0; listed && i < count; ++i)
                    modes.push_back({listed[i]->w, listed[i]->h, listed[i]->refresh_rate});
                const DisplayModeChoice desk = desktop ? DisplayModeChoice{desktop->w, desktop->h, desktop->refresh_rate} : DisplayModeChoice{};
                const int pick = pickFullscreenMode(modes, to.width, to.height, desk);
                if (pick >= 0)
                {
                    std::fprintf(stderr, "[video] full screen mode %dx%d at %.2f Hz for %dx%d\n", listed[pick]->w, listed[pick]->h,
                                 static_cast<double>(listed[pick]->refresh_rate), to.width, to.height);
                    SDL_SetWindowFullscreenMode(g_window, listed[pick]);
                }
                else
                    SDL_SetWindowFullscreenMode(g_window, nullptr);
                SDL_free(listed);
                SDL_SetWindowFullscreen(g_window, true);
                break;
            }
            case WindowMode::Borderless:
                SDL_SetWindowFullscreenMode(g_window, nullptr); // desktop full screen: the monitor as it is
                SDL_SetWindowFullscreen(g_window, true);
                break;
            }
            SDL_SyncWindow(g_window);
            if (to.mode != WindowMode::Windowed)
                g_lastFull = to.mode;
        }
    }

    int pickFullscreenMode(const std::vector<DisplayModeChoice> &modes, int width, int height, const DisplayModeChoice &desktop)
    {
        if (modes.empty())
            return -1;
        const bool knownDesktop = desktop.width > 0 && desktop.height > 0;
        const auto fitsDesktop = [&](const DisplayModeChoice &m)
        { return !knownDesktop || (m.width <= desktop.width && m.height <= desktop.height); };
        const auto area = [](const DisplayModeChoice &m) { return static_cast<long long>(m.width) * m.height; };
        // The size: the chosen one when listed, else the smallest holding it within the desktop, else the largest within
        // the desktop, else the smallest of all.
        int w = 0, h = 0;
        for (const auto &m : modes)
            if (m.width == width && m.height == height)
                w = width, h = height;
        if (!w)
        {
            const DisplayModeChoice *best = nullptr;
            for (const auto &m : modes)
                if (fitsDesktop(m) && m.width >= width && m.height >= height && (!best || area(m) < area(*best)))
                    best = &m;
            if (!best)
                for (const auto &m : modes)
                    if (fitsDesktop(m) && (!best || area(m) > area(*best)))
                        best = &m;
            if (!best)
                for (const auto &m : modes)
                    if (!best || area(m) < area(*best))
                        best = &m;
            w = best->width;
            h = best->height;
        }
        // The refresh at that size: the desktop's when listed, else the highest.
        int pick = -1;
        for (size_t i = 0; i < modes.size(); ++i)
        {
            const auto &m = modes[i];
            if (m.width != w || m.height != h)
                continue;
            if (pick < 0)
            {
                pick = static_cast<int>(i);
                continue;
            }
            const float have = modes[pick].refresh;
            const bool mDesk = std::fabs(m.refresh - desktop.refresh) < 0.5f, haveDesk = std::fabs(have - desktop.refresh) < 0.5f;
            if ((mDesk && !haveDesk) || (mDesk == haveDesk && m.refresh > have))
                pick = static_cast<int>(i);
        }
        return pick;
    }

    void loadAtStartup(int defaultWidth, int defaultHeight)
    {
        Settings settings;
        settings.width = defaultWidth;
        settings.height = defaultHeight;
        readConfigFile(configPath(), settings);
        // The environment over the file.
        if (const char *size = std::getenv("PS2X_WINDOW_SIZE"); size && *size)
            parseWindowSize(size, settings.width, settings.height);
        if (const char *mode = std::getenv("PS2X_WINDOW_MODE"); mode && *mode)
            parseWindowMode(mode, settings.mode);
        else if (recompLauncher().bigPicture && settings.mode == WindowMode::Windowed)
        {
            settings.mode = WindowMode::Borderless;
            g_bigPictureBorderless = true;
        }
        if (const char *scale = std::getenv("PS2X_RENDER_SCALE"); scale && *scale)
            settings.renderScale = static_cast<float>(std::atof(scale));
        if (const char *rate = std::getenv("PS2X_FRAME_RATE"); rate && *rate)
            parseFrameRate(rate, settings.frameRate);
        if (const char *upscale = std::getenv("PS2X_TEXTURE_UPSCALE"); upscale && *upscale)
            render::parseUpscaleFactor(upscale, settings.textureUpscale.factor);
        if (const char *filter = std::getenv("PS2X_TEXTURE_FILTER"); filter && *filter)
            render::parseUpscaleFilter(filter, settings.textureUpscale.filter);
        if (const char *pack = std::getenv("PS2X_TEXTURE_PACK"); pack && *pack)
            settings.texturePack = pack;
        if (const char *memory = std::getenv("PS2X_TEXTURE_MEMORY"); memory && *memory)
            parseTextureMemory(memory, settings.textureMemory);
        if (const char *smoothing = std::getenv("PS2X_TEXTURE_SMOOTHING"); smoothing && *smoothing)
            parseTextureSmoothing(smoothing, settings.textureSmoothing);
        if (const char *aa = std::getenv("PS2X_ANTI_ALIASING"); aa && *aa)
            parseAntiAliasing(aa, settings.antiAliasing);
        if (const char *sharp = std::getenv("PS2X_SHARP_PIXELS"); sharp && *sharp)
            parseSwitch(sharp, settings.sharpPixels);
        if (const char *pixels = std::getenv("PS2X_PIXEL_TEXTURES"); pixels && *pixels)
            parseSwitch(pixels, settings.pixelTextures);
        if (const char *pause = std::getenv("PS2X_PAUSE_IN_BACKGROUND"); pause && *pause)
            parseSwitch(pause, settings.pauseInBackground);
        if (const char *wide = std::getenv("PS2X_WIDESCREEN"); wide && *wide)
            parseWidescreen(wide, settings.widescreen, settings.widescreen16x10, settings.widescreenUltrawide);
        if (const char *fast = std::getenv("PS2X_FAST_FORWARD"); fast && *fast)
            parseFastForward(fast, settings.fastForward);
        if (const char *vsync = std::getenv("PS2X_VSYNC"); vsync && *vsync)
            parseSwitch(vsync, settings.vsync);
        sanitize(settings);
        g_current = settings;
        g_current.mode = WindowMode::Windowed; // the window opens as a window; applyAtStartup goes on from there
        g_edited = settings;
    }

    void applyAtStartup(SDL_Window *window)
    {
        g_window = window;
        sanitize(g_edited);
        Settings target = g_edited;
        if (target.mode != WindowMode::Windowed)
            applyWindow(g_current, target);
        render::Renderer::instance().setRenderScale(target.renderScale);
        render::Renderer::instance().setFrameRate(target.frameRate);
        applyUpscale(target);
        render::Renderer::instance().setTextureSmoothing(target.textureSmoothing);
        render::Renderer::instance().setAntiAliasing(target.antiAliasing);
        render::Renderer::instance().setSharpPixels(target.sharpPixels);
        render::Renderer::instance().setPixelTextures(target.pixelTextures);
        applyTexturePack(target.texturePack);
        applyTextureMemory(target.textureMemory);
        g_current = target;
        publish();
        std::fprintf(stderr, "[video] %dx%d %s, render scale %.2f, frame rate %s, texture upscale %s%s%s (%s)\n", g_current.width,
                     g_current.height, modeName(g_current.mode), g_current.renderScale, frameRateName(g_current.frameRate).c_str(),
                     render::upscaleFactorName(g_current.textureUpscale.factor), g_current.textureUpscale.on() ? " " : "",
                     g_current.textureUpscale.on() ? render::upscaleFilterName(g_current.textureUpscale.filter) : "", configPath().c_str());
    }

    void detach()
    {
        g_window = nullptr;
        publish();
    }

    void handleEvent(const SDL_Event &event)
    {
        if (!g_window)
            return;
        // A windowed resize by hand is the window's size from then on (saved with the rest).
        if (event.type == SDL_EVENT_WINDOW_RESIZED && g_current.mode == WindowMode::Windowed &&
            !(SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN))
        {
            g_current.width = g_edited.width = event.window.data1;
            g_current.height = g_edited.height = event.window.data2;
            publish();
        }
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
            (event.key.scancode == SDL_SCANCODE_F11 || (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT))))
        {
            g_edited = g_current;
            g_edited.mode = g_current.mode == WindowMode::Windowed ? g_lastFull : WindowMode::Windowed;
            g_applyPending = true;
        }
    }

    void frameUpdate()
    {
        // PS2X_VIDEO_SCRIPT=<s>:<w>x<h>:<mode>[:<render scale>],...: changes applied at those seconds from the first
        // frame, as the Video tab would (unattended checks of the mode switches).
        static std::vector<std::pair<double, Settings>> s_script = []
        {
            std::vector<std::pair<double, Settings>> steps;
            const char *text = std::getenv("PS2X_VIDEO_SCRIPT");
            for (std::string rest = text ? text : ""; !rest.empty();)
            {
                const size_t comma = rest.find(',');
                const std::string step = rest.substr(0, comma);
                rest = comma == std::string::npos ? std::string() : rest.substr(comma + 1);
                double at = 0.0;
                int w = 0, h = 0;
                char mode[16] = {};
                float scale = 0.0f;
                if (std::sscanf(step.c_str(), "%lf:%dx%d:%15[a-z]:%f", &at, &w, &h, mode, &scale) < 4)
                    continue;
                Settings settings;
                settings.width = w;
                settings.height = h;
                settings.renderScale = scale;
                if (parseWindowMode(mode, settings.mode))
                    steps.emplace_back(at, settings);
            }
            return steps;
        }();
        static const uint64_t s_start = SDL_GetTicks();
        while (!s_script.empty() && static_cast<double>(SDL_GetTicks() - s_start) / 1000.0 >= s_script.front().first)
        {
            const Settings &step = s_script.front().second;
            g_edited = g_current;
            g_edited.width = step.width;
            g_edited.height = step.height;
            g_edited.mode = step.mode;
            if (step.renderScale > 0.0f)
                g_edited.renderScale = step.renderScale;
            s_script.erase(s_script.begin());
            g_applyPending = true;
        }
        std::optional<std::pair<Settings, bool>> posted;
        {
            const std::lock_guard lock(g_sharedLock);
            posted.swap(g_posted);
        }
        if (posted)
        {
            g_edited = posted->first;
            g_applyPending = true;
        }
        if (g_applyPending)
        {
            g_applyPending = false;
            apply();
        }
        else if (g_disableUpscaleWithPack != ui::upscaleOffWithTexturePack())
            applyUpscale(g_current);
        if (posted && posted->second && !save())
            std::fprintf(stderr, "[video] could not write %s\n", configPath().c_str());
    }

    Shared shared()
    {
        const std::lock_guard lock(g_sharedLock);
        return g_shared;
    }

    void post(const Settings &settings, bool save)
    {
        const std::lock_guard lock(g_sharedLock);
        g_posted.emplace(settings, save);
    }

    void requestApply() { g_applyPending = true; }

    namespace
    {
        std::atomic<bool> g_widescreenOffered{false};
    }
    void offerWidescreen(bool offered) { g_widescreenOffered.store(offered, std::memory_order_relaxed); }
    bool widescreenOffered() { return g_widescreenOffered.load(std::memory_order_relaxed); }
    namespace
    {
        std::atomic<bool> g_widescreen16x10Offered{false};
    }
    void offerWidescreen16x10(bool offered) { g_widescreen16x10Offered.store(offered, std::memory_order_relaxed); }
    bool widescreen16x10Offered() { return g_widescreen16x10Offered.load(std::memory_order_relaxed); }
    namespace
    {
        std::atomic<bool> g_widescreenUltrawideOffered{false};
    }
    void offerWidescreenUltrawide(bool offered) { g_widescreenUltrawideOffered.store(offered, std::memory_order_relaxed); }
    bool widescreenUltrawideOffered() { return g_widescreenUltrawideOffered.load(std::memory_order_relaxed); }
    float widescreenAspect(const Settings &settings)
    {
        if (!settings.widescreen)
            return 0.0f;
        if (const float ultra = ultrawideAspect(settings.widescreenUltrawide); ultra > 0.0f && widescreenUltrawideOffered())
            return ultra;
        return settings.widescreen16x10 && widescreen16x10Offered() ? 16.0f / 10.0f : 16.0f / 9.0f;
    }
    std::vector<int> hudShapes(const Settings &settings)
    {
        const float picture = widescreenAspect(settings);
        std::vector<int> shapes;
        if (picture <= 0.0f)
            return shapes;
        const bool ultrawide = picture > 2.0f;
        for (int shape = 1; hudShapeName(shape); ++shape)
        {
            const float aspect = hudShapeAspect(shape);
            const bool own = aspect > picture - 0.01f && aspect < picture + 0.01f;
            if (own || shape == 1 || (ultrawide && aspect < picture))
                shapes.push_back(shape);
        }
        return shapes;
    }
    int hudShape(const Settings &settings)
    {
        const std::vector<int> shapes = hudShapes(settings);
        if (shapes.empty())
            return 0;
        for (const int shape : shapes)
            if (shape == settings.widescreenHudShape)
                return shape;
        return shapes.back();
    }
    void setHudShape(Settings &settings, int shape)
    {
        const std::vector<int> shapes = hudShapes(settings);
        settings.widescreenHudShape = shapes.empty() || shape == shapes.back() || !hudShapeName(shape) ? 0 : shape;
    }
    std::string configPath()
    {
        if (const char *path = std::getenv("PS2X_VIDEO_CONFIG"); path && *path)
            return path;
        const std::filesystem::path &dir = userDirectory();
        return (dir.empty() ? std::filesystem::path("video.ini") : dir / "video.ini").string();
    }

    std::string texturePackFolder(const std::string &setting)
    {
        if (setting == "off" || setting == "0")
            return std::string();
        if (!setting.empty())
            return setting;
        std::error_code ec;
        const std::filesystem::path &user = userDirectory();
        return !user.empty() && std::filesystem::is_directory(user / "texture_pack", ec) ? (user / "texture_pack").string() : std::string();
    }

    const Settings &current() { return g_current; }
    Settings &edited() { return g_edited; }

    void apply()
    {
        sanitize(g_edited);
        const bool modeChanged = g_edited.mode != g_current.mode;
        if (modeChanged || g_edited.width != g_current.width || g_edited.height != g_current.height)
            applyWindow(g_current, g_edited);
        render::Renderer::instance().setRenderScale(g_edited.renderScale);
        render::Renderer::instance().setFrameRate(g_edited.frameRate);
        applyUpscale(g_edited);
        render::Renderer::instance().setTextureSmoothing(g_edited.textureSmoothing);
        render::Renderer::instance().setAntiAliasing(g_edited.antiAliasing);
        render::Renderer::instance().setSharpPixels(g_edited.sharpPixels);
        render::Renderer::instance().setPixelTextures(g_edited.pixelTextures);
        if (g_edited.texturePack != g_current.texturePack)
            applyTexturePack(g_edited.texturePack);
        if (g_edited.textureMemory != g_current.textureMemory)
            applyTextureMemory(g_edited.textureMemory);
        g_current = g_edited;
        publish();
        if (modeChanged)
            observe::event("window", modeName(g_current.mode));
        const auto [w, h] = windowSize();
        std::fprintf(stderr, "[video] applied %dx%d %s, render scale %.2f, frame rate %s, texture upscale %s%s%s (window %dx%d)\n",
                     g_current.width, g_current.height, modeName(g_current.mode), g_current.renderScale,
                     frameRateName(g_current.frameRate).c_str(), render::upscaleFactorName(g_current.textureUpscale.factor),
                     g_current.textureUpscale.on() ? " " : "",
                     g_current.textureUpscale.on() ? render::upscaleFilterName(g_current.textureUpscale.filter) : "", w, h);
    }

    bool save()
    {
        Settings s = g_edited;
        if (g_bigPictureBorderless && s.mode == WindowMode::Borderless)
            s.mode = WindowMode::Windowed;
        return writeConfigFile(configPath(), s);
    }

    std::pair<int, int> monitorSize()
    {
        const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(display());
        return mode ? std::pair<int, int>{mode->w, mode->h} : std::pair<int, int>{0, 0};
    }

    int monitorRefresh()
    {
        const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(display());
        return mode ? static_cast<int>(std::lround(mode->refresh_rate)) : 0;
    }

    std::pair<int, int> windowSize()
    {
        int w = 0, h = 0;
        if (g_window)
            SDL_GetWindowSizeInPixels(g_window, &w, &h);
        return {w, h};
    }

    std::vector<std::pair<int, int>> resolutions()
    {
        static const std::pair<int, int> kCommon[] = {
            {640, 480}, {800, 600}, {1024, 768}, {1280, 960}, {1440, 1080}, {1600, 1200}, {1920, 1440}, {2880, 2160}, // 4:3
            {1280, 720}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3200, 1800}, {3840, 2160},           // 16:9
        };
        const auto [monitorWidth, monitorHeight] = monitorSize();
        std::vector<std::pair<int, int>> sizes;
        for (const auto &size : kCommon)
            if (monitorWidth <= 0 || (size.first <= monitorWidth && size.second <= monitorHeight))
                sizes.push_back(size);
        if (monitorWidth > 0)
            sizes.emplace_back(monitorWidth, monitorHeight);
        sizes.emplace_back(g_current.width, g_current.height);
        sizes.emplace_back(g_edited.width, g_edited.height);
        std::sort(sizes.begin(), sizes.end());
        sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
        return sizes;
    }
}

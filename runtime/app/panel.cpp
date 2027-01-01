// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The settings window (F2) and the frame rate counter (F3) (bozo/app/panel.h). The window's look (2026-12: sections on
// the left, settings as rows, Controls split between the controller and the keyboard and mouse) is
// bozo/app/settings_tabs.h's.
// - The host (ImGui's context and backends, the keys, the tab bar, the counter) is written fresh for BozoEngine: the
//   fork's panel host lived in a file that cannot move (phase4-inventory.md section 2.2).
// - The Settings window's Video and Controls tabs are moved from the team's lines of the fork's ps2_debug_panel.cpp
//   (2230-2519, phase4-inventory.md section 2.1): raylib's key reads replaced by SDL3 events
//   (input::bindingFromEvent), four players instead of two, no GS scale (kept in video.ini, not applied).
#include "bozo/app/panel.h"

#include "bozo/app/app.h"
#include "bozo/app/frame_pacer.h"
#include "bozo/app/input_bindings.h"
#include "bozo/audio/meter.h"
#include "bozo/app/live_debug.h"
#include "bozo/app/observe.h"
#include "bozo/app/settings_tabs.h"
#include "bozo/app/video_settings.h"
#include "bozo/app/window.h"
#include "panel_layout.h"
#include "bozo/render/gl.h"
#include "bozo/render/renderer.h"
#include "bozo/render/texture_replace.h"

#include <SDL3/SDL.h>

#include "imgui.h"
#include "imgui_internal.h" // the navigation's window and item (Left back to the list)
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <numeric>
#include <string>
#include <tuple>
#include <vector>

#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#elif defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#endif

namespace bozo::app
{
    namespace
    {
        void drawNotice();

        // While a capture burst runs (showCaptureBurst): at the top right, with the pictures written so far.
        std::atomic<bool> s_burst{false};
        std::atomic<uint64_t> s_burstPictures{0};
        void drawCaptureBurst()
        {
            if (!s_burst.load(std::memory_order_relaxed))
                return;
            const ImGuiViewport *viewport = ImGui::GetMainViewport();
            const float pad = 10.0f * ImGui::GetStyle().FontScaleDpi;
            ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - pad, viewport->WorkPos.y + pad),
                                    ImGuiCond_Always, ImVec2(1.0f, 0.0f));
            ImGui::SetNextWindowBgAlpha(0.55f);
            const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;
            if (ImGui::Begin("##capture-burst", nullptr, flags))
                ImGui::Text("Capturing: %llu pictures (F9 stops)",
                            static_cast<unsigned long long>(s_burstPictures.load(std::memory_order_relaxed)));
            ImGui::End();
        }

        // The labels on the picture (setPictureLabels) at the place the window put it (setPictureRect).
        std::mutex s_labelMutex;
        std::vector<PictureLabel> s_labels;
        int64_t s_labelsAt = 0;
        std::array<float, 4> s_pictureRect{0.0f, 0.0f, 1.0f, 1.0f};
        int64_t nowNs();
        void drawLabels()
        {
            std::vector<PictureLabel> labels;
            std::array<float, 4> rect;
            {
                std::lock_guard lock(s_labelMutex);
                if (s_labels.empty() || nowNs() - s_labelsAt > 250000000)
                    return;
                labels = s_labels;
                rect = s_pictureRect;
            }
            const ImGuiViewport *viewport = ImGui::GetMainViewport();
            ImDrawList *draw = ImGui::GetBackgroundDrawList(const_cast<ImGuiViewport *>(viewport));
            const float px = viewport->Pos.x + rect[0] * viewport->Size.x, py = viewport->Pos.y + rect[1] * viewport->Size.y;
            const float pw = rect[2] * viewport->Size.x, ph = rect[3] * viewport->Size.y;
            ImFont *font = ImGui::GetFont();
            for (const PictureLabel &l : labels)
            {
                if (l.text.empty())
                    continue;
                const float size = std::max(8.0f, l.height * ph);
                const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, l.text.c_str());
                const ImVec2 at(std::round(px + l.x * pw - extent.x * 0.5f), std::round(py + l.y * ph - extent.y));
                const ImU32 colour = IM_COL32(l.rgba & 0xff, (l.rgba >> 8) & 0xff, (l.rgba >> 16) & 0xff, (l.rgba >> 24) & 0xff);
                const ImU32 shade = IM_COL32(0, 0, 0, std::min<int>(220, static_cast<int>(l.rgba >> 24)));
                const float o = std::max(1.0f, size / 14.0f);
                for (const auto &d : {ImVec2(-o, 0), ImVec2(o, 0), ImVec2(0, -o), ImVec2(0, o), ImVec2(o, o)})
                    draw->AddText(font, size, ImVec2(at.x + d.x, at.y + d.y), shade, l.text.c_str());
                draw->AddText(font, size, at, colour, l.text.c_str());
            }
        }

        // While the game is held (showWaiting): the picture dimmed, the line at its centre with moving dots.
        std::atomic<const char *> s_waiting{nullptr};
        std::atomic<int64_t> s_waitingSince{0};
        int64_t nowNs()
        {
            return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }
        void drawWaiting()
        {
            const char *text = s_waiting.load(std::memory_order_acquire);
            if (!text)
                return;
            const double seconds = static_cast<double>(nowNs() - s_waitingSince.load(std::memory_order_relaxed)) * 1e-9;
            if (seconds < 0.2)
                return;
            // Faded in over a quarter of a second.
            const float in = static_cast<float>(std::min(1.0, (seconds - 0.2) / 0.25));
            const ImGuiViewport *viewport = ImGui::GetMainViewport();
            ImDrawList *draw = ImGui::GetBackgroundDrawList(const_cast<ImGuiViewport *>(viewport));
            const ImVec2 lo = viewport->Pos, hi(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y);
            draw->AddRectFilled(lo, hi, IM_COL32(0, 0, 0, static_cast<int>(150 * in)));
            char line[160];
            const int dots = static_cast<int>(seconds * 2.5) % 4;
            std::snprintf(line, sizeof line, "%s%.*s%*s", text, dots, "...", 3 - dots, "");
            const float scale = 1.6f;
            ImFont *font = ImGui::GetFont();
            const float size = ImGui::GetFontSize() * scale;
            const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, line);
            const ImVec2 at((lo.x + hi.x - extent.x) * 0.5f, (lo.y + hi.y - extent.y) * 0.5f);
            const float pad = size * 0.8f;
            draw->AddRectFilled(ImVec2(at.x - pad, at.y - pad * 0.6f), ImVec2(at.x + extent.x + pad, at.y + extent.y + pad * 0.6f),
                                IM_COL32(0, 0, 0, static_cast<int>(170 * in)), size * 0.4f);
            draw->AddText(font, size, at, IM_COL32(255, 255, 255, static_cast<int>(255 * in)), line);
        }

        // While the game is fast-forwarded (FramePacer::speedPercent, set by the window): its speed at the top left.
        void drawFastForward()
        {
            const uint32_t speed = FramePacer::speedPercent().load(std::memory_order_relaxed);
            if (speed == 100u)
                return;
            const ImGuiViewport *viewport = ImGui::GetMainViewport();
            const float pad = 10.0f * ImGui::GetStyle().FontScaleDpi;
            ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + pad, viewport->WorkPos.y + pad), ImGuiCond_Always);
            ImGui::SetNextWindowBgAlpha(0.45f);
            const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;
            if (ImGui::Begin("##fast-forward", nullptr, flags))
            {
                if (speed == 0u)
                    ImGui::TextUnformatted(">> unlimited");
                else if (speed % 100u == 0u)
                    ImGui::Text(">> %ux", speed / 100u);
                else
                    ImGui::Text(">> %u%%", speed);
            }
            ImGui::End();
        }
    }

    namespace
    {
        bool isPadBinding(const input::Binding &binding)
        {
            return binding.source == input::Source::GamepadButton || binding.source == input::Source::GamepadAxis;
        }

        // The system's interface font (Segoe UI on Windows; Noto Sans, DejaVu Sans, Liberation Sans or Cantarell on
        // Linux), else ImGui's own; PS2X_UI_FONT=<.ttf / .otf> picks one, PS2X_UI_FONT=default ImGui's.
        void loadFont()
        {
            ImGuiIO &io = ImGui::GetIO();
            constexpr float kSize = 17.0f;
            std::vector<std::string> candidates;
            const char *chosen = std::getenv("PS2X_UI_FONT");
            if (chosen && std::string(chosen) == "default")
            {
                io.Fonts->AddFontDefault();
                return;
            }
            if (chosen && *chosen)
                candidates.emplace_back(chosen);
#ifdef _WIN32
            const char *root = std::getenv("SystemRoot");
            candidates.push_back(std::string(root && *root ? root : "C:\\Windows") + "\\Fonts\\segoeui.ttf");
#else
            for (const char *path : {"/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", "/usr/share/fonts/noto/NotoSans-Regular.ttf",
                                     "/usr/share/fonts/google-noto/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                                     "/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/dejavu/DejaVuSans.ttf",
                                     "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
                                     "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
                                     "/usr/share/fonts/cantarell/Cantarell-VF.otf"})
                candidates.emplace_back(path);
#endif
            for (const std::string &path : candidates)
            {
                std::error_code ec;
                if (std::filesystem::is_regular_file(path, ec) && io.Fonts->AddFontFromFileTTF(path.c_str(), kSize))
                {
                    ImGui::GetStyle().FontSizeBase = kSize;
                    return;
                }
            }
            io.Fonts->AddFontDefault();
        }

        // A binding as the player reads it: "Space", "A", "Mouse left", "Left stick right" (bindingLabel without its
        // "key:" / "pad:" part, the words in sentence case).
        std::string bindingText(const input::Binding &binding, PadStyle style)
        {
            using input::Source;
            switch (binding.source)
            {
            case Source::MouseWheel:
                return binding.direction > 0 ? "Wheel up" : "Wheel down";
            case Source::MouseMove:
                return binding.code == 0 ? (binding.direction > 0 ? "Mouse right" : "Mouse left")
                                         : (binding.direction > 0 ? "Mouse down" : "Mouse up");
            case Source::GamepadAxis:
            {
                static const char *kAxes[][2] = {{"Left stick left", "Left stick right"}, {"Left stick up", "Left stick down"},
                                                 {"Right stick left", "Right stick right"}, {"Right stick up", "Right stick down"},
                                                 {"Left trigger", "Left trigger"}, {"Right trigger", "Right trigger"}};
                if (binding.code >= 0 && binding.code < 6)
                    return kAxes[binding.code][binding.direction > 0 ? 1 : 0];
                break;
            }
            case Source::GamepadButton:
                switch (binding.code)
                {
                case SDL_GAMEPAD_BUTTON_DPAD_UP:
                    return "D-pad up";
                case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
                    return "D-pad down";
                case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
                    return "D-pad left";
                case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
                    return "D-pad right";
                case SDL_GAMEPAD_BUTTON_BACK:
                    return style == PadStyle::PlayStation ? "Share" : style == PadStyle::Switch ? "-" : "View";
                case SDL_GAMEPAD_BUTTON_START:
                    return style == PadStyle::PlayStation ? "Options" : style == PadStyle::Switch ? "+" : "Menu";
                case SDL_GAMEPAD_BUTTON_GUIDE:
                    return "Guide";
                case SDL_GAMEPAD_BUTTON_TOUCHPAD:
                    return "Touchpad";
                default:
                    break;
                }
                break;
            default:
                break;
            }
            std::string text = input::bindingLabel(binding, style == PadStyle::Unknown ? PadStyle::Xbox : style);
            if (const size_t colon = text.find(':'); colon != std::string::npos)
                text.erase(0, colon + 1);
            if (binding.source == Source::MouseButton)
                text = "Mouse " + text;
            // A gamepad's names, a letter and F1-F24 stay as they are ("A", "LB", "F5"); the others in sentence case
            // ("LEFT_SHIFT": "Left shift"), the keypad's as Numpad ("KP_0": "Numpad 0").
            if (text.rfind("KP_", 0) == 0)
                text.replace(0, 3, "NUMPAD_");
            const bool keep = binding.source == Source::GamepadButton || text.size() == 1 ||
                              (text.size() <= 3 && text[0] == 'F' && std::isdigit(static_cast<unsigned char>(text[1])));
            if (!keep)
            {
                for (size_t i = 1; i < text.size(); ++i)
                    text[i] = text[i] == '_' ? ' ' : static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
                if (!text.empty())
                    text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
            }
            return text;
        }

        // A hint in the footer: its key drawn as a cap (not a button: the gamepad's focus skips it), then what it does;
        // left out when it would reach `limit` (the section's buttons).
        void hint(const char *key, const char *what, float limit)
        {
            const ui::Palette &p = ui::palette();
            const float u = ImGui::GetStyle().FontScaleDpi;
            ImDrawList *draw = ImGui::GetWindowDrawList();
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const ImVec2 size = ImGui::CalcTextSize(key);
            const float height = ImGui::GetTextLineHeight() + 4.0f * u;
            const float width = std::max(size.x + 12.0f * u, height);
            if (at.x + width + 6.0f * u + ImGui::CalcTextSize(what).x + 16.0f * u > limit)
                return;
            draw->AddRectFilled(at, ImVec2(at.x + width, at.y + height), p.border, 5.0f * u);
            draw->AddText(ImVec2(at.x + (width - size.x) * 0.5f, at.y + (height - size.y) * 0.5f), p.text, key);
            ImGui::Dummy(ImVec2(width, height));
            ImGui::SameLine(0.0f, 6.0f * u);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 2.0f * u);
            ImGui::TextDisabled("%s", what);
            ImGui::SameLine(0.0f, 16.0f * u);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 2.0f * u);
        }
    }

    struct Panel::Impl
    {
        SDL_Window *window = nullptr;
        bool ready = false;
        bool settings = false; // F2
        bool focusSettings = false; // just opened: the settings window takes the focus (gamepad navigation)
        bool overlay = false;  // F3
        bool settingsSaid = false; // the settings window's state last reported (observe::event "settings")
        std::string openTab;   // PS2X_SETTINGS_OPEN's tab, selected once
        std::string iniPath;   // imgui.ini (ImGui keeps the pointer)
        std::string section;   // the settings window's section shown ("Video", "Controls", a port's tab)
        int controlsPlayer = 0;
        bool controlsKeyboard = false; // Controls shows the keyboard and mouse (else the controller)
        bool controlsPicked = false;   // controlsKeyboard chosen (else: the keyboard when no controller is plugged in)
        bool focusBody = false; // Right on a section: its first setting focused (drawSettings)
        bool focusSection = false; // Left with nothing more on the left in a section: back to its name in the list
        ImGuiID leftFrom = 0;      // the setting Left was pressed on, and when (-1: none)
        int leftAt = -1;
        int bindingAction = -1; // the action an Add waits an input for (-1: none), on controlsKeyboard's device
        double gameFps = 0.0, presentFps = 0.0, frameMs = 0.0;
        PanelLayout layout;                     // the settings window's place, size and the darkness behind it
        PanelLayout layoutSaved;                // as settings_window.ini has it
        std::filesystem::path layoutPath;
        PanelRect placed{}, placedIn{};         // where it was put, in which game's window (put again when either changes)
        bool placeAgain = true;

        void openSettings(bool open);
        void saveLayout();
        void drawLayoutOptions();
        void drawSettings();
        void drawVideoTab();
        void drawVideoFooter();
        void drawControlsTab();
        void drawControlsFooter();
        void drawDebugTab();
        int meterOut = 0, meterIn = 0; // the Debug tab's mixer level: the peaks of the last second (audio/meter.h)
        std::chrono::steady_clock::time_point meterSince{};
        void drawOverlay();
        void saySettings()
        {
            if (settings != settingsSaid)
            {
                settingsSaid = settings;
                observe::event("settings", settings ? "open" : "closed");
            }
        }
    };

    Panel::Panel() : impl_(new Impl) {}
    Panel::~Panel()
    {
        shutdown();
        delete impl_;
    }

    bool Panel::init(SDL_Window *window, void *glContext)
    {
        Impl &m = *impl_;
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
        const std::filesystem::path &user = userDirectory();
        m.iniPath = (user.empty() ? std::filesystem::path("imgui.ini") : user / "imgui.ini").string();
        io.IniFilename = m.iniPath.c_str();
        m.layoutPath = user.empty() ? std::filesystem::path("settings_window.ini") : user / "settings_window.ini";
        m.layout = m.layoutSaved = PanelLayout::load(m.layoutPath);
        // The monitor's scale (a 4K screen at 150 %: the panel at 150 %), the system's interface font, the look's style.
        const float scale = std::clamp(SDL_GetWindowDisplayScale(window), 1.0f, 4.0f);
        loadFont();
        ui::applyStyle(scale);
        if (!ImGui_ImplSDL3_InitForOpenGL(window, glContext) || !ImGui_ImplOpenGL3_Init("#version 330"))
        {
            std::fprintf(stderr, "[panel] ImGui's SDL3 / OpenGL 3 backends could not start: no settings window\n");
            ImGui::DestroyContext();
            return false;
        }
        // Every gamepad steers the settings window (any player's), not only the first plugged in.
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
        m.window = window;
        m.ready = true;
        if (const char *show = std::getenv("PS2X_SHOW_FPS"); show && *show == '1')
            m.overlay = true;
        if (const char *open = std::getenv("PS2X_SETTINGS_OPEN"); open && *open)
        {
            m.openSettings(true);
            m.openTab = open;
        }
        return true;
    }

    void Panel::shutdown()
    {
        Impl &m = *impl_;
        if (!m.ready)
            return;
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        m.ready = false;
    }

    void Panel::handleEvent(const SDL_Event &event)
    {
        Impl &m = *impl_;
        if (!m.ready)
            return;
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
        {
            if (event.key.scancode == SDL_SCANCODE_F2)
            {
                toggleSettings();
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F3)
            {
                m.overlay = !m.overlay;
                observe::event("overlay", m.overlay ? "on" : "off");
                return;
            }
        }
        ImGui_ImplSDL3_ProcessEvent(&event);
        // Controls: the first input since Add was clicked (mouse input only over the game, not over the panel).
        if (m.settings && m.bindingAction >= 0)
        {
            input::Binding binding;
            // Only the device the Controls section shows: a key pressed on the controller's page (or a button on the
            // keyboard's) is not bound, the wait goes on.
            if (input::bindingFromEvent(event, binding) && isPadBinding(binding) != m.controlsKeyboard)
            {
                const bool mouse = binding.source == input::Source::MouseButton || binding.source == input::Source::MouseWheel ||
                                   binding.source == input::Source::MouseMove;
                if (!(mouse && ImGui::GetIO().WantCaptureMouse))
                {
                    // config() takes the same (non-recursive) mutex: fetched before the lock, as the other callers do.
                    // Under the lock it threw "resource deadlock would occur" at the first input after Add.
                    input::Config &config = input::config();
                    std::lock_guard<std::mutex> lock(input::configMutex());
                    std::vector<input::Binding> &list = config.players[m.controlsPlayer].actions[m.bindingAction];
                    if (std::find(list.begin(), list.end(), binding) == list.end())
                        list.push_back(binding);
                    m.bindingAction = -1;
                }
            }
        }
    }

    void Panel::setRates(double gameFramesPerSecond, double presentsPerSecond, double frameMs)
    {
        impl_->gameFps = gameFramesPerSecond;
        impl_->presentFps = presentsPerSecond;
        impl_->frameMs = frameMs;
    }

    bool Panel::settingsOpen() const { return impl_->ready && impl_->settings; }
    void Panel::toggleSettings()
    {
        Impl &m = *impl_;
        if (!m.ready)
            return;
        m.openSettings(!m.settings);
    }

    void Panel::Impl::openSettings(bool open)
    {
        settings = open;
        focusSettings = open;
        if (!open)
            bindingAction = -1;
        else if (layout.automaticReset)
            layout.reset();
        placeAgain = true;
        saveLayout();
    }

    void Panel::Impl::saveLayout()
    {
        if (layout == layoutSaved)
            return;
        layoutSaved = layout;
        if (!layout.save(layoutPath))
            std::fprintf(stderr, "[panel] could not write %s\n", layoutPath.string().c_str());
    }
    bool Panel::holdsGamepads() const { return impl_->ready && impl_->settings; }
    bool Panel::overlayShown() const { return impl_->ready && impl_->overlay; }
    bool Panel::holdsKeyboard() const
    {
        return impl_->ready && impl_->settings && (impl_->bindingAction >= 0 || ImGui::GetIO().WantTextInput);
    }
    bool Panel::holdsMouse() const { return impl_->ready && impl_->settings; }
    void Panel::setCursorHidden(bool hidden)
    {
        if (!impl_->ready)
            return;
        ImGuiIO &io = ImGui::GetIO();
        if (hidden)
            io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        else
            io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
    }

    void Panel::draw()
    {
        Impl &m = *impl_;
        if (!m.ready)
            return;
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        drawLabels();
        drawWaiting();
        m.saySettings();
        if (m.settings)
            m.drawSettings();
        m.saySettings();
        if (m.overlay)
            m.drawOverlay();
        drawNotice();
        drawFastForward();
        drawCaptureBurst();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    // ---- Notices (notify): a save state's result, bottom left for a few seconds ----

    namespace
    {
        std::mutex s_noticeMutex;
        std::string s_notice;
        std::chrono::steady_clock::time_point s_noticeAt;

        void drawNotice()
        {
            std::string text;
            {
                std::lock_guard lock(s_noticeMutex);
                if (s_notice.empty() || std::chrono::steady_clock::now() - s_noticeAt > std::chrono::seconds(4))
                    return;
                text = s_notice;
            }
            const ImGuiViewport *viewport = ImGui::GetMainViewport();
            const float pad = 10.0f * ImGui::GetStyle().FontScaleDpi;
            ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + pad, viewport->WorkPos.y + viewport->WorkSize.y - pad),
                                    ImGuiCond_Always, ImVec2(0.0f, 1.0f));
            ImGui::SetNextWindowBgAlpha(0.55f);
            const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;
            if (ImGui::Begin("##notice", nullptr, flags))
                ImGui::TextUnformatted(text.c_str());
            ImGui::End();
        }
    }

    void showCaptureBurst(bool on, uint64_t pictures)
    {
        s_burstPictures.store(pictures, std::memory_order_relaxed);
        s_burst.store(on, std::memory_order_relaxed);
    }

    void setPictureLabels(std::vector<PictureLabel> labels)
    {
        std::lock_guard lock(s_labelMutex);
        s_labels = std::move(labels);
        s_labelsAt = nowNs();
    }

    void setPictureRect(float x, float y, float w, float h)
    {
        std::lock_guard lock(s_labelMutex);
        s_pictureRect = {x, y, w, h};
    }

    void showWaiting(const char *text)
    {
        if (text && !s_waiting.load(std::memory_order_relaxed))
            s_waitingSince.store(nowNs(), std::memory_order_relaxed);
        s_waiting.store(text, std::memory_order_release);
    }

    void notify(const std::string &text)
    {
        {
            std::lock_guard lock(s_noticeMutex);
            s_notice = text;
            s_noticeAt = std::chrono::steady_clock::now();
        }
        observe::event("notice", text);
    }

    std::string stateSlotPath(int slot)
    {
        std::filesystem::path dir = userDirectory().empty() ? std::filesystem::path("states") : userDirectory() / "states";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return (dir / ("slot" + std::to_string(slot) + ".state")).string();
    }

    std::string stateSlotPicturePath(int slot)
    {
        return std::filesystem::path(stateSlotPath(slot)).replace_extension(".png").string();
    }

    std::string stateSlotSummary(int slot)
    {
        const std::filesystem::path path = stateSlotPath(slot);
        std::error_code ec;
        const auto written = std::filesystem::last_write_time(path, ec);
        if (ec)
            return "Slot " + std::to_string(slot) + ": empty";
        const auto system = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            std::chrono::file_clock::to_sys(written));
        const std::time_t t = std::chrono::system_clock::to_time_t(system);
        char when[32] = "";
        if (const std::tm *local = std::localtime(&t))
            std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", local);
        return "Slot " + std::to_string(slot) + ": saved " + when;
    }

    namespace
    {
        std::atomic<int> s_stateSlot{0};

        // The Save states tab's thumbnails: each slot's picture as a texture, loaded again when its file changes (the
        // window's thread, which owns the GL context; a file still being written fails to load and is tried again).
        struct Thumbnail
        {
            render::gl::GLuint texture = 0;
            std::filesystem::file_time_type loaded{};
            int width = 0, height = 0;
        };
        std::array<Thumbnail, kStateSlots> s_thumbnails;

        const Thumbnail &thumbnail(int slot)
        {
            Thumbnail &t = s_thumbnails[static_cast<size_t>(slot)];
            const std::string path = stateSlotPicturePath(slot);
            std::error_code ec;
            const auto written = std::filesystem::last_write_time(path, ec);
            const render::gl::Api &g = render::gl::api();
            if (ec)
            {
                if (t.texture)
                    g.DeleteTextures(1, &t.texture);
                t = Thumbnail{};
                return t;
            }
            if (t.texture && written == t.loaded)
                return t;
            SDL_Surface *file = SDL_LoadPNG(path.c_str());
            SDL_Surface *rgba = file ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : nullptr;
            if (rgba)
            {
                if (!t.texture)
                    g.GenTextures(1, &t.texture);
                g.BindTexture(render::gl::kTexture2D, t.texture);
                g.TexParameteri(render::gl::kTexture2D, render::gl::kTextureMinFilter, static_cast<render::gl::GLint>(render::gl::kLinear));
                g.TexParameteri(render::gl::kTexture2D, render::gl::kTextureMagFilter, static_cast<render::gl::GLint>(render::gl::kLinear));
                g.TexParameteri(render::gl::kTexture2D, render::gl::kTextureWrapS, static_cast<render::gl::GLint>(render::gl::kClampToEdge));
                g.TexParameteri(render::gl::kTexture2D, render::gl::kTextureWrapT, static_cast<render::gl::GLint>(render::gl::kClampToEdge));
                g.PixelStorei(render::gl::kUnpackAlignment, 4);
                g.TexImage2D(render::gl::kTexture2D, 0, static_cast<render::gl::GLint>(render::gl::kRgba8), rgba->w, rgba->h, 0,
                             render::gl::kRgba, render::gl::kUnsignedByte, rgba->pixels);
                g.BindTexture(render::gl::kTexture2D, 0);
                t.loaded = written;
                t.width = rgba->w;
                t.height = rgba->h;
                SDL_DestroySurface(rgba);
            }
            if (file)
                SDL_DestroySurface(file);
            return t;
        }
    }
    int stateSlot() { return s_stateSlot.load(std::memory_order_relaxed); }
    void setStateSlot(int slot) { s_stateSlot.store(((slot % kStateSlots) + kStateSlots) % kStateSlots); }

    bool deleteStateSlot(int slot)
    {
        std::error_code ec, pictureError;
        const bool gone = std::filesystem::remove(stateSlotPath(slot), ec);
        if (gone && !ec)
            std::filesystem::remove(stateSlotPicturePath(slot), pictureError);
        notify(gone && !ec ? "Slot " + std::to_string(slot) + " deleted" : "Slot " + std::to_string(slot) + " could not be deleted");
        return gone && !ec;
    }

    namespace
    {
        // "Delete slot 3?", asked by the Delete buttons: only its own Delete deletes, Keep it has the focus.
        void deleteStatePopup(int &slot, bool ask)
        {
            const char *const title = "Delete the save state?";
            if (ask)
                ImGui::OpenPopup(title);
            const float u = ImGui::GetStyle().FontScaleDpi;
            const ImGuiViewport *viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.5f),
                                    ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f * u, 20.0f * u));
            if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar))
            {
                // Each line, and the two buttons, in the middle of the longest one's width.
                const char *const warning = "Its file is removed from the disk: this cannot be undone.";
                const std::string summary = stateSlotSummary(slot);
                const float left = ImGui::GetCursorPosX();
                const float width = std::max(ImGui::CalcTextSize(warning).x, ImGui::CalcTextSize(summary.c_str()).x);
                const auto centre = [&](float item) { ImGui::SetCursorPosX(left + std::max(0.0f, (width - item) * 0.5f)); };
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.2f);
                centre(ImGui::CalcTextSize(title).x);
                ImGui::TextUnformatted(title);
                ImGui::PopFont();
                centre(ImGui::CalcTextSize(summary.c_str()).x);
                ImGui::TextUnformatted(summary.c_str());
                centre(ImGui::CalcTextSize(warning).x);
                ImGui::TextDisabled("%s", warning);
                ImGui::Dummy(ImVec2(0.0f, 6.0f * u));
                const ImGuiStyle &style = ImGui::GetStyle();
                centre(ImGui::CalcTextSize("Keep it").x + ImGui::CalcTextSize("Delete").x + style.FramePadding.x * 4.0f + style.ItemSpacing.x);
                if (ui::button("Keep it"))
                    ImGui::CloseCurrentPopup();
                ImGui::SetItemDefaultFocus();
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.25f, 0.22f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.30f, 0.26f, 1.0f));
                if (ImGui::Button("Delete"))
                {
                    deleteStateSlot(slot);
                    ImGui::CloseCurrentPopup();
                }
                ui::reportFocus("button", "", "Delete");
                ImGui::PopStyleColor(2);
                ImGui::EndPopup();
            }
            ImGui::PopStyleVar();
        }
    }

    void registerStateTab(std::function<void(int)> save, std::function<void(int)> load)
    {
        ui::registerTab("Save states", [save, load] {
            static int toDelete = 0; // the slot the question is about
            bool askDelete = false;
            ImGui::TextDisabled("F5 saves the selected slot, F7 loads it, F6 / Shift+F6 selects the next / previous.");
            ImGui::Separator();
            const float unit = ImGui::GetStyle().FontScaleDpi;
            const ImVec2 picture(96.0f * unit, 72.0f * unit);
            for (int slot = 0; slot < kStateSlots; ++slot)
            {
                ImGui::PushID(slot);
                const std::string summary = stateSlotSummary(slot);
                const float buttons = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 190.0f * unit;
                // The picture taken when it was saved (a blank box without one), larger under the pointer.
                const Thumbnail &t = thumbnail(slot);
                const bool hasPicture = t.texture && !summary.ends_with(": empty");
                if (hasPicture)
                {
                    const ImTextureID id = static_cast<ImTextureID>(t.texture);
                    ImGui::Image(id, picture);
                    if (ImGui::BeginItemTooltip())
                    {
                        ImGui::Image(id, ImVec2(static_cast<float>(t.width) * unit, static_cast<float>(t.height) * unit));
                        ImGui::EndTooltip();
                    }
                }
                else
                    ImGui::Dummy(ImVec2(picture.x, ImGui::GetFrameHeight())); // an empty slot's row stays one line
                ImGui::SameLine();
                // The slot's line, centred on its picture (a group: SameLine stays on its line).
                const float groupX = ImGui::GetCursorPosX();
                ImGui::BeginGroup();
                if (hasPicture)
                    ImGui::Dummy(ImVec2(0.0f, (picture.y - ImGui::GetFrameHeight()) * 0.5f - ImGui::GetStyle().ItemSpacing.y));
                if (ImGui::RadioButton(summary.c_str(), stateSlot() == slot))
                    setStateSlot(slot);
                ui::reportFocus(stateSlot() == slot ? "selected" : "radio", "", summary.c_str());
                if (ImGui::GetItemRectSize().x + ImGui::GetStyle().ItemSpacing.x <= buttons - groupX)
                    ImGui::SameLine(buttons - groupX);
                if (ImGui::Button("Save"))
                {
                    setStateSlot(slot);
                    save(slot);
                }
                ui::reportFocus("button", "Save", summary.c_str());
                ImGui::SameLine();
                ImGui::BeginDisabled(summary.ends_with(": empty"));
                if (ImGui::Button("Load"))
                {
                    setStateSlot(slot);
                    load(slot);
                }
                ui::reportFocus("button", "Load", summary.c_str());
                ImGui::SameLine();
                if (ImGui::Button("Delete"))
                {
                    toDelete = slot;
                    askDelete = true;
                }
                ui::reportFocus("button", "Delete", summary.c_str());
                ImGui::EndDisabled();
                ImGui::EndGroup();
                ImGui::PopID();
            }
            deleteStatePopup(toDelete, askDelete);
            ImGui::Separator();
            ImGui::TextDisabled("Files: %s", std::filesystem::path(stateSlotPath(0)).parent_path().string().c_str());
        });
    }

    // ---- F3: the frame rate counter ----

    void Panel::Impl::drawOverlay()
    {
        const ImGuiViewport *viewport = ImGui::GetMainViewport();
        const float pad = 10.0f * ImGui::GetStyle().FontScaleDpi;
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - pad, viewport->WorkPos.y + pad), ImGuiCond_Always,
                                ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowBgAlpha(0.45f);
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;
        if (ImGui::Begin("##fps", nullptr, flags))
        {
            // The pictures a second the player sees: the game's frames, or the presents while frames are drawn between
            // them (a frame rate above the game's). Its colour is the game's own rate (the game's speed): green at 59 and
            // over, yellow at 50, red below.
            const ImVec4 colour = gameFps >= 59.0 ? ImVec4(0.55f, 1.0f, 0.55f, 1.0f)
                                  : gameFps >= 50.0 ? ImVec4(1.0f, 0.85f, 0.35f, 1.0f)
                                                    : ImVec4(1.0f, 0.45f, 0.4f, 1.0f);
            if (render::Renderer::instance().interpolating())
            {
                ImGui::TextColored(colour, "%.0f FPS", presentFps);
                ImGui::TextDisabled("game %.1f a second, %.1f ms a frame", gameFps, frameMs);
            }
            else
            {
                ImGui::TextColored(colour, "%.1f FPS", gameFps);
                ImGui::TextDisabled("%.1f ms a frame, %.0f pictures shown a second", frameMs, presentFps);
            }
        }
        ImGui::End();
    }

    // ---- F2: the settings window ----
    //
    // The game dimmed behind a panel in the middle: the sections listed on the left (Video, Controls, the port's own
    // tabs, Quit game at the bottom), the section's settings on the right as rows (bozo/app/settings_tabs.h's look), a
    // footer with the gamepad's or the keyboard's hints and the section's buttons. LB / RB step through the sections.

    namespace
    {
        // The section's footer buttons (drawVideoFooter's, drawControlsFooter's): their labels, the primary one last.
        std::vector<const char *> footerLabels(const std::string &section)
        {
            if (section == "Video")
                return {"Revert", "Apply", "Apply and save"};
            if (section == "Controls")
                return {"Reset to defaults", "Save"};
            return {};
        }

        float footerButtonsWidth(const std::string &section)
        {
            const ImGuiStyle &style = ImGui::GetStyle();
            float width = 0.0f;
            for (const char *label : footerLabels(section))
                width += ImGui::CalcTextSize(label).x + style.FramePadding.x * 2.0f + style.ItemSpacing.x;
            return width;
        }
    }

    void Panel::Impl::drawSettings()
    {
        const float u = ImGui::GetStyle().FontScaleDpi;
        const ui::Palette &p = ui::palette();
        const ImGuiViewport *viewport = ImGui::GetMainViewport();
        ImGui::GetBackgroundDrawList(const_cast<ImGuiViewport *>(viewport))
            ->AddRectFilled(viewport->Pos, ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y),
                            IM_COL32(4, 6, 10, layout.dimming * 255 / 100));
        // Where the player left it (dragged by any empty part of it, resized by its edges), else in the middle.
        const PanelRect area{viewport->WorkPos.x, viewport->WorkPos.y, viewport->WorkSize.x, viewport->WorkSize.y};
        if (placeAgain || area != placedIn)
        {
            placed = layout.place(area, u);
            placedIn = area;
            placeAgain = false;
            ImGui::SetNextWindowPos(ImVec2(placed.x, placed.y), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(placed.w, placed.h), ImGuiCond_Always);
        }
        const PanelRect limits = PanelLayout::limits(area, u);
        ImGui::SetNextWindowSizeConstraints(ImVec2(limits.x, limits.y), ImVec2(limits.w, limits.h));
        if (focusSettings)
        {
            ImGui::SetNextWindowFocus();
            focusSettings = false;
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking |
                                       ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        const bool shown = ImGui::Begin("Settings##bozo", &settings, flags);
        ImGui::PopStyleVar();
        if (!shown)
        {
            ImGui::End();
            return;
        }

        const ImVec2 size = ImGui::GetWindowSize();
        {
            const ImVec2 at = ImGui::GetWindowPos();
            const PanelRect now{at.x, at.y, size.x, size.y};
            const auto differs = [](float a, float b) { return std::fabs(a - b) > 1.0f; }; // (ImGui rounds to pixels)
            if (differs(now.x, placed.x) || differs(now.y, placed.y) || differs(now.w, placed.w) || differs(now.h, placed.h))
            {
                layout.take(now, area, u);
                placed = now;
                placeAgain = false;
            }
            // Let go of: kept, and brought back whole when part of it was left outside the game's window.
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && layout != layoutSaved)
            {
                saveLayout();
                placeAgain = true;
            }
        }

        // The sections: the window's own, then the port's (bozo::app::ui::registerTab).
        const std::vector<ui::Tab> portTabs = ui::tabs();
        std::vector<std::string> sections = {"Video", "Controls"};
        for (const ui::Tab &tab : portTabs)
            if (tab.name != "Debug") // a port's Debug tab: drawn in the engine's (drawDebugTab)
                sections.push_back(tab.name);
        sections.push_back("Debug");
        // PS2X_SETTINGS_OPEN's section, once ("Controls/Keyboard" or "Controls/Controller": that page of Controls).
        if (!openTab.empty())
        {
            std::string name = openTab;
            if (const size_t slash = name.find('/'); slash != std::string::npos)
            {
                controlsKeyboard = name.compare(slash + 1, std::string::npos, "Keyboard") == 0;
                controlsPicked = true;
                name.resize(slash);
            }
            if (std::find(sections.begin(), sections.end(), name) != sections.end())
                section = name;
            openTab.clear();
        }
        if (std::find(sections.begin(), sections.end(), section) == sections.end())
            section = sections.front();
        const auto select = [&](const std::string &name)
        {
            if (name != section)
                bindingAction = -1;
            section = name;
        };
        // LB / RB: the previous / next section (not while a control is held or a popup is open).
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive() &&
            !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) && bindingAction < 0)
        {
            const auto at = std::find(sections.begin(), sections.end(), section) - sections.begin();
            const auto count = static_cast<long>(sections.size());
            if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false))
                select(sections[static_cast<size_t>((at + count - 1) % count)]);
            else if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false))
                select(sections[static_cast<size_t>((at + 1) % count)]);
        }
        if (!settings)
            bindingAction = -1;

        const ImVec2 origin = ImGui::GetWindowPos();
        ImDrawList *windowDraw = ImGui::GetWindowDrawList();
        const float navWidth = 200.0f * u;
        const float rounding = ImGui::GetStyle().WindowRounding;
        // Inside the window's border (its line stays whole, the corners follow it).
        const float border = ImGui::GetStyle().WindowBorderSize;
        windowDraw->AddRectFilled(ImVec2(origin.x + border, origin.y + border), ImVec2(origin.x + navWidth, origin.y + size.y - border), p.nav,
                                  rounding - border, ImDrawFlags_RoundCornersLeft);
        windowDraw->AddLine(ImVec2(origin.x + navWidth, origin.y), ImVec2(origin.x + navWidth, origin.y + size.y), p.border);

        // ---- The sections' list ----
        bool askQuit = false;
        ui::setSection("");
        ImGui::SetCursorPos(ImVec2(0.0f, 0.0f));
        ImGui::BeginChild("##sections", ImVec2(navWidth, size.y), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
        {
            ImDrawList *draw = ImGui::GetWindowDrawList();
            std::string intoSection;
            const auto item = [&](const char *name, const char *part, bool selected, uint32_t colour)
            {
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const ImVec2 box(navWidth - 20.0f * u, ImGui::GetFrameHeight() + 8.0f * u);
                // EnableNav: ImGui leaves an InvisibleButton out of the keyboard's and the gamepad's moves (1.92); without it
                // a controller moved neither through the sections nor into one (only LB / RB changed it).
                const bool pressed = ImGui::InvisibleButton(name, box, ImGuiButtonFlags_EnableNav);
                ui::reportFocus(part, "", name);
                if (selected && focusSection) // (SetKeyboardFocusHere did not leave the section's settings)
                {
                    ImGui::SetFocusID(ImGui::GetItemID(), ImGui::GetCurrentWindow());
                    ImGui::SetNavCursorVisibleAfterMove();
                    focusSection = false;
                }
                // Right on a section: into its settings (that section shown, its first setting focused). ImGui's own move
                // from the list kept to the list in the sections with a long body (Video, Controls, a port's tab).
                if (ImGui::IsItemFocused() && (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false) ||
                                               ImGui::IsKeyPressed(ImGuiKey_RightArrow, false)))
                    intoSection = name;
                const bool hovered = ImGui::IsItemHovered();
                // The selected one: its whole left edge in the accent, following its rounded corners (the accent's item,
                // then the soft fill over all of it but that edge).
                if (selected)
                {
                    draw->AddRectFilled(at, ImVec2(at.x + box.x, at.y + box.y), p.accent, 8.0f * u);
                    draw->AddRectFilled(ImVec2(at.x + 3.0f * u, at.y), ImVec2(at.x + box.x, at.y + box.y), p.accentSoft, 8.0f * u,
                                        ImDrawFlags_RoundCornersRight);
                }
                else if (hovered)
                    draw->AddRectFilled(at, ImVec2(at.x + box.x, at.y + box.y), p.cardHover, 8.0f * u);
                const ImVec2 text = ImGui::CalcTextSize(name);
                draw->AddText(ImVec2(at.x + 14.0f * u, at.y + (box.y - text.y) * 0.5f), selected ? p.text : colour, name);
                return pressed;
            };
            ImGui::SetCursorPos(ImVec2(18.0f * u, 20.0f * u));
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.25f);
            ImGui::TextUnformatted("Settings");
            ImGui::PopFont();
            ImGui::Dummy(ImVec2(0.0f, 6.0f * u));
            for (const std::string &name : sections)
            {
                ImGui::SetCursorPosX(10.0f * u);
                if (item(name.c_str(), "section", name == section, p.dim))
                    select(name);
            }
            if (std::find(sections.begin(), sections.end(), intoSection) != sections.end())
            {
                select(intoSection);
                focusBody = true;
            }
            ImGui::SetCursorPos(ImVec2(10.0f * u, size.y - ImGui::GetFrameHeight() - 26.0f * u));
            if (item("Quit game", "button", false, IM_COL32(0xe0, 0x7a, 0x6e, 0xff)))
                askQuit = true;
        }
        ImGui::EndChild();

        // ---- The section ----
        const float footerHeight = ImGui::GetFrameHeight() + 26.0f * u;
        const float contentX = navWidth + 24.0f * u;
        const float contentWidth = size.x - contentX - 16.0f * u;
        ui::setSection(section.c_str());
        ImGui::SetCursorPos(ImVec2(contentX, 20.0f * u));
        ImGui::BeginGroup();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.35f);
        ImGui::TextUnformatted(section.c_str());
        ImGui::PopFont();
        if (section == "Video")
        {
            const video::Settings &current = video::current();
            ImGui::TextDisabled("Now %d x %d, %s, render scale %d%%, frame rate %s", current.width, current.height,
                                video::modeName(current.mode), static_cast<int>(std::lround(current.renderScale * 100.0f)),
                                video::frameRateName(current.frameRate).c_str());
        }
        else if (section == "Controls")
        {
            // The player, at the title's right.
            static const char *kPlayers[] = {"Player 1", "Player 2", "Player 3", "Player 4"};
            const float width = 360.0f * u;
            const float close = ImGui::GetFrameHeight() + 22.0f * u;
            ImGui::SetCursorScreenPos(ImVec2(origin.x + size.x - close - width, origin.y + 22.0f * u));
            int player = controlsPlayer;
            if (ui::choice("Player##player", &player, kPlayers, input::kPlayers, width))
            {
                controlsPlayer = player;
                bindingAction = -1;
            }
        }
        ImGui::EndGroup();
        const float bodyTop0 = ImGui::GetCursorPosY();
        // Close, at the top right (F2, or the gamepad's settings button, too).
        {
            const float side = ImGui::GetFrameHeight();
            ImGui::SetCursorPos(ImVec2(size.x - side - 14.0f * u, 14.0f * u));
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##close", ImVec2(side, side), ImGuiButtonFlags_EnableNav))
                openSettings(false);
            ui::reportFocus("button", "", "Close");
            ImGui::SetItemTooltip("Close (F2)");
            const bool hovered = ImGui::IsItemHovered();
            if (hovered)
                windowDraw->AddRectFilled(at, ImVec2(at.x + side, at.y + side), p.cardHover, 8.0f * u);
            const float r = side * 0.22f;
            const ImVec2 c(at.x + side * 0.5f, at.y + side * 0.5f);
            const uint32_t colour = hovered ? p.text : p.dim;
            windowDraw->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), colour, 1.6f * u);
            windowDraw->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), colour, 1.6f * u);
        }
        const float bodyTop = bodyTop0 + 8.0f * u;
        ImGui::SetCursorPos(ImVec2(contentX, bodyTop));
        ImGui::BeginChild("##body", ImVec2(contentWidth, size.y - bodyTop - footerHeight - 4.0f * u), ImGuiChildFlags_NavFlattened);
        ImGui::PushItemWidth(-FLT_MIN);
        if (focusBody)
        {
            ImGui::SetKeyboardFocusHere(); // the section's first setting
            focusBody = false;
        }
        if (section == "Video")
            drawVideoTab();
        else if (section == "Controls")
            drawControlsTab();
        else if (section == "Debug")
        {
            drawDebugTab();
            for (const ui::Tab &tab : portTabs)
                if (tab.name == "Debug" && tab.draw)
                    tab.draw();
        }
        else
            for (const ui::Tab &tab : portTabs)
                if (tab.name == section && tab.draw)
                    tab.draw();
        ImGui::PopItemWidth();
        ImGui::Dummy(ImVec2(0.0f, 8.0f * u));
        // The right stick scrolls a long section (up / down, faster the further it is pushed).
        {
            const float stick = ImGui::GetKeyData(ImGuiKey_GamepadRStickDown)->AnalogValue -
                                ImGui::GetKeyData(ImGuiKey_GamepadRStickUp)->AnalogValue;
            if (std::fabs(stick) > 0.15f && ImGui::GetScrollMaxY() > 0.0f)
                ImGui::SetScrollY(std::clamp(ImGui::GetScrollY() + stick * 900.0f * u * ImGui::GetIO().DeltaTime, 0.0f,
                                             ImGui::GetScrollMaxY()));
        }
        // Left on a setting with nothing on its left (ImGui's move left it where it was, two frames on): back to the
        // section's name in the list.
        {
            const ImGuiContext &g = *ImGui::GetCurrentContext();
            const bool here = g.NavWindow == ImGui::GetCurrentWindow();
            if (here && (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false) || ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false)))
            {
                leftFrom = g.NavId;
                leftAt = ImGui::GetFrameCount();
            }
            else if (leftAt >= 0 && ImGui::GetFrameCount() >= leftAt + 2)
            {
                focusSection = here && g.NavId == leftFrom;
                leftAt = -1;
            }
        }
        ImGui::EndChild();

        // ---- The footer: the hints, the section's buttons ----
        const ImVec2 footer(origin.x + navWidth + 1.0f, origin.y + size.y - footerHeight);
        windowDraw->AddRectFilled(footer, ImVec2(origin.x + size.x - border, origin.y + size.y - border), IM_COL32(0x13, 0x18, 0x21, 0xff),
                                  rounding - border, ImDrawFlags_RoundCornersBottomRight);
        windowDraw->AddLine(footer, ImVec2(origin.x + size.x, footer.y), p.border);
        ImGui::SetCursorScreenPos(ImVec2(footer.x + 22.0f * u, footer.y + (footerHeight - ImGui::GetTextLineHeight() - 4.0f * u) * 0.5f));
        const float buttons = footerButtonsWidth(section);
        const float limit = origin.x + size.x - 18.0f * u - buttons - 12.0f * u;
        if (SDL_HasGamepad())
        {
            hint("LB / RB", "Section", limit);
            hint("A", "Select", limit);
            hint("Guide", "Close", limit);
        }
        else
            hint("F2", "Close", limit);
        ImGui::NewLine();
        // The corner the window is resized by (its edges do too): three short lines, in ImGui's own grip's place.
        for (int i = 1; i <= 3; ++i)
        {
            const float reach = 4.0f * u * static_cast<float>(i) + 2.0f * u;
            const ImVec2 corner(origin.x + size.x - 3.0f * u, origin.y + size.y - 3.0f * u);
            windowDraw->AddLine(ImVec2(corner.x - reach, corner.y), ImVec2(corner.x, corner.y - reach), p.border, 1.5f * u);
        }
        ImGui::SetCursorScreenPos(ImVec2(footer.x, footer.y + (footerHeight - ImGui::GetFrameHeight()) * 0.5f));
        ui::setSection(section.c_str());
        if (section == "Video")
            drawVideoFooter();
        else if (section == "Controls")
            drawControlsFooter();

        ui::setSection("");
        if (askQuit)
            ImGui::OpenPopup("Quit the game?");
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.5f),
                                ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f * u, 20.0f * u));
        if (ImGui::BeginPopupModal("Quit the game?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar))
        {
            ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.2f);
            ImGui::TextUnformatted("Quit the game?");
            ImGui::PopFont();
            ImGui::TextDisabled("Progress since the last save is lost.");
            ImGui::Dummy(ImVec2(0.0f, 6.0f * u));
            if (ui::button("Keep playing"))
                ImGui::CloseCurrentPopup();
            ImGui::SetItemDefaultFocus();
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.25f, 0.22f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.30f, 0.26f, 1.0f));
            if (ImGui::Button("Quit"))
            {
                SDL_Event quit{};
                quit.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quit);
                ImGui::CloseCurrentPopup();
            }
            ui::reportFocus("button", "", "Quit");
            ImGui::PopStyleColor(2);
            ImGui::EndPopup();
        }
        ui::endFocusFrame();
        ImGui::PopStyleVar();
        ImGui::End();
    }

    namespace
    {
        // The section's buttons, right-aligned on the footer's line (the cursor at its left end).
        void footerButtons(std::initializer_list<std::pair<const char *, bool>> buttons, int &pressed)
        {
            const ImGuiStyle &style = ImGui::GetStyle();
            float width = 0.0f;
            for (const auto &[label, primary] : buttons)
                width += ImGui::CalcTextSize(label).x + style.FramePadding.x * 2.0f + style.ItemSpacing.x;
            const float right = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - 18.0f * style.FontScaleDpi;
            ImGui::SetCursorScreenPos(ImVec2(right - width + style.ItemSpacing.x, ImGui::GetCursorScreenPos().y));
            int index = 0;
            pressed = -1;
            for (const auto &[label, primary] : buttons)
            {
                if (index)
                    ImGui::SameLine();
                if (ui::button(label, primary))
                    pressed = index;
                ++index;
            }
        }

        // What an environment variable set at launch says about a setting (it wins over video.ini at the next launch).
        std::string withEnv(std::string text, const char *name)
        {
            if (const char *value = std::getenv(name); value && *value)
                text += std::string(text.empty() ? "" : " ") + "(" + name + "=" + value + " at launch)";
            return text;
        }

        // A choice among values: the names shown, the value's index (-1 when it is none of them).
        template <typename T, size_t N>
        int indexOf(const T (&values)[N], T value)
        {
            for (size_t i = 0; i < N; ++i)
                if (values[i] == value)
                    return static_cast<int>(i);
            return -1;
        }
    }

    void Panel::Impl::drawVideoTab()
    {
        video::Settings &edited = video::edited();

        ui::heading("Display");
        {
            static const char *kModes[] = {"Window", "Fullscreen", "Borderless"};
            int mode = static_cast<int>(edited.mode);
            if (ui::choiceRow("Mode", withEnv("F11 or Alt+Enter also switches.", "PS2X_WINDOW_MODE").c_str(), &mode, kModes, 3))
                edited.mode = static_cast<video::WindowMode>(mode);
        }
        {
            const std::vector<std::pair<int, int>> sizes = video::resolutions();
            const auto [monitorWidth, monitorHeight] = video::monitorSize();
            std::vector<std::pair<int, int>> list = sizes;
            if (std::find(list.begin(), list.end(), std::make_pair(edited.width, edited.height)) == list.end())
                list.insert(list.begin(), {edited.width, edited.height});
            std::vector<std::string> names;
            std::vector<const char *> pointers;
            int index = 0;
            for (size_t i = 0; i < list.size(); ++i)
            {
                const auto [width, height] = list[i];
                const int divisor = std::gcd(width, height);
                int ratioW = divisor ? width / divisor : 0, ratioH = divisor ? height / divisor : 0;
                if (ratioW == 8 && ratioH == 5)
                    ratioW = 16, ratioH = 10;
                std::string text = std::to_string(width) + " x " + std::to_string(height);
                if (ratioW != 0 && ratioW <= 21 && ratioH <= 10)
                    text += "  " + std::to_string(ratioW) + ":" + std::to_string(ratioH);
                else if (std::abs(width * 9 - height * 16) < width / 50)
                    text += "  16:9";
                names.push_back(text);
                if (width == edited.width && height == edited.height)
                    index = static_cast<int>(i);
            }
            for (const std::string &name : names)
                pointers.push_back(name.c_str());
            const bool borderless = edited.mode == video::WindowMode::Borderless;
            std::string note = borderless ? "Borderless covers the monitor (" + std::to_string(monitorWidth) + " x " +
                                                std::to_string(monitorHeight) + "); this is the window's size when it leaves."
                               : edited.mode == video::WindowMode::Fullscreen ? "The monitor is set to this resolution."
                                                                              : "The window can also be resized with the mouse.";
            ImGui::BeginDisabled(borderless);
            if (ui::choiceRow("Resolution", withEnv(note, "PS2X_WINDOW_SIZE").c_str(), &index, pointers.data(), static_cast<int>(pointers.size())))
                std::tie(edited.width, edited.height) = list[static_cast<size_t>(index)];
            ImGui::EndDisabled();
        }
        {
            // The game's rate (as it publishes: 60, or 30 for a game that waits two fields a frame), or the monitor's
            // with the frames between the game's interpolated (a set rate, from video.ini or PS2X_FRAME_RATE, offered too).
            const video::Settings &current = video::current();
            const int refresh = video::monitorRefresh();
            const double measured = render::Renderer::instance().gameFrameRate();
            const int gameRate = measured > 0.0 ? static_cast<int>(std::lround(measured)) : 0;
            std::vector<std::pair<int, std::string>> rates = {
                {0, gameRate > 0 ? "Game's (" + std::to_string(gameRate) + ")" : std::string("Game's")},
                {-1, refresh > 0 ? "Monitor's (" + std::to_string(refresh) + ")" : std::string("Monitor's")},
                {render::Renderer::kFrameRateUnlimited, "Unlimited"}};
            for (const int set : {current.frameRate, edited.frameRate})
                if (set > 0 && std::none_of(rates.begin(), rates.end(), [&](const auto &r) { return r.first == set; }))
                    rates.emplace_back(set, std::to_string(set));
            std::vector<const char *> names;
            int index = 0;
            for (size_t i = 0; i < rates.size(); ++i)
            {
                names.push_back(rates[i].second.c_str());
                if (rates[i].first == edited.frameRate)
                    index = static_cast<int>(i);
            }
            const std::string note = "Above the game's rate, the frames between its own are drawn: smoother on a fast monitor, one "
                                     "frame (" + std::to_string(gameRate > 0 ? static_cast<int>(std::lround(1000.0 / gameRate)) : 17) +
                                     " ms) more input lag. Unlimited draws as many as the PC can, without vsync. Experimental.";
            if (ui::choiceRow("Frame rate", withEnv(note, "PS2X_FRAME_RATE").c_str(), &index, names.data(), static_cast<int>(names.size())))
                edited.frameRate = rates[static_cast<size_t>(index)].first;
        }
        ui::toggleRow("Pause in the background", withEnv("The game holds while another window has the focus.", "PS2X_PAUSE_IN_BACKGROUND").c_str(),
                      &edited.pauseInBackground);

        ui::heading("Rendering");
        {
            static const float kScales[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
            static const char *kNames[] = {"50%", "75%", "100%", "150%", "200%"};
            int index = 2;
            for (int i = 0; i < IM_ARRAYSIZE(kScales); ++i)
                if (std::fabs(edited.renderScale - kScales[i]) < 0.01f)
                    index = i;
            if (ui::choiceRow("Render scale", withEnv("The 3D's resolution against the window's; 200% supersamples.", "PS2X_RENDER_SCALE").c_str(),
                              &index, kNames, IM_ARRAYSIZE(kNames)))
                edited.renderScale = kScales[index];
        }
        {
            static const int kSamples[] = {0, 2, 4, 8};
            static const char *kNames[] = {"Off", "2x", "4x", "8x"};
            int index = std::max(0, indexOf(kSamples, edited.antiAliasing));
            if (ui::choiceRow("Anti-aliasing", withEnv("Smooths the 3D's jagged edges (MSAA).", "PS2X_ANTI_ALIASING").c_str(), &index, kNames,
                              IM_ARRAYSIZE(kNames)))
                edited.antiAliasing = kSamples[index];
        }
        {
            static const int kLevels[] = {0, 1, 2, 4, 8, 16};
            static const char *kNames[] = {"Off (as the console)", "Trilinear", "Anisotropic 2x", "Anisotropic 4x", "Anisotropic 8x",
                                           "Anisotropic 16x"};
            int index = std::max(0, indexOf(kLevels, edited.textureSmoothing));
            if (ui::choiceRow("Texture smoothing", withEnv("Distant textures without the shimmer.", "PS2X_TEXTURE_SMOOTHING").c_str(), &index,
                              kNames, IM_ARRAYSIZE(kNames)))
                edited.textureSmoothing = kLevels[index];
        }
        {
            static const uint8_t kFactors[] = {1, 2, 4};
            static const char *kNames[] = {"Off", "2x", "4x"};
            // The port's texture pack has every texture in HD (ui::setUpscaleOffWithTexturePack): off and greyed out while a
            // pack is on.
            const bool locked = ui::upscaleOffWithTexturePack() && !video::texturePackFolder(edited.texturePack).empty();
            int index = locked ? 0 : std::max(0, indexOf(kFactors, edited.textureUpscale.factor));
            ImGui::BeginDisabled(locked);
            if (ui::choiceRow("Texture upscaling",
                              withEnv(locked ? "Off while the texture pack is on: it has the textures in HD."
                                             : "The game's textures redrawn larger, in the background.",
                                      "PS2X_TEXTURE_UPSCALE")
                                  .c_str(),
                              &index, kNames, IM_ARRAYSIZE(kNames)))
                edited.textureUpscale.factor = kFactors[index];
            ImGui::EndDisabled();
            static const char *kFilters[] = {"Sharp edges", "Smooth"};
            int filter = edited.textureUpscale.filter == render::UpscaleFilter::Smooth ? 1 : 0;
            ImGui::BeginDisabled(locked || !edited.textureUpscale.on());
            if (ui::choiceRow("Upscaling filter",
                              withEnv(locked || !edited.textureUpscale.on() ? "Needs texture upscaling." : "", "PS2X_TEXTURE_FILTER").c_str(),
                              &filter, kFilters, 2))
                edited.textureUpscale.filter = filter == 1 ? render::UpscaleFilter::Smooth : render::UpscaleFilter::Edge;
            ImGui::EndDisabled();
        }
        ui::toggleRow("Sharp pixels", withEnv("The HUD's and menus' pixels all one size, their edges sharp.", "PS2X_SHARP_PIXELS").c_str(),
                      &edited.sharpPixels);
        ui::toggleRow("Pixelated textures",
                      withEnv("The 3D's textures unfiltered, their pixels showing. Not upscaled while this is on.", "PS2X_PIXEL_TEXTURES").c_str(),
                      &edited.pixelTextures);
        if (video::widescreenOffered() && (video::widescreen16x10Offered() || video::widescreenUltrawideOffered()))
        {
            // Off, 16:9, (16:10), (21:9, 32:9, 48:9): the shapes the port offers
            const bool tall = video::widescreen16x10Offered(), ultra = video::widescreenUltrawideOffered();
            const char *shapes[6] = {"Off", "16:9"};
            int count = 2, tallAt = -1, ultraAt = -1;
            if (tall)
                tallAt = count, shapes[count++] = "16:10";
            if (ultra)
            {
                ultraAt = count;
                for (int u = 1; u <= 3; ++u)
                    shapes[count++] = video::ultrawideName(u);
            }
            int shape = !edited.widescreen                                             ? 0
                        : ultra && video::ultrawideName(edited.widescreenUltrawide) ? ultraAt + edited.widescreenUltrawide - 1
                        : tall && edited.widescreen16x10                              ? tallAt
                                                                                      : 1;
            if (ui::choiceRow("Widescreen",
                              withEnv("More of the scene at the sides where the game can show it, in your screen's shape.",
                                      "PS2X_WIDESCREEN")
                                  .c_str(),
                              &shape, shapes, count))
            {
                edited.widescreen = shape != 0;
                if (shape != 0)
                {
                    edited.widescreenUltrawide = ultraAt >= 0 && shape >= ultraAt ? shape - ultraAt + 1 : 0;
                    if (edited.widescreenUltrawide == 0)
                        edited.widescreen16x10 = shape == tallAt;
                }
            }
            if (video::hudShapesOffered())
            {
                // The shapes the picture has room for, by their ratios; its own: the screen's edges. None without widescreen.
                const std::vector<int> choices = video::hudShapes(edited);
                std::vector<const char *> names;
                int at = 0;
                for (const int choice : choices)
                {
                    if (choice == video::hudShape(edited))
                        at = int(names.size());
                    names.push_back(video::hudShapeName(choice));
                }
                if (!names.empty() &&
                    ui::choiceRow("HUD", "The shape the HUD keeps within, in the middle of the picture. The picture's own shape: at the screen's edges.",
                                  &at, names.data(), int(names.size())))
                    video::setHudShape(edited, choices[size_t(at)]);
            }
            else if (ultra)
            {
                static const char *kPlaces[] = {"Screen edges", "16:9"};
                int place = edited.widescreenHud16x9 ? 1 : 0;
                ImGui::BeginDisabled(!edited.widescreen || !video::ultrawideName(edited.widescreenUltrawide));
                if (ui::choiceRow("HUD (ultrawide)", "In 21:9, 32:9 and 48:9: the HUD at the screen's edges, or within a 16:9 area in the middle.",
                                  &place, kPlaces, 2))
                    edited.widescreenHud16x9 = place == 1;
                ImGui::EndDisabled();
            }
        }
        else if (video::widescreenOffered())
            ui::toggleRow("Widescreen", withEnv("16:9: more of the scene at the sides where the game can show it.", "PS2X_WIDESCREEN").c_str(),
                          &edited.widescreen);
        ui::toggleRow("VSync", withEnv("Wait for the monitor at the game's frame rate. Turning this off may reduce latency or cause tearing.", "PS2X_VSYNC").c_str(),
                      &edited.vsync);
        // The player's texture pack (docs/texture-replace.md), when there is one: on or off (texture_pack = off).
        {
            static std::string s_lastOn; // a set folder (video.ini, PS2X_TEXTURE_PACK) given back when turned on again
            const bool on = edited.texturePack != "off" && edited.texturePack != "0";
            if (on && !edited.texturePack.empty())
                s_lastOn = edited.texturePack;
            const std::string folder = video::texturePackFolder(on ? edited.texturePack : s_lastOn);
            if (!folder.empty())
            {
                bool use = on;
                if (ui::toggleRow("Texture pack", withEnv("Your replacement textures, from " + folder + ".", "PS2X_TEXTURE_PACK").c_str(), &use))
                    edited.texturePack = use ? s_lastOn : "off";
                // How much of the pack stays decoded in memory (video.ini texture_memory): auto, or a size.
                // A size set by hand in video.ini (or PS2X_TEXTURE_MEMORY) listed too, as it is.
                std::vector<int> megabytes = {0, 512, 1024, 2048, 4096, 8192};
                std::vector<std::string> names = {"Auto", "512 MB", "1 GB", "2 GB", "4 GB", "8 GB"};
                if (std::find(megabytes.begin(), megabytes.end(), edited.textureMemory) == megabytes.end())
                {
                    megabytes.push_back(edited.textureMemory);
                    names.push_back(std::to_string(edited.textureMemory) + " MB");
                }
                std::vector<const char *> labels;
                for (const std::string &name : names)
                    labels.push_back(name.c_str());
                int index = static_cast<int>(std::find(megabytes.begin(), megabytes.end(), edited.textureMemory) - megabytes.begin());
                ImGui::BeginDisabled(!use);
                if (ui::choiceRow("Texture pack memory",
                                  withEnv("The pack's textures kept ready in memory: more means fewer reads from the disk, for "
                                          "less stutter when a scene changes. Auto: 512 MB, or what the game asks for.",
                                          "PS2X_TEXTURE_MEMORY")
                                      .c_str(),
                                  &index, labels.data(), static_cast<int>(labels.size())))
                    edited.textureMemory = megabytes[static_cast<size_t>(index)];
                ImGui::EndDisabled();
            }
        }
        // The port's own options for the picture (bozo::app::ui::registerVideoOptions), after the texture pack's.
        if (const std::function<void()> portOptions = ui::videoOptions())
            portOptions();

        ui::heading("Game speed");
        {
            std::vector<int> speeds = {200, 300, 400, 0};
            std::vector<std::string> names = {"2x", "3x", "4x", "Unlimited"};
            if (std::find(speeds.begin(), speeds.end(), edited.fastForward) == speeds.end())
            {
                speeds.push_back(edited.fastForward);
                names.push_back(video::fastForwardName(edited.fastForward));
            }
            std::vector<const char *> pointers;
            for (const std::string &name : names)
                pointers.push_back(name.c_str());
            int index = static_cast<int>(std::find(speeds.begin(), speeds.end(), edited.fastForward) - speeds.begin());
            if (ui::choiceRow("Fast forward", withEnv("The game's speed while Fast forward is held (` by default).", "PS2X_FAST_FORWARD").c_str(),
                              &index, pointers.data(), static_cast<int>(pointers.size())))
                edited.fastForward = speeds[static_cast<size_t>(index)];
        }

        drawLayoutOptions();
    }

    // The settings window itself: at once, not with Apply.
    void Panel::Impl::drawLayoutOptions()
    {
        ui::heading("This window");
        ui::sliderRow("Background dimming",
                      "How dark the game gets behind this window; 0 leaves the picture as it is, to judge the settings above.",
                      &layout.dimming, 0, 100, "%d%%");
        ui::toggleRow("Automatic reset",
                      "The window's place, size and dimming go back to the default each time it is opened. Off: they stay, in the next "
                      "sessions too.",
                      &layout.automaticReset);
        ui::beginRow("Reset layout", "Drag the window by any empty part of it, resize it by its edges or corners; this puts it all back.");
        ImGui::BeginDisabled(layout.automaticReset || layout.isDefault());
        if (ui::button("Reset layout"))
        {
            layout.reset();
            placeAgain = true;
        }
        ImGui::EndDisabled();
        ui::endRow();
    }

    void Panel::Impl::drawVideoFooter()
    {
        int pressed = -1;
        footerButtons({{"Revert", false}, {"Apply", false}, {"Apply and save", true}}, pressed);
        if (pressed == 0)
        {
            video::edited() = video::current();
            notify("Video settings reverted");
        }
        else if (pressed == 1)
        {
            video::requestApply();
            notify("Video settings applied (not saved)");
        }
        else if (pressed == 2)
        {
            video::requestApply();
            notify(video::save() ? "Video settings saved to " + video::configPath() : "Could not write " + video::configPath());
        }
    }

    namespace
    {
        // The processor's name (its brand string), for a report: "" where it cannot be read.
        std::string processorName()
        {
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
            uint32_t words[12] = {};
            for (uint32_t i = 0; i < 3; ++i)
            {
                uint32_t r[4] = {};
#if defined(_MSC_VER)
                int got[4] = {};
                __cpuid(got, static_cast<int>(0x80000002u + i));
                for (int j = 0; j < 4; ++j)
                    r[j] = static_cast<uint32_t>(got[j]);
#else
                __get_cpuid(0x80000002u + i, &r[0], &r[1], &r[2], &r[3]); // (MinGW's intrin.h has its own __cpuid)
#endif
                std::memcpy(words + 4 * i, r, sizeof(r));
            }
            std::string name(reinterpret_cast<const char *>(words), sizeof(words));
            name.resize(std::strlen(name.c_str()));
            const size_t first = name.find_first_not_of(' ');
            return first == std::string::npos ? std::string() : name.substr(first);
#else
            return {};
#endif
        }

        // A measure's switch: on as the window set it, else as its environment variable (read once) set it.
        void measureRow(const char *label, const char *description, std::atomic<int> &flag, bool fromEnvironment)
        {
            bool on = debug::on(flag, fromEnvironment);
            if (ui::toggleRow(label, description, &on))
                flag.store(on ? 1 : 0, std::memory_order_relaxed);
        }
    }

    void Panel::Impl::drawDebugTab()
    {
        static const bool frameEnv = [] { const char *v = std::getenv("PS2X_FRAME_STATS"); return v && *v == '1'; }();
        static const bool latencyEnv = [] { const char *v = std::getenv("BOZO_LATENCY"); return v && *v && *v != '0'; }();
        static const std::string processor = processorName();
        ui::heading("Measures (in the log, while the game runs)");
        measureRow("Frame times", "Every 2 s: the frames' times, where they go, the slow ones (PS2X_FRAME_STATS).",
                   debug::frameStats, frameEnv);
        measureRow("Sound queue", "Every 2 s: the sound's queue, its latency, its underruns.", debug::audioStats, false);
        measureRow("Latency", "The pad's read to the frame's end, and a press to its picture on the screen (BOZO_LATENCY).",
                   debug::latency, latencyEnv);
        if (const char *watch = std::getenv("BOZO_WATCH"); watch && *watch)
            ImGui::TextDisabled("Watched (BOZO_WATCH, [watch] lines): %s", watch);
        ui::heading("Texture pack");
        {
            render::TextureReplacements &pack = render::TextureReplacements::instance();
            bool list = pack.listMissing();
            static const std::string file = (userDirectory() / "textures_without_hd.txt").string();
            if (ui::toggleRow("Textures without HD", "The textures drawn with no replacement from the pack, each listed once "
                                                     "in the user folder's textures_without_hd.txt (also written as PNG files "
                                                     "when the texture dump is on), for the pack's authors.",
                              &list))
                pack.setListMissing(list, file);
            if (list && pack.active())
                ImGui::TextDisabled("%llu this session", static_cast<unsigned long long>(pack.missing()));
            else if (list)
                ImGui::TextDisabled("No texture pack on.");
        }
        ui::heading("Sound");
        {
            // The mixer's peaks, held a second (meter.h): 0 while the game runs, a silence.
            const auto t = std::chrono::steady_clock::now();
            if (t - meterSince >= std::chrono::seconds(1))
            {
                meterOut = audio::meter::take(audio::meter::output);
                meterIn = audio::meter::take(audio::meter::input);
                meterSince = t;
            }
            const auto dbfs = [](int peak) { return peak > 0 ? 20.0 * std::log10(peak / 32767.0) : -INFINITY; };
            ImGui::TextDisabled("Mixer's level: all %.1f dBFS, streamed input %.1f dBFS (peaks over a second)",
                                dbfs(meterOut), dbfs(meterIn));
        }
        ui::heading("This computer");
        ImGui::TextDisabled("Processor: %s", processor.empty() ? "unknown" : processor.c_str());
        if (const std::function<void()> port = ui::debugOptions())
            port();
    }

    void Panel::Impl::drawControlsTab()
    {
        input::Config &config = input::config();
        std::mutex &mutex = input::configMutex();
        const float u = ImGui::GetStyle().FontScaleDpi;
        const ui::Palette &p = ui::palette();
        input::Profile &profile = config.players[controlsPlayer];

        // The player's controller, if one is plugged in (its place among them: input.ini's choice, else the player's).
        int gamepad = -1;
        PadStyle style = PadStyle::Unknown;
        {
            std::lock_guard<std::mutex> lock(mutex);
            gamepad = profile.gamepad;
            style = input::padStyle(controlsPlayer, profile.gamepad);
        }
        std::string padName;
        {
            int count = 0;
            SDL_JoystickID *ids = SDL_GetGamepads(&count);
            const int place = gamepad >= 0 ? gamepad : controlsPlayer;
            if (ids && place < count)
                if (const char *name = SDL_GetGamepadNameForID(ids[place]))
                    padName = name;
            SDL_free(ids);
        }
        if (!controlsPicked)
        {
            controlsKeyboard = padName.empty();
            controlsPicked = true;
        }

        // The device: two halves, the shown one filled.
        {
            const float width = ImGui::GetContentRegionAvail().x;
            const float height = ImGui::GetFrameHeight() + 12.0f * u;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImDrawList *draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(at, ImVec2(at.x + width, at.y + height), p.nav, 10.0f * u);
            const char *names[] = {"Controller", "Keyboard and mouse"};
            for (int i = 0; i < 2; ++i)
            {
                const ImVec2 min(at.x + 4.0f * u + i * (width * 0.5f), at.y + 4.0f * u);
                const ImVec2 max(at.x + (i + 1) * (width * 0.5f) - (i ? 4.0f * u : 2.0f * u), at.y + height - 4.0f * u);
                ImGui::SetCursorScreenPos(min);
                ImGui::PushID(i);
                if (ImGui::InvisibleButton("##device", ImVec2(max.x - min.x, max.y - min.y), ImGuiButtonFlags_EnableNav) && controlsKeyboard != (i == 1))
                {
                    controlsKeyboard = i == 1;
                    bindingAction = -1;
                }
                ImGui::PopID();
                const bool selected = controlsKeyboard == (i == 1);
                ui::reportFocus(selected ? "selected" : "choice", names[i]);
                const bool hovered = ImGui::IsItemHovered();
                if (selected || hovered)
                    draw->AddRectFilled(min, max, selected ? (hovered ? p.accentHover : p.accent) : p.cardHover, 8.0f * u);
                const ImVec2 text = ImGui::CalcTextSize(names[i]);
                draw->AddText(ImVec2((min.x + max.x - text.x) * 0.5f, (min.y + max.y - text.y) * 0.5f), selected ? IM_COL32_WHITE : p.dim, names[i]);
            }
            ImGui::SetCursorScreenPos(at);
            ImGui::Dummy(ImVec2(width, height));
        }

        if (!controlsKeyboard)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4.0f * u);
            if (padName.empty())
                ImGui::TextDisabled("No controller plugged in for player %d.", controlsPlayer + 1);
            else
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.good), "%s", padName.c_str());

            ui::heading("Controller");
            {
                static const char *kPads[] = {"Automatic", "1", "2", "3", "4"};
                int index = gamepad + 1;
                if (ui::choiceRow("Controller used", "Automatic: player n's is the nth plugged in.", &index, kPads, IM_ARRAYSIZE(kPads)))
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    profile.gamepad = std::clamp(index - 1, -1, 3);
                }
            }
            {
                ui::beginRow("Rumble", "How strongly it vibrates when the game asks.");
                const float test = ImGui::CalcTextSize("Test").x + ImGui::GetStyle().FramePadding.x * 2.0f;
                ImGui::SetNextItemWidth(ui::rowWidth() - test - ImGui::GetStyle().ItemSpacing.x);
                bool focused;
                std::string shown;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    ImGui::SliderInt("##rumble", &profile.rumble, 0, 100, profile.rumble ? "%d%%" : "Off", ImGuiSliderFlags_AlwaysClamp);
                    focused = ImGui::IsItemFocused();
                    shown = profile.rumble ? std::to_string(profile.rumble) + "%" : "Off";
                }
                ui::reportFocus("slider", shown.c_str());
                ImGui::SameLine();
                if (ui::button("Test"))
                    input::testRumble(controlsPlayer);
                ui::endRow(focused);
            }
        }
        else
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4.0f * u);
            ImGui::TextDisabled("For a mouse binding, click, roll the wheel or move the mouse outside this panel.");
        }

        // The bindings of the device shown: each action's as key caps (one clicked is removed), + waits for a new one.
        const auto group = [&](const char *title, int first, int end)
        {
            ui::heading(title);
            for (int action = first; action < end; ++action)
            {
                ImGui::PushID(action);
                ui::beginRow(input::actionLabel(action), nullptr);
                const float left = ImGui::GetCursorScreenPos().x;
                const float right = left + ui::rowWidth();
                bool focused = false;
                const auto place = [&](const std::string &text)
                {
                    // On the same line while it fits, else on the next.
                    const float width = std::max(ImGui::CalcTextSize(text.c_str()).x + 16.0f * u, 26.0f * u);
                    if (ImGui::GetCursorScreenPos().x > left && ImGui::GetCursorScreenPos().x + width > right)
                        ImGui::SetCursorScreenPos(ImVec2(left, ImGui::GetCursorScreenPos().y + ImGui::GetFrameHeight() + 2.0f * u));
                };
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    std::vector<input::Binding> &list = profile.actions[action];
                    for (size_t i = 0; i < list.size(); ++i)
                    {
                        if (isPadBinding(list[i]) == controlsKeyboard)
                            continue;
                        const std::string text = bindingText(list[i], style);
                        place(text);
                        ImGui::PushID(static_cast<int>(i));
                        const ImVec2 at = ImGui::GetCursorScreenPos();
                        const bool removed = ui::keyCap(text.c_str());
                        focused |= ImGui::IsItemFocused();
                        ImGui::SetItemTooltip("Remove");
                        ImGui::PopID();
                        if (removed)
                        {
                            list.erase(list.begin() + static_cast<long>(i));
                            break;
                        }
                        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetItemRectMax().x + 6.0f * u, at.y));
                    }
                }
                const char *add = bindingAction == action ? (controlsKeyboard ? "Press a key..." : "Press a button...") : "+";
                place(add);
                if (ui::keyCap(add, bindingAction == action))
                    bindingAction = bindingAction == action ? -1 : action; // the next input event (Panel::handleEvent)
                focused |= ImGui::IsItemFocused();
                ImGui::SetItemTooltip(bindingAction == action ? "Cancel" : "Add a binding");
                ui::endRow(focused);
                ImGui::PopID();
            }
        };
        group("Buttons", input::Up, input::LeftStickLeft);
        group("Sticks", input::LeftStickLeft, input::kFirstWindowAction);
        group("Window", input::kFirstWindowAction, input::ActionCount);

        if (!controlsKeyboard)
        {
            std::lock_guard<std::mutex> lock(mutex);
            ui::toggleRow("Hold Select + R3 for the settings", "A second opens or closes this window, for when Steam keeps the controller's middle button for itself.", &config.holdSettings);
        }
        if (controlsKeyboard)
        {
            ui::heading("Mouse");
            std::lock_guard<std::mutex> lock(mutex);
            ui::sliderRow("Sensitivity", "How far the mouse's speed pushes a stick it is bound to.", &config.mouse.sensitivity, 0.1f, 5.0f, "%.2f");
            ui::toggleRow("Invert Y", nullptr, &config.mouse.invertY);
            ui::toggleRow("Capture the cursor while playing", "Hidden and held in the window; F2 gives it back. Always while a binding uses the mouse's movement.", &config.mouse.capture);
        }
    }

    void Panel::Impl::drawControlsFooter()
    {
        int pressed = -1;
        footerButtons({{"Reset to defaults", false}, {"Save", true}}, pressed);
        if (pressed == 0)
        {
            input::resetToDefaults();
            notify("Controls reset to the defaults (not saved)");
        }
        else if (pressed == 1)
            notify(input::save() ? "Controls saved to " + input::configPath() : "Could not write " + input::configPath());
    }
}

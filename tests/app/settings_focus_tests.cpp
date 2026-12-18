// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The settings window's focus told to bozo/app/observe.h's listeners (a screen reader's): a window of rows, the D-pad
// moving through a switch, side by side choices and a choice between arrows, A changing each; the listener hears the
// focused control's label, value and part at each move and each change, once.
#include "bozo/app/observe.h"
#include "bozo/app/settings_tabs.h"

#include "imgui.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
    namespace observe = bozo::app::observe;
    namespace ui = bozo::app::ui;

    bool toggle = false, focusFirst = true;
    int choice = 0, wide = 0;
    const char *const kChoices[] = {"One", "Two", "Three"};
    const char *const kWide[] = {"The first of the long choices", "The second of the long choices",
                                 "The third of the long choices", "The fourth of the long choices"};

    struct Told
    {
        std::string section, heading, label, value, part, description;
    };
    std::vector<Told> told;

    void onFocus(const observe::Focus &focus, void *)
    {
        told.push_back({focus.section, focus.heading, focus.label, focus.value, focus.part, focus.description});
    }

    void frame(ImGuiKey key, bool down)
    {
        ImGuiIO &io = ImGui::GetIO();
        io.DeltaTime = 1.0f / 60.0f;
        if (key != ImGuiKey_None)
            io.AddKeyEvent(key, down);
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(900.0f, 600.0f));
        ImGui::Begin("Settings", nullptr, ImGuiWindowFlags_NoDecoration);
        ui::setSection("Test");
        ui::heading("Rows");
        if (focusFirst) // as the panel focuses a section's first setting
        {
            ImGui::SetKeyboardFocusHere();
            ImGui::SetNavCursorVisible(true);
            focusFirst = false;
        }
        ui::toggleRow("First", "a switch", &toggle);
        ui::choiceRow("Second", "a choice", &choice, kChoices, 3);
        ui::heading("More");
        ui::choiceRow("Third", nullptr, &wide, kWide, 4);
        ImGui::End();
        ImGui::Render();
    }

    void press(ImGuiKey key)
    {
        frame(key, true);
        frame(key, false);
        frame(ImGuiKey_None, false);
    }

    int failures = 0;

    void expect(const char *after, const char *heading, const char *label, const char *value, const char *part,
                const char *description)
    {
        if (told.empty())
        {
            std::fprintf(stderr, "settings focus: nothing told after %s\n", after);
            ++failures;
            return;
        }
        const Told &t = told.back();
        if (t.section != "Test" || t.heading != heading || t.label != label || t.value != value || t.part != part ||
            t.description != description)
        {
            std::fprintf(stderr,
                         "settings focus: after %s, told section '%s' heading '%s' label '%s' value '%s' part '%s' description "
                         "'%s'; expected heading '%s' label '%s' value '%s' part '%s' description '%s'\n",
                         after, t.section.c_str(), t.heading.c_str(), t.label.c_str(), t.value.c_str(), t.part.c_str(),
                         t.description.c_str(), heading, label, value, part, description);
            ++failures;
        }
    }

    void expectCount(const char *after, size_t count)
    {
        if (told.size() != count)
        {
            std::fprintf(stderr, "settings focus: %zu told after %s, %zu expected\n", told.size(), after, count);
            ++failures;
        }
    }
}

int main()
{
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(900.0f, 600.0f);
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    // No renderer: the font atlas's textures made on demand and never uploaded.
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad | ImGuiBackendFlags_RendererHasTextures;
    observe::addFocusListener(onFocus, nullptr);

    for (int i = 0; i < 5; ++i)
        frame(ImGuiKey_None, false);
    expect("the first setting focused", "Rows", "First", "Off", "switch", "a switch");
    expectCount("frames without a move", 1u);
    press(ImGuiKey_GamepadFaceDown);
    expect("A on the switch", "Rows", "First", "On", "switch", "a switch");
    expectCount("A on the switch", 2u);

    // Down from the switch at the row's right end: the nearest button, the last.
    press(ImGuiKey_GamepadDpadDown);
    expect("Down to the choice", "Rows", "Second", "Three", "choice", "a choice");
    press(ImGuiKey_GamepadDpadLeft);
    expect("Left on the choice", "Rows", "Second", "Two", "choice", "a choice");
    press(ImGuiKey_GamepadFaceDown);
    expect("A on the choice", "Rows", "Second", "Two", "selected", "a choice");
    press(ImGuiKey_GamepadDpadLeft);
    expect("Left to the chosen one", "Rows", "Second", "One", "choice", "a choice");
    press(ImGuiKey_GamepadDpadRight);
    expect("Right back", "Rows", "Second", "Two", "selected", "a choice");
    expectCount("the choice", 7u);

    // Too long to fit side by side: the choice between two arrows, the value between them.
    press(ImGuiKey_GamepadDpadDown);
    const std::string arrow = told.empty() ? std::string() : told.back().part;
    if (arrow != "previous" && arrow != "next")
    {
        std::fprintf(stderr, "settings focus: Down to the arrows told part '%s'\n", arrow.c_str());
        ++failures;
    }
    else
    {
        expect("Down to the arrows", "More", "Third", kWide[0], arrow.c_str(), "");
        press(ImGuiKey_GamepadFaceDown);
        expect("A on an arrow", "More", "Third", arrow == "next" ? kWide[1] : kWide[3], arrow.c_str(), "");
        expectCount("the arrows", 9u);
    }
    ImGui::DestroyContext();

    if (failures)
        return 1;
    std::puts("settings focus told along the rows");
    return 0;
}

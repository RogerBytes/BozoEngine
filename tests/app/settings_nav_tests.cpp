// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The settings window's rows (settings_tabs.h) reached with a controller: ImGui (1.92) leaves an InvisibleButton out of
// the gamepad's moves unless it asks for them, and the rows are InvisibleButtons. A window of rows, the D-pad pressed
// down: each press moves to the next row's control.
#include "bozo/app/settings_tabs.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <cstdio>
#include <set>

namespace
{
    bool toggleA = false, toggleB = true;
    int choice = 0;
    const char *const kChoices[] = {"One", "Two", "Three"};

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
        namespace ui = bozo::app::ui;
        ui::heading("Rows");
        ui::toggleRow("First", "a switch", &toggleA);
        ui::choiceRow("Second", "a choice", &choice, kChoices, 3);
        ui::toggleRow("Third", "another switch", &toggleB);
        ImGui::End();
        ImGui::Render();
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

    std::set<ImGuiID> reached;
    for (int press = 0; press < 4; ++press)
    {
        frame(ImGuiKey_GamepadDpadDown, true);
        frame(ImGuiKey_GamepadDpadDown, false);
        frame(ImGuiKey_None, false);
        if (GImGui->NavId != 0)
            reached.insert(GImGui->NavId);
    }
    ImGui::DestroyContext();
    // The first switch, the choice's first button, the second switch: three controls reached.
    if (reached.size() < 3u)
    {
        std::fprintf(stderr, "settings rows: %zu control(s) reached with the D-pad, 3 expected\n", reached.size());
        return 1;
    }
    std::puts("settings rows reached with a controller");
    return 0;
}

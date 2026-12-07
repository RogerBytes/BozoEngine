// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The PS1 target's GL picture (docs/ps1-target.md section 2): what libgpu draws into the displayed area, recorded as
// the engine renderer's draws, so the window draws it at its own resolution instead of showing the soft backend's
// 1x picture. The soft backend stays the picture memory's authority (what the game reads back, textures, the
// records): the recorder only reads it.
//
// Each displayed area (a display buffer) keeps the draws made into it since it was last shown, over what it held
// before the first of them (its backdrop, at 1x). A write that is not a primitive (an image load, a copy, a fill)
// into a buffer with draws folds them into a new backdrop: that frame shows at 1x where it was written.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "bozo/render/renderer.h"
#include "bozo/render/texture.h"

namespace bozo::ps1
{
    struct SceneDraw
    {
        render::Material material;
        std::shared_ptr<const render::Texture> texture; // null: untextured
        float clip[4] = {0, 0, 0, 0};                   // the drawing area (x0, y0, x1, y1 exclusive); 0s: none
        std::vector<render::Vertex> vertices;           // triangles (pairs with material.lines), picture memory pixels
    };

    struct SceneFrame
    {
        render::Screen screen;        // the displayed area in picture memory
        std::vector<SceneDraw> draws; // the backdrop first, then the primitives in the order drawn
    };

    struct SceneStats
    {
        uint64_t presented = 0;   // VBlanks answered with draws
        uint64_t soft = 0;        // VBlanks left to the soft picture (nothing recorded, display off, 24-bit)
        uint64_t folds = 0;       // draws folded into a backdrop (a non-primitive write, a buffer drawn while shown)
        uint64_t decodes = 0;     // texture pages decoded
        uint64_t primitives = 0;  // primitives recorded
    };

    // Recording on or off (off: no cost, nothing kept). The window turns it on for its GL picture.
    void setSceneRecording(bool on);
    bool sceneRecording();

    // The displayed area as draws, at this VBlank; false: show the soft picture.
    bool takeScene(SceneFrame &out);

    SceneStats sceneStats();
}

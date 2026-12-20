// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).

#include "bozo/app/video_settings.h"
#include "bozo/render/texture_replace.h"

#include <cstddef>

int main()
{
    namespace video = bozo::app::video;
    int mb = 123;
    // video.ini's texture_memory / PS2X_TEXTURE_MEMORY: auto or a size in MB; anything else leaves the setting alone.
    if (!video::parseTextureMemory("auto", mb) || mb != 0)
        return 1;
    if (!video::parseTextureMemory("2048", mb) || mb != 2048)
        return 2;
    for (const char *bad : {"", "-512", "2 GB", "2048MB", "100", "70000", "999999999999", "0x800"})
    {
        mb = 7;
        if (video::parseTextureMemory(bad, mb) || mb != 7)
            return 3;
    }
    if (video::textureMemoryName(0) != "auto" || video::textureMemoryName(1024) != "1024")
        return 4;

    // Applied at once: a size sets the budget, auto gives back the one there was before (a port's own, here 3 GB).
    auto &replacements = bozo::render::TextureReplacements::instance();
    const size_t ports = size_t(3) << 30;
    replacements.setBudget(ports);
    auto &settings = video::edited();
    settings.textureMemory = 0;
    video::applyAtStartup(nullptr);
    if (replacements.budget() != ports)
        return 5; // auto leaves the port's alone
    settings.textureMemory = 1024;
    video::requestApply();
    video::frameUpdate();
    if (replacements.budget() != size_t(1024) << 20 || video::current().textureMemory != 1024)
        return 6;
    settings.textureMemory = 0;
    video::requestApply();
    video::frameUpdate();
    return replacements.budget() == ports ? 0 : 7;
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).

// A port's headless program builds video::Settings (its own menu's Video page) without linking bozo_app: the header's
// defaults must link on their own. In 0.7.58 Settings::vsync's default called defaultVsync(), defined only in bozo_app,
// and a headless program failed to link. Built without BOZO_APP, linked to bozo_host alone, as such a program is.
#include "bozo/app/video_settings.h"

int main()
{
    namespace video = bozo::app::video;
    const video::Settings settings;
    return settings.vsync == video::defaultVsync() ? 0 : 1;
}

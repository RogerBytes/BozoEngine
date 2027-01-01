// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).

// presentSize: a hidden window's picture (a test run's captures) at the window's own size whatever the desktop's scale;
// a shown window's at its pixels.
#include "bozo/app/window.h"

int main()
{
    using bozo::app::presentSize;
    int w = 0, h = 0;
    // Hidden, at 125 %: 640x480, not 800x600.
    presentSize(true, 640, 480, 800, 600, w, h);
    if (w != 640 || h != 480)
        return 1;
    // Hidden, at 100 %: the same.
    presentSize(true, 640, 480, 640, 480, w, h);
    if (w != 640 || h != 480)
        return 2;
    // Shown, at 125 %: the pixels.
    presentSize(false, 640, 480, 800, 600, w, h);
    if (w != 800 || h != 600)
        return 3;
    // Never below 1 x 1 (a minimised window reads 0).
    presentSize(false, 640, 480, 0, 0, w, h);
    if (w != 1 || h != 1)
        return 4;
    presentSize(true, 0, 0, 800, 600, w, h);
    if (w != 1 || h != 1)
        return 5;
    return 0;
}

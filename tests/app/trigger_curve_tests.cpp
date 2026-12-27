// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// An analog trigger bound to a PS2 button, on a virtual gamepad of this process: its travel as the button's pressure
// past half way without a trigger curve; with one, the pressure from the curve's start to its end while the button is
// still pressed past half way only, the pad's own button at full, and the other buttons and players unchanged.
#include "bozo/app/input_bindings.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

namespace input = bozo::app::input;
namespace libs = bozo::libs;

namespace
{
    int g_failed = 0;

    void check(bool ok, const char *what)
    {
        std::printf("%s: %s\n", ok ? "ok" : "FAILED", what);
        g_failed += ok ? 0 : 1;
    }

    int pressure(const libs::PadInputState &s, uint16_t button)
    {
        const auto at = std::find(std::begin(libs::kPadPressureOrder), std::end(libs::kPadPressureOrder), button);
        return s.pressure[static_cast<size_t>(at - std::begin(libs::kPadPressureOrder))];
    }
}

int main()
{
    namespace fs = std::filesystem;
    const fs::path path = fs::temp_directory_path() / ("bozo-trigger-curve-" + std::to_string(getpid()) + ".ini");
#ifdef _WIN32
    _putenv_s("PS2X_INPUT_CONFIG", path.string().c_str());
#else
    setenv("PS2X_INPUT_CONFIG", path.string().c_str(), 1);
#endif
    {
        std::ofstream out(path);
        for (int player = 1; player <= 2; ++player)
            out << "[player" << player << "]\ncross = pad:RIGHT_FACE_DOWN, axis:RIGHT_TRIGGER+\nsquare = axis:LEFT_TRIGGER+\n"
                << "r1 =\nr2 = axis:RIGHT_TRIGGER+\n";
    }
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!SDL_Init(SDL_INIT_GAMEPAD))
    {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    SDL_Gamepad *gamepad = id ? SDL_OpenGamepad(id) : nullptr;
    if (!gamepad)
    {
        std::fprintf(stderr, "no virtual gamepad: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Joystick *joystick = SDL_GetGamepadJoystick(gamepad);
    // The trigger at `travel` (0..1): the joystick's axis runs from -32768 (released).
    const auto right = [joystick](float travel)
    { SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, static_cast<Sint16>(-32768.0f + travel * 65535.0f)); };
    const auto pad = [gamepad](int player)
    {
        SDL_UpdateGamepads();
        return input::padState(player, input::Devices{}, gamepad);
    };
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768);
    const auto near = [](int a, int b) { return std::abs(a - b) <= 1; };

    right(0.0f);
    check(pad(0).buttons == 0 && pressure(pad(0), libs::kPadCross) == 0, "released: nothing");
    right(0.4f);
    check(pad(0).buttons == 0 && pressure(pad(0), libs::kPadCross) == 0, "no curve, under half way: nothing");
    right(0.6f);
    check((pad(0).buttons & libs::kPadCross) && near(pressure(pad(0), libs::kPadCross), 153), "no curve, past it: the travel");

    input::setTriggerCurve(0, libs::kPadCross, {0.1f, 0.9f, 20, 100});
    right(0.0f);
    check(pressure(pad(0), libs::kPadCross) == 0, "curve, released: nothing");
    right(0.05f);
    check(pressure(pad(0), libs::kPadCross) == 0, "curve, before its start: nothing");
    right(0.3f);
    check(!(pad(0).buttons & libs::kPadCross) && near(pressure(pad(0), libs::kPadCross), 40),
          "curve, a quarter in: its pressure, the button not pressed");
    right(0.7f);
    check((pad(0).buttons & libs::kPadCross) && near(pressure(pad(0), libs::kPadCross), 80), "curve, past half way: both");
    check(near(pressure(pad(0), libs::kPadR2), 179), "a button without a curve on the same trigger keeps the travel");
    check(near(pressure(pad(1), libs::kPadCross), 179), "another player too");
    right(1.0f);
    check(pressure(pad(0), libs::kPadCross) == 100, "curve, the end: its high pressure");
    right(0.3f);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    check((pad(0).buttons & libs::kPadCross) && pressure(pad(0), libs::kPadCross) == 255, "the pad's own button: full");
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    input::clearTriggerCurves(0);
    check(pad(0).buttons == 0 && pressure(pad(0), libs::kPadCross) == 0, "cleared: as without one");

    SDL_CloseGamepad(gamepad);
    SDL_Quit();
    std::error_code error;
    fs::remove(path, error);
    return g_failed ? 1 : 0;
}

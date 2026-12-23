// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Select + R3 held a second is the settings window's binding (windowActions), on a virtual gamepad of this process:
// not before the second, not with one of the two, once a hold even across a loss of focus, not with input.ini's
// hold_settings off; the game gets nothing of the gamepad from there until both are up.
#include "bozo/app/input_bindings.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

namespace input = bozo::app::input;

namespace
{
    int g_failed = 0;

    void check(bool ok, const char *what)
    {
        std::printf("%s: %s\n", ok ? "ok" : "FAILED", what);
        g_failed += ok ? 0 : 1;
    }

    uint32_t gameButtons(SDL_Gamepad *gamepad)
    {
        SDL_UpdateGamepads();
        return input::padState(0, input::Devices{}, gamepad).buttons;
    }

    bool settingsHeld(SDL_Gamepad *gamepad)
    {
        SDL_UpdateGamepads();
        return (input::windowActions(0, input::Devices{}, gamepad) & (1u << (input::SettingsWindow - input::kFirstWindowAction))) != 0u;
    }
}

int main()
{
    namespace fs = std::filesystem;
    const fs::path path = fs::temp_directory_path() / ("bozo-input-hold-" + std::to_string(getpid()) + ".ini");
#ifdef _WIN32
    _putenv_s("PS2X_INPUT_CONFIG", path.string().c_str());
#else
    setenv("PS2X_INPUT_CONFIG", path.string().c_str(), 1);
#endif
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
    const auto press = [joystick](int button, bool down) { SDL_SetJoystickVirtualButton(joystick, button, down); };
    const uint32_t past = static_cast<uint32_t>(input::kHoldSettingsMs) + 50u;

    press(SDL_GAMEPAD_BUTTON_BACK, true);
    settingsHeld(gamepad);
    SDL_Delay(past);
    check(!settingsHeld(gamepad), "Select alone is not it");
    press(SDL_GAMEPAD_BUTTON_RIGHT_STICK, true);
    const uint64_t down = SDL_GetTicks();
    check(!settingsHeld(gamepad), "nothing at the press");
    SDL_Delay(static_cast<uint32_t>(input::kHoldSettingsMs) / 2u);
    const bool early = settingsHeld(gamepad);
    check(!early || SDL_GetTicks() - down >= input::kHoldSettingsMs, "nothing after half a second");
    check(early || gameButtons(gamepad) != 0u, "the game has the buttons until then");
    SDL_Delay(past / 2u + 50u);
    check(settingsHeld(gamepad) || early, "the settings window after a second");
    check(gameButtons(gamepad) == 0u, "the game has nothing of it from there");
    input::windowActionsAway(0);
    settingsHeld(gamepad);
    SDL_Delay(past);
    check(!settingsHeld(gamepad), "once a hold, away and back included");
    press(SDL_GAMEPAD_BUTTON_RIGHT_STICK, false);
    check(!settingsHeld(gamepad) && gameButtons(gamepad) == 0u, "Select still down is not the game's");
    press(SDL_GAMEPAD_BUTTON_BACK, false);
    settingsHeld(gamepad);
    press(SDL_GAMEPAD_BUTTON_BACK, true);
    settingsHeld(gamepad);
    check(gameButtons(gamepad) != 0u, "a new press is the game's again");
    press(SDL_GAMEPAD_BUTTON_RIGHT_STICK, true);
    check(!settingsHeld(gamepad), "a new hold starts over");
    SDL_Delay(past);
    input::windowActionsAway(0);
    check(!settingsHeld(gamepad), "the time away does not count");

    input::config().holdSettings = false;
    SDL_Delay(past);
    check(!settingsHeld(gamepad), "nothing with hold_settings off");
    input::save();
    std::stringstream text;
    text << std::ifstream(path).rdbuf();
    check(text.str().find("[window]\nhold_settings = false") != std::string::npos, "hold_settings written");

    SDL_CloseGamepad(gamepad);
    SDL_Quit();
    std::error_code error;
    fs::remove(path, error);
    return g_failed ? 1 : 0;
}

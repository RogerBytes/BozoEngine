// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// What drives each PS2 pad button and stick direction on the PC: keys, gamepad buttons and axes, mouse buttons, the
// wheel and mouse movement, any number per action, per player. Moved from the team's ps2_input_bindings (phase 4,
// milestone M2), raylib's key and gamepad codes replaced by SDL3's (scancodes, SDL_GamepadButton / SDL_GamepadAxis);
// the names in input.ini are unchanged, so a file the fork wrote reads the same (its numeric codes, raylib's, are
// converted), and the fork reads this one (it skips the [player3] / [player4] sections it does not know).
//
// Loaded from input.ini in the user folder (bozo/app/app.h; PS2X_INPUT_CONFIG overrides the path, no user folder: the
// current one). Without a file the defaults are the fork's: the keyboard and its gamepad for player 1, a gamepad each
// for players 2-4. The window's thread evaluates the bindings (DevicePad::update) on the devices it sampled.
#pragma once

#include "bozo/app/recomp_launcher.h"
#include "bozo/libs/pad.h"

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

struct SDL_Gamepad;
union SDL_Event;

namespace bozo::app::input
{
    constexpr int kPlayers = 4;

    // The PS2 side: the 16 buttons, then the two sticks' four directions; then the window's own (windowActions, any
    // player's binding counts): fast forward while held (FramePacer::speedPercent; ` and the touchpad click by default),
    // the settings window (F2's; the gamepad's middle button by default, and Select + R3 held a second), save and load a state (F5 / F7's; unbound),
    // pause and the paused game's frame advance (the Pause key's and F10's; unbound).
    enum Action : int
    {
        Up, Down, Left, Right, Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Start, Select,
        LeftStickLeft, LeftStickRight, LeftStickUp, LeftStickDown,
        RightStickLeft, RightStickRight, RightStickUp, RightStickDown,
        FastForward, SettingsWindow, SaveState, LoadState, Pause, FrameAdvance,
        ActionCount
    };
    constexpr int kFirstWindowAction = FastForward;

    // The PC side.
    enum class Source : uint8_t
    {
        Key,           // code: SDL_Scancode
        GamepadButton, // code: SDL_GamepadButton, or kLeftTriggerButton / kRightTriggerButton
        GamepadAxis,   // code: SDL_GamepadAxis, direction: +1 / -1
        MouseButton,   // code: SDL's mouse button (SDL_BUTTON_LEFT ...)
        MouseWheel,    // direction: +1 up / -1 down
        MouseMove,     // code: 0 x, 1 y; direction: +1 / -1 (right / down)
    };

    // The triggers as buttons (input.ini's pad:LEFT_TRIGGER_2 / RIGHT_TRIGGER_2): how far they are pulled.
    constexpr int kLeftTriggerButton = 100, kRightTriggerButton = 101;

    struct Binding
    {
        Source source = Source::Key;
        int code = 0;
        int direction = 1;
        bool operator==(const Binding &other) const
        {
            return source == other.source && code == other.code && direction == other.direction;
        }
    };

    struct Profile
    {
        std::vector<Binding> actions[ActionCount];
        int gamepad = -1; // which gamepad (0-3, in the order they were plugged in) this player reads; -1: the player's
                          // among the connected ones (player n the nth)
        int rumble = 100;         // the gamepad's vibration, in percent of what the game asks (0: none); input.ini's
                                  // rumble (a number, or on / off), the Controls tab's slider
    };

    struct MouseSettings
    {
        float sensitivity = 1.0f; // stick deflection per (pixels per frame / 10)
        bool invertY = false;
        bool capture = false;     // hide and hold the cursor while playing
    };

    struct Config
    {
        Profile players[kPlayers];
        MouseSettings mouse;
        bool holdSettings = true; // Select + R3 held a second is the settings window's binding too (input.ini's
                                  // [window] hold_settings): Steam keeps a gamepad's middle button for itself
    };
    constexpr uint64_t kHoldSettingsMs = 1000;

    // The current configuration (loaded on first use). Changes apply at once (hold configMutex() while changing it,
    // the window's thread reads it); save() writes them.
    Config &config();
    std::mutex &configMutex();
    void resetToDefaults();
    bool save();
    std::string configPath();

    // The Controls tab's rumble test: the player's gamepad shakes for half a second at the player's strength, whatever
    // the game asks (DevicePad::update reads rumbleTestUntil, SDL_GetTicks milliseconds).
    void testRumble(int player);
    uint64_t rumbleTestUntil(int player);

    // How far a stick moves before it counts (0..0.5 of its travel; 0.1 by default): below it the stick reads centred,
    // which hides a resting stick's drift. Set by the game (a setting of its own), for every player and both sticks.
    void setStickDeadZone(float fraction);
    float stickDeadZone();

    // How an analog trigger bound to a PS2 button becomes that button's pressure. Without a curve (the default), the
    // travel itself, 0..255, and only once the button counts as pressed (past half way). With one, the pressure starts
    // at `from` of the travel with the value `low` and rises to `high` at `to`: a game whose throttle is a button's
    // pressure gets the trigger's whole travel over the range it responds to. The button's own press (its bit) stays
    // at half way, and keys, digital buttons, sticks and the mouse are not changed.
    struct TriggerCurve
    {
        float from = 0.05f, to = 1.0f; // the trigger's travel, 0..1
        uint8_t low = 1, high = 255;   // the pressures there
    };
    uint8_t triggerPressure(const TriggerCurve &curve, float travel); // 0 below `from`
    // For the player's buttons in `buttons` (libs::PadButton bits); any thread, live. clearTriggerCurves: the default.
    void setTriggerCurve(int player, uint16_t buttons, const TriggerCurve &curve);
    void clearTriggerCurves(int player);

    // The devices as the window's thread sampled them for one evaluation.
    struct Devices
    {
        const bool *keys = nullptr; // SDL_GetKeyboardState
        int keyCount = 0;
        uint32_t mouseButtons = 0;  // SDL_MouseButtonFlags
        float mouseX = 0.0f, mouseY = 0.0f; // the mouse's speed as stick deflection, -1..1
        bool wheelUp = false, wheelDown = false;
    };

    // A player's pad from its bindings: the buttons (pressed past half way), the sticks (0..255, 128 the centre), the
    // pressures (how far each pressure button is pressed, 0..255). `gamepad`: the player's gamepad (null: none).
    libs::PadInputState padState(int player, const Devices &devices, SDL_Gamepad *gamepad);
    // The window's actions a player's bindings hold now (pressed past half way): bit (action - kFirstWindowAction).
    // Select + R3's settings window is held for one call; padState then leaves the gamepad out until both are up.
    uint32_t windowActions(int player, const Devices &devices, SDL_Gamepad *gamepad);
    // An update without windowActions (the window in the background): Select + R3's second starts over.
    void windowActionsAway(int player);

    // Names (input.ini, a Controls window).
    const char *actionName(int action);   // "cross", "left_stick_up", ...
    const char *actionLabel(int action);  // "Cross", "Left stick up", ...
    std::string bindingName(const Binding &binding); // "key:SPACE", "pad:RIGHT_FACE_DOWN", "mouse:LEFT", ...
    // For the player: bindingName, with a gamepad's face buttons and shoulders as that controller labels them
    // ("pad:A", "pad:Cross", or a Switch controller's "pad:B"; Unknown keeps bindingName).
    std::string bindingLabel(const Binding &binding, PadStyle style);
    // The style of the gamepad a player gets (input.ini's choice, else the player's among those plugged in), else
    // RecompLauncher's controller when it started the game (Unknown: neither).
    PadStyle padStyle(int player, int chosen);
    bool parseBinding(const std::string &text, Binding &binding);

    // A Controls window's capture: the binding an event is (a key, mouse button or gamepad button pressed, the wheel
    // turned, the mouse moved far, a gamepad axis pushed past 60%), if it is one.
    bool bindingFromEvent(const SDL_Event &event, Binding &binding);
}

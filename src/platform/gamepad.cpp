#include "gamepad.h"

#include <SDL3/SDL.h>

#include "playLog.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace {

SDL_Gamepad* s_pad = nullptr;
SDL_JoystickID s_padId = 0;
std::vector<PadButton> s_presses;
bool s_stickHeld[4] = {};  // the left stick as buttons, the frame before

constexpr float kDeadZone = 0.25f;
constexpr float kHalfWay = 0.5f;

// The first pad connected; a real one before the one on a touch screen
// (touchControls.h), which is a virtual one of SDL
void openFirstPad()
{
    int count = 0;
    SDL_JoystickID* pads = SDL_GetGamepads(&count);
    SDL_JoystickID chosen = 0;
    for (int k = 0; pads && k < count && !chosen; k++)
        if (!SDL_IsJoystickVirtual(pads[k]))
            chosen = pads[k];
    if (!chosen && pads && count > 0)
        chosen = pads[0];
    SDL_free(pads);
    if (!chosen || (s_pad && chosen == s_padId))
        return;
    if (s_pad)
        SDL_CloseGamepad(s_pad);
    s_pad = SDL_OpenGamepad(chosen);
    s_padId = s_pad ? chosen : 0;
    const char* name = SDL_GetGamepadNameForID(chosen);
    if (s_pad)
        playLogLine(std::string("pad opened: ") + (name ? name : "?"));
    else
        playLogLine(std::string("pad not opened: ") + (name ? name : "?") + ": " + SDL_GetError());
}

// Closes the pad in use (gone, or before another one)
void closePad(const char* why)
{
    if (!s_pad)
        return;
    SDL_CloseGamepad(s_pad);
    s_pad = nullptr;
    s_padId = 0;
    playLogLine(std::string("pad closed: ") + why);
}

float axis(SDL_GamepadAxis which)
{
    return s_pad ? float(SDL_GetGamepadAxis(s_pad, which)) / 32767.0f : 0.0f;
}

bool pressedButton(Uint8 button, PadButton& out)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: out = PadButton::South; return true;
    case SDL_GAMEPAD_BUTTON_EAST: out = PadButton::East; return true;
    case SDL_GAMEPAD_BUTTON_WEST: out = PadButton::West; return true;
    case SDL_GAMEPAD_BUTTON_NORTH: out = PadButton::North; return true;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: out = PadButton::LeftShoulder; return true;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: out = PadButton::RightShoulder; return true;
    case SDL_GAMEPAD_BUTTON_START: out = PadButton::Start; return true;
    case SDL_GAMEPAD_BUTTON_BACK: out = PadButton::Back; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: out = PadButton::Up; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: out = PadButton::Down; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: out = PadButton::Left; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: out = PadButton::Right; return true;
    default: return false;
    }
}

} // namespace

bool openGamepads()
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        return false;
    openFirstPad();
    return true;
}

void gamepadEvent(const SDL_Event& event)
{
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        openFirstPad();
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (s_pad && event.gdevice.which == s_padId) {
            closePad("disconnected");
            openFirstPad();
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: {
        PadButton button;
        if (s_pad && event.gbutton.which == s_padId && pressedButton(event.gbutton.button, button))
            s_presses.push_back(button);
        break;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (s_pad && event.gaxis.which == s_padId
            && (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
            // A trigger pressed past half way counts as a press
            const bool left = event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER;
            static bool held[2] = {};
            const bool now = float(event.gaxis.value) / 32767.0f > kHalfWay;
            if (now && !held[left ? 0 : 1])
                s_presses.push_back(left ? PadButton::LeftTrigger : PadButton::RightTrigger);
            held[left ? 0 : 1] = now;
        }
        break;
    default:
        break;
    }
}

void keepPadOpen()
{
    // Once a second, whatever the events said: a pad in use that is gone is
    // closed, and with none in use the first connected one is opened (a pad
    // reconnected whose events were missed is not lost until a restart)
    static Uint64 last = 0;
    const Uint64 now = SDL_GetTicks();
    if (now - last < 1000)
        return;
    last = now;
    if (s_pad && !SDL_GamepadConnected(s_pad))
        closePad("no longer connected");
    if (!s_pad)
        openFirstPad();
}

static bool s_padsIgnored = false;  // a test plays its own keys

void ignorePads(bool ignored)
{
    s_padsIgnored = ignored;
}

bool padConnected()
{
    return s_pad != nullptr && !s_padsIgnored;
}

bool padHeld(PadButton button)
{
    if (!s_pad || s_padsIgnored)
        return false;
    switch (button) {
    case PadButton::South: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_SOUTH);
    case PadButton::East: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_EAST);
    case PadButton::West: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_WEST);
    case PadButton::North: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_NORTH);
    case PadButton::LeftShoulder: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    case PadButton::RightShoulder: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    case PadButton::LeftTrigger: return axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kHalfWay;
    case PadButton::RightTrigger: return axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kHalfWay;
    case PadButton::Start: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_START);
    case PadButton::Back: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_BACK);
    case PadButton::Up: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
    case PadButton::Down: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    case PadButton::Left: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    case PadButton::Right: return SDL_GetGamepadButton(s_pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    case PadButton::LeftStickUp: return axis(SDL_GAMEPAD_AXIS_LEFTY) < -kHalfWay;
    case PadButton::LeftStickDown: return axis(SDL_GAMEPAD_AXIS_LEFTY) > kHalfWay;
    case PadButton::LeftStickLeft: return axis(SDL_GAMEPAD_AXIS_LEFTX) < -kHalfWay;
    case PadButton::LeftStickRight: return axis(SDL_GAMEPAD_AXIS_LEFTX) > kHalfWay;
    default: return false;
    }
}

std::vector<PadButton> takePadPresses()
{
    // The left stick pushed past half way, as presses of its own (menus)
    const PadButton stick[4] = { PadButton::LeftStickUp, PadButton::LeftStickDown, PadButton::LeftStickLeft,
                                 PadButton::LeftStickRight };
    for (int k = 0; k < 4; k++) {
        const bool now = padHeld(stick[k]);
        if (now && !s_stickHeld[k])
            s_presses.push_back(stick[k]);
        s_stickHeld[k] = now;
    }
    std::vector<PadButton> out;
    out.swap(s_presses);
    if (s_padsIgnored)
        out.clear();
    return out;
}

void padStick(bool left, float& x, float& y)
{
    if (s_padsIgnored) {
        x = y = 0;
        return;
    }
    x = axis(left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX);
    y = -axis(left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY);
    const float length = std::sqrt(x * x + y * y);
    if (length < kDeadZone) {
        x = y = 0;
        return;
    }
    // From the dead zone's edge on, 0 to 1
    const float scale = std::min((length - kDeadZone) / (1.0f - kDeadZone), 1.0f) / length;
    x *= scale;
    y *= scale;
}

void stopPadRumble()
{
    if (s_pad)
        SDL_RumbleGamepad(s_pad, 0, 0, 0);
}

void rumblePad(float strength, int milliseconds)
{
    if (!s_pad || milliseconds <= 0)
        return;
    const Uint16 power = Uint16(std::clamp(strength, 0.0f, 1.0f) * 65535.0f);
    SDL_RumbleGamepad(s_pad, power, power, Uint32(milliseconds));
}

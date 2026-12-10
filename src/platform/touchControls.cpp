#include "touchControls.h"

#include "window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <map>

namespace {

using Id = TouchControl::Id;

SDL_JoystickID s_virtualId = 0;     // SDL's virtual gamepad (0: none)
SDL_Joystick* s_virtual = nullptr;  // to set its buttons and sticks
TouchMode s_mode = TouchMode::Hidden;

// What each finger on the screen holds
struct Finger {
    Id control;
    bool look = false;     // the right side while playing: the right stick
    bool mouse = false;    // a click of the mouse (menus, videos, our tools menu)
    float startX, startY;  // a stick: where the finger came down (its centre)
    int directions = 0;    // the D-pad: the arms it holds
};
std::map<SDL_FingerID, Finger> s_fingers;

// The mouse a finger makes
bool s_mouseUsed = false;
float s_mouseX = 0, s_mouseY = 0;
bool s_mouseDown = false, s_tapPending = false, s_frameHeld = false;

// Sizes in density units (1/160 inch), as in Alone in the Dark: Classic Reborn
constexpr float kMargin = 16;
constexpr float kStickRadius = 50;
constexpr float kKnobRadius = 21;
constexpr float kPadCell = 36;  // each arm of the D-pad
constexpr float kButtonRadius = 26;
constexpr float kButtonSpacing = 54;  // from the centre of A B X Y to each one
constexpr float kPillWidth = 92, kPillHeight = 32;
constexpr float kHitGrow = 1.3f;  // a touch near a button still presses it

// Pixels in a density unit (a phone 392 units high if the system does not say)
float unit(int height)
{
    const float density = windowDensity();
    return density > 0.5f ? density : std::max(1.0f, float(height) / 392.0f);
}

// Whether a pad other than the one on the screen is connected
bool realPadConnected()
{
    int count = 0;
    SDL_JoystickID* pads = SDL_GetGamepads(&count);
    bool real = false;
    for (int k = 0; pads && k < count; k++)
        real = real || pads[k] != s_virtualId;
    SDL_free(pads);
    return real;
}

// The button or pill under a touch (not the sticks nor the D-pad)
const TouchControl* buttonAt(const std::vector<TouchControl>& layout, float x, float y, float u)
{
    const TouchControl* best = nullptr;
    float bestDistance = 0;
    for (const TouchControl& c : layout) {
        const float dx = std::fabs(x - c.x), dy = std::fabs(y - c.y);
        if (c.shape == TouchControl::Shape::Round) {
            const float distance = std::sqrt(dx * dx + dy * dy);
            if (distance <= c.width / 2 * kHitGrow && (!best || distance < bestDistance)) {
                best = &c;
                bestDistance = distance;
            }
        } else if (c.shape == TouchControl::Shape::Pill && dx <= c.width / 2 + 8 * u && dy <= c.height / 2 + 8 * u)
            return &c;
    }
    return best;
}

const TouchControl* controlOf(const std::vector<TouchControl>& layout, Id id)
{
    for (const TouchControl& c : layout)
        if (c.id == id)
            return &c;
    return nullptr;
}

// Whether a touch is on the D-pad (a little around it too)
bool onPad(const TouchControl& pad, float x, float y)
{
    const float half = pad.width / 2 * 1.15f;
    return std::fabs(x - pad.x) <= half && std::fabs(y - pad.y) <= half;
}

// The D-pad's arms where the finger is; the corners between them are diagonals
int padDirections(const TouchControl& pad, float x, float y)
{
    const float dx = x - pad.x, dy = y - pad.y, edge = pad.width / 6;
    return (dy < -edge ? 1 : 0) | (dy > edge ? 2 : 0) | (dx < -edge ? 4 : 0) | (dx > edge ? 8 : 0);
}

void setButton(SDL_GamepadButton button, bool down)
{
    if (s_virtual)
        SDL_SetJoystickVirtualButton(s_virtual, button, down);
}

void setAxis(SDL_GamepadAxis axis, float value)
{
    if (s_virtual)
        SDL_SetJoystickVirtualAxis(s_virtual, axis, Sint16(std::clamp(value, -1.0f, 1.0f) * 32767.0f));
}

void setDirections(int directions)
{
    setButton(SDL_GAMEPAD_BUTTON_DPAD_UP, (directions & 1) != 0);
    setButton(SDL_GAMEPAD_BUTTON_DPAD_DOWN, (directions & 2) != 0);
    setButton(SDL_GAMEPAD_BUTTON_DPAD_LEFT, (directions & 4) != 0);
    setButton(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, (directions & 8) != 0);
}

// A control held or let go, on the virtual pad
void press(const Finger& finger, bool down)
{
    if (finger.mouse)
        return;
    switch (finger.control) {
    case Id::A: setButton(SDL_GAMEPAD_BUTTON_SOUTH, down); break;
    case Id::B: setButton(SDL_GAMEPAD_BUTTON_EAST, down); break;
    case Id::X: setButton(SDL_GAMEPAD_BUTTON_WEST, down); break;
    case Id::Y: setButton(SDL_GAMEPAD_BUTTON_NORTH, down); break;
    case Id::Radio: setButton(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, down); break;
    case Id::Map: setButton(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, down); break;
    case Id::Pause: setButton(SDL_GAMEPAD_BUTTON_START, down); break;
    case Id::Tools: setButton(SDL_GAMEPAD_BUTTON_BACK, down); break;  // our tools menu (F1)
    case Id::Aim: setAxis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, down ? 1.0f : 0.0f); break;
    case Id::Pad: setDirections(down ? finger.directions : 0); break;
    case Id::Stick:
        if (!down) {
            const bool look = finger.look;
            setAxis(look ? SDL_GAMEPAD_AXIS_RIGHTX : SDL_GAMEPAD_AXIS_LEFTX, 0);
            setAxis(look ? SDL_GAMEPAD_AXIS_RIGHTY : SDL_GAMEPAD_AXIS_LEFTY, 0);
        }
        break;
    }
}

// Everything let go (the pad hides, or the mode changes)
void releaseAll()
{
    for (const auto& finger : s_fingers)
        press(finger.second, false);
    s_fingers.clear();
    s_mouseDown = false;
}

} // namespace

void openTouchControls()
{
#if defined(__ANDROID__)
    if (s_virtual)
        return;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Touch screen";
    s_virtualId = SDL_AttachVirtualJoystick(&desc);
    s_virtual = s_virtualId ? SDL_OpenJoystick(s_virtualId) : nullptr;
    // The fingers are read here; the clicks they make too (touchMouse), so
    // that a touch on a control never clicks the menu under it
    if (s_virtual)
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
#endif
}

void setTouchMode(TouchMode mode)
{
    if (mode == s_mode)
        return;
    s_mode = mode;
    releaseAll();
}

bool touchControlsShown()
{
    return s_mode != TouchMode::Hidden && s_virtual && !realPadConnected();
}

std::vector<TouchControl> touchControlsLayout(int width, int height)
{
    const float u = unit(height);
    const float w = float(width), h = float(height), margin = kMargin * u;
    std::vector<TouchControl> layout;
    const auto add = [&](Id id, TouchControl::Shape shape, float x, float y, float cw, float ch) {
        TouchControl c;
        c.id = id;
        c.shape = shape;
        c.x = c.knobX = x;
        c.y = c.knobY = y;
        c.width = cw;
        c.height = ch;
        layout.push_back(c);
    };
    // The black bars at the sides of the 4:3 picture: each side in the
    // middle of its bar when it fits there, otherwise against the edge
    const float bar = std::max(0.0f, (w - h * 4 / 3) / 2);
    const float pad = kPadCell * 1.5f * u, stick = kStickRadius * u;
    const float leftWidest = std::max(pad, stick);
    const float leftX = bar >= 2 * leftWidest + 2 * margin ? bar / 2 : margin + leftWidest;
    const float diamond = (kButtonSpacing + kButtonRadius) * u;
    const float rightX = bar >= 2 * diamond + margin ? w - bar / 2 : w - margin - diamond;
    const float pillW = kPillWidth * u, pillH = kPillHeight * u;

    // Left: the D-pad at the bottom (tank controls), the stick above it
    const float padY = h - margin - pad;
    add(Id::Pad, TouchControl::Shape::Pad, leftX, padY, 2 * pad, 2 * pad);
    add(Id::Stick, TouchControl::Shape::Stick, leftX, padY - pad - margin - stick, 2 * stick, 2 * stick);
    // Right: A B X Y as on a pad, aim above them
    const float cy = h - margin - diamond, s = kButtonSpacing * u, d = 2 * kButtonRadius * u;
    add(Id::A, TouchControl::Shape::Round, rightX, cy + s, d, d);
    add(Id::B, TouchControl::Shape::Round, rightX + s, cy, d, d);
    add(Id::X, TouchControl::Shape::Round, rightX - s, cy, d, d);
    add(Id::Y, TouchControl::Shape::Round, rightX, cy - s, d, d);
    add(Id::Aim, TouchControl::Shape::Pill, rightX, cy - diamond - margin - pillH / 2, pillW, pillH);
    // Along the top: our tools (F1) and the map on the left; the pause and
    // the radio on the right
    const float leftPillX = std::max(leftX, margin + pillW / 2), rightPillX = std::min(rightX, w - margin - pillW / 2);
    const float row1 = margin + pillH / 2, row2 = row1 + pillH + margin * 0.75f;
    add(Id::Tools, TouchControl::Shape::Pill, leftPillX, row1, pillW, pillH);
    add(Id::Map, TouchControl::Shape::Pill, leftPillX, row2, pillW, pillH);
    add(Id::Pause, TouchControl::Shape::Pill, rightPillX, row1, pillW, pillH);
    add(Id::Radio, TouchControl::Shape::Pill, rightPillX, row2, pillW, pillH);

    // What the fingers hold now
    for (const auto& entry : s_fingers) {
        const Finger& finger = entry.second;
        if (finger.mouse || finger.look)
            continue;
        for (TouchControl& c : layout) {
            if (c.id != finger.control)
                continue;
            c.held = true;
            if (c.id == Id::Pad)
                c.directions = finger.directions;
            if (c.id == Id::Stick && s_virtual) {
                // The stick follows the finger: its centre where it came down
                c.x = finger.startX;
                c.y = finger.startY;
                const float x = float(SDL_GetJoystickAxis(s_virtual, SDL_GAMEPAD_AXIS_LEFTX)) / 32767.0f;
                const float y = float(SDL_GetJoystickAxis(s_virtual, SDL_GAMEPAD_AXIS_LEFTY)) / 32767.0f;
                c.knobX = c.x + x * stick;
                c.knobY = c.y + y * stick;
            }
        }
    }
    return layout;
}

void touchControlsEvent(const SDL_Event& event)
{
    if (!s_virtual
        || (event.type != SDL_EVENT_FINGER_DOWN && event.type != SDL_EVENT_FINGER_MOTION
            && event.type != SDL_EVENT_FINGER_UP && event.type != SDL_EVENT_FINGER_CANCELED))
        return;
    int width = 0, height = 0;
    windowPixelSize(width, height);
    const float u = unit(height);
    const float x = event.tfinger.x * float(width), y = event.tfinger.y * float(height);
    const SDL_FingerID id = event.tfinger.fingerID;
    if (event.type == SDL_EVENT_FINGER_DOWN) {
        Finger finger{ Id::Stick, false, false, x, y, 0 };
        const std::vector<TouchControl> layout = touchControlsLayout(width, height);
        const TouchControl* pad = controlOf(layout, Id::Pad);
        if (!touchControlsShown())
            finger.mouse = true;
        else if (const TouchControl* button = buttonAt(layout, x, y, u))
            finger.control = button->id;
        else if (pad && onPad(*pad, x, y)) {
            finger.control = Id::Pad;
            finger.directions = padDirections(*pad, x, y);
        } else if (s_mode == TouchMode::Play)
            finger.look = x >= float(width) / 2;  // the left side moves, the right side looks
        else
            finger.mouse = true;
        if (finger.mouse) {
            s_mouseUsed = true;
            s_mouseX = x;
            s_mouseY = y;
            s_mouseDown = s_tapPending = true;
        } else {
            // One finger for each control
            for (const auto& other : s_fingers)
                if (!other.second.mouse && other.second.control == finger.control && other.second.look == finger.look)
                    return;
        }
        s_fingers[id] = finger;
        press(finger, true);
        return;
    }
    const auto it = s_fingers.find(id);
    if (it == s_fingers.end())
        return;
    Finger& finger = it->second;
    if (event.type == SDL_EVENT_FINGER_MOTION) {
        if (finger.mouse) {
            s_mouseX = x;
            s_mouseY = y;
        } else if (finger.control == Id::Pad) {
            const std::vector<TouchControl> layout = touchControlsLayout(width, height);
            if (const TouchControl* pad = controlOf(layout, Id::Pad)) {
                finger.directions = padDirections(*pad, x, y);
                setDirections(finger.directions);
            }
        } else if (finger.control == Id::Stick) {
            const float radius = kStickRadius * u;
            setAxis(finger.look ? SDL_GAMEPAD_AXIS_RIGHTX : SDL_GAMEPAD_AXIS_LEFTX, (x - finger.startX) / radius);
            setAxis(finger.look ? SDL_GAMEPAD_AXIS_RIGHTY : SDL_GAMEPAD_AXIS_LEFTY, (y - finger.startY) / radius);
        }
        return;
    }
    if (finger.mouse)
        s_mouseDown = false;
    press(finger, false);
    s_fingers.erase(it);
}

void touchControlsEventsDone()
{
    s_frameHeld = s_mouseDown || s_tapPending;
    s_tapPending = false;
}

bool touchMouse(float& x, float& y, bool& held)
{
    if (!s_mouseUsed)
        return false;
    x = s_mouseX;
    y = s_mouseY;
    held = s_frameHeld;
    return true;
}

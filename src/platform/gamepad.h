#pragma once

// The pad (SDL3's gamepads: Xbox, PlayStation, Switch... with SDL's own
// names for their buttons). The first one connected is used; it may be
// connected and disconnected while the program runs.

#include <vector>

union SDL_Event;

enum class PadButton {
    South,          // A (Xbox), cross (PlayStation)
    East,           // B, circle
    West,           // X, square
    North,          // Y, triangle
    LeftShoulder,
    RightShoulder,
    LeftTrigger,    // pressed past half way
    RightTrigger,
    Start,
    Back,
    Up,             // the directional pad
    Down,
    Left,
    Right,
    LeftStickUp,    // the left stick pushed past half way, as buttons (menus)
    LeftStickDown,
    LeftStickLeft,
    LeftStickRight,
    Count
};

// Opens the subsystem of the pads (after openWindow). False if it cannot
bool openGamepads();

// An event of the window's loop: pads connected or gone, buttons pressed
// (window.cpp passes them all)
void gamepadEvent(const SDL_Event& event);
// Once a second (each frame's call is cheap): closes the pad in use if it is
// gone and opens the first one connected if none is in use, whatever the
// events said
void keepPadOpen();

// Whether a pad is connected
bool padConnected();

// Leaves the pads out (a test that plays its own keys: the player's pad
// does not get in the way); nothing is held nor pressed meanwhile
void ignorePads(bool ignored);

// Whether a button is held now
bool padHeld(PadButton button);

// The buttons pressed since the last call (not repeats)
std::vector<PadButton> takePadPresses();

// Where a stick is pushed: x to the right, y up, -1..1 each, nothing inside
// its dead zone (and the length up to 1 past it)
void padStick(bool left, float& x, float& y);

// The pad shakes with a strength (0..1) for some milliseconds (both motors)
void rumblePad(float strength, int milliseconds);

// The pad stops shaking at once
void stopPadRumble();

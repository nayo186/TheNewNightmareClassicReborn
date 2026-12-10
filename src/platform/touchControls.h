#pragma once

// A pad on the screen for touch screens (Android phones and tablets), as in
// Alone in the Dark: Classic Reborn: a stick and a D-pad on the left, A B X Y
// on the right, and pills for the rest, drawn over the game
// (app/toolsMenu.h, drawTouchControls) and played as one of SDL's virtual
// gamepads, which gamepad.cpp reads like a real one. Sized in the screen's
// density units and placed in the black bars at the sides of the picture
// when they fit. Shown from the start, also in the videos and the menus (a
// touch away from them there is a click of the mouse); a pad connected to
// the phone comes first: the one on the screen then hides.

#include <vector>

union SDL_Event;

// A control as it is drawn, in the window's pixels. Which one it is: the
// app gives each its label (in the player's language)
struct TouchControl {
    enum class Id { Stick, Pad, A, B, X, Y, Aim, Radio, Map, Pause, Tools };
    enum class Shape { Stick, Pad, Round, Pill };
    Id id = Id::A;
    Shape shape = Shape::Round;
    float x = 0, y = 0;           // its centre
    float width = 0, height = 0;  // a round one or a stick: its diameter; the D-pad: its whole cross
    bool held = false;
    float knobX = 0, knobY = 0;  // a stick: where its knob is (its centre at rest)
    int directions = 0;          // the D-pad: the arms held (1 up, 2 down, 4 left, 8 right)
};

// What the pad on the screen does now
enum class TouchMode {
    Hidden,  // not shown (our tools menu, F1): every touch is a click of the mouse
    Menu,    // the videos and the menus: shown; a touch away from it is a click
    Play,    // the game: shown; the left side moves the stick, the right one looks
};

// Starts the virtual pad if the device has a touch screen (after
// openGamepads); nothing on other computers
void openTouchControls();

// An event of the window's loop (window.cpp passes them all)
void touchControlsEvent(const SDL_Event& event);

// After a frame's events (window.cpp): a tap that came and went in it still
// counts as the mouse's button held in that frame
void touchControlsEventsDone();

// What the pad does now (once a frame)
void setTouchMode(TouchMode mode);

// Whether it is shown now: on a touch screen, not hidden and no real pad
bool touchControlsShown();

// The controls to draw for a window of that size
std::vector<TouchControl> touchControlsLayout(int width, int height);

// The mouse a finger makes (where it touched, in pixels, and whether it is
// held this frame); false when no finger has been the mouse
bool touchMouse(float& x, float& y, bool& held);

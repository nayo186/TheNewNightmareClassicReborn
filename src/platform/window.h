#pragma once

// The program's window (SDL3) and the keys it receives. The keys of the game
// itself are given by their DirectInput codes (the PC keyboard's scan codes,
// as the game's keys.bin keeps them); the viewer's own ones as KeyPress.

#include <cstdint>
#include <string>
#include <vector>

// The keys of the program, not the game's: in players' builds only Confirm,
// QuickSave, QuickLoad, Tools and Quit come (the others are tools for development,
// CMake option NEWNIGHTMARE_DEV_TOOLS)
enum class KeyPress {
    PreviousCamera, // Page Up
    NextCamera,     // Page Down
    PreviousLevel,  // Home
    NextLevel,      // End
    PlaceCharacter, // middle mouse button (the left and right ones are the game's)
    Confirm,        // Enter
    NextLight,      // F3: the background with the flashlight, all lit, all dark
    NextCharacter,  // C: the character shown (Carnby, Aline, none)
    NextAnimation,  // N
    PreviousAnimation, // B
    NextLeftHand,   // H
    NextRightHand,  // G
    NextAction,     // K
    ToggleForeground, // F4: highlight the foreground
    NextSound,        // P: play the next sound of the level's bank
    ToggleActors,     // J: every actor of the level appears (again: they go away)
    QuickSave,        // F5: save the game (as the game's quick save)
    QuickLoad,        // F8: load it
    Tools,            // F1: our tools menu (export the backgrounds...)
    NextRenderer,   // F2
    ToggleFullscreen, // F11 or Alt+Enter: fullscreen or a window
    Quit,           // Esc
};

// Opens the window, with that size in pixels (not resizable by its edges:
// the options give its size), hidden until showWindow. False if SDL fails
// (the reason is in lastWindowError)
bool openWindow(const std::string& title, int width, int height);

// Shows the window opened hidden (once its first frame is drawn)
void showWindow();

// Closes the window and SDL
void closeWindow();

// Reads the pending events: the viewer's keys pressed go to keys, and the
// DirectInput codes of all the keys pressed (not repeats) to codes. False
// once the window has been closed
bool pollWindowEvents(std::vector<KeyPress>& keys, std::vector<int>& codes);

// A test that plays its own keys (development builds; before openWindow):
// the player's keyboard, mouse and pad are left out and the window takes no
// focus, so the player can go on using the computer meanwhile; errors go to
// the play log instead of a message box
void setTestInput(bool on);

// A key of the test pressed down or let go (DirectInput code), seen at the
// next pollWindowEvents as one of the player's
void pressTestKey(int directInputCode, bool down);

// The DirectInput code of a key by its name ("W", "Escape", "Right", "F3",
// "Left_Shift": SDL's names, _ for a space); -1 if unknown
int directInputCodeOfName(const std::string& name);

// The code keyHeld knows as the mouse's right button (above the keyboard's)
constexpr int kMouseRightCode = 0x101;

// Whether the key with that DirectInput code is held now (false for a code
// the window does not know)
bool keyHeld(int directInputCode);

// Size of the inside of the window, in pixels
void windowPixelSize(int& width, int& height);

// Milliseconds since the program started
uint64_t milliseconds();

// Pixels in one of the screen's density units (a phone's 1/160 inch; 1 on
// most computers)
float windowDensity();

// Where the mouse is on the whole desktop (pixels): known even before the
// window has had any event of the mouse
void mouseDesktopPosition(float& x, float& y);

// Whether the left (or right) mouse button is held now
bool mouseButtonHeld(bool right);

// Where the mouse is over the window, in pixels from the top left corner
// (in a test, --test-steps, far outside it: the user's mouse is ignored)
void mousePixelPosition(float& x, float& y);

// Changes the title of the window
void setWindowTitle(const std::string& title);

// The window as the renderer needs it: on Windows its HWND (no display); on
// Linux the X11 display and window number, or the Wayland display and
// surface (wayland true)
struct NativeWindow {
    void* display = nullptr;
    void* window = nullptr;
    bool wayland = false;
};
NativeWindow nativeWindow();

// Last error of SDL
std::string lastWindowError();

// Shows an error in a message box over the window (in a test, setTestInput,
// only in the play log: no window that would stop the player)
void showErrorMessage(const std::string& title, const std::string& message);

// The window on the whole screen (the desktop's size, without borders) or
// back to a window
void setFullscreen(bool on);

// Whether the window is on the whole screen
bool isFullscreen();

// Gives the window (not fullscreen) that size inside, centred on its screen
void resizeWindow(int width, int height);

// The part of the screen the window is on that a window can use (without
// the task bar), in window units; false if unknown
bool usableScreenSize(int& width, int& height);

// The size of the screen the window is on, in pixels (its desktop mode);
// false if unknown
bool screenPixelSize(int& width, int& height);

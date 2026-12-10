#pragma once

// Our tools menu (F1, in every build; not the game's): drawn with Dear ImGui
// in the launcher's look (its Inter font and colours) over the whole window,
// on the renderer's layer of our menus: HD backgrounds and textures, film
// grain, fine flashlight, anisotropic filtering, lip sync, and exporting the
// game's backgrounds, masks (customBackgrounds.h) and model textures
// (customTextures.h). The pad of touch screens is drawn on the same layer.

#include <string>
#include <vector>

#include "touchControls.h"

// What the menu shows this frame
struct ToolsMenuView {
    std::string title, subtitle;          // UTF-8, as all of these
    std::string section, help;            // a heading and its explanation
    std::vector<std::string> buttons;     // the first is the main one
    int chosen = 0;                       // by the keys
    bool progressShown = false;
    float progress = 0;                   // 0..1
    std::string progressText;
    bool progressDone = false;
    std::vector<std::string> notes;       // small lines (the folders)
    std::string keys;                     // the keys, at the bottom
};

// What the player did with the mouse this frame
struct ToolsMenuMouse {
    float x = -1, y = -1;   // over the window, pixels
    bool clicked = false;   // the left button let go this frame
};

// Draws the menu at that window size; the button under the mouse (-1:
// none) and the one clicked (-1: none)
void drawToolsMenu(const ToolsMenuView& view, int windowWidth, int windowHeight, const ToolsMenuMouse& mouse,
                   int& hovered, int& clicked);

// Nothing of the menu on the screen
void hideToolsMenu();

// The pad on a touch screen (touchControls.h) over the game, on the same
// layer, with each control's label (UTF-8; in the order of controls)
void drawTouchControls(const std::vector<TouchControl>& controls, const std::vector<std::string>& labels,
                       int windowWidth, int windowHeight);

// A Latin-1 text (the game's and our texts) in UTF-8
std::string latin1ToUtf8(const std::string& text);

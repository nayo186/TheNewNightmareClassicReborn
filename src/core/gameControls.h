#pragma once

// The player's controls: two keys for each action of the game. Our own keys
// by default (W A S D, the usual of PC games), or, if asked for, the game's
// own ones of keys.bin in the game's folder, written by its menu "configure
// controls" (docs/FORMATOS.md): 12 entries of 8 bytes, the DirectInput code of
// a key (u32) and 4 more bytes (0), in the order of the menu.

#include <array>
#include <string>
#include <vector>

#include "window.h"

// The actions of the game's menu, in its order
enum GameAction {
    kActionUp,         // walk
    kActionDown,       // walk back; twice quickly: turn round
    kActionLeft,       // turn
    kActionRight,
    kActionUse,        // use / shoot: also answers questions and messages
    kActionFlashlight, // on and off
    kActionRun,
    kActionInventory,
    kActionMap,
    kActionRadio,
    kActionFreeLook,
    kActionAim,
    kGameActions
};

// No key (a key's code is its DirectInput code; the mouse's right button is
// the window's kMouseRightCode)
constexpr int kNoKey = -1;

// The keys of each action: a first one and another (kNoKey: none)
using GameControls = std::array<std::array<int, 2>, kGameActions>;

// Our keys: W A S D or the arrows, E or Space use, Left Shift runs, the right
// mouse button or Left Ctrl aims, F flashlight, Tab or I inventory, M map,
// R radio, Q free look
GameControls defaultGameControls();

// The game's own keys: arrows, Space, S, A, I, M, R, Left Shift, Left Ctrl
GameControls originalGameControls();

// The game's keys.bin of the data folder (one key for each action); the
// game's own keys if it is missing or not as expected (then false)
bool loadOriginalControls(const std::string& dataFolder, GameControls& out);

// Whether the key with that code is one of the action's
bool isControl(const GameControls& controls, GameAction action, int code);

// The texts of the pause's Controller Setup (FUN_00459620, list 9), from the
// player's own alone4.exe (each language has its own): its title, the names
// of the 12 actions in their order and "Restore Defaults"; found just before
// the game's "%s,%s". Empty if it cannot be read
std::vector<std::string> readControlNames(const std::string& dataFolder);

// The name of a key, as the game's menu shows it ("Spacebar", "Left Shift",
// "Up"...); "Right Mouse" for the mouse's right button, "" for no key
std::string keyName(int code);

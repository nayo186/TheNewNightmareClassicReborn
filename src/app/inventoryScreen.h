#pragma once

// The game's inventory screen (FUN_004438e5 and the ones after it), with
// the pictures, texts and tables of its file, INT\invent1 (Aline) or
// invent2 (Carnby): a menu of Weapons, Objects, Notebook and Documents at
// the right, the items of the chosen one at the top left with their
// pictures, the hero's portrait and life, and the actions of an item
// (docs/ALONE4_EXE.md, "inventario"). What the actions do is the viewer's
// (app/main.cpp); this keeps where the screen is and draws it.

#include <cstdint>
#include <string>
#include <vector>

#include "inventoryTables.h"
#include "menuFile.h"
#include "renderer.h"

// The steps of the screen: its menu, choosing an item of a part, choosing
// what to do with it, looking at it close (FUN_00444ce5's screens) and
// saving with the charm (FUN_0044202b)
enum class InventoryStep { Menu, Items, Actions, Examine, Save };

// Saving with the charm (the item 0x7E used, FUN_004470b1 -> FUN_0044202b:
// a page of the inventory; what it does is the game's saving box,
// FUN_0049eff7): the title "Save game" at the right in red, the rows (the
// games saved, then "-- FREE --" ones; or No and Yes) at the top left and two
// lines of message at the bottom
struct InventorySavePage {
    enum class Stage { Slots, Overwrite, Saved } stage = Stage::Slots;
    std::string title;
    std::vector<std::string> rows;
    int chosen = 0;
    std::string lines[2];
    std::vector<int> slots;  // the save slot of each row of the slots
    int saved = 0;           // how many of the rows are games saved
    int slot = -1;           // asked to overwrite
};

// The parts of its menu, in order (0x100, 0x101, 0x102, 0x104)
enum InventoryPart { kPartWeapons, kPartObjects, kPartNotebook, kPartDocuments, kInventoryParts };

// What can be done with an item (texts 7..12 and 19 of the file)
enum InventoryAction { kDoEquip, kDoExamine, kDoReload, kDoUse, kDoCombine, kDoSplit, kDoConsult };

// An item shown: its number, how many, and what is written by it ("5", the
// bullets in a weapon "0"...)
struct InventoryEntry {
    int item = 0;
    int count = 0;
    std::string label;
};

struct InventoryScreen {
    bool loaded = false;
    int hero = -1;  // whose file is loaded (0 Carnby, 1 Aline)
    MenuFile file;
    InventoryTables tables;
    // The pictures used, side by side in one image for the renderer's layer,
    // and the backdrop (a picture of 640 x 480 under the models: its
    // shades, its grid and the frame of the items)
    std::vector<uint32_t> atlas;
    int atlasWidth = 0, atlasHeight = 0;
    struct Placed {
        std::string name;
        int x = 0, y = 0, width = 0, height = 0;
    };
    std::vector<Placed> placed;
    MenuFont textFont;  // the game's font of texts (BMP_C7_ING of menu\ingame2)
    std::vector<uint32_t> backdrop;

    // Where it is
    InventoryStep step = InventoryStep::Menu;
    int part = kPartWeapons;
    std::vector<InventoryEntry> entries;  // of the part
    int entry = 0;                        // chosen
    int firstRow = 0;  // ours: the first row of items shown (the list scrolls past 4 rows)
    std::vector<int> actions;             // of the chosen item
    int action = 0;
    bool combining = false;  // choosing the second item of Combine
    int combineFirst = -1;
    int life = 100;
    std::string description;  // of the item looked at
    std::string message;      // "This object cannot be used here." for a while
    float messageMilliseconds = 0;
    InventorySavePage save;

    // What moves: each menu row's slide to the left (8 chosen, a pixel of
    // 2 less a frame after, FUN_00442974), the light of the chosen label,
    // the life's beat (FUN_004481c0) and a clock of 30 frames a second
    int slides[8] = {};
    int labelLight = 0xFF, labelStep = -8;
    int beat = 0;
    float clock = 0;
    // Where the life's frame (BMP_LIFEBAR at 440, 32) has something in each
    // column of the life's lines (its top and bottom rows; ours: the lines
    // stay inside its rounded corners)
    float lifeTop[0x9D] = {}, lifeBottom[0x9D] = {};
};

// Reads the hero's inventory file (0 Carnby: invent2, 1 Aline: invent1) and
// the game's font of texts (menu\ingame2). False if missing
bool loadInventoryScreen(const std::string& dataFolder, int hero, const MenuFile& textFont, InventoryScreen& out);

// The name of an item (the file's texts, from 215) and of an action
std::string inventoryItemName(const InventoryScreen& screen, int item);
std::string inventoryActionName(const InventoryScreen& screen, int action);

// The actions of an item of a part (FUN_004430db, FUN_00445eaa,
// FUN_00445776): weapons Equip, Examine, Reload (ammunition only Examine);
// objects Use, Examine, Combine, Split; documents Consult, Examine
std::vector<int> inventoryActions(const InventoryScreen& screen, int part, int item);

// Frames of 60 a second (the beat measured in the game: 2 columns a frame,
// a heart every 2.6 s): the slides, the light, the beat. Returns true when
// the beat starts again (the game plays its heart: slot 6 of the bank)
bool stepInventoryScreen(InventoryScreen& screen, float milliseconds);

// What the layer shows (over the backdrop and the models)
std::vector<OverlayRect> inventoryRects(const InventoryScreen& screen);

// Where the models go on the screen (pixels of 640 x 480): the weapon held,
// under the portrait (FUN_00418f98(0x208, 0x9C)), and an item looked at
// (FUN_004461b7: 0xDC, 0x8C)
constexpr float kHeldWeaponX = 520, kHeldWeaponY = 156;
constexpr float kExaminedX = 220, kExaminedY = 140;

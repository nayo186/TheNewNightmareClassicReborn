#pragma once

// The game's map (FUN_00485418 opens it, FUN_00485ecd each frame,
// FUN_0048397f draws a plan): the game waits under it; the plans of the
// level the hero is in (INT\MAP1 for Aline, INT\MAP2 for Carnby, and their
// MAPA\ or MAPC\ files), the levels visited drawn, the one the hero is in
// blinking, the hero's arrow on the plans to scale, the plan's name at the
// bottom and "1 / 4" at the top. The arrows move the plan, run and
// inventory bring it nearer or farther, use takes it back, aim and free
// look go to the next or previous plan, map or radio close it.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "gameMap.h"
#include "menuFile.h"
#include "renderer.h"

struct MapScreen {
    bool loaded = false;
    int hero = -1;  // whose file is loaded (0 Carnby, 1 Aline)
    MenuFile file;  // INT\MAP1 or INT\MAP2
    MapTables tables;
    MenuFont textFont;  // the game's font of texts (BMP_C7_ING of menu\ingame2)
    std::vector<uint32_t> atlas;  // the frame's pictures and the font
    int atlasWidth = 0, atlasHeight = 0;
    struct Placed {
        std::string name;
        int x = 0, y = 0, width = 0, height = 0;
    };
    std::vector<Placed> placed;

    // The map opened
    bool open = false;
    int level = 0;
    std::vector<int> plans;     // of the level (DAT_0050a512)
    int index = 0, start = 0;   // the plan shown and the first one (DAT_0050a50a, DAT_0050a510)
    int planNumber = 0;         // DAT_0050a502
    bool toScale = false;       // the hero on its first plan (DAT_0050a4fc)
    bool underground = false;   // its own colours (FUN_00485096)
    MapPlan plan;
    std::string name;           // of the plan (its text)
    float nameX = 640;          // sliding in from the right (DAT_0050a50e)

    // The view (the map object, FUN_00482b70): where the plan's centre is
    // (+0, +4), how near (+8: 256 is 2 pixels a unit), the nearest and
    // farthest (+0x2C, +0x30), what can be shown (+0x1C..+0x28) and the
    // level's place (+0x34..+0x40)
    int offsetX = 0, offsetY = 0, zoom = 0x10, zoomMost = 0x3C, zoomLeast = 0x10;
    int left = 0, right = 0, bottom = 0, top = 0;
    int levelLeft = 0, levelBottom = 0, levelRight = 0, levelTop = 0;
    int heroX = 0, heroY = 0, heroDirX = 0, heroDirY = 0;  // +0xC..+0x18
    int focus = 0;  // the hero's frame closing in after use (+0x64)

    float blink = 0x40;               // DAT_0050a508: down by 1 every 16 ms
    float wave = 0;                   // DAT_0050a4d4
    float pulse = 200, pulseStep = 16;  // DAT_0050a4d0, DAT_004c86b0
    float fade = 0;                   // the page's (0..255)
    bool closing = false;
    float frameTime = 0;              // of this frame, milliseconds
};

// Loads INT\MAP1 (Aline, hero 1) or INT\MAP2 (Carnby) and the font of texts
bool loadMapScreen(const std::string& dataFolder, int hero, const MenuFile& textFont, MapScreen& out);

// Opens the map on a level and camera, the hero at x, y (world) facing
// heading (radians, forward = (-sin, cos)); variables: the scripts' game
// variables (the bits of the plans that change with the story). False if
// the level has no plan
bool openMapScreen(MapScreen& s, const std::string& dataFolder, int level, int camera, float heroX, float heroY,
                   float heading, const std::vector<uint8_t>& variables);

// What the player does this frame
struct MapInput {
    bool left = false, right = false, up = false, down = false;  // held: the plan moves
    bool nearer = false, farther = false;                        // held: run, inventory
    bool next = false, previous = false;                         // pressed: aim, free look
    bool reset = false;                                          // pressed: use
    bool close = false;                                          // pressed: map, radio
};

// What a frame of the map asks for
struct MapEvents {
    std::vector<int> sounds;  // slots of the map's bank (int\map1. or int\map2.)
    bool moving = false;      // the plan moving (slot 6, going round, while it moves)
    bool closed = false;      // faded out: back to the game
};

// A frame of the map
MapEvents stepMapScreen(MapScreen& s, const std::string& dataFolder, const MapInput& input, float milliseconds,
                        const std::vector<uint8_t>& variables);

// What the map shows: its triangles and lines (levels: the game's per level
// bytes, +0x274, 0x40 visited) and the rectangles over them (the frame, the
// texts)
std::vector<OverlayShape> mapShapes(const MapScreen& s, const uint8_t levels[256], const std::vector<uint8_t>& variables);
std::vector<OverlayRect> mapRects(const MapScreen& s);

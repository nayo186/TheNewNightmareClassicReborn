#pragma once

// The game's map (docs/FORMATOS.md, "El mapa"): the plans of MAPA\<n>
// (Aline) and MAPC\<n> (Carnby), and the tables of INT\MAP1 (Aline) and
// INT\MAP2 (Carnby) that say which plans each level shows.
//
// - A plan (FUN_00481457): a DRAM chunk, version 0x0110010C, a count of
//   shapes and where they are (0x10 bytes each: triangles, points, kind, id,
//   where its points are (x, y: i16), where its triangles are (0xC bytes:
//   three corners, a count, the edges drawn as lines: bit 0 the first...)).
//   The kind says how it is drawn (FUN_0048397f); the id is a level (the
//   rooms, kind 8) or two (the doors, kind 2: low byte and high byte).
// - The tables (FUN_00485418, strtok on ",;\n"): 0 the doors (u16 pairs of
//   game bits and the two levels; FUN_0048329b), 1 "level,map" the plans of
//   each level, 2 "level,camera,map" the one shown first from a camera, 3
//   the levels whose plan is not to scale (no hero on it), 4 the plans'
//   numbers in the order of their names (the menu's texts), 5 (Carnby's)
//   more levels.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct MenuFile;

struct MapTriangle {
    uint16_t corners[3] = {};
    uint16_t edges = 0;  // which of its sides are drawn as lines (bit 0: corners 0-1, 1: 1-2, 2: 2-0)
};

struct MapShape {
    int kind = 0;
    int id = 0;
    std::vector<std::array<int16_t, 2>> points;
    std::vector<MapTriangle> triangles;
};

struct MapPlan {
    std::vector<MapShape> shapes;
};

// Reads a plan: MAPC\<name> for Carnby, MAPA\<name> for Aline ("102b"...)
bool loadMapPlan(const std::string& dataFolder, bool carnby, const std::string& name, MapPlan& out);

// A door of the doors' table: two game bits (+0, +2: byte << 0 | bit << 12;
// 0 none) and its two levels (+4: low and high byte)
struct MapDoor {
    uint16_t firstBit = 0, secondBit = 0;
    uint16_t levels = 0;
};

struct MapTables {
    std::vector<MapDoor> doors;                   // table 0
    std::vector<std::array<int, 2>> levelPlans;   // 1: level, plan
    std::vector<std::array<int, 3>> cameraPlans;  // 2: level, camera, plan
    std::vector<int> unscaledLevels;              // 3: no hero shown
    std::vector<int> planNumbers;                 // 4: the plan of each name (text)
    std::vector<int> moreLevels;                  // 5 (Carnby's)
};

// The tables of INT\MAP1 or INT\MAP2, loaded with loadMenuFile
MapTables readMapTables(const MenuFile& file);

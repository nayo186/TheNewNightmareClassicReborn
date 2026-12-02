#pragma once

// A puzzle screen on the screen (functions 104 and 113 of the levels): its
// file (int\MGnnn: pictures, fonts, texts and its DRAM block), the machine of
// its scripts, and the picture of 640 x 480 its pictures, polygons and texts
// make (FUN_004a834c draws them by their place in the drawing: higher over
// lower, the texts over all).

#include <cstdint>
#include <string>
#include <vector>

#include "menuFile.h"
#include "puzzleScripts.h"
#include "skeletonModel.h"

struct PuzzleView {
    std::string name;  // as the level gave it ("\int\Mg106_01")
    MenuFile file;
    PuzzleScreen screen;
    std::vector<SkeletonModel> models;  // of the file's G3DB bank, for its 3D objects
};

// Reads the screen's file (the level's name, relative to the data folder),
// the models of its 3D objects, and opens it with the values the level gives.
// False if it cannot be read
bool openPuzzleView(const std::string& dataFolder, const std::string& name, int32_t value, int32_t secondValue,
                    PuzzleView& out);

// The picture of the screen as it is now: 640 x 480 colours 0xAABBGGRR
void drawPuzzleView(const PuzzleView& view, std::vector<uint32_t>& rgba);

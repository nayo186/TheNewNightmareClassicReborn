#pragma once

// Saving and loading a game: our own file (UserData\<name>.sav, a text of
// "key value" lines), not the game's (_Alone4_*.sav, quick.sav: not studied).
// What is kept: the hero, where it is, its life, what it carries and holds,
// and what the scripts remember (the state of the game and their variables);
// the things of the level are set again by its script when it is loaded.

#include <cstdint>
#include <string>
#include <vector>

#include "levelScripts.h"

// A sequence playing on a channel of the music (the game keeps them in its
// state, +0x1090, and plays them again after loading: FUN_0044e938 mode 3)
struct SavedMusicChannel {
    int channel = -1;
    std::string sequence;
    int left = 127, right = 127, section = 0, repeats = 0;
    // Ours: its last volume heard (left and right; -1 none yet), to bring it
    // back when a script chooses a section after it faded out
    int heardLeft = -1, heardRight = -1;
};

// Ours: a character of the scenes of the level (its list +0x3C0), as it was:
// the game keeps none of them (FUN_0042a60f, their part of saving, does
// nothing), so one that followed the hero was gone after loading until a
// level's entry brought it back (Aline in level 73, back in level 75)
struct SavedMover {
    int index = -1;
    int state = 5;         // 0 standing ... 5 hidden, 6 following the hero
    float place[3] = {};
    float heading = 0;
};

struct SaveGame {
    std::string label;     // as the lists show it: "Carnby GREENHOUSE" (FUN_004500a6)
    int hero = 0;          // 0 Carnby, 1 Aline
    int level = 1;
    int camera = -1;
    // Ours: its camera was asked for with the level's lens mark (function
    // 199): loaded again so, the blue lens shows what it reveals there
    bool lensCamera = false;
    float place[3] = {};   // the feet, in the world
    float heading = 0;
    bool flashlightOn = true;
    int leftHand = 1, rightHand = 0;
    GameState state;
    bool clipsSaved = false;  // the weapons' clips are in it (not in the older saves)
    std::vector<uint8_t> variables;  // the scripts' game variables
    std::vector<std::string> musicFiles;          // the files of midi\ loaded
    std::vector<SavedMusicChannel> musicChannels; // what plays
    std::vector<SavedMover> movers;  // the scenes' characters (none in older saves)
};

// Writes a game to UserData\<name>.sav. False if it could not be written
bool writeSaveGame(const std::string& name, const SaveGame& game);

// Reads a game from UserData\<name>.sav. False if there is none or it is not
// one of ours
bool readSaveGame(const std::string& name, SaveGame& out);

// The quick save (F5, FUN_0044ebdb: "quick") and the games saved with the
// charm, one a slot (ours: "save00".."save15"; the game keeps them on its
// memory card, up to 16 shown)
constexpr const char* kQuickSave = "quick";
constexpr int kSaveSlots = 16;
std::string saveSlotName(int slot);

// The messages of the quick save, from the player's own alone4.exe (each
// language has its own), after its "quick": saved with 1 amulet left, with
// none left, with "%i" left, and none to save with. Empty if not found
std::vector<std::string> readAmuletMessages(const std::string& dataFolder);

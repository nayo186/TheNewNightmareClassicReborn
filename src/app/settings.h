#pragma once

// The player's settings, the game's options (FUN_0047cc00): the volumes of
// effects, music and dialogue (0..127), mono or stereo, and the keys. Kept in
// UserData\settings.ini (never in the game's folder)

#include <string>

#include "gameControls.h"

struct GameSettings {
    int effectsVolume = 127, musicVolume = 127, dialogueVolume = 127;
    int stereo = 1;  // 0 mono, 1 stereo L/R, 2 stereo R/L
    GameControls controls = defaultGameControls();
    std::string gameFolder;  // where the game was found (its folder is only read)
};

// Reads the settings; the defaults for what is missing
GameSettings loadSettings();

// Writes them; false if it cannot
bool saveSettings(const GameSettings& settings);

// Gives the volumes and the stereo to the sound mixer
void applySoundSettings(const GameSettings& settings);

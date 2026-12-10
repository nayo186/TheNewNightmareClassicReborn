#pragma once

// Android only: the launcher inside the game's program (Android runs one
// program per app). The game's main shows it first when the app starts
// without arguments.

#include <string>

// Shows the launcher's screen until the player plays or leaves. True when
// Play was pressed, with the game's folder in gameFolder (UTF-8); SDL stays
// on for the game
bool launcherMain(std::string& gameFolder);

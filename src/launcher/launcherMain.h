#pragma once

// Android only: the launcher inside the game's program (Android runs one
// program per app). The game's main shows it first when the app starts
// without arguments.

#include <string>

// Shows the launcher's screen until the player plays or leaves. True when
// Play was pressed, with the game's folder in gameFolder (UTF-8) and the
// language pack chosen in language ("" for the edition's own); SDL stays on
// for the game
bool launcherMain(std::string& gameFolder, std::string& language);

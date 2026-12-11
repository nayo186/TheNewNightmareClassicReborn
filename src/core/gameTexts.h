#pragma once

// The texts of the player's edition of the game (docs/FORMATOS.md, "Textos e
// idiomas"):
//
// - Translated editions (the Spanish one) show the texts of Provider\locale
//   instead of the English ones of each file: a table of their alone4.exe
//   gives, for each file (\levels\1\carnby01, \menu\menu2, \item\it3d_0...),
//   the number in locale of each of its texts (FUN_004a9ff7). The English
//   edition has the locale file too, but its executable never reads it.
// - The texts of the executable itself ("Quit", "Confirm Quit"...), in the
//   language of each edition, kept in the same order in all of them.

#include <string>
#include <vector>

// The language of the player's edition (by GOG's goggame-*.info, else by the
// size of alone4.exe; with a language pack, by the pack's alone4.exe)
enum class GameLanguage { English, Spanish, French, Russian, Portuguese };

// The texts of the executable used by the menus, in their order after
// "\MENU\MENU2" in every edition
enum class ExeText {
    Quit = 0,
    ConfirmQuit = 7,
    ContinuePlaying = 8,
    ConfigureControls = 11,
    FirstAction = 12,  // the 12 actions' names, each followed by "..."
    RestoreDefaults = 36,
    NoSavegames = 39,
    PressEnterToContinue = 40,
    SelectSavegame = 41,
    Quicksave = 42,
};

// The language of the edition in the data folder (what the edition needs is
// read once per folder, the first time one of these functions is called)
GameLanguage gameLanguage(const std::string& dataFolder);

// Swaps the texts of a file of the game (its path from the data folder, as
// "menu\\menu2" or "levels/1/Carnby01") for the edition's own ones, as
// translated editions do; nothing for the English one or a file not in the
// table
void localizeTexts(const std::string& dataFolder, const std::string& relativePath, std::vector<std::string>& texts);

// A text of the executable in the edition's language (the English one if it
// cannot be read)
std::string exeText(const std::string& dataFolder, ExeText text);

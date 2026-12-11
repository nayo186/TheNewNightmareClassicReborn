#pragma once

// Finding the game's folder without being told: where GOG installed it (its
// key in Windows' registry) or the folder of the program, and, if none,
// asking the player once with the system's window for choosing a folder.
// The game's folder is only read, never written.

#include <string>

// The folder of the running program (with its last slash; "" if unknown)
std::string programFolder();

// The game's folder in the portable package: UserData\Game, next to the
// program (it may not exist)
std::string portableGameFolder();

// Whether the game is in that folder (UTF-8): its levels folder, or the
// images of its CDs (discSet.h)
bool hasGame(const std::string& folder);

// Where GOG installed Alone in the Dark: The New Nightmare (its game number
// 1207658874), from the registry; "" if it is not installed
std::string gogGameFolder();

// Where Steam installed it (its game number 259190): Steam's uninstall entry
// on Windows, or the libraries of Steam (libraryfolders.vdf) and the game's
// appmanifest_259190.acf; "" if it is not installed
std::string steamGameFolder();

// Asks for the game's folder with the system's window (after the program's
// window is open). "" if the player closes it without choosing
std::string askForGameFolder(const std::string& title);

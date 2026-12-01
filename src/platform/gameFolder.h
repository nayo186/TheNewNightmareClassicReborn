#pragma once

// Finding the game's folder without being told: where GOG installed it (its
// key in Windows' registry) or the folder of the program, and, if none,
// asking the player once with the system's window for choosing a folder.
// The game's folder is only read, never written.

#include <string>

// The folder of the running program (with its last slash; "" if unknown)
std::string programFolder();

// Where GOG installed Alone in the Dark: The New Nightmare (its game number
// 1207658874), from the registry; "" if it is not installed
std::string gogGameFolder();

// Asks for the game's folder with the system's window (after the program's
// window is open). "" if the player closes it without choosing
std::string askForGameFolder(const std::string& title);

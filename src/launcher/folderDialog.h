// Folder picker of the launcher. On Windows it is Explorer's own dialog
// (address bar to paste a full path, quick access, search); elsewhere the
// caller uses SDL's dialog.

#pragma once

#include <string>

struct SDL_Window;

// Windows: shows Explorer's folder dialog (modal, starting in startFolder)
// and returns true with the chosen folder (UTF-8). Elsewhere returns false.
bool chooseFolderNative(SDL_Window* window, const std::string& startFolder, const std::string& title,
                        std::string& chosen);

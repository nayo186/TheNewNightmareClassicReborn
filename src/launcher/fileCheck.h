#pragma once

// The check of the game's files against the GOG editions we know
// (knownFiles.h), in a thread of its own so the launcher never stops while
// they are read; what it read is kept in UserData\fileCheck.cfg (by size and
// date), so the next time it is almost instant

#include <string>
#include <vector>

// The game's language: its GOG installation says it (goggame-*.info),
// otherwise its alone4.exe (the Russian one: its texts in Windows-1251; the
// Portuguese one: the Spanish one's size, its first text "Sair")
enum class EditionLanguage { Unknown, English, Spanish, French, Russian, Portuguese };

struct FileCheckState {
    bool finished = true;  // ended (or none started)
    int done = 0;          // files read so far
    int total = 0;         // files to read
    bool reading = false;  // some file not known before is being read
    // Once finished:
    bool gog = false;      // a GOG installation (its goggame-*.info)
    bool steam = false;    // a Steam installation (its 259190c_install.vdf, or a folder of steamapps)
    bool discs = false;    // the images of the game's CDs (discSet.h): only that its files are there
    EditionLanguage language = EditionLanguage::Unknown;
    std::vector<std::string> missing;    // needed and not there
    std::vector<std::string> different;  // there, but not as in GOG
};

// Starts checking the game in that folder (UTF-8); a check running is
// stopped first
void startFileCheck(const std::string& folder);

// Stops the check if it is running (on leaving)
void stopFileCheck();

// How the check goes; what it found once finished
FileCheckState fileCheckState();

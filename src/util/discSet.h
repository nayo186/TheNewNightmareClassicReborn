#pragma once

// The game's CDs as images in the game's folder (each an .iso, or a .bin or
// CloneCD .img with its .cue: the player's own CDs, such as the Russian and
// Spanish editions' three),
// read straight from the images, nothing extracted. The Russian first CD's
// installer (DATA1.HDR and DATA1.CAB, InstallShield) holds most files, its
// DATA folder the programs (alone4.exe...); the Spanish one has them all
// loose in SETUP; the others the levels and videos (LEVELS, MOVIES). Each file is taken from the first place that has
// it: the installer, then the CDs in their order (their labels: ALONE4_CD1,
// ALONE4_CD2...); a later CD's copy of a file can be an older one (the
// Russian CD3 has English levels the installer has in Russian).
// While open, every file of the game's folder that the CDs have is read
// from them (readDataFile, the voices, the videos).

#include <cstdint>
#include <string>
#include <vector>

// Whether a folder has images of the game's CDs (a quick look: an image with
// LEVELS or the installer at its root)
bool folderHasGameDiscs(const std::string& folder);

// Uses the CD images of the game's folder for its files; false (and none
// used) if there are none with the game
bool openDiscSet(const std::string& dataFolder);

// How many files the CDs give ("" names: none open), and the CDs' names
size_t discSetFileCount();
std::vector<std::string> discSetLabels();

// The bytes of a file of the game's folder (its full path, as the game builds
// it) if the CDs have it; false if not
bool readDiscSetFile(const std::string& path, std::vector<uint8_t>& out);

// A file's size and part of it (from "offset", "size" bytes; less at its
// end), to read it bit by bit (the videos); false if the CDs do not have it
bool discSetFileSize(const std::string& path, uint64_t& size);
bool readDiscSetPart(const std::string& path, uint64_t offset, size_t size, std::vector<uint8_t>& out);

// Whether the CDs have that file of the game's folder
bool discSetHas(const std::string& path);

// The names (lower case) of what a folder of the game's folder holds on the
// CDs: its files and its folders
std::vector<std::string> discSetFolderEntries(const std::string& path);

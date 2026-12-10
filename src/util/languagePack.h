#pragma once

// A language pack (.language): another edition's own files (its voices,
// levels, objects, books, menus, videos and alone4.exe) in one ZIP without
// compression, made by tools/makeLanguagePack.py from that edition's
// installation. While one is open, every file of the game's folder that the
// pack has is read from the pack instead: the game becomes that edition. It
// sits in UserData\Languages, as <language>.language (French.language).

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Uses the pack for the files of that game folder; false (and none used) if
// it is not a pack
bool openLanguagePack(const std::string& dataFolder, const std::filesystem::path& pack);

// The pack in use ("" if none) and how many files it has
std::filesystem::path languagePackPath();
size_t languagePackFileCount();

// The bytes of a file of the game's folder (its full path, as the game builds
// it) if the pack has it; false if not
bool readLanguagePackFile(const std::string& path, std::vector<uint8_t>& out);

// Whether the pack has that file of the game's folder
bool languagePackHas(const std::string& path);

// Where that file's bytes are in the pack, to read them straight from it
// (the videos); false if the pack does not have it
bool languagePackPlace(const std::string& path, std::filesystem::path& pack, uint64_t& start, uint64_t& size);

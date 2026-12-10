#pragma once

// Reading whole files, unpacking the gzip ones (most data files of the game
// are gzip, padded with zeros to 2048 bytes, the size of a CD sector).

#include <cstdint>
#include <string>
#include <vector>

// Whether a file of the game is there (in the language pack in use, or on
// disk)
bool dataFileExists(const std::string& path);

// Contents of a file (from the language pack in use if it has it:
// languagePack.h), unpacked if it is gzip. False if it cannot be read or
// its gzip is damaged
bool readDataFile(const std::string& path, std::vector<uint8_t>& out);

// Unscrambles the game's .csv tables (NpcCarac.csv, cweap.csv, aweap.csv;
// FUN_00479cd2): each byte xor its place (mod 256), then its two low bits go
// to the top and its two top bits to the bottom
void unscrambleTable(std::vector<uint8_t>& data);

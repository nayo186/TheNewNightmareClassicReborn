#pragma once

// The game files of each edition we know, GOG's and Steam's (made by
// tools/makeKnownFiles.py into knownFiles.inc): only their names, sizes and
// CRC-32, never the files

#include <cstddef>
#include <cstdint>

// The editions (bits): GOG's English, Spanish and French ones, Steam's
// (English: GOG's English one without GOG's fix in alone4.exe and without
// Provider\locale, which the English game does not read) and the Portuguese
// CD edition (with voices of its own names, not in the others)
enum KnownEdition : uint8_t { kEnglish = 1, kSpanish = 2, kFrench = 4, kSteam = 8, kPortuguese = 16 };
// Every edition: the files the same in all of them
constexpr uint8_t kEveryEdition = kEnglish | kSpanish | kFrench | kSteam | kPortuguese;

struct KnownFile {
    const char* name;  // from the game's folder, with '/'
    uint32_t size;
    uint32_t crc;      // CRC-32 (zlib's)
    uint8_t editions;  // the editions that have it so (KnownEdition bits)
};

// The table, and how many files it has
const KnownFile* knownFiles(size_t& count);

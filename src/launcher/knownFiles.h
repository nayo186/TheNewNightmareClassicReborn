#pragma once

// The game files of each GOG edition we know (made by
// tools/makeKnownFiles.py into knownFiles.inc): only their names, sizes and
// CRC-32, never the files

#include <cstddef>
#include <cstdint>

// The editions (bits): GOG's English, Spanish and French ones
enum KnownEdition : uint8_t { kEnglish = 1, kSpanish = 2, kFrench = 4 };

struct KnownFile {
    const char* name;  // from the game's folder, with '/'
    uint32_t size;
    uint32_t crc;      // CRC-32 (zlib's)
    uint8_t editions;  // the editions that have it so (KnownEdition bits)
};

// The table, and how many files it has
const KnownFile* knownFiles(size_t& count);

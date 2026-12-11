#pragma once

// The files of an InstallShield 5 cabinet (the installer of the game's CD:
// DATA1.HDR, its list, and DATA1.CAB, the files), only read. The list
// (its descriptor at +0x0C of the header): the folders' names and, for each
// file, its name, folder, marks (4 compressed, 8 not a file), sizes and
// where it is in the .cab. A compressed file is a row of pieces, each a
// u16 size and raw deflate data. Only one volume (one .cab).

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class InstallShieldCab {
public:
    struct File {
        std::string path;  // its folder and name, '/' between them ("Dialog/DAC_0103.wav")
        uint32_t size = 0, packedSize = 0, offset = 0;
        bool compressed = false;
    };

    // Reads the list of the header's bytes (DATA1.HDR); false if it is not a
    // cabinet of version 5 (or older)
    bool open(const std::vector<uint8_t>& header);

    const std::vector<File>& files() const { return files_; }

    // A file's bytes; readCab gives the .cab's bytes from "offset", "size"
    // of them (false if it cannot)
    static bool extract(const File& file,
                        const std::function<bool(uint64_t offset, size_t size, std::vector<uint8_t>& out)>& readCab,
                        std::vector<uint8_t>& out);

private:
    std::vector<File> files_;
};

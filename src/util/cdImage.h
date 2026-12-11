#pragma once

// A CD image, only read: an .iso (2048-byte sectors) or a .bin (raw
// 2352-byte sectors, MODE1 or MODE2: the kind is found from the image
// itself, also a CloneCD .img), or the .cue that names the .bin. Its files
// are those of its ISO 9660 file system, in folders of any depth
// ("LEVELS/8/CARNBY01"), with their long names when the CD has them (its
// Joliet list: "VIEWEROBJ.DCG" rather than "VIE_001F.DCG"); the names are
// kept in upper case. Reading opens the image
// each time: safe from several threads.

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

class CdImage {
public:
    // Reads the image's file list; false if it is not a CD image with files
    bool open(const std::filesystem::path& image);

    // The image file (the .bin of a .cue)
    const std::filesystem::path& path() const { return path_; }
    // The CD's name (its volume label: "ALONE4_CD2")
    const std::string& label() const { return label_; }

    struct Entry {
        uint32_t sector = 0, size = 0;
    };
    // Every file: its path on the CD (upper case, '/') and where it is
    const std::map<std::string, Entry>& files() const { return files_; }

    // A whole file of the CD by its path; false if it is not there
    bool readFile(const std::string& name, std::vector<uint8_t>& out) const;
    // Part of a file (from "offset", "size" bytes); false past its end
    bool readPart(const Entry& entry, uint64_t offset, size_t size, std::vector<uint8_t>& out) const;

    // The image a .cue names first (its data track), found whatever the case
    // of its name; empty if none is there
    static std::filesystem::path cueImageFile(const std::filesystem::path& cue);

private:
    std::filesystem::path path_;
    std::string label_;
    int sectorSize_ = 2048, dataOffset_ = 0;
    std::map<std::string, Entry> files_;
};

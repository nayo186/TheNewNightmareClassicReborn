#pragma once

// A ZIP file read without extracting anything (the player's texture packs,
// .texture): its index (the central directory, at its end) says where each
// file starts; a stored file (no compression, as the packs keep their
// pictures, which are already compressed) is read by copying its bytes, a
// deflated one is inflated. No ZIP64 (packs under 4 GB). Each read opens the
// file on its own: reading from several threads at once is safe once open.

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

class ZipArchive {
public:
    struct Entry {
        uint64_t headerOffset = 0;  // of its local header
        uint32_t method = 0;        // 0 stored, 8 deflated
        uint32_t packedSize = 0;
        uint32_t size = 0;
    };

    // Reads the index; false if it is not a ZIP
    bool open(const std::filesystem::path& path);

    const std::filesystem::path& path() const { return path_; }

    // Every file, by its name in lower case with '/'
    const std::map<std::string, Entry>& entries() const { return entries_; }

    // The bytes of the file of that name (any case, '\' or '/'); false if
    // it is not there or cannot be read
    bool read(const std::string& name, std::vector<uint8_t>& data) const;

    // Where the bytes of a stored (not compressed) file start in the ZIP and
    // how many they are, to read them straight from it; false if it is not
    // there or is compressed
    bool storedPlace(const std::string& name, uint64_t& start, uint64_t& size) const;

    // The name as the index keeps it: lower case, '/'
    static std::string key(std::string name);

private:
    std::filesystem::path path_;
    std::map<std::string, Entry> entries_;
};

#include "cdImage.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>

namespace {

constexpr int kDataSize = 2048;

uint32_t get32(const uint8_t* p)
{
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

std::string upper(std::string text)
{
    for (char& c : text)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

std::string utf8(const std::filesystem::path& path)
{
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

// A file of a folder by its name in any case (a .cue written on Windows read
// on Linux); empty if not there
std::filesystem::path findFile(const std::filesystem::path& folder, const std::string& name)
{
    namespace fs = std::filesystem;
    std::error_code error;
    const fs::path exact = folder / fs::u8path(name);
    if (fs::exists(exact, error))
        return exact;
    const std::string wanted = upper(utf8(fs::u8path(name).filename()));
    for (const fs::directory_entry& entry : fs::directory_iterator(exact.parent_path(), error))
        if (upper(utf8(entry.path().filename())) == wanted)
            return entry.path();
    return {};
}

struct Reader {
    std::ifstream& file;
    int sectorSize, dataOffset;

    bool sector(uint64_t number, uint8_t* out) const
    {
        file.clear();
        file.seekg(std::streamoff(number * uint64_t(sectorSize) + uint64_t(dataOffset)));
        file.read(reinterpret_cast<char*>(out), kDataSize);
        return file.gcount() == kDataSize;
    }
    // "size" bytes from byte "offset" of the extent starting at "first"
    bool part(uint32_t first, uint64_t offset, size_t size, std::vector<uint8_t>& out) const
    {
        out.resize(size);
        uint8_t buffer[kDataSize];
        size_t done = 0;
        uint64_t at = offset;
        while (done < size) {
            if (!sector(first + at / kDataSize, buffer))
                return false;
            const size_t from = size_t(at % kDataSize);
            const size_t piece = std::min(size - done, size_t(kDataSize) - from);
            std::memcpy(out.data() + done, buffer + from, piece);
            done += piece;
            at += piece;
        }
        return true;
    }
};

// A Joliet name (UTF-16, big end first) in UTF-8
std::string fromJoliet(const uint8_t* name, size_t length)
{
    std::string out;
    for (size_t k = 0; k + 1 < length; k += 2) {
        const unsigned code = unsigned(name[k]) << 8 | name[k + 1];
        if (code < 0x80)
            out += char(code);
        else if (code < 0x800) {
            out += char(0xC0 | (code >> 6));
            out += char(0x80 | (code & 0x3F));
        } else {
            out += char(0xE0 | (code >> 12));
            out += char(0x80 | ((code >> 6) & 0x3F));
            out += char(0x80 | (code & 0x3F));
        }
    }
    return out;
}

// The ISO 9660 records of a folder ("." and ".." skipped, names without ";1";
// Joliet names turned into UTF-8)
void forEachRecord(const std::vector<uint8_t>& data, bool joliet,
                   const std::function<void(const uint8_t*, const std::string&, bool)>& visit)
{
    size_t at = 0;
    while (at < data.size()) {
        const uint8_t length = data[at];
        if (length == 0) {
            at = (at / kDataSize + 1) * kDataSize;  // records do not cross sectors
            continue;
        }
        if (at + length > data.size() || length < 34)
            return;
        const uint8_t* record = &data[at];
        at += length;
        const uint8_t nameLength = record[32];
        if (nameLength == 0 || (nameLength == 1 && record[33] <= 1) || 33 + size_t(nameLength) > length)
            continue;
        const std::string name = joliet ? fromJoliet(record + 33, nameLength)
                                        : std::string(reinterpret_cast<const char*>(record) + 33, nameLength);
        visit(record, upper(name.substr(0, name.find(';'))), (record[25] & 2) != 0);
    }
}

} // namespace

bool CdImage::open(const std::filesystem::path& image)
{
    files_.clear();
    label_.clear();
    path_ = image;
    std::string extension = upper(utf8(image.extension()));
    if (extension == ".CUE") {
        path_ = cueImageFile(image);
        if (path_.empty())
            return false;
    }
    std::ifstream file(path_, std::ios::binary);
    if (!file)
        return false;
    // Raw sectors first (sync and header before the data: 16 bytes in
    // MODE1, 24 in MODE2), then plain ones
    uint8_t descriptor[kDataSize];
    bool found = false;
    static const int kLayouts[3][2] = { { 2352, 16 }, { 2352, 24 }, { kDataSize, 0 } };
    for (const auto& layout : kLayouts) {
        sectorSize_ = layout[0];
        dataOffset_ = layout[1];
        const Reader reader{ file, sectorSize_, dataOffset_ };
        if (reader.sector(16, descriptor) && std::memcmp(descriptor + 1, "CD001", 5) == 0) {
            found = true;
            break;
        }
    }
    if (!found)
        return false;
    label_ = std::string(reinterpret_cast<const char*>(descriptor) + 40, 32);
    label_.erase(label_.find_last_not_of(' ') + 1);
    const Reader reader{ file, sectorSize_, dataOffset_ };
    // The Joliet list (a supplementary descriptor with the escape %/@, %/C or
    // %/E), with the long names, if the CD has one
    bool joliet = false;
    uint8_t other[kDataSize];
    for (uint64_t sector = 17; sector < 32 && reader.sector(sector, other) && other[0] != 255; sector++)
        if (other[0] == 2 && std::memcmp(other + 1, "CD001", 5) == 0 && other[88] == '%' && other[89] == '/'
            && (other[90] == '@' || other[90] == 'C' || other[90] == 'E')) {
            std::memcpy(descriptor + 156, other + 156, 34);  // its root folder
            joliet = true;
            break;
        }
    // The folders from the root, to any depth (at most 16, against loops)
    std::function<void(uint32_t, uint32_t, const std::string&, int)> walk = [&](uint32_t sector, uint32_t size,
                                                                                const std::string& prefix, int depth) {
        std::vector<uint8_t> data;
        if (depth > 16 || size > (16u << 20) || !reader.part(sector, 0, size, data))
            return;
        forEachRecord(data, joliet, [&](const uint8_t* record, const std::string& name, bool folder) {
            if (folder)
                walk(get32(record + 2), get32(record + 10), prefix + name + "/", depth + 1);
            else
                files_[prefix + name] = { get32(record + 2), get32(record + 10) };
        });
    };
    walk(get32(descriptor + 158), get32(descriptor + 166), "", 0);
    return !files_.empty();
}

bool CdImage::readFile(const std::string& name, std::vector<uint8_t>& out) const
{
    const auto found = files_.find(upper(name));
    return found != files_.end() && readPart(found->second, 0, found->second.size, out);
}

bool CdImage::readPart(const Entry& entry, uint64_t offset, size_t size, std::vector<uint8_t>& out) const
{
    if (offset + size > entry.size)
        return false;
    std::ifstream file(path_, std::ios::binary);
    if (!file)
        return false;
    const Reader reader{ file, sectorSize_, dataOffset_ };
    return reader.part(entry.sector, offset, size, out);
}

std::filesystem::path CdImage::cueImageFile(const std::filesystem::path& cue)
{
    std::ifstream list(cue);
    std::string line;
    while (std::getline(list, line)) {
        // FILE "name" TYPE (the name may have no quotes)
        const size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos || line.compare(start, 5, "FILE ") != 0)
            continue;
        std::string rest = line.substr(start + 5);
        rest.erase(0, rest.find_first_not_of(" \t"));
        std::string name;
        if (!rest.empty() && rest[0] == '"') {
            const size_t end = rest.find('"', 1);
            if (end == std::string::npos)
                continue;
            name = rest.substr(1, end - 1);
        } else {
            const size_t end = rest.find_last_of(" \t");
            if (end == std::string::npos)
                continue;
            name = rest.substr(0, end);
        }
        std::replace(name.begin(), name.end(), '\\', '/');
        if (!name.empty())
            return findFile(cue.parent_path(), name);
    }
    return {};
}

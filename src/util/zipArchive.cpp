#include "zipArchive.h"

#include <cctype>
#include <fstream>

#include <zlib.h>

namespace {

uint16_t get16(const uint8_t* p)
{
    return uint16_t(p[0] | (p[1] << 8));
}

uint32_t get32(const uint8_t* p)
{
    return uint32_t(p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24));
}

// A deflated file (raw deflate, no header)
bool inflateRaw(const std::vector<uint8_t>& packed, uint32_t size, std::vector<uint8_t>& out)
{
    z_stream stream = {};
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        return false;
    out.resize(size);
    stream.next_in = const_cast<Bytef*>(packed.data());
    stream.avail_in = uInt(packed.size());
    stream.next_out = out.data();
    stream.avail_out = uInt(out.size());
    const int result = inflate(&stream, Z_FINISH);
    inflateEnd(&stream);
    return result == Z_STREAM_END && stream.total_out == size;
}

} // namespace

std::string ZipArchive::key(std::string name)
{
    for (char& c : name)
        c = c == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(c)));
    return name;
}

bool ZipArchive::open(const std::filesystem::path& path)
{
    path_ = path;
    entries_.clear();
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return false;
    file.seekg(0, std::ios::end);
    const uint64_t length = uint64_t(file.tellg());
    if (length < 22)
        return false;
    // The end of the index, within the last 64 KB (after it, its comment)
    const uint64_t tail = length < 65535 + 22 ? length : 65535 + 22;
    std::vector<uint8_t> end(static_cast<size_t>(tail));
    file.seekg(std::streamoff(length - tail));
    file.read(reinterpret_cast<char*>(end.data()), std::streamsize(tail));
    int found = -1;
    for (int i = int(tail) - 22; i >= 0; i--)
        if (get32(&end[size_t(i)]) == 0x06054b50) {
            found = i;
            break;
        }
    if (found < 0)
        return false;
    const uint32_t count = get16(&end[size_t(found) + 10]);
    const uint32_t indexSize = get32(&end[size_t(found) + 12]);
    const uint32_t indexOffset = get32(&end[size_t(found) + 16]);
    if (uint64_t(indexOffset) + indexSize > length)
        return false;
    std::vector<uint8_t> index(indexSize);
    file.seekg(indexOffset);
    file.read(reinterpret_cast<char*>(index.data()), indexSize);
    if (!file)
        return false;
    size_t at = 0;
    for (uint32_t i = 0; i < count && at + 46 <= index.size(); i++) {
        const uint8_t* item = &index[at];
        if (get32(item) != 0x02014b50)
            return false;
        const uint16_t nameLength = get16(item + 28);
        const uint16_t extraLength = get16(item + 30);
        const uint16_t commentLength = get16(item + 32);
        if (at + 46 + nameLength > index.size())
            return false;
        Entry entry;
        entry.method = get16(item + 10);
        entry.packedSize = get32(item + 20);
        entry.size = get32(item + 24);
        entry.headerOffset = get32(item + 42);
        const std::string name(reinterpret_cast<const char*>(item) + 46, nameLength);
        if (!name.empty() && name.back() != '/')
            entries_.emplace(key(name), entry);
        at += 46 + size_t(nameLength) + extraLength + commentLength;
    }
    return true;
}

namespace {

// Where a file's bytes start: after its local header, whose name and extra
// field may differ in length from the index's
bool dataStart(std::ifstream& file, const ZipArchive::Entry& entry, uint64_t& start)
{
    uint8_t header[30];
    file.seekg(std::streamoff(entry.headerOffset));
    file.read(reinterpret_cast<char*>(header), sizeof(header));
    if (!file || get32(header) != 0x04034b50)
        return false;
    start = entry.headerOffset + 30 + get16(header + 26) + get16(header + 28);
    return true;
}

} // namespace

bool ZipArchive::storedPlace(const std::string& name, uint64_t& start, uint64_t& size) const
{
    const auto found = entries_.find(key(name));
    if (found == entries_.end() || found->second.method != 0)
        return false;
    std::ifstream file(path_, std::ios::binary);
    if (!dataStart(file, found->second, start))
        return false;
    size = found->second.size;
    return true;
}

bool ZipArchive::read(const std::string& name, std::vector<uint8_t>& data) const
{
    const auto found = entries_.find(key(name));
    if (found == entries_.end())
        return false;
    const Entry& entry = found->second;
    if (entry.method != 0 && entry.method != 8)
        return false;
    std::ifstream file(path_, std::ios::binary);
    uint64_t start = 0;
    if (!dataStart(file, entry, start))
        return false;
    file.seekg(std::streamoff(start));
    std::vector<uint8_t> packed(entry.packedSize);
    file.read(reinterpret_cast<char*>(packed.data()), entry.packedSize);
    if (!file)
        return false;
    if (entry.method == 0) {
        data.swap(packed);
        return true;
    }
    return inflateRaw(packed, entry.size, data);
}

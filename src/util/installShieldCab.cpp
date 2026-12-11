#include "installShieldCab.h"

#include <algorithm>
#include <cstring>

#include <zlib.h>

namespace {

uint32_t u32(const std::vector<uint8_t>& d, size_t at)
{
    return at + 4 <= d.size() ? uint32_t(d[at]) | uint32_t(d[at + 1]) << 8 | uint32_t(d[at + 2]) << 16
                                    | uint32_t(d[at + 3]) << 24
                              : 0;
}

uint16_t u16(const std::vector<uint8_t>& d, size_t at)
{
    return at + 2 <= d.size() ? uint16_t(d[at] | d[at + 1] << 8) : 0;
}

std::string textAt(const std::vector<uint8_t>& d, size_t at)
{
    std::string s;
    for (; at < d.size() && d[at] != 0 && s.size() < 260; at++)
        s += char(d[at]);
    return s;
}

// One piece of raw deflate data, added to out
bool inflatePiece(const uint8_t* data, size_t size, std::vector<uint8_t>& out)
{
    z_stream stream = {};
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        return false;
    stream.next_in = const_cast<Bytef*>(data);
    stream.avail_in = uInt(size);
    uint8_t chunk[65536];
    int result;
    do {
        stream.next_out = chunk;
        stream.avail_out = sizeof(chunk);
        result = inflate(&stream, Z_SYNC_FLUSH);
        if (result != Z_OK && result != Z_STREAM_END && result != Z_BUF_ERROR) {
            inflateEnd(&stream);
            return false;
        }
        out.insert(out.end(), chunk, chunk + (sizeof(chunk) - stream.avail_out));
        if (result == Z_BUF_ERROR && stream.avail_in == 0)
            break;
    } while (result != Z_STREAM_END && (stream.avail_in > 0 || stream.avail_out == 0));
    inflateEnd(&stream);
    return true;
}

} // namespace

bool InstallShieldCab::open(const std::vector<uint8_t>& h)
{
    files_.clear();
    if (h.size() < 0x200 || std::memcmp(h.data(), "ISc(", 4) != 0)
        return false;
    // Version: 0x01xxxyyy keeps its major one at bits 12..15
    const uint32_t version = u32(h, 4);
    const uint32_t major = (version >> 24) == 1 ? (version >> 12) & 0xF : 0;
    if (major == 0 || major > 5)
        return false;
    const size_t descriptor = u32(h, 12);
    const size_t table = descriptor + u32(h, descriptor + 0x0C);
    const uint32_t folders = u32(h, descriptor + 0x1C), count = u32(h, descriptor + 0x28);
    if (table >= h.size() || folders > 100000 || count > 1000000 || table + 4 * size_t(folders + count) > h.size())
        return false;
    std::vector<std::string> folderNames;
    for (uint32_t k = 0; k < folders; k++) {
        std::string name = textAt(h, table + u32(h, table + 4 * size_t(k)));
        std::replace(name.begin(), name.end(), '\\', '/');
        folderNames.push_back(name);
    }
    for (uint32_t k = 0; k < count; k++) {
        const size_t at = table + u32(h, table + 4 * size_t(folders + k));
        if (at + 0x2E > h.size())
            continue;
        const uint32_t name = u32(h, at), folder = u32(h, at + 4);
        const uint16_t marks = u16(h, at + 8);
        if (name == 0 || (marks & 8) != 0 || folder >= folderNames.size())
            continue;
        File file;
        const std::string& in = folderNames[folder];
        file.path = (in.empty() ? "" : in + "/") + textAt(h, table + name);
        file.size = u32(h, at + 10);
        file.packedSize = u32(h, at + 14);
        file.offset = u32(h, at + 18 + 0x14);
        file.compressed = (marks & 4) != 0;
        files_.push_back(file);
    }
    return !files_.empty();
}

bool InstallShieldCab::extract(const File& file,
                               const std::function<bool(uint64_t, size_t, std::vector<uint8_t>&)>& readCab,
                               std::vector<uint8_t>& out)
{
    out.clear();
    std::vector<uint8_t> packed;
    if (!readCab(file.offset, file.packedSize, packed))
        return false;
    if (!file.compressed) {
        out.swap(packed);
        return out.size() == file.size;
    }
    out.reserve(file.size);
    for (size_t at = 0; at + 2 <= packed.size();) {
        const size_t piece = size_t(packed[at] | packed[at + 1] << 8);
        at += 2;
        if (at + piece > packed.size() || !inflatePiece(packed.data() + at, piece, out))
            return false;
        at += piece;
    }
    return out.size() == file.size;
}

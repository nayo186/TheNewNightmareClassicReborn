#include "languagePack.h"

#include "zipArchive.h"

#include <cctype>

namespace {

ZipArchive s_pack;
bool s_open = false;
std::string s_folder;  // the game's folder, as ZipArchive::key gives it, ending with '/'

// The path in lower case with single '/'
std::string normal(const std::string& path)
{
    std::string out;
    out.reserve(path.size());
    for (char c : path) {
        const char d = c == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(c)));
        if (d == '/' && !out.empty() && out.back() == '/')
            continue;
        out += d;
    }
    return out;
}

// The name in the pack of a file of the game's folder ("" if it is not in it)
std::string packName(const std::string& path)
{
    if (!s_open)
        return {};
    const std::string full = normal(path);
    if (full.compare(0, s_folder.size(), s_folder) != 0)
        return {};
    return full.substr(s_folder.size());
}

} // namespace

bool openLanguagePack(const std::string& dataFolder, const std::filesystem::path& pack)
{
    s_open = s_pack.open(pack) && !s_pack.entries().empty();
    s_folder = normal(dataFolder);
    if (s_folder.empty() || s_folder.back() != '/')
        s_folder += '/';
    return s_open;
}

std::filesystem::path languagePackPath()
{
    return s_open ? s_pack.path() : std::filesystem::path();
}

size_t languagePackFileCount()
{
    return s_open ? s_pack.entries().size() : 0;
}

bool readLanguagePackFile(const std::string& path, std::vector<uint8_t>& out)
{
    const std::string name = packName(path);
    return !name.empty() && s_pack.read(name, out);
}

bool languagePackHas(const std::string& path)
{
    const std::string name = packName(path);
    return !name.empty() && s_pack.entries().count(name) != 0;
}

bool languagePackPlace(const std::string& path, std::filesystem::path& pack, uint64_t& start, uint64_t& size)
{
    const std::string name = packName(path);
    if (name.empty() || !s_pack.storedPlace(name, start, size))
        return false;
    pack = s_pack.path();
    return true;
}

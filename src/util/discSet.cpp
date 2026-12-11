#include "discSet.h"

#include "cdImage.h"
#include "installShieldCab.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>

namespace {

// The game's folders a CD can have at its root (the others are the
// installer's, DirectX...)
const char* const kGameFolders[] = { "levels", "movies", "dialog", "sound2", "book", "int", "item", "menu",
                                     "midi", "radio", "cs", "xa", "doc", "mapa", "mapc", "provider", "weapon",
                                     "lefthand" };

struct Source {
    int image = -1;           // the CD
    CdImage::Entry entry;     // its file on it (not from the installer)
    int cabFile = -1;         // or the installer's file
};

std::vector<std::unique_ptr<CdImage>> s_images;
InstallShieldCab s_cab;
int s_cabImage = -1;
CdImage::Entry s_cabEntry;
std::map<std::string, Source> s_files;  // relative path, lower case
std::set<std::string> s_folders;        // every folder they are in, lower case, ending with '/'
std::string s_folder;                   // the game's folder, normal, ending with '/'
bool s_open = false;
// The installer's file read last in parts (a video), whole
std::mutex s_partMutex;
std::string s_partName;
std::vector<uint8_t> s_partBytes;

std::string lower(std::string text)
{
    for (char& c : text)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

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

// The name on the CDs of a file of the game's folder ("" if it is not in it)
std::string relativeName(const std::string& path)
{
    if (!s_open)
        return {};
    const std::string full = normal(path);
    if (full.compare(0, s_folder.size(), s_folder) != 0)
        return {};
    std::string name = full.substr(s_folder.size());
    while (!name.empty() && name.back() == '/')
        name.pop_back();
    return name;
}

std::string utf8(const std::filesystem::path& path)
{
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

// The images of a folder: each .iso and .cue, and each raw image no .cue names
// (.bin, CloneCD's .img, Alcohol's .mdf)
std::vector<std::filesystem::path> imagesIn(const std::string& folder)
{
    namespace fs = std::filesystem;
    std::vector<fs::path> images, bins;
    std::set<std::string> named;
    std::error_code error;
    for (const fs::directory_entry& entry : fs::directory_iterator(fs::u8path(folder), error)) {
        if (!entry.is_regular_file(error))
            continue;
        const std::string extension = lower(utf8(entry.path().extension()));
        if (extension == ".iso")
            images.push_back(entry.path());
        else if (extension == ".cue") {
            images.push_back(entry.path());
            const fs::path bin = CdImage::cueImageFile(entry.path());
            if (!bin.empty())
                named.insert(lower(utf8(bin.filename())));
        } else if (extension == ".bin" || extension == ".img" || extension == ".mdf")
            bins.push_back(entry.path());
    }
    for (const fs::path& bin : bins)
        if (!named.count(lower(utf8(bin.filename()))))
            images.push_back(bin);
    std::sort(images.begin(), images.end());
    return images;
}

bool isGameFolder(const std::string& name)
{
    return std::any_of(std::begin(kGameFolders), std::end(kGameFolders),
                       [&](const char* folder) { return name == folder; });
}

void addFile(const std::string& name, const Source& source)
{
    if (name.empty() || s_files.count(name))
        return;  // the first place that has it
    s_files[name] = source;
    for (size_t slash = name.find('/'); slash != std::string::npos; slash = name.find('/', slash + 1))
        s_folders.insert(name.substr(0, slash + 1));
}

} // namespace

bool folderHasGameDiscs(const std::string& folder)
{
    for (const std::filesystem::path& path : imagesIn(folder)) {
        CdImage image;
        if (!image.open(path))
            continue;
        for (const auto& file : image.files())
            if (file.first == "DATA1.HDR" || file.first.compare(0, 7, "LEVELS/") == 0)
                return true;
    }
    return false;
}

bool openDiscSet(const std::string& dataFolder)
{
    s_open = false;
    s_images.clear();
    s_files.clear();
    s_folders.clear();
    s_cabImage = -1;
    s_partName.clear();
    s_partBytes.clear();
    for (const std::filesystem::path& path : imagesIn(dataFolder)) {
        auto image = std::make_unique<CdImage>();
        if (image->open(path))
            s_images.push_back(std::move(image));
    }
    // The CDs in their order: by their labels (ALONE4_CD1, ALONE4_CD2...)
    std::stable_sort(s_images.begin(), s_images.end(),
                     [](const auto& a, const auto& b) { return a->label() < b->label(); });
    // The installer first
    for (size_t k = 0; k < s_images.size() && s_cabImage < 0; k++) {
        const auto& files = s_images[k]->files();
        const auto header = files.find("DATA1.HDR"), cab = files.find("DATA1.CAB");
        std::vector<uint8_t> bytes;
        if (header == files.end() || cab == files.end() || !s_images[k]->readFile("DATA1.HDR", bytes)
            || !s_cab.open(bytes))
            continue;
        s_cabImage = int(k);
        s_cabEntry = cab->second;
        for (size_t f = 0; f < s_cab.files().size(); f++)
            addFile(lower(s_cab.files()[f].path), { -1, {}, int(f) });
    }
    // Then the CDs: DATA's files at the game's root, the game's folders
    for (size_t k = 0; k < s_images.size(); k++)
        for (const auto& file : s_images[k]->files()) {
            const std::string name = lower(file.first);
            const size_t slash = name.find('/');
            if (slash == std::string::npos)
                continue;
            const std::string top = name.substr(0, slash);
            if (top == "data" && name.find('/', slash + 1) == std::string::npos)
                addFile(name.substr(slash + 1), { int(k), file.second, -1 });
            else if (top == "setup")  // the Spanish CD1: the whole game, loose
                addFile(name.substr(slash + 1), { int(k), file.second, -1 });
            else if (isGameFolder(top))
                addFile(name, { int(k), file.second, -1 });
        }
    s_folder = normal(dataFolder);
    if (s_folder.empty() || s_folder.back() != '/')
        s_folder += '/';
    s_open = s_files.count("alone4.exe") != 0 && s_folders.count("levels/") != 0;
    if (!s_open) {
        s_images.clear();
        s_files.clear();
        s_folders.clear();
    }
    return s_open;
}

size_t discSetFileCount()
{
    return s_open ? s_files.size() : 0;
}

std::vector<std::string> discSetLabels()
{
    std::vector<std::string> labels;
    for (const auto& image : s_images)
        labels.push_back(image->label());
    return labels;
}

bool readDiscSetFile(const std::string& path, std::vector<uint8_t>& out)
{
    const auto found = s_files.find(relativeName(path));
    if (found == s_files.end())
        return false;
    const Source& source = found->second;
    if (source.cabFile >= 0) {
        const CdImage& image = *s_images[size_t(s_cabImage)];
        return InstallShieldCab::extract(
            s_cab.files()[size_t(source.cabFile)],
            [&](uint64_t offset, size_t size, std::vector<uint8_t>& bytes) {
                return image.readPart(s_cabEntry, offset, size, bytes);
            },
            out);
    }
    return s_images[size_t(source.image)]->readPart(source.entry, 0, source.entry.size, out);
}

bool discSetFileSize(const std::string& path, uint64_t& size)
{
    const auto found = s_files.find(relativeName(path));
    if (found == s_files.end())
        return false;
    size = found->second.cabFile >= 0 ? s_cab.files()[size_t(found->second.cabFile)].size : found->second.entry.size;
    return true;
}

bool readDiscSetPart(const std::string& path, uint64_t offset, size_t size, std::vector<uint8_t>& out)
{
    const std::string name = relativeName(path);
    const auto found = s_files.find(name);
    if (found == s_files.end())
        return false;
    const Source& source = found->second;
    uint64_t total = 0;
    discSetFileSize(path, total);
    if (offset >= total) {
        out.clear();
        return offset == total;
    }
    size = size_t(std::min<uint64_t>(size, total - offset));
    if (source.cabFile < 0)
        return s_images[size_t(source.image)]->readPart(source.entry, offset, size, out);
    // Compressed in the installer: unpacked once, whole
    std::lock_guard<std::mutex> lock(s_partMutex);
    if (s_partName != name) {
        s_partName.clear();
        if (!readDiscSetFile(path, s_partBytes))
            return false;
        s_partName = name;
    }
    out.assign(s_partBytes.begin() + std::ptrdiff_t(offset), s_partBytes.begin() + std::ptrdiff_t(offset + size));
    return true;
}

bool discSetHas(const std::string& path)
{
    const std::string name = relativeName(path);
    return !name.empty() && (s_files.count(name) != 0 || s_folders.count(name + "/") != 0);
}

std::vector<std::string> discSetFolderEntries(const std::string& path)
{
    std::vector<std::string> names;
    if (!s_open)
        return names;
    const std::string full = normal(path);
    if (full.compare(0, s_folder.size(), s_folder) != 0 && full + "/" != s_folder)
        return names;
    std::string prefix = full.size() > s_folder.size() ? full.substr(s_folder.size()) : std::string();
    if (!prefix.empty() && prefix.back() != '/')
        prefix += '/';
    std::set<std::string> found;
    auto take = [&](const std::string& name) {
        if (name.compare(0, prefix.size(), prefix) != 0 || name.size() == prefix.size())
            return;
        const std::string rest = name.substr(prefix.size());
        found.insert(rest.substr(0, rest.find('/')));
    };
    for (const auto& file : s_files)
        take(file.first);
    for (const std::string& folder : s_folders)
        take(folder.substr(0, folder.size() - 1));
    names.assign(found.begin(), found.end());
    return names;
}

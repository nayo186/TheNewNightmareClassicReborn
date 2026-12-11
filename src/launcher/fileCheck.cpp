#include "fileCheck.h"

#include "discSet.h"
#include "gamePath.h"
#include "knownFiles.h"
#include "userData.h"

#include <zlib.h>

#include <algorithm>
#include <cctype>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::thread s_thread;
std::atomic<bool> s_stop{ false };
std::atomic<bool> s_finished{ true };
std::atomic<int> s_done{ 0 };
std::atomic<int> s_total{ 0 };
std::atomic<bool> s_reading{ false };
std::mutex s_mutex;  // guards s_result
FileCheckState s_result;

const char* const kCacheFile = "fileCheck.cfg";

// What was read before: by name, its size, date and CRC
struct CacheEntry {
    uint64_t size = 0;
    long long date = 0;
    uint32_t crc = 0;
};

std::map<std::string, CacheEntry> loadCache(const std::string& folder)
{
    std::map<std::string, CacheEntry> cache;
    std::istringstream in(readUserText(kCacheFile));
    std::string line;
    if (!std::getline(in, line) || line != "folder=" + folder)
        return cache;  // of another folder: read again
    while (std::getline(in, line)) {
        const size_t a = line.find('|'), b = line.find('|', a + 1), c = line.find('|', b + 1);
        if (c == std::string::npos)
            continue;
        CacheEntry entry;
        entry.size = std::strtoull(line.c_str() + a + 1, nullptr, 10);
        entry.date = std::strtoll(line.c_str() + b + 1, nullptr, 10);
        entry.crc = uint32_t(std::strtoul(line.c_str() + c + 1, nullptr, 16));
        cache[line.substr(0, a)] = entry;
    }
    return cache;
}

void saveCache(const std::string& folder, const std::map<std::string, CacheEntry>& cache)
{
    std::ostringstream out;
    out << "folder=" << folder << "\n";
    char crc[16];
    for (const auto& [name, entry] : cache) {
        std::snprintf(crc, sizeof(crc), "%08X", entry.crc);
        out << name << "|" << entry.size << "|" << entry.date << "|" << crc << "\n";
    }
    writeUserText(kCacheFile, out.str());
}

uint32_t fileCrc(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    std::vector<char> block(1 << 20);
    uLong crc = crc32(0, nullptr, 0);
    while (in) {
        in.read(block.data(), std::streamsize(block.size()));
        const std::streamsize got = in.gcount();
        if (got <= 0)
            break;
        crc = crc32(crc, reinterpret_cast<const Bytef*>(block.data()), uInt(got));
    }
    return uint32_t(crc);
}

// GOG's installation: its goggame-1207658874.info names its language
bool gogLanguage(const fs::path& folder, EditionLanguage& language)
{
    std::ifstream in(folder / "goggame-1207658874.info", std::ios::binary);
    if (!in)
        return false;
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    language = text.find("\"en-US\"") != std::string::npos   ? EditionLanguage::English
               : text.find("\"es-ES\"") != std::string::npos ? EditionLanguage::Spanish
               : text.find("\"fr-FR\"") != std::string::npos ? EditionLanguage::French
                                                             : EditionLanguage::Unknown;
    return true;
}

// The Russian edition's alone4.exe (the English one's size): its first
// text after "\MENU\MENU2" in Cyrillic letters (Windows-1251)
bool russianExecutable(const std::vector<uint8_t>& exe)
{
    static const char kMark[] = "\\MENU\\MENU2";
    const auto at = std::search(exe.begin(), exe.end(), kMark, kMark + sizeof(kMark) - 1);
    if (at == exe.end())
        return false;
    auto letter = at + (sizeof(kMark) - 1);
    while (letter != exe.end() && *letter == 0)
        letter++;
    return letter != exe.end() && *letter >= 0xC0;
}

// The Portuguese edition's alone4.exe (the Spanish one's size): its first text
// after "\\MENU\\MENU2" is "Sair" ("Salir" in the Spanish one)
bool portugueseExecutable(const std::vector<uint8_t>& exe)
{
    static const char kMark[] = "\\MENU\\MENU2\0Sair\0";
    return std::search(exe.begin(), exe.end(), kMark, kMark + sizeof(kMark) - 1) != exe.end();
}

// The game's CD images: their language by their alone4.exe, and only that
// the files the same in every edition are there (nothing to compare with)
void checkDiscs(const std::string& folderName)
{
    FileCheckState result;
    result.discs = true;
    std::vector<uint8_t> exe;
    readDiscSetFile(folderName + "/alone4.exe", exe);
    result.language = russianExecutable(exe)      ? EditionLanguage::Russian
                      : portugueseExecutable(exe) ? EditionLanguage::Portuguese
                      : exe.size() == 1007616 ? EditionLanguage::English
                      : exe.size() == 1036288 ? EditionLanguage::Spanish
                      : exe.size() == 1011712 ? EditionLanguage::French
                                              : EditionLanguage::Unknown;
    size_t count = 0;
    const KnownFile* files = knownFiles(count);
    std::set<std::string> names;
    for (size_t k = 0; k < count; k++)
        if (files[k].editions == kEveryEdition)
            names.insert(files[k].name);
    s_total = int(names.size());
    for (const std::string& name : names) {
        if (s_stop)
            return;
        if (!discSetHas(folderName + "/" + name))
            result.missing.push_back(name);
        s_done++;
    }
    std::lock_guard<std::mutex> lock(s_mutex);
    s_result = result;
    s_finished = true;
}

// Steam's installation: the file its installer leaves (259190 is the game's
// number on Steam), or a folder inside a Steam library
bool steamFolder(const std::string& folderName)
{
    std::error_code error;
    if (fs::exists(fs::u8path(folderName) / "259190c_install.vdf", error))
        return true;
    std::string path = folderName;
    for (char& c : path)
        c = c == '\\' ? '/' : char(std::tolower(static_cast<unsigned char>(c)));
    return path.find("/steamapps/common/") != std::string::npos;
}

void check(const std::string& folderName)
{
    const fs::path folder = fs::u8path(folderName);
    std::error_code error;
    if (!fs::exists(fs::u8path(gamePath(folderName + "/alone4.exe")), error) && openDiscSet(folderName)) {
        checkDiscs(folderName);
        return;
    }
    FileCheckState result;
    result.gog = gogLanguage(folder, result.language);
    result.steam = !result.gog && steamFolder(folderName);
    if (result.language == EditionLanguage::Unknown) {
        // Not GOG (or a language it does not say): by its alone4.exe
        const uintmax_t size = fs::file_size(fs::u8path(gamePath(folderName + "/alone4.exe")), error);
        std::vector<uint8_t> exe;
        if (!error && (size == 1007616 || size == 1036288)) {
            std::ifstream in(fs::u8path(gamePath(folderName + "/alone4.exe")), std::ios::binary);
            exe.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        result.language = error ? EditionLanguage::Unknown
                          : russianExecutable(exe) ? EditionLanguage::Russian
                          : portugueseExecutable(exe) ? EditionLanguage::Portuguese
                          : size == 1007616 ? EditionLanguage::English
                          : size == 1036288 ? EditionLanguage::Spanish
                          : size == 1011712 ? EditionLanguage::French
                                            : EditionLanguage::Unknown;
    }
    const int edition = result.steam                                  ? kSteam
                        : result.language == EditionLanguage::English ? kEnglish
                        : result.language == EditionLanguage::Spanish ? kSpanish
                        : result.language == EditionLanguage::French  ? kFrench
                        : result.language == EditionLanguage::Portuguese ? kPortuguese
                                                                   : 0;
    // What to read: the edition's files; for one not known, the files that
    // are the same in every edition, and only that the others are there
    size_t count = 0;
    const KnownFile* files = knownFiles(count);
    std::vector<const KnownFile*> toRead;
    std::set<std::string> onlyThere;
    for (size_t k = 0; k < count; k++) {
        const KnownFile& file = files[k];
        if (edition != 0 ? (file.editions & edition) != 0 : file.editions == kEveryEdition)
            toRead.push_back(&file);
        else if (edition == 0 && (file.editions & kEnglish))
            onlyThere.insert(file.name);  // (not the Portuguese voices' own names)
    }
    s_total = int(toRead.size() + onlyThere.size());
    std::map<std::string, CacheEntry> cache = loadCache(folderName);
    for (const KnownFile* file : toRead) {
        if (s_stop) {
            saveCache(folderName, cache);  // what was read is kept for the next time
            return;
        }
        const fs::path path = fs::u8path(gamePath(folderName + "/" + file->name));
        const uintmax_t size = fs::file_size(path, error);
        if (error)
            result.missing.push_back(file->name);
        else if (size != file->size)
            result.different.push_back(file->name);
        else {
            const long long date = (long long)fs::last_write_time(path, error).time_since_epoch().count();
            auto at = cache.find(file->name);
            uint32_t crc;
            if (at != cache.end() && at->second.size == size && at->second.date == date)
                crc = at->second.crc;
            else {
                s_reading = true;
                crc = fileCrc(path);
                cache[file->name] = { size, date, crc };
            }
            if (crc != file->crc)
                result.different.push_back(file->name);
        }
        s_done++;
    }
    for (const std::string& name : onlyThere) {
        if (s_stop)
            return;
        if (!fs::exists(fs::u8path(gamePath(folderName + "/" + name)), error))
            result.missing.push_back(name);
        s_done++;
    }
    saveCache(folderName, cache);
    std::lock_guard<std::mutex> lock(s_mutex);
    s_result = result;
    s_finished = true;
}

}  // namespace

void stopFileCheck()
{
    s_stop = true;
    if (s_thread.joinable())
        s_thread.join();
    s_finished = true;
}

void startFileCheck(const std::string& folder)
{
    stopFileCheck();
    s_stop = false;
    s_finished = false;
    s_done = 0;
    s_total = 0;
    s_reading = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_result = FileCheckState();
    }
    s_thread = std::thread([folder] { check(folder); });
}

FileCheckState fileCheckState()
{
    FileCheckState state;
    if (s_finished) {
        std::lock_guard<std::mutex> lock(s_mutex);
        state = s_result;
    }
    state.finished = s_finished;
    state.done = s_done;
    state.total = s_total;
    state.reading = s_reading;
    return state;
}

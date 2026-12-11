#include "gameTexts.h"

#include "dataFile.h"
#include "gameExecutable.h"
#include "languagePack.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>

namespace {

// The texts of the English executable, in their order after "\MENU\MENU2"
const char* const kEnglishExeTexts[] = {
    "Quit", "Quit", "/", "copeland", "???", "visual", "name", "Confirm Quit", "Continue Playing", "%s,%s", "%s",
    "Configure Controls",
    "FORWARDS/UP", "...", "BACKWARDS/DOWN", "...", "LEFT", "...", "RIGHT", "...", "ACTION/FIRE", "...",
    "FLASHLIGHT", "...", "RUN", "...", "INVENTORY", "...", "MAP", "...", "RADIO", "...", "FREELOOK", "...",
    "AIM", "...",
    "Restore Defaults", "\\MENU\\MIRE", "\\MENU\\SELECT2", "No savegames were found", "Press ENTER to continue",
    "Select a savegame", "[Quicksave]",
};
constexpr size_t kExeTextCount = sizeof(kEnglishExeTexts) / sizeof(kEnglishExeTexts[0]);
constexpr size_t kMireText = 37;  // "\MENU\MIRE": checks that the list was read right

struct EditionTexts {
    GameLanguage language = GameLanguage::English;
    std::vector<std::string> locale;                     // Provider\locale (translated editions)
    std::map<std::string, std::vector<int>> fileTexts;  // file path (lower case) -> locale numbers
    std::vector<std::string> exeTexts;
};

std::mutex s_mutex;
std::map<std::string, EditionTexts> s_editions;

std::string lower(std::string s)
{
    for (char& c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The path as the executable's table has it: "\levels\1\carnby01"
std::string tablePath(const std::string& relativePath)
{
    std::string path = lower(relativePath);
    std::replace(path.begin(), path.end(), '/', '\\');
    const size_t name = path.find_last_of('\\');
    const size_t dot = path.find('.', name == std::string::npos ? 0 : name);
    if (dot != std::string::npos)
        path.resize(dot);
    return path.empty() || path[0] != '\\' ? "\\" + path : path;
}

GameLanguage readLanguage(const std::filesystem::path& folder, size_t exeSize)
{
    // With a language pack, its alone4.exe says it (GOG's file is the
    // installation's)
    std::ifstream in;
    if (languagePackPath().empty())
        in.open(folder / "goggame-1207658874.info", std::ios::binary);
    if (in) {
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (text.find("\"es-ES\"") != std::string::npos)
            return GameLanguage::Spanish;
        if (text.find("\"fr-FR\"") != std::string::npos)
            return GameLanguage::French;
        if (text.find("\"en-US\"") != std::string::npos)
            return GameLanguage::English;
    }
    return exeSize == 1036288   ? GameLanguage::Spanish
           : exeSize == 1011712 ? GameLanguage::French
                                : GameLanguage::English;
}

// Provider\locale (FUN_004aa0f8): 1, 2000, the number of texts, a u32 per
// text (where it starts, in letters after the list) and the texts in UTF-16
// ending with 0; the game keeps the low byte of each letter and skips the
// '\r' (FUN_004aa2d8)
std::vector<std::string> readLocale(const std::filesystem::path& folder)
{
    std::vector<uint8_t> d;
    std::vector<std::string> texts;
    if (!readDataFile((folder / "Provider" / "locale").string(), d) || d.size() < 12)
        return texts;
    auto u32 = [&](size_t at) {
        return at + 4 <= d.size() ? uint32_t(d[at]) | uint32_t(d[at + 1]) << 8 | uint32_t(d[at + 2]) << 16
                                        | uint32_t(d[at + 3]) << 24
                                  : 0u;
    };
    const uint32_t count = u32(8);
    const size_t start = 12 + 4 * size_t(count);
    if (count == 0 || start > d.size())
        return texts;
    for (uint32_t k = 0; k < count; k++) {
        std::string text;
        for (size_t at = start + 2 * size_t(u32(12 + 4 * size_t(k))); at + 2 <= d.size(); at += 2) {
            const uint16_t letter = uint16_t(d[at] | d[at + 1] << 8);
            if (letter == 0)
                break;
            if (letter != '\r')
                text += char(letter & 0xFF);
        }
        texts.push_back(text);
    }
    return texts;
}

// The table of the executable that gives each file's texts in locale
// (0x4F8888 in the Spanish one): 8 bytes a file, the address of its path
// (the first one "\book\docplate") and of its list of numbers ending with -1
std::map<std::string, std::vector<int>> readFileTexts(const Executable& exe)
{
    std::map<std::string, std::vector<int>> files;
    const size_t first = exe.findText("\\book\\docplate");
    const size_t table = first ? exe.findValue(exe.address(first)) : 0;
    if (table == 0)
        return files;
    for (size_t at = table;; at += 8) {
        const std::string path = exe.text(exe.u32(at));
        size_t list = exe.place(exe.u32(at + 4));
        if (path.empty() || path[0] != '\\' || list == 0)
            break;
        std::vector<int>& numbers = files[lower(path)];
        for (; numbers.size() < 4096; list += 4) {
            const int32_t n = int32_t(exe.u32(list));
            if (n == -1)
                break;
            numbers.push_back(n);
        }
    }
    return files;
}

// The executable's own texts after "\MENU\MENU2" (each padded with zeros to
// 4 bytes); empty if they are not as expected
std::vector<std::string> readExeTexts(const std::vector<uint8_t>& d, const Executable& exe)
{
    std::vector<std::string> texts;
    size_t at = exe.findText("\\MENU\\MENU2");
    if (at == 0)
        return texts;
    at += 12;
    while (texts.size() < kExeTextCount && at < d.size()) {
        while (at < d.size() && d[at] == 0)
            at++;
        std::string text;
        while (at < d.size() && d[at] != 0 && text.size() < 256)
            text += char(d[at++]);
        texts.push_back(text);
    }
    if (texts.size() != kExeTextCount || texts[kMireText] != kEnglishExeTexts[kMireText])
        texts.clear();
    return texts;
}

EditionTexts& edition(const std::string& dataFolder)
{
    const auto found = s_editions.find(dataFolder);
    if (found != s_editions.end())
        return found->second;
    EditionTexts& e = s_editions[dataFolder];
    const std::filesystem::path folder(dataFolder);
    std::vector<uint8_t> d;
    readDataFile((folder / "alone4.exe").string(), d);
    e.language = readLanguage(folder, d.size());
    const Executable exe(d);
    if (!exe.good())
        return e;
    e.exeTexts = readExeTexts(d, exe);
    // The Russian edition's alone4.exe has the English one's size: its
    // texts are in Windows-1251 (the first, "Exit", all Cyrillic letters)
    if (e.language == GameLanguage::English && !e.exeTexts.empty() && !e.exeTexts[0].empty()
        && std::all_of(e.exeTexts[0].begin(), e.exeTexts[0].end(), [](char c) { return uint8_t(c) >= 0xC0; }))
        e.language = GameLanguage::Russian;
    // The Portuguese one has the Spanish one's size: its first text is "Sair"
    if (!e.exeTexts.empty() && e.exeTexts[0] == "Sair")
        e.language = GameLanguage::Portuguese;
    // Only an executable that reads Provider\locale shows its texts
    const char kLocale[] = "Provider\\locale";
    if (std::search(d.begin(), d.end(), kLocale, kLocale + sizeof(kLocale) - 1) != d.end()) {
        e.locale = readLocale(folder);
        if (!e.locale.empty())
            e.fileTexts = readFileTexts(exe);
    }
    return e;
}

} // namespace

GameLanguage gameLanguage(const std::string& dataFolder)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return edition(dataFolder).language;
}

void localizeTexts(const std::string& dataFolder, const std::string& relativePath, std::vector<std::string>& texts)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    const EditionTexts& e = edition(dataFolder);
    if (e.fileTexts.empty())
        return;
    const auto found = e.fileTexts.find(tablePath(relativePath));
    if (found == e.fileTexts.end())
        return;
    // Text k becomes locale's text of the k-th number (FUN_004a9ff7)
    for (size_t k = 0; k < texts.size() && k < found->second.size(); k++) {
        const int n = found->second[k];
        if (n >= 0 && size_t(n) < e.locale.size())
            texts[k] = e.locale[size_t(n)];
    }
}

std::string exeText(const std::string& dataFolder, ExeText text)
{
    std::lock_guard<std::mutex> lock(s_mutex);
    const EditionTexts& e = edition(dataFolder);
    const size_t k = size_t(text);
    return k < e.exeTexts.size() ? e.exeTexts[k] : std::string(k < kExeTextCount ? kEnglishExeTexts[k] : "");
}

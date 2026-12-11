#include "gameFolder.h"

#include "discSet.h"
#include "userData.h"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

std::string programFolder()
{
    const char* base = SDL_GetBasePath();
    return base ? std::string(base) : std::string();
}

std::string portableGameFolder()
{
    const std::string folder = userDataFolder();
    return folder.empty() ? std::string() : folder + "Game";
}

bool hasGame(const std::string& folder)
{
    std::error_code error;
    return !folder.empty()
           && (std::filesystem::is_directory(std::filesystem::u8path(folder) / "levels", error)
               || folderHasGameDiscs(folder));
}

std::string gogGameFolder()
{
#ifdef _WIN32
    const char* keys[] = { "SOFTWARE\\WOW6432Node\\GOG.com\\Games\\1207658874", "SOFTWARE\\GOG.com\\Games\\1207658874" };
    for (const char* key : keys) {
        char path[1024] = {};
        DWORD size = sizeof(path);
        if (RegGetValueA(HKEY_LOCAL_MACHINE, key, "path", RRF_RT_REG_SZ, nullptr, path, &size) == ERROR_SUCCESS)
            return path;
    }
#endif
    return {};
}

namespace {

// The values of a key in a Steam .vdf/.acf file ("key"   "value"), with
// their \\ made single
std::vector<std::string> vdfValues(const std::filesystem::path& file, const std::string& key)
{
    std::vector<std::string> values;
    std::ifstream in(file);
    std::string line;
    const std::string quoted = "\"" + key + "\"";
    while (std::getline(in, line)) {
        const size_t at = line.find(quoted);
        if (at == std::string::npos)
            continue;
        const size_t open = line.find('"', at + quoted.size());
        const size_t close = open == std::string::npos ? open : line.find('"', open + 1);
        if (close == std::string::npos)
            continue;
        std::string value;
        const std::string raw = line.substr(open + 1, close - open - 1);
        for (size_t k = 0; k < raw.size(); k++) {
            if (raw[k] == '\\' && k + 1 < raw.size() && raw[k + 1] == '\\')
                k++;
            value += raw[k];
        }
        values.push_back(value);
    }
    return values;
}

} // namespace

std::string steamGameFolder()
{
    namespace fs = std::filesystem;
    std::error_code error;
    std::vector<std::string> steams;
#ifdef _WIN32
    // Steam's own uninstall entry for the game says where it is
    const char* uninstall[] = { "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App 259190",
                                "SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App 259190" };
    for (const char* key : uninstall) {
        char path[1024] = {};
        DWORD size = sizeof(path);
        if (RegGetValueA(HKEY_LOCAL_MACHINE, key, "InstallLocation", RRF_RT_REG_SZ, nullptr, path, &size) == ERROR_SUCCESS
            && fs::is_directory(fs::u8path(path) / "levels", error))
            return path;
    }
    char path[1024] = {};
    DWORD size = sizeof(path);
    if (RegGetValueA(HKEY_CURRENT_USER, "SOFTWARE\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, nullptr, path, &size)
        == ERROR_SUCCESS)
        steams.push_back(path);
    size = sizeof(path);
    if (RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Valve\\Steam", "InstallPath", RRF_RT_REG_SZ, nullptr,
                     path, &size)
        == ERROR_SUCCESS)
        steams.push_back(path);
#elif !defined(__ANDROID__)
    if (const char* home = std::getenv("HOME")) {
        steams.push_back(std::string(home) + "/.steam/steam");
        steams.push_back(std::string(home) + "/.local/share/Steam");
        steams.push_back(std::string(home) + "/Library/Application Support/Steam");
    }
#endif
    // Each Steam's libraries (itself among them), and the game's manifest in one
    for (const std::string& steam : steams) {
        std::vector<std::string> libraries = vdfValues(fs::u8path(steam) / "steamapps" / "libraryfolders.vdf", "path");
        libraries.insert(libraries.begin(), steam);
        for (const std::string& library : libraries) {
            const fs::path apps = fs::u8path(library) / "steamapps";
            const std::vector<std::string> folder = vdfValues(apps / "appmanifest_259190.acf", "installdir");
            if (folder.empty())
                continue;
            const fs::path game = (apps / "common" / fs::u8path(folder[0])).make_preferred();
            if (fs::is_directory(game / "levels", error)) {
                const auto text = game.u8string();
                return std::string(text.begin(), text.end());
            }
        }
    }
    return {};
}

namespace {

struct Answer {
    bool done = false;
    std::string folder;
};

void SDLCALL chosen(void* userdata, const char* const* files, int)
{
    Answer* answer = static_cast<Answer*>(userdata);
    if (files && files[0])
        answer->folder = files[0];
    answer->done = true;
}

} // namespace

std::string askForGameFolder(const std::string& title)
{
    Answer answer;
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, title.c_str());
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFOLDER, chosen, &answer, props);
    // The window answers through the events
    while (!answer.done) {
        SDL_Event event;
        while (SDL_PollEvent(&event))
            if (event.type == SDL_EVENT_QUIT)
                answer.done = true;
        SDL_Delay(10);
    }
    SDL_DestroyProperties(props);
    return answer.folder;
}

#include "gameFolder.h"

#include "discSet.h"
#include "userData.h"

#include <SDL3/SDL.h>

#include <filesystem>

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

// Launcher.exe: the window that comes before the game. It finds the game's
// folder (the portable package's UserData\Game, the one chosen before, GOG's
// installation, or one chosen with Browse...), checks its files against
// GOG's (fileCheck.h) and starts NewNightmare.exe with it. The game's own
// options (video, sound, controls) are inside the game. Its texts in
// English, Spanish and French (launcherText.h); what it keeps goes to
// UserData\launcher.ini. It never writes in the game's folder.
// On Android it is part of the game's program (launcherMain.h): Import game...
// copies the game into the app (androidJava.h) and Play goes on into the game.

#include "fileCheck.h"
#include "folderDialog.h"
#include "gameFolder.h"
#include "launcherAssets.h"
#include "launcherText.h"
#include "texturePackDownload.h"
#include "updater.h"
#include "userData.h"

#if defined(__ANDROID__)
#include "androidJava.h"
#include "launcherMain.h"
#endif

#include <SDL3/SDL.h>
#if !defined(__ANDROID__)
#include <SDL3/SDL_main.h>
#endif

#ifdef _WIN32
// From user32 (windows.h is left out: its macros clash with names here)
extern "C" __declspec(dllimport) int __stdcall AllowSetForegroundWindow(unsigned long processId);
#endif

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

// Its own copy, private to this file (on Android the game's
// platform/pictureFile.cpp, with its own, is in the same library)
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#include "stb_image.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace {

const char* const kWindowTitle = "Alone in the Dark: The New Nightmare \xE2\x80\x93 Classic Reborn";
const char* const kSettingsFile = "launcher.ini";

// The design's size, in units (pixels at 100 % of Windows' scaling)
constexpr float kWidth = 1100, kHeight = 700;

// Colours
const ImU32 kBackground = IM_COL32(14, 16, 22, 255);
const ImU32 kAmber = IM_COL32(232, 160, 60, 255);
const ImU32 kAmberDark = IM_COL32(200, 120, 40, 255);
const ImU32 kText = IM_COL32(235, 230, 220, 255);
const ImU32 kDim = IM_COL32(150, 155, 165, 255);
const ImU32 kPanel = IM_COL32(24, 27, 36, 240);
const ImU32 kPanelBorder = IM_COL32(60, 64, 78, 255);
const ImU32 kButton = IM_COL32(34, 38, 48, 235);
const ImU32 kButtonHover = IM_COL32(48, 53, 66, 245);
const ImU32 kButtonBorder = IM_COL32(80, 85, 100, 255);
const ImU32 kGreen = IM_COL32(90, 200, 110, 255);
const ImU32 kRed = IM_COL32(220, 80, 70, 255);

struct Picture {
    SDL_Texture* texture = nullptr;
    float width = 0, height = 0;
};

struct Fonts {
    ImFont* small = nullptr;     // 13
    ImFont* normal = nullptr;    // 14
    ImFont* bold = nullptr;      // 15
    ImFont* button = nullptr;    // 18
    ImFont* title = nullptr;     // 34, Georgia where Windows has it
    ImFont* subtitle = nullptr;  // 26
};

// What a panel over the screen shows
enum class Panel { None, Warning, About, Update, Pack, Import };

struct Launcher {
    LauncherLanguage language = LauncherLanguage::English;
    std::string folder;  // the game's (UTF-8); "" if not found
    std::string gameLanguage;  // a pack of UserData\Languages ("French"); "" for the edition's own
    bool playAsked = false;  // Play pressed while the files were checked
    Panel panel = Panel::None;
    uint64_t checkStarted = 0;
    bool quit = false;
    bool played = false;  // Android: Play pressed, the game comes next
};

// The folder chosen with Browse... (SDL may answer from another thread)
std::mutex s_chosenMutex;
std::string s_chosen;
bool s_hasChosen = false;

void SDLCALL folderChosen(void*, const char* const* files, int)
{
    std::lock_guard<std::mutex> lock(s_chosenMutex);
    s_chosen = files && files[0] ? files[0] : "";
    s_hasChosen = files && files[0];
}

void loadSettings(Launcher& l)
{
    l.language = systemLanguage();
    std::istringstream in(readUserText(kSettingsFile));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.rfind("language=", 0) == 0)
            l.language = LauncherLanguage(std::clamp(std::atoi(line.c_str() + 9), 0, 4));
        else if (line.rfind("game=", 0) == 0)
            l.folder = line.substr(5);
        else if (line.rfind("gameLanguage=", 0) == 0)
            l.gameLanguage = line.substr(13);
    }
}

void saveSettings(const Launcher& l)
{
    writeUserText(kSettingsFile, "language=" + std::to_string(int(l.language)) + "\ngame=" + l.folder
                                     + "\ngameLanguage=" + l.gameLanguage + "\n");
}

// The language packs of UserData\Languages (their names: "French" for
// French.language), in order
std::vector<std::string> languagePacks()
{
    std::vector<std::string> names;
    std::error_code error;
    for (std::filesystem::directory_iterator it(std::filesystem::u8path(userDataFolder() + "Languages"), error), end; !error && it != end;
         it.increment(error)) {
        std::string extension = it->path().extension().u8string();
        for (char& c : extension)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (extension == ".language" && it->is_regular_file(error))
            names.push_back(it->path().stem().u8string());
    }
    std::sort(names.begin(), names.end());
    return names;
}

// The chosen pack if it is still there ("" for the edition's own)
std::string chosenPack(const Launcher& l)
{
    const std::vector<std::string> packs = languagePacks();
    return std::find(packs.begin(), packs.end(), l.gameLanguage) != packs.end() ? l.gameLanguage : std::string();
}

const char* text(const Launcher& l, LauncherText t)
{
    return launcherText(l.language, t);
}

void startCheck(Launcher& l)
{
    l.checkStarted = SDL_GetTicks();
    startFileCheck(l.folder);
}

Picture loadPicture(SDL_Renderer* renderer, const char* name)
{
    Picture picture;
    const LauncherAsset asset = launcherAsset(name);
    int width = 0, height = 0, channels = 0;
    unsigned char* pixels = asset.data ? stbi_load_from_memory(asset.data, int(asset.size), &width, &height, &channels, 4)
                                       : nullptr;
    if (!pixels)
        return picture;
    picture.texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, width, height);
    if (picture.texture) {
        SDL_UpdateTexture(picture.texture, nullptr, pixels, width * 4);
        SDL_SetTextureScaleMode(picture.texture, SDL_SCALEMODE_LINEAR);
        picture.width = float(width);
        picture.height = float(height);
    }
    stbi_image_free(pixels);
    return picture;
}

ImFont* addFont(const char* name, float size)
{
    const LauncherAsset asset = launcherAsset(name);
    if (!asset.data)
        return nullptr;
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;  // compiled in
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x0400, 0x045F, 0x2013, 0x2014, 0x2026, 0x2026,
                                      0x2190, 0x2192, 0 };
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(asset.data), int(asset.size), size,
                                                      &config, ranges);
}

ImFont* addGeorgia(float size, ImFont* otherwise)
{
    const char* path = "C:\\Windows\\Fonts\\georgiab.ttf";
    std::error_code error;
    if (!std::filesystem::exists(path, error))
        return otherwise;
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x0400, 0x045F, 0 };
    ImFont* font = ImGui::GetIO().Fonts->AddFontFromFileTTF(path, size, nullptr, ranges);
    return font ? font : otherwise;
}

Fonts loadFonts(float scale)
{
    Fonts f;
    f.normal = addFont("Inter-Regular.ttf", 14 * scale);  // the first: ImGui's own
    f.small = addFont("Inter-Regular.ttf", 13 * scale);
    f.bold = addFont("Inter-SemiBold.ttf", 15 * scale);
    f.button = addFont("Inter-SemiBold.ttf", 18 * scale);
    f.title = addGeorgia(34 * scale, addFont("Inter-SemiBold.ttf", 34 * scale));
    f.subtitle = addGeorgia(26 * scale, addFont("Inter-SemiBold.ttf", 26 * scale));
    return f;
}

// --- Drawing, in units of the design (U) ------------------------------------

float s_scale = 1;
ImVec2 s_origin(0, 0);  // where the design starts in the window (Android: centred)
// A phone held upright (Android): the screen laid out as a column of this
// size (units); 0 for the design across
float s_columnWidth = 0, s_columnHeight = 0;
ImVec2 U(float x, float y)
{
    return ImVec2(s_origin.x + x * s_scale, s_origin.y + y * s_scale);
}

void textAt(ImFont* font, float x, float y, ImU32 colour, const char* t)
{
    ImGui::GetWindowDrawList()->AddText(font, font->FontSize, U(x, y), colour, t);
}

float textWidth(ImFont* font, const char* t)
{
    return font->CalcTextSizeA(font->FontSize, FLT_MAX, 0, t).x / s_scale;
}

// Text broken into lines of that width; its height
float wrappedText(ImFont* font, float x, float y, float width, ImU32 colour, const char* t)
{
    ImGui::GetWindowDrawList()->AddText(font, font->FontSize, U(x, y), colour, t, nullptr, width * s_scale);
    return font->CalcTextSizeA(font->FontSize, FLT_MAX, width * s_scale, t).y / s_scale;
}

// A button of the design; true when pressed. The big one (primary) with the
// play sign
bool button(const char* id, float x0, float y0, float x1, float y1, ImFont* font, const char* label, bool primary,
            bool enabled = true)
{
    ImGui::SetCursorScreenPos(U(x0, y0));
    ImGui::PushID(id);
    const bool pressed = ImGui::InvisibleButton("b", U(x1 - x0, y1 - y0)) && enabled;
    const bool hovered = ImGui::IsItemHovered() && enabled;
    ImGui::PopID();
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float r = (primary ? 10 : 8) * s_scale;
    if (primary) {
        const ImU32 fill = !enabled ? IM_COL32(90, 70, 50, 255) : hovered ? IM_COL32(220, 140, 55, 255) : kAmberDark;
        d->AddRectFilled(U(x0, y0), U(x1, y1), fill, r);
        d->AddRect(U(x0, y0), U(x1, y1), enabled ? kAmber : IM_COL32(110, 90, 70, 255), r, 0, 2 * s_scale);
    } else {
        d->AddRectFilled(U(x0, y0), U(x1, y1), hovered ? kButtonHover : kButton, r);
        d->AddRect(U(x0, y0), U(x1, y1), kButtonBorder, r, 0, s_scale);
    }
    const float w = textWidth(font, label), h = font->FontSize / s_scale;
    float x = (x0 + x1) / 2 - w / 2;
    const float y = (y0 + y1) / 2 - h / 2;
    const ImU32 colour = enabled ? (primary ? IM_COL32(255, 255, 255, 255) : kText) : kDim;
    if (primary) {
        x += 10;
        const float cy = y + h / 2;
        d->AddTriangleFilled(U(x - 26, cy - 8), U(x - 26, cy + 8), U(x - 12, cy), colour);
    }
    textAt(font, x, y, colour, label);
    return pressed;
}

// A button of the bottom bar, as wide as its text, ending at right, its top
// at y; its left edge
float barButton(const char* id, float right, float y, ImFont* font, const char* label, bool& pressed)
{
    const float left = right - textWidth(font, label) - 32;
    pressed = button(id, left, y, right, y + 36, font, label, false);
    return left;
}

void drawPicture(const Picture& p, float x0, float y0, float x1, float y1, float rounding = 0)
{
    if (!p.texture)
        return;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImTextureID id = ImTextureID(intptr_t(p.texture));
    if (rounding > 0)
        d->AddImageRounded(id, U(x0, y0), U(x1, y1), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, rounding * s_scale);
    else
        d->AddImage(id, U(x0, y0), U(x1, y1));
}

// A panel in the middle, over the screen darkened
void panelBox(float x0, float y0, float x1, float y1)
{
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, IM_COL32(0, 0, 0, 150));
    d->AddRectFilled(U(x0, y0), U(x1, y1), IM_COL32(26, 30, 40, 250), 12 * s_scale);
    d->AddRect(U(x0, y0), U(x1, y1), kButtonBorder, 12 * s_scale, 0, s_scale);
}

const char* languageOfGame(const Launcher& l, EditionLanguage language)
{
    switch (language) {
    case EditionLanguage::English: return text(l, LauncherText::LanguageEnglish);
    case EditionLanguage::Spanish: return text(l, LauncherText::LanguageSpanish);
    case EditionLanguage::French: return text(l, LauncherText::LanguageFrench);
    case EditionLanguage::Russian: return text(l, LauncherText::LanguageRussian);
    case EditionLanguage::Portuguese: return text(l, LauncherText::LanguagePortuguese);
    default: return text(l, LauncherText::LanguageUnknown);
    }
}

bool hasProblems(const FileCheckState& state)
{
    return !state.missing.empty() || !state.different.empty();
}

// The check is shown (and the screen waits) only while files are read and it
// takes more than a moment: with all of them known before, it is not seen
bool checkShown(const Launcher& l, const FileCheckState& state)
{
    return !state.finished && state.reading && SDL_GetTicks() - l.checkStarted > 300;
}

// Starts the game with the folder and closes the launcher
void play(Launcher& l)
{
#if defined(__ANDROID__)
    // The game runs in this same program once the launcher closes
    l.played = true;
    l.quit = true;
    return;
#endif
#ifdef _WIN32
    const std::string program = programFolder() + "NewNightmare.exe";
#else
    const std::string program = programFolder() + "NewNightmare";
#endif
    const std::string pack = chosenPack(l);
    const char* args[] = { program.c_str(), "--data", l.folder.c_str(), pack.empty() ? nullptr : "--language",
                           pack.c_str(), nullptr };
    // Without a console (the launcher has none): SDL's default, the
    // launcher's own, cannot be given and the game would not start
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_Process* process = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!process) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kWindowTitle, text(l, LauncherText::NotStarted), nullptr);
        return;
    }
#ifdef _WIN32
    // Windows lets a program come to the front only if the one in front
    // started it; the launcher closes now and the game shows its window a few
    // seconds later, so it gets the launcher's right to come to the front
    // (else it may stay behind and the pad does nothing until a click)
    AllowSetForegroundWindow(static_cast<unsigned long>(
        SDL_GetNumberProperty(SDL_GetProcessProperties(process), SDL_PROP_PROCESS_PID_NUMBER, 0)));
#endif
    SDL_DestroyProcess(process);  // it keeps running
    l.quit = true;
}

// The updates' panel: what the updater is doing, and Install / Not now when
// a newer version was found; once installed, Close closes the launcher
void drawUpdatePanel(Launcher& l, const Fonts& f)
{
    const UpdateState update = updaterState();
    const std::string latest = updaterLatestVersion();
    char line[512] = "";
    switch (update) {
    case UpdateState::Idle:
    case UpdateState::Checking: std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::UpdateChecking)); break;
    case UpdateState::UpToDate:
        std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateLatest), launcherVersion());
        break;
    case UpdateState::CheckFailed:
        std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::UpdateCheckFailed));
        break;
    case UpdateState::Available:
        std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateAvailable), latest.c_str(), launcherVersion());
        break;
    case UpdateState::Installing:
        std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateInstalling), latest.c_str());
        break;
    case UpdateState::Installed:
#if defined(__ANDROID__)
        std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateConfirm), latest.c_str());
#else
        std::snprintf(line, sizeof(line), text(l, LauncherText::UpdateDone), latest.c_str());
#endif
        break;
    case UpdateState::InstallFailed:
        std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::UpdateFailed));
        break;
    }
    panelBox(300, 230, 800, 450);
    textAt(f.bold, 330, 255, kText, text(l, LauncherText::UpdateTitle));
    const bool failed = update == UpdateState::CheckFailed || update == UpdateState::InstallFailed;
    wrappedText(f.normal, 330, 290, 440, failed ? kRed : kDim, line);
    if (update == UpdateState::Available) {
        if (button("install", 430, 400, 600, 436, f.normal, text(l, LauncherText::UpdateInstall), false))
            updaterStartInstall();
        if (button("later", 610, 400, 780, 436, f.normal, text(l, LauncherText::UpdateLater), false))
            l.panel = Panel::None;
    } else if (update == UpdateState::Installed) {
        // Android's installer replaces the app itself, once the player confirms
        if (button("done", 610, 400, 780, 436, f.normal, text(l, LauncherText::Close), false))
#if defined(__ANDROID__)
            l.panel = Panel::None;
#else
            l.quit = true;
#endif
    } else if (update != UpdateState::Checking && update != UpdateState::Installing) {
        if (button("close", 610, 400, 780, 436, f.normal, text(l, LauncherText::Close), false))
            l.panel = Panel::None;
    }
}

// The improved backgrounds: what they are, and download or remove them
void drawPackPanel(Launcher& l, const Fonts& f)
{
    const PackState state = texturePackState();
    char line[256] = "";
    ImU32 colour = kDim;
    switch (state) {
    case PackState::Missing:
        std::snprintf(line, sizeof(line), text(l, LauncherText::PackMissing), texturePackMegabytes());
        break;
    case PackState::Downloading:
        std::snprintf(line, sizeof(line), text(l, LauncherText::PackDownloading), texturePackProgress());
        break;
    case PackState::Installed:
        std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::PackInstalled));
        colour = kGreen;
        break;
    case PackState::Older:
        std::snprintf(line, sizeof(line), text(l, LauncherText::PackOlder), texturePackMegabytes());
        colour = kAmber;
        break;
    case PackState::Failed:
        std::snprintf(line, sizeof(line), "%s", text(l, LauncherText::PackFailed));
        colour = kRed;
        break;
    }
    panelBox(260, 190, 840, 500);
    textAt(f.bold, 290, 215, kText, text(l, LauncherText::PackTitle));
    wrappedText(f.normal, 290, 250, 520, kDim, text(l, LauncherText::PackText));
    textAt(f.normal, 290, 395, colour, line);
    if (state == PackState::Downloading) {
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(U(290, 425), U(810, 437), IM_COL32(50, 54, 66, 255), 6 * s_scale);
        d->AddRectFilled(U(290, 425), U(290 + 520 * texturePackProgress() / 100.0f, 437), kAmber, 6 * s_scale);
    } else if (state == PackState::Installed) {
        if (button("packRemove", 470, 450, 640, 486, f.normal, text(l, LauncherText::Remove), false))
            texturePackRemove();
    } else if (state == PackState::Older) {
        // The player chooses: the new one (the older goes when it arrives), or none
        if (button("packUpdate", 290, 450, 460, 486, f.normal, text(l, LauncherText::Update), false))
            texturePackStartDownload();
        if (button("packRemove", 470, 450, 640, 486, f.normal, text(l, LauncherText::Remove), false))
            texturePackRemove();
    } else if (button("packDownload", 470, 450, 640, 486, f.normal, text(l, LauncherText::Download), false))
        texturePackStartDownload();
    // Closing does not stop a download: it goes on while the launcher is open
    if (button("packClose", 650, 450, 810, 486, f.normal, text(l, LauncherText::Close), false))
        l.panel = Panel::None;
}

#if defined(__ANDROID__)
// Android: the game copied into the app from the folder the player picks;
// once done, the copy is the game's folder
void drawImportPanel(Launcher& l, const Fonts& f)
{
    const ImportProgress progress = androidImportProgress();
    if (progress.state == ImportState::Done) {
        if (hasGame(portableGameFolder())) {
            l.folder = portableGameFolder();
            saveSettings(l);
            startCheck(l);
        }
        l.panel = Panel::None;
        return;
    }
    if (progress.state == ImportState::Cancelled || progress.state == ImportState::Idle) {
        l.panel = Panel::None;
        return;
    }
    panelBox(300, 230, 800, 450);
    textAt(f.bold, 330, 255, kText, text(l, LauncherText::ImportTitle));
    if (progress.state == ImportState::Failed) {
        wrappedText(f.normal, 330, 290, 440, kRed, text(l, LauncherText::ImportFailed));
        if (button("importClose", 610, 400, 780, 436, f.normal, text(l, LauncherText::Close), false))
            l.panel = Panel::None;
        return;
    }
    if (progress.state == ImportState::Picking) {
        wrappedText(f.normal, 330, 290, 440, kDim, text(l, LauncherText::ImportPicking));
        return;
    }
    char line[128];
    std::snprintf(line, sizeof(line), text(l, LauncherText::ImportCopying), int(progress.copied / 1000000),
                  int(progress.total / 1000000));
    textAt(f.normal, 330, 300, kDim, line);
    const float done = progress.total > 0 ? float(progress.copied) / float(progress.total) : 0;
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(U(330, 340), U(770, 356), IM_COL32(50, 54, 66, 255), 8 * s_scale);
    if (done > 0)
        d->AddRectFilled(U(330, 340), U(330 + 440 * std::min(done, 1.0f), 356), kAmber, 8 * s_scale);
}
#endif

void drawScreen(Launcher& l, const Fonts& f, const Picture& cover, const Picture& banner, SDL_Window* window)
{
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, kBackground);
    // Upright (a phone): a column from the window's top left corner; the
    // panels, after it, keep the design's place in the middle
    const bool column = s_columnWidth > 0;
    const ImVec2 centred = s_origin;
    if (column)
        s_origin = ImVec2(0, 0);
    const float width = column ? s_columnWidth : kWidth;
    // The picture of GOG's page across the top, fading into the background
    const float bannerHeight = banner.width > 0 ? width * banner.height / banner.width : 0;
    drawPicture(banner, 0, 0, width, bannerHeight);
    d->AddRectFilled(U(0, 0), U(width, bannerHeight), IM_COL32(0, 0, 0, 50));
    d->AddRectFilledMultiColor(U(0, bannerHeight - 170), U(width, bannerHeight + 1), IM_COL32(14, 16, 22, 0),
                               IM_COL32(14, 16, 22, 0), kBackground, kBackground);

    const FileCheckState state = fileCheckState();
    const bool busy = l.panel != Panel::None || checkShown(l, state);

    // Top: the name and the interface's language
    textAt(f.bold, 40, 28, kAmber, "THE NEW NIGHTMARE");
    const float nameEnd = 40 + textWidth(f.bold, "THE NEW NIGHTMARE") + 10;
    textAt(f.normal, nameEnd, 29, kDim, "Classic Reborn");
    textAt(f.small, nameEnd + textWidth(f.normal, "Classic Reborn") + 10, 30, IM_COL32(110, 115, 125, 255),
           launcherVersion());
    const char* interfaceLabel = text(l, LauncherText::Interface);
    if (!column)
        textAt(f.small, width - 170 - textWidth(f.small, interfaceLabel), 29, kDim, interfaceLabel);
    ImGui::SetCursorScreenPos(U(width - 160, 22));
    ImGui::SetNextItemWidth(120 * s_scale);
    ImGui::BeginDisabled(busy);
    if (ImGui::BeginCombo("##language", languageName(l.language))) {
        for (int k = 0; k < 5; k++)
            if (ImGui::Selectable(languageName(LauncherLanguage(k)), int(l.language) == k)) {
                l.language = LauncherLanguage(k);
                saveSettings(l);
            }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();

    // The cover, with the amber of its light around it (upright: in the
    // middle, the game under it)
    const float coverRatio = cover.width > 0 ? cover.height / cover.width : 1.41f;
    const float cx0 = column ? width / 2 - 150 : 60, cy0 = column ? 110 : 160;
    const float cx1 = cx0 + 300, cy1 = cy0 + 300 * coverRatio;
    for (int k = 12; k > 0; k--)
        d->AddRectFilled(U(cx0 - k * 2.0f, cy0 - k * 2.0f), U(cx1 + k * 2.0f, cy1 + k * 2.0f),
                         IM_COL32(232, 160, 60, 4 + (12 - k) * 2), (12 + k * 2) * s_scale);
    drawPicture(cover, cx0, cy0, cx1, cy1, 12);

    // The game
    const float gx = column ? 40 : 400, gy = column ? cy1 + 40 : 300, textRoom = column ? width - 80 : 640;
    textAt(f.bold, gx, gy, kAmber, "DARKWORKS \xC2\xB7 INFOGRAMES \xC2\xB7 2001");
    textAt(f.title, gx, gy + 22, kText, "Alone in the Dark");
    textAt(f.subtitle, gx, gy + 64, kText, "The New Nightmare");
    const float storyHeight = wrappedText(f.normal, gx, gy + 108, textRoom, kDim, text(l, LauncherText::Story));
    const bool ready = !l.folder.empty();
    const float px0 = gx, py0 = column ? gy + 108 + storyHeight + 30 : 470;
    const float px1 = column ? width - 40 : 700, py1 = py0 + 60;
    if (button("play", px0, py0, px1, py1, f.button, text(l, LauncherText::Play), true, ready && !busy)) {
        if (!state.finished)
            l.playAsked = true;  // when the check ends
        else if (hasProblems(state))
            l.panel = Panel::Warning;
        else
            play(l);
    }
    if (column)
        wrappedText(f.small, gx, py1 + 16, textRoom, kDim, text(l, LauncherText::OptionsInGame));
    else
        wrappedText(f.small, 720, 480, 320, kDim, text(l, LauncherText::OptionsInGame));

    // The game's language: the edition's own or a language pack
    // (UserData\Languages\<language>.language), shown only when there is one
    const std::vector<std::string> packs = languagePacks();
    if (!packs.empty()) {
        auto packName = [&](const std::string& pack) -> std::string {
            std::string lower = pack;
            for (char& c : lower)
                c = char(std::tolower(static_cast<unsigned char>(c)));
            if (lower == "english")
                return text(l, LauncherText::LanguageEnglish);
            if (lower == "spanish")
                return text(l, LauncherText::LanguageSpanish);
            if (lower == "french")
                return text(l, LauncherText::LanguageFrench);
            return pack;
        };
        char own[128];
        std::snprintf(own, sizeof(own), text(l, LauncherText::EditionLanguage),
                      state.finished ? languageOfGame(l, state.language) : "...");
        const std::string chosen = chosenPack(l);
        const std::string shown = chosen.empty() ? std::string(own) : packName(chosen) + " (.language)";
        const char* label = text(l, LauncherText::GameLanguage);
        const float ly = column ? py1 + 56 : py1 + 22;
        textAt(f.small, gx, ly + 4, kDim, label);
        ImGui::SetCursorScreenPos(U(gx + textWidth(f.small, label) + 14, ly));
        ImGui::SetNextItemWidth(220 * s_scale);
        ImGui::BeginDisabled(busy);
        if (ImGui::BeginCombo("##gameLanguage", shown.c_str())) {
            if (ImGui::Selectable(own, chosen.empty())) {
                l.gameLanguage.clear();
                saveSettings(l);
            }
            for (const std::string& pack : packs)
                if (ImGui::Selectable((packName(pack) + " (.language)##" + pack).c_str(), pack == chosen)) {
                    l.gameLanguage = pack;
                    saveSettings(l);
                }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
    }

    // Bottom: the game's folder and its files, Browse..., About, Exit (upright:
    // the folder on one line, the buttons under it)
    const float barTop = column ? s_columnHeight - 130 : 620, barBottom = column ? s_columnHeight - 30 : 680;
    const float buttonsY = column ? barTop + 52 : barTop + 12, statusY = column ? barTop + 16 : barTop + 21;
    d->AddRectFilled(U(40, barTop), U(width - 40, barBottom), kPanel, 10 * s_scale);
    d->AddRect(U(40, barTop), U(width - 40, barBottom), kPanelBorder, 10 * s_scale, 0, s_scale);
    bool exitPressed = false, aboutPressed = false, browsePressed = false, updatePressed = false, packPressed = false;
    float left = barButton("exit", width - 60, buttonsY, f.normal, text(l, LauncherText::Exit), exitPressed);
    left = barButton("about", left - 10, buttonsY, f.normal, text(l, LauncherText::About), aboutPressed);
    // Update (only in the players' versions), with a dot when there is one
    if (updatesEnabled()) {
        left = barButton("update", left - 10, buttonsY, f.normal, text(l, LauncherText::Update), updatePressed);
        if (updaterState() == UpdateState::Available)
            d->AddCircleFilled(U(left + 8, buttonsY + 6), 4 * s_scale, kAmber);
    }
    // The improved backgrounds, with a dot while they are downloading or when
    // there is a newer version than the one installed
    left = barButton("pack", left - 10, buttonsY, f.normal, text(l, LauncherText::HdBackgrounds), packPressed);
    if (texturePackState() == PackState::Downloading || texturePackState() == PackState::Older)
        d->AddCircleFilled(U(left + 8, buttonsY + 6), 4 * s_scale, kAmber);
#if defined(__ANDROID__)
    left = barButton("browse", left - 10, buttonsY, f.normal, text(l, LauncherText::Import), browsePressed);
#else
    left = barButton("browse", left - 10, buttonsY, f.normal, text(l, LauncherText::Browse), browsePressed);
#endif
    if (column)
        left = width - 40;  // the folder's line is the whole bar
    if (!busy) {
        if (exitPressed)
            l.quit = true;
        if (aboutPressed)
            l.panel = Panel::About;
        if (packPressed)
            l.panel = Panel::Pack;
        if (updatePressed) {
            // Looks again unless a newer version is already known
            if (updaterState() != UpdateState::Available)
                updaterStartCheck();
            l.panel = Panel::Update;
        }
#if defined(__ANDROID__)
        (void)window;
        if (browsePressed) {
            androidImportStart(userDataFolder());
            l.panel = Panel::Import;
        }
#else
        if (browsePressed) {
            // Explorer's dialog on Windows (a full path can be pasted), SDL's elsewhere
            std::string chosen;
            if (chooseFolderNative(window, l.folder, text(l, LauncherText::GameData), chosen)) {
                const char* list[] = { chosen.c_str(), nullptr };
                folderChosen(nullptr, list, 0);
            }
#ifndef _WIN32
            else
                SDL_ShowOpenFolderDialog(folderChosen, nullptr, window, l.folder.empty() ? nullptr : l.folder.c_str(), false);
#endif
        }
#endif
    }
    ImU32 dot = kRed;
    std::string status;
    char line[128];
#if defined(__ANDROID__)
    if (l.folder.empty())
        status = text(l, LauncherText::ImportNotFound);
#else
    if (l.folder.empty())
        status = text(l, LauncherText::NotFound);
#endif
    else if (!state.finished) {
        dot = kAmber;
        status = text(l, LauncherText::Checking);
    } else {
        status = std::string(text(l, state.discs   ? LauncherText::CdImages
                                      : state.gog   ? LauncherText::Gog
                                      : state.steam ? LauncherText::Steam
                                                    : LauncherText::Copy)) + " \xC2\xB7 "
                 + languageOfGame(l, state.language) + " \xC2\xB7 ";
        if (!hasProblems(state)) {
            dot = kGreen;
            status += text(l, LauncherText::AllFilesOk);
        } else {
            if (!state.missing.empty()) {
                std::snprintf(line, sizeof(line), text(l, LauncherText::FilesMissing), int(state.missing.size()));
                status += line;
            }
            if (!state.different.empty()) {
                std::snprintf(line, sizeof(line), text(l, LauncherText::FilesDifferent), int(state.different.size()));
                status += std::string(state.missing.empty() ? "" : ", ") + line;
            }
        }
    }
    d->AddCircleFilled(U(65, statusY + 9), 5 * s_scale, dot);
    const char* dataLabel = text(l, LauncherText::GameData);
    textAt(f.small, 80, statusY, kDim, dataLabel);
    float x = 80 + textWidth(f.small, dataLabel) + 14;
    const float room = left - 20 - x;
    const float statusWidth = textWidth(f.small, status.c_str());
    if (!l.folder.empty()) {
        // The folder, cut at its start if it does not fit
        std::string path = l.folder;
        const float pathRoom = room - statusWidth - 20;
        if (textWidth(f.normal, path.c_str()) > pathRoom) {
            while (path.size() > 4 && textWidth(f.normal, ("..." + path).c_str()) > pathRoom)
                path.erase(0, 1);
            path = "..." + path;
        }
        textAt(f.normal, x, statusY - 1, kText, path.c_str());
        x += textWidth(f.normal, path.c_str()) + 20;
    }
    textAt(f.small, x, statusY, dot == kAmber ? kDim : dot, status.c_str());

    // The panels, in the middle
    s_origin = centred;

    // The files being checked, if it takes more than a moment
    if (checkShown(l, state)) {
        panelBox(300, 270, 800, 410);
        textAt(f.bold, 330, 295, kText, text(l, LauncherText::Checking));
        const float done = state.total > 0 ? float(state.done) / float(state.total) : 0;
        d->AddRectFilled(U(330, 335), U(770, 351), IM_COL32(50, 54, 66, 255), 8 * s_scale);
        if (done > 0)
            d->AddRectFilled(U(330, 335), U(330 + 440 * done, 351), kAmber, 8 * s_scale);
        std::snprintf(line, sizeof(line), text(l, LauncherText::FilesOf), state.done, state.total);
        textAt(f.small, 330, 365, kDim, line);
    }
    // Before playing with files missing or not as GOG's
    if (l.panel == Panel::Warning) {
        panelBox(250, 230, 850, 450);
        textAt(f.bold, 280, 255, kText, text(l, LauncherText::WarningTitle));
        wrappedText(f.normal, 280, 290, 540, kDim, text(l, LauncherText::WarningText));
        std::string list;
        const std::vector<std::string>& names = state.missing.empty() ? state.different : state.missing;
        for (size_t k = 0; k < names.size() && k < 3; k++)
            list += names[k] + "\n";
        if (names.size() > 3)
            list += "...";
        wrappedText(f.small, 280, 335, 540, kRed, list.c_str());
        if (button("anyway", 450, 400, 640, 436, f.normal, text(l, LauncherText::PlayAnyway), false)) {
            l.panel = Panel::None;
            play(l);
        }
        if (button("cancel", 650, 400, 830, 436, f.normal, text(l, LauncherText::Cancel), false))
            l.panel = Panel::None;
    }
    if (l.panel == Panel::About) {
        panelBox(240, 150, 860, 560);
        textAt(f.subtitle, 270, 175, kText, "Classic Reborn");
        wrappedText(f.normal, 270, 225, 560, kDim, text(l, LauncherText::AboutText));
        if (button("close", 680, 505, 830, 541, f.normal, text(l, LauncherText::Close), false))
            l.panel = Panel::None;
    }
    if (l.panel == Panel::Update)
        drawUpdatePanel(l, f);
    if (l.panel == Panel::Pack)
        drawPackPanel(l, f);
#if defined(__ANDROID__)
    if (l.panel == Panel::Import)
        drawImportPanel(l, f);
#endif
}

}  // namespace

#if defined(__ANDROID__)
bool launcherMain(std::string& gameFolder, std::string& language)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return false;
    Launcher l;
    loadSettings(l);
    // The game's folder: the one imported into the app
    const std::string given;
#else
int main(int argc, char* argv[])
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    Launcher l;
    loadSettings(l);
    // The game's folder: the one chosen before, or else the portable
    // package's UserData\Game (as Alone in the Dark: Classic Reborn), or the
    // one given (--data, from Visual Studio); with none of them, Browse stays
    // empty until the player chooses one (GOG's or Steam's installation is
    // not looked for)
    std::string given;
    for (int k = 1; k + 1 < argc; k++)
        if (std::strcmp(argv[k], "--data") == 0)
            given = argv[k + 1];
#endif
    if (!hasGame(l.folder)) {
        l.folder.clear();
        for (const std::string& folder : { portableGameFolder(), given })
            if (hasGame(folder)) {
                l.folder = folder;
                break;
            }
    }

#if defined(__ANDROID__)
    // The whole screen, upright or on its side as the phone is held (the
    // game turns to its side). SDL's OpenGL ES renderer (its Vulkan one
    // failed on phones in Alone in the Dark: Classic Reborn); the game uses bgfx
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_Window* window = SDL_CreateWindow(kWindowTitle, 1280, 720, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_RESIZABLE);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, "opengles2") : nullptr;
    if (!renderer)
        return false;
    // One scale both ways (the letters are made for it): the design across
    // as large as it fits on the phone on its side
    int screenWidth = 0, screenHeight = 0;
    SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    const float longSide = float(std::max(screenWidth, screenHeight)), shortSide = float(std::min(screenWidth, screenHeight));
    const float scale = std::max(std::min(longSide / kWidth, shortSide / kHeight), 0.5f);
    s_scale = scale;
#else
    const float scale = std::max(SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay()), 1.0f);
    s_scale = scale;
    SDL_Window* window = SDL_CreateWindow(kWindowTitle, int(kWidth * scale), int(kHeight * scale), 0);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!renderer) {
        SDL_Quit();
        return 1;
    }
#endif
    SDL_SetRenderVSync(renderer, 1);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.FrameRounding = 8;
    style.PopupRounding = 8;
    style.FrameBorderSize = 1;
    style.FramePadding = ImVec2(12, 6);
    style.Colors[ImGuiCol_FrameBg] = ImColor(34, 38, 48, 235);
    style.Colors[ImGuiCol_FrameBgHovered] = ImColor(48, 53, 66, 245);
    style.Colors[ImGuiCol_Button] = ImColor(34, 38, 48, 235);
    style.Colors[ImGuiCol_ButtonHovered] = ImColor(48, 53, 66, 245);
    style.Colors[ImGuiCol_Border] = ImColor(80, 85, 100, 255);
    style.Colors[ImGuiCol_PopupBg] = ImColor(26, 30, 40, 250);
    style.Colors[ImGuiCol_Header] = ImColor(200, 120, 40, 200);
    style.Colors[ImGuiCol_HeaderHovered] = ImColor(232, 160, 60, 200);
    style.Colors[ImGuiCol_Text] = ImColor(235, 230, 220, 255);
    style.ScaleAllSizes(scale);
    const Fonts fonts = loadFonts(scale);
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);
    const Picture cover = loadPicture(renderer, "cover.jpg");
    const Picture banner = loadPicture(renderer, "banner.jpg");

    if (!l.folder.empty()) {
        saveSettings(l);
        startCheck(l);
    }
    // What the last update left, then a look for a newer version; if there
    // is one, its panel opens by itself once
    updaterCleanup();
    updaterStartCheck();
    bool offerUpdate = updatesEnabled();
    while (!l.quit) {
        SDL_Event event;
        if (SDL_WaitEventTimeout(&event, 30)) {
            do {
                ImGui_ImplSDL3_ProcessEvent(&event);
                if (event.type == SDL_EVENT_QUIT)
                    l.quit = true;
                // Esc, or the phone's Back key
                if (event.type == SDL_EVENT_KEY_DOWN
                    && (event.key.key == SDLK_ESCAPE || event.key.scancode == SDL_SCANCODE_AC_BACK)) {
                    const UpdateState update = updaterState();
                    if (l.panel == Panel::Update && update == UpdateState::Installed)
                        l.quit = true;  // the new launcher must be opened
                    else if (l.panel == Panel::Update
                             && (update == UpdateState::Checking || update == UpdateState::Installing))
                        ;  // it waits for the updater
#if defined(__ANDROID__)
                    else if (l.panel == Panel::Import && androidImportProgress().state != ImportState::Failed)
                        ;  // it waits for the folder picker and the copy
#endif
                    else if (l.panel != Panel::None)
                        l.panel = Panel::None;
                    else if (fileCheckState().finished)
                        l.quit = true;
                }
            } while (SDL_PollEvent(&event));
        }
        // A folder chosen with Browse...
        {
            std::lock_guard<std::mutex> lock(s_chosenMutex);
            if (s_hasChosen) {
                s_hasChosen = false;
                if (hasGame(s_chosen)) {
                    l.folder = s_chosen;
                    saveSettings(l);
                    startCheck(l);
                } else
                    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, kWindowTitle,
                                             text(l, LauncherText::NotTheGame), window);
            }
        }
        if (offerUpdate && updaterState() != UpdateState::Checking) {
            if (updaterState() == UpdateState::Available && l.panel == Panel::None)
                l.panel = Panel::Update;
            offerUpdate = false;
        }
        // Play pressed while checking: now that it ended
        const FileCheckState state = fileCheckState();
        if (l.playAsked && state.finished) {
            l.playAsked = false;
            if (hasProblems(state))
                l.panel = Panel::Warning;
            else
                play(l);
        }

#if defined(__ANDROID__)
        // Upright: a column as wide as the screen; on its side: the design in
        // the middle (also the panels' place, both ways)
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
        s_origin = ImVec2((float(screenWidth) - kWidth * scale) / 2, (float(screenHeight) - kHeight * scale) / 2);
        s_columnWidth = screenHeight > screenWidth ? float(screenWidth) / scale : 0;
        s_columnHeight = float(screenHeight) / scale;
#endif
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("launcher", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                         | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
        drawScreen(l, fonts, cover, banner, window);
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 14, 16, 22, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }
    stopFileCheck();
    updaterShutdown();
    texturePackShutdown();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyTexture(cover.texture);
    SDL_DestroyTexture(banner.texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
#if defined(__ANDROID__)
    gameFolder = l.folder;
    language = chosenPack(l);
    return l.played;
#else
    SDL_Quit();
    return 0;
#endif
}

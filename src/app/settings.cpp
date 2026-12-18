#include "settings.h"

#include <algorithm>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

#include "audio.h"
#include "renderer.h"
#include "userData.h"
#include "window.h"

namespace {

const char* const kFile = "settings.ini";

// The names of the actions in the file, in the order of GameAction
const char* const kActionKeys[kGameActions] = { "forward", "back", "left", "right", "use", "flashlight",
                                                "run", "inventory", "map", "radio", "freelook", "aim" };

// The names of the pad's buttons in the file, in the order of PadActions
const char* const kPadKeys[kPadMappedButtons] = { "a", "b", "x", "y", "lb", "rb", "lt", "rt" };

} // namespace

PadActions defaultPadActions()
{
    return { kActionUse, kActionRun, kActionFlashlight, kActionInventory,
             kActionRadio, kActionMap, kActionAim, kActionUse };
}

GameSettings loadSettings()
{
    GameSettings s;
    std::istringstream in(readUserText(kFile));
    std::string line;
    while (std::getline(in, line)) {
        const size_t equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        const std::string name = line.substr(0, equals), value = line.substr(equals + 1);
        if (name == "game") {
            s.gameFolder = value;
            continue;
        }
        if (name == "renderer") {
            s.renderer = parseRendererChoice(value.c_str());
            if (s.renderer == RendererChoice::Auto)
                s.renderer = defaultRendererChoice();
            continue;
        }
        int a = 0, b = kNoKey;
        if (std::sscanf(value.c_str(), "%d,%d", &a, &b) < 1)
            continue;
        if (name == "effects")
            s.effectsVolume = std::clamp(a, 0, 127);
        else if (name == "music")
            s.musicVolume = std::clamp(a, 0, 127);
        else if (name == "dialogue")
            s.dialogueVolume = std::clamp(a, 0, 127);
        else if (name == "stereo")
            s.stereo = std::clamp(a, 0, 2);
        else if (name == "fps")
            s.frameRate = a <= 0 ? 0 : std::clamp(a, 30, 1000);
        else if (name == "vsync")
            s.verticalSync = a != 0;
        else if (name == "fullscreen")
            s.fullscreen = a != 0;
        else if (name == "resolution")
            s.resolution = std::clamp(a, 0, 4320);
        else if (name == "antialiasing")
            s.antialiasing = std::clamp(a, 0, 8);
        else if (name == "softshadows")
            s.softShadows = a != 0;
        else if (name == "widescreen")
            s.widescreen = a != 0;
        else if (name == "hdbackgrounds")
            s.hdBackgrounds = a != 0;
        else if (name == "hdtextures")
            s.hdTextures = a != 0;
        else if (name == "lipsync")
            s.lipSync = a != 0;
        else if (name == "fineflashlight")
            s.fineFlashlight = a != 0;
        else if (name == "dreamcastmusic")
            s.dreamcastMusic = a != 0;
        else if (name == "bosslifebar")
            s.bossLifeBar = a != 0;
        else if (name == "filmgrain")
            s.filmGrain = a != 0;
        else if (name == "anisotropicfiltering")
            s.anisotropicFiltering = a != 0;
        else if (name == "pad.classicstick")
            s.classicStick = a != 0;
        else {
            for (size_t k = 0; k < kGameActions; k++)
                if (name == std::string("key.") + kActionKeys[k])
                    s.controls[k] = { a, b };
            for (size_t k = 0; k < kPadMappedButtons; k++)
                if (name == std::string("pad.") + kPadKeys[k])
                    s.padActions[k] = a >= 0 && a < kGameActions ? a : -1;
        }
    }
    return s;
}

bool saveSettings(const GameSettings& s)
{
    std::ostringstream out;
    out << "effects=" << s.effectsVolume << "\n";
    out << "music=" << s.musicVolume << "\n";
    out << "dialogue=" << s.dialogueVolume << "\n";
    out << "stereo=" << s.stereo << "\n";
    out << "fps=" << s.frameRate << "\n";
    out << "vsync=" << (s.verticalSync ? 1 : 0) << "\n";
    out << "fullscreen=" << (s.fullscreen ? 1 : 0) << "\n";
    out << "resolution=" << s.resolution << "\n";
    out << "antialiasing=" << s.antialiasing << "\n";
    out << "softshadows=" << (s.softShadows ? 1 : 0) << "\n";
    out << "widescreen=" << (s.widescreen ? 1 : 0) << "\n";
    out << "renderer=" << rendererChoiceKey(s.renderer) << "\n";
    out << "hdbackgrounds=" << (s.hdBackgrounds ? 1 : 0) << "\n";
    out << "hdtextures=" << (s.hdTextures ? 1 : 0) << "\n";
    out << "lipsync=" << (s.lipSync ? 1 : 0) << "\n";
    out << "fineflashlight=" << (s.fineFlashlight ? 1 : 0) << "\n";
    out << "filmgrain=" << (s.filmGrain ? 1 : 0) << "\n";
    out << "dreamcastmusic=" << (s.dreamcastMusic ? 1 : 0) << "\n";
    out << "bosslifebar=" << (s.bossLifeBar ? 1 : 0) << "\n";
    out << "anisotropicfiltering=" << (s.anisotropicFiltering ? 1 : 0) << "\n";
    if (!s.gameFolder.empty())
        out << "game=" << s.gameFolder << "\n";
    for (size_t k = 0; k < kGameActions; k++)
        out << "key." << kActionKeys[k] << "=" << s.controls[k][0] << "," << s.controls[k][1] << "\n";
    for (size_t k = 0; k < kPadMappedButtons; k++)
        out << "pad." << kPadKeys[k] << "=" << s.padActions[k] << "\n";
    out << "pad.classicstick=" << (s.classicStick ? 1 : 0) << "\n";
    return writeUserText(kFile, out.str());
}

void applyVideoSettings(const GameSettings& s)
{
    setFrameLimit(s.frameRate);
    setVerticalSync(s.verticalSync);
    setRenderHeight(s.resolution);  // in both modes (a window too small for it shows it smaller)
    setAntialiasing(s.antialiasing);
    setSoftShadows(s.softShadows);
    setFineFlashlight(s.fineFlashlight);
    setAnisotropicFiltering(s.anisotropicFiltering);
    setFilmGrain(s.filmGrain);
}

int nextAntialiasing(int samples, int step)
{
    static const int counts[] = { 0, 2, 4, 8 };
    int at = 0;  // off if it is none of them
    for (int k = 0; k < 4; k++)
        if (counts[k] == samples)
            at = k;
    return counts[((at + step) % 4 + 4) % 4];
}

int nextFrameRate(int frameRate, int step)
{
    static const int rates[] = { 30, 60, 120, 144, 0 };
    constexpr int count = int(sizeof(rates) / sizeof(rates[0]));
    int at = 1;  // 60 if it is none of them
    for (int k = 0; k < count; k++)
        if (rates[k] == frameRate)
            at = k;
    return rates[((at + step) % count + count) % count];
}

int nextResolution(int height, int step)
{
    // The screen's own is offered once, as "the screen's" (0)
    int screenWidth = 0, screenHeight = 0;
    const bool known = screenPixelSize(screenWidth, screenHeight);
    std::vector<int> heights;
    for (int h : { 0, 480, 720, 1080, 1440, 2160 })
        if (h == 0 || !known || h != screenHeight)
            heights.push_back(h);
    const int count = int(heights.size());
    int at = 0;
    for (int k = 0; k < count; k++)
        if (heights[size_t(k)] == height)
            at = k;
    return heights[size_t(((at + step) % count + count) % count)];
}

bool resolutionSize(const GameSettings& s, int& width, int& height)
{
    int screenWidth = 0, screenHeight = 0;
    if (!screenPixelSize(screenWidth, screenHeight))
        return false;
    height = s.resolution > 0 ? s.resolution : screenHeight;
    width = s.fullscreen ? int(float(height) * float(screenWidth) / float(screenHeight) + 0.5f)
            : s.widescreen ? height * 16 / 9
                           : height * 4 / 3;
    return true;
}

void applyDisplaySettings(const GameSettings& s)
{
    if (s.fullscreen) {
        setFullscreen(true);
        return;
    }
    setFullscreen(false);
    // 4:3 (16:9 with Video's 16:9) at the resolution's height; if it does not
    // fit (with the window's frame and the task bar), the largest that does:
    // the setting is kept
    int width = 0, height = 0;
    if (!resolutionSize(s, width, height))
        height = s.resolution > 0 ? s.resolution : 960;
    int usableWidth = 0, usableHeight = 0;
    if (usableScreenSize(usableWidth, usableHeight))
        height = std::min({ height, usableHeight - 40, s.widescreen ? usableWidth * 9 / 16 : usableWidth * 3 / 4 });
    height = std::max(height, 480);
    resizeWindow(s.widescreen ? height * 16 / 9 : height * 4 / 3, height);
}

void applySoundSettings(const GameSettings& s)
{
    setGroupVolume(SoundGroup::Effects, float(s.effectsVolume) / 127.0f);
    setGroupVolume(SoundGroup::Music, float(s.musicVolume) / 127.0f);
    setGroupVolume(SoundGroup::Dialogue, float(s.dialogueVolume) / 127.0f);
    setStereoMode(s.stereo);
}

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

} // namespace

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
        else if (name == "window")
            s.windowWidth = std::clamp(a, 640, 7680);
        else if (name == "resolution")
            s.resolution = std::clamp(a, 0, 4320);
        else if (name == "antialiasing")
            s.antialiasing = std::clamp(a, 0, 8);
        else if (name == "softshadows")
            s.softShadows = a != 0;
        else if (name == "hdbackgrounds")
            s.hdBackgrounds = a != 0;
        else if (name == "lipsync")
            s.lipSync = a != 0;
        else
            for (size_t k = 0; k < kGameActions; k++)
                if (name == std::string("key.") + kActionKeys[k])
                    s.controls[k] = { a, b };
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
    out << "window=" << s.windowWidth << "\n";
    out << "resolution=" << s.resolution << "\n";
    out << "antialiasing=" << s.antialiasing << "\n";
    out << "softshadows=" << (s.softShadows ? 1 : 0) << "\n";
    out << "hdbackgrounds=" << (s.hdBackgrounds ? 1 : 0) << "\n";
    out << "lipsync=" << (s.lipSync ? 1 : 0) << "\n";
    if (!s.gameFolder.empty())
        out << "game=" << s.gameFolder << "\n";
    for (size_t k = 0; k < kGameActions; k++)
        out << "key." << kActionKeys[k] << "=" << s.controls[k][0] << "," << s.controls[k][1] << "\n";
    return writeUserText(kFile, out.str());
}

void applyVideoSettings(const GameSettings& s)
{
    setFrameLimit(s.frameRate);
    setVerticalSync(s.verticalSync);
    setRenderHeight(s.fullscreen ? s.resolution : 0);  // a window: drawn at its size
    setAntialiasing(s.antialiasing);
    setSoftShadows(s.softShadows);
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

namespace {

// The window widths offered: 4:3 as the game, up to the screen's size
std::vector<int> windowWidths()
{
    static const int widths[] = { 640, 800, 1024, 1152, 1280, 1440, 1600, 1920, 2048, 2560, 2880 };
    int screenWidth = 0, screenHeight = 0;
    const bool known = usableScreenSize(screenWidth, screenHeight);
    std::vector<int> out;
    for (int w : widths)
        if (!known || (w <= screenWidth && w * 3 / 4 <= screenHeight - 40) || w == widths[0])
            out.push_back(w);
    return out;
}

} // namespace

int nextResolution(int height, int step)
{
    static const int heights[] = { 0, 480, 720, 1080, 1440, 2160 };
    constexpr int count = int(sizeof(heights) / sizeof(heights[0]));
    int at = 0;
    for (int k = 0; k < count; k++)
        if (heights[k] == height)
            at = k;
    return heights[((at + step) % count + count) % count];
}

int nextWindowWidth(int width, int step)
{
    const std::vector<int> widths = windowWidths();
    const int count = int(widths.size());
    int at = -1;
    for (int k = 0; k < count; k++)
        if (widths[k] <= width)
            at = k;  // the largest one not wider
    if (at < 0)
        at = 0;
    else if (widths[size_t(at)] != width && step < 0)
        at++;  // between two: the one below is the one before
    return widths[size_t(((at + step) % count + count) % count)];
}

void applyDisplaySettings(const GameSettings& s)
{
    if (!s.fullscreen) {
        setFullscreen(false);
        // A size kept that no longer fits: the largest one that does
        const int width = nextWindowWidth(nextWindowWidth(s.windowWidth, 1), -1);
        resizeWindow(width, width * 3 / 4);
    } else
        setFullscreen(true);
}

void applySoundSettings(const GameSettings& s)
{
    setGroupVolume(SoundGroup::Effects, float(s.effectsVolume) / 127.0f);
    setGroupVolume(SoundGroup::Music, float(s.musicVolume) / 127.0f);
    setGroupVolume(SoundGroup::Dialogue, float(s.dialogueVolume) / 127.0f);
    setStereoMode(s.stereo);
}

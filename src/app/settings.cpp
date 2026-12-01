#include "settings.h"

#include <algorithm>
#include <cstdio>
#include <sstream>
#include <string>

#include "audio.h"
#include "userData.h"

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
    if (!s.gameFolder.empty())
        out << "game=" << s.gameFolder << "\n";
    for (size_t k = 0; k < kGameActions; k++)
        out << "key." << kActionKeys[k] << "=" << s.controls[k][0] << "," << s.controls[k][1] << "\n";
    return writeUserText(kFile, out.str());
}

void applySoundSettings(const GameSettings& s)
{
    setGroupVolume(SoundGroup::Effects, float(s.effectsVolume) / 127.0f);
    setGroupVolume(SoundGroup::Music, float(s.musicVolume) / 127.0f);
    setGroupVolume(SoundGroup::Dialogue, float(s.dialogueVolume) / 127.0f);
    setStereoMode(s.stereo);
}

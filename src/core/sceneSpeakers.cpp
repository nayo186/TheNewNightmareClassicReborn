#include "sceneSpeakers.h"

#include <cctype>

namespace {

struct SceneVoice {
    const char* scene;
    int voice;
    int speaker;
};

const SceneVoice kSceneVoices[] = {
#include "sceneSpeakers.inc"
};

} // namespace

int sceneVoiceSpeaker(const std::string& scene, int voice)
{
    // As the table has it: lower case, '\\', no slash before, no extension
    std::string name = scene;
    while (!name.empty() && (name.front() == '\\' || name.front() == '/'))
        name.erase(name.begin());
    for (char& c : name)
        c = c == '/' ? '\\' : char(std::tolower(static_cast<unsigned char>(c)));
    const size_t dot = name.rfind('.');
    if (dot != std::string::npos && name.find('\\', dot) == std::string::npos)
        name.erase(dot);
    for (const SceneVoice& v : kSceneVoices)
        if (v.voice == voice && name == v.scene)
            return v.speaker;
    return kSpeakerNotKnown;
}

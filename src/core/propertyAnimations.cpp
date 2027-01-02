#include "propertyAnimations.h"

#include "dataFile.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>

namespace {

uint32_t read32(const std::vector<uint8_t>& d, size_t at)
{
    if (at + 4 > d.size())
        return 0;
    uint32_t v;
    std::memcpy(&v, &d[at], 4);
    return v;
}

int read16(const std::vector<uint8_t>& d, size_t at)
{
    if (at + 2 > d.size())
        return 0;
    int16_t v;
    std::memcpy(&v, &d[at], 2);
    return v;
}

// The keys of a track: colours have three shorts and a short moment, the
// rest a short and a short moment
void readKeys(const std::vector<uint8_t>& d, size_t at, int kind, uint32_t count, std::vector<PropertyKey>& out)
{
    for (uint32_t k = 0; k < count && k < 256; k++) {
        PropertyKey key;
        if (kind == 4) {
            const size_t q = at + 8 * size_t(k);
            for (int c = 0; c < 3; c++)
                key.value[c] = read16(d, q + 2 * size_t(c));
            key.time = read16(d, q + 6);
        } else {
            const size_t q = at + 4 * size_t(k);
            key.value[0] = read16(d, q);
            key.time = read16(d, q + 2);
        }
        out.push_back(key);
    }
}

// The key set right in a stretch of time (FUN_0041df60), nullptr if none
const PropertyKey* keyIn(const std::vector<PropertyKey>& keys, int time, int milliseconds)
{
    for (size_t k = keys.size(); k-- > 0;)
        if (keys[k].time == time || (time < keys[k].time && keys[k].time < time + milliseconds))
            return &keys[k];
    return nullptr;
}

// The colour at the end of a stretch, between the keys around it
// (FUN_0041dfd0, FUN_0041e220: in 256ths); past the last key, the last
void colourAt(const std::vector<PropertyKey>& keys, int time, int out[3])
{
    if (keys.empty())
        return;
    for (size_t k = 1; k < keys.size(); k++)
        if (time < keys[k].time) {
            const PropertyKey& a = keys[k - 1];
            const PropertyKey& b = keys[k];
            const int part = (time - a.time) * 256 / std::max(1, b.time - a.time);
            for (int c = 0; c < 3; c++)
                out[c] = a.value[c] + (b.value[c] - a.value[c]) * part / 256;
            return;
        }
    for (int c = 0; c < 3; c++)
        out[c] = keys.back().value[c];
}

// A rate (tracks 7 and 8) summed over a stretch of time (FUN_0041e080: each
// key holds until the next one), at random between -value and +value for 8
int rateSum(const std::vector<PropertyKey>& keys, int time, int milliseconds, bool random)
{
    int sum = 0;
    while (milliseconds > 0 && !keys.empty()) {
        size_t k = 0;
        while (k + 1 < keys.size() && keys[k + 1].time <= time)
            k++;
        int span = milliseconds;
        if (k + 1 < keys.size())
            span = std::min(span, std::max(1, keys[k + 1].time - time));
        int value = keys[k].value[0];
        if (random && value > 0)
            value = std::rand() % (value * 2 + 1) - value;
        sum += value * span;
        time += span;
        milliseconds -= span;
    }
    return sum;
}

} // namespace

namespace {

// The animations of a G3DB bank's block (its +0x1C how many, +0x20 where)
bool readAnimations(const std::vector<uint8_t>& d, size_t block, std::vector<PropertyAnimation>& out)
{
    const uint32_t count = read32(d, block + 0x1C), table = read32(d, block + 0x20);
    for (uint32_t k = 0; k < count && k < 256; k++) {
        const size_t r = block + table + 0x14 * size_t(k);
        if (r + 0x14 > d.size())
            return false;
        PropertyAnimation animation;
        animation.duration = int(read32(d, r));
        animation.start = int(read32(d, r + 4));
        const uint32_t tracks = read32(d, r + 0xC), list = read32(d, r + 0x10);
        for (uint32_t t = 0; t < tracks && t < 32; t++) {
            const size_t q = block + list + 12 * size_t(t);
            PropertyTrack track;
            track.kind = int(read32(d, q));
            readKeys(d, block + read32(d, q + 8), track.kind, read32(d, q + 4), track.keys);
            animation.tracks.push_back(std::move(track));
        }
        out.push_back(std::move(animation));
    }
    return true;
}

}  // namespace

bool loadPropertyAnimationsOf(const std::string& dataFolder, const std::string& relativePath,
                              std::vector<PropertyAnimation>& out)
{
    out.clear();
    std::vector<uint8_t> d;
    if (!readDataFile((std::filesystem::path(dataFolder) / relativePath).string(), d))
        return false;
    size_t at = 0;
    while (at + 16 <= d.size()) {
        if (std::memcmp(&d[at], "G3DB", 4) == 0)
            return readAnimations(d, at + 16, out);
        if (std::memcmp(&d[at], "DRAM", 4) != 0 && std::memcmp(&d[at], "WEAP", 4) != 0
            && std::memcmp(&d[at], "HAND", 4) != 0)
            return false;
        at += 12 + size_t(read32(d, at + 4)) + 4 * size_t(read32(d, at + 8));
    }
    return false;
}

bool loadPropertyAnimations(const std::string& dataFolder, int level, const std::string& fileName,
                            std::vector<PropertyAnimation>& out)
{
    out.clear();
    const std::filesystem::path path = std::filesystem::path(dataFolder) / "levels" / std::to_string(level) / fileName;
    std::vector<uint8_t> d;
    if (!readDataFile(path.string(), d) || d.size() < 12 || std::memcmp(d.data(), "DRAM", 4) != 0)
        return false;
    // DRAM: size, number of pointers, block, pointers; then the G3DB chunk:
    // its slot, size and number of pointers, then its block
    const size_t chunk = 12 + size_t(read32(d, 4)) + 4 * size_t(read32(d, 8));
    if (chunk + 16 > d.size() || std::memcmp(&d[chunk], "G3DB", 4) != 0)
        return false;
    return readAnimations(d, chunk + 16, out);
}

void PropertyPlayer::start(const PropertyAnimation* animation)
{
    animation_ = animation;
    time_ = 0;
}

void PropertyPlayer::finish(ModelLook& look)
{
    if (playing())
        step(look, animation_->duration - time_);
}

void PropertyPlayer::step(ModelLook& look, int milliseconds)
{
    if (!playing() || milliseconds <= 0)
        return;
    for (const PropertyTrack& track : animation_->tracks) {
        if (track.kind == 4) {
            if (track.keys.empty())
                continue;
            int colour[3];
            colourAt(track.keys, time_ + milliseconds, colour);
            for (int c = 0; c < 3; c++)
                look.colour[c] = colour[c] < 0x80 ? uint8_t(std::max(colour[c], 0) * 2) : uint8_t(0xFF);
            continue;
        }
        const PropertyKey* key = keyIn(track.keys, time_, milliseconds);
        if (!key)
            continue;
        switch (track.kind) {
        case 0: look.shown = key->value[0] != 0; break;
        case 1: look.blended = key->value[0] != 0; break;
        case 2: look.blend = std::clamp(key->value[0], 0, 3); break;
        case 3: look.flat = key->value[0] != 0; break;
        default: break;  // 5 (flag 0x10) and the lights' kinds: not used
        }
    }
    time_ += milliseconds;
}

void PropertyPlayer::replay(ModelLook& look)
{
    if (!playing())
        return;
    const int played = time_;
    time_ = 0;
    step(look, played);
}

void PropertyPlayer::start(const PropertyAnimation* animation, LightLook& look)
{
    start(animation);
    // FUN_0041d9be: the reach from the start value (when there is one)
    if (animation && animation->start >= 0) {
        reach_ = animation->start;
        look.reach = float(reach_ >> 12);
    }
}

void PropertyPlayer::finish(LightLook& look)
{
    if (playing())
        step(look, animation_->duration - time_);
}

void PropertyPlayer::step(LightLook& look, int milliseconds)
{
    if (!playing() || milliseconds <= 0)
        return;
    for (const PropertyTrack& track : animation_->tracks) {
        if (track.kind == 4) {
            if (track.keys.empty())
                continue;
            int colour[3];
            colourAt(track.keys, time_ + milliseconds, colour);
            for (int c = 0; c < 3; c++)
                look.colour[c] = uint8_t(std::clamp(colour[c], 0, 255));
            continue;
        }
        if (track.kind == 7 || track.kind == 8) {
            reach_ += rateSum(track.keys, time_, milliseconds, track.kind == 8);
            look.reach = float(std::max(reach_, 0) >> 12);
            continue;
        }
        const PropertyKey* key = keyIn(track.keys, time_, milliseconds);
        if (!key)
            continue;
        if (track.kind == 0)
            look.shown = key->value[0] != 0;
        else if (track.kind == 6)
            look.lightsModels = key->value[0] == 0;
    }
    time_ += milliseconds;
}

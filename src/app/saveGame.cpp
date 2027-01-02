#include "saveGame.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>

#include <sstream>

#include "dataFile.h"
#include "userData.h"

namespace {

constexpr const char* kMagic = "NewNightmareSave";
constexpr int kVersion = 1;

std::string toHex(const uint8_t* bytes, size_t count)
{
    static const char digits[] = "0123456789abcdef";
    std::string s;
    for (size_t k = 0; k < count; k++) {
        s += digits[bytes[k] >> 4];
        s += digits[bytes[k] & 15];
    }
    return s.empty() ? "-" : s;
}

std::vector<uint8_t> fromHex(const std::string& s)
{
    std::vector<uint8_t> bytes;
    auto value = [](char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; };
    for (size_t k = 0; k + 1 < s.size(); k += 2)
        bytes.push_back(uint8_t(value(s[k]) << 4 | value(s[k + 1])));
    return bytes;
}

template <size_t N>
void copyHex(const std::string& s, uint8_t (&out)[N])
{
    const std::vector<uint8_t> bytes = fromHex(s);
    for (size_t k = 0; k < N && k < bytes.size(); k++)
        out[k] = bytes[k];
}

} // namespace

bool writeSaveGame(const std::string& name, const SaveGame& g)
{
    std::ostringstream out;
    out << kMagic << ' ' << kVersion << '\n';
    out << "label " << g.label << '\n';
    for (const std::string& file : g.musicFiles)
        out << "musicfile " << file << '\n';
    for (const SavedMusicChannel& c : g.musicChannels)
        out << "musicchannel " << c.channel << ' ' << c.left << ' ' << c.right << ' ' << c.section << ' ' << c.repeats
            << ' ' << c.sequence << '\n';
    for (const SavedMusicChannel& c : g.musicChannels)
        if (c.heardLeft >= 0)
            out << "musicheard " << c.channel << ' ' << c.heardLeft << ' ' << c.heardRight << '\n';
    out << "hero " << g.hero << '\n' << "level " << g.level << '\n' << "camera " << g.camera << '\n';
    out << "place " << g.place[0] << ' ' << g.place[1] << ' ' << g.place[2] << '\n' << "heading " << g.heading << '\n';
    out << "flashlight " << (g.flashlightOn ? 1 : 0) << '\n';
    out << "hands " << g.leftHand << ' ' << g.rightHand << '\n';
    if (g.lensCamera)
        out << "lenscamera 1\n";
    const GameState& s = g.state;
    out << "life " << s.life << '\n';
    out << "levels " << toHex(s.levels, sizeof s.levels) << '\n';
    out << "story " << toHex(s.story, sizeof s.story) << '\n';
    out << "done " << toHex(s.done, sizeof s.done) << '\n';
    out << "objects " << toHex(s.objects, sizeof s.objects) << '\n';
    out << "actors";
    for (int k = 0; k < 256; k++)
        if (s.actors[k][0] & 1)
            out << ' ' << k << ' ' << s.actors[k][0] << ' ' << s.actors[k][1];
    out << " -1\n";
    out << "pair " << s.pair[0] << ' ' << s.pair[1] << '\n';
    out << "ranked " << s.ranked.size();
    for (const auto& r : s.ranked)
        out << ' ' << int(r.first) << ' ' << int(r.second);
    out << '\n' << "items " << s.inventory.items.size();
    for (const InventoryItem& i : s.inventory.items)
        out << ' ' << i.item << ' ' << i.count;
    out << '\n' << "chosen " << s.inventory.chosen << '\n' << "noted " << s.inventory.noted.size();
    for (int n : s.inventory.noted)
        out << ' ' << n;
    out << '\n' << "clips " << s.inventory.clips.size();
    for (const auto& clip : s.inventory.clips)
        out << ' ' << clip.first << ' ' << clip.second;
    out << '\n' << "timers";
    for (const auto& bank : s.timers)
        for (const GameState::Timer& timer : bank)
            out << ' ' << timer.milliseconds << ' ' << timer.script;
    out << '\n' << "variables " << toHex(g.variables.data(), g.variables.size()) << '\n';
    out << "movers " << g.movers.size();
    for (const SavedMover& m : g.movers)
        out << ' ' << m.index << ' ' << m.state << ' ' << m.place[0] << ' ' << m.place[1] << ' ' << m.place[2] << ' '
            << m.heading;
    out << '\n';
    return writeUserText(name + ".sav", out.str());
}

bool readSaveGame(const std::string& name, SaveGame& out)
{
    std::istringstream in(readUserText(name + ".sav"));
    std::string magic;
    int version = 0;
    if (!(in >> magic >> version) || magic != kMagic || version != kVersion)
        return false;
    out = SaveGame();
    GameState& s = out.state;
    std::string key;
    while (in >> key) {
        if (key == "musicfile") {
            std::string file;
            in >> file;
            out.musicFiles.push_back(file);
        } else if (key == "musicchannel") {
            SavedMusicChannel c;
            in >> c.channel >> c.left >> c.right >> c.section >> c.repeats >> c.sequence;
            out.musicChannels.push_back(c);
        } else if (key == "musicheard") {
            int channel = -1, left = -1, right = -1;
            in >> channel >> left >> right;
            for (SavedMusicChannel& c : out.musicChannels)
                if (c.channel == channel) {
                    c.heardLeft = left;
                    c.heardRight = right;
                }
        } else if (key == "label") {
            std::getline(in, out.label);
            if (!out.label.empty() && out.label[0] == ' ')
                out.label.erase(0, 1);
        } else if (key == "hero")
            in >> out.hero;
        else if (key == "level")
            in >> out.level;
        else if (key == "camera")
            in >> out.camera;
        else if (key == "place")
            in >> out.place[0] >> out.place[1] >> out.place[2];
        else if (key == "heading")
            in >> out.heading;
        else if (key == "flashlight") {
            int on = 1;
            in >> on;
            out.flashlightOn = on != 0;
        } else if (key == "hands")
            in >> out.leftHand >> out.rightHand;
        else if (key == "lenscamera") {
            int on = 0;
            in >> on;
            out.lensCamera = on != 0;
        }
        else if (key == "life")
            in >> s.life;
        else if (key == "levels" || key == "story" || key == "done" || key == "objects" || key == "variables") {
            std::string hex;
            in >> hex;
            if (key == "levels")
                copyHex(hex, s.levels);
            else if (key == "story")
                copyHex(hex, s.story);
            else if (key == "done")
                copyHex(hex, s.done);
            else if (key == "objects")
                copyHex(hex, s.objects);
            else
                out.variables = fromHex(hex);
        } else if (key == "actors") {
            for (int k = 0; in >> k && k >= 0;) {
                uint32_t first = 0, second = 0;
                in >> first >> second;
                if (k < 256) {
                    s.actors[k][0] = first;
                    s.actors[k][1] = second;
                }
            }
        } else if (key == "pair")
            in >> s.pair[0] >> s.pair[1];
        else if (key == "ranked") {
            size_t n = 0;
            in >> n;
            for (size_t k = 0; k < n && k < 64; k++) {
                int id = 0, rank = 0;
                in >> id >> rank;
                s.ranked.push_back({ uint8_t(id), uint8_t(rank) });
            }
        } else if (key == "items") {
            size_t n = 0;
            in >> n;
            for (size_t k = 0; k < n && k < 256; k++) {
                InventoryItem item;
                in >> item.item >> item.count;
                s.inventory.items.push_back(item);
            }
        } else if (key == "clips") {
            size_t n = 0;
            in >> n;
            for (size_t k = 0; k < n && k < 64; k++) {
                int weapon = 0, bullets = 0;
                in >> weapon >> bullets;
                s.inventory.clips[weapon] = bullets;
            }
            out.clipsSaved = true;
        } else if (key == "timers") {
            for (auto& bank : s.timers)
                for (GameState::Timer& timer : bank)
                    in >> timer.milliseconds >> timer.script;
        } else if (key == "movers") {
            size_t n = 0;
            in >> n;
            for (size_t k = 0; k < n && k < 256; k++) {
                SavedMover m;
                in >> m.index >> m.state >> m.place[0] >> m.place[1] >> m.place[2] >> m.heading;
                out.movers.push_back(m);
            }
        } else if (key == "chosen")
            in >> s.inventory.chosen;
        else if (key == "noted") {
            size_t n = 0;
            in >> n;
            for (size_t k = 0; k < n && k < 256; k++) {
                int number = 0;
                in >> number;
                s.inventory.noted.push_back(number);
            }
        } else {
            std::string rest;
            std::getline(in, rest);  // a key of a later version: skipped
        }
    }
    // Saved before the levels started able to be lit: none has the bit, so
    // give it as a new game does
    if (std::none_of(s.levels, s.levels + GameState::kLitLevels, [](uint8_t b) { return (b & 0x20) != 0; }))
        for (int k = 0; k < GameState::kLitLevels; k++)
            s.levels[k] |= 0x20;
    // Saved when a new game gave the levels the value 0, not 1: the game
    // never has 0 there (no script sets it, function 31), so 0 is the 1 of a
    // new game (the hero's file of the level, Carnby01)
    for (int k = 0; k < GameState::kLitLevels; k++)
        if ((s.levels[k] & 0x0F) == 0)
            s.levels[k] |= 0x01;
    return true;
}

std::string saveSlotName(int slot)
{
    char name[16];
    std::snprintf(name, sizeof(name), "save%02d", slot);
    return name;
}

std::vector<std::string> readAmuletMessages(const std::string& dataFolder)
{
    std::vector<std::string> out;
    std::vector<uint8_t> exe;
    if (!readDataFile((std::filesystem::path(dataFolder) / "alone4.exe").string(), exe))
        return out;
    static const char kBefore[] = "Saved data\n\0quick\0";
    const std::string before(kBefore, sizeof(kBefore) - 1);
    const auto found = std::search(exe.begin(), exe.end(), before.begin(), before.end());
    if (found == exe.end())
        return out;
    size_t at = size_t(found - exe.begin()) + before.size();
    while (out.size() < 4 && at < exe.size()) {
        while (at < exe.size() && exe[at] == 0)
            at++;
        size_t end = at;
        while (end < exe.size() && exe[end] != 0 && end - at < 80)
            end++;
        out.emplace_back(exe.begin() + long(at), exe.begin() + long(end));
        at = end;
    }
    return out;
}

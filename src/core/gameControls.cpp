#include "gameControls.h"

#include <algorithm>

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <vector>

#include "dataFile.h"

namespace {

constexpr size_t kEntrySize = 8;

// The names of the keys (the game's, in its English menu)
struct KeyNameEntry {
    int code;
    const char* name;
};
const KeyNameEntry kKeyNames[] = {
    { 0x02, "1" },
    { 0x03, "2" },
    { 0x04, "3" },
    { 0x05, "4" },
    { 0x06, "5" },
    { 0x07, "6" },
    { 0x08, "7" },
    { 0x09, "8" },
    { 0x0A, "9" },
    { 0x0B, "0" },
    { 0x0C, "-" },
    { 0x0D, "=" },
    { 0x0E, "Backspace" },
    { 0x0F, "Tab" },
    { 0x10, "Q" },
    { 0x11, "W" },
    { 0x12, "E" },
    { 0x13, "R" },
    { 0x14, "T" },
    { 0x15, "Y" },
    { 0x16, "U" },
    { 0x17, "I" },
    { 0x18, "O" },
    { 0x19, "P" },
    { 0x1A, "[" },
    { 0x1B, "]" },
    { 0x1C, "Return" },
    { 0x1D, "Left CTRL" },
    { 0x1E, "A" },
    { 0x1F, "S" },
    { 0x20, "D" },
    { 0x21, "F" },
    { 0x22, "G" },
    { 0x23, "H" },
    { 0x24, "J" },
    { 0x25, "K" },
    { 0x26, "L" },
    { 0x27, ";" },
    { 0x28, "'" },
    { 0x29, "#" },
    { 0x2A, "Left Shift" },
    { 0x2B, "\\" },
    { 0x2C, "Z" },
    { 0x2D, "X" },
    { 0x2E, "C" },
    { 0x2F, "V" },
    { 0x30, "B" },
    { 0x31, "N" },
    { 0x32, "M" },
    { 0x33, "," },
    { 0x34, "." },
    { 0x35, "/" },
    { 0x36, "Right Shift" },
    { 0x37, "NUMPAD *" },
    { 0x38, "Left ALT" },
    { 0x39, "Spacebar" },
    { 0x3A, "Capslock" },
    { 0x3B, "F1" },
    { 0x3C, "F2" },
    { 0x3D, "F3" },
    { 0x3E, "F4" },
    { 0x3F, "F5" },
    { 0x40, "F6" },
    { 0x41, "F7" },
    { 0x42, "F8" },
    { 0x43, "F9" },
    { 0x44, "F10" },
    { 0x45, "Numlock" },
    { 0x46, "Scroll-lock" },
    { 0x47, "NUMPAD 7" },
    { 0x48, "NUMPAD 8" },
    { 0x49, "NUMPAD 9" },
    { 0x4A, "NUMPAD -" },
    { 0x4B, "NUMPAD 4" },
    { 0x4C, "NUMPAD 5" },
    { 0x4D, "NUMPAD 6" },
    { 0x4E, "NUMPAD +" },
    { 0x4F, "NUMPAD 1" },
    { 0x50, "NUMPAD 2" },
    { 0x51, "NUMPAD 3" },
    { 0x52, "NUMPAD 0" },
    { 0x53, "NUMPAD ," },
    { 0x57, "F11" },
    { 0x58, "F12" },
    { 0x9C, "NUMPAD Enter" },
    { 0x9D, "Right CTRL" },
    { 0xB5, "NUMPAD /" },
    { 0xB8, "Right ALT" },
    { 0xC7, "Home" },
    { 0xC8, "Up" },
    { 0xC9, "Page Up" },
    { 0xCB, "Left" },
    { 0xCD, "Right" },
    { 0xCF, "End" },
    { 0xD0, "Down" },
    { 0xD1, "Page Down" },
    { 0xD2, "Insert" },
    { 0xD3, "Delete" },
};

} // namespace

GameControls defaultGameControls()
{
    GameControls c;
    c[kActionUp] = { 0x11, 0xC8 };          // W, Up
    c[kActionDown] = { 0x1F, 0xD0 };        // S, Down
    c[kActionLeft] = { 0x1E, 0xCB };        // A, Left
    c[kActionRight] = { 0x20, 0xCD };       // D, Right
    c[kActionUse] = { 0x12, 0x39 };         // E, Space
    c[kActionFlashlight] = { 0x21, kNoKey }; // F
    c[kActionRun] = { 0x2A, kNoKey };       // Left Shift
    c[kActionInventory] = { 0x0F, 0x17 };   // Tab, I
    c[kActionMap] = { 0x32, kNoKey };       // M
    c[kActionRadio] = { 0x13, kNoKey };     // R
    c[kActionFreeLook] = { 0x10, kNoKey };  // Q
    c[kActionAim] = { kMouseRightCode, 0x1D };  // right mouse button, Left Ctrl
    return c;
}

GameControls originalGameControls()
{
    const int keys[kGameActions] = { 0xC8, 0xD0, 0xCB, 0xCD, 0x39, 0x1F, 0x1E, 0x17, 0x32, 0x13, 0x2A, 0x1D };
    GameControls c;
    for (size_t k = 0; k < kGameActions; k++)
        c[k] = { keys[k], kNoKey };
    return c;
}

bool loadOriginalControls(const std::string& dataFolder, GameControls& out)
{
    out = originalGameControls();
    std::vector<uint8_t> data;
    if (!readDataFile((std::filesystem::path(dataFolder) / "keys.bin").string(), data)
        || data.size() < kEntrySize * kGameActions)
        return false;
    for (size_t k = 0; k < kGameActions; k++) {
        uint32_t code;
        std::memcpy(&code, &data[kEntrySize * k], 4);
        if (code == 0 || code > 0xFF) {
            out = originalGameControls();
            return false;
        }
        out[k] = { int(code), kNoKey };
    }
    return true;
}

bool isControl(const GameControls& controls, GameAction action, int code)
{
    return code != kNoKey && (controls[action][0] == code || controls[action][1] == code);
}

std::string keyName(int code)
{
    if (code == kMouseRightCode)
        return "Right Mouse";
    for (const KeyNameEntry& k : kKeyNames)
        if (k.code == code)
            return k.name;
    return "";
}

std::vector<std::string> readControlNames(const std::string& dataFolder)
{
    std::vector<std::string> names;
    std::vector<uint8_t> exe;
    if (!readDataFile((std::filesystem::path(dataFolder) / "alone4.exe").string(), exe))
        return names;
    // The texts are kept one after the other (each padded with zeros to 4
    // bytes), and the format of the keys follows them
    static const char kAfter[] = "%s,%s\0\0\0%s\0\0???";
    const std::string after(kAfter, sizeof(kAfter) - 1);
    const auto found = std::search(exe.begin(), exe.end(), after.begin(), after.end());
    if (found == exe.end())
        return names;
    size_t end = size_t(found - exe.begin());
    for (int k = 0; k < kGameActions + 2; k++) {
        size_t last = end;
        while (last > 0 && exe[last - 1] == 0)
            last--;
        size_t first = last;
        while (first > 0 && exe[first - 1] != 0 && last - first < 64)
            first--;
        if (first == last)
            return {};
        names.insert(names.begin(), std::string(exe.begin() + long(first), exe.begin() + long(last)));
        end = first;
    }
    return names;
}

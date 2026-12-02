#pragma once

// The puzzle screens (int\MGnnn, opened by functions 104 and 113 of the
// levels; FUN_00473a1a, a class of 0x24C bytes): a file of the menus' kind
// whose DRAM block brings what the screen shows (pictures, texts, coloured
// polygons, 3D objects of its own bank with a light and a camera) and its own
// scripts, run by six machines that share the screen's own variables (+0x16
// of the block bytes, 0x400 if 0; FUN_0046fef9). The scripts call 72
// functions of their own (table 0x4C7EE4, setOtherScriptNatives).
//
// The scripts are numbered (list +0x4C: place and number): 0 when the screen
// opens, 2 every frame, 1 when it closes; the others are started by the
// buttons (functions 1 and 61 tie a script to button bits, pressed or
// held), by timers (function 51) or by other scripts (2 starts one and waits
// for it, 3 starts it). Function 4 (or 65) gives the result and closes it.
// docs/ALONE4_EXE.md, "Las pantallas de puzle".

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "scriptMachine.h"

// The buttons the screens read (FUN_004a3eea: the pad's bits, FUN_0048d02c,
// turned by the table FUN_004a3c6f makes)
enum PuzzleButton : uint32_t {
    kPuzzleRight = 0x01,
    kPuzzleLeft = 0x02,
    kPuzzleUp = 0x04,
    kPuzzleDown = 0x08,
    kPuzzleUse = 0x10,
    kPuzzleRun = 0x20,
    kPuzzleFlashlight = 0x80,
    kPuzzleEnter = 0x800000,
    kPuzzleCancel = 0x20000000,  // Esc, the inventory, map, radio, free look keys, the flashlight
    kPuzzleAccept = 0x40000000,  // Enter, use
};

// A picture of the screen (list +0x20 of the block, 0x1C bytes;
// FUN_0046df0c): where (+4, +8), its colour (+0x10: 0x808080 as it is), how
// it blends (+0x14), the picture of the file's DR2D (+0x16) and its place in
// the drawing (+0x18: higher over lower)
struct PuzzleImage {
    int x = 0, y = 0;
    int picture = 0;
    uint32_t colour = 0x808080;  // 0x00BBGGRR, 0x80 each: the picture as it is
    int priority = 0;
    int blend = 1;  // +0x14 (FUN_00487357): 0 not drawn, 1 over, 2 half seen, 3 added, 4 darkening by it
    bool shown = true;
    bool flag = true;  // the first byte of its picture's object (function 23; not known)
};

// A text (list +0x24, 0x20 bytes; FUN_0046e33e): flags (+0: 1 centred
// across, 2 up and down), where (+4, +8), colour (+0x10), the text of the
// file (+0x16) in a font (+0x18); +0x1A a width to fold its lines in (not
// done)
struct PuzzleText {
    uint32_t flags = 0;
    int x = 0, y = 0;
    uint32_t colour = 0x808080;
    int text = 0, font = 0;
    bool shown = true;
};

// A polygon of four corners (list +0x30, 0x4C bytes; FUN_0046e801): the
// corners (+4, x y z each), their colours (+0x34), how it blends (+0x44) and
// its place in the drawing (+0x48)
struct PuzzlePolygon {
    int x[4] = {}, y[4] = {};
    uint32_t colour[4] = {};
    int mode = 0;
    int priority = 0;
    bool shown = true;
};

// A 3D object (list +0x3C, 0x20 bytes; FUN_0046ecf1): a model of the file's
// bank (+0x1C) at a place (+4), turned (+0x10: degrees)
struct PuzzleObject {
    float place[3] = {};
    float angles[3] = {};  // degrees
    int model = 0;
};

// The light (list +0x38; FUN_0046eb00) and the camera (list +0x40;
// FUN_0046f0e7) of the 3D objects
struct PuzzleLight {
    float place[3] = {};
    uint32_t colour = 0;
    int inner = 0, outer = 0;
};
struct PuzzleCamera {
    float place[3] = {};
    float angles[3] = {};  // degrees
    int focal = 0;
};

class PuzzleScreen {
public:
    // Reads the screen from its DRAM block. False if it is not one
    bool load(const std::vector<uint8_t>& block);

    // Opens it with the values the level gives (FUN_004717e8, FUN_00471801)
    // and runs its script 0 (FUN_00471579)
    void open(int32_t result, int32_t secondResult);
    // A frame (FUN_00473a1a's loop): the buttons pressed since the last frame
    // and those held start their scripts, the timers count, then script 2 and
    // all the machines run
    void step(uint32_t pressed, uint32_t held, int milliseconds);
    // Closes it (FUN_0047159c: script 1)
    void close();
    bool done() const { return done_; }
    int32_t result() const { return result_; }
    int32_t secondResult() const { return secondResult_; }

    // What it shows
    std::vector<PuzzleImage> images;
    std::vector<PuzzleText> texts;
    std::vector<PuzzlePolygon> polygons;
    std::vector<PuzzleObject> objects;
    std::vector<PuzzleLight> lights;
    std::vector<PuzzleCamera> cameras;

    // What the scripts asked this frame: sounds of the bank (function 52),
    // voices of xa\ (67 plays one by its number, 69 stops it; -1 none) and
    // whether a voice plays (the program tells it, for function 68)
    std::vector<int> sounds;
    int voice = -1;
    bool stopVoice = false;
    bool voicePlaying = false;

    // The functions it called that are not done (once each)
    std::vector<int> missing;

    // For the functions of the screen
    struct Access;

private:
    struct Thread {
        std::unique_ptr<ScriptMachine> machine;
        bool waited = false;  // +0x60: a script waits for it (function 2)
        int script = 0;       // +0x64: the number it was started by
    };
    ScriptNatives natives();  // the screen's 72 functions
    uint32_t scriptPlace(int number) const;  // FUN_004710b0 (0: none)
    int startScript(int number, bool waited);  // FUN_00471f83: the thread or -1
    void startKnown(int number);  // FUN_00471396: only one known (+0x48)
    int know(int number);  // FUN_0047110f: its place in +0x48
    void runAll(int milliseconds);  // FUN_0047201e

    std::vector<uint8_t> block_;
    std::vector<uint8_t> variables_;
    std::vector<Thread> threads_;
    struct Known {
        int number = 0;
        uint32_t place = 0;
    };
    std::array<Known, 32> known_{};  // +0x48
    struct Button {
        int script = 0;
        uint32_t mask = 0;
        bool held = false;
    };
    std::vector<Button> buttons_;  // +0x148 (16 at most)
    struct Timer {
        int script = 0;
        int left = 0;
        int known = 0;
    };
    std::array<Timer, 8> timers_{};  // +0x1C8
    uint32_t pressed_ = 0, held_ = 0;  // +8, +0xC: the bits that started a script
    int32_t result_ = 0, secondResult_ = 0;
    bool done_ = false;
    std::vector<uint8_t> missingSeen_;
};

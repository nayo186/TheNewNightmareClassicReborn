#pragma once

// The property animations of a G3DB bank (objects of kind 8 of the game's
// renderer, FUN_0041d956): keys that change a model's (or a light's) look over
// a while: shown or not, drawn blended, how, in a flat colour, which colour...
// The monsters set them off when a shot hits them (the bluish flash of
// light), from the table of effects of their record (+0xA0)

#include <cstdint>
#include <string>
#include <vector>

// A key: its value (three for colours) and its moment (ms)
struct PropertyKey {
    int value[3] = {};
    int time = 0;
};

// What a track changes (FUN_0041db04): of a model, 0 shown, 1 drawn blended
// (flag 8 of +0x15C), 2 the way it is blended (+0xE4), 3 in a flat colour
// (flag 4), 4 that colour, 5 flag 0x10 (not studied); of a light, 0 on, 4
// its colour, 6 its field +0x40 (0: it also lights the camera's scene), 7
// and 8 how fast its reach grows (8 at random)
struct PropertyTrack {
    int kind = 0;
    std::vector<PropertyKey> keys;
};

struct PropertyAnimation {
    int duration = 0;  // ms
    int start = 0;     // +4: the reach at the start, in 4096ths of cm (tracks 7 and 8)
    std::vector<PropertyTrack> tracks;
};

// Reads the property animations of a level's file (levels\<level>\<file>: its
// G3DB bank's +0x1C how many, +0x20 where, 0x14 bytes each). False if there
// is no bank
bool loadPropertyAnimations(const std::string& dataFolder, int level, const std::string& fileName,
                            std::vector<PropertyAnimation>& out);

// The same for any file of the data whose G3DB bank comes after its other
// chunks (WEAP, HAND, DRAM): the weapons' banks
bool loadPropertyAnimationsOf(const std::string& dataFolder, const std::string& relativePath,
                              std::vector<PropertyAnimation>& out);

// How a model looks (what the animations change; FUN_00418fe6 starts it so)
struct ModelLook {
    bool shown = true;
    bool blended = false;  // drawn over what is behind it, not hiding it
    int blend = 1;         // 0 half, 1 added, 2 darkening, 3 a quarter added (FUN_004891e0)
    bool flat = false;     // every point in the colour, not lit
    uint8_t colour[3] = {};  // 0..255: twice the key's value (FUN_00417511)
};

// How a light looks (a light of type 2 that an animation drives, the holder
// of kind 3 of the game's renderer: FUN_00414a7f)
struct LightLook {
    bool shown = false;
    uint8_t colour[3] = {};  // 0..255, the key's value as it is (FUN_004184cd)
    // Its +0x40 is 0: it lights the models too (FUN_0041b100); the scene's
    // mesh, every light on (FUN_0041c6d0)
    bool lightsModels = true;
    float reach = 0;          // cm (+0x30; FUN_00418566)
};

// One animation playing on a model or a light (FUN_0041da4d steps it,
// FUN_0041d9be starts it again, FUN_0041da23 ends it at once)
class PropertyPlayer {
public:
    // Starts an animation (nullptr: none)
    void start(const PropertyAnimation* animation);
    // Ends the one playing: what is left of it happens now
    void finish(ModelLook& look);
    // A frame: the keys of these milliseconds change the look
    void step(ModelLook& look, int milliseconds);
    // The keys played so far again, on a look made anew (the model shown or
    // hidden meanwhile: what the animation set stays set)
    void replay(ModelLook& look);
    // The same for a light: start (its reach from the animation's start
    // value, FUN_0041d9be), end at once, and a frame
    void start(const PropertyAnimation* animation, LightLook& look);
    void finish(LightLook& look);
    void step(LightLook& look, int milliseconds);
    bool playing() const { return animation_ && time_ < animation_->duration; }

private:
    const PropertyAnimation* animation_ = nullptr;
    int time_ = 0;
    int reach_ = 0;  // +0x1C: the reach in 4096ths of cm
};

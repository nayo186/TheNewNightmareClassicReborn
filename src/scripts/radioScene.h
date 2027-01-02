#pragma once

// The game's scenes of the radio (radio\N, started by function 158 of the
// scripts, FUN_0044eaa9; the game's object at +0x1EBC, FUN_00430d7a): Carnby
// or Aline take the radio out and talk with the other one, the game leading
// the hero and the camera while the voices of xa\ play.
//
// A file: a header of 16 bytes (+4: where the table of blocks starts, +8:
// how many blocks; both from 0x10) and blocks of orders. An order is its
// number (16 bits), and if it has 0x8000 the block to start when it is over
// (16 bits); then the size of its arguments (16 bits) and them (32 bits
// each). The scene starts block 0 (FUN_00431007): its orders run at once
// until one with a block to start, which waits: it becomes a watcher (16 at
// most), looked at every frame (FUN_00430dff) until it is over, and then its
// block starts. The scene ends when no watcher is left; then the numbered
// script given to function 158, if any, starts (FUN_0044da0a). The orders
// are the game's table at 0x4C5B68 (two functions each: start and "still
// going?"): docs/ALONE4_EXE.md.

#include <cstdint>
#include <string>
#include <vector>

// What the orders do in the game, done by the viewer
class RadioActions {
public:
    virtual ~RadioActions() = default;
    // 4: the camera to show, and the one shown
    virtual void requestCamera(int camera) = 0;
    virtual int shownCamera() const = 0;
    // 5, 6: the hero led by the scene (state 3, FUN_00437d10) or by the
    // player again (FUN_00436037)
    virtual void leadHero(bool byScene) = 0;
    // 7: the buttons the scene holds for the hero (FUN_00437ebc: 1 forward,
    // 2 back, 4 run); an animation asked for stops
    virtual void holdHeroButtons(uint32_t buttons) = 0;
    // 8: the hero goes to a marked place of the level (FUN_00437f7d), until
    // it gets there (FUN_00438000)
    virtual void walkHeroTo(int marker) = 0;
    virtual bool heroWalking() const = 0;
    // 9: the hero turns to face a marked place in some milliseconds
    // (FUN_00438014, FUN_00438147)
    virtual void turnHeroTo(int marker, int milliseconds) = 0;
    virtual bool heroTurning() const = 0;
    // 10: the hero plays an animation (an identifier, FUN_0043838f) until
    // its end; its moves always place the hero, the walls stopping it or not
    // (the flags of placeHero)
    virtual void playHeroAnimation(int identifier, bool walls) = 0;
    virtual bool heroAnimationPlaying() const = 0;
    // 11: the black bands of the scenes on or off (FUN_0043c89f: they come
    // in 3 pixels a frame up to 40 at the top and the bottom). (12,
    // FUN_00417376, only makes the game build its picture again)
    virtual void setCinemaBands(bool on) = 0;
    // 13: a voice of xa\ (FUN_00480e32), and whether it still plays
    virtual void playVoice(int voice) = 0;
    virtual bool voicePlaying() const = 0;
    // 16: an object of the level shown or hidden (FUN_0042ff0a: FUN_00468ad8,
    // as function 38 of the scripts; level 63's door of bars goes as the
    // last lever is pulled)
    virtual void showObject(int object, bool shown) = 0;
    // 20: a particle system thing of the level shown for some milliseconds
    // (FUN_0044f81d: the light of the other hero far away)
    virtual void showThing(int thing, int milliseconds) = 0;
    // 28: the flashlight on or off (FUN_00435751)
    virtual void setFlashlight(bool on) = 0;
    // 36: the hero at a marked place (FUN_00434a0e)
    virtual void putHeroAt(int marker) = 0;
    // 14: a slot of the level's sound bank played as a note with a left and
    // right volume (FUN_0049a4dd)
    virtual void playSound(int slot, int note, int left, int right) = 0;
    // 15: the hero takes an item and the game says so ("You take...",
    // FUN_0044d543), until the text box is closed (+0xA04)
    virtual void giveItemTold(int item) = 0;
    virtual bool textBoxShown() const = 0;
    // 19: a particle system thing of the level shown no more (FUN_0044f833)
    // 21, 22: a light of the list +0x3C8 on, its animation played again
    // (FUN_0044fa60), or off (FUN_0044faa5)
    virtual void setOther(int other, bool on) = 0;
    // 30, 31, 45: what a character of the scenes does (core/levelLogic.h,
    // LevelMover: FUN_0042a16d, FUN_0042a61e, FUN_0042ade5)
    virtual void setMoverState(int mover, int state) = 0;
    // 32: it plays an animation once (FUN_004297dd), until it is over
    // (FUN_0042981c)
    virtual void moverAnimation(int mover, int animation) = 0;
    virtual bool moverAnimating(int mover, int animation) const = 0;
    // 33: it goes to a marked place (FUN_0042a1da), until there (FUN_0042a25d)
    virtual void moverGoesTo(int mover, int marker) = 0;
    virtual bool moverGoing(int mover) const = 0;
    // 34: it turns to face a marked place in some milliseconds (FUN_0042a271),
    // until it has (FUN_0042a509)
    virtual void moverTurnsTo(int mover, int marker, int milliseconds) = 0;
    virtual bool moverTurning(int mover) const = 0;
    // 35: it is put at a marked place (FUN_0042a526)
    virtual void moverAt(int mover, int marker) = 0;
    // 38, 39, 41, 52, 53: an actor's behaviour (FUN_00452586); it walks to a
    // point of the map of ways (FUN_00452697) until its behaviour is not 5 any more
    // (FUN_004547ab); it is put at one (FUN_004546c4); it appears or goes
    // away (FUN_0045148d, FUN_00451506; with another value, to act)
    virtual void setActorBehaviour(int actor, int behaviour) = 0;
    virtual void actorGoesTo(int actor, int way) = 0;
    virtual bool actorGoing(int actor) const = 0;
    virtual void actorAt(int actor, int marker) = 0;
    virtual void actorAppears(int actor, bool toAct) = 0;
    virtual void actorLeaves(int actor, bool otherWay) = 0;
    // 42: the scene goes to black in some milliseconds, the game waiting
    // (FUN_00419571); 43: a flash (FUN_004194b5); 44: the screen shakes
    // (FUN_004194cd)
    virtual void fadeOut(int milliseconds) = 0;
    virtual void flash(int strength, int milliseconds) = 0;
    virtual void shakeScreen(int amplitude, int milliseconds) = 0;
    // 46, 47, 48: the weapon in the hand kept (FUN_0046dc93), back in the
    // hand (FUN_0046dcc1), or another one taken (FUN_0046d4e3; -1: none)
    virtual void keepWeapon() = 0;
    virtual void weaponBack() = 0;
    virtual void holdWeapon(int weapon) = 0;
    // 49, 50: the hero drawn with the model of an object of the level (its
    // own one hidden after 2 seconds, FUN_00438410, FUN_00438520) and with its
    // own again (FUN_00438624)
    virtual void heroTakesObjectModel(int object) = 0;
    virtual void heroOwnModel() = 0;
    // 17: an object of the level (with a model) plays an animation
    // (FUN_00468ca7), until it is over (FUN_00468cc7)
    virtual void animateObject(int object, int animation) = 0;
    virtual bool objectAnimating(int object) const = 0;
};

class RadioScene {
public:
    // Starts a scene from its file (radio\N): its block 0 runs at once. The
    // numbered script to start when it is over (-1: none). False if it cannot
    // be read
    bool start(const std::string& path, int scriptAfter, RadioActions& actions);
    // Whether a scene runs
    bool running() const { return running_; }
    // One frame of the scene, milliseconds since the one before (FUN_00430dff).
    // When it is over, the numbered script to start (-1: none) goes to
    // scriptAfter and running() is false
    void step(float milliseconds, RadioActions& actions, int& scriptAfter);
    // Stops it at once (FUN_004311f2)
    void stop();
    // The orders the game has that the scene used and are not done
    const std::vector<int>& missingOrders() const { return missing_; }

private:
    struct Watcher {
        int order = -1;    // -1: free
        int block = 0;     // started when it is over
        size_t arguments = 0;
        float time = 0;    // milliseconds since it started
    };
    int32_t argument(size_t at, int index) const;
    void startBlock(int block, RadioActions& actions);
    // Starts an order; false if the block stops after it (order 42)
    bool startOrder(int order, size_t arguments, RadioActions& actions);
    bool stillGoing(Watcher& w, RadioActions& actions);
    void noteMissing(int order);

    // Order 42 stops the block that has it while the scene goes to black
    // (the game waits for the fade): the block goes on from here at the next
    // step
    bool paused_ = false;
    size_t pausedAt_ = 0;
    float pauseLeft_ = 0;
    void runFrom(size_t at, RadioActions& actions);

    std::vector<uint8_t> data_;
    std::vector<uint32_t> blocks_;
    Watcher watchers_[16];
    bool running_ = false;
    bool ended_ = false;  // order 37 ended the scene: no block starts again
    int block_ = -1;      // the block whose orders run
    // Ours: in cs\c703_131 (level 77) block 6 sends the old man who just fell
    // (character 0) to marked place 0, out of sight, as Aline walks to kneel
    // by him; the PS2 scene does it only after the shot (its block 7) and in
    // the GOG game he lies there while she tends him, so that one order is
    // left out
    bool keepsOldMan_ = false;
    int scriptAfter_ = -1;
    std::vector<int> missing_;
};

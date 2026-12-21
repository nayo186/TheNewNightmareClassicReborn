#pragma once

// The scripts of a level: several machines at once (a script can wait for
// frames), the game's variables they share (0x418 bytes) and the state of the
// game (both kept from level to level: what has been done in the game), and
// the 203 functions of the game they call (table at 0x4C7878, FUN_004667ac;
// docs/SCRIPTS.md says what each does and which are done). A script that
// calls one not done yet goes on as if it had done nothing, and the number is
// noted (missingFunctions).
//
// The game hands scripts pointers to its objects (the game, the state of the
// game, the level, the character, the things of the level) and they give them
// back to other functions; here they get handles instead (a kind and a
// number), which those functions understand.

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "inventory.h"
#include "levelLogic.h"
#include "scriptMachine.h"

// The state of the game the scripts change (the game's object at
// game + 0x100, FUN_00432020): kept from level to level
struct GameState {
    // A new game: the first 0x98 levels can be lit, each with the value 1
    // (FUN_00431d29, called with 1 by 0x479B03): the hero's file of the
    // level, Carnby01 (loadLevelData, 0x44BEBD)
    GameState() { std::fill(levels, levels + kLitLevels, uint8_t(0x21)); }
    static constexpr int kLitLevels = 0x98;
    uint8_t levels[256] = {};      // per level (+0x274): low 4 bits a value, 0x10 lit, 0x20 can be lit
    uint8_t story[16] = {};        // bits of what has happened (+0x1080; functions 179, 180)
    uint8_t done[16] = {};         // bits: numbers the ranked list takes no more (+0x103C)
    // What the level's things with a model kept when their level was left or
    // the game saved (+0xB0C; FUN_00468a66, FUN_004689de): for the things
    // with flag 0x01, at their number (+0x1E): 0x01 kept, 0x02 seen, 0x04
    // their glint seen
    uint8_t objects[256] = {};
    // What the level's actors kept when their level was left or the game
    // saved (+0x30C, 8 bytes at their number +0xA; FUN_004555ef, taken back
    // by FUN_00455422): first word bit 0 kept, 1..8 behaviour, 9..18 life,
    // 19 +0x4D, 20 shown, 21 invulnerable, 22..29 the way point it goes to;
    // second word 0..7 its place on its way, 8..11 +0x2AA, 12..13 presence
    uint32_t actors[256][2] = {};
    int32_t pair[2] = {};          // +0x1074, +0x1078 (functions 161, 162)
    int life = 100;                // the hero's life points (+0xC; 100 at most, FUN_00435338)
    // A list of up to 16 numbers ranked by a value (+0x104C; functions 9, 10, 27)
    std::vector<std::pair<uint8_t, uint8_t>> ranked;
    // What the hero carries (functions 13, 23, 24, 25, 160, 164, 165)
    Inventory inventory;
    // The game's timers (game +0x1E1C and +0x1E5C: two banks of 8; functions
    // 88/89 set one, 6/7 read it, 14/15 stop it): milliseconds left (-1:
    // free) and the numbered script started when they run out (FUN_0044e12b)
    struct Timer {
        int32_t milliseconds = -1;
        int32_t script = 0;
    };
    Timer timers[2][8];
    // Two values of the music the scripts set (+0x114 and +0x110 of the
    // state; functions 57, 58): the game keeps them and does not use them
    uint8_t musicValue114 = 0, musicValue110 = 0;
};

// What the functions of the game ask of the rest of the game (the screen,
// the hero, the voices...), done by the viewer
class ScriptWorld {
public:
    virtual ~ScriptWorld() = default;
    // The fade of the scene (FUN_004231a5; drawn after it each frame while
    // it lasts, then no more): over some milliseconds a value goes from
    // `from` to `to` (0..255); black: the scene is darkened by it (255 all
    // black: blend SRC_ALPHA, SRC_ALPHA with alpha 255 - value), else white is
    // added by it (SRC_ALPHA, ONE)
    virtual void fadeScene(bool black, int from, int to, int milliseconds) = 0;
    // The scene to black over some milliseconds with the whole game waiting
    // for it: only the fade is drawn, nothing moves and no button counts
    // (FUN_00419571 draws it in a loop of its own)
    virtual void fadeOutWaiting(int milliseconds) = 0;
    // The screen shaken for some milliseconds by up to amplitude/2 pixels a
    // way (FUN_004227df, FUN_00497756)
    virtual void shakeScreen(int amplitude, int milliseconds) = 0;
    // The black bands at the top and the bottom (+0xA06 of the game's text
    // screen, FUN_0043c908: they come in and go out 3 pixels a frame, up to 40)
    virtual void setCinemaBands(bool on) = 0;
    // The pad shakes with a strength for some milliseconds (FUN_00435447)
    virtual void rumble(int strength, int milliseconds) = 0;
    // The bank (0 or 1) a file of midi\ goes to and the names of its
    // sequences ("\midi\carnby\jardin3"; the byte 4 of its MIDB, which
    // FUN_004982cf leaves in DAT_0052891c); -1 if it cannot be read
    virtual int musicFileBank(const std::string& file, std::vector<std::string>& sequences) = 0;
    // The pad stops shaking (FUN_0043540e: the hero's +0x310, +0x314 and
    // +0x320 cleared; functions 23, 42, 63, 104, 111, 113 and 182)
    virtual void stopRumble() = 0;
    // A voice of xa\ (FUN_00480e32), and whether one plays (FUN_00480ecb)
    virtual void playVoice(int voice) = 0;
    virtual bool voicePlaying() const = 0;
    // A book of book\ to read (FUN_004312be: "\book\STELE52")
    virtual void openBook(const std::string& name) = 0;
    // The game ends (FUN_0044d344): 0 its end (the last video), 1 lost (the
    // picture \DOC\GAMEOVER), 3 back to the title
    virtual void endGame(int how) = 0;
    // The hero led by the scripts (function 124: state 3, FUN_00437d10) or by
    // the player again (77, FUN_00436037), at once: what the script asks of
    // it next (an animation) comes after
    virtual void leadHero(bool led) = 0;
    // The buttons held for the hero while led (function 1, FUN_00437ebc: 1
    // forward, 2 back, 4 run)
    virtual void holdHeroButtons(uint32_t buttons) = 0;
    // The hero plays an animation (an identifier) to its end, its moves and
    // turns placing it, the walls stopping it or not and the floor holding it
    // or not (off: it goes up and down as the animation does, a climb;
    // FUN_0043838f, placeHero), and whether it still plays (FUN_004383fc)
    virtual void heroAnimation(int identifier, bool walls, bool floor) = 0;
    virtual bool heroAnimating() const = 0;
    // The hero turns to face a marked place (or away from it) in some
    // milliseconds (FUN_00438014)
    virtual void turnHeroTo(int marker, int milliseconds, bool away) = 0;
    // The hero goes along the line between two marked places (a ladder, a
    // ledge: FUN_00437870), from `start` of it (0 its first place, 1 the
    // other): while the buttons of forwardMask are held it plays `forward`
    // and goes on as it moves, with backMask `back` and goes back, else `idle`
    virtual void heroOnPath(int from, int to, int idle, int forward, int back, uint32_t forwardMask,
                            uint32_t backMask, float start) = 0;
    // Function 78: the hero's state 2 (FUN_00437ce0): the game does nothing
    // with it (FUN_00437cf8): no keys, no moves, until function 77, 124 or 76
    virtual void holdHero() = 0;
    // Whether the flashlight lights a marked place (FUN_00422e76)
    virtual bool markerLit(int marker) const = 0;
    // Whether the hero aims at a marked place, within some degrees
    // (FUN_004357f0: only with the aim button held)
    virtual bool heroAimsAt(int marker, int degrees) const = 0;
    // Where the hero looks, in degrees (FUN_0043a35f)
    virtual int heroHeading() const = 0;
    // The item in the left hand (+0x10 of the game's left hand, game +0x1DF0:
    // lefthand\<hero>\handN)
    virtual int leftHand() const = 0;
    // The buttons of the pad or the keys (the game's input, 0x5C4738): held
    // (+0x10) or pressed this frame (+0x1C); bits 1 right, 2 left, 4 forward,
    // 8 back, 0x10 action, 0x20 run, 0x80 flashlight, 0x100 aim
    virtual uint32_t inputBits(bool pressed) const = 0;
};

class LevelScripts {
public:
    LevelScripts();

    // The level whose scripts run (its DRAM block, texts, collision map...),
    // and its number. Stops the scripts that were running and any question
    // or message; the game's variables and state stay. nullptr: none
    void setLevel(LevelLogic* level, int number);

    // The camera shown now (function 87 tells it; FUN_00449af1)
    void setShownCamera(int camera) { shownCamera_ = camera; }

    // Starts the script at a place of the level's block on a free machine
    // (FUN_004629a6); nothing if there is none free or no script there.
    // False if it could not start
    bool startScript(uint32_t script, const std::vector<int32_t>& parameters = {});
    // How many machines run a script now
    int busyMachines() const;

    // Starts the level's script with that number (FUN_0044a1b7). False if it
    // has none
    bool startEvent(int number, const std::vector<int32_t>& parameters = {});

    // Runs every machine that has a script for this frame; milliseconds since
    // the frame before
    void runFrame(float milliseconds);

    // What scripts asked the viewer for (-1: nothing); asking clears it:
    // a camera (functions 3, 199), a level to go to (4), a marked place of
    // the level to put the character at (72)
    int takeCameraRequest();
    // Whether the camera asked for came from function 199: the level's
    // mark (+0x1C, FUN_0044bd11) that loads the camera's files N + 30 when
    // the hero holds the blue lens (left hand 3, loadCamera 0x44C1AD)
    bool cameraRequestWithLens() const { return cameraRequestLens_; }
    int takeLevelRequest();
    int takeMarkerRequest();

    // Sounds the scripts asked for (functions 45, 47, 48), for the viewer to
    // play; asking clears them. A sound is a slot of the level's bank (0),
    // played as a note (60: its own pitch) with a left and right volume
    // (0..127); the handle is the game's (bank << 16 | channel, FUN_0049a4dd)
    struct SoundRequest {
        enum Kind { Play, Stop, StopAll } kind = Play;
        int32_t handle = -1;
        int slot = 0, note = 60, left = 127, right = 127;
    };
    std::vector<SoundRequest> takeSoundRequests();
    void requestSound(const SoundRequest& request) { sounds_.push_back(request); }
    int nextSoundChannel() { return soundChannel_++ % 16; }

    // The weapons of the hero (cweap.csv, aweap.csv): taking their
    // ammunition counts by them. Kept by the caller
    void setWeapons(const std::vector<WeaponCharacteristics>* weapons) { weapons_ = weapons; }
    const std::vector<WeaponCharacteristics>& weapons() const;

    // What the scripts asked of the music and the ambient sounds (functions
    // 93: load a file of midi\; 94: play a sequence by its name on a channel
    // of the state, its number given to the script; 51: its section; 52:
    // stop it; 53: its volume; 95: move its volume in some seconds), for the
    // viewer; asking clears them
    struct MusicRequest {
        enum Kind { Load, Play, Section, Stop, Volume, Fade } kind = Load;
        int channel = -1;
        std::string name;
        int a = 0, b = 0, c = 0, d = 0;  // Play: left, right, section, repeats; Section: section,
                                         // repeats; Volume/Fade: left, right (, seconds)
    };
    std::vector<MusicRequest> takeMusicRequests();
    void requestMusic(const MusicRequest& request) { music_.push_back(request); }
    // The channel of a sequence (the one with its name, else a free one;
    // FUN_00433122), -1 if none is free; it belongs to the bank of the file
    // loaded with that sequence
    int musicChannel(const std::string& sequence);
    // A channel stopped (52), or all at a new game, are free again
    void freeMusicChannel(int channel);
    void freeMusicChannels();
    // A file of midi\ loaded (93, or a game loaded): it takes the place of
    // the one in its bank, whose channels are free again (FUN_00432f63,
    // FUN_00433086). Its bank, -1 if it cannot be read
    int musicFileLoaded(const std::string& file);
    // A channel playing a sequence again (a game loaded)
    void setMusicChannel(int channel, const std::string& sequence);
    // The sequence a channel plays ("" if it is free)
    std::string musicChannelSequence(int channel) const;

    // Items the hero has just taken with the game telling it (function 23:
    // the game shows "You take..." from item\IT3D_N), for the viewer; asking
    // clears them. Each: the item and how many
    std::vector<InventoryItem> takePickups();
    void notePickup(int item, int count) { pickups_.push_back({ item, count }); }

    // The effects the scripts asked for, for the viewer; asking clears them:
    // a particle system of the level shown for some milliseconds (function
    // 117: the thing's number, -1 always; FUN_0044f81d), the rain on or off
    // (105, FUN_0044a179), a flash of light over the whole scene (174:
    // its strength 0..255 for 100 milliseconds, FUN_00423059: lightning) and
    // the water's surface (44: a point of the level's list, -1 none;
    // FUN_0044a113)
    struct EffectRequest {
        enum Kind { ShowThing, Rain, Flash, Water } kind = ShowThing;
        int a = 0, b = 0;  // ShowThing: thing, milliseconds; Rain: on; Flash: strength; Water: point
    };
    std::vector<EffectRequest> takeEffectRequests();
    void requestEffect(const EffectRequest& request) { effects_.push_back(request); }

    // A scene of the radio (function 158: its file, "\radio\76", and the
    // numbered script to start when it is over), for the viewer; asking
    // clears it (empty name: none)
    struct RadioRequest {
        std::string name;
        int script = -1;
    };
    RadioRequest takeRadioRequest();
    // The hero calls on the radio (FUN_0044e02c: the radio key, function
    // 11): the level's numbered script 30000 if asked and it has one, else
    // the most urgent message of the ranked list (radio\N, then marked done
    // and taken out), else the hero's own (radio\103 Carnby, 104 Aline,
    // FUN_0044e0b5)
    void callRadio(bool levelScript);
    // The radio scene played when no message waits (+0x1EB8 of the game:
    // FUN_0044d0a3 by hero, function 19)
    void setDefaultRadio(int number) { defaultRadio_ = number; }
    void requestRadio(const RadioRequest& request) { radio_ = request; }

    // Numbers of the functions of the game that scripts called and are not
    // done yet, as they were first called
    const std::vector<int>& missingFunctions() const { return missing_; }

    // A question on the screen (function 108): a text of the level and its
    // answers (another text split at each @: "Yes@No"). The script waits until
    // it is answered (number of the answer, from 0)
    struct Question {
        std::string text;
        std::vector<std::string> answers;
    };
    // Answered, it is no longer shown, though the script takes the answer
    // only when it runs again (not while a picture of function 63 stops the game)
    const Question* question() const { return asking_ && answer_ < 0 ? &question_ : nullptr; }
    void answer(int chosen);

    // A full-screen picture (functions 8, 63: "\doc\101_51_A", a VRM of
    // the data): the game stops while it shows. Function 8's: for some
    // milliseconds (-1: always) or until one of its buttons (the game's pad
    // bits) is pressed after being let go, and the script goes on once it is
    // closed; function 63's (held): the script goes on at once and it stays
    // behind the next message, until that one is closed
    struct Document {
        std::string name;
        int milliseconds = -1;
        uint32_t buttons = 0;
        bool held = false;
    };
    const Document* document() const { return showingDocument_ && !documentClosed_ ? &document_ : nullptr; }
    // A video (function 42: its number in MOVIES.TXT): the script waits until
    // it is over (-1: none asked)
    int movie() const { return showingMovie_ && !movieClosed_ ? movie_ : -1; }
    void closeMovie() { movieClosed_ = true; }
    bool viewMovie(int number);  // true once over
    void closeDocument();

    // A puzzle screen (functions 104, 113: "\int\Mg106_01", FUN_00473a1a):
    // the game stops while it shows; it is opened with a value (and 113 a
    // second) and gives back a result (and a second, function 125 reads it)
    struct Puzzle {
        std::string name;
        int32_t value = 0, secondValue = 0;
    };
    const Puzzle* puzzle() const { return showingPuzzle_ && !puzzleClosed_ ? &puzzle_ : nullptr; }
    void closePuzzle(int32_t result, int32_t secondResult);
    // True once closed, with its results
    bool viewPuzzle(const std::string& name, int32_t value, int32_t secondValue, int32_t& result,
                    int32_t& secondResult);
    // The second result of the last screen (DAT_00508278: 0 after one opened
    // by 104)
    int32_t lastPuzzleSecond() const { return lastPuzzleSecond_; }
    void setLastPuzzleSecond(int32_t value) { lastPuzzleSecond_ = value; }
    bool viewDocument(const std::string& name, int milliseconds, uint32_t buttons);  // true once closed
    void holdDocument(const std::string& name);

    // A message on the screen (functions 107, 109, 154): the script goes on at
    // once; it stays until closed
    const std::string* message() const { return showingMessage_ ? &message_ : nullptr; }
    void closeMessage() { showingMessage_ = false; }
    // How the message shows: in the game's text box (functions 107, 109,
    // FUN_0043ce5f; 107 fades in) or as a subtitle waiting for the use button
    // (154, FUN_0043d661)
    enum class MessageStyle { Box, BoxFading, Subtitle };
    MessageStyle messageStyle() const { return messageStyle_; }
    // The subtitle of the game (+0x1DC0): a text of the level shown at the
    // bottom left while the scripts go on (function 110), until function 92
    // clears it (empty: none)
    const std::string& subtitle() const { return subtitle_; }
    void setSubtitle(const std::string& text) { subtitle_ = text; }

    // The rest of the game the functions ask things of (nullptr: none; kept by
    // the caller)
    void setWorld(ScriptWorld* world) { world_ = world; }
    ScriptWorld* world() const { return world_; }
    // The numbered script started when the hero shoots (hero +0x334, function
    // 155; FUN_004346c0), -1 none
    int shotScript() const { return shotScript_; }
    void setShotScript(int script) { shotScript_ = script; }
    // A mark of the game for its tests (DAT_004C809C bit 0; function 186)
    bool testMark() const { return testMark_; }
    void setTestMark(bool on) { testMark_ = on; }
    // A mark of the hero (+0x340, function 200; 1 at first): its use is not known
    bool heroMark340() const { return heroMark340_; }
    void setHeroMark340(bool on) { heroMark340_ = on; }

    // For the functions of the game (scripts/levelScripts.cpp)
    void requestCamera(int camera, bool lens)
    {
        cameraRequest_ = camera;
        cameraRequestLens_ = lens;
    }
    void requestLevel(int level) { levelRequest_ = level; }
    void requestMarker(int marker) { markerRequest_ = marker; }
    int ask(int text, int answers);  // the answer once given, -1 while waiting
    void showMessage(int text, MessageStyle style = MessageStyle::Box);
    // A text of the level (empty if there is none)
    std::string levelText(int number) const { return text(number); }
    const std::string& text(int number) const;
    GameState& state() { return state_; }
    // The game variables the scripts share (0x418 bytes; kept with a saved game)
    std::vector<uint8_t>& variables() { return variables_; }
    const GameState& state() const { return state_; }
    LevelLogic* level() { return level_; }
    int levelNumber() const { return levelNumber_; }
    int shownCamera() const { return shownCamera_; }
    // The item the hero uses from the inventory, for the zone's script
    // (FUN_00449e10 keeps it at +0xF0; function 60 reads it)
    void setUsedItem(int item) { usedItem_ = item; }
    int usedItem() const { return usedItem_; }

private:
    static void noteMissing(int number, void* context);

    ScriptWorld* world_ = nullptr;
    int shotScript_ = -1;
    bool testMark_ = true;
    bool heroMark340_ = true;

    LevelLogic* level_ = nullptr;
    int levelNumber_ = -1;
    int shownCamera_ = -1;
    std::vector<uint8_t> variables_;
    GameState state_;
    std::vector<std::unique_ptr<ScriptMachine>> machines_;
    std::vector<ScriptNative> functions_;
    std::vector<int> missing_;
    int cameraRequest_ = -1, levelRequest_ = -1, markerRequest_ = -1;
    bool cameraRequestLens_ = false;
    int usedItem_ = -1;
    std::vector<SoundRequest> sounds_;
    int soundChannel_ = 0;
    const std::vector<WeaponCharacteristics>* weapons_ = nullptr;
    std::vector<InventoryItem> pickups_;
    std::vector<EffectRequest> effects_;
    MessageStyle messageStyle_ = MessageStyle::Box;
    std::string subtitle_;
    RadioRequest radio_;
    int defaultRadio_ = 103;
    std::vector<MusicRequest> music_;
    // The channels of the state (FUN_00433122: 0x14 bytes each): the sequence
    // of each ("" free) and the bank of its file (+0x11)
    struct MusicChannel {
        std::string sequence;
        int bank = -1;
    };
    std::vector<MusicChannel> musicChannels_;
    std::vector<std::string> bankSequences_[2];  // the sequences of the file loaded in each bank
    Question question_;
    bool asking_ = false;
    int answer_ = -1;
    std::string message_;
    bool showingMessage_ = false;
    Document document_;
    bool showingDocument_ = false, documentClosed_ = false;
    Puzzle puzzle_;
    bool showingPuzzle_ = false, puzzleClosed_ = false;
    int32_t puzzleResult_ = 0, puzzleSecond_ = 0, lastPuzzleSecond_ = 0;
    int movie_ = -1;
    bool showingMovie_ = false, movieClosed_ = false;
};

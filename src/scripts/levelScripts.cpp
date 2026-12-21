#include "levelScripts.h"

#include "actorBrain.h"

#include <algorithm>
#include <cstdlib>

namespace {

constexpr size_t kFunctionCount = 0xCB;     // table at 0x4C7878
constexpr size_t kStackSize = 0xA00;        // FUN_004667ac
constexpr size_t kGameVariables = 0x418;
constexpr size_t kMachineCount = 16;
constexpr size_t kRankedMost = 16;

// Handles for the objects of the game: kind in the top byte, a number below
enum HandleKind : uint32_t {
    kGameHandle = 1,   // the game (function 26)
    kStateHandle,      // the state of the game (22)
    kLevelHandle,      // the level (33)
    kHeroHandle,       // the character the player leads (71)
    kListHandle = 8,   // + a LevelList: a thing of one of the level's lists
};

int32_t handle(uint32_t kind, int number = 0)
{
    return int32_t((kind << 24) | (uint32_t(number) & 0xFFFFFFu));
}

LevelScripts& scriptsOf(void* context)
{
    return *static_cast<LevelScripts*>(context);
}

uint8_t& levelByte(LevelScripts& s, int level)
{
    static uint8_t none = 0;
    return level >= 0 && level < 256 ? s.state().levels[level] : (none = 0);
}

constexpr uint8_t kLevelLit = 0x10, kLevelCanBeLit = 0x20;

bool levelLit(LevelScripts& s, int level)
{
    const uint8_t b = levelByte(s, level);
    return (b & kLevelCanBeLit) != 0 && (b & kLevelLit) != 0;
}

void setBit(uint8_t& b, uint8_t bit, bool on)
{
    b = on ? uint8_t(b | bit) : uint8_t(b & ~bit);
}

// ---------------------------------------------------------------------------
// The functions of the game (numbers of the table at 0x4C7878; docs/SCRIPTS.md)

// 3, 199: show the camera of argument 0 (FUN_00462d39, FUN_004665b4); 199
// with the level's mark for the blue lens (FUN_0044bd11 with 1)
NativeResult setCamera(ScriptMachine& m, void* c)
{
    scriptsOf(c).requestCamera(m.argument(0), false);
    return NativeResult::Continue;
}

NativeResult setLensCamera(ScriptMachine& m, void* c)
{
    scriptsOf(c).requestCamera(m.argument(0), true);
    return NativeResult::Continue;
}

// 4: go to the level of argument 0 (FUN_0044dcef)
NativeResult goToLevel(ScriptMachine& m, void* c)
{
    scriptsOf(c).requestLevel(m.argument(0));
    return NativeResult::Continue;
}

// 20: a random number from 0 to argument 0 - 1, in the slot after it
NativeResult randomNumber(ScriptMachine& m, void*)
{
    const int32_t below = m.argument(0);
    m.setArgument(4, below > 0 ? std::rand() % below : 0);
    return NativeResult::Continue;
}

// 22, 26, 33, 71: the state of the game, the game, the level, the character
NativeResult stateObject(ScriptMachine& m, void*)
{
    m.setArgument(0, handle(kStateHandle));
    return NativeResult::Continue;
}

NativeResult gameObject(ScriptMachine& m, void*)
{
    m.setArgument(0, handle(kGameHandle));
    return NativeResult::Continue;
}

NativeResult levelObject(ScriptMachine& m, void*)
{
    m.setArgument(0, handle(kLevelHandle));
    return NativeResult::Continue;
}

// 60: the item used from the inventory (+0xF0 of the level, FUN_00449e10)
NativeResult itemUsed(ScriptMachine& m, void* c)
{
    m.setArgument(4, scriptsOf(c).usedItem());
    return NativeResult::Continue;
}

NativeResult heroObject(ScriptMachine& m, void*)
{
    m.setArgument(0, handle(kHeroHandle));
    return NativeResult::Continue;
}

// 65, 37, 166, 116, 129: thing number argument 0 of a list of the level (0
// for none), in the slot after it
template <LevelList list> NativeResult listThing(ScriptMachine& m, void* c)
{
    LevelLogic* level = scriptsOf(c).level();
    const int32_t number = m.argument(0);
    const bool known = level && number >= 0 && number < level->listSizes[list];
    m.setArgument(4, known ? handle(kListHandle + list, number) : 0);
    return NativeResult::Continue;
}

// 31, 32: the value (low 4 bits) of level argument 4 (FUN_00432033, FUN_00432076)
NativeResult setLevelValue(ScriptMachine& m, void* c)
{
    uint8_t& b = levelByte(scriptsOf(c), m.argument(4));
    b = uint8_t((b & 0xF0) | uint8_t(m.argument(8)));
    return NativeResult::Continue;
}

NativeResult levelValue(ScriptMachine& m, void* c)
{
    m.setArgument(8, levelByte(scriptsOf(c), m.argument(4)) & 0x0F);
    return NativeResult::Continue;
}

// 67 to 70: whether level argument 0 is lit, can be lit (FUN_004320e7,
// FUN_00432096, FUN_0043217f, FUN_0043212e). Setting them for the level shown
// makes the game redo its lights and camera (FUN_0044be2d): the viewer does
// it after the frame's scripts, when the level's light is not the one shown
NativeResult isLevelLit(ScriptMachine& m, void* c)
{
    m.setArgument(4, levelLit(scriptsOf(c), m.argument(0)) ? 1 : 0);
    return NativeResult::Continue;
}

NativeResult setLevelLit(ScriptMachine& m, void* c)
{
    setBit(levelByte(scriptsOf(c), m.argument(0)), kLevelLit, m.argument(4) != 0);
    return NativeResult::Continue;
}

NativeResult canLevelBeLit(ScriptMachine& m, void* c)
{
    m.setArgument(4, (levelByte(scriptsOf(c), m.argument(0)) & kLevelCanBeLit) != 0 ? 1 : 0);
    return NativeResult::Continue;
}

NativeResult setLevelCanBeLit(ScriptMachine& m, void* c)
{
    setBit(levelByte(scriptsOf(c), m.argument(0)), kLevelCanBeLit, m.argument(4) != 0);
    return NativeResult::Continue;
}

// 34, 35: whether the level shown is lit, and switching its light (FUN_00449a6b,
// FUN_0044bd50; argument 0 the level)
NativeResult isThisLevelLit(ScriptMachine& m, void* c)
{
    LevelScripts& s = scriptsOf(c);
    m.setArgument(4, levelLit(s, s.levelNumber()) ? 1 : 0);
    return NativeResult::Continue;
}

NativeResult switchThisLevelLight(ScriptMachine&, void* c)
{
    LevelScripts& s = scriptsOf(c);
    setBit(levelByte(s, s.levelNumber()), kLevelLit, !levelLit(s, s.levelNumber()));
    return NativeResult::Continue;
}

// 179, 180: a bit of what has happened in the story (FUN_0043298f, FUN_004329cf)
NativeResult storyBit(ScriptMachine& m, void* c)
{
    const int32_t bit = m.argument(4);
    const bool on = bit >= 0 && bit < 128 && (scriptsOf(c).state().story[bit >> 3] & (1 << (bit & 7))) != 0;
    m.setArgument(8, on ? 1 : 0);
    return NativeResult::Continue;
}

NativeResult setStoryBit(ScriptMachine& m, void* c)
{
    const int32_t bit = m.argument(4);
    if (bit >= 0 && bit < 128)
        scriptsOf(c).state().story[bit >> 3] |= uint8_t(1 << (bit & 7));
    return NativeResult::Continue;
}

// The pad stops shaking (FUN_0043540e), as some functions do first
void stopRumble(void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->stopRumble();
}

// 13, 23: take an item (argument 4; the state is argument 0), one of it;
// 23 also shows it taken ("You take...", FUN_0044d543) and stops the pad
// shaking (FUN_0043540e)
NativeResult takeOneItem(ScriptMachine& m, void* c)
{
    LevelScripts& s = scriptsOf(c);
    takeItem(s.state().inventory, m.argument(4), 1, s.weapons());
    return NativeResult::Continue;
}

NativeResult pickUpItem(ScriptMachine& m, void* c)
{
    stopRumble(c);
    LevelScripts& s = scriptsOf(c);
    takeItem(s.state().inventory, m.argument(4), 1, s.weapons());
    s.notePickup(m.argument(4), 1);
    return NativeResult::Continue;
}

// 182: take some of an item (argument 8, at least 1) and say so, as 23
NativeResult pickUpItems(ScriptMachine& m, void* c)
{
    stopRumble(c);
    LevelScripts& s = scriptsOf(c);
    const int count = std::max(m.argument(8), 1);
    takeItem(s.state().inventory, m.argument(4), count, s.weapons());
    s.notePickup(m.argument(4), count);
    return NativeResult::Continue;
}

// 8: a full-screen picture (FUN_00487038): its name at 8, how long at 0x88
// (milliseconds, -1 always) and the buttons that close it at 0x8C (once
// let go: FUN_004a456b); the script waits until it is closed
NativeResult showPicture(ScriptMachine& m, void* c)
{
    return scriptsOf(c).viewDocument(m.textArgument(8), m.argument(0x88), uint32_t(m.argument(0x8C)))
               ? NativeResult::Continue
               : NativeResult::Retry;
}

// 104: a puzzle screen (its file, a text at 4) opened with argument 0; its
// result goes to 0x84 (FUN_00464cce). 113: with two values (0, 4; the file
// at 8), the result at 0x88 (FUN_00465072). 125: the second result of the
// last one (at 0; FUN_00465320)
NativeResult openPuzzle(ScriptMachine& m, void* c)
{
    stopRumble(c);  // FUN_0043540e
    int32_t result = 0, second = 0;
    if (!scriptsOf(c).viewPuzzle(m.textArgument(4), m.argument(0), 0, result, second))
        return NativeResult::Retry;
    m.setArgument(0x84, result);
    scriptsOf(c).setLastPuzzleSecond(0);
    return NativeResult::Continue;
}

NativeResult openPuzzleTwo(ScriptMachine& m, void* c)
{
    stopRumble(c);  // FUN_0043540e
    int32_t result = 0, second = 0;
    if (!scriptsOf(c).viewPuzzle(m.textArgument(8), m.argument(0), m.argument(4), result, second))
        return NativeResult::Retry;
    m.setArgument(0x88, result);
    scriptsOf(c).setLastPuzzleSecond(second);
    return NativeResult::Continue;
}

NativeResult readLastPuzzleSecond(ScriptMachine& m, void* c)
{
    m.setArgument(0, scriptsOf(c).lastPuzzleSecond());
    return NativeResult::Continue;
}

// 63: the picture is put and the script goes on (FUN_00464069): it stays
// behind the message that follows (functions 107, 109) and goes when that
// one is closed (FUN_0043ce5f lets it go, FUN_004870ad)
NativeResult showPictureUntilKey(ScriptMachine& m, void* c)
{
    stopRumble(c);
    scriptsOf(c).holdDocument(m.textArgument(8));
    return NativeResult::Continue;
}

// 42: a video by its number in MOVIES.TXT (argument 0; 4: how it may be
// skipped, FUN_004811cf); the pad stops shaking (FUN_0043540e) and the
// script waits until it is over (FUN_00463908)
NativeResult playMovie(ScriptMachine& m, void* c)
{
    stopRumble(c);
    return scriptsOf(c).viewMovie(m.argument(0)) ? NativeResult::Continue : NativeResult::Retry;
}

// 124, 77: the hero (argument 0) led by the scripts (FUN_00437d10) or by
// the player again (FUN_00436037)
template <bool Lead>
NativeResult leadHero(ScriptMachine&, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->leadHero(Lead);
    return NativeResult::Continue;
}

// 1: the buttons held for the hero (argument 0) while the scripts lead it:
// forward (4), back (8), run (0xC) (FUN_00437ebc)
NativeResult holdHeroButtons(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->holdHeroButtons((m.argument(4) ? 1u : 0u) | (m.argument(8) ? 2u : 0u) | (m.argument(0xC) ? 4u : 0u));
    return NativeResult::Continue;
}

// 117: the particle system thing argument 0 (of function 116) shown for
// argument 4 milliseconds (-1 always, 0 no more; FUN_0044f81d)
NativeResult showThing(ScriptMachine& m, void* c)
{
    const int32_t h = m.argument(0);
    if ((uint32_t(h) >> 24) == kListHandle + kListThings) {
        LevelScripts::EffectRequest r;
        r.kind = LevelScripts::EffectRequest::ShowThing;
        r.a = int(uint32_t(h) & 0xFFFFFFu);
        r.b = m.argument(4);
        scriptsOf(c).requestEffect(r);
    }
    return NativeResult::Continue;
}

// 44: the water's surface: point argument 4 of the level's list +0x3D4 (-1:
// none; FUN_0044a113 -> FUN_004189a1, DAT_00505760): the hero's splashes and
// ring are at its height (FUN_00419136, FUN_004191f3)
NativeResult setWater(ScriptMachine& m, void* c)
{
    LevelScripts::EffectRequest r;
    r.kind = LevelScripts::EffectRequest::Water;
    r.a = m.argument(4);
    scriptsOf(c).requestEffect(r);
    return NativeResult::Continue;
}

// 105: the rain of the level (argument 0) on or off (argument 4; FUN_0044a179)
NativeResult setRain(ScriptMachine& m, void* c)
{
    LevelScripts::EffectRequest r;
    r.kind = LevelScripts::EffectRequest::Rain;
    r.a = m.argument(4) != 0;
    scriptsOf(c).requestEffect(r);
    return NativeResult::Continue;
}

// 174: a flash over the whole scene, of strength argument 0 x 2 (up to 255)
// for 100 milliseconds (FUN_004194b5, FUN_00423059): the lightning
NativeResult flash(ScriptMachine& m, void* c)
{
    LevelScripts::EffectRequest r;
    r.kind = LevelScripts::EffectRequest::Flash;
    r.a = std::clamp(m.argument(0) * 2, 0, 255);
    scriptsOf(c).requestEffect(r);
    return NativeResult::Continue;
}

// 158: a scene of the radio (its file at 0, "\radio\76"; the numbered script
// to start when it is over at 0x80; FUN_0044eaa9)
NativeResult startRadio(ScriptMachine& m, void* c)
{
    LevelScripts::RadioRequest r;
    r.name = m.textArgument(0);
    r.script = m.argument(0x80);
    scriptsOf(c).requestRadio(r);
    return NativeResult::Continue;
}

// 112: a scene of the game (its file at 0, "\cs\c201_008"): the hero is
// led by the game (state 3, FUN_00435b5e) and the scene starts as the radio's,
// with no script after it (FUN_00465008 -> FUN_0044eaa9)
// 11: the hero is led (state 3) and calls on the radio (FUN_00463167 ->
// FUN_0044e02c with 0: no level script)
NativeResult callOnRadio(ScriptMachine&, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->leadHero(true);
    scriptsOf(c).callRadio(false);
    return NativeResult::Continue;
}

// 19: the radio scene of no message (FUN_00463358 -> FUN_0044e0eb)
NativeResult setNoMessageRadio(ScriptMachine& m, void* c)
{
    scriptsOf(c).setDefaultRadio(m.argument(4));
    return NativeResult::Continue;
}

NativeResult startScene(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->leadHero(true);
    LevelScripts::RadioRequest r;
    r.name = m.textArgument(0);
    r.script = -1;
    scriptsOf(c).requestRadio(r);
    return NativeResult::Continue;
}

// 24, 25: drop an item; whether it has one (result at 8)
NativeResult dropOneItem(ScriptMachine& m, void* c)
{
    dropItem(scriptsOf(c).state().inventory, m.argument(4));
    return NativeResult::Continue;
}

NativeResult hasOneItem(ScriptMachine& m, void* c)
{
    m.setArgument(8, hasItem(scriptsOf(c).state().inventory, m.argument(4)) ? 1 : 0);
    return NativeResult::Continue;
}

// 160: note a number once (FUN_00448d7e)
NativeResult noteItemNumber(ScriptMachine& m, void* c)
{
    noteNumber(scriptsOf(c).state().inventory, m.argument(4));
    return NativeResult::Continue;
}

// 164, 165: set how many of an item; read it (result at 8)
NativeResult setOneItemCount(ScriptMachine& m, void* c)
{
    setItemCount(scriptsOf(c).state().inventory, m.argument(4), int16_t(m.argument(8)));
    return NativeResult::Continue;
}

NativeResult oneItemCount(ScriptMachine& m, void* c)
{
    m.setArgument(8, itemCount(scriptsOf(c).state().inventory, m.argument(4)));
    return NativeResult::Continue;
}

// 88, 89: start a timer of bank 0 or 1 (FUN_0044e2d4, FUN_0044e39d): the
// numbered script at argument 0, the milliseconds at 4; its number (0..7,
// -1 if all are in use) at 8
template <int Bank>
NativeResult startTimer(ScriptMachine& m, void* c)
{
    GameState::Timer* timers = scriptsOf(c).state().timers[Bank];
    int slot = -1;
    for (int k = 0; k < 8 && slot < 0; k++)
        if (timers[k].milliseconds < 0)
            slot = k;
    if (slot >= 0)
        timers[slot] = { m.argument(4), m.argument(0) };
    m.setArgument(8, slot);
    return NativeResult::Continue;
}

// 6, 7: the milliseconds left of timer N (0 if run out or free;
// FUN_0044e335, FUN_0044e3fe), at 4
template <int Bank>
NativeResult timerLeft(ScriptMachine& m, void* c)
{
    const int slot = m.argument(0);
    const int32_t left = slot >= 0 && slot < 8 ? scriptsOf(c).state().timers[Bank][slot].milliseconds : 0;
    m.setArgument(4, left < 1 ? 0 : left);
    return NativeResult::Continue;
}

// 14, 15: stop timer N (FUN_0044e371, FUN_0044e43a)
template <int Bank>
NativeResult stopTimer(ScriptMachine& m, void* c)
{
    const int slot = m.argument(0);
    if (slot >= 0 && slot < 8)
        scriptsOf(c).state().timers[Bank][slot].milliseconds = -1;
    return NativeResult::Continue;
}

// 93: load a file of midi\ (its name at 0: "\midi\carnby\jardind1")
NativeResult loadMusic(ScriptMachine& m, void* c)
{
    LevelScripts::MusicRequest r;
    r.kind = LevelScripts::MusicRequest::Load;
    r.name = m.textArgument(0);
    scriptsOf(c).musicFileLoaded(r.name);
    scriptsOf(c).requestMusic(r);
    return NativeResult::Continue;
}

// 94: play a sequence (its name at 0, left at 0x80, right at 0x84, its
// section at 0x88, how many times at 0x8C; FUN_004992f7) on a channel of the
// state, whose number goes at 0x90 (FUN_00433122)
NativeResult playMusic(ScriptMachine& m, void* c)
{
    LevelScripts& s = scriptsOf(c);
    LevelScripts::MusicRequest r;
    r.kind = LevelScripts::MusicRequest::Play;
    r.name = m.textArgument(0);
    r.channel = s.musicChannel(r.name);
    r.a = m.argument(0x80) & 0xFF;
    r.b = m.argument(0x84) & 0xFF;
    r.c = m.argument(0x88);
    r.d = m.argument(0x8C);
    if (r.channel >= 0)
        s.requestMusic(r);
    m.setArgument(0x90, r.channel);
    return NativeResult::Continue;
}

// 51, 52, 53, 95: on the channel at 0: its section and how many times (4, 8;
// FUN_00499589); stop it (FUN_00499624); its volume left and right (4, 8;
// FUN_004998eb); move it to left and right in some seconds (4, 8, 0xC;
// FUN_00499b26)
template <LevelScripts::MusicRequest::Kind Kind>
NativeResult musicChannelRequest(ScriptMachine& m, void* c)
{
    LevelScripts::MusicRequest r;
    r.kind = Kind;
    r.channel = m.argument(0);
    r.a = m.argument(4);
    r.b = m.argument(8);
    r.c = m.argument(0xC);
    if (r.channel >= 0) {
        scriptsOf(c).requestMusic(r);
        if (Kind == LevelScripts::MusicRequest::Stop)
            scriptsOf(c).freeMusicChannel(r.channel);
    }
    return NativeResult::Continue;
}

// 161, 162: two values of the state (FUN_004328d3, FUN_004328f8)
NativeResult setPair(ScriptMachine& m, void* c)
{
    scriptsOf(c).state().pair[0] = m.argument(4);
    scriptsOf(c).state().pair[1] = m.argument(8);
    return NativeResult::Continue;
}

NativeResult pairValue(ScriptMachine& m, void* c)
{
    m.setArgument(4, scriptsOf(c).state().pair[0]);
    return NativeResult::Continue;
}

// 9, 10, 27: the ranked list of the state (FUN_00432282, FUN_004323a2,
// FUN_0043243f): add a number with its rank (not if marked done, already
// there or full), take one out, empty it
NativeResult addRanked(ScriptMachine& m, void* c)
{
    GameState& state = scriptsOf(c).state();
    const int32_t rank = m.argument(8);
    const uint8_t id = uint8_t(m.argument(4));
    if ((state.done[id >> 3] & (1 << (id & 7))) != 0 || state.ranked.size() >= kRankedMost)
        return NativeResult::Continue;
    for (const auto& entry : state.ranked)
        if (entry.first == id)
            return NativeResult::Continue;
    size_t at = 0;
    while (at < state.ranked.size() && int32_t(state.ranked[at].second) <= rank)
        at++;
    state.ranked.insert(state.ranked.begin() + std::ptrdiff_t(at), { id, uint8_t(rank) });
    return NativeResult::Continue;
}

NativeResult removeRanked(ScriptMachine& m, void* c)
{
    auto& ranked = scriptsOf(c).state().ranked;
    const uint8_t id = uint8_t(m.argument(4));
    for (auto it = ranked.begin(); it != ranked.end(); ++it)
        if (it->first == id) {
            ranked.erase(it);
            break;
        }
    return NativeResult::Continue;
}

NativeResult clearRanked(ScriptMachine&, void* c)
{
    scriptsOf(c).state().ranked.clear();
    return NativeResult::Continue;
}

// The thing of the list of 0x9C (function 37) a handle stands for, or nullptr
LevelObject* objectOf(void* c, int32_t h)
{
    LevelLogic* level = scriptsOf(c).level();
    const uint32_t kind = uint32_t(h) >> 24, number = uint32_t(h) & 0xFFFFFFu;
    if (!level || kind != kListHandle + kListObjects || number >= level->objects.size())
        return nullptr;
    return &level->objects[number];
}

// 38: show the object argument 0 or not (argument 4; FUN_00468ad8: its model,
// its shadow and its other parts)
NativeResult showObject(ScriptMachine& m, void* c)
{
    if (LevelObject* object = objectOf(c, m.argument(0)))
        object->visible = m.argument(4) != 0;
    return NativeResult::Continue;
}

// 39: whether the object argument 0 is shown, in the slot after it
// (FUN_00468c1b)
NativeResult objectShown(ScriptMachine& m, void* c)
{
    const LevelObject* object = objectOf(c, m.argument(0));
    m.setArgument(4, object && object->visible ? 1 : 0);
    return NativeResult::Continue;
}

// 40: the object argument 0 plays animation argument 4 (FUN_00468ca7)
NativeResult animateObject(ScriptMachine& m, void* c)
{
    if (LevelObject* object = objectOf(c, m.argument(0))) {
        object->animation = m.argument(4);
        object->animating = true;
    }
    return NativeResult::Continue;
}

// 97: show the shadow of the object argument 0 or not (argument 4;
// FUN_00468c2f)
NativeResult showObjectShadow(ScriptMachine& m, void* c)
{
    if (LevelObject* object = objectOf(c, m.argument(0)))
        object->shadowVisible = m.argument(4) != 0;
    return NativeResult::Continue;
}

// The actor (function 65) a handle stands for, or nullptr
LevelActor* actorOf(void* c, int32_t h)
{
    LevelLogic* level = scriptsOf(c).level();
    const uint32_t kind = uint32_t(h) >> 24, number = uint32_t(h) & 0xFFFFFFu;
    if (!level || kind != kListHandle + kListActors || number >= level->actors.size())
        return nullptr;
    return &level->actors[number];
}

// 192: the actor argument 0 appears (argument 4: 0 just appears, else appears
// to act; FUN_0045148d)
NativeResult actorAppears(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        orderActor(*a, m.argument(4) != 0 ? 2 : 1);
    return NativeResult::Continue;
}

// 193: the actor argument 0 goes away (argument 4 picks how; FUN_00451506)
NativeResult actorLeaves(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        orderActor(*a, m.argument(4) != 0 ? 4 : 3);
    return NativeResult::Continue;
}

// 194: the actor argument 0 starts again (FUN_0045157f with -1: keeps its
// behaviour)
NativeResult actorRestarts(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        orderActor(*a, 6);
    return NativeResult::Continue;
}

// 195: the actor argument 0 dies (FUN_004515c7)
NativeResult actorDies(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        orderActor(*a, 5);
    return NativeResult::Continue;
}

// 196, 197, 198: whether the actor argument 0 is here, away or done, in the
// slot after it (FUN_00451601)
template <ActorPresence presence> NativeResult actorIs(ScriptMachine& m, void* c)
{
    const LevelActor* a = actorOf(c, m.argument(0));
    m.setArgument(4, a && a->presence == presence ? 1 : 0);
    return NativeResult::Continue;
}

// 66: the behaviour of the actor argument 0 (argument 4; FUN_00452586)
NativeResult setActorBehaviour(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        giveActorBehaviour(*a, m.argument(4), true);
    return NativeResult::Continue;
}

// 45: play slot argument 0 of the level's sound bank as note argument 4,
// with volumes argument 12 (left) and 16 (right) (FUN_0049a4dd; argument 8
// is not used); its handle in the slot after them
NativeResult playSound(ScriptMachine& m, void* c)
{
    LevelScripts& s = scriptsOf(c);
    LevelScripts::SoundRequest r;
    r.kind = LevelScripts::SoundRequest::Play;
    r.handle = s.nextSoundChannel();  // bank 0
    r.slot = m.argument(0) & 0xFF;
    r.note = m.argument(4) & 0x7F;
    r.left = m.argument(12);
    r.right = m.argument(16);
    s.requestSound(r);
    m.setArgument(20, r.handle);
    return NativeResult::Continue;
}

// 47: stop the sound of handle argument 0
NativeResult stopSound(ScriptMachine& m, void* c)
{
    LevelScripts::SoundRequest r;
    r.kind = LevelScripts::SoundRequest::Stop;
    r.handle = m.argument(0);
    scriptsOf(c).requestSound(r);
    return NativeResult::Continue;
}

// 48: stop every sound
NativeResult stopSounds(ScriptMachine&, void* c)
{
    LevelScripts::SoundRequest r;
    r.kind = LevelScripts::SoundRequest::StopAll;
    scriptsOf(c).requestSound(r);
    return NativeResult::Continue;
}

// 36: turn group argument 4 of the collision map on or off (argument 8;
// FUN_00449c33): doors, gates...
NativeResult setCollisionGroupOn(ScriptMachine& m, void* c)
{
    if (LevelLogic* level = scriptsOf(c).level())
        setCollisionGroup(level->collision, m.argument(4), m.argument(8) != 0);
    return NativeResult::Continue;
}

// 43: wait argument 0 milliseconds (FUN_004639b3 counts frames of 60 a second)
NativeResult waitMilliseconds(ScriptMachine& m, void*)
{
    return m.waitedMilliseconds() < float(m.argument(0)) ? NativeResult::Retry : NativeResult::Continue;
}

// 75: wait for the next frame
NativeResult nextFrame(ScriptMachine&, void*)
{
    return NativeResult::Yield;
}

// 87: the camera shown (FUN_00449af1)
NativeResult cameraShown(ScriptMachine& m, void* c)
{
    m.setArgument(4, scriptsOf(c).shownCamera());
    return NativeResult::Continue;
}

// 90, 138 to 145: start the level's script numbered argument 0, with 0 to 8
// parameters after it (FUN_0044e104)
template <int count> NativeResult startNumbered(ScriptMachine& m, void* c)
{
    std::vector<int32_t> parameters;
    for (int k = 0; k < count; k++)
        parameters.push_back(m.argument(4 + 4 * k));
    scriptsOf(c).startEvent(m.argument(0), parameters);
    return NativeResult::Continue;
}

// 137: the parameter number argument 0 the script was started with (FUN_00411ae1)
NativeResult scriptParameter(ScriptMachine& m, void*)
{
    m.setArgument(4, m.parameter(m.argument(0)));
    return NativeResult::Continue;
}

// 72: put the character (argument 0) at marked place argument 4 (FUN_00434a0e)
NativeResult putAtMarker(ScriptMachine& m, void* c)
{
    scriptsOf(c).requestMarker(m.argument(4));
    return NativeResult::Continue;
}

// 128: whether none of the level's actors is here (FUN_00449a93: none in
// state 1, here, or 3, appearing; FUN_00452821)
NativeResult actorsQuiet(ScriptMachine& m, void* c)
{
    bool quiet = true;
    if (const LevelLogic* level = scriptsOf(c).level())
        for (const LevelActor& a : level->actors)
            quiet = quiet && a.presence != ActorPresence::Here && a.presence != ActorPresence::Coming;
    m.setArgument(4, quiet ? 1 : 0);
    return NativeResult::Continue;
}

// 29, 49, 50, 54, 55, 83, 114: the game's do nothing; 28, 30 only put 0 in
// their result
NativeResult doNothing(ScriptMachine&, void*)
{
    return NativeResult::Continue;
}

NativeResult resultZero(ScriptMachine& m, void*)
{
    m.setArgument(8, 0);
    return NativeResult::Continue;
}

// 108: ask a question (texts argument 0 and 4), the answer after them
NativeResult askQuestion(ScriptMachine& m, void* c)
{
    const int chosen = scriptsOf(c).ask(m.argument(0), m.argument(4));
    if (chosen < 0)
        return NativeResult::Retry;
    m.setArgument(8, chosen);
    return NativeResult::Continue;
}

// 107, 109: text argument 0 of the level in the game's text box until the
// buttons of argument 4 (0x10: use) close it (FUN_0043ce5f; 107 fades in and
// out, 109 does not). The script waits until then: the game's box is a loop
// of its own that only ends when it is closed
template <bool Fading>
NativeResult showLevelText(ScriptMachine& m, void* c)
{
    LevelScripts& scripts = scriptsOf(c);
    if (m.retries() == 0) {
        scripts.showMessage(m.argument(0), Fading ? LevelScripts::MessageStyle::BoxFading
                                                  : LevelScripts::MessageStyle::Box);
        return NativeResult::Retry;
    }
    return scripts.message() ? NativeResult::Retry : NativeResult::Continue;
}

// 154: text argument 0 of the level as a subtitle until the buttons of
// argument 4 close it (FUN_0043d661, a loop of its own too: the script waits)
NativeResult showLevelSubtitle(ScriptMachine& m, void* c)
{
    LevelScripts& scripts = scriptsOf(c);
    if (m.retries() == 0) {
        scripts.showMessage(m.argument(0), LevelScripts::MessageStyle::Subtitle);
        return NativeResult::Retry;
    }
    return scripts.message() ? NativeResult::Retry : NativeResult::Continue;
}

// 110: text argument 0 of the level as the game's subtitle, while the
// scripts go on (FUN_00464f4c -> FUN_0044dfea); 92 clears it (FUN_0044e014)
NativeResult setLevelSubtitle(ScriptMachine& m, void* c)
{
    scriptsOf(c).setSubtitle(scriptsOf(c).levelText(m.argument(0)));
    return NativeResult::Continue;
}

NativeResult clearSubtitle(ScriptMachine&, void* c)
{
    scriptsOf(c).setSubtitle(std::string());
    return NativeResult::Continue;
}

// ---------------------------------------------------------------------------
// The rest of the functions (docs/SCRIPTS.md)

// A marked place of the level (+0x3D8 of the DRAM), or nullptr
const LevelMarker* markerOf(void* c, int32_t marker)
{
    LevelLogic* level = scriptsOf(c).level();
    if (!level || marker < 0 || size_t(marker) >= level->markers.size())
        return nullptr;
    return &level->markers[size_t(marker)];
}

// The thing of a list of the level a handle stands for (its number), or -1
int listNumber(void* c, int32_t h, LevelList list, size_t size)
{
    const uint32_t kind = uint32_t(h) >> 24, number = uint32_t(h) & 0xFFFFFFu;
    if (!scriptsOf(c).level() || kind != kListHandle + uint32_t(list) || number >= size)
        return -1;
    return int(number);
}

LevelMover* moverOf(void* c, int32_t h)
{
    LevelLogic* level = scriptsOf(c).level();
    const int k = level ? listNumber(c, h, kListMovers, level->movers.size()) : -1;
    return k >= 0 ? &level->movers[size_t(k)] : nullptr;
}

LevelOther* otherOf(void* c, int32_t h)
{
    LevelLogic* level = scriptsOf(c).level();
    const int k = level ? listNumber(c, h, kListOthers, level->others.size()) : -1;
    return k >= 0 ? &level->others[size_t(k)] : nullptr;
}

// 0, 41: a text for the makers (FUN_004666a0: shown only in their version);
// "insert the CD" (FUN_00463767: it waits until the drive has disc N; the
// version of GOG has no CD): nothing here
// 157: a mark of the scenes (DAT_00505B3C, FUN_00417376) that only makes the
// game build its picture again: nothing to see
// 188: FUN_004693da, whose functions are empty

// 2: the object argument 0 at marked place argument 4, turned as it
// (FUN_00468db1)
NativeResult objectToMarker(ScriptMachine& m, void* c)
{
    LevelObject* object = objectOf(c, m.argument(0));
    const LevelMarker* marker = markerOf(c, m.argument(4));
    if (object && marker) {
        std::copy(marker->place, marker->place + 3, object->place);
        std::copy(marker->angles, marker->angles + 3, object->angles);
    }
    return NativeResult::Continue;
}

// 16: the scene goes to black in argument 0 / 2 milliseconds, the whole game
// waiting (FUN_00463293 -> FUN_00419571: black from 0 to 255 in a loop that
// only draws). The world freezes the game for it; the script goes on at its
// next turn, after the fade
NativeResult fadeOutWaiting(ScriptMachine& m, void* c)
{
    ScriptWorld* world = scriptsOf(c).world();
    if (!world || m.waitedMilliseconds() > 0)
        return NativeResult::Continue;
    world->fadeOutWaiting(m.argument(0) / 2);
    return NativeResult::Retry;
}

// 181: a fade of the scene in argument 8 milliseconds (FUN_004660e6 ->
// FUN_004194e7): to black (argument 4 not 0) or white, going there
// (argument 0 not 0: from 0 to 255) or coming back from it (255 to 0)
NativeResult fadeScene(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world()) {
        const bool there = m.argument(0) != 0;
        world->fadeScene(m.argument(4) != 0, there ? 0 : 255, there ? 255 : 0, m.argument(8));
    }
    return NativeResult::Continue;
}

// 177: the screen shakes by argument 0 x 2 pixels for argument 4
// milliseconds (FUN_004194cd)
NativeResult shakeScreen(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->shakeScreen(m.argument(0) * 2, m.argument(4));
    return NativeResult::Continue;
}

// 61: the black bands of the scenes on or off (argument 4; FUN_0043c89f)
NativeResult cinemaBands(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->setCinemaBands(m.argument(4) != 0);
    return NativeResult::Continue;
}

// 86: the pad of the hero (argument 0) shakes with strength argument 4 for
// argument 12 milliseconds (argument 8: whether it may be stronger;
// FUN_00435447 counts frames of 60 a second)
NativeResult rumble(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->rumble(m.argument(4), m.argument(12));
    return NativeResult::Continue;
}

// 84, 85: a voice of xa\ (argument 0); whether one still plays (result at 0)
NativeResult playVoice(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->playVoice(m.argument(0));
    return NativeResult::Continue;
}

NativeResult voicePlaying(ScriptMachine& m, void* c)
{
    ScriptWorld* world = scriptsOf(c).world();
    m.setArgument(0, world && world->voicePlaying() ? 1 : 0);
    return NativeResult::Continue;
}

// 111: a book to read (its name at 0: "\book\STELE52"; FUN_00464f9d)
NativeResult openBook(ScriptMachine& m, void* c)
{
    stopRumble(c);  // FUN_0043540e
    if (ScriptWorld* world = scriptsOf(c).world())
        world->openBook(m.textArgument(0));
    return NativeResult::Continue;
}

// 17: the game ends as argument 0 says (FUN_0044d344)
NativeResult endGame(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->endGame(m.argument(0));
    return NativeResult::Continue;
}

// 57, 58: two values of the music in the state (FUN_00433486, FUN_004334a2)
NativeResult setMusicValue114(ScriptMachine& m, void* c)
{
    scriptsOf(c).state().musicValue114 = uint8_t(m.argument(0));
    return NativeResult::Continue;
}

NativeResult setMusicValue110(ScriptMachine& m, void* c)
{
    scriptsOf(c).state().musicValue110 = uint8_t(m.argument(0));
    return NativeResult::Continue;
}

// 126, 149: the hero (argument 0) plays animation argument 4 (an identifier)
// to its end; its moves and turns always place it, argument 8 says whether
// the walls stop it and whether the floor holds it (149: the floor argument
// 12; the climbs of level 28 go up with it off) (FUN_0043838f, placeHero).
// 127: whether it still plays (result at 4)
template <bool OwnFloor>
NativeResult heroAnimation(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->heroAnimation(m.argument(4), m.argument(8) != 0, m.argument(OwnFloor ? 12 : 8) != 0);
    return NativeResult::Continue;
}

NativeResult heroAnimating(ScriptMachine& m, void* c)
{
    ScriptWorld* world = scriptsOf(c).world();
    m.setArgument(4, world && world->heroAnimating() ? 1 : 0);
    return NativeResult::Continue;
}

// 163, 185: the hero turns to face marked place argument 4 in argument 8
// milliseconds (185: away from it with argument 12) (FUN_00438014)
NativeResult turnHeroTo(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->turnHeroTo(m.argument(4), m.argument(8), false);
    return NativeResult::Continue;
}

NativeResult turnHeroFrom(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->turnHeroTo(m.argument(4), m.argument(8), m.argument(12) != 0);
    return NativeResult::Continue;
}

// 76: the hero along the line between marked places argument 4 and 8: its
// animations still, going on and going back (12, 16, 20), the buttons for
// both (24, 28) and where it starts on it (32: a share of it, 4096 the whole,
// FUN_0047846a) (FUN_00437870). 78: off it (FUN_00437ce0)
NativeResult heroOnPath(ScriptMachine& m, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->heroOnPath(m.argument(4), m.argument(8), m.argument(12), m.argument(16), m.argument(20),
                          uint32_t(m.argument(24)), uint32_t(m.argument(28)), float(m.argument(32)) / 4096.0f);
    return NativeResult::Continue;
}

NativeResult holdHero(ScriptMachine&, void* c)
{
    if (ScriptWorld* world = scriptsOf(c).world())
        world->holdHero();
    return NativeResult::Continue;
}

// 74: whether the flashlight lights marked place argument 4 (result at 8;
// FUN_00434b0d)
NativeResult markerLit(ScriptMachine& m, void* c)
{
    ScriptWorld* world = scriptsOf(c).world();
    m.setArgument(8, world && world->markerLit(m.argument(4)) ? 1 : 0);
    return NativeResult::Continue;
}

// 156: whether the hero aims at marked place argument 4 within argument 8
// degrees (result at 12; FUN_004357f0)
NativeResult heroAimsAt(ScriptMachine& m, void* c)
{
    ScriptWorld* world = scriptsOf(c).world();
    m.setArgument(12, world && world->heroAimsAt(m.argument(4), m.argument(8)) ? 1 : 0);
    return NativeResult::Continue;
}

// 21: where the hero (argument 0) looks, in degrees (result at 4; FUN_004633b3)
NativeResult heroHeading(ScriptMachine& m, void* c)
{
    ScriptWorld* world = scriptsOf(c).world();
    m.setArgument(4, world ? world->heroHeading() : 0);
    return NativeResult::Continue;
}

// 202: the item in the hero's left hand (result at 4; FUN_004497ac)
NativeResult leftHand(ScriptMachine& m, void* c)
{
    ScriptWorld* world = scriptsOf(c).world();
    m.setArgument(4, world ? world->leftHand() : 0);
    return NativeResult::Continue;
}

// 79: the buttons pressed this frame (argument 0 is 0, FUN_004a42d4, as the
// inventory and the menus read them) or held (1, FUN_004a4613, as the hero
// walks); result at 4. Pushing a wardrobe asks for forward held while use is
// pressed (level 3, zone 3)
NativeResult inputBits(ScriptMachine& m, void* c)
{
    ScriptWorld* world = scriptsOf(c).world();
    m.setArgument(4, world ? int32_t(world->inputBits(m.argument(0) == 0)) : 0);
    return NativeResult::Continue;
}

// 155: the numbered script started when the hero shoots (argument 4;
// FUN_004357d7)
NativeResult heroShotScript(ScriptMachine& m, void* c)
{
    scriptsOf(c).setShotScript(m.argument(4));
    return NativeResult::Continue;
}

// 200: a mark of the hero (argument 0; FUN_00435d96)
NativeResult heroMark340Fn(ScriptMachine& m, void* c)
{
    scriptsOf(c).setHeroMark340(m.argument(0) != 0);
    return NativeResult::Continue;
}

// 186: the game's test mark (bit 0 of DAT_004C809C)
NativeResult testMarkFn(ScriptMachine& m, void* c)
{
    scriptsOf(c).setTestMark(m.argument(0) != 0);
    return NativeResult::Continue;
}

// 148: the actor argument 0 at marked place argument 4 (FUN_004546c4)
NativeResult actorToMarker(ScriptMachine& m, void* c)
{
    LevelActor* a = actorOf(c, m.argument(0));
    const LevelMarker* marker = markerOf(c, m.argument(4));
    if (a && marker) {
        std::copy(marker->place, marker->place + 3, a->place);
        std::copy(marker->angles, marker->angles + 3, a->angles);
        a->body.x = marker->place[0];
        a->body.y = marker->place[1];
        a->body.z = marker->place[2];
        a->body.heading = marker->angles[2];
    }
    return NativeResult::Continue;
}

// 82, 115: the actor argument 0 walks to point argument 4 of the level's map
// of ways (+0x3D0, not the marked places: FUN_004539ed, FUN_00453a6f read
// +0x274 there; behaviour 5), and then starts numbered script argument 8
// (115; 82 none) (FUN_00452697, FUN_004526c9)
void sendActor(void* c, int32_t h, int way, int script)
{
    LevelActor* a = actorOf(c, h);
    const LevelLogic* level = scriptsOf(c).level();
    if (!a)
        return;
    a->goalMarker = way;
    a->goalScript = script;
    if (level && way >= 0 && size_t(way) < level->ways.size())
        std::copy(level->ways[size_t(way)].place, level->ways[size_t(way)].place + 3, a->goal);
    a->behaviour = 5;
    a->behaviourFresh = true;
}

NativeResult actorGoesTo(ScriptMachine& m, void* c)
{
    sendActor(c, m.argument(0), m.argument(4), -1);
    return NativeResult::Continue;
}

NativeResult actorGoesToThenScript(ScriptMachine& m, void* c)
{
    sendActor(c, m.argument(0), m.argument(4), m.argument(8));
    return NativeResult::Continue;
}

// 96: the behaviour of the actor argument 0 (result at 4; FUN_004525fb)
NativeResult actorBehaviour(ScriptMachine& m, void* c)
{
    const LevelActor* a = actorOf(c, m.argument(0));
    m.setArgument(4, a ? a->behaviour : 0);
    return NativeResult::Continue;
}

// 98, 102: two values of the actor argument 0 (argument 4): +0x25A, and how
// far it sees, given in degrees (x 4096 / 360; FUN_0045277d, FUN_004527dd)
NativeResult setActorValue25A(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        a->value25A = int16_t(m.argument(4));
    return NativeResult::Continue;
}

NativeResult setActorSight(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        a->sight = float(int16_t((m.argument(4) << 12) / 360));
    return NativeResult::Continue;
}

// 121: the numbered script started when the actor argument 0 dies (argument
// 4; FUN_0045460b, FUN_00453878)
NativeResult setActorDeathScript(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        a->deathScript = int16_t(m.argument(4));
    return NativeResult::Continue;
}

// 184: a mark of the actor argument 0 (argument 4; FUN_00453832)
NativeResult setActorFlag2B0(ScriptMachine& m, void* c)
{
    if (LevelActor* a = actorOf(c, m.argument(0)))
        a->flag2B0 = m.argument(4) != 0;
    return NativeResult::Continue;
}

// 173: whether the object argument 0 plays its animation (result at 4;
// FUN_00468cc7)
NativeResult objectAnimating(ScriptMachine& m, void* c)
{
    const LevelObject* object = objectOf(c, m.argument(0));
    m.setArgument(4, object && object->animating ? 1 : 0);
    return NativeResult::Continue;
}

// 132, 133, 135: a part of the object argument 0 (argument 4): how long it
// is shown (argument 8; FUN_00468e41); on; off (FUN_00468e76, FUN_00468e8e)
NativeResult setObjectPartTime(ScriptMachine& m, void* c)
{
    LevelObject* object = objectOf(c, m.argument(0));
    const int part = m.argument(4);
    if (object && part >= 0 && part < 4)
        object->partTime[part] = m.argument(8);
    return NativeResult::Continue;
}

template <bool On> NativeResult setObjectPart(ScriptMachine& m, void* c)
{
    LevelObject* object = objectOf(c, m.argument(0));
    const int part = m.argument(4);
    if (object && part >= 0 && part < 4)
        object->partOn[part] = On;
    return NativeResult::Continue;
}

// 190: a value given to the model of the object argument 0 (argument 4;
// FUN_00469418); 201 passes on another one (FUN_004694be: +0x94, which
// nothing sets) and does nothing here
NativeResult setObjectModelValue(ScriptMachine& m, void* c)
{
    if (LevelObject* object = objectOf(c, m.argument(0)))
        object->modelValue = m.argument(4);
    return NativeResult::Continue;
}

// 118: the particle system thing argument 0 shown no more (FUN_0044f833)
NativeResult hideThing(ScriptMachine& m, void* c)
{
    const int32_t h = m.argument(0);
    if ((uint32_t(h) >> 24) == kListHandle + kListThings) {
        LevelScripts::EffectRequest r;
        r.kind = LevelScripts::EffectRequest::ShowThing;
        r.a = int(uint32_t(h) & 0xFFFFFFu);
        r.b = 0;
        scriptsOf(c).requestEffect(r);
    }
    return NativeResult::Continue;
}

// 130, 131: the light argument 0 of the list +0x3C8 on, its animation
// played again from the start (FUN_0044fa60: argument 4 is only kept), or off
// (FUN_0044faa5)
NativeResult setOther(ScriptMachine& m, void* c)
{
    if (LevelOther* other = otherOf(c, m.argument(0))) {
        other->on = true;
        other->starts++;
    }
    return NativeResult::Continue;
}

NativeResult otherOff(ScriptMachine& m, void* c)
{
    if (LevelOther* other = otherOf(c, m.argument(0)))
        other->on = false;
    return NativeResult::Continue;
}

// 168: the character of the scenes argument 0 shown (standing) or hidden
// (argument 4; FUN_0042a61e); 175: following the hero or standing
// (FUN_0042ade5)
NativeResult showMover(ScriptMachine& m, void* c)
{
    if (LevelMover* mover = moverOf(c, m.argument(0)))
        mover->state = m.argument(4) != 0 ? 0 : 5;
    return NativeResult::Continue;
}

// 171: the character of the scenes argument 0 at the marked place argument 4,
// turned as it, on the floor there (FUN_0042a526, FUN_0042a10f)
NativeResult moverToMarker(ScriptMachine& m, void* c)
{
    LevelMover* mover = moverOf(c, m.argument(0));
    const LevelMarker* marker = markerOf(c, m.argument(4));
    if (!mover || !marker)
        return NativeResult::Continue;
    mover->body.x = marker->place[0];
    mover->body.y = marker->place[1];
    mover->body.z = marker->place[2];
    mover->body.heading = marker->angles[2];
    if (const LevelLogic* level = scriptsOf(c).level(); level && level->hasCollision)
        standOnFloor(mover->body, level->collision);
    return NativeResult::Continue;
}

NativeResult moverFollows(ScriptMachine& m, void* c)
{
    if (LevelMover* mover = moverOf(c, m.argument(0)))
        mover->state = m.argument(4) != 0 ? 6 : 0;
    return NativeResult::Continue;
}

// 81: the life points of the actor argument 0 (result at 4; its method
// +0x1C, FUN_00452768: +0x252)
NativeResult actorLife(ScriptMachine& m, void* c)
{
    const LevelActor* a = actorOf(c, m.argument(0));
    m.setArgument(4, a ? a->life : 0);
    return NativeResult::Continue;
}

} // namespace

LevelScripts::LevelScripts() : variables_(kGameVariables, 0), functions_(kFunctionCount, nullptr)
{
    for (size_t k = 0; k < kMachineCount; k++)
        machines_.push_back(std::make_unique<ScriptMachine>(kStackSize, &variables_));
    ScriptNative* f = functions_.data();
    f[3] = setCamera;
    f[199] = setLensCamera;
    f[29] = f[49] = f[50] = f[54] = f[55] = f[83] = f[114] = doNothing;
    f[28] = f[30] = resultZero;
    f[4] = goToLevel;
    f[9] = addRanked;
    f[10] = removeRanked;
    f[20] = randomNumber;
    f[22] = stateObject;
    f[26] = gameObject;
    f[27] = clearRanked;
    f[31] = setLevelValue;
    f[32] = levelValue;
    f[33] = levelObject;
    f[34] = isThisLevelLit;
    f[35] = switchThisLevelLight;
    f[36] = setCollisionGroupOn;
    f[37] = listThing<kListObjects>;
    f[38] = showObject;
    f[39] = objectShown;
    f[40] = animateObject;
    f[43] = waitMilliseconds;
    f[60] = itemUsed;
    f[65] = listThing<kListActors>;
    f[66] = setActorBehaviour;
    f[67] = isLevelLit;
    f[68] = setLevelLit;
    f[69] = canLevelBeLit;
    f[70] = setLevelCanBeLit;
    f[71] = heroObject;
    f[72] = putAtMarker;
    f[75] = nextFrame;
    f[87] = cameraShown;
    f[90] = startNumbered<0>;
    f[107] = showLevelText<true>;
    f[109] = showLevelText<false>;
    f[154] = showLevelSubtitle;
    f[110] = setLevelSubtitle;
    f[92] = clearSubtitle;
    f[108] = askQuestion;
    f[97] = showObjectShadow;
    f[116] = listThing<kListThings>;
    f[128] = actorsQuiet;
    f[171] = moverToMarker;
    f[129] = listThing<kListOthers>;
    f[137] = scriptParameter;
    f[138] = startNumbered<1>;
    f[139] = startNumbered<2>;
    f[140] = startNumbered<3>;
    f[141] = startNumbered<4>;
    f[142] = startNumbered<5>;
    f[143] = startNumbered<6>;
    f[144] = startNumbered<7>;
    f[145] = startNumbered<8>;
    f[93] = loadMusic;
    f[94] = playMusic;
    f[51] = musicChannelRequest<LevelScripts::MusicRequest::Section>;
    f[52] = musicChannelRequest<LevelScripts::MusicRequest::Stop>;
    f[53] = musicChannelRequest<LevelScripts::MusicRequest::Volume>;
    f[95] = musicChannelRequest<LevelScripts::MusicRequest::Fade>;
    f[88] = startTimer<0>;
    f[89] = startTimer<1>;
    f[6] = timerLeft<0>;
    f[7] = timerLeft<1>;
    f[14] = stopTimer<0>;
    f[15] = stopTimer<1>;
    f[42] = playMovie;
    f[124] = leadHero<true>;
    f[77] = leadHero<false>;
    f[1] = holdHeroButtons;
    f[158] = startRadio;
    f[112] = startScene;
    f[11] = callOnRadio;
    f[19] = setNoMessageRadio;
    f[117] = showThing;
    f[44] = setWater;
    f[105] = setRain;
    f[174] = flash;
    f[8] = showPicture;
    f[63] = showPictureUntilKey;
    f[104] = openPuzzle;
    f[113] = openPuzzleTwo;
    f[125] = readLastPuzzleSecond;
    f[182] = pickUpItems;
    f[13] = takeOneItem;
    f[23] = pickUpItem;
    f[24] = dropOneItem;
    f[25] = hasOneItem;
    f[160] = noteItemNumber;
    f[164] = setOneItemCount;
    f[165] = oneItemCount;
    f[161] = setPair;
    f[162] = pairValue;
    f[166] = listThing<kListMovers>;
    f[179] = storyBit;
    f[180] = setStoryBit;
    f[45] = playSound;
    f[47] = stopSound;
    f[48] = stopSounds;
    f[192] = actorAppears;
    f[193] = actorLeaves;
    f[194] = actorRestarts;
    f[195] = actorDies;
    f[196] = actorIs<ActorPresence::Here>;
    f[197] = actorIs<ActorPresence::Away>;
    f[198] = actorIs<ActorPresence::Done>;
    f[0] = f[41] = f[157] = f[188] = f[201] = doNothing;
    f[2] = objectToMarker;
    f[16] = fadeOutWaiting;
    f[181] = fadeScene;
    f[177] = shakeScreen;
    f[61] = cinemaBands;
    f[86] = rumble;
    f[84] = playVoice;
    f[85] = voicePlaying;
    f[111] = openBook;
    f[17] = endGame;
    f[57] = setMusicValue114;
    f[58] = setMusicValue110;
    f[126] = heroAnimation<false>;
    f[149] = heroAnimation<true>;
    f[127] = heroAnimating;
    f[163] = turnHeroTo;
    f[185] = turnHeroFrom;
    f[76] = heroOnPath;
    f[78] = holdHero;
    f[74] = markerLit;
    f[156] = heroAimsAt;
    f[21] = heroHeading;
    f[202] = leftHand;
    f[79] = inputBits;
    f[155] = heroShotScript;
    f[200] = heroMark340Fn;
    f[186] = testMarkFn;
    f[148] = actorToMarker;
    f[82] = actorGoesTo;
    f[115] = actorGoesToThenScript;
    f[96] = actorBehaviour;
    f[81] = actorLife;
    f[98] = setActorValue25A;
    f[102] = setActorSight;
    f[121] = setActorDeathScript;
    f[184] = setActorFlag2B0;
    f[173] = objectAnimating;
    f[132] = setObjectPartTime;
    f[133] = setObjectPart<true>;
    f[135] = setObjectPart<false>;
    f[190] = setObjectModelValue;
    f[118] = hideThing;
    f[130] = setOther;
    f[131] = otherOff;
    f[168] = showMover;
    f[175] = moverFollows;
}

const std::vector<WeaponCharacteristics>& LevelScripts::weapons() const
{
    static const std::vector<WeaponCharacteristics> none;
    return weapons_ ? *weapons_ : none;
}

std::vector<LevelScripts::MusicRequest> LevelScripts::takeMusicRequests()
{
    std::vector<MusicRequest> taken;
    taken.swap(music_);
    return taken;
}

void LevelScripts::freeMusicChannel(int channel)
{
    if (channel >= 0 && size_t(channel) < musicChannels_.size())
        musicChannels_[size_t(channel)] = MusicChannel();
}

void LevelScripts::freeMusicChannels()
{
    musicChannels_.clear();
    bankSequences_[0].clear();
    bankSequences_[1].clear();
}

int LevelScripts::musicFileLoaded(const std::string& file)
{
    std::vector<std::string> sequences;
    const int bank = world_ ? world_->musicFileBank(file, sequences) : -1;
    if (bank < 0 || bank > 1)
        return -1;
    // The channels of the file it replaces are free (without this, the
    // channels of the levels before stayed taken: with all of them taken,
    // the library's music of level 6 got none and was not heard)
    for (MusicChannel& c : musicChannels_)
        if (c.bank == bank)
            c = MusicChannel();
    bankSequences_[bank] = std::move(sequences);
    return bank;
}

namespace {

constexpr size_t kMusicChannels = 8;  // as the music player's slots

} // namespace

int LevelScripts::musicChannel(const std::string& sequence)
{
    musicChannels_.resize(std::max(musicChannels_.size(), kMusicChannels));
    for (size_t k = 0; k < kMusicChannels; k++)
        if (musicChannels_[k].sequence == sequence)
            return int(k);
    for (size_t k = 0; k < kMusicChannels; k++)
        if (musicChannels_[k].sequence.empty()) {
            musicChannels_[k].sequence = sequence;
            musicChannels_[k].bank = -1;
            for (int b = 0; b < 2; b++)
                if (std::find(bankSequences_[b].begin(), bankSequences_[b].end(), sequence) != bankSequences_[b].end())
                    musicChannels_[k].bank = b;
            return int(k);
        }
    return -1;
}

std::string LevelScripts::musicChannelSequence(int channel) const
{
    return channel >= 0 && size_t(channel) < musicChannels_.size() ? musicChannels_[size_t(channel)].sequence
                                                                   : std::string();
}

std::vector<LevelScripts::EffectRequest> LevelScripts::takeEffectRequests()
{
    std::vector<EffectRequest> out;
    out.swap(effects_);
    return out;
}

LevelScripts::RadioRequest LevelScripts::takeRadioRequest()
{
    RadioRequest out = radio_;
    radio_ = RadioRequest();
    return out;
}

std::vector<InventoryItem> LevelScripts::takePickups()
{
    std::vector<InventoryItem> taken;
    taken.swap(pickups_);
    return taken;
}

std::vector<LevelScripts::SoundRequest> LevelScripts::takeSoundRequests()
{
    std::vector<SoundRequest> taken;
    taken.swap(sounds_);
    return taken;
}

void LevelScripts::setLevel(LevelLogic* level, int number)
{
    level_ = level;
    levelNumber_ = number;
    for (auto& machine : machines_)
        machine = std::make_unique<ScriptMachine>(kStackSize, &variables_);
    cameraRequest_ = levelRequest_ = markerRequest_ = answer_ = -1;
    // The timers of bank 0 belong to the level left (changeLevel ->
    // FUN_0044e256 with 1, 0): left running, they would start the new
    // level's script of the same number; bank 1 goes on
    for (GameState::Timer& timer : state_.timers[0])
        timer.milliseconds = -1;
    asking_ = showingMessage_ = showingDocument_ = documentClosed_ = showingMovie_ = movieClosed_ = false;
}

bool LevelScripts::startScript(uint32_t script, const std::vector<int32_t>& parameters)
{
    if (!level_ || script == 0)
        return false;
    for (auto& machine : machines_)
        if (!machine->busy()) {
            machine->start(level_->block.data(), level_->block.size(), script, parameters);
            return true;
        }
    return false;
}

int LevelScripts::busyMachines() const
{
    int busy = 0;
    for (const auto& machine : machines_)
        busy += machine->busy() ? 1 : 0;
    return busy;
}

void LevelScripts::callRadio(bool levelScript)
{
    if (levelScript && startEvent(30000))
        return;
    RadioRequest r;
    if (!state_.ranked.empty()) {
        // FUN_00432457: the last of the list, the highest rank; FUN_004324ec
        // marks it done and takes it out
        const uint8_t id = state_.ranked.back().first;
        state_.done[id >> 3] = uint8_t(state_.done[id >> 3] | (1 << (id & 7)));
        state_.ranked.pop_back();
        r.name = "radio\\" + std::to_string(id);
    } else
        r.name = "radio\\" + std::to_string(defaultRadio_);
    requestRadio(r);
}

bool LevelScripts::startEvent(int number, const std::vector<int32_t>& parameters)
{
    if (!level_)
        return false;
    for (const auto& event : level_->events)
        if (event.first == number) {
            startScript(event.second, parameters);
            return true;
        }
    return false;
}

void LevelScripts::runFrame(float milliseconds)
{
    // The timers (FUN_0044e12b): the ones that run out start their script
    for (auto& bank : state_.timers)
        for (GameState::Timer& timer : bank)
            if (timer.milliseconds >= 0) {
                timer.milliseconds -= int32_t(milliseconds);
                if (timer.milliseconds < 0)
                    startEvent(timer.script);
            }
    const ScriptNatives natives{ functions_.data(), functions_.size(), this, noteMissing };
    for (auto& machine : machines_)
        if (machine->busy())
            machine->run(natives, milliseconds);
}

int LevelScripts::takeCameraRequest()
{
    return std::exchange(cameraRequest_, -1);
}

int LevelScripts::takeLevelRequest()
{
    return std::exchange(levelRequest_, -1);
}

int LevelScripts::takeMarkerRequest()
{
    return std::exchange(markerRequest_, -1);
}

void LevelScripts::answer(int chosen)
{
    if (asking_)
        answer_ = chosen;
}

const std::string& LevelScripts::text(int number) const
{
    static const std::string none;
    return level_ && number >= 0 && size_t(number) < level_->texts.size() ? level_->texts[size_t(number)] : none;
}

bool LevelScripts::viewMovie(int number)
{
    if (showingMovie_ && movieClosed_) {
        showingMovie_ = movieClosed_ = false;
        return true;
    }
    if (!showingMovie_) {
        movie_ = number;
        showingMovie_ = true;
        movieClosed_ = false;
    }
    return false;
}

void LevelScripts::closePuzzle(int32_t result, int32_t secondResult)
{
    puzzleResult_ = result;
    puzzleSecond_ = secondResult;
    puzzleClosed_ = true;
}

bool LevelScripts::viewPuzzle(const std::string& name, int32_t value, int32_t secondValue, int32_t& result,
                              int32_t& secondResult)
{
    if (showingPuzzle_ && puzzleClosed_) {
        showingPuzzle_ = puzzleClosed_ = false;
        result = puzzleResult_;
        secondResult = puzzleSecond_;
        return true;
    }
    if (!showingPuzzle_) {
        puzzle_ = { name, value, secondValue };
        showingPuzzle_ = true;
        puzzleClosed_ = false;
    }
    return false;
}

bool LevelScripts::viewDocument(const std::string& name, int milliseconds, uint32_t buttons)
{
    if (showingDocument_ && documentClosed_) {
        showingDocument_ = documentClosed_ = false;
        return true;
    }
    // A picture held by function 63 is let go for this one (FUN_00487038)
    if (!showingDocument_ || document_.held) {
        document_ = { name, milliseconds, buttons, false };
        showingDocument_ = true;
        documentClosed_ = false;
    }
    return false;
}

void LevelScripts::holdDocument(const std::string& name)
{
    document_ = { name, -1, 0, true };
    showingDocument_ = true;
    documentClosed_ = false;
}

void LevelScripts::closeDocument()
{
    // A held one: nobody waits for it
    if (document_.held)
        showingDocument_ = false;
    else
        documentClosed_ = true;
}

int LevelScripts::ask(int textNumber, int answers)
{
    if (asking_ && answer_ >= 0) {
        const int chosen = answer_;
        asking_ = false;
        answer_ = -1;
        return chosen;
    }
    if (!asking_) {
        question_.text = text(textNumber);
        question_.answers.clear();
        const std::string& all = text(answers);
        size_t start = 0;
        for (size_t at = all.find('@');; at = all.find('@', start)) {
            question_.answers.push_back(all.substr(start, at == std::string::npos ? std::string::npos : at - start));
            if (at == std::string::npos)
                break;
            start = at + 1;
        }
        asking_ = true;
        answer_ = -1;
    }
    return -1;
}

void LevelScripts::showMessage(int textNumber, MessageStyle style)
{
    message_ = text(textNumber);
    messageStyle_ = style;
    showingMessage_ = true;
}

void LevelScripts::noteMissing(int number, void* context)
{
    LevelScripts& scripts = *static_cast<LevelScripts*>(context);
    if (std::find(scripts.missing_.begin(), scripts.missing_.end(), number) == scripts.missing_.end())
        scripts.missing_.push_back(number);
}

void LevelScripts::setMusicChannel(int channel, const std::string& sequence)
{
    if (channel < 0)
        return;
    if (musicChannels_.size() <= size_t(channel))
        musicChannels_.resize(size_t(channel) + 1);
    musicChannels_[size_t(channel)].sequence = sequence;
    musicChannels_[size_t(channel)].bank = -1;
    for (int b = 0; b < 2; b++)
        if (std::find(bankSequences_[b].begin(), bankSequences_[b].end(), sequence) != bankSequences_[b].end())
            musicChannels_[size_t(channel)].bank = b;
}

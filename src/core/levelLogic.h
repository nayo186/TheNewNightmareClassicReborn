#pragma once

// The logic of a level for a character: the DRAM chunk of
// levels\<level>\CarnbyNN or AlineNN (docs/FORMATOS.md; FUN_0044a39d reads
// its header): its collision and trigger maps, its lists (objects, things
// with a model, actors, scene characters, lights, particles...), where the
// character comes in, and its texts. Its scripts are places in the block.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "characterBrain.h"
#include "collisionMap.h"
#include "triggerMap.h"

// What crossing a wall of the trigger map does (+0x3AC, 0x10 bytes each;
// FUN_00466ee8): wall k goes with pass trigger k
struct PassTrigger {
    int camera = -1;          // only while this camera is shown (-1: any)
    uint32_t enterScript = 0; // crossing from the wall's front to its back (0: none)
    uint32_t leaveScript = 0; // the other way
};

// What a zone of the trigger map does (+0x3B0, 0x20 bytes each;
// FUN_00466f84, FUN_00467031, FUN_00449cb7): zone k goes with this k
struct ZoneTrigger {
    uint32_t flags = 0;        // 0x02: the action needs the character to face a way
    uint32_t enterScript = 0;  // going in (0: none)
    uint32_t leaveScript = 0;  // going out
    uint32_t actionScript = 0; // the action button pressed inside
    int faceAngle = 0;         // degrees, with flag 0x02 (not checked yet)
    int faceMargin = 0;
    // Using an item of the inventory inside (FUN_00449e10): its script, and
    // the items it takes (-1: none; flag 0x04: any, FUN_0044ca60)
    uint32_t useScript = 0;
    int items[4] = { -1, -1, -1, -1 };
};

// A way into the level (+0x3B4, 0x24 bytes each; FUN_0044b91b)
struct LevelEntry {
    float place[3] = {};      // world
    float heading = 0;        // radians about z
    int fromLevel = -1;       // the level one comes from (-1: the start of the game)
    int camera = -1;          // the camera shown then
    bool forced = false;      // used whatever level one comes from
    uint32_t script = 0;      // run then (it may choose another camera)
};

// A place marked in the level (+0x3D8, 0x1C bytes each): scripts put the
// character there (function 72, FUN_00434a0e)
struct LevelMarker {
    float place[3] = {};   // world
    float angles[3] = {};  // radians; the one about z is the heading
};

// The lists of things of the level (FUN_0044a39d makes an object of each
// entry; not read yet), by what scripts ask for them with
enum LevelList {
    kListActors,    // +0x3B8 (0xD0 bytes each), number at +0x396: function 65
    kListObjects,   // +0x3BC (0xB4), +0x398: function 37
    kListMovers,    // +0x3C0 (0x40), +0x39A: function 166
    kListThings,    // +0x3C4 (0x1C), +0x39C: function 116
    kListOthers,    // +0x3C8 (0x10), +0x39E: function 129
    kLevelLists
};

// A thing of the level with a model of the level's bank (+0x3BC of the DRAM,
// 0xB4 bytes each; the game's object of 0x9C bytes, FUN_0046850c)
struct LevelObject {
    float place[3] = {};   // world
    float angles[3] = {};  // radians (x, y, z), turned as the character
    int model = -1;        // in the level's bank (with flag 0x04)
    int animation = 0;     // the one asked for (+0x48 of the game's object; an identifier of its model's table; -1: none)
    // 0x02 seen, 0x04 has a model, 0x08 animated, 0x10 its glint (a thing to
    // take; 0x100 too), 0x20 its glint seen, 0x40 the glint only in the
    // flashlight's beam, 0x80 more parts (FUN_0046850c)
    uint16_t flags = 0;
    bool visible = false;  // flag 0x02 at first; scripts change it (functions 38, 39)
    // With flag 0x01, its place in the game's memory of the things (+0x1E):
    // whether it is seen is kept from one visit of the level to the next and
    // in the saves (-1: not kept)
    int memory = -1;
    // Its glint shown, with the object (flag 0x20 at first; function 97;
    // FUN_00468c2f)
    bool shadowVisible = false;
    // Playing its animation (+0x96): flag 0x08 at first; function 40 and the
    // scenes' order 17 start one. It plays once (or for ever if it loops),
    // moving the object along, and the object stays in its last pose
    // (FUN_00468ede)
    bool animating = false;
    // Its 4 more parts (flag 0x80): how long each is shown (+0x58 + 8k,
    // function 132) and whether it is on (+0x78 + 8k: 133 on, 135 off); a
    // value given to its model (+0x94, functions 190 and 201)
    int partTime[4] = {};
    bool partOn[4] = {};
    // Those parts (with a model and flag 0x80): a particle system of the
    // level's bank (+0x25 + 0x20k; -1 none) let out at a bone of its model
    // (+0x28 + 0x20k) while its time is not 0 (counting down if more than 0),
    // and a property animation of the bank on its model (+0xA5 + 4k; -1
    // none) started again when the part is turned on (FUN_00468ede)
    int partSystem[4] = { -1, -1, -1, -1 };
    int partBone[4] = {};
    int partLook[4] = { -1, -1, -1, -1 };
    int modelValue = 0;
    // Its model's animation as the game's model plays it (setModelAnimation,
    // FUN_004287d0: the same as the characters', with the animation's pace
    // and its transitions): the pose and the moves of each frame
    CharacterMover body;
};

// A particle system of the level put somewhere (+0x3C4 of the DRAM, 0x1C
// bytes each; the game's object of 0x50 bytes, FUN_0044f5b5): lightning in the
// sky, a light far away... Shown for some milliseconds by the scripts
// (function 117) and the scenes (order 20), or always (flag 0x01)
struct LevelThing {
    int system = 0;          // of the level's bank (+1)
    uint16_t flags = 0;      // +2
    float place[3] = {};     // world (+4)
    float angles[3] = {};    // radians (+0x10)
};

// A character of the scenes (+0x3C0 of the DRAM, 0x40 bytes each; the
// game's object of 0x2AC bytes, FUN_00429510, its frame FUN_00429855): a
// model of the level's bank that stands, walks or plays an animation as the
// scenes and the scripts say. What it does (+0x23C):
//
//   0  stands (its animation 1)       1  walks (2)       2  runs (3)
//   3  its animation 4                4  plays `animation` once, then 0
//   5  hidden                         6  follows the hero: walks (2) or runs
//                                        (3, further than 400 cm) up to 200 cm
//                                        from it, else stands
//
// It may also be going to a marked place (+0x24C: arrived once past it,
// +0x24D) and turning to face one (+0x268; the place +0x274, the time so far
// and in all +0x26C and +0x270), as the hero does
struct LevelMover {
    float place[3] = {};   // world (+0)
    float angles[3] = {};  // radians (+0x0C)
    int model = -1;        // of the level's bank (+0x18)
    uint16_t flags = 0;    // +0x1C: 0x01 shown at first (else hidden: 5)
    int state = 5;
    int animation = 0;     // an identifier of its model's table, for state 4 (+0x60)
    bool going = false, arrived = false;
    float goingFrom[3] = {}, goingTo[3] = {};
    bool turning = false;
    float turnTime = 0, turnDuration = 0;
    float turnPoint[3] = {};  // the marked place it turns to
    CharacterMover body;   // where it is and its animation
};

// A particle system of the level turned on and off (+0x3C8 of the DRAM,
// 0x10 bytes each; the game's object of 0x18 bytes, FUN_0044f99f): by the
// scripts (functions 130, 131) and the scenes (orders 21, 22)
// A light of the list +0x3C8 (FUN_0044f99f): a light of type 2 at a place,
// driven by a property animation of the level's bank (the shots' glow seen
// through a doorway). Function 130 turns it on and plays its animation again,
// 131 turns it off
struct LevelOther {
    int animation = -1;     // of the level's bank (+1)
    uint16_t flags = 0;     // +2: 0x01 on at first
    float place[3] = {};    // world (+4)
    bool on = false;
    int starts = 0;         // how many times function 130 started it
};

constexpr uint16_t kObjectSeen = 0x02, kObjectHasModel = 0x04, kObjectAnimated = 0x08, kObjectShadowSeen = 0x20;

// Where an actor is in its life (+0x2B2 of the game's actor): the game's
// numbers; 3, 4 and 5 are on the way to 1, 0 and 2
enum class ActorPresence : int {
    Away = 0,     // not in the level, not drawn
    Here = 1,     // in the level and drawn
    Done = 2,     // dead or finished (its class puts it there after its animation 5)
    Coming = 3,   // appearing to act (order 2)
    Leaving = 4,  // order 4: its class's animation to go away (+0x64), then away
    Dying = 5,    // order 5
};

// A place where an actor of the level can appear (its record +0x14 on, 0x1C
// bytes each; FUN_00451012): marks (1: it does not go away from it), how far
// the hero (and the actor, to stay) may be from it (cm), where and how turned
struct ActorPlace {
    uint16_t marks = 0;
    int reach = 0;
    float place[3] = {};
    float angles[3] = {};
};

// An actor of the level: a monster or another character (+0x3B8 of the DRAM,
// 0xD0 bytes each; FUN_00454b20 makes one of 16 classes by its kind, and all
// read the record with FUN_00450c42)
struct LevelActor {
    int model = -1;         // in the level's bank
    int kind = 0;           // its class (+8)
    int memory = -1;        // its slot among the actors kept from level to level (+0xA of its record)
    bool otherAppear = false;  // its record's +6 & 4 (+0x2C8, FUN_00450c42): its class's other way in
    float place[3] = {};    // world
    float angles[3] = {};   // radians, turned as the things with a model
    ActorPresence presence = ActorPresence::Away;
    bool shown = false;     // drawn (+0x27C)
    int behaviour = 0;      // +0x268 (function 66; 2 with start state 2)
    bool behaviourFresh = true;  // the behaviour has just started (+0x270)
    int life = -1;          // life points (+0x252); below 0 too once hurt (dying at its brain's next look)
    // Its life given (from NpcCarac.csv, on its first turn or as the level is
    // made); a life below 0 is not "not given" (a spider hurt below 0 got its
    // whole life back before its brain could kill it)
    bool lifeGiven = false;
    bool hitByHero = false;  // ours: hit by the hero since it (re)started (the boss life bar)
    int walkVariant = -1;   // added to its walking animation, chosen once by its class (+0x34C; -1: not yet)
    // What the scripts set (docs/SCRIPTS.md): the point of the map of ways it walks to
    // with behaviour 5 and the numbered script started once there (+0x274,
    // +0x278; functions 82, 115; -1 none), the numbered script started when
    // it dies (+0x2A8; 121), how far it sees (+0x258, 102; -1: its class's)
    // and two values whose use is not known (+0x25A: 98; +0x2B0: 184)
    int goalMarker = -1;
    int goalScript = -1;
    int deathScript = -1;
    float sight = -1;
    int value25A = 200;
    bool flag2B0 = false;
    bool goalReached = false;   // behaviour 5 got there this frame (its script to start)
    // A numbered script its class's brain starts this frame (startNumberedScript:
    // OBED_TRANSFORME's 30001 and 30002, HOWARD laser's 30003 and 30004); the
    // viewer starts it and clears it (-1 none)
    int startsScript = -1;
    // What the brains of the classes keep (core/monsterBrains): the
    // animation asked for the frame before (an identifier) and whether it
    // ended or looped then (what setModelAnimation answers), shots do not
    // hurt it (+0x27D), and the class's own values (+0x33C on: marks,
    // counters)
    int lastIdentifier = -1;
    bool animationOver = false;
    bool invulnerable = false;
    bool offFloor = false;
    bool blowLanded = false; // its last blow (moment of code 1) reached the hero (+0x250, FUN_00451f76)
    // A moment of code 2 of its animation grabbed the hero this frame
    // (FUN_00452b31 -> FUN_004351ad): the hero's first animation of being
    // held (an identifier; it goes on with the next two). -1 none; the
    // viewer takes it and clears it
    int grabsHero = -1;
    // It was set face to face with the hero this frame (its method +0x2C,
    // FUN_00452105): the viewer turns the hero to it and clears it
    bool facesHero = false;
    float fall = 0;          // how fast it falls (cm a frame, +0x344 of the ARACHNOCIDE)
    float floorZ = 0;        // the floor it falls to (+0x34C)
    bool thrashing = false;  // the PHOCOMELE strikes or is hurt (+0x344): its bigger splashes
    bool started = false;    // its class's values were set (its constructor)
    // Another actor of the level lets the hero go (behaviour 0xE or 0x12,
    // FUN_00452504): set by the viewer each frame for the HYBRIDE, which
    // steps aside (0x13)
    bool othersLetGo = false;
    // Where the hero looked at its brain's last turn (radians): the side a
    // shot comes from (the HYBRIDE's FUN_004414ee)
    float heroHeadingSeen = 0;
    bool wasHere = false;    // it was here the frame before
    bool comingIn = false;   // shown by order 2, with its effect (presence 3): its class's animation to appear (+0x60)
    bool appearing = false;  // playing its class's animation to appear (+0x60)
    int16_t own[16] = {};
    // Once dead, milliseconds before its body goes (FUN_00453878, +0x2AC:
    // with flag 2 of its record (+6) and its value +0xC at least 1, its
    // +0xE x 100; -1: the body stays)
    float removeAfter = -1;
    // Its effects (+0xA0, FUN_004541e2): 24 slots in six groups of three (the
    // fourth of each unused), each a kind and a number: 1 a particle system
    // of the level's bank, 2 a property animation of its model, 3 one of its
    // light, 4 the same as the slot of that number; 0 none. The first group
    // goes off when a shot of impact 0 hits it, the fifth with impact 1 and
    // the sixth with impact 2 (FUN_00454007)
    int8_t effectKind[24] = {}, effectNumber[24] = {};
    // The group of effects to set off this frame (its first slot; -1 none):
    // 4 as it dies (+0x38 of its class, FUN_004540bd), 8 as it appears with
    // its effect (order 2, +0x3C, FUN_00454111), 12 as it goes away with it
    // (order 4, +0x40, FUN_00454165). The viewer sets them off and clears it
    int effectGroup = -1;
    // Counters of its moments that play sounds by turns (+0x60 to +0x64 of
    // the game's actor: steps 100, 0xCD, 0x136, 0x14A, 0x14B; FUN_00452b31)
    uint8_t soundTurns[5] = {};
    // A moment of its animation shook the screen (code 999); the viewer
    // shakes it and clears it
    bool shakesScreen = false;
    // A moment of code 0x309 (FUN_00452b31): with a value, its kind's sound 8
    // goes round (+0x2B1; the viewer keeps its voice, +0x260, -1 none, -2 none
    // playing); with
    // 0 it stops and the hero is let go (its method +0x14 with 20000,
    // FUN_00435519: standing, not hurt nor held). The viewer clears it
    bool loopSound = false;
    int loopVoice = -1;
    bool letsHeroGo = false;
    // The property animation of the light it leaves as it dies (+0xAF of its
    // record when +0xAE is not 0; -1 none) and its number in the table of the
    // effects' models of the level's bank (loadEffectModels), at its bone 1: 5 for the PHOTOSAURE and the OPHTALMICIDE (FUN_0045e178,
    // FUN_00459268), 6 for ALAN and OBED (FUN_0042ba44, FUN_00456759)
    int deathFlash = -1;
    int deathFlashModel = 5;
    // HOWARD's particle system at its eyes (+0xAF of its record; FUN_0043c185,
    // FUN_0043f33b); -1 none
    int eyeSystem = -1;
    // Where it goes to by itself (+0x274: the PHOTOSAURE backing away), and
    // for how long it has been going (milliseconds)
    float goal[3] = {};
    float goingFor = 0;
    // The points of the map of ways it goes by to its goal (FUN_004539ed:
    // +0x284 how many, +0x288 their numbers), and the one it goes to now
    std::vector<int> wayPoints;
    size_t wayAt = 0;
    // Ours: how long it has gone round its point without seeing the next
    // one straight (followScriptsWay)
    float roundWayPoint = 0;
    // Stuck (+0x24C, FUN_00451e79): it has not moved a whole centimetre for
    // more than 10 frames of the game (+0x248 counts them); its brain then
    // looks for another way. Where it was last seen moving, and since when
    float stillAt[3] = {};
    float stillFor = 0;
    bool stuck = false;
    CharacterMover body;    // its animation and where it is (core/actorBrain)
    // Its places to appear (+0x12 how many; with 2 or more it appears, goes
    // and comes back by itself, core/actorBrain actorPlaces), the one it is
    // at (+0x2C6), the time it waits before appearing or coming back
    // (+0x10 x 100 ms) and its clock (+0x2D0: from the level's start, set to
    // 0 as it dies or goes away)
    std::vector<ActorPlace> places;
    int placeAt = 0;
    float placeWait = 0;
    float placeClock = 0;
    bool wasDying = false;  // dying the frame before (its clock starts again)
};

// A point of the level's map of ways (+0x3D0 of the DRAM, 0x20 bytes each):
// its place, and the points it leads to (+0x1A how many, +0x1C where their
// numbers are, a byte each)
struct LevelWay {
    float place[3] = {};
    std::vector<int> next;
};

// A light of the level (+0x3CC of the DRAM, 0x18 bytes each, +0x3A0 how
// many; setupLevelFromDram makes each with FUN_0044fba2: the game's type 0).
// It lights the sides of the models facing it: fully up to the first reach,
// then less and less up to the second (lightModelVertices, 0x41AA80)
struct LevelLight {
    float place[3] = {};                 // world
    uint8_t colourLit[3] = {};           // while the level is lit (+0x0C)
    uint8_t colourDark[3] = {};          // in the dark (+0x10)
    float fullReach = 0, reach = 0;      // cm (+0x14, +0x16)
};

struct LevelLogic {
    std::vector<uint8_t> block;  // the DRAM block: the scripts are places in it
    bool hasCollision = false;
    CollisionMap collision;
    TriggerMap triggers;
    std::vector<PassTrigger> passTriggers;
    std::vector<ZoneTrigger> zoneTriggers;
    uint32_t levelScript = 0;    // run when entering the level, before the entry's (+0x14)
    uint32_t leaveLevelScript = 0; // run when leaving the level (+0x18, FUN_0044bb59)
    uint32_t noActionScript = 0; // the action button pressed outside any zone with one (+0x1C)
    std::vector<LevelEntry> entries;
    std::vector<LevelMarker> markers;
    std::vector<LevelObject> objects;
    std::vector<LevelActor> actors;
    std::vector<LevelThing> things;
    std::vector<LevelMover> movers;
    std::vector<LevelOther> others;
    std::vector<LevelLight> lights;
    // The map of ways (+0x3D0 of the DRAM, +0x3A2 how many; 0x20 bytes each):
    // the monsters go from point to point of it
    std::vector<LevelWay> ways;
    // The level's flags (+0x10): 0x02 it rains (its system at +0x3F1),
    // 0x04 it rains from the start (function 105 changes it), 0x08 splashes
    // under the feet (the system at +0x3F3); FUN_0044a39d, FUN_0044b088
    uint32_t flags = 0;
    // The hero's model in the bank of the same file (+0x38C, i16; loadLevelData
    // 0x44BEBD gives it to initHero 0x433BF5): Aline wears other clothes in
    // some levels (where she starts, level 132's Aline01); -1 none
    int heroModel = -1;
    // The models' ambient colour (FUN_0044a39d -> FUN_00418696): +0x24 while
    // the level is lit (its state's bit 0x10), +0x28 in the dark (0..255)
    uint8_t ambientLit[3] = {}, ambientDark[3] = {};
    int rainSystem = -1;
    int splashSystem = -1;
    // The PHOCOMELE's bigger splashes as it strikes or is hurt (+0x3F5;
    // FUN_0045c8d4)
    int thrashSystem = -1;
    // The hero's ring on the water when the splashes find no bone at its
    // surface (+0x3F7; FUN_0043a4fd)
    int ringSystem = -1;
    // The hero's blood as a blow reaches it (+0x3F9; FUN_0043a3e0 makes the
    // hero's emitter +0x70 of it, FUN_0043acda lets it out at bone 3)
    int bloodSystem = -1;
    // The points of the water's surface (+0x3D4, +0x3A4 how many; 0x20 bytes
    // each for the game, FUN_0044a113): function 44 of the scripts takes one,
    // and its height + 2 is the water's (DAT_00505768, 0x4BC4B0). Each is
    // kept as the game keeps it, turned by its quarter turns (FUN_004189a1)
    std::vector<std::array<float, 3>> waterPoints;
    // The slots of the level's sound bank (-1: none) for the game's sounds
    // (+0x34 of the DRAM: 32 general ones, FUN_0044cac0) and for the 24
    // sounds of each kind of actor (+0x74, 0x30 bytes a kind, FUN_0044cb04)
    std::array<int16_t, 32> generalSounds{};
    std::array<std::array<int16_t, 24>, 16> actorSounds{};
    // The sounds of each kind of floor (+0x3DC, number at +0x3A8; 0x90 bytes,
    // 72 slots each): the moments of code 100 of the hero's animations play
    // the slot of their value (footsteps; FUN_00434409, FUN_0044cb6b)
    std::vector<std::array<int16_t, 72>> floorSounds;
    // Scripts by number (+0x3E0, 8 bytes each: number, script; +0x3AA how
    // many): scripts and the game start them by number (FUN_0044a1b7)
    std::vector<std::pair<int, uint32_t>> events;
    int listSizes[kLevelLists] = {};
    // Its texts (+0x374): the ones the English version shows; the Spanish
    // one shows others instead (docs/FORMATOS.md, "Textos e idiomas")
    std::vector<std::string> texts;
};

// Reads the logic of levels\<level>\<fileName>. False if the file is missing
// or is not a DRAM of the version the game takes (0x0131554C)
bool loadLevelLogic(const std::string& dataFolder, int level, const std::string& fileName, LevelLogic& out);

// The way in when coming from a level (-1: starting the game), as the game
// chooses it (FUN_0044b3e1): the forced one, else the one from that level;
// the first if none fits. nullptr if the level has none
const LevelEntry* chooseEntry(const LevelLogic& logic, int fromLevel);

#pragma once

// The brains of the actors of the level (monsters and other characters).
// Every class of actor has its own (FUN_00454b20 makes them; entry +0x24 of
// their tables runs each frame); this is the one of the base class
// (FUN_00451853), with the reach and turning of each class from their
// constructors, for every class. What the behaviours do (+0x268; the scripts
// set them with function 66):
//
//   0       nothing (here it stands, playing its animation 1)
//   1       waits (animation 1) until the hero comes within its sight, then 4
//   2       faces the hero and attacks (animation 3); once the attack is over,
//           if the hero is out of reach, 4
//   3, 9    back to 1
//   4       faces the hero and goes towards it (animation 2); within reach, 2
//   5       walks to a marked place (goal), starts its script and goes away
//   7, 8    hurt (animation 4): with no life left it dies, else 4
//
// The animations are identifiers of the model's table (setModelAnimation,
// FUN_0041806d): 1 standing, 2 walking, 3 attacking, 4 hurt, 5 dying.
//
// The PHOTOSAURE has its own (FUN_0045ce8f):
//
//   1       waits (1) until it sees the hero, roars (16), then 4
//   2       goes for the hero (2; 3 once it has fled); in the flashlight's
//           beam it flees (0xD to 0x10); ahead of it, at 220 to 250 cm it
//           leaps (0x12), at 80 to 100 bites (0x13), nearer it backs away
//           (0x11)
//   4       goes for the hero by the level's map of ways; then 2
//   7, 8    hurt (8), then 2; with no life left it dies
//   0xC     as 2, running (3, or 10 within 250 cm)
//   0xD..10 flees (17, 19, 18 or 20), then 0x15 or 0x16
//   0x11    backs away to a place 2 m behind it (the game: the nearest
//           waypoint), then 2 or 0xC
//   0x12    leaps at the hero (4; its blow reaches 300 cm), then 0x15/0x16
//   0x13    bites (6; 100 cm), then 0x15/0x16
//   0x15/16 recovers (11 or 10), then 2 or 0xC
//
// The other classes' brains (the HYBRIDE's FUN_0043f8cf...) are in
// core/monsterBrains

#include <array>
#include <vector>

#include "collisionMap.h"
#include "levelLogic.h"
#include "npcTable.h"
#include "skeletonModel.h"

// What makes the classes differ in the base brain (their constructors)
struct ActorClass {
    float sight = 400;       // cm: within it, the hero is seen (+0x258)
    float reach = 120;       // cm: within it, it attacks (+0x25C)
    float turning = 0x400;   // how fast it faces the hero, of 4096 per frame of 30 a second (+0x54)
    bool randomWalk = false; // walks with 2 or 27, chosen at random once (HYBRIDE, +0x34C)
    // The identifiers of its animations: the base class's 1 to 5; the classes
    // with brains of their own use others (their attacks carry the blow, the
    // moment of code 1)
    int standing = 1, walking = 2, attacking = 3, hurt = 4, dying = 5;
};

// The class of a kind of actor (+8 of its record: NpcCarac.csv names them)
ActorClass actorClass(int kind);

// One frame of an actor that is here or dying: its brain chooses what to do
// and its animation, and its body moves (against the collision map, nullptr:
// anywhere). The hero is where its feet are (heroAlive: it is not dead);
// npc: its kind's characteristics (nullptr: none). The pose to show is left
// in actor.body.pose. Returns the damage its blows did to the hero this
// frame (the moments of code 1 of its animations, FUN_00452b31), 0 if none;
// the sounds it makes (numbers of its kind's sounds) are added to sounds
// inLight: the flashlight's beam is on it (the PHOTOSAURE flees)
// heroHeading: where the hero looks; otherAttacks: another actor attacks
// already (only one at a time); ways: the level's map of ways (the classes'
// brains, core/monsterBrains); heroHit: the hero is hurt or held (the
// PHOTOSAURE backs away)
// An order to an actor (its queue, FUN_0045126c; carried out at once here):
// 1 appear, 2 appear with its effect, 3 go away, 4 go away with its effect,
// 5 die, 6 start again (its life anew and, if not -1, that behaviour)
void orderActor(LevelActor& actor, int order, int behaviour = -1);

// The scripts give the actor a behaviour (script function 66 with
// shotsHurt, scene order 38 without: FUN_00452586 then FUN_00452623). As the
// game, the shots hurt it again if shotsHurt, if it is not in the level, or if
// it was going to the scripts' place (behaviour 5: unhurt on the way)
void giveActorBehaviour(LevelActor& actor, int behaviour, bool shotsHurt);

// What an actor with 2 or more places to appear does by itself this frame,
// before its brain (FUN_00451012): away, once its wait is over, it appears
// with its effect at the first place the hero is near; here, unless its
// place has mark 1, it goes away with its effect when the hero or itself is
// out of the place's reach; dead, once its wait is over, it comes back at
// another place the hero is near. hero: where the hero is (far away if
// none). Returns what it did: 0 nothing, 1 appeared, 2 went away, 3 came back
int actorPlaces(LevelActor& actor, const float hero[3], float milliseconds);

int updateActor(LevelActor& actor, const SkeletonModel& model, const float hero[3], bool heroAlive,
                float milliseconds, const CollisionMap* collision, const NpcCharacteristics* npc,
                std::vector<int>* sounds = nullptr, bool inLight = false, float heroHeading = 0,
                bool otherAttacks = false, const std::vector<LevelWay>* ways = nullptr, bool heroHit = false);

// The sounds an actor makes at a moment of its animation (FUN_00452b31):
// code 201, numbers 0..23 of its kind's sounds by its value (several pick one
// at random or by turns, some only now and then); code 200, its steps:
// kStepSound + one of the four slots of its kind in the table of the floor it
// stands on
constexpr int kStepSound = 1000;
void actorEventSounds(LevelActor& actor, const AnimationEvent& e, std::vector<int>& out);

// The actor the hero aims at and shoots (FUN_00438920 keeps the three
// nearest at +0xB8, the first is the target; the shot hurts it, FUN_0046a0e2):
// shown, hurtable, more than 15 cm ahead of the hero (its way along the
// ground times where it looks), seen from 145 cm over the hero's feet to
// its aim height without a wall between (a sphere of 5 cm through the map,
// FUN_00403249) and the nearest under 2000 cm. -1: none
int aimedActor(const std::vector<LevelActor>& actors, const CharacterMover& hero, const CollisionMap* map);

// The three nearest of those (the hero's list +0xB8, nearest first): the
// actor and its distance (cm) from 145 cm over the hero's feet to its aim
// height. Fewer if there are not three
struct AimedActor {
    int actor;
    float distance;
};
std::vector<AimedActor> aimedActors(const std::vector<LevelActor>& actors, const CharacterMover& hero,
                                    const CollisionMap* map);

// The height over its feet (cm) where the hero aims at an actor of a kind
// (+0x262, set by each class's constructor: the dogs 50, the hybrids 160...)
float aimHeight(int kind);

// A shot hits an actor (FUN_00452096): it loses the damage from its life and
// is hurt (behaviour 7); its brain kills it once the hurt is over if it has
// no life left. npc: its kind's characteristics, for its life if not given yet
// distance: how far the shot came from (cm); weapon: its number (the
// classes' own ways of taking it, core/monsterBrains). False if the shot
// does nothing to it (not here: dead, away)
bool hurtActor(LevelActor& actor, int damage, const NpcCharacteristics* npc, float distance = 0, int weapon = 0);

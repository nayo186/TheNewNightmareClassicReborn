#pragma once

// The brains of the monsters' classes. The game makes each actor of a class
// chosen by its kind (FUN_00454b20) and every class has a brain of its own
// (entry +0x24 of its table), its own animations to appear, go away and die
// (+0x60, +0x64, +0x68) and its own way of taking a shot (+0x28). The base
// class's brain is in core/actorBrain; the others, read from the
// executable, here (docs/ALONE4_EXE.md, "Los cerebros de los
// monstruos").
//
// A brain chooses each frame what the actor does (its behaviour, +0x268) and
// the animation to play (an identifier of its model's table), asking the
// game's questions: does it see the hero (nearer than its sight, +0x258),
// is the hero ahead of it, are they face to face, does another actor attack
// already (only one at a time), is the hero free.

#include <array>
#include <vector>

#include "levelLogic.h"
#include "npcTable.h"
#include "skeletonModel.h"

// What a brain sees around the actor this frame
struct MonsterSurroundings {
    const float* hero = nullptr;  // the hero's feet in the world
    float heroHeading = 0;        // radians (at 0 it looks along +y)
    bool heroFree = true;         // alive and not held (hero +0x35C)
    bool otherAttacks = false;    // another actor of the level attacks (FUN_00452504 with 2)
    bool heroHit = false;         // the hero hurt or held (FUN_0042f04c: its +0x4C, states 0x11, 0x12)
    bool inLight = false;         // the flashlight's beam is on it (FUN_004524ea)
    const std::vector<LevelWay>* ways = nullptr;  // the level's map of ways
    const CollisionMap* collision = nullptr;      // its walls (whether the way to the hero is free)
    float milliseconds = 0;
};

// Whether the actor's kind has a brain here (not the base one)
bool hasClassBrain(int kind);

// One frame of the class's brain: the behaviour may change, and the animation
// to play (an identifier) and how much it turns (radians, more is to the left)
// are given. Returns how far from the hero it is to be set face to face this
// frame (cm, its method +0x2C, FUN_00452105: as it grabs the hero), 0 none
int classBrain(LevelActor& a, const SkeletonModel& model, const MonsterSurroundings& s, int& identifier, float& turnBy);

// The animation the class dies with (its method +0x68: an identifier, -1 none)
int classDeathAnimation(const LevelActor& a);

// Whether the class hides the body once its death has played (its method
// +0x68 calls its +0x30 with 0: all but the HOWARDs, OBED and the ROTWEILERs)
bool classHidesBody(const LevelActor& a);

// Whether the class keeps to the floor as it moves (+0x24D, set by its maker:
// FUN_00451e79 sticks it to the floor only then). The TRICERAPTOR's maker
// (FUN_00467290) clears it: it flies, up and down as its animations go
bool classKeepsToFloor(const LevelActor& a);

// The actor's radius (+0x50): 45 for the base class (FUN_0042eb60), set
// again by the constructors of some classes. The plasma, the rockets and the
// grenades reach an actor within it (FUN_0046aef7, FUN_0045ea52, FUN_0045fe4e)
float classRadius(int kind);

// Ours (the boss life bar): whether the class is one of the special monsters
// fought (TRICERAPTOR, OBED_TRANSFORME, ALAN_TRANSFORME, the HOWARDs)
bool classIsSpecial(const LevelActor& a);
// Ours: how much of its fight is left, 0..1: its life of maxLife (below 0:
// 0), or for OBED_TRANSFORME, whom bullets do not hurt, the reels left of
// the 11 that end the fight (+0x342)
float classFightLeft(const LevelActor& a, int maxLife);
// Ours: whether it is stunned (the TRICERAPTOR's 0xD and 0xE)
bool classStunned(const LevelActor& a);

// The animation the class appears or goes away with (+0x60, +0x64; -1 none)
int classAppearAnimation(const LevelActor& a);
int classLeaveAnimation(const LevelActor& a);

// A shot hits the actor (the class's method +0x28): its damage, from how far
// and with which weapon (its big-hit distance is in npc)
void classHurt(LevelActor& a, int damage, float distance, int weapon, const NpcCharacteristics* npc);

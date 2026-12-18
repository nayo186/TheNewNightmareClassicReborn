#include "actorBrain.h"

#include <cmath>

#include "monsterBrains.h"
#include <algorithm>
#include <cstdlib>

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kFramesPerMillisecond = 0.030003f;  // frames of 30 a second (DAT_004bd6c8)

// The turn that faces a point (FUN_0042f4db): part of the way each frame, as
// much as the class turns (of 4096) per frame of 30 a second
// How near a marked place an actor going there (behaviour 5) has got there
// (+0x25E of the game's actor; its value is not read yet)
constexpr float kMarkerReached = 50.0f;

float turnTowards(const CharacterMover& body, const float point[3], float turning, float milliseconds)
{
    const float dx = point[0] - body.x, dy = point[1] - body.y;
    if (dx == 0 && dy == 0)
        return 0;
    const float wanted = std::atan2(-dx, dy);  // looking along +y at 0, more to the left
    const float left = std::remainder(wanted - body.heading, 2 * kPi);
    const float perFrame = std::fmin(turning / 4096.0f, 1.0f);
    const float part = 1.0f - std::pow(1.0f - perFrame, milliseconds * kFramesPerMillisecond);
    return left * part;
}

// How far the hero is (FUN_0042f1f4 with its last argument 1: in 3D)
float distanceTo(const CharacterMover& body, const float point[3])
{
    const float dx = point[0] - body.x, dy = point[1] - body.y, dz = point[2] - body.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Bodies do not go into each other: the actor and the hero are cylinders of
// radius 20 (FUN_00450c42 gives the actor its own, like the hero's), so the
// actor is pushed back to 40 cm from the hero if it came nearer, through
// the walls of the map as it moves (never into one)
void keepApart(CharacterMover& body, const float hero[3], const CollisionMap* collision)
{
    constexpr float kApart = 2 * kCharacterRadius;
    const float dx = body.x - hero[0], dy = body.y - hero[1];
    const float d = std::sqrt(dx * dx + dy * dy);
    if (d >= kApart || std::fabs(body.z - hero[2]) > 100)
        return;
    float to[2] = { hero[0], hero[1] - kApart };
    if (d >= 0.01f) {
        to[0] = hero[0] + dx * kApart / d;
        to[1] = hero[1] + dy * kApart / d;
    }
    if (!collision) {
        body.x = to[0];
        body.y = to[1];
        return;
    }
    const float from[3] = { body.x, body.y, body.z + kCharacterCentreHeight };
    const float target[3] = { to[0], to[1], from[2] };
    float end[3];
    moveSphere(*collision, from, target, kCharacterRadius, end);
    body.x = end[0];
    body.y = end[1];
}

// Sets the behaviour from the next frame on, as just started (FUN_00452586)
void behave(LevelActor& actor, int behaviour)
{
    actor.behaviour = behaviour;
    actor.behaviourFresh = true;
}

} // namespace

ActorClass actorClass(int kind)
{
    ActorClass c;
    switch (kind) {
    case 10:  // HYBRIDE_2 and HYBRIDE (FUN_0043f710)
    case 15:
        c.sight = 2000;
        c.turning = 0x100;
        c.reach = 70;  // +0x344: within it, behaviour 0x1E attacks with 10 (blow at 80 cm)
        c.attacking = 10;
        c.randomWalk = true;
        break;
    default:
        break;
    }
    return c;
}

// Whether the hero is ahead of the actor (FUN_0045244e: within about 20
// degrees of where it looks)
bool heroAhead(const CharacterMover& body, const float hero[3])
{
    const float dx = hero[0] - body.x, dy = hero[1] - body.y;
    const float d = std::sqrt(dx * dx + dy * dy);
    if (d < 0.01f)
        return true;
    const float fx = -std::sin(body.heading), fy = std::cos(body.heading);
    return (fx * dx + fy * dy) / d * 4096.0f > float(0xEFF);
}

void actorEventSounds(LevelActor& actor, const AnimationEvent& e, std::vector<int>& out)
{
    const int value = e.value;
    const int r = std::rand();
    if (e.code == 200) {
        // Its steps (FUN_0042f1b9, FUN_0044cbaf): 0..3 that slot, 100 the
        // first two by turns
        if (value >= 0 && value < 4)
            out.push_back(kStepSound + value);
        else if (value == 100)
            out.push_back(kStepSound + (actor.soundTurns[0]++ & 1));
        return;
    }
    if (e.code != 201)
        return;
    uint8_t* turns = actor.soundTurns;
    if (value >= 0 && value <= 0x17)
        out.push_back(value);
    else if (value == 100)
        out.push_back(r % 6);
    else if (value == 0x65)
        out.push_back(r & 1);
    else if (value == 0x66)
        out.push_back((r & 1) + 2);
    else if (value == 0x67) {
        out.push_back((r & 1) + 4);
        out.push_back(std::rand() & 3);  // the game goes on into 0x68
    } else if (value == 0x68)
        out.push_back(r & 3);
    else if (value == 200)
        out.push_back(r % 5 + 0x13);
    else if (value == 0xC9)
        out.push_back((r & 1) + 0x13);
    else if (value >= 0xCA && value <= 0xCC) {
        if (r % 6 == 0)
            out.push_back(value - 0xCA + 0x15);
    } else if (value == 0xCD) {
        if ((turns[1]++ & 3) < 3)  // three times in four
            out.push_back(r % 3 + 0x13);
    } else if (value == 0xCE)
        out.push_back(r % 3 + 0x15);
    else if (value == 300) {
        if ((r & 4) == 0)
            out.push_back((std::rand() & 1) + 0x11);
    } else if (value == 0x12D) {
        if ((r & 4) == 0)
            out.push_back(0x11);
    } else if (value == 0x12E) {
        if ((r & 4) == 0)
            out.push_back(0x12);
    } else if (value == 0x12F) {
        if ((r & 7) == 0)
            out.push_back((std::rand() & 1) ? 0x12 : 0x11);
    } else if (value == 0x130)
        out.push_back((r & 3) == 0 ? 0x14 : 0x11);
    else if (value == 0x136)
        out.push_back((turns[2]++ & 1) ? 0xF : 0x12);
    else if (value == 0x140) {
        if ((r & 7) == 0)
            out.push_back(0x10);
    } else if (value == 0x14A)
        out.push_back((turns[3]++ & 1) ? 0xE : 0xF);
    else if (value == 0x14B)
        out.push_back((turns[4]++ & 1) ? 0xB : 0xC);
    else if (value == 0x14F)
        out.push_back((r & 1) + 0xD);
    else if (value == 0x150)
        out.push_back(r % 3 + 0xD);
    else if (value == 0x154)
        out.push_back((r & 3) + 8);
    else if (value == 0x155)
        out.push_back((r & 1) + 8);
    else if (value == 0x156)
        out.push_back((r & 1) + 10);
    else if (value == 0x159)
        out.push_back((r & 1) + 6);
}

namespace {

// A moment of its animation (FUN_00452b31): its sounds, and code 0x29A,
// shots do not hurt it (+0x27D) while its value is not 0; code 999, the
// screen shakes a little (FUN_004194cd(5, 25): 10 pixels for 25 ms); code
// 0x309 its sound going round, and with 0 the hero let go (loopSound)
void actorMoment(LevelActor& actor, const AnimationEvent& e, std::vector<int>* sounds)
{
    if (sounds)
        actorEventSounds(actor, e, *sounds);
    if (e.code == 0x29A)
        actor.invulnerable = e.value != 0;
    else if (e.code == 999)
        actor.shakesScreen = true;
    else if (e.code == 0x309) {
        actor.loopSound = e.value != 0;
        if (e.value == 0)
            actor.letsHeroGo = true;
    }
}

} // namespace

// Stuck or not after its move (FUN_00451e79): its place in whole
// centimetres the same as before for more than 10 frames of 30 a second
static void noteStuck(LevelActor& actor, float milliseconds)
{
    const CharacterMover& body = actor.body;
    if (std::trunc(body.x) != std::trunc(actor.stillAt[0]) || std::trunc(body.y) != std::trunc(actor.stillAt[1])
        || std::trunc(body.z) != std::trunc(actor.stillAt[2])) {
        actor.stillAt[0] = body.x;
        actor.stillAt[1] = body.y;
        actor.stillAt[2] = body.z;
        actor.stillFor = 0;
    } else
        actor.stillFor += milliseconds;
    actor.stuck = actor.stillFor > 10 * 1000.0f / 30.0f;
}

// A frame of an actor whose class has a brain of its own: dying with its
// class's animation, or its brain choosing; its animation plays and moves it,
// and its blows hurt the hero
static int updateClassActor(LevelActor& actor, const SkeletonModel& model, const float hero[3], bool heroAlive,
                     float milliseconds, const CollisionMap* collision, const NpcCharacteristics* npc,
                     std::vector<int>* sounds, float heroHeading, bool otherAttacks,
                     const std::vector<LevelWay>* ways, bool inLight, bool heroHit)
{
    CharacterMover& body = actor.body;
    int identifier = 1;
    float turnBy = 0;
    int damage = 0;
    // Just appeared: its class's animation for it first (+0x60)
    // (shots do not hurt it meanwhile: +0x27D, FUN_00457c1b)
    // (only shown with its effect, order 2: FUN_00451012 calls +0x60 in presence 3)
    if (actor.presence == ActorPresence::Here && !actor.wasHere && actor.comingIn && classAppearAnimation(actor) >= 0
        && animationWithIdentifier(model, classAppearAnimation(actor)) >= 0) {
        actor.appearing = true;
        actor.invulnerable = true;
    }
    if (actor.presence == ActorPresence::Here && !actor.wasHere)
        actor.comingIn = false;
    actor.wasHere = actor.presence == ActorPresence::Here;
    if (actor.appearing && actor.lastIdentifier == classAppearAnimation(actor) && actor.animationOver) {
        actor.appearing = false;
        actor.invulnerable = false;
    }
    // Dying from before this turn: the animation played now is its death's
    // (a brain that kills it now played another, maybe just ended)
    const bool dyingBefore = actor.presence == ActorPresence::Dying;
    if (actor.presence == ActorPresence::Leaving) {
        // Going away with its effect: its class's animation, then away and
        // hidden (+0x64: FUN_00457c6c...); none, at once
        const int leaving = classLeaveAnimation(actor);
        if (leaving < 0 || animationWithIdentifier(model, leaving) < 0
            || (actor.lastIdentifier == leaving && actor.animationOver)) {
            actor.presence = ActorPresence::Away;
            actor.shown = false;
            actor.lastIdentifier = -1;
            actor.animationOver = false;
            return 0;
        }
        identifier = leaving;
    } else if (actor.appearing) {
        identifier = classAppearAnimation(actor);
    } else if (actor.presence == ActorPresence::Dying) {
        identifier = classDeathAnimation(actor);
        if (identifier < 0 || animationWithIdentifier(model, identifier) < 0) {
            actor.presence = ActorPresence::Done;
            actor.shown = false;
            return 0;
        }
    } else {
        MonsterSurroundings s;
        s.hero = hero;
        s.heroHeading = heroHeading;
        s.heroFree = heroAlive;
        s.otherAttacks = otherAttacks;
        s.heroHit = heroHit;
        s.inLight = inLight;
        s.ways = ways;
        s.collision = collision;
        s.milliseconds = milliseconds;
        // Set face to face with the hero at that distance (its method +0x2C,
        // FUN_00452105): along the line from the hero to it, each looking at
        // the other
        const int placeAt = classBrain(actor, model, s, identifier, turnBy);
        if (placeAt > 0) {
            float dx = body.x - hero[0], dy = body.y - hero[1];
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d > 0.01f) {
                dx /= d;
                dy /= d;
            } else {
                dx = -std::sin(body.heading);
                dy = std::cos(body.heading);
            }
            body.x = hero[0] + dx * float(placeAt);
            body.y = hero[1] + dy * float(placeAt);
            body.heading = std::atan2(dx, -dy);
            actor.facesHero = true;
        }
    }
    int wanted = animationWithIdentifier(model, identifier);
    if (wanted < 0)
        wanted = animationWithIdentifier(model, 1);
    if (wanted < 0 && !model.animations.empty())
        wanted = 0;
    const float before[3] = { body.x, body.y, body.z };
    const AnimationClock clock = moveBody(body, model, wanted, milliseconds, turnBy, actor.offFloor ? nullptr : collision,
                                          classKeepsToFloor(actor));
    // Dying, where it is: no class's death (+0x68: FUN_0046738f, FUN_0043ae2b,
    // FUN_004612ac...) moves it by its animation (FUN_0042f4db); the
    // TRICERAPTOR's flew 3 m off
    if (actor.presence == ActorPresence::Dying) {
        body.x = before[0];
        body.y = before[1];
        body.z = before[2];
    }
    noteStuck(actor, milliseconds);
    actor.lastIdentifier = identifier;
    actor.animationOver = clock != AnimationClock::Running && body.animation == wanted && !body.blending;
    if (actor.presence == ActorPresence::Dying) {
        // Dead (FUN_00453878, presence 2): the body stays where it fell, in
        // the last pose of its animation (the viewer hides it only if the
        // level gave it a time, removeAfter). Only its death's animation
        // ends it: the TRICERAPTOR dies as its hurt (4) ends, and that end
        // was taken for its death's, hiding it at once
        if (dyingBefore && actor.animationOver) {
            actor.presence = ActorPresence::Done;
            // Most classes hide the body once its death has played (their
            // +0x68 calls +0x30 with 0): only its light stays a moment
            // (deathFlash) and its effects
            if (classHidesBody(actor))
                actor.shown = false;
        }
    } else if (actor.presence != ActorPresence::Leaving)
        keepApart(body, hero, actor.offFloor ? nullptr : collision);
    // Its blows (FUN_00452b31): a moment of code 1 hurts the hero within its
    // value and ahead
    for (const AnimationEvent& e : body.events) {
        if (e.code == 1) {
            actor.blowLanded = heroAlive && distanceTo(body, hero) <= float(e.value) && heroAhead(body, hero);
            if (actor.blowLanded)
                damage += npc && !npc->name.empty() ? std::max(npc->firstAttackDamage(), 0) : 0;
        }
        // A moment of code 2 grabs the hero, wherever it is (FUN_004351ad):
        // its value is the hero's first animation of being held
        if (e.code == 2 && heroAlive)
            actor.grabsHero = e.value;
        actorMoment(actor, e, sounds);
    }
    return heroAlive ? damage : 0;
}

int updateActor(LevelActor& actor, const SkeletonModel& model, const float hero[3], bool heroAlive,
                float milliseconds, const CollisionMap* collision, const NpcCharacteristics* npc,
                std::vector<int>* sounds, bool inLight, float heroHeading, bool otherAttacks,
                const std::vector<LevelWay>* ways, bool heroHit)
{
    if (!actor.lifeGiven) {
        actor.life = npc && !npc->name.empty() ? npc->life() : 1;
        actor.lifeGiven = true;
    }
    ActorClass c = actorClass(actor.kind);
    if (actor.sight >= 0)
        c.sight = actor.sight;  // set by the scripts (function 102)
    CharacterMover& body = actor.body;
    if (actor.walkVariant < 0)
        actor.walkVariant = c.randomWalk && (std::rand() & 1) ? 25 : 0;

    // The classes with brains of their own (core/monsterBrains)
    if (hasClassBrain(actor.kind))
        return updateClassActor(actor, model, hero, heroAlive, milliseconds, collision, npc, sounds, heroHeading,
                                otherAttacks, ways, inLight, heroHit);

    // Going away with its effect: away at once (the class has no animation for it)
    if (actor.presence == ActorPresence::Leaving) {
        actor.presence = ActorPresence::Away;
        actor.shown = false;
        return 0;
    }
    // Dying (order 5, FUN_0045c01d): its animation 5 where it is (it is not
    // moved by it), then it is done and hidden
    if (actor.presence == ActorPresence::Dying) {
        const int dying = animationWithIdentifier(model, c.dying);
        const float at[3] = { body.x, body.y, body.z };
        const AnimationClock clock =
            dying >= 0 ? moveBody(body, model, dying, milliseconds, 0, collision) : AnimationClock::Ended;
        body.x = at[0];
        body.y = at[1];
        body.z = at[2];
        if (clock != AnimationClock::Running) {
            actor.presence = ActorPresence::Done;
            actor.shown = false;
        }
        if (sounds && dying >= 0)
            for (const AnimationEvent& e : body.events)
                actorMoment(actor, e, sounds);
        return 0;
    }

    const float distance = distanceTo(body, hero);
    int animation = c.standing;
    float turnBy = 0;
    const bool fresh = actor.behaviourFresh;
    actor.behaviourFresh = false;
    switch (actor.behaviour) {
    case 1:
        // Waits until it sees the hero (FUN_00452277), then goes for it the
        // frame after
        if (!fresh)
            behave(actor, 4);
        else if (distance > c.sight)
            actor.behaviourFresh = true;  // still waiting
        break;
    case 2:
        animation = c.attacking;
        turnBy = turnTowards(body, hero, c.turning, milliseconds);
        break;
    case 3:
    case 9:
    case 0x80:
    case 0x81:
    case 0x82:
    case 0x83:
        behave(actor, 1);
        break;
    case 4:
        animation = c.walking + actor.walkVariant;
        if (animationWithIdentifier(model, animation) < 0)
            animation = c.walking;
        turnBy = turnTowards(body, hero, c.turning, milliseconds);
        if (distance <= c.reach && heroAlive)
            behave(actor, 2);
        break;
    case 5:
        // Walks (its animation 2) to the marked place the scripts gave it
        // (FUN_004539ed: by the level's map of ways; here straight); once
        // there (FUN_00453a6f) its numbered script starts, it goes away
        // (order 3) and does nothing (FUN_00451853)
        animation = 2;
        turnBy = turnTowards(body, actor.goal, c.turning, milliseconds);
        if (std::hypot(actor.goal[0] - body.x, actor.goal[1] - body.y) < kMarkerReached) {
            actor.goalReached = true;
            actor.behaviour = 0;
            actor.goalMarker = -1;
            if (actor.presence == ActorPresence::Here) {
                actor.presence = ActorPresence::Away;
                actor.shown = false;
            }
        }
        break;
    case 7:
    case 8:
        animation = c.hurt;
        break;
    default:  // 0, 6, 10...
        break;
    }

    int wanted = animationWithIdentifier(model, animation);
    if (wanted < 0)
        wanted = animationWithIdentifier(model, c.standing);
    if (wanted < 0 && !model.animations.empty())
        wanted = 0;
    const AnimationClock clock = moveBody(body, model, wanted, milliseconds, turnBy, collision);
    const bool over = clock != AnimationClock::Running;
    keepApart(body, hero, collision);

    // Its blows (FUN_00452b31): a moment of code 1 hurts the hero if it is
    // within its value (cm) and ahead, with the damage of its attack
    // (NpcCarac.csv; the first one, +0x254 = 0)
    int damage = 0;
    for (const AnimationEvent& e : body.events) {
        if (e.code == 1 && heroAlive && distanceTo(body, hero) <= float(e.value) && heroAhead(body, hero))
            damage += npc && !npc->name.empty() ? std::max(npc->firstAttackDamage(), 0) : 0;
        if (e.code == 2 && heroAlive)
            actor.grabsHero = e.value;  // grabs the hero (FUN_004351ad)
        actorMoment(actor, e, sounds);
    }

    // What waits for the end of an animation
    if (actor.behaviour == 2 && over) {
        if (distance > c.reach)
            behave(actor, 4);
        else
            body.animation = -1;  // still within reach: the attack starts again
    }
    if ((actor.behaviour == 7 || actor.behaviour == 8) && (over || wanted < 0)) {
        if (actor.life < 1)
            actor.presence = ActorPresence::Dying;
        else
            behave(actor, 4);
    }
    // A dead hero is not attacked any more: it goes back to waiting
    if (!heroAlive && actor.behaviour == 2)
        behave(actor, 1);
    return damage;
}

int aimedActor(const std::vector<LevelActor>& actors, const CharacterMover& hero, const CollisionMap* map)
{
    const std::vector<AimedActor> list = aimedActors(actors, hero, map);
    return list.empty() ? -1 : list[0].actor;
}

std::vector<AimedActor> aimedActors(const std::vector<LevelActor>& actors, const CharacterMover& hero,
                                    const CollisionMap* map)
{
    std::vector<AimedActor> list;
    const float eye[3] = { hero.x, hero.y, hero.z + 145.0f };
    for (size_t k = 0; k < actors.size(); k++) {
        const LevelActor& a = actors[k];
        if (a.presence != ActorPresence::Here || !a.shown || a.invulnerable || a.life == 0)
            continue;
        const float at[3] = { a.body.x, a.body.y, a.body.z + aimHeight(a.kind) };
        const float way[3] = { at[0] - eye[0], at[1] - eye[1], at[2] - eye[2] };
        // At heading 0 the hero looks along +y
        const float ahead = -way[0] * std::sin(hero.heading) + way[1] * std::cos(hero.heading);
        if (ahead <= 15.0f)
            continue;
        const float distance = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        if (distance >= 2000.0f || (list.size() == 3 && distance >= list.back().distance))
            continue;
        float end[3];
        if (map && moveSphere(*map, eye, at, 5.0f, end))
            continue;
        list.push_back({ int(k), distance });
        std::sort(list.begin(), list.end(), [](const AimedActor& a, const AimedActor& b) { return a.distance < b.distance; });
        if (list.size() > 3)
            list.pop_back();
    }
    return list;
}

float aimHeight(int kind)
{
    switch (kind) {
    case 0: return 50;    // PHOTOSAURE (FUN_0045CCD0)
    case 1: return 120;   // HOWARD_TRANFORME_LASER (FUN_0043D7B0)
    case 2: return 170;   // ARRACHEUR (FUN_0042C010)
    case 3: return 20;    // ARACHNOCIDE (FUN_0042D0C0)
    case 4: return 80;    // OPHTALMICIDE (FUN_00457AE0)
    case 5: return 50;    // PHOCOMELE (FUN_0045BF40)
    case 6:
    case 11:
    case 14: return 50;   // TYNDALOS, ROTWEILER(_ZOMBIE) (FUN_00461140)
    case 7: return 120;   // HOWARD_TRANFORME (FUN_0043AD20)
    case 8: return 20;    // RATLUX (FUN_00460670)
    case 9: return 190;   // ALAN_TRANSFORME (FUN_0042AE40)
    case 10:
    case 15: return 160;  // HYBRIDE(_2) (FUN_0043F710)
    case 12: return 180;  // OBED_TRANSFORME (FUN_00455EE0)
    case 13: return 100;  // TRICERAPTOR (FUN_00467290)
    default: return 180;  // the actors' own class (FUN_004509C0)
    }
}

bool hurtActor(LevelActor& actor, int damage, const NpcCharacteristics* npc, float distance, int weapon)
{
    if (actor.presence != ActorPresence::Here)
        return false;
    if (!actor.lifeGiven) {
        actor.life = npc && !npc->name.empty() ? npc->life() : 1;
        actor.lifeGiven = true;
    }
    actor.hitByHero = true;
    if (hasClassBrain(actor.kind)) {
        classHurt(actor, damage, distance, weapon, npc);
        return true;
    }
    actor.life -= damage;
    behave(actor, 7);
    return true;
}

void orderActor(LevelActor& a, int order, int behaviour)
{
    // Still coming in with its effect (presence 3 of FUN_0045126c, until its
    // class's +0x60 ends its animation to appear), it is not "here" (1): the
    // orders to go away or die are lost (level 27's stairs: two actors told
    // to appear with their effect and go away at once stay)
    const bool here = a.presence == ActorPresence::Here && !a.comingIn && !a.appearing;
    switch (order) {
    case 1:  // appear
    case 2:  // appear with its effect (3, then here; FUN_0045126c: +0x3C, the group 8)
        if (a.presence == ActorPresence::Away) {
            a.presence = ActorPresence::Here;
            a.shown = true;
            a.comingIn = order == 2;
            if (order == 2)
                a.effectGroup = 8;
        }
        break;
    case 3:  // go away
        if (here) {
            a.presence = ActorPresence::Away;
            a.shown = false;
        }
        break;
    case 4:  // go away with its effect (4: its class's animation, then away;
             // +0x40, the group 12)
        if (here) {
            a.presence = ActorPresence::Leaving;
            a.effectGroup = 12;
        }
        break;
    case 5:  // die: its brain plays its animation 5, then it is done and hidden
        if (here)
            a.presence = ActorPresence::Dying;
        break;
    case 6:  // start again: its life anew, standing (FUN_00454ab4), and a
             // behaviour if given (FUN_00452586: fresh, shots hurt it, no way)
        if (a.presence == ActorPresence::Done) {
            a.presence = ActorPresence::Away;
            a.lifeGiven = false;  // its kind's, on its next turn (NpcCarac.csv, as 0x507B62)
            a.hitByHero = false;
            if (behaviour >= 0) {
                a.behaviour = behaviour;
                a.behaviourFresh = true;
                a.invulnerable = false;
                a.wayPoints.clear();
                a.wayAt = 0;
            }
        }
        break;
    }
}

void giveActorBehaviour(LevelActor& a, int behaviour, bool shotsHurt)
{
    if (shotsHurt || a.presence != ActorPresence::Here || (a.behaviour == 5 && behaviour != 5))
        a.invulnerable = false;
    a.behaviour = behaviour;
    a.behaviourFresh = true;
}

namespace {

// Whether a point is within a place's reach (FUN_004537cf, FUN_00454a63:
// FUN_0042f27f with 1, the height counted)
bool withinPlace(const ActorPlace& place, const float at[3])
{
    const float dx = place.place[0] - at[0], dy = place.place[1] - at[1], dz = place.place[2] - at[2];
    return int(std::sqrt(dx * dx + dy * dy + dz * dz)) <= place.reach;
}

// Sets the actor at a place, turned as it says (FUN_0042ec5d, FUN_0042ed09)
void putAtPlace(LevelActor& a, int number)
{
    const ActorPlace& place = a.places[size_t(number)];
    a.placeAt = number;
    a.body.x = place.place[0];
    a.body.y = place.place[1];
    a.body.z = place.place[2];
    a.body.heading = place.angles[2];
    a.stillFor = 0;
    a.stuck = false;
}

} // namespace

int actorPlaces(LevelActor& a, const float hero[3], float milliseconds)
{
    a.placeClock += milliseconds;
    // Dying (order 5) sets its clock to 0 (FUN_0045126c)
    const bool dying = a.presence == ActorPresence::Dying;
    if (dying && !a.wasDying)
        a.placeClock = 0;
    a.wasDying = dying;
    if (a.places.size() < 2)
        return 0;
    switch (a.presence) {
    case ActorPresence::Away:
        // FUN_00454890: the first place the hero is near; its life anew,
        // attacking (FUN_00454ab4, FUN_00452586 with 2), and appears with its
        // effect
        if (a.placeClock > a.placeWait)
            for (size_t i = 0; i < a.places.size(); i++)
                if (withinPlace(a.places[i], hero)) {
                    putAtPlace(a, int(i));
                    a.lifeGiven = false;
                    a.behaviour = 2;
                    a.behaviourFresh = true;
                    a.invulnerable = false;
                    a.wayPoints.clear();
                    a.wayAt = 0;
                    orderActor(a, 2);
                    return 1;
                }
        break;
    case ActorPresence::Here: {
        // FUN_00454811 (presence 1 only: not while it appears, presence 3)
        if (a.comingIn || a.appearing || a.placeAt < 0 || size_t(a.placeAt) >= a.places.size())
            break;
        const ActorPlace& place = a.places[size_t(a.placeAt)];
        const float at[3] = { a.body.x, a.body.y, a.body.z };
        if ((place.marks & 1) == 0 && !(withinPlace(place, at) && withinPlace(place, hero))) {
            a.placeClock = 0;
            orderActor(a, 4);
            return 2;
        }
        break;
    }
    case ActorPresence::Done:
        // FUN_00454975: another place the hero is near; starts again
        // attacking (order 6 with 2) and appears with its effect
        if (a.placeClock > a.placeWait)
            for (size_t i = 0; i < a.places.size(); i++)
                if (int(i) != a.placeAt && withinPlace(a.places[i], hero)) {
                    putAtPlace(a, int(i));
                    orderActor(a, 6, 2);
                    a.lastIdentifier = -1;
                    a.animationOver = false;
                    orderActor(a, 2);
                    return 3;
                }
        break;
    default:
        break;
    }
    return 0;
}

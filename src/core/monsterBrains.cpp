#include "monsterBrains.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <queue>

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kFramesPerMillisecond = 30.0f / 1000.0f;

// The class of a kind (FUN_00454b20): its constructor
enum class MonsterClass {
    None,         // the base one (FUN_004509c0): core/actorBrain
    HowardLaser,  // 1: FUN_0043d7b0, brain FUN_0043d950
    Arracheur,    // 2: FUN_0042c010, FUN_0042c206
    Arachnocide,  // 3: FUN_0042d0c0, FUN_0042d25e
    Ophtalmicide, // 4: FUN_00457ae0, FUN_00457ce5
    Phocomele,    // 5: FUN_0045bf40, FUN_0045c047
    Dog,          // 6, 11, 14 (TYNDALOS, ROTWEILER, ROTWEILER_ZOMBIE): FUN_00461140, FUN_0046137f
    Howard,       // 7: FUN_0043ad20, FUN_0043ae5d
    Ratlux,       // 8: FUN_00460670, FUN_00460812
    Alan,         // 9: FUN_0042ae40, FUN_0042afcd
    Hybride,      // 10, 15: FUN_0043f710, FUN_0043f8cf
    Obed,         // 12: FUN_00455ee0, FUN_00456014
    Triceraptor,  // 13: FUN_00467290, FUN_004673ce
    Photosaure,   // 0: FUN_0045ccd0, FUN_0045ce8f
};

MonsterClass classOf(int kind)
{
    switch (kind) {
    case 0: return MonsterClass::Photosaure;
    case 1: return MonsterClass::HowardLaser;
    case 2: return MonsterClass::Arracheur;
    case 3: return MonsterClass::Arachnocide;
    case 4: return MonsterClass::Ophtalmicide;
    case 5: return MonsterClass::Phocomele;
    case 6:
    case 11:
    case 14: return MonsterClass::Dog;
    case 7: return MonsterClass::Howard;
    case 8: return MonsterClass::Ratlux;
    case 9: return MonsterClass::Alan;
    case 10:
    case 15: return MonsterClass::Hybride;
    case 12: return MonsterClass::Obed;
    case 13: return MonsterClass::Triceraptor;
    default: return MonsterClass::None;
    }
}

// The nearest point of the map of ways to a place (FUN_0044cccc), -1 none
int nearestWay(const std::vector<LevelWay>& ways, const float* place)
{
    int best = -1;
    float bestDistance = std::numeric_limits<float>::max();
    for (size_t k = 0; k < ways.size(); k++) {
        const float dx = ways[k].place[0] - place[0], dy = ways[k].place[1] - place[1], dz = ways[k].place[2] - place[2];
        const float distance = dx * dx + dy * dy + dz * dz;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = int(k);
        }
    }
    return best;
}

// The shortest way from one point of the map to another (FUN_004a2b5e: at
// most 50 points), as their numbers; empty if there is none
std::vector<int> wayBetween(const std::vector<LevelWay>& ways, int from, int to)
{
    std::vector<float> cost(ways.size(), std::numeric_limits<float>::max());
    std::vector<int> before(ways.size(), -1);
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    cost[size_t(from)] = 0;
    open.push({ 0.0f, from });
    while (!open.empty()) {
        const auto [c, k] = open.top();
        open.pop();
        if (k == to)
            break;
        if (c > cost[size_t(k)])
            continue;
        for (int n : ways[size_t(k)].next) {
            const float* a = ways[size_t(k)].place;
            const float* b = ways[size_t(n)].place;
            const float step = std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
            if (c + step < cost[size_t(n)]) {
                cost[size_t(n)] = c + step;
                before[size_t(n)] = k;
                open.push({ c + step, n });
            }
        }
    }
    std::vector<int> out;
    if (cost[size_t(to)] == std::numeric_limits<float>::max())
        return out;
    for (int k = to; k >= 0 && out.size() < 50; k = before[size_t(k)])
        out.insert(out.begin(), k);
    return out;
}

// What the brains ask, and what they do (the game's functions named after them)
struct Brain {
    LevelActor& a;
    const SkeletonModel& model;
    const MonsterSurroundings& s;
    CharacterMover& body;
    float d;           // how far the hero is, in 3D (FUN_0042f1f4 with 1)
    float sight;       // +0x258
    float turning;     // +0x54: of 4096 a frame of 30 a second
    int identifier = 1;
    float turnBy = 0;
    int placeAt = 0;   // cm from the hero to be set face to face (its method +0x2C)

    // setModelAnimation: asks for the animation and says whether it ended
    // (or looped) the frame before
    bool anim(int id)
    {
        identifier = id;
        return a.lastIdentifier == id && a.animationOver;
    }
    bool fresh() const { return a.behaviourFresh; }
    void settle() { a.behaviourFresh = false; }
    void unsettle() { a.behaviourFresh = true; }
    // FUN_00452586: the behaviour from now, as just started
    void behave(int b)
    {
        a.behaviour = b;
        a.behaviourFresh = true;
    }
    // FUN_00452277: nearer than its sight
    bool sees() const { return d < sight; }
    // FUN_0045244e: the hero within about 20 degrees of where it looks
    bool ahead() const
    {
        const float dx = s.hero[0] - body.x, dy = s.hero[1] - body.y;
        const float l = std::sqrt(dx * dx + dy * dy);
        if (l < 0.01f)
            return true;
        return (-std::sin(body.heading) * dx + std::cos(body.heading) * dy) / l * 4096.0f > float(0xEFF);
    }
    // FUN_004522d6: the hero looks at it and it looks at the hero (almost
    // straight: 0xDAC and 0xFBF of 4096)
    bool faceToFace() const
    {
        const float dx = body.x - s.hero[0], dy = body.y - s.hero[1];
        const float l = std::sqrt(dx * dx + dy * dy);
        if (l < 0.01f)
            return false;
        const float heroLooks = (-std::sin(s.heroHeading) * dx + std::cos(s.heroHeading) * dy) / l;
        const float itLooks = (-std::sin(body.heading) * dx + std::cos(body.heading) * dy) / l;
        return heroLooks * 4096.0f > float(0xDAC) && itLooks * 4096.0f < -float(0xFBF);
    }
    bool othersAttack() const { return s.otherAttacks; }
    bool heroFree() const { return s.heroFree; }
    // +0x24C: it has not moved for a while (FUN_00451e79)
    bool stuck() const { return a.stuck; }
    // Can it attack now: no other attacks and the hero is free
    bool mayAttack() const { return !othersAttack() && heroFree(); }
    // FUN_0042f4db: turns to face a point, as fast as its turning
    void turnTo(const float* point)
    {
        const float dx = point[0] - body.x, dy = point[1] - body.y;
        if (dx == 0 && dy == 0)
            return;
        const float left = std::remainder(std::atan2(-dx, dy) - body.heading, 2 * kPi);
        const float perFrame = std::fmin(turning / 4096.0f, 1.0f);
        turnBy = left * (1.0f - std::pow(1.0f - perFrame, s.milliseconds * kFramesPerMillisecond));
    }
    void turnToHero() { turnTo(s.hero); }
    // FUN_00403249: the way straight to a point is free of walls (its body
    // moved there against the scenery only: the actors' body is 20 cm round
    // at 100 over its feet, FUN_00450d8d)
    bool lineFree(const float* point) const
    {
        const float here[3] = { body.x, body.y, body.z };
        return lineFreeBetween(here, point);
    }
    bool lineFreeBetween(const float* start, const float* point) const
    {
        if (!s.collision)
            return true;
        const float from[3] = { start[0], start[1], start[2] + 100.0f }, to[3] = { point[0], point[1], point[2] + 100.0f };
        float out[3];
        return !moveSphere(*s.collision, from, to, 20.0f, out);
    }
    bool lineFreeToHero() const { return lineFree(s.hero); }
    // FUN_004539ed, FUN_0045393b: the way to a point by the map of ways (from
    // its point nearest the actor to the one nearest the goal, then straight
    // to it); FUN_00453a6f: following it, true once there
    void goTo(const float* point)
    {
        a.goal[0] = point[0];
        a.goal[1] = point[1];
        a.goal[2] = point[2];
        a.goingFor = 0;
        a.wayPoints.clear();
        a.wayAt = 0;
        // As the game (FUN_0045393b): by the map of ways, from its point
        // nearest to the actor to the one nearest to the goal; the same
        // point, no way (and followWay says it is there at once)
        if (s.ways && !s.ways->empty()) {
            const float here[3] = { body.x, body.y, body.z };
            const int from = nearestWay(*s.ways, here), to = nearestWay(*s.ways, point);
            if (from >= 0 && to >= 0 && from != to)
                a.wayPoints = wayBetween(*s.ways, from, to);
        }
    }
    // FUN_004539ed: the way to a point of the map of ways by its number
    // (from its point nearest to the actor)
    void goToWayPoint(int point)
    {
        a.goingFor = 0;
        a.wayPoints.clear();
        a.wayAt = 0;
        if (!s.ways || point < 0 || size_t(point) >= s.ways->size())
            return;
        const float* place = (*s.ways)[size_t(point)].place;
        a.goal[0] = place[0];
        a.goal[1] = place[1];
        a.goal[2] = place[2];
        const float here[3] = { body.x, body.y, body.z };
        const int from = nearestWay(*s.ways, here);
        if (from >= 0 && from != point)
            a.wayPoints = wayBetween(*s.ways, from, point);
    }
    void goToRandomWay()
    {
        if (s.ways && !s.ways->empty())
            goTo((*s.ways)[size_t(std::rand()) % s.ways->size()].place);
        else
            goTo(s.hero);
    }
    // Its way as the game follows it (FUN_00453a6f): a way of fewer than two
    // points is over at once; else as followScriptsWay
    bool followWay()
    {
        a.goingFor += s.milliseconds;
        if (!s.ways || a.wayPoints.size() < 2) {
            a.wayPoints.clear();
            a.wayAt = 0;
            return true;
        }
        if (followScriptsWay()) {
            a.wayPoints.clear();
            a.wayAt = 0;
            return true;
        }
        return false;
    }
    // The scripts' way as the game follows it (FUN_00453a6f): there once
    // within arrival() of its last point; else towards its point now, from
    // the first (the one nearest to where it started), on to the next once
    // within arrival() of it and that next one is seen straight
    bool followScriptsWay()
    {
        a.goingFor += s.milliseconds;
        const std::vector<LevelWay>& ways = *s.ways;
        auto near = [&](const float* p) {
            const float dx = p[0] - body.x, dy = p[1] - body.y;
            return dx * dx + dy * dy < arrival() * arrival();
        };
        if (near(ways[size_t(a.wayPoints.back())].place))
            return true;
        // Ours: past 2 s going round its point (the next one not seen by a
        // few centimetres, as from point 11 to 0 of level 88) it goes on to
        // the next anyway, sliding along the walls
        if (a.wayAt + 1 < a.wayPoints.size() && near(ways[size_t(a.wayPoints[a.wayAt])].place)) {
            if (lineFree(ways[size_t(a.wayPoints[a.wayAt + 1])].place) || a.roundWayPoint > 2000) {
                a.wayAt++;
                a.roundWayPoint = 0;
            } else
                a.roundWayPoint += s.milliseconds;
        } else
            a.roundWayPoint = 0;
        turnTo(ways[size_t(a.wayPoints[a.wayAt])].place);
        return false;
    }
    // How near the end of its way it has got there (+0x25E: 150 cm, set by
    // the actor's maker FUN_004509c0; OBED_TRANSFORME's FUN_00455ee0 50)
    float arrival() const
    {
        return classOf(a.kind) == MonsterClass::Obed ? 50.0f : 150.0f;
    }
    // FUN_004515c7: order 5, it dies
    void die()
    {
        if (a.presence == ActorPresence::Here)
            a.presence = ActorPresence::Dying;
    }
    // Behaviour 5 of all the classes: walks with `walk` to the scripts' place,
    // then its script, it goes away and does nothing (FUN_00451853)
    void goToScriptsPlace(int walk)
    {
        anim(walk);
        if (fresh()) {
            // The way to the scripts' point by the map of ways, from the
            // point nearest to it (FUN_004539ed); with no way of two points
            // or more (no map, or that point is the goal) it is there at once
            // (FUN_00453a6f: fewer than 2)
            a.goingFor = 0;
            a.wayAt = 0;
            a.wayPoints.clear();
            const float here[3] = { body.x, body.y, body.z };
            const int from = s.ways && !s.ways->empty() ? nearestWay(*s.ways, here) : -1;
            const int to = a.goalMarker;
            if (from >= 0 && to >= 0 && size_t(to) < s.ways->size() && from != to)
                a.wayPoints = wayBetween(*s.ways, from, to);
            settle();
            a.invulnerable = true;
            if (a.wayPoints.size() >= 2)
                return;
        }
        if (a.wayPoints.size() < 2 || followScriptsWay()) {
            a.goalReached = true;  // the viewer starts its script
            a.goalMarker = -1;
            a.invulnerable = false;
            if (a.presence == ActorPresence::Here) {
                a.presence = ActorPresence::Away;
                a.shown = false;
            }
            behave(0);
        }
    }
};

// ---------------------------------------------------------------------------
// PHOTOSAURE (FUN_0045ccd0, brain FUN_0045ce8f). Its distances: 0x344 250,
// 0x346 220 (a leap), 0x348 100, 0x34A 80 (a bite; nearer it backs away);
// +0x34C (own[0]) 0 walks (2) and 1 runs (3), set once it has fled the light

// Where it flees to (FUN_0045e006): 0 back, 1 or 2 to a side if 120 cm that
// way is free (its side, the first row of its turn); 3 is back too
int photosaureFlight(Brain& b)
{
    const int r = std::rand() & 3;
    if (r != 1 && r != 2)
        return 0;
    const float sign = r == 1 ? -1.0f : 1.0f;
    const float side[3] = { b.body.x + sign * std::cos(b.body.heading) * 120.0f,
                            b.body.y + sign * std::sin(b.body.heading) * 120.0f, b.body.z };
    return b.lineFree(side) ? r : 0;
}

// Behaviours 2 and 0xC: goes for the hero, leaps, bites, flees the light
void photosaureChases(Brain& b)
{
    LevelActor& a = b.a;
    b.turnToHero();
    if (!b.lineFreeToHero()) {
        b.behave(4);
        return;
    }
    if (b.s.inLight) {
        if (a.behaviour == 2)
            a.own[0] = 1;
        b.behave(0xD + photosaureFlight(b));
        return;
    }
    if (!b.sees()) {
        b.behave(4);
        return;
    }
    // The hero hurt or held (FUN_0042f04c: its +0x4C, states 0x10 to 0x12):
    // it backs away to the way point nearest to 2 m behind it
    const bool backAway = b.s.heroHit || (b.ahead() && b.d < 80);
    if (!b.s.heroHit) {
        if (!b.ahead())
            return;
        if (b.d < 250 && b.d > 220) {
            b.behave(0x12);
            return;
        }
        if (b.d < 100 && b.d > 80) {
            b.behave(0x13);
            return;
        }
    }
    if (backAway) {
        const float behind[3] = { b.body.x + std::sin(b.body.heading) * 200.0f,
                                  b.body.y - std::cos(b.body.heading) * 200.0f, b.body.z };
        a.goalMarker = b.s.ways && !b.s.ways->empty() ? nearestWay(*b.s.ways, behind) : -1;
        b.behave(0x11);
    }
}

// After an attack or a flight it recovers: 0x15 or 0x16, at random
void photosaureRecovers(Brain& b)
{
    b.behave((std::rand() & 1) + 0x15);
}

void photosaureBrain(Brain& b)
{
    LevelActor& a = b.a;
    const int walking = a.own[0] + 2;
    switch (a.behaviour) {
    case 1:
        if (!b.fresh()) {
            if (b.anim(0x10))
                b.behave(4);
        } else {
            b.anim(1);
            if (b.sees())
                b.settle();
        }
        break;
    case 2:
        b.anim(walking);
        photosaureChases(b);
        break;
    case 0xC:
        b.anim(a.own[0] != 0 && b.d < 250 ? 10 : 3);
        photosaureChases(b);
        break;
    case 3:
        b.anim(walking);
        if (!b.fresh()) {
            if (b.sees() && b.heroFree())
                b.behave(2);
            else if (b.followWay() || b.stuck())
                b.unsettle();
        } else {
            b.settle();
            b.goToRandomWay();
        }
        break;
    case 4:
        b.anim(walking);
        if (!b.fresh()) {
            if (b.sees() && b.lineFreeToHero())
                b.behave(2);
            else if (b.stuck())
                b.unsettle();
            else if (b.followWay())
                b.behave(b.sees() && b.lineFreeToHero() ? 2 : 3);
        } else if (b.sees() && b.lineFreeToHero())
            b.behave(2);
        else {
            b.goTo(b.s.hero);
            b.settle();
        }
        break;
    case 5:
        b.goToScriptsPlace(2);
        break;
    case 7:
    case 8:
        if (!b.fresh()) {
            if (b.anim(8))
                b.behave(2);
        } else {
            b.settle();
            b.anim(8);
        }
        if (a.life < 1)
            b.die();
        break;
    case 0xD:
        if (b.anim(0x11))
            photosaureRecovers(b);
        break;
    case 0xE:
        if (b.anim(0x13))
            photosaureRecovers(b);
        break;
    case 0xF:
        if (b.anim(0x12))
            photosaureRecovers(b);
        break;
    case 0x10:
        if (b.anim(0x14))
            photosaureRecovers(b);
        break;
    case 0x11:
        // Backs away by the map of ways to its point (+0x274), then goes for
        // the hero again
        b.anim(walking);
        if (!b.fresh()) {
            if (b.followWay())
                b.behave(a.own[0] == 0 ? 2 : 0xC);
        } else {
            b.settle();
            b.goToWayPoint(a.goalMarker);
        }
        break;
    case 0x12: {
        b.turnToHero();
        const bool over = b.anim(4);
        if (b.s.inLight)
            b.behave(0xD + photosaureFlight(b));
        else if (over)
            photosaureRecovers(b);
        break;
    }
    case 0x13:
        b.turnToHero();
        if (b.anim(6))
            photosaureRecovers(b);
        break;
    case 0x15:
    case 0x16:
        b.turnToHero();
        if (b.anim(a.behaviour == 0x15 ? 0xB : 10))
            b.behave(a.own[0] == 0 ? 2 : 0xC);
        break;
    default:  // 0, 6, 10, 0x84...
        break;
    }
    // The hero dead: it wanders (the game asks it every frame)
    if (!b.s.heroFree && !b.s.heroHit && a.behaviour != 3)
        b.behave(3);
}

// ---------------------------------------------------------------------------
// TYNDALOS, ROTWEILER, ROTWEILER_ZOMBIE (FUN_00461140, FUN_0046137f). Its
// distances: 0x33C 120, 0x33E 100 (a leap), 0x340 100, 0x342 50 (a bite),
// 0x344 182, 0x346 160 (it grabs the hero face to face, set 0x348 = 67 cm
// from it)
void dogBrain(Brain& b)
{
    LevelActor& a = b.a;
    switch (a.behaviour) {
    case 1:
        b.turnToHero();
        if (!b.fresh()) {
            if (b.anim(0x33)) {
                if (b.mayAttack())
                    b.behave(2);
                else
                    b.unsettle();
            }
        } else {
            b.anim(1);
            if (b.sees())
                b.settle();
        }
        break;
    case 2:
        b.anim(0x29);
        b.turnToHero();
        if (!b.lineFreeToHero() || b.stuck() || !b.sees())
            b.behave(4);
        else if (!b.mayAttack())
            b.behave(1);
        else {
            if (b.faceToFace() && b.d < 182 && b.d > 160) {
                b.behave(0xB);
                break;
            }
            if (!b.faceToFace() && !b.ahead())
                break;
            if (b.d < 120 && b.d > 100)
                b.behave(0xE);
            else if (b.d < 100 && b.d > 50)
                b.behave(0xF);
            else if (b.d <= 50)
                b.behave(0x10);
        }
        break;
    case 3:
        b.anim(0x29);
        if (!b.fresh()) {
            if (b.sees() && b.heroFree())
                b.behave(4);
            else if (b.followWay() || b.stuck())
                b.unsettle();
        } else {
            b.goToRandomWay();
            b.settle();
        }
        break;
    case 4:
        b.anim(0x29);
        if (!b.fresh()) {
            if (b.sees() && b.lineFreeToHero() && b.mayAttack())
                b.behave(2);
            else if (b.stuck())
                b.unsettle();
            else if (b.followWay())
                b.behave(b.sees() && b.lineFreeToHero() && b.mayAttack() ? 2 : 3);
        } else if (b.sees() && b.lineFreeToHero() && !b.stuck() && b.mayAttack())
            b.behave(2);
        else {
            b.goTo(b.s.hero);
            b.settle();
        }
        break;
    case 5:
        b.goToScriptsPlace(0x29);
        break;
    case 7:
    case 8:
        if (!b.fresh()) {
            if (b.anim(0x8E))
                b.behave(a.life < 2 ? 0x12 : 0x11);
        } else {
            b.settle();
            b.anim(0x8E);
        }
        if (a.life < 1) {
            b.die();
            a.own[0] = 0;  // +0x34C: how it dies
            a.own[1] = 1;  // +0x34D
        }
        break;
    case 9:
        // Holding the hero (0x5C, until it breaks free: FUN_00452096 ends
        // the fresh mark, +0x270), then pushed away (0x5D)
        if (!b.fresh()) {
            if (b.anim(0x5D)) {
                a.invulnerable = false;
                if (a.life < 1) {
                    b.die();
                    a.own[0] = 0;
                    a.own[1] = 1;
                } else
                    b.behave(0x15);
            }
        } else
            b.anim(0x5C);
        break;
    case 0xB:
        // Grabs the hero face to face (a moment of its animation 0x5B holds
        // the hero), then set 67 cm from it (its method +0x2C)
        if (!b.fresh()) {
            if (b.anim(0x5B)) {
                b.placeAt = 67;
                b.behave(9);
            }
        } else if (!b.faceToFace() || !b.heroFree()) {
            b.anim(0x29);
            b.behave(b.mayAttack() ? 2 : 1);
        } else {
            b.anim(0x5B);
            b.settle();
            a.invulnerable = true;
        }
        break;
    case 0xC:
        b.anim(0x29);
        if (!b.fresh()) {
            if (b.followWay())
                b.behave(0x15);
        } else
            b.settle();
        break;
    case 0xD:
        b.anim(0x97);
        break;
    case 0xE:
        // A leap, then on to the point of the map of ways nearest to 2 m
        // ahead (FUN_0044cccc into +0x274)
        if (b.anim(0xB7)) {
            const float ahead[3] = { b.body.x - std::sin(b.body.heading) * 200.0f,
                                     b.body.y + std::cos(b.body.heading) * 200.0f, b.body.z };
            const int way = b.s.ways ? nearestWay(*b.s.ways, ahead) : -1;
            b.goTo(way >= 0 ? (*b.s.ways)[size_t(way)].place : ahead);
            b.behave(0xC);
        }
        break;
    case 0xF:
        b.turnToHero();
        if (b.anim(0x52))
            b.behave(b.mayAttack() ? 2 : 1);
        break;
    case 0x10:
        if (b.anim(0xB2))
            b.behave(b.mayAttack() ? 2 : 1);
        break;
    case 0x11:
        if (b.anim(0xAB))
            b.behave(b.mayAttack() ? 2 : 1);
        break;
    case 0x12:
        if (b.anim(5))
            b.behave(0x13);
        break;
    case 0x13:
        // Flees to a place of the map and dies there
        b.anim(0xAC);
        if (!b.fresh()) {
            if (b.followWay()) {
                b.die();
                a.own[0] = 1;
                a.own[1] = 1;
            }
        } else {
            b.goToRandomWay();
            b.settle();
        }
        break;
    case 0x15:
        if (b.anim(0xB5))
            b.behave(2);
        break;
    case 0x80:
        if (!b.fresh()) {
            if (b.anim(0x3E))
                b.behave(2);
        } else if (b.anim(0x3D))
            b.settle();
        break;
    case 0x81:
        if (b.anim(0xB0))
            b.behave(2);
        break;
    case 0x82:
        b.anim(1);
        break;
    case 0x83:
        if (b.anim(0xB1))
            b.behave(2);
        break;
    default:  // 0, 6, 10, 0x14, 0x84: nothing
        b.anim(1);
        break;
    }
}

// The ending of most attacks: on with 2 if it may attack, else back to 1
void attackAgain(Brain& b)
{
    b.behave(b.mayAttack() ? 2 : 1);
}

// The usual ways of the classes: behaviour 3 wanders from place to place of
// the map until it sees the hero (then 4); 4 goes to the hero by the map
// until it can see it straight (then 2; at the end of the way, 3)
void wander(Brain& b, int walk)
{
    b.anim(walk);
    if (!b.fresh()) {
        if (b.sees() && b.heroFree())
            b.behave(4);
        else if (b.followWay() || b.stuck())
            b.unsettle();
    } else {
        b.goToRandomWay();
        b.settle();
    }
}

void hunt(Brain& b, int walk, bool waitsItsTurn)
{
    const bool attack = b.sees() && b.lineFreeToHero() && (!waitsItsTurn || b.mayAttack());
    b.anim(walk);
    if (!b.fresh()) {
        if (attack)
            b.behave(2);
        else if (b.stuck())
            b.unsettle();
        else if (b.followWay())
            b.behave(b.sees() && b.lineFreeToHero() && (!waitsItsTurn || b.mayAttack()) ? 2 : 3);
    } else if (attack)
        b.behave(2);
    else {
        b.goTo(b.s.hero);
        b.settle();
    }
}

// ---------------------------------------------------------------------------
// OPHTALMICIDE (FUN_00457ae0, FUN_00457ce5): sees 50 m; leaps from 390 to
// 410 cm (0x10), bites from 100 to 120 (0x13), barks nearer than 65 (0x12),
// grabs the hero face to face from 100 to 150 (0xB, then set 125 cm from it, +0x2C)
void ophtalmicideBrain(Brain& b)
{
    LevelActor& a = b.a;
    switch (a.behaviour) {
    case 1:
        b.turnToHero();
        if ((b.anim(0x33) || !b.othersAttack()) && b.heroFree())
            b.behave(2);
        break;
    case 2:
        b.anim(0x29);
        b.turnToHero();
        if (!b.lineFreeToHero() || b.stuck() || !b.sees())
            b.behave(4);
        else if (!b.mayAttack())
            b.behave(1);
        else {
            if (b.faceToFace() && b.d < 150 && b.d > 100) {
                b.behave(0xB);
                break;
            }
            if (!b.faceToFace() && !b.ahead())
                break;
            if (b.d < 410 && b.d > 390)
                b.behave(0x10);
            else if (b.d < 120 && b.d > 100)
                b.behave(0x13);
            else if (b.d < 65)
                b.behave(0x12);
        }
        break;
    case 3:
        wander(b, 0x29);
        break;
    case 4:
        // Within 2 m and seen straight it attacks; further it goes by the way
        b.anim(0x29);
        if (!b.fresh()) {
            const bool attack = b.d <= 200 && b.sees() && b.lineFreeToHero() && b.mayAttack();
            if (attack)
                b.behave(2);
            else if (b.d <= 200)
                b.behave(1);
            else if (b.stuck())
                b.unsettle();
            else if (b.followWay()) {
                b.turnToHero();
                if (b.d <= 200 && b.sees() && b.lineFreeToHero() && b.mayAttack())
                    b.behave(2);
                else
                    b.unsettle();
            }
        } else if (b.d <= 200 && b.sees() && b.lineFreeToHero() && b.mayAttack())
            b.behave(2);
        else {
            b.goTo(b.s.hero);
            b.settle();
        }
        break;
    case 5:
        b.goToScriptsPlace(0x29);
        break;
    case 7:
    case 8:
        if (!b.fresh()) {
            if (b.anim(a.behaviour == 7 ? 0x8E : 0x8F))
                attackAgain(b);
        } else {
            b.settle();
            b.anim(a.behaviour == 7 ? 0x8E : 0x8F);
        }
        if (a.life < 1)
            b.die();
        break;
    case 9:
        if (!b.fresh()) {
            if (b.anim(0x5D)) {
                a.invulnerable = false;
                if (a.life < 1)
                    b.die();
                else
                    b.behave(2);
            }
        } else
            b.anim(0x5C);
        break;
    case 0xB:
        if (!b.fresh()) {
            if (b.anim(0x5A)) {
                if (b.faceToFace() && b.heroFree() && b.d < 150) {
                    a.invulnerable = true;
                    b.behave(0xD);
                } else {
                    b.anim(0x29);
                    attackAgain(b);
                }
            }
        } else if (!b.faceToFace() || !b.heroFree()) {
            b.anim(0x29);
            attackAgain(b);
        } else {
            b.anim(0x5A);
            b.settle();
        }
        break;
    case 0xC:
        if (!b.fresh()) {
            if (b.anim(5)) {
                a.invulnerable = false;
                attackAgain(b);
            }
        } else {
            a.invulnerable = true;
            b.settle();
            b.anim(5);
        }
        break;
    case 0xD:
        if (!b.fresh()) {
            if (b.anim(0x5B))
                b.behave(9);
        } else {
            b.placeAt = 125;
            b.anim(0x5B);
            b.settle();
        }
        break;
    case 0xE:
        b.anim(0x29);
        if (!b.fresh()) {
            if (b.followWay())
                b.behave(2);
        } else
            b.settle();
        break;
    case 0xF:
    case 0x80:
        if (a.behaviour == 0x80)
            a.invulnerable = true;
        b.anim(0x97);
        break;
    case 0x10:
        // The leap: 0xAC, and on with 0xAD if the hero is still ahead within 180
        if (b.fresh()) {
            if (b.anim(0xAC)) {
                if (b.ahead() && b.d < 180)
                    b.settle();
                else
                    b.behave(0x11);
            }
        } else if (b.anim(0xAD))
            attackAgain(b);
        break;
    case 0x11:
        b.turnToHero();
        if (b.anim(0xAE))
            attackAgain(b);
        break;
    case 0x12:
        if (!b.fresh()) {
            b.turnToHero();
            if (b.anim(0x33))
                b.behave(1);
        } else if (b.anim(0x52)) {
            if (std::rand() == 0)
                b.behave(1);
            else
                b.settle();
        }
        break;
    case 0x13:
        if (b.anim(0xAB))
            attackAgain(b);
        break;
    case 0x81:
        if (b.anim(0xAA))
            attackAgain(b);
        break;
    case 0x82:
        if (!b.fresh()) {
            if (b.anim(0xAE))
                attackAgain(b);
        } else if (b.anim(0xAC))
            b.settle();
        break;
    default:
        b.anim(1);
        break;
    }
}

// ---------------------------------------------------------------------------
// ARACHNOCIDE (FUN_0042d0c0, FUN_0042d25e): it hangs from the ceiling
// (+0x24D 0) until the hero comes within 40 cm under it, then drops
// (0xD: falling faster and faster, 500 cm/s more each second); falling on
// the hero within 30 cm it grabs it (0x10: then set 170 cm from it, +0x2C), else it
// lands (0x11). On the floor it walks (4) and strikes within 60 cm (0xB:
// 0xF, then 2 if it missed, 0xC if it hit). Shot on the ceiling it falls (0xE)
bool arachnocideFalls(Brain& b)
{
    LevelActor& a = b.a;
    b.body.z -= a.fall * b.s.milliseconds * kFramesPerMillisecond;
    a.fall += b.s.milliseconds * 500.0f / 1000.0f;
    if (b.body.z <= a.floorZ + 40.0f) {
        b.body.z = a.floorZ;
        a.offFloor = false;
        a.own[0] = 1;  // +0x24D: on the floor
        return true;
    }
    return false;
}

void startFalling(Brain& b)
{
    LevelActor& a = b.a;
    a.fall = 0;
    a.floorZ = b.body.z;
    if (b.s.collision) {
        float z;
        const float from[3] = { b.body.x, b.body.y, b.body.z };
        if (floorBelow(*b.s.collision, from, z))
            a.floorZ = z;
    }
    b.settle();
}

void arachnocideBrain(Brain& b)
{
    LevelActor& a = b.a;
    if (!a.started) {
        a.started = true;
        a.own[0] = 0;  // on the ceiling
        a.offFloor = true;
    }
    const float dx = b.s.hero[0] - b.body.x, dy = b.s.hero[1] - b.body.y;
    const float flat = std::sqrt(dx * dx + dy * dy);
    switch (a.behaviour) {
    case 1:
        if (!b.fresh()) {
            b.anim(1);
            if (b.heroFree() && flat <= 40)
                b.behave(0xD);
        } else {
            a.own[0] = 0;
            a.offFloor = true;
            b.settle();
        }
        break;
    case 2:
        b.anim(4);
        b.turnToHero();
        if (!b.lineFreeToHero() || !b.sees())
            b.behave(4);
        else if (b.ahead() && b.d < 60)
            b.behave(0xB);
        break;
    case 3:
        wander(b, 4);
        break;
    case 4:
        hunt(b, 4, false);
        break;
    case 5:
        b.goToScriptsPlace(4);
        break;
    case 7:
    case 8:
        if (!b.fresh()) {
            if (b.anim(0xC)) {
                if (a.life < 1) {
                    a.own[1] = 0;
                    b.die();
                } else
                    b.behave(2);
            }
        } else {
            if (a.life < 1)
                a.invulnerable = true;
            b.settle();
            b.anim(0xC);
        }
        break;
    case 9:
        if (!b.fresh()) {
            if (b.anim(8)) {
                a.invulnerable = false;
                if (a.life < 1) {
                    a.own[1] = 0;
                    b.die();
                } else
                    b.behave(2);
            }
        } else
            b.anim(7);  // holding the hero until it breaks free
        break;
    case 0xB:
        if (b.anim(0xF))
            b.behave(a.blowLanded ? 0xC : 2);  // +0x250: its blow reached the hero
        break;
    case 0xC:
        if (b.anim(2))
            b.behave(2);
        break;
    case 0xD:
    case 0x81:
        b.anim(3);
        if (b.fresh()) {
            startFalling(b);
            break;
        }
        if (a.behaviour == 0xD && flat <= 30 && b.body.z - b.s.hero[2] <= 200) {
            b.behave(0x10);
            break;
        }
        if (arachnocideFalls(b))
            b.behave(0x11);
        break;
    case 0xE:
        b.anim(3);
        if (b.fresh()) {
            startFalling(b);
            break;
        }
        if (arachnocideFalls(b)) {
            if (a.life < 1) {
                a.own[1] = 1;
                b.die();
            } else
                b.behave(1);
        }
        break;
    case 0x10:
        if (!b.fresh()) {
            if (b.anim(6))
                b.behave(9);
        } else {
            b.anim(6);
            b.settle();
            a.invulnerable = true;
            b.placeAt = 170;
            b.body.z = a.floorZ;
            a.offFloor = false;
            a.own[0] = 1;
        }
        break;
    case 0x11:
        if (b.anim(5))
            b.behave(2);
        break;
    case 0x12:
        b.anim(4);
        if (!b.fresh()) {
            if (b.followWay())
                b.behave(2);
        } else
            b.settle();
        break;
    case 0x80:
        if (b.fresh()) {
            a.own[0] = 0;
            a.offFloor = true;
            b.settle();
        }
        b.anim(1);
        break;
    default:
        b.anim(a.own[0] ? 1 : 1);
        break;
    }
}

// ---------------------------------------------------------------------------
// RATLUX (FUN_00460670, FUN_00460812): runs at the hero (6); ahead from 45 to
// 65 cm it bites (0xB: 3) and runs off to a place of the map (0xC), nearer
// it runs off at once
void ratluxBrain(Brain& b)
{
    LevelActor& a = b.a;
    switch (a.behaviour) {
    case 1:
        b.anim(1);
        if (b.sees())
            b.behave(2);
        break;
    case 2:
        b.anim(6);
        b.turnToHero();
        if (!b.lineFreeToHero() || !b.sees())
            b.behave(4);
        else if (b.ahead()) {
            if (b.d < 65 && b.d > 45)
                b.behave(0xB);
            else if (b.d < 45)
                b.behave(0xC);
        }
        break;
    case 3:
        wander(b, 2);
        break;
    case 4:
        hunt(b, 6, false);
        break;
    case 5:
        b.goToScriptsPlace(6);
        break;
    case 7:
    case 8:
        if (!b.fresh()) {
            if (b.anim(4)) {
                if (a.life < 1)
                    b.die();
                else
                    b.behave(2);
            }
        } else {
            b.settle();
            b.anim(4);
        }
        break;
    case 0xB:
        if (b.anim(3)) {
            a.invulnerable = false;
            b.behave(0xC);
        }
        break;
    case 0xC:
        b.anim(6);
        if (!b.fresh()) {
            if (b.followWay())
                b.behave(2);
        } else {
            b.goToRandomWay();
            b.settle();
        }
        break;
    default:
        b.anim(1);
        break;
    }
}

// ---------------------------------------------------------------------------
// ARRACHEUR (FUN_0042c010, FUN_0042c206): sees 30 m; ahead it strikes from
// 205 to 225 cm (0xB: 7), from 156 to 176 (0xD: 6), nearer than 129 (0xC:
// 8); face to face from 148 to 168 it grabs the hero (0xE: 9, set at +0x2C
// 180, then it holds it, 10, and lets go, 11)
void arracheurBrain(Brain& b)
{
    LevelActor& a = b.a;
    switch (a.behaviour) {
    case 1:
        if (b.anim(1) && b.sees())
            b.behave(2);
        break;
    case 2: {
        b.anim(2);
        b.turnToHero();
        if (!b.lineFreeToHero() || b.stuck()) {
            b.behave(4);
            break;
        }
        const bool face = b.faceToFace();
        if (!face && !b.ahead())
            break;
        if (!face && b.d < 225 && b.d > 205)
            b.behave(0xB);
        else if (face && b.d < 168 && b.d > 148)
            b.behave(0xE);
        else if (b.d < 176 && b.d > 156)
            b.behave(0xD);
        else if (b.d < 129)
            b.behave(0xC);
        break;
    }
    case 3:
        // Wanders while the hero is dead; else goes for it (FUN_0042f09a)
        b.anim(2);
        if (!b.fresh()) {
            if (b.heroFree())
                b.behave(4);
            else if (b.followWay() || b.stuck())
                b.unsettle();
        } else {
            b.goToRandomWay();
            b.settle();
        }
        break;
    case 4:
        // By the map until the way straight to the hero is free (it does not
        // need to see it)
        b.anim(2);
        if (!b.fresh()) {
            if (b.lineFreeToHero())
                b.behave(2);
            else if (b.stuck())
                b.unsettle();
            else if (b.followWay()) {
                if (b.lineFreeToHero())
                    b.behave(2);
                else
                    b.unsettle();
            }
        } else if (b.lineFreeToHero())
            b.behave(2);
        else {
            b.goTo(b.s.hero);
            b.settle();
        }
        break;
    case 5:
        b.goToScriptsPlace(2);
        break;
    case 7:
    case 8:
        if (!b.fresh()) {
            if (b.anim(a.behaviour == 7 ? 3 : 4))
                b.behave(2);
        } else {
            b.settle();
            b.anim(a.behaviour == 7 ? 3 : 4);
        }
        if (a.life < 1)
            b.die();
        break;
    case 9:
        if (!b.fresh()) {
            if (b.anim(0xB)) {
                a.invulnerable = false;
                if (a.life < 1)
                    b.die();
                else
                    b.behave(2);
            }
        } else
            b.anim(10);  // holding the hero until it breaks free
        break;
    case 0xB:
    case 0x80:
        b.turnToHero();
        if (b.anim(7))
            b.behave(2);
        break;
    case 0xC:
        b.turnToHero();
        if (b.anim(8))
            b.behave(2);
        break;
    case 0xD:
        b.turnToHero();
        if (b.anim(6))
            b.behave(2);
        break;
    case 0xE:
        if (!b.fresh()) {
            if (b.anim(9))
                b.behave(9);
        } else if (!b.heroFree()) {
            b.anim(2);
            b.behave(2);
        } else {
            b.settle();
            a.invulnerable = true;
            b.placeAt = 180;
            b.anim(9);
        }
        break;
    case 0xF:
        b.anim(2);
        if (!b.fresh()) {
            if (b.followWay())
                b.behave(2);
        } else
            b.settle();
        break;
    default:
        b.anim(1);
        break;
    }
}

// An animation played to its end, then on to another behaviour
void playThen(Brain& b, int id, int then)
{
    if (b.anim(id))
        b.behave(then);
}

// Hurt (7, 8) with one animation: then dead or on with `then`
void hurtThen(Brain& b, int id, int then)
{
    if (!b.fresh()) {
        if (b.anim(id)) {
            if (b.a.life < 1)
                b.die();
            else
                b.behave(then);
        }
    } else {
        b.settle();
        b.anim(id);
    }
}

// ---------------------------------------------------------------------------
// HYBRIDE and HYBRIDE_2 (FUN_0043f710, FUN_0043f8cf): walks with 2 or 27
// (+0x34C, own[4]: 0 or 25, chosen once and again as it is hurt). With the
// hero to a side ahead (60 to 90 degrees) it turns on the spot (0x1C left,
// 0x1D right: 0x1E). Nearer than 100 cm (+0x33C) with the hero ahead and in
// line with it: face to face it grabs the hero from the front (0xB: 6, set
// 13 cm from it, +0x340: 4, it holds it, 7, and lets go, 8), the hero turned
// away from behind (0xF: 0xE, set 55 cm, +0x342: 9, holds, 0xF, lets go,
// 0x10); not in line, nearer than 70 (+0x344) it strikes (0x1E: 10). With the
// hero hurt or held by another that lets it go, nearer than 120 it steps
// aside (0x13: 0x1C or 0x1D). Hurt from the front or the back (0x14, 0x15:
// 0x11/0x12, 0x13/0x14), hurt twice running it reels (0x16..0x19: 0xB, 0x19,
// 0xC, 0x1A). The scripts' 0x80 (0x17, held), 0x81 (0x18) and 0x82 (0xD,
// then hidden)

// The hero against where it looks (FUN_0043f8cf): `along` the cosine of the
// angle to the hero (both on the floor), `left` above 0 with the hero to its left
bool hybrideSees(const Brain& b, float& along, float& left)
{
    const float dx = b.s.hero[0] - b.body.x, dy = b.s.hero[1] - b.body.y, dz = b.s.hero[2] - b.body.z;
    const float l = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (l < 0.01f)
        return false;
    const float fx = -std::sin(b.body.heading), fy = std::cos(b.body.heading);
    along = (fx * dx + fy * dy) / l;
    left = fx * dy - fy * dx;
    return true;
}

// Its heading against the hero's (both forward vectors: above 0 the same way)
float hybrideWithHero(const Brain& b)
{
    return std::cos(b.body.heading - b.s.heroHeading);
}

void hybrideBrain(Brain& b)
{
    LevelActor& a = b.a;
    if (!a.started) {
        a.started = true;
        a.own[4] = (std::rand() & 1) ? 25 : 0;  // +0x34C
    }
    const int walk = 2 + a.own[4];
    float along = 0, left = 0;
    switch (a.behaviour) {
    case 1:
        b.anim(1);
        if (b.sees())
            b.behave(2);
        break;
    case 2:
        b.turnToHero();
        b.anim(walk);
        if (hybrideSees(b, along, left) && along > 0 && along < 0.5f) {
            b.behave(left > 0 ? 0x1C : 0x1D);
            break;
        }
        if (!b.lineFreeToHero())
            b.behave(4);
        else if (!b.s.heroHit && b.heroFree()) {
            if (b.ahead() && b.d < 100) {
                const float with = hybrideWithHero(b);
                if (with * 4096.0f > 3000.0f || with * 4096.0f < -3000.0f)
                    b.behave(with > 0 ? 0xF : 0xB);
                else if (b.d < 70)
                    b.behave(0x1E);
            }
        } else if (b.d < 120 && a.othersLetGo)
            b.behave(0x13);
        break;
    case 3:
        wander(b, walk);
        break;
    case 4:
        if (b.d < 120 && a.othersLetGo) {
            b.anim(walk);
            b.behave(0x13);
        } else
            hunt(b, walk, false);
        break;
    case 5:
        b.goToScriptsPlace(walk);
        break;
    case 0xB:
    case 0xF: {
        // Grabbing the hero from the front (6) or from behind (0xE)
        const bool front = a.behaviour == 0xB;
        b.turnToHero();
        if (!b.fresh()) {
            if (b.anim(front ? 6 : 0xE)) {
                a.invulnerable = true;
                b.behave(front ? 0xC : 0x10);
            }
        } else if (!b.heroFree()) {
            b.anim(walk);
            b.behave(2);
        } else {
            b.anim(front ? 6 : 0xE);
            b.settle();
        }
        break;
    }
    case 0xC:
    case 0x10: {
        // Set face to face with it (its method +0x2C: 13 or 55 cm)
        const bool front = a.behaviour == 0xC;
        if (!b.fresh()) {
            if (b.anim(front ? 4 : 9))
                b.behave(front ? 0xD : 0x11);
        } else {
            b.placeAt = front ? 13 : 55;
            b.anim(front ? 4 : 9);
            b.settle();
        }
        break;
    }
    case 0xD:
    case 0x11:
        // Holding the hero (7, 0xF) until it breaks free, then letting it
        // go (8, 0x10)
        if (!b.fresh()) {
            b.anim(a.behaviour == 0xD ? 8 : 0x10);
            b.behave(a.behaviour == 0xD ? 0xE : 0x12);
        } else
            b.anim(a.behaviour == 0xD ? 7 : 0xF);
        break;
    case 0xE:
    case 0x12:
        if (b.anim(a.behaviour == 0xE ? 8 : 0x10)) {
            a.invulnerable = false;
            if (a.life < 1)
                b.die();
            else
                b.behave(2);
        }
        break;
    case 0x13:
        // Steps aside: to its left with the hero ahead (0x1C), else right (0x1D)
        if (b.fresh()) {
            a.own[5] = hybrideSees(b, along, left) && along > 0 ? 0x1C : 0x1D;  // +0x348
            b.settle();
            b.turnToHero();
            b.anim(a.own[5]);
        } else if (b.anim(a.own[5]))
            b.behave(4);
        break;
    case 0x14:
    case 0x15: {
        // Hurt from the front (0x11, 0x12) or the back (0x13, 0x14): one of
        // the two at random, and with the second it walks with 27 from now
        const int first = a.behaviour == 0x14 ? 0x11 : 0x13;
        if (!b.fresh()) {
            if (b.anim(a.own[5] + first))
                b.behave(2);
        } else {
            b.settle();
            a.own[5] = std::rand() & 1;
            if (a.own[5] != 0)
                a.own[4] = 25;
            b.anim(a.own[5] + first);
        }
        break;
    }
    case 0x16:
        hurtThen(b, 0xB, 2);
        break;
    case 0x17:
        hurtThen(b, 0x19, 2);
        break;
    case 0x18:
        hurtThen(b, 0xC, 2);
        break;
    case 0x19:
        hurtThen(b, 0x1A, 2);
        break;
    case 0x1C:
    case 0x1D: {
        // Turning on the spot (0x21 of 4096 a frame) while the hero is to a
        // side ahead; to the other way if the hero went over to that side
        b.anim(0x1E);
        const float most = 0x21 * 2 * kPi / 4096.0f * b.s.milliseconds * kFramesPerMillisecond;
        b.turnBy = a.behaviour == 0x1C ? most : -most;
        if (hybrideSees(b, along, left) && along > 0 && along < 0.5f) {
            if (a.behaviour == 0x1C && left < 0)
                b.behave(0x1D);
            else if (a.behaviour == 0x1D && left > 0)
                b.behave(0x1C);
        } else
            b.behave(2);
        break;
    }
    case 0x1E:
        playThen(b, 10, 2);
        break;
    case 0x80:
    case 0x81:
    case 0x82:
        // The scripts': 0x80 held in 0x17; 0x81 0x18 and on walking; 0x82
        // 0xD and hidden (its method +0x30)
        if (b.fresh()) {
            b.settle();
            a.invulnerable = true;
        }
        if (a.behaviour == 0x80)
            b.anim(0x17);
        else if (b.anim(a.behaviour == 0x81 ? 0x18 : 0xD)) {
            a.invulnerable = false;
            if (a.behaviour == 0x81)
                b.behave(2);
            else {
                a.shown = false;
                b.behave(0);
            }
        }
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// HOWARD_TRANFORME (FUN_0043ad20, FUN_0043ae5d): sees 30 m; walks (2) near
// the hero, runs (3) from 280 cm (+0x342) on; from 280 to 300 cm (+0x340)
// ahead it strikes from afar (0xC: 0xD), nearer than 140 (+0x33C) it strikes
// (0xB: 9); a blow that reached the hero (+0x250) goes on with a second one
// (0xD: 0xC); hurt twice running it reels (0xE: 10)

// After a blow, a hurt or a reel (the same in both brains): the next blow,
// or on walking; HOWARD_TRANFORME walks on if it does not see the hero
void howardChooses(Brain& b, bool mustSee)
{
    if (mustSee && !b.sees())
        b.behave(2);
    else if (b.d < 300 && b.d > 280 && b.ahead())
        b.behave(0xC);
    else
        b.behave(b.d < 140 ? 0xB : 2);
}

// The blows and the hurts both HOWARDs share (0xB to 0xE, 7, 8)
bool howardFights(Brain& b, bool mustSee)
{
    LevelActor& a = b.a;
    switch (a.behaviour) {
    case 7:
    case 8:
        if (b.fresh()) {
            b.settle();
            b.anim(5);
        } else if (b.anim(5)) {
            if (a.life < 1)
                b.die();
            else
                howardChooses(b, mustSee);
        }
        return true;
    case 0xB:
        b.turnToHero();
        b.anim(9);
        if (b.fresh()) {
            b.settle();
            a.invulnerable = true;
        } else if (b.anim(9)) {
            a.invulnerable = false;
            if (a.blowLanded)
                b.behave(0xD);
            else
                howardChooses(b, mustSee);
        }
        return true;
    case 0xC:
        if (b.anim(0xD))
            b.behave(a.blowLanded ? 0xD : 2);
        return true;
    case 0xD:
        if (b.anim(0xC))
            howardChooses(b, mustSee);
        return true;
    case 0xE:
        a.invulnerable = true;
        if (b.anim(10)) {
            a.invulnerable = false;
            howardChooses(b, mustSee);
        }
        return true;
    case 0x80:
    case 0x81: {
        // Set by the scripts: an animation, then on walking
        const int id = a.behaviour == 0x80 ? 0xF : 0x15;
        if (b.fresh()) {
            b.settle();
            a.invulnerable = true;
            b.anim(id);
        } else if (b.anim(id)) {
            a.invulnerable = false;
            b.behave(2);
        }
        return true;
    }
    default:
        return false;
    }
}

void howardBrain(Brain& b)
{
    LevelActor& a = b.a;
    if (howardFights(b, true))
        return;
    switch (a.behaviour) {
    case 1:
        if (b.anim(1) && b.sees())
            b.behave(2);
        break;
    case 2:
        b.turnToHero();
        if (b.d < 300 && b.d > 280 && b.ahead()) {
            b.anim(3);
            b.behave(0xC);
            break;
        }
        b.anim(b.d < 280 ? 2 : 3);
        if (!b.lineFreeToHero() || !b.sees())
            b.behave(4);
        else if (b.s.heroHit)
            b.behave(1);
        else if (b.ahead() && b.d < 140)
            b.behave(0xB);
        break;
    case 3:
        wander(b, 2);
        break;
    case 4:
        hunt(b, 3, false);
        break;
    case 5:
        b.goToScriptsPlace(3);
        break;
    default:
        b.anim(1);
        break;
    }
}

// ---------------------------------------------------------------------------
// HOWARD_TRANFORME_LASER (FUN_0043d7b0, FUN_0043d950): walks with 0x14, fights
// as HOWARD_TRANFORME (without looking whether it sees the hero), but bullets
// do not hurt it. With the hero between it and its point (0, 100, 37 of the
// world, FUN_0043d903: the line to the point and the one to the hero less
// than about 31 degrees apart, 0xDAC of 4096) and the scripts' +0x2B0 not
// set (function 184) it goes to that point (0xF); once within 230 cm it
// stays there, its walls off (+0x68), and turns to it; then it ends there,
// within 30 cm with +0x2B0 set, as the scripts take it (0x11: 6, and the
// level's numbered script 30003), else it comes back (0x10: 0x11). After
// its 0x11 it rises (0x12: 0x13) and starts the script 30004; the third
// time it dies
constexpr float kLaserPoint[3] = { 0, 100, 37 };

// The hero between it and its point (FUN_0043d950: both lines normalised)
bool heroBeforeLaserPoint(const Brain& b)
{
    const float toPoint[3] = { kLaserPoint[0] - b.body.x, kLaserPoint[1] - b.body.y, kLaserPoint[2] - b.body.z };
    const float toHero[3] = { b.s.hero[0] - b.body.x, b.s.hero[1] - b.body.y, b.s.hero[2] - b.body.z };
    const float lp = std::sqrt(toPoint[0] * toPoint[0] + toPoint[1] * toPoint[1] + toPoint[2] * toPoint[2]);
    const float lh = std::sqrt(toHero[0] * toHero[0] + toHero[1] * toHero[1] + toHero[2] * toHero[2]);
    if (lp < 0.01f || lh < 0.01f)
        return false;
    const float dot = (toPoint[0] * toHero[0] + toPoint[1] * toHero[1] + toPoint[2] * toHero[2]) / (lp * lh);
    return dot * 4096.0f > float(0xDAC);
}

void howardLaserBrain(Brain& b)
{
    LevelActor& a = b.a;
    const bool toPoint = heroBeforeLaserPoint(b) && !a.flag2B0;
    if (howardFights(b, false))
        return;
    switch (a.behaviour) {
    case 1:
        playThen(b, 1, 2);
        break;
    case 2:
        b.turnToHero();
        if (toPoint) {
            b.behave(0xF);
            break;
        }
        b.anim(0x14);
        if (b.d < 300 && b.d > 280 && b.ahead()) {
            b.behave(0xC);
            break;
        }
        if (!b.lineFreeToHero())
            b.behave(4);
        else if (b.s.heroHit)
            b.behave(1);
        else if (b.ahead() && b.d < 140)
            b.behave(0xB);
        break;
    case 3:
        // From one point of the map of ways to another at random
        b.anim(0x14);
        if (b.fresh()) {
            b.goToRandomWay();
            b.settle();
        } else if (b.followWay() || b.stuck())
            b.unsettle();
        break;
    case 4:
        b.anim(0x14);
        if (toPoint)
            b.behave(0xF);
        else if (b.fresh()) {
            b.goTo(b.s.hero);
            b.settle();
        } else if (b.stuck())
            b.unsettle();
        else if (b.followWay())
            b.behave(2);
        break;
    case 5:
        b.goToScriptsPlace(0x14);
        break;
    case 0xF: {
        b.turnTo(kLaserPoint);
        const float dx = kLaserPoint[0] - b.body.x, dy = kLaserPoint[1] - b.body.y, dz = kLaserPoint[2] - b.body.z;
        if (b.fresh()) {
            // Going to its point
            b.anim(0x14);
            if (std::sqrt(dx * dx + dy * dy + dz * dz) < 230) {
                if (heroBeforeLaserPoint(b)) {
                    b.settle();
                    a.invulnerable = true;
                    a.offFloor = true;  // its walls off (+0x68 without 3; +0x24D 0)
                } else {
                    a.goalMarker = b.s.ways && !b.s.ways->empty() ? nearestWay(*b.s.ways, b.s.hero) : -1;
                    b.behave(0x13);
                }
            }
        } else if (std::sqrt(dx * dx + dy * dy) < 30 && a.flag2B0) {
            b.behave(0x11);
            a.startsScript = 0x7533;
        } else if (b.anim(0x10))
            b.behave(0x10);
        break;
    }
    case 0x10:
        if (b.fresh()) {
            b.settle();
            b.anim(0x11);
        } else if (b.anim(0x11)) {
            b.behave(2);
            a.invulnerable = false;
            a.offFloor = false;
        }
        break;
    case 0x11:
        if (b.fresh()) {
            b.settle();
            b.anim(6);
        } else if (b.anim(6)) {
            b.behave(0x12);
            a.own[9]++;  // +0x346
        }
        break;
    case 0x12:
        if (b.fresh()) {
            if (b.anim(0x13)) {
                b.settle();
                if (a.own[9] > 2) {
                    a.own[9] = 0;
                    a.life = 0;
                    a.offFloor = false;
                    b.die();
                }
                a.startsScript = 0x7534;
            }
        } else if (b.anim(0x12)) {
            b.behave(2);
            a.invulnerable = false;
            a.offFloor = false;
        }
        break;
    case 0x13:
        // Back by the map of ways to the point nearest the hero
        b.anim(0x14);
        if (toPoint)
            b.behave(0xF);
        else if (b.fresh()) {
            b.settle();
            b.goToWayPoint(a.goalMarker);
        } else if (b.followWay())
            b.behave(2);
        break;
    default:
        b.anim(1);
        break;
    }
}

// ---------------------------------------------------------------------------
// ALAN_TRANSFORME (FUN_0042ae40, FUN_0042afcd): walks (4); face to face
// nearer than 120 cm it strikes (0xC: 5), nearer than 140 it grabs the hero
// (0xB: 8, its blow, then it holds it, 10, 9, and lets go, 0xD: 7). With no
// life left it falls (0x11: 0xD, 0xF: 0xE, 0x10: 0xF) and gets up
void alanBrain(Brain& b)
{
    LevelActor& a = b.a;
    switch (a.behaviour) {
    case 1:
        b.anim(1);
        if (b.sees())
            b.behave(2);
        break;
    case 2:
        b.anim(4);
        b.turnToHero();
        if (!b.lineFreeToHero() || b.stuck() || !b.sees())
            b.behave(4);
        else if (b.faceToFace() && b.d < 120)
            b.behave(0xC);
        else if (b.ahead() && b.d < 140)
            b.behave(0xB);
        break;
    case 3:
        wander(b, 4);
        break;
    case 4:
        hunt(b, 4, false);
        break;
    case 5:
        b.goToScriptsPlace(4);
        break;
    case 9:
        // Holding the hero (9) until it breaks free, then letting it go (10)
        if (!b.fresh()) {
            if (b.anim(10))
                b.behave(0xD);
        } else
            b.anim(9);
        break;
    case 0xB:
        if (!b.fresh()) {
            if (b.anim(8))
                b.behave(9);
        } else if (!b.faceToFace() || !b.heroFree()) {
            b.anim(4);
            b.behave(2);
        } else {
            b.settle();
            b.placeAt = 60;
            b.anim(8);
        }
        break;
    case 0xC:
        playThen(b, 5, 2);
        break;
    case 0xD:
        a.invulnerable = false;
        playThen(b, 7, 2);
        break;
    case 0xE:
        b.anim(4);
        if (!b.fresh()) {
            if (b.followWay())
                b.behave(2);
        } else
            b.settle();
        break;
    case 0x11:
        a.invulnerable = true;
        playThen(b, 0xD, 0xF);
        break;
    case 0xF:
        if (b.anim(0xE)) {
            a.life = 1;
            b.behave(0x10);
        }
        break;
    case 0x10:
        a.invulnerable = false;
        playThen(b, 0xF, 2);
        break;
    case 0x80:
        playThen(b, 7, 2);
        break;
    default:
        b.anim(1);
        break;
    }
}

// ---------------------------------------------------------------------------
// TRICERAPTOR (FUN_00467290, FUN_004673ce): goes by the map of ways only.
// Standing (2: 1), at the point of the map nearest to the hero (+0x274) and
// within 100 cm of it, after 1.5 s (DAT_00508270, shared by all of them) it
// strikes (0xB: 3); else it walks to that point (4: 2). Hit twice it charges
// (0xC: 8); hit while charging it loses three times the damage and is
// stunned (0xD: 6, its walls off, then 0xE: 1 for 5 s and 7). Its sound
// going round stops as it waits, goes, is hurt or stunned (+0x260, +0x2B1)
float s_triceraptorWait = 0;  // DAT_00508270, ms

void triceraptorBrain(Brain& b)
{
    LevelActor& a = b.a;
    const bool ways = b.s.ways && !b.s.ways->empty();
    switch (a.behaviour) {
    case 0:
        a.loopSound = false;
        break;
    case 1:
        if (b.fresh()) {
            b.settle();
            a.loopSound = false;
        }
        b.anim(1);
        if (b.sees())
            b.behave(2);
        break;
    case 2: {
        b.turnToHero();
        b.anim(1);
        s_triceraptorWait += b.s.milliseconds;
        const float here[3] = { b.body.x, b.body.y, b.body.z };
        const int mine = ways ? nearestWay(*b.s.ways, here) : -1;
        a.goalMarker = ways ? nearestWay(*b.s.ways, b.s.hero) : -1;
        if (mine >= 0 && mine == a.goalMarker) {
            const float* p = (*b.s.ways)[size_t(mine)].place;
            const float dx = p[0] - here[0], dy = p[1] - here[1], dz = p[2] - here[2];
            if (std::sqrt(dx * dx + dy * dy + dz * dz) <= 100) {
                if (s_triceraptorWait > 1500) {
                    s_triceraptorWait = 0;
                    b.behave(0xB);
                }
                break;
            }
        }
        s_triceraptorWait = 0;
        b.behave(4);
        break;
    }
    case 3:
        if (b.fresh())
            a.loopSound = false;
        wander(b, 2);
        break;
    case 4:
    case 0xF:
        // To the point of the map nearest to the hero (0xF: the one the
        // scripts gave)
        if (b.fresh()) {
            if (a.behaviour == 4) {
                b.turnToHero();
                b.anim(1);
            } else
                b.anim(2);
            // A way by the map from another point (FUN_004539ed answers
            // whether it made one); at that point already, straight to it
            const float here[3] = { b.body.x, b.body.y, b.body.z };
            a.own[10] = ways && nearestWay(*b.s.ways, here) != a.goalMarker;
            b.goToWayPoint(a.goalMarker);
            a.loopSound = false;
            b.settle();
        } else {
            b.anim(2);
            bool there;
            if (a.own[10] || !ways || a.goalMarker < 0 || size_t(a.goalMarker) >= b.s.ways->size())
                there = b.followWay();
            else {
                // FUN_00453a6f with 1: straight to the point, there within
                // its +0x25E; it is put at the point's height first (its
                // +8), so the flyer comes down or up to it (else, 105 cm
                // above the point of level 6's balcony, it was never within
                // the 100 cm of 2, and went from 2 to 4 and back each frame,
                // shaking, never striking)
                const float* p = (*b.s.ways)[size_t(a.goalMarker)].place;
                b.body.z = p[2];
                b.turnTo(p);
                there = std::hypot(p[0] - b.body.x, p[1] - b.body.y) < b.arrival();
            }
            if (there)
                b.behave(2);
        }
        break;
    case 5:
        if (b.fresh())
            a.loopSound = false;
        b.goToScriptsPlace(2);
        break;
    case 7:
    case 8:
        if (b.fresh()) {
            b.settle();
            a.invulnerable = false;
            a.loopSound = false;
            b.anim(4);
        } else if (b.anim(4)) {
            if (a.life < 1)
                b.die();
            else
                b.behave(2);
        }
        break;
    case 0xB:
        b.turnToHero();
        playThen(b, 3, 2);
        break;
    case 0xC:
        b.turnToHero();
        if (b.fresh()) {
            b.settle();
            a.invulnerable = true;
            b.anim(8);
        } else if (b.anim(8)) {
            a.invulnerable = false;
            b.behave(2);
        }
        break;
    case 0xD:
        // Stunned: its walls off (+0x68 without 3)
        if (b.fresh()) {
            b.settle();
            a.invulnerable = true;
            b.turnToHero();
            a.loopSound = false;
            a.offFloor = true;
            b.anim(6);
        } else if (b.anim(6)) {
            a.invulnerable = false;
            b.behave(0xE);
            a.own[9] = 0;  // +0x342
        }
        break;
    case 0xE:
        // Standing 5 s, then 7 and on
        if (b.fresh()) {
            b.anim(1);
            b.turnToHero();
            a.invulnerable = true;
            if (a.own[9] > 5000)
                b.settle();
            a.own[9] = int16_t(std::min(a.own[9] + int(b.s.milliseconds), 30000));
            a.loopSound = false;
        } else if (b.anim(7)) {
            a.invulnerable = false;
            a.offFloor = false;
            b.behave(2);
        }
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// OBED_TRANSFORME (FUN_00455ee0, FUN_00456014): walks with 2 and 3 in turn
// (+0x344, own[4]); nearer than 200 cm (+0x33C) ahead it strikes (0xB: 4).
// Bullets do not hurt it: hit while it walks with 2 it reels (0xE: 10,
// counted in +0x342, own[1]); with 3 the hit is counted in +0x340 (own[0])
// for 0xD (11, set by the scripts). The eleventh reel ends the fight: it
// stands (1) and starts the level's numbered script 30001 (0xD: 30002)
void obedBrain(Brain& b)
{
    LevelActor& a = b.a;
    // After a reel or a stagger: the next blow, or on walking (FUN_00456014)
    auto choose = [&]() { b.behave(b.d < 200 ? 0xB : 2); };
    switch (a.behaviour) {
    case 1:
        if (b.fresh()) {
            b.settle();
            a.invulnerable = false;
        }
        if (b.anim(1) && b.sees())
            choose();
        break;
    case 2:
    case 3:
    case 4:
        if (b.fresh())
            b.settle();
        if (b.anim(a.own[4] + 2))
            a.own[4] ^= 1;
        b.turnToHero();
        if (b.ahead() && b.d < 200)
            b.behave(0xB);
        break;
    case 5:
        if (b.fresh())
            a.own[4] = 0;
        if (b.anim(a.own[4] + 2))
            a.own[4] ^= 1;
        b.goToScriptsPlace(a.own[4] + 2);
        break;
    case 7:
        if (b.fresh()) {
            b.settle();
            b.anim(7);
        } else if (b.anim(7) && b.sees()) {
            if (a.life < 1)
                b.die();
            else
                choose();
        }
        break;
    case 0xB:
        if (b.fresh()) {
            b.settle();
            a.invulnerable = false;
        }
        b.turnToHero();
        playThen(b, 4, 1);
        break;
    case 0xD:
    case 0xE: {
        const bool reel = a.behaviour == 0xE;
        const int id = reel ? 10 : 0xB;
        if (b.fresh()) {
            b.settle();
            a.invulnerable = true;
            b.anim(id);
        } else if (b.anim(id)) {
            if ((reel ? a.own[1] : a.own[0]) < 11)
                choose();
            else {
                b.behave(1);
                a.startsScript = reel ? 0x7531 : 0x7532;
            }
            a.invulnerable = false;
            a.own[4] = reel ? 1 : 0;
        }
        break;
    }
    default:
        b.anim(1);
        break;
    }
}

// ---------------------------------------------------------------------------
// PHOCOMELE (FUN_0045bf40, FUN_0045c047): it waits hidden under the water
// (1, 2: its method +0x30 with 0) 5 seconds (+0x340, 5000 at first: the
// first time at once), then comes up 2 m behind the hero, looking where the
// hero looks, at the height of its record (0xB: hero's place - its forward x
// 200, +0x33C; z from +0x5C -> +0x20; only if the way
// there from the hero is free, else it tries again), turns to the hero and
// strikes (0xC: 1, then 4), and waits again. The scripts' 0x80 comes up
// behind the hero and strikes at once (level 28's trigger 23: it throws the
// hero back)
void phocomeleBrain(Brain& b)
{
    LevelActor& a = b.a;
    constexpr float kBehind = 200.0f;  // +0x33C
    if (!a.started) {
        a.started = true;
        a.own[0] = 5000;  // +0x340
        // It stays at the height of its record (+0x5C -> +0x20), over the
        // water, not on the floor under it
        a.offFloor = true;
        a.body.z = a.place[2];
    }
    const auto comeUpBehindHero = [&](bool always) {
        const float forward[2] = { -std::sin(b.s.heroHeading), std::cos(b.s.heroHeading) };
        const float place[3] = { b.s.hero[0] - forward[0] * kBehind, b.s.hero[1] - forward[1] * kBehind, a.place[2] };
        if (!always && !b.lineFreeBetween(b.s.hero, place))
            return false;
        b.body.x = place[0];
        b.body.y = place[1];
        b.body.z = place[2];
        b.body.heading = b.s.heroHeading;
        // Its animation to come up from its beginning (in the game the one
        // it had was started again as it hid, FUN_00418001, and then changed)
        b.body.time = 0;
        a.animationOver = false;
        b.turnBy = 0;
        a.shown = true;
        return true;
    };
    switch (a.behaviour) {
    case 1:
    case 2:
        b.anim(1);
        if (!b.heroFree())
            break;
        if (b.fresh()) {
            a.shown = false;
            b.settle();
        } else {
            a.own[0] = int16_t(std::min(int(a.own[0]) + int(b.s.milliseconds), 30000));
            if (a.own[0] > 5000) {
                a.own[0] = 0;
                b.behave(0xB);
            }
        }
        break;
    case 3:
        b.behave(1);  // back to waiting hidden (FUN_0045c047)
        break;
    case 5:
        b.goToScriptsPlace(5);
        break;
    case 7:
    case 8:
        hurtThen(b, 2, 1);
        break;
    case 0xB:
        if (b.fresh()) {
            if (comeUpBehindHero(false))
                b.settle();
        } else {
            b.turnToHero();
            b.anim(1);
            b.behave(0xC);
        }
        break;
    case 0xC:
        b.turnToHero();
        if (b.fresh()) {
            if (b.anim(1)) {
                a.invulnerable = true;
                b.settle();
            }
        } else if (b.anim(4)) {
            a.invulnerable = false;
            b.behave(1);
        }
        break;
    case 0x80:
        b.turnToHero();
        if (b.fresh()) {
            comeUpBehindHero(true);
            a.invulnerable = true;
            b.anim(4);
            b.settle();
        } else if (b.anim(4)) {
            a.invulnerable = false;
            b.behave(1);
        }
        break;
    default:
        b.anim(1);
        break;
    }
    // Thrashing in the water while it strikes or is hurt (+0x344)
    a.thrashing = a.behaviour == 7 || a.behaviour == 8 || a.behaviour == 0x80 || (a.behaviour == 0xC && !b.fresh());
}

} // namespace

bool hasClassBrain(int kind)
{
    return classOf(kind) != MonsterClass::None;
}

int classBrain(LevelActor& a, const SkeletonModel& model, const MonsterSurroundings& s, int& identifier, float& turnBy)
{
    const MonsterClass c = classOf(a.kind);
    const float dx = s.hero[0] - a.body.x, dy = s.hero[1] - a.body.y, dz = s.hero[2] - a.body.z;
    Brain b{ a, model, s, a.body, std::sqrt(dx * dx + dy * dy + dz * dz), a.sight >= 0 ? a.sight : 2000.0f, 0x400 };
    a.heroHeadingSeen = s.heroHeading;
    switch (c) {
    case MonsterClass::Photosaure:
        if (a.sight < 0)
            b.sight = 5000;
        photosaureBrain(b);
        break;
    case MonsterClass::Dog:
        if (a.sight < 0)
            b.sight = 2000;
        dogBrain(b);
        break;
    case MonsterClass::Ophtalmicide:
        if (a.sight < 0)
            b.sight = 5000;
        ophtalmicideBrain(b);
        break;
    case MonsterClass::Arachnocide:
        if (a.sight < 0)
            b.sight = 2000;
        arachnocideBrain(b);
        break;
    case MonsterClass::Ratlux:
        ratluxBrain(b);
        break;
    case MonsterClass::Arracheur:
        if (a.sight < 0)
            b.sight = 3000;
        arracheurBrain(b);
        break;
    case MonsterClass::Hybride:
        b.turning = 0x100;
        hybrideBrain(b);
        break;
    case MonsterClass::Howard:
        if (a.sight < 0)
            b.sight = 3000;
        howardBrain(b);
        break;
    case MonsterClass::HowardLaser:
        if (a.sight < 0)
            b.sight = 3000;
        howardLaserBrain(b);
        break;
    case MonsterClass::Alan:
        alanBrain(b);
        break;
    case MonsterClass::Triceraptor:
        triceraptorBrain(b);
        break;
    case MonsterClass::Obed:
        if (a.sight < 0)
            b.sight = 3000;
        obedBrain(b);
        break;
    case MonsterClass::Phocomele:
        phocomeleBrain(b);
        break;
    default:
        break;
    }
    // The hero dead: back to wandering (all the brains end so)
    if (c != MonsterClass::Photosaure && !s.heroFree && s.hero && a.behaviour == 2)
        b.behave(3);
    identifier = b.identifier;
    turnBy = b.turnBy;
    return b.placeAt;
}

int classDeathAnimation(const LevelActor& a)
{
    switch (classOf(a.kind)) {
    case MonsterClass::Photosaure:
        return 9;  // FUN_0045ce50
    case MonsterClass::Ophtalmicide:
        return 0xA1;  // FUN_00457ca3
    case MonsterClass::Arachnocide:
        return a.own[1] ? 0xD : 0xC;  // FUN_0042d1fa: on its back after falling
    case MonsterClass::Howard:
    case MonsterClass::HowardLaser:
        return 7;  // FUN_0043ae2b, FUN_0043d8c7
    case MonsterClass::Hybride:
        return a.own[6] ? 0xD - 8 : 0xD;  // FUN_0043f859: 5 shot from the front, else 0xD
    case MonsterClass::Obed:
    case MonsterClass::Phocomele:
        return -1;  // FUN_00455ff7, FUN_0045c01d: done at once
    case MonsterClass::Dog:
        // FUN_004612ac: lying (0xA3), or fallen while fleeing (0xAF, after
        // 0xAE); the TYNDALOS lying is hidden at once (+0x30 with 0)
        if (a.own[0] == 0 && a.kind == 6)
            return -1;
        return a.own[0] == 0 ? 0xA3 : 0xAF;
    default:
        return 5;
    }
}

bool classHidesBody(const LevelActor& a)
{
    switch (classOf(a.kind)) {
    case MonsterClass::Howard:
    case MonsterClass::HowardLaser:
    case MonsterClass::Obed:
        return false;  // FUN_0043ae2b, FUN_0043d8c7, FUN_00455ff7
    case MonsterClass::Dog:
        return a.kind == 6;  // FUN_004612ac: only the TYNDALOS
    default:
        return true;
    }
}

float classRadius(int kind)
{
    switch (classOf(kind)) {
    case MonsterClass::Alan: return 50;          // FUN_0042ae40
    case MonsterClass::Arracheur: return 100;    // FUN_0042c010
    case MonsterClass::Arachnocide: return 15;   // FUN_0042d0c0
    case MonsterClass::Howard: return 80;        // FUN_0043ad20
    case MonsterClass::HowardLaser: return 80;   // FUN_0043d7b0
    case MonsterClass::Hybride: return 30;       // FUN_0043f710
    case MonsterClass::Obed: return 80;          // FUN_00455ee0
    case MonsterClass::Ophtalmicide: return 40;  // FUN_00457ae0
    case MonsterClass::Ratlux: return 10;        // FUN_00460670
    case MonsterClass::Triceraptor: return 10;   // FUN_00467290
    default: return 45;                          // FUN_0042eb60
    }
}

bool classIsSpecial(const LevelActor& a)
{
    switch (classOf(a.kind)) {
    case MonsterClass::Triceraptor:
    case MonsterClass::Obed:
    case MonsterClass::Alan:
    case MonsterClass::Howard:
    case MonsterClass::HowardLaser:
        return true;
    default:
        return false;
    }
}

float classFightLeft(const LevelActor& a, int maxLife)
{
    if (classOf(a.kind) == MonsterClass::Obed)
        return std::clamp(float(11 - a.own[1]) / 11.0f, 0.0f, 1.0f);
    return maxLife > 0 ? std::clamp(float(a.life) / float(maxLife), 0.0f, 1.0f) : 0.0f;
}

bool classStunned(const LevelActor& a)
{
    return classOf(a.kind) == MonsterClass::Triceraptor && (a.behaviour == 0xD || a.behaviour == 0xE);
}

bool classKeepsToFloor(const LevelActor& a)
{
    return classOf(a.kind) != MonsterClass::Triceraptor;
}

int classAppearAnimation(const LevelActor& a)
{
    // The next one with its record's mark 4 (+0x2C8), but the RATLUX's (the
    // PHOTOSAURE of levels 80 and 90: its 0x16 is one frame, it acts while
    // still a shadow, as in the game)
    const int other = a.otherAppear ? 1 : 0;
    switch (classOf(a.kind)) {
    case MonsterClass::Photosaure: return 0x15 + other;   // FUN_0045cdc8
    case MonsterClass::Ophtalmicide: return 2 + other;   // FUN_00457c1b
    case MonsterClass::Ratlux: return 7;                 // FUN_0046074b
    case MonsterClass::Arracheur: return 0xC + other;    // FUN_0042c13f
    default: return -1;
    }
}

int classLeaveAnimation(const LevelActor& a)
{
    switch (classOf(a.kind)) {
    case MonsterClass::Photosaure: return 0x17;    // FUN_0045ce19
    case MonsterClass::Ophtalmicide: return 4;  // FUN_00457c6c
    case MonsterClass::Ratlux: return 9;        // FUN_0046079c
    case MonsterClass::Arracheur: return 0xE;   // FUN_0042c190
    default: return -1;
    }
}

// The weapon's distance from which the class takes a big hit (NpcCarac.csv:
// two values per weapon, 0x507B72 + weapon x 4)
bool bigHit(float distance, int weapon, const NpcCharacteristics* npc)
{
    if (!npc || npc->name.empty() || weapon < 0 || 9 + 2 * weapon >= int(npc->values.size()))
        return false;
    return distance <= float(npc->values[size_t(9 + 2 * weapon)]);
}

void hurtAs(LevelActor& a, int behaviour)
{
    a.behaviour = behaviour;
    a.behaviourFresh = true;
}

void classHurt(LevelActor& a, int damage, float distance, int weapon, const NpcCharacteristics* npc)
{
    if (a.presence != ActorPresence::Here || a.invulnerable)
        return;
    switch (classOf(a.kind)) {
    case MonsterClass::Ophtalmicide:
        // FUN_004594d1: near, a big hit (8); further it only loses life
        a.life -= damage;
        if (bigHit(distance, weapon, npc))
            hurtAs(a, 8);
        else if (a.life < 1)
            a.presence = ActorPresence::Dying;
        break;
    case MonsterClass::Arracheur:
        // FUN_0042cf71: as the OPHTALMICIDE
        a.life -= damage;
        if (bigHit(distance, weapon, npc))
            hurtAs(a, 8);
        else if (a.life < 1)
            a.presence = ActorPresence::Dying;
        break;
    case MonsterClass::Howard:
    case MonsterClass::HowardLaser:
        // FUN_0043c263, FUN_0043f441: hit twice running it reels (0xE); the
        // laser one loses no life (it dies at its point, 0x12)
        if (classOf(a.kind) == MonsterClass::Howard)
            a.life -= damage;
        a.own[8] = (a.behaviour == 7 || a.behaviour == 8) ? a.own[8] + 1 : 0;
        if (a.life < 1)
            a.presence = ActorPresence::Dying;
        else
            hurtAs(a, a.own[8] < 2 ? 7 : 0xE);
        break;
    case MonsterClass::Hybride: {
        // FUN_004414ee: not while grabbing; its life goes, and by where the
        // hero looks (the hero turned to it: the front, +0x34E 1) it dies
        // or is hurt (0x14 front, 0x15 back; hurt twice running, while still
        // hurt, 0x16/0x17 or 0x18/0x19)
        if (a.behaviour == 0xB || a.behaviour == 0xF)
            break;
        a.life -= damage;
        a.own[7] = (a.behaviour >= 0x14 && a.behaviour <= 0x18) ? a.own[7] + 1 : 0;
        const bool front = std::cos(a.body.heading - a.heroHeadingSeen) <= 0;
        a.own[6] = front ? 1 : 0;
        if (a.life < 1)
            a.presence = ActorPresence::Dying;
        else if (a.own[7] < 2)
            hurtAs(a, front ? 0x14 : 0x15);
        else
            hurtAs(a, front ? ((std::rand() & 1) ? 0x17 : 0x16) : ((std::rand() & 1) ? 0x19 : 0x18));
        break;
    }
    case MonsterClass::Alan:
        // FUN_0042bcad: with no life left it falls and gets up (0x11)
        a.life -= damage;
        if (a.life < 1)
            hurtAs(a, 0x11);
        break;
    case MonsterClass::Triceraptor:
        // FUN_0046811c: the first hit 7 (charging: three times the damage,
        // stunned), the second makes it charge; only a hit while charging
        // takes life
        a.own[8]++;
        if (a.own[8] < 2) {
            if (a.behaviour == 0xC) {
                a.life -= damage * 3;
                hurtAs(a, 0xD);
            } else
                hurtAs(a, 7);
        } else {
            hurtAs(a, 0xC);
            a.own[8] = 0;
        }
        break;  // it dies at the end of its hurt (7, 8), not here
    case MonsterClass::Obed:
        // FUN_004568f6: bullets do not hurt it; walking with 2 (+0x344 0) it
        // reels (0xE) and counts it (+0x342), with 3 it only counts (+0x340)
        if (a.behaviour == 2) {
            if (a.own[4] == 0) {
                a.own[1]++;
                hurtAs(a, 0xE);
            } else
                a.own[0]++;
        }
        break;
    case MonsterClass::Ratlux:
    case MonsterClass::Phocomele:
    case MonsterClass::Photosaure:
        // FUN_00451f8f (the base class's): 8 near, else 7
        a.life -= damage;
        hurtAs(a, bigHit(distance, weapon, npc) ? 8 : 7);
        break;
    case MonsterClass::Arachnocide:
        // FUN_0042e5fb: on the ceiling it falls (0xE), else 7 or 8 near
        a.life -= damage;
        hurtAs(a, a.own[0] == 0 ? 0xE : bigHit(distance, weapon, npc) ? 8 : 7);
        break;
    case MonsterClass::Dog:
        // FUN_004626c3: fleeing it dies; with no life it dies; else hurt (7)
        a.life -= damage;
        if (a.behaviour == 0x13) {
            a.presence = ActorPresence::Dying;
            a.own[0] = 1;
            a.own[1] = 1;
        } else if (a.life < 1) {
            a.presence = ActorPresence::Dying;
            a.own[0] = 0;
            a.own[1] = 1;
        } else {
            a.behaviour = 7;
            a.behaviourFresh = true;
        }
        break;
    default:
        a.life -= damage;
        a.behaviour = 7;
        a.behaviourFresh = true;
        break;
    }
}

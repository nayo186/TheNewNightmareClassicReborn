#include "characterBrain.h"

#include <cmath>

namespace {

constexpr float kPi = 3.14159265358979f;

// Back pressed again within this time: a half-turn (FUN_00438920)
constexpr float kDoubleTapMilliseconds = 300.0f;

// Turning with the buttons: 6 degrees a frame of 33 milliseconds (FUN_00434802)
constexpr float kTurnPerMillisecond = 6.0f * 2.0f * kPi / 360.0f / 33.0f;

// Speeds are in centimetres a frame: frames in a millisecond (DAT_004bd6c8)
constexpr float kFramesPerMillisecond = 0.030003f;

// The action ("base") of each state: the row of the actions of the weapon
int stateAction(CharacterState state)
{
    switch (state) {
    case CharacterState::Walk: return 1;
    case CharacterState::Run: return 2;
    case CharacterState::Turn: return 6;
    case CharacterState::WalkBack: return 9;
    case CharacterState::HalfTurn: return 12;
    case CharacterState::Aim: return 4;
    case CharacterState::Shoot: return 5;
    case CharacterState::Reload: return 15;
    case CharacterState::ShootWalking: return 8;   // state 2 (FUN_00436236)
    case CharacterState::WalkAiming: return 7;
    case CharacterState::ShootWalkingBack: return 11;  // state 5
    case CharacterState::WalkBackAiming: return 10;
    case CharacterState::HalfTurnAiming: return 13;
    default: return 0;
    }
}

// The animation of an action with a variation (FUN_0043a286, FUN_00469ff3),
// or with variation 0 if that one has none. -1 if there is none
int actionAnimation(const SkeletonModel& model, const std::vector<std::array<int16_t, 10>>& actions, int action,
                    int variation)
{
    if (action < 0 || size_t(action) >= actions.size())
        return -1;
    const std::array<int16_t, 10>& row = actions[size_t(action)];
    int animation = variation >= 0 && variation < 10 ? animationWithIdentifier(model, row[size_t(variation)]) : -1;
    if (animation < 0)
        animation = animationWithIdentifier(model, row[0]);
    return animation;
}

// The next state from the buttons (FUN_00436236): armed, a weapon is held;
// firing, a weapon that fires on and on is firing (the trigger held with
// bullets: +0x328 at 5)
CharacterState nextState(CharacterState state, uint32_t buttons, AnimationClock clock, bool armed, bool blending,
                         bool steady, bool firing)
{
    const bool forward = buttons & kButtonForward, back = buttons & kButtonBack, run = buttons & kButtonRun;
    const bool turn = buttons & (kButtonTurnLeft | kButtonTurnRight);
    const bool aim = (buttons & kButtonAim) && armed, action = buttons & kButtonAction;
    // Weapons that fire on and on (states 10, 2 and 5 with DAT_00505c04):
    // shooting stays while firing, walking ahead or back changes between
    // them; let go, back to aiming (or walking aiming)
    if (steady && (state == CharacterState::Shoot || state == CharacterState::ShootWalking
                   || state == CharacterState::ShootWalkingBack)) {
        if (!firing || !aim)
            return state == CharacterState::ShootWalking ? CharacterState::WalkAiming
                 : state == CharacterState::ShootWalkingBack ? CharacterState::WalkBackAiming
                 : CharacterState::Aim;
        if (forward)
            return CharacterState::ShootWalking;
        if (back)
            return CharacterState::ShootWalkingBack;
        return CharacterState::Shoot;
    }
    switch (state) {
    case CharacterState::Idle:
        if (aim)
            return CharacterState::Aim;
        if (forward)
            return run ? CharacterState::Run : CharacterState::Walk;
        if (buttons & kButtonHalfTurn)
            return CharacterState::HalfTurn;
        if (back)
            return CharacterState::WalkBack;
        if (turn)
            return CharacterState::Turn;
        return state;
    case CharacterState::Walk:
        if (!forward)
            return CharacterState::Idle;
        if (run)
            return CharacterState::Run;
        return aim ? CharacterState::WalkAiming : state;
    case CharacterState::Run:
        if (!forward)
            return CharacterState::Idle;
        return run ? state : CharacterState::Walk;
    case CharacterState::WalkBack:
        if (!back)
            return CharacterState::Idle;
        return aim ? CharacterState::WalkBackAiming : state;
    case CharacterState::Aim:
        // Held up: let go, it lowers; it walks, turns round or shoots. Not
        // while its model is still going into the aim (FUN_00416f6b: flag 1
        // of +0x15C), so that the arm is up again before the next shot
        if (blending)
            return state;
        if (!aim)
            return CharacterState::Idle;
        if (forward)
            return CharacterState::WalkAiming;
        if (buttons & kButtonHalfTurn)
            return CharacterState::HalfTurnAiming;
        if (back)
            return CharacterState::WalkBackAiming;
        return action ? CharacterState::Shoot : state;
    case CharacterState::Shoot:
        // The shot plays to its end, then back to aiming (state 10)
        return clock == AnimationClock::Running ? state : CharacterState::Aim;
    case CharacterState::Reload:
        // Its animation (base 15) plays to its end, then back to aiming
        // (FUN_00436236, state 0xB)
        return clock == AnimationClock::Running ? state : CharacterState::Aim;
    case CharacterState::ShootWalking:
        // The shot walking plays to its end, then walking aiming (state 2
        // goes to 3); held, it shoots again from there
        if (clock == AnimationClock::Running && forward && aim)
            return state;
        if (!forward)
            return aim ? CharacterState::Aim : CharacterState::Idle;
        return aim ? CharacterState::WalkAiming : CharacterState::Walk;
    case CharacterState::WalkAiming:
        if (!forward)
            return aim ? CharacterState::Aim : CharacterState::Idle;
        if (!aim)
            return CharacterState::Walk;
        return action ? CharacterState::ShootWalking : state;
    case CharacterState::ShootWalkingBack:
        if (clock == AnimationClock::Running && back && aim)
            return state;
        if (!back)
            return aim ? CharacterState::Aim : CharacterState::Idle;
        return aim ? CharacterState::WalkBackAiming : CharacterState::WalkBack;
    case CharacterState::WalkBackAiming:
        if (!back)
            return aim ? CharacterState::Aim : CharacterState::Idle;
        if (!aim)
            return CharacterState::WalkBack;
        return action ? CharacterState::ShootWalkingBack : state;
    case CharacterState::HalfTurnAiming:
        if (clock == AnimationClock::Running)
            return state;
        return aim ? CharacterState::Aim : CharacterState::Idle;
    case CharacterState::Turn:
        if (forward)
            return CharacterState::Walk;
        return turn ? state : CharacterState::Idle;
    case CharacterState::HalfTurn:
        if (clock == AnimationClock::Running)
            return state;
        return aim ? CharacterState::Aim : CharacterState::Idle;
    case CharacterState::Hurt:
        // The blow plays to its end, then it stands
        return clock == AnimationClock::Running ? state : CharacterState::Idle;
    case CharacterState::Dead:
    case CharacterState::Held:
        return state;
    }
    return CharacterState::Idle;
}

// Where an animation starts: its beginning, or its end if it plays backwards
float startOf(const SkeletonModel& model, int animation)
{
    if (animation < 0 || !(model.animations[size_t(animation)].flags & kAnimationBackwards))
        return 0;
    return float(model.animations[size_t(animation)].length);
}

// Puts an animation on at a moment, its root bone from nothing
void startAnimation(CharacterMover& c, int animation, float time)
{
    c.animation = animation;
    c.time = time;
    for (int i = 0; i < 3; i++)
        c.rootPlace[i] = c.rootAngles[i] = 0;
}

// Starts blending the pose shown into a new animation at a moment
// (FUN_004287d0 with a transition): the new pose is taken at that moment and
// stays still while blending; the speed drops its fraction, as the game's
void beginBlend(CharacterMover& c, const SkeletonModel& model, const AnimationTransition& transition, float start)
{
    c.blendFrom = c.pose;
    sampleBonePose(model, size_t(transition.target), start, c.mixWeights, c.blendTo);
    c.blendTarget = transition.target;
    c.blendStart = start;
    c.blendTime = 0;
    c.blendDuration = float(transition.duration);
    c.blendSpeed = std::trunc(transition.speed);
    c.blending = true;
}

// Plays an animation on (FUN_00425199) and gathers the moments of it passed
// (FUN_004270f0): from the time before (included) to the time after (not
// included), round the end if it looped; backwards ones the other way. Ended,
// its clock stays at the end and no moment is gathered again: one at the very
// end never comes (else a blow there hurt the hero every frame)
AnimationClock advanceGathering(CharacterMover& c, const ModelAnimation& a, float elapsed)
{
    const float before = c.time;
    const AnimationClock clock = advanceAnimation(a, c.time, elapsed);
    const float after = c.time;
    const bool backwards = (a.flags & kAnimationBackwards) != 0;
    for (const AnimationEvent& e : a.events) {
        const float t = float(e.time);
        bool passed;
        if (!backwards)
            passed = clock == AnimationClock::Looped ? (t >= before || t < after) : (t >= before && t < after);
        else
            passed = clock == AnimationClock::Looped ? (t <= before || t > after) : (t <= before && t > after);
        if (passed)
            c.events.push_back(e);
    }
    return clock;
}

} // namespace

uint32_t characterButtons(CharacterControls& c, const CharacterKeys& keys, float milliseconds)
{
    uint32_t buttons = 0;
    // Back: the first press waits for its release; pressed again soon after
    // a quick release, a half-turn; held a moment, it walks back
    c.sincePress += milliseconds;
    const bool pressed = keys.back && !c.backBefore, released = !keys.back && c.backBefore;
    c.backBefore = keys.back;
    if (!c.waiting) {
        if (pressed) {
            if (!c.tapped) {
                c.backBlocked = true;
                c.waiting = true;
                c.sincePress = 0;
            } else {
                if (c.sincePress < kDoubleTapMilliseconds)
                    buttons |= kButtonHalfTurn;
                else {
                    c.waiting = true;
                    c.sincePress = 0;
                }
                c.tapped = false;
            }
        }
    } else {
        if (c.sincePress > kDoubleTapMilliseconds)
            c.backBlocked = false;
        if (released) {
            if (c.sincePress < kDoubleTapMilliseconds)
                c.tapped = true;
            c.waiting = false;
        }
    }
    if (keys.forward)
        buttons |= kButtonForward;
    if (keys.back && !c.backBlocked)
        buttons |= kButtonBack;
    if (keys.run)
        buttons |= kButtonRun;
    if (keys.left)
        buttons |= kButtonTurnLeft;
    if (keys.right)
        buttons |= kButtonTurnRight;
    if (keys.aim)
        buttons |= kButtonAim;
    if (keys.action)
        buttons |= kButtonAction;
    return buttons;
}

const char* characterStateName(CharacterState state)
{
    switch (state) {
    case CharacterState::Idle: return "idle";
    case CharacterState::Walk: return "walk";
    case CharacterState::Run: return "run";
    case CharacterState::WalkBack: return "walk back";
    case CharacterState::Turn: return "turn";
    case CharacterState::HalfTurn: return "half-turn";
    case CharacterState::Aim: return "aim";
    case CharacterState::Shoot: return "shoot";
    case CharacterState::Reload: return "reload";
    case CharacterState::ShootWalking: return "shoot walking";
    case CharacterState::WalkAiming: return "walk aiming";
    case CharacterState::ShootWalkingBack: return "shoot walking back";
    case CharacterState::WalkBackAiming: return "walk back aiming";
    case CharacterState::HalfTurnAiming: return "half-turn aiming";
    case CharacterState::Hurt: return "hurt";
    case CharacterState::Dead: return "dead";
    case CharacterState::Held: return "held";
    }
    return "?";
}

void standOnFloor(CharacterMover& c, const CollisionMap& collision)
{
    const float centre[3] = { c.x, c.y, c.z + kCharacterCentreHeight };
    float floorZ;
    int kind = -1;
    const CollisionPiece* piece = nullptr;
    if (floorBelow(collision, centre, floorZ, &kind, &piece)) {
        c.z = floorZ;
        c.floorKind = kind;
        c.floorFlags = piece ? piece->flags : 0;
        for (int i = 0; i < 3; i++)
            c.floorNormal[i] = piece ? piece->plane.normal[i] : (i == 2 ? 1.0f : 0.0f);
    } else
        c.floorFlags = 0;
}

int floorVariation(const CharacterMover& c)
{
    if ((c.floorFlags & kFloorWater) && !(c.floorFlags & kFloorNotWater))
        return 2;
    if (!(c.floorFlags & kFloorSlope))
        return 0;
    const float along = -std::sin(c.heading) * c.floorNormal[0] + std::cos(c.heading) * c.floorNormal[1];
    if (along < -float(0x200) / 4096.0f)
        return 4;
    if (along > float(0x200) / 4096.0f)
        return 6;
    return 0;
}

AnimationClock moveBody(CharacterMover& c, const SkeletonModel& model, int wanted, float milliseconds, float turnBy,
                        const CollisionMap* collision, bool onFloor)
{
    // The animation (FUN_004287d0): the same one plays on; another one starts
    // at once, or through its transition (blending, maybe waiting for a window)
    c.events.clear();
    AnimationClock clock = AnimationClock::Running;
    float elapsed = 0;     // of the animation playing, for its moves
    bool plays = false;    // c.animation plays on this frame
    float blendAhead = 0;  // moves while blending
    if (c.blending) {
        // Blending (FUN_004282d0); what the brain wants waits until it ends
        c.blendTime += milliseconds;
        blendAhead = milliseconds * c.blendSpeed * kFramesPerMillisecond;
        if (c.blendTime < c.blendDuration)
            blendBonePoses(c.blendFrom, c.blendTo, c.blendTime / c.blendDuration, c.pose);
        else {
            // Ended: the new animation plays on from where it started, for the
            // time left over
            c.blending = false;
            startAnimation(c, c.blendTarget, c.blendStart);
            if (c.animation >= 0) {
                const ModelAnimation& a = model.animations[size_t(c.animation)];
                elapsed = (c.blendTime - c.blendDuration) * float(a.rate) / 4096.0f;
                clock = advanceGathering(c, a, elapsed);
                plays = true;
            }
        }
    } else if (wanted != c.animation) {
        const AnimationTransition* transition =
            c.animation >= 0 && wanted >= 0 && !c.pose.place.empty()
                ? findTransition(model, size_t(c.animation), size_t(wanted))
                : nullptr;
        if (!transition)
            startAnimation(c, wanted, startOf(model, wanted));
        else if (!transition->windows.empty()) {
            // Only inside a window, starting the new one at the matching moment
            const AnimationTransition::Window* window = nullptr;
            for (const AnimationTransition::Window& w : transition->windows)
                if (float(w.from) <= c.time && c.time <= float(w.to)) {
                    window = &w;
                    break;
                }
            if (window) {
                float start = window->targetFrom;
                if (window->to > window->from)
                    start += (c.time - float(window->from)) * float(window->targetTo - window->targetFrom)
                             / float(window->to - window->from);
                beginBlend(c, model, *transition, start);
            } else if (c.animation >= 0) {
                // Not yet: the current one plays on until it reaches a window
                const ModelAnimation& a = model.animations[size_t(c.animation)];
                elapsed = milliseconds * float(a.rate) / 4096.0f;
                clock = advanceGathering(c, a, elapsed);
                plays = true;
            }
        } else if (transition->duration > 0)
            beginBlend(c, model, *transition, startOf(model, wanted));
        else
            startAnimation(c, wanted, startOf(model, wanted));
    } else if (c.animation >= 0) {
        const ModelAnimation& a = model.animations[size_t(c.animation)];
        elapsed = milliseconds * float(a.rate) / 4096.0f;
        clock = advanceGathering(c, a, elapsed);
        plays = true;
    }
    if (c.animation < 0 && !c.blending)
        clock = AnimationClock::Ended;  // nothing to wait for
    // The arm's shot over the legs walking: its weight (slot 4) is 1 while
    // shooting walking (FUN_00418239 in states 2 and 5), on its own clock
    const bool shotWalking = c.state == CharacterState::ShootWalking || c.state == CharacterState::ShootWalkingBack;
    c.mixWeights[4] = shotWalking ? 1.0f : 0.0f;
    if (!c.blending && c.animation >= 0)
        sampleBonePose(model, size_t(c.animation), c.time, c.mixWeights, c.pose, shotWalking ? c.shotTime : 0.0f);

    // How far the animation moves the character (FUN_004285a0): straight
    // ahead at its speed, or as its root bone goes since the frame before;
    // while blending, ahead at the transition's speed
    float move[3] = { 0, blendAhead, 0 }, turn = 0;
    if (plays) {
        const ModelAnimation& a = model.animations[size_t(c.animation)];
        float place[3], angles[3];
        if (a.flags & kAnimationSteady)
            move[1] = elapsed * a.speed * kFramesPerMillisecond;
        else if (rootMotion(model, size_t(c.animation), c.time, place, angles)) {
            if (clock == AnimationClock::Looped)
                for (int i = 0; i < 3; i++)
                    c.rootPlace[i] = c.rootAngles[i] = 0;
            for (int i = 0; i < 3; i++) {
                move[i] = place[i] - c.rootPlace[i];
                c.rootPlace[i] = place[i];
            }
            turn = angles[2] - c.rootAngles[2];
            for (int i = 0; i < 3; i++)
                c.rootAngles[i] = angles[i];
        }
    }

    // The turn asked for, then the move (FUN_00434802, FUN_00451c79): the
    // root bone's place is along the heading the animation started with, so
    // the move turns by the heading less what the root has turned so far
    c.heading += turn + turnBy;
    c.heading = std::remainder(c.heading, 2 * kPi);
    const float along = plays ? c.heading - c.rootAngles[2] : c.heading;
    const float cs = std::cos(along), sn = std::sin(along);
    const float dx = cs * move[0] - sn * move[1], dy = sn * move[0] + cs * move[1];
    // Up and down only off the floor (on it, the floor gives the height)
    const float dz = onFloor ? 0.0f : move[2];
    if (collision) {
        // Through the walls of the map, then onto its floor (FUN_00434d31)
        const float from[3] = { c.x, c.y, c.z + kCharacterCentreHeight };
        float to[3] = { c.x + dx, c.y + dy, from[2] + dz };
        // First the others (FUN_004029ee with its flag 2): where their
        // spheres overlap, it goes back by the overlap, away from them
        for (const std::array<float, 3>& o : c.others) {
            constexpr float kApart = 2 * kCharacterRadius;
            const float ox = to[0] - o[0], oy = to[1] - o[1];
            const float d = std::sqrt(ox * ox + oy * oy);
            if (d >= kApart || std::fabs(c.z - o[2]) > 100 || d < 0.01f)
                continue;
            to[0] = o[0] + ox * kApart / d;
            to[1] = o[1] + oy * kApart / d;
        }
        float end[3];
        moveSphere(*collision, from, to, kCharacterRadius, end);
        c.x = end[0];
        c.y = end[1];
        if (onFloor)
            standOnFloor(c, *collision);
        else
            c.z = end[2] - kCharacterCentreHeight;
    } else {
        c.x += dx;
        c.y += dy;
        c.z += dz;
    }
    return clock;
}

void moveCharacter(CharacterMover& c, const SkeletonModel& model, const std::vector<std::array<int16_t, 10>>& actions,
                   int variation, uint32_t buttons, float milliseconds, const CollisionMap* collision)
{
    // The state chosen the frame before starts now, with its animation; a
    // shot leaves as shooting starts
    const CharacterState before = c.state;
    c.state = c.nextState;
    c.fired = c.state != before
              && (c.state == CharacterState::Shoot || c.state == CharacterState::ShootWalking
                  || c.state == CharacterState::ShootWalkingBack);
    int wanted = actionAnimation(model, actions, stateAction(c.state), variation);
    const bool helpless =
        c.state == CharacterState::Hurt || c.state == CharacterState::Dead || c.state == CharacterState::Held;
    if (c.state == CharacterState::Hurt)
        wanted = animationWithIdentifier(model, c.hurtAnimation);
    c.holdBites = 0;
    c.holdBroken = false;
    if (c.state == CharacterState::Held) {
        // Each new press of the action button counts to get free (+0x360)
        const bool action = (buttons & kButtonAction) != 0;
        if (c.holdStep == 1 && action && !c.holdActionWas)
            c.holdPresses--;
        c.holdActionWas = action;
        wanted = animationWithIdentifier(model, c.holdAnimation + c.holdStep);
    }
    if (c.state == CharacterState::Dead)
        wanted = animationWithIdentifier(model, c.lying ? 0x8D : 0x8C);
    // Turning with the buttons
    float turnBy = 0;
    if (!helpless && (buttons & kButtonTurnLeft))
        turnBy += kTurnPerMillisecond * milliseconds;
    if (!helpless && (buttons & kButtonTurnRight))
        turnBy -= kTurnPerMillisecond * milliseconds;
    const AnimationClock clock = moveBody(c, model, wanted, milliseconds, turnBy, collision);
    if (c.state == CharacterState::Dead) {
        if (clock != AnimationClock::Running)
            c.lying = true;  // fallen: it lies (0x8D)
        if (c.lying)
            c.sinceDeath += milliseconds;
    }
    if (c.state == CharacterState::Held) {
        // Case 0x12 of FUN_00436236: grabbed (0), struggling (1: each cycle
        // over hurts it; out of cycles or of presses it breaks free,
        // FUN_00452096) and getting free (2: then it stands)
        const bool over = wanted < 0 || (c.animation == wanted && !c.blending && clock != AnimationClock::Running);
        if (c.holdStep == 1) {
            if (over) {
                c.holdBites++;
                c.holdCycles--;
            }
            if (c.holdPresses < 1 || c.holdCycles < 1) {
                c.holdBroken = true;
                c.holdStep = 2;
            }
        } else if (over && c.holdStep == 0)
            c.holdStep = 1;
        else if (over)
            c.nextState = CharacterState::Idle;
        if (c.holdStep < 2 || !over)
            c.nextState = CharacterState::Held;
        c.reloaded = false;
        return;
    }
    c.reloaded = c.state == CharacterState::Reload && clock != AnimationClock::Running;
    // A shot lasts as long as the arm's shot (its group with a clock of its
    // own): setModelAnimation says 4 or 8 once that group is over, and the
    // states 10 (standing, any answer) and 2 (walking, >> 2) end then, not
    // with the whole animation (FUN_004279c0, FUN_00436236)
    AnimationClock stateClock = clock;
    c.shotTime = c.state != before ? 0 : c.shotTime + milliseconds;
    if ((c.state == CharacterState::Shoot || c.state == CharacterState::ShootWalking
         || c.state == CharacterState::ShootWalkingBack) && c.animation >= 0
        && size_t(c.animation) < model.animations.size()) {
        // The arm's shot: the shortest of its groups with a clock and its
        // mixes (the revolver's is a mix of 429 ms in an animation of 1947),
        // else its first fixed group
        const ModelAnimation& shot = model.animations[size_t(c.animation)];
        uint32_t arm = 0;
        for (const AnimationGroup& g : shot.clocked)
            if (g.length > 0 && (arm == 0 || g.length < arm))
                arm = g.length;
        for (const AnimationMix& m : shot.mixes)
            if (m.length > 0 && (arm == 0 || m.length < arm))
                arm = m.length;
        if (arm == 0 && !shot.fixedPoses.empty())
            arm = shot.fixedPoses[0].length;
        if (arm > 0)
            stateClock = c.shotTime >= float(arm) || (c.state == CharacterState::Shoot && clock != AnimationClock::Running)
                             ? AnimationClock::Ended
                             : AnimationClock::Running;
    }
    const bool firing = c.steadyFire && (buttons & kButtonAction) && !c.clipEmpty;
    c.nextState = nextState(c.state, buttons, stateClock, c.armed, c.blending, c.steadyFire, firing);
    // A shot with an empty clip and bullets in the box: reloading instead
    // (FUN_00435f50)
    const bool shooting = c.nextState == CharacterState::Shoot || c.nextState == CharacterState::ShootWalking
                          || c.nextState == CharacterState::ShootWalkingBack;
    if (shooting && c.nextState != c.state && c.clipEmpty && c.canReload)
        c.nextState = CharacterState::Reload;
}

void hitCharacter(CharacterMover& c, int animation, bool dead)
{
    if (c.state == CharacterState::Dead)
        return;
    c.hurtAnimation = animation;
    c.state = c.nextState = dead ? CharacterState::Dead : CharacterState::Hurt;
    c.lying = false;
    c.sinceDeath = 0;
    c.animation = -1;  // the blow starts at once
    c.blending = false;
}

void letCharacterGo(CharacterMover& c)
{
    if (c.state == CharacterState::Dead)
        return;
    c.state = c.nextState = CharacterState::Idle;
    c.holdStep = 0;
    c.holdBroken = false;
}

void grabCharacter(CharacterMover& c, int animation, int cycles, int presses)
{
    if (c.state == CharacterState::Dead)
        return;
    c.state = c.nextState = CharacterState::Held;
    c.holdAnimation = animation;
    c.holdStep = 0;
    c.holdCycles = cycles;
    c.holdPresses = presses;
    c.holdActionWas = true;  // a press already down does not count
    c.holdBites = 0;
    c.holdBroken = false;
}

bool aimingState(CharacterState state)
{
    switch (state) {
    case CharacterState::Aim:
    case CharacterState::Shoot:
    case CharacterState::ShootWalking:
    case CharacterState::WalkAiming:
    case CharacterState::ShootWalkingBack:
    case CharacterState::WalkBackAiming:
    case CharacterState::HalfTurnAiming:
        return true;
    default:
        return false;
    }
}

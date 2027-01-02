#include "radioScene.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

#include "dataFile.h"

namespace {

uint16_t read16(const std::vector<uint8_t>& d, size_t at)
{
    return at + 2 <= d.size() ? uint16_t(d[at] | d[at + 1] << 8) : 0xFFFF;
}

uint32_t read32(const std::vector<uint8_t>& d, size_t at)
{
    return at + 4 <= d.size() ? uint32_t(d[at] | d[at + 1] << 8 | d[at + 2] << 16 | uint32_t(d[at + 3]) << 24) : 0;
}

} // namespace

bool RadioScene::start(const std::string& path, int scriptAfter, RadioActions& actions)
{
    stop();
    if (!readDataFile(path, data_) || data_.size() < 0x10)
        return false;
    const uint32_t table = read32(data_, 4), count = read32(data_, 8);
    for (uint32_t k = 0; k < count; k++)
        blocks_.push_back(read32(data_, 0x10 + size_t(table) + 4 * size_t(k)));
    if (blocks_.empty())
        return false;
    running_ = true;
    ended_ = false;
    {
        // The last scene of level 77: see keepsOldMan_
        std::string name = std::filesystem::path(path).filename().string();
        for (char& c : name)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        keepsOldMan_ = name == "c703_131";
    }
    scriptAfter_ = scriptAfter;
    startBlock(0, actions);
    return true;
}

void RadioScene::stop()
{
    for (Watcher& w : watchers_)
        w = Watcher();
    blocks_.clear();
    paused_ = false;
    running_ = false;
    scriptAfter_ = -1;
}

int32_t RadioScene::argument(size_t at, int index) const
{
    return int32_t(read32(data_, at + 4 * size_t(index)));
}

void RadioScene::noteMissing(int order)
{
    if (std::find(missing_.begin(), missing_.end(), order) == missing_.end())
        missing_.push_back(order);
}

void RadioScene::startBlock(int block, RadioActions& actions)
{
    if (ended_ || block < 0 || size_t(block) >= blocks_.size())
        return;
    block_ = block;
    runFrom(0x10 + blocks_[size_t(block)], actions);
}

// The orders of a block from a place on
void RadioScene::runFrom(size_t at, RadioActions& actions)
{
    for (;;) {
        uint16_t order = read16(data_, at);
        at += 2;
        if (order == 0xFFFF)
            return;
        Watcher* watcher = nullptr;
        if (order & 0x8000) {
            order &= 0x7FFF;
            const int then = read16(data_, at);
            at += 2;
            for (Watcher& w : watchers_)
                if (w.order < 0) {
                    watcher = &w;
                    break;
                }
            if (watcher) {
                *watcher = Watcher();
                watcher->order = order;
                watcher->block = then;
            }
        }
        const uint16_t size = read16(data_, at);
        at += 2;
        if (watcher)
            watcher->arguments = at;
        if (order == 37) {
            // The scene's end (FUN_004306b7 gives 1: FUN_00431007 then
            // empties the watchers with FUN_004311f2 and the scene is over)
            for (Watcher& w : watchers_)
                w = Watcher();
            paused_ = false;
            ended_ = true;
            return;
        }
        const bool goOn = startOrder(order, at, actions);
        at += size;
        if (!goOn) {
            paused_ = true;
            pausedAt_ = at;
            // The game fades inside the order (FUN_00419571) and goes on at
            // once; our fade stops the whole game meanwhile (fadeWaiting), so
            // the block goes on at the scene's next step
            pauseLeft_ = 0;
            return;
        }
    }
}

// The start of each order (the first function of each pair of 0x4C5B68)
bool RadioScene::startOrder(int order, size_t at, RadioActions& actions)
{
    switch (order) {
    case 14:
        actions.playSound(argument(at, 1) & 0xFF, argument(at, 2), argument(at, 4), argument(at, 5));
        break;
    case 15:
        actions.giveItemTold(argument(at, 1));
        break;
    case 18:  // nothing (FUN_00430003)
    case 40:  // nothing (FUN_004307af)
        break;
    case 19:
        actions.showThing(argument(at, 0), 0);
        break;
    case 21:
        actions.setOther(argument(at, 0), true);  // its value is only kept
        break;
    case 22:
        actions.setOther(argument(at, 0), false);
        break;
    case 30: {
        // FUN_0042a16d: the second value runs (2), the third plays its
        // animation 4 (3), the first walks (1), none stands (0)
        const int state = argument(at, 2) ? 3 : argument(at, 3) ? 2 : argument(at, 1) ? 1 : 0;
        actions.setMoverState(argument(at, 0), state);
        break;
    }
    case 31:
        actions.setMoverState(argument(at, 0), argument(at, 1) ? 0 : 5);
        break;
    case 32:
        actions.moverAnimation(argument(at, 0), argument(at, 1));
        break;
    case 33:
        actions.moverGoesTo(argument(at, 0), argument(at, 1));
        break;
    case 34:
        actions.moverTurnsTo(argument(at, 0), argument(at, 1), argument(at, 2));
        break;
    case 35:
        if (keepsOldMan_ && block_ == 6 && argument(at, 0) == 0 && argument(at, 1) == 0)
            break;  // ours: see keepsOldMan_
        actions.moverAt(argument(at, 0), argument(at, 1));
        break;
    case 36:
        actions.putHeroAt(argument(at, 1));
        break;
    case 38:
        actions.setActorBehaviour(argument(at, 0), argument(at, 1));
        break;
    case 39:
        actions.actorGoesTo(argument(at, 0), argument(at, 1));
        break;
    case 41:
        actions.actorAt(argument(at, 0), argument(at, 1));
        break;
    case 42:
        actions.fadeOut(argument(at, 1) / 2);
        return false;
    case 43:
        actions.flash(argument(at, 1), argument(at, 2));
        break;
    case 44:
        actions.shakeScreen(argument(at, 1) * 2, argument(at, 2));
        break;
    case 45:
        actions.setMoverState(argument(at, 0), argument(at, 1) ? 6 : 0);
        break;
    case 46:
        actions.keepWeapon();
        break;
    case 47:
        actions.weaponBack();
        break;
    case 48:
        actions.holdWeapon(argument(at, 1));
        break;
    case 49:
        actions.heroTakesObjectModel(argument(at, 1));
        break;
    case 50:
        actions.heroOwnModel();
        break;
    case 52:
        actions.actorAppears(argument(at, 0), argument(at, 1) != 0);
        break;
    case 53:
        actions.actorLeaves(argument(at, 0), argument(at, 1) != 0);
        break;
    case 3:  // wait (only its "still going?")
        break;
    case 4:
        actions.requestCamera(argument(at, 1));
        break;
    case 5:
        actions.leadHero(true);
        break;
    case 6:
        actions.leadHero(false);
        break;
    case 7:
        actions.holdHeroButtons((argument(at, 1) ? 1u : 0u) | (argument(at, 2) ? 2u : 0u) | (argument(at, 3) ? 4u : 0u));
        break;
    case 8:
        actions.walkHeroTo(argument(at, 1));
        break;
    case 9:
        actions.turnHeroTo(argument(at, 1), argument(at, 2));
        break;
    case 10:
        actions.playHeroAnimation(argument(at, 1), argument(at, 2) != 0);
        break;
    case 11:
        actions.setCinemaBands(argument(at, 1) != 0);
        break;
    case 12:
        // FUN_00417376: the game builds its picture again, the same; the
        // byte it turns on (DAT_00505718) is read nowhere else in the PC
        // game, so nothing is seen
        break;
    case 13:
        actions.playVoice(argument(at, 1));
        break;
    case 16:
        actions.showObject(argument(at, 0), argument(at, 1) != 0);
        break;
    case 17:
        actions.animateObject(argument(at, 0), argument(at, 1));
        break;
    case 20:
        actions.showThing(argument(at, 0), argument(at, 1));
        break;
    case 28:
        actions.setFlashlight(argument(at, 1) != 0);
        break;
    default:
        noteMissing(order);
        break;
    }
    return true;
}

// The second function of each pair: false once it is over (none: over at once)
bool RadioScene::stillGoing(Watcher& w, RadioActions& actions)
{
    switch (w.order) {
    case 3:
        return w.time < float(argument(w.arguments, 1));
    case 4:
        return actions.shownCamera() != argument(w.arguments, 1);
    case 8:
        return actions.heroWalking();
    case 9:
        return actions.heroTurning();
    case 10:
        return actions.heroAnimationPlaying();
    case 13:
        return actions.voicePlaying();
    case 17:
        return actions.objectAnimating(argument(w.arguments, 0));
    case 15:
        return actions.textBoxShown();
    case 32:
        return actions.moverAnimating(argument(w.arguments, 0), argument(w.arguments, 1));
    case 33:
        return actions.moverGoing(argument(w.arguments, 0));
    case 34:
        return actions.moverTurning(argument(w.arguments, 0));
    case 39:
        return actions.actorGoing(argument(w.arguments, 0));
    default:
        return false;
    }
}

void RadioScene::step(float milliseconds, RadioActions& actions, int& scriptAfter)
{
    scriptAfter = -1;
    if (!running_)
        return;
    // A block stopped while the scene goes to black (order 42) goes on
    if (paused_) {
        pauseLeft_ -= milliseconds;
        if (pauseLeft_ > 0)
            return;
        paused_ = false;
        runFrom(pausedAt_, actions);
    }
    std::vector<int> over;
    for (Watcher& w : watchers_) {
        if (w.order < 0)
            continue;
        w.time += milliseconds;
        if (!stillGoing(w, actions)) {
            over.push_back(w.block);
            w = Watcher();
        }
    }
    for (int block : over)
        startBlock(block, actions);
    // No watcher left: the scene is over
    if (!paused_ && std::none_of(std::begin(watchers_), std::end(watchers_), [](const Watcher& w) { return w.order >= 0; })) {
        scriptAfter = scriptAfter_;
        stop();
    }
}

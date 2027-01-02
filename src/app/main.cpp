// New Nightmare: Classic Reborn: the game, from its videos and title to the
// levels, with Direct3D 11, Direct3D 12 or Vulkan (Windows), Vulkan or OpenGL
// (Linux), Metal (macOS), Vulkan or OpenGL ES (Android; the launcher's
// screen comes first, in this same program: launcherMain.h).
//
//   NewNightmare.exe --data "<game folder>" [--renderer d3d11|d3d12|vulkan|opengl|metal]
//                    [--level N] [--camera N]
//   NewNightmare.exe --check-renderer [--renderer ...]   (without the game:
//                    draws a test picture, saves UserData/check.bmp, ends)
//
// Without --data it uses the folder it is started from if it has the game.
// The game's keys, as the player set them in the game (keys.bin; without it
// its own): arrows walk, turn and walk back (back twice quickly turns round),
// A runs, Space uses (the action of the zone the character is in: examine,
// the trapdoor...; it also answers a script's question, chosen with left and
// right, or closes its message), S turns the flashlight on and off. The
// character comes in where the game puts it, bumps into the walls of the
// level's collision map, and the camera changes by itself when it crosses
// the walls of the trigger map (their scripts ask for it); a script can take
// it to another level.
// The viewer's keys: a click puts the character on the floor there, Page
// Up/Down camera, Home/End level, F3 the background with the flashlight/all
// lit/all dark, C character (Carnby, Aline, none), N/B next/previous
// animation and K next action (idle, walk, run... with the weapon in hand)
// to look at them standing still, H left hand, G right hand or weapon, F
// highlight the foreground, Enter answers too, F2 next renderer, Esc back to the title (on the title: quit).
// The flashlight lights from the left hand; the character must hide behind the
// foreground.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include <SDL3/SDL_main.h> // Windows: SDL provides WinMain and calls main (Android: SDL's Java side)
#if defined(__ANDROID__)
#include "launcherMain.h"
#endif

#include "characterBrain.h"
#include "gameControls.h"
#include "gameFont.h"
#include "gameTexts.h"
#include "levelLogic.h"
#include "levelScripts.h"
#include "renderer.h"
#include "audio.h"
#include "playLog.h"
#include "userData.h"
#include "soundBanks.h"
#include "actorBrain.h"
#include "monsterBrains.h"
#include "npcTable.h"
#include "weaponTable.h"
#include "skeletonModel.h"
#include "viewPicture.h"
#include "viewScene.h"
#include "flashlight.h"
#include "ownTexts.h"
#include "titleMenu.h"
#include "inventoryScreen.h"
#include "mapScreen.h"
#include "puzzleView.h"
#include "bookReader.h"
#include "itemFile.h"
#include "discSet.h"
#include "languagePack.h"
#include "saveGame.h"
#include "settings.h"
#include "gameFolder.h"
#include "documentPicture.h"
#include "musicPlayer.h"
#include "movieList.h"
#include "video.h"
#include "radioScene.h"
#include "sceneSpeakers.h"
#include "customBackgrounds.h"
#include "customTextures.h"
#include "toolsMenu.h"
#include "pictureFile.h"
#include "texturePack.h"
#include "xaVoices.h"
#include "lipSync.h"
#include "handLight.h"
#include "particles.h"
#include "propertyAnimations.h"
#include "window.h"
#include "gamepad.h"
#include "touchControls.h"

namespace {

const char* kTitle = "New Nightmare: Classic Reborn";

// The pad's buttons for the actions of the game (ours, a modern layout): the
// directional pad as the arrows (the game's tank controls; the left stick
// moves freely, freeStick, or as the directional pad, s_classicStick), and
// the player's choice for A, B, X, Y, the shoulders and the triggers
// (settings' padActions, Controller Setup)
PadActions s_padActions = defaultPadActions();
// Ours (Controller Setup): the left stick walks and turns as the directional
// pad (settings' classicStick) instead of moving freely
bool s_classicStick = false;

// The action of a pad's button (kGameActions: none)
GameAction padButtonAction(PadButton b)
{
    switch (b) {
    case PadButton::Up: return kActionUp;
    case PadButton::Down: return kActionDown;
    case PadButton::Left: return kActionLeft;
    case PadButton::Right: return kActionRight;
    case PadButton::LeftStickUp: return s_classicStick ? kActionUp : kGameActions;
    case PadButton::LeftStickDown: return s_classicStick ? kActionDown : kGameActions;
    case PadButton::LeftStickLeft: return s_classicStick ? kActionLeft : kGameActions;
    case PadButton::LeftStickRight: return s_classicStick ? kActionRight : kGameActions;
    default: break;
    }
    const int k = int(b);
    if (k >= 0 && k < kPadMappedButtons && s_padActions[size_t(k)] >= 0 && s_padActions[size_t(k)] < kGameActions)
        return GameAction(s_padActions[size_t(k)]);
    return kGameActions;
}

// Whether one of the action's keys (or its pad's buttons) is held now
bool controlHeld(const GameControls& controls, GameAction action)
{
    for (int code : controls[action])
        if (code != kNoKey && keyHeld(code))
            return true;
    for (int k = 0; k <= int(PadButton::LeftStickRight); k++)
        if (padButtonAction(PadButton(k)) == action && padHeld(PadButton(k)))
            return true;
    return false;
}

// The pad's buttons pressed this frame as the keys of their actions (the
// first key of each): the menus and the game read them as keys. Start is Esc
// (the pause), Back our tools menu (F1, as in Alone in the Dark: Classic Reborn),
// and in the menus A is Enter, B Esc and the left stick the arrows
void padPresses(const GameControls& controls, bool inMenu, std::vector<int>& codes, std::vector<KeyPress>& keys)
{
    auto keyOf = [&](GameAction action) {
        for (int code : controls[action])
            if (code != kNoKey)
                return code;
        return int(kNoKey);
    };
    for (PadButton b : takePadPresses()) {
        if (b == PadButton::Start) {
            keys.push_back(KeyPress::Quit);
            continue;
        }
        if (b == PadButton::Back) {
            keys.push_back(KeyPress::Tools);
            continue;
        }
        if (inMenu) {
            if (b == PadButton::South) {
                keys.push_back(KeyPress::Confirm);
                continue;
            }
            if (b == PadButton::East) {
                keys.push_back(KeyPress::Quit);
                continue;
            }
            const GameAction stick = b == PadButton::LeftStickUp     ? kActionUp
                                     : b == PadButton::LeftStickDown ? kActionDown
                                     : b == PadButton::LeftStickLeft ? kActionLeft
                                     : b == PadButton::LeftStickRight ? kActionRight
                                                                      : kGameActions;
            if (stick != kGameActions) {
                if (keyOf(stick) != kNoKey)
                    codes.push_back(keyOf(stick));
                continue;
            }
        }
        const GameAction action = padButtonAction(b);
        if (action != kGameActions && keyOf(action) != kNoKey)
            codes.push_back(keyOf(action));
    }
}

// How long the lightning's flash lasts (FUN_00423059: 100 ms)
constexpr int kFlashMilliseconds = 100;

// Free look (its key or the left mouse button, standing): how far the
// flashlight turns (radians) and how fast with the arrows (radians a second)
constexpr float kLookSideways = 1.2f, kLookUp = 0.5f, kLookDown = 0.8f;
constexpr float kLookSpeed = 1.6f;

// How the background is shown: lit by the flashlight as in the game, all
// lit, all dark
enum class LightMode { Flashlight, Lit, Dark };

const char* lightModeName(LightMode mode)
{
    switch (mode) {
    case LightMode::Flashlight: return "flashlight";
    case LightMode::Lit: return "lit";
    default: return "dark";
    }
}

// A part a character holds at a wrist (a hand, a hand with a weapon), and for
// the right hand the animations of each action with it
struct HeldPart {
    std::string name;
    SkeletonModel model;
    std::vector<std::array<int16_t, 10>> actions;
    std::array<int, 7> soundSlots{ -1, -1, -1, -1, -1, -1, -1 };  // weapons: slots of its bank (loadWeaponSounds)
    // How many of systems are of its pairs 0 to 3 (let out at the muzzle); the
    // rest, of its pairs 4 to 7, the lightning lets out where its bolts land
    size_t muzzleSystems = 0;
    HandLight light;  // left hands: its flashlight's flare (HAND chunk)
    // Weapons: the flash at the muzzle shown as it fires, and its smoke
    // (loadWeaponEffects)
    SkeletonModel flash;
    bool hasFlash = false;
    std::vector<ParticleSystem> systems;
    std::vector<int> systemSlots;  // the pair (0 to 7) of each of systems
    int weaponClass = -1;  // loadWeaponClass
    // What it throws (loadWeaponProjectile): its model and its systems (the
    // ones as it flies, then the ones as it blows up)
    bool hasProjectile = false;
    SkeletonModel projectile;
    WeaponProjectile projectileInfo;
    std::vector<ParticleSystem> trailSystems, blastSystems;
    // Weapons: the property animations of its bank, and the ones its pairs of
    // kind 3 play on its light (0 to 3: at the muzzle as it fires; 4 to 7:
    // the lightning's, where its bolts land)
    std::vector<PropertyAnimation> lightAnimations;
    std::vector<int> muzzleLights, boltLights;
};

// The actions ("bases") of the character's brain (FUN_00436236), by the
// buttons that lead to them: probable names, not checked in the game
const char* const kActionNames[] = { "idle", "walk", "run", "button 0x80", "aim", "shoot", "turn", "walk aiming",
                                     "shoot walking", "walk back", "walk back aiming", "shoot walking back",
                                     "half-turn", "half-turn aiming", "base 14", "reload?", "base 16" };

// A character the viewer can show, with the hands it can hold
struct Character {
    const char* name;
    const char* file;  // its data in each level: Carnby01, Aline01
    SkeletonModel model;
    std::vector<HeldPart> leftHands, rightHands;
    size_t leftHand = 0, rightHand = 0;  // leftHands.size(), rightHands.size(): none
    std::vector<WeaponCharacteristics> weapons;  // cweap.csv, aweap.csv
};

struct Viewer {
    std::string data;
    std::vector<int> levels;
    size_t levelIndex = 0;
    std::vector<int> cameras;
    size_t cameraIndex = 0;
    // The level's mark for the blue lens (+0x1C, function 199): the level and
    // camera it was asked for with (-1 none); with the hero holding the lens,
    // that camera's files are N + 30 (loadCamera, 0x44C1AD)
    int lensLevel = -1, lensCamera = -1;
    LightMode light = LightMode::Flashlight;
    bool shown = false;
    ViewScene scene;
    bool sceneShown = false;
    // Ours (Video's 16:9): the picture shown is the camera's (else a picture
    // on the whole screen: the inventory, a book, a puzzle, a video), or some
    // picture at all since the title; the row of the camera's picture in the
    // middle of a wide window (-1: none yet, jump to the hero) and the camera
    // it was for
    bool pictureIsCamera = false;
    bool pictureShown = false;
    float wideCenter = -1.0f;
    int wideCamera = -1;
    // The height of the video's own picture (in the middle of the 640 x 480)
    int movieHeight = 0;
    bool highlight = false;
    // The window's title tells what is shown (level, camera, animation...):
    // only when started on a level to test it (--level)
    bool testTitle = false;
    bool allActors = false;  // J: every actor made to appear
    std::array<NpcCharacteristics, kNpcKinds> npcs;  // NpcCarac.csv: life of the monsters...
    // Sound: the banks of the game (read from alone4.exe), the samples of the
    // slots of the level's bank (-1: none) and the voice of each handle the
    // scripts were given
    SoundBanks soundBanks;
    std::vector<int> levelSounds;
    std::string levelSoundBank;  // its name in the sound banks ("levels\\5\\aline01.")
    std::map<int32_t, int> soundVoices;
    std::map<std::string, int> loadedSounds;  // samples by name (loaded once)
    MusicPlayer music;  // the music and the ambient sounds of the scripts (midi\\)
    size_t soundTried = 0;  // P: the slot played last
    std::vector<Character> characters;
    size_t character = 0;  // characters.size(): none
    // The logic of the level for the chosen character (collision map, where
    // it comes in) and the character led with the keys, in the world
    LevelLogic logic;
    bool logicLoaded = false;
    // The models of the level's bank (of the file the logic came from): the
    // things of the level are drawn with them
    std::vector<SkeletonModel> levelModels;
    // The bank's table the effects ask their models by (loadEffectModels)
    std::vector<int> effectModels;
    // Its scripts, and where the character's last step ended (at the height
    // of the trigger walls) to see which walls the next one crosses
    LevelScripts scripts;
    float stepFrom[3] = {};
    bool stepKnown = false;
    // The zones of the trigger map the character is in, in the order it went
    // in, and the one whose action the action button does (-1: none)
    std::vector<bool> inZone;
    std::vector<int> zonesIn;
    int actionZone = -1;
    int fromLevel = -1;     // the level left last: it chooses the way in
    int chosenAnswer = 0;   // of the question of a script on the screen
    GameFont font;
    // The screens before playing (title, choosing the hero) and whether the
    // game's menu files were found
    TitleMenu menu;
    bool menuLoaded = false;
    std::map<int, ItemInfo> items;  // the texts of the items, read once (item\IT3D_N)
    std::string notice;             // what the game says ("You take..."), until closed
    // The game's text box shown (its letters come one a frame of 30 a
    // second) and the subtitles' letters shown
    GameTextBox textBox;
    std::string textBoxOf;          // the text it was opened for
    float textClock = 0;
    std::string subtitleOf;
    size_t subtitleShown = 0;
    // The quick save (F5, FUN_0044ebdb): its messages from alone4.exe, the
    // one shown and when it was saved (not again within 6 s; the message
    // goes after 5 s)
    std::vector<std::string> amuletMessages;
    // What the scripts made the music play, kept with a saved game
    std::vector<std::string> musicFiles;
    std::vector<SavedMusicChannel> musicChannels;
    // The bank of each file of midi\ read and the names of its sequences
    // (musicFileBank)
    std::map<std::string, std::pair<int, std::vector<std::string>>> musicFileBanks;
    std::string quickSaveMessage;
    uint64_t quickSavedAt = 0;
    bool quickSavedOnce = false;
    // The full-screen picture a script shows (functions 8, 63): its name
    // once on the screen, and since when
    std::string documentShown;
    uint64_t documentSince = 0;
    bool documentLetGo = false;    // its buttons were let go since it opened (FUN_004a456b)
    bool documentHadText = false;  // a held picture had its message shown
    // The puzzle screen a script opened (functions 104, 113): open while
    // puzzleShown, the buttons held the frame before, its picture
    PuzzleView puzzle;
    bool puzzleShown = false;
    // A document of the inventory shown as a puzzle screen (the dictaphone:
    // its row of table 2 has the mark, FUN_00447cb1 -> FUN_00473a1a with 0);
    // empty when none. Closing it goes back to the inventory
    std::string inventoryPuzzle;
    uint32_t puzzleHeld = 0;
    uint64_t puzzleLast = 0;
    std::vector<uint32_t> puzzlePicture;
    // The videos (MOVIES.TXT), the ones still to play in turn (number, and
    // whether a key may skip it), what comes after them, and the one playing
    std::map<int, std::string> movies;
    std::vector<std::pair<int, bool>> movieQueue;
    enum class AfterMovies { Nothing, Title, ChooseHero, Script, NewGame } afterMovies = AfterMovies::Nothing;
    bool moviePlaying = false;
    uint64_t movieSince = 0;
    std::vector<uint32_t> movieFrame;  // 640 x 480, the picture in the middle
    // The hero led by the scripts or a scene of the radio (its state 3,
    // FUN_00437d10): the buttons held for it, an animation to play to its end
    // (an identifier), a marked place to walk to (passed when the way from
    // where it started turns back) and a turn to face one
    bool heroLed = false;
    // Its state 2 (function 78, FUN_00437cf8): left as it is, nothing moves it
    bool heroHeld = false;
    // The actor holding the hero in its state 0x12 (+0x358; -1 none)
    int heldBy = -1;
    // The behaviour of each actor last written in the play log
    std::vector<int> actorBehaviourLogged;
    std::vector<int> actorAnimationLogged;  // the animation of each actor last written in the play log
    std::vector<std::string> objectLogged;  // what each object with a model was, last written in the play log
    uint32_t ledButtons = 0;
    int ledAnimation = -1;
    bool ledWalls = true;  // whether the walls stop its moves (placeHero)
    bool ledFloor = true;  // whether the floor holds it (else it goes up and down as it moves)
    // The hero on the line between two marked places (function 76,
    // FUN_00437870: ladders, ledges): its animations, the buttons that move
    // it on and back, how long the line is and where on it the hero is (cm)
    bool onPath = false;
    int pathFrom = -1, pathTo = -1, pathIdle = 0, pathForward = 0, pathBack = 0;
    uint32_t pathForwardMask = 0, pathBackMask = 0;
    float pathLength = 0, pathAt = 0;
    // The hero drawn with the model of an object (scene orders 49, 50,
    // FUN_00438410): the object, its own body playing the hero's animation,
    // whether it is given back, and the milliseconds since (both are drawn
    // for 2 s)
    int heroObject = -1;
    CharacterMover heroObjectBody;
    bool heroObjectBack = false;
    float heroObjectClock = 0;
    int keptWeapon = -1;  // the right hand kept by order 46 (-1: none)
    // The fade of the scene (FUN_004231a5), the screen shaken (FUN_004227df:
    // so many pixels, for so many milliseconds) and the cinema bands
    // (FUN_0043c908: coming in or going out 3 pixels a frame of 60 a second,
    // up to 40)
    bool fadeOn = false, fadeBlack = true;
    int fadeFrom = 0, fadeTo = 0;
    float fadeTime = 0, fadeDuration = 0;
    // The game waits for the fade to black of scripts' function 16: only it
    // is drawn (FUN_00419571)
    bool fadeWaiting = false;
    // After the fade of a scene's order 42 (FUN_00419571, which the game
    // waits for), the screen stays black and the hero as it is until the
    // scene went on: 1 its next step to come, 2 it ended there and its script
    // has a frame to act (the next level of cs\\a104_001, Aline taken). The
    // game runs the scene before the hero and the picture of a frame
    // (FUN_0044da0a), so it never draws the room again in between
    int sceneFadeHold = 0;
    // A script's video has just ended: black for a few frames, until its
    // script goes on, and if the script then fades to black (function 16),
    // black all along (ours: the game shows the scene again, with the hero
    // where it was before the video, while it fades). Frames left
    int blackAfterMovie = 0;
    // It ended: no button counts until the scripts went on (the game goes on
    // with the script at once, in the same call)
    bool fadeWaitEnded = false;
    int shakeAmplitude = 0;
    float shakeLeft = 0;
    bool bandsOn = false;
    // The play log (UserData\play.log): what was written last, to note
    // only the changes, and where the hero was the frame before
    std::string playLogState;
    float playLogAt[3] = {};
    float bands = 0;
    // The game's input this frame (ScriptWorld::inputBits): held and pressed
    uint32_t inputHeld = 0, inputPressed = 0;
    // The game ended by a script (function 17: -1 none)
    int endGameAsked = -1;
    bool gameOver = false;  // the picture \DOC\GAMEOVER asked for, then the title
    int walkMarker = -1;
    float walkFrom[3] = {};
    bool turning = false;
    float turnTo = 0, turnTime = 0, turnDuration = 0;
    // The marked place it turns to (or away from): at the end of the turn it
    // faces it from where it is then (FUN_00438147, +0x3C8, +0x3D4)
    int turnMarker = -1;
    bool turnAway = false;
    // The scenes of the radio (radio\N) and their voices (xa\, Xa.txt): the
    // sample of each voice once read, and the one playing
    RadioScene radio;
    // Our tools menu (F1): open, its chosen row, the export of the backgrounds
    bool toolsOpen = false;
    bool touchDrawn = false;  // the pad of a touch screen is on our menus' layer
    int toolsRow = 0;
    // The boss life bar (ours, addBossLifeBar): the actor it shows, how full
    // it is drawn (it rises bit by bit to the life, as a loading bar), the
    // piece just lost (it follows the life down slowly) and when it was drawn
    const LevelActor* bossBarActor = nullptr;
    float bossBarShown = 0, bossBarLost = 0;
    uint64_t bossBarTime = 0, bossBarSeen = 0;  // when drawn; when its actor was last found
    bool toolsMouseHeld = true;  // the left button, to see it let go
    float toolsMouseX = 0, toolsMouseY = 0;  // where the mouse was: it chooses only when it moves
    BackgroundExport backgroundExport;
    TextureExport textureExport;
    XaVoices voices;
    std::map<int, int> voiceSounds;
    int voiceHandle = -1;
    // Who says the voice playing ('C' Carnby, 'A' Aline, 0 someone else) and
    // its sound; how the mouth moves along each sound (lipSync.h)
    char voiceSpeaker = 0;
    int voiceSound = -1;
    std::map<int, MouthTrack> mouthTracks;
    // The jaws made for the models with a face of the game's people (the
    // hero, the characters of the scenes), made once for each model
    struct MadeJaw {
        size_t vertices = 0;
        JawRig rig;
    };
    std::map<const SkeletonModel*, MadeJaw> jaws;
    // Who says the voice playing when a scene plays it: -2 not decided yet,
    // -1 nobody seen, 0 the hero, 1 + k the scene's character k,
    // kSceneThingSpeaker + k the level's thing k (a person sitting...;
    // sceneSpeaker)
    bool voiceOfScene = false;
    int speaker = -1, lastSpeaker = -1;
    // What the scene ordered and when (its frame: the orders of a block run
    // in the same one): the voice, and the last animation of the hero, of a
    // character of the scene and of a thing of the level (mover: which one)
    struct SceneCue {
        uint64_t frame = 0;
        int mover = -1;
        int animation = -1;
    };
    uint64_t sceneFrame = 1, voiceFrame = 0;
    SceneCue heroCue, moverCue, objectCue;
    std::map<int, float> voicePitches;  // of each sound (soundPitch)
    uint64_t menuShownAt = 0;    // when its screen was shown (it fades in)
    bool menuClicking = false;   // the left button was held the frame before
    bool menuRightClicking = false;  // and the right one
    uint64_t titleIdleSince = 0;     // the last key or move of the mouse on the title
    bool useBlocked = false;      // the use key still held from a menu: ignored until let go
    float menuMouse[2] = { -1, -1 };  // where the mouse was last still (on the desktop)
    GameControls gameKeys = defaultGameControls();  // the player's keys (ours, or the game's keys.bin)
    GameSettings settings;  // the options (UserData\settings.ini)
    // The game's inventory screen, and the items it shows in 3D (the weapon
    // held, turning under the portrait; the item looked at)
    InventoryScreen inventory;
    MapScreen map;          // the game's map (M), over the game that waits
    int mapMovingVoice = -1;  // its sound while the plan moves
    uint64_t mapLastFrame = 0;  // when its last frame was
    bool mapOpening = false;    // its first frame (no time gone yet)
    struct ShownItem {
        int item = -1;
        SkeletonModel model;
        bool loaded = false;
    };
    ShownItem heldWeaponShown, examinedShown;
    // The item just taken (FUN_00457002, FUN_0045767e): its model in front of
    // the camera while "You take..." is shown, coming near and turning
    ShownItem pickupShown;
    bool pickupOn = false;
    float pickupClock = 0;  // milliseconds since it was taken
    float heldWeaponTurn = 0;
    float examineYaw = 0, examinePitch = 0, examineZoom = 1;
    const SkeletonModel* inventoryTextures = nullptr;  // whose textures the renderer has
    BookReader book;  // a book or the notebook being read, from the inventory
    bool bookFromScript = false;  // opened by a script (function 111): closing it goes back to the game
    int creditsSound = -2;  // Dialog\Copeland.wav, loaded the first time (-1: missing)
    int creditsVoice = -1;
    bool flashlightOn = true;  // the game's flashlight (its key turns it on and off)
    // The flashlight as it was when a radio scene started: on again at its
    // end (ours: the game's radio scenes turn it off and leave it so)
    bool flashlightBeforeRadio = false;
    bool radioSceneOfRadio = false;
    std::string sceneName;  // of the scene playing ("cs\c201_008"; who says its voices)
    // Free look: how far the flashlight is turned from where the character
    // looks (radians: to its left, up), and the mouse when it started
    float lookYaw = 0, lookPitch = 0;
    bool mouseLooking = false;
    float mouseFrom[2] = {};
    // The beam, in the world: from the flashlight in the left hand
    bool beamOn = false;
    float beamPlace[3] = {}, beamAim[3] = {};
    float beamLens[3] = {};  // ours: the lamp's lens (the beam in the air starts there)
    // Its reach and cone and its colour, by the hand that holds it (the blue
    // lens: farther and blue; the metal cover: narrow; FUN_0044948d)
    FlashlightShape beamShape;
    float beamColour[3] = { 1, 1, 1 };
    // The flare of the flashlight seen from the camera (FUN_00414fa9), and
    // the hand whose pictures the renderer has
    std::vector<OverlayRect> flareRects;
    const HandLight* flareHand = nullptr;
    // The particle systems of the level (its bank), an emitter for each thing
    // of the level with how long it is shown (+0x34 of the game's object:
    // -1 always, 0 not), the rain (its emitter, on, and where its drops are
    // let out: a square in front of the camera, FUN_00415e9c) and the flash
    // of lightning over the scene (FUN_00423059)
    std::vector<ParticleSystem> particleSystems;
    std::vector<ParticleEmitter> thingEmitters;
    // The held weapon's smoke (its systems are after the level's, from
    // weaponSystemsAt), let out at its muzzle as it fires; the flash shown so
    // many milliseconds more
    std::map<const HeldPart*, size_t> weaponSystemsAt;
    // What the weapons threw (GE_Projectile: the rocket FUN_0045f8a5, the
    // grenade FUN_0045ede3): state 1 flying, 2 lying (a grenade against a
    // wall), 3 blowing up, 4 its smoke going on; its clock (+0x6C), place
    // (+0x38), way (cm a millisecond), and its systems: the ones as it flies
    // (+0x10..) and as it blows up (+0x20..), in particleSystems from
    // projectileSystemsAt of its weapon
    struct Projectile {
        const HeldPart* part = nullptr;
        int state = 0, time = 0;
        float place[3] = {}, way[3] = {};
        // Its axes as thrown, kept all its flight (+0x44, FUN_0045e893):
        // row k the world's k of its way ahead, up and side
        float frame[9] = { 1, 0, 0, 0, 0, 1, 0, -1, 0 };
        bool grenade = false;
        int damage = 0, weapon = 0, impact = 0, flyingVoice = -1;
        std::vector<ParticleEmitter> trail, blast;
        PropertyPlayer lightPlayer;  // its light (pairs of kind 3)
        LightLook lightLook;
    };
    std::vector<Projectile> projectiles;
    std::map<const HeldPart*, size_t> projectileSystemsAt;
    // The photopulser charging (GE_PulsarWeapon +0x40 at 1, FUN_0046c968):
    // for how long, and its sound going round (+0x98)
    bool charging = false;
    int chargeTime = 0;
    // The lightning's bolts this frame: the aim heights of the actors it
    // reaches (up to three; GE_LightningWeapon +0xBC)
    std::vector<std::array<float, 3>> bolts;
    std::vector<ParticleEmitter> weaponEmitters;
    const HeldPart* weaponEmittersOf = nullptr;
    // The lightning's sparks where its bolts land: its systems past
    // muzzleSystems, once for each of its three bolts (GE_LightningWeapon +0x80)
    std::vector<ParticleEmitter> boltEmitters;
    // The lightning's sound going round while it reaches no one (+0x12, its
    // +0xD0)
    int boltMissLoop = -1;
    float muzzle[3] = {};
    float muzzleFrame[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };  // findMuzzle: the axes of the weapon's systems
    int muzzleFlash = 0;
    // The left stick (freeStick): the camera it is seen from while held
    bool stickHeld = false;
    ViewScene stickScene;
    bool gameOverShown = false;
    // The hero's own light (on with the flashlight): where it is in the world
    float heroLight[3] = {};
    bool heroLightOn = false;
    std::vector<int> thingShown;
    // The lights of the list +0x3C8 (LevelOther): how each looks and its
    // animation (FUN_0044f99f)
    struct OtherLight {
        PropertyPlayer player;
        LightLook look;
        int starts = 0;
    };
    std::vector<OtherLight> otherLights;
    // The level's property animations, and for each actor its effects
    // (FUN_004541e2): an emitter for each slot with a particle system (let
    // out from its bone 1, FUN_00454472), the animation playing on its model
    // and how its model looks
    std::vector<PropertyAnimation> propertyAnimations;
    struct ActorEffects {
        std::vector<ParticleEmitter> emitters;  // 24, by slot (no system: none)
        PropertyPlayer player;
        ModelLook look;
        ActorPresence was = ActorPresence::Away;  // the frame before: dying starts its group 4
        bool wasShown = false;                    // the frame before: shown again, its look starts anew
        // The light a PHOTOSAURE, OPHTALMICIDE, ALAN or OBED leaves as it
        // dies (FUN_00459347, FUN_00459405): the effects' model 5 or 6 of the
        // level's bank (effectModel) at its bone 1, its animation 0 once, with a property animation;
        // then hidden
        bool flashShown = false;
        int flashModel = 5;
        float flashTime = 0;
        float flashPlace[3] = {}, flashHeading = 0;
        PropertyPlayer flashPlayer;
        ModelLook flashLook;
        // The light its effects of kind 3 drive (a light of the actor), at its
        // aim height
        PropertyPlayer lightPlayer;
        LightLook lightLook;
        // A PHOCOMELE's splashes where its bones meet the water (FUN_0045c8d4,
        // FUN_0045ca7f): the level's +0x3F3, and +0x3F5 as it thrashes
        // (the HYBRIDEs too, two of them, in a level with splashes:
        // FUN_00441216, FUN_00441381)
        ParticleEmitter splashes[3], thrashes[3];
        // HOWARD's eyes (FUN_0043c356, FUN_0043f51c)
        ParticleEmitter eyes[2];
        // The TRICERAPTOR's ray while its sound goes round (+0x2B1;
        // FUN_00467f03, FUN_00468004): the effects' model 7 of the bank stretched
        // from its mouth to the hero (the game's drawn thing of type 0xC,
        // FUN_00429028), its animation 0 going on
        bool rayShown = false;
        float rayTime = 0;
        float rayFrom[3] = {}, rayTo[3] = {};
    };
    // A light a weapon's animation drives (the holder of kind 3 that
    // GE_Weapon makes at +0x10, FUN_00416a87(3)): the one at the muzzle as it
    // fires, and one for each of the lightning's bolts (+0x74)
    struct WeaponLight {
        PropertyPlayer player;
        LightLook look;
        float place[3] = {};
    };
    WeaponLight muzzleLight;
    std::array<WeaponLight, 3> boltLights;
    std::vector<ActorEffects> actorEffects;
    // The parts of each object of the level with a model (flag 0x80): an
    // emitter for each part (no system: none) and how the property
    // animations of its parts leave its model
    struct ObjectParts {
        std::vector<ParticleEmitter> emitters;  // 4
        PropertyPlayer players[4];
        ModelLook look;
        int loggedLook = 1;  // its look last written in the play log (1: seen, solid)
    };
    std::vector<ObjectParts> objectParts;
    ParticleEmitter rain;
    bool rainOn = false, rainFresh = true;
    // The hero in the water (FUN_0043a655): three splashes where its bones
    // meet the water's surface and a ring at its hips when none does; the
    // surface's height (function 44 of the scripts: its point + 2)
    ParticleEmitter heroSplashes[3], heroRing;
    // The hero's blood (FUN_0043acda): let out at its bone 3 when a blow
    // reaches it (bleeds: on the next frame, when its bones are known)
    ParticleEmitter heroBlood;
    bool heroBleeds = false;
    float waterHeight = 2.0f;
    float lastHeroPlace[3] = {};
    float rainBox[3] = {};
    int flashLeft = 0;
    int flashDuration = kFlashMilliseconds;  // what it fades over (+0x7EC, FUN_004227df)
    float flashStrength = 0;
    // Where each system's texture is in the glows' image (pixels: x, y)
    std::vector<std::array<int, 2>> systemPlaces;
    // The glint of the items to take (the level's "BLINK" texture, FUN_004155b8),
    // where it is in the image of the glows, and its clock (milliseconds)
    FlarePicture blink;
    std::array<int, 2> blinkPlace = { -1, -1 };
    float blinkClock = 0;
    // The beat of the life bar of the aiming screen (FUN_00414422)
    // A weapon that fires on and on firing (the plasma and lightning ones,
    // +0x40 at 2): its clock and the moment of its next bullets (+0x78/+0x7C,
    // +0xC8/+0xCC) and its sound going round (+0xE, its +0x80)
    bool steadyFiring = false;
    int fireTime = 0, fireNext = 0, fireLoop = -1;
    int lifeBeat = 0;
    // The title's logo in 3D (menu\menu2's model: the letters drawn out
    // backwards, shafts of light), turned slowly (FUN_0047b69b)
    SkeletonModel titleLogo;
    bool titleLogoLoaded = false;
    float titleLogoPhase = 0;
    // The left hand held before an animation took the radio out (event 0x66
    // with 2, FUN_004497bd; -1: none)
    int savedLeftHand = -1;
    // The models whose textures the renderer has, in its order
    // (showViewerTextures): when the list changes (a hand changed by an
    // animation or a scene) they are given again
    std::vector<const SkeletonModel*> texturedModels;
    // Whether the camera shown has the level's lights on (its view_NNB): a
    // switch of the lights (function 35) shows it again (FUN_0044BD50)
    bool shownLightsOn = false;
    // The actor aimed at the frame before (DAT_00505C10; -1 none): a new one
    // sounds
    int lastAimed = -1;
    size_t missingShown = 0;  // functions of the scripts not done, in the title
    CharacterMover mover;
    CharacterControls controls;
    bool placed = false;
    // Or an animation looked at standing still (N, B, K) until the arrows
    // are used again
    bool still = false;
    size_t animation = 0;  // of the character
    size_t action = 0;     // the last chosen with K (kActionNames)
    bool byAction = false; // the animation was chosen by action
    uint64_t animationStart = 0;  // milliseconds() when it started
};

// The bullets in the clip of one of the hero's weapons: kept in the
// inventory, as the game does (FUN_00448d31), so the inventory, the aiming
// screen and the shots all see the same
int& clipOf(Viewer& v, const WeaponCharacteristics& w)
{
    return v.scripts.state().inventory.clips[w.number];
}

int clipOf(const Viewer& v, const WeaponCharacteristics& w)
{
    const std::map<int, int>& clips = v.scripts.state().inventory.clips;
    const auto found = clips.find(w.number);
    return found != clips.end() ? found->second : 0;
}

int currentLevel(const Viewer& v)
{
    return v.levels[v.levelIndex];
}

// A line of the play log (UserData\play.log) with the time, the level, the
// camera and where the hero is, to know where something happened
// The model of the level's bank an effect asks by its number (FUN_00421c0b:
// the bank's table of effects' models); null if none
const SkeletonModel* effectModel(const Viewer& v, int number)
{
    if (number < 0 || size_t(number) >= v.effectModels.size())
        return nullptr;
    const int model = v.effectModels[size_t(number)];
    return model >= 0 && size_t(model) < v.levelModels.size() ? &v.levelModels[size_t(model)] : nullptr;
}

// Ours (16:9, showWideView): the hero's middle above the feet, how far ahead
// the beam is looked at and how much of it counts, the band in the middle
// (rows of the 640 x 480 above and below its middle) where the view stays
// still, and how fast it follows (milliseconds)
constexpr float kWideHeroMiddle = 90.0f;
constexpr float kWideHeroHead = 185.0f;  // the top of the head above the feet
constexpr float kWideMargin = 12.0f;     // rows kept above the head and under the feet
constexpr float kWideBeamLook = 300.0f;
constexpr float kWideBeamShare = 0.3f;
constexpr float kWideBand = 50.0f;
constexpr float kWideFollow = 250.0f;
constexpr float kWideCatch = 120.0f;   // after the hero when he would be out of it

void playLog(const Viewer& v, const std::string& what)
{
    char line[256];
    const int camera = v.cameras.empty() ? -1 : v.cameras[v.cameraIndex];
    std::snprintf(line, sizeof(line), "%8.1f s  level %d camera %d  hero %.0f,%.0f,%.0f  ", double(milliseconds()) / 1000.0,
                  v.levels.empty() ? -1 : currentLevel(v), camera, double(v.mover.x), double(v.mover.y), double(v.mover.z));
    playLogLine(line + what);
}

// What changed since the last frame, in the play log
// (the level and camera, the bands, the hero led or held by the game, a scene of the
// radio, a video, a picture, a question or a message, the life, and whether
// the hero moves)
void logChanges(Viewer& v)
{
    const float moved = std::hypot(v.mover.x - v.playLogAt[0], v.mover.y - v.playLogAt[1]);
    v.playLogAt[0] = v.mover.x;
    v.playLogAt[1] = v.mover.y;
    v.playLogAt[2] = v.mover.z;
    std::string state;
    state += v.bandsOn ? "bands " : "";
    state += v.heroLed ? "led(buttons " + std::to_string(v.ledButtons) + ") " : "";
    state += v.heroHeld ? "held " : "";
    state += v.mover.state == CharacterState::Held ? "grabbed " : "";
    // The hero's state while it holds its weapon up (aiming, shooting...)
    state += aimingState(v.mover.state) ? std::string(characterStateName(v.mover.state)) + " " : "";
    state += (v.inputHeld & 0x100u) ? "aim-key " : "";
    state += v.radio.running() ? "radio-scene " : "";
    state += v.scripts.movie() >= 0 ? "video " + std::to_string(v.scripts.movie()) + " " : "";
    state += v.scripts.document() ? "picture " + v.scripts.document()->name + " " : "";
    state += v.scripts.question() ? "question " : "";
    state += v.scripts.message() ? "message " : "";
    state += moved > 0.5f && moved < 500.0f ? "moving " : "";
    state += "life " + std::to_string(v.scripts.state().life);
    const int camera = v.cameras.empty() ? -1 : v.cameras[v.cameraIndex];
    const std::string where = std::to_string(v.levels.empty() ? -1 : currentLevel(v)) + "/" + std::to_string(camera);
    if (where + state != v.playLogState) {
        v.playLogState = where + state;
        playLog(v, state);
    }
    // The objects of the level with a model, as they are shown, hidden or
    // animated (a scripted creature is one: object 4 of level 21)
    if (v.objectLogged.size() != v.logic.objects.size())
        v.objectLogged.assign(v.logic.objects.size(), "");
    for (size_t k = 0; k < v.logic.objects.size(); k++) {
        const LevelObject& o = v.logic.objects[k];
        if (o.model < 0)
            continue;
        const std::string now = std::string(o.visible ? "shown" : "hidden") + " model " + std::to_string(o.model)
                                + " animation " + std::to_string(o.animation) + (o.animating ? " playing" : "")
                                + " parts " + (o.partTime[0] != 0 ? "on" : "off") + "/" + (o.partTime[1] != 0 ? "on" : "off")
                                + " value " + std::to_string(o.modelValue);
        if (now != v.objectLogged[k]) {
            v.objectLogged[k] = now;
            char at[96];
            std::snprintf(at, sizeof(at), " at %.0f,%.0f,%.0f turned %.2f,%.2f,%.2f", double(o.place[0]),
                          double(o.place[1]), double(o.place[2]), double(o.angles[0]), double(o.angles[1]),
                          double(o.angles[2]));
            if (o.visible || o.animating)
                playLog(v, "object " + std::to_string(k) + " " + now + at);
        }
    }
    // Where the hero is drawn in the 640 x 480 picture, a while after each
    // change of camera (to compare a scene's framing with the original's)
    static std::string seenAt;
    static uint64_t since = 0;
    if (where != seenAt) {
        seenAt = where;
        since = milliseconds();
    } else if (since != 0 && milliseconds() - since > 1500 && v.sceneShown && v.scene.focal > 0) {
        since = 0;
        const float feet[3] = { v.mover.x, v.mover.y, v.mover.z };
        float c[3];
        worldToCamera(v.scene, feet, c);
        if (c[1] > 1.0f)
            playLog(v, "hero seen at " + std::to_string(int(v.scene.focal * c[0] / c[1] + 320)) + ","
                           + std::to_string(int(240 - v.scene.focal * c[2] / c[1])) + " of 640x480 (camera at "
                           + std::to_string(int(v.scene.position[0])) + "," + std::to_string(int(v.scene.position[1])) + ")");
    }
}

// Frames slower than the 100 ms a frame may move the game: past it the game
// goes on in slow motion (the time beyond is lost)
struct SlowFrames {
    uint64_t since = 0;    // start of the 2 seconds counted
    int count = 0;         // frames over 100 ms in them
    uint64_t lost = 0;     // milliseconds the game did not move
    uint64_t slowest = 0;  // the longest frame
};

// Counts a frame and, every 2 seconds with at least two slow frames, writes
// in the play log how slow the game went (one alone is a loading, not slow
// motion)
void logSlowFrames(const Viewer& v, SlowFrames& s, uint64_t now, uint64_t frame)
{
    constexpr uint64_t kMostMoved = 100, kPeriod = 2000;
    if (s.since == 0)
        s.since = now;
    if (frame > kMostMoved) {
        s.count++;
        s.lost += frame - kMostMoved;
        s.slowest = std::max(s.slowest, frame);
    }
    if (now - s.since < kPeriod)
        return;
    if (s.count >= 2) {
        const uint64_t elapsed = now - s.since;
        const uint64_t speed = 100 * (elapsed - std::min(s.lost, elapsed)) / elapsed;
        playLog(v, "slow motion: the game at " + std::to_string(speed) + "% of its speed in "
                       + std::to_string(elapsed) + " ms (" + std::to_string(s.count) + " frames over "
                       + std::to_string(kMostMoved) + " ms, the slowest " + std::to_string(s.slowest) + " ms)");
    }
    s = SlowFrames{};
    s.since = now;
}

// Puts in the title what is shown: level, camera, light, character and
// animation (in development builds; players' builds only show the name)
void showTitle(const Viewer& v)
{
    if (!v.testTitle) {
        setWindowTitle(kTitle);
        return;
    }
    const int camera = v.cameras.empty() ? 0 : v.cameras[v.cameraIndex];
    char who[160] = "";
    if (v.character < v.characters.size()) {
        const SkeletonModel& model = v.characters[v.character].model;
        const Character& c = v.characters[v.character];
        auto partName = [](const std::vector<HeldPart>& parts, size_t chosen) {
            if (chosen >= parts.size())
                return std::string("none");
            const std::string& file = parts[chosen].name;
            return file.substr(file.find_last_of('/') + 1);
        };
        char action[48] = "";
        int animation = int(v.animation);
        if (!v.still) {
            std::snprintf(action, sizeof(action), " (%s%s)", characterStateName(v.mover.state),
                          v.heroLed ? ", led by the game" : "");
            animation = v.mover.animation;
        } else if (v.byAction)
            std::snprintf(action, sizeof(action), " (%s)", kActionNames[v.action]);
        std::snprintf(who, sizeof(who), " - %s, life %d, animation %d of %zu%s, %s + %s", c.name,
                      v.scripts.state().life, animation, model.animations.size(), action,
                      partName(c.leftHands, c.leftHand).c_str(), partName(c.rightHands, c.rightHand).c_str());
    }
    char scripts[64] = "";
    if (!v.scripts.missingFunctions().empty())
        std::snprintf(scripts, sizeof(scripts), " [scripts: %zu functions not done]",
                      v.scripts.missingFunctions().size());
    const size_t sounds = size_t(std::count_if(v.levelSounds.begin(), v.levelSounds.end(), [](int s) { return s >= 0; }));
    char title[512];
    std::snprintf(title, sizeof(title), "%s - level %d, camera %d (%s, %zu sounds)%s%s%s - %s, sound: %s", kTitle,
                  currentLevel(v), camera, lightModeName(v.light), sounds, who, v.shown ? "" : " [cannot be read]",
                  scripts, rendererName(), audioOutputName().c_str());
    setWindowTitle(title);
}

bool levelLit(const Viewer& v);

// The number of the hand the hero holds in the left (lefthand\<hero>\handN,
// the game's +0x1DF0; function 202), -1 none
int heroLeftHand(const Viewer& v)
{
    if (v.character >= v.characters.size())
        return -1;
    const Character& c = v.characters[v.character];
    if (c.leftHand >= c.leftHands.size())
        return -1;
    const std::string& name = c.leftHands[c.leftHand].name;
    const size_t at = name.rfind("hand");
    return at != std::string::npos ? std::atoi(name.c_str() + at + 4) : -1;
}

// Loads both pictures of the current camera (dark and lit) and updates the
// title. With the level's lights on, the dark one is the room with them on
// (view_NNB; loadCamera, 0x44C0CE), if the camera has it
void showCamera(Viewer& v)
{
    stopPadRumble();  // loadCamera stops the pad shaking (FUN_0043540e)
    ViewPicture dark, lit;
    const int shownCamera = v.cameras.empty() ? 0 : v.cameras[v.cameraIndex];
    v.scripts.setShownCamera(shownCamera);
    // Asked for with the lens's mark and the hero holding the blue lens
    // (hand 3): the files of camera N + 30, its scene and its pictures (the
    // level still calls it N; loadCamera, 0x44C1AD)
    const bool lens = v.lensLevel == currentLevel(v) && v.lensCamera == shownCamera && heroLeftHand(v) == 3;
    const int camera = shownCamera + (lens ? 30 : 0);
    if (lens)
        playLogLine("camera " + std::to_string(shownCamera) + " with the blue lens: files of " + std::to_string(camera));
    v.shownLightsOn = levelLit(v);
    const ViewLayer darkLayer =
        v.shownLightsOn && !v.cameras.empty()
                && loadViewPicture(v.data, currentLevel(v), camera, ViewLayer::LightsOn, dark)
            ? ViewLayer::LightsOn
            : ViewLayer::Dark;
    v.shown = !v.cameras.empty()
              && (darkLayer == ViewLayer::LightsOn
                  || loadViewPicture(v.data, currentLevel(v), camera, ViewLayer::Dark, dark))
              && loadViewPicture(v.data, currentLevel(v), camera, ViewLayer::Lit, lit);
    // The player's own files (ours: UserData\Backgrounds and \Masks), read
    // together
    CustomCamera custom;
    if (v.shown) {
        // Only with the HD backgrounds on (F1)
        if (v.settings.hdBackgrounds)
            custom = loadCustomCamera(currentLevel(v), camera, darkLayer);
        // Their pictures instead of the game's, at any size; both are given at
        // the size of the larger
        int darkWidth = kViewWidth, darkHeight = kViewHeight, litWidth = kViewWidth, litHeight = kViewHeight;
        std::string own;
        if (custom.darkWidth > 0) {
            dark.rgba = std::move(custom.dark);
            darkWidth = custom.darkWidth;
            darkHeight = custom.darkHeight;
            own += " " + backgroundName(currentLevel(v), camera, darkLayer);
        }
        if (custom.litWidth > 0) {
            lit.rgba = std::move(custom.lit);
            litWidth = custom.litWidth;
            litHeight = custom.litHeight;
            own += " " + backgroundName(currentLevel(v), camera, ViewLayer::Lit);
        }
        const int width = std::max(darkWidth, litWidth);
        const int height = std::max(darkHeight, litHeight);
        if (darkWidth != width || darkHeight != height)
            dark.rgba = resizePicture(dark.rgba, darkWidth, darkHeight, width, height);
        if (litWidth != width || litHeight != height)
            lit.rgba = resizePicture(lit.rgba, litWidth, litHeight, width, height);
        setPictures(width, height, dark.rgba.data(), lit.rgba.data());
        v.pictureIsCamera = v.pictureShown = true;
        if (!own.empty())
            playLogLine("custom background:" + own + " (" + std::to_string(width) + "x" + std::to_string(height) + ")");
    }

    // The scene and the foreground
    ViewSheet darkSheet;
    v.sceneShown = v.shown && loadViewScene(v.data, currentLevel(v), camera, v.scene)
                   && loadViewSheet(v.data, currentLevel(v), camera, darkLayer, darkSheet);
    // The glass of the camera's mirror (ours): the reflection only on it
    {
        const MirrorGlass glass = v.sceneShown ? mirrorGlass(v.scene, currentLevel(v), camera) : MirrorGlass();
        setMirrorGlass(glass.mask.empty() ? nullptr : glass.mask.data(), glass.width, glass.height);
    }
    if (v.sceneShown) {
        std::vector<MeshVertex> points;
        for (const ScenePoint& p : v.scene.points)
            points.push_back({ p.x, p.y, p.z, p.u, p.v });
        std::vector<uint8_t> mask = foregroundMask(darkSheet);
        int maskWidth = darkSheet.width, maskHeight = darkSheet.height;
        // The player's mask of the whole sheet, at any size (ours)
        if (custom.maskWidth > 0) {
            mask = std::move(custom.mask);
            maskWidth = custom.maskWidth;
            maskHeight = custom.maskHeight;
            playLogLine("custom mask: " + backgroundName(currentLevel(v), camera, darkLayer) + "_mask ("
                        + std::to_string(maskWidth) + "x" + std::to_string(maskHeight) + ")");
        }
        size_t roomCount = 0;
        const std::vector<uint32_t> triangles = sceneTriangles(v.scene, &roomCount);
        setForegroundMesh(points, triangles, roomCount, maskWidth, maskHeight, mask.data(), custom.maskWidth > 0);
        setCameraFocal(v.scene.focal);
    } else {
        setForegroundMesh({}, {}, 0, 0, 0, nullptr);
        setCameraFocal(0.0f);
    }
    showTitle(v);
}

// A model and its vertices in a pose, to be drawn together with others: how
// it is turned and where it is in the world, and its first texture among the
// ones given to the renderer (showViewerTextures)
struct PosedPiece {
    const SkeletonModel* model;
    std::vector<ModelVertex> vertices;
    float turn[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };  // rows
    float place[3] = {};
    int firstTexture = 0;
    bool shadow = false;  // casts its shadow on the floor at shadowFloor
    float shadowFloor = 0;
    // Its shadow mesh in the pose (x, y, z of each vertex, as the vertices)
    // and where each bone is (x, y, z), for the shadow volume (poseShadow)
    std::vector<float> shadowPoints, shadowBones;
    // Lit by its own light only (the item taken, in the game's scene of its
    // own: a grey light 0x80 from the camera and an ambient 0x20,
    // FUN_00457002), not by the level's; < 0: by the level's
    float ownLight = -1;
    // For each vertex, where the bone it moves with is (the game lights
    // models bone by bone: the distance to a light and its way are the
    // bone's, FUN_0041aa80); none: each vertex is its own
    std::vector<float> anchors;
    // How its property animations left it (a monster hit by a shot)
    ModelLook look;
    // At full light, its texture as it is (the game's flag 0x20 of +0x15C:
    // its points' colour 255, FUN_00426070): the effects of the weapons (the
    // muzzle flash, the bolts, the projectiles); its see-through materials
    // are then added as light
    bool fullBright = false;
};

// The shadow mesh of a piece in the pose of its bones, and where the bones are
void poseShadow(PosedPiece& piece, const SkeletonModel& model, const std::vector<BoneMatrix>& bones)
{
    skinShadow(model, bones, piece.shadowPoints);
    piece.shadowBones.clear();
    for (const BoneMatrix& bone : bones)
        piece.shadowBones.insert(piece.shadowBones.end(), { bone.m[3][0], bone.m[3][1], bone.m[3][2] });
}

// The same for a part held by a bone (a hand, a weapon: its vertices are
// measured from that bone): each of its own bones where its rest place goes
// with the holding bone
void poseHeldShadow(PosedPiece& piece, const SkeletonModel& model, const BoneMatrix& holder)
{
    std::vector<BoneMatrix> bones(model.bones.size(), holder);
    for (size_t b = 0; b < bones.size(); b++)
        for (int i = 0; i < 3; i++) {
            const float* r = model.bones[b].rest;
            bones[b].m[3][i] = r[0] * holder.m[0][i] + r[1] * holder.m[1][i] + r[2] * holder.m[2][i] + holder.m[3][i];
        }
    poseShadow(piece, model, bones);
}

// A light of the level's set that shines all around (lightModelVertices,
// 0x41AA80): where it is in the world, its colour (0..1 each: the game's
// 0..255) and how far it reaches (cm). Type 0 (the level's lights) lights
// fully up to fullReach, then (reach² - distance²) / (reach² - fullReach²);
// type 2 (fullReach 0: the hero's light) 2 x (reach² - distance²) / reach².
// A bone's vertices take that much of its colour on the sides facing it (the
// distance and the way from the bone)
struct PointLight {
    float place[3] = {};
    float colour[3] = {};
    float fullReach = 0;
    float reach = 0;
};

// A turn about z by an angle (more is to the left, as the character's heading)
void turnAboutZ(float angle, float out[9])
{
    const float c = std::cos(angle), s = std::sin(angle);
    const float m[9] = { c, -s, 0, s, c, 0, 0, 0, 1 };
    std::copy(m, m + 9, out);
}

// The turn of a thing of the level by its angles: about z, then y, then x
// (FUN_00476ea9)
void turnByAngles(const float angles[3], float out[9])
{
    const float cx = std::cos(angles[0]), sx = std::sin(angles[0]);
    const float cy = std::cos(angles[1]), sy = std::sin(angles[1]);
    const float cz = std::cos(angles[2]), sz = std::sin(angles[2]);
    // Rz * Ry * Rx
    const float m[9] = { cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx,
                         sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx,
                         -sy,     cy * sx,                cy * cx };
    std::copy(m, m + 9, out);
}

// The turn of a model of a thing of the level as the game draws it: its
// angles are those of the model's bone 0 (FUN_00417b2a), which
// poseSkeleton (FUN_00426ab0) turns about z, then y, then x (x . y . z on a
// point). The same as turnByAngles for things turned only about z; not for
// the few tilted ones (the spirit in the attic's mirror, level 19)
void turnLikeBone(const float angles[3], float out[9])
{
    const float cx = std::cos(angles[0]), sx = std::sin(angles[0]);
    const float cy = std::cos(angles[1]), sy = std::sin(angles[1]);
    const float cz = std::cos(angles[2]), sz = std::sin(angles[2]);
    const float m[9] = { cy * cz,                -cy * sz,                sy,
                         cx * sz + sx * sy * cz,  cx * cz - sx * sy * sz, -sx * cy,
                         sx * sz - cx * sy * cz,  sx * cz + cx * sy * sz, cx * cy };
    std::copy(m, m + 9, out);
}

// Where the game puts a level object's model: its bone 0 at the object's
// place (FUN_00416f9f puts the place there, FUN_00417b2a its angles), turned
// about that bone; a model whose bone 0 is not at its origin (the
// three-barrel shotgun of level 2: in its middle) is placed by that bone, not
// by its origin. out: what to add to the model's turned points
void objectModelPlace(const LevelObject& object, const SkeletonModel& model, const float turn[9], float out[3])
{
    const float* root = model.bones.empty() ? nullptr : model.bones[0].offset;
    for (int i = 0; i < 3; i++) {
        out[i] = object.place[i];
        if (root)
            out[i] -= turn[3 * i] * root[0] + turn[3 * i + 1] * root[1] + turn[3 * i + 2] * root[2];
    }
}

// The pieces of a character to draw: its body with its skeleton in a pose and
// the parts it holds at its wrists
// Ours (the improved flashlight), for the hero: how much the light on him is
// smoothed (placePieces' wrap: the light fading over a side turning away),
// and how many times its normals and the places its points are lit from are
// blended with their neighbours' (blendAroundPoints)
constexpr float kLightWrap = 0.4f;
constexpr int kNormalBlends = 2, kAnchorBlends = 4;

// The neighbours of each point of a model, those at the same place counted
// as one (the seams of its texture); worked out once for each model
struct ModelNeighbours {
    std::vector<uint32_t> group;                // each point's place
    std::vector<std::vector<uint32_t>> around;  // each place's neighbours
};
const ModelNeighbours& modelNeighbours(const SkeletonModel& model)
{
    static std::map<const SkeletonModel*, ModelNeighbours> known;
    ModelNeighbours& n = known[&model];
    const size_t count = model.vertices.size();
    if (n.group.size() == count)
        return n;
    n.group.assign(count, 0);
    std::map<std::array<int, 3>, uint32_t> places;
    for (size_t k = 0; k < count; k++) {
        const ModelVertex& v = model.vertices[k];
        const std::array<int, 3> at = { int(std::lround(v.x * 10)), int(std::lround(v.y * 10)), int(std::lround(v.z * 10)) };
        n.group[k] = places.emplace(at, uint32_t(places.size())).first->second;
    }
    n.around.assign(places.size(), {});
    for (const ModelMaterial& material : model.materials)
        for (size_t t = 0; t + 2 < material.triangles.size(); t += 3)
            for (int a = 0; a < 3; a++) {
                const uint32_t p = material.triangles[t + size_t(a)], q = material.triangles[t + size_t((a + 1) % 3)];
                if (p >= count || q >= count || n.group[p] == n.group[q])
                    continue;
                n.around[n.group[p]].push_back(n.group[q]);
                n.around[n.group[q]].push_back(n.group[p]);
            }
    for (std::vector<uint32_t>& list : n.around) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
    }
    return n;
}

// Three numbers of each point of a model (a normal, a place) blended with
// their neighbours' so many times: what changed at once from a point to the
// next changes over a few triangles
void blendAroundPoints(const ModelNeighbours& n, std::vector<std::array<float, 3>>& values, int rounds)
{
    const size_t count = n.group.size();
    if (values.size() != count)
        return;
    std::vector<std::array<float, 3>> place(n.around.size(), { 0, 0, 0 }), next(place.size());
    std::vector<int> points(n.around.size(), 0);
    for (size_t k = 0; k < count; k++) {
        points[n.group[k]]++;
        for (int i = 0; i < 3; i++)
            place[n.group[k]][size_t(i)] += values[k][size_t(i)];
    }
    for (size_t g = 0; g < place.size(); g++)
        for (float& f : place[g])
            f /= float(std::max(points[g], 1));
    for (int round = 0; round < rounds; round++) {
        for (size_t g = 0; g < place.size(); g++)
            for (size_t i = 0; i < 3; i++) {
                float sum = place[g][i];
                for (uint32_t o : n.around[g])
                    sum += place[o][i];
                next[g][i] = sum / float(1 + n.around[g].size());
            }
        place.swap(next);
    }
    for (size_t k = 0; k < count; k++)
        values[k] = place[n.group[k]];
}

// Ours (the improved flashlight): the hero lit smoothly. Its few triangles
// turn their normals sharply from a point to the next, and the light fell on
// them in pieces (around the eyes): its normals are blended with their
// neighbours' (as "smooth shading" in 3D programs). And the game lights it
// bone by bone (each point from where its bone is): at the elbow or the neck
// the light changed at once; the places they are lit from are blended too
void blendHeroLight(const SkeletonModel& model, std::vector<ModelVertex>& vertices, std::vector<float>& anchors)
{
    const ModelNeighbours& n = modelNeighbours(model);
    if (vertices.size() != n.group.size() || anchors.size() != 3 * n.group.size())
        return;
    std::vector<std::array<float, 3>> values(vertices.size());
    for (size_t k = 0; k < vertices.size(); k++)
        values[k] = { vertices[k].nx, vertices[k].ny, vertices[k].nz };
    blendAroundPoints(n, values, kNormalBlends);
    for (size_t k = 0; k < vertices.size(); k++) {
        const float length = std::sqrt(values[k][0] * values[k][0] + values[k][1] * values[k][1] + values[k][2] * values[k][2]);
        if (length > 1e-6f)
            vertices[k].nx = values[k][0] / length, vertices[k].ny = values[k][1] / length, vertices[k].nz = values[k][2] / length;
    }
    for (size_t k = 0; k < vertices.size(); k++)
        values[k] = { anchors[3 * k], anchors[3 * k + 1], anchors[3 * k + 2] };
    blendAroundPoints(n, values, kAnchorBlends);
    for (size_t k = 0; k < vertices.size(); k++)
        for (size_t i = 0; i < 3; i++)
            anchors[3 * k + i] = values[k][i];
}

// The weapon's muzzle (FUN_00469af0): its bone 2 (FUN_00417d64), in the
// place of the wrist; false if the weapon has no such bone
bool muzzleOfPart(const HeldPart& part, float out[3])
{
    if (part.model.bones.size() < 3)
        return false;
    for (int k = 0; k < 3; k++)
        out[k] = part.model.bones[2].rest[k];
    return true;
}

// A weapon's flash (its +0xC, FUN_00417a55) at its muzzle, with the axes of
// the wrist: its barrel along x; Aline's weapons are made along -z, so her
// flash is turned 90 degrees about y (FUN_004752ed with -90 when the hero is
// not Carnby, FUN_00434197). Weapons without a muzzle: as they are made
void attachFlash(const HeldPart& part, bool carnby, const BoneMatrix& wrist, std::vector<ModelVertex>& out)
{
    float muzzle[3] = {};
    if (!muzzleOfPart(part, muzzle)) {
        attachVertices(part.flash, wrist, out);
        return;
    }
    out = part.flash.vertices;
    for (ModelVertex& v : out) {
        const float p[3] = { carnby ? v.x : v.z, v.y, carnby ? v.z : -v.x };
        const float n[3] = { carnby ? v.nx : v.nz, v.ny, carnby ? v.nz : -v.nx };
        float at[3];
        for (int k = 0; k < 3; k++)
            at[k] = muzzle[k] + p[k];
        const float (&m)[4][4] = wrist.m;
        v.x = at[0] * m[0][0] + at[1] * m[1][0] + at[2] * m[2][0] + m[3][0];
        v.y = at[0] * m[0][1] + at[1] * m[1][1] + at[2] * m[2][1] + m[3][1];
        v.z = at[0] * m[0][2] + at[1] * m[1][2] + at[2] * m[2][2] + m[3][2];
        v.nx = n[0] * m[0][0] + n[1] * m[1][0] + n[2] * m[2][0];
        v.ny = n[0] * m[0][1] + n[1] * m[1][1] + n[2] * m[2][1];
        v.nz = n[0] * m[0][2] + n[1] * m[1][2] + n[2] * m[2][2];
    }
}

std::vector<PosedPiece> poseCharacter(const Character& c, const std::vector<BoneMatrix>& bones, bool flash = false,
                                      bool blendLight = false)
{
    std::vector<PosedPiece> pieces(1);
    pieces[0].model = &c.model;
    skinVertices(c.model, bones, pieces[0].vertices);
    poseShadow(pieces[0], c.model, bones);
    // Each vertex where its bone is
    pieces[0].anchors.assign(pieces[0].vertices.size() * 3, 0.0f);
    for (size_t b = 0; b < c.model.bones.size() && b < bones.size(); b++)
        for (uint32_t k = c.model.bones[b].firstVertex; k < c.model.bones[b].endVertex && k < pieces[0].vertices.size(); k++)
            for (int i = 0; i < 3; i++)
                pieces[0].anchors[3 * size_t(k) + size_t(i)] = bones[b].m[3][i];
    if (blendLight)
        blendHeroLight(c.model, pieces[0].vertices, pieces[0].anchors);
    const struct {
        const std::vector<HeldPart>& parts;
        size_t chosen;
        bool left;
    } hands[] = { { c.leftHands, c.leftHand, true }, { c.rightHands, c.rightHand, false } };
    for (const auto& hand : hands) {
        const int wrist = wristBone(c.model, hand.left);
        if (hand.chosen >= hand.parts.size() || wrist < 0 || size_t(wrist) >= bones.size())
            continue;
        PosedPiece piece{ &hand.parts[hand.chosen].model, {} };
        attachVertices(*piece.model, bones[size_t(wrist)], piece.vertices);
        poseHeldShadow(piece, *piece.model, bones[size_t(wrist)]);
        for (size_t k = 0; k < piece.vertices.size(); k++)
            piece.anchors.insert(piece.anchors.end(), bones[size_t(wrist)].m[3], bones[size_t(wrist)].m[3] + 3);
        pieces.push_back(std::move(piece));
        if (!hand.left && flash && hand.parts[hand.chosen].hasFlash) {
            PosedPiece shown{ &hand.parts[hand.chosen].flash, {} };
            shown.fullBright = true;
            attachFlash(hand.parts[hand.chosen], std::strcmp(c.file, "Carnby01") == 0, bones[size_t(wrist)], shown.vertices);
            pieces.push_back(std::move(shown));
        }
    }
    return pieces;
}

// Places the pieces in the world and gives them to the renderer as one model,
// seen from the camera of the scene. The models are in centimetres with z up
// and look along +y
// The shadows of the pieces that cast one (the hero, the actors) where the
// camera has a mirror: flat (FUN_00489f30, FUN_00423dc0) from the scene's
// light, high up (the moon; the second one when the level is lit): every
// triangle of the piece put on the floor under its feet along the light's
// way, for the models with a shadow mesh (the game flattens the shadow
// mesh, here the model's)
std::vector<float> floorShadows(const std::vector<PosedPiece>& pieces, const ViewScene& scene, int light)
{
    std::vector<float> out;
    const float* l = scene.lights[light].place;
    for (const PosedPiece& piece : pieces) {
        if (!piece.shadow || piece.shadowPoints.empty())
            continue;
        const float* m = piece.turn;
        std::vector<float> flat(piece.vertices.size() * 2);
        std::vector<bool> seen(piece.vertices.size());
        for (size_t k = 0; k < piece.vertices.size(); k++) {
            const ModelVertex& v = piece.vertices[k];
            const float world[3] = { m[0] * v.x + m[1] * v.y + m[2] * v.z + piece.place[0],
                                     m[3] * v.x + m[4] * v.y + m[5] * v.z + piece.place[1],
                                     m[6] * v.x + m[7] * v.y + m[8] * v.z + piece.place[2] };
            const float above = l[2] - world[2];
            if (above <= 1.0f)
                continue;
            const float along = (l[2] - piece.shadowFloor) / above;
            const float onFloor[3] = { l[0] + (world[0] - l[0]) * along, l[1] + (world[1] - l[1]) * along,
                                       piece.shadowFloor + 0.5f };
            float c[3];
            worldToCamera(scene, onFloor, c);
            if (c[1] <= 1.0f)
                continue;
            projectToPicture(scene, c, flat[2 * k], flat[2 * k + 1]);
            seen[k] = true;
        }
        for (const ModelMaterial& material : piece.model->materials)
            for (size_t k = 0; k + 2 < material.triangles.size(); k += 3) {
                const uint32_t a = material.triangles[k], b = material.triangles[k + 1], c = material.triangles[k + 2];
                if (a >= seen.size() || b >= seen.size() || c >= seen.size() || !seen[a] || !seen[b] || !seen[c])
                    continue;
                out.insert(out.end(), { flat[2 * a], flat[2 * a + 1], flat[2 * b], flat[2 * b + 1], flat[2 * c], flat[2 * c + 1] });
            }
    }
    return out;
}

// The shadow volumes of the pieces that cast one, as the game's
// (FUN_00423dc0, FUN_0048a1a0), from the scene's light (the moon; the second
// one when the level is lit): the triangles of the shadow mesh that face the
// light, the same ones pushed away from it, and the sides between both along
// the edges where a facing triangle meets one that does not (or none). Each
// bone's points go as far as the light's way takes from the bone down to
// the light's height (+0x30, +0x44: 20) under the feet (1000 at most), and
// not behind the camera. Camera space, facing out of the volume
std::vector<float> shadowVolumes(const std::vector<PosedPiece>& pieces, const ViewScene& scene, int light)
{
    std::vector<float> out;
    const float* l = scene.lights[light].place;
    const float below = scene.lights[light].height;
    for (const PosedPiece& piece : pieces) {
        if (!piece.shadow || !piece.model || piece.shadowPoints.empty())
            continue;
        const ShadowMesh& mesh = piece.model->shadow;
        const float* m = piece.turn;
        const auto toWorld = [&](const float* p, float* w) {
            for (int i = 0; i < 3; i++)
                w[i] = m[3 * i] * p[0] + m[3 * i + 1] * p[1] + m[3 * i + 2] * p[2] + piece.place[i];
        };
        const size_t count = mesh.vertices.size();
        std::vector<float> world(count * 3), nearPoints(count * 3), farPoints(count * 3);
        for (size_t v = 0; v < count; v++)
            toWorld(&piece.shadowPoints[3 * v], &world[3 * v]);
        for (size_t b = 0; b < mesh.boneVertices.size() && 3 * b + 2 < piece.shadowBones.size(); b++) {
            float bone[3];
            toWorld(&piece.shadowBones[3 * b], bone);
            // The bone is taken higher by the size of its piece of the mesh
            // (its widest side at rest, +0x28 of the model, initSkeletonModel)
            float low[3] = { 3e38f, 3e38f, 3e38f }, high[3] = { -3e38f, -3e38f, -3e38f };
            for (uint32_t v = mesh.boneVertices[b][0]; v < mesh.boneVertices[b][1] && v < count; v++)
                for (int i = 0; i < 3; i++) {
                    low[i] = std::min(low[i], mesh.vertices[v][size_t(i)]);
                    high[i] = std::max(high[i], mesh.vertices[v][size_t(i)]);
                }
            if (mesh.boneVertices[b][1] > mesh.boneVertices[b][0])
                bone[2] += std::max({ high[0] - low[0], high[1] - low[1], high[2] - low[2] });
            float length = 1000.0f;
            if (bone[2] < l[2]) {
                const float way[3] = { l[0] - bone[0], l[1] - bone[1], l[2] - bone[2] };
                const float distance = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
                length = std::min(std::fabs((bone[2] - piece.shadowFloor + below) / (way[2] / distance)), 1000.0f);
            }
            for (uint32_t v = mesh.boneVertices[b][0]; v < mesh.boneVertices[b][1] && v < count; v++) {
                const float* p = &world[3 * v];
                float away[3] = { p[0] - l[0], p[1] - l[1], p[2] - l[2] };
                const float size = std::sqrt(away[0] * away[0] + away[1] * away[1] + away[2] * away[2]);
                for (float& a : away)
                    a = size > 0 ? a / size : 0;
                float reach = length, far[3], c[3], cf[3];
                for (int i = 0; i < 3; i++)
                    far[i] = p[i] + away[i] * reach;
                worldToCamera(scene, p, c);
                worldToCamera(scene, far, cf);
                // Not behind the camera: cut where it meets depth 1
                if (cf[1] <= 1.0f && c[1] > 1.0f) {
                    reach *= (c[1] - 1.0f) / (c[1] - cf[1]);
                    for (int i = 0; i < 3; i++)
                        far[i] = p[i] + away[i] * reach;
                    worldToCamera(scene, far, cf);
                }
                std::copy(c, c + 3, &nearPoints[3 * v]);
                std::copy(cf, cf + 3, &farPoints[3 * v]);
            }
        }
        std::vector<bool> facing(mesh.triangles.size());
        for (size_t t = 0; t < mesh.triangles.size(); t++) {
            const float* a = &world[3 * size_t(mesh.triangles[t][0])];
            const float* b = &world[3 * size_t(mesh.triangles[t][1])];
            const float* c = &world[3 * size_t(mesh.triangles[t][2])];
            const float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, w[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
            const float n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
            facing[t] = n[0] * (l[0] - a[0]) + n[1] * (l[1] - a[1]) + n[2] * (l[2] - a[2]) > 0;
        }
        const auto add = [&](const std::vector<float>& from, int32_t v) {
            out.insert(out.end(), { from[3 * size_t(v)], from[3 * size_t(v) + 1], from[3 * size_t(v) + 2] });
        };
        // The sides, ours: the game puts one on each edge of a facing
        // triangle whose neighbour (its table, +0x58) does not face the light
        // or is none. Some meshes have faces over others, their edges at the
        // same places (the weapon in the hand during level 91's radio): a side
        // came three times one way and once the other, the volume open, and a
        // thin dark line from the hand across the doorway. Here the facing
        // triangles' edges, by the places of their ends, cancel one way
        // against the other, and a side goes on each edge left over: the
        // volume always closed (the same where the table was right)
        std::map<std::array<float, 3>, int32_t> samePlace;
        std::vector<int32_t> place(count);
        for (size_t v = 0; v < count; v++)
            place[v] = samePlace.emplace(std::array<float, 3>{ world[3 * v], world[3 * v + 1], world[3 * v + 2] }, int32_t(v))
                           .first->second;
        std::map<std::pair<int32_t, int32_t>, int> edges;  // lower end first: + that way, - the other
        for (size_t t = 0; t < mesh.triangles.size(); t++) {
            if (!facing[t])
                continue;
            // (each corner by the first point at its place, caps and sides
            // alike)
            const int32_t corner[3] = { place[size_t(mesh.triangles[t][0])], place[size_t(mesh.triangles[t][1])],
                                        place[size_t(mesh.triangles[t][2])] };
            add(nearPoints, corner[0]);
            add(nearPoints, corner[1]);
            add(nearPoints, corner[2]);
            add(farPoints, corner[0]);
            add(farPoints, corner[2]);
            add(farPoints, corner[1]);
            for (int k = 0; k < 3; k++) {
                const int32_t p = corner[k], q = corner[(k + 1) % 3];
                if (p < q)
                    edges[{ p, q }]++;
                else if (q < p)
                    edges[{ q, p }]--;
            }
        }
        for (const auto& [ends, times] : edges)
            for (int n = 0; n < std::abs(times); n++) {
                const int32_t p = times > 0 ? ends.first : ends.second, q = times > 0 ? ends.second : ends.first;
                add(nearPoints, p);
                add(farPoints, p);
                add(farPoints, q);
                add(nearPoints, p);
                add(farPoints, q);
                add(nearPoints, q);
            }
    }
    return out;
}

// How much of a light a side takes (lightModelVertices, 0x41AA80): from
// where its bone is and facing the way of its normal (world). wrap (ours, the
// improved flashlight): the light fading over the side turning away instead
// of cut at once where it stops facing it (0: as the game)
float pointLightStrength(const PointLight& light, const float from[3], const float normal[3], float wrap = 0.0f)
{
    const float way[3] = { light.place[0] - from[0], light.place[1] - from[1], light.place[2] - from[2] };
    const float distance2 = way[0] * way[0] + way[1] * way[1] + way[2] * way[2];
    const float reach2 = light.reach * light.reach;
    if (reach2 <= 0 || distance2 >= reach2 + 900.0f)
        return 0;
    float closeness = 0;
    if (light.fullReach > 0) {
        const float full2 = light.fullReach * light.fullReach;
        closeness = distance2 < full2 ? 1.0f : (reach2 - distance2) / std::max(reach2 - full2, 1.0f);
    } else {
        closeness = 2.0f * (reach2 - distance2) / reach2;
    }
    if (closeness <= 0)
        return 0;
    const float length = std::sqrt(distance2);
    float facing = normal[0] * way[0] + normal[1] * way[1] + normal[2] * way[2];
    if (length > 0)
        facing /= length;
    if (wrap > 0) {
        // A soft edge with no more light overall: (f + w) / (1 + w), squared
        const float soft = std::max((facing + wrap) / (1.0f + wrap), 0.0f);
        facing = soft * soft;
    }
    return std::max(facing * closeness, 0.0f);
}

// wrap: pointLightStrength's (ours, the improved flashlight)
void placePieces(const std::vector<PosedPiece>& pieces, const ViewScene& scene, int light = 0,
                 const std::vector<PointLight>& lights = {}, float wrap = 0.0f)
{
    // With a mirror the game puts them flat on the floor (FUN_00489f30)
    if (scene.mirror.on) {
        setShadows(floorShadows(pieces, scene, light), 0.55f);
        setShadowVolumes({});
    } else {
        setShadows({}, 0);
        setShadowVolumes(shadowVolumes(pieces, scene, light));
    }
    std::vector<ModelPoint> points;
    std::vector<ModelPart> parts;
    for (const PosedPiece& piece : pieces) {
        const float* m = piece.turn;
        const uint32_t firstPoint = uint32_t(points.size());
        for (const ModelVertex& v : piece.vertices) {
            const float world[3] = { m[0] * v.x + m[1] * v.y + m[2] * v.z + piece.place[0],
                                     m[3] * v.x + m[4] * v.y + m[5] * v.z + piece.place[1],
                                     m[6] * v.x + m[7] * v.y + m[8] * v.z + piece.place[2] };
            const float turned[3] = { m[0] * v.nx + m[1] * v.ny + m[2] * v.nz, m[3] * v.nx + m[4] * v.ny + m[5] * v.nz,
                                      m[6] * v.nx + m[7] * v.ny + m[8] * v.nz };
            float place[3], normal[3];
            worldToCamera(scene, world, place);
            worldDirectionToCamera(scene, turned, normal);
            // The lights, from the vertex's bone (or the vertex)
            float added[3] = {};
            if (piece.look.flat) {
                // Every point in the model's colour (FUN_00426070, flag 4)
                for (int i = 0; i < 3; i++)
                    added[i] = float(piece.look.colour[i]) / 255.0f;
            } else if (piece.ownLight >= 0) {
                // Its own light from the camera, all round it
                float len = std::sqrt(place[0] * place[0] + place[1] * place[1] + place[2] * place[2]);
                len = std::max(len, 1e-3f);
                const float facing =
                    std::max(-(normal[0] * place[0] + normal[1] * place[1] + normal[2] * place[2]) / len, 0.0f);
                for (float& a : added)
                    a = float(0x20) / 255.0f + piece.ownLight * facing;
            } else if (!lights.empty()) {
                const size_t k = size_t(&v - piece.vertices.data());
                float from[3] = { world[0], world[1], world[2] };
                if (3 * k + 2 < piece.anchors.size()) {
                    const float* a = &piece.anchors[3 * k];
                    for (int i = 0; i < 3; i++)
                        from[i] = m[3 * i] * a[0] + m[3 * i + 1] * a[1] + m[3 * i + 2] * a[2] + piece.place[i];
                }
                for (const PointLight& point : lights) {
                    const float strength = pointLightStrength(point, from, turned, wrap);
                    for (int i = 0; i < 3; i++)
                        added[i] += strength * point.colour[i];
                }
            }
            points.push_back(
                { place[0], place[1], place[2], normal[0], normal[1], normal[2], v.u, v.v, added[0], added[1], added[2] });
        }
        for (const ModelMaterial& material : piece.model->materials) {
            ModelPart part{ material.texture >= 0 ? piece.firstTexture + material.texture : -1, material.triangles };
            // Its material's way (drawSkeletonModel, 0x4896E0): 0x02 or 0x04
            // drawn see-through without depth, 0x02 half (the game's way 0),
            // 0x04 added (way 1); lit as the rest of the model. A blended
            // look (its flag 8) takes the place of the material's way
            const int materialBlend = (material.flags & 0x02) ? 0 : (material.flags & 0x04) ? 1 : -1;
            part.glow = piece.fullBright && (material.flags & 0x04) != 0;
            part.flat = piece.look.flat;
            part.blend = piece.look.blended ? piece.look.blend : part.glow ? -1 : materialBlend;
            part.bothSides = (material.flags & 0x01) != 0;
            for (uint32_t& index : part.triangles)
                index += firstPoint;
            parts.push_back(std::move(part));
        }
    }
    // The camera's mirror: every model again, turned over by its matrix
    // (FUN_00426070 draws it a second time), with the same light (the game
    // lights it with the flashlight seen in the mirror: the same thing)
    if (scene.mirror.on) {
        const size_t pointCount = points.size(), partCount = parts.size();
        for (size_t k = 0; k < pointCount; k++) {
            const ModelPoint& p = points[k];
            const float place[3] = { p.x, p.y, p.z }, normal[3] = { p.nx, p.ny, p.nz };
            float world[3], turned[3], mirrored[3], mirroredNormal[3], seen[3], seenNormal[3];
            cameraToWorld(scene, place, world);
            for (int i = 0; i < 3; i++)
                turned[i] = scene.toWorld[i][0] * normal[0] + scene.toWorld[i][1] * normal[1] + scene.toWorld[i][2] * normal[2];
            mirrorPoint(scene, world, mirrored);
            mirrorDirection(scene, turned, mirroredNormal);
            worldToCamera(scene, mirrored, seen);
            worldDirectionToCamera(scene, mirroredNormal, seenNormal);
            points.push_back({ seen[0], seen[1], seen[2], seenNormal[0], seenNormal[1], seenNormal[2], p.u, p.v,
                               p.lightRed, p.lightGreen, p.lightBlue });
        }
        for (size_t k = 0; k < partCount; k++) {
            ModelPart part = parts[k];
            for (uint32_t& index : part.triangles)
                index += uint32_t(pointCount);
            part.mirrored = true;
            parts.push_back(std::move(part));
        }
    }
    setModel(points, parts);
}

// The models whose textures the renderer has, in order: the chosen
// character's (body, left hand, right hand, as poseCharacter gives them) and
// then every model of the level's bank
std::vector<const SkeletonModel*> viewerModels(const Viewer& v)
{
    std::vector<const SkeletonModel*> models;
    if (v.character < v.characters.size()) {
        const Character& c = v.characters[v.character];
        models.push_back(&c.model);
        if (c.leftHand < c.leftHands.size() && wristBone(c.model, true) >= 0)
            models.push_back(&c.leftHands[c.leftHand].model);
        if (c.rightHand < c.rightHands.size() && wristBone(c.model, false) >= 0) {
            models.push_back(&c.rightHands[c.rightHand].model);
            if (c.rightHands[c.rightHand].hasFlash)
                models.push_back(&c.rightHands[c.rightHand].flash);
            if (c.rightHands[c.rightHand].hasProjectile)
                models.push_back(&c.rightHands[c.rightHand].projectile);
        }
    }
    for (const SkeletonModel& model : v.levelModels)
        models.push_back(&model);
    if (v.pickupOn && v.pickupShown.loaded)
        models.push_back(&v.pickupShown.model);
    return models;
}

// Where the textures of a model start among the ones the renderer has
int firstTextureOf(const Viewer& v, const SkeletonModel* model)
{
    int first = 0;
    for (const SkeletonModel* m : viewerModels(v)) {
        if (m == model)
            return first;
        first += int(m->textures.size());
    }
    return 0;
}

// Gives the renderer the textures of the character, its hands and the
// level's models (viewerModels)
void showViewerTextures(Viewer& v)
{
    std::vector<const ModelTexture*> textures;
    v.texturedModels = viewerModels(v);
    for (const SkeletonModel* model : v.texturedModels)
        for (const ModelTexture& texture : model->textures)
            textures.push_back(&texture);
    setModelTextures(modelImages(textures, v.settings.hdTextures));
}

// Gives the textures again if the models shown changed since they were given
// (firstTextureOf counts on the renderer having them in the same order)
void refreshViewerTextures(Viewer& v)
{
    if (viewerModels(v) != v.texturedModels)
        showViewerTextures(v);
}

void moveMouth(Viewer& v, const SkeletonModel& model, const std::vector<BoneMatrix>& bones, PosedPiece& piece,
               int who);
const SkeletonModel* jawOwner(const Viewer& v, const SkeletonModel* drawn);

// The things of the level that are shown and have a model (FUN_0046850c),
// where the level puts them: playing their animation over and over while they
// are animated (flag 0x08, function 40), else in their rest pose (with their
// mouth moving if one is a person who speaks)
void poseLevelObjects(Viewer& v, std::vector<PosedPiece>& out)
{
    if (!v.logicLoaded)
        return;
    for (const LevelObject& object : v.logic.objects) {
        if (!object.visible || (object.flags & kObjectHasModel) == 0 || object.model < 0
            || size_t(object.model) >= v.levelModels.size())
            continue;
        const SkeletonModel& model = v.levelModels[size_t(object.model)];
        std::vector<BoneMatrix> bones;
        // Its animation's pose, or the rest pose before it has played any
        if (!object.body.pose.place.empty())
            buildSkeleton(model, object.body.pose, bones);
        else
            poseSkeleton(model, model.animations.size(), 0, bones);
        PosedPiece piece{ &model, {} };
        skinVertices(model, bones, piece.vertices);
        // Its shadow too if its model has a shadow mesh (FUN_00426830 goes
        // over every model of the scene)
        poseShadow(piece, model, bones);
        piece.shadow = true;
        piece.shadowFloor = object.place[2];
        turnLikeBone(object.angles, piece.turn);
        objectModelPlace(object, model, piece.turn, piece.place);
        piece.firstTexture = firstTextureOf(v, &model);
        const size_t k = size_t(&object - v.logic.objects.data());
        if (k < v.objectParts.size()) {
            piece.look = v.objectParts[k].look;
            if (!piece.look.shown)
                continue;
        }
        moveMouth(v, model, bones, piece, kSceneThingSpeaker + int(k));
        piece.firstTexture = firstTextureOf(v, jawOwner(v, piece.model));
        out.push_back(std::move(piece));
    }
}

// The lightning's bolts (the object of kind 0xC, FUN_00429028): the weapon's
// model +4 of its WEAP (here its flash) at the muzzle, its z along the way
// to the actor and stretched by the distance / 200 (+0x24, FUN_004174ae),
// playing its animation; hidden under 1 cm
void poseBolts(const Viewer& v, std::vector<PosedPiece>& out)
{
    if (v.bolts.empty() || v.character >= v.characters.size())
        return;
    const Character& c = v.characters[v.character];
    if (c.rightHand >= c.rightHands.size() || !c.rightHands[c.rightHand].hasFlash)
        return;
    const SkeletonModel& model = c.rightHands[c.rightHand].flash;
    std::vector<BoneMatrix> bones;
    if (model.animations.empty())
        poseSkeleton(model, 0, 0.0f, bones);
    else
        poseSkeleton(model, 0, std::fmod(float(v.fireTime), float(std::max<uint32_t>(model.animations[0].length, 1))), bones);
    for (const std::array<float, 3>& to : v.bolts) {
        float way[3] = { to[0] - v.muzzle[0], to[1] - v.muzzle[1], to[2] - v.muzzle[2] };
        const float distance = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        if (distance <= 1.0f)
            continue;
        for (float& w : way)
            w /= distance;
        float side[3] = { way[1], -way[0], 0 };
        const float sideLength = std::hypot(side[0], side[1]);
        if (sideLength < 1e-4f)
            side[0] = 1, side[1] = 0;
        else
            side[0] /= sideLength, side[1] /= sideLength;
        const float up[3] = { way[1] * side[2] - way[2] * side[1], way[2] * side[0] - way[0] * side[2],
                              way[0] * side[1] - way[1] * side[0] };
        PosedPiece piece{ &model, {} };
        piece.fullBright = true;
        skinVertices(model, bones, piece.vertices);
        const float stretch = distance / 200.0f;
        for (int k = 0; k < 3; k++) {
            piece.turn[3 * k] = side[k];
            piece.turn[3 * k + 1] = up[k];
            piece.turn[3 * k + 2] = way[k] * stretch;
        }
        std::memcpy(piece.place, v.muzzle, sizeof(piece.place));
        piece.firstTexture = firstTextureOf(v, &model);
        out.push_back(std::move(piece));
    }
}

// What the weapons threw, flying: its model at its place, with its axes
void poseProjectiles(const Viewer& v, std::vector<PosedPiece>& out)
{
    for (const Viewer::Projectile& p : v.projectiles) {
        if (p.state != 1 && p.state != 2)
            continue;
        const SkeletonModel& model = p.part->projectile;
        std::vector<BoneMatrix> bones;
        poseSkeleton(model, model.animations.size(), 0, bones);
        PosedPiece piece{ &model, {} };
        piece.fullBright = true;
        skinVertices(model, bones, piece.vertices);
        // Its model is long along its z (the photopulser's beam: thin at 0,
        // wide at 180): z its way ahead, its tail at its place (the game
        // gives its models the axes turned over, FUN_00417c5c with 1)
        for (int k = 0; k < 3; k++) {
            piece.turn[3 * k] = -p.frame[3 * k + 2];
            piece.turn[3 * k + 1] = p.frame[3 * k + 1];
            piece.turn[3 * k + 2] = p.frame[3 * k];
        }
        std::memcpy(piece.place, p.place, sizeof(piece.place));
        piece.firstTexture = firstTextureOf(v, &model);
        out.push_back(std::move(piece));
    }
}

// The parts of the objects a frame on (FUN_00468ede): each emitter where its
// bone of the object's model is, letting particles out while its time is not
// 0 (function 132: counting down if more than 0, for ever if less); a
// property animation turned on (function 133) starts again on the model.
// Hidden objects let nothing out (FUN_00468ad8)
void stepObjectParts(Viewer& v, int milliseconds)
{
    for (size_t k = 0; k < v.objectParts.size() && k < v.logic.objects.size(); k++) {
        Viewer::ObjectParts& parts = v.objectParts[k];
        LevelObject& object = v.logic.objects[k];
        for (int p = 0; p < 4; p++) {
            if (object.partOn[p]) {
                object.partOn[p] = false;
                const int look = object.partLook[p];
                playLog(v, "object " + std::to_string(k) + " part " + std::to_string(p) + " on (property animation "
                               + std::to_string(look) + ")");
                if (look >= 0 && size_t(look) < v.propertyAnimations.size()) {
                    parts.players[p].finish(parts.look);
                    parts.players[p].start(&v.propertyAnimations[size_t(look)]);
                }
            }
            parts.players[p].step(parts.look, milliseconds);
        }
        // Its look, in the play log as it changes
        const int lookNow = (parts.look.shown ? 1 : 0) | (parts.look.blended ? 2 : 0) | (parts.look.flat ? 4 : 0);
        if (lookNow != parts.loggedLook) {
            parts.loggedLook = lookNow;
            playLog(v, "object " + std::to_string(k) + std::string(parts.look.shown ? " seen" : " unseen")
                           + (parts.look.blended ? " blended " + std::to_string(parts.look.blend) : " solid")
                           + (parts.look.flat ? " flat" : ""));
        }
        bool any = false;
        for (const ParticleEmitter& e : parts.emitters)
            any = any || e.system();
        if (!any)
            continue;
        std::vector<BoneMatrix> bones;
        const bool posed = object.visible && object.model >= 0 && size_t(object.model) < v.levelModels.size();
        if (posed) {
            const SkeletonModel& model = v.levelModels[size_t(object.model)];
            if (!object.body.pose.place.empty())
                buildSkeleton(model, object.body.pose, bones);
            else
                poseSkeleton(model, model.animations.size(), 0, bones);
        }
        float turn[9];
        turnLikeBone(object.angles, turn);  // as its model is drawn
        float origin[3];
        std::copy(object.place, object.place + 3, origin);
        if (posed)
            objectModelPlace(object, v.levelModels[size_t(object.model)], turn, origin);
        for (int p = 0; p < 4; p++) {
            ParticleEmitter& e = parts.emitters[size_t(p)];
            if (!e.system())
                continue;
            float at[3] = { 0, 0, 0 };
            const int bone = object.partBone[p];
            if (bone >= 0 && size_t(bone) < bones.size())
                std::memcpy(at, bones[size_t(bone)].m[3], sizeof(at));
            for (int i = 0; i < 3; i++)
                e.place[i] = origin[i] + turn[3 * i] * at[0] + turn[3 * i + 1] * at[1] + turn[3 * i + 2] * at[2];
            e.turn = object.angles[2];
            int& time = object.partTime[p];
            if (time != 0 && posed) {
                if (time > 0)
                    time = std::max(0, time - milliseconds);
                e.keepEmitting();
            }
            e.step(milliseconds);
        }
    }
}

// A frame of the objects of the level with a model (FUN_00468ede): the one
// playing its animation plays it on as the game's model does
// (setModelAnimation: the number asked for is an identifier of the model's
// table, as the hero's; its pace; its transition from the one before), and
// the object moves along with the moves of the animation, turned as the
// object; at the end of one that does not loop it stops playing and keeps
// its last pose
void hurtHeroByObject(Viewer& v, int damage);

// The moments of an object's animation passed this frame (FUN_00468ede),
// while it is shown (FUN_00468c1b): code 1 hurts the hero within its value
// cm of the object (FUN_00435281 with no one: 5 of life, the hurt animation
// 14); code 201 starts the level's numbered script 30007 with its value (the
// sounds of level 15's machine)
void objectMoments(Viewer& v, const LevelObject& object)
{
    if (!object.visible)
        return;
    const bool hero = v.character < v.characters.size() && v.placed && !v.still;
    for (const AnimationEvent& e : object.body.events) {
        if (e.code == 1 && hero) {
            const float dx = object.place[0] - v.mover.x, dy = object.place[1] - v.mover.y,
                        dz = object.place[2] - v.mover.z;
            // The hero can be hurt (+0x35C): not dead nor held, as by actors
            const CharacterState s = v.mover.state;
            if (std::sqrt(dx * dx + dy * dy + dz * dz) <= float(e.value) && s != CharacterState::Dead
                && s != CharacterState::Held)
                hurtHeroByObject(v, 5);
        } else if (e.code == 201) {
            playLog(v, "object moment 201: script 30007 with " + std::to_string(e.value));
            v.scripts.startEvent(30007, { int32_t(e.value) });
        }
    }
}

void stepLevelObjects(Viewer& v, float milliseconds)
{
    if (!v.logicLoaded)
        return;
    for (LevelObject& object : v.logic.objects) {
        if (!object.animating || (object.flags & kObjectHasModel) == 0 || object.model < 0
            || size_t(object.model) >= v.levelModels.size())
            continue;
        const SkeletonModel& model = v.levelModels[size_t(object.model)];
        const int asked = animationWithIdentifier(model, object.animation);
        if (asked < 0) {
            object.animating = false;
            continue;
        }
        // The body moves from nothing each frame: its move is the object's
        CharacterMover& body = object.body;
        body.x = body.y = body.z = 0;
        body.heading = 0;
        const AnimationClock clock = moveBody(body, model, asked, milliseconds, 0, nullptr);
        float turn[9];
        turnByAngles(object.angles, turn);
        const float d[3] = { body.x, body.y, 0 };
        for (int i = 0; i < 3; i++)
            object.place[i] += turn[3 * i] * d[0] + turn[3 * i + 1] * d[1] + turn[3 * i + 2] * d[2];
        object.angles[2] += body.heading;
        if (clock == AnimationClock::Ended && body.animation == asked)
            object.animating = false;
        objectMoments(v, object);
    }
}

// A frame of a turn to a place (FUN_00438147, FUN_0042a36a): each frame the
// game turns from where it faces now, the short way round, by the part of
// the turn's time gone so far (FUN_00473d37). So it turns fast at first and
// slows down, facing the place well before the time is over. Here as the
// game does it at its 30 frames a second, whatever the frames: what is left
// of the turn after t of T milliseconds is e^(-t*t / (2 T 33.3)), about 9 %
// after 400 ms of 1000
float turnTowards(float heading, float target, float timeBefore, float timeNow, float duration)
{
    const float frame = 1.0f / 0.030003f;  // the game's frame, in milliseconds
    const float left = std::exp(-(timeNow * timeNow - timeBefore * timeBefore) / (2.0f * duration * frame));
    return heading + std::remainder(target - heading, 2.0f * 3.14159265f) * (1.0f - left);
}

// A frame of the characters of the scenes (FUN_00429855, core/levelLogic.h
// LevelMover): their animation by what they do, moving with it against the
// walls; one going to a marked place faces it and has got there once past
// it (+0x24D); one turning turns in its time (FUN_0042a36a); one following
// the hero walks or runs to it (the game finds the way by the level's map of
// ways, FUN_0042a6b8: here straight)
void stepMovers(Viewer& v, float milliseconds)
{
    if (!v.logicLoaded)
        return;
    const CollisionMap* collision = v.logic.hasCollision ? &v.logic.collision : nullptr;
    for (LevelMover& m : v.logic.movers) {
        if (m.state == 5 || m.model < 0 || size_t(m.model) >= v.levelModels.size())
            continue;
        const SkeletonModel& model = v.levelModels[size_t(m.model)];
        CharacterMover& body = m.body;
        int identifier = 1;
        float turnBy = 0;
        switch (m.state) {
        case 1: identifier = 2; break;
        case 2: identifier = 3; break;
        case 3: identifier = 4; break;
        case 4: identifier = m.animation; break;
        case 6: {
            // Up to 200 cm from the hero (170 once walking), walking under
            // 400 cm (350 once running), else running
            const float distance = std::hypot(v.mover.x - body.x, v.mover.y - body.y);
            const bool walking = body.animation >= 0 && body.animation == animationWithIdentifier(model, 2);
            const bool running = body.animation >= 0 && body.animation == animationWithIdentifier(model, 3);
            if (distance > (walking || running ? 170.0f : 200.0f)) {
                identifier = distance > (running ? 350.0f : 400.0f) ? 3 : 2;
                const float wanted = std::atan2(-(v.mover.x - body.x), v.mover.y - body.y);
                turnBy = std::remainder(wanted - body.heading, 2.0f * 3.14159265f) * std::min(1.0f, milliseconds / 100.0f);
            }
            break;
        }
        default: break;
        }
        if (m.going && m.state != 6) {
            const float wanted = std::atan2(-(m.goingTo[0] - body.x), m.goingTo[1] - body.y);
            turnBy = std::remainder(wanted - body.heading, 2.0f * 3.14159265f) * std::min(1.0f, milliseconds / 100.0f);
        }
        int asked = animationWithIdentifier(model, identifier);
        if (asked < 0)
            asked = animationWithIdentifier(model, 1);
        if (asked < 0 && !model.animations.empty())
            asked = 0;
        const AnimationClock clock = moveBody(body, model, asked, milliseconds, turnBy, collision);
        if (m.state == 4 && body.animation == asked && clock == AnimationClock::Ended)
            m.state = 0;
        if (m.going) {
            const float wayX = m.goingTo[0] - m.goingFrom[0], wayY = m.goingTo[1] - m.goingFrom[1];
            const float leftX = m.goingTo[0] - body.x, leftY = m.goingTo[1] - body.y;
            if (wayX * leftX + wayY * leftY <= 0) {
                m.going = false;
                m.arrived = true;
            }
        }
        if (m.turning) {
            // As the hero (FUN_0042a36a): a part of what is left, at the end
            // straight at the place
            const float before = m.turnTime;
            m.turnTime += milliseconds;
            const float target = std::atan2(-(m.turnPoint[0] - body.x), m.turnPoint[1] - body.y);
            if (m.turnTime >= m.turnDuration) {
                body.heading = target;
                m.turning = false;
            } else
                body.heading = turnTowards(body.heading, target, before, m.turnTime, m.turnDuration);
        }
    }
}

void poseMovers(Viewer& v, std::vector<PosedPiece>& out)
{
    if (!v.logicLoaded)
        return;
    for (size_t k = 0; k < v.logic.movers.size(); k++) {
        const LevelMover& m = v.logic.movers[k];
        if (m.state == 5 || m.model < 0 || size_t(m.model) >= v.levelModels.size())
            continue;
        const SkeletonModel& model = v.levelModels[size_t(m.model)];
        std::vector<BoneMatrix> bones;
        if (!m.body.pose.place.empty())
            buildSkeleton(model, m.body.pose, bones);
        else
            poseSkeleton(model, model.animations.size(), 0, bones);
        PosedPiece piece{ &model, {} };
        skinVertices(model, bones, piece.vertices);
        poseShadow(piece, model, bones);
        turnAboutZ(m.body.heading, piece.turn);
        piece.place[0] = m.body.x;
        piece.place[1] = m.body.y;
        piece.place[2] = m.body.z;
        piece.firstTexture = firstTextureOf(v, &model);
        piece.shadow = true;
        piece.shadowFloor = m.body.z;
        moveMouth(v, model, bones, piece, 1 + int(k));
        out.push_back(std::move(piece));
    }
}

// Plays a slot of the level's sound bank made by something at a place of
// the world (FUN_00418c9a): louder on the side of the screen it is on (the
// other side down to 60 of 127), lower away from the camera past 4 m (to a
// third at 15 m), and past 15 m only 8 a side. nullptr: everywhere at full
// volume. loop: it goes round
// until stopped. The voice, or -1
int playSampleAt(Viewer& v, int sample, const float* place, int note = 60, int least = 0, bool loop = false)
{
    if (sample < 0)
        return -1;
    int left = 127, right = 127;
    if (place && v.sceneShown) {
        float inCamera[3];
        worldToCamera(v.scene, place, inCamera);
        if (inCamera[1] > 1.0f) {
            float x, y;
            projectToPicture(v.scene, inCamera, x, y);
            if (x <= 320)
                right = std::clamp(int(x * 127 / 320), 60, 127);
            else
                left = std::clamp(int((640 - x) * 127 / 320), 60, 127);
        }
        const float distance = std::sqrt(inCamera[0] * inCamera[0] + inCamera[1] * inCamera[1] + inCamera[2] * inCamera[2]);
        // (past 15 m, 0x4787E5 with 1500: only the least, 8 a side)
        if (distance > 1500) {
            left = right = 8;
        } else if (distance > 400) {
            const int d = int(distance) - 400;
            left -= d * left * 2 / 3300;
            right -= d * right * 2 / 3300;
            if (left <= 10)
                left = 8;
            if (right <= 10)
                right = 8;
        }
    }
    left = std::max(left, least);
    right = std::max(right, least);
    const int sum = left + right;
    return playSound(sample, float(sum) / 2.0f / 127.0f, float(right) / float(sum), std::pow(2.0f, float(note - 60) / 12.0f),
                     loop);
}

void playLevelSound(Viewer& v, int slot, const float* place)
{
    if (slot >= 0 && size_t(slot) < v.levelSounds.size())
        playSampleAt(v, v.levelSounds[size_t(slot)], place);
}

std::vector<int> bankSamples(Viewer& v, const std::string& file);

// A sound of the weapon in the right hand: one of its slots (+0xC..+0x10 of
// its WEAP chunk) in its own bank, as the note 64 and at least 50 of 127 a
// side (FUN_00469cd4, FUN_0046cda4); loop: it goes round until stopped. The
// voice, or -1
int playWeaponSound(Viewer& v, int which, bool loop = false)
{
    if (v.character >= v.characters.size())
        return -1;
    const Character& c = v.characters[v.character];
    if (c.rightHand >= c.rightHands.size() || which < 0 || which >= 7)
        return -1;
    const HeldPart& part = c.rightHands[c.rightHand];
    const int slot = part.soundSlots[size_t(which)];
    if (slot < 0)
        return -1;
    std::string bank = part.name + ".";  // "weapon/carnby/weapon0." as the game's "weapon\carnby\weapon0."
    for (char& ch : bank)
        if (ch == '/')
            ch = '\\';
    const std::vector<int> samples = bankSamples(v, bank);
    if (size_t(slot) >= samples.size())
        return -1;
    const float at[3] = { v.mover.x, v.mover.y, v.mover.z + 100 };
    return playSampleAt(v, samples[size_t(slot)], at, 64, 50, loop);
}

// The left hand of a number (lefthand\<hero>\handN), or the one held if none
size_t leftHandNumber(const Character& c, int number)
{
    const std::string end = "hand" + std::to_string(number);
    for (size_t k = 0; k < c.leftHands.size(); k++) {
        const std::string& name = c.leftHands[k].name;
        if (name.size() >= end.size() && name.compare(name.size() - end.size(), end.size(), end) == 0)
            return k;
    }
    return c.leftHand;
}

// The moments of the hero's animation that change its left hand
// (FUN_00434409, code 0x66): with 2 the hand held is kept and the radio
// (hand 2) taken (FUN_004497bd, FUN_004493c7); else the hand kept comes back,
// its light as the flashlight's switch says (FUN_004497d4, FUN_0044970b)
void heroHandEvents(Viewer& v)
{
    if (v.character >= v.characters.size())
        return;
    Character& c = v.characters[v.character];
    for (const AnimationEvent& e : v.mover.events) {
        if (e.code != 0x66)
            continue;
        if (e.value == 2) {
            v.savedLeftHand = int(c.leftHand);
            c.leftHand = leftHandNumber(c, 2);
        } else if (v.savedLeftHand >= 0) {
            c.leftHand = size_t(v.savedLeftHand);
            v.savedLeftHand = -1;
        }
        showTitle(v);
    }
}

// The sounds of the moments of the hero's animation passed this frame
// (FUN_00434409): code 100 a footstep, the slot of its value in the table of
// the floor under its feet; code 0x65 with 100, 0x67 or 0x6E the general
// sounds 4, 5 and 9, and with 1 to 3 its weapon's (reloading; with 0 the
// shot leaves, at the shooting animation's first frame: CharacterMover::fired)
void heroSounds(Viewer& v)
{
    if (!v.logicLoaded)
        return;
    const float at[3] = { v.mover.x, v.mover.y, v.mover.z + 100 };
    for (const AnimationEvent& e : v.mover.events) {
        int slot = -1;
        if (e.code == 100 && v.mover.floorKind >= 0 && size_t(v.mover.floorKind) < v.logic.floorSounds.size()
            && e.value < 72)
            slot = v.logic.floorSounds[size_t(v.mover.floorKind)][e.value];
        else if (e.code == 0x65) {
            const int general = e.value == 100 ? 4 : e.value == 0x67 ? 5 : e.value == 0x6E ? 9 : -1;
            if (general >= 0)
                slot = v.logic.generalSounds[size_t(general)];
            // The weapon's: 1 its +0xD, 2 its +0x10 if it has no +0xE, 3 its +0x10
            if (v.character < v.characters.size() && v.characters[v.character].rightHand < v.characters[v.character].rightHands.size()) {
                const HeldPart& part = v.characters[v.character].rightHands[v.characters[v.character].rightHand];
                if (e.value == 1)
                    playWeaponSound(v, 1);
                else if ((e.value == 2 && part.soundSlots[2] < 0) || e.value == 3)
                    playWeaponSound(v, 4);
            }
        }
        playLevelSound(v, slot, at);
    }
    heroHandEvents(v);
}

// The animation (identifier) of the hero hurt by a kind of actor
// (0x4C5F00, 16 kinds a row; the row by where the blow comes from: 0, 1 or 2;
// three more rows, not used here, when FUN_00434197 says so)
int hurtAnimation(int kind, int side)
{
    static const int16_t table[3][16] = {
        { 14, 14, 17, 16, 15, 501, 14, 14, 16, 14, 130, 14, 14, 15, 130, 130 },
        { 14, 14, 23, 16, 15, 501, 14, 14, 16, 14, 130, 14, 14, 15, 130, 130 },
        { 14, 14, 19, 16, 15, 501, 14, 14, 16, 14, 130, 14, 14, 15, 130, 130 },
    };
    if (kind < 0 || kind >= 16 || side < 0 || side > 2)
        return 14;
    return table[side][kind];
}

// A blow of an actor reaches the hero (FUN_00435281, FUN_00435338): it loses
// life and is hurt, with the animation of the blow by the actor's kind and
// where it comes from (case 0x11 of FUN_00436236), or it dies
void hurtHero(Viewer& v, const LevelActor& by, int damage)
{
    int& life = v.scripts.state().life;
    life = std::max(life - damage, 0);
    playLog(v, "blow of actor kind " + std::to_string(by.kind) + ": -" + std::to_string(damage) + ", life "
                   + std::to_string(life));
    // From the hero to the actor, against where the hero looks (0x800 of
    // 4096: half): ahead 2, behind 0, at a side 1
    const float dx = v.mover.x - by.body.x, dy = v.mover.y - by.body.y;
    const float d = std::sqrt(dx * dx + dy * dy);
    const float along = d > 0.01f ? (-std::sin(v.mover.heading) * dx + std::cos(v.mover.heading) * dy) / d : 0.0f;
    const int side = along > 0.5f ? 2 : along < -0.5f ? 0 : 1;
    hitCharacter(v.mover, hurtAnimation(by.kind, side), life < 1);
    v.heroBleeds = true;  // FUN_0043acda
    showTitle(v);
}

// A blow of an object's animation reaches the hero (FUN_00435281 with no
// one): it loses that life and is hurt with the animation 14 (case 0x11 of
// FUN_00436236 with +0xD0 at 0), or it dies
void hurtHeroByObject(Viewer& v, int damage)
{
    int& life = v.scripts.state().life;
    life = std::max(life - damage, 0);
    playLog(v, "blow of an object: -" + std::to_string(damage) + ", life " + std::to_string(life));
    hitCharacter(v.mover, 14, life < 1);
    v.heroBleeds = true;  // FUN_0043acda
    showTitle(v);
}

// Held (state 0x12 of FUN_00436236): each cycle of struggling over takes
// the holder's damage per cycle (FUN_00435338, which may kill the hero);
// broken free, the holder loses its damage while holding and shots hurt it
// again (FUN_00452096)
void heldEffects(Viewer& v)
{
    LevelActor* holder = v.heldBy >= 0 && size_t(v.heldBy) < v.logic.actors.size() ? &v.logic.actors[size_t(v.heldBy)]
                                                                                  : nullptr;
    const NpcCharacteristics* npc = holder && holder->kind >= 0 && holder->kind < kNpcKinds
                                        ? &v.npcs[size_t(holder->kind)]
                                        : nullptr;
    const bool known = npc && !npc->name.empty();
    if (v.mover.holdBites > 0 && known) {
        int& life = v.scripts.state().life;
        life = std::max(life - std::max(npc->holdDamage(), 0) * v.mover.holdBites, 0);
        playLog(v, "held, bitten: life " + std::to_string(life));
        if (life < 1)
            hitCharacter(v.mover, 0, true);
        showTitle(v);
    }
    if (v.mover.holdBroken && holder) {
        if (known)
            holder->life -= std::max(npc->damageWhileHolding(), 0);
        holder->invulnerable = false;
        holder->behaviourFresh = false;  // +0x270: it stops holding and lets go
        playLog(v, "broke free: actor life " + std::to_string(holder->life));
    }
}

// One frame of the brains of the actors that are here or dying, against
// the hero (the character led, or far away if there is none)
bool levelWaits(const Viewer& v);

void updateActors(Viewer& v, float frameMilliseconds)
{
    if (!v.logicLoaded || levelWaits(v))
        return;
    const bool hero = v.character < v.characters.size() && v.placed && !v.still;
    const float heroAt[3] = { hero ? v.mover.x : 1e9f, hero ? v.mover.y : 1e9f, hero ? v.mover.z : 1e9f };
    // Held, the hero cannot be hurt nor grabbed by others (+0x35C off)
    const bool heroAlive = hero && v.mover.state != CharacterState::Dead && v.mover.state != CharacterState::Held;
    // Hurt or held (+0x4C of the hero, FUN_0042f077: its states 0x11 and 0x12)
    const bool heroHit = hero && (v.mover.state == CharacterState::Hurt || v.mover.state == CharacterState::Held);
    for (LevelActor& actor : v.logic.actors) {
        // Its death starts its numbered script, once (FUN_00453878), when
        // its death's animation has played (its class's +0x68 calls it then;
        // started as it began dying, level 6's script took the flyer away
        // before it could fall)
        if (actor.presence == ActorPresence::Done && actor.deathScript >= 0) {
            const int script = actor.deathScript;
            actor.deathScript = -1;
            v.scripts.startEvent(script);
        }
        // Its places to appear: it appears, goes and comes back by itself
        // (FUN_00451012)
        if (const int did = actorPlaces(actor, heroAt, frameMilliseconds)) {
            static const char* const kDid[] = { "", "appears", "goes away", "comes back" };
            playLog(v, "actor " + std::to_string(&actor - v.logic.actors.data()) + " " + kDid[did] + " at its place "
                           + std::to_string(actor.placeAt));
        }
        // A body that the level takes away after a while
        if (actor.presence == ActorPresence::Done && actor.shown && actor.removeAfter >= 0
            && (actor.removeAfter -= frameMilliseconds) < 0)
            actor.shown = false;
        if ((actor.presence != ActorPresence::Here && actor.presence != ActorPresence::Dying
             && actor.presence != ActorPresence::Leaving)
            || actor.model < 0
            || size_t(actor.model) >= v.levelModels.size())
            continue;
        const NpcCharacteristics* npc =
            actor.kind >= 0 && actor.kind < kNpcKinds ? &v.npcs[size_t(actor.kind)] : nullptr;
        std::vector<int> sounds;
        // The beam on it (the game: its model got the flashlight's light,
        // flag 2 of +0x15C, FUN_00418ab3): at its middle, a metre up
        const float middle[3] = { actor.body.x, actor.body.y, actor.body.z + 100 };
        const bool inLight = hero && v.beamOn && flashlightStrength(v.beamPlace, v.beamAim, middle, v.beamShape) > 0.0f;
        // Another actor attacks already (FUN_00452504 with 2: behaviour 2 now or next)
        bool otherAttacks = false;
        for (const LevelActor& other : v.logic.actors)
            otherAttacks = otherAttacks || (&other != &actor && other.presence == ActorPresence::Here && other.behaviour == 2);
        // Another lets the hero go (FUN_00452504 with 0xE or 0x12: the HYBRIDE's)
        actor.othersLetGo = false;
        for (const LevelActor& other : v.logic.actors)
            actor.othersLetGo = actor.othersLetGo
                                || (&other != &actor && (other.behaviour == 0xE || other.behaviour == 0x12));
        const int damage = updateActor(actor, v.levelModels[size_t(actor.model)], heroAt, heroAlive, frameMilliseconds,
                                       v.logic.hasCollision ? &v.logic.collision : nullptr, npc, &sounds, inLight,
                                       v.mover.heading, otherAttacks, &v.logic.ways, heroHit);
        // Its behaviour, in the play log as it changes: where it is and the
        // point of the map of ways it goes to
        const size_t index = size_t(&actor - v.logic.actors.data());
        if (v.actorBehaviourLogged.size() != v.logic.actors.size())
            v.actorBehaviourLogged.assign(v.logic.actors.size(), -1);
        // and its model and animation as they change (to find a model drawn
        // wrong in the player's game)
        if (v.actorAnimationLogged.size() != v.logic.actors.size())
            v.actorAnimationLogged.assign(v.logic.actors.size(), -1);
        if (v.actorBehaviourLogged[index] != actor.behaviour || v.actorAnimationLogged[index] != actor.body.animation) {
            v.actorBehaviourLogged[index] = actor.behaviour;
            v.actorAnimationLogged[index] = actor.body.animation;
            char line[200];
            const int way = actor.wayAt < actor.wayPoints.size() ? actor.wayPoints[actor.wayAt] : -1;
            std::snprintf(line, sizeof(line),
                          "actor %zu kind %d model %d animation %d behaviour %d at %.0f,%.0f,%.0f way %d goal %.0f,%.0f%s",
                          index, actor.kind, actor.model, actor.body.animation, actor.behaviour, double(actor.body.x),
                          double(actor.body.y), double(actor.body.z), way, double(actor.goal[0]), double(actor.goal[1]),
                          actor.invulnerable ? " unhurt" : "");
            playLog(v, line);
        }
        // Set face to face: the hero looks at it (FUN_00452105)
        if (actor.facesHero) {
            actor.facesHero = false;
            if (hero)
                v.mover.heading = std::atan2(-(actor.body.x - v.mover.x), actor.body.y - v.mover.y);
        }
        // It grabs the hero (FUN_004351ad): held for the cycles and presses
        // of its kind
        if (actor.grabsHero >= 0) {
            const int first = actor.grabsHero;
            actor.grabsHero = -1;
            if (heroAlive && v.mover.state != CharacterState::Held) {
                const bool known = npc && !npc->name.empty();
                grabCharacter(v.mover, first, known ? npc->holdCycles() : 1, known ? npc->pressesToGetFree() : 1);
                v.heldBy = int(&actor - v.logic.actors.data());
                playLog(v, "grabbed by actor kind " + std::to_string(actor.kind) + ", animations from "
                               + std::to_string(first));
            }
        }
        // Behaviour 5 got there: its numbered script (FUN_00451853)
        if (actor.goalReached) {
            actor.goalReached = false;
            if (actor.goalScript >= 0)
                v.scripts.startEvent(actor.goalScript);
            actor.goalScript = -1;
        }
        // Its class's brain starts a numbered script (the end of a fight)
        if (actor.startsScript >= 0) {
            playLog(v, "actor kind " + std::to_string(actor.kind) + " starts script " + std::to_string(actor.startsScript));
            v.scripts.startEvent(actor.startsScript);
            actor.startsScript = -1;
        }
        const float at[3] = { actor.body.x, actor.body.y, actor.body.z + 100 };
        if (actor.shakesScreen) {
            actor.shakesScreen = false;
            v.shakeAmplitude = 10;  // FUN_004194cd doubles its 5
            v.shakeLeft = 25;
        }
        // Its sound going round (code 0x309: its kind's sound 8, as the note
        // 0x3C, FUN_0042f16f with 1), and the hero let go as it stops
        // (-2: asked, but no voice: muted, or no sample)
        if (actor.loopSound && actor.loopVoice == -1 && actor.kind >= 0 && actor.kind < 16) {
            const int slot = v.logic.actorSounds[size_t(actor.kind)][8];
            actor.loopVoice = -2;
            if (slot >= 0 && size_t(slot) < v.levelSounds.size())
            {
                const int voice = playSampleAt(v, v.levelSounds[size_t(slot)], at, 60, 0, true);
                actor.loopVoice = voice >= 0 ? voice : -2;
            }
            playLog(v, "actor " + std::to_string(index) + " sound going round: slot " + std::to_string(slot));
        } else if (!actor.loopSound && actor.loopVoice != -1) {
            if (actor.loopVoice >= 0)
                stopVoice(actor.loopVoice);
            actor.loopVoice = -1;
        }
        if (actor.letsHeroGo) {
            actor.letsHeroGo = false;
            if (hero) {
                letCharacterGo(v.mover);
                playLog(v, "actor " + std::to_string(index) + " lets the hero go");
            }
        }
        for (int sound : sounds) {
            if (actor.kind < 0 || actor.kind >= 16)
                continue;
            if (sound >= 0 && sound < 24)
                playLevelSound(v, v.logic.actorSounds[size_t(actor.kind)][size_t(sound)], at);
            // Its steps: the floor's table has the hero's 8 slots, then 4 for
            // each kind of actor (FUN_0044cbaf: +0x10 + kind x 8)
            const int step = sound - kStepSound;
            const int floor = actor.body.floorKind;
            if (step >= 0 && step < 4 && floor >= 0 && size_t(floor) < v.logic.floorSounds.size())
                playLevelSound(v, v.logic.floorSounds[size_t(floor)][size_t(8 + 4 * actor.kind + step)], at);
        }
        if (damage > 0 && heroAlive && v.mover.state != CharacterState::Dead)
            hurtHero(v, actor, damage);
    }
}

void loadLogic(Viewer& v);
void rememberObjects(Viewer& v);
void recallObjects(Viewer& v);
void rememberActors(Viewer& v);
void recallActors(Viewer& v);
void placeCharacterAtStart(Viewer& v, bool keepCamera);

// The hero lies dead (its death's animation over, +0x4D; the time kept in
// +0x33C): 5 seconds later, or at the use button, the game is lost
// (readHeroControls 0x438920 -> FUN_0044d344 with 1: the picture
// \DOC\GAMEOVER, then the title)
void loseAfterDeath(Viewer& v, uint32_t buttons)
{
    if (v.mover.state != CharacterState::Dead || !v.mover.lying || v.gameOver || v.endGameAsked >= 0)
        return;
    if (v.mover.sinceDeath > 4999 || (buttons & kButtonAction))
        v.endGameAsked = 1;
}

// The actors of the level that are drawn, where their
// bodies are, in the pose their brains left (or standing in the first
// animation of their model, if their brains have not run)
void poseLevelActors(const Viewer& v, std::vector<PosedPiece>& out)
{
    if (!v.logicLoaded)
        return;
    for (const LevelActor& actor : v.logic.actors) {
        // Drawn as its model's look says (the game draws the model by its own
        // flag: FUN_00416ea6): hidden, while an animation on its model shows
        // it (its going away with its effect fading out)
        const size_t index = size_t(&actor - v.logic.actors.data());
        const bool fading = index < v.actorEffects.size() && v.actorEffects[index].player.playing()
                            && v.actorEffects[index].look.shown;
        if ((!actor.shown && !fading) || actor.model < 0 || size_t(actor.model) >= v.levelModels.size())
            continue;
        const SkeletonModel& model = v.levelModels[size_t(actor.model)];
        std::vector<BoneMatrix> bones;
        if (!actor.body.pose.place.empty())
            buildSkeleton(model, actor.body.pose, bones);
        else {
            size_t animation = model.animations.size();  // the rest pose
            float time = 0;
            if (!model.animations.empty() && model.animations[0].length > 0) {
                animation = 0;
                time = float(milliseconds() % model.animations[0].length);
            }
            poseSkeleton(model, animation, time, bones);
        }
        PosedPiece piece{ &model, {} };
        skinVertices(model, bones, piece.vertices);
        poseShadow(piece, model, bones);
        turnAboutZ(actor.body.heading, piece.turn);
        piece.place[0] = actor.body.x;
        piece.place[1] = actor.body.y;
        piece.place[2] = actor.body.z;
        piece.firstTexture = firstTextureOf(v, &model);
        piece.shadow = true;
        piece.shadowFloor = actor.body.z;
        const size_t k = size_t(&actor - v.logic.actors.data());
        if (k < v.actorEffects.size()) {
            piece.look = v.actorEffects[k].look;
            if (!piece.look.shown)
                continue;
        }
        out.push_back(std::move(piece));
    }
    // The lights the actors leave as they die: the effects' model 5 or 6
    for (const Viewer::ActorEffects& effects : v.actorEffects) {
        const SkeletonModel* flash = effectModel(v, effects.flashModel);
        if (!effects.flashShown || !flash || !effects.flashLook.shown)
            continue;
        const SkeletonModel& model = *flash;
        std::vector<BoneMatrix> bones;
        poseSkeleton(model, 0, effects.flashTime, bones);
        PosedPiece piece{ &model, {} };
        skinVertices(model, bones, piece.vertices);
        turnAboutZ(effects.flashHeading, piece.turn);
        std::memcpy(piece.place, effects.flashPlace, sizeof(piece.place));
        piece.firstTexture = firstTextureOf(v, &model);
        piece.look = effects.flashLook;
        out.push_back(std::move(piece));
    }
    // The TRICERAPTORS' rays (FUN_00429028): the effects' model 7 with its z
    // along the ray, stretched by the ray's length / 200 (its +0x24); hidden
    // with that times 4096 not between 1 and 32768
    for (const Viewer::ActorEffects& effects : v.actorEffects) {
        const SkeletonModel* ray = effectModel(v, 7);
        if (!effects.rayShown || !ray)
            continue;
        float dir[3];
        for (int i = 0; i < 3; i++)
            dir[i] = effects.rayTo[i] - effects.rayFrom[i];
        const float length = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        const float stretch = length / 200.0f;
        if (stretch * 4096.0f >= 32768.0f || stretch * 4096.0f <= 1.0f)
            continue;
        for (float& d : dir)
            d /= length;
        // FUN_00429240: its x the ray across (0, 0, -1), its y x across the ray
        float side[3] = { -dir[1], dir[0], 0 };
        const float sideLength = std::sqrt(side[0] * side[0] + side[1] * side[1]);
        if (sideLength < 1e-4f) {
            side[0] = 1;
            side[1] = 0;
        } else {
            side[0] /= sideLength;
            side[1] /= sideLength;
        }
        const float up[3] = { side[1] * dir[2] - side[2] * dir[1], side[2] * dir[0] - side[0] * dir[2],
                              side[0] * dir[1] - side[1] * dir[0] };
        const SkeletonModel& model = *ray;
        float time = effects.rayTime;
        if (!model.animations.empty() && model.animations[0].length > 0)
            time = std::fmod(time, float(model.animations[0].length));
        std::vector<BoneMatrix> bones;
        poseSkeleton(model, 0, time, bones);
        PosedPiece piece{ &model, {} };
        skinVertices(model, bones, piece.vertices);
        for (int i = 0; i < 3; i++) {
            piece.turn[3 * i] = side[i];
            piece.turn[3 * i + 1] = up[i];
            piece.turn[3 * i + 2] = dir[i] * stretch;
        }
        std::memcpy(piece.place, effects.rayFrom, sizeof(piece.place));
        piece.firstTexture = firstTextureOf(v, &model);
        out.push_back(std::move(piece));
    }
}

// Puts the character on the floor seen at a point of the 640x480 picture,
// keeping its heading, and onto the floor of the collision map there. False
// if there is no floor there
bool placeCharacter(Viewer& v, float pictureX, float pictureY)
{
    float onFloor[3], world[3];
    if (!v.sceneShown || !pickFloor(v.scene, pictureX, pictureY, onFloor))
        return false;
    cameraToWorld(v.scene, onFloor, world);
    v.mover.x = world[0];
    v.mover.y = world[1];
    v.mover.z = world[2];
    if (v.logic.hasCollision)
        standOnFloor(v.mover, v.logic.collision);
    v.placed = true;
    v.stepKnown = false;  // put there, not walked: no trigger walls crossed
    return true;
}

// Shows a camera of the level by its number, if it has it and it is not the
// one shown
void showCameraNumber(Viewer& v, int number, bool lens = false)
{
    const auto found = std::find(v.cameras.begin(), v.cameras.end(), number);
    if (found == v.cameras.end() || size_t(found - v.cameras.begin()) == v.cameraIndex)
        return;
    v.cameraIndex = size_t(found - v.cameras.begin());
    // The lens's mark, as asked (FUN_0044bd11 keeps it only when the camera changes)
    v.lensLevel = lens ? currentLevel(v) : -1;
    v.lensCamera = lens ? number : -1;
    showCamera(v);
}

// The level the hero is in, visited: the map shows it (enterLevel,
// FUN_004321a5: 0x40 of its byte of the game's state)
void markLevelVisited(Viewer& v)
{
    if (v.levelIndex < v.levels.size()) {
        const int level = v.levels[v.levelIndex];
        if (level >= 0 && level < 256)
            v.scripts.state().levels[level] |= 0x40;
    }
}

// Puts the character where it comes into the level, as the game does
// (FUN_0044b91b): by the way in from the level left last (FUN_0044b3e1), with
// the camera of that way, and runs the level's script and the way's (which
// may choose another camera). With keepCamera (a camera asked for, a
// character changed) the camera stays and the way's script is not run. If the
// level does not say, on the floor in the middle of the picture (or lower)
void placeCharacterAtStart(Viewer& v, bool keepCamera)
{
    markLevelVisited(v);
    v.placed = false;
    v.stepKnown = false;
    const LevelEntry* entry = v.logicLoaded ? chooseEntry(v.logic, v.fromLevel) : nullptr;
    if (entry) {
        v.mover.x = entry->place[0];
        v.mover.y = entry->place[1];
        v.mover.z = entry->place[2];
        v.mover.heading = entry->heading;
        if (v.logic.hasCollision)
            standOnFloor(v.mover, v.logic.collision);
        v.placed = true;
        if (!keepCamera)
            showCameraNumber(v, entry->camera);
        v.scripts.startScript(v.logic.levelScript);
        if (!keepCamera)
            v.scripts.startScript(entry->script);
        return;
    }
    for (float y : { 0.5f, 0.7f, 0.85f, 0.3f })
        if (placeCharacter(v, 0.5f * kViewWidth, y * kViewHeight))
            return;
}

// A sample of SOUND2 by its name (loaded the first time), -1 if none
int sampleNamed(Viewer& v, const std::string& name)
{
    // The music's clock asks too, on its own thread
    static std::mutex lock;
    std::lock_guard<std::mutex> hold(lock);
    if (name.empty())
        return -1;
    const auto known = v.loadedSounds.find(name);
    if (known != v.loadedSounds.end())
        return known->second;
    const int sound = loadSound((std::filesystem::path(v.data) / "Sound2" / (name + ".wav")).string());
    v.loadedSounds[name] = sound;
    return sound;
}

// The samples of the slots of the sound bank of a data file (its name as
// the game's table has it), -1 where there is none
std::vector<int> bankSamples(Viewer& v, const std::string& file)
{
    std::vector<int> samples;
    const auto bank = v.soundBanks.files.find(file);
    if (bank != v.soundBanks.files.end())
        for (const std::string& name : bank->second)
            samples.push_back(sampleNamed(v, name));
    return samples;
}

// Loads the samples of the sound bank of a level's file (the slots that
// function 45 of the scripts plays): SOUND2\<name>.wav
void loadLevelSounds(Viewer& v, const char* file)
{
    // The sounds playing go on to their end: the game lets go of the old
    // bank's notes only once the new level's file is read (FUN_0049a1ea ->
    // FUN_0049a195), after its seconds of loading; the stairs' scream of
    // level 30 sounds whole into level 31's loading
    v.soundVoices.clear();
    v.levelSoundBank = levelSoundBankName(currentLevel(v), file);
    v.levelSounds = bankSamples(v, v.levelSoundBank);
}

// Plays what the scripts asked for this frame (functions 45, 47, 48): a slot
// as a note (60 its own pitch, each step a semitone), with the volumes left
// and right made a volume and a pan as the game does (FUN_0049a393)
// What the scripts asked of the music and the ambient sounds (functions 93,
// 94, 51, 52, 53, 95), done on the music player
// The record of what plays on a channel (made if there is none)
// The volume a silent channel comes back to when none was heard before
// (the one level 30 gives the music of the garden, its numbered script 6)
constexpr int kMusicHeardVolume = 80;

// The bank (0 or 1) of a file of midi\ and the names of its sequences, read
// once; -1 if it cannot be read
int musicFileBank(Viewer& v, const std::string& file, std::vector<std::string>& sequences)
{
    auto known = v.musicFileBanks.find(file);
    if (known == v.musicFileBanks.end()) {
        MusicFile f;
        std::pair<int, std::vector<std::string>> bank(-1, {});
        if (loadMusicFile(v.data, file, f)) {
            bank.first = f.bank;
            for (const MusicSequence& q : f.sequences)
                bank.second.push_back(q.name);
        }
        known = v.musicFileBanks.emplace(file, std::move(bank)).first;
    }
    sequences = known->second.second;
    return known->second.first;
}

// A file of midi\ loaded, kept for a saved game: it takes the place of the
// one in its bank (the game keeps one a bank, FUN_00432f63)
void keepMusicFile(Viewer& v, const std::string& file)
{
    std::vector<std::string> sequences;
    const int bank = musicFileBank(v, file, sequences);
    v.musicFiles.erase(std::remove_if(v.musicFiles.begin(), v.musicFiles.end(),
                                      [&](const std::string& f) {
                                          return f == file || (bank >= 0 && musicFileBank(v, f, sequences) == bank);
                                      }),
                       v.musicFiles.end());
    v.musicFiles.push_back(file);
}

// The channels kept for a saved game that the scripts no longer have (their
// file replaced in its bank) are dropped
void dropFreedMusicChannels(Viewer& v)
{
    v.musicChannels.erase(std::remove_if(v.musicChannels.begin(), v.musicChannels.end(),
                                         [&](const SavedMusicChannel& c) {
                                             return v.scripts.musicChannelSequence(c.channel) != c.sequence;
                                         }),
                          v.musicChannels.end());
}

SavedMusicChannel& musicChannelOf(Viewer& v, int channel)
{
    for (SavedMusicChannel& c : v.musicChannels)
        if (c.channel == channel)
            return c;
    v.musicChannels.push_back(SavedMusicChannel());
    v.musicChannels.back().channel = channel;
    return v.musicChannels.back();
}

void playScriptMusic(Viewer& v)
{
    for (const LevelScripts::MusicRequest& r : v.scripts.takeMusicRequests()) {
        switch (r.kind) {
        case LevelScripts::MusicRequest::Load: {
            v.music.loadFile(v.data, r.name);
            std::vector<std::string> sequences;
            playLog(v, "music file " + r.name + " in bank " + std::to_string(musicFileBank(v, r.name, sequences)));
            keepMusicFile(v, r.name);
            dropFreedMusicChannels(v);
            break;
        }
        case LevelScripts::MusicRequest::Play: {
            v.music.play(r.channel, r.name, r.a, r.b, r.c, r.d);
            SavedMusicChannel& c = musicChannelOf(v, r.channel);
            c.sequence = r.name;
            c.left = r.a;
            c.right = r.b;
            c.section = r.c;
            c.repeats = r.d;
            if (r.a > 0 || r.b > 0) {
                c.heardLeft = r.a;
                c.heardRight = r.b;
            }
            break;
        }
        case LevelScripts::MusicRequest::Section: {
            SavedMusicChannel& c = musicChannelOf(v, r.channel);
            if (c.section != r.a || c.repeats != r.b)  // some scripts ask every frame
                playLog(v, "music channel " + std::to_string(r.channel) + " section " + std::to_string(r.a) + " times "
                               + std::to_string(r.b));
            v.music.setSection(r.channel, r.a, r.b);
            c.section = r.a;
            c.repeats = r.b;
            // Ours: a section chosen on a channel that faded out comes back
            // to its last volume heard in 4 seconds (level 30 fades the
            // music of the garden out after 2 minutes, and the tension of
            // the dogs of level 131, on that music, was not heard)
            if (c.left == 0 && c.right == 0) {
                const bool heard = c.heardLeft > 0 || c.heardRight > 0;
                const int left = heard ? c.heardLeft : kMusicHeardVolume;
                const int right = heard ? c.heardRight : kMusicHeardVolume;
                playLog(v, "music channel " + std::to_string(r.channel) + " silent: back to " + std::to_string(left)
                               + "," + std::to_string(right));
                v.music.fade(r.channel, left, right, 4);
                c.left = left;
                c.right = right;
            }
            break;
        }
        case LevelScripts::MusicRequest::Stop:
            v.music.stop(r.channel);
            v.musicChannels.erase(std::remove_if(v.musicChannels.begin(), v.musicChannels.end(),
                                                 [&](const SavedMusicChannel& c) { return c.channel == r.channel; }),
                                  v.musicChannels.end());
            break;
        case LevelScripts::MusicRequest::Volume:
        case LevelScripts::MusicRequest::Fade:
            if (r.kind == LevelScripts::MusicRequest::Volume)
                v.music.setVolume(r.channel, r.a, r.b);
            else
                v.music.fade(r.channel, r.a, r.b, r.c);
            musicChannelOf(v, r.channel).left = r.a;
            musicChannelOf(v, r.channel).right = r.b;
            if (r.a > 0 || r.b > 0) {
                musicChannelOf(v, r.channel).heardLeft = r.a;
                musicChannelOf(v, r.channel).heardRight = r.b;
            }
            break;
        }
    }
}

void playScriptSounds(Viewer& v)
{
    playScriptMusic(v);
    for (const LevelScripts::SoundRequest& r : v.scripts.takeSoundRequests()) {
        switch (r.kind) {
        case LevelScripts::SoundRequest::Play: {
            const auto before = v.soundVoices.find(r.handle);  // the channel plays the new one
            if (before != v.soundVoices.end())
                stopVoice(before->second);
            const int sound = r.slot >= 0 && size_t(r.slot) < v.levelSounds.size() ? v.levelSounds[size_t(r.slot)] : -1;
            const int sum = std::max(r.left, 0) + std::max(r.right, 0);
            const float volume = std::min(float(sum) / 2.0f / 127.0f, 1.0f);
            const float pan = sum > 0 ? float(std::max(r.right, 0)) / float(sum) : 0.5f;
            const float pitch = std::pow(2.0f, float(r.note - 60) / 12.0f);
            v.soundVoices[r.handle] = playSound(sound, volume, pan, pitch);
            break;
        }
        case LevelScripts::SoundRequest::Stop: {
            const auto voice = v.soundVoices.find(r.handle);
            if (voice != v.soundVoices.end())
                stopVoice(voice->second);
            break;
        }
        case LevelScripts::SoundRequest::StopAll:
            stopAllVoices();
            break;
        }
    }
}

// Loads the logic of the level for the chosen character (or Carnby's, with
// none chosen; or the other one's if the level has no file for it)
// A number by chance from 0 to 1
float chance01()
{
    return float(std::rand()) / float(RAND_MAX);
}

// The bullets of the aiming screen of each weapon of both heroes ("BALLES" of
// weapon\<hero>\weaponN, FUN_0041619a), put in a free part of the menus'
// image (from 1600, 600; a row a hero)
void loadBulletPictures(Viewer& v)
{
    if (!v.menuLoaded)
        return;
    const char* heroes[] = { "carnby", "aline" };
    for (int h = 0; h < 2; h++)
        for (int w = 0; w < 10; w++) {
            FlarePicture picture;
            const std::string file = std::string("weapon/") + heroes[h] + "/weapon" + std::to_string(w);
            if (!loadNamedTexture(v.data, file, "BALLES", picture))
                continue;
            const int x = 1600 + 40 * w, y = 600 + 40 * h;
            for (int py = 0; py < picture.height; py++)
                for (int px = 0; px < picture.width; px++)
                    v.menu.atlas[size_t(y + py) * size_t(v.menu.atlasWidth) + size_t(x + px)] =
                        picture.rgba[size_t(py) * size_t(picture.width) + size_t(px)];
            v.menu.placed.push_back({ std::string("BALLES_") + heroes[h] + std::to_string(w), x, y, picture.width, picture.height });
        }
}

void findMuzzle(Viewer& v, const Character& c, const std::vector<BoneMatrix>& bones);
void heroSplashes(Viewer& v, const Character& c, const std::vector<BoneMatrix>& bones, int frameMilliseconds);
void heroBlood(Viewer& v, const std::vector<BoneMatrix>& bones, int frameMilliseconds);
void weaponFired(Viewer& v, const Character& c);
void useWeaponEmitters(Viewer& v, const HeldPart& part);
void startMuzzleLight(Viewer& v, const HeldPart& part);
// The lights the weapons' and actors' property animations drive that are on
// now, with their places (animatedLights)
struct ShownLight {
    const LightLook* look;
    float place[3];
};
std::vector<ShownLight> animatedLights(const Viewer& v);
// The weapon's lights (the muzzle's and the lightning bolts')
std::vector<Viewer::WeaponLight*> weaponLights(Viewer& v)
{
    std::vector<Viewer::WeaponLight*> out{ &v.muzzleLight };
    for (Viewer::WeaponLight& l : v.boltLights)
        out.push_back(&l);
    return out;
}

// The particle systems of a level's file and what uses them: an emitter for
// each thing of the level (shown always with its flag 0x01, FUN_0044f5b5) and
// the rain, if the level has it (flag 0x02, its system at +0x3F1; on from the
// start with flag 0x04; FUN_0044a39d)
void loadLevelParticles(Viewer& v, const char* file)
{
    loadParticleSystems(v.data, currentLevel(v), file, v.particleSystems);
    // The glint of the items (FUN_004155b8: "BLINK" of the level's bank)
    v.blink = FlarePicture();
    loadNamedTexture(v.data, "levels/" + std::to_string(currentLevel(v)) + "/" + file, "BLINK", v.blink);
    // The weapons' smoke after the level's systems (before any emitter points
    // at them)
    v.weaponSystemsAt.clear();
    v.weaponEmitters.clear();
    v.boltEmitters.clear();
    v.weaponEmittersOf = nullptr;
    if (v.character < v.characters.size())
        for (const HeldPart& part : v.characters[v.character].rightHands) {
            v.weaponSystemsAt[&part] = v.particleSystems.size();
            v.particleSystems.insert(v.particleSystems.end(), part.systems.begin(), part.systems.end());
            v.projectileSystemsAt[&part] = v.particleSystems.size();
            v.particleSystems.insert(v.particleSystems.end(), part.trailSystems.begin(), part.trailSystems.end());
            v.particleSystems.insert(v.particleSystems.end(), part.blastSystems.begin(), part.blastSystems.end());
        }
    v.projectiles.clear();
    v.thingEmitters.clear();
    v.thingShown.clear();
    for (const LevelThing& thing : v.logic.things) {
        const ParticleSystem* system = thing.system >= 0 && size_t(thing.system) < v.particleSystems.size()
                                           ? &v.particleSystems[size_t(thing.system)]
                                           : nullptr;
        ParticleEmitter emitter(system);
        std::memcpy(emitter.place, thing.place, sizeof(thing.place));
        // Turned by its three angles (FUN_00417b2a, FUN_0041f891: its matrix
        // turned about z, y and x as a model's bone), the only turn of its
        // effects of kinds 2 and 3 (FUN_0041fb29 through FUN_00420850)
        turnLikeBone(thing.angles, emitter.frame);
        v.thingEmitters.push_back(std::move(emitter));
        v.thingShown.push_back((thing.flags & 1) ? -1 : 0);
    }
    loadPropertyAnimations(v.data, currentLevel(v), file, v.propertyAnimations);
    // The lights of the list +0x3C8: shown at first by their flag 0x01, dark
    // until function 130 plays their animation
    v.otherLights.clear();
    for (const LevelOther& other : v.logic.others) {
        Viewer::OtherLight light;
        light.look.shown = (other.flags & 1) != 0;
        light.starts = other.starts;
        v.otherLights.push_back(light);
    }
    // The objects' parts
    v.objectParts.clear();
    for (const LevelObject& object : v.logic.objects) {
        Viewer::ObjectParts parts;
        for (int k = 0; k < 4; k++) {
            const int system = object.partSystem[k];
            parts.emitters.emplace_back(system >= 0 && size_t(system) < v.particleSystems.size()
                                            ? &v.particleSystems[size_t(system)]
                                            : nullptr);
        }
        v.objectParts.push_back(std::move(parts));
    }
    // The actors' effects: the slots of kind 4 are those of another slot
    v.actorEffects.clear();
    for (const LevelActor& actor : v.logic.actors) {
        Viewer::ActorEffects effects;
        for (int e = 0; e < 24; e++) {
            int kind = actor.effectKind[e], number = actor.effectNumber[e];
            if (kind == 4 && number >= 0 && number < 24) {
                kind = actor.effectKind[number];
                number = actor.effectNumber[number];
            }
            const bool system = kind == 1 && (e & 3) != 3 && number >= 0 && size_t(number) < v.particleSystems.size();
            effects.emitters.emplace_back(system ? &v.particleSystems[size_t(number)] : nullptr);
        }
        const auto systemOf = [&](int number) {
            return number >= 0 && size_t(number) < v.particleSystems.size() ? &v.particleSystems[size_t(number)]
                                                                             : nullptr;
        };
        if (actor.kind == 5)
            for (int k = 0; k < 3; k++) {
                effects.splashes[k] = ParticleEmitter(systemOf(v.logic.splashSystem));
                effects.thrashes[k] = ParticleEmitter(systemOf(v.logic.thrashSystem));
            }
        if ((actor.kind == 10 || actor.kind == 15) && (v.logic.flags & 8))
            for (int k = 0; k < 2; k++)
                effects.splashes[k] = ParticleEmitter(systemOf(v.logic.splashSystem));
        for (ParticleEmitter& e : effects.eyes)
            e = ParticleEmitter(systemOf(actor.eyeSystem));
        v.actorEffects.push_back(std::move(effects));
    }
    const int rain = v.logic.rainSystem;
    v.rain = ParticleEmitter((v.logic.flags & 2) && rain >= 0 && size_t(rain) < v.particleSystems.size()
                                 ? &v.particleSystems[size_t(rain)]
                                 : nullptr);
    v.rainOn = (v.logic.flags & 4) != 0;
    v.rainFresh = true;
    // The hero's splashes, if the level has them (flag 0x08, FUN_0043a4fd)
    const auto systemOf = [&](int number) {
        return (v.logic.flags & 8) && number >= 0 && size_t(number) < v.particleSystems.size()
                   ? &v.particleSystems[size_t(number)]
                   : nullptr;
    };
    for (ParticleEmitter& e : v.heroSplashes)
        e = ParticleEmitter(systemOf(v.logic.splashSystem));
    v.heroRing = ParticleEmitter(systemOf(v.logic.ringSystem));
    // The blood, in every level that has one (FUN_0043a3e0)
    const int blood = v.logic.bloodSystem;
    v.heroBlood = ParticleEmitter(blood >= 0 && size_t(blood) < v.particleSystems.size()
                                      ? &v.particleSystems[size_t(blood)]
                                      : nullptr);
    v.heroBleeds = false;
    v.waterHeight = 2.0f;
    v.flashLeft = 0;
    v.flareHand = nullptr;  // the glows' image is made again with these textures
}

void loadLogic(Viewer& v)
{
    // The hero's file of the level (loadLevelData, 0x44BEBD:
    // \LEVELS\%d\%s%02d): its name and the level's value in the game's state
    // (+0x274, low 4 bits, levelValue): 1 from a new game, the scripts change
    // it as the story goes on (function 31: level 33's Carnby02 has other
    // monsters). Ours: then the version 01, if that one is missing
    std::vector<std::string> files;
    if (v.character < v.characters.size()) {
        const std::string own = v.characters[v.character].file;
        const int level = currentLevel(v);
        const int value = level >= 0 && level < 256 ? v.scripts.state().levels[level] & 0x0F : 1;
        char number[8];
        std::snprintf(number, sizeof(number), "%02d", std::max(value, 1));
        files.push_back(own.substr(0, own.size() - 2) + number);
        files.push_back(own);
    }
    files.push_back("Carnby01");
    files.push_back("Aline01");
    v.logicLoaded = false;
    v.levelModels.clear();
    v.effectModels.clear();
    v.jaws.clear();
    // The zones of the level before are gone: the hero is in none of these
    v.inZone.clear();
    v.zonesIn.clear();
    v.actionZone = -1;
    for (const std::string& name : files)
        if ((v.logicLoaded = loadLevelLogic(v.data, currentLevel(v), name, v.logic))) {
            const char* file = name.c_str();
            playLog(v, "level file " + name);
            loadSkeletonModels(v.data, currentLevel(v), file, v.levelModels);
            v.effectModels = loadEffectModels(v.data, currentLevel(v), file);
            // The hero as this level's file has it (its clothes): the model of
            // +0x38C of its bank (loadLevelData -> initHero), if it is the
            // hero's own file and has the same skeleton
            const bool ownFile = v.character < v.characters.size() && &name - files.data() < 2;
            if (ownFile
                && v.logic.heroModel >= 0 && size_t(v.logic.heroModel) < v.levelModels.size()) {
                SkeletonModel& hero = v.characters[v.character].model;
                const SkeletonModel& own = v.levelModels[size_t(v.logic.heroModel)];
                if (own.bones.size() == hero.bones.size() && !own.vertices.empty())
                    hero = own;
            }
            loadLevelParticles(v, file);
            loadLevelSounds(v, file);
            break;
        }
    showViewerTextures(v);
    // The actors' life from the start (FUN_00450c42: NpcCarac.csv), for the
    // scripts that ask it (function 81)
    for (LevelActor& actor : v.logic.actors)
        if (actor.kind >= 0 && actor.kind < kNpcKinds && !v.npcs[size_t(actor.kind)].name.empty()) {
            actor.life = v.npcs[size_t(actor.kind)].life();
            actor.lifeGiven = true;
        }
    if (!v.logic.actors.empty()) {
        std::string kinds = "level actors (kinds):";
        for (const LevelActor& actor : v.logic.actors)
            kinds += " " + std::to_string(actor.kind);
        playLog(v, kinds);
    }
    v.scripts.setLevel(v.logicLoaded ? &v.logic : nullptr, currentLevel(v));
    v.scripts.setWeapons(v.character < v.characters.size() ? &v.characters[v.character].weapons : nullptr);
    v.stepKnown = false;
}

// Goes to another level as a script asked (function 4, FUN_0044dd12): the
// character comes in by the way from the level it leaves
void leadHero(Viewer& v, bool led);
int actionVariation(const Character& c, bool flashlightOn);
bool reloadInventoryItem(Viewer& v, int item);
void startActorEffects(Viewer& v, size_t actor, int first);

// The fade, the shaking, the bands, the line and the object's model go at
// a new level (the game's scene and hero are made again)
void clearScreenEffects(Viewer& v)
{
    v.fadeOn = false;
    v.fadeWaiting = false;
    v.sceneFadeHold = 0;
    v.shakeLeft = 0;
    v.bandsOn = false;
    v.bands = 0;
    v.onPath = false;
    v.heroObject = -1;
    setCinemaBands(0);
    setSceneFade(0, 0);
    setSceneShake(0, 0);
}

// The level's things kept (flag 0x01) write whether they are seen to the
// game's state (FUN_00468a66: on leaving the level, FUN_00468a48, and on
// saving, FUN_0046938f with 2)
void rememberObjects(Viewer& v)
{
    if (!v.logicLoaded)
        return;
    for (const LevelObject& o : v.logic.objects)
        if (o.memory >= 0 && o.memory < 256)
            v.scripts.state().objects[o.memory] = uint8_t(1 | (o.visible ? 2 : 0) | (o.shadowVisible ? 4 : 0));
}

// What the level's actors are, kept in the game's state as the level is
// left or the game saved (FUN_004555ef, each actor's method +0x50): their
// presence (going away counts as away and hidden), behaviour, life, shown, shots not
// hurting them and the way point they go to. Not where they are: back in
// the level they stand at their place in it
void rememberActors(Viewer& v)
{
    if (!v.logicLoaded)
        return;
    for (LevelActor& a : v.logic.actors) {
        if (a.memory < 0 || a.memory >= 256)
            continue;
        // Going away counts as away and hidden (+0x2B2 4 to 0, +0x27C to 0)
        if (a.presence == ActorPresence::Leaving) {
            a.presence = ActorPresence::Away;
            a.shown = false;
        }
        // Ours: a life not given yet (its class gives it on its first turn)
        // as 0x3FF, so it comes back not given
        const uint32_t life = !a.lifeGiven ? 0x3FFu : uint32_t(std::clamp(a.life, 0, 0x3FE));
        const uint32_t first = 1u | (uint32_t(a.behaviour) & 0xFF) << 1 | life << 9 | (a.shown ? 1u : 0u) << 20
                               | (a.invulnerable ? 1u : 0u) << 21 | (uint32_t(a.goalMarker) & 0xFF) << 22;
        const uint32_t second = 0xFFu | (uint32_t(int(a.presence)) & 3) << 12;
        v.scripts.state().actors[a.memory][0] = first;
        v.scripts.state().actors[a.memory][1] = second;
    }
}

// And take it back as the level is made, before its script runs
// (FUN_00455422, each actor's method +0x4C): its behaviour starts afresh
void recallActors(Viewer& v)
{
    if (!v.logicLoaded)
        return;
    for (LevelActor& a : v.logic.actors) {
        if (a.memory < 0 || a.memory >= 256)
            continue;
        const uint32_t first = v.scripts.state().actors[a.memory][0];
        const uint32_t second = v.scripts.state().actors[a.memory][1];
        if ((first & 1) == 0)
            continue;
        a.presence = ActorPresence(int(second >> 12 & 3));
        a.behaviour = int(first >> 1 & 0xFF);
        a.behaviourFresh = true;
        const int life = int(first >> 9 & 0x3FF);
        a.lifeGiven = life != 0x3FF;
        a.life = a.lifeGiven ? life : -1;
        a.shown = (first >> 20 & 1) != 0;
        // Ours: saves of older versions kept one that was going away shown
        if (a.presence == ActorPresence::Away)
            a.shown = false;
        a.invulnerable = (first >> 21 & 1) != 0;
        const int goal = int(first >> 22 & 0xFF);
        a.goalMarker = goal == 0xFF ? -1 : goal;
        a.wayPoints.clear();
    }
}

// And take it back as the level is made (FUN_004689de, from FUN_0046850c and
// on loading), before its script runs
void recallObjects(Viewer& v)
{
    if (!v.logicLoaded)
        return;
    for (LevelObject& o : v.logic.objects) {
        if (o.memory < 0 || o.memory >= 256)
            continue;
        const uint8_t kept = v.scripts.state().objects[o.memory];
        if (kept & 1) {
            o.visible = (kept & 2) != 0;
            o.shadowVisible = (kept & 4) != 0;
        }
    }
    // Ours: the Charms of Saving of Carnby's levels 3 and 145 (their things
    // kept at 131 and 66) are both taken only while story bit 3 is off (zone
    // 4 of level 3, zone 12 of level 145); once one is taken the other can
    // never be, so it is not shown either
    struct SharedCharm {
        int level;
        int memory;
    };
    constexpr SharedCharm kSharedCharms[] = { { 3, 131 }, { 145, 66 } };
    constexpr int kSharedCharmStory = 3;
    if (v.character != 0 || !(v.scripts.state().story[kSharedCharmStory >> 3] & (1 << (kSharedCharmStory & 7))))
        return;
    for (const SharedCharm& charm : kSharedCharms) {
        if (charm.level != currentLevel(v))
            continue;
        for (LevelObject& o : v.logic.objects)
            if (o.memory == charm.memory && o.visible) {
                o.visible = false;
                o.shadowVisible = false;
                playLog(v, "charm already taken elsewhere: not shown");
            }
    }
}

// The radio scene of no message by hero, as a game starts (FUN_0044d0a3:
// Aline's +8 is 0: 104; Carnby 103)
void setHeroRadio(Viewer& v)
{
    v.scripts.setDefaultRadio(v.character == 1 ? 104 : 103);
}

// What another game left going ends (on loading, a new game, the title):
// its radio scene, its voice, its subtitle and the hero led by a scene
void endScenes(Viewer& v)
{
    v.radio.stop();
    leadHero(v, false);
    v.voiceHandle = -1;
    v.scripts.setSubtitle("");
}

void goToLevel(Viewer& v, int level)
{
    const auto found = std::find(v.levels.begin(), v.levels.end(), level);
    if (found == v.levels.end())
        return;
    // The level's script for leaving it, at once, with its actors still
    // there (FUN_0044bb59, then every machine runs, FUN_00462a0d): level
    // 141 marks so the monster chasing the hero, if alive, waits for him
    // behind the gate of level 140
    if (v.logicLoaded && v.scripts.startScript(v.logic.leaveLevelScript))
        v.scripts.runFrame(0.0f);
    rememberObjects(v);
    rememberActors(v);
    v.fromLevel = currentLevel(v);
    v.levelIndex = size_t(found - v.levels.begin());
    v.radio.stop();
    leadHero(v, false);
    clearScreenEffects(v);
    v.cameras = cameraNumbers(v.data, currentLevel(v));
    v.cameraIndex = 0;
    v.lensLevel = v.lensCamera = -1;
    showCamera(v);
    loadLogic(v);
    recallObjects(v);
    recallActors(v);
    placeCharacterAtStart(v, false);
}

// The character went into (or out of) zone k of the trigger map: its script
// for that runs, and the zone whose action the action button does is the
// last one gone into that has one (FUN_00466f84, FUN_00467031)
void changeZone(Viewer& v, int k, bool in)
{
    if (k < 0 || size_t(k) >= v.logic.zoneTriggers.size())
        return;
    const ZoneTrigger& zone = v.logic.zoneTriggers[size_t(k)];
    playLog(v, "zone " + std::to_string(k) + (in ? " in" : " out"));
    v.scripts.startScript(in ? zone.enterScript : zone.leaveScript);
    if (in)
        v.zonesIn.push_back(k);
    else
        v.zonesIn.erase(std::remove(v.zonesIn.begin(), v.zonesIn.end(), k), v.zonesIn.end());
    v.actionZone = -1;
    for (int z : v.zonesIn)
        if (size_t(z) < v.logic.zoneTriggers.size() && v.logic.zoneTriggers[size_t(z)].actionScript != 0)
            v.actionZone = z;
}

// The action button (FUN_00449cb7): the action of the zone the character is
// in, or the level's for none. A zone with flag 0x02 only if the character
// faces its way: the angle of its forward axis on the floor (atan2 of y and
// x, degrees) minus the zone's must be within its margin (the game does not
// wrap the difference round)
void doAction(Viewer& v)
{
    if (!v.placed || v.still || v.character >= v.characters.size() || v.scripts.question() || v.scripts.message())
        return;
    if (v.actionZone < 0 || size_t(v.actionZone) >= v.logic.zoneTriggers.size()) {
        v.scripts.startScript(v.logic.noActionScript);
        return;
    }
    const ZoneTrigger& zone = v.logic.zoneTriggers[size_t(v.actionZone)];
    if (zone.flags & 0x02) {
        constexpr float kDegrees = 180.0f / 3.14159265f;
        const float forwardX = -std::sin(v.mover.heading), forwardY = std::cos(v.mover.heading);
        const float facing = std::atan2(forwardY, forwardX) * kDegrees;
        if (std::fabs(facing - float(zone.faceAngle)) > float(zone.faceMargin))
            return;
    }
    const bool started = v.scripts.startScript(zone.actionScript);
    playLog(v, "zone " + std::to_string(v.actionZone) + " action"
                   + (started ? "" : " not started: " + std::to_string(v.scripts.busyMachines()) + " scripts busy"));
}

// The level's part of a frame, after the character moved: the trigger walls
// its step crossed start their scripts (FUN_004a33fb, FUN_00466ee8), the
// scripts run, and the camera they ask for is shown
// The hero led by the scripts (true) or by the player again (FUN_00437d10,
// FUN_00436037): nothing held, nothing asked
void leadHero(Viewer& v, bool led)
{
    // One state of the hero (+0x344): led or free, it is off its line
    v.heroLed = led;
    v.heroHeld = false;
    v.onPath = false;
    v.ledButtons = 0;
    v.ledAnimation = -1;
    v.ledWalls = true;
    v.ledFloor = true;
    v.walkMarker = -1;
    v.turning = false;
}

// A voice (FUN_00480e32): the PC game's sound of Dialog\ for it, or the
// one of xa\ if that is missing; read once; the one playing stops
void playXaVoice(Viewer& v, int voice)
{
    auto found = v.voiceSounds.find(voice);
    if (found == v.voiceSounds.end()) {
        int sound = -1;
        const std::string dialog = v.voices.dialogFile(voice);
        if (!dialog.empty())
            sound = loadSound(dialog);
        std::vector<int16_t> samples;
        int rate = 0;
        if (sound < 0 && v.voices.read(voice, samples, rate))
            sound = loadSoundSamples(samples.data(), int(samples.size()), rate);
        found = v.voiceSounds.emplace(voice, sound).first;
    }
    if (v.voiceHandle >= 0)
        stopVoice(v.voiceHandle);
    v.voiceHandle = found->second >= 0 ? playSound(found->second, 1.0f, 0.5f, 1.0f, false, SoundGroup::Dialogue) : -1;
    // Who says it, for the mouth (ours)
    const std::string dialog = v.voices.dialogFile(voice);
    v.voiceSpeaker = voiceSpeaker(dialog);
    v.voiceSound = found->second;
    v.voiceOfScene = false;
    v.speaker = -1;
    const size_t slash = dialog.find_last_of("/\\");
    playLog(v, "voice " + std::to_string(voice) + " " + (dialog.empty() ? std::string("(xa)") : dialog.substr(slash + 1))
                   + (v.voiceSpeaker ? std::string(" said by ") + v.voiceSpeaker : std::string()));
}

// The jaw of a model with a face of the game's people (made the first time),
// or nullptr (a monster, a thing)
const JawRig* jawOf(Viewer& v, const SkeletonModel& model)
{
    Viewer::MadeJaw& made = v.jaws[&model];
    if (made.vertices != model.vertices.size() + 1) {
        made.rig = makeJawRig(model);
        made.vertices = model.vertices.size() + 1;
    }
    return made.rig.headBone >= 0 && !made.rig.mesh.materials.empty() ? &made.rig : nullptr;
}

// The model a drawn one is made from (a jaw's mesh is drawn with its
// model's textures)
const SkeletonModel* jawOwner(const Viewer& v, const SkeletonModel* drawn)
{
    for (const auto& [model, made] : v.jaws)
        if (&made.rig.mesh == drawn)
            return model;
    return drawn;
}

// Who says the voice a scene plays (ours; the game's scenes do not say it).
// Its pitch tells a woman's voice (over 210 Hz: Aline about 230-315, Carnby
// 140-190, the old man about 120) from a man's: only a face of that kind
// may say it. Then the one the scene gives a talking animation in the same
// block as the voice (the hero: anything but standing, 1, or the radio's
// listening and taking it out or away, 400, 401, 403; a character: anything
// but standing); else, of the faces seen, the last one who spoke, the hero
// if it still talks on the radio (402, 404), or a character of the scene
// before the hero (the one met speaks first). The animations that loop on
// alone do not tell: the other one answers while the hero still holds the
// radio talking
// When none tells, of two of the same kind the one whose voice is usually
// as high (once one has spoken: the one met speaks first)
void decideSpeaker(Viewer& v)
{
    auto pitch = v.voicePitches.find(v.voiceSound);
    if (pitch == v.voicePitches.end())
        pitch = v.voicePitches.emplace(v.voiceSound, soundPitch(v.voiceSound)).first;
    const char voice = pitch->second <= 0 ? 0 : pitch->second > 210.0f ? 'F' : 'M';
    // The model of a face seen (0 the hero, 1 + k a character), or nullptr
    const auto modelOf = [&](int who) -> const SkeletonModel* {
        if (who == 0)
            return v.character < v.characters.size() ? &v.characters[v.character].model : nullptr;
        if (who >= kSceneThingSpeaker) {
            const size_t k = size_t(who - kSceneThingSpeaker);
            if (!v.logicLoaded || k >= v.logic.objects.size())
                return nullptr;
            const LevelObject& o = v.logic.objects[k];
            if (!o.visible || (o.flags & kObjectHasModel) == 0 || o.model < 0 || size_t(o.model) >= v.levelModels.size())
                return nullptr;
            return &v.levelModels[size_t(o.model)];
        }
        if (!v.logicLoaded || who - 1 >= int(v.logic.movers.size()))
            return nullptr;
        const LevelMover& m = v.logic.movers[size_t(who - 1)];
        if (m.state == 5 || m.model < 0 || size_t(m.model) >= v.levelModels.size())
            return nullptr;
        return &v.levelModels[size_t(m.model)];
    };
    const auto fits = [&](int who) {
        const SkeletonModel* model = modelOf(who);
        const JawRig* jaw = model ? jawOf(v, *model) : nullptr;
        return jaw && (!voice || jaw->voice == voice);
    };
    const bool heroCue = v.heroCue.frame == v.voiceFrame;
    const int heroAnimation = heroCue ? v.heroCue.animation : -1;
    const bool heroStill =
        heroCue && (heroAnimation == 1 || heroAnimation == 400 || heroAnimation == 401 || heroAnimation == 403);
    if (heroCue && !heroStill && fits(0)) {
        v.speaker = 0;
        return;
    }
    if (v.moverCue.frame == v.voiceFrame && v.moverCue.animation != 1 && fits(1 + v.moverCue.mover)) {
        v.speaker = 1 + v.moverCue.mover;
        return;
    }
    if (v.objectCue.frame == v.voiceFrame && fits(kSceneThingSpeaker + v.objectCue.mover)) {
        v.speaker = kSceneThingSpeaker + v.objectCue.mover;
        return;
    }
    std::vector<int> could;
    for (int k = 0; v.logicLoaded && k < int(v.logic.movers.size()); k++)
        if (fits(1 + k))
            could.push_back(1 + k);
    for (int k = 0; v.logicLoaded && k < int(v.logic.objects.size()); k++)
        if (fits(kSceneThingSpeaker + k))
            could.push_back(kSceneThingSpeaker + k);
    const bool heroCould = !heroStill && fits(0);
    if (heroCould)
        could.push_back(0);
    // Two of the same kind (two men...): the one whose voice is usually that
    // high, if clearly nearer than the others (by kPitchMargin Hz)
    constexpr float kPitchMargin = 15.0f;
    if (v.lastSpeaker >= 0 && pitch->second > 0 && could.size() >= 2) {
        int nearest = -1;
        float best = 3e38f, second = 3e38f;
        for (int who : could) {
            const SkeletonModel* model = modelOf(who);
            const JawRig* jaw = model ? jawOf(v, *model) : nullptr;
            if (!jaw || jaw->pitch <= 0) {
                best = -1;
                break;
            }
            const float d = std::abs(jaw->pitch - pitch->second);
            if (d < best) {
                second = best;
                best = d;
                nearest = who;
            } else
                second = std::min(second, d);
        }
        if (best >= 0 && best + kPitchMargin < second) {
            v.speaker = nearest;
            return;
        }
    }
    if (std::find(could.begin(), could.end(), v.lastSpeaker) != could.end())
        v.speaker = v.lastSpeaker;
    else if (heroCould && (v.ledAnimation == 402 || v.ledAnimation == 404))
        v.speaker = 0;
    else
        v.speaker = could.empty() ? -1 : could.front();
}

// Who says the voice playing, in the play log (how it was found: the
// scene's table or guessed), with the voice's pitch
void logSpeaker(Viewer& v, const char* how)
{
    auto pitch = v.voicePitches.find(v.voiceSound);
    if (pitch == v.voicePitches.end())
        pitch = v.voicePitches.emplace(v.voiceSound, soundPitch(v.voiceSound)).first;
    playLog(v, std::string("voice said by ")
                   + (v.speaker == 0                ? std::string("the hero")
                      : v.speaker >= kSceneThingSpeaker ? "the level's thing " + std::to_string(v.speaker - kSceneThingSpeaker)
                      : v.speaker > 0               ? "the scene's character " + std::to_string(v.speaker - 1)
                                                    : std::string("nobody seen"))
                   + " (" + how + ", pitch " + std::to_string(int(pitch->second)) + " Hz)");
}

// Who says the voice a scene plays, guessed (the voices our table has not)
void sceneSpeaker(Viewer& v)
{
    decideSpeaker(v);
    logSpeaker(v, "guessed");
}

// The mouth of a face with the voice it says (ours, F1 "Lip sync"): its jaw
// opens as much as the voice is loud at the moment heard, and the piece is
// drawn with its lips parted. who: 0 the hero, 1 + k the scene's character
// k. The hero also says its own cries (CA_, AL_) out of the scenes
void moveMouth(Viewer& v, const SkeletonModel& model, const std::vector<BoneMatrix>& bones, PosedPiece& piece,
               int who)
{
    if (!v.settings.lipSync || v.voiceHandle < 0 || v.voiceSound < 0)
        return;
    if (v.voiceOfScene) {
        if (v.speaker == -2)
            sceneSpeaker(v);
        if (v.speaker != who)
            return;
    } else {
        if (who != 0 || v.character >= v.characters.size() || v.characters[v.character].file == nullptr)
            return;
        const char hero = char(std::toupper(static_cast<unsigned char>(v.characters[v.character].file[0])));
        if (v.voiceSpeaker != hero)
            return;
    }
    const float heard = voiceHeardAt(v.voiceHandle);
    if (heard < 0)
        return;
    const JawRig* jaw = jawOf(v, model);
    if (!jaw)
        return;
    auto track = v.mouthTracks.find(v.voiceSound);
    if (track == v.mouthTracks.end()) {
        constexpr float kStep = 1.0f / 60.0f;
        track = v.mouthTracks.emplace(v.voiceSound, mouthTrack(soundLoudness(v.voiceSound, kStep), kStep)).first;
    }
    const float opening = mouthOpening(track->second, heard);
    if (opening <= 0)
        return;
    // Drawn with the lips parted (its own triangles over the same textures)
    openJaw(model, *jaw, bones, opening, piece.vertices);
    piece.model = &jaw->mesh;
}

// The hero turns to face a marked place (or away from it) in some
// milliseconds (FUN_00438014; at once with 0)
void turnHeroToMarker(Viewer& v, int marker, int milliseconds, bool away)
{
    if (marker < 0 || size_t(marker) >= v.logic.markers.size())
        return;
    const LevelMarker& m = v.logic.markers[size_t(marker)];
    // Facing the place: at heading 0 the hero looks along +y, more is left
    float target = std::atan2(-(m.place[0] - v.mover.x), m.place[1] - v.mover.y);
    if (away)
        target += 3.14159265f;
    const float by = std::remainder(target - v.mover.heading, 2.0f * 3.14159265f);
    v.turnTo = v.mover.heading + by;
    v.turnTime = 0;
    v.turnDuration = float(milliseconds);
    v.turnMarker = marker;
    v.turnAway = away;
    v.turning = milliseconds > 0;
    if (!v.turning)
        v.mover.heading = v.turnTo;
}

// The heading at the end of a turn to a marked place (FUN_00438147, its time
// over): straight at the place from where the hero is now, or away from it.
// A hero still sliding as the scene took it (running) may have gone past
// the place meanwhile: facing it from where it was, it would walk away from
// it for ever (radio 75 of level 29)
float turnEndHeading(const Viewer& v)
{
    if (v.turnMarker < 0 || size_t(v.turnMarker) >= v.logic.markers.size())
        return v.turnTo;
    const LevelMarker& m = v.logic.markers[size_t(v.turnMarker)];
    const float dx = m.place[0] - v.mover.x, dy = m.place[1] - v.mover.y;
    if (dx == 0 && dy == 0)
        return v.turnTo;
    float target = std::atan2(-dx, dy);
    if (v.turnAway)
        target += 3.14159265f;
    return target;
}

void openBook(Viewer& v, const std::string& file, bool notebook);
void backToInventory(Viewer& v);
void goToTitle(Viewer& v);
// Video (ours): changes the frame rate or the vertical sync (changeVideoSetting)
void changeVideoSetting(Viewer& v, int which, int step);
bool equipInventoryItem(Viewer& v, int item);

// The right hand by the number of its weapon (weapon\<hero>\weaponN; -1 the
// empty hand, righthd), or the one held if none
size_t rightHandNumber(const Character& c, int number)
{
    const std::string end = number < 0 ? "/righthd" : "/weapon" + std::to_string(number);
    for (size_t k = 0; k < c.rightHands.size(); k++) {
        const std::string& name = c.rightHands[k].name;
        if (name.size() >= end.size() && name.compare(name.size() - end.size(), end.size(), end) == 0)
            return k;
    }
    return c.rightHand;
}

// What the functions of the scripts ask of the game, for the viewer
class ViewerWorld : public ScriptWorld {
public:
    explicit ViewerWorld(Viewer& v) : v_(v) {}
    void fadeScene(bool black, int from, int to, int milliseconds) override
    {
        v_.fadeOn = milliseconds > 0;
        v_.fadeBlack = black;
        v_.fadeFrom = from;
        v_.fadeTo = to;
        v_.fadeTime = 0;
        v_.fadeDuration = float(milliseconds);
    }
    void fadeOutWaiting(int milliseconds) override
    {
        fadeScene(true, 0, 255, milliseconds);
        v_.fadeWaiting = milliseconds > 0;
    }
    void shakeScreen(int amplitude, int milliseconds) override
    {
        v_.shakeAmplitude = amplitude;
        v_.shakeLeft = float(milliseconds);
    }
    void setCinemaBands(bool on) override { v_.bandsOn = on; }
    void rumble(int strength, int milliseconds) override { rumblePad(float(std::clamp(strength, 0, 255)) / 255.0f, milliseconds); }
    int musicFileBank(const std::string& file, std::vector<std::string>& sequences) override
    {
        return ::musicFileBank(v_, file, sequences);
    }
    void stopRumble() override { stopPadRumble(); }
    void playVoice(int voice) override { playXaVoice(v_, voice); }
    bool voicePlaying() const override { return v_.voiceHandle >= 0 && ::voicePlaying(v_.voiceHandle); }
    void openBook(const std::string& name) override
    {
        std::string file = name;
        while (!file.empty() && (file.front() == '\\' || file.front() == '/'))
            file.erase(file.begin());
        for (char& ch : file)
            if (ch == '\\')
                ch = '/';
        // Its path whole, as the game reads it ("\book\LECT044", FUN_004312be)
        v_.bookFromScript = true;
        ::openBook(v_, file, false);
    }
    void endGame(int how) override { v_.endGameAsked = how; }
    void leadHero(bool led) override { ::leadHero(v_, led); }
    void holdHeroButtons(uint32_t buttons) override
    {
        v_.ledButtons = buttons;
        v_.ledAnimation = -1;
    }
    void heroAnimation(int identifier, bool walls, bool floor) override
    {
        v_.ledAnimation = identifier;
        v_.ledWalls = walls;
        v_.ledFloor = floor;
    }
    bool heroAnimating() const override { return v_.ledAnimation >= 0; }
    void turnHeroTo(int marker, int milliseconds, bool away) override { turnHeroToMarker(v_, marker, milliseconds, away); }
    void heroOnPath(int from, int to, int idle, int forward, int back, uint32_t forwardMask, uint32_t backMask,
                    float start) override
    {
        const auto& markers = v_.logic.markers;
        if (from < 0 || to < 0 || size_t(from) >= markers.size() || size_t(to) >= markers.size())
            return;
        const float* a = markers[size_t(from)].place;
        const float* b = markers[size_t(to)].place;
        v_.onPath = true;
        v_.heroHeld = false;
        v_.heroLed = false;
        v_.pathFrom = from;
        v_.pathTo = to;
        v_.pathIdle = idle;
        v_.pathForward = forward;
        v_.pathBack = back;
        v_.pathForwardMask = forwardMask;
        v_.pathBackMask = backMask;
        v_.pathLength = std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
        // A share of the line (FUN_00437870: +0x38C = start x its length)
        v_.pathAt = std::clamp(start * v_.pathLength, 0.0f, v_.pathLength);
        // Its animation from its start (FUN_00418001)
        v_.mover.time = 0;
        // Its steps sound as the floor under where it starts on the line, all
        // along it (the first frame of FUN_004379da: FUN_00434ea4 there); no
        // floor: kind 0 (FUN_00403443)
        if (v_.logic.hasCollision) {
            const float t = v_.pathLength > 0 ? v_.pathAt / v_.pathLength : 0.0f;
            const float centre[3] = { a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t,
                                      a[2] + (b[2] - a[2]) * t + kCharacterCentreHeight };
            float floorZ;
            int kind = -1;
            v_.mover.floorKind = floorBelow(v_.logic.collision, centre, floorZ, &kind) ? kind : 0;
        }
    }
    void holdHero() override
    {
        v_.onPath = false;
        v_.heroLed = false;
        v_.heroHeld = true;
    }
    bool markerLit(int marker) const override
    {
        if (!v_.beamOn || marker < 0 || size_t(marker) >= v_.logic.markers.size())
            return false;
        return flashlightStrength(v_.beamPlace, v_.beamAim, v_.logic.markers[size_t(marker)].place, v_.beamShape) > 0.0f;
    }
    bool heroAimsAt(int marker, int degrees) const override
    {
        if (!aimingState(v_.mover.state) || marker < 0 || size_t(marker) >= v_.logic.markers.size())
            return false;
        const float* m = v_.logic.markers[size_t(marker)].place;
        const float wanted = std::atan2(-(m[0] - v_.mover.x), m[1] - v_.mover.y);
        const float off = std::fabs(std::remainder(wanted - v_.mover.heading, 2.0f * 3.14159265f));
        return off * 180.0f / 3.14159265f <= float(degrees);
    }
    int heroHeading() const override
    {
        // As the zones that need the hero to face a way measure it
        const float forwardX = -std::sin(v_.mover.heading), forwardY = std::cos(v_.mover.heading);
        int degrees = int(std::lround(std::atan2(forwardY, forwardX) * 180.0f / 3.14159265f));
        return (degrees % 360 + 360) % 360;
    }
    int leftHand() const override { return heroLeftHand(v_); }
    uint32_t inputBits(bool pressed) const override { return pressed ? v_.inputPressed : v_.inputHeld; }

private:
    Viewer& v_;
};

// What the orders of a scene of the radio do, for the viewer
class ViewerRadio : public RadioActions {
public:
    explicit ViewerRadio(Viewer& v) : v_(v) {}
    void animateObject(int object, int animation) override
    {
        if (object >= 0 && size_t(object) < v_.logic.objects.size()) {
            v_.logic.objects[size_t(object)].animation = animation;
            v_.logic.objects[size_t(object)].animating = true;
            v_.objectCue = { v_.sceneFrame, object, animation };
        }
    }
    bool objectAnimating(int object) const override
    {
        return object >= 0 && size_t(object) < v_.logic.objects.size() && v_.logic.objects[size_t(object)].animating;
    }
    void requestCamera(int camera) override { showCameraNumber(v_, camera); }
    int shownCamera() const override { return v_.cameras.empty() ? -1 : v_.cameras[v_.cameraIndex]; }
    void leadHero(bool byScene) override { ::leadHero(v_, byScene); }
    void holdHeroButtons(uint32_t buttons) override
    {
        v_.ledButtons = buttons;
        v_.ledAnimation = -1;
    }
    void walkHeroTo(int marker) override
    {
        v_.walkMarker = marker >= 0 && size_t(marker) < v_.logic.markers.size() ? marker : -1;
        v_.walkFrom[0] = v_.mover.x;
        v_.walkFrom[1] = v_.mover.y;
        v_.walkFrom[2] = v_.mover.z;
    }
    bool heroWalking() const override { return v_.walkMarker >= 0; }
    void turnHeroTo(int marker, int milliseconds) override { turnHeroToMarker(v_, marker, milliseconds, false); }
    bool heroTurning() const override { return v_.turning; }
    void playHeroAnimation(int identifier, bool walls) override
    {
        v_.ledAnimation = identifier;
        v_.ledWalls = walls;
        v_.ledFloor = walls;
        v_.heroCue = { v_.sceneFrame, -1, identifier };
        if (v_.character < v_.characters.size()) {
            const SkeletonModel& model = v_.characters[v_.character].model;
            const int index = animationWithIdentifier(model, identifier);
            std::string how = "not in the model";
            if (index >= 0) {
                const ModelAnimation& a = model.animations[size_t(index)];
                how = "animation " + std::to_string(index) + ", " + std::to_string(a.length) + " ms"
                      + ((a.flags & 1) ? ", loops" : "");
            }
            playLog(v_, "scene: hero animation " + std::to_string(identifier) + " (" + how + ")");
        }
    }
    bool heroAnimationPlaying() const override { return v_.ledAnimation >= 0; }
    void playVoice(int voice) override
    {
        const int before = v_.voiceOfScene ? v_.speaker : -1;
        playXaVoice(v_, voice);
        v_.voiceOfScene = true;
        v_.voiceFrame = v_.sceneFrame;
        v_.lastSpeaker = before >= 0 ? before : v_.lastSpeaker;
        // Who says it: our table of the scenes', else decided once the
        // block's orders are all given
        v_.speaker = sceneVoiceSpeaker(v_.sceneName, voice);
        if (v_.speaker == kSpeakerNotKnown)
            return;
        // On the radio the other one is always the other hero (a man and a
        // woman): a voice clearly of the other kind is not the hero's (the
        // PS2's scene of the tower opens the hero's mouth a voice too soon)
        const char* how = "the scene's table";
        if (v_.sceneName.compare(0, 6, "radio\\") == 0 && v_.character < v_.characters.size()
            && (v_.speaker == 0 || v_.speaker == -1)) {
            const JawRig* hero = jawOf(v_, v_.characters[v_.character].model);
            auto pitch = v_.voicePitches.find(v_.voiceSound);
            if (pitch == v_.voicePitches.end())
                pitch = v_.voicePitches.emplace(v_.voiceSound, soundPitch(v_.voiceSound)).first;
            const float p = pitch->second;
            const char kind = p > 240.0f ? 'F' : p > 0 && p < 190.0f ? 'M' : 0;
            if (hero && kind && v_.speaker == 0 && kind != hero->voice) {
                v_.speaker = -1;
                how = "the scene's table, not the hero's voice";
            } else if (hero && kind == 'F' && hero->voice == 'F' && v_.speaker == -1) {
                v_.speaker = 0;
                how = "the scene's table, the hero's voice";
            }
        }
        logSpeaker(v_, how);
    }
    bool voicePlaying() const override { return v_.voiceHandle >= 0 && ::voicePlaying(v_.voiceHandle); }
    void showObject(int object, bool shown) override
    {
        if (object >= 0 && size_t(object) < v_.logic.objects.size())
            v_.logic.objects[size_t(object)].visible = shown;
    }
    void setFlashlight(bool on) override
    {
        // Only with a flashlight in the left hand (FUN_00435751, FUN_00449791)
        if (v_.character < v_.characters.size() && actionVariation(v_.characters[v_.character], true) == 1)
            v_.flashlightOn = on;
    }
    void putHeroAt(int marker) override { v_.scripts.requestMarker(marker); }
    void setCinemaBands(bool on) override { v_.bandsOn = on; }
    void showThing(int thing, int milliseconds) override
    {
        if (thing >= 0 && size_t(thing) < v_.thingShown.size())
            v_.thingShown[size_t(thing)] = milliseconds;
    }
    void playSound(int slot, int note, int left, int right) override
    {
        LevelScripts::SoundRequest r;
        r.kind = LevelScripts::SoundRequest::Play;
        r.handle = v_.scripts.nextSoundChannel();
        r.slot = slot;
        r.note = note & 0x7F;
        r.left = left;
        r.right = right;
        v_.scripts.requestSound(r);
        const auto bank = v_.soundBanks.files.find(v_.levelSoundBank);
        const std::string sample = bank != v_.soundBanks.files.end() && slot >= 0 && size_t(slot) < bank->second.size()
                                       ? bank->second[size_t(slot)]
                                       : std::string("-");
        playLog(v_, "scene: sound slot " + std::to_string(slot) + " " + sample);
    }
    void giveItemTold(int item) override
    {
        takeItem(v_.scripts.state().inventory, item, 1, v_.scripts.weapons());
        v_.scripts.notePickup(item, 1);
    }
    bool textBoxShown() const override { return !v_.notice.empty() || v_.pickupOn; }
    void setOther(int other, bool on) override
    {
        if (other >= 0 && size_t(other) < v_.logic.others.size()) {
            LevelOther& o = v_.logic.others[size_t(other)];
            o.on = on;
            if (on)
                o.starts++;
        }
    }
    LevelMover* mover(int k) const
    {
        return k >= 0 && size_t(k) < v_.logic.movers.size() ? &v_.logic.movers[size_t(k)] : nullptr;
    }
    const LevelMarker* marker(int k) const
    {
        return k >= 0 && size_t(k) < v_.logic.markers.size() ? &v_.logic.markers[size_t(k)] : nullptr;
    }
    void setMoverState(int k, int state) override
    {
        if (LevelMover* m = mover(k))
            m->state = state;
    }
    void moverAnimation(int k, int animation) override
    {
        if (LevelMover* m = mover(k)) {
            m->animation = animation;
            m->state = 4;
            v_.moverCue = { v_.sceneFrame, k, animation };
        }
    }
    bool moverAnimating(int k, int animation) const override
    {
        const LevelMover* m = mover(k);
        return m && m->state == 4 && m->animation == animation;
    }
    void moverGoesTo(int k, int at) override
    {
        LevelMover* m = mover(k);
        const LevelMarker* place = marker(at);
        if (!m || !place)
            return;
        m->going = true;
        m->arrived = false;
        m->goingFrom[0] = m->body.x;
        m->goingFrom[1] = m->body.y;
        m->goingFrom[2] = m->body.z;
        std::copy(place->place, place->place + 3, m->goingTo);
    }
    bool moverGoing(int k) const override
    {
        const LevelMover* m = mover(k);
        return m && !m->arrived && m->going;
    }
    void moverTurnsTo(int k, int at, int milliseconds) override
    {
        LevelMover* m = mover(k);
        const LevelMarker* place = marker(at);
        if (!m || !place)
            return;
        std::memcpy(m->turnPoint, place->place, sizeof(m->turnPoint));
        m->turnTime = 0;
        m->turnDuration = float(milliseconds);
        m->turning = milliseconds > 0;
        if (!m->turning)
            m->body.heading = std::atan2(-(place->place[0] - m->body.x), place->place[1] - m->body.y);
    }
    bool moverTurning(int k) const override
    {
        const LevelMover* m = mover(k);
        return m && m->turning;
    }
    void moverAt(int k, int at) override
    {
        LevelMover* m = mover(k);
        const LevelMarker* place = marker(at);
        if (!m || !place)
            return;
        m->body.x = place->place[0];
        m->body.y = place->place[1];
        m->body.z = place->place[2];
        m->body.heading = place->angles[2];
        if (v_.logic.hasCollision)
            standOnFloor(m->body, v_.logic.collision);
    }
    LevelActor* actor(int k) const
    {
        return k >= 0 && size_t(k) < v_.logic.actors.size() ? &v_.logic.actors[size_t(k)] : nullptr;
    }
    void setActorBehaviour(int k, int behaviour) override
    {
        // Order 38 (FUN_004306c1)
        if (LevelActor* a = actor(k))
            giveActorBehaviour(*a, behaviour, false);
    }
    void actorGoesTo(int k, int at) override
    {
        // A point of the map of ways, as functions 82 and 115 (FUN_00452697)
        LevelActor* a = actor(k);
        if (!a || at < 0 || size_t(at) >= v_.logic.ways.size())
            return;
        a->goalMarker = at;
        a->goalScript = -1;
        std::copy(v_.logic.ways[size_t(at)].place, v_.logic.ways[size_t(at)].place + 3, a->goal);
        a->behaviour = 5;
        a->behaviourFresh = true;
    }
    bool actorGoing(int k) const override
    {
        const LevelActor* a = actor(k);
        return a && a->behaviour == 5;
    }
    void actorAt(int k, int at) override
    {
        LevelActor* a = actor(k);
        const LevelMarker* place = marker(at);
        if (!a || !place)
            return;
        a->body.x = place->place[0];
        a->body.y = place->place[1];
        a->body.z = place->place[2];
        a->body.heading = place->angles[2];
    }
    void actorAppears(int k, bool) override
    {
        if (LevelActor* a = actor(k))
            if (a->presence == ActorPresence::Away) {
                a->presence = ActorPresence::Here;
                a->shown = true;
            }
    }
    void actorLeaves(int k, bool) override
    {
        if (LevelActor* a = actor(k))
            if (a->presence == ActorPresence::Here) {
                a->presence = ActorPresence::Away;
                a->shown = false;
            }
    }
    void fadeOut(int milliseconds) override
    {
        // The game waits for it, as for scripts' function 16 (FUN_00419571)
        v_.fadeOn = v_.fadeWaiting = milliseconds > 0;
        v_.sceneFadeHold = milliseconds > 0 ? 1 : 0;
        v_.fadeBlack = true;
        v_.fadeFrom = 0;
        v_.fadeTo = 255;
        v_.fadeTime = 0;
        v_.fadeDuration = float(milliseconds);
    }
    void flash(int strength, int milliseconds) override
    {
        // FUN_004194b5: its strength, fading over its time (FUN_00423059)
        v_.flashStrength = float(std::clamp(strength, 0, 255)) / 255.0f;
        v_.flashDuration = v_.flashLeft = std::max(milliseconds, 1);
    }
    void shakeScreen(int amplitude, int milliseconds) override
    {
        v_.shakeAmplitude = amplitude;
        v_.shakeLeft = float(milliseconds);
    }
    void keepWeapon() override
    {
        if (v_.character < v_.characters.size())
            v_.keptWeapon = int(v_.characters[v_.character].rightHand);
    }
    void weaponBack() override
    {
        if (v_.character < v_.characters.size() && v_.keptWeapon >= 0)
            v_.characters[v_.character].rightHand = size_t(v_.keptWeapon);
        v_.heldWeaponShown = Viewer::ShownItem();
    }
    void holdWeapon(int weapon) override
    {
        if (v_.character >= v_.characters.size())
            return;
        Character& c = v_.characters[v_.character];
        c.rightHand = rightHandNumber(c, weapon);
        v_.heldWeaponShown = Viewer::ShownItem();
    }
    void heroTakesObjectModel(int object) override
    {
        if (object < 0 || size_t(object) >= v_.logic.objects.size())
            return;
        v_.heroObject = object;
        v_.heroObjectBack = false;
        v_.heroObjectClock = 0;
        v_.heroObjectBody = CharacterMover();
    }
    void heroOwnModel() override
    {
        if (v_.heroObject < 0)
            return;
        v_.heroObjectBack = true;
        v_.heroObjectClock = 0;
    }

private:
    Viewer& v_;
};

// Whether the hero may call on the radio (readHeroControls): it is free
// (+0x35C: not dead, hurt or held) and no actor of the level is here or
// coming (FUN_00449a93: their +0x2B2 is not 1 nor 3)
bool radioAllowed(const Viewer& v)
{
    using S = CharacterState;
    if (v.mover.state == S::Dead || v.mover.state == S::Hurt || v.mover.state == S::Held)
        return false;
    if (!v.logicLoaded)
        return false;
    for (const LevelActor& actor : v.logic.actors)
        if (actor.presence == ActorPresence::Here || actor.presence == ActorPresence::Coming)
            return false;
    return true;
}

// The scene of the radio a script asked for, and a frame of the one playing;
// when it is over, the numbered script it was given starts (FUN_0044da0a)
void stepRadio(Viewer& v, float frameMilliseconds)
{
    v.sceneFrame++;
    ViewerRadio actions(v);
    LevelScripts::RadioRequest asked = v.scripts.takeRadioRequest();
    if (!asked.name.empty()) {
        std::string name = asked.name;
        while (!name.empty() && (name.front() == '\\' || name.front() == '/'))
            name.erase(name.begin());
        v.flashlightBeforeRadio = v.flashlightOn;
        v.radioSceneOfRadio = name.compare(0, 6, "radio\\") == 0;
        v.sceneName = name;
        if (!v.radio.start((std::filesystem::path(v.data) / name).string(), asked.script, actions)) {
            if (asked.script >= 0)
                v.scripts.startEvent(asked.script);
        }
        return;
    }
    int after = -1;
    const bool was = v.radio.running();
    // The black after order 42: kept for this step, and one more frame if
    // the scene ends now (its script acts in it)
    const int hold = v.fadeWaiting ? 0 : v.sceneFadeHold;
    v.radio.step(frameMilliseconds, actions, after);
    if (hold == 2)
        v.sceneFadeHold = 0;
    else if (hold == 1)
        v.sceneFadeHold = v.radio.running() ? 0 : 2;
    if (was && !v.radio.running()) {
        // The flashlight on again if it was before the radio (ours)
        if (v.radioSceneOfRadio && v.flashlightBeforeRadio && !v.flashlightOn) {
            v.flashlightOn = true;
            showCamera(v);
        }
        if (after >= 0)
            v.scripts.startEvent(after);
        showTitle(v);
    }
}

// The square in front of the camera where the rain's drops are let out
// (FUN_00415e9c: 500 ahead of the camera, 300 to each side). The game puts it
// at a height of 430 (levels whose floor is near 0); ours: 130 over the
// camera, the same in every level
void rainSquare(const Viewer& v, float out[3])
{
    const float ahead[3] = { 0, 1, 0 };
    float forward[3];
    cameraToWorld(v.scene, ahead, forward);
    for (int k = 0; k < 3; k++)
        forward[k] -= v.scene.position[k];
    out[0] = v.scene.position[0] + forward[0] * 500.0f - 300.0f;
    out[1] = v.scene.position[1] + forward[1] * 500.0f - 300.0f;
    out[2] = v.scene.position[2] + 130.0f;
}

// A frame of the effects (FUN_004227df): what the scripts asked for, the
// things shown (FUN_0044f695), the particles of every emitter, the rain's
// new drops (FUN_00415dd7: one every 10 milliseconds somewhere in its
// square), and the flash
// How long the lightning of function 174 lasts (FUN_00465f85 -> FUN_00423059)

// The places in the world of up to `most` bones of a model near the water's
// height (FUN_00419136: nearer than half the widest side of the bone's piece
// of the shadow mesh; FUN_0041921f counts the shadow mesh's bones), on the
// water; how many
int bonesAtWater(const ShadowMesh& mesh, const std::vector<BoneMatrix>& bones, float heading, const float feet[3],
                 float waterHeight, float out[][3], int most)
{
    float turn[9];
    turnAboutZ(heading, turn);
    int found = 0;
    for (size_t b = 0; b < mesh.boneVertices.size() && b < bones.size() && found < most; b++) {
        float lows[3] = { 3e38f, 3e38f, 3e38f }, highs[3] = { -3e38f, -3e38f, -3e38f };
        for (uint32_t k = mesh.boneVertices[b][0]; k < mesh.boneVertices[b][1] && k < mesh.vertices.size(); k++)
            for (int i = 0; i < 3; i++) {
                lows[i] = std::min(lows[i], mesh.vertices[k][size_t(i)]);
                highs[i] = std::max(highs[i], mesh.vertices[k][size_t(i)]);
            }
        const float wide = mesh.boneVertices[b][1] > mesh.boneVertices[b][0]
                               ? std::max({ highs[0] - lows[0], highs[1] - lows[1], highs[2] - lows[2] })
                               : 0.0f;
        const float* p = bones[b].m[3];
        float at[3];
        for (int k = 0; k < 3; k++)
            at[k] = turn[3 * k] * p[0] + turn[3 * k + 1] * p[1] + turn[3 * k + 2] * p[2] + feet[k];
        if (std::fabs(at[2] - waterHeight) >= wide * 0.5f)
            continue;
        out[found][0] = at[0];
        out[found][1] = at[1];
        out[found][2] = waterHeight;
        found++;
    }
    return found;
}

// A PHOCOMELE in the water (FUN_0045ca7f), while shown: up to three of its
// bones at the water's height each a splash there, every so often by chance
// (up to 400 x their number ms); as it thrashes (+0x344) the bigger ones,
// every 200 x their number ms. A HYBRIDE (FUN_00441381): up to two, 700
void actorSplashes(Viewer& v, const LevelActor& actor, Viewer::ActorEffects& effects, int milliseconds)
{
    for (int k = 0; k < 3; k++) {
        effects.splashes[k].step(milliseconds);
        effects.thrashes[k].step(milliseconds);
    }
    for (ParticleEmitter& e : effects.eyes)
        e.step(milliseconds);
    if (!effects.splashes[0].system() || !actor.shown || actor.presence != ActorPresence::Here || actor.model < 0
        || size_t(actor.model) >= v.levelModels.size() || actor.body.pose.place.empty())
        return;
    const SkeletonModel& model = v.levelModels[size_t(actor.model)];
    std::vector<BoneMatrix> bones;
    buildSkeleton(model, actor.body.pose, bones);
    const float feet[3] = { actor.body.x, actor.body.y, actor.body.z };
    float at[3][3];
    const bool hybride = actor.kind != 5;
    const int found = bonesAtWater(model.shadow, bones, actor.body.heading, feet, v.waterHeight, at, hybride ? 2 : 3);
    const bool thrashing = actor.thrashing && !hybride;
    ParticleEmitter* emitters = thrashing ? effects.thrashes : effects.splashes;
    for (int k = 0; k < found; k++) {
        if (!emitters[k].system())
            continue;
        std::copy(at[k], at[k] + 3, emitters[k].place);
        emitters[k].keepEmitting();
        emitters[k].setInterval(thrashing ? 400 * found / 2 : std::rand() % ((hybride ? 700 : 400) * found));
    }
}

// The TRICERAPTOR's ray (FUN_00468004): while its sound goes round, from its
// bone 0x13, 42 cm ahead and 17 down of it turned as the bone is, to 100 cm
// over the hero's feet
void actorRay(Viewer& v, const LevelActor& actor, Viewer::ActorEffects& effects, int milliseconds)
{
    effects.rayShown = false;
    if (actor.kind != 13 || !actor.loopSound || !actor.shown || actor.presence == ActorPresence::Away
        || actor.model < 0 || size_t(actor.model) >= v.levelModels.size() || actor.body.pose.place.empty())
        return;
    std::vector<BoneMatrix> bones;
    buildSkeleton(v.levelModels[size_t(actor.model)], actor.body.pose, bones);
    if (bones.size() <= 0x13)
        return;
    const BoneMatrix& b = bones[0x13];
    const float off[3] = { 0, 42, -17 };
    float local[3], turn[9];
    for (int i = 0; i < 3; i++)
        local[i] = b.m[3][i] + off[0] * b.m[0][i] + off[1] * b.m[1][i] + off[2] * b.m[2][i];
    turnAboutZ(actor.body.heading, turn);
    for (int i = 0; i < 3; i++)
        effects.rayFrom[i] = turn[3 * i] * local[0] + turn[3 * i + 1] * local[1] + turn[3 * i + 2] * local[2];
    effects.rayFrom[0] += actor.body.x;
    effects.rayFrom[1] += actor.body.y;
    effects.rayFrom[2] += actor.body.z;
    effects.rayTo[0] = v.mover.x;
    effects.rayTo[1] = v.mover.y;
    effects.rayTo[2] = v.mover.z + 100;
    effects.rayTime += float(milliseconds);
    effects.rayShown = true;
}

// HOWARD's eyes while shown (FUN_0043c356, FUN_0043f51c): its two particle
// systems let out every frame at its bone 10, 4 cm to each side, 23 ahead
// and 13 up of it, turned as the bone is
void actorEyes(Viewer& v, const LevelActor& actor, Viewer::ActorEffects& effects)
{
    if (!effects.eyes[0].system() || !actor.shown || actor.presence == ActorPresence::Away || actor.model < 0
        || size_t(actor.model) >= v.levelModels.size() || actor.body.pose.place.empty())
        return;
    std::vector<BoneMatrix> bones;
    buildSkeleton(v.levelModels[size_t(actor.model)], actor.body.pose, bones);
    if (bones.size() <= 10)
        return;
    const BoneMatrix& b = bones[10];
    float turn[9];
    turnAboutZ(actor.body.heading, turn);
    for (int k = 0; k < 2; k++) {
        const float off[3] = { k == 0 ? -4.0f : 4.0f, 23, 13 };
        float local[3];
        for (int i = 0; i < 3; i++)
            local[i] = b.m[3][i] + off[0] * b.m[0][i] + off[1] * b.m[1][i] + off[2] * b.m[2][i];
        ParticleEmitter& e = effects.eyes[k];
        for (int i = 0; i < 3; i++)
            e.place[i] = turn[3 * i] * local[0] + turn[3 * i + 1] * local[1] + turn[3 * i + 2] * local[2];
        e.place[0] += actor.body.x;
        e.place[1] += actor.body.y;
        e.place[2] += actor.body.z;
        e.turn = actor.body.heading;
        e.keepEmitting();
    }
}

// The actors' effects a frame on: their particles come out of their bone 1
// or 3 (FUN_00454472, +0x334), turned as they are, and their models' animations
// go on
void stepActorEffects(Viewer& v, int milliseconds)
{
    for (size_t k = 0; k < v.actorEffects.size() && k < v.logic.actors.size(); k++) {
        Viewer::ActorEffects& effects = v.actorEffects[k];
        LevelActor& actor = v.logic.actors[k];
        // Dying sets off its group 4 (+0x38 of its class); the orders to
        // appear or go away with their effect, theirs
        const bool startsDying = actor.presence == ActorPresence::Dying && effects.was != ActorPresence::Dying;
        if (startsDying)
            actor.effectGroup = 4;
        effects.was = actor.presence;
        // Shown again (its method +0x30 with 1, FUN_004526fa: FUN_00418fe6 on
        // its model): its look starts anew, shown and as the game's. The
        // HYBRIDE of level 63 goes away with its effect (order 4, the group
        // 12, that hides it) and comes back with order 1: hidden, it grabbed
        // the hero unseen
        if (actor.shown && !effects.wasShown) {
            if (!effects.look.shown)
                playLog(v, "actor " + std::to_string(k) + " shown again: its look, hidden by an effect, anew");
            effects.player.start(nullptr);
            effects.look = ModelLook();
        }
        // Hidden (its method +0x30 with 0): its look anew and hidden, but an
        // animation playing on its model goes on, and may show it (the
        // HYBRIDE goes away with its effect, the group 12: hidden at once by
        // its +0x64, FUN_004517e8, its animation shows it 1.2 s, in a flat
        // colour that fades to black)
        if (!actor.shown && effects.wasShown) {
            effects.look = ModelLook();
            effects.look.shown = false;
            effects.player.replay(effects.look);
        }
        effects.wasShown = actor.shown;
        if (actor.effectGroup >= 0) {
            startActorEffects(v, k, actor.effectGroup);
            actor.effectGroup = -1;
        }
        effects.player.step(effects.look, milliseconds);
        effects.lightPlayer.step(effects.lightLook, milliseconds);
        if (!effects.lightPlayer.playing())
            effects.lightLook.shown = false;
        if (effects.flashShown) {
            effects.flashTime += float(milliseconds);
            effects.flashPlayer.step(effects.flashLook, milliseconds);
            const SkeletonModel* flash = effectModel(v, effects.flashModel);
            const bool known = flash && !flash->animations.empty();
            if (!known || effects.flashTime >= float(flash->animations[0].length))
                effects.flashShown = false;
        }
        actorSplashes(v, actor, effects, milliseconds);
        actorEyes(v, actor, effects);
        actorRay(v, actor, effects, milliseconds);
        bool any = startsDying && actor.deathFlash >= 0;
        for (const ParticleEmitter& e : effects.emitters)
            any = any || e.system();
        if (!any)
            continue;
        float place[3] = { actor.body.x, actor.body.y, actor.body.z + 100 };
        // From its model's bone even hidden (FUN_00454472 does not look at
        // +0x27C): a dead dog is hidden, its effects still come out of its body
        if (actor.model >= 0 && size_t(actor.model) < v.levelModels.size()
            && !actor.body.pose.place.empty()) {
            std::vector<BoneMatrix> bones;
            buildSkeleton(v.levelModels[size_t(actor.model)], actor.body.pose, bones);
            // The bone of its effects (+0x334): 1, the dogs' class 3
            // (FUN_00462646: TYNDALOS, ROTWEILER, ROTWEILER_ZOMBIE)
            const size_t bone = actor.kind == 6 || actor.kind == 11 || actor.kind == 14 ? 3 : 1;
            if (bones.size() > bone) {
                float turn[9];
                turnAboutZ(actor.body.heading, turn);
                const float* b = bones[bone].m[3];
                for (int i = 0; i < 3; i++)
                    place[i] = turn[3 * i] * b[0] + turn[3 * i + 1] * b[1] + turn[3 * i + 2] * b[2];
                place[0] += actor.body.x;
                place[1] += actor.body.y;
                place[2] += actor.body.z;
            }
        }
        // Its light as it dies, where its bone 1 is
        if (startsDying && actor.deathFlash >= 0) {
            effects.flashShown = true;
            effects.flashModel = actor.deathFlashModel;
            effects.flashTime = 0;
            std::memcpy(effects.flashPlace, place, sizeof(place));
            effects.flashHeading = actor.body.heading;
            effects.flashLook = ModelLook();
            effects.flashPlayer.start(size_t(actor.deathFlash) < v.propertyAnimations.size()
                                          ? &v.propertyAnimations[size_t(actor.deathFlash)]
                                          : nullptr);
            effects.flashPlayer.step(effects.flashLook, 1);
        }
        for (ParticleEmitter& e : effects.emitters) {
            if (!e.system())
                continue;
            std::memcpy(e.place, place, sizeof(place));
            e.turn = actor.body.heading;
            e.step(milliseconds);
        }
    }
}

void stepProjectiles(Viewer& v, int milliseconds);

void stepEffects(Viewer& v, int milliseconds)
{
    for (const LevelScripts::EffectRequest& r : v.scripts.takeEffectRequests()) {
        if (r.kind == LevelScripts::EffectRequest::ShowThing) {
            if (r.a >= 0 && size_t(r.a) < v.thingShown.size())
                v.thingShown[size_t(r.a)] = r.b;
        } else if (r.kind == LevelScripts::EffectRequest::Rain) {
            if (v.logic.flags & 2)
                v.rainOn = r.a != 0;
        } else if (r.kind == LevelScripts::EffectRequest::Water) {
            // -1 only turns off a mark nothing reads: the height stays
            if (r.a >= 0 && size_t(r.a) < v.logic.waterPoints.size())
                v.waterHeight = v.logic.waterPoints[size_t(r.a)][2] + 2.0f;
        } else {
            v.flashStrength = float(r.a) / 255.0f;
            v.flashDuration = v.flashLeft = kFlashMilliseconds;
        }
    }
    for (ParticleEmitter& e : v.weaponEmitters) {
        std::memcpy(e.place, v.muzzle, sizeof(v.muzzle));
        std::memcpy(e.frame, v.muzzleFrame, sizeof(v.muzzleFrame));
        e.step(milliseconds);
    }
    for (ParticleEmitter& e : v.boltEmitters)
        e.step(milliseconds);
    std::memcpy(v.muzzleLight.place, v.muzzle, sizeof(v.muzzle));
    for (Viewer::WeaponLight* light : weaponLights(v)) {
        light->player.step(light->look, milliseconds);
        if (!light->player.playing())
            light->look.shown = false;
    }
    stepProjectiles(v, milliseconds);
    stepActorEffects(v, milliseconds);
    stepObjectParts(v, milliseconds);
    v.muzzleFlash = std::max(0, v.muzzleFlash - milliseconds);
    for (size_t k = 0; k < v.thingEmitters.size(); k++) {
        int& shown = v.thingShown[k];
        if (shown != 0) {
            if (shown > 0)
                shown = std::max(0, shown - milliseconds);
            v.thingEmitters[k].keepEmitting();
        }
        v.thingEmitters[k].step(milliseconds);
    }
    // The lights of the list +0x3C8: function 130 shows one and plays its
    // animation from the start (FUN_0044fa60: the one playing ends first), 131
    // hides it (FUN_0044faa5)
    for (size_t k = 0; k < v.otherLights.size() && k < v.logic.others.size(); k++) {
        const LevelOther& other = v.logic.others[k];
        Viewer::OtherLight& light = v.otherLights[k];
        if (!other.on) {
            light.look.shown = false;
            light.player.start(nullptr);
        } else if (light.starts != other.starts) {
            light.starts = other.starts;
            light.player.finish(light.look);
            const int a = other.animation;
            light.player.start(a >= 0 && size_t(a) < v.propertyAnimations.size() ? &v.propertyAnimations[size_t(a)]
                                                                                  : nullptr,
                               light.look);
            light.look.shown = true;
        }
        light.player.step(light.look, milliseconds);
    }
    if (v.rainOn && v.rain.system() && v.sceneShown) {
        float box[3];
        rainSquare(v, box);
        if (v.rainFresh) {
            // At first (and at a new camera): two lives of rain at once
            v.rain.stop();
            for (int t = 0; t < 2 * v.rain.system()->life; t += 10) {
                v.rain.place[0] = box[0] + chance01() * 600.0f;
                v.rain.place[1] = box[1] + chance01() * 600.0f;
                v.rain.place[2] = box[2];
                v.rain.emit(10);
                v.rain.step(10);
            }
            v.rainFresh = false;
        } else if (box[0] != v.rainBox[0] || box[1] != v.rainBox[1] || box[2] != v.rainBox[2]) {
            // A new camera: the drops come along (FUN_00415e9c)
            for (Particle& p : v.rain.particles())
                if (v.rain.alive(p))
                    for (int c = 0; c < 3; c++)
                        p.place[c] += box[c] - v.rainBox[c];
        }
        std::memcpy(v.rainBox, box, sizeof(box));
        for (int k = 0; k < milliseconds / 10; k++) {
            v.rain.place[0] = box[0] + chance01() * 600.0f;
            v.rain.place[1] = box[1] + chance01() * 600.0f;
            v.rain.place[2] = box[2];
            v.rain.emit(10);
        }
        v.rain.step(milliseconds);
    }
    v.flashLeft = std::max(0, v.flashLeft - milliseconds);
}

bool messageIsSubtitle(const Viewer& v);

// Whether the game's text box waits for the player (a question, a message, the
// item taken): the level stands still meanwhile, monsters too. The game asks
// inside its own loop (FUN_0043ce5f, from functions 107, 108 and 109), which
// draws the scene and reads the keys but moves nothing of the level until it
// is answered or closed. The subtitles of the scenes go on over them
bool levelWaits(const Viewer& v)
{
    return v.scripts.question() != nullptr || (v.scripts.message() != nullptr && !messageIsSubtitle(v))
           || !v.notice.empty();
}

void stepLevel(Viewer& v, float frameMilliseconds)
{
    if (levelWaits(v)) {
        if (v.pickupOn)
            v.pickupClock += frameMilliseconds;  // the item taken turns
        return;
    }
    if (v.placed && !v.still && v.character < v.characters.size()) {
        const float now[3] = { v.mover.x, v.mover.y, v.mover.z + kTriggerHeight };
        if (v.stepKnown && (now[0] != v.stepFrom[0] || now[1] != v.stepFrom[1] || now[2] != v.stepFrom[2])) {
            std::vector<TriggerCrossing> crossed;
            crossedWalls(v.logic.triggers, v.stepFrom, now, crossed);
            const int camera = v.cameras.empty() ? -1 : v.cameras[v.cameraIndex];
            for (const TriggerCrossing& crossing : crossed) {
                if (size_t(crossing.wall) >= v.logic.passTriggers.size())
                    continue;
                const PassTrigger& trigger = v.logic.passTriggers[size_t(crossing.wall)];
                if (trigger.camera >= 0 && trigger.camera != camera)
                    continue;
                playLog(v, "pass trigger " + std::to_string(crossing.wall) + (crossing.entering ? " entering" : " leaving"));
                v.scripts.startScript(crossing.entering ? trigger.enterScript : trigger.leaveScript);
            }
        }
        // Zones: in and out (just put there: from out of all)
        if (!v.stepKnown || v.inZone.size() != v.logic.zoneTriggers.size()) {
            v.inZone.assign(v.logic.zoneTriggers.size(), false);
            v.zonesIn.clear();
            v.actionZone = -1;
        }
        for (size_t k = 0; k < v.inZone.size() && k < v.logic.triggers.zones.size(); k++) {
            const bool in = insideZone(v.logic.triggers.zones[k], now);
            if (in != v.inZone[k]) {
                v.inZone[k] = in;
                changeZone(v, int(k), in);
            }
        }
        std::memcpy(v.stepFrom, now, sizeof(now));
        v.stepKnown = true;
    }
    v.scripts.runFrame(frameMilliseconds);
    // The level's lights switched (function 35): the camera again, with the
    // room as it looks now (FUN_0044BD50 asks for the same camera)
    if (!v.cameras.empty() && levelLit(v) != v.shownLightsOn)
        showCamera(v);
    stepRadio(v, frameMilliseconds);
    stepLevelObjects(v, frameMilliseconds);
    stepMovers(v, frameMilliseconds);
    if (v.pickupOn)
        v.pickupClock += frameMilliseconds;
    v.blinkClock += frameMilliseconds;
    stepEffects(v, int(frameMilliseconds));
    const int camera = v.scripts.takeCameraRequest();
    if (camera >= 0)
        showCameraNumber(v, camera, v.scripts.cameraRequestWithLens());
    const int marker = v.scripts.takeMarkerRequest();
    if (marker >= 0 && size_t(marker) < v.logic.markers.size()) {
        // Function 72: the character at a marked place of the level
        const LevelMarker& place = v.logic.markers[size_t(marker)];
        v.mover.x = place.place[0];
        v.mover.y = place.place[1];
        v.mover.z = place.place[2];
        v.mover.heading = place.angles[2];
        if (v.logic.hasCollision)
            standOnFloor(v.mover, v.logic.collision);
        v.stepKnown = false;
    }
    const int level = v.scripts.takeLevelRequest();
    if (level >= 0)
        goToLevel(v, level);
    if (v.scripts.missingFunctions().size() != v.missingShown) {
        v.missingShown = v.scripts.missingFunctions().size();
        showTitle(v);
    }
}

// Adds a line of text to the layer over everything, its letters of the game's
// font scale times their size, from a place of the 640x480 picture
void addText(std::vector<OverlayRect>& out, const GameFont& font, const std::string& text, float x, float y,
             float scale, uint32_t colour)
{
    const float size = kGlyphSize * scale;
    for (unsigned char letter : text) {
        OverlayRect r{ x, y, size, size, 0, 0, 0, 0, colour, true };
        if (glyphPlace(font, letter, r.u0, r.v0, r.u1, r.v1))
            out.push_back(r);
        x += size;
    }
}

// Splits a text into lines of at most that many letters, at spaces
std::vector<std::string> wrapText(const std::string& text, size_t width)
{
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find(' ', start);
        if (end == std::string::npos)
            end = text.size();
        const std::string word = text.substr(start, end - start);
        if (!line.empty() && line.size() + 1 + word.size() > width) {
            lines.push_back(line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
        start = end + 1;
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

// What the layer over everything shows: the question of a script, in a box at
// the bottom, with its answers (the chosen one in yellow), or its message. The
// game draws its own box (FUN_0043ce5f, FUN_0043d661, not studied); this one
// is the viewer's
const WeaponCharacteristics* heldWeapon(const Character& c);

// The aiming screen, while the aim key is held with a weapon (FUN_0043a655):
// the bullets in the clip from x 32, 59 pixels over the bottom, one picture
// each (FUN_004161ed; a gauge for some weapons), and the life bar: a beat going over a 146 x 8 band
// at the bottom right, fading behind, faster and of another colour as life
// goes down (FUN_0041439b, FUN_004144c3)
void addAimingScreen(Viewer& v, std::vector<OverlayRect>& rects, int milliseconds)
{
    const int life = v.scripts.state().life;
    const int tier = life < 26 ? 3 : life < 76 ? 2 : life < 100 ? 1 : 0;
    const int speed = tier == 3 ? 4 : tier == 2 ? 3 : 2;
    v.lifeBeat += speed * milliseconds;
    if (v.character >= v.characters.size() || !v.menuLoaded)
        return;
    const Character& c = v.characters[v.character];
    const WeaponCharacteristics* weapon = heldWeapon(c);
    // Only while the hero aims (not the key alone: with a question, a
    // picture of the scripts or a sequence on, it does not)
    if (!weapon || weapon->number < 0 || !controlHeld(v.gameKeys, kActionAim) || v.heroLed || v.radio.running()
        || !aimingState(v.mover.state) || v.scripts.question() || v.scripts.message() || v.scripts.document())
        return;
    // The bullets (FUN_0046d992): one picture for each in the clip; a weapon
    // with a gauge (flag 1 of its table, FUN_004699d9) shows instead what is
    // left of its clip in hundredths (bullets x 100 / what it holds,
    // FUN_004699f1), one picture each, in a frame 200 pixels wide with a mark
    // in its middle (FUN_004161ed)
    const std::string name = std::string("BALLES_") + (c.file[0] == 'A' ? "aline" : "carnby") + std::to_string(weapon->number);
    const int holds = weapon->shotsPerClip * weapon->bulletsPerShot;
    for (const TitleMenu::Placed& p : v.menu.placed) {
        if (p.name != name)
            continue;
        int count = clipOf(v, *weapon);
        if (weapon->gauge && holds > 0)
            count = count * 100 / holds;
        const float u0 = float(p.x) / float(v.menu.atlasWidth), u1 = float(p.x + p.width) / float(v.menu.atlasWidth);
        const float v0 = float(p.y) / float(v.menu.atlasHeight), v1 = float(p.y + p.height) / float(v.menu.atlasHeight);
        // Each 2 pixels wide in the gauge (its 100 fill the frame)
        const int width = weapon->gauge ? 2 : p.width;
        for (int k = 0; k < count && 32.0f + float(k * width) < 640.0f; k++)
            rects.push_back({ 32.0f + float(k * width), 421.0f, float(width), float(p.height), u0, v0, u1, v1, 0xFFFFFFFFu, true });
    }
    if (weapon->gauge) {
        // Its frame: white lines of a pixel, 41 to 35 pixels over the bottom
        // at x 30 and 232, from 39 at x 131, and along 35 from 30 to 232
        rects.push_back({ 30.0f, 439.0f, 1.0f, 6.0f, 0, 0, 0, 0, 0xFFFFFFFFu, false });
        rects.push_back({ 232.0f, 439.0f, 1.0f, 6.0f, 0, 0, 0, 0, 0xFFFFFFFFu, false });
        rects.push_back({ 131.0f, 441.0f, 1.0f, 4.0f, 0, 0, 0, 0, 0xFFFFFFFFu, false });
        rects.push_back({ 30.0f, 445.0f, 203.0f, 1.0f, 0, 0, 0, 0, 0xFFFFFFFFu, false });
    }
    // The life bar: its head goes from 0 to 292, a tail of 3/4 of 146 behind
    constexpr float kColours[4][3] = { { 35, 188, 215 }, { 0, 255, 0 }, { 255, 128, 0 }, { 255, 0, 0 } };
    const int head = (v.lifeBeat / 33) % 292, tail = head - 146 * 3 / 4;
    constexpr int kPieces = 16;
    for (int k = 0; k < kPieces; k++) {
        const float from = float(tail) + float(head - tail) * float(k) / kPieces;
        const float to = float(tail) + float(head - tail) * float(k + 1) / kPieces;
        const float a = std::max(from, 0.0f), b = std::min(to, 146.0f);
        if (b <= a)
            continue;
        const float bright = (float(k) + 0.5f) / kPieces;
        const uint32_t colour = uint32_t(kColours[tier][0] * bright) | uint32_t(kColours[tier][1] * bright) << 8
                                | uint32_t(kColours[tier][2] * bright) << 16 | 0xFF000000u;
        rects.push_back({ 442.0f + a, 438.0f, b - a, 8.0f, 0, 0, 0, 0, colour, false });
    }
}

// Ours (F1, "Boss life bar"): over the top of the picture, the life of the
// special monster fought (monsterBrains: classIsSpecial), once the hero has
// hit it, while it is here or dying: red as its life goes, grey while shots do
// not hurt it (+0x27D), blinking yellow while stunned; with no life left but
// not dead yet (the TRICERAPTOR dies only at the end of its hurt) empty, its
// frame blinking red. Life coming back fills it bit by bit (as a loading
// bar, from empty when it first shows); life lost goes at once, the piece
// lost shown lighter as it follows down
void addBossLifeBar(Viewer& v, std::vector<OverlayRect>& rects)
{
    constexpr float kRise = 0.6f, kFall = 0.5f;  // of the bar a second
    const uint64_t now = milliseconds();
    const float seconds = std::min(float(now - v.bossBarTime), 100.0f) / 1000.0f;
    v.bossBarTime = now;
    if (!v.settings.bossLifeBar || !v.logicLoaded || v.heroLed || v.radio.running())
        return;
    const LevelActor* boss = nullptr;
    float nearest = 0;
    for (const LevelActor& a : v.logic.actors) {
        if ((a.presence != ActorPresence::Here && a.presence != ActorPresence::Dying) || !a.shown || !a.hitByHero
            || !classIsSpecial(a))
            continue;
        // The one it shows stays while it can be shown; else the nearest
        if (&a == v.bossBarActor) {
            boss = &a;
            break;
        }
        const float d = std::hypot(a.body.x - v.mover.x, a.body.y - v.mover.y);
        if (!boss || d < nearest) {
            boss = &a;
            nearest = d;
        }
    }
    if (!boss) {
        // Out of sight a moment (2 s), it keeps its bar as it was
        if (now - v.bossBarSeen > 2000)
            v.bossBarActor = nullptr;
        return;
    }
    v.bossBarSeen = now;
    const int maxLife = boss->kind >= 0 && boss->kind < kNpcKinds ? v.npcs[size_t(boss->kind)].life() : 0;
    const float left = boss->presence == ActorPresence::Dying ? 0.0f : classFightLeft(*boss, maxLife);
    if (boss != v.bossBarActor) {
        v.bossBarActor = boss;
        v.bossBarShown = v.bossBarLost = 0;
    }
    if (left > v.bossBarShown)
        v.bossBarShown = std::min(left, v.bossBarShown + kRise * seconds);
    else
        v.bossBarShown = left;
    v.bossBarLost = std::max(v.bossBarShown, v.bossBarLost - kFall * seconds);
    const bool blink = (now / 250) % 2 == 0;
    constexpr float kX = 200, kY = 16, kWidth = 240, kHeight = 10;
    const bool lastHit = left <= 0 && boss->presence == ActorPresence::Here;
    const uint32_t frame = lastHit && blink ? 0xE02020C0u : 0xB0000000u;
    rects.push_back({ kX, kY, kWidth, kHeight, 0, 0, 0, 0, frame, false });
    rects.push_back({ kX + 2, kY + 2, kWidth - 4, kHeight - 4, 0, 0, 0, 0, 0xC0101010u, false });
    uint32_t colour = 0xFF2030C8u;  // red (red in the low byte)
    if (classStunned(*boss))
        colour = blink ? 0xFF40C8E6u : 0xFF206478u;
    else if (boss->invulnerable)
        colour = 0xFF808080u;
    const float inner = kWidth - 4;
    if (v.bossBarLost > v.bossBarShown)
        rects.push_back({ kX + 2 + inner * v.bossBarShown, kY + 2, inner * (v.bossBarLost - v.bossBarShown), kHeight - 4, 0,
                          0, 0, 0, 0xFFB4C8F0u, false });
    if (v.bossBarShown > 0)
        rects.push_back({ kX + 2, kY + 2, inner * v.bossBarShown, kHeight - 4, 0, 0, 0, 0, colour, false });
}

// Whether the text a script shows is a subtitle waiting for the use button
// (function 154)
bool messageIsSubtitle(const Viewer& v)
{
    return !v.scripts.question() && v.scripts.message()
           && v.scripts.messageStyle() == LevelScripts::MessageStyle::Subtitle;
}

// The use button on the text the game shows (FUN_0043ce5f, FUN_0043d661):
// the letters not shown yet all come; then the next line if more follow; then
// it closes (a question: answered). False if nothing is shown
bool useOnText(Viewer& v)
{
    const LevelScripts::Question* question = v.scripts.question();
    const std::string* message = v.scripts.message();
    if (!question && !message && v.notice.empty())
        return false;
    const std::string& text = question ? question->text : message ? *message : v.notice;
    if (v.menuLoaded && v.textBoxOf == text) {
        if (v.textBox.shown < text.size()) {
            v.textBox.shown = text.size();
            return true;
        }
        if (!messageIsSubtitle(v) && v.textBox.firstLine + 2 < gameTextBoxLines(v.menu, text)) {
            v.textBox.firstLine++;
            return true;
        }
    }
    if (question)
        v.scripts.answer(v.chosenAnswer);
    else if (message)
        v.scripts.closeMessage();
    else
        v.notice.clear();
    v.textBoxOf.clear();
    return true;
}

void showQuestion(Viewer& v)
{
    const LevelScripts::Question* question = v.scripts.question();
    const std::string* message = v.scripts.message();
    if (!question && !message && !v.notice.empty())
        message = &v.notice;
    std::vector<OverlayRect> rects;
    // The letters: one a frame of 30 a second
    const uint64_t clockNow = milliseconds();
    static uint64_t clockBefore = clockNow;
    v.textClock += float(std::min<uint64_t>(clockNow - clockBefore, 100));
    clockBefore = clockNow;
    int letters = 0;
    for (; v.textClock >= 1000.0f / 30.0f; v.textClock -= 1000.0f / 30.0f)
        letters++;
    // The quick save's message goes after 5 seconds, if it is still shown
    if (!v.quickSaveMessage.empty() && milliseconds() - v.quickSavedAt > 5000) {
        if (v.scripts.subtitle() == v.quickSaveMessage)
            v.scripts.setSubtitle(std::string());
        v.quickSaveMessage.clear();
    }
    // The subtitle of the scripts (function 110)
    const std::string& subtitle = v.scripts.subtitle();
    if (subtitle != v.subtitleOf) {
        v.subtitleOf = subtitle;
        v.subtitleShown = 0;
    }
    v.subtitleShown = std::min(v.subtitleShown + size_t(letters), subtitle.size());
    if (v.menuLoaded && !subtitle.empty()) {
        const std::vector<OverlayRect> sub = gameSubtitleRects(v.menu, subtitle, v.subtitleShown);
        rects.insert(rects.end(), sub.begin(), sub.end());
    }
    if ((question || message) && v.menuLoaded) {
        const std::string& text = question ? question->text : *message;
        if (v.textBoxOf != text) {
            v.textBoxOf = text;
            v.textBox = GameTextBox();
            v.textBox.text = text;
            if (question)
                v.textBox.answers = question->answers;
        }
        v.textBox.chosen = v.chosenAnswer;
        v.textBox.shown = std::min(v.textBox.shown + size_t(letters), text.size());
        v.textBox.frame += letters;
        const std::vector<OverlayRect> box = messageIsSubtitle(v) ? gameSubtitleRects(v.menu, text, v.textBox.shown)
                                                                  : gameTextBoxRects(v.menu, v.textBox);
        rects.insert(rects.end(), box.begin(), box.end());
    } else if ((question || message) && !v.font.rgba.empty()) {
        constexpr float kScale = 2.0f, kLine = kGlyphSize * kScale + 6.0f;
        const std::vector<std::string> lines = wrapText(question ? question->text : *message, 36);
        const float height = kLine * float(lines.size() + (question ? 1 : 0)) + 24.0f, top = 470.0f - height;
        rects.push_back({ 20, top, 600, height, 0, 0, 0, 0, 0xC0000000u, false });
        float y = top + 12.0f;
        for (const std::string& line : lines) {
            addText(rects, v.font, line, 36, y, kScale, 0xFFFFFFFFu);
            y += kLine;
        }
        float x = 36;
        for (size_t k = 0; question && k < question->answers.size(); k++) {
            const bool chosen = int(k) == v.chosenAnswer;
            addText(rects, v.font, question->answers[k], x, y, kScale, chosen ? 0xFF00FFFFu : 0xFF909090u);
            x += kGlyphSize * kScale * float(question->answers[k].size() + 3);
        }
    }
    const uint64_t now = milliseconds();
    static uint64_t before = now;
    addAimingScreen(v, rects, int(std::min<uint64_t>(now - before, 100)));
    addBossLifeBar(v, rects);
    before = now;
    setOverlay(rects);
}

// The actions of the weapon in the right hand. The empty hand (righthand) has
// none: the ones of righthd are used. nullptr if there are none
const std::vector<std::array<int16_t, 10>>* rightHandActions(const Character& c)
{
    if (c.rightHand < c.rightHands.size() && !c.rightHands[c.rightHand].actions.empty())
        return &c.rightHands[c.rightHand].actions;
    for (const HeldPart& part : c.rightHands)
        if (part.name.find("righthd") != std::string::npos && !part.actions.empty())
            return &part.actions;
    return nullptr;
}

// The weapon in the right hand (weapon\<hero>\weaponN), or nullptr if
// it holds none
const WeaponCharacteristics* heldWeapon(const Character& c)
{
    if (c.rightHand >= c.rightHands.size())
        return nullptr;
    const std::string& name = c.rightHands[c.rightHand].name;
    const size_t at = name.rfind("/weapon");
    if (at == std::string::npos)
        return nullptr;
    const int number = std::atoi(name.c_str() + at + 7);
    for (const WeaponCharacteristics& w : c.weapons)
        if (w.number == number)
            return &w;
    static const WeaponCharacteristics unknown;  // a weapon not in the table
    return &unknown;
}

// The weights of the hero's mixes from where it looks across (x) and up (y),
// 0..1 each, 0.5 straight ahead (FUN_00434b62): 0 (1-x)y, 1 xy, 2 x(1-y),
// 3 (1-x)(1-y)
void setLookWeights(CharacterMover& mover, float x, float y)
{
    mover.mixWeights[0] = (1 - x) * y;
    mover.mixWeights[1] = x * y;
    mover.mixWeights[2] = x * (1 - y);
    mover.mixWeights[3] = (1 - x) * (1 - y);
}

// While aiming, the nearest actor ahead is the target (FUN_00438920 looks
// for one); a new one sounds (the general sound 7 at full volume). With a
// weapon that locks onto targets the hero's torso and arm turn to it, not its
// body (only the axes +0x98, +0x9C, through FUN_00434b62): from 145 cm over
// its feet to the target's aim height (+0x262),
// each of its side and up axes gives (1 + its share of the way) / 2. Without
// a target, where the free look points (FUN_00438920 puts the look's axes in
// +0x98, +0x9C when not aiming): the hero's body and arm turn there with the
// flashlight, which follows the hand; straight ahead it is 0.5, 0.5
void lockOn(Viewer& v, const WeaponCharacteristics* weapon)
{
    const float lookX = 0.5f - 0.5f * v.lookYaw / kLookSideways;  // more is to the right
    // In water (FUN_00438920): the up axis 0x6A4 of 4096 lower, not under 0
    // (at rest 0x15C instead of 0x800), the arm and light kept over it
    const bool wading = (v.mover.floorFlags & kFloorWater) && !(v.mover.floorFlags & kFloorNotWater);
    const float waterDrop = wading ? float(0x6A4) / 4096.0f : 0.0f;
    const float lookY = 0.5f + 0.5f * (v.lookPitch >= 0 ? v.lookPitch / kLookUp : v.lookPitch / kLookDown) - waterDrop;
    setLookWeights(v.mover, std::clamp(lookX, 0.0f, 1.0f), std::clamp(lookY, 0.0f, 1.0f));
    const int target = weapon && aimingState(v.mover.state) && v.logicLoaded
                           ? aimedActor(v.logic.actors, v.mover, v.logic.hasCollision ? &v.logic.collision : nullptr)
                           : -1;
    if (target >= 0 && target != v.lastAimed)
        playLevelSound(v, v.logic.generalSounds[7], nullptr);
    v.lastAimed = target;
    if (target < 0 || !weapon->autolock)
        return;
    const LevelActor& a = v.logic.actors[size_t(target)];
    const float way[3] = { a.body.x - v.mover.x, a.body.y - v.mover.y, a.body.z + aimHeight(a.kind) - (v.mover.z + 145.0f) };
    const float length = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    if (length < 1.0f)
        return;
    // At heading 0 the hero looks along +y: its side (x) axis is +x
    const float side = (way[0] * std::cos(v.mover.heading) + way[1] * std::sin(v.mover.heading)) / length;
    const float up = way[2] / length;
    setLookWeights(v.mover, std::clamp((side + 1) / 2, 0.0f, 1.0f), std::clamp((up + 1) / 2 - waterDrop, 0.0f, 1.0f));
}

// A shot hits an actor: the effects of its weapon's impact go off
// (FUN_00454007, the actor's +0x34 from its +0x28): what its model was playing
// ends, and the three slots of the impact's group (0: 0 to 2, 1: 16 to 18,
// 2: 20 to 22) start: their particle systems let particles out (FUN_0041f41a)
// and the property animation on its model starts again (FUN_0041d9be), or
// on its light (kind 3)
void startActorEffects(Viewer& v, size_t actor, int first);
void actorHit(Viewer& v, size_t actor, int impact)
{
    if (actor >= v.actorEffects.size() || actor >= v.logic.actors.size())
        return;
    Viewer::ActorEffects& effects = v.actorEffects[actor];
    effects.player.finish(effects.look);
    startActorEffects(v, actor, impact == 1 ? 16 : impact == 2 ? 20 : 0);
}

// A group of an actor's effects goes off (its three slots from the first;
// FUN_00454007, FUN_004540bd, FUN_00454111, FUN_00454165): particle systems
// let particles out, a property animation starts again on its model or on
// its light (kind 3: the light of the scene at its middle, levelLights)
void startActorEffects(Viewer& v, size_t actor, int first)
{
    if (actor >= v.actorEffects.size() || actor >= v.logic.actors.size() || first < 0 || first + 3 > 24)
        return;
    Viewer::ActorEffects& effects = v.actorEffects[actor];
    const LevelActor& a = v.logic.actors[actor];
    for (int e = first; e < first + 3; e++) {
        int kind = a.effectKind[e], number = a.effectNumber[e];
        if (kind == 4 && number >= 0 && number < 24) {
            kind = a.effectKind[number];
            number = a.effectNumber[number];
        }
        if (kind == 1 && effects.emitters[size_t(e)].system())
            effects.emitters[size_t(e)].keepEmitting();
        else if (kind == 2 && number >= 0 && size_t(number) < v.propertyAnimations.size()) {
            effects.player.finish(effects.look);
            effects.player.start(&v.propertyAnimations[size_t(number)]);
        } else if (kind == 3 && number >= 0 && size_t(number) < v.propertyAnimations.size()) {
            effects.lightPlayer.finish(effects.lightLook);
            effects.lightPlayer.start(&v.propertyAnimations[size_t(number)], effects.lightLook);
            effects.lightLook.shown = true;
        }
    }
}

// The classes of weapons (loadWeaponClass) whose shots are not immediate
constexpr int kPlasmaWeapon = 0, kProjectileWeapon = 2, kLightningWeapon = 4, kPulsarWeapon = 5;

// A sound of a weapon's bank (a slot of its +0xC.. or of what it throws) made
// at a place; loop: it goes round until stopped. The voice, or -1
int playPartSound(Viewer& v, const HeldPart& part, int slot, const float* place, bool loop = false)
{
    if (slot < 0)
        return -1;
    std::string bank = part.name + ".";
    for (char& ch : bank)
        if (ch == '/')
            ch = '\\';
    const std::vector<int> samples = bankSamples(v, bank);
    return size_t(slot) < samples.size() ? playSampleAt(v, samples[size_t(slot)], place, 60, 0, loop) : -1;
}

// What a weapon throws lights up by the first of these animations of its
// weapon's bank (its pairs of kind 3)
void startProjectileLight(Viewer::Projectile& p, const std::vector<int>& lights)
{
    if (lights.empty() || lights[0] < 0 || size_t(lights[0]) >= p.part->lightAnimations.size())
        return;
    p.lightPlayer.finish(p.lightLook);
    p.lightPlayer.start(&p.part->lightAnimations[size_t(lights[0])], p.lightLook);
    p.lightLook.shown = true;
}

// A weapon throws what it throws (FUN_0046a639, the projectile's
// FUN_0045e893 and its +0x1C): from the muzzle towards the aim height of the
// first actor aimed at (the hero's way if none), speed cm a millisecond (the
// game's 1000, 2000 for the photopulser); the rocket's and grenade's sound
// going round as it flies (+9 of what it throws)
void throwProjectile(Viewer& v, const HeldPart& part, const WeaponCharacteristics& weapon, float speed)
{
    if (!part.hasProjectile)
        return;
    Viewer::Projectile p;
    p.part = &part;
    p.state = 1;
    p.grenade = weapon.ammunitionItem == 118;  // 'v': FUN_0046a413 makes grenades of it
    p.damage = weapon.damage;
    p.weapon = weapon.number;
    p.impact = weapon.impact;
    std::memcpy(p.place, v.muzzle, sizeof(p.place));
    float way[3] = { -std::sin(v.mover.heading), std::cos(v.mover.heading), 0 };
    const int target = v.logicLoaded ? aimedActor(v.logic.actors, v.mover, v.logic.hasCollision ? &v.logic.collision : nullptr) : -1;
    if (target >= 0) {
        const LevelActor& a = v.logic.actors[size_t(target)];
        const float to[3] = { a.body.x - p.place[0], a.body.y - p.place[1], a.body.z + aimHeight(a.kind) - p.place[2] };
        const float length = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (length > 1)
            for (int k = 0; k < 3; k++)
                way[k] = to[k] / length;
    }
    for (int k = 0; k < 3; k++)
        p.way[k] = way[k] * speed;
    // Its axes (FUN_0046a639): with someone aimed at, looking at them
    // (FUN_00475896 with 0 and up z: its way, its side z x way, and its
    // way x up); else the weapon's bone 2's (FUN_00469af0), its barrel
    // along its way: ours, from the wrist, leans, so looking along its way
    // too
    {
        float side[3] = { way[1], -way[0], 0 };
        const float length = std::hypot(side[0], side[1]);
        if (length > 1e-6f) {
            side[0] /= length;
            side[1] /= length;
            const float up[3] = { side[1] * way[2] - side[2] * way[1], side[2] * way[0] - side[0] * way[2],
                                  side[0] * way[1] - side[1] * way[0] };
            for (int k = 0; k < 3; k++) {
                p.frame[3 * k] = way[k];
                p.frame[3 * k + 1] = up[k];
                p.frame[3 * k + 2] = side[k];
            }
        }
    }
    const auto at = v.projectileSystemsAt.find(&part);
    if (at != v.projectileSystemsAt.end()) {
        for (size_t k = 0; k < part.trailSystems.size() && at->second + k < v.particleSystems.size(); k++)
            p.trail.emplace_back(&v.particleSystems[at->second + k]);
        const size_t blastAt = at->second + part.trailSystems.size();
        for (size_t k = 0; k < part.blastSystems.size() && blastAt + k < v.particleSystems.size(); k++)
            p.blast.emplace_back(&v.particleSystems[blastAt + k]);
    }
    p.flyingVoice = playPartSound(v, part, part.projectileInfo.sounds[1], p.place, true);
    startProjectileLight(p, part.projectileInfo.trailLights);
    v.projectiles.push_back(std::move(p));
}

// What the weapons threw, a frame on (FUN_0045f8a5 the rocket, FUN_0045ede3
// the grenade): flying, it goes along its way through the map as a sphere of
// 10 cm; it hits an actor when its place is within the actor's radius + 50
// of 80 cm over its feet (FUN_0045ea52). The rocket blows up on a wall, on an
// actor or after 4 s; the grenade blows up on an actor or after 2.5 s, and
// on a wall it knocks (+0xA) and lies there until its clock is at 4 s. Blowing
// up (state 3): its sound (+8), its systems let out where it is and every
// actor alive within its radius + 200 (the grenade + 300) of its aim height
// hurt by the weapon's damage (FUN_0045fe4e, FUN_0045f4e7); its smoke goes on
// until 5.5 s, then it is gone
void stepProjectiles(Viewer& v, int milliseconds)
{
    for (Viewer::Projectile& p : v.projectiles) {
        p.time += milliseconds;
        bool blowUp = false;
        // Its particles' axes (its +0x44 as it is, its +0x248): x its way
        // ahead, z up
        float axes[9];
        for (int k = 0; k < 3; k++) {
            axes[3 * k] = p.frame[3 * k];
            axes[3 * k + 1] = -p.frame[3 * k + 2];
            axes[3 * k + 2] = p.frame[3 * k + 1];
        }
        const float from[3] = { p.place[0], p.place[1], p.place[2] };
        if (p.state == 1) {
            const float to[3] = { p.place[0] + p.way[0] * float(milliseconds), p.place[1] + p.way[1] * float(milliseconds),
                                  p.place[2] + p.way[2] * float(milliseconds) };
            float end[3] = { to[0], to[1], to[2] };
            const bool wall = v.logicLoaded && v.logic.hasCollision && moveSphere(v.logic.collision, p.place, to, 10.0f, end);
            std::memcpy(p.place, end, sizeof(end));
            bool actor = false;
            for (const LevelActor& a : v.logic.actors)
                if (a.presence == ActorPresence::Here && a.shown && a.life != 0
                    && std::hypot(a.body.x - p.place[0], a.body.y - p.place[1], a.body.z + 80 - p.place[2]) < classRadius(a.kind) + 50)
                    actor = true;
            if (actor || (!p.grenade && wall))
                blowUp = true;
            else if (wall) {
                p.state = 2;
                p.time = 2000;
                if (p.flyingVoice >= 0)
                    stopVoice(p.flyingVoice);
                p.flyingVoice = -1;
                playPartSound(v, *p.part, p.part->projectileInfo.sounds[2], p.place);
            } else if (p.time >= (p.grenade ? 2500 : 4000))
                blowUp = true;
            // The trail let out along what it went this frame, from where it
            // was (FUN_00417a55 its place and axes, FUN_004170db its velocity)
            for (ParticleEmitter& e : p.trail) {
                std::memcpy(e.place, from, sizeof(from));
                std::memcpy(e.frame, axes, sizeof(axes));
                for (int k = 0; k < 3; k++)
                    e.velocity[k] = (p.place[k] - from[k]) / float(std::max(milliseconds, 1));
                e.keepEmitting();
            }
        } else if (p.state == 2) {
            // Lying where it knocked: its trail no longer let out nor going
            for (ParticleEmitter& e : p.trail)
                e.velocity[0] = e.velocity[1] = e.velocity[2] = 0;
            if (p.time >= 4000)
                blowUp = true;
        }
        if (blowUp) {
            p.state = 3;
            p.time = 4000;
            if (p.flyingVoice >= 0)
                stopVoice(p.flyingVoice);
            p.flyingVoice = -1;
            playPartSound(v, *p.part, p.part->projectileInfo.sounds[0], p.place);
            startProjectileLight(p, p.part->projectileInfo.blastLights);
            for (ParticleEmitter& e : p.blast) {
                std::memcpy(e.place, p.place, sizeof(p.place));
                std::memcpy(e.frame, axes, sizeof(axes));  // turned as thrown (+0x44)
                e.keepEmitting();
            }
            for (size_t k = 0; k < v.logic.actors.size(); k++) {
                LevelActor& a = v.logic.actors[k];
                if (a.presence != ActorPresence::Here || !a.shown || a.life == 0)
                    continue;
                const float reach = classRadius(a.kind) + (p.grenade ? 300.0f : 200.0f);
                const float d = std::hypot(a.body.x - p.place[0], a.body.y - p.place[1], a.body.z + aimHeight(a.kind) - p.place[2]);
                if (d >= reach)
                    continue;
                const NpcCharacteristics* npc = a.kind >= 0 && a.kind < kNpcKinds ? &v.npcs[size_t(a.kind)] : nullptr;
                if (hurtActor(a, p.damage, npc, d, p.weapon))
                    actorHit(v, k, p.impact);

            }
            p.state = 4;
        }
        if (p.state == 4 && p.time > 5500)
            p.state = 0;
        for (ParticleEmitter& e : p.trail)
            e.step(milliseconds);
        for (ParticleEmitter& e : p.blast)
            e.step(milliseconds);
        p.lightPlayer.step(p.lightLook, milliseconds);
        if (!p.lightPlayer.playing())
            p.lightLook.shown = false;
    }
    v.projectiles.erase(std::remove_if(v.projectiles.begin(), v.projectiles.end(),
                                       [](const Viewer::Projectile& p) { return p.state == 0; }),
                        v.projectiles.end());
}

// The class of the weapon in the right hand, -1 none
int heldWeaponClass(const Character& c)
{
    return c.rightHand < c.rightHands.size() ? c.rightHands[c.rightHand].weaponClass : -1;
}

// Where the plasma's stream is (FUN_004178da, FUN_0041f930): its particle
// 400 ms old (between 400 and 400 + the time between two), else the oldest
// one alive, else the emitter
void plasmaPoint(const ParticleEmitter& e, float out[3])
{
    std::memcpy(out, e.place, sizeof(e.place));
    const Particle* oldest = nullptr;
    const int interval = e.system() ? e.system()->interval : 0;
    for (const Particle& p : e.particles()) {
        if (!e.alive(p))
            continue;
        if (p.age >= 400 && p.age < 400 + interval) {
            oldest = &p;
            break;
        }
        if (!oldest || oldest->age <= p.age)
            oldest = &p;
    }
    if (oldest)
        std::memcpy(out, oldest->place, sizeof(oldest->place));
}

// A weapon that fires on and on (GE_PlasmaWeapon, GE_LightningWeapon), each
// frame: while the hero shoots with the action button held it fires (+0x40
// at 2; it starts with its sound +0xC and +0xE going round, FUN_0046b1c9,
// FUN_0046bb49); every delay of its table its bullets go (FUN_004490fa) and
// it stops when there are none left. The bullets of the frame hurt by the
// weapon's damage each: the lightning the three nearest actors aimed at
// under 4 m (FUN_0046bb49), the plasma every actor whose aim height is
// within its radius + 50 of the muzzle or + 40 of the stream (FUN_0046aef7)
void steadyFire(Viewer& v, const Character& character, const WeaponCharacteristics* weapon, int weaponClass,
                uint32_t buttons, int milliseconds)
{
    v.bolts.clear();
    const CharacterState s = v.mover.state;
    const bool shooting = s == CharacterState::Shoot || s == CharacterState::ShootWalking || s == CharacterState::ShootWalkingBack;
    const bool firing = weapon && v.mover.steadyFire && shooting && (buttons & kButtonAction) && v.logicLoaded;
    // The photopulser charges while it is held (FUN_0046c968: its sound +0xE
    // going round) and, let go after more than a second, its bullets go and
    // it throws its pulse at 2 cm a millisecond with its sound +0xC
    // (FUN_0046cb6c, FUN_0046c697); let go sooner, nothing
    // Its effects (FUN_0046c968, FUN_0046c697): as it starts charging all
    // stop and the ones of its pairs 0 to 3 go off (its light and smoke at
    // the muzzle); charged, past the second, the ones of its pairs 4 to 7
    // go on and on, until it is let go. Let go charged, those stop and the
    // pulse goes with a flash of 200 fading over a second (FUN_004194b5);
    // let go sooner, its pair 1 stops
    if (weaponClass == kPulsarWeapon) {
        if (character.rightHand >= character.rightHands.size())
            return;
        const HeldPart& part = character.rightHands[character.rightHand];
        useWeaponEmitters(v, part);
        const size_t ready = std::min(part.muzzleSystems, v.weaponEmitters.size());
        if (firing) {
            if (!v.charging) {
                v.charging = true;
                v.chargeTime = 0;
                v.fireLoop = playWeaponSound(v, 2, true);
                for (ParticleEmitter& e : v.weaponEmitters)
                    e.stop();
                for (size_t k = 0; k < ready; k++)
                    v.weaponEmitters[k].keepEmitting();
                startMuzzleLight(v, part);
            }
            v.chargeTime += milliseconds;
            if (v.chargeTime > 1000)
                for (size_t k = ready; k < v.weaponEmitters.size(); k++)
                    v.weaponEmitters[k].keepEmitting();
            return;
        }
        if (v.charging) {
            v.charging = false;
            if (v.fireLoop >= 0)
                stopVoice(v.fireLoop);
            v.fireLoop = -1;
            int& bullets = clipOf(v, *weapon);
            const int used = std::max(weapon->bulletsPerShot, 1);
            if (v.chargeTime > 1000) {
                for (size_t k = ready; k < v.weaponEmitters.size(); k++)
                    v.weaponEmitters[k].stop();
                if (bullets >= used) {
                    bullets -= used;
                    playWeaponSound(v, 0);
                    throwProjectile(v, part, *weapon, 2.0f);
                    v.flashStrength = 200.0f / 255.0f;
                    v.flashDuration = v.flashLeft = 1000;
                }
            } else {
                for (size_t k = 0; k < v.weaponEmitters.size(); k++)
                    if (k < part.systemSlots.size() && part.systemSlots[k] == 1)
                        v.weaponEmitters[k].stop();
            }
        }
        return;
    }
    if (!firing) {
        if (v.fireLoop >= 0)
            stopVoice(v.fireLoop);
        v.fireLoop = -1;
        if (v.boltMissLoop >= 0)
            stopVoice(v.boltMissLoop);
        v.boltMissLoop = -1;
        v.steadyFiring = false;
        v.fireTime = v.fireNext = 0;
        return;
    }
    if (!v.steadyFiring) {
        v.steadyFiring = true;
        if (weaponClass != kLightningWeapon) {
            playWeaponSound(v, 0);
            v.fireLoop = playWeaponSound(v, 2, true);
        }
        weaponFired(v, character);
    }
    for (ParticleEmitter& e : v.weaponEmitters)
        e.keepEmitting();
    int& bullets = clipOf(v, *weapon);
    const int used = std::max(weapon->bulletsPerShot, 1);
    int ticks = 0;
    v.fireTime += milliseconds;
    // The lightning's bolts go to the actors aimed at under 4 m every frame,
    // and hurt them by its bullets of the frame (FUN_0046bb49)
    std::vector<AimedActor> reached;
    if (weaponClass == kLightningWeapon) {
        v.muzzleFlash = 0;  // its +0xC flash is not made (FUN_0046b6e7)
        for (const AimedActor& t : aimedActors(v.logic.actors, v.mover, v.logic.hasCollision ? &v.logic.collision : nullptr))
            if (t.distance < 400) {
                const LevelActor& a = v.logic.actors[size_t(t.actor)];
                const std::array<float, 3> at{ a.body.x, a.body.y, a.body.z + aimHeight(a.kind) };
                const size_t perBolt = v.boltEmitters.size() / 3;
                for (size_t k = 0; k < perBolt; k++) {
                    ParticleEmitter& e = v.boltEmitters[reached.size() * perBolt + k];
                    std::memcpy(e.place, at.data(), sizeof(e.place));
                    e.keepEmitting();
                }
                // The bolt's light where it lands, its animation going on
                // and on (its +0x74)
                const HeldPart& part = character.rightHands[character.rightHand];
                Viewer::WeaponLight& light = v.boltLights[reached.size()];
                std::memcpy(light.place, at.data(), sizeof(light.place));
                const int la = part.boltLights.empty() ? -1 : part.boltLights[0];
                if (!light.player.playing() && la >= 0 && size_t(la) < part.lightAnimations.size()) {
                    light.player.start(&part.lightAnimations[size_t(la)], light.look);
                    light.look.shown = true;
                }
                reached.push_back(t);
                v.bolts.push_back(at);
                if (reached.size() == 3)
                    break;
            }
        // Reaching someone: +0xC once and +0xE going round; no one: +0x12
        // going round
        if (!reached.empty()) {
            if (v.boltMissLoop >= 0)
                stopVoice(v.boltMissLoop);
            v.boltMissLoop = -1;
            if (v.fireLoop < 0) {
                playWeaponSound(v, 0);
                v.fireLoop = playWeaponSound(v, 2, true);
            }
        } else {
            if (v.fireLoop >= 0)
                stopVoice(v.fireLoop);
            v.fireLoop = -1;
            if (v.boltMissLoop < 0)
                v.boltMissLoop = playWeaponSound(v, 6, true);
        }
    }
    while (v.fireNext < v.fireTime && weapon->delay > 0) {
        v.fireNext += weapon->delay;
        if (bullets < used) {
            v.fireTime = v.fireNext = 0;
            break;
        }
        bullets -= used;
        ticks++;
    }
    if (ticks == 0)
        return;
    for (const AimedActor& t : reached) {
        LevelActor& a = v.logic.actors[size_t(t.actor)];
        const NpcCharacteristics* npc = a.kind >= 0 && a.kind < kNpcKinds ? &v.npcs[size_t(a.kind)] : nullptr;
        if (hurtActor(a, weapon->damage * ticks, npc, t.distance, weapon->number))
            actorHit(v, size_t(t.actor), weapon->impact);
    }
    auto hurt = [&](size_t k, float distance) {
        LevelActor& a = v.logic.actors[k];
        const NpcCharacteristics* npc = a.kind >= 0 && a.kind < kNpcKinds ? &v.npcs[size_t(a.kind)] : nullptr;
        if (hurtActor(a, weapon->damage * ticks, npc, distance, weapon->number)) {
            playLog(v, "stream reaches actor " + std::to_string(k) + ": its life " + std::to_string(a.life));
            actorHit(v, k, weapon->impact);
        }
    };
    if (weaponClass == kLightningWeapon)
        return;
    float stream[3];
    std::memcpy(stream, v.muzzle, sizeof(stream));
    for (const ParticleEmitter& e : v.weaponEmitters)
        plasmaPoint(e, stream);
    for (size_t k = 0; k < v.logic.actors.size(); k++) {
        const LevelActor& a = v.logic.actors[k];
        if (a.presence != ActorPresence::Here || !a.shown || a.life == 0)
            continue;
        const float at[3] = { a.body.x, a.body.y, a.body.z + aimHeight(a.kind) };
        const float fromMuzzle = std::hypot(at[0] - v.muzzle[0], at[1] - v.muzzle[1], at[2] - v.muzzle[2]);
        const float fromStream = std::hypot(at[0] - stream[0], at[1] - stream[1], at[2] - stream[2]);
        if (fromMuzzle < classRadius(a.kind) + 50 || fromStream < classRadius(a.kind) + 40)
            hurt(k, fromMuzzle);
    }
}

// A shot leaves the weapon: it hits the actor aimed at, if there is one
void shoot(Viewer& v, const WeaponCharacteristics& weapon)
{
    if (!v.logicLoaded)
        return;
    const int target = aimedActor(v.logic.actors, v.mover, v.logic.hasCollision ? &v.logic.collision : nullptr);
    if (target < 0)
        return;
    LevelActor& a = v.logic.actors[size_t(target)];
    const NpcCharacteristics* npc = a.kind >= 0 && a.kind < kNpcKinds ? &v.npcs[size_t(a.kind)] : nullptr;
    if (hurtActor(a, weapon.damage, npc, std::hypot(a.body.x - v.mover.x, a.body.y - v.mover.y), weapon.number)) {
        playLog(v, "shot hits actor " + std::to_string(target) + ": its life " + std::to_string(a.life));
        actorHit(v, size_t(target), weapon.impact);
    }
}

// The variation of the actions (FUN_0043a286): 1 with the flashlight on and
// in the left hand (hand1, hand3, hand4)
int actionVariation(const Character& c, bool flashlightOn)
{
    if (!flashlightOn || c.leftHand >= c.leftHands.size())
        return 0;
    const char last = c.leftHands[c.leftHand].name.back();
    return last == '1' || last == '3' || last == '4' ? 1 : 0;
}

// Gives the renderer the light of this frame: the flashlight's beam (in
// camera space) and the light everywhere, by the viewer's light mode
std::vector<GlowQuad> particleQuads(const Viewer& v);
void useFlareHand(Viewer& v, const HandLight& light);
void addBlinkQuads(const Viewer& v, std::vector<GlowQuad>& out);

void showLight(Viewer& v)
{
    setLight(v.light == LightMode::Lit ? 1.0f : 0.0f);
    float place[3] = {}, aim[3] = { 0, 1, 0 };
    const bool on = v.beamOn && v.sceneShown && v.light == LightMode::Flashlight && v.character < v.characters.size();
    if (on) {
        worldToCamera(v.scene, v.beamPlace, place);
        worldDirectionToCamera(v.scene, v.beamAim, aim);
    }
    setFlashlight(on, place, aim, v.beamShape.reach, v.beamShape.coneSquared, v.beamColour);
    // Ours (the improved flashlight): the beam seen in the air, from the lens
    float lens[3] = {};
    if (on)
        worldToCamera(v.scene, v.beamLens, lens);
    setBeamInAir(on && v.settings.fineFlashlight, lens);
    // The beam seen in the camera's mirror (0x41C4A0: the flashlight turned
    // over by the mirror's matrix, the scene's +0xAC)
    {
        float mirrorPlace[3] = {}, mirrorAim[3] = { 0, 1, 0 };
        const bool mirror = v.sceneShown && v.scene.mirror.on;
        if (mirror && on) {
            float p[3], a[3];
            mirrorPoint(v.scene, v.beamPlace, p);
            mirrorDirection(v.scene, v.beamAim, a);
            worldToCamera(v.scene, p, mirrorPlace);
            worldDirectionToCamera(v.scene, a, mirrorAim);
        }
        setMirror(mirror, v.scene.mirror.rect, mirrorPlace, mirrorAim);
    }
    // The lights of type 2 that reach the camera's scene: every one on, those
    // of the list +0x3C8 and the weapons' and actors' (FUN_0041c6d0,
    // FUN_00419e50; their +0x40 says only if they light the models too)
    std::vector<SceneLight> sceneLights;
    // The lightning (FUN_00423059) is one of them in the game: a light of
    // type 2 at the world's origin reaching 100000 cm (its +0x40 at 0: it
    // lights the models too), its strength going down to nothing along its time
    // (FUN_004227df). Ours: the same light over the whole picture. The game
    // lights only its mesh, the same everywhere, so its pieces show where they
    // do not match the picture (the coarse cone of the tower of level 132
    // around its spire: the lit picture's brighter sky in its shape); a flash
    // lights the sky too. Its strength as on the mesh: 2 x its colour, up to 1
    float flash = 0;
    if (v.sceneShown && v.light == LightMode::Flashlight && v.flashLeft > 0)
        flash = 2.0f * v.flashStrength * float(v.flashLeft) / float(v.flashDuration);
    setFlash(flash);
    if (v.sceneShown && v.light == LightMode::Flashlight)
        for (size_t k = 0; k < v.otherLights.size() && k < v.logic.others.size(); k++) {
            const LightLook& look = v.otherLights[k].look;
            if (!look.shown || look.reach <= 0
                || look.colour[0] + look.colour[1] + look.colour[2] == 0)
                continue;
            SceneLight light;
            worldToCamera(v.scene, v.logic.others[k].place, light.place);
            light.reach = look.reach;
            for (int i = 0; i < 3; i++)
                light.colour[i] = float(look.colour[i]) / 255.0f;
            sceneLights.push_back(light);
        }
    if (v.sceneShown && v.light == LightMode::Flashlight)
        for (const ShownLight& shown : animatedLights(v)) {
            SceneLight light;
            worldToCamera(v.scene, shown.place, light.place);
            light.reach = shown.look->reach;
            for (int i = 0; i < 3; i++)
                light.colour[i] = float(shown.look->colour[i]) / 255.0f;
            sceneLights.push_back(light);
        }
    setSceneLights(sceneLights);
    setGlows(on ? v.flareRects : std::vector<OverlayRect>());
    // The glows' image, with the textures of the level's particle systems
    static const HandLight noLight;
    const Character* hero = v.character < v.characters.size() ? &v.characters[v.character] : nullptr;
    useFlareHand(v, hero && hero->leftHand < hero->leftHands.size() ? hero->leftHands[hero->leftHand].light : noLight);
    std::vector<GlowQuad> glows = particleQuads(v);
    addBlinkQuads(v, glows);
    setGlowQuads(glows);
}

// The places of the flare's pictures in the image of the glows: FLARE and
// GLOW side by side, LINE under them, with black between them (blending the
// nearest pixels, the edge of one would take a line of the next); the
// textures of the level's particle systems after them, row by row
constexpr int kGlowWidth = 1024, kGlowHeight = 1024, kGlowLineTop = 72, kGlowGlowLeft = 72, kGlowSystemsTop = 136;
// The texture of the title's 3D logo, after the flare's pictures
constexpr int kGlowLogoLeft = 144;

// Gives the renderer the pictures of a hand's flare, once
void useFlareHand(Viewer& v, const HandLight& light)
{
    if (v.flareHand == &light && v.systemPlaces.size() == v.particleSystems.size())
        return;
    v.flareHand = &light;
    std::vector<uint32_t> image(size_t(kGlowWidth) * kGlowHeight, 0xFF000000u);
    auto put = [&](const FlarePicture& picture, int left, int top) {
        for (int y = 0; y < picture.height && top + y < kGlowHeight; y++)
            for (int x = 0; x < picture.width && left + x < kGlowWidth; x++)
                image[size_t(top + y) * kGlowWidth + size_t(left + x)] = picture.rgba[size_t(y) * size_t(picture.width) + size_t(x)];
    };
    put(light.flare, 0, 0);
    put(light.glow, kGlowGlowLeft, 0);
    put(light.line, 0, kGlowLineTop);
    if (v.titleLogoLoaded && !v.titleLogo.textures.empty()) {
        const ModelTexture& logo = v.titleLogo.textures[0];
        FlarePicture picture;
        picture.width = picture.height = logo.size;
        picture.rgba = logo.rgba;
        put(picture, kGlowLogoLeft, 0);
    }
    // The systems' textures, a gap of 8 around each
    v.systemPlaces.assign(v.particleSystems.size(), { -1, -1 });
    int x = 0, y = kGlowSystemsTop, row = 0;
    for (size_t k = 0; k < v.particleSystems.size(); k++) {
        const FlarePicture& texture = v.particleSystems[k].texture;
        if (texture.rgba.empty())
            continue;
        if (x + texture.width > kGlowWidth) {
            x = 0;
            y += row + 8;
            row = 0;
        }
        if (y + texture.height > kGlowHeight)
            break;
        put(texture, x, y);
        v.systemPlaces[k] = { x, y };
        x += texture.width + 8;
        row = std::max(row, texture.height);
    }
    // The items' glint after them
    v.blinkPlace = { -1, -1 };
    if (!v.blink.rgba.empty()) {
        if (x + v.blink.width > kGlowWidth) {
            x = 0;
            y += row + 8;
        }
        if (y + v.blink.height <= kGlowHeight) {
            put(v.blink, x, y);
            v.blinkPlace = { x, y };
        }
    }
    setGlowImage(kGlowWidth, kGlowHeight, image.data());
}

// The glints of the items to take (FUN_00422cde, FUN_004157d5): each shown
// object of the level with the flag 0x10 (0x100 sets it, FUN_0046850c) has
// one at its place, turning (5 degrees a millisecond) and beating (up and
// down in 1.6 seconds), added as light, 80 cm wide up to 70 pixels; with the
// flag 0x40 only where the flashlight lights it and as much (FUN_00422e76),
// else always at 128
void addBlinkQuads(const Viewer& v, std::vector<GlowQuad>& out)
{
    if (!v.sceneShown || !v.logicLoaded || v.blinkPlace[0] < 0)
        return;
    const int clock = int(v.blinkClock);
    int beat = ((clock >> 5) % 50) * 512 / 50;
    if (beat > 0x100)
        beat = 0x200 - beat;
    beat = std::min(beat, 0xFF);
    const float angle = std::fmod(float(clock) * 5.0f, 360.0f) * 3.14159265f / 180.0f;
    for (const LevelObject& object : v.logic.objects) {
        // Its glint: with the object and its own switch (flag 0x20, function
        // 97; FUN_00468c2f)
        if (!object.visible || !object.shadowVisible || (object.flags & (0x10 | 0x100)) == 0)
            continue;
        float light = 128;
        if (object.flags & 0x40) {
            if (!v.beamOn)
                continue;
            light = 255.0f * flashlightStrength(v.beamPlace, v.beamAim, object.place, v.beamShape);
            if (light <= 0)
                continue;
        }
        float c[3];
        worldToCamera(v.scene, object.place, c);
        if (c[1] <= 1.0f)
            continue;
        float x, y;
        projectToPicture(v.scene, c, x, y);
        const float half = std::min(v.scene.focal * 80.0f / c[1], 35.0f);
        const uint32_t grey = uint32_t(std::clamp(light * float(beat) / 256.0f, 0.0f, 255.0f));
        GlowQuad q;
        q.colour = grey | grey << 8 | grey << 16 | 0xFF000000u;
        q.depth = c[1];
        const float cs = std::cos(angle) * half, sn = std::sin(angle) * half;
        const float dx[4] = { -cs + sn, cs + sn, -cs - sn, cs - sn }, dy[4] = { -sn - cs, sn - cs, -sn + cs, sn + cs };
        const float us[4] = { 0, 1, 0, 1 }, vs[4] = { 0, 0, 1, 1 };
        for (int k = 0; k < 4; k++) {
            q.x[k] = x + dx[k];
            q.y[k] = y + dy[k];
            q.u[k] = (float(v.blinkPlace[0]) + us[k] * float(v.blink.width)) / float(kGlowWidth);
            q.v[k] = (float(v.blinkPlace[1]) + vs[k] * float(v.blink.height)) / float(kGlowHeight);
        }
        out.push_back(q);
    }
}

// The particles to draw this frame, as the game draws them (FUN_0041e6df):
// sprites turned by their angle, their size focal x size / 8192 / depth;
// flat squares on the ground; streaks (rain) from where they are back along
// their way, a pixel wide, grey at a quarter (its way of blending 3)
std::vector<GlowQuad> particleQuads(const Viewer& v)
{
    std::vector<GlowQuad> out;
    if (!v.sceneShown || v.systemPlaces.size() != v.particleSystems.size())
        return out;
    const float focal = v.scene.focal;
    auto project = [&](const float world[3], float& x, float& y, float& depth) {
        float c[3];
        worldToCamera(v.scene, world, c);
        depth = c[1];
        if (depth <= 1.0f)
            return false;
        projectToPicture(v.scene, c, x, y);
        return true;
    };
    auto draw = [&](const ParticleEmitter& emitter) {
        const ParticleSystem* s = emitter.system();
        if (!s)
            return;
        const size_t index = size_t(s - v.particleSystems.data());
        if (index >= v.systemPlaces.size() || v.systemPlaces[index][0] < 0)
            return;
        const float ax = float(v.systemPlaces[index][0]), ay = float(v.systemPlaces[index][1]);
        const float tw = float(s->texture.width), th = float(s->texture.height);
        for (const Particle& p : emitter.particles()) {
            if (!emitter.drawn(p))
                continue;
            // Its way of blending (the streaks always 3, grey; FUN_0041e6df)
            // and the alpha of that way (DAT_005258a8: 0x7F, 0xFF, 0xFF, 0x3F)
            const int blend = s->shape == ParticleShape::Streak ? 3 : std::clamp(p.blend, 0, 3);
            static const uint32_t kAlphas[4] = { 0x7F, 0xFF, 0xFF, 0x3F };
            const float grey = s->shape == ParticleShape::Streak ? 0.5f : 1.0f;
            auto part = [&](uint8_t c) { return uint32_t(std::clamp(float(c) * grey, 0.0f, 255.0f)); };
            GlowQuad q;
            q.blend = blend;
            q.colour = part(p.colour[0]) | part(p.colour[1]) << 8 | part(p.colour[2]) << 16 | kAlphas[blend] << 24;
            const float us[4] = { p.u0, p.u1, p.u0, p.u1 }, vs[4] = { p.v0, p.v0, p.v1, p.v1 };
            for (int k = 0; k < 4; k++) {
                q.u[k] = (ax + us[k] * tw) / float(kGlowWidth);
                q.v[k] = (ay + vs[k] * th) / float(kGlowHeight);
            }
            float x = 0, y = 0, depth = 0;
            if (s->shape == ParticleShape::Sprite) {
                if (!project(p.place, x, y, depth))
                    continue;
                // Its corners as the game's (FUN_0041e6df): at its angle and
                // a quarter turn on, focal x size / 8192 / depth from its
                // middle; at the particles' start angle of -45 degrees
                // (FUN_0041f0b7) a square of side that x 1.41, its picture
                // upright. Taken as a square of side that x 2, level 63's
                // arc between two poles went past them
                const float half = focal * p.size / 8192.0f / depth * 0.70710678f;
                const float turned = p.angle + 0.78539816f;
                const float cs = std::cos(turned) * half, sn = std::sin(turned) * half;
                const float dx[4] = { -cs + sn, cs + sn, -cs - sn, cs - sn }, dy[4] = { -sn - cs, sn - cs, -sn + cs, sn + cs };
                for (int k = 0; k < 4; k++) {
                    q.x[k] = x + dx[k];
                    q.y[k] = y + dy[k];
                }
            } else if (s->shape == ParticleShape::Flat) {
                const float h = p.size / 256.0f * 0.05f;
                const float cs = std::cos(p.angle) * h, sn = std::sin(p.angle) * h;
                const float cx[4] = { -cs + sn, cs + sn, -cs - sn, cs - sn }, cy[4] = { -sn - cs, sn - cs, -sn + cs, sn + cs };
                bool seen = true;
                for (int k = 0; k < 4 && seen; k++) {
                    const float corner[3] = { p.place[0] + cx[k], p.place[1] + cy[k], p.place[2] };
                    seen = project(corner, q.x[k], q.y[k], q.cornerDepth[k]);
                    depth = q.cornerDepth[k];
                }
                if (!seen)
                    continue;
            } else {
                const float back[3] = { p.place[0] - p.velocity[0] * p.size / 4096.0f,
                                        p.place[1] - p.velocity[1] * p.size / 4096.0f,
                                        p.place[2] - p.velocity[2] * p.size / 4096.0f };
                float x2, y2;
                if (!project(p.place, x, y, depth) || !project(back, x2, y2, depth))
                    continue;
                const float xs[4] = { x, x + 1.0f, x2, x2 + 1.0f }, ys[4] = { y, y, y2, y2 };
                for (int k = 0; k < 4; k++) {
                    q.x[k] = xs[k];
                    q.y[k] = ys[k];
                }
            }
            q.depth = depth;
            out.push_back(q);
        }
    };
    for (const ParticleEmitter& e : v.thingEmitters)
        draw(e);
    for (const ParticleEmitter& e : v.weaponEmitters)
        draw(e);
    for (const ParticleEmitter& e : v.boltEmitters)
        draw(e);
    for (const Viewer::Projectile& p : v.projectiles) {
        for (const ParticleEmitter& e : p.trail)
            draw(e);
        for (const ParticleEmitter& e : p.blast)
            draw(e);
    }
    for (const Viewer::ActorEffects& effects : v.actorEffects)
        for (const ParticleEmitter& e : effects.emitters)
            if (e.system())
                draw(e);
    for (const Viewer::ObjectParts& parts : v.objectParts)
        for (const ParticleEmitter& e : parts.emitters)
            if (e.system())
                draw(e);
    if (v.rainOn)
        draw(v.rain);
    for (const ParticleEmitter& e : v.heroSplashes)
        if (e.system())
            draw(e);
    for (const Viewer::ActorEffects& effects : v.actorEffects)
        for (int k = 0; k < 3; k++) {
            draw(effects.splashes[k]);
            draw(effects.thrashes[k]);
            if (k < 2)
                draw(effects.eyes[k]);
        }
    if (v.heroRing.system())
        draw(v.heroRing);
    if (v.heroBlood.system())
        draw(v.heroBlood);
    return out;
}

// The shafts of light of the title's logo: menu\menu2's model, its letters
// drawn out backwards, turned as FUN_0047b69b turns it (a clock going down 20
// a frame: one angle by its sine, the other by its cosine; their sizes are
// ours) and added as light behind the logo's picture, the front of its
// letters on the picture's
std::vector<GlowQuad> titleLogoQuads(Viewer& v, int milliseconds)
{
    std::vector<GlowQuad> out;
    if (!v.titleLogoLoaded || v.titleLogo.textures.empty())
        return out;
    v.titleLogoPhase -= 20.0f * float(milliseconds) / 33.0f;
    const float theta = v.titleLogoPhase * 2.0f * 3.14159265f / 4096.0f;
    // The back copy of the letters is 42 lower: tilted so that it is behind
    // them, the shafts open out evenly round the logo
    const float yaw = 0.12f * std::sin(theta), pitch = -0.205f + 0.06f * std::cos(theta);
    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    // The letters at y 0, over the logo's picture (138 x 139 of the model on
    // its 295 x 185 pixels: a scale across and another up); their shafts (y
    // down to -202) come towards the eye, opening out to about twice as big
    constexpr float kDepth = 420.0f, kFocalX = 2.14f * 420.0f, kFocalY = 1.33f * 420.0f;
    constexpr float kCentreX = 320.0f, kCentreY = 147.0f;
    const size_t count = v.titleLogo.vertices.size();
    std::vector<float> sx(count), sy2(count);
    std::vector<bool> seen(count);
    for (size_t k = 0; k < count; k++) {
        const ModelVertex& p = v.titleLogo.vertices[k];
        // Turned about z (up) by yaw, then about x by pitch; y is away from the eye
        const float x0 = p.x + 6.0f;  // the letters' middle
        const float x1 = x0 * cy - p.y * sy, y1 = x0 * sy + p.y * cy, z1 = p.z;
        const float y2 = y1 * cp - z1 * sp, z2 = y1 * sp + z1 * cp;
        const float depth = kDepth + y2;
        if (depth <= 10.0f)
            continue;
        sx[k] = kCentreX + kFocalX * x1 / depth;
        sy2[k] = kCentreY - kFocalY * z2 / depth;
        seen[k] = true;
    }
    const float u0 = float(kGlowLogoLeft) / float(kGlowWidth), size = float(v.titleLogo.textures[0].size);
    for (const ModelMaterial& material : v.titleLogo.materials)
        for (size_t k = 0; k + 2 < material.triangles.size(); k += 3) {
            const uint32_t i[4] = { material.triangles[k], material.triangles[k + 1], material.triangles[k + 2],
                                    material.triangles[k + 2] };
            if (i[0] >= count || i[1] >= count || i[2] >= count || !seen[i[0]] || !seen[i[1]] || !seen[i[2]])
                continue;
            GlowQuad q;
            for (int c = 0; c < 4; c++) {
                const ModelVertex& p = v.titleLogo.vertices[i[c]];
                q.x[c] = sx[i[c]];
                q.y[c] = sy2[i[c]];
                q.u[c] = u0 + p.u * size / float(kGlowWidth);
                q.v[c] = p.v * size / float(kGlowHeight);
            }
            // Twice: the game's shafts are about that bright
            q.colour = 0xFFFFFFFFu;
            out.push_back(q);
            out.push_back(q);
        }
    return out;
}

// The flare of the flashlight (FUN_00414fa9): at the bulb (bone 2 of the
// hand, FUN_00417d64) seen in front of the camera, by how much the hand
// points at the camera (the hand's +y against the view, FUN_00417dcb): more
// than 0, the FLARE and GLOW pictures (96 pixels, their colour that much);
// more than 0.8984375, also the LINE streak, 60 pixels to each side. In a
// camera with a mirror it is drawn a second time as seen in the mirror, only
// inside its rectangle (the loop over DAT_00505b29 + 1 with the mirror's
// matrix DAT_00505888 and FUN_00489280)
void addFlareRects(Viewer& v, const HandLight& light, const float world[3], const float worldAim[3],
                   const float* clip);
void placeFlare(Viewer& v, const HeldPart& hand, const BoneMatrix& wrist, const float turn[9])
{
    v.flareRects.clear();
    const HandLight& light = hand.light;
    if (!light.light || light.flare.rgba.empty() || hand.model.bones.size() < 3 || !v.sceneShown)
        return;
    useFlareHand(v, light);
    const float* rest = hand.model.bones[2].rest;
    float local[3], world[3];
    for (int k = 0; k < 3; k++)
        local[k] = wrist.m[0][k] * rest[0] + wrist.m[1][k] * rest[1] + wrist.m[2][k] * rest[2] + wrist.m[3][k];
    const float feet[3] = { v.mover.x, v.mover.y, v.mover.z };
    for (int k = 0; k < 3; k++)
        world[k] = turn[3 * k] * local[0] + turn[3 * k + 1] * local[1] + turn[3 * k + 2] * local[2] + feet[k];
    addFlareRects(v, light, world, v.beamAim, nullptr);
    if (v.scene.mirror.on) {
        float mirrored[3], mirroredAim[3];
        mirrorPoint(v.scene, world, mirrored);
        mirrorDirection(v.scene, v.beamAim, mirroredAim);
        addFlareRects(v, light, mirrored, mirroredAim, v.scene.mirror.rect);
    }
}

// Ours (the improved flashlight): how much of the flare shows by how much
// the lamp faces the camera: none up to 0.5, all of it from 0.9
float smoothFacing(float facing)
{
    const float t = std::clamp((facing - 0.5f) / 0.4f, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void addFlareRects(Viewer& v, const HandLight& light, const float world[3], const float worldAim[3],
                   const float* clip)
{
    float camera[3], aim[3];
    worldToCamera(v.scene, world, camera);
    worldDirectionToCamera(v.scene, worldAim, aim);
    const size_t first = v.flareRects.size();
    const float facing = std::min(1.0f, -aim[1]);
    if (camera[1] <= 1.0f || facing <= 0.0f)
        return;
    float x, y;
    projectToPicture(v.scene, camera, x, y);
    // The game's colours are 0x00RRGGBB, the renderer's 0xAABBGGRR
    auto colour = [](float red, float green, float blue, float by) {
        auto part = [by](float c) { return uint32_t(std::clamp(c * by, 0.0f, 255.0f)); };
        return part(red) | part(green) << 8 | part(blue) << 16 | 0xFF000000u;
    };
    // The streak: from 0.8984375 on, (facing - 0.8984375) x 9.846 of its
    // colour (its three bytes are red, green, blue)
    const float u = 1.0f / kGlowWidth, w = 1.0f / kGlowHeight;
    const float lineTop = (kGlowLineTop + 0.5f) * w, lineBottom = (kGlowLineTop + 7.5f) * w;
    if (facing > 0.8984375f && !light.line.rgba.empty()) {
        const float by = (facing - 0.8984375f) * 9.84615421f;
        const uint32_t streak = colour(light.streakColour[0], light.streakColour[1], light.streakColour[2], by);
        v.flareRects.push_back({ x, y - 3, 60, 6, 0, lineTop, 64 * u, lineBottom, streak, true });
        v.flareRects.push_back({ x - 60, y - 3, 60, 6, 64 * u, lineTop, 0, lineBottom, streak, true });
    }
    // FLARE at half the facing, GLOW at that squared (the bytes of the hand's
    // colour are red, green, blue). Ours, with the improved flashlight: only
    // as it points at the camera (the game's shows a little at any angle: a
    // blurred patch on the body when it points down)
    const float shown = v.settings.fineFlashlight ? smoothFacing(facing) : facing;
    const float half = std::min(1.0f, 0.5f * shown);
    const float red = float(light.flareColour & 255), green = float((light.flareColour >> 8) & 255),
                blue = float((light.flareColour >> 16) & 255);
    v.flareRects.push_back({ x - 48, y - 48, 96, 96, 0, 0, 64 * u, 64 * w, colour(red, green, blue, half), true });
    v.flareRects.push_back({ x - 48, y - 48, 96, 96, kGlowGlowLeft * u, 0, (kGlowGlowLeft + 64) * u, 64 * w,
                             colour(red, green, blue, half * half), true });
    if (!clip)
        return;
    // Cut to the mirror's rectangle (its texture coordinates with it)
    for (size_t k = v.flareRects.size(); k-- > first;) {
        OverlayRect& r = v.flareRects[k];
        const float left = std::max(r.x, clip[0]), right = std::min(r.x + r.width, clip[0] + clip[2]);
        const float top = std::max(r.y, clip[1]), bottom = std::min(r.y + r.height, clip[1] + clip[3]);
        if (right <= left || bottom <= top) {
            v.flareRects.erase(v.flareRects.begin() + std::ptrdiff_t(k));
            continue;
        }
        const float du = (r.u1 - r.u0) / r.width, dv = (r.v1 - r.v0) / r.height;
        const float u0 = r.u0 + (left - r.x) * du, u1 = r.u0 + (right - r.x) * du;
        const float v0 = r.v0 + (top - r.y) * dv, v1 = r.v0 + (bottom - r.y) * dv;
        r.x = left, r.y = top, r.width = right - left, r.height = bottom - top;
        r.u0 = u0, r.u1 = u1, r.v0 = v0, r.v1 = v1;
    }
}

// The beam of the flashlight the character holds in its left hand, if it is
// on. As the game (FUN_00449662 places the hand's spot light, FUN_00418461,
// where the hand is and turned as it is): from the left wrist, along the
// hand's own +y (the depth of the spot's view, FUN_0041a2c0), so it follows
// the arm in every animation (also the free look's, which turns the arm)
void aimFlashlight(Viewer& v, const Character& c, const std::vector<BoneMatrix>& bones)
{
    v.beamOn = false;
    v.flareRects.clear();
    const int wrist = wristBone(c.model, true);
    if (actionVariation(c, v.flashlightOn) != 1 || wrist < 0 || size_t(wrist) >= bones.size())
        return;
    const BoneMatrix& b = bones[size_t(wrist)];
    float turn[9];
    turnAboutZ(v.mover.heading, turn);
    const float at[3] = { b.m[3][0], b.m[3][1], b.m[3][2] };
    const float along[3] = { b.m[1][0], b.m[1][1], b.m[1][2] };
    const float feet[3] = { v.mover.x, v.mover.y, v.mover.z };
    float aim[3];
    for (int k = 0; k < 3; k++) {
        v.beamPlace[k] = turn[3 * k] * at[0] + turn[3 * k + 1] * at[1] + turn[3 * k + 2] * at[2] + feet[k];
        aim[k] = turn[3 * k] * along[0] + turn[3 * k + 1] * along[1] + turn[3 * k + 2] * along[2];
    }
    const float length = std::sqrt(aim[0] * aim[0] + aim[1] * aim[1] + aim[2] * aim[2]);
    if (length < 1e-4f)
        return;
    const float heading = std::atan2(-aim[0], aim[1]);
    const float pitch = std::asin(std::clamp(aim[2] / length, -1.0f, 1.0f));
    v.beamAim[0] = -std::sin(heading) * std::cos(pitch);
    v.beamAim[1] = std::cos(heading) * std::cos(pitch);
    v.beamAim[2] = std::sin(pitch);
    v.beamOn = true;
    // Ours: the lens, the bulb of the hand (its bone 2, where the game puts
    // the flare); without it, the wrist
    std::memcpy(v.beamLens, v.beamPlace, sizeof(v.beamLens));
    const SkeletonModel& lamp = c.leftHands[c.leftHand].model;
    if (lamp.bones.size() >= 3) {
        const float* rest = lamp.bones[2].rest;
        float local[3];
        for (int k = 0; k < 3; k++)
            local[k] = b.m[0][k] * rest[0] + b.m[1][k] * rest[1] + b.m[2][k] * rest[2] + b.m[3][k];
        for (int k = 0; k < 3; k++)
            v.beamLens[k] = turn[3 * k] * local[0] + turn[3 * k + 1] * local[1] + turn[3 * k + 2] * local[2] + feet[k];
    }
    const HandLight& light = c.leftHands[c.leftHand].light;
    v.beamShape = flashlightShape(light.flags);
    for (int k = 0; k < 3; k++)
        v.beamColour[k] = float((light.spotColour >> (8 * k)) & 0xFF) / 255.0f;
    placeFlare(v, c.leftHands[c.leftHand], b, turn);
}

// Free look (the game's, FUN_00438920 +0x98, +0x9C): standing with the
// flashlight on, the free look key and the arrows, or the left mouse button
// and the mouse, turn the flashlight; let go, it comes back. Clears the
// arrows it uses
// The left stick moves the hero freely (ours; the game has only its tank
// controls, which the directional pad keeps): the hero turns towards where
// the stick points as seen from the camera and walks that way, running with
// the stick pushed fully (or with run). The camera of when the stick was
// pushed stays the reference until it is let go, so that a change of camera
// does not turn the way round
void freeStick(Viewer& v, CharacterKeys& keys, float frameMilliseconds)
{
    float x, y;
    padStick(true, x, y);
    const float push = std::sqrt(x * x + y * y);
    if (push <= 0 || s_classicStick || !v.placed || v.still || v.heroLed || v.onPath || keys.aim || !v.sceneShown
        || v.mover.state == CharacterState::Dead) {
        v.stickHeld = false;
        return;
    }
    if (!v.stickHeld) {
        v.stickScene = v.scene;
        v.stickHeld = true;
    }
    const float origin[3] = { 0, 0, 0 }, ahead[3] = { 0, 1, 0 }, side[3] = { 1, 0, 0 };
    float o[3], f[3], r[3];
    cameraToWorld(v.stickScene, origin, o);
    cameraToWorld(v.stickScene, ahead, f);
    cameraToWorld(v.stickScene, side, r);
    float fx = f[0] - o[0], fy = f[1] - o[1], rx = r[0] - o[0], ry = r[1] - o[1];
    const float fl = std::max(std::sqrt(fx * fx + fy * fy), 1e-4f), rl = std::max(std::sqrt(rx * rx + ry * ry), 1e-4f);
    fx /= fl;
    fy /= fl;
    rx /= rl;
    ry /= rl;
    const float dx = rx * x + fx * y, dy = ry * x + fy * y;
    const float wanted = std::atan2(-dx, dy);  // at heading 0 the hero looks along +y, more is left
    const float off = std::remainder(wanted - v.mover.heading, 2.0f * 3.14159265f);
    const float most = 7.0f * frameMilliseconds / 1000.0f;  // radians it turns in this frame
    v.mover.heading += std::clamp(off, -most, most);
    keys.left = keys.right = keys.back = false;
    keys.forward = keys.forward || std::fabs(off) < 1.2f;
    keys.run = keys.run || push > 0.9f;
}

void freeLook(Viewer& v, CharacterKeys& keys, float frameMilliseconds)
{
    const bool standing = v.mover.state == CharacterState::Idle && !keys.aim;
    float padX, padY;
    padStick(false, padX, padY);
    const bool withPad = padX != 0 || padY != 0;
    const bool withKeys = controlHeld(v.gameKeys, kActionFreeLook);
    const bool withMouse = mouseButtonHeld(false);
    const float seconds = frameMilliseconds / 1000.0f;
    float mouseX, mouseY;
    mousePixelPosition(mouseX, mouseY);
    if (v.flashlightOn && standing && (withKeys || withMouse || withPad)) {
        if (withPad) {
            // The stick is a place, not a speed (ours: a pad measures how far
            // it is pushed): pushed a little the beam turns a little and stays,
            // pushed all the way it reaches the edge; it gets there as fast as
            // the keys turn it
            const float yawWanted = -padX * kLookSideways;
            const float pitchWanted = padY >= 0 ? padY * kLookUp : padY * kLookDown;
            const float most = kLookSpeed * seconds;
            v.lookYaw += std::clamp(yawWanted - v.lookYaw, -most, most);
            v.lookPitch += std::clamp(pitchWanted - v.lookPitch, -most, most);
        }
        if (withKeys) {
            v.lookYaw += ((keys.left ? 1.0f : 0.0f) - (keys.right ? 1.0f : 0.0f)) * kLookSpeed * seconds;
            v.lookPitch += ((keys.forward ? 1.0f : 0.0f) - (keys.back ? 1.0f : 0.0f)) * kLookSpeed * seconds;
            keys.forward = keys.back = keys.left = keys.right = false;
        }
        if (withMouse) {
            if (v.mouseLooking) {
                int width, height;
                windowPixelSize(width, height);
                const float scale = 4.0f / float(std::max(width, 1));
                v.lookYaw -= (mouseX - v.mouseFrom[0]) * scale;
                v.lookPitch -= (mouseY - v.mouseFrom[1]) * scale;
            }
            v.mouseLooking = true;
        } else
            v.mouseLooking = false;
        v.lookYaw = std::clamp(v.lookYaw, -kLookSideways, kLookSideways);
        v.lookPitch = std::clamp(v.lookPitch, -kLookDown, kLookUp);
    } else {
        v.mouseLooking = false;
        const float back = std::max(0.0f, 1.0f - 6.0f * seconds);
        v.lookYaw *= back;
        v.lookPitch *= back;
    }
    v.mouseFrom[0] = mouseX;
    v.mouseFrom[1] = mouseY;
}

// Whether the level is lit (isLevelLit, 0x4320E7): its state's bits 0x20
// (it can be lit) and 0x10 (the lights switched on)
bool levelLit(const Viewer& v)
{
    const int level = currentLevel(v);
    return level >= 0 && level < 256 && (v.scripts.state().levels[level] & 0x30) == 0x30;
}

// The lights of the level's set that shine all around, this frame: the
// level's own (lit or dark colour by the level's state, FUN_0044fba2) and the
// hero's while the flashlight is on (FUN_0043a3e0 makes it, FUN_0043a655
// places it every frame: grey 0x78, reaching 80 cm, 20 cm over the hero's
// bone 3, the chest)
// The lights the weapons' and actors' property animations drive that are on
// now, with their places
std::vector<ShownLight> animatedLights(const Viewer& v)
{
    std::vector<ShownLight> out;
    auto add = [&](const LightLook& look, const float* place) {
        if (!look.shown || look.reach <= 0 || look.colour[0] + look.colour[1] + look.colour[2] == 0)
            return;
        out.push_back({ &look, { place[0], place[1], place[2] } });
    };
    add(v.muzzleLight.look, v.muzzleLight.place);
    for (const Viewer::Projectile& p : v.projectiles)
        add(p.lightLook, p.place);
    for (const Viewer::WeaponLight& l : v.boltLights)
        add(l.look, l.place);
    for (size_t k = 0; k < v.actorEffects.size() && k < v.logic.actors.size(); k++) {
        const LevelActor& a = v.logic.actors[k];
        const float at[3] = { a.body.x, a.body.y, a.body.z + aimHeight(a.kind) };
        add(v.actorEffects[k].lightLook, at);
    }
    return out;
}

std::vector<PointLight> levelLights(const Viewer& v)
{
    std::vector<PointLight> lights;
    if (!v.sceneShown)
        return lights;
    const bool lit = levelLit(v);
    if (v.logicLoaded)
        for (const LevelLight& l : v.logic.lights) {
            PointLight light;
            std::memcpy(light.place, l.place, sizeof(light.place));
            const uint8_t* colour = lit ? l.colourLit : l.colourDark;
            for (int i = 0; i < 3; i++)
                light.colour[i] = float(colour[i]) / 255.0f;
            light.fullReach = l.fullReach;
            light.reach = l.reach;
            lights.push_back(light);
        }
    // The lightning (FUN_00423059): a light of type 2 at the world's origin
    // reaching 100000 cm, its strength going down along its time
    if (v.flashLeft > 0) {
        PointLight light;
        for (float& c : light.colour)
            c = v.flashStrength * float(v.flashLeft) / float(v.flashDuration);
        light.reach = 100000.0f;
        lights.push_back(light);
    }
    // The weapons' and actors' lights their animations drive
    for (const ShownLight& shown : animatedLights(v)) {
        // Not with its +0x40 (FUN_0041b100): the PHOTOSAURE's light as it
        // appears lights only the floor round it, its shadow dark on it
        if (!shown.look->lightsModels)
            continue;
        PointLight light;
        std::memcpy(light.place, shown.place, sizeof(light.place));
        for (int i = 0; i < 3; i++)
            light.colour[i] = float(shown.look->colour[i]) / 255.0f;
        light.reach = shown.look->reach;
        lights.push_back(light);
    }
    // The lights of the list +0x3C8 (type 2; FUN_0044f99f)
    for (size_t k = 0; k < v.otherLights.size() && k < v.logic.others.size(); k++) {
        const LightLook& look = v.otherLights[k].look;
        if (!look.shown || look.reach <= 0 || !look.lightsModels)
            continue;
        PointLight light;
        std::memcpy(light.place, v.logic.others[k].place, sizeof(light.place));
        for (int i = 0; i < 3; i++)
            light.colour[i] = float(look.colour[i]) / 255.0f;
        light.reach = look.reach;
        lights.push_back(light);
    }
    if (v.heroLightOn) {
        PointLight light;
        std::memcpy(light.place, v.heroLight, sizeof(light.place));
        for (float& c : light.colour)
            c = float(0x78) / 255.0f;
        light.reach = 80.0f;
        lights.push_back(light);
    }
    return lights;
}

// The light of the models this frame (FUN_00426070): the level's ambient
// colour (lit or not, setupLevelFromDram); the lights of the level's set are
// worked out by bone (levelLights) and the flashlight's beam in the shader
// (setFlashlight). The two lights of the camera's scene (the moon) are its
// "LightMesh", the shadows' (FUN_0041bd50, FUN_00489f30): they light no model
void showModelLight(const Viewer& v)
{
    const bool lit = levelLit(v);
    const uint8_t* colour = lit ? v.logic.ambientLit : v.logic.ambientDark;
    const float ambient[3] = { float(colour[0]) / 255.0f, float(colour[1]) / 255.0f, float(colour[2]) / 255.0f };
    setModelLight(ambient);
}

// The walk and the turn of the hero led by a scene (FUN_00438759): it has
// reached the marked place once the way to it points back from where it
// started; the turn goes evenly to its end (FUN_00438147)
void stepLedHero(Viewer& v, float frameMilliseconds)
{
    if (v.walkMarker >= 0 && size_t(v.walkMarker) < v.logic.markers.size()) {
        const LevelMarker& m = v.logic.markers[size_t(v.walkMarker)];
        // Over once the way left points against the way from the start, in 3D
        // (FUN_00438759): with the marker above the floor, the hero goes on a
        // little past it (radio 98: 87 cm above, about 35 cm past it)
        const float way[3] = { m.place[0] - v.walkFrom[0], m.place[1] - v.walkFrom[1], m.place[2] - v.walkFrom[2] };
        const float left[3] = { m.place[0] - v.mover.x, m.place[1] - v.mover.y, m.place[2] - v.mover.z };
        if (way[0] * left[0] + way[1] * left[1] + way[2] * left[2] <= 0)
            v.walkMarker = -1;
    } else
        v.walkMarker = -1;
    if (v.turning) {
        const float before = v.turnTime;
        v.turnTime += frameMilliseconds;
        if (v.turnTime >= v.turnDuration) {
            v.mover.heading = turnEndHeading(v);
            v.turning = false;
        } else
            v.mover.heading = turnTowards(v.mover.heading, turnEndHeading(v), before, v.turnTime, v.turnDuration);
    }
}

void posePickup(const Viewer& v, std::vector<PosedPiece>& out);

// A frame of the hero on its line (FUN_004379da): with the buttons of its
// forward mask held it plays its forward animation and goes on by as much as
// the animation moves it ahead, with the back mask its back one and goes back
// by that, else its still one; it stands on the line where it has got (between its ends)
// turned as the places at both ends say, in between
void stepPath(Viewer& v, const SkeletonModel& model, float milliseconds)
{
    const bool on = (v.inputHeld & v.pathForwardMask) != 0, back = !on && (v.inputHeld & v.pathBackMask) != 0;
    const int identifier = on ? v.pathForward : back ? v.pathBack : v.pathIdle;
    int asked = animationWithIdentifier(model, identifier);
    if (asked < 0)
        asked = animationWithIdentifier(model, v.pathIdle);
    if (asked >= 0) {
        CharacterMover body = v.mover;
        body.x = body.y = body.z = 0;
        body.heading = 0;
        moveBody(body, model, asked, milliseconds, 0, nullptr);
        // Its move ahead (y of the model's move, +0xB4), with its sign
        const float moved = body.y;
        body.x = v.mover.x;
        body.y = v.mover.y;
        body.z = v.mover.z;
        body.heading = v.mover.heading;
        v.mover = body;
        if (on)
            v.pathAt += moved;
        else if (back)
            v.pathAt -= moved;
    }
    v.pathAt = std::clamp(v.pathAt, 0.0f, v.pathLength);
    if (v.pathFrom < 0 || v.pathTo < 0 || size_t(std::max(v.pathFrom, v.pathTo)) >= v.logic.markers.size())
        return;
    const LevelMarker& a = v.logic.markers[size_t(v.pathFrom)];
    const LevelMarker& b = v.logic.markers[size_t(v.pathTo)];
    const float t = v.pathLength > 0 ? v.pathAt / v.pathLength : 0.0f;
    v.mover.x = a.place[0] + (b.place[0] - a.place[0]) * t;
    v.mover.y = a.place[1] + (b.place[1] - a.place[1]) * t;
    v.mover.z = a.place[2] + (b.place[2] - a.place[2]) * t;
    v.mover.heading = a.angles[2] + std::remainder(b.angles[2] - a.angles[2], 2.0f * 3.14159265f) * t;
}

// The object whose model the hero is drawn with (scene orders 49, 50): its
// model playing the hero's animation asked for, where the hero is; the hero's
// own is hidden 2 s after taking it, the object's 2 s after giving it back
// (FUN_00438520)
void poseHeroObject(Viewer& v, std::vector<PosedPiece>& out)
{
    if (v.heroObject < 0 || size_t(v.heroObject) >= v.logic.objects.size())
        return;
    const LevelObject& object = v.logic.objects[size_t(v.heroObject)];
    if (object.model < 0 || size_t(object.model) >= v.levelModels.size())
        return;
    if (v.heroObjectBack && v.heroObjectClock >= 2000) {
        v.heroObject = -1;
        return;
    }
    const SkeletonModel& model = v.levelModels[size_t(object.model)];
    int asked = v.ledAnimation >= 0 ? animationWithIdentifier(model, v.ledAnimation) : -1;
    if (asked < 0 && !model.animations.empty())
        asked = v.heroObjectBody.animation >= 0 ? v.heroObjectBody.animation : 0;
    CharacterMover& body = v.heroObjectBody;
    if (asked >= 0) {
        body.x = body.y = body.z = 0;
        body.heading = 0;
        moveBody(body, model, asked, 16.0f, 0, nullptr);
    }
    std::vector<BoneMatrix> bones;
    if (!body.pose.place.empty())
        buildSkeleton(model, body.pose, bones);
    else
        poseSkeleton(model, model.animations.size(), 0, bones);
    PosedPiece piece{ &model, {} };
    skinVertices(model, bones, piece.vertices);
    poseShadow(piece, model, bones);
    turnAboutZ(v.mover.heading, piece.turn);
    piece.place[0] = v.mover.x;
    piece.place[1] = v.mover.y;
    piece.place[2] = v.mover.z;
    piece.firstTexture = firstTextureOf(v, &model);
    piece.shadow = true;
    piece.shadowFloor = v.mover.z;
    out.push_back(std::move(piece));
}

// Whether the hero's own model is drawn (not while it has an object's, 2 s
// after taking it)
bool heroOwnModelShown(const Viewer& v)
{
    return v.heroObject < 0 || v.heroObjectBack || v.heroObjectClock < 2000;
}

// The screen's effects of a frame: the fade of the scene, the shaking and the
// cinema bands
void stepScreenEffects(Viewer& v, float milliseconds)
{
    if (v.blackAfterMovie > 0 && !v.fadeWaiting)
        v.blackAfterMovie--;  // the script has not faded (yet) after its video
    if (v.sceneFadeHold > 0) {
        v.fadeOn = false;
        setSceneFade(1.0f, 0.0f);
    } else if (v.fadeOn) {
        v.fadeTime += milliseconds;
        if (v.fadeTime >= v.fadeDuration)
            v.fadeOn = false;  // the game stops drawing it (+0x7D1)
    }
    if (v.sceneFadeHold > 0) {
    } else if (v.fadeOn) {
        const float value = (float(v.fadeFrom) + float(v.fadeTo - v.fadeFrom) * v.fadeTime / std::max(v.fadeDuration, 1.0f)) / 255.0f;
        setSceneFade(v.fadeBlack ? value : 0.0f, v.fadeBlack ? 0.0f : value);
    } else
        setSceneFade(0, 0);
    if (v.blackAfterMovie > 0)
        setSceneFade(1.0f, 0.0f);
    if (v.shakeLeft > 0 && v.shakeAmplitude > 0) {
        v.shakeLeft -= milliseconds;
        const int a = v.shakeAmplitude;
        setSceneShake(float(std::clamp(std::rand() % a - a / 2, -100, 100)), float(std::clamp(std::rand() % a - a / 2, -40, 40)));
        // Ours: the pad shakes gently with it as long as it lasts (renewed
        // each frame, so it stops a moment after the screen does), a little
        // more for a stronger shake
        rumblePad(std::clamp(float(a) / 100.0f, 0.15f, 0.35f), 120);
    } else
        setSceneShake(0, 0);
    const float by = 3.0f * milliseconds * 60.0f / 1000.0f;
    v.bands = std::clamp(v.bands + (v.bandsOn ? by : -by), 0.0f, 40.0f);
    setCinemaBands(v.bands);
    if (v.heroObject >= 0)
        v.heroObjectClock += milliseconds;
}

// One frame of the chosen character: led by the keys, or the animation looked
// at standing still. Shows it (or nothing)
void updateCharacter(Viewer& v, uint32_t buttons, float frameMilliseconds)
{
    if (v.character >= v.characters.size() || !v.placed || !v.sceneShown) {
        stepLevel(v, frameMilliseconds);
        updateActors(v, frameMilliseconds);
        std::vector<PosedPiece> pieces;
        if (v.sceneShown) {
            refreshViewerTextures(v);
            poseLevelObjects(v, pieces);
            poseLevelActors(v, pieces);
            poseMovers(v, pieces);
            poseProjectiles(v, pieces);
        }
        placePieces(pieces, v.scene, levelLit(v) ? 1 : 0);
        return;
    }
    const Character& character = v.characters[v.character];
    size_t animation = v.animation;
    float time = 0;
    if (!v.still) {
        const std::vector<std::array<int16_t, 10>>* actions = rightHandActions(character);
        const CharacterState state = v.mover.state;
        const int before = v.mover.animation;
        const WeaponCharacteristics* weapon = heldWeapon(character);
        v.mover.armed = weapon != nullptr;
        const int weaponClass = heldWeaponClass(character);
        v.mover.steadyFire = weapon && (weaponClass == kPlasmaWeapon || weaponClass == kLightningWeapon
                                        || weaponClass == kPulsarWeapon);
        // The clip and the box of the weapon held: a shot with an empty clip
        // reloads if there are bullets in the box
        v.mover.clipEmpty = v.mover.canReload = false;
        if (weapon) {
            const int bullets = clipOf(v, *weapon);
            v.mover.clipEmpty = bullets < std::max(weapon->bulletsPerShot, 1);
            v.mover.canReload = itemCount(v.scripts.state().inventory, weapon->ammunitionItem) > 0;
        }
        const CollisionMap* collision = v.logic.hasCollision ? &v.logic.collision : nullptr;
        const int asked = v.ledAnimation >= 0 ? animationWithIdentifier(character.model, v.ledAnimation) : -1;
        if (v.ledAnimation >= 0 && asked < 0)
            v.ledAnimation = -1;
        if (v.sceneFadeHold > 0) {
            // Black after a scene's fade: the hero as the fade left it
        } else if (asked >= 0) {
            // An animation the scene asked for, to its end (FUN_00438759): over
            // once it plays itself (not the one before it waiting for a window
            // of its transition, nor the blend into it) and reaches its end;
            // a looping one plays on until another is asked for
            // Its moves and turns always place the hero (placeHero, FUN_00434d31);
            // the flags only say whether the walls stop it (moveWithCollisions
            // or not) and the floor holds it (FUN_00434ea4, or not: it goes up
            // and down as the animation moves it)
            const AnimationClock clock = moveBody(v.mover, character.model, asked, frameMilliseconds, 0,
                                                  v.ledWalls ? collision : nullptr, v.ledFloor);
            if (!v.mover.blending && v.mover.animation == asked && clock == AnimationClock::Ended)
                v.ledAnimation = -1;
        } else if (v.heroHeld) {
            // Left as it is (its state 2): its animation plays on, but nothing
            // places it (FUN_0043420e does not call placeHero)
            const float was[4] = { v.mover.x, v.mover.y, v.mover.z, v.mover.heading };
            moveBody(v.mover, character.model, v.mover.animation, frameMilliseconds, 0, nullptr);
            v.mover.x = was[0];
            v.mover.y = was[1];
            v.mover.z = was[2];
            v.mover.heading = was[3];
        } else if (v.onPath)
            stepPath(v, character.model, frameMilliseconds);
        else if (actions) {
            v.mover.others.clear();
            if (v.logicLoaded)
                for (const LevelActor& a : v.logic.actors)
                    if (a.presence == ActorPresence::Here && a.life != 0)
                        v.mover.others.push_back({ a.body.x, a.body.y, a.body.z });
            moveCharacter(v.mover, character.model, *actions,
                          actionVariation(character, v.flashlightOn) + floorVariation(v.mover),
                          v.heroLed ? v.ledButtons : buttons, frameMilliseconds, collision);
            if (v.mover.holdBites > 0 || v.mover.holdBroken)
                heldEffects(v);
        }
        stepLedHero(v, frameMilliseconds);
        lockOn(v, weapon);
        if (weapon && v.mover.reloaded)
            reloadInventoryItem(v, weapon->item);
        if (weapon && v.mover.fired) {
            // The clip, in bullets: a shot takes its bullets (FUN_004490fa);
            // with too few, the empty click (+0xF) and no shot (FUN_0046a0e2)
            int& bullets = clipOf(v, *weapon);
            const int used = std::max(weapon->bulletsPerShot, 1);
            if (bullets < used)
                playWeaponSound(v, 3);
            else {
                // The pad shakes and the level's script for shots starts with
                // the weapon (FUN_004346c0)
                rumblePad(float(0x80) / 255.0f, 10 * 1000 / 60);
                if (v.scripts.shotScript() >= 0)
                    v.scripts.startEvent(v.scripts.shotScript(), { weapon->number, 0, 0 });
                // The shot: +0xC (FUN_0046a0e2). The weapons that fire on and
                // on only check they have bullets here (FUN_0046b180): their
                // bullets and harm go by their clock
                if (!v.mover.steadyFire) {
                    bullets -= used;
                    playWeaponSound(v, 0);
                    const HeldPart& part = character.rightHands[character.rightHand];
                    if (weaponClass == kProjectileWeapon && part.hasProjectile)
                        throwProjectile(v, part, *weapon, 1.0f);
                    else
                        shoot(v, *weapon);
                    weaponFired(v, character);
                }
            }
        }
        steadyFire(v, character, weapon, weaponClass, v.heroLed ? v.ledButtons : buttons, int(frameMilliseconds));
        heroSounds(v);
        if (v.mover.state != state || v.mover.animation != before)
            showTitle(v);
        stepLevel(v, frameMilliseconds);  // before placing it: the camera may change
        animation = v.mover.animation >= 0 ? size_t(v.mover.animation) : character.model.animations.size();
        time = v.mover.time;
    } else {
        stepLevel(v, frameMilliseconds);
        if (animation < character.model.animations.size() && character.model.animations[animation].length > 0)
            // The animation, over and over (the viewer loops them all)
            time = float((milliseconds() - v.animationStart) % character.model.animations[animation].length);
    }
    updateActors(v, frameMilliseconds);
    loseAfterDeath(v, buttons);
    refreshViewerTextures(v);
    // The pose: the one the brain gives (it blends animations), or the
    // animation looked at standing still
    std::vector<BoneMatrix> bones;
    if (!v.still && !v.mover.pose.place.empty())
        buildSkeleton(character.model, v.mover.pose, bones);
    else
        poseSkeleton(character.model, animation, time, bones);
    // The character turns about z by its heading and stands with its feet at
    // its place
    std::vector<PosedPiece> pieces = poseCharacter(character, bones, v.muzzleFlash > 0, v.settings.fineFlashlight);
    if (!pieces.empty())
        moveMouth(v, character.model, bones, pieces[0], 0);
    if (!heroOwnModelShown(v))
        pieces.clear();
    for (PosedPiece& piece : pieces) {
        turnAboutZ(v.mover.heading, piece.turn);
        piece.place[0] = v.mover.x;
        piece.place[1] = v.mover.y;
        piece.place[2] = v.mover.z;
        piece.shadow = true;
        piece.shadowFloor = v.mover.z;
        piece.firstTexture = firstTextureOf(v, jawOwner(v, piece.model));
    }
    findMuzzle(v, character, bones);
    aimFlashlight(v, character, bones);
    heroSplashes(v, character, bones, frameMilliseconds);
    heroBlood(v, bones, frameMilliseconds);
    // The hero's light: 20 cm over its bone 3 (FUN_0043a655 with the
    // hero's +0x24, 0x42BFA9: the place of bone 3), while the flashlight is on
    // (the state's +0x0A, 0x435751)
    v.heroLightOn = v.beamOn && bones.size() > 3;
    if (v.heroLightOn) {
        float turn[9];
        turnAboutZ(v.mover.heading, turn);
        const float* b = bones[3].m[3];
        const float local[3] = { b[0], b[1], b[2] + 20.0f };
        const float feet[3] = { v.mover.x, v.mover.y, v.mover.z };
        for (int k = 0; k < 3; k++)
            v.heroLight[k] = turn[3 * k] * local[0] + turn[3 * k + 1] * local[1] + turn[3 * k + 2] * local[2] + feet[k];
    }
    poseLevelObjects(v, pieces);
    poseLevelActors(v, pieces);
    poseMovers(v, pieces);
    poseProjectiles(v, pieces);
    poseBolts(v, pieces);
    poseHeroObject(v, pieces);
    posePickup(v, pieces);
    placePieces(pieces, v.scene, levelLit(v) ? 1 : 0, levelLights(v), v.settings.fineFlashlight ? kLightWrap : 0.0f);
}

// The hero in the water (FUN_0043a655 with FUN_00419136, FUN_004191f3): up
// to three of its bones whose height is near the water's (less than half the
// widest side of the bone's piece of the shadow mesh; FUN_0041921f counts the
// shadow mesh's bones) each show a splash there, ahead by its move x 230 /
// the frame's milliseconds (66 at most), letting particles out every so
// often by chance (up to 700 x their number ms, 150 running); with none, if
// its hips (bone 1) are under the water, the ring on the water at them
void heroSplashes(Viewer& v, const Character& c, const std::vector<BoneMatrix>& bones, int frameMilliseconds)
{
    const float here[3] = { v.mover.x, v.mover.y, v.mover.z };
    float ahead[3] = {};
    const int ms = std::min(frameMilliseconds, 66);
    if (ms > 0)
        for (int i = 0; i < 3; i++)
            ahead[i] = (here[i] - v.lastHeroPlace[i]) * 230.0f / float(ms);
    std::copy(here, here + 3, v.lastHeroPlace);
    for (ParticleEmitter& e : v.heroSplashes)
        e.step(frameMilliseconds);
    v.heroRing.step(frameMilliseconds);
    if (!v.heroSplashes[0].system() || !heroOwnModelShown(v))
        return;
    float at[3][3];
    const int shown = bonesAtWater(c.model.shadow, bones, v.mover.heading, here, v.waterHeight, at, 3);
    for (int k = 0; k < shown; k++) {
        ParticleEmitter& e = v.heroSplashes[k];
        e.place[0] = at[k][0] + ahead[0];
        e.place[1] = at[k][1] + ahead[1];
        e.place[2] = v.waterHeight;
        e.keepEmitting();
    }
    const bool running = v.mover.state == CharacterState::Run;
    const int often = running ? 150 : 700;
    for (int k = 0; k < shown; k++)
        v.heroSplashes[k].setInterval(std::rand() % (often * shown));
    if (shown == 0 && bones.size() > 1 && v.heroRing.system()) {
        float turn[9];
        turnAboutZ(v.mover.heading, turn);
        const float* p = bones[1].m[3];
        float hips[3];
        for (int k = 0; k < 3; k++)
            hips[k] = turn[3 * k] * p[0] + turn[3 * k + 1] * p[1] + turn[3 * k + 2] * p[2] + here[k];
        if (hips[2] < v.waterHeight) {
            v.heroRing.place[0] = hips[0];
            v.heroRing.place[1] = hips[1];
            v.heroRing.place[2] = v.waterHeight;
            v.heroRing.keepEmitting();
        }
    }
}

// The hero's blood (FUN_0043acda): a blow that reached it lets the level's
// blood out at its bone 3 (the hero's method +0x40, 0x42BFA9)
void heroBlood(Viewer& v, const std::vector<BoneMatrix>& bones, int frameMilliseconds)
{
    v.heroBlood.step(frameMilliseconds);
    if (!v.heroBleeds)
        return;
    v.heroBleeds = false;
    if (!v.heroBlood.system() || bones.size() <= 3)
        return;
    float turn[9];
    turnAboutZ(v.mover.heading, turn);
    const float* b = bones[3].m[3];
    const float feet[3] = { v.mover.x, v.mover.y, v.mover.z };
    for (int k = 0; k < 3; k++)
        v.heroBlood.place[k] = turn[3 * k] * b[0] + turn[3 * k + 1] * b[1] + turn[3 * k + 2] * b[2] + feet[k];
    v.heroBlood.keepEmitting();
}

// Where the held weapon's muzzle is in the world (for its smoke): the middle
// of its flash's model at the wrist, or, without one, its point farthest
// from the wrist (ours: the game lets the smoke out of the weapon's object)
void findMuzzle(Viewer& v, const Character& c, const std::vector<BoneMatrix>& bones)
{
    const int wrist = wristBone(c.model, false);
    if (c.rightHand >= c.rightHands.size() || wrist < 0 || size_t(wrist) >= bones.size())
        return;
    const HeldPart& part = c.rightHands[c.rightHand];
    std::vector<ModelVertex> points;
    float muzzle[3];
    if (muzzleOfPart(part, muzzle)) {
        // The weapon's bone 2 (FUN_00469af0, FUN_00417d64)
        ModelVertex at{};
        at.x = muzzle[0], at.y = muzzle[1], at.z = muzzle[2];
        SkeletonModel one;
        one.vertices.push_back(at);
        attachVertices(one, bones[size_t(wrist)], points);
    } else
        attachVertices(part.hasFlash ? part.flash : part.model, bones[size_t(wrist)], points);
    if (points.empty())
        return;
    float local[3] = {};
    if (points.size() == 1) {
        local[0] = points[0].x;
        local[1] = points[0].y;
        local[2] = points[0].z;
    } else if (part.hasFlash) {
        for (const ModelVertex& p : points) {
            local[0] += p.x / float(points.size());
            local[1] += p.y / float(points.size());
            local[2] += p.z / float(points.size());
        }
    } else {
        const float* w = bones[size_t(wrist)].m[3];
        float far = -1;
        for (const ModelVertex& p : points) {
            const float d = std::hypot(p.x - w[0], p.y - w[1], p.z - w[2]);
            if (d > far) {
                far = d;
                local[0] = p.x;
                local[1] = p.y;
                local[2] = p.z;
            }
        }
    }
    float turn[9];
    turnAboutZ(v.mover.heading, turn);
    // The axes its systems are let out with (FUN_00469af0): those of the
    // weapon's bone 2 (FUN_00417d64), its barrel along x; the weapon's bones
    // are not turned, so the wrist's. Aline's weapons are made along -z:
    // turned 90 degrees about y for her (the game asks whether the hero is
    // Carnby, FUN_00434197)
    const BoneMatrix& w = bones[size_t(wrist)];
    float axes[3][3];
    for (int k = 0; k < 3; k++) {
        const bool carnby = std::strcmp(c.file, "Carnby01") == 0;
        axes[0][k] = carnby ? w.m[0][k] : -w.m[2][k];
        axes[1][k] = w.m[1][k];
        axes[2][k] = carnby ? w.m[2][k] : w.m[0][k];
    }
    for (int row = 0; row < 3; row++)
        for (int axis = 0; axis < 3; axis++)
            v.muzzleFrame[3 * row + axis] = turn[3 * row] * axes[axis][0] + turn[3 * row + 1] * axes[axis][1]
                                            + turn[3 * row + 2] * axes[axis][2];
    v.muzzle[0] = turn[0] * local[0] + turn[1] * local[1] + turn[2] * local[2] + v.mover.x;
    v.muzzle[1] = turn[3] * local[0] + turn[4] * local[1] + turn[5] * local[2] + v.mover.y;
    v.muzzle[2] = turn[6] * local[0] + turn[7] * local[1] + turn[8] * local[2] + v.mover.z;
}

// The emitters of the weapon's systems (its pairs of kind 1), made once
// for the weapon held
void useWeaponEmitters(Viewer& v, const HeldPart& part)
{
    if (v.weaponEmittersOf != &part) {
        v.weaponEmitters.clear();
        v.boltEmitters.clear();
        const bool lightning = part.weaponClass == kLightningWeapon;
        const auto at = v.weaponSystemsAt.find(&part);
        if (at != v.weaponSystemsAt.end()) {
            for (size_t k = 0; k < part.systems.size() && at->second + k < v.particleSystems.size(); k++)
                if (!lightning || k < part.muzzleSystems)
                    v.weaponEmitters.emplace_back(&v.particleSystems[at->second + k]);
            if (lightning)
                for (int bolt = 0; bolt < 3; bolt++)
                    for (size_t k = part.muzzleSystems; k < part.systems.size() && at->second + k < v.particleSystems.size(); k++)
                        v.boltEmitters.emplace_back(&v.particleSystems[at->second + k]);
        }
        v.weaponEmittersOf = &part;
    }
}

// Its light at the muzzle starts again (FUN_0041775d on its first pair of
// kind 3 of 0 to 3)
void startMuzzleLight(Viewer& v, const HeldPart& part)
{
    if (part.muzzleLights.empty())
        return;
    const int a = part.muzzleLights[0];
    if (a >= 0 && size_t(a) < part.lightAnimations.size()) {
        v.muzzleLight.player.finish(v.muzzleLight.look);
        v.muzzleLight.player.start(&part.lightAnimations[size_t(a)], v.muzzleLight.look);
        v.muzzleLight.look.shown = true;
    }
}

// A shot (FUN_0046a0e2): the weapon's flash shown a moment (its model,
// FUN_00416ea6) and its smoke let out (its systems, FUN_0041775d)
void weaponFired(Viewer& v, const Character& c)
{
    if (c.rightHand >= c.rightHands.size())
        return;
    const HeldPart& part = c.rightHands[c.rightHand];
    useWeaponEmitters(v, part);
    for (ParticleEmitter& e : v.weaponEmitters) {
        std::memcpy(e.place, v.muzzle, sizeof(v.muzzle));
        std::memcpy(e.frame, v.muzzleFrame, sizeof(v.muzzleFrame));
        e.keepEmitting();
    }
    startMuzzleLight(v, part);
    v.muzzleFlash = 70;  // about two frames of the game
}

// Loads the parts a character can hold: the first model of each file
void loadHeldParts(const std::string& data, const std::vector<std::string>& files, std::vector<HeldPart>& out)
{
    for (const std::string& file : files) {
        std::vector<SkeletonModel> models;
        if (loadBankModels(data, file, models) && !models.empty()) {
            HeldPart part{ file, std::move(models[0]), {} };
            int flash = -1;
            std::vector<int> systems;
            part.muzzleSystems = 0;
            std::vector<int> slots;
            if (loadWeaponEffects(data, file, flash, systems, &part.muzzleSystems, &part.muzzleLights, &part.boltLights,
                                  &slots)) {
                loadPropertyAnimationsOf(data, file, part.lightAnimations);
                if (flash > 0 && size_t(flash) < models.size()) {
                    part.flash = std::move(models[size_t(flash)]);
                    part.hasFlash = true;
                }
                std::vector<ParticleSystem> all;
                loadParticleSystemsOf(data, file, all);
                for (size_t k = 0; k < systems.size(); k++)
                    if (systems[k] >= 0 && size_t(systems[k]) < all.size()) {
                        part.systems.push_back(all[size_t(systems[k])]);
                        part.systemSlots.push_back(slots[k]);
                    }
            }
            loadWeaponActions(data, file, part.actions);
            loadWeaponSounds(data, file, part.soundSlots);
            part.weaponClass = loadWeaponClass(data, file);
            WeaponProjectile thrown;
            if (loadWeaponProjectile(data, file, thrown) && size_t(thrown.model) < models.size()) {
                part.hasProjectile = true;
                part.projectile = std::move(models[size_t(thrown.model)]);
                std::vector<ParticleSystem> all;
                loadParticleSystemsOf(data, file, all);
                for (int k : thrown.trail)
                    if (k >= 0 && size_t(k) < all.size())
                        part.trailSystems.push_back(all[size_t(k)]);
                for (int k : thrown.blast)
                    if (k >= 0 && size_t(k) < all.size())
                        part.blastSystems.push_back(all[size_t(k)]);
                part.projectileInfo = std::move(thrown);
            }
            loadHandLight(data, file, part.light);
            out.push_back(std::move(part));
        }
    }
}

// The animation of an action with the right hand held (variation 0), or -1
int actionAnimation(const Character& c, size_t action)
{
    const std::vector<std::array<int16_t, 10>>* actions = rightHandActions(c);
    if (!actions || action >= actions->size())
        return -1;
    return animationWithIdentifier(c.model, (*actions)[action][0]);
}

// Loads a character from the data of level 1 (levels\1\<file>): the model
// of the file with the most vertices (the character; the others are monsters
// and objects of the level)
void loadCharacter(Viewer& v, const char* name, const char* file, const char* folder)
{
    std::vector<SkeletonModel> models;
    if (!loadSkeletonModels(v.data, 1, file, models) || models.empty())
        return;
    size_t biggest = 0;
    for (size_t k = 1; k < models.size(); k++)
        if (models[k].vertices.size() > models[biggest].vertices.size())
            biggest = k;
    Character c{ name, file, std::move(models[biggest]), {}, {}, 0, 0 };
    // Left hands: lefthand\<folder>\hand0..4 (1, 3 and 4 hold the flashlight);
    // right: the empty hand (righthd, hanging, with the actions of an empty
    // hand), another one (righthand, open flat: for some gesture, not
    // studied) and the ten weapons of weapon\<folder>
    std::vector<std::string> left, right{ std::string("weapon/") + folder + "/righthd",
                                         std::string("weapon/") + folder + "/righthand" };
    for (int k = 0; k < 5; k++)
        left.push_back(std::string("lefthand/") + folder + "/hand" + std::to_string(k));
    for (int k = 0; k < 10; k++)
        right.push_back(std::string("weapon/") + folder + "/weapon" + std::to_string(k));
    loadHeldParts(v.data, left, c.leftHands);
    loadHeldParts(v.data, right, c.rightHands);
    c.leftHand = c.leftHands.size() > 1 ? 1 : 0;  // with the flashlight
    loadWeaponTable(v.data, std::string(1, folder[0]) + "weap.csv", c.weapons);  // cweap.csv, aweap.csv
    v.characters.push_back(std::move(c));
}

void changeLevel(Viewer& v, int step)
{
    v.levelIndex = (v.levelIndex + v.levels.size() + step) % v.levels.size();
    v.cameras = cameraNumbers(v.data, currentLevel(v));
    v.cameraIndex = 0;
}

// The texts of an item (read the first time)
const ItemInfo& itemInfo(Viewer& v, int item)
{
    auto found = v.items.find(item);
    if (found == v.items.end()) {
        ItemInfo info;
        if (!loadItemInfo(v.data, item, info))
            info.name = "Item " + std::to_string(item);
        found = v.items.emplace(item, info).first;
    }
    return found->second;
}

// What the scripts gave the hero with the game telling it (function 23):
// "You take..." until the use key closes it
void showItemModel(Viewer& v, Viewer::ShownItem& shown, int item);
void showViewerTextures(Viewer& v);

void showPickups(Viewer& v)
{
    for (const InventoryItem& taken : v.scripts.takePickups()) {
        v.notice = takenText(itemInfo(v, taken.item), taken.count);
        // Its model comes (FUN_00456dad: \ITEM\IT3D_N)
        showItemModel(v, v.pickupShown, taken.item);
        v.pickupOn = v.pickupShown.loaded;
        v.pickupClock = 0;
        showViewerTextures(v);
    }
    // Gone with its text
    if (v.pickupOn && v.notice.empty()) {
        v.pickupOn = false;
        showViewerTextures(v);
    }
}

// The item taken in front of the camera (FUN_0045767e, FUN_004572cc): it
// comes near from farther away, then turns about the screen's up 2 degrees a
// frame of 30 a second; lit by its own light
void posePickup(const Viewer& v, std::vector<PosedPiece>& out)
{
    if (!v.pickupOn || !v.pickupShown.loaded || !v.sceneShown)
        return;
    const SkeletonModel& model = v.pickupShown.model;
    // Its size: the farthest of its points from its middle
    float low[3] = { 1e9f, 1e9f, 1e9f }, high[3] = { -1e9f, -1e9f, -1e9f };
    for (const ModelVertex& p : model.vertices) {
        const float q[3] = { p.x, p.y, p.z };
        for (int i = 0; i < 3; i++) {
            low[i] = std::min(low[i], q[i]);
            high[i] = std::max(high[i], q[i]);
        }
    }
    const float middle[3] = { (low[0] + high[0]) / 2, (low[1] + high[1]) / 2, (low[2] + high[2]) / 2 };
    float radius = 1;
    for (const ModelVertex& p : model.vertices) {
        const float d[3] = { p.x - middle[0], p.y - middle[1], p.z - middle[2] };
        radius = std::max(radius, std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
    }
    // Near: its size a fifth of the picture's width; it comes from three
    // times as far in half a second
    const float closest = v.scene.focal * radius / 128.0f;
    const float coming = std::clamp(v.pickupClock / 500.0f, 0.0f, 1.0f);
    const float depth = closest * (3.0f - 2.0f * coming * (2.0f - coming));
    const float spin = v.pickupClock / 1000.0f * 60.0f * 3.14159265f / 180.0f;
    // In camera space (x right, y depth, z up): flat items stood up to the
    // eye, then turned about up
    const float cs = std::cos(spin), sn = std::sin(spin);
    const float stand[9] = { 1, 0, 0, 0, 0, -1, 0, 1, 0 };
    const float turnUp[9] = { cs, -sn, 0, sn, cs, 0, 0, 0, 1 };
    float inCamera[9] = {};
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            for (int k = 0; k < 3; k++)
                inCamera[3 * r + c] += turnUp[3 * r + k] * stand[3 * k + c];
    PosedPiece piece{ &model, {} };
    piece.vertices = model.vertices;
    for (ModelVertex& p : piece.vertices) {
        p.x -= middle[0];
        p.y -= middle[1];
        p.z -= middle[2];
    }
    // To the world: the camera's turn after it
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) {
            float sum = 0;
            for (int k = 0; k < 3; k++)
                sum += v.scene.toWorld[r][k] * inCamera[3 * k + c];
            piece.turn[3 * r + c] = sum;
        }
    const float at[3] = { 0, depth, 0 };
    cameraToWorld(v.scene, at, piece.place);
    piece.firstTexture = firstTextureOf(v, &model);
    piece.ownLight = float(0x80) / 255.0f;
    out.push_back(std::move(piece));
}

// The inventory screen (FUN_004438e5 and the ones after it)
void showMenuScreen(Viewer& v, MenuScreen screen);
void playMenuSound(Viewer& v, const char* bank, int slot);

// A sound of the inventory: the bank of its own file, INT\invent2 (Carnby)
// or invent1 (Aline) (FUN_00471870 of its page): 0 choosing, 1 done, 2
// cannot, 3 moving, 4 back, 5 closing, 6 the heart (5205_a; menu\ingame2's
// bank has only the first five)
void inventorySound(Viewer& v, int slot)
{
    playMenuSound(v, v.inventory.hero == 1 ? "int\\invent1." : "int\\invent2.", slot);
}

// The items of a part of the inventory, by item number (FUN_004449e7,
// FUN_00444647): weapons and their ammunition with the bullets in the
// weapon or the box ("N/A" for a weapon not known; the flashlight's battery,
// 0x5A, in %), objects and documents with how many from 2
std::vector<InventoryEntry> inventoryEntries(const Viewer& v, int part)
{
    std::vector<InventoryEntry> out;
    const InventoryScreen& s = v.inventory;
    const Inventory& inventory = v.scripts.state().inventory;
    const Character* hero = v.character < v.characters.size() ? &v.characters[v.character] : nullptr;
    for (int item = 0; item < int(s.tables.kinds.size()); item++) {
        const ItemKind kind = itemKind(s.tables, item);
        const bool wanted = part == kPartWeapons ? kind == ItemKind::Weapon || kind == ItemKind::Ammunition
                            : part == kPartObjects ? kind == ItemKind::Object
                            : part == kPartDocuments ? kind == ItemKind::Document
                                                     : false;
        if (!wanted || !hasItem(inventory, item))
            continue;
        InventoryEntry e;
        e.item = item;
        e.count = itemCount(inventory, item);
        if (part == kPartWeapons) {
            e.label = std::to_string(e.count) + (item == 0x5A ? "%" : "");
            if (kind == ItemKind::Weapon) {
                e.label = "N/A";
                if (hero)
                    for (const WeaponCharacteristics& w : hero->weapons)
                        if (w.item == item) {
                            e.label = std::to_string(clipOf(v, w));
                        }
            }
        } else if (e.count >= 2)
            e.label = std::to_string(e.count);
        out.push_back(e);
    }
    return out;
}

// Reads an item's model (item\IT3D_N) to be shown, if not already
void showItemModel(Viewer& v, Viewer::ShownItem& shown, int item)
{
    if (shown.item == item)
        return;
    shown = Viewer::ShownItem();
    shown.item = item;
    // The new model takes the old one's place in memory: the textures the
    // renderer was given for that place are not its own
    if (v.inventoryTextures == &shown.model)
        v.inventoryTextures = nullptr;
    if (&shown == &v.pickupShown)
        v.texturedModels.clear();
    std::vector<SkeletonModel> models;
    if (item >= 0 && loadBankModels(v.data, "item/IT3D_" + std::to_string(item), models) && !models.empty()) {
        shown.model = std::move(models[0]);
        shown.loaded = true;
    }
}

// The item of the weapon in the hero's right hand (-1: none)
int heldWeaponItem(const Viewer& v)
{
    if (v.character >= v.characters.size())
        return -1;
    const WeaponCharacteristics* w = heldWeapon(v.characters[v.character]);
    return w ? w->item : -1;
}

// The models of the inventory and their textures: the weapon held under the
// portrait, turning (FUN_00456bef), or the item looked at in the middle of
// the panel, as the arrows turn it and Ctrl and Shift bring it nearer
void showInventoryModels(Viewer& v, float milliseconds)
{
    // The save page shows no model (FUN_0044632b leaves before it)
    if (v.inventory.step == InventoryStep::Save) {
        setModel({}, {});
        return;
    }
    const bool examining = v.inventory.step == InventoryStep::Examine;
    Viewer::ShownItem& shown = examining ? v.examinedShown : v.heldWeaponShown;
    if (!examining)
        showItemModel(v, v.heldWeaponShown, heldWeaponItem(v));
    if (!shown.loaded) {
        setModel({}, {});
        return;
    }
    const SkeletonModel& model = shown.model;
    if (v.inventoryTextures != &model) {
        std::vector<const ModelTexture*> textures;
        for (const ModelTexture& texture : model.textures)
            textures.push_back(&texture);
        setModelTextures(modelImages(textures, v.settings.hdTextures));
        v.inventoryTextures = &model;
    }
    // Its size: the farthest of its points from its middle
    float low[3] = { 1e9f, 1e9f, 1e9f }, high[3] = { -1e9f, -1e9f, -1e9f };
    for (const ModelVertex& p : model.vertices) {
        const float q[3] = { p.x, p.y, p.z };
        for (int k = 0; k < 3; k++) {
            low[k] = std::min(low[k], q[k]);
            high[k] = std::max(high[k], q[k]);
        }
    }
    const float middle[3] = { (low[0] + high[0]) / 2, (low[1] + high[1]) / 2, (low[2] + high[2]) / 2 };
    float radius = 1;
    for (const ModelVertex& p : model.vertices)
        radius = std::max(radius, std::hypot(p.x - middle[0], p.y - middle[1], p.z - middle[2]));
    // How big it looks (pixels of radius) and where
    v.heldWeaponTurn += milliseconds * 0.0015f;
    const float yaw = examining ? v.examineYaw : v.heldWeaponTurn, pitch = examining ? v.examinePitch : 0.35f;
    const float size = examining ? 150.0f * v.examineZoom : 44.0f;
    const float centreX = examining ? kExaminedX : kHeldWeaponX, centreY = examining ? kExaminedY : kHeldWeaponY;
    constexpr float kFocal = 600.0f, kDepth = 1000.0f;
    setCameraFocal(kFocal);
    const float scale = size * kDepth / (kFocal * radius);
    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    std::vector<ModelPoint> points;
    for (const ModelVertex& p : model.vertices) {
        // Turned about z (up), then tipped towards the eye about x; the
        // camera looks along +y
        const float x0 = (p.x - middle[0]) * scale, y0 = (p.y - middle[1]) * scale, z0 = (p.z - middle[2]) * scale;
        const float x1 = x0 * cy - y0 * sy, y1 = x0 * sy + y0 * cy;
        const float y2 = y1 * cp - z0 * sp, z2 = y1 * sp + z0 * cp;
        const float nx1 = p.nx * cy - p.ny * sy, ny1 = p.nx * sy + p.ny * cy;
        const float ny2 = ny1 * cp - p.nz * sp, nz2 = ny1 * sp + p.nz * cp;
        const float depth = kDepth + y2;
        const float place[3] = { x1 + (centreX - 320.0f) * depth / kFocal, depth, z2 - (centreY - 240.0f) * depth / kFocal };
        // Lit as the game lights its items (FUN_00457002): a grey light of
        // 0x80 from the eye on the sides facing it
        const float length = std::max(std::sqrt(place[0] * place[0] + place[1] * place[1] + place[2] * place[2]), 1e-3f);
        const float facing = std::max(-(nx1 * place[0] + ny2 * place[1] + nz2 * place[2]) / length, 0.0f);
        const float lit = float(0x80) / 255.0f * facing;
        points.push_back({ place[0], place[1], place[2], nx1, ny2, nz2, p.u, p.v, lit, lit, lit });
    }
    std::vector<ModelPart> parts;
    for (const ModelMaterial& material : model.materials) {
        parts.push_back({ material.texture, material.triangles });
        parts.back().bothSides = (material.flags & 0x01) != 0;
    }
    // And its ambient of 0x20
    const float ambient[3] = { float(0x20) / 255.0f, float(0x20) / 255.0f, float(0x20) / 255.0f };
    setModelLight(ambient);
    setModel(points, parts);
}

// Shows a step of the inventory with its rows (the actions of the chosen
// item, its items)
void showInventoryStep(Viewer& v, InventoryStep step)
{
    InventoryScreen& s = v.inventory;
    s.step = step;
    if (step == InventoryStep::Menu || s.entries.empty())
        s.entries = inventoryEntries(v, s.part);
    s.entry = std::clamp(s.entry, 0, std::max(int(s.entries.size()) - 1, 0));
    const int item = size_t(s.entry) < s.entries.size() ? s.entries[size_t(s.entry)].item : -1;
    s.actions = inventoryActions(s, s.part, item);
    if (step != InventoryStep::Actions)
        s.action = 0;
}

// Opens the inventory (its key): the file of the hero's (loaded once), the
// menu on Weapons (the manual: "you will always find the selection on the
// WEAPONS category"), the backdrop as the picture, the models over it
void openInventory(Viewer& v)
{
    stopPadRumble();  // FUN_0043540e, as readHeroControls opens it
    const int hero = v.character < v.characters.size() && v.characters[v.character].file[0] == 'A' ? 1 : 0;
    if (v.inventory.hero != hero && !loadInventoryScreen(v.data, hero, v.menu.inGame, v.inventory))
        return;
    InventoryScreen& s = v.inventory;
    s.part = kPartWeapons;
    s.entry = 0;
    s.combining = false;
    s.message.clear();
    s.life = v.scripts.state().life;
    // The beat starts with it, with the heart (heard in the game as it opens)
    s.beat = 0;
    s.clock = 0;
    showInventoryStep(v, InventoryStep::Menu);
    showMenuScreen(v, MenuScreen::Inventory);
    inventorySound(v, 6);
    setPictures(640, 480, s.backdrop.data(), s.backdrop.data());
    v.pictureIsCamera = false, v.pictureShown = true;
    setLight(1.0f);
    setFlashlight(false, std::array<float, 3>{}.data(), std::array<float, 3>{}.data(), kFlashlightReach);
    setForegroundMesh({}, {}, 0, 0, 0, nullptr);
    setShadows({}, 0);
    setShadowVolumes({});
    setGlows({});
    setGlowQuads({});
    setCinemaBands(0);
    v.heldWeaponShown = Viewer::ShownItem();
    v.examinedShown = Viewer::ShownItem();
    v.inventoryTextures = nullptr;
}

// Closes it: the game's picture, mesh and models back. The left hand is the
// flashlight the hero has (FUN_004433ec): with the blue lens (0x55) hand3,
// with the metal cover (0x7F) hand4, unless the plain flashlight (0x4F) is
// there too; else hand1
void closeInventory(Viewer& v)
{
    inventorySound(v, 5);
    if (v.character < v.characters.size()) {
        const auto& inventory = v.scripts.state().inventory;
        const bool plain = hasItem(inventory, 0x4F);
        const int hand = hasItem(inventory, 0x55) && !plain ? 3 : hasItem(inventory, 0x7F) && !plain ? 4 : 1;
        Character& c = v.characters[v.character];
        c.leftHand = leftHandNumber(c, hand);
    }
    setModel({}, {});
    showMenuScreen(v, MenuScreen::Playing);
    showCamera(v);
    showViewerTextures(v);
}

// Uses an item of the inventory (FUN_004470b1, FUN_00449e10): the first aid
// kits (0x72, 0x1A, 0x97) give 50 of life if it is not full (one fewer;
// 0x72 goes when none is left); else the script of the zone the hero is in
// that takes it (its items, or any with flag 0x04; facing its way with flag
// 0x02) runs, with the item for function 60. False if it cannot be used here
bool useInventoryItem(Viewer& v, int item)
{
    GameState& state = v.scripts.state();
    if (item == 0x72 || item == 0x1A || item == 0x97) {
        if (state.life >= 100)
            return false;
        state.life = std::min(state.life + 50, 100);
        const int count = itemCount(state.inventory, item);
        setItemCount(state.inventory, item, count - 1);
        if (count - 1 <= 0 && item == 0x72)
            dropItem(state.inventory, item);
        return true;
    }
    for (auto z = v.zonesIn.rbegin(); z != v.zonesIn.rend(); ++z) {
        if (size_t(*z) >= v.logic.zoneTriggers.size())
            continue;
        const ZoneTrigger& zone = v.logic.zoneTriggers[size_t(*z)];
        if (zone.useScript == 0)
            continue;
        bool takes = (zone.flags & 0x04) != 0;
        for (int k : zone.items)
            takes = takes || (k >= 0 && k == item);
        if (!takes)
            return false;
        if (zone.flags & 0x02) {
            constexpr float kDegrees = 180.0f / 3.14159265f;
            const float facing = std::atan2(std::cos(v.mover.heading), -std::sin(v.mover.heading)) * kDegrees;
            if (std::fabs(facing - float(zone.faceAngle)) > float(zone.faceMargin))
                return false;
        }
        v.scripts.setUsedItem(item);
        v.scripts.startScript(zone.useScript);
        return true;
    }
    return false;
}

// Equips a weapon (FUN_00447993): in the right hand (weapon\<hero>\weaponN);
// the one held already goes back (the empty hand)
bool equipInventoryItem(Viewer& v, int item)
{
    if (v.character >= v.characters.size())
        return false;
    Character& c = v.characters[v.character];
    const bool held = heldWeaponItem(v) == item;
    for (const WeaponCharacteristics& w : c.weapons) {
        if (w.item != item)
            continue;
        const std::string wanted = held ? "/righthd" : "/weapon" + std::to_string(w.number);
        for (size_t k = 0; k < c.rightHands.size(); k++) {
            const std::string& name = c.rightHands[k].name;
            if (name.size() >= wanted.size() && name.compare(name.size() - wanted.size(), wanted.size(), wanted) == 0) {
                c.rightHand = k;
                v.heldWeaponShown = Viewer::ShownItem();
                return true;
            }
        }
    }
    return false;
}

// Reloads a weapon (FUN_0044766e, FUN_00448e6d): bullets from its box of
// ammunition into its clip, up to the clip's (nothing if it is full); the
// box goes when empty, but for the charger 0x5A
bool reloadInventoryItem(Viewer& v, int item)
{
    if (v.character >= v.characters.size())
        return false;
    Inventory& inventory = v.scripts.state().inventory;
    for (const WeaponCharacteristics& w : v.characters[v.character].weapons) {
        if (w.item != item)
            continue;
        int& clip = clipOf(v, w);
        const int box = itemCount(inventory, w.ammunitionItem);
        if (clip >= w.clipBullets || box <= 0)
            return false;
        // 'w' (the plasma gun's): how many clips; one fills it
        if (w.ammunitionItem == 0x77) {
            if (box > 1)
                setItemCount(inventory, w.ammunitionItem, box - 1);
            else
                dropItem(inventory, w.ammunitionItem);
            clip = w.clipBullets;
            return true;
        }
        // 'Z' (the photopulser's and light gun's charger): a gauge, 33 a
        // clip; what is left stays in it, and empty it stays (the crystals
        // fill it again)
        if (w.ammunitionItem == 0x5A) {
            const int bullets = box * w.clipBullets / 0x21;
            const int room = w.clipBullets - clip;
            if (bullets > room) {
                setItemCount(inventory, w.ammunitionItem, (bullets - room) * 0x21 / w.clipBullets);
                clip = w.clipBullets;
            } else {
                clip += bullets;
                setItemCount(inventory, w.ammunitionItem, 0);
            }
            return true;
        }
        const int moved = std::min(w.clipBullets - clip, box);
        clip += moved;
        if (box - moved > 0)
            setItemCount(inventory, w.ammunitionItem, box - moved);
        else
            dropItem(inventory, w.ammunitionItem);
        return true;
    }
    return false;
}

// Combines two items, or (the same twice) splits one (FUN_004477a2): by the
// file's table; the item made (-1 if they do not go together)
int combineInventoryItems(Viewer& v, int first, int second)
{
    Inventory& inventory = v.scripts.state().inventory;
    for (const ItemCombination& c : v.inventory.tables.combinations) {
        if (first == second) {
            if (c.result != first)
                continue;
            dropItem(inventory, first);
            takeItem(inventory, c.first, 1, v.scripts.weapons());
            takeItem(inventory, c.second, 1, v.scripts.weapons());
            return c.first;
        }
        if ((c.first == first && c.second == second) || (c.first == second && c.second == first)) {
            dropItem(inventory, first);
            dropItem(inventory, second);
            takeItem(inventory, c.result, 1, v.scripts.weapons());
            if (c.alsoTaken >= 0 && c.alsoTaken < 0xFF)
                dropItem(inventory, c.alsoTaken);
            return c.result;
        }
    }
    return -1;
}

// The part of the inventory an item goes in
int partOfItem(const InventoryScreen& s, int item)
{
    switch (itemKind(s.tables, item)) {
    case ItemKind::Weapon:
    case ItemKind::Ammunition: return kPartWeapons;
    case ItemKind::Document: return kPartDocuments;
    default: return kPartObjects;
    }
}

// Shows the actions of an item, choosing it in its part
void showItemActions(Viewer& v, int item)
{
    InventoryScreen& s = v.inventory;
    s.part = partOfItem(s, item);
    s.entries = inventoryEntries(v, s.part);
    s.entry = 0;
    for (size_t k = 0; k < s.entries.size(); k++)
        if (s.entries[k].item == item)
            s.entry = int(k);
    showInventoryStep(v, InventoryStep::Actions);
}

void saveGame(Viewer& v);

// The page of the book shown: a picture page (book\<name>.VRM) as the
// screen's picture, else the paper and the text in the layer, over black
void showBookPage(Viewer& v)
{
    const BookReader& b = v.book;
    std::vector<uint32_t> black(size_t(640) * 480, 0xFF000000u);
    DocumentPicture picture;
    const bool cover = size_t(b.page) < b.pages.size() && !b.pages[size_t(b.page)].picture.empty()
                       && loadDocumentPicture(v.data, "\\book\\" + b.pages[size_t(b.page)].picture, picture);
    if (cover)
        setPictures(picture.width, picture.height, picture.rgba.data(), picture.rgba.data());
    else
        setPictures(640, 480, black.data(), black.data());
    v.pictureIsCamera = false, v.pictureShown = true;
    setOverlay(bookRects(b));
}

// Nothing of the scene over a full-screen page: its models, shadows, glows,
// foreground, bands and light (the game draws only the book while one is
// read: FUN_004312be sets it and the frame shows it instead of the scene)
void hideScene()
{
    setModel({}, {});
    setGlows({});
    setGlowQuads({});
    setShadows({}, 0);
    setShadowVolumes({});
    setForegroundMesh({}, {}, 0, 0, 0, nullptr);
    setCinemaBands(0);
    setSceneFade(0, 0);
    setSceneShake(0, 0);
    setLight(1.0f);
    setFlashlight(false, std::array<float, 3>{}.data(), std::array<float, 3>{}.data(), kFlashlightReach);
}

// Reads a book (Consult, FUN_00447cb1) or the notebook (FUN_00447c6b): full
// screen, turned with left and right; back goes to the inventory
// The inventory again, where it was, after a book or the dictaphone
// (FUN_004438e5)
void backToInventory(Viewer& v)
{
    InventoryScreen& s = v.inventory;
    v.menu.screen = MenuScreen::Inventory;
    v.useBlocked = true;
    setOverlayImage(s.atlasWidth, s.atlasHeight, s.atlas.data(), true);
    setPictures(640, 480, s.backdrop.data(), s.backdrop.data());
    v.pictureIsCamera = false, v.pictureShown = true;
    v.inventoryTextures = nullptr;
}

void openBook(Viewer& v, const std::string& file, bool notebook)
{
    const int hero = v.inventory.hero;
    const bool read = notebook ? loadNotebook(v.data, hero, v.scripts.state().inventory.noted, v.book)
                               : loadBook(v.data, file, v.book);
    if (!read) {
        // Why, in the play log: the file, its texts, its pages
        MenuFile menuFile;
        const bool opened = !notebook && loadMenuFile(v.data, file, menuFile);
        playLog(v, "book " + (notebook ? std::string("notebook") : file) + " not shown: file "
                       + (notebook ? std::string("?") : opened ? "read, " + std::to_string(menuFile.texts.size()) + " texts, "
                                                                     + std::to_string(menuFile.fonts.size()) + " fonts, "
                                                                     + std::to_string(menuFile.pictures.size()) + " pictures"
                                                               : std::string("not read"))
                       + ", " + std::to_string(v.book.pages.size()) + " pages");
        inventorySound(v, 2);
        return;
    }
    playLog(v, "book " + (notebook ? std::string("notebook") : file) + " shown");
    hideScene();
    v.menu.screen = MenuScreen::Book;
    v.useBlocked = true;
    setOverlayImage(v.book.atlasWidth, v.book.atlasHeight, v.book.atlas.data(), true);
    showBookPage(v);
}

// A key while reading: left and right turn the page (slot 0 of the bank,
// FUN_00455ce7), back closes it to the inventory where it was
void bookKey(Viewer& v, int code, bool confirm, bool back)
{
    const GameControls& game = v.gameKeys;
    const bool left = isControl(game, kActionLeft, code), right = isControl(game, kActionRight, code);
    BookReader& b = v.book;
    if ((left && b.page > 0) || (right && b.page + 1 < int(b.pages.size()))) {
        b.page += right ? 1 : -1;
        inventorySound(v, 0);
        showBookPage(v);
    } else if ((back || confirm || isControl(game, kActionInventory, code)) && v.bookFromScript) {
        // A book a script opened (function 111): back to the game
        v.bookFromScript = false;
        inventorySound(v, 4);
        showCamera(v);  // its pictures again
        showMenuScreen(v, MenuScreen::Playing);
    } else if (back || confirm || isControl(game, kActionInventory, code)) {
        inventorySound(v, 4);
        backToInventory(v);
    }
}

// A key of the inventory (FUN_0044632b): the menu chooses a part, a part an
// item, an item an action; back goes a step back and closes it from the
// menu (FUN_00447a88)
bool saveGameTo(Viewer& v, const std::string& name);

// Saving with the charm (FUN_004470b1 -> FUN_0044202b, the game's saving
// box FUN_0049ebb3 and FUN_0049eff7): the page of the games saved and four
// free rows ("-- FREE --"; the game shows what its memory card has room for),
// with "Select a block to save into". The inventory's texts are the game's
// number + 0x14
void openSavePage(Viewer& v)
{
    InventoryScreen& s = v.inventory;
    InventorySavePage& page = s.save;
    page = InventorySavePage();
    const auto text = [&](int game) {
        const size_t k = size_t(game + 0x14);
        return k < s.file.texts.size() ? s.file.texts[k] : std::string();
    };
    page.title = text(0x27);  // "Save game"
    SaveGame g;
    std::vector<int> free;
    for (int slot = 0; slot < kSaveSlots; slot++) {
        if (readSaveGame(saveSlotName(slot), g)) {
            page.rows.push_back(g.label);
            page.slots.push_back(slot);
        } else
            free.push_back(slot);
    }
    page.saved = int(page.rows.size());
    for (size_t k = 0; k < free.size() && k < 4; k++) {
        page.rows.push_back(text(0x18));  // "-- FREE --"
        page.slots.push_back(free[k]);
    }
    page.lines[0] = text(5);  // "Select a block to save into"
    page.lines[1] = text(6);
    inventorySound(v, 1);
    showInventoryStep(v, InventoryStep::Save);
}

// Leaves the save page (the charm lost its use as it saved); back
// to the items
void closeSavePage(Viewer& v)
{
    InventoryScreen& s = v.inventory;
    s.entries = inventoryEntries(v, s.part);
    s.entry = std::min(s.entry, std::max(int(s.entries.size()) - 1, 0));
    showInventoryStep(v, InventoryStep::Items);
}

// The keys of the save page (FUN_0049eff7): up and down choose; on the
// rows, use saves in a free one, or asks first for one saved ("Overwrite
// this file ?" No / Yes); saved, "Save completed. OK." until use; back leaves
void saveKey(Viewer& v, bool up, bool down, bool use, bool back)
{
    InventoryScreen& s = v.inventory;
    InventorySavePage& page = s.save;
    const auto text = [&](int game) {
        const size_t k = size_t(game + 0x14);
        return k < s.file.texts.size() ? s.file.texts[k] : std::string();
    };
    const int rows = int(page.rows.size());
    if ((up || down) && rows > 0 && page.stage != InventorySavePage::Stage::Saved) {
        page.chosen = (page.chosen + (down ? 1 : rows - 1)) % rows;
        inventorySound(v, 3);
        return;
    }
    const auto save = [&](int slot) {
        // The use is taken before writing, so the save has the charm with
        // one use less (the game takes it once saved, FUN_0044632b); given
        // back if it could not save
        Inventory& inventory = v.scripts.state().inventory;
        const int uses = itemCount(inventory, 0x7E);
        if (uses > 1)
            setItemCount(inventory, 0x7E, uses - 1);
        else
            dropItem(inventory, 0x7E);
        const bool done = saveGameTo(v, saveSlotName(slot));
        if (!done && uses > 0)
            takeItem(inventory, 0x7E, uses, v.scripts.weapons());
        page.rows.clear();
        page.lines[0] = done ? text(0x10) : text(0x29);  // "Save completed. OK." / "Save could not complete correctly"
        page.lines[1] = done ? text(0x11) : std::string();
        page.stage = InventorySavePage::Stage::Saved;
        page.slot = done ? slot : -1;
    };
    switch (page.stage) {
    case InventorySavePage::Stage::Slots:
        if (back) {
            inventorySound(v, 4);
            closeSavePage(v);
        } else if (use && page.chosen < rows) {
            inventorySound(v, 0);
            const int slot = page.slots[size_t(page.chosen)];
            if (page.chosen < page.saved) {
                page.slot = slot;
                page.lines[0] = text(0xF);  // "Overwrite this file ?"
                page.lines[1].clear();
                page.rows = { text(0x1D), text(0x1E) };  // No, Yes
                page.chosen = 0;
                page.stage = InventorySavePage::Stage::Overwrite;
            } else
                save(slot);
        }
        break;
    case InventorySavePage::Stage::Overwrite:
        if (back || (use && page.chosen == 0)) {
            inventorySound(v, 4);
            closeSavePage(v);
        } else if (use)
            save(page.slot);
        break;
    case InventorySavePage::Stage::Saved:
        if (use || back) {
            inventorySound(v, 1);
            closeSavePage(v);
        }
        break;
    }
}

void inventoryKey(Viewer& v, int code, bool confirm, bool back)
{
    const GameControls& game = v.gameKeys;
    InventoryScreen& s = v.inventory;
    const bool use = confirm || isControl(game, kActionUse, code);
    const bool up = isControl(game, kActionUp, code), down = isControl(game, kActionDown, code);
    const bool left = isControl(game, kActionLeft, code), right = isControl(game, kActionRight, code);
    back = back || isControl(game, kActionInventory, code);
    const int item = size_t(s.entry) < s.entries.size() ? s.entries[size_t(s.entry)].item : -1;
    auto fail = [&](const std::string& message) {
        inventorySound(v, 2);
        s.message = message;
        s.messageMilliseconds = 5000;
    };
    switch (s.step) {
    case InventoryStep::Save:
        saveKey(v, up, down, use, back);
        break;
    case InventoryStep::Menu:
        if ((up && s.part > 0) || (down && s.part + 1 < kInventoryParts)) {
            s.part += down ? 1 : -1;
            s.entry = 0;
            showInventoryStep(v, InventoryStep::Menu);
            inventorySound(v, 3);
        } else if (back) {
            closeInventory(v);
        } else if (use) {
            if (s.part == kPartNotebook) {
                inventorySound(v, 0);
                openBook(v, "", true);
            } else if (!s.entries.empty()) {
                inventorySound(v, 0);
                showInventoryStep(v, InventoryStep::Items);
            }
        }
        break;
    case InventoryStep::Items: {
        // Left and right by one; up and down by a row (5 objects or
        // documents, 2 weapons)
        const int n = int(s.entries.size()), row = s.part == kPartWeapons ? 2 : 5;
        int to = s.entry + (right ? 1 : 0) - (left ? 1 : 0) + (down && n > row ? row : 0) - (up && n > row ? row : 0);
        to = std::clamp(to, 0, std::max(n - 1, 0));
        if (to != s.entry) {
            s.entry = to;
            showInventoryStep(v, InventoryStep::Items);
            inventorySound(v, 3);
        } else if (back) {
            inventorySound(v, 4);
            s.combining = false;
            showInventoryStep(v, InventoryStep::Menu);
        } else if (use && item >= 0) {
            if (s.combining) {
                // The second item of Combine
                s.combining = false;
                const int made = combineInventoryItems(v, s.combineFirst, item);
                if (made < 0) {
                    fail(" ");
                    break;
                }
                inventorySound(v, 1);
                showItemActions(v, made);
                break;
            }
            inventorySound(v, 0);
            showInventoryStep(v, InventoryStep::Actions);
        }
        break;
    }
    case InventoryStep::Actions:
        if ((up && s.action > 0) || (down && s.action + 1 < int(s.actions.size()))) {
            s.action += down ? 1 : -1;
            inventorySound(v, 3);
        } else if (back) {
            inventorySound(v, 4);
            showInventoryStep(v, InventoryStep::Items);
        } else if (use && size_t(s.action) < s.actions.size()) {
            switch (s.actions[size_t(s.action)]) {
            case kDoEquip:
                if (equipInventoryItem(v, item))
                    inventorySound(v, 1);
                else
                    fail(" ");
                break;
            case kDoReload:
                if (reloadInventoryItem(v, item)) {
                    inventorySound(v, 1);
                    s.entries = inventoryEntries(v, s.part);
                } else
                    fail(" ");
                break;
            case kDoExamine: {
                inventorySound(v, 0);
                showItemModel(v, v.examinedShown, item);
                // Its face to the eye (the models lie flat: z up)
                v.examineYaw = 0;
                v.examinePitch = 1.4f;
                v.examineZoom = 1;
                s.description = itemInfo(v, item).description;
                showInventoryStep(v, InventoryStep::Examine);
                break;
            }
            case kDoUse:
                if (item == 0x7E) {
                    openSavePage(v);
                } else if (!useInventoryItem(v, item)) {
                    fail(v.inventory.file.texts.size() > 20 ? v.inventory.file.texts[20] : std::string());
                } else if (item == 0x72 || item == 0x1A || item == 0x97) {
                    // Healing: the inventory stays (FUN_0044632b)
                    s.life = v.scripts.state().life;
                    s.entries = inventoryEntries(v, s.part);
                    inventorySound(v, 0);
                    showInventoryStep(v, InventoryStep::Items);
                } else {
                    inventorySound(v, 1);
                    closeInventory(v);
                }
                break;
            case kDoCombine:
                inventorySound(v, 0);
                s.combining = true;
                s.combineFirst = item;
                showInventoryStep(v, InventoryStep::Items);
                break;
            case kDoSplit: {
                const int made = combineInventoryItems(v, item, item);
                if (made < 0) {
                    fail(" ");
                    break;
                }
                inventorySound(v, 1);
                s.entries = inventoryEntries(v, s.part);
                showInventoryStep(v, InventoryStep::Items);
                break;
            }
            case kDoConsult:
                inventorySound(v, 1);
                for (const ItemDocument& d : s.tables.documents)
                    if (d.item == item && d.other) {
                        // The dictaphone: a puzzle screen of book\ with 0
                        // (FUN_00447cb1 -> FUN_00473a1a); the game waits
                        v.inventoryPuzzle = std::string("\\BOOK\\") + d.file;
                        playLog(v, "document " + d.file + " shown as a puzzle screen");
                        v.menu.screen = MenuScreen::Playing;
                    } else if (d.item == item)
                        openBook(v, "book/" + d.file, false);  // \BOOK\%s (FUN_00447cb1)
                break;
            default:
                break;
            }
        }
        break;
    case InventoryStep::Examine:
        if (back || use) {
            inventorySound(v, 4);
            showInventoryStep(v, InventoryStep::Actions);
        }
        break;
    }
}

// The name of the place of a level, as the saved games' rows show it: the
// text level + 0x44 of the inventory's file (FUN_00441d09: 1 "GREENHOUSE")
std::string placeName(const Viewer& v, int level)
{
    const size_t k = size_t(level + 0x44);
    return v.inventory.loaded && level >= 0 && k < v.inventory.file.texts.size() ? v.inventory.file.texts[k]
                                                                                    : "Level " + std::to_string(level);
}

// Writes the game being played to a save (quick, or a slot of the charm),
// named as the game names them: "[Quicksave]" or "Carnby GREENHOUSE"
// (FUN_004500a6). False if it could not
bool saveGameTo(Viewer& v, const std::string& name)
{
    if (v.character >= v.characters.size() || !v.placed)
        return false;
    SaveGame g;
    g.label = name == kQuickSave ? exeText(v.data, ExeText::Quicksave)
                                 : std::string(v.character == 1 ? "Aline" : "Carnby") + " " + placeName(v, currentLevel(v));
    g.hero = int(v.character);
    g.level = currentLevel(v);
    g.camera = v.cameraIndex < v.cameras.size() ? v.cameras[v.cameraIndex] : -1;
    g.lensCamera = v.lensLevel == g.level && v.lensCamera == g.camera;
    g.place[0] = v.mover.x;
    g.place[1] = v.mover.y;
    g.place[2] = v.mover.z;
    g.heading = v.mover.heading;
    g.flashlightOn = v.flashlightOn;
    g.leftHand = int(v.characters[v.character].leftHand);
    g.rightHand = int(v.characters[v.character].rightHand);
    rememberObjects(v);
    rememberActors(v);
    g.state = v.scripts.state();
    g.variables = v.scripts.variables();
    g.musicFiles = v.musicFiles;
    for (const SavedMusicChannel& c : v.musicChannels)
        if (!c.sequence.empty())
            g.musicChannels.push_back(c);
    // Ours: the scenes' characters (the game keeps none): one playing an
    // animation once is kept standing
    for (size_t k = 0; k < v.logic.movers.size(); k++) {
        const LevelMover& m = v.logic.movers[k];
        SavedMover s;
        s.index = int(k);
        s.state = m.state == 4 ? 0 : m.state;
        s.place[0] = m.body.x;
        s.place[1] = m.body.y;
        s.place[2] = m.body.z;
        s.heading = m.body.heading;
        g.movers.push_back(s);
    }
    return writeSaveGame(name, g);
}

// The quick save (F5; FUN_0044ebdb): not again within 6 seconds; it takes an
// amulet (a use of the charm, 0x7E), and says how many are left as a
// subtitle for 5 seconds; without any, it says one is needed
void saveGame(Viewer& v)
{
    const uint64_t now = milliseconds();
    if (v.quickSavedOnce && now - v.quickSavedAt <= 6000)
        return;
    v.quickSavedOnce = true;
    v.quickSavedAt = now;
    const auto message = [&](size_t k) { return k < v.amuletMessages.size() ? v.amuletMessages[k] : std::string(); };
    Inventory& inventory = v.scripts.state().inventory;
    const int amulets = itemCount(inventory, 0x7E);
    std::string said;
    if (amulets <= 0)
        said = message(3);
    else {
        if (amulets == 1)
            dropItem(inventory, 0x7E);
        else
            setItemCount(inventory, 0x7E, amulets - 1);
        saveGameTo(v, kQuickSave);
        if (amulets == 2)
            said = message(0);
        else if (amulets == 1)
            said = message(1);
        else {
            said = message(2);
            const size_t at = said.find("%i");
            if (at != std::string::npos)
                said.replace(at, 2, std::to_string(amulets - 1));
        }
    }
    v.quickSaveMessage = said;
    v.scripts.setSubtitle(said);
}

// Loads the saved game (F8, or the title's Load Saved Game): the hero in
// its level where it was, with what the scripts remembered; the level's
// script sets its things again. False if there is none
// The game starting (new or loaded): "LOADING..." on black, shown while the
// level loads (FUN_0044d29f)
void showLoading(Viewer& v)
{
    setGlows({});
    setGlowQuads({});
    setShadows({}, 0);
    setShadowVolumes({});
    setOverlay(loadingRects(v.menu));
    int width = 0, height = 0;
    windowPixelSize(width, height);
    setWideView(WideView::Off);
    drawFrame(width, height);
}

bool loadGame(Viewer& v, const std::string& name = kQuickSave)
{
    SaveGame g;
    if (!readSaveGame(name, g) || size_t(g.hero) >= v.characters.size())
        return false;
    showLoading(v);
    const auto found = std::find(v.levels.begin(), v.levels.end(), g.level);
    if (found == v.levels.end())
        return false;
    v.character = size_t(g.hero);
    Character& c = v.characters[v.character];
    if (size_t(g.leftHand) < c.leftHands.size())
        c.leftHand = size_t(g.leftHand);
    if (size_t(g.rightHand) < c.rightHands.size())
        c.rightHand = size_t(g.rightHand);
    v.levelIndex = size_t(found - v.levels.begin());
    v.fromLevel = -1;
    v.mover = CharacterMover();
    v.still = false;
    v.flashlightOn = g.flashlightOn;
    v.allActors = false;
    v.notice.clear();
    v.music.stopAll();
    stopAllVoices();
    holdVoices(false);
    endScenes(v);
    clearScreenEffects(v);
    v.scripts.freeMusicChannels();
    changeLevel(v, 0);
    v.scripts.state() = g.state;  // its level's value chooses the level's file
    loadLogic(v);
    setHeroRadio(v);
    v.scripts.state() = g.state;
    // Saved before the clips were kept: the weapons full, as the aiming
    // screen showed them then
    if (!g.clipsSaved)
        for (const WeaponCharacteristics& w : c.weapons)
            if (hasItem(v.scripts.state().inventory, w.item))
                clipOf(v, w) = w.clipBullets;
    recallObjects(v);
    recallActors(v);
    if (g.variables.size() == v.scripts.variables().size())
        v.scripts.variables() = g.variables;
    v.mover.x = g.place[0];
    v.mover.y = g.place[1];
    v.mover.z = g.place[2];
    v.mover.heading = g.heading;
    if (v.logic.hasCollision)
        standOnFloor(v.mover, v.logic.collision);
    v.placed = true;
    v.stepKnown = false;
    const auto camera = std::find(v.cameras.begin(), v.cameras.end(), g.camera);
    v.cameraIndex = camera != v.cameras.end() ? size_t(camera - v.cameras.begin()) : 0;
    // The level's load asks for it without the lens's mark (FUN_0044bd11
    // with 0); ours: with it, if it was so when saved
    v.lensLevel = g.lensCamera ? g.level : -1;
    v.lensCamera = g.lensCamera ? g.camera : -1;
    showCamera(v);
    showViewerTextures(v);
    // The music that played, again (the game's state keeps it; FUN_0044e938
    // mode 3), before the level's script sets its volumes
    v.musicFiles.clear();
    v.musicChannels.clear();
    v.scripts.freeMusicChannels();
    for (const std::string& file : g.musicFiles) {
        v.music.loadFile(v.data, file);
        v.scripts.musicFileLoaded(file);
        keepMusicFile(v, file);
    }
    // Only the channels whose sequence is still in a file loaded (games
    // saved before kept those of levels long left, and they took every
    // channel)
    for (const SavedMusicChannel& saved : g.musicChannels)
        if (v.music.play(saved.channel, saved.sequence, saved.left, saved.right, saved.section, saved.repeats)) {
            v.scripts.setMusicChannel(saved.channel, saved.sequence);
            v.musicChannels.push_back(saved);
        }
    // Ours: loading is not entering the level again. The game enters it
    // (FUN_0044e938 mode 3 goes to the level, FUN_0044dd12) and its script
    // runs as on any entry: what it changes there at once (level 41 counts
    // the entries and at the fifth brings a dead hybrid back) happened
    // again at each load. Its script still runs (its music, what it watches
    // after), but after its first pass the scripts' variables, the actors
    // and the things are put back as the game was saved
    if (v.logicLoaded && v.scripts.startScript(v.logic.levelScript)) {
        const std::vector<uint8_t> variables = v.scripts.variables();
        const std::vector<LevelActor> actors = v.logic.actors;
        const std::vector<LevelObject> objects = v.logic.objects;
        v.scripts.runFrame(0.0f);
        v.scripts.variables() = variables;
        v.logic.actors = actors;
        v.logic.objects = objects;
        // And what it asked of the music there (the tension music of level
        // 41 started for monsters put back away, and then never stopped:
        // its mark that it plays was put back off): what plays is the save's
        v.scripts.takeMusicRequests();
        for (int channel = 0; channel < MusicPlayer::kSlots; channel++) {
            const auto saved = std::find_if(v.musicChannels.begin(), v.musicChannels.end(),
                                            [&](const SavedMusicChannel& c) { return c.channel == channel; });
            if (saved != v.musicChannels.end())
                v.scripts.setMusicChannel(channel, saved->sequence);
            else if (!v.scripts.musicChannelSequence(channel).empty())
                v.scripts.freeMusicChannel(channel);
        }
        playLog(v, "game loaded: the level's entry undone (ours)");
    }
    // Ours: the scenes' characters as they were (Aline following the hero)
    for (const SavedMover& s : g.movers)
        if (s.index >= 0 && size_t(s.index) < v.logic.movers.size()) {
            LevelMover& m = v.logic.movers[size_t(s.index)];
            m.state = s.state;
            m.body.x = s.place[0];
            m.body.y = s.place[1];
            m.body.z = s.place[2];
            m.body.heading = s.heading;
            m.going = m.arrived = m.turning = false;
        }
    if (!g.movers.empty())
        playLog(v, "game loaded: " + std::to_string(g.movers.size()) + " characters of the scenes put back (ours)");
    markLevelVisited(v);
    showTitle(v);
    return true;
}

// Where each hero's new game starts (FUN_004798c9: 0x84 - 0x66 for Carnby,
// 0x84 for Aline): Carnby lands in level 30, Aline on the roof of level 132,
// both by their way in from no level
constexpr int kCarnbyStartLevel = 30, kAlineStartLevel = 132;

// A new game with a hero (0 Carnby, 1 Aline): full life, the hero's first
// level, entered as at the start of the game
// What a hero has at the start of a new game (FUN_00431d29, the game's state
// made new): both 0x4F, 0x56, 0x6E and a first aid kit (0x72); Carnby also
// Fiske's notebook (2), the revolver's bullets (0x6F), the revolver (0x5E,
// in his hand) and a charm of saving (0x7E); Aline 0x80, 0x9C, 0x9D and only
// 50 of life. The empty right hand otherwise
void giveStartingItems(Viewer& v, int hero)
{
    GameState& state = v.scripts.state();
    const std::vector<WeaponCharacteristics>& weapons = v.scripts.weapons();
    for (int item : { 0x4F, 0x56, 0x6E, 0x72 })
        takeItem(state.inventory, item, 1, weapons);
    Character& c = v.characters[v.character];
    for (size_t k = 0; k < c.rightHands.size(); k++)
        if (c.rightHands[k].name.size() >= 8 && c.rightHands[k].name.compare(c.rightHands[k].name.size() - 8, 8, "/righthd") == 0)
            c.rightHand = k;
    if (hero == 1) {
        state.life = 50;
        for (int item : { 0x80, 0x9C, 0x9D })
            takeItem(state.inventory, item, 1, weapons);
    } else {
        for (int item : { 2, 0x6F, 0x5E, 0x7E })
            takeItem(state.inventory, item, 1, weapons);
        equipInventoryItem(v, 0x5E);
        for (const WeaponCharacteristics& w : c.weapons)
            if (w.item == 0x5E)
                clipOf(v, w) = w.clipBullets;  // full (FUN_004490d1: +4 of its table)
    }
    showViewerTextures(v);
}

void startNewGame(Viewer& v, int hero)
{
    v.character = size_t(hero) < v.characters.size() ? size_t(hero) : 0;
    const int level = hero == 1 ? kAlineStartLevel : kCarnbyStartLevel;
    const auto found = std::find(v.levels.begin(), v.levels.end(), level);
    v.levelIndex = found != v.levels.end() ? size_t(found - v.levels.begin()) : 0;
    v.fromLevel = -1;
    v.mover = CharacterMover();
    v.still = false;
    v.flashlightOn = true;
    v.allActors = false;
    stopAllVoices();
    holdVoices(false);
    endScenes(v);
    clearScreenEffects(v);
    changeLevel(v, 0);
    showCamera(v);
    v.scripts.state() = GameState();  // its level's value chooses the level's file
    loadLogic(v);
    v.scripts.state() = GameState();  // a new game: nothing carried, nothing happened
    // and the scripts' variables of the game back to 0 (the flags of what
    // happened: Aline's radio on the roof of level 132 waits for the bit 12 of
    // the variable 4, kept from a game of Aline loaded before)
    std::fill(v.scripts.variables().begin(), v.scripts.variables().end(), uint8_t(0));
    v.music.stopAll();
    v.scripts.freeMusicChannels();
    v.musicFiles.clear();
    v.musicChannels.clear();
    v.scripts.setWeapons(&v.characters[v.character].weapons);
    giveStartingItems(v, hero);
    setHeroRadio(v);
    v.notice.clear();
    placeCharacterAtStart(v, false);
    showTitle(v);
}

// Shows a screen of the menu (its pictures in the renderer's layer), or the
// game (the layer back to the game's font)
void showMenuScreen(Viewer& v, MenuScreen screen)
{
    if (screen == MenuScreen::Playing)
        holdVoices(false);
    v.menu.screen = screen;
    v.menu.leaving = -1;
    v.titleIdleSince = milliseconds();
    v.menuShownAt = milliseconds();
    v.useBlocked = true;
    // Only a mouse moved from now on chooses
    mouseDesktopPosition(v.menuMouse[0], v.menuMouse[1]);
    v.menuClicking = mouseButtonHeld(false);
    if (screen == MenuScreen::Playing) {
        // The texts of the game use the font of play in the menus' image
        // (without the menu files, the font of font8.pvr)
        if (v.menuLoaded)
            setOverlayImage(v.menu.atlasWidth, v.menu.atlasHeight, v.menu.atlas.data(), true);
        else if (!v.font.rgba.empty())
            setOverlayImage(v.font.width, v.font.height, v.font.rgba.data());
        setOverlay({});
        setOverlayShapes({});  // the pad's lines of Controller Setup
    } else if (screen == MenuScreen::Inventory && v.inventory.loaded)
        setOverlayImage(v.inventory.atlasWidth, v.inventory.atlasHeight, v.inventory.atlas.data(), true);
    else
        setOverlayImage(v.menu.atlasWidth, v.menu.atlasHeight, v.menu.atlas.data(), true);
}

bool menuKey(Viewer& v, int code, bool confirm, bool back);
void playMenuSound(Viewer& v, const char* bank, int slot);

// Shows a screen with a wheel (title, quit, options) with that item chosen
void openMenu(Viewer& v, MenuScreen screen, int chosenItem)
{
    showMenuScreen(v, screen);
    buildWheel(v.menu, chosenItem);
}

// The keys of each action as Configure Controls shows them ("W,Up": the
// game's "%s,%s")
void showControlKeys(Viewer& v)
{
    // The pad's buttons, and the program uses them from now on
    s_padActions = v.settings.padActions;
    v.menu.padActions = v.settings.padActions;
    s_classicStick = v.settings.classicStick;
    v.menu.classicStick = v.settings.classicStick;
    v.menu.controlKeys.clear();
    for (const auto& keys : v.settings.controls) {
        std::string text = keyName(keys[0]);
        const std::string other = keyName(keys[1]);
        if (!other.empty())
            text += (text.empty() ? "" : ",") + other;
        v.menu.controlKeys.push_back(text);
    }
}

// The mouse on the menu: moving over an entry (or a hero) chooses it, the
// left button confirms it. False to quit the program
bool menuMouse(Viewer& v)
{
    float mouseX, mouseY, x, y;
    mousePixelPosition(mouseX, mouseY);
    const bool held = mouseButtonHeld(false);
    const bool pressed = held && !v.menuClicking;
    v.menuClicking = held;
    // Moved more than a few pixels since it was last taken as still (when
    // the screen was shown, or a key was used): the window learns where the
    // mouse is when it appears, which is not a move
    float desktopX, desktopY;
    mouseDesktopPosition(desktopX, desktopY);
    const float dx = desktopX - v.menuMouse[0], dy = desktopY - v.menuMouse[1];
    const bool moved = dx * dx + dy * dy > 64.0f;
    if (moved) {
        v.menuMouse[0] = desktopX;
        v.menuMouse[1] = desktopY;
        v.titleIdleSince = milliseconds();
    }
    // Waiting for a key: the right button can be one (ours)
    const bool right = mouseButtonHeld(true);
    const bool rightPressed = right && !v.menuRightClicking;
    v.menuRightClicking = right;
    if (v.menu.waitingKey)
        return !rightPressed || menuKey(v, kMouseRightCode, false, false);
    if (v.menu.padCapture >= 0)
        return true;  // waiting for a button of the pad
    if (v.menu.screen == MenuScreen::Pause && v.menu.padPage && v.menu.pause.screen == PauseScreen::Controls) {
        // Ours: the pause's page of the pad, with the mouse: over a row
        // chooses it, a click uses it (a button then waits for its own)
        if (!pictureFromWindow(mouseX, mouseY, x, y) || (!moved && !pressed))
            return true;
        const int row = pausePadItemAt(v.menu, x * 640.0f, y * 480.0f);
        if (row < 0)
            return true;
        if (row != v.menu.pause.chosen) {
            v.menu.pause.chosen = row;
            playMenuSound(v, "menu\\ingame2.", 3);
        }
        return !pressed || menuKey(v, -1, true, false);
    }
    if (v.menu.screen == MenuScreen::Credits || v.menu.screen == MenuScreen::Volume)
        return !pressed || menuKey(v, -1, true, false);
    if (!pictureFromWindow(mouseX, mouseY, x, y) || (!moved && !pressed))
        return true;
    const int item = titleMenuItemAt(v.menu, x * 640.0f, y * 480.0f);
    if (item < 0)
        return true;
    if (v.menu.screen == MenuScreen::Controls) {
        if (item == kKeyboardTab || item == kControllerTab) {
            // Ours: a page's tab clicked shows it
            if (pressed && v.menu.padPage != (item == kControllerTab)) {
                v.menu.padPage = item == kControllerTab;
                v.menu.padRow = 0;
                v.menu.controlRow = 0;
                playMenuSound(v, "menu\\menu2.", 2);
            }
            return true;
        }
        if (v.menu.padPage)
            v.menu.padRow = item;
        else if (!v.menu.waitingKey)
            v.menu.controlRow = item;
    } else if (v.menu.screen != MenuScreen::ChooseHero) {
        if (item != wheelItem(v.menu) && chooseWheelItem(v.menu, item))
            playMenuSound(v, "menu\\menu2.", 2);  // the wheel turns: slot 2 (FUN_0047b7d1)
    } else if (v.menu.leaving < 0 && v.menu.hero != item) {
        v.menu.hero = item;
        v.menu.cardLetters = -1;
        playMenuSound(v, "menu\\select2.", 1);  // another hero: slot 1 (FUN_0047f8b9)
    }
    return !pressed || menuKey(v, -1, true, false);
}

void playMovies(Viewer& v, std::vector<std::pair<int, bool>> movies, Viewer::AfterMovies after);

// A sound of a menu's bank (menu\\menu2., menu\\select2.: their slots, as
// the game plays them with FUN_00471870), everywhere at full volume. Title:
// 0 its jingle (intro\\aitd4), 1 moving, 2 back, 3 confirming; choosing the
// hero: 0 back, 1 a letter typed (intro\\bip), 2 and 3 confirming
// The title's music (FUN_0047ab30): \MIDI\CARNBY\INTRO_B1, its sequence
// intro_b1 at 127 a side, for ever (FUN_004718dd); not when the title is the
// game's pause. It stops when the title is left (FUN_0047aba0, state 5)
void playTitleMusic(Viewer& v)
{
    if (v.music.loadFile(v.data, "\\midi\\carnby\\intro_b1"))
        v.music.play(0, "intro_b1", 127, 127, 0, 0);
}

void playMenuSound(Viewer& v, const char* bank, int slot)
{
    const std::vector<int> samples = bankSamples(v, bank);
    if (slot >= 0 && size_t(slot) < samples.size())
        playSampleAt(v, samples[size_t(slot)], nullptr);
}

// The credits (FUN_0047b4c2): the title's music stops, Stewart Copeland's
// song plays (Dialog\Copeland.wav, FUN_00404fc9 "copeland") and the text
// goes up
void startCredits(Viewer& v)
{
    if (!v.menu.playing)
        v.music.stop(0);
    if (v.creditsSound == -2)
        v.creditsSound = loadSound((std::filesystem::path(v.data) / "Dialog" / "Copeland.wav").string());
    v.creditsVoice = v.creditsSound >= 0 ? playSound(v.creditsSound, 1.0f, 0.5f, 1.0f, false, SoundGroup::Music) : -1;
    v.menu.creditsY = 480;  // from the bottom of the screen (0x1E000 in 1/256 pixels)
    showMenuScreen(v, MenuScreen::Credits);
}

// Their end (FUN_0047eb1a): the song stops, back to the title with Credits
// chosen, and its music again
void endCredits(Viewer& v)
{
    stopVoice(v.creditsVoice);
    v.creditsVoice = -1;
    openMenu(v, MenuScreen::Title, kTitleCredits);
    if (!v.menu.playing)
        playTitleMusic(v);
}

// A key of Configure Controls given to its action (FUN_0048d3b6): Esc and
// Enter cannot be (slot 4 of the bank, no change); an action that had it
// takes the old key of this one. False if not given
bool giveKey(Viewer& v, int action, int code)
{
    if (code == 0x01 || code == 0x1C || keyName(code).empty())
        return false;
    GameControls& c = v.settings.controls;
    const int old = c[size_t(action)][0];
    for (size_t a = 0; a < kGameActions; a++)
        for (int& key : c[a])
            if (int(a) != action && key == code)
                key = old;
    c[size_t(action)][0] = code;
    if (c[size_t(action)][1] == code)
        c[size_t(action)][1] = kNoKey;
    return true;
}

// The player's keys changed: kept and used (the game's own keys of
// --original-keys stay until the program is started again)
void keysChanged(Viewer& v)
{
    v.gameKeys = v.settings.controls;
    saveSettings(v.settings);
    showControlKeys(v);
}

// Ours, the pad's page of Controller Setup: the chosen button does the next
// action (use, flashlight, run, inventory, map, radio, aim, none), or
// (kPadPageRows) all come back as they were, the left stick modern again;
// the left stick's row (kPadStickRow) turns it modern or classic; kept and
// used at once
void changePadButton(Viewer& v, int row)
{
    if (row >= kPadPageRows) {
        v.settings.padActions = defaultPadActions();
        v.settings.classicStick = false;
    } else if (row == kPadStickRow)
        v.settings.classicStick = !v.settings.classicStick;
    else if (const int button = padRowButton(row); button >= 0) {
        static const int order[] = { kActionUse, kActionFlashlight, kActionRun, kActionInventory,
                                     kActionMap, kActionRadio, kActionAim, -1 };
        int& action = v.settings.padActions[size_t(button)];
        size_t at = std::size(order) - 1;
        for (size_t k = 0; k < std::size(order); k++)
            if (order[k] == action)
                at = k;
        action = order[(at + 1) % std::size(order)];
    }
    saveSettings(v.settings);
    showControlKeys(v);
}

// Ours, the pad's page of Controller Setup: the row's action goes to the
// next of the pad's buttons pressed within 3 seconds (the two swap)
constexpr int kPadCaptureMilliseconds = 3000;

void startPadCapture(Viewer& v, int row)
{
    if (row == kPadStickRow) {  // the left stick: modern or classic, at once
        changePadButton(v, row);
        return;
    }
    v.menu.padCapture = row;
    v.menu.padCaptureEnd = milliseconds() + kPadCaptureMilliseconds;
    v.menu.padCaptureSeconds = kPadCaptureMilliseconds / 1000;
}

// Each frame while a row waits for its button: the pad's presses are only
// that (not the menu's keys); the time running out leaves it as it was
void padCaptureStep(Viewer& v)
{
    TitleMenu& m = v.menu;
    const bool pause = m.screen == MenuScreen::Pause;
    const char* const sounds = pause ? "menu\\ingame2." : "menu\\menu2.";
    for (PadButton b : takePadPresses()) {
        const int pressed = int(b);
        const int chosen = padRowButton(m.padCapture);
        if (pressed >= kPadMappedButtons || chosen < 0)
            continue;
        std::swap(v.settings.padActions[size_t(chosen)], v.settings.padActions[size_t(pressed)]);
        m.padCapture = -1;
        saveSettings(v.settings);
        showControlKeys(v);
        playMenuSound(v, sounds, pause ? 0 : 3);
        return;
    }
    const uint64_t now = milliseconds();
    if (now >= m.padCaptureEnd) {
        m.padCapture = -1;
        playMenuSound(v, sounds, pause ? 4 : 1);
        return;
    }
    m.padCaptureSeconds = int((m.padCaptureEnd - now + 999) / 1000);
}

// Load Saved Game (FUN_0047c875): the list of the saved games (ours: only
// the quick save, "[Quicksave]" as the game calls its own), or "No savegames
// were found"
void openSavedGames(Viewer& v)
{
    TitleMenu& m = v.menu;
    m.savedGames.clear();
    m.savedGameFiles.clear();
    SaveGame g;
    if (readSaveGame(kQuickSave, g)) {
        m.savedGames.push_back(exeText(v.data, ExeText::Quicksave));
        m.savedGameFiles.push_back(kQuickSave);
    }
    for (int slot = 0; slot < kSaveSlots; slot++)
        if (readSaveGame(saveSlotName(slot), g)) {
            m.savedGames.push_back(g.label.empty() ? saveSlotName(slot) : g.label);
            m.savedGameFiles.push_back(saveSlotName(slot));
        }
    m.loadHeader = exeText(v.data, m.savedGames.empty() ? ExeText::NoSavegames : ExeText::SelectSavegame);
    openMenu(v, MenuScreen::LoadList, kSavedGame);
}

// The volume of an option (0..127)
int& volumeOf(GameSettings& s, int item)
{
    return item == kMusicVolume ? s.musicVolume : item == kDialogueVolume ? s.dialogueVolume : s.effectsVolume;
}

// A key of the menu pressed: the game's arrows choose, its use key or Enter
// confirm, Esc goes back. Sounds of menu2's bank (FUN_0047b7d1): 2 the wheel
// turns, 1 back, 3 confirming, 4 a volume changed. False to quit the program
// The keys of the game's pause (FUN_0045b4ed, FUN_00459f51, FUN_0045ac32,
// FUN_0045997e; the sounds of menu\ingame2: 3 moving, 0 accepted, 2 not
// possible, 4 back, 1 done): up and down choose (round), Enter accepts, Esc
// goes back (on the main screen, ours: back to the game; the game only
// sounds), left and right change a volume by 16. False to quit the program
bool pauseKey(Viewer& v, int code, bool accept, bool back, bool up, bool down, bool left, bool right)
{
    TitleMenu& m = v.menu;
    PauseMenu& p = m.pause;
    const char* const sounds = "menu\\ingame2.";
    if (p.target != p.screen || p.panel < 640 - 128)
        return true;  // changing screen
    // Controller Setup waiting for a key: the key pressed is the action's
    if (p.waitingKey) {
        if (code == -1 && !back)
            return true;
        p.waitingKey = false;
        const bool given = !back && giveKey(v, p.chosen, code);
        playMenuSound(v, sounds, given ? 1 : 2);
        if (given)
            keysChanged(v);
        return true;
    }
    if (p.screen == PauseScreen::Controls && (left || right)) {
        // Ours: the keyboard's page or the pad's
        m.padPage = !m.padPage;
        p.chosen = 0;
        playMenuSound(v, sounds, 3);
        return true;
    }
    const int rows = pauseRows(m);
    if (up || down) {
        p.chosen = (p.chosen + (down ? 1 : rows - 1)) % std::max(rows, 1);
        playMenuSound(v, sounds, 3);
        return true;
    }
    if (p.screen == PauseScreen::Video && p.chosen < 8 && (left || right)) {
        playMenuSound(v, sounds, 3);
        changeVideoSetting(v, p.chosen, left ? -1 : 1);
        return true;
    }
    if (p.screen == PauseScreen::Options && p.chosen < 3 && (left || right)) {
        static const int items[3] = { kEffectsVolume, kMusicVolume, kDialogueVolume };
        int& volume = volumeOf(v.settings, items[p.chosen]);
        const int changed = std::clamp(volume + (right ? 16 : -16), 0, 127);
        if (changed == volume)
            playMenuSound(v, sounds, 2);
        else {
            volume = changed;
            applySoundSettings(v.settings);
            saveSettings(v.settings);
            playMenuSound(v, sounds, 3);
        }
        return true;
    }
    if (back) {
        if (p.screen == PauseScreen::Main) {
            // Ours: back to the game, as Resume Game (the game only sounds 2)
            playMenuSound(v, sounds, 4);
            p.open = false;
            showMenuScreen(v, MenuScreen::Playing);
        } else {
            playMenuSound(v, sounds, 4);
            p.target = p.screen == PauseScreen::Controls || p.screen == PauseScreen::Video ? PauseScreen::Options
                                                                                         : PauseScreen::Main;
            p.header = pauseText(m, p.target == PauseScreen::Options ? 0x15 : 5);
        }
        return true;
    }
    if (!accept)
        return true;
    const int chosen = p.chosen;
    switch (p.screen) {
    case PauseScreen::Main:
        playMenuSound(v, sounds, 0);
        if (chosen == 0) {
            // Resume Game: back to the game (FUN_00459854)
            p.open = false;
            showMenuScreen(v, MenuScreen::Playing);
        } else {
            p.header = chosen == 1 ? pauseText(m, 0x13) : pauseText(m, 0x15);
            p.target = chosen == 1 ? PauseScreen::Quit : PauseScreen::Options;
        }
        break;
    case PauseScreen::Options:
        playMenuSound(v, sounds, 0);
        if (chosen == 3) {
            p.header = m.controlNames.empty() ? std::string() : m.controlNames[0];
            p.target = PauseScreen::Controls;
            m.padPage = false;
        } else if (chosen == 4) {
            p.header = latin1Upper(ownText(m.language, OwnText::Video));
            p.target = PauseScreen::Video;
        } else if (chosen == 5) {
            p.header = pauseText(m, 5);
            p.target = PauseScreen::Main;
        }
        break;
    case PauseScreen::Video:
        if (chosen < 8) {
            playMenuSound(v, sounds, 3);
            changeVideoSetting(v, chosen, 1);
        } else {
            playMenuSound(v, sounds, 4);
            p.header = pauseText(m, 0x15);
            p.target = PauseScreen::Options;
        }
        break;
    case PauseScreen::Quit:
        playMenuSound(v, sounds, 0);
        if (chosen == 0) {
            p.header = pauseText(m, 5);
            p.target = PauseScreen::Main;
        } else {
            // Yes: the game ends, back to the title
            p.open = false;
            goToTitle(v);
        }
        break;
    case PauseScreen::Controls:
        if (m.padPage && chosen < kPadPageRows) {
            // Ours: a button of the pad waits for the one that takes its action
            startPadCapture(v, chosen);
            playMenuSound(v, sounds, 0);
        } else if (m.padPage && chosen == kPadPageRows) {
            changePadButton(v, chosen);  // Restore Defaults: ours
            playMenuSound(v, sounds, 1);
        } else if (m.padPage) {
            playMenuSound(v, sounds, 4);
            p.header = pauseText(m, 0x15);
            p.target = PauseScreen::Options;
        } else if (chosen < kGameActions) {
            playMenuSound(v, sounds, 0);
            p.waitingKey = true;  // "???" until a key
        } else if (chosen == kGameActions) {
            // Restore Defaults (FUN_0048c1bf)
            v.settings.controls = defaultGameControls();
            keysChanged(v);
            playMenuSound(v, sounds, 1);
        } else {
            playMenuSound(v, sounds, 4);
            p.header = pauseText(m, 0x15);
            p.target = PauseScreen::Options;
        }
        break;
    }
    return true;
}

// The menu shows the video settings as they are
void showVideoSettings(Viewer& v)
{
    v.menu.frameRate = v.settings.frameRate;
    v.menu.verticalSync = v.settings.verticalSync;
    v.menu.fullscreen = v.settings.fullscreen;
    v.menu.antialiasing = v.settings.antialiasing;
    v.menu.softShadows = v.settings.softShadows;
    v.menu.widescreen = v.settings.widescreen;
    v.menu.renderer = rendererChoiceName(v.settings.renderer);
    // The same in both modes: the window 4:3 (16:9) at the height, the whole
    // screen that height at its shape
    int width = 0, height = 0;
    if (!resolutionSize(v.settings, width, height))
        windowPixelSize(width, height);
    const std::string size = std::to_string(width) + " x " + std::to_string(height);
    v.menu.resolution = v.settings.resolution <= 0 ? ownText(v.menu.language, OwnText::Screen) + " (" + size + ")" : size;
}

// Stops bgfx and starts it again with that graphics API (Video, F2); the
// background is given again. If it cannot start, back to the system's first
// (Direct3D 11, Vulkan on Linux). Kept
void switchRenderer(Viewer& v, RendererChoice choice)
{
    shutdownRenderer();
    int width, height;
    windowPixelSize(width, height);
    if (!initRenderer(choice, width, height)) {
        showErrorMessage(kTitle, std::string(rendererChoiceName(choice)) + " could not be started; back to "
                                     + rendererChoiceName(defaultRendererChoice()) + ".");
        shutdownRenderer();
        choice = defaultRendererChoice();
        initRenderer(choice, width, height);
    }
    playLogLine(std::string("renderer ") + rendererName());
    v.settings.renderer = choice;
    saveSettings(v.settings);
    showCamera(v);
}

// Video (ours), in the rows' order: fullscreen or a window (which 0), the
// resolution (1: a height for both, see GameSettings), the edges smoothed (2), soft or original shadows (3), the frame
// rate (4) to the next or the one before (step), the vertical sync on or off
// (5), the graphics API (6); kept and used at once
void changeVideoSetting(Viewer& v, int which, int step)
{
    if (which == 0) {
        v.settings.fullscreen = !v.settings.fullscreen;
        applyDisplaySettings(v.settings);
    } else if (which == 1) {
        v.settings.resolution = nextResolution(v.settings.resolution, step);
        if (!v.settings.fullscreen)
            applyDisplaySettings(v.settings);
    } else if (which == 2) {
        v.settings.widescreen = !v.settings.widescreen;
        if (!v.settings.fullscreen)
            applyDisplaySettings(v.settings);  // the window takes the new shape
    }    else if (which == 3)
        v.settings.antialiasing = nextAntialiasing(v.settings.antialiasing, step);
    else if (which == 4)
        v.settings.softShadows = !v.settings.softShadows;
    else if (which == 5)
        v.settings.frameRate = nextFrameRate(v.settings.frameRate, step);
    else if (which == 6)
        v.settings.verticalSync = !v.settings.verticalSync;
    else
        switchRenderer(v, step < 0 ? previousRendererChoice(v.settings.renderer) : nextRendererChoice(v.settings.renderer));
    showVideoSettings(v);
    applyVideoSettings(v.settings);
    saveSettings(v.settings);
}

// Ours (Video's 16:9): how this frame fills a window wider than 4:3. The
// scene while playing: enlarged to the width of the window, the hero's middle
// (and a little of where the flashlight looks) kept in a band in the middle of
// what is seen: the view goes after them gently when they leave it, and jumps
// at a change of camera. A picture on the whole screen (the inventory, books,
// puzzles, the map over the scene): 4:3 with itself blurred at the sides.
// The videos enlarged as the scene. The title's menus: 4:3 as the game
enum class WideFrame { Scene, Picture, Menu, Movie };
void showWideView(Viewer& v, WideFrame frame, float milliseconds)
{
    if (!v.settings.widescreen) {
        setWideView(WideView::Off);
        return;
    }
    // A video (640 x 320 between its black bands): enlarged as the scene, all
    // of it seen; one taller than what is seen stays 4:3
    if (frame == WideFrame::Movie) {
        if (v.movieHeight > 0 && v.movieHeight <= 360)
            setWideView(WideView::Zoomed, 240.0f);
        else
            setWideView(v.pictureShown ? WideView::Sides : WideView::Off);
        return;
    }
    if (frame != WideFrame::Scene || !v.pictureIsCamera || !v.sceneShown) {
        setWideView(frame != WideFrame::Menu && v.pictureShown ? WideView::Sides : WideView::Off);
        return;
    }
    // The rows of the picture where the hero's middle and the beam's end are
    auto row = [&](const float world[3], float& y) {
        float c[3], x;
        worldToCamera(v.scene, world, c);
        if (c[1] <= 1.0f)
            return false;
        projectToPicture(v.scene, c, x, y);
        return true;
    };
    float target = v.wideCenter >= 0.0f ? v.wideCenter : 240.0f;
    const float middle[3] = { v.mover.x, v.mover.y, v.mover.z + kWideHeroMiddle };
    float heroRow = 0.0f;
    if (row(middle, heroRow)) {
        target = heroRow;
        float beamRow = 0.0f;
        const float end[3] = { v.beamPlace[0] + v.beamAim[0] * kWideBeamLook, v.beamPlace[1] + v.beamAim[1] * kWideBeamLook,
                               v.beamPlace[2] + v.beamAim[2] * kWideBeamLook };
        if (v.beamOn && row(end, beamRow))
            target += (std::clamp(beamRow, -240.0f, 720.0f) - heroRow) * kWideBeamShare;
    }
    // The whole hero inside what is seen: the rows the window shows of the
    // picture enlarged (360 of the 480 at 16:9 and wider), a margin above the
    // head and under the feet
    int width = 0, height = 0;
    windowPixelSize(width, height);
    const float shown = width > 0 && height > 0
                            ? std::min(480.0f, 480.0f * (4.0f / 3.0f) / std::min(float(width) / float(height), 16.0f / 9.0f))
                            : 480.0f;
    const float half = 0.5f * shown;
    const float head[3] = { v.mover.x, v.mover.y, v.mover.z + kWideHeroHead };
    const float feet[3] = { v.mover.x, v.mover.y, v.mover.z };
    float headRow = 0.0f, feetRow = 0.0f;
    if (row(head, headRow) && row(feet, feetRow)) {
        const float top = std::min(headRow, feetRow) - kWideMargin, bottom = std::max(headRow, feetRow) + kWideMargin;
        if (bottom - top <= shown)
            target = std::clamp(target, bottom - half, top + half);
        else
            target = top + half;  // taller than what is seen: the head
    }
    target = std::clamp(target, 0.0f, 480.0f);
    // A scene of the game (its cinema bands): the picture's middle, as the
    // game frames it, at once (sliding there, the bands' edge was seen moving)
    const bool cinema = v.bandsOn;
    if (cinema)
        target = 240.0f;
    const int camera = v.cameras.empty() ? -1 : v.cameras[v.cameraIndex] + 1000 * currentLevel(v);
    if (v.wideCenter < 0.0f || camera != v.wideCamera || cinema) {
        v.wideCenter = target;  // a new camera or a scene: straight there
        v.wideCamera = camera;
    } else {
        // Inside the band: still; outside, after it (most of the way in about
        // half a second)
        const float off = target - v.wideCenter;
        const float beyond = off > kWideBand ? off - kWideBand : off < -kWideBand ? off + kWideBand : 0.0f;
        const float share = 1.0f - std::exp(-milliseconds / kWideFollow);
        v.wideCenter += beyond * share;
        // The hero never out of it: if he is (running, or when a scene gives
        // the game back with the view in the middle), after him quickly but
        // still gently
        if (headRow != feetRow) {
            const float top = std::min(headRow, feetRow) - kWideMargin, bottom = std::max(headRow, feetRow) + kWideMargin;
            if (bottom - top <= shown) {
                const float inside = std::clamp(v.wideCenter, bottom - half, top + half);
                v.wideCenter += (inside - v.wideCenter) * (1.0f - std::exp(-milliseconds / kWideCatch));
            }
        }
    }
    setWideView(WideView::Zoomed, v.wideCenter);
}

// The game ends and the title comes back (FUN_0044d344 with 3)
void goToTitle(Viewer& v)
{
    v.pictureIsCamera = v.pictureShown = false;
    v.music.stopAll();
    stopAllVoices();
    holdVoices(false);
    endScenes(v);
    clearScreenEffects(v);
    v.menu.playing = false;
    openMenu(v, MenuScreen::Title, kTitleNewGame);
}

// The game ended by a script (function 17; the program's loop, FUN_004798c9):
// its end plays the last video (1) and then the title, lost shows the picture
// \DOC\GAMEOVER for 7 seconds, else the title
void endGameAsked(Viewer& v)
{
    const int how = v.endGameAsked;
    if (how < 0)
        return;
    v.endGameAsked = -1;
    if (how == 0) {
        v.music.stopAll();
        stopAllVoices();
        clearScreenEffects(v);
        v.menu.playing = false;
        playMovies(v, { { 1, false } }, Viewer::AfterMovies::Title);
    } else if (how == 1)
        v.gameOver = true;
    else
        goToTitle(v);
}

bool menuKey(Viewer& v, int code, bool confirm, bool back)
{
    const GameControls& game = v.gameKeys;
    TitleMenu& m = v.menu;
    if (m.padCapture >= 0) {
        // Waiting for a button of the pad: Esc gives up, the rest waits
        if (back || code == 0x01) {
            m.padCapture = -1;
            playMenuSound(v, m.screen == MenuScreen::Pause ? "menu\\ingame2." : "menu\\menu2.",
                          m.screen == MenuScreen::Pause ? 4 : 1);
        }
        return true;
    }
    const bool use = confirm || isControl(game, kActionUse, code);
    const bool up = isControl(game, kActionUp, code), down = isControl(game, kActionDown, code);
    const bool left = isControl(game, kActionLeft, code), right = isControl(game, kActionRight, code);
    const char* const sounds = "menu\\menu2.";
    const bool wheel = m.screen == MenuScreen::Title || m.screen == MenuScreen::QuitConfirm
                       || m.screen == MenuScreen::Options || m.screen == MenuScreen::LoadList
                       || m.screen == MenuScreen::Video;
    if (wheel && (up || down)) {
        const int before = m.wheelChosen;
        turnWheel(m, down ? 1 : -1);
        if (m.wheelChosen != before)
            playMenuSound(v, sounds, 2);
        return true;
    }
    if (m.screen == MenuScreen::Title) {
        if (back) {
            playMenuSound(v, sounds, 1);
            if (m.playing)
                showMenuScreen(v, MenuScreen::Playing);
            else
                openMenu(v, MenuScreen::QuitConfirm, kContinuePlaying);  // ours: the game does nothing
        } else if (use) {
            const int item = wheelItem(m);
            playMenuSound(v, sounds, 3);
            if (item == kTitleQuit)
                openMenu(v, MenuScreen::QuitConfirm, kContinuePlaying);  // FUN_0047d2c9
            else if (item == kTitleOptions)
                openMenu(v, MenuScreen::Options, kEffectsVolume);  // FUN_0047cc00
            else if (item == kTitleCredits)
                startCredits(v);
            else if (item == kTitleLoadGame)
                openSavedGames(v);
            else if (item == kTitleNewGame) {
                if (m.playing)
                    showMenuScreen(v, MenuScreen::Playing);  // resume
                else {
                    // The intro first (movie 2), then choosing the hero (FUN_00480ac6)
                    v.music.stop(0);
                    m.cardLetters = -1;
                    showMenuScreen(v, MenuScreen::ChooseHero);
                    playMovies(v, { { 2, true } }, Viewer::AfterMovies::ChooseHero);
                }
            }
        }
    } else if (m.screen == MenuScreen::QuitConfirm) {
        // Confirm Quit ends the program (FUN_0048648b); Continue Playing and
        // back go to the title with Quit chosen
        if (use && wheelItem(m) == kConfirmQuit)
            return false;
        if (back)
            playMenuSound(v, sounds, 1);
        if (use || back)
            openMenu(v, MenuScreen::Title, kTitleQuit);
    } else if (m.screen == MenuScreen::Options) {
        const int item = wheelItem(m);
        if (back) {
            // Back to the title with Options chosen; the settings are kept
            // (FUN_00431abe)
            playMenuSound(v, sounds, 1);
            saveSettings(v.settings);
            openMenu(v, MenuScreen::Title, kTitleOptions);
        } else if (use) {
            playMenuSound(v, sounds, 3);
            if (item == kStereo) {
                // Mono, Stereo L/R, Stereo R/L in turn
                v.settings.stereo = (v.settings.stereo + 1) % 3;
                m.stereo = v.settings.stereo;
                applySoundSettings(v.settings);
                saveSettings(v.settings);
            } else if (item == kVideo) {
                openMenu(v, MenuScreen::Video, kDisplayMode);
            } else if (item == kControllerConfiguration) {
                showControlKeys(v);
                m.controlRow = 0;
                m.waitingKey = false;
                m.padPage = false;
                m.padRow = 0;
                showMenuScreen(v, MenuScreen::Controls);  // FUN_0047d64b
            } else {
                // A volume's bar (FUN_0047e733)
                m.volumeItem = item;
                m.volume = volumeOf(v.settings, item);
                showMenuScreen(v, MenuScreen::Volume);
            }
        }
    } else if (m.screen == MenuScreen::Video) {
        // Ours: use or right the next value, left the one before; back to
        // the options with Video chosen
        const int item = wheelItem(m);
        if (back) {
            playMenuSound(v, sounds, 1);
            openMenu(v, MenuScreen::Options, kVideo);
        } else if (use || left || right) {
            playMenuSound(v, sounds, 3);
            changeVideoSetting(v,
                               item == kDisplayMode   ? 0
                               : item == kResolution    ? 1
                               : item == kAspect        ? 2
                               : item == kAntialiasing  ? 3
                               : item == kSoftShadows   ? 4
                               : item == kFrameRate     ? 5
                               : item == kVerticalSync  ? 6
                                                        : 7,
                               left ? -1 : 1);
        }
    } else if (m.screen == MenuScreen::Volume) {
        // FUN_0047f060: left 8 lower (under 10: 0), right 8 higher (up to 127)
        int volume = m.volume;
        if (left && (volume -= 8) < 10)
            volume = 0;
        if (right && (volume += 8) > 127)
            volume = 127;
        if (volume != m.volume) {
            m.volume = volume;
            volumeOf(v.settings, m.volumeItem) = volume;
            applySoundSettings(v.settings);
            playMenuSound(v, sounds, 4);
        }
        if (back || use) {
            // Back to the options with this volume chosen
            if (back)
                playMenuSound(v, sounds, 1);
            saveSettings(v.settings);
            openMenu(v, MenuScreen::Options, m.volumeItem);
        }
    } else if (m.screen == MenuScreen::Pause) {
        return pauseKey(v, code, use, back, up, down, left, right);
    } else if (m.screen == MenuScreen::Controls) {
        if (m.waitingKey) {
            // The key pressed is the action's (slot 3 of the bank; 4 if not)
            if (code == -1 && !back)
                return true;
            m.waitingKey = false;
            const bool given = !back && giveKey(v, m.controlRow, code);
            playMenuSound(v, sounds, given ? 3 : 4);
            if (given)
                keysChanged(v);
            return true;
        }
        if (left || right) {
            // Ours: the keyboard's page or the pad's
            m.padPage = !m.padPage;
            m.padRow = 0;
            m.controlRow = 0;
            playMenuSound(v, sounds, 2);
        } else if (m.padPage && (up || down)) {
            m.padRow = (m.padRow + (down ? 1 : kPadPageRows)) % (kPadPageRows + 1);
        } else if (m.padPage && use) {
            if (m.padRow < kPadPageRows)
                startPadCapture(v, m.padRow);  // waits for the button that takes its action
            else
                changePadButton(v, m.padRow);  // Restore Defaults: ours
            playMenuSound(v, sounds, 3);
        } else if (up || down) {
            m.controlRow = (m.controlRow + (down ? 1 : kControlRows - 1)) % kControlRows;
        } else if (back) {
            playMenuSound(v, sounds, 1);
            openMenu(v, MenuScreen::Options, kControllerConfiguration);
        } else if (use) {
            if (m.controlRow == kControlRows - 1) {
                // Restore Defaults (FUN_0048c1bf)
                v.settings.controls = defaultGameControls();
                keysChanged(v);
            } else
                m.waitingKey = true;  // "???" until a key is pressed
        }
    } else if (m.screen == MenuScreen::LoadList) {
        // A saved game chosen: it is loaded; back (or no saved game) goes to
        // the title with Load chosen
        if (back || (use && m.savedGames.empty())) {
            if (back)
                playMenuSound(v, sounds, 1);
            openMenu(v, MenuScreen::Title, kTitleLoadGame);
        } else if (use) {
            playMenuSound(v, sounds, 3);
            if (!m.playing)
                v.music.stop(0);
            const size_t chosen = size_t(std::max(wheelItem(m) - kSavedGame, 0));
            if (loadGame(v, chosen < m.savedGameFiles.size() ? m.savedGameFiles[chosen] : std::string(kQuickSave))) {
                m.playing = true;
                showMenuScreen(v, MenuScreen::Playing);
            }
        }
    } else if (m.screen == MenuScreen::Credits) {
        // The use key or back end them (FUN_0047ebbb)
        if (use || back)
            endCredits(v);
    } else if (m.screen == MenuScreen::Inventory) {
        inventoryKey(v, code, confirm, back);
    } else if (m.screen == MenuScreen::Book) {
        bookKey(v, code, confirm, back);
    } else if (m.screen == MenuScreen::ChooseHero && m.leaving >= 0) {
        // Chosen: nothing more until the hero's video (FUN_0047fc4b)
    } else if (m.screen == MenuScreen::ChooseHero) {
        // Left chooses Aline (her picture is on the left), right Carnby (FUN_0047f8b9)
        if ((isControl(game, kActionLeft, code) || isControl(game, kActionRight, code)) && m.hero != (isControl(game, kActionLeft, code) ? 1 : 0)) {
            m.hero = isControl(game, kActionLeft, code) ? 1 : 0;
            m.cardLetters = -1;  // its card comes in again
            playMenuSound(v, "menu\\select2.", 1);  // another hero: slot 1 (FUN_0047f8b9)
        } else if (back) {
            playMenuSound(v, "menu\\select2.", 0);
            openMenu(v, MenuScreen::Title, kTitleNewGame);
            playTitleMusic(v);
        } else if (use) {
            playMenuSound(v, "menu\\select2.", 2);
            playMenuSound(v, "menu\\select2.", 3);
            m.leaving = 0x80;  // the other's picture goes, a flash, then the hero's video
        }
    }
    return true;
}

uint32_t puzzleButtonsHeld(const Viewer& v);
void showQuestion(Viewer& v);
bool useOnText(Viewer& v);

// A frame while a script shows a full-screen picture (functions 8, 63): the
// game stops. Function 8's goes when its time runs out or one of its buttons
// is pressed after being let go (FUN_004a456b); function 63's stays behind
// the message that follows (shown over it, with its keys) and goes with it.
// Then the camera comes back. False if there is none (a game frame)
// Opens the game's map (FUN_00485418): its sound (ingame2's 4), the plans of
// the level the hero is in, the camera's first
void openMap(Viewer& v)
{
    stopPadRumble();  // FUN_0043540e, as readHeroControls opens it
    const int hero = v.character < v.characters.size() && v.characters[v.character].file[0] == 'A' ? 1 : 0;
    if (v.map.hero != hero && !loadMapScreen(v.data, hero, v.menu.inGame, v.map))
        return;
    if (v.levelIndex >= v.levels.size() || v.character >= v.characters.size())
        return;
    const int level = v.levels[v.levelIndex];
    const int camera = v.cameras.empty() ? 0 : v.cameras[v.cameraIndex];
    const bool drawn = openMapScreen(v.map, v.data, level, camera, v.mover.x, v.mover.y, v.mover.heading,
                                     v.scripts.variables());
    playLog(v, "map opened: plan " + std::to_string(v.map.planNumber) + (drawn ? "" : " (none)") + ", "
                   + std::to_string(v.map.plans.size()) + " plans, hero " + (v.map.toScale ? "shown" : "not shown"));
    playMenuSound(v, "menu\\ingame2.", 4);
    setOverlayImage(v.map.atlasWidth, v.map.atlasHeight, v.map.atlas.data(), true);
    v.mapOpening = true;
    v.mapLastFrame = milliseconds();
}

// A frame of the map, if open: the player's keys move it (the arrows), bring
// it nearer or farther (run, inventory), take it back (use), change the
// plan (aim, free look) and close it (map, radio; also Esc, ours). False if
// the map is not open
// Our tools menu (F1, in every build; not the game's): exports every
// background and mask of the game for the player to remake them (shown from
// UserData\Backgrounds and UserData\Masks, customBackgrounds.h). The game waits under it.
// True while it is open
bool toolsFrame(Viewer& v, const std::vector<int>& codes, const std::vector<KeyPress>& keys)
{
    bool toggle = false, choose = false, close = false;
    int step = 0;
    for (KeyPress key : keys) {
        toggle = toggle || key == KeyPress::Tools;
        choose = choose || key == KeyPress::Confirm;
        close = close || key == KeyPress::Quit;
    }
    if (!v.toolsOpen) {
        if (!toggle || !v.menuLoaded)
            return false;
        v.toolsOpen = true;
        v.toolsRow = 0;
        // A click counts when the button is let go after being held in the
        // menu: not on opening it with the mouse already over a button
        v.toolsMouseHeld = mouseButtonHeld(false);
        mousePixelPosition(v.toolsMouseX, v.toolsMouseY);
        if (v.menu.screen == MenuScreen::Playing)
            holdVoices(true);
        return true;
    }
    const GameControls& game = v.gameKeys;
    for (int code : codes) {
        if (isControl(game, kActionUp, code))
            step--;
        else if (isControl(game, kActionDown, code))
            step++;
        else if (isControl(game, kActionUse, code))
            choose = true;
    }
    // What reached the menu (keys, the pad's buttons as keys), in the log
    if (step != 0 || choose || close)
        playLogLine("tools menu: " + std::string(step < 0 ? "up" : step > 0 ? "down" : "") + (choose ? " choose" : "")
                    + (close ? " close" : ""));
    // HD backgrounds, HD textures, lip sync, improved flashlight,
    // anisotropic, film grain, Dreamcast music, boss life bar, export
    // backgrounds, export textures, close
    constexpr int kRows = 11;
    v.toolsRow = (v.toolsRow + step + kRows * 8) % kRows;
    // The mouse: over a button it is the chosen one; let go on it, chosen
    ToolsMenuMouse mouse;
    mousePixelPosition(mouse.x, mouse.y);
    const bool held = mouseButtonHeld(false);
    mouse.clicked = v.toolsMouseHeld && !held;
    v.toolsMouseHeld = held;
    int hovered = -1, clicked = -1;
    const GameLanguage language = v.menu.language;
    const auto text = [&](OwnText t) { return ownTextUtf8(language, t); };
    ToolsMenuView view;
    view.title = text(OwnText::Tools);
    view.subtitle = "Alone in the Dark: The New Nightmare \xE2\x80\x93 Classic Reborn";
    view.section = text(OwnText::BackgroundsSection);
    view.help = text(OwnText::BackgroundsHelp);
    view.buttons = { text(OwnText::HdBackgrounds) + ": " + text(v.settings.hdBackgrounds ? OwnText::On : OwnText::Off),
                     text(OwnText::HdTextures) + ": " + text(v.settings.hdTextures ? OwnText::On : OwnText::Off),
                     text(OwnText::LipSync) + ": " + text(v.settings.lipSync ? OwnText::On : OwnText::Off),
                     text(OwnText::FineFlashlight) + ": " + text(v.settings.fineFlashlight ? OwnText::On : OwnText::Off),
                     text(OwnText::AnisotropicFiltering) + ": "
                         + text(v.settings.anisotropicFiltering ? OwnText::On : OwnText::Off),
                     text(OwnText::FilmGrain) + ": " + text(v.settings.filmGrain ? OwnText::On : OwnText::Off),
                     text(OwnText::DreamcastMusic) + ": " + text(v.settings.dreamcastMusic ? OwnText::On : OwnText::Off),
                     text(OwnText::BossLifeBar) + ": " + text(v.settings.bossLifeBar ? OwnText::On : OwnText::Off),
                     text(OwnText::ExportBackgrounds), text(OwnText::ExportTextures), text(OwnText::Close) };
    view.chosen = v.toolsRow;
    const BackgroundExport& e = v.backgroundExport;
    const TextureExport& te = v.textureExport;
    if (te.running() || (te.finished() && !e.running())) {
        view.progressShown = true;
        view.progressDone = te.finished();
        view.progress = te.filesTotal() > 0 ? float(te.filesDone()) / float(te.filesTotal()) : 0.0f;
        view.progressText = text(te.finished() ? OwnText::ExportDone : OwnText::Exporting) + ": "
                            + std::to_string(te.filesDone()) + " / " + std::to_string(te.filesTotal()) + "  \xE2\x80\xA2  "
                            + std::to_string(te.texturesWritten()) + " PNG";
        if (te.failures() > 0)
            view.progressText += "  \xE2\x80\xA2  " + std::to_string(te.failures()) + " errors";
    } else if (e.running() || e.finished()) {
        view.progressShown = true;
        view.progressDone = e.finished();
        view.progress = e.camerasTotal() > 0 ? float(e.camerasDone()) / float(e.camerasTotal()) : 0.0f;
        view.progressText = text(e.finished() ? OwnText::ExportDone : OwnText::Exporting) + ": "
                            + std::to_string(e.camerasDone()) + " / " + std::to_string(e.camerasTotal()) + "  \xE2\x80\xA2  "
                            + std::to_string(e.filesWritten()) + " PNG";
        if (e.failures() > 0)
            view.progressText += "  \xE2\x80\xA2  " + std::to_string(e.failures()) + " errors";
    }
    view.notes.push_back(text(OwnText::ExportFolder)
                         + " UserData\\Exports\\Backgrounds, UserData\\Exports\\Masks, UserData\\Exports\\Textures");
    view.notes.push_back(text(OwnText::CustomFolder) + " UserData\\Backgrounds, UserData\\Masks, UserData\\Textures");
    view.keys = text(OwnText::ToolsKeys);
    int windowWidth = 0, windowHeight = 0;
    windowPixelSize(windowWidth, windowHeight);
    drawToolsMenu(view, windowWidth, windowHeight, mouse, hovered, clicked);
    // The mouse chooses the button under it only when it moves (or clicks):
    // resting there it took the choice back from the pad and the arrows
    const bool mouseMoved = mouse.x != v.toolsMouseX || mouse.y != v.toolsMouseY;
    v.toolsMouseX = mouse.x;
    v.toolsMouseY = mouse.y;
    if (hovered >= 0 && (mouseMoved || held))
        v.toolsRow = hovered;
    if (clicked >= 0) {
        v.toolsRow = clicked;
        choose = true;
    }
    // The HD backgrounds on or off: kept, and the camera shown again with
    // them or without them
    if (choose && v.toolsRow == 0) {
        v.settings.hdBackgrounds = !v.settings.hdBackgrounds;
        saveSettings(v.settings);
        playLog(v, std::string("HD backgrounds ") + (v.settings.hdBackgrounds ? "on" : "off"));
        showOwnMenuPictures(v.menu, v.settings.hdBackgrounds);
        if (v.shown)
            showCamera(v);
    }
    // The player's textures of the models on or off: kept, and the
    // textures given again
    if (choose && v.toolsRow == 1) {
        v.settings.hdTextures = !v.settings.hdTextures;
        saveSettings(v.settings);
        playLog(v, std::string("HD textures ") + (v.settings.hdTextures ? "on" : "off"));
        showViewerTextures(v);
        v.inventoryTextures = nullptr;
    }
    // The hero's mouth with the voice, on or off
    if (choose && v.toolsRow == 2) {
        v.settings.lipSync = !v.settings.lipSync;
        saveSettings(v.settings);
        playLog(v, std::string("lip sync ") + (v.settings.lipSync ? "on" : "off"));
    }
    // The fine flashlight and the anisotropic filtering, on or off
    if (choose && v.toolsRow >= 3 && v.toolsRow <= 5) {
        bool& on = v.toolsRow == 3   ? v.settings.fineFlashlight
                   : v.toolsRow == 4 ? v.settings.anisotropicFiltering
                                     : v.settings.filmGrain;
        on = !on;
        saveSettings(v.settings);
        applyVideoSettings(v.settings);
        playLog(v, std::string(v.toolsRow == 3   ? "improved flashlight "
                               : v.toolsRow == 4 ? "anisotropic filtering "
                                                 : "film grain ")
                       + (on ? "on" : "off"));
    }
    // The Dreamcast's instruments for the music, or the PC's
    if (choose && v.toolsRow == 6) {
        v.settings.dreamcastMusic = !v.settings.dreamcastMusic;
        saveSettings(v.settings);
        v.music.setDreamcast(v.settings.dreamcastMusic);
        playLog(v, std::string("Dreamcast music ") + (v.settings.dreamcastMusic ? "on" : "off"));
    }
    // The special monsters' life bar, on or off
    if (choose && v.toolsRow == 7) {
        v.settings.bossLifeBar = !v.settings.bossLifeBar;
        saveSettings(v.settings);
        playLog(v, std::string("boss life bar ") + (v.settings.bossLifeBar ? "on" : "off"));
    }
    if (choose && v.toolsRow == 8) {
        v.backgroundExport.start(v.data);
        // And the menus' pictures (a few, at once; ours)
        const std::string menus = userDataFolder() + "\\Exports\\Menus";
        std::error_code error;
        std::filesystem::create_directories(std::filesystem::u8path(menus), error);
        playLog(v, "menu pictures exported: " + std::to_string(exportMenuPictures(v.menu, menus)));
    }
    if (choose && v.toolsRow == 9)
        v.textureExport.start(v.data);
    if (toggle || close || (choose && v.toolsRow == 10)) {
        v.toolsOpen = false;
        hideToolsMenu();
        if (v.menu.screen == MenuScreen::Playing)
            holdVoices(false);
        // The key that closed it is spent here: B or Esc went on to the game
        // and opened its pause (or went back a screen of a menu)
        return true;
    }
    return true;
}

// The pad of a touch screen (Android): over the game, the videos and the
// menus (there a touch away from it is a click), not over our tools menu
void touchFrame(Viewer& v, TouchMode mode)
{
    setTouchMode(mode);
    if (!touchControlsShown()) {
        if (v.touchDrawn && !v.toolsOpen)
            hideToolsMenu();
        v.touchDrawn = false;
        return;
    }
    int width = 0, height = 0;
    windowPixelSize(width, height);
    const std::vector<TouchControl> controls = touchControlsLayout(width, height);
    std::vector<std::string> labels;
    for (const TouchControl& c : controls) {
        const auto own = [&](OwnText t) { return ownTextUtf8(v.menu.language, t); };
        switch (c.id) {
        case TouchControl::Id::A: labels.push_back("A"); break;
        case TouchControl::Id::B: labels.push_back("B"); break;
        case TouchControl::Id::X: labels.push_back("X"); break;
        case TouchControl::Id::Y: labels.push_back("Y"); break;
        case TouchControl::Id::Aim: labels.push_back(own(OwnText::TouchAim)); break;
        case TouchControl::Id::Radio: labels.push_back(own(OwnText::TouchRadio)); break;
        case TouchControl::Id::Map: labels.push_back(own(OwnText::TouchMap)); break;
        case TouchControl::Id::Pause: labels.push_back(own(OwnText::TouchPause)); break;
        case TouchControl::Id::Tools: labels.push_back("F1"); break;
        default: labels.push_back(""); break;
        }
    }
    drawTouchControls(controls, labels, width, height);
    v.touchDrawn = true;
}

bool mapFrame(Viewer& v, const std::vector<int>& codes, const std::vector<KeyPress>& keys)
{
    if (!v.map.open)
        return false;
    const GameControls& game = v.gameKeys;
    MapInput input;
    input.left = controlHeld(game, kActionLeft);
    input.right = controlHeld(game, kActionRight);
    input.up = controlHeld(game, kActionUp);
    input.down = controlHeld(game, kActionDown);
    input.nearer = controlHeld(game, kActionRun);
    input.farther = controlHeld(game, kActionInventory);
    for (int code : codes) {
        input.next = input.next || isControl(game, kActionAim, code);
        input.previous = input.previous || isControl(game, kActionFreeLook, code);
        input.reset = input.reset || isControl(game, kActionUse, code);
        input.close = input.close || isControl(game, kActionMap, code) || isControl(game, kActionRadio, code);
    }
    for (KeyPress key : keys)
        input.close = input.close || key == KeyPress::Quit;
    const uint64_t now = milliseconds();
    const float elapsed = float(std::min<uint64_t>(now - v.mapLastFrame, 100));
    v.mapLastFrame = now;
    const MapEvents events = stepMapScreen(v.map, v.data, input, v.mapOpening ? 0.0f : elapsed, v.scripts.variables());
    v.mapOpening = false;
    const char* bank = v.map.hero == 1 ? "int\\map1." : "int\\map2.";
    for (int slot : events.sounds)
        playMenuSound(v, bank, slot);
    // Its sound goes round while the plan moves (slot 6)
    if (events.moving && v.mapMovingVoice < 0) {
        const std::vector<int> samples = bankSamples(v, bank);
        if (samples.size() > 6)
            v.mapMovingVoice = playSampleAt(v, samples[6], nullptr, 60, 0, true);
    } else if ((!events.moving || events.closed || v.map.closing) && v.mapMovingVoice >= 0) {
        stopVoice(v.mapMovingVoice);
        v.mapMovingVoice = -1;
    }
    if (events.closed) {
        setOverlayShapes({});
        playLog(v, "map closed");
        showMenuScreen(v, MenuScreen::Playing);
        showCamera(v);
        return false;
    }
    hideScene();
    setOverlayShapes(mapShapes(v.map, v.scripts.state().levels, v.scripts.variables()));
    setOverlay(mapRects(v.map));
    return true;
}

bool documentFrame(Viewer& v, const std::vector<int>& codes, const std::vector<KeyPress>& keys)
{
    const LevelScripts::Document* document = v.scripts.document();
    if (!document) {
        if (!v.documentShown.empty()) {
            v.documentShown.clear();
            showCamera(v);  // the picture of the camera, its mesh and light back
        }
        return false;
    }
    if (v.documentShown != document->name) {
        DocumentPicture picture;
        if (!loadDocumentPicture(v.data, document->name, picture)) {
            v.scripts.closeDocument();  // missing: as if seen
            return false;
        }
        setPictures(picture.width, picture.height, picture.rgba.data(), picture.rgba.data());
        v.pictureIsCamera = false, v.pictureShown = true;
        setForegroundMesh({}, {}, 0, 0, 0, nullptr);
        setModel({}, {});
        setLight(1.0f);
        setFlashlight(false, std::array<float, 3>{}.data(), std::array<float, 3>{}.data(), kFlashlightReach);
        setOverlay({});
        v.documentShown = document->name;
        v.documentSince = milliseconds();
        v.documentLetGo = false;
        v.documentHadText = false;
        v.useBlocked = true;
    }
    const uint32_t held = puzzleButtonsHeld(v);
    if (document->held) {
        // Function 63's: the message that follows is shown over it, and
        // closing that one lets the picture go
        const bool text = v.scripts.message() || v.scripts.question();
        if (text) {
            v.documentHadText = true;
            const LevelScripts::Question* question = v.scripts.question();
            for (int code : codes) {
                if (isControl(v.gameKeys, kActionUse, code))
                    useOnText(v);
                else if (question && (isControl(v.gameKeys, kActionLeft, code) || isControl(v.gameKeys, kActionRight, code))) {
                    const int n = int(question->answers.size());
                    if (n > 0)
                        v.chosenAnswer = (v.chosenAnswer + (isControl(v.gameKeys, kActionRight, code) ? 1 : n - 1)) % n;
                }
            }
            for (KeyPress key : keys)
                if (key == KeyPress::Confirm)
                    useOnText(v);
            if (v.scripts.message() || v.scripts.question()) {
                showQuestion(v);
                return true;
            }
        }
        setOverlay({});
        // Without a message (or once it is closed): the use button, once let go
        if (v.documentHadText || (v.documentLetGo && (held & kPuzzleUse) != 0))
            v.scripts.closeDocument();
        v.documentLetGo = v.documentLetGo || (held & kPuzzleUse) == 0;
        return true;
    }
    bool close = document->milliseconds >= 0 && milliseconds() - v.documentSince >= uint64_t(document->milliseconds);
    if (v.documentLetGo && (held & document->buttons) != 0)
        close = true;
    v.documentLetGo = v.documentLetGo || (held & document->buttons) == 0;
    if (close)
        v.scripts.closeDocument();
    return true;
}

// The buttons of a puzzle screen held now (FUN_004a3eea): the game's keys
// as the pad's bits, turned by the table of FUN_004a3c6f; use and Enter also
// accept, the flashlight, Esc and the inventory, map, radio and free look
// keys also go back
uint32_t puzzleButtonsHeld(const Viewer& v)
{
    const GameControls& game = v.gameKeys;
    uint32_t held = 0;
    held |= controlHeld(game, kActionRight) ? kPuzzleRight : 0u;
    held |= controlHeld(game, kActionLeft) ? kPuzzleLeft : 0u;
    held |= controlHeld(game, kActionUp) ? kPuzzleUp : 0u;
    held |= controlHeld(game, kActionDown) ? kPuzzleDown : 0u;
    held |= controlHeld(game, kActionUse) ? kPuzzleUse | kPuzzleAccept : 0u;
    held |= controlHeld(game, kActionRun) ? kPuzzleRun : 0u;
    held |= controlHeld(game, kActionFlashlight) ? kPuzzleFlashlight | kPuzzleCancel : 0u;
    held |= keyHeld(0x1C) ? kPuzzleEnter | kPuzzleAccept : 0u;  // Enter
    const bool back = keyHeld(0x01) || controlHeld(game, kActionInventory) || controlHeld(game, kActionMap)
                      || controlHeld(game, kActionRadio) || controlHeld(game, kActionFreeLook);
    held |= back ? kPuzzleCancel : 0u;
    // Ours: Esc and the pad's B (as in our menus) leave the screen too. Every
    // screen of the game leaves with the flashlight's button (0x80; none
    // reads the run button, B's in the game)
    if (keyHeld(0x01) || padHeld(PadButton::East))
        held |= kPuzzleFlashlight | kPuzzleCancel;
    return held;
}

// The 3D objects of a puzzle screen (the wheels of a lock...), over its
// pictures: each one a model of the file's bank where the screen puts and
// turns it, seen from its camera (FUN_0046f0e7: its angle of view the
// game's 2 atan(240 / (2 x value)), FUN_004139b4) and lit by its light
// (FUN_0046eb00: a point of its colour)
void showPuzzleObjects(Viewer& v)
{
    const PuzzleScreen& s = v.puzzle.screen;
    if (s.objects.empty() || v.puzzle.models.empty() || s.cameras.empty()) {
        setModel({}, {});
        return;
    }
    if (v.inventoryTextures != &v.puzzle.models.front()) {
        std::vector<const ModelTexture*> textures;
        for (const SkeletonModel& model : v.puzzle.models)
            for (const ModelTexture& texture : model.textures)
                textures.push_back(&texture);
        setModelTextures(modelImages(textures, v.settings.hdTextures));
        v.inventoryTextures = &v.puzzle.models.front();
    }
    const PuzzleCamera& camera = s.cameras.front();
    const float fov = 2.0f * std::atan(240.0f / (2.0f * float(std::max(camera.focal, 1))));
    setCameraFocal(320.0f / std::tan(fov / 2));
    constexpr float kDegrees = 3.14159265f / 180.0f;
    const float cameraAngles[3] = { camera.angles[0] * kDegrees, camera.angles[1] * kDegrees, camera.angles[2] * kDegrees };
    float cameraTurn[9];
    turnByAngles(cameraAngles, cameraTurn);
    // Camera space from the world: the camera's turn backwards
    auto toCamera = [&](const float p[3], float out[3]) {
        for (int i = 0; i < 3; i++)
            out[i] = cameraTurn[i] * p[0] + cameraTurn[3 + i] * p[1] + cameraTurn[6 + i] * p[2];
    };
    float light[3] = {}, lightColour[3] = { 1, 1, 1 };
    if (!s.lights.empty()) {
        const float d[3] = { s.lights.front().place[0] - camera.place[0], s.lights.front().place[1] - camera.place[1],
                             s.lights.front().place[2] - camera.place[2] };
        toCamera(d, light);
        for (int i = 0; i < 3; i++)
            lightColour[i] = float((s.lights.front().colour >> (8 * i)) & 0xFF) / 255.0f;
    }
    std::vector<ModelPoint> points;
    std::vector<ModelPart> parts;
    for (const PuzzleObject& o : s.objects) {
        if (o.model < 0 || size_t(o.model) >= v.puzzle.models.size())
            continue;
        const SkeletonModel& model = v.puzzle.models[size_t(o.model)];
        int firstTexture = 0;
        for (int k = 0; k < o.model; k++)
            firstTexture += int(v.puzzle.models[size_t(k)].textures.size());
        // Turned about z, then y, then x (FUN_0041f891): x last, about the
        // world's x (a wheel rolls on it)
        const float cx = std::cos(o.angles[0] * kDegrees), sx = std::sin(o.angles[0] * kDegrees);
        const float cy = std::cos(o.angles[1] * kDegrees), sy = std::sin(o.angles[1] * kDegrees);
        const float cz = std::cos(o.angles[2] * kDegrees), sz = std::sin(o.angles[2] * kDegrees);
        // Rx * Ry * Rz
        const float turn[9] = { cy * cz,                -cy * sz,                sy,
                                sx * sy * cz + cx * sz, -sx * sy * sz + cx * cz, -sx * cy,
                                -cx * sy * cz + sx * sz, cx * sy * sz + sx * cz, cx * cy };
        const uint32_t first = uint32_t(points.size());
        for (const ModelVertex& p : model.vertices) {
            float world[3], normal[3], place[3], facing[3];
            const float q[3] = { p.x, p.y, p.z }, n[3] = { p.nx, p.ny, p.nz };
            for (int i = 0; i < 3; i++) {
                world[i] = turn[3 * i] * q[0] + turn[3 * i + 1] * q[1] + turn[3 * i + 2] * q[2] + o.place[i] - camera.place[i];
                normal[i] = turn[3 * i] * n[0] + turn[3 * i + 1] * n[1] + turn[3 * i + 2] * n[2];
            }
            toCamera(world, place);
            toCamera(normal, facing);
            const float d[3] = { light[0] - place[0], light[1] - place[1], light[2] - place[2] };
            const float length = std::max(std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), 1e-3f);
            const float lit = std::max((facing[0] * d[0] + facing[1] * d[1] + facing[2] * d[2]) / length, 0.0f);
            points.push_back({ place[0], place[1], place[2], facing[0], facing[1], facing[2], p.u, p.v,
                               lightColour[0] * lit, lightColour[1] * lit, lightColour[2] * lit });
        }
        for (const ModelMaterial& material : model.materials) {
            ModelPart part{ material.texture < 0 ? -1 : material.texture + firstTexture, material.triangles };
            part.bothSides = (material.flags & 0x01) != 0;
            for (uint32_t& index : part.triangles)
                index += first;
            parts.push_back(std::move(part));
        }
    }
    const float ambient[3] = { 0, 0, 0 };
    setModelLight(ambient);
    setModel(points, parts);
}

// A frame while a script shows a puzzle screen (FUN_00473a1a): the game
// stops; the screen's scripts read the buttons and draw it until one gives
// its result. Then the camera comes back. False if there is none
bool puzzleFrame(Viewer& v)
{
    const LevelScripts::Puzzle* asked = v.scripts.puzzle();
    LevelScripts::Puzzle document;  // the inventory's (the dictaphone), with 0
    const bool fromInventory = !asked && !v.inventoryPuzzle.empty();
    if (fromInventory) {
        document.name = v.inventoryPuzzle;
        asked = &document;
    }
    if (!asked) {
        if (v.puzzleShown) {
            v.puzzleShown = false;
            v.puzzle.models.clear();
            v.inventoryTextures = nullptr;
            showViewerTextures(v);
            showCamera(v);
        }
        return false;
    }
    if (!v.puzzleShown) {
        if (!openPuzzleView(v.data, asked->name, asked->value, asked->secondValue, v.puzzle)) {
            std::fprintf(stderr, "Puzzle screen %s could not be read\n", asked->name.c_str());
            if (fromInventory) {
                playLog(v, "puzzle screen " + asked->name + " not shown: file not read");
                v.inventoryPuzzle.clear();
                backToInventory(v);
                inventorySound(v, 2);
                return true;
            }
            v.scripts.closePuzzle(asked->value, asked->secondValue);  // missing: as if left as it was
            return false;
        }
        v.puzzleShown = true;
        playLog(v, "puzzle screen " + asked->name + " shown");
        v.puzzleLast = milliseconds();
        v.puzzleHeld = puzzleButtonsHeld(v);  // what is held already does not count as pressed
        setForegroundMesh({}, {}, 0, 0, 0, nullptr);
        setModel({}, {});
        setShadows({}, 0);
        setShadowVolumes({});
        setGlowQuads({});
        setLight(1.0f);
        setFlashlight(false, std::array<float, 3>{}.data(), std::array<float, 3>{}.data(), kFlashlightReach);
        setOverlay({});
    }
    PuzzleScreen& screen = v.puzzle.screen;
    const uint64_t now = milliseconds();
    const int elapsed = int(std::min<uint64_t>(now - v.puzzleLast, 100));
    v.puzzleLast = now;
    const uint32_t held = puzzleButtonsHeld(v);
    const uint32_t pressed = held & ~v.puzzleHeld;
    v.puzzleHeld = held;
    screen.voicePlaying = v.voiceHandle >= 0 && voicePlaying(v.voiceHandle);
    screen.step(pressed, held, elapsed);
    // Its sounds: the game plays them from bank 2, which the screen's file
    // does not fill (no entry for it in the game's table, FUN_0049bc7b): the
    // inventory's, read last into that bank, sound (choosing, done, cannot...)
    for (int slot : screen.sounds)
        playMenuSound(v, v.inventory.hero == 1 ? "int\\invent1." : "int\\invent2.", slot);
    screen.sounds.clear();
    if (screen.voice >= 0)
        playXaVoice(v, screen.voice);
    screen.voice = -1;
    if (screen.stopVoice && v.voiceHandle >= 0)
        stopVoice(v.voiceHandle);
    screen.stopVoice = false;
    for (int missing : screen.missing)
        std::fprintf(stderr, "Puzzle screen %s: function %d not done\n", v.puzzle.name.c_str(), missing);
    screen.missing.clear();
    if (screen.done()) {
        screen.close();
        if (fromInventory) {
            // Back to the inventory (FUN_004438e5 with 0x104)
            v.inventoryPuzzle.clear();
            v.puzzleShown = false;
            v.puzzle.models.clear();
            backToInventory(v);
            return true;
        }
        v.scripts.closePuzzle(screen.result(), screen.secondResult());
        v.useBlocked = true;
        // The script goes on at once, as function 104 returns into it
        // (FUN_00473a1a): if it opens another screen (the telescope's
        // zooms of level 29, one screen each), that one comes next, with no
        // frame of the camera in between
        v.scripts.runFrame(0.0f);
        if (v.scripts.puzzle()) {
            v.puzzleShown = false;
            v.puzzle.models.clear();
        }
        return true;
    }
    drawPuzzleView(v.puzzle, v.puzzlePicture);
    setPictures(640, 480, v.puzzlePicture.data(), v.puzzlePicture.data());
    v.pictureIsCamera = false, v.pictureShown = true;
    showPuzzleObjects(v);
    return true;
}

// Starts the next video of the queue (one that cannot be read is passed)
bool startNextMovie(Viewer& v)
{
    while (!v.movieQueue.empty()) {
        const auto found = v.movies.find(v.movieQueue.front().first);
        if (found != v.movies.end()
            && openVideo((std::filesystem::path(v.data) / "movies" / (found->second + ".bik")).string())) {
            v.moviePlaying = true;
            v.movieSince = milliseconds();
            v.movieFrame.assign(size_t(640) * 480, 0xFF000000u);
            v.movieHeight = 0;
            setPictures(640, 480, v.movieFrame.data(), v.movieFrame.data());
            v.pictureIsCamera = false, v.pictureShown = true;
            setForegroundMesh({}, {}, 0, 0, 0, nullptr);
            setModel({}, {});
            setLight(1.0f);
            setFlashlight(false, std::array<float, 3>{}.data(), std::array<float, 3>{}.data(), kFlashlightReach);
            setOverlay({});
            setGlows({});
            // A video of the game's scripts: its sounds and music wait and go
            // on after it (FUN_0049dc40: FUN_0049972e with 0, then as it was);
            // the others (title, intro, the heroes') end the music and the
            // looping sounds, and the rest play to their end over the video
            // (FUN_0049bbdd): the voice "Alone in the Dark" of choosing the
            // hero (5204_a, 5.7 s) goes on into the hero's video
            if (v.afterMovies == Viewer::AfterMovies::Script)
                pauseVoices(true);
            else {
                v.music.stopAll();
                stopLoopingVoices();
            }
            return true;
        }
        v.movieQueue.erase(v.movieQueue.begin());
    }
    return false;
}

// Plays videos in turn, then what comes after them
void playMovies(Viewer& v, std::vector<std::pair<int, bool>> movies, Viewer::AfterMovies after)
{
    v.movieQueue = std::move(movies);
    v.afterMovies = after;
    v.moviePlaying = false;
}

// A frame while a video plays (FUN_004811cf): its picture in the middle of
// the screen (640 x 320 between black bands); the use key, Enter or a click
// skip it if it may be skipped, Esc any. When the queue is over, what comes
// after. False if no video plays (a frame of the menu or the game)
bool movieFrame(Viewer& v, const std::vector<int>& codes, const std::vector<KeyPress>& keys)
{
    if (v.movieQueue.empty()) {
        if (v.scripts.movie() >= 0) {  // a script asks for one (function 42)
            v.movieQueue.push_back({ v.scripts.movie(), true });
            v.afterMovies = Viewer::AfterMovies::Script;
        } else
            return false;
    }
    if (!v.moviePlaying && !startNextMovie(v)) {
        if (v.afterMovies == Viewer::AfterMovies::Script)
            v.scripts.closeMovie();
        return false;
    }
    // Nothing of the menu or the scene over the video: the title's logo, the
    // glows, the hero and its shadow, the camera's foreground, the bands...
    setGlows({});
    setGlowQuads({});
    setShadows({}, 0);
    setShadowVolumes({});
    setModel({}, {});
    setForegroundMesh({}, {}, 0, 0, 0, nullptr);
    setOverlay({});
    setCinemaBands(0);
    setSceneFade(0, 0);
    setSceneShake(0, 0);
    setLight(1.0f);
    int width = 0, height = 0;
    std::vector<uint32_t> picture;
    if (videoPicture(double(milliseconds() - v.movieSince), width, height, picture) && width <= 640 && height <= 480) {
        const int top = (480 - height) / 2, left = (640 - width) / 2;
        v.movieHeight = height;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
                v.movieFrame[size_t(top + y) * 640 + size_t(left + x)] = picture[size_t(y) * size_t(width) + size_t(x)] | 0xFF000000u;
        setPictures(640, 480, v.movieFrame.data(), v.movieFrame.data());
        v.pictureIsCamera = false, v.pictureShown = true;
    }
    bool skip = false;
    if (v.movieQueue.front().second && milliseconds() - v.movieSince > 300) {
        for (int code : codes)
            skip = skip || isControl(v.gameKeys, kActionUse, code);
        for (KeyPress key : keys)
            skip = skip || key == KeyPress::Confirm;
        const bool clicking = mouseButtonHeld(false);
        skip = skip || (clicking && !v.menuClicking);
        v.menuClicking = clicking;
    }
    // Esc skips any of them, also those the game lets play to their end (an
    // improvement of ours)
    for (KeyPress key : keys)
        skip = skip || key == KeyPress::Quit;
    if (!skip && !videoFinished())
        return true;
    closeVideo();
    v.moviePlaying = false;
    v.movieQueue.erase(v.movieQueue.begin());
    if (!v.movieQueue.empty())
        return true;
    // The queue is over
    pauseVoices(false);
    switch (v.afterMovies) {
    case Viewer::AfterMovies::Title:
        openMenu(v, MenuScreen::Title, kTitleNewGame);
        playMenuSound(v, "menu\\menu2.", 0);
        playTitleMusic(v);
        break;
    case Viewer::AfterMovies::ChooseHero:
        v.menu.cardLetters = -1;
        showMenuScreen(v, MenuScreen::ChooseHero);
        break;
    case Viewer::AfterMovies::Script:
        v.scripts.closeMovie();
        showCamera(v);
        showMenuScreen(v, MenuScreen::Playing);
        // This frame is still drawn as a video's (full light, no models):
        // black, so the camera's picture does not flash lit before the scene
        setSceneFade(1.0f, 0.0f);
        v.blackAfterMovie = 4;
        break;
    case Viewer::AfterMovies::NewGame:
        showLoading(v);
        showMenuScreen(v, MenuScreen::Playing);
        startNewGame(v, v.menu.hero);
        break;
    default:
        break;
    }
    v.afterMovies = Viewer::AfterMovies::Nothing;
    v.useBlocked = true;
    return true;
}

} // namespace

// A test that plays its own keys (--test-steps, development builds), so the
// player can go on using the computer: steps parted by spaces, W<ms> wait,
// P<key> press (let go 80 ms later), D<key> hold, U<key> let go, S<name> save
// the next frame to <--test-shots><name>.bmp, Q quit. Keys by SDL's names:
// W, E, Escape, Right, F3...
struct TestSteps {
    std::vector<std::string> steps;
    size_t next = 0;
    uint64_t waitUntil = 0;
    std::vector<std::pair<int, uint64_t>> letGo;  // keys pressed and when they go up
    std::string shots;                            // where the captures go (a path and a start of name)
    bool started = false;
    bool begun = false;  // the game was ready: the steps' clock runs from then

    void start(const std::string& text)
    {
        size_t at = 0;
        while (at < text.size()) {
            const size_t end = std::min(text.find(' ', at), text.size());
            if (end > at)
                steps.push_back(text.substr(at, end - at));
            at = end + 1;
        }
        started = true;
    }
    bool running() const { return started; }

    // A frame: the keys due go up and the steps due run, from the first
    // frame the game is ready (being played, or the title). False to quit
    bool step(uint64_t now, bool ready)
    {
        if (!started || (!begun && !ready))
            return true;
        begun = true;
        for (auto k = letGo.begin(); k != letGo.end();)
            if (now >= k->second) {
                pressTestKey(k->first, false);
                k = letGo.erase(k);
            } else
                ++k;
        while (next < steps.size() && now >= waitUntil) {
            const std::string& s = steps[next++];
            const char kind = s[0];
            const std::string rest = s.substr(1);
            if (kind == 'W')
                waitUntil = now + uint64_t(std::max(std::atoi(rest.c_str()), 0));
            else if (kind == 'S') {
                requestScreenshot(shots + rest + ".bmp");
                waitUntil = now + 150;  // drawn and saved before the next step
            }
            else if (kind == 'Q')
                return false;
            else if (kind == 'P' || kind == 'D' || kind == 'U') {
                const int code = directInputCodeOfName(rest);
                if (code < 0) {
                    playLogLine("test: unknown key " + rest);
                    continue;
                }
                pressTestKey(code, kind != 'U');
                playLogLine("test: " + s + " (code " + std::to_string(code) + ")");
                if (kind == 'P')
                    letGo.push_back({ code, now + 80 });
            }
        }
        return true;
    }
};

// --check-renderer: starts the renderer without the game (coloured bars of
// its own as the picture), draws a second of frames, saves the window's
// picture to UserData/check.bmp and ends. For computers without the game,
// such as the Macs of GitHub a build is checked on. 0 if it drew
int checkRenderer(RendererChoice choice)
{
    int width, height;
    windowPixelSize(width, height);
    if (!initRenderer(choice, width, height)) {
        playLogLine("renderer check: could not start");
        return 1;
    }
    playLogLine(std::string("renderer check: ") + rendererName());
    // Eight bars (0xAABBGGRR), at half brightness in the dark version
    const int pictureWidth = 640, pictureHeight = 480;
    const uint32_t bars[8] = { 0xFFFFFFFF, 0xFF00FFFF, 0xFFFFFF00, 0xFF00FF00,
                               0xFFFF00FF, 0xFF0000FF, 0xFFFF0000, 0xFF000000 };
    std::vector<uint32_t> dark(size_t(pictureWidth) * pictureHeight), lit(dark.size());
    for (int y = 0; y < pictureHeight; y++)
        for (int x = 0; x < pictureWidth; x++) {
            const uint32_t colour = bars[x * 8 / pictureWidth];
            lit[size_t(y) * pictureWidth + x] = colour;
            dark[size_t(y) * pictureWidth + x] = ((colour >> 1) & 0x007F7F7F) | 0xFF000000;
        }
    setPictures(pictureWidth, pictureHeight, dark.data(), lit.data());
    setLight(1.0f);  // the lit version
    showWindow();
    std::vector<KeyPress> keys;
    std::vector<int> codes;
    for (int frame = 0; frame < 60; frame++) {
        pollWindowEvents(keys, codes);
        if (frame == 40)
            requestScreenshot(userDataFolder() + "check.bmp");
        windowPixelSize(width, height);
        drawFrame(width, height);
    }
    shutdownRenderer();
    playLogLine("renderer check: done");
    return 0;
}

int main(int argc, char* argv[])
{
    Viewer viewer;
    RendererChoice renderer = RendererChoice::Auto;
    int startLevel = -1, startCamera = -1;
    int startHero = 0;  // --hero carnby|aline, with --level
    TestSteps testSteps;  // --test-steps, --test-shots
    float startAt[4] = {};
    int startAtGiven = 0;  // how many of x, y, z and the heading (degrees)
    std::string startRadio;  // --radio: a scene of the radio (or cs\) at the start, to test (",N": the script after it)
    std::string recordMusicTo;  // --record-music: the music of a test kept in that WAV
    bool originalKeys = false;
    bool rendererCheck = false;
    std::string language;  // --language: a pack of UserData\Languages (French.language)
#if defined(__ANDROID__)
    // The launcher's screen first; with arguments given to the app (adb:
    // am start ... --es args "...") the game starts at once
    if (argc <= 1) {
        std::string folder;
        if (!launcherMain(folder, language))
            std::_Exit(0);
        viewer.data = folder;
    }
#endif
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--data") == 0 && i + 1 < argc)
            viewer.data = argv[++i];
        else if (std::strcmp(argv[i], "--renderer") == 0 && i + 1 < argc)
            renderer = parseRendererChoice(argv[++i]);
        else if (std::strcmp(argv[i], "--original-keys") == 0)
            originalKeys = true;
        else if (std::strcmp(argv[i], "--language") == 0 && i + 1 < argc)
            language = argv[++i];
        else if (std::strcmp(argv[i], "--check-renderer") == 0)
            rendererCheck = true;
#if NEWNIGHTMARE_DEV_TOOLS
        else if (std::strcmp(argv[i], "--level") == 0 && i + 1 < argc) {
            startLevel = std::atoi(argv[++i]);
            viewer.testTitle = true;
        }
        else if (std::strcmp(argv[i], "--camera") == 0 && i + 1 < argc)
            startCamera = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--hero") == 0 && i + 1 < argc)
            startHero = std::strcmp(argv[++i], "aline") == 0 ? 1 : 0;
        else if (std::strcmp(argv[i], "--at") == 0 && i + 1 < argc)
            startAtGiven = std::sscanf(argv[++i], "%f,%f,%f,%f", &startAt[0], &startAt[1], &startAt[2], &startAt[3]);
        else if (std::strcmp(argv[i], "--radio") == 0 && i + 1 < argc)
            startRadio = argv[++i];
        else if (std::strcmp(argv[i], "--test-steps") == 0 && i + 1 < argc)
            testSteps.start(argv[++i]);
        else if (std::strcmp(argv[i], "--test-shots") == 0 && i + 1 < argc)
            testSteps.shots = argv[++i];
        else if (std::strcmp(argv[i], "--record-music") == 0 && i + 1 < argc)
            recordMusicTo = argv[++i];
#endif
    }

    playLogStart();
    playLogLine(std::string("version ") + NEWNIGHTMARE_VERSION);
    // The player's texture packs (UserData\*.texture)
    openTexturePacks();
    // A test plays its own keys: the player's are left out, nothing is heard
    // and the window takes no focus (the renderer's check too)
    if (testSteps.running() || rendererCheck)
        setTestInput(true);
    if (!openWindow(kTitle, 1280, 960)) {
        std::fprintf(stderr, "SDL: %s\n", lastWindowError().c_str());
        return 1;
    }
    if (rendererCheck) {
        const int result = checkRenderer(renderer);
        closeWindow();
        return result;
    }
    openGamepads();
    openTouchControls();  // Android: the pad on the screen
    // The game's folder: the one given (--data), the one found before, the
    // portable package's (UserData\Game), the program's, GOG's, Steam's; else the
    // player chooses it once. It is kept
    viewer.settings = loadSettings();
    s_padActions = viewer.settings.padActions;
    s_classicStick = viewer.settings.classicStick;
    if (viewer.data.empty()) {
        for (const std::string& folder :
             { viewer.settings.gameFolder, portableGameFolder(), programFolder(), gogGameFolder(), steamGameFolder() })
            if (!folder.empty() && hasGame(folder)) {
                viewer.data = folder;
                break;
            }
        while (viewer.data.empty()) {
            const std::string folder = askForGameFolder("Choose the folder of Alone in the Dark: The New Nightmare");
            if (folder.empty())
                break;
            if (hasGame(folder))
                viewer.data = folder;
            else
                showErrorMessage(kTitle, "Alone in the Dark: The New Nightmare is not in:\n" + folder);
        }
        if (!viewer.data.empty() && viewer.settings.gameFolder != viewer.data) {
            viewer.settings.gameFolder = viewer.data;
            saveSettings(viewer.settings);
        }
    }
    // The game's CDs as images (.iso, .bin and .cue) in its folder: their
    // files are read straight from them
    if (!viewer.data.empty() && openDiscSet(viewer.data)) {
        std::string labels;
        for (const std::string& label : discSetLabels())
            labels += " " + label;
        playLogLine("game CD images:" + labels + " (" + std::to_string(discSetFileCount()) + " files)");
    }
    // Another edition's language (UserData\Languages\<language>.language):
    // its files are read instead of the game's
    if (!language.empty()) {
        const std::filesystem::path pack = std::filesystem::u8path(userDataFolder() + "Languages/" + language + ".language");
        if (openLanguagePack(viewer.data, pack))
            playLogLine("language pack: Languages/" + language + ".language ("
                        + std::to_string(languagePackFileCount()) + " files)");
        else
            playLogLine("language pack not found or not a pack: Languages/" + language + ".language");
    }
    if (!hasGame(viewer.data) || (viewer.levels = levelNumbers(viewer.data)).empty()) {
        showErrorMessage(kTitle, "The game was not found in:\n" + viewer.data
                                     + "\n\nStart it with --data \"<folder of Alone in the Dark: The New Nightmare>\".");
        closeWindow();
        return 1;
    }

    // The graphics API: the one given (--renderer, for this time) or the
    // one chosen in Video; if it cannot start, the system's first
    if (renderer == RendererChoice::Auto)
        renderer = viewer.settings.renderer;
    int width, height;
    windowPixelSize(width, height);
    if (!initRenderer(renderer, width, height)) {
        shutdownRenderer();
        if (renderer == defaultRendererChoice() || !initRenderer(defaultRendererChoice(), width, height)) {
            showErrorMessage(kTitle, "The renderer could not be started.");
            closeWindow();
            return 1;
        }
        viewer.settings.renderer = defaultRendererChoice();
        saveSettings(viewer.settings);
    }
    playLogLine(std::string("renderer ") + rendererName());
    // Start at the level and camera asked for, if they exist
    const auto level = std::find(viewer.levels.begin(), viewer.levels.end(), startLevel);
    if (level != viewer.levels.end())
        viewer.levelIndex = size_t(level - viewer.levels.begin());
    // The player's options (UserData\settings.ini); --original-keys: the
    // game's keys.bin instead of the keys chosen, until the program ends
    viewer.gameKeys = viewer.settings.controls;
    viewer.menu.stereo = viewer.settings.stereo;
    if (originalKeys)
        loadOriginalControls(viewer.data, viewer.gameKeys);
    loadNpcTable(viewer.data, viewer.npcs);
    // Sound always through Windows' default output, at full volume
    if (startAudio())
        loadSoundBanks(viewer.data, viewer.soundBanks);
    applySoundSettings(viewer.settings);
    if (!recordMusicTo.empty())
        recordMusic(recordMusicTo);
    if (testSteps.running()) {
        muteAudio(true);
        viewer.settings.fullscreen = false;  // only for this run: never saved by a test
    }
    applyVideoSettings(viewer.settings);
    applyDisplaySettings(viewer.settings);
    viewer.music.setup(&viewer.soundBanks, [&viewer](const std::string& name) { return sampleNamed(viewer, name); });
    viewer.music.setDreamcast(viewer.settings.dreamcastMusic);
    if (loadGameFont(viewer.data, viewer.font))
        setOverlayImage(viewer.font.width, viewer.font.height, viewer.font.rgba.data());
    // Without a level asked for, the game starts at its title
    viewer.menuLoaded = loadTitleMenu(viewer.data, viewer.menu);
    // The player's own pictures of the menus (ours), with the HD backgrounds
    if (viewer.menuLoaded) {
        const int own = loadOwnMenuPictures(viewer.menu);
        if (own > 0)
            playLog(viewer, "own menu pictures: " + std::to_string(own));
        showOwnMenuPictures(viewer.menu, viewer.settings.hdBackgrounds);
    }
    viewer.menu.controlNames = readControlNames(viewer.data);
    showVideoSettings(viewer);  // after loading the menu, which starts it anew
    viewer.amuletMessages = readAmuletMessages(viewer.data);
    loadBulletPictures(viewer);
    {
        std::vector<SkeletonModel> logo;
        if (loadBankModels(viewer.data, "menu/menu2", logo) && !logo.empty()) {
            viewer.titleLogo = std::move(logo[0]);
            viewer.titleLogoLoaded = true;
        }
    }
    loadCharacter(viewer, "Carnby", "Carnby01", "carnby");
    loadCharacter(viewer, "Aline", "Aline01", "aline");
    viewer.character = size_t(startHero);
    showViewerTextures(viewer);
    changeLevel(viewer, 0);
    const auto camera = std::find(viewer.cameras.begin(), viewer.cameras.end(), startCamera);
    if (camera != viewer.cameras.end())
        viewer.cameraIndex = size_t(camera - viewer.cameras.begin());
    showCamera(viewer);
    loadLogic(viewer);
    setHeroRadio(viewer);
    placeCharacterAtStart(viewer, camera != viewer.cameras.end());  // a camera asked for stays
    if (startAtGiven >= 2 && viewer.placed) {
        // To test: the hero at a place of the world (x, y), on its floor
        viewer.mover.x = startAt[0];
        viewer.mover.y = startAt[1];
        if (startAtGiven >= 3)
            viewer.mover.z = startAt[2];  // on the floor under that height
        if (startAtGiven == 4)
            viewer.mover.heading = startAt[3] * 3.14159265f / 180.0f;  // facing (-sin, cos)
        if (viewer.logic.hasCollision)
            standOnFloor(viewer.mover, viewer.logic.collision);
    }
    if (!startRadio.empty()) {
        // "cs\\a104_001,3": with the numbered script to start when it ends,
        // as function 158 gives it
        LevelScripts::RadioRequest scene;
        const size_t comma = startRadio.find(',');
        scene.name = startRadio.substr(0, comma);
        if (comma != std::string::npos)
            scene.script = std::atoi(startRadio.c_str() + comma + 1);
        viewer.scripts.requestRadio(scene);
    }
    if (startLevel >= 0 && viewer.character < viewer.characters.size()) {
        viewer.scripts.setWeapons(&viewer.characters[viewer.character].weapons);
        giveStartingItems(viewer, int(viewer.character));  // as a new game, to test
    }

    viewer.movies = loadMovieList(viewer.data);
    viewer.voices.load(viewer.data);
    if (viewer.menuLoaded && startLevel < 0) {
        // As the game starts (FUN_004798c9): the logos and Spiral House's
        // (the first time not skipped), the trailer, then the title
        openMenu(viewer, MenuScreen::Title, kTitleNewGame);
        playMovies(viewer, { { 0, false }, { 56, true }, { 3, true } }, Viewer::AfterMovies::Title);
    }
    else if (viewer.menuLoaded)
        showMenuScreen(viewer, MenuScreen::Playing);
    else
        viewer.menu.screen = MenuScreen::Playing;
    std::vector<KeyPress> keys;
    std::vector<int> codes;  // keys of the game pressed (DirectInput codes)
    uint64_t lastFrame = milliseconds();
    SlowFrames slowFrames;
    ViewerWorld world(viewer);
    viewer.scripts.setWorld(&world);
    int framesDrawn = 0;  // the window shows once the first is drawn
    while (pollWindowEvents(keys, codes)) {
        // The music goes on its own clock while the game lets it (run)
        viewer.music.frameStart();
        if (!testSteps.step(milliseconds(), viewer.logicLoaded || viewer.menu.screen != MenuScreen::Playing))
            break;
        if (framesDrawn < 2 && ++framesDrawn == 2)
            showWindow();
        // Our tools menu (F1) is a menu too: B closes it, the stick chooses
        if (viewer.menu.padCapture >= 0)
            padCaptureStep(viewer);  // the pad's presses go to Controller Setup
        else
            padPresses(viewer.gameKeys, viewer.menu.screen != MenuScreen::Playing || viewer.toolsOpen, codes, keys);
        // F11 or Alt+Enter, anywhere: fullscreen or a window (kept)
        for (auto k = keys.begin(); k != keys.end();)
            if (*k == KeyPress::ToggleFullscreen) {
                changeVideoSetting(viewer, 0, 1);
                k = keys.erase(k);
            } else
                ++k;
        // A video: only its keys
        if (movieFrame(viewer, codes, keys)) {
            touchFrame(viewer, TouchMode::Menu);
            viewer.titleIdleSince = milliseconds();  // the two minutes count only on the title
            codes.clear();
            keys.clear();
            windowPixelSize(width, height);
            lastFrame = milliseconds();
            showWideView(viewer, WideFrame::Movie, 16.0f);
            drawFrame(width, height);
            continue;
        }
        // Our tools menu (F1): only its keys, over whatever is shown
        if (toolsFrame(viewer, codes, keys)) {
            touchFrame(viewer, TouchMode::Hidden);
            codes.clear();
            keys.clear();
            windowPixelSize(width, height);
            lastFrame = milliseconds();
            drawFrame(width, height);
            continue;
        }
        touchFrame(viewer, viewer.menu.screen == MenuScreen::Playing ? TouchMode::Play : TouchMode::Menu);
        // The menu: only its keys, and nothing of the game moves
        if (viewer.menu.screen != MenuScreen::Playing) {
            setGlows({});
            {
                static const HandLight noLight;
                useFlareHand(viewer, noLight);
                static uint64_t logoBefore = milliseconds();
                const uint64_t now = milliseconds();
                // The logo's shafts of light, on the title and what it opens
                const MenuScreen s = viewer.menu.screen;
                const bool logo = s == MenuScreen::Title || s == MenuScreen::QuitConfirm || s == MenuScreen::Options
                                  || s == MenuScreen::Volume || s == MenuScreen::Video;
                setGlowQuads(logo ? titleLogoQuads(viewer, int(std::min<uint64_t>(now - logoBefore, 100)))
                                  : std::vector<GlowQuad>());
                logoBefore = now;
            }
            bool quit = false;
            if (!codes.empty() || !keys.empty()) {  // the keys take over from the mouse
                mouseDesktopPosition(viewer.menuMouse[0], viewer.menuMouse[1]);
                viewer.titleIdleSince = milliseconds();
            }
            for (int code : codes)
                quit = quit || !menuKey(viewer, code, false, false);
            // Waiting for a key of Configure Controls, Esc and Enter come as
            // keys pressed, not as back and confirm
            const bool capturing = viewer.menu.waitingKey;
            for (KeyPress key : keys)
                if (!capturing && (key == KeyPress::Confirm || key == KeyPress::Quit))
                    quit = quit || !menuKey(viewer, -1, key == KeyPress::Confirm, key == KeyPress::Quit);
            codes.clear();
            keys.clear();
            quit = quit || !menuMouse(viewer);
            if (quit)
                break;
            if (viewer.menu.screen == MenuScreen::ChooseHero && viewer.menu.leaving >= 0) {
                // Chosen: the hero's video first, not skipped (FUN_004798c9:
                // select_c 5 for Carnby, select_a 4 for Aline), then the game
                const uint64_t now = milliseconds();
                if (stepHeroLeaving(viewer.menu, float(std::min<uint64_t>(now - lastFrame, 100)))) {
                    viewer.menu.leaving = -1;
                    viewer.menu.playing = true;
                    playMovies(viewer, { { viewer.menu.hero == 0 ? 5 : 4, false } }, Viewer::AfterMovies::NewGame);
                }
                lastFrame = now;
            } else if (viewer.menu.screen == MenuScreen::ChooseHero) {
                const uint64_t now = milliseconds();
                const int typed = stepHeroCard(viewer.menu, float(std::min<uint64_t>(now - lastFrame, 100)));
                lastFrame = now;
                if (typed > 0)
                    playMenuSound(viewer, "menu\\select2.", 1);  // a click (the game: one a letter)
            }
            if (viewer.menu.screen == MenuScreen::Credits
                && !stepCredits(viewer.menu, float(std::min<uint64_t>(milliseconds() - lastFrame, 100))))
                endCredits(viewer);
            // Two minutes on the title without a key (3600 frames of 30 a
            // second, FUN_0047b7d1): the trailer again (movie 3, FUN_004798c9),
            // then the title (counted only while the title is shown: FUN_0047b7d1
            // starts again from 0 on any other screen)
            if (viewer.menu.screen != MenuScreen::Title || viewer.menu.playing)
                viewer.titleIdleSince = milliseconds();
            else if (milliseconds() - viewer.titleIdleSince > 120000) {
                viewer.music.stop(0);
                playMovies(viewer, { { 3, true } }, Viewer::AfterMovies::Title);
                viewer.titleIdleSince = milliseconds();
            }
            stepMenuWheel(viewer.menu, float(std::min<uint64_t>(milliseconds() - lastFrame, 100)));
            if (viewer.menu.screen == MenuScreen::Inventory) {
                const float elapsed = float(std::min<uint64_t>(milliseconds() - lastFrame, 100));
                if (stepInventoryScreen(viewer.inventory, elapsed))
                    inventorySound(viewer, 6);  // the heart (FUN_004481c0)
                // Looking at an item: the arrows turn it, Ctrl and Shift (aim,
                // run) bring it nearer or farther (the manual)
                if (viewer.inventory.step == InventoryStep::Examine) {
                    const GameControls& game = viewer.gameKeys;
                    const float turn = elapsed * 0.002f;
                    viewer.examineYaw += (controlHeld(game, kActionRight) ? turn : 0) - (controlHeld(game, kActionLeft) ? turn : 0);
                    viewer.examinePitch += (controlHeld(game, kActionDown) ? turn : 0) - (controlHeld(game, kActionUp) ? turn : 0);
                    viewer.examineZoom *= std::pow(1.0015f, (controlHeld(game, kActionAim) ? elapsed : 0)
                                                                - (controlHeld(game, kActionRun) ? elapsed : 0));
                    viewer.examineZoom = std::clamp(viewer.examineZoom, 0.4f, 2.5f);
                }
                if (viewer.menu.screen == MenuScreen::Inventory) {
                    // Nothing of the game over it: the inventory opens in the
                    // middle of a frame of the game, which sets the hero's
                    // shadow after it
                    setShadows({}, 0);
                    setShadowVolumes({});
                    showInventoryModels(viewer, elapsed);
                    setOverlay(inventoryRects(viewer.inventory));
                }
            } else if (viewer.menu.screen == MenuScreen::Book) {
                // The page is set when turned (showBookPage); a script opens
                // it in the middle of a frame of the game, which sets its
                // scene and its layer of texts (showQuestion) after it
                hideScene();
                setOverlay(bookRects(viewer.book));
            } else if (viewer.menu.screen == MenuScreen::Pause) {
                // Over the game, which waits
                stepPause(viewer.menu, float(std::min<uint64_t>(milliseconds() - lastFrame, 100)));
                const int volumes[3] = { viewer.settings.effectsVolume, viewer.settings.musicVolume,
                                         viewer.settings.dialogueVolume };
                showControlKeys(viewer);
                setOverlay(pauseRects(viewer.menu, volumes, viewer.menu.controlKeys));
                setOverlayShapes(controlsPadLines(viewer.menu));
            } else if (viewer.menu.screen != MenuScreen::Playing) {
                setOverlay(titleMenuRects(viewer.menu, float(milliseconds() - viewer.menuShownAt) / 1000.0f));
                setOverlayShapes(controlsPadLines(viewer.menu));
            }
            windowPixelSize(width, height);
            // The game's music waits in its pause (FUN_00499828)
            if (viewer.menu.screen != MenuScreen::Pause)
                viewer.music.run();
            viewer.music.takeSignals();  // the game is not playing: no scripts
            lastFrame = milliseconds();
            showWideView(viewer, viewer.menu.screen == MenuScreen::Pause ? WideFrame::Scene
                                 : viewer.menu.screen == MenuScreen::Inventory || viewer.menu.screen == MenuScreen::Book
                                     ? WideFrame::Picture
                                     : WideFrame::Menu,
                         16.0f);
            drawFrame(width, height);
            continue;
        }
        // The map: the game waits
        if (mapFrame(viewer, codes, keys)) {
            codes.clear();
            keys.clear();
            windowPixelSize(width, height);
            viewer.music.run();
            viewer.music.takeSignals();  // the game is not playing: no scripts
            lastFrame = milliseconds();
            showWideView(viewer, WideFrame::Picture, 16.0f);
            drawFrame(width, height);
            continue;
        }
        // A puzzle screen: the game waits
        if (puzzleFrame(viewer)) {
            codes.clear();
            keys.clear();
            windowPixelSize(width, height);
            viewer.music.run();
            viewer.music.takeSignals();  // the game is not playing: no scripts
            lastFrame = milliseconds();
            showWideView(viewer, WideFrame::Picture, 16.0f);
            drawFrame(width, height);
            continue;
        }
        // A picture of a script on the whole screen: the game waits
        if (documentFrame(viewer, codes, keys)) {
            codes.clear();
            keys.clear();
            windowPixelSize(width, height);
            viewer.music.run();
            viewer.music.takeSignals();  // the game is not playing: no scripts
            lastFrame = milliseconds();
            showWideView(viewer, WideFrame::Picture, 16.0f);
            drawFrame(width, height);
            continue;
        }
        // The fade to black of scripts' function 16: the whole game waits for
        // it, only the fade is drawn; no button counts (FUN_00419571)
        if (viewer.fadeWaiting) {
            codes.clear();
            keys.clear();
            windowPixelSize(width, height);
            const uint64_t now = milliseconds();
            const float frameMilliseconds = float(std::min<uint64_t>(now - lastFrame, 100));
            lastFrame = now;
            viewer.fadeTime += frameMilliseconds;
            const float value = std::min(viewer.fadeTime / std::max(viewer.fadeDuration, 1.0f), 1.0f);
            setSceneFade(viewer.blackAfterMovie > 0 ? 1.0f : value, 0.0f);
            if (value >= 1.0f) {
                viewer.fadeWaiting = viewer.fadeOn = false;
                viewer.fadeWaitEnded = true;
                viewer.blackAfterMovie = 0;
            }
            viewer.music.run();
            viewer.music.takeSignals();  // the game is not playing: no scripts
            showWideView(viewer, WideFrame::Scene, frameMilliseconds);
            drawFrame(width, height);
            continue;
        }
        if (viewer.fadeWaitEnded) {
            codes.clear();
            keys.clear();
        }
        bool quit = false;
        // The game's keys: use (action, or answer and close what a script
        // shows), left and right (choose an answer), flashlight
        // While a scene plays or the game leads the hero (its state 3), the
        // game takes no action, inventory, flashlight nor aim from the player:
        // use only goes on with the texts (readHeroControls, FUN_0044eb0c)
        const bool gameLeads = viewer.radio.running() || viewer.heroLed;
        for (int code : codes) {
            const GameControls& game = viewer.gameKeys;
            const LevelScripts::Question* question = viewer.scripts.question();
            if (isControl(game, kActionUse, code)) {
                if (useOnText(viewer)) {
                } else if (!gameLeads && !aimingState(viewer.mover.state) && !controlHeld(game, kActionAim))
                    doAction(viewer);  // aiming, it shoots instead
            } else if (question && (isControl(game, kActionLeft, code) || isControl(game, kActionRight, code))) {
                const int n = int(question->answers.size());
                if (n > 0)
                    viewer.chosenAnswer = (viewer.chosenAnswer + (isControl(game, kActionRight, code) ? 1 : n - 1)) % n;
            } else if (isControl(game, kActionInventory, code) && viewer.menuLoaded && !question && !gameLeads) {
                openInventory(viewer);
            } else if (isControl(game, kActionMap, code) && viewer.menuLoaded && !question && !gameLeads) {
                openMap(viewer);
            } else if (isControl(game, kActionRadio, code) && !question && !gameLeads && radioAllowed(viewer)) {
                // The radio key (readHeroControls, DAT_00525ccd)
                viewer.scripts.callRadio(true);
            } else if (isControl(game, kActionFlashlight, code) && !gameLeads) {
                viewer.flashlightOn = !viewer.flashlightOn;
                showCamera(viewer);
            }
        }
        codes.clear();
        for (KeyPress key : keys) {
            switch (key) {
            case KeyPress::PreviousCamera:
            case KeyPress::NextCamera:
                if (!viewer.cameras.empty()) {
                    const size_t n = viewer.cameras.size();
                    viewer.cameraIndex = (viewer.cameraIndex + n + (key == KeyPress::NextCamera ? 1 : n - 1)) % n;
                }
                showCamera(viewer);  // the character stays where it is in the world
                break;
            case KeyPress::PreviousLevel:
            case KeyPress::NextLevel:
                viewer.fromLevel = -1;  // jumped, not walked: as starting the game
                changeLevel(viewer, key == KeyPress::NextLevel ? 1 : -1);
                showCamera(viewer);
                loadLogic(viewer);
                placeCharacterAtStart(viewer, false);
                break;
            case KeyPress::PlaceCharacter: {
                float mouseX, mouseY, x, y;
                mousePixelPosition(mouseX, mouseY);
                const float heading = viewer.mover.heading;
                if (sceneFromWindow(mouseX, mouseY, x, y) && placeCharacter(viewer, x * kViewWidth, y * kViewHeight))
                    viewer.mover.heading = heading;  // only moved, not turned
                break;
            }
            case KeyPress::Confirm:
                if (viewer.scripts.question())
                    viewer.scripts.answer(viewer.chosenAnswer);
                else if (viewer.scripts.message())
                    viewer.scripts.closeMessage();
                break;
            case KeyPress::NextLight:
                viewer.light = viewer.light == LightMode::Flashlight ? LightMode::Lit
                               : viewer.light == LightMode::Lit      ? LightMode::Dark
                                                                     : LightMode::Flashlight;
                showCamera(viewer);
                break;
            case KeyPress::NextCharacter:
                viewer.character = viewer.character < viewer.characters.size() ? viewer.character + 1 : 0;
                viewer.animation = 0;
                viewer.animationStart = milliseconds();
                viewer.mover.animation = -1;  // the other model's animations
                viewer.mover.blending = false;
                viewer.mover.pose = {};
                loadLogic(viewer);            // each one has its own collision map
                if (!viewer.placed)
                    placeCharacterAtStart(viewer, true);
                showViewerTextures(viewer);
                showTitle(viewer);
                break;
            case KeyPress::NextLeftHand:
            case KeyPress::NextRightHand:
                if (viewer.character < viewer.characters.size()) {
                    Character& c = viewer.characters[viewer.character];
                    const bool left = key == KeyPress::NextLeftHand;
                    const size_t n = (left ? c.leftHands : c.rightHands).size();
                    size_t& chosen = left ? c.leftHand : c.rightHand;
                    chosen = chosen < n ? chosen + 1 : 0;  // n: none
                    // The viewer's weapons come loaded, to try them on the monsters
                    if (!left)
                        for (const WeaponCharacteristics& w : c.weapons) {
                            int& bullets = clipOf(viewer, w);
                            bullets = std::max(bullets, 50);
                        }
                    showViewerTextures(viewer);
                    showTitle(viewer);
                }
                break;
            case KeyPress::NextAction:
                if (viewer.character < viewer.characters.size()) {
                    // The next action that has an animation with this weapon
                    const Character& c = viewer.characters[viewer.character];
                    const size_t count = sizeof(kActionNames) / sizeof(kActionNames[0]);
                    for (size_t step = 1; step <= count; step++) {
                        const size_t action = (viewer.byAction ? viewer.action + step : step - 1) % count;
                        const int animation = actionAnimation(c, action);
                        if (animation >= 0) {
                            viewer.action = action;
                            viewer.animation = size_t(animation);
                            viewer.byAction = true;
                            viewer.still = true;
                            viewer.animationStart = milliseconds();
                            break;
                        }
                    }
                    showTitle(viewer);
                }
                break;
            case KeyPress::NextAnimation:
            case KeyPress::PreviousAnimation:
                if (viewer.character < viewer.characters.size()) {
                    const size_t n = viewer.characters[viewer.character].model.animations.size();
                    if (n > 0)
                        viewer.animation = (viewer.animation + (key == KeyPress::NextAnimation ? 1 : n - 1)) % n;
                    viewer.byAction = false;
                    viewer.still = true;
                    viewer.animationStart = milliseconds();
                    showTitle(viewer);
                }
                break;
            case KeyPress::ToggleForeground:
                viewer.highlight = !viewer.highlight;
                setForegroundHighlight(viewer.highlight);
                break;
            case KeyPress::NextSound:
                // The next slot of the level's bank with a sample, at full volume
                for (size_t k = 0; k < viewer.levelSounds.size(); k++) {
                    viewer.soundTried = (viewer.soundTried + 1) % viewer.levelSounds.size();
                    if (viewer.levelSounds[viewer.soundTried] >= 0) {
                        playSound(viewer.levelSounds[viewer.soundTried], 1.0f, 0.5f, 1.0f);
                        break;
                    }
                }
                break;
            case KeyPress::ToggleActors:
                // Every actor away appears, as a script would make it (order
                // 1); again, every one here goes away (order 3)
                viewer.allActors = !viewer.allActors;
                for (LevelActor& actor : viewer.logic.actors)
                    if (viewer.allActors && actor.presence == ActorPresence::Away) {
                        actor.presence = ActorPresence::Here;
                        actor.shown = true;
                    } else if (!viewer.allActors && actor.presence == ActorPresence::Here) {
                        actor.presence = ActorPresence::Away;
                        actor.shown = false;
                    }
                break;
            case KeyPress::NextRenderer:
                switchRenderer(viewer, nextRendererChoice(viewer.settings.renderer));
                break;
            case KeyPress::QuickSave:
                saveGame(viewer);
                break;
            case KeyPress::QuickLoad:
                loadGame(viewer);  // without a quick save, nothing (FUN_0044ebdb)
                break;
            case KeyPress::Quit:
                // Esc: the game's pause (FUN_004598ad; without the game's
                // menu files, it quits)
                if (viewer.menuLoaded) {
                    viewer.menu.playing = true;
                    // The game's sounds wait with it (the voice of a scene
                    // stops in the middle of its words; ours)
                    holdVoices(true);
                    stopPadRumble();  // FUN_0043540e, as readHeroControls pauses
                    openPause(viewer.menu);
                    showMenuScreen(viewer, MenuScreen::Pause);
                } else
                    quit = true;
                break;
            }
        }
        keys.clear();
        if (quit)
            break;
        windowPixelSize(width, height);

        // The character: the arrows lead it again after looking at an animation
        const uint64_t now = milliseconds();
        const float frameMilliseconds = float(std::min<uint64_t>(now - lastFrame, 100));  // not a jump after a pause
        logSlowFrames(viewer, slowFrames, now, now - lastFrame);
        lastFrame = now;
        const GameControls& game = viewer.gameKeys;
        CharacterKeys keysHeld;
        keysHeld.forward = controlHeld(game, kActionUp);
        keysHeld.back = controlHeld(game, kActionDown);
        keysHeld.left = controlHeld(game, kActionLeft);
        keysHeld.right = controlHeld(game, kActionRight);
        keysHeld.run = controlHeld(game, kActionRun);
        keysHeld.aim = controlHeld(game, kActionAim);
        if (viewer.useBlocked && !controlHeld(game, kActionUse) && !keyHeld(0x1C))
            viewer.useBlocked = false;
        keysHeld.action = controlHeld(game, kActionUse) && !viewer.useBlocked;
        freeStick(viewer, keysHeld, frameMilliseconds);
        // The game's input (scripts' function 79, the hero's line): its bits
        {
            uint32_t held = 0;
            held |= keysHeld.right ? 0x01u : 0u;
            held |= keysHeld.left ? 0x02u : 0u;
            held |= keysHeld.forward ? 0x04u : 0u;
            held |= keysHeld.back ? 0x08u : 0u;
            held |= keysHeld.action ? 0x10u : 0u;
            held |= keysHeld.run ? 0x20u : 0u;
            held |= controlHeld(game, kActionFlashlight) ? 0x80u : 0u;
            held |= keysHeld.aim ? 0x100u : 0u;
            viewer.inputPressed = held & ~viewer.inputHeld;
            viewer.inputHeld = held;
        }
        freeLook(viewer, keysHeld, frameMilliseconds);
        // While a script asks or says something, the character waits (the
        // arrows choose)
        const bool asking =
            viewer.scripts.question() != nullptr || viewer.scripts.message() != nullptr || !viewer.notice.empty();
        if (!asking)
            viewer.chosenAnswer = 0;
        const uint32_t buttons = asking ? 0 : characterButtons(viewer.controls, keysHeld, frameMilliseconds);
        if (viewer.still && (keysHeld.forward || keysHeld.back || keysHeld.left || keysHeld.right)) {
            viewer.still = false;
            showTitle(viewer);
        }
        updateCharacter(viewer, buttons, frameMilliseconds);
        viewer.fadeWaitEnded = false;  // the scripts went on
        logChanges(viewer);
        stepScreenEffects(viewer, frameMilliseconds);
        endGameAsked(viewer);
        // Lost (function 17 with 1; FUN_004798c9): the level is gone, with its
        // music and sounds, and the picture \DOC\GAMEOVER stays 7 seconds,
        // whatever is pressed (FUN_004a44ef with 7000 and no buttons); then
        // the title
        if (viewer.gameOver) {
            if (!viewer.gameOverShown) {
                viewer.music.stopAll();
                stopAllVoices();
                viewer.scripts.viewDocument("\\DOC\\GAMEOVER", 7000, 0);
                viewer.gameOverShown = true;
            } else if (!viewer.scripts.document()) {
                viewer.scripts.viewDocument("", -1, 0);  // over: the scripts' picture is free again
                viewer.gameOver = viewer.gameOverShown = false;
                goToTitle(viewer);
            }
        }
        showLight(viewer);
        showModelLight(viewer);
        playScriptSounds(viewer);
        viewer.music.run();
        // The signals of the music start the level's numbered scripts
        // 32000 + number with the value (FUN_0044b6dc: the thunder lights
        // the scene)
        for (const auto& signal : viewer.music.takeSignals())
            viewer.scripts.startEvent(32000 + signal.first, { signal.second });
        showPickups(viewer);
        showQuestion(viewer);
        showWideView(viewer, WideFrame::Scene, frameMilliseconds);
        drawFrame(width, height);
    }

    viewer.music.shutdown();  // its clock plays no more notes
    stopAudio();
    shutdownRenderer();
    closeWindow();
#if defined(__ANDROID__)
    // The app's process ends with the game: Android would keep it, with
    // everything of this run, for the next start
    std::_Exit(0);
#endif
    return 0;
}

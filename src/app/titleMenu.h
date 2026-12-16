#pragma once

// The screens of menus: the title (New Game, Quit...) and choosing Carnby or
// Aline (the inventory is app/inventoryScreen), drawn with the pictures and fonts
// of the game's own menu files (menu\menu2, menu\select2; core/menuFile). Our own layout and
// movement: the game moves its menus with pages of widgets in their DRAM, not
// studied yet. Its title has a model of seven rays of light (the G3DB of
// menu2) that it moves behind the logo; here they are drawn flat, swaying.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "gameTexts.h"
#include "menuFile.h"
#include "renderer.h"

// The screens: the title and what its entries open (FUN_0047b7d1: the
// question before quitting, the options with their volume bars and the keys,
// the credits), choosing the hero, the inventory
enum class MenuScreen { Title, QuitConfirm, Options, Volume, Controls, Credits, LoadList, ChooseHero, Inventory,
                        Book, Pause, Playing, Video };

// The pause of the game (Esc while playing; FUN_0045bd1f and the ones it
// calls): a panel over the game that opens across, with the game's title
// typed at the top, and its screens: the main one (Resume Game, Quit Game,
// Options), Options (the three volumes with their bars, Controller Setup,
// Back), the question before quitting (No, Yes) and Controller Setup (the
// keys of each action, Restore Defaults, Back). Its texts are menu\ingame2's
// (the game's FUN_0044fd3f(N) is its text N - 1)
// Video (ours: frame rate, vertical sync, Back) after Controller Setup
enum class PauseScreen : int { Main = 0, Options = 4, Quit = 8, Controls = 9, Video = 10 };
struct PauseMenu {
    PauseScreen screen = PauseScreen::Main;  // shown (DAT_005080b4)
    PauseScreen target = PauseScreen::Main;  // asked for: the panel closes and opens on it (DAT_005080b8)
    int chosen = 0;               // the row (DAT_005080a8)
    float panel = 0;              // the panel's width (DAT_00508050), 128 more a frame
    size_t titleLetters = 0;      // of the game's title typed (DAT_00508000)
    int glow = 0x40, glowStep = 8;  // the chosen row's beat (0x40..0xFF)
    std::string header;           // "PAUSE", or the row chosen to get here (DAT_00507fdc)
    float clock = 0;              // to frames of 30 a second
    bool waitingKey = false;      // Controller Setup: "???" until a key
    bool open = false;            // shown
};

// What a row of a wheel is: the title's entries (FUN_0047ae93), the question
// before quitting (FUN_0047d2c9) and the options (FUN_0047cc00)
enum MenuItem {
    kTitleNewGame, kTitleLoadGame, kTitleOptions, kTitleCredits, kTitleQuit,
    kConfirmQuit, kContinuePlaying,
    kEffectsVolume, kMusicVolume, kDialogueVolume, kStereo, kControllerConfiguration,
    kVideo, kFrameRate, kVerticalSync, kDisplayMode, kResolution, kAntialiasing, kSoftShadows, kRenderer,  // ours: Video in the options, and its rows
    kAspect,
    kSavedGame,  // the list of Load Saved Game: kSavedGame + its place in the list
};

// The rows of Configure Controls (FUN_0047d64b): an action's keys each, then
// Restore Defaults
constexpr int kControlRows = 13;

struct TitleMenu {
    MenuFile title, heroes;
    MenuFile inGame;  // menu\ingame2: the font of the texts during the game (BMP_C7_ING)
    // The pictures used, side by side in one image for the renderer's layer
    std::vector<uint32_t> atlas;
    int atlasWidth = 0, atlasHeight = 0;
    struct Placed {
        std::string name;
        int x = 0, y = 0, width = 0, height = 0;  // in the image (what is used of the picture)
    };
    std::vector<Placed> placed;
    // The game's pictures, and with the player's own in their place
    // (UserData\Menus, in the image's right half; ours)
    std::vector<Placed> gamePlaced, ownPlaced;
    MenuScreen screen = MenuScreen::Title;
    int hero = 0;               // chosen: 0 Carnby, 1 Aline
    bool playing = false;       // a game is going on (the title is its pause)
    // The card of the hero chosen (FUN_004802c0, FUN_00480260): it slides in
    // from its side (x: where it is now, pixels of 640) and is typed a letter
    // at a time (letters typed so far; -1: start again)
    float cardX = 0;
    float cardLetters = -1;
    // Once the hero is chosen (FUN_0047f8b9, FUN_0047fc4b): frames of 60 a
    // second left before the hero's video (128 at first; -1: not chosen yet)
    float leaving = -1;
    // The wheel of the screen (title, quit, options): a column of rows, some
    // of them copies in half the grey (above and below, so that it seems to
    // turn round; they cannot be chosen); the chosen row, where each row is
    // now (y), the row they last went to (-1: placed at once) and the
    // strength of the chosen one's glow (0..64, FUN_0047a464)
    struct WheelRow {
        int item = 0;
        bool copy = false;
    };
    std::vector<WheelRow> wheel;
    int wheelChosen = 0;
    std::vector<float> wheelY;
    int wheelShown = -1;
    int wheelGlow = 0;
    float wheelClock = 0;
    // What the options show: the sides of the sound (0 mono, 1 stereo L/R, 2
    // R/L), the volume being changed (its item and 0..127), the keys of each
    // action ("W,Up"), the chosen row of Configure Controls and whether it
    // waits for a key ("???")
    int stereo = 1;
    // Video's values shown (frames a second, 0 no limit; vertical sync)
    int frameRate = 60;
    bool verticalSync = true;
    bool fullscreen = false;
    // The resolution's label ("1280 x 960", "Screen (1920 x 1080)")
    std::string resolution;
    int antialiasing = 4;  // samples a pixel, 0 off
    bool softShadows = true;
    bool widescreen = false;  // 16:9 (else 4:3)
    std::string renderer = "Direct3D 11";  // the graphics API chosen
    int volumeItem = kEffectsVolume;
    int volume = 127;
    std::vector<std::string> controlKeys;
    // Ours: Controller Setup's page of the pad (else the keyboard's), its
    // chosen row (padRowButton; kPadPageRows: Restore Defaults) and the
    // action of each button (settings' PadActions)
    bool padPage = false;
    int padRow = 0;
    std::array<int, 8> padActions{};
    bool classicStick = false;  // the left stick walks and turns as the directional pad
    // Ours: the row whose action is going to another button (-1 none): the
    // next of the pad's eight buttons pressed before padCaptureEnd
    // (milliseconds) takes it; the seconds left, shown in its label
    int padCapture = -1;
    unsigned long long padCaptureEnd = 0;
    int padCaptureSeconds = 0;
    int controlRow = 0;
    bool waitingKey = false;
    // The light of the chosen label, beating (FUN_004a6d39: 0x40..0xFF, 8 a
    // frame of 30 a second) and its clock
    int labelLight = 0xFF, labelStep = -8;
    float labelClock = 0;
    // The credits (FUN_0047fe80): where their first line is now (pixels)
    float creditsY = 480;
    // Load Saved Game (FUN_0047c875): the saved games' names ("[Quicksave]")
    // and what the line at the top says
    std::vector<std::string> savedGames;
    std::vector<std::string> savedGameFiles;  // the file of each (saveGame's names)
    std::string loadHeader;
    PauseMenu pause;
    // Controller Setup's texts of the player's alone4.exe (readControlNames)
    std::vector<std::string> controlNames;
    // The data folder (the executable's texts: gameTexts) and the language
    // of the edition (our own texts: ownTexts)
    std::string dataFolder;
    GameLanguage language = GameLanguage::English;
};

// The pause: shows its main screen
void openPause(TitleMenu& menu);
// How many rows the pause's screen has
int pauseRows(const TitleMenu& menu);

// Ours, Controller Setup's page of the pad: its rows (the buttons the player
// can change) and the button of each (PadActions' order)
// The last row is the left stick (kPadStickRow): modern or classic
// (classicStick)
constexpr int kPadPageRows = 9;
constexpr int kPadStickRow = 8;
int padRowButton(int row);

// Ours: the row of the pause's Controller Setup page of the pad under a point
// (640 x 480): a button's label, Restore Defaults (kPadPageRows) or Back
// (kPadPageRows + 1); -1 if none, or that page is not shown
int pausePadItemAt(const TitleMenu& menu, float x, float y);
// The lines from the labels to the pad's picture, over the layer (empty if
// that page is not shown)
std::vector<OverlayShape> controlsPadLines(const TitleMenu& menu);
// titleMenuItemAt on the keyboard's or the pad's tab of Configure Controls
constexpr int kKeyboardTab = 100, kControllerTab = 101;
// A frame of 30 a second of the pause (FUN_0045baac): the panel opens (128
// pixels) or closes to change screen, a letter more of the title, the beat
void stepPause(TitleMenu& menu, float milliseconds);
// A text of menu\ingame2 by the game's number (FUN_0044fd3f: its text N - 1)
std::string pauseText(const TitleMenu& menu, int number);
// The screen while a game starts (new or loaded; FUN_0044d29f ->
// FUN_0043cc23): black, and ingame2's text 0x28 ("LOADING...") at 25, 420
// in grey 0x808080, left there while the level loads
std::vector<OverlayRect> loadingRects(const TitleMenu& menu);
// What the layer shows of the pause over the game: the three volumes
// (0..127) and the keys of each action ("W,Up")
std::vector<OverlayRect> pauseRects(const TitleMenu& menu, const int volumes[3],
                                    const std::vector<std::string>& controlKeys);

// Builds the wheel of the screen shown (title, quit, options, the saved
// games) with that item chosen
void buildWheel(TitleMenu& menu, int chosenItem);

// The item of the chosen row of the wheel
int wheelItem(const TitleMenu& menu);

// Turns the wheel to the next row that can be chosen (step 1 down, -1 up),
// round from the last to the first
void turnWheel(TitleMenu& menu, int step);

// Chooses the row of that item (false if the wheel has none)
bool chooseWheelItem(TitleMenu& menu, int item);

// One step of the card of the hero chosen: it slides halfway to its place
// every frame of 30 a second, and types 40 letters a second. Returns how
// many letters (not spaces) it typed now: the game clicks for each (the
// sound 1 of select2's bank, intro\bip)
int stepHeroCard(TitleMenu& menu, float milliseconds);

// The hero chosen: the other's picture becomes the rest of the chosen one's
// scene, the card and the texts go, a white flash fades in 16 frames and
// after 128 frames of 60 a second (FUN_0047fc4b, DAT_00509508) it is over:
// true then (the hero's video comes)
bool stepHeroLeaving(TitleMenu& menu, float milliseconds);

// The wheel, a frame of 30 a second at a time (FUN_0047a48d): each row goes
// halfway to its place (the chosen one at y 336), never more than a row away
// from it and placed when 2 pixels from it; the chosen one's glow grows 8 a
// frame up to 64 (FUN_0047b7d1) and starts again when another is chosen. And
// the chosen label's light beats
void stepMenuWheel(TitleMenu& menu, float milliseconds);

// The credits go up (FUN_0047fe80: a pixel each 21 ms). False once all their
// lines are above the screen
bool stepCredits(TitleMenu& menu, float milliseconds);

// Reads the menu files and makes the image of their pictures. False if the
// files are missing (then there are no menus)
bool loadTitleMenu(const std::string& dataFolder, TitleMenu& out);

// Ours: writes the menus' pictures (what is used of each, not the fonts) to
// that folder as <NAME>.png. How many were written
int exportMenuPictures(const TitleMenu& menu, const std::string& folder);

// Ours: reads the player's own pictures of the menus (<NAME>.png, .jpg, .bmp
// or .tga in UserData\Menus, or in a texture pack's Menus, at any size) into
// the image, to be shown in place of the game's with showOwnMenuPictures. How
// many were found
int loadOwnMenuPictures(TitleMenu& menu);

// Ours: the player's own pictures of the menus shown (or the game's)
void showOwnMenuPictures(TitleMenu& menu, bool on);

// What the layer shows for the screen of the menu (over a black screen),
// seconds after it was shown (it fades in and its light moves)
std::vector<OverlayRect> titleMenuRects(const TitleMenu& menu, float seconds);

// A text the game shows during play in its text box (FUN_0043ce5f): a
// message or a question with its answers. Its letters come one a frame;
// two of its lines show at a time
struct GameTextBox {
    std::string text;
    std::vector<std::string> answers;
    int chosen = 0;
    size_t shown = 0;    // letters shown so far
    int firstLine = 0;   // the first of the two lines shown
    bool band = true;    // the dark band under it (all but the questions' fade)
    int frame = 0;       // frames since it opened (the arrow blinks)
};

// How many lines a text takes in the game's text box
int gameTextBoxLines(const TitleMenu& menu, const std::string& text);

// What the layer shows for the game's text box (FUN_0043ce5f): the text in
// grey-blue (0x62686A, added twice) across the middle three quarters of the
// screen near its bottom, two lines at a time, a blinking arrow while more
// lines follow, the answers spread across the width (the chosen one lit),
// and a dark band under it
std::vector<OverlayRect> gameTextBoxRects(const TitleMenu& menu, const GameTextBox& box);

// What the layer shows for a subtitle of the game (FUN_0043d55b): its first
// "shown" letters in white (0x808080 added twice) with a shadow, at the left
// a sixteenth of the width in, five lines above the bottom
std::vector<OverlayRect> gameSubtitleRects(const TitleMenu& menu, const std::string& text, size_t shown);

// What is under a point of the screen (pixels of 640 x 480): on a wheel,
// the item (-1: none); in Configure Controls, the row; choosing the hero, 0
// Carnby or 1 Aline
int titleMenuItemAt(const TitleMenu& menu, float x, float y);

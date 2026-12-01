#pragma once

// The screens of menus: the title (New Game, Quit...) and choosing Carnby or
// Aline (the inventory is app/inventoryScreen), drawn with the pictures and fonts
// of the game's own menu files (menu\menu2, menu\select2; core/menuFile). Our own layout and
// movement: the game moves its menus with pages of widgets in their DRAM, not
// studied yet. Its title has a model of seven rays of light (the G3DB of
// menu2) that it moves behind the logo; here they are drawn flat, swaying.

#include <cstdint>
#include <string>
#include <vector>

#include "menuFile.h"
#include "renderer.h"

// The screens: the title and what its entries open (FUN_0047b7d1: the
// question before quitting, the options with their volume bars and the keys,
// the credits), choosing the hero, the inventory
enum class MenuScreen { Title, QuitConfirm, Options, Volume, Controls, Credits, LoadList, ChooseHero, Loading, Inventory,
                        Book, Playing };

// What a row of a wheel is: the title's entries (FUN_0047ae93), the question
// before quitting (FUN_0047d2c9) and the options (FUN_0047cc00)
enum MenuItem {
    kTitleNewGame, kTitleLoadGame, kTitleOptions, kTitleCredits, kTitleQuit,
    kConfirmQuit, kContinuePlaying,
    kEffectsVolume, kMusicVolume, kDialogueVolume, kStereo, kControllerConfiguration,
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
    MenuScreen screen = MenuScreen::Title;
    int hero = 0;               // chosen: 0 Carnby, 1 Aline
    bool playing = false;       // a game is going on (the title is its pause)
    // The card of the hero chosen (FUN_004802c0, FUN_00480260): it slides in
    // from its side (x: where it is now, pixels of 640) and is typed a letter
    // at a time (letters typed so far; -1: start again)
    float cardX = 0;
    float cardLetters = -1;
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
    int volumeItem = kEffectsVolume;
    int volume = 127;
    std::vector<std::string> controlKeys;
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
    std::string loadHeader;
};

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

// What the layer shows for the screen of the menu (over a black screen),
// seconds after it was shown (it fades in and its light moves)
std::vector<OverlayRect> titleMenuRects(const TitleMenu& menu, float seconds);

// A text of the game during play (a message, or a question with its answers,
// the chosen one lit) in a box at the bottom of the screen, with the game's
// font of play (BMP_C7_ING of menu\ingame2; our own box: the game's,
// FUN_0043ce5f and FUN_0043d661, is not studied)
std::vector<OverlayRect> textBoxRects(const TitleMenu& menu, const std::string& text,
                                      const std::vector<std::string>& answers, int chosen);


// What is under a point of the screen (pixels of 640 x 480): on a wheel,
// the item (-1: none); in Configure Controls, the row; choosing the hero, 0
// Carnby or 1 Aline
int titleMenuItemAt(const TitleMenu& menu, float x, float y);

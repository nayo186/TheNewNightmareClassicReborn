#pragma once

// The texts of what this engine adds to the game's menus (Video and its
// options, Resume Game in the title): the game has none, so they are ours,
// in the languages of the GOG editions. Latin-1, as the game's fonts.

#include <string>

#include "gameTexts.h"

enum class OwnText {
    ResumeGame,
    Video,
    Display,
    Fullscreen,
    Window,
    Resolution,
    Screen,
    Antialiasing,
    Off,
    On,
    FrameRate,
    Unlimited,
    VerticalSync,
    Shadows,
    Soft,
    Original,
    GraphicsApi,
    Tools,
    HdBackgrounds,
    HdTextures,
    LipSync,
    FineFlashlight,
    AnisotropicFiltering,
    FilmGrain,
    DreamcastMusic,
    BossLifeBar,
    ExportBackgrounds,
    ExportTextures,
    Close,
    Exporting,
    ExportDone,
    ExportFolder,
    CustomFolder,
    BackgroundsSection,
    BackgroundsHelp,
    ToolsKeys,
    TouchAim,    // the buttons of the pad on a touch screen
    TouchRadio,
    TouchMap,
    TouchPause,
    TurnAround,  // Controller Setup: the turn round, not a key of its own
    Keyboard,    // Controller Setup's two pages
    Controller,
    PadMove,     // what the pad's fixed parts do
    PadWalkTurn,
    PadTools,
    Aspect,      // Video: 4:3 or 16:9
    Count
};

// One of our texts in that language, in its edition's letters (Latin-1;
// Windows-1251 in Russian), for the game's fonts
std::string ownText(GameLanguage language, OwnText text);

// One of our texts in that language in UTF-8 (the F1 menu, the touch pad)
std::string ownTextUtf8(GameLanguage language, OwnText text);

// A text of our texts in capitals (also the letters with accents and the
// Cyrillic ones: Latin-1 and Windows-1251 have them in the same places), as
// the pause shows its rows
std::string latin1Upper(std::string text);

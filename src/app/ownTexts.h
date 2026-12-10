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
    Count
};

// One of our texts in that language (Latin-1)
std::string ownText(GameLanguage language, OwnText text);

// A Latin-1 text in capitals (also the letters with accents), as the pause
// shows its rows
std::string latin1Upper(std::string text);

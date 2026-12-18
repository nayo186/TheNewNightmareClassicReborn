#pragma once

// The player's settings, the game's options (FUN_0047cc00): the volumes of
// effects, music and dialogue (0..127), mono or stereo, and the keys. Kept in
// UserData\settings.ini (never in the game's folder)

#include <array>
#include <string>

#include "gameControls.h"
#include "renderer.h"

// Ours: the pad's buttons the player can give an action, in PadButton's
// order (A, B, X, Y, LB, RB, LT, RT); the sticks, the directional pad, Start
// and Back keep theirs
constexpr int kPadMappedButtons = 8;
// The action of each of them (a GameAction; -1: none)
using PadActions = std::array<int, kPadMappedButtons>;

// The pad's actions as they come: A use, B run, X flashlight, Y inventory,
// LB radio, RB map, LT aim, RT use (shoot)
PadActions defaultPadActions();

struct GameSettings {
    int effectsVolume = 127, musicVolume = 127, dialogueVolume = 127;
    int stereo = 1;  // 0 mono, 1 stereo L/R, 2 stereo R/L
    // Ours (Video): frames a second at most (0: no limit; the game shows a
    // frame every 15 ms at least, FUN_00486861, about 60 with the screen)
    // and the vertical sync
    int frameRate = 60;
    bool verticalSync = true;
    // Ours (Video): on the whole screen or in a window, and one resolution
    // for both, a height (0: the screen's own; 1080, 2160 (4K)...): on the
    // whole screen the image is drawn at it and scaled to the screen, with
    // black bands at the sides; a window is 4:3 at that height, as the
    // game's 640 x 480 (no black bands), smaller if it does not fit
    bool fullscreen = false;
#if defined(__ANDROID__)
    // A phone: 720 (the screen's own is too much for many of them, as in
    // Alone in the Dark: Classic Reborn); the player can choose from 480
    // (the game's 640 x 480) up
    int resolution = 720;
#else
    int resolution = 0;
#endif
    // Ours (Video): the 3D's edges smoothed with that many samples a pixel
    // (2, 4, 8; 0 off)
    int antialiasing = 4;
    // Ours (Video): the shadows with soft edges, or hard as the game's
    bool softShadows = true;
    // Ours (Video): 16:9, the scene enlarged to the width of a wide screen
    // while playing (platform/renderer.h, setWideView); else 4:3 as the game
    bool widescreen = false;
    // Ours (Video): Direct3D 11, Direct3D 12 or Vulkan
    RendererChoice renderer = defaultRendererChoice();
    // Ours (F1): the player's HD backgrounds and masks (UserData\Backgrounds
    // and \Masks) shown, with their smooth edges; off, the game's own
    bool hdBackgrounds = true;
    // Ours (F1): the player's textures of the 3D models (UserData\Textures,
    // customTextures.h); off, the game's own
    bool hdTextures = true;
    // Ours (F1): the hero's mouth moves with the voice (core/lipSync.h)
    bool lipSync = true;
    // Ours (F1, "Improved flashlight"): the flashlight's light worked out at
    // each pixel (a round, clean edge), its beam seen in the air and its flare
    // only when it points at the camera; off, as the game
    bool fineFlashlight = true;
    // Ours (F1): a fine film grain over the game
    bool filmGrain = true;
    // Ours (F1): the music and the ambient sounds with the Dreamcast's
    // instruments (in the files of midi\; app/musicPlayer); off, the PC's
    bool dreamcastMusic = false;
    // Ours (F1): a life bar for the special monsters fought (the flyer,
    // Obed, Alan, Howard), over the top of the picture
    bool bossLifeBar = true;
    // Ours (F1): the models' textures with mipmaps and anisotropic filtering
    bool anisotropicFiltering = true;
    GameControls controls = defaultGameControls();
    PadActions padActions = defaultPadActions();  // ours
    // Ours (Controller Setup): the left stick walks and turns as the
    // directional pad (the game's tank controls); off, it moves freely
    bool classicStick = false;
    std::string gameFolder;  // where the game was found (its folder is only read)
};

// Reads the settings; the defaults for what is missing
GameSettings loadSettings();

// Writes them; false if it cannot
bool saveSettings(const GameSettings& settings);

// Gives the volumes and the stereo to the sound mixer
void applySoundSettings(const GameSettings& settings);

// Gives the frame rate and the vertical sync to the renderer
void applyVideoSettings(const GameSettings& settings);

// The frame rates offered (0: no limit) and the next one after a rate
// (step 1) or the one before (-1)
int nextFrameRate(int frameRate, int step);

// The antialiasing offered (0 off, 2, 4, 8) and the next one after it
// (step 1) or the one before (-1)
int nextAntialiasing(int samples, int step);

// Puts the window as the settings say: its size, and fullscreen or not
void applyDisplaySettings(const GameSettings& settings);

// The resolutions offered (heights; 0 the screen's own, so not the height
// the screen has again) and the next one after a height (step 1) or the
// one before (-1)
int nextResolution(int height, int step);

// The size a resolution means: on the whole screen the image drawn (at the
// screen's shape), in a window the 4:3 window asked for (before it is made
// to fit). False if the screen's size is unknown
bool resolutionSize(const GameSettings& settings, int& width, int& height);

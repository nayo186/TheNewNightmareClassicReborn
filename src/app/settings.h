#pragma once

// The player's settings, the game's options (FUN_0047cc00): the volumes of
// effects, music and dialogue (0..127), mono or stereo, and the keys. Kept in
// UserData\settings.ini (never in the game's folder)

#include <string>

#include "gameControls.h"
#include "renderer.h"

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
    int resolution = 0;
    // Ours (Video): the 3D's edges smoothed with that many samples a pixel
    // (2, 4, 8; 0 off)
    int antialiasing = 4;
    // Ours (Video): the shadows with soft edges, or hard as the game's
    bool softShadows = true;
    // Ours (Video): Direct3D 11, Direct3D 12 or Vulkan
    RendererChoice renderer = RendererChoice::Direct3D11;
    // Ours (F1): the player's HD backgrounds and masks (UserData\Backgrounds
    // and \Masks) shown, with their smooth edges; off, the game's own
    bool hdBackgrounds = true;
    // Ours (F1): the player's textures of the 3D models (UserData\Textures,
    // customTextures.h); off, the game's own
    bool hdTextures = true;
    // Ours (F1): the hero's mouth moves with the voice (core/lipSync.h)
    bool lipSync = true;
    // Ours (F1): the flashlight's light worked out at each pixel (a round,
    // clean edge); off, at the points of the scene's mesh as the game
    bool fineFlashlight = true;
    // Ours (F1): a fine film grain over the game
    bool filmGrain = true;
    // Ours (F1): the models' textures with mipmaps and anisotropic filtering
    bool anisotropicFiltering = true;
    GameControls controls = defaultGameControls();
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

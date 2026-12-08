#pragma once

// The player's own textures of the 3D models (ours, as the backgrounds of
// customBackgrounds.h): every texture of the game's models (characters,
// monsters, hands and weapons, things of the levels, items, puzzles) exported
// once as PNG to UserData\Exports\Textures\; a picture of UserData\Textures\
// with the same name is used instead of the game's, at any size (square; if
// not, it is made square). Where the game's texture is see-through stays so
// (its alpha is kept, made as large as the player's picture).
//
// Names: T<size>_<CRC-32 of its pixels>, as "T128_1A2B3C4D": the same texture
// in many files (Carnby is in most levels) is one picture.
// UserData\Exports\Textures\Textures.txt says in which files each one is.

#include <atomic>
#include <string>
#include <thread>
#include <vector>

#include "renderer.h"
#include "skeletonModel.h"

// Where the exports go and where the player's pictures are read (with a /;
// made if missing)
std::string texturesExportFolder();
std::string texturesCustomFolder();

// The name of a texture, without extension ("T128_1A2B3C4D")
std::string textureName(const ModelTexture& texture);

// The images to give the renderer for these textures: the player's picture
// of each one if "custom" and there is one, else the game's (the player's
// pictures read are kept while they are asked for)
std::vector<ModelImage> modelImages(const std::vector<const ModelTexture*>& textures, bool custom);

// Exports every texture of the game's models in a thread of its own
class TextureExport {
public:
    ~TextureExport();
    // Starts (not if it runs already)
    void start(const std::string& dataFolder);
    bool running() const { return running_; }
    bool finished() const { return finished_; }
    int filesDone() const { return done_; }
    int filesTotal() const { return total_; }
    int texturesWritten() const { return written_; }
    int failures() const { return failed_; }

private:
    void run(std::string dataFolder);
    std::thread thread_;
    std::atomic<bool> running_{ false }, finished_{ false }, stop_{ false };
    std::atomic<int> done_{ 0 }, total_{ 0 }, written_{ 0 }, failed_{ 0 };
};

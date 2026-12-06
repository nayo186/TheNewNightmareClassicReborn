#pragma once

// The player's own backgrounds (ours, as in Alone in the Dark: Classic
// Reborn): every picture of the cameras exported as PNG to
// UserData\Exports\Backgrounds\ and its masks to UserData\Exports\Masks\; the
// pictures of UserData\Backgrounds\ and the masks of UserData\Masks\ with the
// same names are shown instead of the game's, at any size.
//
// Names: L021_C04_D (in the dark), L021_C04_B (the level's lights on),
// L021_C04_S (lit by the flashlight), 640 x 480; L021_C04_D_mask and
// L021_C04_B_mask: the whole sheet of that picture (1024 wide, the picture
// at its top left and the cut-out objects of the foreground under it), white
// where an object of the foreground hides the characters.

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "viewPicture.h"

// Where the exports go and where the player's pictures are read (with a /;
// made if missing): masks or backgrounds
std::string backgroundsExportFolder(bool masks);
std::string backgroundsCustomFolder(bool masks);

// The name of a picture of a camera, without extension ("L021_C04_D")
std::string backgroundName(int level, int camera, ViewLayer layer);

// The player's picture of a camera, if there is one (.png, .jpg, .bmp, .tga)
bool loadCustomBackground(int level, int camera, ViewLayer layer, int& width, int& height,
                          std::vector<uint32_t>& rgba);

// The player's mask of a camera's sheet (dark or lights on), if there is one
bool loadCustomMask(int level, int camera, ViewLayer layer, int& width, int& height, std::vector<uint8_t>& mask);

// The player's files of a camera, read at the same time (each in a thread of
// its own: big pictures take a while and the game waits for them); a size of
// 0 where there is no file
struct CustomCamera {
    int darkWidth = 0, darkHeight = 0, litWidth = 0, litHeight = 0, maskWidth = 0, maskHeight = 0;
    std::vector<uint32_t> dark, lit;  // its dark layer (dark or lights on) and the flashlight's
    std::vector<uint8_t> mask;        // of the dark layer's sheet
};
CustomCamera loadCustomCamera(int level, int camera, ViewLayer darkLayer);

// Exports every picture and mask of the game in a thread of its own
class BackgroundExport {
public:
    ~BackgroundExport();
    // Starts (not if it runs already)
    void start(const std::string& dataFolder);
    bool running() const { return running_; }
    bool finished() const { return finished_; }
    int camerasDone() const { return done_; }
    int camerasTotal() const { return total_; }
    int filesWritten() const { return written_; }
    int failures() const { return failed_; }

private:
    void run(std::string dataFolder);
    std::thread thread_;
    std::atomic<bool> running_{ false }, finished_{ false }, stop_{ false };
    std::atomic<int> done_{ 0 }, total_{ 0 }, written_{ 0 }, failed_{ 0 };
};

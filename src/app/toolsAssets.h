#pragma once

// The files compiled into the game for its own menus (F1): the launcher's
// Inter font (OFL), from launcher/assets/fonts, and the pad's picture of
// Controller Setup, assets/controller.png (embedFiles.cmake)

#include <cstddef>

struct ToolsAsset {
    const unsigned char* data = nullptr;
    size_t size = 0;
};

// A file by its name ("Inter-Regular.ttf"); empty if there is none
ToolsAsset toolsAsset(const char* name);

#pragma once

// The launcher's pictures and fonts, compiled into Launcher.exe from
// launcher/assets (embedFiles.cmake): the cover and the picture of GOG's
// page, and the Inter font (OFL)

#include <cstddef>

struct LauncherAsset {
    const unsigned char* data = nullptr;
    size_t size = 0;
};

// A file of launcher/assets by its name ("cover.jpg"); empty if there is none
LauncherAsset launcherAsset(const char* name);

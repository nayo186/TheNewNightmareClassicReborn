#pragma once

// The improved backgrounds: a texture pack (src/platform/texturePack.h) the
// player can download into UserData from the launcher, or remove, as in the
// other Classic Reborn launchers. Only when the player asks: it is downloaded
// on a thread of its own to a .part file, kept only when it arrived whole (its
// size, and a ZIP), and an older version of the pack is removed then. An older
// version alone is kept until the player updates or removes it. The
// game uses it as soon as it opens (F1's "HD backgrounds" turns it on and off).

enum class PackState {
    Missing,  // not in UserData
    Downloading,
    Installed,
    Older,  // only an older version in UserData (the game uses it)
    Failed,  // nothing was kept; can be tried again
};

// What the pack is doing now (looks at UserData when idle)
PackState texturePackState();
// 0-100 while downloading
int texturePackProgress();
// Size of the pack in MB, for the panel
int texturePackMegabytes();
// Starts the download (nothing if it is already downloading)
void texturePackStartDownload();
// Removes the pack (and any older version) from UserData
void texturePackRemove();
// Stops waiting for a download in progress (when the launcher closes): its
// .part file is left and removed by the next download
void texturePackShutdown();

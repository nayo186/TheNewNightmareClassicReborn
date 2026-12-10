#pragma once

// Updates from GitHub's releases (nayo186/TheNewNightmareClassicReborn), as
// the other Classic Reborn launchers do. The launcher is the only part of the
// project that connects to the internet, only for this and for the improved
// backgrounds when the player asks (texturePackDownload.h); the game never
// does. The work runs on a thread of its own:
// - check: asks GitHub for its newest release (alphas and betas included) and
//   compares its tag with this build's version (NEWNIGHTMARE_VERSION, set by
//   tools/makeRelease.py; "dev" builds never look for updates);
// - install: downloads the Windows package to the Update folder next to the
//   programs, unpacks it and replaces only the files at its top (programs,
//   libraries, documents). UserData (settings, saves, the copy of the game)
//   is never touched. The running launcher cannot be overwritten, so every
//   old file is first moved to Update\old (deleted the next time the
//   launcher opens); if anything fails, the old files go back.
// curl and tar of Windows (System32; its tar also opens .zip) do the
// downloading and unpacking.

#include <filesystem>
#include <string>

enum class UpdateState {
    Idle,           // nothing asked yet
    Checking,
    UpToDate,
    Available,      // a newer release with the Windows package
    CheckFailed,
    Installing,
    Installed,      // the launcher must be closed and opened again
    InstallFailed,  // nothing was changed
};

// This build's version ("0.1.0-alpha.1"), or "dev"
const char* launcherVersion();
// False for development builds: no checks, no Update button
bool updatesEnabled();

// Removes what the previous update left (the Update folder); when the
// launcher opens
void updaterCleanup();
// Looks for a newer release on a thread of its own
void updaterStartCheck();
// Downloads and installs the release found by the check
void updaterStartInstall();
// What the updater is doing now
UpdateState updaterState();
// The newest version found ("0.1.0-alpha.2"); valid from Available on
std::string updaterLatestVersion();
// Waits while files are being replaced (never leaves the programs half done)
void updaterShutdown();

// Downloads a file with curl (the same way as the updates; the texture
// pack). Waits until it ends or seconds pass; false if it failed
bool launcherDownload(const std::string& url, const std::filesystem::path& file, int seconds);

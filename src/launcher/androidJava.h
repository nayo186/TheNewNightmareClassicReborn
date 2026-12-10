#pragma once

// Android only: what the launcher asks of the app's Java side
// (android/app/src/main/java/.../NewNightmareActivity.java):
// - importing: Android lets an app read only the folders the player picks,
//   so the game is copied from the chosen folder (a copy of GOG's
//   installation, on the phone or a memory card) into the app's
//   UserData/Game; a PC's whole UserData folder (with its Game) is copied as
//   it is, saves and improved backgrounds included;
// - downloads (Android has no curl) and the new app handed to Android's
//   installer, which asks the player (updater.cpp).

#include <string>

enum class ImportState { Idle, Picking, Copying, Done, Failed, Cancelled };

struct ImportProgress {
    ImportState state = ImportState::Idle;
    long long copied = 0;  // bytes
    long long total = 0;
};

// Opens Android's folder picker; what it holds goes into userData (the UTF-8
// path of the app's UserData folder, with its last slash)
void androidImportStart(const std::string& userData);

// Where the import is (read every frame)
ImportProgress androidImportProgress();

// Downloads url into the file at path (UTF-8); false if it failed. Waits
// until it ends (any thread)
bool androidDownload(const std::string& url, const std::string& path, int seconds);

// Hands the app's package at path to Android's installer, which asks the
// player to confirm; false if it could not (any thread)
bool androidInstallPackage(const std::string& path);

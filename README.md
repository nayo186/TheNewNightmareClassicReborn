# Alone in the Dark: The New Nightmare – Classic Reborn

Play **Alone in the Dark: The New Nightmare** (2001) on modern PCs, with its original prerendered backgrounds, videos, music and scripts, and a set of careful fixes and options.

Classic Reborn is a **new engine written from scratch in C++17**: nothing of the original executable is used or copied; the engine reads the game's own files and does what the original does with them. It is the newest member of the *Classic Reborn* family, after [Alone in the Dark: Classic Reborn](https://github.com/nayo186/AloneInTheDarkClassicReborn) (the 1992-1995 trilogy) and [Time Gate: Classic Reborn](https://github.com/nayo186/TimeGateClassicReborn).

> **The game data is not included.** You need your own copy of *Alone in the Dark: The New Nightmare* for PC (GOG, Steam or the CD). Nothing of the original game is in this repository, and the engine never writes into the game's folder.

**[⬇ Download the latest version](https://github.com/nayo186/TheNewNightmareClassicReborn/releases/latest)** for Windows, Linux (64-bit), macOS or Android (both experimental): unpack it, run `Launcher` and play with your own copy of the game. Nothing else to install.

> **The game cannot yet be played from start to finish without problems.** Rebuilding a game's engine is a long job, and every part has to be studied and checked one by one; seeing the progress on GitHub does not mean the game is finished. What speeds it up most is your reports: **if something fails or is not as in the original, please [open an issue](https://github.com/nayo186/TheNewNightmareClassicReborn/issues)** (see [Reporting a problem](#reporting-a-problem)).

## Screenshots

<table>
  <tr>
    <td align="center"><img src="docs/images/forest-gog.jpg" alt="The GOG edition" width="100%"><br><sub>The GOG edition</sub></td>
    <td align="center"><img src="docs/images/forest-hd.jpg" alt="Classic Reborn: improved backgrounds" width="100%"><br><sub>Classic Reborn: improved backgrounds</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/house-gog.jpg" alt="The GOG edition" width="100%"><br><sub>The GOG edition</sub></td>
    <td align="center"><img src="docs/images/house-hd.jpg" alt="Classic Reborn: improved backgrounds" width="100%"><br><sub>Classic Reborn: improved backgrounds</sub></td>
  </tr>
</table>

<p align="center"><img src="docs/images/launcher.jpg" alt="The launcher" width="70%"><br><sub>The launcher</sub></p>

## How it was made

The New Nightmare runs on Darkworks' own engine: 3D characters over prerendered backgrounds, with a real-time flashlight that lights the scene. No open source engine for it existed, so this one was built from the beginning:

- **The file formats** (levels, backgrounds, models, animations, sounds, music, menus, voices) were studied one by one, and the engine reads them as the game does. The tools in `tools/` read and export them too.
- **The game's behaviour** was studied in the original PC executable with Ghidra, function by function, and rewritten as new, readable C++: the hero's controls, collisions, cameras, monsters, weapons, particles, lights. The addresses and what each function does are written down in `docs/`.
- **The game's logic** (doors, items, events, the radio talks) is not in the executable: it lives in the scripts of each level, which the engine runs as the original did.
- **Everything else** (drawing with Direct3D 11, Direct3D 12, Vulkan, OpenGL or Metal, sound, videos, menus, the launcher) is new code.

## Requirements

**To play**

- **Windows** 10 or 11, 64-bit, with a graphics card that supports Direct3D 11 (or Direct3D 12 or Vulkan).
- Or **Linux**, 64-bit, from 2023 or newer (glibc 2.38: Ubuntu 24.04, Fedora 39, SteamOS 3.6 and later), with Vulkan or OpenGL 3.3.
- Or **macOS** 11 or newer, Apple Silicon or Intel (experimental, see [On macOS](#on-macos-experimental)).
- Or **Android** 7 or newer, 64 or 32-bit (arm64 or armv7), with about 1.5 GB free (experimental, see [On Android](#on-android-experimental)).
- Your own copy of *Alone in the Dark: The New Nightmare* for PC: the GOG edition (English, Spanish or French), the Steam one (English) or the CD.
- Nothing else to install: no .NET, no Visual C++ Redistributable, no DirectX setup, no Linux packages. Unpack and run the launcher.

**To build the project**: Visual Studio 2022 or 2026, CMake and Python 3 on Windows (and WSL for FFmpeg); GCC, CMake and Ninja on Linux; Xcode on macOS; the Android SDK and NDK for Android. Everything else is in the repository: see [Building](#building).

## What it adds

The game plays as the original, from its own files; what follows is what Classic Reborn adds to it. **It cannot yet be played from start to finish without problems**: if something fails or behaves differently from the original, please [report it](#reporting-a-problem).

- **Improved backgrounds**: the game's backgrounds redrawn at 2560×1920, downloaded from the launcher in one click (see [Improved backgrounds and modding](#improved-backgrounds-and-modding)).
- **Any resolution and screen**: fullscreen or window, resolution up to 4K, the 4:3 picture whole in the middle of the screen, without stretching.
- **Widescreen 16:9** (Options → Video → Aspect): while playing, the backgrounds fill a 16:9 screen; the view follows the hero up and down and looks a little toward where the flashlight points; during the game's scenes it goes to the middle of the picture, as the game frames them. The videos are enlarged too (their own black bands go). The inventory, books, puzzles and the map stay 4:3 with their own picture blurred at the sides.
- **Video options**: antialiasing (2x to 8x), soft or original shadows, frame rate (the game's speed never depends on it), vertical sync, and the graphics API: Direct3D 11, Direct3D 12 or Vulkan on Windows; Vulkan or OpenGL on Linux; Metal on macOS; Vulkan or OpenGL ES on Android.
- **Moving lips**: the heroes and every person who talks in the scenes and the radio calls move their mouths with their voices.
- **Optional effects** (F1): an improved flashlight (its light worked out at each pixel with a clean edge, its beam visible in the air, its flare only when it points at the camera, and smooth light and shade on the heroes, with the hand and arm that hold it lit), film grain, anisotropic filtering on the 3D models.
- **Dreamcast music** (F1, off by default): the music and the ambient sounds played with the Dreamcast version's instruments, which are hidden in the PC game's own music files. Its sound chip's envelopes, filters and pitch bends are recreated, so no Dreamcast disc is needed.
- **Modern controllers** (Xbox, PlayStation, Switch and others): the original tank controls on the D-pad, or a modern free movement on the left stick; the left stick can also walk and turn as the D-pad (classic controls); the right stick moves the flashlight; vibration with the shots and when the screen shakes; A, B, X, Y, the bumpers and the triggers can be given other actions, on a picture of the controller (see [Controls](#controls)).
- **Modern keys** by default (W A S D, the mouse to aim), every key can be changed, and the original ones are one option away.
- **The tools menu (F1)**, with the game paused: HD backgrounds and textures on or off, moving lips, the effects, the Dreamcast music, and exporting the game's pictures to make your own.
- **Mods**: backgrounds, masks, the textures of the 3D models and the pictures of the menus can be replaced at any size (see the [modding guide](MODDING.md)).
- **A launcher** that finds the game, checks its files against those of the known editions, downloads the improved backgrounds and updates itself from GitHub, in English, Spanish, French, Russian and Portuguese.
- **Portable**: everything it writes stays in one `UserData` folder next to it, which can hold the game too; the game's folder is only read.
- **Windows and Linux**, and **macOS** and **Android** (experimental), with on-screen controls on the phone.

## Getting started

1. Download from [Releases](https://github.com/nayo186/TheNewNightmareClassicReborn/releases/latest) `NewNightmareClassicReborn-<version>-windows-x64.zip` (Windows) or `NewNightmareClassicReborn-<version>-linux-x64.tar.gz` (Linux) or `NewNightmareClassicReborn-<version>-macos.tar.gz` (macOS, see [On macOS](#on-macos-experimental)) and unpack it anywhere (nothing is installed). For Android, see [On Android](#on-android-experimental).
2. Start **`Launcher.exe`** (on Linux and macOS, **`Launcher`**). It looks for the game first in the package's `UserData\Game` folder; otherwise choose the game's folder (GOG's or Steam's installation, or a CD) with **Browse...**, once: it is remembered (on Linux, the folder of the GOG version for Windows, installed with GOG's installer, Heroic or Wine).
3. The launcher checks the game's files (see [Checking the game files](#checking-the-game-files)) and **Play** starts the game.

The game's options (display, resolution, aspect, antialiasing, shadows, frame rate, vertical sync, graphics API, volumes, keys and controller) are in the game's **Options**, on the title screen and in the pause (Esc). See [Options](#options).

**Everything in one folder (portable).** Copy the whole folder of the game (with its `levels` folder) into the package's `UserData\Game`: the launcher takes it from there, and the package, with the game, your options, saves and backgrounds, can be moved or copied to another computer or drive.

**Updates.** When it opens, the launcher asks GitHub for the latest release and, if there is a newer one, offers to install it. Installing replaces only the programs and the documents next to them: `UserData` (options, saves, backgrounds, the game) is never touched. The launcher connects to the internet only for this and to download the improved backgrounds when you ask for them; the game never does.

**Starting the game without the launcher** (for example from a frontend that lists your games). Open the launcher once and choose the game there; from then on the game only needs its name:

```
NewNightmare.exe                (Windows)
./NewNightmare                  (Linux and macOS)
```

It finds the game by itself: the folder it used before, the package's `UserData\Game`, its own folder or the one where GOG installed the game; if none, it asks once for the folder and remembers it (in `UserData\settings.ini`). Only if you want something else, add it to the line:

- `--data "<folder of the game>"`: another copy of the game;
- `--renderer d3d11|d3d12|vulkan` (Windows) or `vulkan|opengl` (Linux): another graphics API for that session;
- `--original-keys`: the keys chosen in the original game (its `keys.bin`) instead of ours;
- `--language French`: the language pack `UserData\Languages\French.language` (see [Languages](#languages)).

### On macOS (experimental)

**The Mac version is new and experimental.** It is one program for every Mac with macOS 11 or newer, Apple Silicon (M1 and later) and Intel, built from the same code as Windows and Linux, and it draws with Metal, Apple's own graphics API. Reports from Mac players are very welcome: please open an issue with your Mac's model, its macOS version and `UserData/play.log` (see [Reporting a problem](#reporting-a-problem)).

1. Unpack `NewNightmareClassicReborn-<version>-macos.tar.gz` (a double click in Finder) into a folder of your own, for example in **Documents** (not in **Downloads**).
2. **The first time**, macOS stops it, because it is not signed with a paid Apple developer account. Open **Terminal**, type `xattr -dr com.apple.quarantine ` (with a space at the end), drag the unpacked folder onto the Terminal window and press Return. This only tells macOS that you trust this folder; it is needed once.
3. Double click **`Launcher`** (it opens with a Terminal window next to it; leave it open while you play).
4. **The game files.** The simplest on a Mac is to copy the whole folder of the game (with its `levels` folder), from the GOG version for Windows installed on a PC, into the package's `UserData/Game` folder: the launcher finds it by itself. You can also press **Browse...** and choose the folder where it is.

Everything else works as on Windows and Linux: the options, the controllers, the improved backgrounds, the saves in `UserData` and the updates from the launcher.

### On Android (experimental)

**The Android version is new and experimental**, for phones and tablets with Android 7 or newer (64-bit arm64, or 32-bit armv7 such as many TV boxes; on a 32-bit device, if the game runs short of memory, try turning HD backgrounds off). Reports are very welcome: please open an issue with your device's model, its Android version and `UserData/play.log` (in `Android/data/com.classicreborn.newnightmare/files/`).

1. Download `NewNightmareClassicReborn-<version>-android.apk` on the phone and open it to install it (Android asks to allow installing apps from your browser or file manager).
2. **The game files.** Copy the whole folder of the game (with its `levels` folder), from the GOG version for Windows installed on a PC, anywhere on the phone (for example in `Download`), with a cable or a memory card. You can also copy the whole `UserData` folder of the PC version, with your copy of the game, saves and backgrounds.
3. Open the app, press **Import game...** and choose that folder: the game is copied into the app (1.4 GB, a few minutes, only once). Then **Play**.

The launcher turns with the phone; the game is always on its side. The controls on the screen are those of a controller: the stick and the D-pad (tank controls) on the left, A B X Y and Aim on the right, and F1, Map, Pause and Radio at the top; a finger on a free part of the left half moves as the stick, on the right half it looks with the flashlight. A controller connected to the phone hides them. The resolution is 720 by default (Options, Video: from 480 up), and the game draws with Vulkan or OpenGL ES.

### Checking the game files

When you choose the game's folder (and when the launcher opens), the launcher compares every file of the game with those of the editions it knows, by size and checksum (GOG's English, Spanish and French ones, Steam's and the Portuguese CD). The first time it reads the whole game (up to a minute); then it remembers what it read (`UserData\fileCheck.cfg`) and only reads again the files that changed. At the bottom it says which edition and language it found, and whether all the files are right.

If some are **missing or differ**, the launcher warns before playing: the game may not work, get stuck or close. Installing the game again from GOG fixes it; **Play anyway** plays it as it is (a copy of the CD, or files you changed on purpose).

### Languages

- **The game** speaks and reads in the language of your copy: English, Spanish or French (GOG), English (Steam), or the language of your CD edition, such as Russian or Portuguese (texts, voices and the videos of that edition). To play in another language, install that one from GOG (in GOG Galaxy, the game's settings, *Language*).
- **Several languages with one copy:** with another edition installed for a moment, `python tools/makeLanguagePack.py "<its GOG folder>" French.language` keeps its own files (about 450 MB for the French one) in one **language pack**. Put it in `UserData\Languages`, and the launcher shows **Game language** to choose it (or start the game with `--language French`). See the [modding guide](MODDING.md#language-packs-language).
- **The menus we added** (Video, Controller Setup, the tools menu) follow the language of the game.
- **The launcher**: **Interface**, at its top right (English, Spanish, French, Russian or Portuguese).

## Controls

Modern keys by default; they can be changed in Options → Controller Configuration (Controller Setup in the pause; start with `--original-keys` to use the ones chosen in the original game, its `keys.bin`). The options are kept in `UserData\settings.ini`.

| Action | Keys |
|---|---|
| Walk, walk back, turn | W S A D or the arrows (back twice quickly: half turn) |
| Run | Left Shift (hold) |
| Use, shoot, answer | E or Space (Enter also confirms) |
| Aim (with a weapon in hand) | Right mouse button or Left Ctrl (hold) |
| Flashlight on and off | F |
| Inventory | Tab or I |
| Map | M |
| Radio | R |
| Move the flashlight while standing still | Q (hold) + W S A D, or the left mouse button |
| Pause (Options, quit), skip a video | Esc |
| Quick save, quick load | F5, F8 |
| Tools menu | F1 |

**In the map** (as in the original): the arrows move the plan, Left Shift zooms in, Tab or I zooms out, Use goes back to the hero, Aim and Q show the next and the previous plan, and M, R or Esc close it.

### Controllers

Modern controllers work out of the box (Xbox, PlayStation, Switch Pro and most others, through SDL3), and they vibrate with the shots, the game's events and while the screen shakes. There are two ways to move:

- **Tank controls**, as in the original, with the **D-pad**: up walks forward, down walks back, left and right turn.
- **Modern movement** with the **left stick**: the hero walks or runs where the stick points, relative to the camera. In Controller Setup, the left stick's row (**LS**) can switch it to the classic controls: it then walks and turns as the D-pad.

| Action | Controller |
|---|---|
| Move | D-pad (tank controls) or left stick (modern) |
| Look with the flashlight | Right stick |
| Use, answer | A |
| Shoot (with a weapon in hand) | Right trigger |
| Aim | Left trigger (hold) |
| Run | B (hold) |
| Flashlight on and off | X |
| Inventory | Y |
| Radio | Left bumper |
| Map | Right bumper |
| Pause | Start |
| Tools menu (F1) | Back |

In the menus, A accepts and B goes back. **Options → Controller Configuration** (Controller Setup in the pause) has two pages (left/right): the keyboard's keys and a picture of the controller, where A, B, X, Y, the bumpers and the triggers can each be given another action.

## Options

The game's **Options** (on the title screen and in the pause) and the **tools menu** (F1) keep their settings in `UserData\settings.ini`:

| Option | Where | What it does |
| --- | --- | --- |
| Effects, music and dialogue volumes; mono or stereo | Options | As in the original |
| Controller Configuration | Options | The keys of each action, and the controller's buttons (see [Controls](#controls)) |
| Display | Options → Video | Fullscreen or window |
| Resolution | Options → Video | The height the game is drawn at (480 to 2160, or the screen's); lower is lighter for a slow graphics card |
| Aspect | Options → Video | 4:3 as the original, or 16:9: the backgrounds fill a widescreen while playing |
| Antialiasing | Options → Video | Smooth edges on the 3D models: off, 2x, 4x or 8x |
| Shadows | Options → Video | Soft, or the original ones |
| Frame rate, vertical sync | Options → Video | Smoothness; the game's speed never depends on them |
| Graphics API | Options → Video | How the picture is drawn; try another one if the picture looks wrong |
| HD backgrounds | F1 | The improved backgrounds and your own backgrounds, masks and menu pictures, or the original ones |
| HD textures | F1 | Your own textures of the 3D models, or the original ones |
| Lip sync | F1 | Moving lips with the voices |
| Film grain | F1 | A fine grain over the picture, like a film |
| Improved flashlight | F1 | The flashlight's light worked out at each pixel (a clean edge), its beam seen in the air, its flare only when it points at the camera, smooth light and shade on the heroes; off, as the original |
| Anisotropic filtering | F1 | Sharper textures on the 3D models seen at an angle |

## Folders

Nothing is ever written to the game's folder. Everything the programs write goes to **`UserData`**, next to them:

```
UserData/
├── settings.ini                  the game's options
├── launcher.ini                  the launcher's language, the game's folder and language
├── fileCheck.cfg                 what the launcher's check read (to be quick the next time)
├── play.log                      the log of the last session (play.prev.log: the one before)
├── quick.sav                     the quick save (F5)
├── save00.sav ... save15.sav     the talisman's slots
├── nayo_NewNightmareV4.texture   the improved backgrounds, if downloaded
├── Languages/                    language packs (French.language...)
├── Backgrounds/ Masks/
│   Textures/ Menus/              your own pictures (see the modding guide)
├── Exports/                      what F1 exports
└── Game/                         the game itself, if you keep it here
```

Updates are downloaded to an `Update` folder next to the launcher, removed the next time it opens.

## Improved backgrounds and modding

**Improved backgrounds in one click**: in the launcher, **HD backgrounds** → **Download**. The game's backgrounds redrawn at 2560×1920 come in one file (`nayo_NewNightmareV4.texture`, about 1.2 GB) that goes to `UserData`; **Remove** deletes it. It is a work in progress: the cameras not done yet look as in the original. In the game, **F1** → **HD backgrounds** turns them on and off, to compare.

**Making your own**:

1. In the game, **F1** → **Export backgrounds and masks** writes every background and mask of the game to `UserData\Exports` (about three minutes, 1.2 GB), and **Export model textures** the textures of the 3D models.
2. Enlarge or repaint them with any tool, at any size.
3. Save them with the same name in `UserData\Backgrounds` (masks in `Masks`, textures in `Textures`, menu pictures in `Menus`). With **HD backgrounds** and **HD textures** on, the game uses yours.

A mod can be shared as these folders or as one texture pack (`.texture`). **All the details** (names, sizes, masks, texture packs, how to share a mod) are in the **[modding guide](MODDING.md)**.

## Saves

The game saves as the original: the talisman (used in the inventory) saves in one of its slots, at the cost of one of its charges, and **Load Saved Game** on the title screen loads them; **F5** is a quick save (it also costs a charge) and **F8** loads it. The saves are in `UserData` (`save00.sav` ... `save15.sav`, `quick.sav`), in a format of our own: the original game's saves do not load here, nor the other way round.

## Reporting a problem

Some people think porting a game is easy, that it all comes together by itself, and that because the progress keeps being published on GitHub, the game should already work perfectly. It does not work that way: **the game cannot yet be played from start to finish without problems**. Issues are how the earlier Classic Reborn projects were finished, and they are how this port moves forward and gets finished.

If something fails or is not as in the original, please open an [issue](https://github.com/nayo186/TheNewNightmareClassicReborn/issues) and write:

- **what happened and where** in the game, and with which hero: Carnby or Aline;
- **where you got the game and which language you play it in**, for example "GOG, in English" or "Steam, in English". Just write it: **do not attach any of the game's files**;
- **what you play on**: Windows, Linux, macOS or Android, and your graphics card or phone model, if you know it.

**Attachments (if you can)** help a lot to find the problem:

- **A screenshot or a short video** of the problem.
- **Your save and the play log.** They are in the **`UserData`** folder next to the launcher (on Android, in `Android/data/com.classicreborn.newnightmare/files/UserData`; close the game first, so the log is complete). From there, take:
  - the save you made just before the problem (`save00.sav` ... `save15.sav`, or `quick.sav` if you used the quick save): with it we can go straight to that spot;
  - **`play.log`** (the last session) and **`play.prev.log`** (the one before: if you opened the game again after the problem, the problem is in this one). They record where you were and what happened, and are often enough to find the problem.

  GitHub does not accept these files as they are. Put them in a `.zip`: on Windows, select them, right-click → **Compress to ZIP file**.
- To attach, **drag** the screenshot, the video or the `.zip` into the box where you write the issue.

The log only names the game's folders and what the game did; it may show your user name inside a folder path (`C:\Users\<name>\...`). Nothing else from your PC is in it.

## Planned

What comes next depends on how the work goes:

- Playing the whole game from start to end with Carnby and Aline.

## Building

You need Visual Studio 2022 or 2026 (Desktop development with C++), CMake 3.21 or newer and Python 3.

1. Build a small FFmpeg (LGPL, only what plays the game's Bink videos) into `ThirdParty/ffmpeg`. It is built on Linux with MinGW-w64: on Windows, in WSL (Ubuntu: `sudo apt install gcc-mingw-w64-x86-64 nasm make`), from the project's folder:
   ```
   python3 tools/getFFmpeg.py --windows
   ```
   (`python tools/getFFmpeg.py --full` downloads instead a whole prebuilt FFmpeg, about 110 MB.)
2. Generate the solution, giving the folder of your copy of the game:
   ```
   cmake -G "Visual Studio 18 2026" -A x64 -S . -B build\vs2026 "-DNEWNIGHTMARE_DATA=C:/Games/Alone in the Dark - The New Nightmare"
   ```
   With Visual Studio 2022: `-G "Visual Studio 17 2022"` and `-B build\vs2022`.
3. Open `build\vs2026\NewNightmare.slnx`, choose **RelWithDebInfo x64** and start the `Launcher` (F5; it builds the game too), or `NewNightmare` to start the game directly.

For a build to share with players, without the viewer keys and options, add `-DNEWNIGHTMARE_DEV_TOOLS=OFF`. `python tools/makeRelease.py <version>` makes the players' package (in `release/`).

The program is built into `build\vs2026\bin\RelWithDebInfo\`, with the FFmpeg DLLs next to it. The C++ runtime is inside the executable: it needs nothing else installed.

### Linux

With CMake, Ninja, GCC and SDL3's usual development packages (on Ubuntu: `build-essential cmake ninja-build libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxtst-dev libwayland-dev libxkbcommon-dev libdecor-0-dev libegl1-mesa-dev libgl1-mesa-dev libpulse-dev libasound2-dev libpipewire-0.3-dev libdbus-1-dev libudev-dev`):

```
python3 tools/getFFmpeg.py --linux       (builds the small FFmpeg; with nasm installed)
cmake -G Ninja -S . -B build/linux -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/linux --target Launcher NewNightmare
```

The programs are built into `build/linux/bin/RelWithDebInfo/`, with FFmpeg's `.so` files next to them. On Linux the game draws with Vulkan or OpenGL (Video, in the game's Options). `python3 tools/makeRelease.py <version>` makes the Linux package.

### macOS

With Xcode (or its Command Line Tools), CMake, Ninja and Python 3:

```
python3 tools/getFFmpeg.py --macos
python3 tools/makeRelease.py <version>
```

`getFFmpeg.py --macos` builds a small FFmpeg from its source (only what plays the game's Bink videos), for Apple Silicon and Intel, in a few minutes. `makeRelease.py` builds both programs for both kinds of Mac (macOS 11 or newer) and makes the package in `release/`. On GitHub, `.github/workflows/macos-check.yml` builds and checks the Mac version on a Mac without the game (`tools/checkMetalShaders.py` compiles every Metal shader with Apple's compiler; `NewNightmare --check-renderer` draws a test picture), and `release.yml` builds the Windows, Linux, macOS and Android packages and attaches them to each release.

### Android

With Android's SDK (build-tools, platform 35, CMake 3.22.1) and NDK r27c, JDK 17 and, for FFmpeg, Linux (WSL on Windows):

```
ANDROID_NDK_HOME=<NDK for Linux> python3 tools/getFFmpeg.py --android
cd android
gradlew assembleDebug
```

`getFFmpeg.py --android` builds the same small FFmpeg as on macOS for arm64 and armv7 phones into `ThirdParty/ffmpeg-android`. The game and the launcher are one library (`libmain.so`) in one app: the launcher runs first and Play goes on into the game. Android cannot compile the shaders while building: `python tools/makeAndroidShaders.py` compiles them on the PC (OpenGL ES and Vulkan) into `src/platform/shaders/android`. `python tools/makeRelease.py <version> --android` builds the signed `.apk` for players (the key is given with the environment variables `CLASSIC_REBORN_KEYSTORE`, `CLASSIC_REBORN_KEYSTORE_PASSWORD`, `CLASSIC_REBORN_KEY_ALIAS` and `CLASSIC_REBORN_KEY_PASSWORD`).

The Python tools find the game in the folder given with `--data`, in the `NEWNIGHTMARE_DATA` environment variable, or in a folder `aitd4-data` next to the repository. The Ghidra scripts (`tools/ghidra/run.ps1`) use `GHIDRA_INSTALL_DIR`.

## Architecture

```
src/
  util/       support with no game knowledge (reading, unpacking and unscrambling the data files)
  platform/   window (SDL3), sound mixer, videos (FFmpeg), drawing (bgfx) and its shaders
  core/       the game's formats and logic: backgrounds, scenes, models, animations, the hero, monsters,
              weapons, inventory, music, sound banks, collisions, triggers, voices, particles, flashlight
  scripts/    the game's script language: its machine, the functions of the levels, the radio scenes
  app/        start and main loop, menus, saved games, music player
  launcher/   Launcher.exe: finds the game, checks its files against GOG's, starts the game
tools/        Python tools to read and export the game's files; Ghidra scripts
docs/         what is known of the executable and of the file formats, bugs fixed, lessons learned (in Spanish)
  assets/     the project's icon and the controller's picture
android/      the Android app's Gradle project
ThirdParty/   bgfx, SDL3, zlib and Dear ImGui (FFmpeg is built apart, see Building)
```

A layer never uses the ones above it: `util` → `platform` → `core` and `scripts` → `app`.

## Credits

- **The engine is our own**, written from scratch for this project: it is not based on any other project's code, nor on the original executable's.
- **Alone in the Dark: The New Nightmare** was created by Darkworks and published by Infogrames. This project contains none of its data and is not affiliated with its rights holders. The launcher's cover and picture are the game's on GOG and belong to their owners.
- **Libraries it uses**, each with its own license (in its folder, and in the package's `licenses`): [SDL3](https://github.com/libsdl-org/SDL) (zlib license) for the window, sound and controllers; [bgfx](https://github.com/bkaradzic/bgfx) and [bgfx.cmake](https://github.com/bkaradzic/bgfx.cmake) (BSD 2-Clause) for drawing, with [stb](https://github.com/nothings/stb) (public domain) for the pictures; [FFmpeg](https://ffmpeg.org) (LGPL, as shared libraries, built with only what plays the Bink videos) for the videos; [zlib](https://zlib.net) (zlib license); and [Dear ImGui](https://github.com/ocornut/imgui) (MIT) for the launcher and the tools menu.
- **The font** of the launcher and the tools menu is [Inter](https://rsms.me/inter/) (SIL Open Font License).

## Thanks

To Darkworks and everyone who made *Alone in the Dark: The New Nightmare*, a game that still frightens and amazes more than twenty years later.

To everyone who played the earlier Classic Reborn projects, tested them, reported problems and supported them: this one exists thanks to you.

## License

GNU General Public License v3: see [LICENSE](LICENSE). The libraries in `ThirdParty` keep their own licenses.

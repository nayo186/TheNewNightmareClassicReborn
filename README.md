# Alone in the Dark: The New Nightmare – Classic Reborn

Play **Alone in the Dark: The New Nightmare** (2001) on modern PCs, with its original prerendered backgrounds, videos, music and scripts, and a set of careful fixes and options.

Classic Reborn is a **new engine written from scratch in C++17**: nothing of the original executable is used or copied; the engine reads the game's own files and does what the original does with them. It is the newest member of the *Classic Reborn* family, after [Alone in the Dark: Classic Reborn](https://github.com/nayo186/AloneInTheDarkClassicReborn) (the 1992-1995 trilogy) and [Time Gate: Classic Reborn](https://github.com/nayo186/TimeGateClassicReborn).

> **The game data is not included.** You need your own copy of *Alone in the Dark: The New Nightmare* for PC (the GOG edition or the CD). Nothing of the original game is in this repository, and the engine never writes into the game's folder.

**[⬇ Download the latest version](https://github.com/nayo186/TheNewNightmareClassicReborn/releases/latest)** for Windows, Linux (64-bit), macOS or Android (both experimental): unpack it, run `Launcher` and play with your GOG copy of the game. Nothing else to install.

> **We need your help.** Every version brings more of the game as the original plays it. **If something does not work, or looks or sounds different from the original, please [open an issue](https://github.com/nayo186/TheNewNightmareClassicReborn/issues)** (see [Reporting a problem](#reporting-a-problem)): every report helps to make the game better for everyone.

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

## Download and play

1. Download from [Releases](https://github.com/nayo186/TheNewNightmareClassicReborn/releases) `NewNightmareClassicReborn-<version>-windows-x64.zip` (Windows) or `NewNightmareClassicReborn-<version>-linux-x64.tar.gz` (Linux) or `NewNightmareClassicReborn-<version>-macos.tar.gz` (macOS, see [On macOS](#on-macos-experimental)) and unpack it (for Android, see [On Android](#on-android-experimental)) anywhere (nothing is installed).
2. Start **`Launcher.exe`** (on Linux and macOS, **`Launcher`**). It finds the game by itself: a copy in the package's `UserData\Game` folder, or the folder where GOG installed it on Windows; otherwise choose the game's folder with **Browse...** (on Linux, the folder of the GOG version for Windows, installed with GOG's installer, Heroic or Wine).
3. The launcher checks the game's files against GOG's (the first time it reads the whole game, up to a minute; then it remembers them) and **Play** starts the game.

The game's options (display, resolution, antialiasing, shadows, frame rate, vertical sync, graphics API, volumes, keys and controller) are in the game's **Options**, on the title screen and in the pause (Esc). **F1** opens the tools menu (see [What works today](#what-works-today)).

### On macOS (experimental)

**The Mac version is new and experimental.** It is one program for every Mac with macOS 11 or newer, Apple Silicon (M1 and later) and Intel, built from the same code as Windows and Linux, and it draws with Metal, Apple's own graphics API. Reports from Mac players are very welcome: please open an issue with your Mac's model, its macOS version and `UserData/play.log` (see [Reporting a problem](#reporting-a-problem)).

1. Unpack `NewNightmareClassicReborn-<version>-macos.tar.gz` (a double click in Finder) into a folder of your own, for example in **Documents** (not in **Downloads**).
2. **The first time**, macOS stops it, because it is not signed with a paid Apple developer account. Open **Terminal**, type `xattr -dr com.apple.quarantine ` (with a space at the end), drag the unpacked folder onto the Terminal window and press Return. This only tells macOS that you trust this folder; it is needed once.
3. Double click **`Launcher`** (it opens with a Terminal window next to it; leave it open while you play).
4. **The game files.** The simplest on a Mac is to copy the whole folder of the game (with its `levels` folder), from the GOG version for Windows installed on a PC, into the package's `UserData/Game` folder: the launcher finds it by itself. You can also press **Browse...** and choose the folder where it is.

Everything else works as on Windows and Linux: the options, the controllers, the improved backgrounds, the saves in `UserData` and the updates from the launcher.

### On Android (experimental)

**The Android version is new and experimental**, for phones and tablets with Android 7 or newer (64-bit, arm64). Reports are very welcome: please open an issue with your device's model, its Android version and `UserData/play.log` (in `Android/data/com.classicreborn.newnightmare/files/`).

1. Download `NewNightmareClassicReborn-<version>-android.apk` on the phone and open it to install it (Android asks to allow installing apps from your browser or file manager).
2. **The game files.** Copy the whole folder of the game (with its `levels` folder), from the GOG version for Windows installed on a PC, anywhere on the phone (for example in `Download`), with a cable or a memory card. You can also copy the whole `UserData` folder of the PC version, with your copy of the game, saves and backgrounds.
3. Open the app, press **Import game...** and choose that folder: the game is copied into the app (1.4 GB, a few minutes, only once). Then **Play**.

The launcher turns with the phone; the game is always on its side. The controls on the screen are those of a controller: the stick and the D-pad (tank controls) on the left, A B X Y and Aim on the right, and F1, Map, Pause and Radio at the top; a finger on a free part of the left half moves as the stick, on the right half it looks with the flashlight. A controller connected to the phone hides them. The resolution is 720 by default (Options, Video: from 480 up), and the game draws with Vulkan or OpenGL ES.

## How it was made

The New Nightmare runs on Darkworks' own engine: 3D characters over prerendered backgrounds, with a real-time flashlight that lights the scene. No open source engine for it existed, so this one was built from the beginning:

- **The file formats** (levels, backgrounds, models, animations, sounds, music, menus, voices) were studied one by one, and the engine reads them as the game does. The tools in `tools/` read and export them too.
- **The game's behaviour** was studied in the original PC executable with Ghidra, function by function, and rewritten as new, readable C++: the hero's controls, collisions, cameras, monsters, weapons, particles, lights. The addresses and what each function does are written down in `docs/`.
- **The game's logic** (doors, items, events, the radio talks) is not in the executable: it lives in the scripts of each level, which the engine runs as the original did.
- **Everything else** (drawing with Direct3D 11, Direct3D 12, Vulkan, OpenGL or Metal, sound, videos, menus, the launcher) is new code.

## What works today

- The game's videos (logos, intro, the heroes' videos), the title screen and the choice of Carnby or Aline.
- The title's menus as in the original: Options (effects, music and dialogue volumes, mono or stereo, Controller Configuration), Credits, Load Saved Game and Quit; and ours added to them: Video, and a controller page in Controller Configuration.
- The pause (Esc or Start): Resume Game, Quit Game and Options, with Controller Setup and Video.
- The game in the language of your copy: English, Spanish or French (texts and voices).
- The levels: the prerendered backgrounds with their foreground, the cameras changing as in the game, the walls and floors, the game's scripts, and the puzzle screens.
- Carnby and Aline with the game's controls: walk, run, turn, walk back, half turn, aim and shoot.
- The flashlight lighting the scene, its flare, the hand light and the characters' shadow.
- The radio talks with their voices, the monsters, the music and the sounds, the rain and the lightning.
- The game's inventory: weapons, objects, documents and the notebook, with Equip, Examine (the item in 3D), Reload, Use, Combine, Split and Consult (the books, page by page).
- The weapons' muzzle flash and smoke.
- Saving and loading: quick save (F5, F8) and the talisman's save slots, keeping the items taken.
- The game's map, with the levels visited, the hero, the doors and the keys.
- Pushing furniture, the mirrors' reflections on their glass, and the game's waiting fades and messages.
- Moving lips: the heroes and every person who talks in the scenes and the radio calls move their mouths with their voices.
- **The tools menu (F1, or Back on a controller)**, with the game paused: HD backgrounds and HD textures on or off, moving lips, film grain, a finer flashlight (lit at each pixel), anisotropic filtering, and exporting the game's backgrounds, masks and textures.
- **Improved backgrounds**: a first set of the game's backgrounds redrawn at 2560×1920, downloaded from the launcher (HD backgrounds).
- HD backgrounds and textures of your own: export every background, mask and texture of the game (F1 menu), improve them, and the engine uses yours at any size, as loose files or in a texture pack (see the [modding guide](MODDING.md)).
- Video options: fullscreen or window, resolution up to 4K, antialiasing, frame rate, vertical sync, soft or original shadows, and the graphics API (Direct3D 11, Direct3D 12 or Vulkan on Windows; Vulkan or OpenGL on Linux; Metal on macOS; Vulkan or OpenGL ES on Android).
- **Windows and Linux** (64-bit), and **macOS** and **Android** (experimental).
- A launcher that finds the game and checks its files, in English, Spanish and French, and updates itself from GitHub (it asks first; your settings, saves and copy of the game are kept).
- Modern controllers (Xbox, PlayStation, Switch and others), with the original tank controls or a modern free movement.

If something behaves differently from the original, please [report it](#reporting-a-problem).

## Requirements

- **Windows** 10 or 11, 64-bit, with a graphics card that supports Direct3D 11 (or Direct3D 12 or Vulkan).
- Or **Linux**, 64-bit, from 2023 or newer (glibc 2.38: Ubuntu 24.04, Fedora 39, SteamOS 3.6 and later), with Vulkan or OpenGL 3.3.
- Or **macOS** 11 or newer, Apple Silicon or Intel (experimental, see [On macOS](#on-macos-experimental)).
- Or **Android** 7 or newer, 64-bit (arm64), with about 1.5 GB free (experimental, see [On Android](#on-android-experimental)).
- Your own copy of *Alone in the Dark: The New Nightmare* for PC.

## Running without the launcher

```
NewNightmare.exe --data "<folder of the game>" [--renderer d3d11|d3d12|vulkan] [--level N --camera N]
./NewNightmare --data "<folder of the game>" [--renderer vulkan|opengl]   (Linux)
./NewNightmare --data "<folder of the game>"                              (macOS)
```

Development builds (the default, see Building) also have viewer keys to test the game: Page Up/Down cameras, Home/End levels, F2 renderer, F3 light, F4 foreground, C character, G/H hands, N/B/K animations, J actors, P sounds, the middle mouse button places the hero; and `--level N` starts directly in that level, without the videos and the title.

The engine finds the game by itself: the folder given with `--data`, the one it found before, the package's `UserData\Game`, its own folder or the one where GOG installed the game; if none, it asks once for the folder and remembers it (in `UserData\settings.ini`).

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
| Tools menu (HD backgrounds, moving lips, export the backgrounds) | F1 |

### Controllers

Modern controllers work out of the box (Xbox, PlayStation, Switch Pro and most others, through SDL3), and they vibrate with the shots and the game's events. There are two ways to move:

- **Tank controls**, as in the original, with the **D-pad**: up walks forward, down walks back, left and right turn.
- **Modern movement** with the **left stick**: the hero walks or runs where the stick points, relative to the camera.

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

## Improved backgrounds

The game's backgrounds redrawn at 2560×1920 are a texture pack the launcher can download: **HD backgrounds** → **Download** (it goes to `UserData`; **Remove** deletes it). It is a work in progress: the cameras not done yet look as in the original. In the game, **F1** → **HD backgrounds** turns them on and off.

## Modding

Backgrounds, masks, the textures of the 3D models and the pictures of the menus can be replaced with your own, at any size, as loose files in `UserData` or in one texture pack (`.texture`). F1 exports the game's own pictures to start from. See the **[modding guide](MODDING.md)**.

## Folders

Everything the programs write goes to the `UserData` folder next to them: the options (`settings.ini`), the saved games, the log of the last two sessions (`play.log`, `play.prev.log`), what F1 exports (`Exports`), the launcher's choices (`launcher.ini`) and what its check read (`fileCheck.cfg`), the texture packs (`.texture`) and your own pictures. The game's folder is only read. `UserData\Game` may hold a copy of the game. Updates are downloaded to an `Update` folder next to the launcher, removed the next time it opens; the launcher only connects to the internet to look for them (GitHub) and to download the improved backgrounds when you ask for them, and the game never connects to the internet.

## Reporting a problem

Found a bug? Please open an [issue](https://github.com/nayo186/TheNewNightmareClassicReborn/issues) and tell us:

- what happened and what you were doing (in which place of the game, if you can);
- with which hero: Carnby or Aline;
- where your copy comes from (GOG or the CD) and its language;
- your system (Windows, Linux or macOS, and its version) and graphics card (or Mac model).

Please attach `UserData\play.log` (the game's log of that session; if you played again after the problem, `play.prev.log`). A screenshot or a short video of the problem helps a lot, and so does a save made just before it: the files `save00.sav`...`save15.sav` (the talisman's slots) or `quick.sav` (F5) in the `UserData` folder next to `Launcher.exe`. GitHub does not accept `.sav` files, so put the save in a `.zip` first.

## Planned

What comes next depends on how the work goes:

- Playing the whole game from start to end with Carnby and Aline.
- Possibly a **widescreen** view, as in Alone in the Dark: Classic Reborn.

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

`getFFmpeg.py --macos` builds a small FFmpeg from its source (only what plays the game's Bink videos), for Apple Silicon and Intel, in a few minutes. `makeRelease.py` builds both programs for both kinds of Mac (macOS 11 or newer) and makes the package in `release/`. On GitHub, `.github/workflows/macos-check.yml` builds and checks the Mac version on a Mac without the game (`tools/checkMetalShaders.py` compiles every Metal shader with Apple's compiler; `NewNightmare --check-renderer` draws a test picture), and `release-macos.yml` attaches the Mac package to each release.

### Android

With Android's SDK (build-tools, platform 35, CMake 3.22.1) and NDK r27c, JDK 17 and, for FFmpeg, Linux (WSL on Windows):

```
ANDROID_NDK_HOME=<NDK for Linux> python3 tools/getFFmpeg.py --android
cd android
gradlew assembleDebug
```

`getFFmpeg.py --android` builds the same small FFmpeg as on macOS for arm64 phones into `ThirdParty/ffmpeg-android`. The game and the launcher are one library (`libmain.so`) in one app: the launcher runs first and Play goes on into the game. Android cannot compile the shaders while building: `python tools/makeAndroidShaders.py` compiles them on the PC (OpenGL ES and Vulkan) into `src/platform/shaders/android`. `python tools/makeRelease.py <version> --android` builds the signed `.apk` for players (the key is given with the environment variables `CLASSIC_REBORN_KEYSTORE`, `CLASSIC_REBORN_KEYSTORE_PASSWORD`, `CLASSIC_REBORN_KEY_ALIAS` and `CLASSIC_REBORN_KEY_PASSWORD`).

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

- **Alone in the Dark: The New Nightmare** was created by Darkworks and published by Infogrames. This project contains none of its data and is not affiliated with its rights holders.
- Libraries: [bgfx](https://github.com/bkaradzic/bgfx) and [bgfx.cmake](https://github.com/bkaradzic/bgfx.cmake) (BSD 2-Clause), [SDL3](https://github.com/libsdl-org/SDL) (zlib license), [zlib](https://zlib.net) (zlib license), [Dear ImGui](https://github.com/ocornut/imgui) (MIT) and [FFmpeg](https://ffmpeg.org) (LGPL, as shared libraries, built from its source with only what plays the Bink videos), and [stb](https://github.com/nothings/stb) (public domain, within bgfx) for the pictures. Each keeps its own license in its folder, and the package has them in `licenses`.
- The launcher's font is [Inter](https://rsms.me/inter/) (SIL Open Font License). Its cover and picture are the game's on GOG and belong to their owners.

## Thanks

To everyone who played and tested the earlier Classic Reborn projects, reported problems and supported them: this one exists thanks to you.

## License

GNU General Public License v3: see [LICENSE](LICENSE). The libraries in `ThirdParty` keep their own licenses.

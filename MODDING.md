# Modding guide

This guide is for anyone who wants to change how *Alone in the Dark: The New Nightmare* looks: new backgrounds, redrawn masks, new textures for the 3D models, other pictures for the menus. Everything you add goes into the **`UserData`** folder, next to `Launcher.exe` (on Linux, next to `Launcher`). The game's files are never changed: to go back to the original, remove your files.

## What you can change

| What | Where it goes | Section |
| --- | --- | --- |
| Backgrounds (the prerendered pictures of the cameras) | `UserData\Backgrounds` | [Backgrounds](#backgrounds) |
| Masks (the parts of a background that pass in front of the characters) | `UserData\Masks` | [Masks](#masks) |
| Textures of the 3D models (characters, monsters, weapons, objects) | `UserData\Textures` | [Model textures](#model-textures) |
| Pictures of the menus (the title's logo, the book, the portraits) | `UserData\Menus` | [Menu pictures](#menu-pictures) |
| All of them in one file (texture pack) | `UserData\<name>.texture` | [Texture packs](#texture-packs-texture) |
| Another edition's language (language pack) | `UserData\Languages\<language>.language` | [Language packs](#language-packs-language) |

**Not yet:** the sounds, the music, the videos and the texts (but a whole language of another edition can be added: [language packs](#language-packs-language)).

## Where your files go

```
UserData/
├── nayo_NewNightmareV2.texture   texture packs (one file with pictures), any name
├── Backgrounds/                  backgrounds (PNG, JPG, BMP or TGA)
├── Masks/                        masks (PNG)
├── Textures/                     textures of the 3D models
├── Menus/                        pictures of the menus
├── Languages/                    language packs (French.language...)
└── Exports/                      what F1 exports: the originals, to use as a base
    ├── Backgrounds/  Masks/  Textures/  Menus/
```

The game creates these folders the first time it needs them. A mod is shared as these same folders, or as one texture pack (see [Sharing a mod](#sharing-a-mod)).

## Before you start

1. In the game, press **F1** (the tools menu; the game waits while it is open).
2. **Export backgrounds and masks** writes the game's own pictures to `UserData\Exports\Backgrounds` and `UserData\Exports\Masks`, and the menu pictures to `UserData\Exports\Menus`. It goes through every camera of the game: about three minutes and 1.2 GB. **Export model textures** writes the textures of the 3D models to `UserData\Exports\Textures` in a few seconds.
3. The exported pictures are your starting point, and their names are the names your files must have.
4. **HD backgrounds: On** (F1) uses your backgrounds, masks and menu pictures; **HD textures: On** uses your textures. Both are on unless you switch them off.

`play.log` (in `UserData`) names the backgrounds it uses when a camera is shown, for example `custom background: L030_C01_D L030_C01_S (2560x1920)`, and lists the texture packs found when the game opens.

## Backgrounds

Each camera of the game has up to three pictures of 640×480:

- `L021_C04_D`: the camera in the dark (as the game shows it without light);
- `L021_C04_B`: the same with the level's lights on (only some cameras have it);
- `L021_C04_S`: the camera fully lit, which the flashlight reveals where its beam falls.

`L021` is the level (the game's `levels\21` folder) and `C04` the camera.

**Format:** PNG or JPG (also BMP and TGA). JPG is much lighter for big pictures.

**Size:** any, in the 4:3 shape of the original (1280×960, 2560×1920...). The game shows the original's 640×480 area: a picture of another shape is stretched to it.

**Make the three pictures of a camera match.** The flashlight mixes the dark picture (`_D`) and the lit one (`_S`) where its beam falls: if they are not drawn the same, the lit area will show another picture. Change both, at the same size.

**Keep the layout.** The characters walk on the floor of the original picture, and the objects stand where they stood: your picture must keep the walls, floor and furniture in the same places, or the characters will float or walk through things.

**Example:** take `Exports\Backgrounds\L030_C01_D.png` and `L030_C01_S.png`, enlarge or repaint them, and save them as `UserData\Backgrounds\L030_C01_D.jpg` and `L030_C01_S.jpg`.

## Masks

A mask says which parts of a background pass in front of the characters: a tree, a column, a railing.

**Name:** `L021_C04_D_mask` (for the dark picture and the lit one) and `L021_C04_B_mask` (for the picture with the lights on), as exported.

**What it is:** the whole sheet of the game's picture: 1024 pixels wide, the 640×480 picture at its top left and, under it and at its side, the cut-out objects of the foreground. **White** is what covers the characters; black lets them be seen.

**Format:** PNG (a mask's edges must be exact; JPG would blur them). **Size:** any, in the shape of the exported mask (2048 wide for a background twice as large, and so on).

Masks only matter when your picture moves or redraws an object in front of the characters: with the same layout, the game's own masks keep working, also under a larger background.

## Model textures

Every texture of the game's 3D models (the heroes, monsters, hands and weapons, the objects of the levels, the items, the puzzles) can be replaced.

**Name:** `T128_1A2B3C4D`, as exported: its size in the game and a number made from its pixels. The same texture is in many files (Carnby is in most levels), but it is one picture: change it once. `Exports\Textures\Textures.txt` says in which of the game's files each one is.

**Format:** PNG or JPG (also BMP and TGA), **square**, any size up to 4096 (a picture that is not square is made square). Where the game's texture is see-through, it stays so.

## Menu pictures

The pictures of the menus, as **Export backgrounds and masks** writes them to `Exports\Menus`: the logo of the title (`LOGO_FRONT`), the book of the menus (`BMP_OLDBOOK`), the heroes' portraits (`BMP_CARNBY`, `BMP_ALINE`...). Save yours with the same name in `UserData\Menus`, PNG or JPG, at any size. They are used while **HD backgrounds** is on.

## Texture packs (.texture)

A texture pack is your backgrounds, masks, textures and menu pictures in **one file**, instead of the folders: a player only has to put that file in its place. Folders are best while you are making a mod; a pack is best to share a finished one.

It is an ordinary ZIP file with another extension, its files kept **without compression** (the pictures are already compressed), so 7-Zip or any ZIP program can open it to see what it holds. The game reads each picture straight from it; nothing is extracted.

- **Where:** in `UserData` itself, e.g. `UserData\nayo_NewNightmareV2.texture`. Any name; putting the game and a version in it helps.
- **Inside:** the same folders as `UserData`, with the same file names:

  ```
  mypack.texture
  ├── Backgrounds/   L001_C01_D.jpg, L001_C01_S.jpg...
  ├── Masks/         L001_C01_D_mask.png...
  ├── Textures/      T128_1A2B3C4D.png...
  └── Menus/         LOGO_FRONT.png...
  ```

- **Making one:** put your files in the folders of `UserData` as usual, then `python tools/makeTexturePack.py "<UserData folder>" mypack.texture` (add `Backgrounds Masks`... to take only some folders). With 7-Zip: select the folders, add them to a ZIP with the compression level **Store**, and rename the `.zip` to `.texture`. A compressed ZIP works too, a little slower. It must be under 4 GB.
- **The order:** a loose file in the folders comes before the same file in a pack, so a pack you downloaded can be corrected with one loose file. With several packs, the one whose name comes first wins where both have a picture.
- **HD backgrounds** and **HD textures** (F1) must be on, as for loose files.
- `play.log` says which packs were found when the game opens: `texture pack mypack.texture: 710 pictures`. A pack added while the game runs is read the next time it opens.
- **The improved backgrounds** are a texture pack the launcher can download: **HD backgrounds** → **Download**. It goes to `UserData` like any other pack, and **Remove** deletes it.
- **To remove a pack**, delete its file. To stop using it for a while, rename its extension (e.g. `.texture.off`).

## Language packs (.language)

A language pack is one GOG edition's own files (its voices, texts, levels, objects, books, menus, videos and `alone4.exe`) in a single file. With it, any other edition plays in that language: the game reads every file the pack has from it instead of the game's folder.

- **Making one:** install that language from GOG for a moment (GOG Galaxy, the game's settings, *Language*), then `python tools/makeLanguagePack.py "<the game's GOG folder>" French.language`. It takes only the files that are not the same in every edition, as the launcher knows them (the French one: 1,896 files, about 450 MB). Then the game can go back to your usual language.
- **Where:** `UserData\Languages\<language>.language`, e.g. `UserData\Languages\French.language`.
- **Choosing it:** the launcher shows **Game language** under **Play** when there is a pack: the game's own language, or each pack. Without the launcher: `NewNightmare.exe --language French`.
- It is a ZIP without compression, like a texture pack; the videos are played straight from it.
- `play.log` says it is used: `language pack: Languages/French.language (1896 files)`.
- These are the game's own files: share a pack only with whoever owns that edition, never publicly.

## Sharing a mod

- **Share only your own work:** pictures you painted or made. **Never** the files of the game, or its pictures exported as they are: everyone needs their own copy of the game.
- **Share the folders as they go in `UserData`**, so a player can copy them as they are, or the same files in one [texture pack](#texture-packs-texture). For example:

  ```
  My HD backgrounds/
  ├── Backgrounds/   L001_C01_D.jpg, L001_C01_S.jpg...
  └── Masks/         L001_C01_D_mask.png...
  ```

- The pictures are the same in every edition of the game (GOG, CD, every language): a mod works with all of them.
- A short text with what it changes and how to remove it (delete the files) helps players.

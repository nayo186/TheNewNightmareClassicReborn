"""Makes a texture pack (src/platform/texturePack.h): one .texture file, a ZIP
without compression, with the player's pictures as the UserData folder has
them:
  Backgrounds/L001_C01_D.jpg ...   the backgrounds of the cameras
  Masks/L001_C01_D_mask.png ...    their masks
  Textures/T128_1A2B3C4D.png ...   the textures of the 3D models
  Menus/LOGO_FRONT.png ...         the pictures of the menus
The pictures are PNG and JPG, already compressed: storing them as they are
lets the game read each one straight from the file. Only those folders go in
(never Exports, the saves or the settings).

Usage:
  python tools/makeTexturePack.py <UserData folder> <pack.texture> [folders]
  folders: all four when not given (e.g. Backgrounds Masks)
  e.g. python tools/makeTexturePack.py build/vs2026/bin/RelWithDebInfo/UserData nayo_NewNightmareV1.texture
The game reads packs under 4 GB (no ZIP64).
"""
import os
import sys
import zipfile

FOLDERS = ['Backgrounds', 'Masks', 'Textures', 'Menus']
EXTENSIONS = ('.png', '.jpg', '.jpeg', '.bmp', '.tga')


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    user_data, output = sys.argv[1], sys.argv[2]
    wanted = {f.lower() for f in sys.argv[3:]}
    folders = [f for f in FOLDERS if not wanted or f.lower() in wanted]
    files = []
    for folder in folders:
        root = os.path.join(user_data, folder)
        if not os.path.isdir(root):
            continue
        for name in sorted(os.listdir(root)):
            path = os.path.join(root, name)
            if os.path.isfile(path) and name.lower().endswith(EXTENSIONS):
                files.append((path, folder + '/' + name))
    if not files:
        print('no pictures in', user_data, '(' + ', '.join(folders) + ')')
        return 1
    with zipfile.ZipFile(output, 'w', zipfile.ZIP_STORED) as pack:
        for path, name in files:
            pack.write(path, name)
    counts = {}
    for _, name in files:
        folder = name.split('/')[0]
        counts[folder] = counts.get(folder, 0) + 1
    for folder in folders:
        if folder in counts:
            print(f'{folder}: {counts[folder]} pictures')
    size = os.path.getsize(output)
    print(f'{output}: {len(files)} pictures, {size} bytes ({size / 1e6:.1f} MB)')
    if size >= 4 * 1024 ** 3:
        print('too large: the game reads packs under 4 GB')
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())

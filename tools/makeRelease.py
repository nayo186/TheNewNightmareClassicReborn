"""Builds the portable package for players (Windows x64) into release/:
NewNightmareClassicReborn-<version>-windows-x64.zip, made to unzip and play.

It configures its own build folder (build/release) without the development
tools (NEWNIGHTMARE_DEV_TOOLS=OFF) and with the version, builds Release and
puts together:
  Launcher.exe, NewNightmare.exe and FFmpeg's DLLs
  README.md, LICENSE and the licences of the libraries and the font (licenses/)
  UserData/Game/, where the game's files may be copied (optional: the
  launcher also finds GOG's installation or any folder chosen)

Usage:
  python tools/makeRelease.py <version> [--cmake <cmake.exe>]
  (FFmpeg first: python tools/getFFmpeg.py)
"""
import os
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
VS2026_CMAKE = r'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'

LICENSES = [
    ('ThirdParty/SDL/LICENSE.txt', 'SDL3.txt'),
    ('ThirdParty/bgfx.cmake/bgfx/LICENSE', 'bgfx.txt'),
    ('ThirdParty/bgfx.cmake/bx/LICENSE', 'bx.txt'),
    ('ThirdParty/bgfx.cmake/bimg/LICENSE', 'bimg.txt'),
    ('ThirdParty/imgui/LICENSE.txt', 'Dear-ImGui.txt'),
    ('ThirdParty/ffmpeg/LICENSE.txt', 'FFmpeg.txt'),
    ('src/launcher/assets/fonts/Inter-OFL.txt', 'Inter-OFL.txt'),
]

ZLIB_NOTICE = '''zlib (https://zlib.net)

  Copyright (C) 1995-2017 Jean-loup Gailly and Mark Adler

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
'''

GAME_FOLDER_NOTE = '''Optional: copy here the files of your Alone in the Dark: The New Nightmare
(the whole folder of the game, with its "levels" folder), and the package
plays from this folder wherever it is carried.

Without it, Launcher.exe finds GOG's installation by itself, or lets you
choose the game's folder with Browse...
'''


def run(*args):
    print('>', ' '.join(args))
    subprocess.run(args, check=True)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    version = sys.argv[1]
    cmake = sys.argv[sys.argv.index('--cmake') + 1] if '--cmake' in sys.argv else (
        VS2026_CMAKE if os.path.exists(VS2026_CMAKE) else 'cmake')
    if not os.path.isdir(os.path.join(ROOT, 'ThirdParty', 'ffmpeg', 'bin')):
        print('FFmpeg is missing: python tools/getFFmpeg.py')
        return 1
    build = os.path.join(ROOT, 'build', 'release')
    run(cmake, '-G', 'Visual Studio 18 2026', '-A', 'x64', '-S', ROOT, '-B', build,
        '-DNEWNIGHTMARE_DEV_TOOLS=OFF', '-DNEWNIGHTMARE_VERSION=' + version, '-DNEWNIGHTMARE_DATA=')
    run(cmake, '--build', build, '--config', 'Release', '--target', 'Launcher')

    name = 'NewNightmareClassicReborn-%s-windows-x64' % version
    staging = os.path.join(build, 'package', name)
    shutil.rmtree(staging, ignore_errors=True)
    os.makedirs(os.path.join(staging, 'licenses'))
    os.makedirs(os.path.join(staging, 'UserData', 'Game'))
    binaries = os.path.join(build, 'bin', 'Release')
    for file in os.listdir(binaries):
        if file.endswith(('.exe', '.dll')):
            shutil.copy2(os.path.join(binaries, file), staging)
    shutil.copy2(os.path.join(ROOT, 'README.md'), staging)
    shutil.copy2(os.path.join(ROOT, 'LICENSE'), staging)
    for source, target in LICENSES:
        shutil.copy2(os.path.join(ROOT, source), os.path.join(staging, 'licenses', target))
    with open(os.path.join(staging, 'licenses', 'zlib.txt'), 'w', newline='\r\n') as f:
        f.write(ZLIB_NOTICE)
    with open(os.path.join(staging, 'UserData', 'Game', 'Put the game here (optional).txt'), 'w', newline='\r\n') as f:
        f.write(GAME_FOLDER_NOTE)

    out = os.path.join(ROOT, 'release')
    os.makedirs(out, exist_ok=True)
    package = os.path.join(out, name + '.zip')
    with zipfile.ZipFile(package, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for folder, _, files in os.walk(staging):
            for file in files:
                path = os.path.join(folder, file)
                z.write(path, os.path.relpath(path, staging))
    print(package, os.path.getsize(package) // 1024, 'KB')
    return 0


if __name__ == '__main__':
    sys.exit(main())

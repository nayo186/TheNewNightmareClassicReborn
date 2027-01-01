"""Builds the portable package for players into release/, made to unpack and
play:
  Windows x64: NewNightmareClassicReborn-<version>-windows-x64.zip
  Linux x64:   NewNightmareClassicReborn-<version>-linux-x64.tar.gz (run on
               Linux, or in WSL; a .tar.gz keeps the programs' "executable"
               mark, which a .zip loses)
  macOS:       NewNightmareClassicReborn-<version>-macos.tar.gz (run on a Mac:
               one program for Apple Silicon and Intel, macOS 11 or newer)
  Android:     NewNightmareClassicReborn-<version>-android.apk (--android:
               Gradle's release build of android/, for ARM phones of 64
               and 32 bits, Android 7 or newer)

It configures its own build folder (build/release, build/release-linux,
build/release-macos or $BUILD_DIR) without the development tools (NEWNIGHTMARE_DEV_TOOLS=OFF) and
with the version, builds Release and puts together:
  Launcher and NewNightmare (.exe on Windows) and FFmpeg's DLLs, .so or
  .dylib files
  README.md, MODDING.md, LICENSE and the licences of the libraries and the font (licenses/)
  UserData/Game/, where the game's files may be copied (optional: the
  launcher also finds GOG's installation on Windows, or any folder chosen)
On Linux the C++ runtime goes inside the programs (-static-libstdc++), as on
Windows (/MT): nothing else to install.

Usage:
  python tools/makeRelease.py <version> [--cmake <cmake.exe>]
  python tools/makeRelease.py <version> --android
  (Android: JDK 17 in JAVA_HOME, the Android SDK in ANDROID_HOME with the NDK
  and CMake of android/app/build.gradle, FFmpeg's libraries made with
  tools/getFFmpeg.py --android, and the project's signing key, which Android
  needs to update the app with a newer one: CLASSIC_REBORN_KEYSTORE (the .jks
  file), CLASSIC_REBORN_KEYSTORE_PASSWORD, CLASSIC_REBORN_KEY_ALIAS and
  CLASSIC_REBORN_KEY_PASSWORD)
  (FFmpeg first: python3 tools/getFFmpeg.py --windows in WSL, on Linux with --linux, on macOS
  with --macos)
  In WSL, a build folder on Linux's own disk is much faster:
  BUILD_DIR=~/build/aitd4-release python3 tools/makeRelease.py <version>
"""
import os
import shutil
import subprocess
import sys
import tarfile
import zipfile

LINUX = sys.platform.startswith('linux')
MACOS = sys.platform == 'darwin'
# Linux and macOS: Ninja, a .tar.gz and FFmpeg's libraries beside the programs
UNIX = LINUX or MACOS
FFMPEG_FOLDER = 'ffmpeg-linux' if LINUX else 'ffmpeg-macos' if MACOS else 'ffmpeg'
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
VS2026_CMAKE = r'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'

LICENSES = [
    ('ThirdParty/SDL/LICENSE.txt', 'SDL3.txt'),
    ('ThirdParty/bgfx.cmake/bgfx/LICENSE', 'bgfx.txt'),
    ('ThirdParty/bgfx.cmake/bx/LICENSE', 'bx.txt'),
    ('ThirdParty/bgfx.cmake/bimg/LICENSE', 'bimg.txt'),
    ('ThirdParty/imgui/LICENSE.txt', 'Dear-ImGui.txt'),
    ('ThirdParty/%s/LICENSE.txt' % FFMPEG_FOLDER, 'FFmpeg.txt'),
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

Launcher.exe looks here first. Without it, choose the game's folder
(GOG's or Steam's installation, or a CD) with Browse...
'''

GAME_FOLDER_NOTE_LINUX = '''Optional: copy here the files of your Alone in the Dark: The New Nightmare
(the whole folder of the game, with its "levels" folder; the GOG version for
Windows, installed with GOG's installer, Heroic or Wine), and the package
plays from this folder wherever it is carried.

Without it, choose the game's folder in Launcher with Browse...
'''

GAME_FOLDER_NOTE_MACOS = '''Optional: copy here the files of your Alone in the Dark: The New Nightmare
(the whole folder of the game, with its "levels" folder, from the GOG version
for Windows installed on a PC), and the package plays from this folder
wherever it is carried.

Without it, choose the game's folder in Launcher with Browse...
'''


def visual_studio(cmake):
    """The newest Visual Studio here (vswhere): its own CMake (it knows it) and
    its generator; the CMake given and Visual Studio 2026 when none is found"""
    vswhere = os.path.join(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                           'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
    if os.path.isfile(vswhere):
        found = subprocess.run([vswhere, '-latest', '-products', '*', '-requires',
                                'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                                '-property', 'installationPath'], capture_output=True, text=True).stdout.strip()
        version = subprocess.run([vswhere, '-latest', '-products', '*', '-requires',
                                  'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                                  '-property', 'installationVersion'], capture_output=True, text=True).stdout.strip()
        if found and version:
            own = os.path.join(found, 'Common7', 'IDE', 'CommonExtensions', 'Microsoft', 'CMake', 'CMake', 'bin',
                               'cmake.exe')
            major = version.split('.')[0]
            year = {'18': '2026', '17': '2022', '16': '2019'}.get(major, '2026')
            return (own if os.path.isfile(own) else cmake), 'Visual Studio %s %s' % (major, year)
    return cmake, 'Visual Studio 18 2026'


def run(*args):
    print('>', ' '.join(args))
    subprocess.run(args, check=True)


def make_android(version):
    """The app for Android, signed, into release/"""
    if not os.path.isfile(os.environ.get('CLASSIC_REBORN_KEYSTORE', '')):
        print("The project's signing key is missing (CLASSIC_REBORN_KEYSTORE)")
        return 1
    if not all(os.path.isdir(os.path.join(ROOT, 'ThirdParty', 'ffmpeg-android', 'lib', abi))
               for abi in ('arm64-v8a', 'armeabi-v7a')):
        print('FFmpeg is missing: python3 tools/getFFmpeg.py --android (in WSL, with the NDK for Linux)')
        return 1
    project = os.path.join(ROOT, 'android')
    # The licences inside the app (assets/licenses), as in the other packages:
    # the project's, the libraries' (FFmpeg's of its Android build) and the font's
    licences = os.path.join(project, 'app', 'build', 'licenseAssets', 'licenses')
    shutil.rmtree(licences, ignore_errors=True)
    os.makedirs(licences)
    shutil.copy2(os.path.join(ROOT, 'LICENSE'), os.path.join(licences, 'LICENSE.txt'))
    for source, target in LICENSES:
        source = source.replace('ThirdParty/%s/' % FFMPEG_FOLDER, 'ThirdParty/ffmpeg-android/')
        shutil.copy2(os.path.join(ROOT, source), os.path.join(licences, target))
    with open(os.path.join(licences, 'zlib.txt'), 'w', newline='\n') as f:
        f.write(ZLIB_NOTICE)
    gradle = os.path.join(project, 'gradlew.bat' if os.name == 'nt' else 'gradlew')
    subprocess.run([gradle, 'assembleRelease', '--no-daemon', '-PnewNightmareVersion=' + version],
                   cwd=project, check=True)
    apk = os.path.join(project, 'app', 'build', 'outputs', 'apk', 'release', 'app-release.apk')
    if not os.path.isfile(apk):
        print('No signed app was made (' + apk + ')')
        return 1
    out = os.path.join(ROOT, 'release')
    os.makedirs(out, exist_ok=True)
    package = os.path.join(out, 'NewNightmareClassicReborn-%s-android.apk' % version)
    shutil.copy2(apk, package)
    print(package, os.path.getsize(package) // 1024, 'KB')
    return 0


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    version = sys.argv[1]
    if '--android' in sys.argv:
        return make_android(version)
    cmake = sys.argv[sys.argv.index('--cmake') + 1] if '--cmake' in sys.argv else (
        VS2026_CMAKE if os.path.exists(VS2026_CMAKE) else 'cmake')
    ffmpeg = os.path.join(ROOT, 'ThirdParty', FFMPEG_FOLDER, 'lib' if UNIX else 'bin')
    if not os.path.isdir(ffmpeg):
        print('FFmpeg is missing: python3 tools/getFFmpeg.py' + (' --linux' if LINUX else ' --macos' if MACOS else ' --windows (in WSL)'))
        return 1
    build = os.environ.get('BUILD_DIR') or os.path.join(
        ROOT, 'build', 'release-linux' if LINUX else 'release-macos' if MACOS else 'release')
    build = os.path.expanduser(build)
    if LINUX:
        run(cmake, '-G', 'Ninja', '-S', ROOT, '-B', build, '-DCMAKE_BUILD_TYPE=Release',
            '-DNEWNIGHTMARE_DEV_TOOLS=OFF', '-DNEWNIGHTMARE_VERSION=' + version, '-DNEWNIGHTMARE_DATA=',
            '-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc')
        run(cmake, '--build', build, '--target', 'Launcher', 'NewNightmare')
    elif MACOS:
        # Both kinds of Mac in each program; the C++ runtime is macOS's own
        run(cmake, '-G', 'Ninja', '-S', ROOT, '-B', build, '-DCMAKE_BUILD_TYPE=Release',
            '-DNEWNIGHTMARE_DEV_TOOLS=OFF', '-DNEWNIGHTMARE_VERSION=' + version, '-DNEWNIGHTMARE_DATA=',
            '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64', '-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0')
        run(cmake, '--build', build, '--target', 'Launcher', 'NewNightmare')
    else:
        cmake, generator = visual_studio(cmake)
        run(cmake, '-G', generator, '-A', 'x64', '-S', ROOT, '-B', build,
            '-DNEWNIGHTMARE_DEV_TOOLS=OFF', '-DNEWNIGHTMARE_VERSION=' + version, '-DNEWNIGHTMARE_DATA=')
        run(cmake, '--build', build, '--config', 'Release', '--target', 'Launcher')

    name = 'NewNightmareClassicReborn-%s-%s' % (version, 'linux-x64' if LINUX else 'macos' if MACOS else 'windows-x64')
    staging = os.path.join(build, 'package', name)
    shutil.rmtree(staging, ignore_errors=True)
    os.makedirs(os.path.join(staging, 'licenses'))
    os.makedirs(os.path.join(staging, 'UserData', 'Game'))
    binaries = os.path.join(build, 'bin', 'Release')
    for file in os.listdir(binaries):
        if LINUX:
            wanted = file in ('Launcher', 'NewNightmare') or '.so.' in file
        elif MACOS:
            wanted = file in ('Launcher', 'NewNightmare') or (file.endswith('.dylib') and file.count('.') == 2)
        else:
            wanted = file.endswith(('.exe', '.dll'))
        if wanted:
            shutil.copy2(os.path.join(binaries, file), staging)
    newline = '\n' if UNIX else '\r\n'
    shutil.copy2(os.path.join(ROOT, 'README.md'), staging)
    shutil.copy2(os.path.join(ROOT, 'MODDING.md'), staging)
    shutil.copy2(os.path.join(ROOT, 'LICENSE'), staging)
    for source, target in LICENSES:
        shutil.copy2(os.path.join(ROOT, source), os.path.join(staging, 'licenses', target))
    with open(os.path.join(staging, 'licenses', 'zlib.txt'), 'w', newline=newline) as f:
        f.write(ZLIB_NOTICE)
    with open(os.path.join(staging, 'UserData', 'Game', 'Put the game here (optional).txt'), 'w', newline=newline) as f:
        f.write(GAME_FOLDER_NOTE_LINUX if LINUX else GAME_FOLDER_NOTE_MACOS if MACOS else GAME_FOLDER_NOTE)

    out = os.path.join(ROOT, 'release')
    os.makedirs(out, exist_ok=True)
    if UNIX:
        package = os.path.join(out, name + '.tar.gz')

        def owned_by_root(info):
            info.uid = info.gid = 0
            info.uname = info.gname = ''
            if os.path.basename(info.name) in ('Launcher', 'NewNightmare') or '.so.' in info.name \
                    or info.name.endswith('.dylib'):
                info.mode = 0o755
            elif info.isfile():
                info.mode = 0o644
            return info

        with tarfile.open(package, 'w:gz', compresslevel=9) as t:
            t.add(staging, arcname=name, filter=owned_by_root)
    else:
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

"""Builds FFmpeg (LGPL, shared, 64-bit) from its source at ffmpeg.org: a small
FFmpeg with only what the engine uses to play the game's Bink videos (the
Bink demuxer and decoders; avcodec, avformat, avutil, swresample and
swscale), its headers and its licence. The binaries are not kept in Git.

  Windows -> ThirdParty/ffmpeg         (python3 tools/getFFmpeg.py --windows, in WSL)
  Linux   -> ThirdParty/ffmpeg-linux   (python3 tools/getFFmpeg.py --linux)
  macOS   -> ThirdParty/ffmpeg-macos   (python3 tools/getFFmpeg.py --macos)
  Android -> ThirdParty/ffmpeg-android (python3 tools/getFFmpeg.py --android)

--windows builds the DLLs on Linux (WSL) with MinGW-w64 (gcc-mingw-w64-x86-64
and nasm), with import libraries Visual Studio links with. --linux builds it
with the system's gcc (and nasm). On a Mac (with Xcode's command line tools)
--macos builds it once for Apple Silicon and once for Intel, joined into one
set of .dylib files for both (macOS 11 and newer). --android builds it for
ARM phones of 64 and 32 bits (Android 7 and newer) with Android's NDK for Linux or macOS
(ANDROID_NDK_HOME; in WSL on Windows). Each takes a few minutes.

The whole FFmpeg of BtbN's builds (about 110 MB, every format) can still be
downloaded with --full (Windows) or --full --linux.

The folders can live side by side (the same source tree built on Windows and
in WSL).
"""

import hashlib
import io
import tarfile
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zipfile

BASE = "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/"
URL = BASE + "ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip"
URL_LINUX = BASE + "ffmpeg-n8.1-latest-linux64-lgpl-shared-8.1.tar.xz"
LIBRARIES = ("avcodec", "avformat", "avutil", "swresample", "swscale")

# macOS: FFmpeg's own source and what is built of it (LGPL: no --enable-gpl
# nor --enable-nonfree; without anything of the system: --disable-autodetect)
SOURCE_URL = "https://ffmpeg.org/releases/ffmpeg-8.1.tar.xz"
SOURCE_SHA256 = "b072aed6871998cce9b36e7774033105ca29e33632be5b6347f3206898e0756a"
MACOS_ARCHITECTURES = ("arm64", "x86_64")
MACOS_MINIMUM = "11.0"
# Android: the phones the app is built for (android/app/build.gradle): each
# kind with FFmpeg's architecture, the start of the NDK's compiler's name and
# its own options; its oldest Android (API level 24: Android 7)
ANDROID_ABIS = [
    ("arm64-v8a", "aarch64", "aarch64-linux-android", []),
    # 32-bit Android (many TV boxes run it on 64-bit chips)
    ("armeabi-v7a", "arm", "armv7a-linux-androideabi", ["--cpu=armv7-a", "--enable-neon", "--enable-pic"]),
]
ANDROID_API = 24
SMALL_FFMPEG = [
    "--enable-shared", "--disable-static",
    "--disable-programs", "--disable-doc", "--disable-network", "--disable-autodetect",
    "--disable-avdevice", "--disable-avfilter",
    "--disable-everything",
    "--enable-protocol=file", "--enable-demuxer=bink",
    "--enable-decoder=bink", "--enable-decoder=binkaudio_rdft", "--enable-decoder=binkaudio_dct",
    "--enable-swscale", "--enable-swresample",
]


def entries(data, linux):
    """(name, bytes) of every file of the archive"""
    if linux:
        with tarfile.open(fileobj=io.BytesIO(data), mode="r:xz") as archive:
            for member in archive.getmembers():
                if member.isfile():
                    yield member.name, archive.extractfile(member).read()
                elif member.issym():
                    # libavcodec.so -> libavcodec.so.62: keep the real file under each name
                    target = archive.getmember(os.path.normpath(os.path.join(os.path.dirname(member.name), member.linkname)).replace(os.sep, "/"))
                    if target.isfile():
                        yield member.name, archive.extractfile(target).read()
    else:
        archive = zipfile.ZipFile(io.BytesIO(data))
        for name in archive.namelist():
            if not name.endswith("/"):
                yield name, archive.read(name)


def wanted(inner, linux):
    folder = inner.split("/")[0]
    base = os.path.basename(inner)
    if inner == "LICENSE.txt":
        return True
    if folder == "include":
        return inner.split("/")[1] in ["lib" + l for l in LIBRARIES]
    if linux:
        # lib/libavcodec.so and lib/libavcodec.so.62 (the name the program asks for)
        return folder == "lib" and any(base == "lib" + l + ".so" or base.startswith("lib" + l + ".so.") for l in LIBRARIES) \
            and base.count(".") <= 2
    return (folder == "lib" and base in [l + ".lib" for l in LIBRARIES]) \
        or (folder == "bin" and base.endswith(".dll") and base.split("-")[0] in LIBRARIES)


def run(args, folder):
    print(">", " ".join(args))
    subprocess.run(args, cwd=folder, check=True, stdout=subprocess.DEVNULL)


def unpack_source(source_file, prefix):
    """FFmpeg's source (downloaded, or the file given), checked and unpacked
    into a new temporary folder: (that folder, the source's folder)"""
    if source_file:
        data = open(source_file, "rb").read()
    else:
        print("Downloading", SOURCE_URL)
        data = urllib.request.urlopen(SOURCE_URL).read()
    if hashlib.sha256(data).hexdigest() != SOURCE_SHA256:
        sys.exit("FFmpeg's source is not the expected one (SHA-256)")
    work = tempfile.mkdtemp(prefix=prefix)
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:xz") as archive:
        try:
            archive.extractall(work, filter="data")
        except TypeError:  # Python before 3.12
            archive.extractall(work)
    return work, os.path.join(work, os.path.basename(SOURCE_URL)[:-len(".tar.xz")])


def write_licence(source, target, built_for, options):
    """The licence, with where the source comes from and how it was built"""
    with open(os.path.join(source, "COPYING.LGPLv2.1"), encoding="utf-8") as f:
        licence = f.read()
    with open(os.path.join(target, "LICENSE.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("FFmpeg %s (%s), built for %s with:\n  %s\n\n%s"
                % (SOURCE_URL.rsplit("-", 1)[1][:-len(".tar.xz")], SOURCE_URL, built_for, " ".join(options), licence))


def build_macos(target, source_file=None):
    """Builds the small FFmpeg for both kinds of Mac into target"""
    work, source = unpack_source(source_file, "ffmpeg-macos-")
    jobs = str(os.cpu_count() or 4)
    prefixes = []
    for arch in MACOS_ARCHITECTURES:
        folder = os.path.join(work, "build-" + arch)
        prefix = os.path.join(work, "install-" + arch)
        os.makedirs(folder)
        flags = "-arch %s -mmacosx-version-min=%s" % (arch, MACOS_MINIMUM)
        # Built for each architecture on the same Mac: "cross" for one of
        # them; the Intel one without its NASM parts (nothing to install)
        run([os.path.join(source, "configure"), "--prefix=" + prefix, "--install-name-dir=@rpath",
             "--enable-cross-compile", "--target-os=darwin", "--arch=" + arch, "--cc=clang",
             "--extra-cflags=" + flags, "--extra-ldflags=" + flags, "--disable-x86asm"] + SMALL_FFMPEG, folder)
        run(["make", "-j", jobs], folder)
        run(["make", "install"], folder)
        prefixes.append(prefix)

    if os.path.isdir(target):
        shutil.rmtree(target)
    os.makedirs(os.path.join(target, "lib"))
    for library in LIBRARIES:
        # libavcodec.62.dylib: the name the program asks for (@rpath/...);
        # libavcodec.dylib, the same, to link with
        versioned = [n for n in os.listdir(os.path.join(prefixes[0], "lib"))
                     if n.startswith("lib" + library + ".") and n.endswith(".dylib") and n.count(".") == 2]
        if len(versioned) != 1:
            sys.exit("lib%s: not built" % library)
        name = versioned[0]
        out = os.path.join(target, "lib", name)
        subprocess.run(["lipo", "-create", "-output", out] + [os.path.join(p, "lib", name) for p in prefixes], check=True)
        shutil.copy2(out, os.path.join(target, "lib", "lib" + library + ".dylib"))
    for library in LIBRARIES:
        shutil.copytree(os.path.join(prefixes[0], "include", "lib" + library),
                        os.path.join(target, "include", "lib" + library))
    write_licence(source, target, "macOS (%s)" % ", ".join(MACOS_ARCHITECTURES), SMALL_FFMPEG + ["--disable-x86asm"])
    shutil.rmtree(work, ignore_errors=True)
    print(len(LIBRARIES), "libraries for", " and ".join(MACOS_ARCHITECTURES), "in", os.path.normpath(target))


def build_linux(target, source_file=None):
    """Builds the small FFmpeg for 64-bit Linux into target: include/,
    lib/lib*.so.N (the names the program asks for) and lib/lib*.so (the same,
    to link with), and its licence"""
    work, source = unpack_source(source_file, "ffmpeg-linux-")
    folder = os.path.join(work, "build")
    prefix = os.path.join(work, "install")
    os.makedirs(folder)
    run([os.path.join(source, "configure"), "--prefix=" + prefix] + SMALL_FFMPEG, folder)
    run(["make", "-j", str(os.cpu_count() or 4)], folder)
    run(["make", "install"], folder)

    if os.path.isdir(target):
        shutil.rmtree(target)
    os.makedirs(os.path.join(target, "lib"))
    built = os.path.join(prefix, "lib")
    for library in LIBRARIES:
        # libavcodec.so.62 -> libavcodec.so.62.x.y: the real file under both names
        versioned = [n for n in os.listdir(built) if n.startswith("lib" + library + ".so.") and n.count(".") == 2]
        if len(versioned) != 1:
            sys.exit("lib%s: not built" % library)
        real = os.path.realpath(os.path.join(built, versioned[0]))
        for name in (versioned[0], "lib" + library + ".so"):
            shutil.copy2(real, os.path.join(target, "lib", name))
            subprocess.run(["strip", "--strip-unneeded", os.path.join(target, "lib", name)], check=True)
        shutil.copytree(os.path.join(prefix, "include", "lib" + library),
                        os.path.join(target, "include", "lib" + library))
    write_licence(source, target, "Linux (x86_64)", SMALL_FFMPEG)
    shutil.rmtree(work, ignore_errors=True)
    print(len(LIBRARIES), "libraries for Linux in", os.path.normpath(target))


def build_windows(target, source_file=None):
    """Builds the small FFmpeg for 64-bit Windows with MinGW-w64 into target:
    include/, bin/*.dll, lib/*.lib (import libraries for Visual Studio, made
    from FFmpeg's .def files) and its licence. The DLLs need nothing but
    Windows (libgcc inside them, FFmpeg's own Windows threads)"""
    cross = "x86_64-w64-mingw32-"
    if not shutil.which(cross + "gcc"):
        sys.exit("MinGW-w64 was not found: apt install gcc-mingw-w64-x86-64 nasm")
    work, source = unpack_source(source_file, "ffmpeg-windows-")
    folder = os.path.join(work, "build")
    prefix = os.path.join(work, "install")
    os.makedirs(folder)
    options = ["--extra-ldflags=-static-libgcc"]
    run([os.path.join(source, "configure"), "--prefix=" + prefix, "--enable-cross-compile",
         "--target-os=mingw32", "--arch=x86_64", "--cross-prefix=" + cross] + options + SMALL_FFMPEG, folder)
    run(["make", "-j", str(os.cpu_count() or 4)], folder)
    run(["make", "install"], folder)

    if os.path.isdir(target):
        shutil.rmtree(target)
    os.makedirs(os.path.join(target, "bin"))
    os.makedirs(os.path.join(target, "lib"))
    for library in LIBRARIES:
        dlls = [n for n in os.listdir(os.path.join(prefix, "bin")) if n.startswith(library + "-") and n.endswith(".dll")]
        defs = [n for n in os.listdir(os.path.join(prefix, "lib")) if n.startswith(library + "-") and n.endswith(".def")]
        if len(dlls) != 1 or len(defs) != 1:
            sys.exit("%s: not built" % library)
        dll = os.path.join(target, "bin", dlls[0])
        shutil.copy2(os.path.join(prefix, "bin", dlls[0]), dll)
        subprocess.run([cross + "strip", "--strip-unneeded", dll], check=True)
        subprocess.run([cross + "dlltool", "-m", "i386:x86-64", "-d", os.path.join(prefix, "lib", defs[0]),
                        "-D", dlls[0], "-l", os.path.join(target, "lib", library + ".lib")], check=True)
        shutil.copytree(os.path.join(prefix, "include", "lib" + library),
                        os.path.join(target, "include", "lib" + library))
    write_licence(source, target, "Windows (x86_64, MinGW-w64)", options + SMALL_FFMPEG)
    shutil.rmtree(work, ignore_errors=True)
    print(len(LIBRARIES), "libraries for Windows in", os.path.normpath(target))


def build_android(target, source_file=None):
    """Builds the small FFmpeg for ARM phones, 64 and 32 bits, into target:
    include/, lib/<kind>/lib*.so (the names the app asks for) and its
    licence"""
    ndk = os.environ.get("ANDROID_NDK_HOME", "")
    host = "darwin-x86_64" if sys.platform == "darwin" else "linux-x86_64"
    tools = os.path.join(ndk, "toolchains", "llvm", "prebuilt", host)
    if not ndk or not os.path.isdir(tools):
        sys.exit("Android's NDK for %s was not found: set ANDROID_NDK_HOME" % host)
    work, source = unpack_source(source_file, "ffmpeg-android-")
    bin_folder = os.path.join(tools, "bin")
    # Pages of 16 KB, as Android 15 and newer phones may have
    options = ["--extra-ldflags=-Wl,-z,max-page-size=16384"]
    if os.path.isdir(target):
        shutil.rmtree(target)
    for abi, arch, compiler, own in ANDROID_ABIS:
        folder = os.path.join(work, "build-" + abi)
        prefix = os.path.join(work, "install-" + abi)
        os.makedirs(folder)
        run([os.path.join(source, "configure"), "--prefix=" + prefix,
             "--enable-cross-compile", "--target-os=android", "--arch=" + arch,
             "--cc=" + os.path.join(bin_folder, "%s%d-clang" % (compiler, ANDROID_API)),
             "--cxx=" + os.path.join(bin_folder, "%s%d-clang++" % (compiler, ANDROID_API)),
             "--nm=" + os.path.join(bin_folder, "llvm-nm"), "--ar=" + os.path.join(bin_folder, "llvm-ar"),
             "--ranlib=" + os.path.join(bin_folder, "llvm-ranlib"), "--strip=" + os.path.join(bin_folder, "llvm-strip"),
             "--sysroot=" + os.path.join(tools, "sysroot")] + own + options + SMALL_FFMPEG, folder)
        run(["make", "-j", str(os.cpu_count() or 4)], folder)
        run(["make", "install"], folder)
        libraries = os.path.join(target, "lib", abi)
        os.makedirs(libraries)
        for library in LIBRARIES:
            # Android keeps an app's libraries by their plain name
            # (libavcodec.so), the name FFmpeg's Android build gives them
            # inside too
            name = "lib" + library + ".so"
            built = os.path.join(prefix, "lib", name)
            if not os.path.isfile(built):
                sys.exit("%s: not built" % name)
            shutil.copy2(built, os.path.join(libraries, name))
            subprocess.run([os.path.join(bin_folder, "llvm-strip"), "--strip-unneeded", os.path.join(libraries, name)],
                           check=True)
            # The headers are the same for both (the 64-bit ones are kept)
            if not os.path.isdir(os.path.join(target, "include", "lib" + library)):
                shutil.copytree(os.path.join(prefix, "include", "lib" + library),
                                os.path.join(target, "include", "lib" + library))
        print(len(LIBRARIES), "libraries for Android", abi, "in", os.path.normpath(libraries))
    kinds = ", ".join(abi for abi, _, _, _ in ANDROID_ABIS)
    write_licence(source, target, "Android (%s, API level %d)" % (kinds, ANDROID_API), options + SMALL_FFMPEG)
    shutil.rmtree(work, ignore_errors=True)


def main():
    tools = os.path.dirname(os.path.abspath(__file__))
    if "--macos" in sys.argv[1:]:
        rest = [a for a in sys.argv[1:] if a != "--macos"]
        build_macos(os.path.join(tools, "..", "ThirdParty", "ffmpeg-macos"), rest[0] if rest else None)
        return
    if "--android" in sys.argv[1:]:
        rest = [a for a in sys.argv[1:] if a != "--android"]
        build_android(os.path.join(tools, "..", "ThirdParty", "ffmpeg-android"), rest[0] if rest else None)
        return
    if "--windows" in sys.argv[1:]:
        rest = [a for a in sys.argv[1:] if a != "--windows"]
        build_windows(os.path.join(tools, "..", "ThirdParty", "ffmpeg"), rest[0] if rest else None)
        return
    linux = "--linux" in sys.argv[1:]
    if linux and "--full" not in sys.argv[1:]:
        rest = [a for a in sys.argv[1:] if a != "--linux"]
        build_linux(os.path.join(tools, "..", "ThirdParty", "ffmpeg-linux"), rest[0] if rest else None)
        return
    if "--full" not in sys.argv[1:]:
        sys.exit("Windows: python3 tools/getFFmpeg.py --windows (in WSL), or --full for BtbN's whole FFmpeg")
    rest = [a for a in sys.argv[1:] if a not in ("--linux", "--full")]
    target = os.path.join(tools, "..", "ThirdParty", "ffmpeg-linux" if linux else "ffmpeg")
    url = URL_LINUX if linux else URL
    if rest:
        data = open(rest[0], "rb").read()
    else:
        print("Downloading", url)
        data = urllib.request.urlopen(url).read()
    if os.path.isdir(target):
        shutil.rmtree(target)
    kept = 0
    for name, content in entries(data, linux):
        parts = name.split("/", 1)
        if len(parts) < 2 or not parts[1]:
            continue
        inner = parts[1]
        if not wanted(inner, linux):
            continue
        out = os.path.join(target, *inner.split("/"))
        os.makedirs(os.path.dirname(out), exist_ok=True)
        with open(out, "wb") as f:
            f.write(content)
        kept += 1
    print(kept, "files in", os.path.normpath(target))

if __name__ == "__main__":
    main()

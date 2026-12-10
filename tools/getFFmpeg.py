"""Downloads FFmpeg (LGPL, shared, 64-bit; builds of BtbN on GitHub): only
what the engine uses to play the game's Bink videos (headers, libraries and
DLLs or .so files of avcodec, avformat, avutil, swresample and swscale) and
its licence. The binaries are not kept in Git.

  Windows -> ThirdParty/ffmpeg         (python tools/getFFmpeg.py)
  Linux   -> ThirdParty/ffmpeg-linux   (python3 tools/getFFmpeg.py --linux)
  macOS   -> ThirdParty/ffmpeg-macos   (python3 tools/getFFmpeg.py --macos)

There are no such builds for macOS: on a Mac (with Xcode's command line
tools) --macos downloads FFmpeg's source from ffmpeg.org and builds a small
FFmpeg with only the Bink demuxer and decoders, once for Apple Silicon and
once for Intel, joined into one set of .dylib files for both (macOS 11 and
newer). It takes a few minutes.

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


def build_macos(target, source_file=None):
    """Builds the small FFmpeg for both kinds of Mac into target"""
    if source_file:
        data = open(source_file, "rb").read()
    else:
        print("Downloading", SOURCE_URL)
        data = urllib.request.urlopen(SOURCE_URL).read()
    if hashlib.sha256(data).hexdigest() != SOURCE_SHA256:
        sys.exit("FFmpeg's source is not the expected one (SHA-256)")
    work = tempfile.mkdtemp(prefix="ffmpeg-macos-")
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:xz") as archive:
        try:
            archive.extractall(work, filter="data")
        except TypeError:  # Python before 3.12
            archive.extractall(work)
    source = os.path.join(work, os.path.basename(SOURCE_URL)[:-len(".tar.xz")])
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
    # The licence, with where the source comes from and how it was built
    with open(os.path.join(source, "COPYING.LGPLv2.1"), encoding="utf-8") as f:
        licence = f.read()
    with open(os.path.join(target, "LICENSE.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("FFmpeg %s (%s), built for macOS (%s) with:\n  %s\n\n%s"
                % (SOURCE_URL.rsplit("-", 1)[1][:-len(".tar.xz")], SOURCE_URL, ", ".join(MACOS_ARCHITECTURES),
                   " ".join(SMALL_FFMPEG + ["--disable-x86asm"]), licence))
    shutil.rmtree(work, ignore_errors=True)
    print(len(LIBRARIES), "libraries for", " and ".join(MACOS_ARCHITECTURES), "in", os.path.normpath(target))


def main():
    tools = os.path.dirname(os.path.abspath(__file__))
    if "--macos" in sys.argv[1:]:
        rest = [a for a in sys.argv[1:] if a != "--macos"]
        build_macos(os.path.join(tools, "..", "ThirdParty", "ffmpeg-macos"), rest[0] if rest else None)
        return
    linux = "--linux" in sys.argv[1:]
    rest = [a for a in sys.argv[1:] if a != "--linux"]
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

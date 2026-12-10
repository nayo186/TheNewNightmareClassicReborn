"""Downloads FFmpeg (LGPL, shared, 64-bit; builds of BtbN on GitHub): only
what the engine uses to play the game's Bink videos (headers, libraries and
DLLs or .so files of avcodec, avformat, avutil, swresample and swscale) and
its licence. The binaries are not kept in Git.

  Windows -> ThirdParty/ffmpeg         (python tools/getFFmpeg.py)
  Linux   -> ThirdParty/ffmpeg-linux   (python3 tools/getFFmpeg.py --linux)

Both folders can live side by side (the same source tree built on Windows and
in WSL).
"""

import io
import tarfile
import os
import shutil
import sys
import urllib.request
import zipfile

BASE = "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/"
URL = BASE + "ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip"
URL_LINUX = BASE + "ffmpeg-n8.1-latest-linux64-lgpl-shared-8.1.tar.xz"
LIBRARIES = ("avcodec", "avformat", "avutil", "swresample", "swscale")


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


def main():
    linux = "--linux" in sys.argv[1:]
    rest = [a for a in sys.argv[1:] if a != "--linux"]
    tools = os.path.dirname(os.path.abspath(__file__))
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

"""Compiles the Metal versions of the shaders with Apple's own compiler, to
see on a Mac without the game (GitHub's) that macOS accepts every one of
them: bgfx gives Metal their source, compiled only when the game draws with
them.

  python3 tools/checkMetalShaders.py <build folder>

Reads <build folder>/src/shaders/metal/*.sc.bin.h (made by shaderc while
building on macOS) and runs `xcrun -sdk macosx metal` on the source inside
each. Needs Xcode. Exit 1 if one fails.
"""

import glob
import os
import re
import struct
import subprocess
import sys
import tempfile

START = b"#include <metal_stdlib>"


def metal_source(header):
    """The Metal source inside a shader header of shaderc (--bin2c): the
    bytes of the C array; the source follows its 32-bit length"""
    with open(header, encoding="utf-8") as f:
        data = bytes(int(h, 16) for h in re.findall(r"0x([0-9a-fA-F]{2})", f.read()))
    at = data.find(START)
    if at < 4:
        return None
    length = struct.unpack("<I", data[at - 4:at])[0]
    return data[at:at + length]


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 1
    headers = sorted(glob.glob(os.path.join(sys.argv[1], "src", "shaders", "metal", "*.sc.bin.h")))
    if not headers:
        print("No Metal shaders in", sys.argv[1])
        return 1
    failed = 0
    with tempfile.TemporaryDirectory() as work:
        for header in headers:
            name = os.path.basename(header)[:-len(".sc.bin.h")]
            source = metal_source(header)
            if source is None:
                print("FAIL", name, "(no Metal source inside)")
                failed += 1
                continue
            path = os.path.join(work, name + ".metal")
            with open(path, "wb") as f:
                f.write(source)
            result = subprocess.run(["xcrun", "-sdk", "macosx", "metal", "-c", path, "-o", path + ".air"],
                                    capture_output=True, text=True)
            if result.returncode != 0:
                print("FAIL", name)
                print(result.stderr)
                failed += 1
            else:
                print("ok  ", name)
    print(len(headers) - failed, "of", len(headers), "shaders compiled")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

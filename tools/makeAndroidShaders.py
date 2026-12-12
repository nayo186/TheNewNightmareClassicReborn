"""Compiles the engine's shaders for Android on the PC.

Building for a phone cannot run bgfx's shader compiler (shaderc is a program
of the PC, and the Android build makes programs for the phone), so the
shaders go into the project already compiled: OpenGL ES 3.0 (essl) and
Vulkan (spirv) headers in src/platform/shaders/android, read by
platform/embeddedShaders.cpp. Run it again after changing any .sc or .sh of
src/platform/shaders:

    python tools/makeAndroidShaders.py [shaderc]

shaderc: bgfx's shader compiler of a PC build (by default the first found in
build/); the headers it makes are the same on every system.
"""

import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
SHADERS = REPO / "src" / "platform" / "shaders"
OUTPUT = SHADERS / "android"
BGFX_SHADER_INCLUDE = REPO / "ThirdParty" / "bgfx.cmake" / "bgfx" / "src"

# Each program: vertex, fragment and its varying file, as src/CMakeLists.txt
PROGRAMS = [
    ("picture_vs", "picture_ps", "picture.varying.def.sc"),
    ("foreground_vs", "foreground_ps", "scene.varying.def.sc"),
    ("model_vs", "model_ps", "scene.varying.def.sc"),
    ("overlay_vs", "overlay_ps", "overlay.varying.def.sc"),
    ("beam_vs", "beam_ps", "scene.varying.def.sc"),
    ("shadow_vs", "shadow_ps", "overlay.varying.def.sc"),
    ("grain_vs", "grain_ps", "overlay.varying.def.sc"),
    ("air_vs", "air_ps", "overlay.varying.def.sc"),
]

# Folder, the arrays' suffix, shaderc's platform and profile (as bgfx's own
# CMake rules: SPIR-V with the Linux platform)
KINDS = [
    ("essl", "essl", "android", "300_es"),
    ("spirv", "spv", "linux", "spirv"),
]


def find_shaderc():
    found = sorted((REPO / "build").glob("**/shaderc.exe")) + sorted((REPO / "build").glob("**/shaderc"))
    return found[0] if found else None


def main():
    shaderc = Path(sys.argv[1]) if len(sys.argv) > 1 else find_shaderc()
    if not shaderc or not shaderc.exists():
        sys.exit("bgfx's shaderc was not found: build the project on the PC first, or give its path")
    count = 0
    for vertex, fragment, varying in PROGRAMS:
        for name, kind in ((vertex, "vertex"), (fragment, "fragment")):
            for folder, suffix, platform, profile in KINDS:
                out_folder = OUTPUT / folder
                out_folder.mkdir(parents=True, exist_ok=True)
                header = out_folder / f"{name}.sc.bin.h"
                command = [
                    str(shaderc), "-f", str(SHADERS / f"{name}.sc"),
                    "-i", str(BGFX_SHADER_INCLUDE), "-i", str(SHADERS),
                    "-o", str(header), "--bin2c", f"{name}_{suffix}",
                    "--platform", platform, "--type", kind, "--profile", profile,
                    "--varyingdef", str(SHADERS / varying), "-O", "3", "--Werror",
                ]
                result = subprocess.run(command, capture_output=True, text=True)
                if result.returncode != 0:
                    print(result.stdout + result.stderr)
                    sys.exit(f"{name} ({folder}) did not compile")
                # Same lines on every system (the repository keeps LF)
                text = header.read_text(encoding="utf-8").replace("\r\n", "\n")
                header.write_bytes(text.encode("utf-8"))
                count += 1
    print(f"{count} shaders in {OUTPUT.relative_to(REPO)}")


if __name__ == "__main__":
    main()

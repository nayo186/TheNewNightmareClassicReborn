"""Makes src/launcher/knownFiles.inc: the game files of each GOG edition we
know (name, size and CRC-32), which the launcher compares with the player's.

Only names, sizes and CRCs go in it, never the files.

Usage:
  python tools/makeKnownFiles.py <English GOG folder> <Spanish files folder>

The Spanish folder only needs the files that differ from the English ones
(the others are the same in both editions).
"""
import os
import sys
import zlib

# Written by the game or by GOG, or not needed to play: never checked
SKIPPED_NAMES = {
    'aitd4.cfg', 'settings.bin', 'keys.bin', 'quick.sav', 'goglog.ini', 'gog.ico', 'support.ico',
    'launch.exe', 'manual.pdf', 'readme.txt', 'launch alone in the dark - the new nightmare.lnk',
    # The CD markers: empty, not in every GOG installation (not in the Spanish one)
    'alone_cd1.dat', 'alone_cd2.dat',
}
SKIPPED_STARTS = ('goggame-', 'unins', '_alone4_')

ENGLISH, SPANISH = 1, 2


def files_of(folder):
    """Each game file of a folder: its name (lower case, '/') -> (size, crc)."""
    found = {}
    for root, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(root, name)
            relative = os.path.relpath(path, folder).replace('\\', '/')
            low = relative.lower()
            if '/' not in low and (low in SKIPPED_NAMES or low.startswith(SKIPPED_STARTS)):
                continue
            if low.startswith('exports/') or low.endswith('.sav'):
                continue
            crc = 0
            with open(path, 'rb') as f:
                while True:
                    block = f.read(1 << 20)
                    if not block:
                        break
                    crc = zlib.crc32(block, crc)
            found[low] = (relative, os.path.getsize(path), crc & 0xFFFFFFFF)
    return found


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1
    english = files_of(sys.argv[1])
    spanish_changed = files_of(sys.argv[2])
    missing = [name for name in spanish_changed if name not in english]
    if missing:
        print('Spanish files not in the English edition:', missing[:10])
        return 1
    lines = []
    for low in sorted(english):
        name, size, crc = english[low]
        if low in spanish_changed:
            _, size_es, crc_es = spanish_changed[low]
            if (size_es, crc_es) != (size, crc):
                lines.append('{ "%s", %d, 0x%08X, kEnglish },' % (name, size, crc))
                lines.append('{ "%s", %d, 0x%08X, kSpanish },' % (name, size_es, crc_es))
                continue
        lines.append('{ "%s", %d, 0x%08X, kEnglish | kSpanish },' % (name, size, crc))
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'launcher', 'knownFiles.inc')
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('// Made by tools/makeKnownFiles.py: the game files of the GOG editions\n')
        f.write('// (name, size, CRC-32, editions). Do not edit by hand\n')
        f.write('\n'.join(lines) + '\n')
    print(len(english), 'files,', sum(1 for l in lines if 'kSpanish }' in l), 'Spanish ones')
    return 0


if __name__ == '__main__':
    sys.exit(main())

"""Makes a language pack (.language, src/util/languagePack.h): the files of
one GOG edition that are not the same in every edition (its voices, levels,
objects, books, menus, videos, alone4.exe...), in one ZIP without
compression, so the game reads each one straight from it. With the pack in
UserData\\Languages, any other edition plays in that language.

Which files go in comes from src/launcher/knownFiles.inc (made by
tools/makeKnownFiles.py): every file of the installation that the game has
(its name is in the table) and that is not the version every GOG edition
shares: one of some editions only, or one of none (an edition not in the
table, such as the Russian one of the CDs, made from its files gathered in
a folder). A file whose name is not in the table is left out.

These are the game's own files: share a pack only with whoever owns that
edition of the game, never publicly.

Usage:
  python tools/makeLanguagePack.py <GOG installation of that edition> <pack.language>
  e.g. python tools/makeLanguagePack.py "C:/GOG Games/Alone in the Dark - The New Nightmare" French.language
"""
import os
import re
import sys
import zipfile
import zlib

ALL_EDITIONS = {'kEnglish', 'kSpanish', 'kFrench', 'kSteam', 'kPortuguese'}
NAMES = {'kEnglish': 'English', 'kSpanish': 'Spanish', 'kFrench': 'French', 'kSteam': 'Steam', 'kPortuguese': 'Portuguese',
         'another': 'not-GOG'}


def known_files():
    """name (lower case, '/') -> {(size, crc): set of editions}."""
    table = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'launcher', 'knownFiles.inc')
    known = {}
    line_format = re.compile(r'\{ "([^"]+)", (\d+), 0x([0-9A-Fa-f]+), ([^}]+) \}')
    with open(table, encoding='utf-8') as f:
        for line in f:
            m = line_format.search(line)
            if m:
                editions = {e.strip() for e in m.group(4).split('|')}
                known.setdefault(m.group(1).lower(), {})[(int(m.group(2)), int(m.group(3), 16))] = editions
    return known


def crc_of(path):
    crc = 0
    with open(path, 'rb') as f:
        while True:
            block = f.read(1 << 20)
            if not block:
                return crc & 0xFFFFFFFF
            crc = zlib.crc32(block, crc)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    folder, output = sys.argv[1], sys.argv[2]
    known = known_files()
    chosen = []
    edition = None
    for root, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(root, name)
            relative = os.path.relpath(path, folder).replace('\\', '/')
            versions = known.get(relative.lower())
            if not versions:
                continue
            editions = versions.get((os.path.getsize(path), crc_of(path)))
            if editions == ALL_EDITIONS:
                continue
            if relative.lower() == 'alone4.exe':
                edition = sorted(editions)[0] if editions else 'another'
            chosen.append((relative, path))
    if edition is None:
        sys.exit('no alone4.exe in ' + folder)
    chosen.sort()
    with zipfile.ZipFile(output, 'w', zipfile.ZIP_STORED, allowZip64=False) as pack:
        for relative, path in chosen:
            pack.write(path, relative)
    print(f'{output}: the {NAMES[edition]} edition, {len(chosen)} files, {os.path.getsize(output) / 1e6:.1f} MB')


if __name__ == '__main__':
    main()

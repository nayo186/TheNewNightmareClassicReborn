"""Makes src/launcher/knownFiles.inc: the game files of each edition we know
(GOG's English, Spanish and French ones, Steam's and the Portuguese CD
edition's: name, size and CRC-32),
which the launcher compares with the player's.

Only names, sizes and CRCs go in it, never the files.

Usage:
  python tools/makeKnownFiles.py <English GOG folder> <Spanish files folder> <French GOG folder> <Steam folder>
      <Portuguese folder>

The Spanish folder only needs the files that differ from the English ones
(the others are the same in both editions). The French one is a whole
installation: it lacks files the others have (Provider). So is Steam's (its
English one: GOG's English edition without GOG's own fix in alone4.exe and
without Provider\\locale, which the English game does not read). The
Portuguese one is the CD edition's files gathered in a folder: its own voices
have names of their own, so it has files the others do not.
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
    # Steam's installer and GOG's leftovers in it
    '259190c_install.vdf', 'goggame.dll', 'gfw_high.ico', 'innosetup_license.txt',
    # The CD editions' links to web pages
    'alone in the dark website.url', 'infogrames website.url', 'spiral house website.url',
}
SKIPPED_STARTS = ('goggame-', 'unins', '_alone4_')

ENGLISH, SPANISH, FRENCH, STEAM, PORTUGUESE = 1, 2, 4, 8, 16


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
    if len(sys.argv) != 6:
        print(__doc__)
        return 1
    english = files_of(sys.argv[1])
    spanish_changed = files_of(sys.argv[2])
    french = files_of(sys.argv[3])
    steam = files_of(sys.argv[4])
    portuguese = files_of(sys.argv[5])
    missing = [name for name in spanish_changed if name not in english]
    if missing:
        print('Spanish files not in the English edition:', missing[:10])
        return 1
    extra = [name for name in french if name not in english]
    if extra:
        print('French files not in the English edition:', extra[:10])
        return 1
    extra = [name for name in steam if name not in english]
    if extra:
        print('Steam files not in the English edition:', extra[:10])
        return 1
    # Provider\locale is the Spanish edition's (the English game does not read
    # it): in the English folder it is a leftover of a Spanish installation
    # switched to English (a new English installation has none)
    leftover = english.pop('provider/locale', None)
    if leftover and 'provider/locale' not in spanish_changed:
        spanish_changed['provider/locale'] = leftover
    names = {ENGLISH: 'kEnglish', SPANISH: 'kSpanish', FRENCH: 'kFrench', STEAM: 'kSteam', PORTUGUESE: 'kPortuguese'}
    lines = []
    for low in sorted(set(english) | set(portuguese) | set(spanish_changed)):
        # Each version of the file and the editions that have it so
        versions = {}
        if low in english:
            name, size, crc = english[low]
            versions[(size, crc)] = ENGLISH
            spanish = spanish_changed.get(low, (name, size, crc))
            versions[spanish[1:]] = versions.get(spanish[1:], 0) | SPANISH
        elif low in spanish_changed:
            name = spanish_changed[low][0]
            versions[spanish_changed[low][1:]] = SPANISH
        else:
            name = portuguese[low][0]
        if low in french:
            versions[french[low][1:]] = versions.get(french[low][1:], 0) | FRENCH
        if low in steam:
            versions[steam[low][1:]] = versions.get(steam[low][1:], 0) | STEAM
        if low in portuguese:
            versions[portuguese[low][1:]] = versions.get(portuguese[low][1:], 0) | PORTUGUESE
        for (s, c), editions in versions.items():
            bits = ' | '.join(names[e] for e in (ENGLISH, SPANISH, FRENCH, STEAM, PORTUGUESE) if editions & e)
            lines.append('{ "%s", %d, 0x%08X, %s },' % (name, s, c, bits))
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'launcher', 'knownFiles.inc')
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('// Made by tools/makeKnownFiles.py: the game files of the GOG, Steam and Portuguese editions\n')
        f.write('// (name, size, CRC-32, editions). Do not edit by hand\n')
        f.write('\n'.join(lines) + '\n')
    print(len(english), 'files,', len(lines), 'lines,', sum(1 for l in lines if 'kFrench' in l), 'French ones,',
          sum(1 for l in lines if 'kFrench' in l and 'kEnglish' not in l), 'only French,',
          sum(1 for l in lines if 'kSteam' in l and 'kEnglish' not in l), 'only Steam,',
          sum(1 for l in lines if 'kPortuguese' in l and 'kEnglish' not in l), 'Portuguese ones not English')
    return 0


if __name__ == '__main__':
    sys.exit(main())

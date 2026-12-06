"""Makes src/core/sceneSpeakers.inc: who says each voice of the scenes (cs\\,
radio\\), for the engine's lip sync.

The PC scenes do not say it (the PC version has no moving mouths), but the
same scenes of the PlayStation 2 version do: their orders 55 and 58 open and
close the hero's mouth, 56 and 59 a character of the scene's (its number),
57 and 60 a thing of the level's (its number). Following the order the
blocks run in, the mouth open when a voice starts is the one that says it.

Only numbers go in the table (voice -> who), never anything of the game's
files. The PS2 disc is not needed to build or play: only to make the table
again.

Usage:
  python tools/makeSceneSpeakers.py <PC game folder> <PS2 disc's files folder>
"""
import os
import struct
import sys

# Who in the table: the hero, a character of the scene (+k), a thing of the
# level (+k), nobody seen (a voice from the radio...)
HERO, MOVER, OBJECT, NOBODY = 0, 1, 1000, -1

BACKSLASH, NEWLINE = chr(92), chr(10)

OPEN = {55: 'hero', 56: 'mover', 57: 'object'}
CLOSE = {58: 'hero', 59: 'mover', 60: 'object'}


def orders(data):
    """The blocks of a scene: each a list of (order, next block or None, args)."""
    table, count = struct.unpack_from('<II', data, 4)
    blocks = []
    for b in range(count):
        at = 0x10 + struct.unpack_from('<I', data, 0x10 + table + 4 * b)[0]
        out = []
        while at + 2 <= len(data):
            number = struct.unpack_from('<H', data, at)[0]
            at += 2
            if number == 0xFFFF:
                break
            following = None
            if number & 0x8000:
                following = struct.unpack_from('<H', data, at)[0]
                at += 2
            size = struct.unpack_from('<H', data, at)[0]
            at += 2
            args = struct.unpack_from('<%di' % (size // 4), data, at)
            at += size
            out.append((number & 0x7FFF, following, args))
        blocks.append(out)
    return blocks


def ps2_files(files_folder):
    """The PS2 scenes: name (CS\\X.RWT) -> bytes, from NOB\\ALONE.NOB by its .FAT."""
    nob = os.path.join(files_folder, 'NOB')
    fat = open(os.path.join(nob, 'ALONE.FAT'), 'rb').read()
    found = {}
    with open(os.path.join(nob, 'ALONE.NOB'), 'rb') as pack:
        for i in range((len(fat) - 0x10) // 0x38):
            entry = fat[0x10 + i * 0x38:0x10 + (i + 1) * 0x38]
            name = entry[:0x28].split(b'\0')[0].decode('latin-1').upper()
            if not (name.startswith('\\CS\\') or name.startswith('\\RADIO\\')):
                continue
            sector, size = struct.unpack_from('<II', entry, 0x28)
            pack.seek(sector * 2048)
            found[name] = pack.read(size)
    return found


def speakers(blocks):
    """Each voice of a scene -> who says it: the mouth open as it starts (the
    one opened last if several), following the blocks from the first."""
    said = {}
    seen = set()
    todo = [(0, ())]
    while todo:
        block, open_mouths = todo.pop(0)
        if block in seen or block >= len(blocks):
            continue
        seen.add(block)
        mouths = list(open_mouths)
        for number, _, args in blocks[block]:
            if number in OPEN:
                who = HERO if OPEN[number] == 'hero' else (MOVER if OPEN[number] == 'mover' else OBJECT) + args[0]
                mouths = [m for m in mouths if m != who] + [who]
            elif number in CLOSE:
                who = HERO if CLOSE[number] == 'hero' else (MOVER if CLOSE[number] == 'mover' else OBJECT) + args[0]
                mouths = [m for m in mouths if m != who]
        for number, _, args in blocks[block]:
            if number == 13 and len(args) > 1:
                said.setdefault(args[1], mouths[-1] if mouths else NOBODY)
        for _, following, _ in blocks[block]:
            if following is not None:
                todo.append((following, tuple(mouths)))
    return said


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    game, ps2 = sys.argv[1], sys.argv[2]
    scenes = ps2_files(ps2)
    table = {}  # (scene, voice) -> who
    for folder in ('cs', 'radio'):
        for name in sorted(os.listdir(os.path.join(game, folder))):
            pc = orders(open(os.path.join(game, folder, name), 'rb').read())
            pc_voices = {a[1] for b in pc for (n, _, a) in b if n == 13 and len(a) > 1}
            if not pc_voices:
                continue
            key = BACKSLASH + folder.upper() + BACKSLASH + name.upper() + '.RWT'
            if key not in scenes:
                print('not in the PS2 version:', folder, name)
                continue
            for voice, who in speakers(orders(scenes[key])).items():
                if voice in pc_voices:
                    table[(folder + BACKSLASH + name.lower(), voice)] = who
    out = os.path.join(os.path.dirname(__file__), '..', 'src', 'core', 'sceneSpeakers.inc')
    with open(out, 'w', newline=NEWLINE) as f:
        f.write('// Made by tools/makeSceneSpeakers.py: who says each voice of the scenes' + NEWLINE)
        f.write('// (scene, voice, who: 0 the hero, 1 + k a character of the scene, 1000 + k' + NEWLINE)
        f.write('// a thing of the level, -1 nobody seen)' + NEWLINE)
        for (scene, voice) in sorted(table):
            f.write('{ "%s", %d, %d },' % (scene.replace(BACKSLASH, BACKSLASH * 2), voice, table[(scene, voice)]) + NEWLINE)
    counts = {}
    for who in table.values():
        kind = 'hero' if who == HERO else 'nobody' if who == NOBODY else 'object' if who >= OBJECT else 'character'
        counts[kind] = counts.get(kind, 0) + 1
    print(len(table), 'voices of scenes', counts)


if __name__ == '__main__':
    main()

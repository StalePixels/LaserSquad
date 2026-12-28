#!/usr/bin/env python3
"""The pictures of the scenarios: tiles of 16 x 16 pixels.

usage: tiles.py make [N ...]    gfx/tiles/sN.msk from art/tiles/sN.png
       tiles.py png [N ...]     the PNG again, from the mask and the original
       tiles.py check           compares every PNG with its mask
       tiles.py pack FILE EFFECTS HEADER    all masks and the effects in one file,
                                            for the end of the NEX, and its sizes

A picture is a tile of the original with its colours. Its tile number and its
colours name it. Bit 7 of the colours is set for the plan, the map from above that
a shot goes over. The .msk file has the number of pictures, then all tile
numbers, then all colours, then 256 bytes for each picture: the PNG's index XOR the original's
pixel, 0xFF for a set one. The names are in order, so the program can look for one.

The table of gfx/pictures.json cannot describe these: a tile is four characters,
and one tile has several colourings.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'map'))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'art'))
from palette import nxp  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, 'art', 'tiles')
MASKS = os.path.join(ROOT, 'gfx', 'tiles')
WIDTH = 16                                  # pictures in a row of the PNG


class Picture:
    def __init__(self, number, attr, bits):
        self.number, self.attr, self.bits, self.uses = number, attr, bits, []


def word(m, a):
    return m[a] | m[a + 1] << 8


def tile_bits(m, number):
    """16 rows of 16 values. A tile is four characters: top left, top right, bottom left, bottom right."""
    at = 0xE8DF + 32 * number
    return [[m[at + 16 * (y >> 3) + 8 * (x >> 3) + (y & 7)] >> (7 - (x & 7)) & 1 for x in range(16)] for y in range(16)]


def pictures(scenario):
    """Every picture that a scenario can show, by its name."""
    import orig                             # it needs the tapes, and the build has none
    m = orig.memory(scenario)
    found = {}

    def add(number, attr, table, i):
        if number >= 185:
            return
        attr = attr & 0x7F | (0x80 if table == 'plan' else 0)
        key = number, attr
        if key not in found:
            found[key] = Picture(number, attr, tile_bits(m, number))
        found[key].uses.append((table, i))

    for i in range(140):
        add(m[0xE660 + 2 * i], m[0xE65F + 2 * i], 'map', i)
    for i in range(160):
        add(m[0xE7A0 + 2 * i], m[0xE79F + 2 * i], 'plan', i)
    bodies, frames, weapons = word(m, 0xB71C), word(m, 0xB71E), word(m, 0xB728)
    things = {0}
    for i in range(30):
        w = weapons + 20 * i
        if m[0xE65F + 2 * (110 + i)] or m[0xE660 + 2 * (110 + i)]:
            things.add(i + 1)
    types = set()
    for i in range(20):
        u = 0xD39F + 40 * i
        types.add(m[u])
        for t in things:
            n = m[(bodies + (m[u] >> 3 | m[u] << 5 & 0xFF) + t) & 0xFFFF]
            for facing in range(8):
                add(m[(frames + 8 * n + facing) & 0xFFFF], m[0xE65F + 2 * (140 + i)], 'unit', i)
    deaths = word(m, 0xB720)
    for t in types:
        for k in range(3):
            add(m[deaths + 4 * t + 1 + k], m[deaths + 4 * t], 'effect', t)
    for k in range(0xB64E, 0xB655):
        if m[k] != 255:
            add(m[k], 0x47 if k < 0xB653 else 0x46, 'effect', k)
    for number, attr, n in {2: [(0xB5, 0x44, 3)], 6: [(0x52, 0x45, 5)]}.get(scenario, []):
        for k in range(n):
            add(number + k, attr, 'effect', 0)
    return [found[k] for k in sorted(found)]


def path(folder, n, ending):
    return os.path.join(folder, 's%d.%s' % (n, ending))


def read_png(n, count):
    from PIL import Image
    from palette import png_palette
    im = Image.open(path(ART, n, 'png'))
    if im.mode != 'P' or im.width != 16 * WIDTH or im.getpalette()[:768] != png_palette():
        sys.exit('s%d.png: not a palette PNG with the colours of tools/art/palette.py' % n)
    px = im.load()
    return [[[px[k % WIDTH * 16 + x, k // WIDTH * 16 + y] for x in range(16)] for y in range(16)] for k in range(count)]


def mask(n):
    ps = pictures(n)
    out = bytearray([len(ps)])
    out += bytes(p.number for p in ps) + bytes(p.attr for p in ps)
    for p, pic in zip(ps, read_png(n, len(ps))):
        for y in range(16):
            out += bytes(pic[y][x] ^ (0xFF if p.bits[y][x] else 0) for x in range(16))
    return bytes(out)


def png(n):
    from PIL import Image
    from palette import png_palette
    ps = pictures(n)
    with open(path(MASKS, n, 'msk'), 'rb') as f:
        data = f.read()
    at = 1 + 2 * len(ps)
    im = Image.new('P', (16 * WIDTH, 16 * ((len(ps) + WIDTH - 1) // WIDTH)), 0)
    im.putpalette(png_palette())
    for k, p in enumerate(ps):
        for i in range(256):
            y, x = divmod(i, 16)
            im.putpixel((k % WIDTH * 16 + x, k // WIDTH * 16 + y), data[at + 256 * k + i] ^ (0xFF if p.bits[y][x] else 0))
    os.makedirs(ART, exist_ok=True)
    im.save(path(ART, n, 'png'))


def main():
    what, names = (sys.argv + [''])[1], [int(a) for a in sys.argv[2:] if a.isdigit()] or list(range(1, 8))
    if what == 'make':
        os.makedirs(MASKS, exist_ok=True)
        for n in names:
            with open(path(MASKS, n, 'msk'), 'wb') as f:
                f.write(mask(n))
    elif what == 'png':
        for n in names:
            png(n)
    elif what == 'check':
        for n in range(1, 8):
            with open(path(MASKS, n, 'msk'), 'rb') as f:
                if f.read() != mask(n):
                    sys.exit('s%d.msk is not the mask of s%d.png' % (n, n))
        print('all masks are right')
    elif what == 'pack':
        # the palette, then where each scenario starts in 3 bytes, then the scenarios
        data = []
        for n in range(1, 8):
            with open(path(MASKS, n, 'msk'), 'rb') as f:
                data.append(f.read())
        at, table = 512 + 21, bytearray()
        for d in data:
            table += at.to_bytes(3, 'little')
            at += len(d)
        with open(sys.argv[2], 'wb') as out:
            out.write(nxp() + table + b''.join(data))
            with open(sys.argv[3], 'rb') as f:
                effects = f.read()
            out.write(effects)
        text = '/* Written by tools/tiles.py. */\n#define OWN_SIZE    %dUL\n#define OWN_EFFECTS %dUL\n' % (at + len(effects), at)
        # every file is compiled again when this one is new, so it stays when it is right
        if not os.path.exists(sys.argv[4]) or open(sys.argv[4]).read() != text:
            with open(sys.argv[4], 'w') as out:
                out.write(text)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()

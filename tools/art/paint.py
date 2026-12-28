#!/usr/bin/env python3
"""Paints the tiles of the scenarios, art/tiles/sN.png, from the original's pixels.

usage: paint.py [SCENARIO ...]

The program finds what each pixel is, by rules that hold for every tile: ink,
the original's pattern of single dots (a middle tone), a line inside a thing, or
the ground around it. Then it gives them a material and a light from the top
left. materials() has what a rule cannot know: the material of each tile.
"""
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import tiles  # noqa: E402
from palette import RAMPS, TRANSPARENT, png_palette  # noqa: E402

INK, TONE, LINE, OUT = 1, 2, 3, 4       # what a pixel is

BY_COLOUR = {0: 'steel', 1: 'blue', 2: 'red', 3: 'magenta', 4: 'green', 5: 'teal', 6: 'brass', 7: 'stone'}
BRIGHT = {1: 'blue', 2: 'red', 3: 'magenta', 4: 'leaf', 5: 'cyan', 6: 'brass', 7: 'white'}


def classes(bits, solid):
    """What each pixel is. solid: nothing of the tile is ground."""
    def at(y, x):
        return bits[y][x] if 0 <= y < 16 and 0 <= x < 16 else None

    kind = [[INK if bits[y][x] else OUT for x in range(16)] for y in range(16)]
    # single dots that alternate: a 2 x 2 block with only its diagonal set
    tone = [[0] * 16 for _ in range(16)]
    for y in range(15):
        for x in range(15):
            a, b, c, d = bits[y][x], bits[y][x + 1], bits[y + 1][x], bits[y + 1][x + 1]
            if a == d and b == c and a != b:
                for p, q in ((y, x), (y, x + 1), (y + 1, x), (y + 1, x + 1)):
                    tone[p][q] += 1
    for y in range(16):
        for x in range(16):
            need = 2 if 0 < y < 15 and 0 < x < 15 else 1
            if tone[y][x] >= need:
                kind[y][x] = TONE
    # clear pixels that no way leads to from the edge are lines
    seen, todo = set(), []
    if not solid:
        todo = [(y, x) for y in range(16) for x in range(16) if (y in (0, 15) or x in (0, 15)) and kind[y][x] == OUT]
    while todo:
        y, x = todo.pop()
        if (y, x) in seen:
            continue
        seen.add((y, x))
        for p, q in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if 0 <= p < 16 and 0 <= q < 16 and kind[p][q] == OUT:
                todo.append((p, q))
    for y in range(16):
        for x in range(16):
            if kind[y][x] == OUT and (y, x) not in seen:
                kind[y][x] = LINE
    return kind


def ground(name, y, x, seed=0):
    """A pixel of the ground, that joins on all sides."""
    base = RAMPS[name]
    h = (y * 7 + x * 13 + (y * x) % 11 * 5 + seed) % 23
    if name in ('floor', 'metal'):
        if y == 15 or x == 15:
            return base + 1
        if y == 0 or x == 0:
            return base + 5
        if (y, x) in ((2, 2), (2, 13), (13, 2), (13, 13)):
            return base + 6
        return base + 3 + (1 if (x + y) % 8 == 7 else 0)
    if name == 'plan':
        return base + (3 if y == 0 or x == 0 else 1)
    if name == 'black':
        return 0
    k = 3
    if h < 3:
        k = 5
    elif h < 8:
        k = 2
    elif h == 11:
        k = 4
    if name == 'grass' and (y * 5 + x * 3) % 17 == 0:
        k = 6
    return base + k


def paint(bits, material, floor, solid=False, line=None, depth=1):
    """A tile of palette indexes. floor: the ground, or None for transparent."""
    kind = classes(bits, solid)
    base = RAMPS[material]
    out = [[0] * 16 for _ in range(16)]

    def k(y, x):
        return kind[max(0, min(15, y))][max(0, min(15, x))]

    for y in range(16):
        for x in range(16):
            me = kind[y][x]
            if me == INK:
                level = 5
                if k(y - 1, x) != INK or k(y, x - 1) != INK:
                    level = 6
                if k(y - 1, x) != INK and k(y, x - 1) != INK:
                    level = 7
                if k(y + 1, x) != INK or k(y, x + 1) != INK:
                    level -= 1
                if k(y + 1, x) != INK and k(y - 1, x) == INK and k(y, x - 1) == INK:
                    level = 3
                out[y][x] = base + level
            elif me == TONE:
                level = 3
                if k(y - 1, x) == INK:
                    level = 2
                else:
                    h = (y * 7 + x * 13 + (y * x) % 11 * 5) % 23
                    level = 4 if h < 3 else 2 if h > 18 else 3
                out[y][x] = base + level
            elif me == LINE:
                out[y][x] = RAMPS[line] + 2 if line else base + (1 if k(y - 1, x) == INK else 2)
            elif floor is None:
                out[y][x] = TRANSPARENT
            else:
                p = ground(floor, y, x)
                if floor != 'black' and depth and (k(y - 1, x) in (INK, TONE) and y or k(y, x - 1) in (INK, TONE) and x):
                    p = max(p - 2, RAMPS[floor])
                out[y][x] = p
    return out


def flat(floor, bits=None, mark=None):
    """Only ground, with the original's dots as marks on it."""
    out = [[ground(floor, y, x) for x in range(16)] for y in range(16)]
    if bits:
        for y in range(16):
            for x in range(16):
                if bits[y][x]:
                    out[y][x] = RAMPS[mark] + 5 if mark else min(out[y][x] + 2, RAMPS[floor] + 7)
                elif y and bits[y - 1][x] and mark:
                    out[y][x] = max(out[y][x] - 1, RAMPS[floor])
    return out


def burnt():
    """What a blast leaves: ash, and a few embers."""
    out = []
    for y in range(16):
        row = []
        for x in range(16):
            h = (y * 11 + x * 7 + (y * x) % 13 * 3) % 29
            row.append(RAMPS['fire'] if h == 5 and (x ^ y) & 3 == 1 else RAMPS['dust'] + (2 if h < 4 else 1 if h < 11 else 0) if h < 20 else RAMPS['metal'] + 2)
        out.append(row)
    return out


def letter(bits, paper, ink):
    """A place where a side may start: a plate with its letter."""
    out = [[0] * 16 for _ in range(16)]
    for y in range(16):
        for x in range(16):
            edge = y in (0, 15) or x in (0, 15)
            if edge:
                out[y][x] = RAMPS[ink] + (6 if y == 0 or x == 0 else 3)
            elif bits[y][x]:
                out[y][x] = RAMPS[ink] + 6 - y // 6
            else:
                near = y and x and bits[y - 1][x - 1] and not (y == 1 or x == 1)
                out[y][x] = RAMPS[paper] + (1 if near else 4 - y // 8)
    return out


def figure(bits, material):
    """A unit or a thing over any ground: a dark line around it, as the original's black paper gives it."""
    pic = paint(bits, material, None, depth=0)
    out = [row[:] for row in pic]
    for y in range(16):
        for x in range(16):
            if pic[y][x] == TRANSPARENT and any(0 <= p < 16 and 0 <= q < 16 and pic[p][q] != TRANSPARENT
                                                for p, q in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1))):
                out[y][x] = RAMPS[material] if material != 'white' else RAMPS['steel']
    return out


# --- what the tiles are ------------------------------------------------------ #

G, F, M, E, W = 'grass', 'floor', 'metal', 'earth', 'marsh'

# For each scenario: the ground of the most tiles, and of some; the material of some.
SCENES = {
    1: (F, {G: '33 34 35 36 38 39 40 41 45 46 64 65 66 67', M: ''},
        {'wood': '53 54 55 56 57 58 59 68 80 48 52 62 63', 'leaf': '34 40 41 81', 'wood ': '38 39', 'stone': '2 3 4 5 6',
         'green': '45 46 35', 'orange': '36'}),
    2: (F, {'dust': '33 34 35 36 37'}, {'dust': '33 35 36 37', 'steel': '2 4 5 6 7 8 9 10 11 16 17 18', 'white': '31 32 56 57', 'leaf': '65'}),
    3: (E, {E: ''}, {'rock': '1 2 3 4 5 11 12 13 14 15 16 17 19 21 31 40 41 48 50 51 52',
        'stone': '7 8 36'}),
    4: (F, {W: '43 44 45 46'}, {'leaf': '38 48', 'wood': '30 32', 'stone': '29 40 41'}),
    5: (E, {W: '37 38 60', G: '29 39 40 41 42 43 44 45 46 47 48 49 50 51 52'},
        {'rock': '8 9 10 11 12 13 14 15 16 17', 'redrock': '18 19 20 21 22 23 24 25 26 27 35 36', 'leaf': '2 3 4 5 33 51 52', 'orange': '34',
         'marsh': '49 50', 'water': '37 39 40 41 42 43 44 45 46 47 48'}),
    6: (M, {W: '13'}, {'water': '13', 'redrock': '14 15 16 28 35', 'steel': '37 38 39', 'stone': '43 44', 'leaf': ''}),
    7: (F, {E: '32 33 34 35 36 0', F: ''}, {'redrock': '32 33 34 35 36 0', 'leaf': '27'}),
}
FLOORS = {1: {1: ('floor', 'blue'), 33: ('grass', 'green'), 51: ('floor', 'stone')},
          2: {1: ('floor', 'magenta'), 34: ('dust', 'dust')},
          3: {6: ('earth', 'redrock'), 34: ('earth', 'red')},
          4: {1: ('floor', 'red'), 26: ('marsh', 'blue')},
          5: {1: ('earth', 'red'), 28: ('grass', 'magenta'), 29: ('grass', 'green'), 30: ('grass', 'cyan'), 31: ('grass', 'brass'),
              32: ('grass', 'white'), 38: ('marsh', 'magenta'), 59: ('earth', 'red'), 60: ('marsh', 'magenta')},
          6: {**{i: ('metal', 'green') for i in range(1, 10)}, 29: ('metal', 'magenta'), 30: ('metal', 'magenta')},
          7: {0: ('earth', 'redrock'), 1: ('floor', 'magenta')}}


PLAN = {(1, 38): 'leaf', (1, 39): 'leaf'}       # what is another thing from above


def scene(n):
    floor, floors, materials = SCENES[n]
    f = {int(i): name for name, ids in floors.items() for i in ids.split()}
    m = {int(i): name.strip() for name, ids in materials.items() for i in ids.split()}
    return floor, f, m


def paint_scenario(n):
    pictures = tiles.pictures(n)
    memory = tiles.orig.memory(n)
    floor, floors, materials = scene(n)
    starts = {memory[0xB65E + 3 * i] for i in range(6)} - {255}
    out = []
    for p in pictures:
        bits, attr = p.bits, p.attr
        bright = attr >> 6 & 1
        ink, paper = attr & 7, attr >> 3 & 7
        material = (BRIGHT if bright else BY_COLOUR).get(ink, 'steel')
        ids = [i for table, i in p.uses if table == 'map']
        plan = [i for table, i in p.uses if table == 'plan']
        kinds = {table for table, _ in p.uses}
        if 'map' in kinds and ids[0] in starts:
            out.append(letter(bits, BRIGHT.get(paper, 'steel') if paper else 'floor', material))
        elif 'map' in kinds and ids[0] < 110:
            i = ids[0]
            mat = materials.get(i, material)
            fl = floors.get(i, floor)
            if i in FLOORS[n]:
                a, b = FLOORS[n][i]
                out.append(flat(a, bits, b))
            elif not any(map(any, bits)):
                out.append(flat(fl) if i else burnt())
            elif paper:
                back = 'water' if mat == 'water' else BRIGHT.get(paper, 'steel')
                a = paint(bits, mat, None, solid=True)
                out.append([[RAMPS[back] + 3 if not bits[y][x] else a[y][x] for x in range(16)] for y in range(16)])
            else:
                out.append(paint(bits, mat, fl))
        elif 'map' in kinds and ids[0] < 140:
            out.append(figure(bits, material))
        elif 'unit' in kinds:
            out.append(figure(bits, material))
        elif 'effect' in kinds:
            flash = any(i >= 0xB64E for table, i in p.uses if table == 'effect')
            out.append(paint(bits, 'fire', None) if flash else figure(bits, material))
        else:
            out.append(paint(bits, PLAN.get((n, plan[0])) or materials.get(plan[0], material), 'plan', depth=0))
    return pictures, out


def main():
    for n in [int(a) for a in sys.argv[1:]] or range(1, 8):
        pictures, painted = paint_scenario(n)
        w = 16
        im = Image.new('P', (16 * w, 16 * ((len(pictures) + w - 1) // w)), 0)
        im.putpalette(png_palette())
        for k, pic in enumerate(painted):
            for y in range(16):
                for x in range(16):
                    im.putpixel((k % w * 16 + x, k // w * 16 + y), pic[y][x])
        os.makedirs(tiles.ART, exist_ok=True)
        im.save(os.path.join(tiles.ART, 's%d.png' % n))
        print('scenario %d: %d pictures' % (n, len(pictures)))


if __name__ == '__main__':
    main()

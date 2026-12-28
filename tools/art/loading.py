#!/usr/bin/env python3
"""Paints the loading screen, art/loading/screen.png, from the original's pixels.

A clear pixel of the original is dark here, a set one light, and single dots that
alternate are the tone between. What a place is, sky, moon, ground, rock or one
of the three soldiers, comes from fills of the open areas and from outlines that
are drawn by hand below.
"""
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'map'))
import orig  # noqa: E402

W, H = 256, 192
RAMPS = [
    # name, dark, middle, light
    ('sky', (0, 0, 1), (2, 0, 3), (7, 3, 1)),
    ('moon', (4, 2, 1), (6, 4, 2), (7, 7, 4)),
    ('ground', (2, 1, 1), (5, 3, 1), (7, 5, 3)),
    ('rock', (1, 0, 1), (3, 1, 2), (6, 3, 2)),
    ('left', (0, 1, 0), (2, 3, 1), (5, 6, 3)),
    ('middle', (0, 0, 2), (2, 3, 4), (6, 7, 7)),
    ('right', (1, 0, 0), (4, 2, 1), (7, 6, 4)),
    ('title', (4, 0, 0), (7, 3, 0), (7, 7, 3)),
    ('sun', (3, 0, 1), (6, 1, 0), (7, 4, 1)),
    ('badge', (0, 1, 2), (2, 4, 5), (7, 7, 7)),
    ('blade', (1, 0, 2), (4, 0, 4), (7, 5, 7)),
    ('red', (2, 0, 0), (6, 0, 0), (7, 3, 2)),
]
STEPS = 12


def palette():
    colours = [(0, 0, 0)]
    for _, a, b, c in RAMPS:
        for k in range(STEPS):
            t = k / (STEPS - 1) * 2
            p, q, u = (a, b, t) if t <= 1 else (b, c, t - 1)
            colours.append(tuple(int(x + (y - x) * u + .5) for x, y in zip(p, q)))
    return colours + [(0, 0, 0)] * (256 - len(colours))


BASE = {r[0]: 1 + STEPS * i for i, r in enumerate(RAMPS)}

# Outlines, clockwise, in pixels.
MIDDLE = [(107, 2), (140, 2), (142, 36), (150, 44), (152, 60), (147, 76), (148, 100), (160, 128), (174, 190), (134, 190), (128, 118),
          (112, 118), (108, 150), (106, 190), (70, 190), (72, 128), (92, 104), (86, 84), (92, 60), (86, 40), (104, 32)]
RIGHT = [(150, 18), (180, 16), (192, 30), (232, 40), (232, 60), (210, 76), (214, 108), (224, 122), (224, 172), (198, 172), (196, 130),
         (188, 142), (160, 146), (158, 116), (148, 100), (147, 76), (152, 60), (150, 44)]
ROCK = [(4, 82), (34, 82), (34, 122), (4, 122)]


def main():
    f, at, _ = orig.SCREEN
    data = orig.tapes[f - 1][at:at + 6912]

    def attr(y, x):
        return data[6144 + (y >> 3) * 32 + (x >> 3)]

    raw = [[data[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1 for x in range(W)] for y in range(H)]
    # light: what the original shows brighter
    light = [[0] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            a = attr(y, x)
            ink, paper = a & 7, a >> 3 & 7
            c = ink if raw[y][x] else paper
            other = paper if raw[y][x] else ink
            light[y][x] = 1 if c not in (0, 1, 3) or c == 3 and other < 2 else 0

    def get(y, x):
        return light[max(0, min(H - 1, y))][max(0, min(W - 1, x))]

    tone = [[0] * W for _ in range(H)]
    for y in range(H - 1):
        for x in range(W - 1):
            a, b, c, d = light[y][x], light[y][x + 1], light[y + 1][x], light[y + 1][x + 1]
            if a == d and b == c and a != b:
                for p, q in ((y, x), (y, x + 1), (y + 1, x), (y + 1, x + 1)):
                    tone[p][q] += 1

    def fill(seeds, value, limit):
        """The open area of one value from some points on."""
        seen, todo = set(), [s for s in seeds if light[s[1]][s[0]] == value]
        while todo:
            x, y = todo.pop()
            if (x, y) in seen or not limit(x, y) or light[y][x] != value or tone[y][x] > 1:
                continue
            seen.add((x, y))
            todo += [(p, q) for p, q in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)) if 0 <= p < W and 0 <= q < H]
        return seen

    # the sky: dark, and dark all around
    solid = {(x, y) for y in range(H) for x in range(W) if y < 124 and all(not get(y + j, x + i) for j in (-1, 0, 1) for i in (-1, 0, 1))}
    sky, todo = set(), [(2, 60), (30, 100), (100, 30), (90, 6), (180, 20), (150, 22), (70, 20), (45, 100)]
    while todo:
        x, y = todo.pop()
        if (x, y) in sky or (x, y) not in solid:
            continue
        sky.add((x, y))
        todo += [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
    sky |= {(x + i, y + j) for x, y in sky for i in (-1, 0, 1) for j in (-1, 0, 1) if not get(y + j, x + i)}
    who = Image.new('L', (W, H), 1)
    d = ImageDraw.Draw(who)
    d.polygon(MIDDLE, fill=2)
    d.polygon(RIGHT, fill=3)
    d.polygon(ROCK, fill=4)
    who = who.load()
    moon = fill([(235, 90), (240, 30), (225, 65), (205, 30), (200, 85)], 1, lambda x, y: x > 184 and 14 < y < 123)
    ground = fill([(8, 150), (120, 160), (250, 135), (235, 145), (60, 180), (185, 180), (180, 160), (130, 130), (65, 150)], 1, lambda x, y: y > 122 and not (81 < x < 104 and 146 < y < 176))

    names = {1: 'left', 2: 'middle', 3: 'right', 4: 'rock'}

    out = Image.new('P', (W, H))
    flat = []
    for c in palette():
        flat += [v * 255 // 7 for v in c]
    out.putpalette(flat)
    px = out.load()
    for y in range(H):
        for x in range(W):
            a = attr(y, x)
            colours = {a & 7, a >> 3 & 7}
            n = sum(get(y + j, x + i) for j in (-1, 0, 1) for i in (-1, 0, 1))
            mid = tone[y][x] > 1
            level = 5 + (n - 4) // 2 if mid else 7 + n // 3 if light[y][x] else max(0, n // 3)
            level = max(0, min(STEPS - 1, level))
            if 3 in colours:
                name = 'blade'
                if 6 in colours and light[y][x]:
                    name = 'title'
            elif 6 in colours:
                name = 'title' if x > 36 or light[y][x] and not mid and (y > 5 and 8 < x) else 'sun'
                if not light[y][x] and not mid:
                    name, level = 'sky', y * 3 // 64
                elif name == 'title':
                    level = max(3, 11 - (y % 24) // 3)
            elif 2 in colours:
                c = a & 7 if raw[y][x] else a >> 3 & 7
                name = 'red' if c == 2 else 'badge'
                level = 6 if c == 2 else level
            elif x > 214 and y < 22:
                name = 'badge'
                if not light[y][x] and not mid:
                    name, level = 'sky', 0
            elif (x, y) in sky:
                name, level = 'sky', min(STEPS - 1, (y * y) // 1500 + ((x * 7 + y * 13) % 97 == 0) * 6)
            elif (x, y) in moon:
                name = 'moon'
                level = 11 - min(5, int(((y - 64) ** 2 + (x - 214) ** 2) ** .5) // 13)
            elif (x, y) in ground:
                name = 'ground'
                level = min(10, 6 + (y - 122) // 14)
                if (x * 13 + y * 31) % 53 == 0:
                    level -= 2
            elif x > 226 and 14 < y < 124:
                name = 'rock' if y > 86 else 'moon'
                level = level // 2 if name == 'rock' else level
            elif y > 121 and (x < 20 or x > 225 or mid and (x < 38 or 112 < x < 132 or x > 224)) or y > 160 and mid and not 70 < x < 172:
                name = 'ground'
                level = max(1, level - 1)
            elif 184 < x and 100 > y and mid and x > 226:
                name = 'moon'
            else:
                name = names[who[x, y]]
                if name == 'left' and x > 110:          # between the soldiers
                    name = 'ground' if y > 121 else 'rock'
                    level = level // 2
            px[x, y] = BASE[name] + level
    folder = os.path.join(orig.ROOT, 'art', 'loading')
    os.makedirs(folder, exist_ok=True)
    out.save(os.path.join(folder, 'screen.png'))


if __name__ == '__main__':
    main()

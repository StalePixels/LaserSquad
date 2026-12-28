#!/usr/bin/env python3
"""Draws the pictures for effects, gfx/effects.bin: cursor, cross, shot, fire.

They are wholly our own. 256 bytes each, 16 x 16 pixels, in the order of
src/view/view.h.
"""
import math
import os

from palette import RAMPS, TRANSPARENT

T = TRANSPARENT
R = RAMPS


def empty():
    return [[T] * 16 for _ in range(16)]


def cursor():
    out = empty()
    for i in range(16):
        for j in range(16):
            edge = min(i, j, 15 - i, 15 - j)
            corner = (i < 5 or i > 10) and (j < 5 or j > 10)
            if corner and edge == 0:
                out[i][j] = R['fire'] + 7
            elif corner and edge == 1 and (i in (1, 14)) != (j in (1, 14)) or corner and edge == 1 and i in (1, 14):
                out[i][j] = R['fire'] + 4
    return out


def cross():
    out = empty()
    for k in list(range(0, 6)) + list(range(11, 16)):
        c = R['red'] + (7 if 3 <= k <= 12 else 5)
        out[8][k] = out[k][8] = c
        out[9][k] = out[k][9] = 0 if out[9][k] == T else out[9][k]
    out[8][8] = R['white'] + 7
    return out


def ball(radius, colours, seed=0, rough=0.0, hole=0.0):
    """A round thing: colours from the middle to the edge."""
    out = empty()
    for y in range(16):
        for x in range(16):
            dy, dx = y - 7.5, x - 7.5
            a = math.atan2(dy, dx)
            r = radius * (1 + rough * math.sin(3 * a + seed) + rough * .7 * math.sin(7 * a + 2 * seed))
            d = math.hypot(dy, dx)
            if d <= r and d >= hole * r:
                out[y][x] = colours[min(len(colours) - 1, int(d / max(r, .1) * len(colours)))]
    return out


def main():
    f, s = R['fire'], R['stone']
    pictures = [cursor(), cross(),
                ball(1.6, [f + 7, f + 4]),
                ball(3.0, [R['white'] + 7, f + 7, f + 5]), ball(2.2, [f + 7, f + 5, f + 3]), ball(1.2, [f + 4, f + 1]),
                ball(3.5, [R['white'] + 7, f + 7, f + 6], 1, .10),
                ball(5.8, [R['white'] + 7, f + 7, f + 6, f + 5], 2, .14),
                ball(7.4, [f + 7, f + 6, f + 5, f + 4, f + 2], 3, .12),
                ball(7.6, [f + 5, f + 4, f + 3, f + 1, s + 2], 4, .14),
                ball(7.2, [f + 2, f + 1, s + 3, s + 2, s + 1], 5, .16, .25),
                ball(6.4, [s + 3, s + 2, s + 1, s + 1], 6, .2, .5),
                ball(7.5, [f + 6, f + 4], 0, 0, .8)]
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    with open(os.path.join(root, 'gfx', 'effects.bin'), 'wb') as out:
        for p in pictures:
            out.write(b''.join(bytes(row) for row in p))


if __name__ == '__main__':
    main()

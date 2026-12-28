"""The colours of the game: ramps of 8, from dark to light, for each material.

One palette serves all scenarios. Index 0 is black, 227 is transparent.
"""
TRANSPARENT = 227
RAMPS = {}
COLOURS = [(0, 0, 0)] * 256

_DEFS = [
    # name, dark, middle, light (0 to 7 in red, green and blue)
    ('steel', (1, 1, 2), (3, 4, 4), (7, 7, 7)),
    ('stone', (1, 1, 1), (4, 4, 3), (7, 7, 6)),
    ('teal', (0, 1, 2), (1, 4, 4), (5, 7, 7)),
    ('cyan', (0, 1, 3), (1, 5, 6), (6, 7, 7)),
    ('blue', (0, 0, 2), (1, 2, 6), (5, 6, 7)),
    ('green', (0, 1, 0), (1, 4, 1), (5, 7, 3)),
    ('leaf', (0, 1, 1), (1, 3, 1), (4, 7, 2)),
    ('brass', (1, 1, 0), (5, 4, 1), (7, 7, 4)),
    ('wood', (1, 0, 0), (4, 2, 1), (7, 5, 3)),
    ('orange', (2, 0, 0), (6, 3, 0), (7, 6, 3)),
    ('red', (1, 0, 0), (5, 1, 1), (7, 5, 4)),
    ('magenta', (1, 0, 1), (5, 1, 5), (7, 5, 7)),
    ('white', (1, 1, 2), (5, 5, 6), (7, 7, 7)),
    ('skin', (2, 1, 0), (5, 3, 2), (7, 6, 5)),
    ('rock', (1, 0, 0), (3, 2, 1), (6, 5, 3)),
    ('redrock', (1, 0, 0), (4, 1, 0), (7, 4, 2)),
    ('floor', (0, 0, 1), (1, 1, 2), (3, 3, 4)),
    ('metal', (0, 0, 0), (1, 1, 1), (3, 3, 3)),
    ('grass', (0, 1, 0), (0, 2, 0), (2, 4, 1)),
    ('earth', (1, 0, 0), (2, 1, 0), (4, 3, 1)),
    ('marsh', (0, 1, 1), (0, 2, 1), (2, 4, 3)),
    ('water', (0, 0, 2), (0, 2, 5), (3, 6, 7)),
    ('plan', (0, 0, 1), (0, 1, 3), (2, 4, 6)),
    ('fire', (3, 0, 0), (7, 3, 0), (7, 7, 5)),
    ('dust', (1, 1, 1), (2, 2, 3), (6, 6, 6)),
]


def _mix(a, b, t):
    return tuple(int(x + (y - x) * t + .5) for x, y in zip(a, b))


for _i, (_name, _a, _b, _c) in enumerate(_DEFS):
    RAMPS[_name] = 8 * (_i + 1)
    for _k in range(8):
        COLOURS[8 * (_i + 1) + _k] = _mix(_a, _b, _k / 4) if _k < 4 else _mix(_b, _c, (_k - 4) / 3)
COLOURS[TRANSPARENT] = (7, 0, 7)


def rgb(index):
    return tuple(c * 255 // 7 for c in COLOURS[index])


def png_palette():
    out = []
    for i in range(256):
        out += rgb(i)
    return out


def nxp():
    """The palette as the Next takes it: RRRGGGBB, then the low bit of blue."""
    out = bytearray()
    for i in range(256):
        r, g, b = COLOURS[i]
        if i != TRANSPARENT and (r, g, b) == (7, 0, 7):
            b = 6
        out += bytes((r << 5 | g << 2 | b >> 1, b & 1))
    return bytes(out)

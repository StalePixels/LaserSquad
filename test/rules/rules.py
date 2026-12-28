#!/usr/bin/env python3
"""Compares src/rules and src/ai, on this computer, with the original's code.

usage: rules.py [-b] [-v] [-t TURNS] [-s SEED] [-n SEEDS] SCENARIO ...

The original runs in z88dk-ticks (TICKS names it). Its drawing, sounds, waits and
keyboard are taken out, and its random numbers come from a table. A player's side
gets weapons and places by the seed, and its units do things by the seed too. After
each side's turn both memories must have the same map, units, things and points.
"""
import argparse
import os
import random
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
import orig  # noqa: E402

OUT = os.path.join(ROOT, 'build', 'test')
TICKS = os.environ.get('TICKS', 'z88dk-ticks')
HOST = os.path.join(OUT, 'host')
DRIVER = 0x3E00
UNITS, MAP, TILES = 0xD39F, 0xD6BF, 0xE65F


def word(m, a):
    return m[a] | m[a + 1] << 8


def poke(m, a, *bytes_):
    m[a:a + len(bytes_)] = bytes(bytes_)


def patched(scenario, rng):
    """The original with nothing that draws, waits or reads keys."""
    m = orig.memory(scenario)
    m[0:0x3E00] = bytes(rng.randrange(256) for _ in range(0x3E00))
    m[0x1F00:0x2A00] = b'\xC9' * 0xB00       # a lift out of the map reads here: no place to go to
    m[0x5B00:0x5E28] = bytes(0x5E28 - 0x5B00)
    ret = 0xC9
    for a in (0xB1F7, 0x6A6D, 0xB0C8, 0xB5BE, 0xB5D5, 0x6557, 0x6072, 0x64F7, 0x602C, 0x602D,
              0x62DF, 0x62DA, 0x62E4, 0x62E9, 0x6D8C, 0x66D1, 0x8B7A, 0x9475, 0x99B9, 0x8F2C, 0x77F7, 0x68C4,
              0x8E09, 0x67B3, 0x644A, 0x028E, 0x7F98):
        m[a] = ret
    for a in range(orig.CORE, 65535):
        if a == 0x80B7:
            poke(m, a, 0x3E, 0)                                 # ld a,r
    # The view goes straight to the unit that acts. Near an edge of the map the original can
    # leave it where it is, and then has the unit in the wrong place (docs/map.md).
    poke(m, 0x778A, 0xC3, 0x10, 0x6E)
    poke(m, 0xA4D9, 0x76)                                       # the end of the game: stop here
    return m


def kit(m, rng):
    """Weapons and places for side 0, as after equipment."""
    weapons, things = word(m, 0xB728), word(m, 0xB72A)
    n = m[0xB639]
    prices = m[0xB685:0xB685 + 30]
    arms = [110 + i for i in range(30) if prices[i] != 255 and m[weapons + 20 * i] & 2]
    knives = [110 + i for i in range(30) if prices[i] != 255 and m[weapons + 20 * i] & 1]
    starts = {m[0xB65E + 3 * i]: m[0xB660 + 3 * i] for i in range(6) if m[0xB65F + 3 * i] == 0}
    spots = [a for a in range(MAP, TILES) if m[a] in starts]
    rng.shuffle(spots)

    def thing(id_, type_, ammo):
        for i in range(n):
            a = things + 6 * i
            if not m[a]:
                poke(m, a, type_)
                m[a + 4], m[a + 5] = ammo, id_
                return i + 1
        return 0

    for i in range(20):
        u = UNITS + 40 * i
        if m[0xB6E4 + i] & 1 and not m[u + 37] & 0x80:
            for t in range(n):
                if m[things + 6 * t + 5] == 140 + i:
                    m[things + 6 * t] = m[things + 6 * t + 5] = 0
            type_ = rng.choice(arms) if arms and rng.random() < .85 else rng.choice(knives or arms)
            w = weapons + 20 * (type_ - 110)
            ammo = m[weapons + 20 * (m[w + 16] - 110) + 16] if m[w] & 2 else m[w + 16] if m[w] & 0x20 else 0
            m[u + 23], m[u + 35], m[u + 36] = thing(140 + i, type_, ammo), type_, ammo
            row = 0xB6C1 + 7 * rng.randrange(5)
            for to, k in ((13, 0), (16, 1), (14, 2), (15, 3), (17, 4), (38, 5)):
                m[u + to] = m[row + k]
        if m[0xB6E4 + i] & 4 and not m[u + 37] & 0x81 and spots:
            a = spots.pop()
            m[u + 22], m[u + 28] = starts[m[a]], 255
            m[a] = 140 + i


def ticks(m, code, end):
    """Runs machine code in the memory m until `end`. Returns the memory, or None at the end of the game."""
    m = bytearray(m)
    poke(m, DRIVER, *code)
    a, b = os.path.join(OUT, 'in%d.bin' % os.getpid()), os.path.join(OUT, 'out%d.bin' % os.getpid())
    with open(a, 'wb') as f:
        f.write(m)
    r = subprocess.run([TICKS, '-mz80', '-pc', '%04x' % DRIVER, '-end', '%04x' % end, '-counter', '4000000000', '-rom', '3f00',
                        '-output', b, a], capture_output=True, text=True, timeout=600)
    with open(b, 'rb') as f:
        out = bytearray(f.read())
    os.unlink(a)
    os.unlink(b)
    if len(out) < 65536:
        sys.exit('ticks: ' + r.stdout + r.stderr)
    return out[:65536]


def call(*addresses):
    code = [0xF3, 0x31, 0x39, 0x5E]
    for a in addresses:
        code += [0xCD, a & 255, a >> 8]
    return code


def lda(value, address):
    return [0x3E, value, 0x32, address & 255, address >> 8]


END = DRIVER + 0x1F0


def finish(code):
    return code + [0xC3, END & 255, END >> 8]


class NumbersEnd(Exception):
    """The table of random numbers ends at DRIVER. Behind it the two sides differ."""


class Hangs(Exception):
    """The original never comes back: a computer unit that has nowhere to go."""


class Original:
    def __init__(self, m):
        self.m = m
        self.over = False

    def run(self, code):
        # `over` shows as a halt at A4D9: a flag that the driver clears at its end
        self.m[0x3FFE] = 1
        jump = [0xC3, END & 255, END >> 8]
        poke(self.m, 0xA4D9, *(lda(2, 0x3FFE) + jump))
        out = ticks(self.m, code + lda(0, 0x3FFE) + jump, END)
        self.over = out[0x3FFE] == 2
        if out[0x3FFE] == 1:
            raise Hangs
        self.m = out
        if word(out, 0x5D9D) >= DRIVER:
            raise NumbersEnd


SPOTS = [('points', 0xB70F, 2), ('turn, side, last seen, alarm', 0xB711, 4), ('seen', 0xB63A, 20)]


def differences(a, b, scenario):
    out = []
    for name, at, n in SPOTS:
        if name == 'seen':                  # the computer reads only those of the player
            skip = [i for i in range(20) if a[UNITS + 40 * i + 37] & 1]
            if all(a[at + i] == b[at + i] or i in skip for i in range(n)):
                continue
        if a[at:at + n] != b[at:at + n]:
            out.append('%s: %s is %s' % (name, a[at:at + n].hex(' '), b[at:at + n].hex(' ')))
    fields = ('type worth bulk corpse gait ap_full ap con_full con stamina_full stamina morale_full morale armour0 armour1 '
              'armour2 armour3 armour_ap shooting fighting strength agility ground held wound_part burden route ap_base '
              'arrives row rows col cols facing used weapon ammo flags carries score').split()
    for i in range(20):
        for k in range(40):
            at = UNITS + 40 * i + k
            if a[at] != b[at]:
                out.append('unit %d %s: %d is %d' % (140 + i, fields[k], a[at], b[at]))
        if a[0x5C50 + 4 * i:0x5C54 + 4 * i] != b[0x5C50 + 4 * i:0x5C54 + 4 * i] and not (a[0x5C50 + 4 * i] == b[0x5C50 + 4 * i] == 3):
            out.append('place %d: %s is %s' % (140 + i, a[0x5C50 + 4 * i:0x5C54 + 4 * i].hex(' '), b[0x5C50 + 4 * i:0x5C54 + 4 * i].hex(' ')))
    things = word(a, 0xB72A)
    for i in range(a[0xB639]):
        at = things + 6 * i
        if a[at:at + 6] != b[at:at + 6] and (a[at] or b[at]):
            out.append('thing %d: %s is %s' % (i + 1, a[at:at + 6].hex(' '), b[at:at + 6].hex(' ')))
    for at in range(MAP, TILES):
        if a[at] != b[at]:
            out.append('map %d,%d: %d is %d' % ((at - MAP) // 80, (at - MAP) % 80, a[at], b[at]))
    if a[0x5D9D:0x5D9F] != b[0x5D9D:0x5D9F]:
        out.append('random numbers: %d is %d' % (word(a, 0x5D9D), word(b, 0x5D9D)))
    return out


def player(o, rng):
    """What the units of side 0 do: (command for the host, code for the original)."""
    for i in range(20):
        p, m = 0x5C50 + 4 * i, o.m
        # a thrown thing can take the place of a unit in the map: nobody can choose it then
        if m[p] != 0 or rng.random() < .3 or m[MAP + 80 * m[p + 1] + m[p + 2]] != 140 + i:
            continue
        at = MAP + 80 * m[p + 1] + m[p + 2]
        code = [0x21, m[p + 1], m[p + 2], 0x22, 0x24, 0x5D, 0x22, 0xFC, 0x5C, 0x21, 0, 0, 0x22, 0x11, 0x5D, 0x21, at & 255, at >> 8, 0x22, 0x2F, 0x5D]
        yield 'act %d' % (140 + i), code + [0x3E, 140 + i, 0xCD, 0xD3, 0x69, 0xCD, 0x2A, 0x6C]
        for _ in range(rng.randrange(1, 14)):
            r = rng.random()
            if r < .2:
                yield 'clockwise 1', [0xCD, 0xAF, 0x6D]
            elif r < .4:
                yield 'clockwise 0', [0xCD, 0xDE, 0x6D]
            elif r < .47:
                yield 'move 1', [0xCD, 0x60, 0x6E]
            elif r < .9:
                yield 'move 0', [0xCD, 0x55, 0x6E]
            else:
                yield 'shoot', None
        yield 'leave', [0xCD, 0x16, 0x9A, 0xC4, 0x42, 0x70]


def alive(m):
    return m[UNITS + 40 * (m[0x5D26] - 140) + 8] and m[UNITS + 40 * (m[0x5D26] - 140) + 6]


def shot(m, rng):
    """A shot of the unit in 5D26 at a place near it."""
    row, col = m[0x5D24], m[0x5D25]
    if not m[UNITS + 40 * (m[0x5D26] - 140) + 23]:
        return None, None
    view = [max(0, min(39, row - 5)), max(0, min(69, col - 5))]
    foes = [(m[0x5C51 + 4 * i], m[0x5C52 + 4 * i]) for i in range(20) if m[0x5C50 + 4 * i] == 1]
    foes = [f for f in foes if abs(f[0] - row) < 12 and abs(f[1] - col) < 12]
    y, x = rng.choice(foes) if foes and rng.random() < .8 else (row + rng.randrange(-5, 6), col + rng.randrange(-5, 6))
    y, x = max(0, min(49, y)), max(0, min(79, x))
    if (y, x) == (row, col):
        return None, None
    py, px = rng.randrange(4, 12), rng.randrange(4, 12)
    kind = rng.randrange(6)
    unit = m[0x5D26]
    weapon = m[UNITS + 40 * (unit - 140) + 35]
    dc2 = (word(m, 0xB728) + 20 * ((weapon - 110) & 255)) & 65535
    # the view and the cursor on the shooter, then the view and the cross on the target
    code = [0x21, view[0], view[1], 0x22, 0xFC, 0x5C, 0x21, row - view[0], col - view[1], 0x22, 0x11, 0x5D]
    code += lda(weapon, 0x5DE7) + [0x21, dc2 & 255, dc2 >> 8, 0x22, 0xC2, 0x5D, 0xCD, 0x7D, 0x8C]
    def aim(y, x):
        return [0x21, y, x, 0x22, 0xFC, 0x5C, 0x21, py, px, 0x22, 0x11, 0x5D]
    back = lda(0, 0xB71B) + [0x21, 0x5F, 0xE6, 0x22, 0x16, 0xB7]
    if kind == 3:                           # a throw: it comes back past its caller
        code += aim(y, x)
        here = DRIVER + 4 + 4 + len(code) + 8
        code += [0x21, here & 255, here >> 8, 0xE5, 0xE5, 0xC3, 0x9C, 0x9A]
        return 'throw %d %d' % (y * 16 + py, x * 16 + px), code + back
    if kind == 4:                           # a burst: two places, then 9360
        x2 = max(0, min(79, x + rng.randrange(-3, 4)))
        n = rng.randrange(3, 6)
        cost, u = m[UNITS + 40 * (unit - 140) + 5] * 8 // (m[dc2 + 13] or 1), UNITS + 40 * (unit - 140)
        if not m[dc2 + 13] or not m[u + 36] or m[u + 6] < 3 * max(cost, 1):
            return None, None
        code += [0x3A, 0xDF, 0x5D, 0x32, 0xCD, 0x5D, 0xCD, 0xF4, 0x8F, 0xCD, 0xE2, 0x8F]
        code += aim(y, x) + [0xCD, 0x01, 0x90, 0xCD, 0x43, 0x90, 0x2A, 0x95, 0x70, 0x22, 0x80, 0x5D, 0x2A, 0x97, 0x70, 0x22, 0x7E, 0x5D]
        code += aim(y, x2) + [0xCD, 0x01, 0x90, 0xCD, 0x43, 0x90, 0x2A, 0x95, 0x70, 0x22, 0x84, 0x5D, 0x2A, 0x97, 0x70, 0x22, 0x82, 0x5D]
        code += lda(n, 0x5D86) + [0xCD, 0xCF, 0x99, 0xDD, 0x2A, 0x33, 0x5D, 0xCD, 0x60, 0x93]
        return 'burst %d %d %d %d' % (n, y * 16 + py, x * 16 + px, x2 * 16 + px), code + back
    if kind == 5:
        return 'drop', code[:12] + [0xCD, 0x05, 0x7C]
    code += aim(y, x)
    routine = (0x8F79, 0x8F91, 0x8F85)[kind]
    code += [0xCD, routine & 255, routine >> 8]
    code += lda(0, 0xB71B) + [0x21, 0x5F, 0xE6, 0x22, 0x16, 0xB7]
    return 'fire %d %d %d' % (kind, y * 16 + py, x * 16 + px), code


def host(commands, verbose):
    r = subprocess.run([HOST], input=('verbose\n' if verbose else '') + '\n'.join(commands) + '\n', capture_output=True, text=True, timeout=20)
    if r.returncode:
        sys.exit('host: %s %s' % (r.returncode, r.stderr))
    return r.stdout


def game(scenario, seed, turns, verbose, say=print):
    rng = random.Random(seed * 100 + scenario)
    m = patched(scenario, rng)
    level = 1 + rng.randrange(m[0xB684])
    m[0xB706] = 1
    m[0x5DF8] = m[0xB655 + level - 1]
    for i in range(20):
        if not m[0xB670 + i] >> level & 1:
            m[UNITS + 40 * i + 37] |= 0x80
    kit(m, rng)
    base = os.path.join(OUT, 's%d' % scenario)

    def both(o, commands, code, what):
        before = base + '.bin'
        with open(before, 'wb') as f:
            f.write(o.m)
        o.run(call() + code)
        text = host(['load %s %d' % (before, scenario)] + commands + ['dump %s.out' % base], verbose) if not o.over \
            else host(['load %s %d' % (before, scenario)] + commands, verbose)
        ended = 'over 1' in text
        if verbose:
            say(what + '\n' + text, end='')
        if ended != o.over:
            with open(base + '.run', 'wb') as f:
                rerun = bytearray(open(before, 'rb').read())
                poke(rerun, DRIVER, *(call() + code + [0xC3, END & 255, END >> 8]))
                f.write(rerun)
            say('scenario %d seed %d, %s: over is %d and must be %d' % (scenario, seed, what, ended, o.over))
            return False
        if o.over:
            return True
        with open(base + '.out', 'rb') as f:
            mine = f.read()
        d = differences(o.m, mine, scenario)
        if d:
            rerun = bytearray(open(before, 'rb').read())
            poke(rerun, DRIVER, *(call() + code + [0xC3, END & 255, END >> 8]))
            with open(base + '.run', 'wb') as f:        # to trace: from DRIVER to END
                f.write(rerun)
            say('scenario %d level %d seed %d, %s: original is mine' % (scenario, level, seed, what))
            for line in d[:14]:
                say('  ' + line)
            return False
        return True

    o = Original(m)
    m[0xB712] = 0
    if not both(o, ['begin'], [0xCD, 0xEE, 0xA2, 0xCD, 0x88, 0x74], 'begin'):
        return False
    for t in range(1, turns + 1):
        o.m[0x5D9D] = o.m[0x5D9E] = 0
        code = lda(0, 0xB712) + lda(0, 0x5D36) + [0x21, 0x11, 0xB7, 0x34, 0xCD, 0xEE, 0xA2]
        if not both(o, ['turn'], code, 'turn %d' % t):
            return False
        for side in (0, 1):
            # 5EA6 to 5F4E, up to the turn itself: a jump out of the original's loop
            keep = bytes(o.m[0x5F51:0x5F54])
            a = DRIVER + 4 + 3
            poke(o.m, 0x5F51, 0xC3, a & 255, a >> 8)
            if not both(o, ['side'], [0xC3, 0xA6, 0x5E, 0xCD, 0x40, 0x5E], 'turn %d side %d start' % (t, side)):
                return False
            poke(o.m, 0x5F51, *keep)
            if side:
                o.m[0x5D1E] = 255
                if not both(o, ['side_ai'], [0xCD, 0x21, 0xB6], 'turn %d computer' % t):
                    return False
            else:
                for command, code in player(o, rng):
                    if not command.startswith('act') and not alive(o.m):
                        continue
                    if command == 'shoot':
                        command, code = shot(o.m, rng)
                        if not command:
                            continue
                    if not command.startswith('act'):
                        command = 'unit %d %s' % (o.m[0x5D26], command)
                        code = [0xDD, 0x2A, 0x33, 0x5D] + code      # ld ix,(5D33)
                    if not both(o, [command], code, 'turn %d %s' % (t, command)):
                        return False
                    if o.over:
                        return True
            if o.over:
                return True
            code = [0xCD, 0x30, 0xB6, 0xCD, 0x8B, 0x9C, 0x21, 0x12, 0xB7, 0x34, 0x7E, 0xFE, 2, 0xDC, 0xD9, 0, 0xFE, 2, 0xCC, 0xA4, 0xA4]
            code = [0xCD, 0x30, 0xB6, 0xCD, 0x8B, 0x9C, 0x21, 0x12, 0xB7, 0x34] + ([0xCD, 0xA4, 0xA4] + lda(0, 0xB712) if side else [])
            if not both(o, ['end'], code, 'turn %d side %d end' % (t, side)):
                return False
            if o.over:
                return True
    return True


def build():
    os.makedirs(OUT, exist_ok=True)
    src = [os.path.join(ROOT, 'src', p) for p in (
        'rules/world.c', 'rules/state.c', 'rules/act.c', 'rules/combat.c', 'rules/game.c', 'rules/special.c', 'ai/ai.c', 'ai/shoot.c')]
    subprocess.run(['cc', '-DHOST', '-g', '-O1', '-Wall', '-fsanitize=undefined', '-fno-sanitize-recover=undefined', '-fno-sanitize=alignment', '-o', HOST,
                    os.path.join(ROOT, 'test', 'rules', 'host.c')] + src, check=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('-v', action='store_true')
    p.add_argument('-b', action='store_true', help='the program is built already')
    p.add_argument('-t', type=int, default=6)
    p.add_argument('-s', type=int, default=1)
    p.add_argument('-n', type=int, default=1)
    p.add_argument('scenario', type=int, nargs='+')
    a = p.parse_args()
    if not a.b:
        build()
    bad = 0
    for s in a.scenario:
        for seed in range(a.s, a.s + a.n):
            try:
                good = game(s, seed, a.t, a.v)
            except NumbersEnd:
                print('no more random numbers: this game stops here')
                good = True
            except Hangs:
                print('the original hangs')
                good = True
            print('scenario %d seed %d: %s' % (s, seed, 'same' if good else 'DIFFERENT'), flush=True)
            bad += not good
    sys.exit(bad != 0)

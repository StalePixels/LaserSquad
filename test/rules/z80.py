#!/usr/bin/env python3
"""Compares the rules as zsdcc compiles them for the Z80 with the rules on this computer.

usage: z80.py [-r] [-t TURNS] [-s SEED] SCENARIO ...     -r: with the release's options

It shows faults of the compiler and of code that depends on the size of an int.
rules.py shows that the rules are those of the original. TICKS names z88dk-ticks.

"""
import argparse
import os
import random
import re
import subprocess
import sys

import rules

ROOT, OUT = rules.ROOT, rules.OUT
SOURCES = ['test/rules/flat.c', 'src/rules/world.c', 'src/rules/state.c', 'src/rules/act.c', 'src/rules/combat.c', 'src/rules/game.c',
           'src/rules/special.c', 'src/ai/ai.c', 'src/ai/shoot.c']
ORG = 0x1000


def build(release):
    os.makedirs(OUT, exist_ok=True)
    subprocess.run(['cc', '-DHOST', '-O1', '-w', '-o', os.path.join(OUT, 'flat')] + [os.path.join(ROOT, p) for p in SOURCES], check=True)
    pragma = os.path.join(OUT, 'flat.inc')
    with open(pragma, 'w') as f:
        f.write('#pragma output CRT_ORG_CODE = 0x%04X\n#pragma output REGISTER_SP = 0xB600\n#pragma output CRT_ENABLE_CLOSE = 0\n'
                '#pragma output CLIB_MALLOC_HEAP_SIZE = 0\n#pragma output CLIB_STDIO_HEAP_SIZE = 0\n' % ORG)
    options = ['+zxn', '-vn', '-startup=31', '-clib=sdcc_iy', '-SO3', '--opt-code-size'] + (['--max-allocs-per-node200000'] if release else [])
    subprocess.run(['docker', 'run', '--rm', '--user', '%d:%d' % (os.getuid(), os.getgid()), '-e', 'HOME=/tmp', '-v', '%s:%s' % (ROOT, ROOT),
                    '-w', ROOT, 'z88dk/z88dk:latest', 'zcc'] + options + ['-DFLAT', '-m', '-pragma-include:build/test/flat.inc'] + SOURCES
                   + ['-o', 'build/test/flat_z80', '-create-app'], check=True)
    with open(os.path.join(OUT, 'flat_z80.map')) as f:
        text = f.read()
    end = int(re.search(r'^_finished\s+= \$(\w+)', text, re.M).group(1), 16)
    with open(os.path.join(OUT, 'flat_z80_CODE.bin'), 'rb') as f:
        code = f.read()
    return code, end


def main():
    p = argparse.ArgumentParser()
    p.add_argument('-r', action='store_true')
    p.add_argument('-t', type=int, default=3)
    p.add_argument('-s', type=int, default=1)
    p.add_argument('scenario', type=int, nargs='+')
    a = p.parse_args()
    code, end = build(a.r)
    bad = 0
    for s in a.scenario:
        rng = random.Random(a.s * 100 + s)
        m = rules.patched(s, rng)
        m[0xB706] = 1
        rules.kit(m, rng)
        m = rules.ticks(m, rules.call(0xA2EE, 0x7488) + rules.finish([]), rules.END)
        start = os.path.join(OUT, 'flat%d.bin' % s)
        with open(start, 'wb') as f:
            f.write(m)
        mine = os.path.join(OUT, 'flat%d.out' % s)
        subprocess.run([os.path.join(OUT, 'flat'), start, str(s), str(a.t), mine], check=True, stdout=subprocess.DEVNULL)
        z = bytearray(m)
        z[0:0xB621] = bytes(0xB621)
        z[ORG:ORG + len(code)] = code
        z[0x100], z[0x101] = s, a.t
        # the start-up pushes before it sets its stack, and the scenario ends at 0xFFFF
        z[0x200:0x206] = bytes([0x31, 0xF0, 0x0F, 0xC3, ORG & 255, ORG >> 8])      # ld sp,0x0FF0 : jp ORG
        with open(start, 'wb') as f:
            f.write(z)
        out = os.path.join(OUT, 'flat%d.z80' % s)
        r = subprocess.run([rules.TICKS, '-mz80n', '-pc', '0200', '-end', '%04x' % end, '-counter', '3000000000', '-output', out, start],
                           capture_output=True, text=True)
        with open(out, 'rb') as f:
            theirs = f.read()[:65536]
        with open(mine, 'rb') as f:
            ours = f.read()
        # the last bytes are the stack of the emulator when it starts
        wrong = [k for k in range(0xB621, 0xFFF8) if ours[k] != theirs[k]]
        ticks = int(re.search(r'\d+', r.stdout + ' 0').group())
        print('scenario %d: %s, %.1f s at 28 MHz for %d turns' % (s, 'same' if not wrong else 'DIFFERENT at %s' % ' '.join('%04X' % k for k in wrong[:12]),
                                                                    ticks / 28e6, a.t), flush=True)
        bad += bool(wrong)
    sys.exit(bad != 0)


if __name__ == '__main__':
    main()

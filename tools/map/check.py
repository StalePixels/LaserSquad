#!/usr/bin/env python3
"""Decodes every item of map.json, and lists the bytes of the tapes that no item has.

It writes pictures, maps, texts and sounds to build/map/. It stops when an item is
outside its file, when a number in a table leads to nothing, or when a list of
texts does not end where the item ends. The output holds parts of the original.
"""
import json
import os
import sys

from PIL import Image

import orig

OUT = orig.OUT


def fail(item, what):
    sys.exit('%s: %s' % (item['id'], what))


def colour(attr, on):
    c, v = (attr & 7 if on else attr >> 3 & 7), 255 if attr & 64 else 205
    return (c >> 1 & 1) * v, (c >> 2 & 1) * v, (c & 1) * v


def picture(im, x, y, bits, attr):
    """32 bytes: four characters."""
    for n, b in enumerate(bits):
        for k in range(8):
            im.putpixel((x + (n >> 3 & 1) * 8 + k, y + (n >> 4) * 8 + (n & 7)), colour(attr, b >> (7 - k) & 1))


def main():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'map.json')) as f:
        items = json.load(f)
    os.makedirs(OUT, exist_ok=True)
    used = [bytearray(len(t)) for t in orig.tapes]
    data = {}
    for i in items:
        d = b''
        for p in i['pieces']:
            tape = orig.tapes[p['file'] - 1]
            if p['offset'] < 0 or p['length'] < 1 or p['offset'] + p['length'] > len(tape):
                fail(i, 'is outside the file')
            d += tape[p['offset']:p['offset'] + p['length']]
            for k in range(p['offset'], p['offset'] + p['length']):
                used[p['file'] - 1][k] = 1
        data[i['id']] = d
    for i in items:
        d, name = data[i['id']], os.path.join(OUT, i['id'].replace('/', '_'))
        group = i['id'].split('/')[0]
        if i['kind'] == 'tape' and i['id'].endswith('_sum'):
            f, at = i['pieces'][0]['file'], i['pieces'][0]['offset']
            head = data[i['id'].replace('_sum', '_head')]
            length, x = head[3] | head[4] << 8, 0
            for b in orig.tapes[f - 1][at + 1 - length:at + 1]:
                x ^= b
            if x:
                fail(i, 'is not the sum of its block')
        elif i['kind'] == 'screen':
            im = Image.new('RGB', (256, 192))
            for y in range(192):
                for x in range(256):
                    b = d[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1
                    im.putpixel((x, y), colour(d[6144 + (y >> 3) * 32 + (x >> 3)], b))
            im.save(name + '.png')
        elif i['kind'] == 'font':
            im = Image.new('RGB', (128, 8 * ((len(d) // 8 + 15) // 16)))
            for n, b in enumerate(d):
                for k in range(8):
                    im.putpixel(((n >> 3 & 15) * 8 + k, (n >> 7) * 8 + (n & 7)), colour(0x47, b >> (7 - k) & 1))
            im.save(name + '.png')
        elif i['kind'] == 'texts':
            if d[0] != 0x7C or i['id'] == 'texts/words' and d[-1] != 0x7C:
                fail(i, 'does not start and end with an end mark')
            with open(name + '.txt', 'w') as f:
                for n, t in enumerate(d.split(b'|')[1:], 1):
                    f.write('%02x %s\n' % (n, ''.join(chr(c) if 32 <= c < 127 else '<%02x>' % c for c in t)))
        elif i['kind'] == 'sounds':
            with open(name + '.txt', 'w') as f:
                for n in range(0, len(d), 10):
                    t = list(d[n:n + 10])
                    waves, lengths = 0, t[3::2]
                    for _ in range(t[0]):
                        waves += t[1] * sum((v or 256) * 63 + 96 for v in lengths)
                        lengths = [(v + s) & 255 for v, s in zip(lengths, t[2::2])]
                    f.write('sound %d: %s, %.1f ms\n' % (n // 10, t, waves / 3500))
        elif i['kind'] == 'pictures':
            im = Image.new('RGB', (20 * 16, 10 * 16))
            for n in range(i['count']):
                picture(im, n % 20 * 16, n // 20 * 16, d[32 * n:32 * n + 32], 0x47)
            im.save(name + '.png')
        elif i['kind'] == 'map':
            tiles, bits = data[group + '/tiles'], data[group + '/pictures']
            im = Image.new('RGB', (80 * 16, 50 * 16))
            for n, t in enumerate(d):
                if t >= 160 or tiles[2 * t + 1] >= 185:
                    fail(i, 'has tile %d, with no picture' % t)
                k = tiles[2 * t + 1]
                picture(im, n % 80 * 16, n // 80 * 16, bits[32 * k:32 * k + 32], tiles[2 * t])
            im.save(name + '.png')
        elif i['id'].endswith('/ai_links'):
            nodes = data[group + '/ai_nodes_count'][0]
            at = d[0] & 127
            for n in range(1, nodes + 1):
                size = d[at] & 127
                if not size & 1 or any(not 0 < d[k] <= nodes for k in range(at + 1, at + size, 2)):
                    fail(i, 'has a bad list for node %d' % n)
                at += size
            if at != len(d) - 1:
                fail(i, 'does not end where its lists end')
        elif i['id'].endswith('/ai_nodes'):
            for k in range(0, len(d), 2):
                if d[k] >= 50 or d[k + 1] >= 80:
                    fail(i, 'has a node outside the map')
        elif i['id'].endswith('/ai_rounds'):
            nodes = data[group + '/ai_nodes_count'][0]
            if any(d[r + k] > nodes for r in range(0, len(d), 10) for k in range(1, 8)):
                fail(i, 'leads to a node that is not there')
        elif i['id'].endswith('/units'):
            things = data[group + '/things']
            for u in range(20):
                held = d[40 * u + 23]
                if held > len(things) // 6:
                    fail(i, 'has a unit with a thing that is not there')
    print(len(items), 'items, no errors')
    for n, u in enumerate(used, 1):
        at = 0
        while at < len(u):
            if not u[at]:
                end = at
                while end < len(u) and not u[end]:
                    end += 1
                d = orig.tapes[n - 1][at:end]
                print('file %d  %5d:%-5d in no item%s' % (n, at, end - at, ', all zero' if not any(d) else ''))
                at = end
            at += 1


if __name__ == '__main__':
    main()

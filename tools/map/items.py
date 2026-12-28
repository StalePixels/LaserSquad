#!/usr/bin/env python3
"""Writes tools/map/map.json: every item of the four tapes, with its place.

The addresses are facts about the original (docs/map.md). An item in memory is in
pieces of one file. The code is what tools/map/dis.py reaches from the entries.
"""
import json
import os
import sys

sys.argv = sys.argv[:1]
import dis  # noqa: E402
import orig  # noqa: E402

CORE_ENTRIES = [0x5E28, 0x6181, 0x646C, 0x64B0, 0x6CB3, 0x8742, 0x840C, 0x8495, 0x6A41, 0x6A6A, 0x6E55, 0x7378, 0x73C4, 0x739E, 0x73F3,
                0x7361, 0x7366, 0x736B, 0x7370, 0x78C2, 0x8E09, 0x7A37, 0x7CAC, 0x7C0A, 0x9D01, 0x9C42, 0x7A19, 0x79F6, 0x79ED, 0x7ECB,
                0x80CD, 0x8360, 0x9232, 0x8F91, 0x8F85, 0x9A9C, 0x8F21, 0x8EF4, 0x8EF3, 0x9368, 0xB0E8, 0xB0FD, 0xB117, 0xB136, 0xB0DC, 0xB1AE]
CORE_TABLES = [('texts/messages', 0xA64E, 0xAC06, 'texts'), ('texts/words', 0xAC06, 0xB0AD, 'texts'),
               ('font/characters', 0xB239, 0xB5B9, 'font'), ('sound/table', 0xB531, 0xB5B3, 'sounds'),
               ('data/screen_rows', 0x6042, 0x6072, 'bytes'), ('data/sprite_circle', 0x8B50, 0x8B7A, 'bytes'),
               ('data/scanner_dots', 0x85F9, 0x86E4, 'bytes'), ('data/burst_steps', 0x954E, 0x968E, 'bytes'),
               ('data/neighbours', 0xA5CA, 0xA5DA, 'bytes'), ('data/directions', 0x6EA7, 0x6EBF, 'bytes'),
               ('data/number_keys', 0xA2B3, 0xA2BA, 'bytes')]
# The tables of the computer's player: nodes, likes, worth, ranges, doors, rounds, links, areas, node places, lengths, more lengths.
AI = [(0xC21D, 0xC21E, 0xC23E, 0xC25C, 0xC25E, 0xC266, 0xC740, 0xC88C, 0xC914, 0xC978, 0),
      (0xC261, 0xC262, 0xC273, 0xC286, 0xC288, 0xC290, 0xC7B5, 0xC989, 0xCA39, 0xCAE5, 0),
      (0xC224, 0xC225, 0xC245, 0xC263, 0xC265, 0xC26D, 0xC816, 0xCA86, 0xCAFF, 0xFF1F, 0),
      (0xC24C, 0, 0xC24D, 0xC268, 0xC26A, 0xC272, 0xC6DF, 0xC91B, 0xC985, 0xFEDF, 0),
      (0xC2C6, 0xC2C7, 0, 0xC347, 0xC349, 0xC351, 0xC7F6, 0xC9FC, 0xCA7A, 0xFF76, 0xFF61),
      (0xC337, 0xC338, 0xC378, 0xC396, 0xC398, 0xC3A0, 0xC86F, 0xC9BC, 0xCA30, 0xCAA6, 0),
      (0xC220, 0xC221, 0xC235, 0xC253, 0xC255, 0xC25D, 0xC64F, 0xC805, 0xC888, 0xC920, 0)]
SPECIAL = {4: [('plants', 0xCB48, 21), ('kits', 0xFFE1, 10)], 5: [('kits', 0xCB7D, 10)], 6: [('kits', 0xC328, 15)], 7: [('draft', 0xFEE0, 8)]}


def word(m, a):
    return m[a] | m[a + 1] << 8


def text_end(m, a, n):
    """Behind the n-th end mark from a on."""
    while n:
        n -= m[a] == 0x7C
        a += 1
    return a


def main():
    items = []

    def add(ident, kind, file, offset, length, **more):
        items.append(dict(id=ident, kind=kind, pieces=[dict(file=file, offset=offset, length=length)], **more))

    # the blocks around the data, from the TZX layout
    for f, tape in enumerate(orig.tapes, 1):
        add('tape%d/head' % f, 'tape', f, 0, 10)
        at, n = 10, 0
        while at < len(tape):
            n += 1
            if tape[at] == 0x30:
                add('tape%d/text%d' % (f, n), 'tape', f, at, 2 + tape[at + 1])
                at += 2 + tape[at + 1]
                continue
            length = tape[at + 3] | tape[at + 4] << 8
            add('tape%d/block%d_head' % (f, n), 'tape', f, at, 6)
            if length == 19:
                add('tape%d/block%d_name' % (f, n), 'tape', f, at + 6, 17)
            elif length == 125:
                add('tape%d/loader' % f, 'basic', f, at + 6, 123)
            add('tape%d/block%d_sum' % (f, n), 'tape', f, at + 4 + length, 1)
            at += 5 + length
    f, at, length = orig.SCREEN
    add('loading/screen', 'screen', f, at, length)

    def memory_item(scenario, ident, kind, first, last, **more):
        f, at = orig.place(first, scenario)
        add(ident, kind, f, at, last - first, address='0x%04X' % first, **more)

    def code_items(scenario, prefix, first, last, code):
        run = None
        for pc in sorted(p for p in code if first <= p < last) + [None]:
            if run and (pc is None or pc != run[1]):
                memory_item(scenario, '%s/code_%04x' % (prefix, run[0]), 'code', run[0], min(run[1], last))
                run = None
            if pc is not None:
                run = [run[0] if run else pc, pc + code[pc][0]]

    for s in range(1, 8):
        m = orig.memory(s)
        dis.MEM[:] = m
        code, _, _ = dis.trace((CORE_ENTRIES if s == 1 else []) + [orig.SCEN + 3 * n for n in range(8)])
        if s == 1:
            code_items(1, 'core', orig.CORE, orig.SCEN, code)
            for ident, first, last, kind in CORE_TABLES:
                memory_item(1, ident, kind, first, last)
        p = 's%d' % s
        code_items(s, p, orig.SCEN, 0x10000, code)

        def table(name, first, length, kind='bytes', **more):
            memory_item(s, '%s/%s' % (p, name), kind, first, first + length, **more)

        table('head', 0xB639, 0xB72C - 0xB639)
        nodes = m[AI[s - 1][0]]
        a = AI[s - 1]
        table('ai_nodes_count', a[0], 1)
        if a[1]:
            table('ai_likes', a[1], (a[2] or a[3]) - a[1])
        if a[2]:
            table('ai_worth', a[2], a[3] - a[2])
        table('ai_ranges', a[3], 2)
        table('ai_doors', a[4], 8)
        rounds = 1 + max(m[0xD39F + 40 * i + 26] for i in range(20) if m[0xD39F + 40 * i + 37] & 1 and m[0xD39F + 40 * i + 26] != 255
                         and not (s == 4 and i > 15))
        table('ai_rounds', a[5], 10 * rounds)
        end = a[6]
        for _ in range(nodes + 1):
            end += m[end] & 127
        table('ai_links', a[6], end + 1 - a[6])
        areas = 0
        while m[a[7] + 5 * areas] != 255:
            areas += 1
        table('ai_areas', a[7], 5 * areas + 1)
        table('ai_nodes', a[8], 2 * nodes)
        most = max(m[a[7] + 5 * k + 4] for k in range(areas))
        if a[10]:
            table('ai_lengths_2', a[10], 21)
            most = 16
        table('ai_lengths', a[9], min(most * (most - 1) // 2, 0x10000 - a[9]))
        sets, bodies, deaths, names, words, ground, weapons, things = (word(m, k) for k in range(0xB71C, 0xB72C, 2))
        table('body_sets', sets, bodies - sets)
        table('bodies', bodies, deaths - bodies)
        table('deaths', deaths, names - deaths)
        table('names', names, words - names, 'texts')
        end = text_end(m, words, 1)
        while m[end] == 0x7C or 0x20 <= m[end] < 0x80:
            end += 1
        table('words', words, min(end, ground) - words, 'texts')
        table('ground', ground, weapons - ground)
        table('weapons', weapons, things - weapons)
        table('things', things, 6 * m[0xB639])
        for name, first, length in SPECIAL.get(s, []):
            table(name, first, length)
        table('tile_flags', 0xD2FF, 160)
        table('units', 0xD39F, 800)
        table('map', 0xD6BF, 4000, 'map')
        table('tiles', 0xE65F, 320)
        table('plan', 0xE79F, 320)
        table('pictures', 0xE8DF, 185 * 32, 'pictures', count=185, note='those that a tile or a unit uses are in gfx/tiles')
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'map.json'), 'w') as f:
        f.write('[\n' + ',\n'.join(json.dumps(i) for i in items) + '\n]\n')
    print(len(items), 'items')


if __name__ == '__main__':
    main()

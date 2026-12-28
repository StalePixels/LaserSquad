#!/usr/bin/env python3
"""Looks for parts of the original in a file, such as the NEX.

usage: clean.py FILE ...

It takes texts and rows of pixels from the tapes, in many places, and searches for
them. A row that says nothing is left out: equal bytes, or numbers that count up.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'map'))
import orig  # noqa: E402

LONG = 16


def main():
    bad = 0
    # the TZX heads are no part of the game
    pieces = {}
    for f, tape in enumerate(orig.tapes, 1):
        for at in range(60, len(tape) - LONG, 7):
            piece = tape[at:at + LONG]
            steps = [b - a for a, b in zip(piece, piece[1:])]
            if len(set(piece)) > 4 and steps.count(1) < LONG // 2:
                pieces.setdefault(piece, (f, at))
    for name in sys.argv[1:]:
        with open(name, 'rb') as f:
            data = f.read()
        found = [(place, data.find(piece)) for piece, place in pieces.items() if piece in data]
        print('%s: %d pieces of the tapes looked for, %d found' % (name, len(pieces), len(found)))
        for (f, at), where in found[:20]:
            print('  file %d at %d is at %d' % (f, at, where))
        bad += len(found)
    sys.exit(bad != 0)


if __name__ == '__main__':
    main()

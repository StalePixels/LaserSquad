"""The original game in memory: the bytes of the four tapes at their addresses.

The first tape has the loading screen at 0x4000 and the core at 0x5E28. Each
scenario is a block of its own that loads at 0xB621, to the end of memory.
Nothing is packed or moved, so each byte has a place in a file.
"""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'build', 'map')
FILES = ['Laser Squad Plus Scenarios 1 & 2.tzx', 'Laser Squad Scenarios 3 - 5.tzx',
         'Laser Squad Scenario 6.tzx', 'Laser Squad Scenario 7.tzx']
SCREEN = (1, 224, 6912)
CORE, CORE_AT, CORE_LENGTH = 0x5E28, (1, 7167), 22521
SCEN, SCEN_LENGTH = 0xB621, 18911
# Scenario 1 to 7: (file from 1, offset of the first byte after the flag).
SCENARIOS = [(1, 29695), (1, 48613), (2, 46), (2, 18964), (2, 37882), (3, 46), (4, 46)]

tapes = []
for _name in FILES:
    with open(os.path.join(ROOT, 'original', _name), 'rb') as _f:
        tapes.append(_f.read())


def memory(scenario):
    """64K with the core and scenario 1 to 7."""
    m = bytearray(65536)
    m[0x4000:0x4000 + 6912] = tapes[0][SCREEN[1]:SCREEN[1] + 6912]
    m[CORE:CORE + CORE_LENGTH] = tapes[0][CORE_AT[1]:CORE_AT[1] + CORE_LENGTH]
    f, at = SCENARIOS[scenario - 1]
    m[SCEN:] = tapes[f - 1][at:at + SCEN_LENGTH]
    assert len(m) == 65536
    return m


def place(address, scenario=1):
    """(file from 1, offset) of an address."""
    if CORE <= address < CORE + CORE_LENGTH:
        return 1, CORE_AT[1] + address - CORE
    if SCEN <= address <= 0xFFFF:
        f, at = SCENARIOS[scenario - 1]
        return f, at + address - SCEN
    raise ValueError(hex(address))

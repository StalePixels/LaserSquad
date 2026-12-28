# The original: Laser Squad

Four tapes make one game. This page says where everything is in them and how the game behaves. The engine in `src/rules` and `src/ai` was written from it. Addresses are those of the running original. `tools/map/orig.py` turns an address into a place in a file.

## The files

| File | Block | In memory |
|---|---|---|
| `Laser Squad Plus Scenarios 1 & 2.tzx` | loader in BASIC, `70:123` | |
| | loading screen, `224:6912` | 0x4000 |
| | core, `7167:22521` | 0x5E28, and the program starts there |
| | scenario 1, `29695:18911` | 0xB621 to 0xFFFF |
| | scenario 2, `48613:18911` | the same |
| `Laser Squad Scenarios 3 - 5.tzx` | scenarios 3, 4, 5: `46:18911`, `18964:18911`, `37882:18911` | the same |
| `Laser Squad Scenario 6.tzx` | `46:18911` | the same |
| `Laser Squad Scenario 7.tzx` | `46:18911` | the same |

All blocks have the ROM's format. Nothing is packed or scrambled. The flag byte of a scenario block is the number that the core's menu asks for, plus 0x63. The tapes of scenario 6 and 7 have the flags of 1 and 2.

The core has the turns, the screens, the texts and the rules. A scenario has its map, units, things, pictures, names, and the program of the computer's player, with rules of its own. The scenario block is the whole state of a game: the original saves it as it is.

## The core

| Address | What it is |
|---|---|
| 0xA64E | messages, in the language below |
| 0xAC06 | words of the messages |
| 0xB239 | 112 characters of 8 bytes, from 0x20 to 0x8F. 0x5B and up are parts of frames, arrows and badges |
| 0xB531 | 13 sounds of 10 bytes |

### Texts

A list of texts or words has 0x7C behind each one and before the first. Text n is behind the n-th 0x7C. A byte below 0xF1 in a text is the number of a word, or a letter after 0xFB. `/` starts a new line. Commands:

| Byte | |
|---|---|
| 0xFF, 0xFD / 0xFE | words of the core / of the scenario |
| 0xFC / 0xFB | the next bytes are words / letters |
| 0xFA / 0xF9 | letters two rows high / one row high |
| 0xF8 / 0xF7 | across / down |
| 0xF6 a (b) | colours. Big letters have a second byte for the lower row |
| 0xF5 row column | place |
| 0xF4 / 0xF3 | a space after a word / none |
| 0xF2 / 0xF1 | a slash is a new line / a space |

Names are texts of the scenario, by tile number: ground, things, units, then the two sides at 160 and 161.

### Sounds

Count, repeats, then four pairs of step and length. The speaker changes four times with these lengths, `repeats` times over. Then each length changes by its step, and all of this happens `count` times. A length n lasts 63 n + 96 T-states, and 0 is 256.

## A scenario

| Address | What it is |
|---|---|
| 0xB621 | eight jumps: computer's turn, computer's answer to a move, noise, cover of the view, before a step, end of a side's turn, two for an extra action |
| 0xB639 | number of things |
| 0xB63A | [20] for how many turns the computer still knows a unit |
| 0xB64E | tiles for a blow, to 0xFF. Then two for a wound |
| 0xB655 | [7] turns of memory by level. 0xB65C and 0xB65D: points for each side when the other has nobody |
| 0xB65E | [6][3] start tiles: tile, side, the ground under it |
| 0xB670 | [20] levels in which a unit is there, a bit each |
| 0xB684 | number of levels |
| 0xB685, 0xB6A3 | [30] prices for the two sides, 0xFF is not for sale |
| 0xB6C1 | [5][7] armours: front, left, right, rear, action points, bulk that can be carried, price |
| 0xB6E4 | [20] which side equips the unit (bits 0 and 1), and bit 2: it is put on the map by hand |
| 0xB6F8 | credits of the two sides. 0xB6FA: credits by level |
| 0xB701 | last turn |
| 0xB704 | for each side: 1 when it gets points for damage |
| 0xB706 | 1: the computer has the second side |
| 0xB707 | [2] view and cursor of each side |
| 0xB70F | points. 0xB711: turn. 0xB712: side. 0xB713: the unit seen last. 0xB714: alarm |
| 0xB71C to 0xB72B | addresses of: sets of body pictures, body pictures, death pictures, names, words, ground, weapons, things |
| 0xD2FF | [160] flags of a tile: bit 0 stops sight, bit 1 stops a throw, bit 2 stops the computer's straight walk, bits 3 to 7 its picture in the scanner |
| 0xD39F | [20] units of 40 bytes |
| 0xD6BF | the map, 50 rows of 80 tiles |
| 0xE65F | [160] colours and picture of each tile |
| 0xE79F | [160] the same for the plan, the map from above that shots go over |
| 0xE8DF | [185] pictures of 32 bytes: four characters, top left, top right, bottom left, bottom right |

Tiles 1 to 109 are ground, 110 to 139 are things, 140 to 159 are the units.

`src/rules/rules.h` has the records of a unit, a weapon, a kind of ground and a thing, field by field.

The body of a unit is picture `sets[type * 32 + (thing in hand - 109, or 0)]`, and then one of 8 by its direction.

## Rules

### Turns

A game has a number of turns. In each, side 0 moves, then side 1. It ends when a side has 100 points, or in the last turn: the test of the turn number is part of every test for the end, so the first shot or blow of the last turn ends the game.

At the start of its side's turn a unit gets its action points: `base - burden`, less `(lost constitution) / wound_part`, less the points of its armour. All divisions with "rounded" go up from half of the divisor.

- burden = `rounded(base * 32 / (strength * 32 / weight)) / 2`
- Half of the full points is the free amount. Points used beyond it come off the stamina. Points left of it are added.
- With a stamina below 32 the action points are halved. The least is a tenth of the full points.

### Steps

A step costs the ground's price for the kind of walker, 2 more on a diagonal, and the price to step over a thing. Backwards costs double. A turn costs 1. Ground with 255 cannot be entered.

Two units of a side can pass through one place when their sizes add up to less than 21. A unit that ends there goes back to where it stood alone, and gets its points back.

Fault: when the ground cannot be entered, the core takes the tile number under the unit for the result of the test. So a wall can only be hit from ground number 1. Scenario 6 repairs this in the core.

### Sight

A line of tiles goes from one unit to the other, and must be free in both directions. The step is along the longer way, or on the diagonal. A unit sees what is in front: the quarter of the map in its direction.

### Shots

For a weapon with ammunition, `s = rounded(weapon skill / shot_part)`. The chance to hit is at most 100.

| Shot | Chance | Price |
|---|---|---|
| automatic | `autos + s / 4` | `full points * 8 / auto_ap`, 1 at least |
| snap | `snap + s / 2` | `full points * 8 / snap_ap` |
| aimed | `aim + s` | `full points * 8 / aim_ap` |
| throw | agility | a fifth of the full points |

A random number of 0 to 99 that is not below the chance is a miss. Both coordinates of the target then move by an amount that grows with the distance and with the size of the miss. The shot goes pixel by pixel over the plan of the map, and stops at the first set pixel. The place of the shooter is empty for it. A step counts 2, a diagonal one 3, and the way is at most 16 times the range.

A burst has 3 or more shots between two places, and each end strays by itself.

Damage is half of the weapon's damage and a random part of up to all of it more. From this go the cover of the ground, then the armour on the side that is hit. The armour loses half of what went through.

A blast sends its power to all places up to five away, in lines. Each place takes what the ground there absorbs, and a sixteenth of the power for each 1 of the way. A blast in a wall moves to the free place next to it that is nearest to the shooter. Ground of kind 7 explodes too.

### Close combat

Damage and skill come from the weapon and a part of strength and agility, or from the unit's own values. The chance is the skill less the agility of the other, halved from the side and quartered from behind.

### Answers to a move

After each step, every enemy that sees the unit and has it in front can fire, when it has half of its points left. Each one does this once while the unit acts.

### Panic

When a unit with something in its hands is selected, a random number of 0 to 51 below 32 that is not below its morale makes it drop the thing. This happens once in a turn.

The death of a unit changes the morale of all: up for the other side, down for its own.

Faults: a wound was meant to lower the morale, and a wrong test always leaves this out. Damage to the ground gives morale to the side that won some last.

## The computer's player

Each scenario has a copy of this program with small changes. `ai_places` in `src/ai/ai.c` has the places of its tables, and `src/ai/ai.h` their form.

- **Nodes**: places on the map, with the ways between them and their lengths.
- **Areas**: rectangles with a number, and a table of the ways between areas.
- **Rounds**: for each unit up to 7 nodes, flags, and a kind that says which areas it likes.

For each unit in turn: it loads its weapon. If it sees an enemy, it looks for the place next to it where no enemy sees it, keeps the points for that step, fires while it can, and hides. If it knows of an enemy in sight, it turns to it. If it knows where an enemy is, it scores all enemies by their value, what they carry, their area, the way to them, and how fresh the knowledge is. Then it goes by the shortest way to a node that sees the best one. Otherwise it follows its round. After an alarm it keeps half of its points for answers.

Knowledge of a unit lasts as many turns as the level says. A shot that is heard gives it too.

The differences between the scenarios:

| Scenario | Rules of its own | Changes to the computer's player |
|---|---|---|
| 1 | | |
| 2 | tile 0x14 becomes 0x4B when somebody steps on it, until the side has moved | the reserve of points is that of the last unit |
| 3 | a unit with a value of 24 can leave over tiles 0x1A to 0x1D: 34 points. The game ends when units 145 to 147 are gone, or no enemy is left. A key works on tile 0x28 | ways of at most 10 nodes |
| 4 | against the computer, units 148 to 159 come back three turns after their death | units 156 to 159 go for seven plants and eat them. The ammunition does not run out |
| 5 | lifts 25 rows up and down. Thing 0x85 at the right edge wins. Units 152 to 159 come back | some units run to what they see and fight |
| 6 | thing 0x85 at the left edge wins. Tile 0x25 becomes 0x26 for a unit of side 1. Units 156 to 159 come back after 5 or 10 turns | |
| 7 | both sides get new units, by a clock for each side, up to a fixed number | the reserve of points stays from turn to turn |

A unit of the computer that has nowhere to go, or that is about to move when the last enemy dies, can hold the original for ever. The new program ends the turn of such a unit.

## Screens

The window has 11 x 11 tiles of 16 x 16 pixels, from pixel 8. The panel is in columns 24 to 31. The view moves so that the unit that acts is in the middle.

Fault that the new program does not have: near the edge of the map the original can leave the view where it is when the next unit fires back, and then puts that unit one tile from its place. The new program always uses the unit's own place.

## What is in no item

`tools/map/check.py` decodes all items of `tools/map/map.json` and lists the other bytes. Runs of zeros are the variables of the original's program. The short runs that are not zero are its jump tables and a few start values, all inside its code.

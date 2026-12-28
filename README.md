# Laser Squad Enhancer

A mod for the ZX Spectrum Next of the Spectrum game Laser Squad, by Target Games and Blade Software, with 256-colour pictures, hardware sprites and a map that scrolls smoothly. All seven scenarios are in one program, with no tape to load between them. The rules, the numbers and the computer's player are those of the original. The start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/title.png" width="256" height="192" alt="The loading screen with three soldiers"> <img src="docs/screenshots/valley.png" width="256" height="192" alt="Troopers in Paradise Valley, with the panel of a corporal"> <img src="docs/screenshots/rocket.png" width="256" height="192" alt="A rocket goes off between soldiers">

Two sides of up to ten soldiers fight on a map of 80 by 50 places, turn by turn. Each soldier has action points for steps, shots, doors and things. One player plays against the computer, or two against each other.

## Get the game

The game is on SPUN, the Next's package manager: [Laser Squad Enhancer](https://spun.nextbestnetwork.com/catalogue/m4cjnx). On a Next with SPUN:

```
.spun get m4cjnx
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/m4cjnx/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/laser_squad](https://www.stalepixels.com/dev/spooge/laser_squad/).

## Start it

Open `LaserSquad.nex` in the NextZXOS Browser. The first run downloads the four original tape images through the Next's WiFi and saves them beside the NEX. Later runs need no network. You can also put the files there yourself:

| File | Bytes | CRC32 |
|---|---|---|
| `Laser Squad Plus Scenarios 1 & 2.tzx` | 67525 | `2281C448` |
| `Laser Squad Scenarios 3 - 5.tzx` | 56794 | `76A07CE4` |
| `Laser Squad Scenario 6.tzx` | 18958 | `2440E377` |
| `Laser Squad Scenario 7.tzx` | 18958 | `D5AED3E8` |

The program checks them at each start, and never writes over a file that is on the card.

## Play

Choose a scenario with its number, then the controls, the number of players and the level.

| Controls | Up, down, left, right, fire |
|---|---|
| Sinclair joystick | 9, 8, 6, 7, 0 or 4, 3, 1, 2, 5 |
| Kempston joystick | the joystick |
| Protek, AGF | cursor keys, 0 |
| Keyboard | Q, A, O, P, SPACE |

**Equipment.** Give each soldier an armour from 0 to 4 with up and down, then fire. On the next page, left and right on the line OBJECT change the thing for sale. On the line of a soldier, right buys it and left gives it back. Fire twice ends the page.

**Places.** Put each soldier on a tile with a D of your own colour, with fire.

**Your turn.** Move the cursor to a soldier and press fire for a list. SELECT takes the soldier: up walks forward, down walks back, left and right turn. Fire opens the list of what the soldier can do here. A soldier holds nothing at first, so take a weapon in hand with CHANGE.

**Shots.** Put the cross on a target in front of the soldier and press fire. An automatic shot is a burst between two points. The panel has the chance to hit and the price in action points for each kind of shot.

**The other side's turn.** When an enemy walks in front of a soldier with at least half of its points left, you can fire at once. So keep some.

A side wins with 100 victory points. Most come from the death of an enemy, and some scenarios have a goal of their own.

Between two turns you can change the controls, save, load, or check the saved game. There is one saved game, `LaserSquad.sav`, beside the NEX. SAVED GAME in the first list goes on with it.

## Build

You need git, GNU make, Python 3.9 or later, and Docker with `z88dk/z88dk:latest`.

```
git submodule update --init
make            build/debug/LaserSquad.nex
make release    build/release/LaserSquad.nex
```

The build does not need the tapes. The tools that make the pictures do, in `original/`, and they need Pillow.

`game.cfg` has the settings of the start-up. [docs/map.md](docs/map.md) describes the original, and [AGENTS.md](AGENTS.md) this program.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).

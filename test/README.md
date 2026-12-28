# Tests

| Variable | |
|---|---|
| `TICKS` | the program `z88dk-ticks`, a Z80 emulator |
| `SQUAD_HARNESS` | the folder of pinesy-harness |
| `SQUAD_IMAGES` | a folder for SD card images |
| `SQUAD_BUILD` | `release` or `debug`: the NEX for `test/next`. `debug` is the default |

The tapes must be in `original/`.

- `rules/rules.py [-t TURNS] [-s SEED] [-n SEEDS] SCENARIO ...` plays whole turns twice: with the original's own code in `z88dk-ticks`, and with `src/rules` and `src/ai` compiled for this computer. Both get the same random numbers. The units of the player walk, turn, fire, throw and drop things by the seed, and the computer plays its side. After each action, points, units, things and map must be the same. `-v` prints what happens.
- `tools/map/check.py` decodes every item of `tools/map/map.json` from the tapes.
- `tools/tiles.py check` and `tools/masks.py check` compare the pictures with their masks.
- `tools/clean.py FILE ...` looks for parts of the tapes in the NEX and in other files.
- `next/play.sh STEPS` starts the NEX from NextZXOS in the emulator and plays the steps of a file. `next/drive.lua` has the list of steps. The pictures and the log are in `build/runs/`. `next/game.txt` plays a whole game, with `SQUAD_KEY` for the scenario. `next/save.txt` saves and loads.
- `rules/z80.py` compares the rules as zsdcc compiles them with those of `rules.py`. `-r` is for the options of the release.

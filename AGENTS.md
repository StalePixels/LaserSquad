# LaserSquad

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/LaserSquad.nex`. `make release` builds `build/release/LaserSquad.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How the game works

| Path | What it is | Where |
|---|---|---|
| `src/main.c` | start, clock, the course of a game | main memory |
| `src/asks.c` | what the rules ask for: views, sounds, waits | main memory |
| `src/files.c` | the only code that reads the card: scenarios, our pictures, the saved game | main memory |
| `src/sound.c` | the original's beeper on the DAC, through the copper | main memory |
| `src/input.c`, `src/blit.c` | controls; copies to Layer 2 and to the sprites | main memory |
| `src/rules/world.c`, `state.c` | sight, places, things, points, and the shared state | main memory |
| `src/rules/act.c`, `combat.c`, `game.c`, `special.c` | steps and blows; shots and blasts; equipment and turns; the rules of one scenario | bank 16 |
| `src/ai/` | the computer's player | bank 17 |
| `src/view/` | the map on Layer 2, the sprites, the effects | bank 18 |
| `src/ui/` | text and its language, menus, a player's turn, aim, equipment | bank 19 |

`src/game.h` has the page plan and the interfaces. `src/rules/rules.h` has the state, the records of the scenario and the interface of the rules. `docs/map.md` describes the original.

### Memory

The scenario block of the tape is the state of the game. In play it is in MMU0 to MMU2 from address 0, so `ORIG(address)` is a pointer, and the core's texts are behind it at 0x4A00. No ROM is mapped then. Only `files.c` maps it, for its calls, and the interrupt does nothing meanwhile (`quiet`). MMU3 is a window: whoever needs it maps it, and nobody puts it back. A blit has a page of pictures in MMU2 for a moment.

A saved game is a copy of the scenario block with a head.

Banks call each other through main memory. `src/ai/far.h` and `src/ui/far.h` have macros with the names of the rules, so those calls look like local ones. `sp.py audit` lists them, because it does not see through macros. A variable that two banks use is in `rules/state.c`, `rules/world.c` or `shared.c`, never in a bank.

### Rules

- `src/rules/` and `src/ai/` change the state and never draw. What must be seen or heard, they ask for with the functions at the end of `rules.h`. They have no hardware in them and compile for the computer too, with `HOST`.
- A comment that starts with `Fault` marks a mistake of the original that is here on purpose. The computer's player depends on many of them.
- The order of the calls of `chance()` is part of the rules.
- After a change there, run `test/rules/rules.py` for the scenarios that reach it.
- `row_starts[]` gives the place of a row in the map. zsdcc makes a wrong product of `row * 80` in some places, so do not write that.

### Picture

Layer 2 is a ring of 16 x 12 places. The place at row r and column c of the map is always at r % 12 and c % 16, and the scroll registers put the window on it. `places_draw` draws only places with other pictures than before. A thing lies over its ground, and a unit is a sprite over both. During a shot the plan of the map shows, as in the original, because the shot stops at its pixels.

Text is on the tilemap, over everything. A tile has rows of 8 colours, so one set of tiles serves all colours. `slot_of` makes a palette when a colour is first used, and `cls` frees them.

A picture of a scenario is a tile number with its colours. `tools/tiles.py` explains the masks and the pack at the end of the NEX, `tools/art/paint.py` paints them. The loading screen is `tools/art/loading.py`, the effects are `tools/art/effects.py`, and the colours are in `tools/art/palette.py`. After a change:

```
python3 tools/art/paint.py && python3 tools/tiles.py make
python3 tools/art/loading.py && tools/masks.py make loading
```

### Tests

`test/README.md` says what each needs and checks.

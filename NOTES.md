# Notes

State on 2026-12-27: plays on a PC from the port's own code; the badge builds
link. **Nothing here has run on a badge yet.**

## Decisions

- **800x480 at 1:1.** The game is 640x480 and the panel 800x480. Scaling would
  blur or repeat pixels, and make a picture dearer. The engine takes its width
  from `screen->w` nearly everywhere, so a level shows 25 tiles across in place
  of 20. All levels are at least 100 tiles wide. "Wide picture" off is 640x480.
- **Own renderer** (`port/sx_draw.c`). SDL 1.2 blits of 32-bit surfaces became
  RGB565 sprites in columns of spans, a display list, and strips of 48 lines
  that both cores take in turn.
- **One data file.** `supertux.zip` is stored, not compressed: 778 files in one
  open file, read in place.
- **Upstream is unchanged in the tree.** `sources.cmake` changes copies at
  configure time and stops when a text to change is not found.
- **C++ exceptions are off**: neither the engine nor the port has a `throw` or
  a `catch`. A failed `new` ends the app.
- **Saves**: written to `.new` with an end mark, `fsync`, then renamed. The next
  start repairs a cut at any step.

Changed from upstream's behaviour: Keyboard Setup waits for Enter before it
takes a key; the last level is saved before the ending and not after it; coins
of the title's demo do not count in a bonus island; Space enters a level.

## Measured on a PC

Instructions a picture at 800x480 with sound, 10 s of play with the bot
(callgrind, x86-64, difference of a 12 s and a 22 s run). A vector copy counts
as few instructions there, so memory traffic is not in these numbers.

| Level | Instructions |
|---|---|
| world1/level1 | 1.05 M |
| world1/level15 | 1.60 M |
| world1/level19 | 1.33 M |
| bonus1/matr1x-level2 (gradient, snow) | 3.67 M |

The scout had 6 to 14 M at 640x480 for upstream's own SDL drawing.

- Heap, 32-bit build, at most 9.1 MB at a picture. The badge adds three pictures
  (2.3 MB) and stacks.
- App: 883,536 bytes (release), 1,050,336 (with log).
- Internal RAM: static data 36 KB; all of `malloc` goes to PSRAM.

## Tested on a PC

- All 76 levels played by the bot for up to 100 s, with the address and
  undefined behaviour checks: clean.
- `host/tests/`: menus, every key, key setup, gamepad (with a pull-out while a
  button is down), mouse, pause, death, game over, level end, map, ending.
- One and two drawing threads give the same pictures; the thread checker finds
  nothing.
- Saves: a cut after the old file went, a half-written new file with and
  without an old one, a damaged save, random bytes as the settings.

## Open

- Everything on the badge: speed, loading time, sound, USB, power button.
- If drawing is too slow: leave the background out below solid tiles, or draw
  the strips in internal RAM.

## Lessons for the skill

- A small class whose constructor resets a global is a trap for a snapshot of
  settings: each copy of `PlayerKeymap` put the default keys back. Copy plain
  values. Source: `port/sx_engine.cpp`. Badge: no. Belongs: port-game, engine
  traps.
- `assert()` can hold code that must run (`tile.cpp` reads a tile's number in
  one). Build with `-UNDEBUG`, or the first use of a tile crashes. Source:
  `sources.cmake`. Badge: no. Belongs: port-game, engine traps.
- A test script with fixed times breaks when a level loads slowly. Count each
  wait from when the line before it was done. Source: `port/sx_script.c`.
  Badge: no. Belongs: port-game, tests.
- Let tests call cheats only when the engine is in a level: a pointer to the
  last level can be one to a dead stack frame. Source: `sx_test()`. Badge: no.
  Belongs: port-game, tests.
- callgrind counts a `rep stosb` a byte at a time: a clear of 768 KB looked like
  25% of the work. It was still a clear that nothing needed. Source:
  `port/sx_draw.c`, `covers()`. Badge: no. Belongs: port-game, measuring.
- One old engine can have files under different licences: `lispreader.cpp` is
  LGPL in a GPL game. Read every header. Source: `REUSE.toml`. Badge: no.
  Belongs: tanmatsu, licences.

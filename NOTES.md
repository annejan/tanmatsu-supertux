# Notes

State on 2026-12-27: runs on the badge. Four runs, three of them whole by
script, without a crash.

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
- App: 883,616 bytes (release), 1,050,400 (with log).
- Internal RAM: static data 36 KB; all of `malloc` goes to PSRAM.

## Measured on the badge

Debug build, 800x480, 2026-12-27, `tools/autotest/first.txt` and `heavy.txt`.

| Scene | Pictures made a second | Game | Drawing |
|---|---|---|---|
| Level 1; bonus level 1 | 60 (the limit) | 1.5 to 2.0 ms | 11 to 14 ms, longest 17 |
| World map | 60 | 0.9 ms | 10 to 12 ms |
| Title, no script | 58 | 9.5 ms | 16 ms, longest 21 |
| Title and menus, by script | 31 to 34, with screenshots written in that time | 16 ms | 15 to 16 ms, longest 22 |
| Credits (Ogg Vorbis) | 36 to 42 | 11 ms | 13 to 15 ms |

- **The panel shows about 30 a second**: of 60 pictures the present path
  replaces half (`shown` and `replaced` in the log).
- First picture about 5.5 s after the game's task starts.
- A lost life costs about 2 to 3 s: the level is read again, then its title.
- Free: internal RAM 306 KB at least, PSRAM 18.1 MB at least. The game's stack
  uses 11 KB of 96.
- Sound: 44,100 frames a second, 5 to 12% of a core with MOD music, 14% with
  Ogg Vorbis; the longest block 6.1 ms of 11.6.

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

- Why the panel gets 30 and not 60 pictures a second.
- The title screen: 9.5 ms in the game's part, where a level takes 2.
- The first two runs of `heavy.txt` chose Bonus Island II in place of I. Two
  changes went in together (titles read without the maps, a resting mouse
  ignored) and the third run was right: which of them was the cause is open.
- The picture on the panel: the camera saw only black, so the pictures were
  judged from the game's own screenshots.
- Sound by ear, the gamepad, the power button: not tried yet on the badge.
- Drawing: leave the background out below solid tiles, or draw the strips in
  internal RAM.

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
- Old code that loads a whole file for its title is quick on a PC and stops a
  menu for 4 s from an SD card. Look at each menu's opening time on the badge.
  Source: `sources.cmake`, title.cpp. Badge: yes. Belongs: port-game, loading.
- A frame counter in the engine is not what the panel shows: log the present
  path's `shown` too. Source: `tpk_display_get_stats`. Badge: yes. Belongs:
  port-game, measuring.
- Let tests call cheats only when the engine is in a level: a pointer to the
  last level can be one to a dead stack frame. Source: `sx_test()`. Badge: no.
  Belongs: port-game, tests.
- callgrind counts a `rep stosb` a byte at a time: a clear of 768 KB looked like
  25% of the work. It was still a clear that nothing needed. Source:
  `port/sx_draw.c`, `covers()`. Badge: no. Belongs: port-game, measuring.
- One old engine can have files under different licences: `lispreader.cpp` is
  LGPL in a GPL game. Read every header. Source: `REUSE.toml`. Badge: no.
  Belongs: tanmatsu, licences.

# Notes

State on 2026-12-27: runs on the badge. Four runs by script without a crash.
Then the owner played it by hand, with a USB gamepad and with the badge's
keyboard; of the script's run with sound they said "looks nice, sounds nice".
They left the game themselves, by which way is not known. That was build
94e29c5. The drawing path without the PPA and the data with the later sounds
ran on the badge by script later that day, in debug and release builds; nobody
has played them by hand yet.

## Decisions

- **800x480 at 1:1.** The game is 640x480 and the panel 800x480. Scaling would
  blur or repeat pixels, and make a picture dearer. The engine takes its width
  from `screen->w` nearly everywhere, so a level shows 25 tiles across in place
  of 20. All levels are at least 100 tiles wide. "Wide picture" off is 640x480.
- **Own renderer** (`port/sx_draw.c`). SDL 1.2 blits of 32-bit surfaces became
  RGB565 sprites in columns of spans, a display list, and strips that both
  cores take in turn.
- **All pictures lie turned, as the panel does** (`port/sx_draw.c`,
  `port/sx_panel.c`). The panel stands on its side. Sprites are turned once,
  when they are made, and strips of 32 of the panel's lines go straight into one
  of its three framebuffers. So there is no PPA pass and no picture beside
  the framebuffers in PSRAM. A flip waits until the picture before it got its
  refresh: every picture is shown, and the panel sets the pace.
- **Sounds and one tune are later ones of the SuperTux Team**: see
  `data/README.md`.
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

The first slot, with the PPA: build 94e29c5, before the present drawing path. Debug build, 800x480, 2026-12-27, `tools/autotest/first.txt` and `heavy.txt`.

| Scene | Pictures made a second | Game | Drawing |
|---|---|---|---|
| Level 1; bonus level 1 | 60 (the limit) | 1.5 to 2.0 ms | 11 to 14 ms, longest 17 |
| World map | 60 | 0.9 ms | 10 to 12 ms |
| Title, no script | 58 | 9.5 ms | 16 ms, longest 21 |
| Title and menus, by script | 31 to 34, with screenshots written in that time | 16 ms | 15 to 16 ms, longest 22 |
| Credits (Ogg Vorbis) | 36 to 42 | 11 ms | 13 to 15 ms |

- **The panel showed about 30 a second**: of 60 pictures the present path
  replaced half (`shown` and `replaced` in the log). See "From 30 to 60".
- The game's times in the title and the credits have waits of the engine in
  them (25 ms in a dialog, 10 ms in the credits) and, for the title, the first
  loading. The two waits are gone now.
- First picture about 5.5 s after the game's task starts.
- A lost life costs about 2 to 3 s: the level is read again, then its title.
- Free: internal RAM 306 KB at least, PSRAM 18.1 MB at least. The game's stack
  uses 11 KB of 96.
- Sound: 44,100 frames a second, 5 to 12% of a core with MOD music, 14% with
  Ogg Vorbis; the longest block 6.1 ms of 11.6.

### Without the PPA

Build 55d9208, debug, `tools/autotest/panel.txt`, the first run in an empty
save slot. Windows of 5 s without a load or a screenshot in them:

| Scene | Pictures in refreshes | Game | Drawing | Wait for the panel |
|---|---|---|---|---|
| Title and menus | 316 in 316 | 1.4 ms | 14.7 ms, longest 16.4 | 0.2 ms |
| World map, with its opening | 288 in 304 | 0.7 ms | 10.0 ms, longest 12.0 | 5.4 ms |
| Level 1, strips | 308 in 308, 306 in 306 | 1.4 to 1.6 ms | 12.5 to 12.7 ms, longest 14.2 | 1.9 to 2.5 ms |
| Level 1, straight into the panel's buffer (`direct`) | 306 in 306, 293 in 306 | 1.6 ms | 11.7 to 11.9 ms, longest 14.5 | 2.8 to 3.0 ms |
| Level 1, 640 wide | 304 in 304 | 1.5 ms | 10.3 ms, longest 11.6 | 4.5 ms |
| Credits | 306 in 306 | 1.1 ms | 12.4 ms, longest 14.7 | 2.8 ms |

- 60 a second reach the panel, where it was 30. The title has the least room:
  15 ms of 16.7 with the cache.
- The release build gave the same: 306 to 313 pictures in as many refreshes.
- `direct` is quicker by about 1 ms. Both keep up, so strips stay the default;
  `direct` is the next step for a heavier scene.
- The cache takes 0.3 to 0.5 ms. Sound: 7 to 14% of a core, the longest block
  4.6 ms of 11.6.
- Free: internal RAM 247 KB at least, PSRAM 18.8 MB at least.
- The screenshots and, for the release build, the panel's buffer read over JTAG
  show the right picture and colours. Tearing cannot be seen that way.

### The watchdog of the bootloader

The first debug build of 55d9208 started again every 11 s: 26 starts, 26 resets,
"reset reason 7". A second build of the same commit did so too. The older build,
the release build and a build with four more lines ran to the end.

- The reset cause was 0x10 on both cores: the RTC watchdog (LP_WDT). The
  bootloader starts it with 9 s.
- ESP-IDF's `init_disable_rtc_wdt` switches it off before `app_main()`, and it
  is in the failing build, in the start-up table and with the same code. Still
  the enable bit was on while the game ran: LP_WDT config0 read 0xc007ee00, and
  0x4007ee00 in a build that runs.
- Why the write has no effect in some builds is not known. `app_main()` now
  looks at the bit and repeats until it is off (`stop_boot_watchdog()`). Tested
  with the bit switched on just before: off after 1 try, no reset.
- With a debugger the fault is gone: OpenOCD switches the watchdogs off when it
  halts the chip. Read the register without a halt:
  `riscv set_mem_access sysbus`, `init`, `mdw 0x50116000`.

## From 30 to 60

This was written before the measurement above.

The port kit's present task turned each finished picture with the PPA: 768 KB
read and 768 KB written, in PSRAM. In other ports the same pass takes 23 ms for
640x400 (display.md of the port-game skill). It starts when the picture before
it has its refresh, so a pass longer than one refresh of 16.7 ms gives every
second refresh: 30 a second, whatever the game does.

What a picture copies, counted on a PC, in pixels (the picture has 384,000):
background 154,000 to 328,000, other solid things 80,000 to 241,000, spans of
other sprites 52,000 to 75,000 (their whole rectangles, so at most). Together 447,000 to 507,000. That is
the `memcpy` of the profile. Of the background 10,000 to 49,000 are below solid
tiles, so leaving those out gains little, and the scrolling makes all of the
picture new. The copy that could go was the PPA's.

Estimate: the game 2 ms, drawing 8 to 13 ms, the cache 1 to 2 ms: 60 a second
in levels and on the map, with some pictures late in the heaviest scenes. A
picture that takes longer than a refresh now costs one refresh, not a fall to
30: three buffers let the game go on.

A strip in internal RAM and one copy is slower than drawing straight into the
framebuffer, by about 1 ms: things lie only 1.2 to 1.3 times on top of each
other. `tools/autotest/panel.txt` measures both.

## Tested on a PC

- All 76 levels played by the bot for up to 100 s, with the address and
  undefined behaviour checks: clean.
- `host/tests/`: menus, every key, key setup, gamepad (with a pull-out while a
  button is down), mouse, pause, death, game over, level end, map, ending.
- The turned renderer gives the same 27,412 pictures as the one before it, by
  checksum, in all five scripts; direct or by strips, on one or two threads.
- One and two drawing threads give the same pictures; the thread checker finds
  nothing.
- Saves: a cut after the old file went, a half-written new file with and
  without an old one, a damaged save, random bytes as the settings.

## Open

- Tearing, and the black sides at 640 wide, on the panel itself: nobody has
  looked yet.
- Why ESP-IDF's start-up does not switch the RTC watchdog off in some builds.
- `lifeup.wav`, `fall.wav` and `shoot.wav` are by Nathan McCoy, who gave them to
  the SuperTux project. Its AUTHORS names no terms for them. The owner knows
  this and decided on 2026-12-27 to include them, with their maker named.
- The levels and graphics have the licence of the release as a whole; their
  makers are in its AUTHORS, not file by file.
- The first two runs of `heavy.txt` chose Bonus Island II in place of I. Two
  changes went in together (titles read without the maps, a resting mouse
  ignored) and the third run was right: which of them was the cause is open.
- The picture on the panel: the camera saw only black, so the pictures were
  judged from the game's own screenshots.
- A power cut during a save: not tried on the badge. The power button was, by
  the owner on 2026-12-27: a level finished, left with the button, and the
  progress was there at the next start (local release build of 867a5cc).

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
- A picture as large as the panel costs the PPA more than one refresh to turn,
  and then the panel gets 30 a second while the game makes 60. A renderer of
  your own can turn its sprites when it loads them, and draw in the panel's
  order from then on: only the functions that take places have to know. Compare
  checksums of all pictures before and after. Source: `port/sx_draw.c`. Badge:
  yes, 30 before and 60 after. Belongs: port-game, display.
- "Reset reason 7 (watchdog)" about 11 s after each start, with no panic text:
  the bootloader's RTC watchdog can still be on in the app, in one build and not
  in the next. Check `wdt_hal_is_enabled()` first thing in `app_main()` and
  switch it off. Source: `main/main.c`, NOTES.md. Badge: yes. Belongs:
  port-game, boot loop.
- A crash that goes away under JTAG can be a watchdog: OpenOCD switches them off
  at a halt. Read registers over the system bus of the running chip. Source:
  NOTES.md. Badge: yes. Belongs: port-game, diagnostics.
- Write each start with its reset reason to the card: 26 restarts looked like a
  silent console and nothing else. Source: `tpk_heartbeat_record()`. Badge: yes.
  Belongs: port-game, tests.
- An average over a window of 5 s hides a loading time or a wait of the engine
  in "game". Measure without `SDL_Delay()`, and drop the window with the load.
  Source: NOTES.md, "Measured on the badge". Badge: yes. Belongs: port-game,
  measuring.
- "The whole game is GPL" is not proof for its sounds. Look at the texts in
  modules (instrument names) and the tags of WAV files, match each file by its
  git hash to the commit that brought it, and read the project's later AUTHORS:
  it may have replaced the doubtful ones itself. Source: `data/README.md`.
  Badge: no. Belongs: tanmatsu, licences.
- A test script must not play in the owner's save slot. Source:
  `tools/autotest/panel.txt`. Badge: no. Belongs: port-game, tests.
- Let tests call cheats only when the engine is in a level: a pointer to the
  last level can be one to a dead stack frame. Source: `sx_test()`. Badge: no.
  Belongs: port-game, tests.
- callgrind counts a `rep stosb` a byte at a time: a clear of 768 KB looked like
  25% of the work. It was still a clear that nothing needed. Source:
  `port/sx_draw.c`, `covers()`. Badge: no. Belongs: port-game, measuring.
- One old engine can have files under different licences: `lispreader.cpp` is
  LGPL in a GPL game. Read every header. Source: `REUSE.toml`. Badge: no.
  Belongs: tanmatsu, licences.

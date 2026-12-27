# SuperTux for Tanmatsu

SuperTux 0.1.3, the free jump and run game of 2005, on the Tanmatsu badge
(ESP32-P4): 26 levels of Antarctica, two bonus islands, music and sound.

**Status:** plays on the badge, by script and by hand with the badge's
keyboard and a USB gamepad. The present version draws 60 pictures a second in
levels; it was played by hand on the badge on 2026-12-27, with a save and the
power button.

## Play

| | Keyboard | USB gamepad |
|---|---|---|
| Walk, duck | arrows | D-pad or stick |
| Jump | space | A or Y |
| Run, shoot | Ctrl | X, B or a shoulder button |
| Menu, back | Esc | Start |
| Pause | P | |
| Enter a level on the map | Enter or space | A or B |
| Picture 800 or 640 wide | F5 | |

The menus also work with a USB mouse; its right button goes back. Options has
Keyboard Setup: choose a line, press Enter, then the new key. The volume keys
work everywhere. The power button saves and leaves; in a level it leaves the
level as "Abort Level" does.

The picture is 800x480, one pixel of the game on one of the panel, so it is
sharp. The game was made for 640x480: "Wide picture" off in Options gives that,
with black sides.

Your saves, settings and own levels are in the folder `supertux` on the SD
card. The level editor of the PC game is not in this port.

## Build

    git submodule update --init
    make build DEVICE=tanmatsu             # with a log on the SD card
    make build DEVICE=tanmatsu SILENT=1    # the same, without any sound
    make package DATA_SRC=<supertux-0.1.3> # release build and data, in dist/
    make install-bundle                    # dist/ to the SD card, over badgelink

`<supertux-0.1.3>` is the unpacked release supertux-0.1.3.tar.gz. Some sounds
and one tune of it have no licence: `make package` puts later ones of the
SuperTux Team in their place (`data/README.md`). The game
looks for `supertux.zip` next to the app on the SD card, then in `/supertux`.

On a PC, without a window: see `host/CMakeLists.txt`.

## Licence

GPL-2.0-or-later. `LICENSE` lists the parts. The data goes with the app: a
player needs no PC.

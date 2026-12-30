# MiSTerShots

English | [Italiano](README.it.md)

A gallery for the screenshots on your MiSTer. Browse them with the pad, by core and game, and open each one full screen with its original pixels and its console's own video timing, on a CRT, on HDMI, or on both.

![The gallery](docs/games.png)

- Works with the standard MiSTer software: nothing is replaced, nothing runs in the background.
- Your screenshots are only read, never changed.
- Always 15 kHz, on every output.

## Install

You need a MiSTer (DE10-Nano) and a pad or a keyboard. No SDRAM needed.

1. Download the zip from [Releases](../../releases).
2. Open the `Scripts` folder of the zip and copy the two items inside it, `MiSTerShots.sh` and the `MiSTerShots` folder, into the `Scripts` folder of the SD card. You end up with:

   ```text
   /media/fat/Scripts/MiSTerShots.sh
   /media/fat/Scripts/MiSTerShots/
   ```

3. On the MiSTer, open **Scripts** and run **MiSTerShots**.

Your other scripts are not touched. **On a Mac do not drag the whole `Scripts` folder onto the card:** the Finder offers to *replace* the one already there, and that would delete your scripts.

To update, do the same and let the new files replace the old ones. The menu (Start) shows the version you have: compare it with the newest one in [Releases](../../releases).

## Take screenshots it can show

Press **Left Shift + Win + Print Screen** while a game is running. With Shift, MiSTer saves the *raw* picture: the exact pixels of the core.

Without Shift, MiSTer saves the picture scaled to the video output. Those files no longer have the original pixels, so the gallery leaves them out.

## Use it

| Button (SNES names) | Gallery | Full screen |
|---|---|---|
| D-pad | choose, hold to scroll | left / right: previous / next |
| A | open | rotate |
| B | back | back |
| L / R | previous / next core; in a game, page | previous / next |
| Y | search | timing |
| Start | menu | show or hide the information |

The menu has search, recent screenshots, the list of cores, the sort order, and **Close**, which returns to the MiSTer menu. It also says how many screenshots were left out and why. You can also leave by loading another core.

On a keyboard: arrows, Enter, Esc, Page Up and Page Down. Just start typing to search. Tab is the menu, Y in full screen is the timing.

If a button does something unexpected, open the MiSTer menu (F12) and use **Define MiSTerShots buttons**.

| A game | Full screen | Timing |
|---|---|---|
| ![Screenshots of a game](docs/shots.png) | ![A screenshot full screen](docs/view.png) | ![Choosing the timing](docs/timing.png) |

| Search | Menu | Rotated with A |
|---|---|---|
| ![Searching by name](docs/search.png) | ![The menu, with the screenshots left out](docs/menu.png) | ![A picture turned by 90 degrees](docs/rotated.png) |

## CRT and HDMI

MiSTerShots follows your `MiSTer.ini`; there is nothing to set for it.

**CRT.** The analog output gets a 15 kHz signal made for each screenshot: its lines, its width, its refresh rate. If the picture is off centre, open the MiSTer menu (F12) and adjust **CRT H offset** and **CRT V offset**. They move the picture as far as the borders of that signal allow. They do nothing on HDMI, where the scaler places the picture.

**HDMI.** The MiSTer scaler enlarges the picture, with your usual filters. **HDMI aspect** and **HDMI scale** are in the MiSTer menu (F12). Handheld games keep the shape of their own screen, everything else is 4:3.

**Both together.** Each output shows the same screenshot at the same time: the CRT directly, HDMI through the scaler. With `vga_scaler=1` the analog output is scaled as well and does not carry the original timing.

The core never sends more than a 15 kHz monitor can take, whatever the screenshot.

## What it can show

Every raw screenshot opens, whatever its resolution.

| Screenshot | Result |
|---|---|
| Up to 1180x576, odd widths included (Street Fighter is 384x224, the wide mode of Street Fighter III 496x224) | Shown dot for dot, in the shape of the original screen |
| Larger, such as 800x600 or 1024x768 | Shown whole but reduced: a 15 kHz signal carries 576 lines. The file does not change |
| PC and computer pictures made for 31 kHz | Shown at 15 kHz, interlaced when they have more than 250 lines (300 at 50 Hz) |
| European (PAL) games | Shown at 50 Hz when the lines or the name say so, as in `(Europe)`: SNES, Mega Drive, Mega CD, 32X, PlayStation, Saturn and N64. For the others choose **Generic 50 Hz** in the timing list |
| Taken without Shift | Left out: the original pixels are gone |

## Rotate

Vertical arcade games can be saved lying on their side. Press **A** in full screen to turn the picture by 90 degrees; press it again for the other directions. The choice is kept for that game and your files stay as they are.

On HDMI the picture stands upright between two black bars. A normal CRT does not have enough lines for most of these pictures, so they are shown interlaced and may flicker. If your CRT is mounted vertically, leave them as they are.

## Timing

**You normally do not need this: leave it on Auto.** The timing is the shape of the video signal a console sent to the television. It decides how wide the picture is on a CRT, where it sits and how many times per second it is drawn. On HDMI you will not see a difference.

A PNG holds the pixels, not the video signal. The gallery tells you where the timing on the screen comes from:

| Shown as | Meaning |
|---|---|
| measured | The file says what the core was sending. Only some modified versions of MiSTer write it |
| from table | Known values for SNES, NES, Mega Drive, Mega CD, 32X, Master System, PC Engine, Neo Geo, PlayStation, CPS-3 and the best known CPS-1 and CPS-2 games |
| estimated | Worked out from the size and the region of the picture: 60 Hz, or 50 Hz for a PAL one |
| chosen | Your choice |

If a picture looks too wide or too narrow on your CRT, press **Y** in full screen and choose with up and down. The picture changes at once.

| Entry | Choose it when |
|---|---|
| Auto | Always, unless something looks wrong. It says which console it picked |
| Generic 60 Hz | You want a plain American or Japanese signal |
| Generic 50 Hz | The game is European (PAL) and Auto picked 60 Hz |
| SNES / NES, Mega Drive, PC Engine, Neo Geo, CPS-1 / 2, CPS-3, PlayStation | You know the game comes from that machine |

The consoles are listed only when the gallery cannot tell where the screenshot comes from, as with most arcade games. A Game Boy Advance or SNES screenshot has just Auto and the two generic entries: a handheld had its own screen and never sent a signal to a television.

Then **Save it for** asks which screenshots the choice is for. Change it with left and right:

- **All SNES 512x224** (the name and size of yours): every screenshot of that core with that size.
- **This screenshot**: only this file.
- **Don't save**: just to try.

**A** confirms, **B** cancels.

These choices and the rotations are kept in `/media/fat/config/mistershots_timing.tsv`.

## Game names

The core and the game come from the folder and the file name MiSTer gave the screenshot.

| Screenshot | Name shown |
|---|---|
| Cartridge games | The name of the game's file |
| CD games | The name of the game, if taken with MiSTer 20261203 or later; with earlier versions they are grouped by date |
| Arcade | The short name of the game, as a core |
| Files directly in `screenshots/` | Under **No core** |

You can rename a file to give it a title. Keep the date in front: `20261229_213000-My Game.png`.

## If something is wrong

| Problem | What to do |
|---|---|
| "No raw screenshots on the SD card" | Take one with **Left Shift + Win + Print Screen** |
| Some screenshots are missing | The menu (Start) says how many were left out and why. See [What it can show](#what-it-can-show) |
| Colours are fine but the picture is too wide or too narrow on the CRT | Press Y in full screen and choose the console |
| The picture lies on its side | Press A in full screen |
| The CRT picture is off centre | **CRT H offset** and **CRT V offset** in the MiSTer menu (F12) |
| It returns to the MiSTer menu or does not start | Check that `/media/fat/Scripts/MiSTerShots/` has both `mistershots` and `MiSTerShots.rbf`. The reason is in `/tmp/mistershots.log` until you switch off |

## Remove it

Delete:

```text
/media/fat/Scripts/MiSTerShots.sh
/media/fat/Scripts/MiSTerShots/
/media/fat/config/mistershots_timing.tsv
/media/fat/config/MiSTerShots.CFG
```

The last two exist only if you changed a setting.

## What has been tested

HDMI, on real hardware, with the standard MiSTer software. The CRT output has only been checked by simulation: **not yet on a real CRT**, nor with CRT and HDMI connected together. Reports are welcome.

## Build

The core: open `fpga/MiSTerShots.qpf` with Quartus Prime 17.0 and compile the `MiSTerShots` revision.

The program: `gallery/build.sh`, with [Zig](https://ziglang.org).

The zip for a release: `tools/package.sh`.

Tests:

```sh
verilator --binary --timing -Wno-fatal --top-module shots_mailbox_tb tests/shots_mailbox_tb.sv fpga/rtl/shots_mailbox.sv fpga/rtl/ddram.sv
obj_dir/Vshots_mailbox_tb
verilator --binary --timing -Wno-fatal --top-module crt_offset_tb tests/crt_offset_tb.sv fpga/rtl/crt_offset.sv fpga/rtl/JTFRAME/jtframe_resync.v
obj_dir/Vcrt_offset_tb
```

## Credits

The core is derived from [Groovy_MiSTer](https://github.com/psakhis/Groovy_MiSTer) by **psakhis** (commit `109908c`): the video output that changes its timing on the fly, the picture memory, the sound and the LZ4 modules are his work. The first commit of this repository holds his files untouched, so every change made here can be seen.

It also uses:

- The [MiSTer](https://github.com/MiSTer-devel) framework (`fpga/sys`) and `ddram.sv` by Alexey Melnikov (sorgelig) and contributors, who are named in each file.
- `jtframe_resync` from [JTFRAME](https://github.com/jotego/jtframe) by Jose Tejada (jotego).
- The [Spleen](https://github.com/fcambus/spleen) fonts by Frederic Cambus, BSD 2-Clause.
- [stb_image](https://github.com/nothings/stb) by Sean Barrett, public domain.

Thanks to all of them.

## License

GNU General Public License version 3, see [LICENSE](LICENSE). Some of the original files are under version 2 or later ([fpga/LICENSE](fpga/LICENSE)) and keep their own notice.

This project is not affiliated with MiSTer-devel or with Groovy_MiSTer. The pictures in this guide are screenshots of games that belong to their owners; no game is included.

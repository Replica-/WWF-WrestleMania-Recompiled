# WWF WrestleMania Recompiled

**WWF WrestleMania** (Midway, 1995) as a native Windows / Linux (SteamOS) application, with a
**widescreen mode**, the game's TMS34010 program **statically recompiled** from your own ROMs, and
a byte-identical **rebuild from Midway's source code** (`tools/wwf/`).

![WWF WrestleMania Widescreen](docs/wwf/wwf_widescreen_fight.png)

It started as a fork of **[NBA JAM Recompiled](https://github.com/PocketLucho/NBA-JAM---Recompiled)**
by **Pocket_lucho** (made with Claude), whose application, Wolf Unit emulation and static
recompiler it builds on; the NBA JAM games are no longer part of it. If you want to support the
original author: https://buymeacoffee.com/pocket_lucho

| Version | Status |
|---|---|
| WWF WrestleMania Widescreen | rev 1.30 from `wwfmania.zip` with a 102-byte patch applied in memory: 640 x 302 matches |
| WWF WrestleMania, rev 1.30 / 1.20 | runs from the MAME romset `wwfmania.zip`; rev 1.30 also **built from source: all 18 program and image ROMs byte-identical** (`tools/wwf/build_wwf.sh`) |

## Download

Windows x64 and Linux x64 (SteamOS included) packages: **[Releases](https://github.com/Replica-/WWF-WrestleMania-Recompiled/releases/latest)**.
GitHub Actions builds them from this repository on every push to `main`.

**Quick start (Windows):** unpack the release, put `wwfmania.zip` into `roms\` and run
`WWFRecomp.exe`: it starts WWF WrestleMania Widescreen straight away. Without the ROMs it opens a
**setup screen** that opens the `roms\` folder, searches again and runs the recompiler; its
"Game list" entry has both versions, online play, settings and about.

Optionally, double-click `RECOMPILAR_RECOMPILE.bat` (or Setup > Recompile): it downloads Zig once
(~75 MB, nothing is installed), builds `recomp\wwfmaniaw.dll` and `recomp\wwfmania.dll` from
your ROMs in a few minutes, and the game list then tags them **REC**. Without that step the game
still runs, in the interpreter.

## No game data is included

Midway's code, graphics, sound and music are copyrighted, so neither this repository nor the
releases contain any of them. Each user copies their own MAME romset `wwfmania.zip` into
`roms/`. The application scans `roms/` (sub-folders and ZIPs included), recognises every file by
CRC32 and extracts what the game needs when it starts. A build from source
(`tools/wwf/build_wwf.sh --data`) goes to `data/<game>/` and is used when the ROMs are not found.

## Features

* Starts straight into the widescreen game (`--game wwfmania` for the original, e.g. as a Steam
  launch option); a setup screen when the ROMs are missing
* **Game list** (both versions, online game, setup, settings, about, quit, status card) and a
  **pause menu** while playing (Esc, F1 or a pad shortcut) with tabs: game, video, controls,
  machine (DIP switches), system. Drawn at the window's resolution (4:3 to 21:9) with TrueType
  fonts; Spanish / English
* Every key (per player, 2 players) and every pad button can be remapped; pad shortcuts for the
  menu (Back+Start, Guide or L3+R3) and to change the filter while playing
* OpenGL 2.1 / GLES 2 shaders: sharp, smooth, scanlines, CRT, curved CRT; integer
  (pixel perfect) scaling; 4:3, 16:9, 16:10, fill (stretch) or fill and crop the sides
* **Steam Deck**: detected (`SteamDeck=1`, which Steam sets for native and Proton games; or
  `--deck`). On the first run the defaults suit its 1280x800 screen: fullscreen, and the wide
  picture (about 1.79:1) fills the 16:10 screen without stretching or black bars, about 35 game
  columns cropped at each side (status bar, names and clock stay whole). The triggers are bound
  too (L2 block, R2 run) besides the usual layout (X punch, Y power punch, A kick, B power kick,
  L1 block, R1 run; View+Menu opens the menu), and the menus use the Deck's button names. On any
  PC: Video > Picture shape > "Fill, crop the sides" (`aspect=4`)
* Online play for 2 players: lockstep over UDP, with ROM fingerprint and desync detection
* NVRAM, screenshots (F12), extra ROM folder, even frame pacing at the board's ~54.7 Hz
* **Smooth camera** (Video menu, on by default; `smooth_camera` in `wwf_recomp.ini`): the
  picture is presented at every display refresh (vsync) while the game keeps its own ~54.7 Hz
  clock, and between game frames the scenery moves with the game's camera, by fractions of a
  pixel. At 120 Hz a pan no longer steps 2, 2, 3 refreshes at a time: in a headless replay
  (`cattest SMOOTHTEST=120`) the median error of the scenery's step per refresh falls from
  0.77 to 0.01 pixels. The wrestlers still move at the game's rate; the status bar stays put.
  Off: one present per game frame, the best choice with G-Sync / FreeSync. Not used online.
* **Soft shadows** (Video menu, on by default; `soft_shadows`): the arcade draws the
  wrestlers' shadows as a one-colour checkerboard moved a pixel every other frame, which blurs
  into a half-dark patch on an arcade monitor but flickers as a dot pattern on a sharp screen.
  The blitter recognises such images (`midway_video.cpp`, translucent dither) and the picture
  shows their area as half background, half shadow colour. Picture only: the video RAM and the
  game are unchanged (RAM and PC identical on every frame with it on or off).
* **Widescreen everywhere it can be**: attract mode's demo matches are shown at full width
  like real ones (the game draws the whole page for them too; `SHOW_CRD_FLAG` marks them).
* **Fill 4:3 screens** (Video menu, on by default; `side_fill`): menus, record tables, bios and
  logos are drawn 4:3 by the game. They are scaled up to the full height (same shape, sharp
  pixels) and, instead of black bars, the widescreen picture beside them
  is filled with the strip of the screen nearest each border, mirrored and stretched, blurred
  and darkened more the further out it reaches (`wunit.cpp` fill_sides), so the backdrop seems
  to carry on. Picture only, worked out every frame, so it follows wipes and animations.
* **Screen flashes** (Video menu, on by default; `screen_flashes`): the game flashes the whole
  screen white for a frame on big hits (some uppercuts and special moves, fireworks) and red
  when a wrestler is knocked out, again on every hit after that. In widescreen they cover the
  whole 640 x 302 screen, not just the original 400 x 256 in the middle. **Turn it off if
  flashing lights bother you (photosensitivity)**: the flashes are not drawn; the game runs
  exactly the same. (`midway_video.cpp` recognises the flash blit: one colour, 400 x 256.)

## Static recompilation (from your ROMs)

The application can run the game's TMS34010 program **statically recompiled to C++** from the
user's own ROMs:

1. `tools/recomp/wwfrecomp` reads the program (from `roms/` or `data/`), finds the code (the 32
   vectors, branch and call targets, code pointers stored in the ROM and the addresses the
   program logs in `recomp/<game>.miss`) and writes C++: every instruction is a label;
   branches (JRcc, JAcc, DSJ, DSJS) are native conditions and `goto`s; register instructions
   use the interpreter's own macros with the opcode as a constant; the rest call their handler
   directly, already decoded.
2. That C++ is compiled into `recomp/<game>.dll` (Windows) or `.so` (Linux / SteamOS). Modules
   only use a C interface, so any compiler works: the system's, or Zig, downloaded once when
   there is none.
3. The application loads the module (after checking it was built from those ROMs) and the
   game list shows **REC**. Anything not recompiled runs in the interpreter and is logged in
   `recomp/<game>.miss` for the next build.

After every instruction the cycle budget and the PC are checked as in the interpreter loop, so
the result is **identical instruction for instruction**: picture, RAM and PC match the
interpreter on every frame (7,200 frames of boot, attract mode, character select, a full match
and game over), and after one or two `.miss` feedback passes 100% of the executed code runs
from the module.

The release packages include it ready to use: `RECOMPILAR_RECOMPILE.bat` (Windows) or
`build_recomp.sh` / `Recompilar - Recompile.desktop` (Linux / SteamOS). A module only holds the
translated code: graphics, sound and the program's data still come from the ROMs (or from the
`data/` folder built from source). From the source code:
`tools/build_recomp.sh <WWFRecomp folder> [--windows]`. **The modules come from copyrighted
ROMs: do not share or upload them.**

## WWF WrestleMania

WWF WrestleMania (rev 1.30, 8/10/95; the 1.20 program ROMs of `wwfmaniab` also work for the
original version) runs on Midway's Wolf Unit board.

### Widescreen

![WWF WrestleMania Widescreen, fullscreen on a 16:9 monitor](docs/wwf/wwf_widescreen_fight.png)

**WWF WrestleMania Widescreen** (`--game wwfmaniaw`) is what the program starts. In a
fight the game draws a **640 x 302** screen instead of the arcade's 400 x 254: 120 more pixels
of the arena on each side and 48 more lines of crowd at the top. On the arcade monitor's
pixel shape that is 1.79:1, so it fills a 16:9 display (the app skips integer scaling for it).
Menus, attract mode, character select and the other screens keep their original 4:3 framing,
centred. It uses the same `wwfmania.zip` (rev 1.30), and the recompile script builds
`recomp\wwfmaniaw.dll` for it alongside the original's.

| Original (4:3) | Widescreen (early in a fight; the two runs pick different opponents) |
|---|---|
| ![Original 4:3](docs/wwf/wwf_normal.png) | ![Widescreen](docs/wwf/wwf_widescreen.png) |

![Character select in the widescreen version, kept 4:3](docs/wwf/wwf_widescreen_menu.png)

How it works: the real board shows 400 x 254 pixels of a 512-pixel-wide video RAM, so a wider
picture needs both a bigger (emulated) frame buffer and a game that draws into it.

* **Emulator side** (`midway_video` `set_big_vram`, `wunit` `WIDE_*`): the video RAM becomes
  1024 x 1024 pixels (the board's is 512 x 1024), the blitter's Y coordinate gets 10 bits
  instead of 9, and the CPU's view of video RAM and the shift register transfers (used for page
  erases and row copies) map onto it row for row. The machine builds the 640 x 302 picture from
  the page on display, all of it while `GAMSTATE` (RAM `0x010F27E0`) is `INGAME` (shown 24
  frames into the fight, once the "VS" doors have opened), the original 400 x 254 otherwise.
* **Game side** (`tools/wwf/widescreen.py`, applied by `tools/wwf/build_wwf.sh --widescreen`):
  constants only, so the code keeps its layout and the app makes the program from your own
  rev 1.30 ROMs with a **102-byte patch** (`wwf_wide_patch` in `games.cpp`, checked byte for byte
  against the source build); no ROM data is distributed and the graphics are unchanged.
  * page padding, screen window (with the original's 32-pixel margin past each side), pages
    (page 1 at video RAM row 512: the page erase copies row 510, which must stay blank),
    blitter windows and the page erase height;
  * the camera aims and starts 10 lines higher (more of the arena above the ring, with the view
    lower than a full 48 so the ring stays in frame); its front-fence limit moves 48
    up, so it never shows lower than the original's lowest view;
  * the getup ("RECOVER") meters park and slide in 120 pixels further out;
  * the display-object pool (700 instead of 350) and the main blitter queue move to unused RAM
    above the game's variables, for the extra background blocks a bigger screen needs;
  * the diagnostics' own padding (boot / CMOS screen, test patterns) moves with the page
    padding, so they sit in the middle like every other 4:3 screen.
* **Blitter speed**: the board's blitter takes 41 ns a pixel, and the game waits for it. With
  1.9 times the pixels the widescreen fight often took longer than a frame to draw, so the game
  showed 43.7% of its pictures twice (about 27 new pictures a second during a pan). In
  widescreen the blitter takes 21 ns a pixel (41 x 400·254 / 640·302), and pictures repeated
  in the middle of motion fall from 996 to 37 in a 5,000-frame run. The original game keeps 41
  ns and is unchanged frame for frame.
* Known limit: Royal Rumble entrants appear at the old screen edges (their start positions are
  short immediates that cannot grow without changing code size).

Checked headless (`tools/headless/cattest`, 7,200 frames: boot, attract mode, character select,
a full match and game over):

* the 102-byte patch on rev 1.30 equals the widescreen build of Midway's source;
* the recompiled module and the interpreter give the same picture, RAM and PC on every frame,
  and after two `.miss` passes the module runs 100% of the code executed in those 7,200 frames;
* **no undrawn pixels in any fight frame** (`WWF_HOLE_CHECK=1`: the erase source row is filled
  with a marker, so any pixel the game does not draw after an erase shows it; the never-drawn
  columns 640-1023 holding the marker confirm the check works);
* frame by frame, the view switches exactly once on and once off per match, and the frame is
  always 640 x 302;
* the normal `wwfmania` entry is unchanged: same frames, RAM and PC as before this work.

### Controls

| | Player 1 | Player 2 | Pad |
|---|---|---|---|
| Move | W A S D | arrows | D-pad / left stick |
| Punch / Block / Power punch | Ins / Home / PgUp | Z / X / C | X / LB / Y |
| Kick / Power kick | Del / PgDn | B / N | A / B |
| Run (punch + kick together) | End | V | RB |
| Start | Enter | 2 (drops a coin, then starts) | Start |
| Coin | 1 | 2 | Back |

Two players, as on the cabinet. Everything can be remapped in the pause menu (Controls); the
settings live in `wwf_recomp.ini` next to the program.

### What WWF needed

* **Game entries** (`src/app/games.cpp`): ROM CRCs from MAME's `midwunit.cpp` (program 1.30 and
  1.20, 16 image ROMs, 4 DCS sound ROMs); `data/wwfmania/` source builds are supported too.
* **I/O shuffling** (`src/board/wunit.cpp`): writing to the first I/O word reorders the board's
  I/O addresses (ported from MAME's `wwfmania_io_0_w`).
* **5-button panel**: punch / block / power punch on IN0, kick / power kick on IN1, and WWF's
  DIP switch defaults, through the input layer, key/pad mapping and netplay packing.
* **Video mux, palette bit 15** (`src/board/midway_video.cpp`): the boot screen draws a
  "LEVEL 1 SECURITY CHECK" line in palette 128 that the real board's video mux hides; Midway's
  source (`DIAG.ASM`, POWERCMOS) says it "only shows up on pirate hardware". Keeping bit 15 hides it.
  It is display only: RAM and PC are identical with and without it.

Static recompilation: 71,381 instructions found statically; after one `.miss` feedback pass the
module runs 100% of the executed code over 3,000 frames (boot, attract mode, character select and
a match) with picture, RAM and PC identical to the interpreter on every frame.

### Building WWF from source

Midway's source is the public [historicalsource/wwf-wrestlemania](https://github.com/historicalsource/wwf-wrestlemania)
repository. `tools/wwf/build_wwf.sh` rebuilds rev 1.30 from it, either a checkout or its
"Code → Download ZIP". It runs on Linux, SteamOS or WSL and needs bash and python3, plus git, gcc,
make and curl the first time:

```sh
tools/wwf/build_wwf.sh wwf-wrestlemania-main.zip                     # -> build/wwf/roms/
tools/wwf/build_wwf.sh wwf-wrestlemania-main.zip --data dist/WWFRecomp/data
tools/wwf/build_wwf.sh wwf-wrestlemania-main.zip --widescreen         # -> build/wwf-wide/roms/
python3 tools/wwf/verify_roms.py wwfmania.zip build/wwf/roms          # 18 of 18 chips identical
```

All 18 program and image ROMs it writes are byte-identical to `wwfmania.zip`, so they can go
straight into `roms/` (files are matched by CRC32). With `--data`, it writes `data/wwfmania/`
(`data/wwfmaniaw/` with `--widescreen`), which the app uses when the ROMs are not in `roms/`.
The music and speech ROMs (`wwf_music-spch_l1.u2`-`u5`) are not in the source and always come
from your romset. Both routes, ROMs and `data/`, give the same frames, RAM and PC in the app.

How it works:

1. **Art.** Midway's `LOAD2.EXE` (03/14/95, from the public NBA Hangtime source dump) runs under
   emu2 over `IMG/MAIN.LOD`, the eight wrestler `.LOD` files and `IMG/MISC.LOD`, in the order of
   `LD.BAT`'s "build everything". The palettes and background tables it writes are identical to
   the copies in the source.
2. **Animation tables.** The per-wrestler `.SEQ` files came from a WWF-only tool (`wwfld`) that is
   not in the source. `tools/wwf/make_seq.py` recreates them from `*IMG.H` and the `.LOD` frame
   lists. Entry *n* of sequence `LABEL` points at image `LABELnn`, which the code reaches as
   `LABEL+FRn` (`ANIM.EQU`).
3. **Assemble and link** `WRESTLE.CMD` with `gspasm --wwf`, which adds three GSPA behaviours WWF
   relies on:
   * a stray `)` after an expression is ignored (`FACETBL` in `MACROS.H`);
   * `$isname()` looks at its whole argument, so `UPRCUT,T2`, a typo in `BRET.ASM`, is not a name;
   * `MOVI` reads a 32-bit hex constant as signed when choosing the 16-bit form
     (`movi >ffffffdf,a8`).
4. **Graphics.** `irw2gfx_wolf.py --fill ff` lays the art into the two 8 MB banks, with unused
   space `FF` as on erased EPROMs. `tools/wwf/split_roms.py` then makes the chip files.

**Release fixup:** the art was edited after rev 1.30 shipped. In `IMG/DNKBALL.IMG`, image
`BALLD05A` (Doink's ball, a cut feature) has its anchor Y at 68, while the released ROM has 33.
The build restores 33; `RELEASE_FIXUPS=0` keeps the art as published.

## Repository layout

| Path | Contents |
|---|---|
| `src/emu` | minimal MAME-compatible device framework |
| `src/mame` | unmodified MAME CPU cores (TMS34010, ADSP-2105) |
| `src/board` | Midway Wolf Unit: DMA blitter and video (with the big video RAM for widescreen), security PIC, DCS sound, I/O |
| `src/app` | SDL2 application: setup screen, game list and pause menu (`menu.cpp`, `ui_draw.cpp`), game loop, ROM loading, shaders, netplay |
| `src/recomp` | interface between the TMS34010 core and the recompiled modules |
| `tools/gspasm` | assembler/linker compatible with TI GSPA/GSPLNK, written for this project |
| `tools/wwf` | WWF WrestleMania from source: `build_wwf.sh`, `make_seq.py`, `widescreen.py`, `split_roms.py`, `verify_roms.py` |
| `tools/irw2gfx_wolf.py` | lays LOAD2 image files into the Wolf Unit graphics ROMs |
| `tools/emu2-ems.patch` | EMS support for [emu2](https://github.com/dmsc/emu2), needed by LOAD2.EXE |
| `tools/recomp`, `tools/build_recomp.sh` | the static recompiler and the developer build script |
| `tools/package.sh` | release packaging (CI) |
| `tools/headless` | command-line test programs (`cattest`: run the game, compare recompiled vs interpreter, RAM dumps; `pacetest`: frame pacing; `nettest`: netplay) |
| `dist/WWFRecomp` | release folder (docs and recompile scripts; the .exe is built here) |

## Building the application

Windows build (cross-compiled from Linux with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw)
and SDL2 2.30 for mingw):

```sh
make BUILD=build/win CXX=x86_64-w64-mingw32-g++ build/win/libcore.a
make win SDL2W=/path/to/SDL2-2.30.x/x86_64-w64-mingw32     # -> dist/WWFRecomp/WWFRecomp.exe
```

Linux build: `make linux-app SDL2L=/path/to/static-sdl2` → `build/linux/WWFRecomp` (SDL2 and
libstdc++ linked statically). The release workflow (`.github/workflows/release.yml`) builds SDL2
with every audio / video back-end on Ubuntu 22.04 (glibc 2.35+), the Windows build with
MinGW-w64, the recompiler for both, a static emu2, and publishes the packages.

Headless test (no window, no sound): `make build/linux/cattest`, then
`build/linux/cattest <folder with roms/> wwfmaniaw 7200 <out prefix>`; `HASHES=file` writes
per-frame picture / RAM / PC hashes, `RCMOD=recomp/wwfmaniaw.so` runs the recompiled module.

## Licence

The code of this project is released under the BSD 3-Clause licence (see `LICENSE`).
Third-party code: MAME CPU cores (BSD 3-Clause), miniz (MIT / Unlicense), stb_truetype (public
domain / MIT), SDL2 (zlib). Fonts: Bowlby One, Russo One and Oswald under the SIL Open Font
License 1.1 (`src/third_party/fonts`). WWF WrestleMania and Midway are trademarks of their
owners; this is a non-profit fan project not affiliated with them.

## Credits

* Midway Games: the original game and the source code released by
  [historicalsource](https://github.com/historicalsource)
* [Pocket_lucho](https://github.com/PocketLucho): NBA JAM Recompiled, the application, Wolf Unit
  emulation and static recompiler this project grew from
* The MAME team (CPU cores; Wolf Unit details from the `midwunit` driver), dmsc (emu2)
* WWF WrestleMania port, widescreen and source build: Replica- with Claude (Anthropic)

# WWF WrestleMania Recompiled

**WWF WrestleMania** (Midway, 1995) as a native Windows / Linux (SteamOS) application, with a
**widescreen mode**, the game's TMS34010 program **statically recompiled** from your own ROMs, and
a byte-identical **rebuild from Midway's source code** (`tools/wwf/`).

![WWF WrestleMania Widescreen](docs/wwf/wwf_widescreen_fight.png)

This is a fork of **[NBA JAM Recomp](https://github.com/PocketLucho/NBA-JAM---Recompiled)** by
**Pocket_lucho** (created with Claude), which brought the NBA JAM saga to the same app. WWF
WrestleMania runs on the same Wolf Unit board as NBA Hangtime, so everything below about the app
(launcher, shaders, netplay, recompilation) applies to it, and the NBA games still work too.
If you want to support the original author: https://buymeacoffee.com/pocket_lucho

* **WWF WrestleMania:** see [WWF WrestleMania](#wwf-wrestlemania): the game, its 5-button
  controls, widescreen, one-click recompilation from `wwfmania.zip`, and building it from source.
* *Castellano (NBA JAM Recomp): [README.es.md](README.es.md)*

| Game | Board | Status |
|---|---|---|
| NBA JAM (1993), rev 3.01 | T-Unit | runs from the MAME romset (its source code was never published) |
| NBA JAM Tournament Edition, rev 4.0 | T-Unit | **built from source: program and graphics byte-identical to the original ROM** |
| NBA JAM T.E. Special Edition, rev 5.02 (Asure, 2025) | T-Unit | **built from source: program byte-identical** |
| NBA Hangtime, L1.3 / L1.1 | Wolf Unit | runs from the ROMs |
| NBA Maximum Hangtime, 1.3 | Wolf Unit | **built from source: program byte-identical** (1.03 from MAME also runs) |
| WWF WrestleMania, rev 1.30 / 1.20 | Wolf Unit | runs from the MAME romset `wwfmania.zip`; rev 1.30 also **built from source: all 18 program and image ROMs byte-identical** (`tools/wwf/build_wwf.sh`) |

## Download

Windows x64 and Linux x64 (SteamOS included) packages: **[Releases](https://github.com/Replica-/WWF-WrestleMania-Recompiled/releases/latest)**
(with WWF WrestleMania; the original NBA JAM Recomp's are
[here](https://github.com/PocketLucho/NBA-JAM---Recompiled/releases/latest)).
GitHub Actions builds them from this repository on every push to `main`. Unpack, copy your ROMs
into `roms/` (see below) and run `NBAJamRecomp`.

## No game data is included

Midway's code, graphics, sound and music are copyrighted, so neither this repository nor
the releases contain any of them. Each user copies their own files into `roms/`:

* MAME romsets: `nbajam.zip`, `nbajamte.zip`, `nbahangt.zip`, `nbamht.zip`, `wwfmania.zip`
* and/or the ZIPs of the public source repositories ("Code → Download ZIP"):
  [historicalsource/nba-jam-tournament-edition](https://github.com/historicalsource/nba-jam-tournament-edition),
  [Asure/nba-jam-tournament-edition-SE](https://github.com/Asure/nba-jam-tournament-edition-SE),
  [historicalsource/nba-hangtime](https://github.com/historicalsource/nba-hangtime)

The application scans `roms/` (sub-folders and ZIPs included), recognises every file by
CRC32 and extracts what each game needs when it starts. See `dist/NBAJamRecomp/README.txt`
for the per-game list. Games built from source with `tools/build_roms.sh` (below) go to
`data/<game>/` and are used when the ROMs are not found.

## Features

* **Launcher** (games by release date, online game, settings, about, quit, status card) and a
  **pause menu** while playing (Esc, F1 or a pad shortcut) with tabs: game, cheats, video,
  controls, machine (DIP switches), system. Drawn at the window's resolution (4:3 to 21:9) with
  TrueType fonts; Spanish / English
* Every key (per player, 4 players) and every pad button can be remapped; pad shortcuts for the
  menu (Back+Start, Guide or L3+R3) and to change the filter while playing
* Cheats: infinite turbo for each player, for every revision (addresses from the source code's
  link maps, checked in the emulator)
* OpenGL 2.1 / GLES 2 shaders: sharp, smooth, scanlines, CRT, curved CRT; integer
  (pixel perfect) scaling; 4:3, 16:9, 16:10 or fill
* Online play for up to 4 players: lockstep over UDP, with ROM fingerprint and
  desync detection
* Per-game NVRAM, screenshots (F12), extra ROM folder, `--game <id>` launch option (Steam)

## Static recompilation (from your ROMs)

Besides building three of the games from their source code, the application can run each
game's TMS34010 program **statically recompiled to C++** from the user's own ROMs:

1. `tools/recomp/nbarecomp` reads the program (from `roms/` or `data/`), finds the code (the 32
   vectors, branch and call targets, code pointers stored in the ROM and the addresses the
   program logs in `recomp/<game>.miss`) and writes C++: every instruction is a label;
   branches (JRcc, JAcc, DSJ, DSJS) are native conditions and `goto`s; register instructions
   use the interpreter's own macros with the opcode as a constant; the rest call their handler
   directly, already decoded.
2. That C++ is compiled into `recomp/<game>.dll` (Windows) or `.so` (Linux / SteamOS). Modules
   only use a C interface, so any compiler works: the system's, or Zig, downloaded once when
   there is none.
3. The application loads the module (after checking it was built from those ROMs) and the
   launcher shows **REC**. Anything not recompiled runs in the interpreter and is logged in
   `recomp/<game>.miss` for the next build.

After every instruction the cycle budget and the PC are checked as in the interpreter loop, so
the result is **identical instruction for instruction**: picture, RAM and PC match the
interpreter on every frame for all five NBA games (2,400 frames of attract mode and play) and
for WWF WrestleMania (3,000 frames), and
after one feedback pass 100% of the executed code runs from the module (~38,700-40,200
recompiled instructions per T-Unit game).

The release packages include it ready to use: `RECOMPILAR_RECOMPILE.bat` (Windows) or
`build_recomp.sh` / `Recompilar - Recompile.desktop` (Linux / SteamOS). A module only holds the
translated code: graphics, sound and the program's data still come from the ROMs (or from the
`data/` folder built from source), so a recompiled game still needs them. From the source code:
`tools/build_recomp.sh <NBAJamRecomp folder> [--windows]`. **The modules come from copyrighted
ROMs: do not share or upload them.**

## WWF WrestleMania

WWF WrestleMania (rev 1.30, 8/10/95; the 1.20 program ROMs of `wwfmaniab` also work) runs on
the Wolf Unit like NBA Hangtime. The rest of the app (launcher, shaders, netplay, remapping,
NVRAM) works the same way. Launch it directly with `--game wwfmania`.

**Quick start (Windows):** unpack the release, put `wwfmania.zip` into `roms\`, double-click
`RECOMPILAR_RECOMPILE.bat` (or run `RECOMPILAR_RECOMPILE.bat wwfmania` to build only WWF), then run
`NBAJamRecomp.exe`. The recompile step downloads Zig once (~75 MB, nothing is installed),
builds `recomp\wwfmania.dll` from your ROMs in a few minutes, and the launcher then tags the game
**REC**. Without that step the game still runs, in the interpreter.

### Widescreen

![WWF WrestleMania Widescreen, fullscreen on a 16:9 monitor](docs/wwf/wwf_widescreen_fight.png)

**WWF WrestleMania Widescreen** (`--game wwfmaniaw`) is a second entry in the launcher. In a
fight the game draws a **640 x 302** screen instead of the arcade's 400 x 254: 120 more pixels
of the arena on each side and 48 more lines of crowd at the top. On the arcade monitor's
pixel shape that is 1.79:1, so it fills a 16:9 display (the app skips integer scaling for it).
Menus, attract mode, character select and the other screens keep their original 4:3 framing,
centred. It uses the same `wwfmania.zip` (rev 1.30), and the recompile script builds
`recomp\wwfmaniaw.dll` for it alongside the normal one.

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
  rev 1.30 ROMs with a **95-byte patch** (`wwf_wide_patch` in `games.cpp`, checked byte for byte
  against the source build); no ROM data is distributed and the graphics are unchanged.
  * page padding, screen window (with the original's 32-pixel margin past each side), pages
    (page 1 at video RAM row 512: the page erase copies row 510, which must stay blank),
    blitter windows and the page erase height;
  * the camera aims 48 lines higher, with its start position and front-fence limit;
  * the getup ("RECOVER") meters park and slide in 120 pixels further out;
  * the display-object pool (700 instead of 350) and the main blitter queue move to unused RAM
    above the game's variables, for the extra background blocks a bigger screen needs.
* Known limit: Royal Rumble entrants appear at the old screen edges (their start positions are
  short immediates that cannot grow without changing code size).

Checked headless (`tools/headless/cattest`, 7,200 frames: boot, attract mode, character select,
a full match and game over):

* the 95-byte patch on rev 1.30 equals the widescreen build of Midway's source;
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
| Punch / Block / Power punch | Ins / Home / PgUp | Z / X / C | A / B / X |
| Kick / Power kick | Del / PgDn | B / N | Y / RB |
| Start / Coin | 1 / End | 2 / 6 | Start / Back |

Two players, as on the cabinet. Everything can be remapped in the pause menu (Controls), which
names the buttons after WWF's while it runs. Keys already saved in an older
`nbajam_recomp.ini` are kept.

### What WWF needed

* **Game entry** (`src/app/games.cpp`): ROM CRCs from MAME's `midwunit.cpp` (program 1.30 and
  1.20, 16 image ROMs, 4 DCS sound ROMs); `data/wwfmania/` source builds are supported too.
* **I/O shuffling** (`src/board/wunit.cpp`): writing to the first I/O word reorders the board's
  I/O addresses; only WWF's code uses it (ported from MAME's `wwfmania_io_0_w`).
* **5-button panel**: punch / block / power punch on IN0, kick / power kick on IN1, and WWF's
  DIP switch defaults. Buttons 4 and 5 were added to the input layer, key/pad mapping and
  netplay packing.
* **Video mux, palette bit 15** (`src/board/midway_video.cpp`, opt-in): the boot screen draws a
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
tools/wwf/build_wwf.sh wwf-wrestlemania-main.zip --data dist/NBAJamRecomp/data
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
   relies on (they are off for the NBA games):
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
| `src/mame` | unmodified MAME CPU cores (TMS34010, M6809, ADSP-2105), OKI ADPCM, ymfm |
| `src/board` | Midway T-Unit (DMA blitter, protection, Williams ADPCM sound) and Wolf Unit (security PIC, DCS) |
| `src/app` | SDL2 application: launcher and pause menu (`menu.cpp`, `ui_draw.cpp`), game loop, ROM loading, shaders, netplay, cheats |
| `src/recomp` | interface between the TMS34010 core and the recompiled modules |
| `tools/gspasm` | assembler/linker compatible with TI GSPA/GSPLNK, written for this project |
| `tools/build_roms.sh` | rebuilds the NBA games from the source repositories |
| `tools/wwf` | WWF WrestleMania from source: `build_wwf.sh`, `make_seq.py`, `widescreen.py`, `split_roms.py`, `verify_roms.py` |
| `tools/lod_palbpp.py`, `fix_narrow.py`, `fix_pwrd.py` | make the 1995 LOAD2 output match the 1994 tools (see below) |
| `tools/irw2gfx*.py`, `imgfile.py` | LOAD2 image file helpers |
| `tools/emu2-ems.patch` | EMS support for [emu2](https://github.com/dmsc/emu2), needed by LOAD2.EXE |
| `tools/recomp`, `tools/build_recomp.sh` | the static recompiler and the developer build script |
| `tools/build_data.sh`, `tools/package.sh` | data/ builder for the packages, release packaging (CI) |
| `tools/headless` | command-line test programs (`cattest`: run a game, compare recompiled vs interpreter, RAM dumps) |
| `dist/NBAJamRecomp` | release folder (docs; the .exe is built here) |

## Building the application

Windows build (cross-compiled from Linux with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw)
and SDL2 2.30 for mingw):

```sh
make BUILD=build/win CXX=x86_64-w64-mingw32-g++ build/win/libcore.a
make win SDL2W=/path/to/SDL2-2.30.x/x86_64-w64-mingw32     # -> dist/NBAJamRecomp/NBAJamRecomp.exe
```

Linux build: `make linux-app SDL2L=/path/to/static-sdl2` → `build/linux/NBAJamRecomp` (SDL2 and
libstdc++ linked statically). The release workflow (`.github/workflows/release.yml`) builds SDL2
with every audio / video back-end on Ubuntu 22.04 (glibc 2.35+), the Windows build with
MinGW-w64, the recompiler for both, a static emu2, and publishes the packages.

## Building the games from source

Needs bash, python3 and emu2 with `tools/emu2-ems.patch` (Linux, or WSL on Windows):

```sh
git clone https://github.com/historicalsource/nba-jam-tournament-edition repos/nba-jam-tournament-edition
git clone https://github.com/Asure/nba-jam-tournament-edition-SE        repos/nba-jam-tournament-edition-SE
git clone https://github.com/historicalsource/nba-hangtime              repos/nba-hangtime
tools/build_roms.sh repos /path/to/emu2 dist/NBAJamRecomp/data
```

From a release package it is simpler: copy the three repository ZIPs into `roms/` and run
`tools/build_data.sh` (Linux, SteamOS or WSL); it unpacks them and uses the bundled static emu2.

The script assembles and links every game with `gspasm`, runs Midway's `LOAD2.EXE` to
pack the art, compares the results with the original ROMs and writes `data/<game>/`.

### What it took to get identical ROMs

* **gspasm** reproduces GSPA's quirks: TI operator precedence (`| ^` like `+ -`, `& << >>`
  like `*`), surplus macro arguments folded into the last parameter, and GSPLNK's
  `0x0000FFFF` hole filling.
* **T.E. art packing** - the T.E. was packed in 1994 by an older LOAD2 that gave every
  image the bits per pixel of its palette, while the 1995 LOAD2 in the sources packs to the
  minimum. `lod_palbpp.py` adds `PPP> n` lines to the LOD files (otherwise name plates
  are noise).
* **Narrow images** - the 1995 LOAD2 pads images narrower than 3 pixels; `fix_narrow.py`
  removes the padding column and moves all later image addresses back.
* **Second animation point** - the 1995 LOAD2 writes `-1` to the `PWRD1..3` header fields
  (where the ball is held); `fix_pwrd.py` takes them from the `.IMG` files. Without it the
  ball floats and never bounces.

## Licence

The code of this project is released under the BSD 3-Clause licence (see `LICENSE`).
Third-party code: MAME CPU cores and ymfm (BSD 3-Clause), miniz (MIT / Unlicense),
stb_truetype (public domain / MIT), SDL2 (zlib). Fonts: Bowlby One, Russo One and Oswald under
the SIL Open Font License 1.1 (`src/third_party/fonts`). NBA JAM, NBA Hangtime, WWF WrestleMania
and Midway are trademarks of their owners; this is a non-profit fan project not affiliated with them.

## Credits

* Midway Games: the original games and the source code released by
  [historicalsource](https://github.com/historicalsource)
* [Asure](https://github.com/Asure): NBA JAM T.E. Special Edition and its sources
* The MAME team, Aaron Giles (ymfm), dmsc (emu2)
* WWF WrestleMania support in this fork: Replica- with Claude (Anthropic); board details
  (I/O shuffling, inputs, ROM list) from MAME's `midwunit` driver

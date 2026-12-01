WWF WrestleMania Recompiled
===========================
Midway's WWF WrestleMania (1995 arcade) as a native program, in its original
form and with widescreen matches.
Project: https://github.com/Replica-/WWF-WrestleMania-Recompiled
Based on NBA JAM Recompiled by Pocket_lucho, made with Claude (Anthropic).

Windows: run WWFRecomp.exe (64-bit Windows 10/11, no installation).
Linux / SteamOS: run WWFRecomp (see "LINUX AND STEAMOS" below).

(Castellano: ver LEEME.txt)


QUICK START
-----------
  1. Copy your MAME romset wwfmania.zip into the roms\ folder, as it is.
  2. Run WWFRecomp.exe. It starts WWF WrestleMania Widescreen straight away.
  3. Optional: double-click RECOMPILAR_RECOMPILE.bat once (see "STATIC
     RECOMPILATION"); the game then runs as native code.

  Without the ROMs the program opens a SETUP screen: it opens the roms\
  folder, looks for the ROMs again and runs the recompiler. From there "Game
  list" shows both versions of the game (widescreen and original), online
  play, settings and about.


IMPORTANT: YOU PROVIDE THE GAME DATA
------------------------------------
The program does NOT include any Midway graphics, sound, music or code: they
are copyrighted and cannot be distributed. Copy your own wwfmania.zip (rev
1.30; the 1.20 program ROMs of wwfmaniab also work for the original version)
into roms\. The program finds the files by CRC32, whatever their names, inside
.zip files too; there is nothing to unpack.


WIDESCREEN
----------
  WWF WrestleMania Widescreen (--game wwfmaniaw): in a fight the game draws a
  640 x 302 screen instead of 400 x 254 (more of the arena on both sides and
  more crowd above) and fills a 16:9 display; menus and the other screens stay
  4:3. Needs the rev 1.30 program. The app changes 95 bytes of your program in
  memory when it loads (the widescreen build of Midway's source,
  tools/wwf/build_wwf.sh --widescreen) and emulates a bigger video memory than
  the arcade board had; your files are not modified.
  The original game: --game wwfmania, or pick it in the game list.


STATIC RECOMPILATION (optional, recommended)
--------------------------------------------
  Turns the game's TMS34010 program into native C++ code from YOUR ROMs.
  Nothing to install:
    Windows:          double-click RECOMPILAR_RECOMPILE.bat (or Setup >
                      Recompile in the program)
    Linux / SteamOS:  double-click "Recompilar - Recompile" or ./build_recomp.sh
  The first time, if there is no compiler (Windows, SteamOS), it downloads Zig
  into tools\zig (~45-75 MB). It builds recomp\wwfmaniaw.dll and
  recomp\wwfmania.dll (.so on Linux); the game list tags them REC. The result
  is identical to the interpreter, instruction for instruction. Play for a
  while and run it again: the code that was missed (recomp\*.miss) is added.
  The module does NOT replace the ROMs: graphics, sound and data still come
  from them. Do not share the modules: they come from your ROMs.
  Only one version:  RECOMPILAR_RECOMPILE.bat wwfmaniaw


BUILDING FROM SOURCE (optional)
-------------------------------
  Rev 1.30 can be built from Midway's source code, byte-identical to the
  ROMs. Put the ZIP of https://github.com/historicalsource/wwf-wrestlemania
  ("Code -> Download ZIP") next to the program and, in Linux / SteamOS / WSL:
     tools/wwf/build_wwf.sh wwf-wrestlemania-main.zip --data data
  It writes data/wwfmania/ (add --widescreen for data/wwfmaniaw/), which the
  program uses when the ROMs are not in roms\, and the 18 program and image
  ROMs to build/wwf/roms/. The music and speech ROMs (wwf_music-spch_l1.u2-u5)
  are not in the source and always come from your romset.


CONTROLS AND MENU
-----------------
              Move          Punch  Block  Power  Kick  Power  Start (+coin)
                                          punch        kick
  Player 1    W A S D       Ins    Home   PgUp   Del   PgDn   1
  Player 2    arrows        Z      X      C      B     N      2
  Pad         d-pad/stick   A      B      X/RT   Y     RB     Start (coin: Back)
  (1 / 2 drop a coin and then press start, so they work with free play on or off)
  (each connected pad is a player: the first is P1, the second P2)

  While playing, Esc, F1, P or Back + Start open the MENU, with tabs:
    GAME      resume, reset, TEST switch, screenshot, game list, quit
    VIDEO     filter (sharp, smooth, scanlines, CRT, curved CRT), scanline
              strength, picture shape, integer scaling, fullscreen, volume
    CONTROLS  remap every key (per player) and every pad button; pad
              shortcuts for the menu and to change the filter while playing
    MACHINE   DIP switches: free play, country
    SYSTEM    language, extra ROM folder, search the ROMs again, recompile,
              about

  F2  TEST    F3  reset    F4  filter    F5  integer scaling    F7  aspect
  F11 fullscreen (or Alt+Enter)    F12 screenshot (PNG in screenshots\)
  -/+ volume    9  service credit

Everything is kept next to the program (wwf_recomp.ini, saves\,
screenshots\): it can live on a USB stick. High scores and settings
(NVRAM/CMOS) are kept in saves\.


ONLINE PLAY
-----------
  Game list > "Online game" (or N / Y on the pad).
  * The host chooses "Host a game" (player 1) and presses Enter to start.
  * The other player chooses "Join", types the host's IP (Ctrl+V pastes) and
    presses Enter: they are player 2. Both use their player 1 controls.
  * Both need the same ROMs; the app tells you if they differ.
  * Input delay: 3-4 on a LAN, 5-7 over the internet. Over the internet the
    host forwards UDP port 7845, or both use a virtual LAN (Tailscale,
    ZeroTier, Radmin VPN).


LINUX AND STEAMOS (Steam Deck, Legion Go S...)
----------------------------------------------
  Nothing to install: x86-64 Linux with glibc 2.35 or newer (SteamOS, Ubuntu
  22.04+, Fedora 36+...).
  1. In desktop mode unpack the .tar.gz into a folder of yours, e.g.
     /home/deck/Games/WWFRecomp.
  2. Copy wwfmania.zip into roms/.
  3. Double-click WWFRecomp (if it does not start: right click -> Properties
     -> Permissions -> "Is executable").
  4. Game mode: in Steam (desktop mode) "Games -> Add a Non-Steam Game",
     "Browse", pick WWFRecomp. Back + Start opens the menu.
  If something fails, look at wwf_recomp.log next to the program.


FOLDERS
-------
  roms\         wwfmania.zip
  saves\        NVRAM
  screenshots\  screenshots (F12)
  recomp\       (optional) recompiled modules and the addresses that were
                missed (*.miss)
  data\         (optional) the game built from source
  tools\        recompiler, source build tools (tools/wwf), emu2


HOW IT IS MADE
--------------
  * Emulation: MAME CPU cores (TMS34010, ADSP-2105) and the Midway Wolf Unit
    board (DMA blitter, security PIC, DCS sound) on a minimal framework.
  * Static recompilation: tools/recomp/wwfrecomp translates the TMS34010
    program to C++ (a label per instruction, native branches) and the app
    loads the module; whatever it does not cover runs in the interpreter.
  * Source build: a TI GSPA/GSPLNK compatible assembler/linker
    (tools/gspasm) and Midway's LOAD2.EXE run under emu2.

WWF WrestleMania and Midway are trademarks of their owners. Non-profit fan
project, not affiliated with them.

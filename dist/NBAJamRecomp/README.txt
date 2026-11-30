NBA JAM Recomp - Midway's NBA JAM saga recompiled from its source code
=====================================================================
Created by Pocket_lucho with Claude (Anthropic).
Project: https://github.com/PocketLucho/NBA-JAM---Recompiled
If you want to support me, go to https://buymeacoffee.com/pocket_lucho

Windows: run NBAJamRecomp.exe (64-bit Windows 10/11, no installation).
Linux / SteamOS: run NBAJamRecomp (see "LINUX AND STEAMOS" below).
The launcher comes up first: the five games, online game, settings, about and
quit (arrows + Enter, or a gamepad). In the launcher, Esc / B goes to "Quit"
and one more press closes the program. The language (castellano / English) is
chosen in Settings > System. The menus adapt to widescreen displays (16:9,
16:10, 21:9).

(Castellano: ver LEEME.txt)


IMPORTANT: YOU PROVIDE THE GAME DATA
------------------------------------
The program does NOT include any Midway graphics, sound, music or code: they
are copyrighted and cannot be distributed. Copy your own files into the roms\
folder. The program finds them by itself (by CRC32, whatever the file name,
inside .zip files too) and extracts what it needs when a game starts; there is
nothing to unpack.

  Game                           What to put in roms\
  -----------------------------  ---------------------------------------------
  NBA JAM (1993)                 MAME romset nbajam.zip
  NBA JAM Tournament Edition     MAME romset nbajamte.zip, or the ZIP of the
                                 historicalsource/nba-jam-tournament-edition repo
                                 (without nbajamte.zip it uses the SE sound ROMs)
  NBA JAM T.E. Special Edition   the ZIP of the Asure/nba-jam-tournament-edition-SE repo
  NBA Hangtime                   MAME romset nbahangt.zip (ver L1.3 or L1.1)
  NBA Maximum Hangtime           ver 1.3: ZIP of the historicalsource/nba-hangtime
                                 repo + nbahangt.zip (graphics and DCS sound);
                                 or ver 1.03: MAME romset nbamht.zip
  WWF WrestleMania               MAME romset wwfmania.zip (rev 1.30, or the
                                 1.20 program ROMs of wwfmaniab)

Repository ZIPs are downloaded on GitHub with "Code -> Download ZIP":
  https://github.com/historicalsource/nba-jam-tournament-edition
  https://github.com/Asure/nba-jam-tournament-edition-SE
  https://github.com/historicalsource/nba-hangtime

A game with missing files is shown in grey; selecting it tells you what is
missing.

The versions tagged SRC (T.E. 4.0, Special Edition 5.02 and Maximum Hangtime
1.3) were compiled from the published source code and the result is
byte-identical to the original ROMs, so it does not matter where the data
comes from. To build them yourself, see "BUILDING FROM SOURCE".

NBA JAM (1993) is the only game of the saga whose source code was never
published: it cannot be built into data/ and always needs nbajam.zip.

WWF WrestleMania rev 1.30 can also be built from Midway's source code: put
the ZIP of https://github.com/historicalsource/wwf-wrestlemania ("Code ->
Download ZIP") next to the program and, in Linux / SteamOS / WSL, run
   tools/wwf/build_wwf.sh wwf-wrestlemania-main.zip --data data
It writes data/wwfmania/ (add --widescreen for data/wwfmaniaw/) and the 18
program and image ROMs to build/wwf/roms/, byte-identical to wwfmania.zip.
The music and speech ROMs (wwf_music-spch_l1.u2-u5) are not in the source
and always come from your romset in roms\.

WWF WrestleMania Widescreen (second entry in the launcher, --game wwfmaniaw):
in a fight the game draws a 640 x 302 screen instead of 400 x 254 (more of the
arena on both sides and more crowd above) and fills a 16:9 display; menus and
the other screens stay 4:3. Same wwfmania.zip, rev 1.30 needed. The app
changes 95 bytes of your program ROMs in memory when it loads (the
widescreen build of the source, tools/wwf/build_wwf.sh --widescreen) and
emulates a bigger video memory than the arcade board had; your files are not
modified.

WWF controls: punch, block, power punch (buttons 1-3), kick and power kick
(buttons 4-5). Two players.
  P1: move W A S D; Ins punch, Home block, PgUp power punch,
      Del kick, PgDn power kick; 1 start, End coin
  P2: move with the arrows; Z X C punch / block / power punch, B N kick /
      power kick; 2 start, 6 coin
  Pad: A B X punch / block / power punch, Y RB kick / power kick
  (Keys set in an older nbajam_recomp.ini stay as they were: change them in
  the menu, Controls.)


STATIC RECOMPILATION (optional, recommended)
--------------------------------------------
  Turns each game's TMS34010 program into native C++ code from YOUR ROMs.
  Nothing to install:
    Windows:          double-click RECOMPILAR_RECOMPILE.bat
    Linux / SteamOS:  double-click "Recompilar - Recompile" or ./build_recomp.sh
  The first time, if there is no compiler (Windows, SteamOS), it downloads Zig
  into tools\zig (~45-75 MB). It builds recomp\<game>.dll / .so; the launcher
  tags those games REC. The result is identical to the interpreter,
  instruction for instruction. Play for a while and run it again: the code that
  was missed (recomp\*.miss) is added. Do not share those files: they come
  from your ROMs.
  IMPORTANT: the recompiled module does NOT replace the ROMs. It only holds
  the processor's translated code; the game's graphics, sound and data
  (tables, texts, teams) are still read from the ROMs, and the module is
  checked against them when it loads. Without the ROMs the game is greyed out
  even if it is recompiled (T.E., SE and Maximum Hangtime 1.3 can use the
  data/ folder built with tools/build_data.sh instead).
  Steam: the launch option  --game nbajamte  (or nbajam, nbajamse, nbahangt,
  nbamht, wwfmania) opens that game directly.
  Only one game:  RECOMPILAR_RECOMPILE.bat wwfmania  (or ./build_recomp.sh wwfmania).


BUILDING FROM SOURCE (optional)
-------------------------------
  tools/build_data.sh creates the data/ folder by compiling the games from the
  source code: it assembles the program, packs the art with Midway's LOAD2.EXE
  (through emu2, included in tools/emu2) and checks that the result is
  identical to the original ROMs. The app uses data/ when the ROMs are not in
  roms/.

  1. Copy the ZIPs of the THREE repositories (Code -> Download ZIP) to roms/:
     nba-jam-tournament-edition, nba-jam-tournament-edition-SE and nba-hangtime.
  2. Linux / SteamOS: open a terminal (Konsole) in the program folder and run:
        tools/build_data.sh
     Windows: WSL (Ubuntu) is needed. In a WSL terminal go to the program
     folder (e.g. cd /mnt/c/Users/YOUR_USER/Desktop/NBAJamRecomp) and run:
        bash tools/build_data.sh
  Needs python3 (SteamOS and Ubuntu have it), a few minutes and about 4 GB of
  temporary free space.


LINUX AND STEAMOS (Steam Deck, Legion Go S...)
----------------------------------------------
  Nothing to install: the program carries what it needs and uses the system
  sound server (PipeWire/PulseAudio/ALSA). Needs x86-64 Linux with glibc 2.35
  or newer (SteamOS, Ubuntu 22.04+, Fedora 36+...).

  1. In desktop mode unpack the .tar.gz into a folder of yours, e.g.
     /home/deck/Games/NBAJamRecomp (Dolphin: right click -> Extract ->
     Extract here). Do not run it from inside the .tar.gz.
  2. Copy your ROMs into the roms/ folder.
  3. Double-click NBAJamRecomp. If it does not start: right click ->
     Properties -> Permissions -> tick "Is executable".
  4. To play in game mode: in Steam (desktop mode) "Games -> Add a Non-Steam
     Game", press "Browse", pick NBAJamRecomp and confirm.
     On the pad: Back + Start opens the menu (Steam takes the Steam/Guide
     button; the shortcut can be changed in Settings > Controls).
  If something fails, look at nbajam_recomp.log next to the program.


CONTROLS AND MENU
-----------------
              Up Down Left Right     Shoot Pass  Turbo  Start  Coin
  Player 1    arrows                  Z     X     C      1      5
  Player 2    W   S   A   D           F     G     V      2      6
  Player 3    numpad 8/2/4/6          0     .   Enter    3      7
  Player 4    I   K   J   L           H     ;     U      4      8
  Pad         d-pad / stick           A     B   X or RT Start   Back
  (each connected pad is a player: the first is P1, the second P2...)

  While playing, Esc, F1, P or Back + Start open the MENU, with tabs:
    GAME      resume, reset, TEST switch, screenshot, back to the launcher,
              quit
    CHEATS    infinite turbo for each player
    VIDEO     filter (sharp, smooth, scanlines, CRT, curved CRT), scanline
              strength, picture shape (4:3, 16:9, 16:10, fill), integer
              scaling, fullscreen, volume
    CONTROLS  remap every key (per player) and every pad button (shared by
              all pads, triggers included); pad shortcuts for the menu
              (Back+Start, Guide or L3+R3) and to change the filter while
              playing (R3, L3, Back+RB or Back+LB). On the Steam Deck you can
              map L4/R4 to L3/R3 in Steam Input.
    MACHINE   DIP switches: free play, 4-player cabinet, video clips in the
              attract mode, country
    SYSTEM    language, extra ROM folder, search the ROMs again, recompiled
              games, about

  F2  TEST    F3  reset    F4  filter    F5  integer scaling    F7  aspect
  F11 fullscreen (or Alt+Enter)    F12 screenshot (PNG in screenshots\)
  -/+ volume    9  service credit

Everything is kept next to the program (nbajam_recomp.ini, saves\,
screenshots\): it can live on a USB stick. Each game's high scores and
settings (NVRAM/CMOS) are kept in saves\.


VIDEO (shaders)
---------------
  The picture is drawn with OpenGL shaders (menu > Video). With integer scaling (F5) every
  game line covers the same number of screen rows, so scanlines are perfect.
    Sharp        clean pixels at any size
    Smooth       bilinear filtering
    Scanlines    dark gaps between lines (strength in the menu)
    CRT          gaussian beam per line, RGB aperture mask and gamma
    Curved CRT   the same with tube curvature and vignette
  F7 stretches the picture to widescreen (somewhat distorted) or to the whole
  window. Without OpenGL 2.1 a basic mode is used (opengl=0 in the .ini forces
  it).


ONLINE PLAY
-----------
  Highlight the game in the launcher and choose "Online game" (or press N / Y
  on the pad).
  * The host chooses "Host a game": they are player 1 and wait in the lobby.
    Press Enter to start.
  * The others choose "Join", type the host's IP (Ctrl+V pastes) and press
    Enter. They become players 2, 3 and 4 in order of arrival.
  * Everybody plays with their player 1 controls (P1 keys or first pad).
  * Everybody needs the same ROMs; the app tells you if they differ.
  * Input delay: 3-4 on a LAN, 5-7 over the internet. If the game stalls now
    and then ("Waiting for the network..."), raise the delay.
  * Over the internet the host must forward UDP port 7845 on the router, or
    use a virtual LAN (Tailscale, ZeroTier, Radmin VPN).
  * If "DESYNC" appears, leave (Esc) and host the game again.
  * SteamOS: works the same (also against a Windows PC). To type the IP in
    game mode open the keyboard with Steam + X. Steam cannot relay the game
    (friend invites or Remote Play Together) because the program is not a
    store game; over the internet use Tailscale or ZeroTier, which can also be
    installed on SteamOS.


FOLDERS
-------
  roms\         your ROMs / ZIPs (see above)
  saves\        each game's NVRAM
  screenshots\  screenshots (F12)
  recomp\       (optional) recompiled games (RECOMPILAR_RECOMPILE.bat /
                build_recomp.sh) and the addresses that were missed (*.miss)
  data\         (optional) games you built with tools/build_data.sh


HOW IT IS MADE
--------------
  * Emulation: MAME CPU cores (TMS34010, M6809, ADSP-2105), YM2151 through
    ymfm, and the Midway T-Unit and Wolf Unit boards on a minimal framework.
  * Build: a TI GSPA/GSPLNK compatible assembler/linker written for this
    project (tools/gspasm) and Midway's original LOAD2.EXE run under emu2.
    See README.md in the source code.
  * Static recompilation: tools/recomp/nbarecomp translates the TMS34010
    program to C++ (a label per instruction, native branches) and the app
    loads the module; whatever it does not cover runs in the interpreter.
  * Menus: Bowlby One, Russo One and Oswald fonts (SIL Open Font License)
    drawn with stb_truetype.

NBA JAM, NBA Hangtime and Midway are trademarks of their owners. Non-profit
fan project, not affiliated with them.

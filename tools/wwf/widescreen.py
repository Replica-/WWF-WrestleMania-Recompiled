#!/usr/bin/env python3
"""Turn a copy of the WWF WrestleMania source into the widescreen variant (in place).

Usage: widescreen.py <assembly tree>   (the copy build_wwf.sh assembles, not the original)

The board shows 400 x 254 pixels of a 512-pixel-wide video RAM. The widescreen variant makes
the game draw a 640 x 302 screen (about 16:9 on the arcade monitor's pixel shape): 120 more
pixels on each side and 48 more lines at the top. That needs a bigger video RAM than the
board has, which the app emulates (wunit WIDE_*, midway_video set_big_vram: 1024 x 1024
pixels, 10-bit DMA Y). The camera rises 48 lines, so the extra lines show more of the arena
above the ring and the HUD sits at the new top edge.

Every change is a constant, so the program keeps its size and layout and the app can make it
from rev 1.30 with a byte patch (games.cpp wwf_wide_patch):
  DISPLAY.EQU   SCRNXP (page padding) 56 -> 120, screen window SCRNST/SCRNEND
                [0,-32]-[254,432] -> [0,-152]-[302,552], page 1 at row PAGE1YO 256 -> 512
                (the page erase copies row 510, which must stay blank: outside both pages)
  DISPLAY.ASM   DMA windows: page 0 rows 0-301, page 1 rows 512-813, columns 0-639
  MAIN.ASM      the page erase clears 151 x 2 rows instead of 127 x 2
  WRESTLE2.ASM  camera aims CAM_UP (10) lines higher; its "front fence" limit moves 48 up;
                the getup meters park 120 pixels further out and slide in to
                METER_IN pixels inside the new screen edges
  WRESTLE.ASM   start position of the camera, CAM_UP lines higher
  DISPLAY.ASM   object pool (700 instead of 350) and main DMA queue moved to free RAM
  DIAG.ASM      the diagnostics' own padding SCRXFUDGE 56 -> 120, like SCRNXP
The display start registers (DPYSTRT) are left as they are: the app builds the picture from
the video RAM itself and only uses them to tell which page is on screen.
Known limit: Royal Rumble entrants appear at the old screen edges (WRESTLE2.ASM, init
positions: subk 30 / addi 460 cannot grow without changing code size).
"""
import os
import sys

CAM_UP = 10  # lines the camera aims and starts above the original (the screen has 48 more)
METER_IN = 48  # the getup meters stop this far inside the widescreen edges

# (file, original line text, widescreen text, expected count); lines end in CRLF
EDITS = [
    ('DISPLAY.EQU', 'SCRNXP\t\tequ\t56\t\t;Left X padding in bitmap',
                    'SCRNXP\t\tequ\t120\t\t;Left X padding in bitmap (widescreen)', 1),
    # the window keeps the original's 32 pixel margin past each side edge (-32..432 around a
    # 0..400 view): the game's clipping of objects that cross it is not pixel exact, and the
    # blitter's window (0-639, below) cuts exactly at the visible edges
    ('DISPLAY.EQU', 'SCRNST\t\tequ\t[0,-32]\t\t;Top left of screen',
                    'SCRNST\t\tequ\t[0,-152]\t;Top left of screen (widescreen)', 1),
    ('DISPLAY.EQU', 'SCRNEND \tequ\t[254,432]\t;Bottom right of screen',
                    'SCRNEND \tequ\t[302,552]\t;Bottom right of screen (widescreen)', 1),
    # page 1 starts at row 512: the page erase copies row 510 (blank, just past page 1 on the
    # board: rows 256-509), so it must stay outside both pages
    ('DISPLAY.EQU', 'PAGE1YO\t\tequ\t256\t\t;2nd page Y offset',
                    'PAGE1YO\t\tequ\t512\t\t;2nd page Y offset (widescreen)', 1),
    ('DISPLAY.ASM', '\tmovi\t[509,256],b3\t\t;dma window [ bottom : top ]',
                    '\tmovi\t[813,512],b3\t\t;dma window [ bottom : top ] (widescreen)', 2),
    ('DISPLAY.ASM', '\tmovi\t[253,0],b3\t\t;dma window [ bottom : top ]',
                    '\tmovi\t[301,0],b3\t\t;dma window [ bottom : top ] (widescreen)', 1),
    ('DISPLAY.ASM', '\tmovi\t[511,0],a1\t\t;RIGHT:LEFT (full width to fix glitch)',
                    '\tmovi\t[639,0],a1\t\t;RIGHT:LEFT (widescreen: 640 wide)', 2),
    ('DISPLAY.ASM', '\tmovi\t[509,0],a1\r\n',
                    '\tmovi\t[813,0],a1\t\t;BOTTOM:TOP (widescreen: both pages)\r\n', 2),
    # display objects: the bigger screen needs more background blocks and sprites at once
    # than the 350-object pool holds (BAKGND.ASM stops adding blocks when it runs out, which
    # left stale strips at the right edge). The pool and the main DMA queue move to unused
    # RAM above the game's variables (they end at 0x011B9870; the stack is at 0x013F73E0)
    # with room for 700 objects; the old ones stay allocated, unused, so nothing else moves.
    ('DISPLAY.EQU', 'NOBJ\tequ\t350\t;Total # objects',
                    'NOBJ\tequ\t350\t;Total # objects\r\n'
                    '; widescreen: object pool and main DMA queue in free RAM\r\n'
                    'WIDE_NOBJ\tequ\t700\t\t;objects\r\n'
                    'WIDE_OBJSTR\tequ\t01200000h\t;700 x OBSIZ (260h bits) -> 01267D00h\r\n'
                    'WIDE_DMAQ0T\tequ\t012A7B00h\t;top of a (700+138+350) x BQCELL queue at 01270000h', 1),
    ('DISPLAY.ASM', '\tmovi\tOBJSTR,a1,L\t\t;>Init free list',
                    '\tmovi\tWIDE_OBJSTR,a1,L\t;>Init free list (widescreen)', 1),
    ('DISPLAY.ASM', '\tmovi\tNOBJ,b0\t\t\t;# of object blocks',
                    '\tmovi\tWIDE_NOBJ,b0\t\t;# of object blocks (widescreen)', 1),
    ('DISPLAY.ASM', '\tmovi\tdmaq0+QSIZE,a4\t\t;A4=*DMAQ for new data (Top)',
                    '\tmovi\tWIDE_DMAQ0T,a4\t\t;A4=*DMAQ for new data (Top) (widescreen)', 1),
    ('MAIN.ASM', '\tmovi\t[127,1],b7\t\t;Rows:Columns',
                 '\tmovi\t[151,1],b7\t\t;Rows:Columns (widescreen: 302 lines)', 1),
    # on screen the getup meters sit METER_IN pixels inside the new edges, so a 16:10 screen
    # that fills its height (Steam Deck: about 35 columns cropped each side) still shows them
    ('WRESTLE2.ASM', 'ONSCR_X\t\tequ\t173\r\n', 'ONSCR_X\t\tequ\t173+120-%d\t;widescreen\r\n' % METER_IN, 1),
    ('WRESTLE2.ASM', 'OFFSCR_X\tequ\t221\r\n', 'OFFSCR_X\tequ\t221+120\t;widescreen\r\n', 1),
    # the camera aims and starts CAM_UP lines higher than the original: less than the 48 extra
    # lines at the top, so the view sits a little lower (more ring, less crowd). The front fence
    # limit stays 48 up, so the camera never shows lower than the original's lowest view.
    ('WRESTLE2.ASM', '\tsubi\t[0d8h,0],a2\t\t;middle of screen',
                     '\tsubi\t[0d8h+%d,0],a2\t\t;middle of screen (widescreen: higher)' % CAM_UP, 1),
    ('WRESTLE2.ASM', '\tcmpi\t[97h,0],a1\r\n', '\tcmpi\t[97h-48,0],a1\t\t;widescreen\r\n', 1),
    ('WRESTLE.ASM', '\tmovi\t[0ffe5h,0],a0', '\tmovi\t[0ffe5h-%d,0],a0\t;widescreen' % CAM_UP, 1),
    ('WRESTLE.ASM', '\tmovi\t[0ffe9h,0],a0', '\tmovi\t[0ffe9h-%d,0],a0\t;widescreen' % CAM_UP, 1),
    # the diagnostics (boot / CMOS screen, test patterns) draw with the CPU at their own fixed
    # padding: move it with SCRNXP so they sit in the middle like the rest. The CPU's rows stay
    # 512 pixels apart, so screen x 392-399 lands at the start of the next row (off screen).
    ('DIAG.ASM', 'SCRXFUDGE\tequ\t56', 'SCRXFUDGE\tequ\t120\t;widescreen (SCRNXP)', 1),
]

tree = sys.argv[1]
texts = {}
for name, old, new, want in EDITS:
    if name not in texts:
        with open(os.path.join(tree, name), encoding='latin-1', newline='') as f:
            texts[name] = f.read()
    n = texts[name].count(old)
    if n != want:
        sys.exit('widescreen.py: %s: expected %d x %r, found %d' % (name, want, old, n))
    texts[name] = texts[name].replace(old, new)
for name, text in texts.items():
    with open(os.path.join(tree, name), 'w', encoding='latin-1', newline='') as f:
        f.write(text)
print('   widescreen: 640 x 302 screen (%d edits in %s)' % (len(EDITS), ', '.join(sorted(texts))))

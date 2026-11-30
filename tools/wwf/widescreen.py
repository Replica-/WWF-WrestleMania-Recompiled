#!/usr/bin/env python3
"""Turn a copy of the WWF WrestleMania source into the widescreen variant (in place).

Usage: widescreen.py <assembly tree>   (the copy build_wwf.sh assembles, not the original)

The game draws into 512 pixel wide video pages but shows the middle 400 columns
(DISPLAY.EQU SCRNXP = 56 pixels of padding each side). The widescreen variant draws the
whole page:
  DISPLAY.EQU   screen clip window SCRNST/SCRNEND [0,-56]-[254,456] (was [0,-32]-[254,432]);
                the display list clips every object to it, and the background code uses it
                to pick tiles. The blitter's own clip is already the full 512 width.
  WRESTLE2.ASM  the getup ("RECOVER") meters park off screen and slide in 56 pixels further
                out (OFFSCR_X 221 -> 277, ONSCR_X 173 -> 229); otherwise they show, parked,
                at the edges of the wider view.
Against rev 1.30 that changes 18 program bytes (games.cpp wwf_wide_patch); graphics are
unchanged.
"""
import os
import sys

EDITS = {
    'DISPLAY.EQU': [
        ('SCRNST\t\tequ\t[0,-32]\t\t;Top left of screen', 'SCRNST\t\tequ\t[0,-56]\t\t;Top left of screen (widescreen)'),
        ('SCRNEND \tequ\t[254,432]\t;Bottom right of screen', 'SCRNEND \tequ\t[254,456]\t;Bottom right of screen (widescreen)'),
    ],
    'WRESTLE2.ASM': [
        ('ONSCR_X\t\tequ\t173\r\n', 'ONSCR_X\t\tequ\t173+56\t;widescreen: 56 pixels further out\r\n'),
        ('OFFSCR_X\tequ\t221\r\n', 'OFFSCR_X\tequ\t221+56\t;widescreen: 56 pixels further out\r\n'),
    ],
}

tree = sys.argv[1]
for name, edits in EDITS.items():
    path = os.path.join(tree, name)
    with open(path, encoding='latin-1', newline='') as f:
        text = f.read()
    for old, new in edits:
        n = text.count(old)
        if n != 1:
            sys.exit('widescreen.py: %s: expected one %r, found %d' % (name, old, n))
        text = text.replace(old, new)
    with open(path, 'w', encoding='latin-1', newline='') as f:
        f.write(text)
print('   widescreen: DISPLAY.EQU screen window, WRESTLE2.ASM getup meters')

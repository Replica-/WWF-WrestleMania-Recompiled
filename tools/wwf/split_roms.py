#!/usr/bin/env python3
"""Split the rebuilt program and graphics images into per-chip files (MAME 'wwfmania' names).

Usage: split_roms.py <wwf.lo> <wwf.hi> <wwf_gfx.bin> <out_dir>

Program: u54 = low bytes, u63 = high bytes.
Graphics: two 8 MB banks, each two 4 MB halves, each byte-interleaved over four 1 MB
chips. u133..u130 = bank 0 low half (lanes 0..3), u129..u126 = bank 0 high half,
u125..u122 = bank 1 low half, u121..u118 = bank 1 high half.
(The DCS sound ROMs u2-u5 are not in the source and are not produced.)
"""
import os
import sys

lo_p, hi_p, gfx_p, out = sys.argv[1:5]
os.makedirs(out, exist_ok=True)


def put(name, data):
    with open(os.path.join(out, name), 'wb') as f:
        f.write(data)


put('wwf_game_rom_l1.30.u54', open(lo_p, 'rb').read())
put('wwf_game_rom_l1.30.u63', open(hi_p, 'rb').read())
gfx = open(gfx_p, 'rb').read()
for idx, rom in enumerate(range(133, 117, -1)):
    bank = idx // 8
    half = (idx % 8) // 4
    lane = idx % 4
    base = bank * 0x800000 + half * 0x400000
    put('wwf_image_rom_l1.u%d' % rom, gfx[base + lane: base + 0x400000: 4])
print('wrote 18 ROM files to', out)

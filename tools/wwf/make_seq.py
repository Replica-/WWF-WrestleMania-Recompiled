#!/usr/bin/env python3
"""Recreate the per-wrestler .SEQ files that Midway's (lost) WWFLD tool generated.

The game code addresses frame n of sequence LABEL as LABEL+FRn, with FRn = n*20h
(ANIM.EQU), i.e. LABEL is a table of 32-bit image-header pointers where entry n
points at image LABELnn. Entry 0 is never addressed by the code; it is written as 0.
Missing frame numbers inside a sequence are filled with 0.

Usage: make_seq.py <ximg.h> <lod> <out.seq>
  ximg.h : the committed BAMIMG.H etc. (.global list of sequence labels)
  lod    : the wrestler's .LOD (lists every image name)
"""
import re
import sys

hfile, lod, out = sys.argv[1:4]

labels = []
for line in open(hfile, encoding='latin-1'):
    m = re.match(r'\s*\.global\s+(\w+)', line, re.I)
    if m:
        labels.append(m.group(1).upper())

images = set()
for line in open(lod, encoding='latin-1'):
    if line.startswith('--->'):
        for name in line[4:].split(','):
            name = name.strip().upper()
            if name:
                images.add(name)

lines = []
missing = []
for lab in labels:
    frames = {}
    for img in images:
        if img.startswith(lab) and len(img) == len(lab) + 2 and img[len(lab):].isdigit():
            frames[int(img[len(lab):])] = img
    if not frames:
        missing.append(lab)
        continue
    top = max(frames)
    lines.append('%s:' % lab)
    lines.append('\t.long\t0')
    for n in range(1, top + 1):
        lines.append('\t.long\t%s' % frames.get(n, '0'))
    lines.append('')

with open(out, 'w', newline='\r\n') as f:
    f.write('\n'.join(lines) + '\n')

print('%s: %d sequences written, %d labels with no frames%s' % (
    out, len(labels) - len(missing), len(missing),
    (': ' + ','.join(missing)) if missing else ''))

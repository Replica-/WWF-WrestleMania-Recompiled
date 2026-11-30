#!/usr/bin/env python3
"""Compare rebuilt chip files with a MAME 'wwfmania' ROM set (zip or folder).

Usage: verify_roms.py <wwfmania.zip | folder> <rebuilt roms dir>
"""
import os
import sys
import zipfile
import zlib

ref, ours = sys.argv[1:3]
if os.path.isdir(ref):
    get = lambda n: open(os.path.join(ref, n), 'rb').read() if os.path.exists(os.path.join(ref, n)) else None
else:
    z = zipfile.ZipFile(ref)
    names = set(z.namelist())
    get = lambda n: z.read(n) if n in names else None

same = total = 0
for n in sorted(os.listdir(ours)):
    a = open(os.path.join(ours, n), 'rb').read()
    b = get(n)
    if b is None:
        print('  %-26s not in reference set' % n)
        continue
    total += 1
    diff = sum(1 for i in range(min(len(a), len(b))) if a[i] != b[i]) + abs(len(a) - len(b))
    if diff == 0:
        same += 1
        print('  %-26s IDENTICAL  crc32 %08x' % (n, zlib.crc32(a)))
    else:
        first = next(i for i in range(min(len(a), len(b))) if a[i] != b[i])
        print('  %-26s %d bytes differ (first at 0x%X)' % (n, diff, first))
print('%d of %d chips identical' % (same, total))

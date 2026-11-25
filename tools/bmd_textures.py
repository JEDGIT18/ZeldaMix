#!/usr/bin/env python3
"""Dev tool: decodes the TEX1 textures of a converted BMD (RGBA8, I8, CMPR) back to PNGs, to check
what the game actually samples."""

import os, struct, sys
from PIL import Image

d = open(sys.argv[1], 'rb').read()
out = sys.argv[2]
os.makedirs(out, exist_ok=True)
o = 0x20
while o < len(d):
    tag = d[o : o + 4]
    size = struct.unpack_from('>I', d, o + 4)[0]
    if tag == b'TEX1':
        break
    o += size
n = struct.unpack_from('>H', d, o + 8)[0]
hdr = o + struct.unpack_from('>I', d, o + 12)[0]
nt = o + struct.unpack_from('>I', d, o + 16)[0]
names = []
for i in range(n):
    off = struct.unpack_from('>H', d, nt + 4 + i * 4 + 2)[0]
    names.append(d[nt + off : d.index(b'\0', nt + off)].decode())
for i in range(n):
    h = hdr + i * 0x20
    fmt, _, w, ht = struct.unpack_from('>BBHH', d, h)
    data = h + struct.unpack_from('>I', d, h + 0x1C)[0]
    im = Image.new('RGBA', (w, ht))
    px = im.load()
    if fmt == 6:
        p = data
        for ty in range(0, ht, 4):
            for tx in range(0, w, 4):
                for k in range(16):
                    x, y = tx + (k & 3), ty + (k >> 2)
                    a, r = d[p + 2 * k], d[p + 2 * k + 1]
                    g, b = d[p + 32 + 2 * k], d[p + 32 + 2 * k + 1]
                    if x < w and y < ht:
                        px[x, y] = (r, g, b, a)
                p += 64
    elif fmt == 1:
        p = data
        for ty in range(0, ht, 4):
            for tx in range(0, w, 8):
                for k in range(32):
                    x, y = tx + (k & 7), ty + (k >> 3)
                    if x < w and y < ht:
                        px[x, y] = (d[p + k],) * 3 + (255,)
                p += 32
    else:
        print('skip', names[i], 'fmt', fmt)
        continue
    im.save(os.path.join(out, '%02d_%s.png' % (i, names[i])))
    print('wrote', names[i], w, ht, 'fmt', fmt)

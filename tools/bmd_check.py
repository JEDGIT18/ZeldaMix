#!/usr/bin/env python3
"""Dev tool: reads a BMD (J3D2bmd3) back the way JSystem's loader does and prints its structure:
sections, INF1 hierarchy, joints, shapes (init data, packets) and material counts. Used to check
the converter's output before handing it to the game."""

import struct
import sys

d = open(sys.argv[1], 'rb').read()
u8 = lambda o: d[o]
u16 = lambda o: struct.unpack_from('>H', d, o)[0]
u32 = lambda o: struct.unpack_from('>I', d, o)[0]
f32 = lambda o: struct.unpack_from('>f', d, o)[0]

print(d[:8], 'size', u32(8), 'file', len(d), 'sections', u32(12))
o = 0x20
secs = {}
while o < len(d):
    tag = d[o : o + 4].decode()
    size = u32(o + 4)
    print('%s at 0x%X size 0x%X' % (tag, o, size))
    secs[tag] = o
    if size == 0:
        break
    o += size

inf = secs['INF1']
print(
    'INF1 flags %X packets %d verts %d hier@%X'
    % (u16(inf + 8), u32(inf + 12), u32(inf + 16), u32(inf + 20))
)
h = inf + u32(inf + 20)
depth = 0
names = {0: 'END', 1: 'OPEN', 2: 'CLOSE', 0x10: 'J', 0x11: 'M', 0x12: 'S'}
out = []
while True:
    t, v = u16(h), u16(h + 2)
    h += 4
    out.append(
        '%s%d' % (names.get(t, '?%X' % t), v)
        if t >= 0x10
        else names.get(t, '?')
    )
    if t == 0:
        break
print('hierarchy:', ' '.join(out[:80]), '...' if len(out) > 80 else '')

shp = secs['SHP1']
n = u16(shp + 8)
offs = [u32(shp + 12 + 4 * i) for i in range(8)]
print('SHP1 shapes %d offsets %s' % (n, [hex(x) for x in offs]))
for i in range(n):
    b = shp + offs[0] + i * 0x28
    print(
        '  shape %2d type %d packets %d vtxdesc 0x%X mtxinit %d drawinit %d r %.1f'
        % (
            i,
            u8(b),
            u16(b + 2),
            u16(b + 4),
            u16(b + 6),
            u16(b + 8),
            f32(b + 12),
        )
    )
print('  remap', [u16(shp + offs[1] + 2 * i) for i in range(n)])

mat = secs['MAT3']
nm = u16(mat + 8)
moffs = [u32(mat + 12 + 4 * i) for i in range(30)]
print('MAT3 materials %d' % nm, 'offsets', [hex(x) for x in moffs])
for i in range(nm):
    b = mat + moffs[0] + i * 0x14C
    print(
        '  mat %2d mode %d cull %d chan %d texgen %d stages %d texNo %s'
        % (
            i,
            u8(b),
            u8(b + 1),
            u8(b + 2),
            u8(b + 3),
            u8(b + 4),
            [u16(b + 0x84 + 2 * k) for k in range(3)],
        )
    )
jnt = secs['JNT1']
print('JNT1 joints', u16(jnt + 8))
drw = secs['DRW1']
print('DRW1 count', u16(drw + 8))
evp = secs['EVP1']
print('EVP1 envelopes', u16(evp + 8))
tex = secs['TEX1']
print('TEX1 textures', u16(tex + 8))

#!/usr/bin/env python3
"""Dev tool: renders an OBJ (from zm_convert model) as flat-shaded front and side views to a PNG."""

import sys
from PIL import Image, ImageDraw


def load(path):
    vs, fs = [], []
    for line in open(path):
        p = line.split()
        if not p:
            continue
        if p[0] == 'v':
            vs.append(tuple(map(float, p[1:4])))
        elif p[0] == 'f':
            fs.append(tuple(int(x.split('/')[0]) - 1 for x in p[1:4]))
    return vs, fs


def render(vs, fs, axis, size=400):
    img = Image.new('RGB', (size, size), (30, 30, 40))
    d = ImageDraw.Draw(img)
    xs = [v[axis] for v in vs]
    ys = [v[1] for v in vs]
    lo = min(min(xs), min(ys))
    hi = max(max(xs), max(ys))
    s = (size - 20) / (hi - lo + 1e-6)

    def P(v):
        return (10 + (v[axis] - lo) * s, size - 10 - (v[1] - lo) * s)

    depth = 2 if axis == 0 else 0
    for f in sorted(fs, key=lambda f: sum(vs[i][depth] for i in f)):
        a, b, c = (vs[i] for i in f)
        ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
        wx, wy, wz = c[0] - a[0], c[1] - a[1], c[2] - a[2]
        n = (uy * wz - uz * wy, uz * wx - ux * wz, ux * wy - uy * wx)
        l = (n[0] ** 2 + n[1] ** 2 + n[2] ** 2) ** 0.5 or 1
        shade = int(80 + 170 * abs(n[depth] / l))
        d.polygon([P(a), P(b), P(c)], fill=(shade, shade, shade))
    return img


vs, fs = load(sys.argv[1])
out = Image.new('RGB', (800, 400))
out.paste(render(vs, fs, 0), (0, 0))
out.paste(render(vs, fs, 2), (400, 0))
out.save(sys.argv[2])
print('wrote', sys.argv[2], len(vs), 'verts', len(fs), 'tris')

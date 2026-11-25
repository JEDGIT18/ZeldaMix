#!/usr/bin/env python3
"""Renders an OBJ model as flat-shaded front and side views to a PNG.

Dev tool: renders an OBJ (from zm_convert model) as flat-shaded front and side
views, side by side, to an 800x400 PNG.

  obj_preview.py <file.obj> <out.png>
"""

from __future__ import annotations

from collections.abc import Sequence
import sys

from PIL import Image
from PIL import ImageDraw


def load(path: str) -> tuple[list[tuple[float, ...]], list[tuple[int, ...]]]:
    """Reads the vertices and triangles of an OBJ file.

    Args:
        path: The OBJ file.

    Returns:
        A tuple (vertices, faces): vertices holds the x, y, z of each `v`
        line; faces holds the zero-based vertex indexes of the first three
        corners of each `f` line.
    """
    vertices: list[tuple[float, ...]] = []
    faces: list[tuple[int, ...]] = []
    # No encoding on purpose: the locale-default read is kept, so a non-ASCII
    # byte in an OBJ (zm_convert copies the BFRES shape names into its `o`
    # lines as they are) reads as it always did.
    with open(path) as f:  # pylint: disable=unspecified-encoding
        for line in f:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == 'v':
                vertices.append(tuple(map(float, fields[1:4])))
            elif fields[0] == 'f':
                faces.append(
                    tuple(int(x.split('/')[0]) - 1 for x in fields[1:4])
                )
    return vertices, faces


def render(
    vertices: Sequence[tuple[float, ...]],
    faces: Sequence[tuple[int, ...]],
    axis: int,
    size: int = 400,
) -> Image.Image:
    """Draws the model seen along one axis, flat-shaded, far faces first.

    Args:
        vertices: The model's vertices (x, y, z).
        faces: The model's triangles, as indexes into vertices.
        axis: The coordinate drawn left to right: 0 (x) for the front view,
            2 (z) for the side view. y is always up.
        size: Width and height of the square image in pixels.

    Returns:
        The rendered RGB image.
    """
    image = Image.new('RGB', (size, size), (30, 30, 40))
    draw = ImageDraw.Draw(image)
    xs = [v[axis] for v in vertices]
    ys = [v[1] for v in vertices]
    lo_x, lo_y = min(xs), min(ys)
    lo = min(lo_x, lo_y)
    hi_x, hi_y = max(xs), max(ys)
    hi = max(hi_x, hi_y)
    scale = (size - 20) / (hi - lo + 1e-6)

    def to_screen(v: tuple[float, ...]) -> tuple[float, float]:
        return (10 + (v[axis] - lo) * scale, size - 10 - (v[1] - lo) * scale)

    depth = 2 if axis == 0 else 0
    for face in sorted(
        faces, key=lambda tri: sum(vertices[i][depth] for i in tri)
    ):
        a, b, c = (vertices[i] for i in face)
        ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
        wx, wy, wz = c[0] - a[0], c[1] - a[1], c[2] - a[2]
        normal = (uy * wz - uz * wy, uz * wx - ux * wz, ux * wy - uy * wx)
        length = (normal[0] ** 2 + normal[1] ** 2 + normal[2] ** 2) ** 0.5 or 1
        shade = int(80 + 170 * abs(normal[depth] / length))
        draw.polygon(
            [to_screen(a), to_screen(b), to_screen(c)],
            fill=(shade, shade, shade),
        )
    return image


def main() -> None:
    """Renders the OBJ sys.argv[1] to the PNG sys.argv[2]."""
    vertices, faces = load(sys.argv[1])
    out = Image.new('RGB', (800, 400))
    out.paste(render(vertices, faces, 0), (0, 0))
    out.paste(render(vertices, faces, 2), (400, 0))
    out.save(sys.argv[2])
    print('wrote', sys.argv[2], len(vertices), 'verts', len(faces), 'tris')


if __name__ == '__main__':
    main()

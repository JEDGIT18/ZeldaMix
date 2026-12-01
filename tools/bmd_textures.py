#!/usr/bin/env python3
"""Decodes the TEX1 textures of a converted BMD back to PNG files.

Dev tool: decodes the TEX1 textures of a converted BMD (RGBA8, I8, CMPR) back
to PNGs, to check what the game actually samples. Only RGBA8 and I8 are
decoded; other formats are listed as skipped.

  bmd_textures.py <file.bmd> <out-dir>
"""

from __future__ import annotations

import os
import struct
import sys
from typing import Any

from PIL import Image


def _find_tex1(data: bytes) -> int:
    """Returns the offset of the TEX1 section.

    Args:
        data: The whole BMD file.

    Returns:
        The offset of the first TEX1 section after the 0x20-byte header; an
        offset at or past the end of data when there is none.
    """
    offset = 0x20
    while offset < len(data):
        tag = data[offset : offset + 4]
        size = struct.unpack_from('>I', data, offset + 4)[0]
        if tag == b'TEX1':
            break
        offset += size
    return offset


def _decode_rgba8(
    data: bytes, start: int, width: int, height: int, pixels: Any
) -> None:
    """Decodes an RGBA8 texture (4x4 tiles, AR then GB halves) into pixels.

    Args:
        data: The whole BMD file.
        start: Offset of the texture's image data.
        width: Texture width in pixels.
        height: Texture height in pixels.
        pixels: The pixel access object of an RGBA image (Image.load()).
    """
    pos = start
    for tile_y in range(0, height, 4):
        for tile_x in range(0, width, 4):
            for k in range(16):
                x, y = tile_x + (k & 3), tile_y + (k >> 2)
                a, r = data[pos + 2 * k], data[pos + 2 * k + 1]
                g, b = data[pos + 32 + 2 * k], data[pos + 32 + 2 * k + 1]
                if x < width and y < height:
                    pixels[x, y] = (r, g, b, a)
            pos += 64


def _decode_i8(
    data: bytes, start: int, width: int, height: int, pixels: Any
) -> None:
    """Decodes an I8 texture (8x4 tiles) into opaque grey pixels.

    Args:
        data: The whole BMD file.
        start: Offset of the texture's image data.
        width: Texture width in pixels.
        height: Texture height in pixels.
        pixels: The pixel access object of an RGBA image (Image.load()).
    """
    pos = start
    for tile_y in range(0, height, 4):
        for tile_x in range(0, width, 8):
            for k in range(32):
                x, y = tile_x + (k & 7), tile_y + (k >> 3)
                if x < width and y < height:
                    pixels[x, y] = (data[pos + k],) * 3 + (255,)
            pos += 32


def main() -> None:
    """Writes the textures of BMD sys.argv[1] as PNGs into sys.argv[2]."""
    with open(sys.argv[1], 'rb') as f:
        data = f.read()
    out = sys.argv[2]
    os.makedirs(out, exist_ok=True)
    tex1 = _find_tex1(data)
    count = struct.unpack_from('>H', data, tex1 + 8)[0]
    headers = tex1 + struct.unpack_from('>I', data, tex1 + 12)[0]
    name_table = tex1 + struct.unpack_from('>I', data, tex1 + 16)[0]
    names = []
    for i in range(count):
        name_at = (
            name_table
            + struct.unpack_from('>H', data, name_table + 4 + i * 4 + 2)[0]
        )
        names.append(data[name_at : data.index(b'\0', name_at)].decode())
    for i in range(count):
        header = headers + i * 0x20
        fmt, _, width, height = struct.unpack_from('>BBHH', data, header)
        start = header + struct.unpack_from('>I', data, header + 0x1C)[0]
        image = Image.new('RGBA', (width, height))
        pixels = image.load()
        if fmt == 6:
            _decode_rgba8(data, start, width, height, pixels)
        elif fmt == 1:
            _decode_i8(data, start, width, height, pixels)
        else:
            print('skip', names[i], 'fmt', fmt)
            continue
        image.save(os.path.join(out, '%02d_%s.png' % (i, names[i])))
        print('wrote', names[i], width, height, 'fmt', fmt)


if __name__ == '__main__':
    main()

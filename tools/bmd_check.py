#!/usr/bin/env python3
"""Prints the structure of a BMD (J3D2bmd3) file, read the way JSystem does.

Dev tool: reads a BMD back the way JSystem's loader does and prints its
structure: sections, INF1 hierarchy, joints, shapes (init data, packets) and
material counts. Used to check the converter's output before handing it to
the game.

  bmd_check.py <file.bmd>
"""

from __future__ import annotations

import struct
import sys


def _u8(data: bytes, offset: int) -> int:
    """Returns the byte at offset."""
    return data[offset]


def _u16(data: bytes, offset: int) -> int:
    """Returns the big-endian unsigned 16-bit value at offset."""
    return struct.unpack_from('>H', data, offset)[0]


def _u32(data: bytes, offset: int) -> int:
    """Returns the big-endian unsigned 32-bit value at offset."""
    return struct.unpack_from('>I', data, offset)[0]


def _f32(data: bytes, offset: int) -> float:
    """Returns the big-endian 32-bit float at offset."""
    return struct.unpack_from('>f', data, offset)[0]


def _print_sections(data: bytes) -> dict[str, int]:
    """Prints the file header and every section's tag, offset and size.

    Args:
        data: The whole BMD file.

    Returns:
        The offset of each section, by tag. The walk stops at the end of the
        file or after a section of size 0.
    """
    print(
        data[:8],
        'size',
        _u32(data, 8),
        'file',
        len(data),
        'sections',
        _u32(data, 12),
    )
    offset = 0x20
    sections = {}
    while offset < len(data):
        tag = data[offset : offset + 4].decode()
        size = _u32(data, offset + 4)
        print('%s at 0x%X size 0x%X' % (tag, offset, size))
        sections[tag] = offset
        if size == 0:
            break
        offset += size
    return sections


def _print_inf1(data: bytes, sections: dict[str, int]) -> None:
    """Prints the INF1 header and the first 80 tokens of its hierarchy."""
    inf = sections['INF1']
    print(
        'INF1 flags %X packets %d verts %d hier@%X'
        % (
            _u16(data, inf + 8),
            _u32(data, inf + 12),
            _u32(data, inf + 16),
            _u32(data, inf + 20),
        )
    )
    pos = inf + _u32(data, inf + 20)
    names = {0: 'END', 1: 'OPEN', 2: 'CLOSE', 0x10: 'J', 0x11: 'M', 0x12: 'S'}
    out = []
    while True:
        kind, index = _u16(data, pos), _u16(data, pos + 2)
        pos += 4
        out.append(
            '%s%d' % (names.get(kind, '?%X' % kind), index)
            if kind >= 0x10
            else names.get(kind, '?')
        )
        if kind == 0:
            break
    print('hierarchy:', ' '.join(out[:80]), '...' if len(out) > 80 else '')


def _print_shp1(data: bytes, sections: dict[str, int]) -> None:
    """Prints the SHP1 header, each shape's init data and the remap table."""
    shp = sections['SHP1']
    count = _u16(data, shp + 8)
    offsets = [_u32(data, shp + 12 + 4 * i) for i in range(8)]
    print('SHP1 shapes %d offsets %s' % (count, [hex(x) for x in offsets]))
    for i in range(count):
        base = shp + offsets[0] + i * 0x28
        print(
            '  shape %2d type %d packets %d vtxdesc 0x%X mtxinit %d'
            ' drawinit %d r %.1f'
            % (
                i,
                _u8(data, base),
                _u16(data, base + 2),
                _u16(data, base + 4),
                _u16(data, base + 6),
                _u16(data, base + 8),
                _f32(data, base + 12),
            )
        )
    print(
        '  remap', [_u16(data, shp + offsets[1] + 2 * i) for i in range(count)]
    )


def _print_mat3(data: bytes, sections: dict[str, int]) -> None:
    """Prints the MAT3 header and each material's init data."""
    mat = sections['MAT3']
    count = _u16(data, mat + 8)
    offsets = [_u32(data, mat + 12 + 4 * i) for i in range(30)]
    print('MAT3 materials %d' % count, 'offsets', [hex(x) for x in offsets])
    for i in range(count):
        base = mat + offsets[0] + i * 0x14C
        print(
            '  mat %2d mode %d cull %d chan %d texgen %d stages %d texNo %s'
            % (
                i,
                _u8(data, base),
                _u8(data, base + 1),
                _u8(data, base + 2),
                _u8(data, base + 3),
                _u8(data, base + 4),
                [_u16(data, base + 0x84 + 2 * k) for k in range(3)],
            )
        )


def main() -> None:
    """Prints the structure of the BMD named by sys.argv[1]."""
    with open(sys.argv[1], 'rb') as f:
        data = f.read()
    sections = _print_sections(data)
    _print_inf1(data, sections)
    _print_shp1(data, sections)
    _print_mat3(data, sections)
    jnt = sections['JNT1']
    print('JNT1 joints', _u16(data, jnt + 8))
    drw = sections['DRW1']
    print('DRW1 count', _u16(data, drw + 8))
    evp = sections['EVP1']
    print('EVP1 envelopes', _u16(data, evp + 8))
    tex = sections['TEX1']
    print('TEX1 textures', _u16(data, tex + 8))


if __name__ == '__main__':
    main()

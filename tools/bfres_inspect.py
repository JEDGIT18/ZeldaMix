#!/usr/bin/env python3
"""Lists what a Wii U BFRES (FRES v3) file holds.

Dev tool: models with their skeletons, shapes, materials and vertex
attributes, textures, and skeletal animations. Reads a file extracted to the
local cache from the player's own dump.

  bfres_inspect.py <file.bfres>
      [models|textures|anims|model <name>|anim <name>]
"""

from __future__ import annotations

import struct
import sys

GROUP_NAMES = [
    "FMDL",
    "FTEX",
    "FSKA",
    "FSHU",
    "FSHU2",
    "FTXP",
    "FVIS",
    "FVIS2",
    "FSHA",
    "FSCN",
    "Embedded",
]


class Bfres:
    """A BFRES file held in memory, with big-endian readers for its fields.

    Attributes:
        d: The whole file (other dev scripts read it as `b.d`).
        version: The four version bytes of the FRES header.
        groups: One (absolute offset or 0, entry count) pair for each of the
            12 index groups of the header.
    """

    def __init__(self, data: bytes) -> None:
        """Reads the header of a BFRES file.

        Args:
            data: The bytes of the whole file.

        Raises:
            AssertionError: The data does not start with b"FRES".
        """
        self.d = data
        assert data[:4] == b"FRES"
        self.version = data[4:8]
        # Index-group offsets (self-relative) start at 0x20, counts at 0x50.
        self.groups = []
        for i in range(12):
            offset = self.rel(0x20 + i * 4)
            count = struct.unpack_from(">H", data, 0x50 + i * 2)[0]
            self.groups.append((offset, count))

    def u32(self, offset: int) -> int:
        """Returns the big-endian unsigned 32-bit value at offset."""
        return struct.unpack_from(">I", self.d, offset)[0]

    def u16(self, offset: int) -> int:
        """Returns the big-endian unsigned 16-bit value at offset."""
        return struct.unpack_from(">H", self.d, offset)[0]

    def rel(self, offset: int) -> int:
        """Reads a self-relative offset at offset.

        Args:
            offset: Where the signed 32-bit relative offset is stored.

        Returns:
            The absolute offset it points at, or 0 for a null pointer.
        """
        value = struct.unpack_from(">i", self.d, offset)[0]
        return offset + value if value else 0

    def name(self, offset: int) -> str:
        """Reads a self-relative name pointer at offset.

        Args:
            offset: Where the pointer is stored. It points at the string; the
                string's 32-bit length comes just before it.

        Returns:
            The name (ASCII, bad bytes replaced), or "" for a null pointer.
        """
        pointer = self.rel(offset)
        if not pointer:
            return ""
        length = struct.unpack_from(">I", self.d, pointer - 4)[0]
        return self.d[pointer : pointer + length].decode("ascii", "replace")

    def dict_entries(self, offset: int) -> list[tuple[str, int]]:
        """Reads an index group (patricia dict).

        Args:
            offset: Absolute offset of the group, or 0 for none.

        Returns:
            A list of (name, absolute data offset) pairs in file order; empty
            when offset is 0.
        """
        if not offset:
            return []
        count = struct.unpack_from(">I", self.d, offset + 4)[0]
        out = []
        for i in range(1, count + 1):
            entry = offset + 8 + i * 16
            name = self.name(entry + 8)
            data = self.rel(entry + 12)
            out.append((name, data))
        return out

    def group(self, index: int) -> list[tuple[str, int]]:
        """Returns the (name, data offset) entries of header group index."""
        offset, _ = self.groups[index]
        return self.dict_entries(offset)


ATTR_FMT = {
    0x00: "unorm8",
    0x04: "unorm8_8",
    0x07: "unorm16_16",
    0x0A: "unorm8x4",
    0x100: "u8",
    0x104: "u8x2",
    0x10A: "u8x4",
    0x200: "snorm8",
    0x204: "snorm8x2",
    0x20A: "snorm8x4",
    0x20B: "snorm10_10_10_2",
    0x207: "snorm16x2",
    0x20A + 0: "snorm8x4",
    0x80D: "float16x2",
    0x80F: "float16x4",
    0x806: "float32",
    0x808: "float32x2",
    0x811: "float32x3",
    0x813: "float32x4",
    0x30A: "s8x4",
    0x309: "s16x2",
    0x105: "u16",
}


def inspect_model(bfres: Bfres, name: str, offset: int) -> None:
    """Prints one model: its skeleton, materials, shapes and vertex buffers.

    Args:
        bfres: The file the model is in.
        name: The model's name, as printed.
        offset: Absolute offset of the model's FMDL header.

    Raises:
        AssertionError: offset does not hold an FMDL, or a vertex buffer is
            not an FVTX.
    """
    data = bfres.d
    assert data[offset : offset + 4] == b"FMDL", data[offset : offset + 4]
    fskl = bfres.rel(offset + 0x0C)
    fvtx_arr = bfres.rel(offset + 0x10)
    fshp_dict = bfres.rel(offset + 0x14)
    fmat_dict = bfres.rel(offset + 0x18)
    vtx_count = bfres.u16(offset + 0x20)
    shape_count = bfres.u16(offset + 0x22)
    material_count = bfres.u16(offset + 0x24)
    print(
        "FMDL %s: %d vertex buffers, %d shapes, %d materials"
        % (name, vtx_count, shape_count, material_count)
    )
    # Skeleton
    flags = bfres.u32(fskl + 4)
    bone_count = bfres.u16(fskl + 8)
    bone_dict = bfres.rel(fskl + 0x10)
    bones = bfres.dict_entries(bone_dict)
    print("  FSKL flags=%08X bones=%d" % (flags, bone_count))
    for bone_name, bone in bones:
        index = bfres.u16(bone + 4)
        parent = struct.unpack_from(">h", data, bone + 6)[0]
        smooth = struct.unpack_from(">h", data, bone + 8)[0]
        rigid = struct.unpack_from(">h", data, bone + 0x0A)[0]
        bone_flags = bfres.u32(bone + 0x10)
        scale = struct.unpack_from(">3f", data, bone + 0x14)
        rotation = struct.unpack_from(">4f", data, bone + 0x20)
        translation = struct.unpack_from(">3f", data, bone + 0x30)
        print(
            "    bone %2d %-14s parent=%3d smooth=%3d rigid=%3d"
            " flags=%08X S=%s R=%s T=%s"
            % (
                index,
                bone_name,
                parent,
                smooth,
                rigid,
                bone_flags,
                tuple(round(x, 3) for x in scale),
                tuple(round(x, 3) for x in rotation),
                tuple(round(x, 2) for x in translation),
            )
        )
    for material_name, _ in bfres.dict_entries(fmat_dict):
        print("  FMAT %s" % material_name)
    for shape_name, shape in bfres.dict_entries(fshp_dict):
        mat_idx = bfres.u16(shape + 0x0E)
        bone_idx = bfres.u16(shape + 0x10)
        vtx_idx = bfres.u16(shape + 0x12)
        vtx_skin = data[shape + 0x0C]
        print(
            "  FSHP %-28s mat=%d bone=%d vtx=%d skinCount=%d"
            % (shape_name, mat_idx, bone_idx, vtx_idx, vtx_skin)
        )
    for i in range(vtx_count):
        fvtx = fvtx_arr + i * 0x20
        assert data[fvtx : fvtx + 4] == b"FVTX"
        attr_count = data[fvtx + 4]
        _ = data[fvtx + 5]  # Buffer count: unused, but still read (bounds).
        vert_count = bfres.u32(fvtx + 0x08)
        skin = data[fvtx + 0x0C]
        attr_arr = bfres.rel(fvtx + 0x10)
        attrs = []
        for a in range(attr_count):
            attr = attr_arr + a * 0x0C
            attr_name = bfres.name(attr)
            buffer = data[attr + 4]
            buffer_offset = bfres.u16(attr + 6)
            fmt = bfres.u32(attr + 8)
            attrs.append(
                "%s(b%d+%d,%s)"
                % (
                    attr_name,
                    buffer,
                    buffer_offset,
                    ATTR_FMT.get(fmt, hex(fmt)),
                )
            )
        print(
            "  FVTX %d: %d verts skin=%d %s"
            % (i, vert_count, skin, " ".join(attrs))
        )


def main() -> None:
    """Prints the part of the file that sys.argv asks for (see the usage)."""
    path = sys.argv[1]
    what = sys.argv[2] if len(sys.argv) > 2 else "summary"
    with open(path, "rb") as f:
        bfres = Bfres(f.read())
    if what == "summary":
        for i, (_, count) in enumerate(bfres.groups):
            if count:
                print(
                    "%-8s %d"
                    % (GROUP_NAMES[i] if i < len(GROUP_NAMES) else i, count)
                )
    elif what == "models":
        for model_name, _ in bfres.group(0):
            print(model_name)
    elif what == "textures":
        for texture_name, texture in bfres.group(1):
            width, height = bfres.u32(texture + 8), bfres.u32(texture + 0x0C)
            fmt = bfres.u32(texture + 0x18)
            print(
                "%-28s %4dx%-4d fmt=%03X" % (texture_name, width, height, fmt)
            )
    elif what == "anims":
        for anim_name, anim in bfres.group(2):
            # Frame count: unused, but still read (bounds).
            _ = struct.unpack_from(">H", bfres.d, anim + 0x12)[0]
            print(anim_name)
    elif what == "model":
        for model_name, model in bfres.group(0):
            if model_name == sys.argv[3]:
                inspect_model(bfres, model_name, model)


if __name__ == "__main__":
    main()

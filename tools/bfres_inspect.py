#!/usr/bin/env python3
"""Dev tool: lists what a Wii U BFRES (FRES v3) holds: models with their skeletons, shapes,
materials and vertex attributes, textures, and skeletal animations. Reads a file extracted to the
local cache from the player's own dump.

  bfres_inspect.py <file.bfres> [models|textures|anims|model <name>|anim <name>]
"""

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

    def __init__(self, data):
        self.d = data
        assert data[:4] == b"FRES"
        self.version = data[4:8]
        # Index-group offsets (self-relative) start at 0x20, counts at 0x50.
        self.groups = []
        for i in range(12):
            off = self.rel(0x20 + i * 4)
            cnt = struct.unpack_from(">H", data, 0x50 + i * 2)[0]
            self.groups.append((off, cnt))

    def u32(self, o):
        return struct.unpack_from(">I", self.d, o)[0]

    def u16(self, o):
        return struct.unpack_from(">H", self.d, o)[0]

    def rel(self, o):
        """Reads a self-relative offset at o; returns absolute offset or 0."""
        v = struct.unpack_from(">i", self.d, o)[0]
        return o + v if v else 0

    def name(self, o):
        """Reads a self-relative name pointer at o (points at string, length precedes it)."""
        p = self.rel(o)
        if not p:
            return ""
        n = struct.unpack_from(">I", self.d, p - 4)[0]
        return self.d[p : p + n].decode("ascii", "replace")

    def dict_entries(self, off):
        """Index group (patricia dict): yields (name, data_abs_offset)."""
        if not off:
            return []
        count = struct.unpack_from(">I", self.d, off + 4)[0]
        out = []
        for i in range(1, count + 1):
            e = off + 8 + i * 16
            name = self.name(e + 8)
            data = self.rel(e + 12)
            out.append((name, data))
        return out

    def group(self, idx):
        off, _ = self.groups[idx]
        return self.dict_entries(off)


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


def inspect_model(b, name, off):
    d = b.d
    assert d[off : off + 4] == b"FMDL", d[off : off + 4]
    fskl = b.rel(off + 0x0C)
    fvtx_arr = b.rel(off + 0x10)
    fshp_dict = b.rel(off + 0x14)
    fmat_dict = b.rel(off + 0x18)
    nvtx = b.u16(off + 0x20)
    nshp = b.u16(off + 0x22)
    nmat = b.u16(off + 0x24)
    print(
        "FMDL %s: %d vertex buffers, %d shapes, %d materials"
        % (name, nvtx, nshp, nmat)
    )
    # Skeleton
    flags = b.u32(fskl + 4)
    nbones = b.u16(fskl + 8)
    bone_dict = b.rel(fskl + 0x10)
    bones = b.dict_entries(bone_dict)
    print("  FSKL flags=%08X bones=%d" % (flags, nbones))
    for bn, bo in bones:
        idx = b.u16(bo + 4)
        parent = struct.unpack_from(">h", d, bo + 6)[0]
        sm = struct.unpack_from(">h", d, bo + 8)[0]
        rm = struct.unpack_from(">h", d, bo + 0x0A)[0]
        bflags = b.u32(bo + 0x10)
        sc = struct.unpack_from(">3f", d, bo + 0x14)
        rot = struct.unpack_from(">4f", d, bo + 0x20)
        tr = struct.unpack_from(">3f", d, bo + 0x30)
        print(
            "    bone %2d %-14s parent=%3d smooth=%3d rigid=%3d flags=%08X S=%s R=%s T=%s"
            % (
                idx,
                bn,
                parent,
                sm,
                rm,
                bflags,
                tuple(round(x, 3) for x in sc),
                tuple(round(x, 3) for x in rot),
                tuple(round(x, 2) for x in tr),
            )
        )
    for mn, mo in b.dict_entries(fmat_dict):
        ntex = d[mo + 0x13] if False else None
        print("  FMAT %s" % mn)
    for sn, so in b.dict_entries(fshp_dict):
        mat_idx = b.u16(so + 0x0E)
        bone_idx = b.u16(so + 0x10)
        vtx_idx = b.u16(so + 0x12)
        skin = d[so + 0x0D] if False else None
        vtx_skin = d[so + 0x0C]
        print(
            "  FSHP %-28s mat=%d bone=%d vtx=%d skinCount=%d"
            % (sn, mat_idx, bone_idx, vtx_idx, vtx_skin)
        )
    for i in range(nvtx):
        vo = fvtx_arr + i * 0x20
        assert d[vo : vo + 4] == b"FVTX"
        nattr = d[vo + 4]
        nbuf = d[vo + 5]
        nverts = b.u32(vo + 0x08)
        skin = d[vo + 0x0C]
        attr_arr = b.rel(vo + 0x10)
        attrs = []
        for a in range(nattr):
            ao = attr_arr + a * 0x0C
            an = b.name(ao)
            buf = d[ao + 4]
            boff = b.u16(ao + 6)
            fmt = b.u32(ao + 8)
            attrs.append(
                "%s(b%d+%d,%s)" % (an, buf, boff, ATTR_FMT.get(fmt, hex(fmt)))
            )
        print(
            "  FVTX %d: %d verts skin=%d %s"
            % (i, nverts, skin, " ".join(attrs))
        )


def main():
    path = sys.argv[1]
    what = sys.argv[2] if len(sys.argv) > 2 else "summary"
    with open(path, "rb") as f:
        b = Bfres(f.read())
    if what == "summary":
        for i, (off, cnt) in enumerate(b.groups):
            if cnt:
                print(
                    "%-8s %d"
                    % (GROUP_NAMES[i] if i < len(GROUP_NAMES) else i, cnt)
                )
    elif what == "models":
        for n, o in b.group(0):
            print(n)
    elif what == "textures":
        for n, o in b.group(1):
            w, h = b.u32(o + 8), b.u32(o + 0x0C)
            fmt = b.u32(o + 0x18)
            tile = b.u32(o + 0x2C) if False else None
            print("%-28s %4dx%-4d fmt=%03X" % (n, w, h, fmt))
    elif what == "anims":
        for n, o in b.group(2):
            frames = (
                b.u32(o + 0x14)
                if False
                else struct.unpack_from(">H", b.d, o + 0x12)[0]
            )
            print(n)
    elif what == "model":
        for n, o in b.group(0):
            if n == sys.argv[3]:
                inspect_model(b, n, o)


if __name__ == "__main__":
    main()

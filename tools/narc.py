#!/usr/bin/env python3
"""Readers for the Nintendo containers Wind Waker HD keeps its files in: SARC packs, Yaz0
compression and RARC archives. Reads the player's own dump; writes extracted files only
where it is told to (a cache outside the repository).

  narc.py ls <file>                      list a SARC / RARC / Yaz0-wrapped archive
  narc.py find <dir> <pattern>           search every pack and .szs under <dir> for names matching <pattern>
  narc.py get <file> <inner/path> <out>  extract one file (nested paths: pack::inner.szs::dir/file.bdl)
"""

import fnmatch
import os
import struct
import sys


def yaz0_decompress(data):
    if data[:4] != b"Yaz0":
        return data
    size = struct.unpack_from(">I", data, 4)[0]
    out = bytearray(size)
    src, dst = 16, 0
    while dst < size:
        code = data[src]
        src += 1
        for bit in range(8):
            if dst >= size:
                break
            if code & (0x80 >> bit):
                out[dst] = data[src]
                dst += 1
                src += 1
            else:
                b1, b2 = data[src], data[src + 1]
                src += 2
                dist = ((b1 & 0x0F) << 8 | b2) + 1
                n = b1 >> 4
                if n == 0:
                    n = data[src] + 0x12
                    src += 1
                else:
                    n += 2
                s = dst - dist
                if dist >= n:
                    out[dst : dst + n] = out[s : s + n]
                    dst += n
                else:
                    for _ in range(n):
                        out[dst] = out[s]
                        dst += 1
                        s += 1
    return bytes(out)


def sarc_entries(data):
    """Yields (name, bytes) for each file in a SARC archive."""
    bom = struct.unpack_from(">H", data, 6)[0]
    e = ">" if bom == 0xFEFF else "<"
    data_off = struct.unpack_from(e + "I", data, 0x0C)[0]
    hdr = struct.unpack_from(e + "H", data, 4)[0]
    sfat = hdr
    assert data[sfat : sfat + 4] == b"SFAT", "bad SFAT"
    count = struct.unpack_from(e + "H", data, sfat + 6)[0]
    nodes = sfat + 0x0C
    sfnt = nodes + count * 16
    assert data[sfnt : sfnt + 4] == b"SFNT", "bad SFNT"
    names = sfnt + 8
    for i in range(count):
        _hash, attr, start, end = struct.unpack_from(
            e + "IIII", data, nodes + i * 16
        )
        if attr >> 24:
            off = names + (attr & 0xFFFF) * 4
            name = data[off : data.index(b"\0", off)].decode("utf-8", "replace")
        else:
            name = "%08X" % _hash
        yield name, data[data_off + start : data_off + end]


def rarc_entries(data):
    """Yields (path, bytes) for each file in a RARC archive."""
    info = 0x20
    num_nodes, node_off, num_ent, ent_off, _str_size, str_off = (
        struct.unpack_from(">IIIIII", data, info)
    )
    data_base = struct.unpack_from(">I", data, 0x0C)[0] + 0x20
    node_off += info
    ent_off += info
    str_off += info

    def name_at(o):
        return data[str_off + o : data.index(b"\0", str_off + o)].decode(
            "shift_jis", "replace"
        )

    def walk(node_idx, prefix):
        _t, name_o, _h, n, first = struct.unpack_from(
            ">IIHHI", data, node_off + node_idx * 0x10
        )
        for i in range(first, first + n):
            _id, _hh, flags, _pad, nm, doff, dsize = struct.unpack_from(
                ">HHBBHII", data, ent_off + i * 0x14
            )
            nm_s = name_at(nm)
            if flags & 0x02:
                if nm_s in (".", ".."):
                    continue
                yield from walk(doff, prefix + nm_s + "/")
            else:
                yield prefix + nm_s, data[
                    data_base + doff : data_base + doff + dsize
                ]

    _t, root_name, _h, _n, _f = struct.unpack_from(">IIHHI", data, node_off)
    yield from walk(0, name_at(root_name) + "/")


def entries(data):
    data = yaz0_decompress(data)
    if data[:4] == b"SARC":
        return list(sarc_entries(data))
    if data[:4] == b"RARC":
        return list(rarc_entries(data))
    raise ValueError("not a SARC/RARC/Yaz0 archive (magic %r)" % data[:4])


def is_archive(name, blob):
    return blob[:4] in (b"Yaz0", b"SARC", b"RARC")


def resolve(path_spec):
    """'outer.pack::inner.szs::dir/file' -> bytes of the innermost file."""
    parts = path_spec.split("::")
    with open(parts[0], "rb") as f:
        blob = f.read()
    for inner in parts[1:]:
        found = None
        for name, b in entries(blob):
            if (
                name == inner
                or name.endswith("/" + inner)
                or name.split("/", 1)[-1] == inner
            ):
                found = b
                break
        if found is None:
            raise KeyError("%s not found" % inner)
        blob = found
    return yaz0_decompress(blob)


def cmd_ls(spec, depth=1):
    blob = resolve(spec)
    for name, b in entries(blob):
        print("%10d  %s" % (len(b), name))


def cmd_find(root, pattern):
    pat = pattern.lower()
    for dirpath, _dirs, files in os.walk(root):
        for fn in files:
            if not fn.endswith((".pack", ".szs", ".arc")):
                continue
            p = os.path.join(dirpath, fn)
            if fnmatch.fnmatch(fn.lower(), pat):
                print(p)
            try:
                with open(p, "rb") as f:
                    blob = f.read()
                for name, b in entries(blob):
                    if fnmatch.fnmatch(name.lower(), pat) or fnmatch.fnmatch(
                        os.path.basename(name).lower(), pat
                    ):
                        print("%s:%s  (%d bytes)" % (p, name, len(b)))
            except Exception as ex:  # unreadable or not an archive
                print("skip %s: %s" % (p, ex), file=sys.stderr)


def refuse_repo_path(path):
    """Extracted game files never go inside this repository."""
    repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    full = os.path.abspath(path)
    if os.path.commonpath([repo, full]) == repo:
        sys.exit(
            "refusing to write game files inside the repository: %s" % full
        )


def cmd_get(spec, out):
    refuse_repo_path(out)
    blob = resolve(spec)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "wb") as f:
        f.write(blob)
    print("wrote %s (%d bytes)" % (out, len(blob)))


def cmd_unpack(spec, outdir):
    """Extracts every file of an archive (recursing into nested archives) under outdir."""
    refuse_repo_path(outdir)
    blob = resolve(spec)
    n = 0
    for name, b in entries(blob):
        dest = os.path.join(outdir, name)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as f:
            f.write(yaz0_decompress(b))
        n += 1
    print("unpacked %d files to %s" % (n, outdir))


if __name__ == "__main__":
    a = sys.argv[1:]
    if not a:
        print(__doc__)
        sys.exit(1)
    {
        "ls": lambda: cmd_ls(a[1]),
        "find": lambda: cmd_find(a[1], a[2]),
        "get": lambda: cmd_get(a[1], a[2]),
        "unpack": lambda: cmd_unpack(a[1], a[2]),
    }[a[0]]()

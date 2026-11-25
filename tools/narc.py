#!/usr/bin/env python3
"""Reads the Nintendo containers Wind Waker HD keeps its files in.

The containers are SARC packs, Yaz0 compression and RARC archives. Reads the
player's own dump; writes extracted files only where it is told to (a cache
outside the repository).

  narc.py ls <file>
      list a SARC / RARC / Yaz0-wrapped archive
  narc.py find <dir> <pattern>
      search every pack and .szs under <dir> for names matching <pattern>
  narc.py get <file> <inner/path> <out>
      extract one file (nested paths: pack::inner.szs::dir/file.bdl)
"""

from __future__ import annotations

from collections.abc import Iterator
import fnmatch
import os
import struct
import sys


def yaz0_decompress(data: bytes) -> bytes:
    """Decompresses Yaz0 data.

    Args:
        data: The bytes of a file, Yaz0-compressed or not.

    Returns:
        The decompressed bytes, or data itself when it does not start with
        b"Yaz0".
    """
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
                distance = ((b1 & 0x0F) << 8 | b2) + 1
                length = b1 >> 4
                if length == 0:
                    length = data[src] + 0x12
                    src += 1
                else:
                    length += 2
                copy = dst - distance
                if distance >= length:
                    out[dst : dst + length] = out[copy : copy + length]
                    dst += length
                else:
                    for _ in range(length):
                        out[dst] = out[copy]
                        dst += 1
                        copy += 1
    return bytes(out)


def sarc_entries(data: bytes) -> Iterator[tuple[str, bytes]]:
    """Reads the files of a SARC archive.

    Args:
        data: The bytes of an uncompressed SARC archive.

    Yields:
        A (name, bytes) pair for each file, in archive order. A file without
        a stored name is named by its hash in 8 hex digits.

    Raises:
        AssertionError: The SFAT or SFNT section is not where it should be.
    """
    bom = struct.unpack_from(">H", data, 6)[0]
    endian = ">" if bom == 0xFEFF else "<"
    data_off = struct.unpack_from(endian + "I", data, 0x0C)[0]
    sfat = struct.unpack_from(endian + "H", data, 4)[0]
    assert data[sfat : sfat + 4] == b"SFAT", "bad SFAT"
    count = struct.unpack_from(endian + "H", data, sfat + 6)[0]
    nodes = sfat + 0x0C
    sfnt = nodes + count * 16
    assert data[sfnt : sfnt + 4] == b"SFNT", "bad SFNT"
    names = sfnt + 8
    for i in range(count):
        name_hash, attr, start, end = struct.unpack_from(
            endian + "IIII", data, nodes + i * 16
        )
        if attr >> 24:
            off = names + (attr & 0xFFFF) * 4
            name = data[off : data.index(b"\0", off)].decode("utf-8", "replace")
        else:
            name = "%08X" % name_hash
        yield name, data[data_off + start : data_off + end]


def rarc_entries(data: bytes) -> Iterator[tuple[str, bytes]]:
    """Reads the files of a RARC archive.

    Args:
        data: The bytes of an uncompressed RARC archive.

    Yields:
        A (path, bytes) pair for each file, depth first; the path starts with
        the root node's name and uses "/" between folders.
    """
    info = 0x20
    _, node_off, _, ent_off, _, str_off = struct.unpack_from(
        ">IIIIII", data, info
    )
    data_base = struct.unpack_from(">I", data, 0x0C)[0] + 0x20
    node_off += info
    ent_off += info
    str_off += info

    def name_at(offset: int) -> str:
        return data[
            str_off + offset : data.index(b"\0", str_off + offset)
        ].decode("shift_jis", "replace")

    def walk(node_idx: int, prefix: str) -> Iterator[tuple[str, bytes]]:
        _, _, _, count, first = struct.unpack_from(
            ">IIHHI", data, node_off + node_idx * 0x10
        )
        for i in range(first, first + count):
            _, _, flags, _, name_offset, data_offset, data_size = (
                struct.unpack_from(">HHBBHII", data, ent_off + i * 0x14)
            )
            entry_name = name_at(name_offset)
            if flags & 0x02:
                if entry_name in (".", ".."):
                    continue
                yield from walk(data_offset, prefix + entry_name + "/")
            else:
                start = data_base + data_offset
                yield prefix + entry_name, data[start : start + data_size]

    _, root_name, _, _, _ = struct.unpack_from(">IIHHI", data, node_off)
    yield from walk(0, name_at(root_name) + "/")


def entries(data: bytes) -> list[tuple[str, bytes]]:
    """Lists the files of an archive.

    Args:
        data: The bytes of a SARC or RARC archive, Yaz0-compressed or not.

    Returns:
        A list of (name, bytes) pairs, in archive order.

    Raises:
        ValueError: data is not a SARC, RARC or Yaz0 archive.
    """
    data = yaz0_decompress(data)
    if data[:4] == b"SARC":
        return list(sarc_entries(data))
    if data[:4] == b"RARC":
        return list(rarc_entries(data))
    raise ValueError("not a SARC/RARC/Yaz0 archive (magic %r)" % data[:4])


def is_archive(name: str, blob: bytes) -> bool:
    """Returns whether blob starts with a Yaz0, SARC or RARC magic."""
    del name  # Unused.
    return blob[:4] in (b"Yaz0", b"SARC", b"RARC")


def resolve(path_spec: str) -> bytes:
    """Reads a file, which may sit inside nested archives.

    Args:
        path_spec: A path such as 'outer.pack::inner.szs::dir/file'. The part
            before the first '::' is a file on disk; each later part names a
            file inside the previous one (full name, a name ending in
            '/part', or the name without its first folder).

    Returns:
        The bytes of the innermost file, Yaz0-decompressed.

    Raises:
        KeyError: An inner part is not found.
    """
    parts = path_spec.split("::")
    with open(parts[0], "rb") as f:
        blob = f.read()
    for inner in parts[1:]:
        found = None
        for name, entry in entries(blob):
            if (
                name == inner
                or name.endswith("/" + inner)
                or name.split("/", 1)[-1] == inner
            ):
                found = entry
                break
        if found is None:
            raise KeyError("%s not found" % inner)
        blob = found
    return yaz0_decompress(blob)


def cmd_ls(spec: str, depth: int = 1) -> None:
    """Prints the size and name of every file in the archive at spec."""
    del depth  # Unused (it has never been read; see FOUND_BUGS.md).
    blob = resolve(spec)
    for name, entry in entries(blob):
        print("%10d  %s" % (len(entry), name))


def cmd_find(root: str, pattern: str) -> None:
    """Searches every archive under root for names matching pattern.

    Prints each .pack / .szs / .arc file whose own name matches, and each
    matching file inside one (with its size). An archive that cannot be read
    is reported on stderr and skipped.

    Args:
        root: The folder to walk.
        pattern: An fnmatch pattern, matched without regard to case.
    """
    pat = pattern.lower()
    for dirpath, _, files in os.walk(root):
        for file_name in files:
            if not file_name.endswith((".pack", ".szs", ".arc")):
                continue
            path = os.path.join(dirpath, file_name)
            if fnmatch.fnmatch(file_name.lower(), pat):
                print(path)
            try:
                with open(path, "rb") as f:
                    blob = f.read()
                for name, entry in entries(blob):
                    if fnmatch.fnmatch(name.lower(), pat) or fnmatch.fnmatch(
                        os.path.basename(name).lower(), pat
                    ):
                        print("%s:%s  (%d bytes)" % (path, name, len(entry)))
            # Isolation point (pyguide 2.4.4): one unreadable or broken
            # archive is reported and the search goes on.
            except Exception as ex:  # pylint: disable=broad-exception-caught
                print("skip %s: %s" % (path, ex), file=sys.stderr)


def refuse_repo_path(path: str) -> None:
    """Exits the program if path lies inside this repository.

    Extracted game files never go inside this repository.

    Args:
        path: The output path the user gave.

    Raises:
        SystemExit: path is inside the repository (the message names it).
    """
    repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    full = os.path.abspath(path)
    if os.path.commonpath([repo, full]) == repo:
        sys.exit(
            "refusing to write game files inside the repository: %s" % full
        )


def cmd_get(spec: str, out: str) -> None:
    """Extracts the file at spec (see resolve()) to the path out."""
    refuse_repo_path(out)
    blob = resolve(spec)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "wb") as f:
        f.write(blob)
    print("wrote %s (%d bytes)" % (out, len(blob)))


def cmd_unpack(spec: str, outdir: str) -> None:
    """Extracts every file of the archive at spec under outdir.

    Each file is Yaz0-decompressed on the way out; nested archives are
    written as files, not opened.

    Args:
        spec: The archive (see resolve()).
        outdir: The folder to write into; must be outside the repository.
    """
    refuse_repo_path(outdir)
    blob = resolve(spec)
    count = 0
    for name, entry in entries(blob):
        dest = os.path.join(outdir, name)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as f:
            f.write(yaz0_decompress(entry))
        count += 1
    print("unpacked %d files to %s" % (count, outdir))


def _print_usage() -> None:
    """Prints the usage text (the tool's old docstring, kept byte for byte)."""
    print(
        "Readers for the Nintendo containers Wind Waker HD keeps its files in:"
        " SARC packs, Yaz0\n"
        "compression and RARC archives. Reads the player's own dump; writes"
        " extracted files only\n"
        "where it is told to (a cache outside the repository).\n"
        "\n"
        "  narc.py ls <file>                      list a SARC / RARC /"
        " Yaz0-wrapped archive\n"
        "  narc.py find <dir> <pattern>           search every pack and .szs"
        " under <dir> for names matching <pattern>\n"
        "  narc.py get <file> <inner/path> <out>  extract one file (nested"
        " paths: pack::inner.szs::dir/file.bdl)\n"
    )


def main() -> None:
    """Runs the command named in sys.argv (see the usage)."""
    args = sys.argv[1:]
    if not args:
        _print_usage()
        sys.exit(1)
    # An unknown command raises KeyError before any argument is read.
    {
        "ls": lambda: cmd_ls(args[1]),
        "find": lambda: cmd_find(args[1], args[2]),
        "get": lambda: cmd_get(args[1], args[2]),
        "unpack": lambda: cmd_unpack(args[1], args[2]),
    }[args[0]]()


if __name__ == "__main__":
    main()

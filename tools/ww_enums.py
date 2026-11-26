#!/usr/bin/env python3
"""Generates mod/src/ww/compat/ww_enums.gen.hpp from the zeldaret/tww headers.

The header holds the Wind Waker enums that the vendored player code uses but
Dusklight (TP) doesn't define, for inclusion inside namespace ww. Input: the
clang diagnostic log (ww-diag.log) of undeclared identifiers.

  ww_enums.py <ww-diag.log>
      (merges with identifiers already generated, so runs accumulate)
"""

from __future__ import annotations

import os
import re
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TWW = os.path.join(os.path.dirname(HERE), "tww")
OUT = os.path.join(HERE, "mod", "src", "ww", "compat", "ww_enums.gen.hpp")
# Its #define guard (Google C++ style), from the path under mod/src.
GUARD = "ZELDAMIX_WW_COMPAT_WW_ENUMS_GEN_H_"
SKIP_DIRS = ("orig", "build", "tools", "config", "docs")


def strip_comments(text: str) -> str:
    """Returns the C++ source text without its /* */ and // comments."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def find_enums() -> dict[str, tuple[str, tuple[str, int], str]]:
    """Finds every enumerator of a plain (not class) enum in tww's headers.

    Reads the .h files under tww's include/ and assets/GZLE01/ (except the
    SKIP_DIRS folders). The first enum that declares a name wins.

    Returns:
      A dict mapping each enumerator name to a tuple (block, key, enum_name):
      block is the enum's C++ text, key is (header path, offset of the enum in
      the comment-free text) and enum_name is the enum's name ("" if unnamed).
    """
    found: dict[str, tuple[str, tuple[str, int], str]] = {}
    for base in ("include", "assets/GZLE01"):
        root = os.path.join(TWW, base)
        for dirpath, dirnames, filenames in os.walk(root):
            dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
            for filename in filenames:
                if not filename.endswith(".h"):
                    continue
                path = os.path.join(dirpath, filename)
                with open(path, encoding="utf-8", errors="replace") as f:
                    text = strip_comments(f.read())
                for match in re.finditer(
                    r"\benum\s+(class\s+)?(\w*)\s*(:\s*\w+\s*)?\{([^{}]*)\}\s*;",  # regex kept whole, so pylint: disable=line-too-long
                    text,
                ):
                    if match.group(1):
                        continue
                    name = match.group(2)
                    body = match.group(4)
                    block = "enum %s%s{%s};" % (
                        name + " " if name else "",
                        match.group(3) or "",
                        body,
                    )
                    key = (path, match.start())
                    for item in body.split(","):
                        item_match = re.match(r"\s*([A-Za-z_]\w*)", item)
                        if item_match:
                            found.setdefault(
                                item_match.group(1), (block, key, name)
                            )
    return found


# Enum types TP also defines (same name, different enumerators): WW's
# enumerators become typed constants of TP's enum so they pass to TP's
# collision functions.
TP_TYPED = {"dCcG_At_Spl", "dCcG_Tg_Spl"}


# WW enumerators compared against TP data take TP's values by name: WW Link
# reads TP's attention lists (dAttention_c getActionBtnB / GetLockonList),
# whose entry types are TP's fopAc_attention_type (its layout depends on TP's
# platform defines; Dusklight's matches WW's today). WW's ship has no TP type.
TP_VALUES = {
    "fopAc_Attn_TYPE_MISC_e": "::fopAc_attn_LOCK_e",
    "fopAc_Attn_TYPE_TALK_e": "::fopAc_attn_TALK_e",
    "fopAc_Attn_TYPE_BATTLE_e": "::fopAc_attn_BATTLE_e",
    "fopAc_Attn_TYPE_SPEAK_e": "::fopAc_attn_SPEAK_e",
    "fopAc_Attn_TYPE_CARRY_e": "::fopAc_attn_CARRY_e",
    "fopAc_Attn_TYPE_DOOR_e": "::fopAc_attn_DOOR_e",
    "fopAc_Attn_TYPE_TREASURE_e": "::fopAc_attn_JUEL_e",
    "fopAc_Attn_TYPE_SHIP_e": "0x7F",
}


def tp_values(block: str) -> str:
    """Returns the enum block with the TP_VALUES enumerators set to TP's."""
    for name, value in TP_VALUES.items():
        block = re.sub(
            r"\b%s\s*=\s*[^,}]+" % name, "%s = %s" % (name, value), block
        )
    return block


def typed_constants(name: str, body: str) -> str:
    """Turns an enum body into constants typed as TP's enum of the same name.

    Args:
      name: The enum type's name (TP defines it too).
      body: The text between the enum's braces.

    Returns:
      One `constexpr ::name enumerator = static_cast<::name>(value);` line per
      enumerator, joined with newlines; values count up from the last
      explicit one.
    """
    out: list[str] = []
    val = -1
    for item in body.split(","):
        match = re.match(r"\s*([A-Za-z_]\w*)\s*(?:=\s*([^,]+))?", item)
        if not match:
            continue
        val = int(match.group(2).strip(), 0) if match.group(2) else val + 1
        out.append(
            "constexpr ::%s %s = static_cast<::%s>(%d);"
            % (name, match.group(1), name, val)
        )
    return "\n".join(out)


def main() -> None:
    """Writes OUT for the log named on the command line and prints a summary."""
    log = sys.argv[1]
    want: set[str] = set()
    with open(log, encoding="utf-8", errors="replace") as f:
        for line in f:
            match = re.search(r"use of undeclared identifier '(\w+)'", line)
            if match:
                want.add(match.group(1))
    have: set[str] = set()
    if os.path.exists(OUT):
        # No encoding: the locale's code page is kept, although OUT is written
        # as UTF-8 below. Harmless while OUT is ASCII, as it is today.
        with open(OUT) as f:  # pylint: disable=unspecified-encoding
            have = set(re.findall(r"^// needs: (\w+)", f.read(), re.M))
    want |= have
    enums = find_enums()
    blocks: dict[tuple[str, int], str] = {}
    names: dict[tuple[str, int], list[str]] = {}
    enum_names: dict[tuple[str, int], str] = {}
    for ident in sorted(want):
        if ident in enums:
            block, key, enum_name = enums[ident]
            blocks[key] = block
            enum_names[key] = enum_name
            names.setdefault(key, []).append(ident)
    # Generated C++ lines kept whole, so pylint: disable=line-too-long
    lines = [
        "// Generated by tools/ww_enums.py from zeldaret/tww headers. Included inside namespace ww.",
        "#ifndef " + GUARD,
        "#define " + GUARD,
        "",
    ]
    # pylint: enable=line-too-long
    for key in sorted(blocks, key=lambda k: (k[0], k[1])):
        for name in names[key]:
            lines.append("// needs: %s" % name)
        lines.append(
            "// from %s" % os.path.relpath(key[0], TWW).replace("\\", "/")
        )
        enum_name = enum_names.get(key, "")
        if enum_name in TP_TYPED:
            body_match = re.search(r"\{(.*)\}", blocks[key], re.S)
            # Never None: every block is "enum ...{body};" (find_enums); the
            # type checkers (mypy and pyrefly both read this ignore) cannot
            # know that.
            body = body_match.group(1)  # type: ignore[union-attr]
            lines.append(typed_constants(enum_name, body))
        else:
            lines.append(tp_values(blocks[key]))
        lines.append("")
    lines += ["#endif  // " + GUARD, ""]
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    missing = sorted(w for w in want if w not in enums)
    print(
        "enums: %d blocks for %d identifiers; %d identifiers not enumerators"
        % (len(blocks), sum(len(v) for v in names.values()), len(missing))
    )
    print("not found:", " ".join(missing[:400]))


if __name__ == "__main__":
    main()

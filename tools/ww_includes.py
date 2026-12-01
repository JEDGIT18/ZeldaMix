#!/usr/bin/env python3
"""Rewrites #include lines in the vendored tww player code.

The vendored code is mod/third_party/tww. The rewrite lets it compile inside
namespace ww: player-internal headers point at the vendored copies; every
engine header is turned into a comment, because
mod/src/ww_link/player_unit/engine/tp_engine_headers.h includes Dusklight's
(TP's) versions at global scope before the namespace opens. Idempotent.

  ww_includes.py
"""

from __future__ import annotations

import os
import re

ROOT = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
    "mod",
    "third_party",
    "tww",
)
INC = re.compile(r'^(\s*)#include\s+"([^"]+)"(.*)$')


def rewrite(path: str) -> bool:
    """Rewrites the #include lines of one vendored file in place.

    Line endings (CRLF or LF) are kept line by line; the file is written only
    when a line changes.

    Args:
      path: The file to rewrite.

    Returns:
      Whether the file was rewritten.
    """
    out = []
    changed = False
    with open(path, encoding="utf-8", newline="") as f:
        lines = f.read().splitlines(keepends=True)
    for line in lines:
        match = INC.match(line.rstrip("\r\n"))
        if not match:
            # a header commented out as an engine header before its WW actor
            # was vendored (himo2 / himo3)
            comment_match = re.match(
                r'^(\s*)// \[zeldamix\] engine header, pre-included from TP: "(d/actor/d_a_(?:himo2|himo3)\.h)"(.*)$',  # regex kept whole, so pylint: disable=line-too-long
                line.rstrip("\r\n"),
            )
            if comment_match:
                indent, inc, rest = comment_match.groups()
                eol = "\r\n" if line.endswith("\r\n") else "\n"
                out.append(
                    '%s#include "third_party/tww/include/%s"%s%s'
                    % (indent, os.path.basename(inc), rest, eol)
                )
                changed = True
                continue
            out.append(line)
            continue
        indent, inc, rest = match.groups()
        eol = "\r\n" if line.endswith("\r\n") else "\n"
        base = os.path.basename(inc)
        if inc.startswith(("third_party/", "ww_link/")):
            out.append(line)
            continue
        if re.match(
            r"d/actor/d_a_(player.*|boomerang|arrow|arrow_iceeff|arrow_lighteff|hookshot|himo2|himo3)\.(h|inc)$",  # regex kept whole, so pylint: disable=line-too-long
            inc,
        ):
            sub = "src" if inc.endswith(".inc") else "include"
            new = '%s#include "third_party/tww/%s/%s"%s' % (
                indent,
                sub,
                base,
                rest,
            )
        elif inc.startswith("res/Object/"):
            new = '%s#include "third_party/tww/include/%s"%s' % (
                indent,
                base,
                rest,
            )
        elif inc.startswith("JSystem/JParticle/"):
            # Wind Waker's own particle runtime (JPA1), vendored: TP's
            # JParticle is JPA2
            new = '%s#include "third_party/tww/include/JParticle/%s"%s' % (
                indent,
                base,
                rest,
            )
        elif inc == "d/d_particle.h":
            new = '%s#include "third_party/tww/include/d_particle.h"%s' % (
                indent,
                rest,
            )
        else:
            new = (
                '%s// [zeldamix] engine header, pre-included from TP: "%s"'
                % (indent, inc)
            )
        out.append(new + eol)
        changed = True
    if changed:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("".join(out))
    return changed


def rename_guard(path: str) -> bool:
    """Gives a vendored header's include guard a WW_ prefix, in place.

    WW's JParticle, d_particle, d_a_boomerang, d_a_arrow and d_a_hookshot
    headers share include guards with TP's versions (already included from
    tp_engine_headers.h), so the vendored ones get a WW_ prefix.

    Args:
      path: The header to change.

    Returns:
      Whether the header had a guard without the prefix (and was rewritten).
    """
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    match = re.search(r"^#ifndef ((?!WW_)\w+)\r?\n#define \1\b", text, re.M)
    if not match:
        return False
    guard = match.group(1)
    text = re.sub(
        r"^(#ifndef|#define) %s\b" % guard,
        r"\1 WW_%s" % guard,
        text,
        count=2,
        flags=re.M,
    )
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text)
    return True


def main() -> None:
    """Rewrites the includes and guards of the vendored tree; prints counts."""
    rewritten = 0
    for folder in (
        "src",
        "include",
        os.path.join("src", "JParticle"),
        os.path.join("include", "JParticle"),
    ):
        for filename in sorted(os.listdir(os.path.join(ROOT, folder))):
            if filename.endswith((".cpp", ".inc", ".h")) and rewrite(
                os.path.join(ROOT, folder, filename)
            ):
                rewritten += 1
    renamed = 0
    for path in [
        os.path.join(ROOT, "include", "JParticle", f)
        for f in os.listdir(os.path.join(ROOT, "include", "JParticle"))
    ] + [
        os.path.join(ROOT, "include", "d_particle.h"),
        os.path.join(ROOT, "include", "d_a_boomerang.h"),
        os.path.join(ROOT, "include", "d_a_arrow.h"),
        os.path.join(ROOT, "include", "d_a_hookshot.h"),
    ]:
        if path.endswith(".h") and rename_guard(path):
            renamed += 1
    print(
        "rewrote includes in %d files, renamed %d include guards"
        % (rewritten, renamed)
    )


if __name__ == "__main__":
    main()

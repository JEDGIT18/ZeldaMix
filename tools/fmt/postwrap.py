#!/usr/bin/env python3
"""Comment-only pass that runs after clang-format (tools/fmt/fmt.sh).

Usage: python -I tools/fmt/postwrap.py TREE FILE_LIST [--dry]

FILE_LIST names the files to treat, one path per line, relative to TREE.
With --dry nothing is written; the exit code is 1 when a file would change.

clang-format leaves the comment lines that CommentPragmas protects (list
items, hanging-indent continuations, column tables). This wraps those that
are over 80 columns with a hanging indent:
  - list item "// - text"        -> continuation under "text"
  - table row "//   KEY    text" -> continuation under "text" (after the last
    run of 3+ spaces)
  - indented  "//   text"        -> continuation under "text"
Lines already under the hang column that follow the long line are joined
into it first (they are its continuation). Words are never split; a line
that still does not fit (one long word) is counted and left.
"""

from __future__ import annotations

import os
import re
import sys

LIMIT = 80
_LIST = re.compile(r"^( +(?:[-*]|\d+[.)]) +)\S")
_GAP = re.compile(r"\S( {3,})(?=\S)")
_COMMENT = re.compile(r"^( *)//(.*)$")


def hang_of(text: str) -> int | None:
    """Returns the hanging-indent column of a comment's text, or None."""
    m = _LIST.match(text)
    if m:
        return len(m.group(1))
    gaps = list(_GAP.finditer(text))
    if gaps:
        return gaps[-1].end(1)
    lead = len(text) - len(text.lstrip(" "))
    if lead >= 2:
        return lead
    return None


def wrap_words(words: list[str], width: int) -> list[str]:
    """Fills words into lines of at most width characters (never splits)."""
    lines, cur = [], ""
    for w in words:
        if not cur:
            cur = w
        elif len(cur) + 1 + len(w) <= width:
            cur += " " + w
        else:
            lines.append(cur)
            cur = w
    if cur:
        lines.append(cur)
    return lines


def table_column(lines: list[str], i: int, ind: str) -> int | None:
    """Returns the most common description column of a comment block.

    Args:
      lines: The file's lines.
      i: A comment line of the block.
      ind: The block's indent (the text before "//").

    Returns:
      The column shared by at least two lines of the block, or None.
    """

    def same(k: int) -> bool:
        n = _COMMENT.match(lines[k])
        return bool(n and n.group(1) == ind)

    a = i
    while a > 0 and same(a - 1):
        a -= 1
    b = i
    while b + 1 < len(lines) and same(b + 1):
        b += 1
    cols: dict[int, int] = {}
    for k in range(a, b + 1):
        n = _COMMENT.match(lines[k])
        if n is None:
            continue
        t = n.group(2)
        g = list(_GAP.finditer(t))
        if g:
            cols[g[-1].end(1)] = cols.get(g[-1].end(1), 0) + 1
        else:
            lead = len(t) - len(t.lstrip(" "))
            if lead > 3 and t.strip():
                cols[lead] = cols.get(lead, 0) + 1
    if not cols:
        return None
    col, cnt = max(cols.items(), key=lambda x: x[1])
    return col if cnt >= 2 else None


def process(text: str, stats: dict[str, int]) -> str:
    """Wraps the long protected comment lines of one file's text."""
    lines = text.split("\n")
    out = []
    i = 0
    while i < len(lines):
        line = lines[i]
        m = _COMMENT.match(line)
        if not m or len(line) <= LIMIT:
            out.append(line)
            i += 1
            continue
        ind, body = m.group(1), m.group(2)
        prefix = ind + "//"
        hang = hang_of(body)
        split = hang
        lead = len(body) - len(body.lstrip(" "))
        if (
            hang is not None
            and not _LIST.match(body)
            and not _GAP.search(body.strip())
        ):
            # A table row whose key overran the column: continue under the
            # block's column, split at the last word start before it.
            col = table_column(lines, i, ind)
            if col and col > lead:
                starts = [
                    mm.start()
                    for mm in re.finditer(r"(?<= )\S", body)
                    if lead < mm.start() <= col
                ]
                if starts:
                    hang, split = col, starts[-1]
                    stats["table_rows"] += 1
        if hang is None or split is None or LIMIT - len(prefix) - hang < 24:
            stats["left_long"] += 1
            out.append(line)
            i += 1
            continue
        head, rest = body[:split], body[split:]
        words = rest.split()
        j = i + 1
        while j < len(lines):
            n = _COMMENT.match(lines[j])
            if not n or n.group(1) != ind:
                break
            t = n.group(2)
            lead = len(t) - len(t.lstrip(" "))
            if (
                lead != hang
                or not t.strip()
                or _LIST.match(t)
                or _GAP.search(t.strip())
            ):
                break
            words.extend(t.split())
            j += 1
        stats["joined"] += j - i - 1
        width = LIMIT - len(prefix) - hang
        first_width = LIMIT - len(prefix) - split
        wrapped = wrap_words(words, width)
        if first_width != width and len(wrapped) > 1:
            # The first line starts at split, not at hang: fill it again.
            first = wrap_words(words, first_width)[0]
            rest_words = words[len(first.split()) :]
            wrapped = [first] + wrap_words(rest_words, width)
        out.append(prefix + head + wrapped[0])
        out.extend(prefix + " " * hang + w for w in wrapped[1:])
        stats["wrapped"] += 1
        stats["still_long"] += sum(1 for w in wrapped if len(w) > width)
        i = j
    return "\n".join(out)


def main(argv: list[str]) -> int:
    """Treats the listed files; returns 1 when --dry finds work, else 0."""
    tree, file_list = argv[1], argv[2]
    dry = "--dry" in argv
    with open(file_list, encoding="utf-8") as f:
        files = [x.strip() for x in f if x.strip()]
    stats = {
        "wrapped": 0,
        "joined": 0,
        "table_rows": 0,
        "left_long": 0,
        "still_long": 0,
    }
    changed = 0
    for rel in files:
        path = os.path.join(tree, rel)
        with open(path, encoding="utf-8", newline="") as f:
            old = f.read()
        new = process(old, stats)
        if old != new:
            changed += 1
            if not dry:
                with open(path, "w", encoding="utf-8", newline="") as f:
                    f.write(new)
    print("files changed=%d %s" % (changed, stats))
    return 1 if (dry and changed) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

#!/usr/bin/env python3
"""Comment-only pass that runs before clang-format (tools/fmt/fmt.sh).

Usage: python -I tools/fmt/prep_comments.py TREE FILE_LIST [--dry]

FILE_LIST names the files to treat, one path per line, relative to TREE.
With --dry nothing is written; the exit code is 1 when a file would change.

1. One-line namespaces with a trailing comment
       namespace ww { void f(); }  // why
   become
       // why
       namespace ww { void f(); }
   (clang-format's FixNamespaceComments would otherwise replace "// why"
   with "// namespace ww").
2. Trailing // comments that do not fit in 80 columns are moved to their own
   line(s) above the code, at the code's indent. Aligned continuation comment
   lines below are joined into them (clang-format wraps them again). Never
   moved: comments on lines ending in a backslash, comments that start with
   'clang-format' or 'NOLINT', comments on preprocessor lines other than
   one-line #include / #define / #undef, comments on lines that start with
   'else' and do not end in '{' (above would put them between the if's body
   and its else; clang-format leaves them on the else's body).
   - #include / #define / #undef lines: an #include over 80 only because of
     its comment gets the comment above it (the include order does not
     change).
   - A case line with two or more labels gets its comment above the first
     label even when it fits (clang-format puts each label on its own line,
     which would leave the comment after "break;").
   - A "break;" / "return ...;" / "continue;" ending a short case body that
     clang-format split (at most 3 statements under its label) has its
     comment moved above the label (the case can then fit on one line).
   - The body of an unbraced if / for / while (the line above closes the
     control statement's parenthesis) and a "?" / ":" arm of a conditional
     expression get their comment above the start of the statement, not
     between the header and its body or between the arms.
   - When the place above is an own-line comment block with a line clang-
     format will have to break (over 80 columns), an empty "//" line
     separates the two, so clang-format's reflow cannot join the moved
     comment onto the paragraph above.
   For a line whose code starts with '}' or 'else' and ends with '{'
   (} else {, else if (...) {), the comment goes below, one level deeper.
   For a line that is only '}' / '};' the comment is kept.

Only comments move: the tokens of the code never change.
"""

from __future__ import annotations

import os
import re
import sys

LIMIT = 80

_NS_ONE = re.compile(r"^(\s*)namespace\b\s*(\w*)\s*\{(.*)\}\s*(//.*)$")
_PP_MOVABLE = re.compile(r"#\s*(include|define|undef)\b")
_CASE = re.compile(r"(case\b|default\s*:)")
_CONTROL = re.compile(r"(if|for|while|else\s+if)\s*\(")
_ENDER = re.compile(
    r"(break\s*;|continue\s*;|return\b.*;|\[\[fallthrough\]\];)$"
)


def split_trailing(line: str) -> tuple[str, str]:
    """Splits a line into its code and its trailing // comment.

    Args:
      line: One source line.

    Returns:
      (code, comment) with the comment starting at "//", or (line, "") when
      the line has no // comment outside string and character literals.
    """
    i, n = 0, len(line)
    while i < n:
        c = line[i]
        if c in "\"'":
            j = i + 1
            while j < n and line[j] != c:
                j += 2 if line[j] == "\\" else 1
            i = j + 1
            continue
        if line.startswith("//", i):
            return line[:i], line[i:]
        if line.startswith("/*", i):
            j = line.find("*/", i + 2)
            if j < 0:
                return line, ""
            i = j + 2
            continue
        i += 1
    return line, ""


def indent_of(s: str) -> int:
    """Returns the number of leading spaces of s."""
    return len(s) - len(s.lstrip(" "))


def strip_literals(s: str) -> str:
    """Returns s with every string and character literal emptied."""
    return re.sub(r'"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\'', '""', s)


def is_own_comment(line: str) -> bool:
    """Returns True for a line that holds only a // comment."""
    return line.strip().startswith("//")


def code_of(line: str) -> str:
    """Returns a line's code without its comment and literal contents."""
    return strip_literals(split_trailing(line)[0].strip())


def case_labels(stripped: str) -> int:
    """Returns how many case labels a line that starts with one holds."""
    body = strip_literals(stripped)
    if not _CASE.match(body):
        return 0
    return len(re.findall(r"\bcase\b|\bdefault\s*:", body))


def paren_head(out: list[str], p: int) -> int:
    """Returns the index of the line that opens the parenthesis line p closes.

    Args:
      out: The lines written so far.
      p: Index of a line that ends with ")".

    Returns:
      The index, or -1 when no such line is found.
    """
    depth = 0
    while p >= 0:
        line = out[p]
        if not is_own_comment(line):
            c = code_of(line)
            depth += c.count(")") - c.count("(")
            if depth <= 0:
                return p
        p -= 1
    return -1


def statement_start(out: list[str], cur_code: str) -> int:
    """Returns where a comment for the line about to be appended should go.

    Args:
      out: The lines written so far.
      cur_code: The code of the line about to be appended.

    Returns:
      len(out) (right above that line) unless the line is the body of an
      unbraced if / for / while (then: above the control statement, and above
      its own unbraced parent if it is one) or a ?: arm (then: above the line
      the conditional expression starts on).
    """
    k = len(out)
    cur = cur_code
    for _ in range(6):
        if k == 0:
            break
        prev = code_of(out[k - 1])
        if not prev or is_own_comment(out[k - 1]):
            break
        if cur.startswith(("?", ":")) and not prev.endswith((";", "{", "}")):
            k -= 1
            cur = prev
            continue
        if prev.endswith(")"):
            h = paren_head(out, k - 1)
            if h < 0:
                break
            head = code_of(out[h])
            if not _CONTROL.match(head) or head.startswith(("}", "else")):
                break
            k = h
            cur = head
            continue
        break
    return k


def case_label_above(out: list[str], ender: str) -> int:
    """Finds the case label whose short body the next line ends.

    Args:
      out: The lines written so far.
      ender: The code of the next line ("break;", "return x;", ...).

    Returns:
      The index of the label line when label and body would fit on one line
      without the comment, else -1.
    """
    k = len(out) - 1
    body = [ender]
    while k >= 0 and len(body) <= 3:
        line = out[k]
        if is_own_comment(line):
            return -1
        c = split_trailing(line)[0].strip()
        cl = strip_literals(c)
        if _CASE.match(cl):
            # The label line: only labels on it (the body is below).
            if not cl.endswith(":") or case_labels(cl) != 1:
                return -1
            joined = indent_of(line) + len(c) + sum(1 + len(b) for b in body)
            return k if joined <= LIMIT else -1
        if not cl.endswith(";") or "{" in cl or "}" in cl:
            return -1
        body.insert(0, c)
        k -= 1
    return -1


def needs_separator(out: list[str], k: int) -> bool:
    """Tells whether the comment block above index k has a line to break.

    Args:
      out: The lines written so far.
      k: Where a moved comment is about to be inserted.

    Returns:
      True when the own-line comment block right above k has a line
      clang-format will break (its reflow could join the moved comment).
    """
    j = k - 1
    while j >= 0 and is_own_comment(out[j]) and out[j].strip() != "//":
        if indent_of(out[j]) + len(out[j].strip()) > LIMIT:
            return True
        j -= 1
    return False


def process(text: str, stats: dict[str, int]) -> str:
    """Moves the comments of one file's text; counts what it did in stats."""
    lines = text.split("\n")
    out: list[str] = []
    i = 0
    in_block_comment = False
    while i < len(lines):
        line = lines[i]
        if in_block_comment:
            out.append(line)
            if "*/" in line:
                in_block_comment = False
            i += 1
            continue
        code, com = split_trailing(line)
        if "/*" in code and "*/" not in code[code.find("/*") :]:
            in_block_comment = True
            out.append(line)
            i += 1
            continue
        if not com or not code.strip():
            out.append(line)
            i += 1
            continue
        m = _NS_ONE.match(line)
        if m:
            ind = m.group(1)
            if out and is_own_comment(out[-1]):
                out.append(ind + "//")
            out.append(ind + com.rstrip())
            out.append(code.rstrip())
            stats["ns_one_liner"] += 1
            i += 1
            continue
        stripped = code.strip()
        is_pp = stripped.startswith("#")
        if (
            (is_pp and not _PP_MOVABLE.match(stripped))
            or code.rstrip().endswith("\\")
            or (is_pp and out and out[-1].rstrip().endswith("\\"))
            or re.match(r"//\s*(clang-format|NOLINT)", com)
            or (re.match(r"else\b", stripped) and not stripped.endswith("{"))
        ):
            out.append(line)
            i += 1
            continue
        # Continuation lines of the trailing comment: own-line comments whose
        # "//" sits in the same column.
        col = len(code)
        cont = []
        j = i + 1
        while j < len(lines):
            nxt = lines[j]
            if (
                nxt[:col].strip() == ""
                and nxt[col : col + 2] == "//"
                and len(nxt) > col + 2
            ):
                cont.append(nxt[col:].rstrip())
                j += 1
            else:
                break
        ind = indent_of(code)
        new_len = ind + len(stripped) + 2 + len(com.rstrip())
        multi_label = case_labels(stripped) >= 2
        label = -1
        if _ENDER.search(strip_literals(stripped)) and not _CASE.match(
            stripped
        ):
            label = case_label_above(out, stripped)
        if not cont and new_len <= LIMIT and not multi_label and label < 0:
            out.append(line)
            i += 1
            continue
        comment_lines = [com.rstrip()] + cont
        if cont:
            # Continuation lines are clang-format's own wrap of one comment:
            # join them, clang-format wraps them again.
            comment_lines = [
                "// " + " ".join(c.lstrip("/").strip() for c in comment_lines)
            ]
        if stripped.startswith("}") or re.match(r"else\b", stripped):
            if stripped.endswith("{"):
                out.append(code.rstrip())
                inner = " " * (ind + 4)
                out.extend(inner + c for c in comment_lines)
                stats["moved_below"] += 1
                i = j
                continue
            out.append(line)
            out.extend(lines[i + 1 : j])
            stats["kept_close_brace"] += 1
            i = j
            continue
        if label >= 0:
            k = label
            stats["case_body"] += 1
        elif is_pp:
            k = len(out)
        else:
            k = statement_start(out, strip_literals(stripped))
            if k < len(out):
                stats["above_statement"] += 1
        pad = " " * (indent_of(out[k]) if k < len(out) else ind)
        block = [pad + c for c in comment_lines]
        if k > 0 and needs_separator(out, k):
            block.insert(0, pad + "//")
            stats["separated"] += 1
        out[k:k] = block
        out.append(code.rstrip())
        stats["hoisted"] += 1
        stats["hoisted_with_cont"] += 1 if cont else 0
        stats["pp"] += 1 if is_pp else 0
        stats["case_labels"] += 1 if multi_label else 0
        i = j
    return "\n".join(out)


def main(argv: list[str]) -> int:
    """Treats the listed files; returns 1 when --dry finds work, else 0."""
    tree, file_list = argv[1], argv[2]
    dry = "--dry" in argv
    with open(file_list, encoding="utf-8") as f:
        files = [x.strip() for x in f if x.strip()]
    stats = {
        "ns_one_liner": 0,
        "hoisted": 0,
        "hoisted_with_cont": 0,
        "moved_below": 0,
        "kept_close_brace": 0,
        "pp": 0,
        "case_labels": 0,
        "case_body": 0,
        "above_statement": 0,
        "separated": 0,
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

#!/usr/bin/env python3
"""Rewrites #include lines in the vendored tww player code (mod/ww/tww) so it compiles inside
namespace ww: player-internal headers point at the vendored copies; every engine header is turned
into a comment, because mod/src/ww/compat/pre.hpp includes Dusklight's (TP's) versions at global
scope before the namespace opens. Idempotent."""
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "mod", "ww", "tww")
INC = re.compile(r'^(\s*)#include\s+"([^"]+)"(.*)$')


def rewrite(path):
    out = []
    changed = False
    for line in open(path, encoding="utf-8", newline="").read().splitlines(keepends=True):
        m = INC.match(line.rstrip("\r\n"))
        if not m:
            out.append(line)
            continue
        indent, inc, rest = m.groups()
        eol = "\r\n" if line.endswith("\r\n") else "\n"
        base = os.path.basename(inc)
        if inc.startswith("ww/"):
            out.append(line)
            continue
        if re.match(r"d/actor/d_a_player.*\.(h|inc)$", inc):
            sub = "src" if inc.endswith(".inc") else "include"
            new = '%s#include "ww/tww/%s/%s"%s' % (indent, sub, base, rest)
        elif inc.startswith("res/Object/"):
            new = '%s#include "ww/tww/include/%s"%s' % (indent, base, rest)
        else:
            new = '%s// [zeldamix] engine header, pre-included from TP: "%s"' % (indent, inc)
        out.append(new + eol)
        changed = True
    if changed:
        open(path, "w", encoding="utf-8", newline="").write("".join(out))
    return changed


n = 0
for d in ("src", "include"):
    for fn in sorted(os.listdir(os.path.join(ROOT, d))):
        if fn.endswith((".cpp", ".inc", ".h")) and rewrite(os.path.join(ROOT, d, fn)):
            n += 1
print("rewrote includes in %d files" % n)

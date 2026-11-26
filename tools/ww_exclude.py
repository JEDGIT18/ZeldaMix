#!/usr/bin/env python3
"""Compiles Wind Waker player subsystems that TP lacks out of the build.

Each excluded .inc is replaced (at the #include in d_a_player_main.cpp) by a
generated stub with the same daPy_lk_c member definitions returning neutral
values, so the rest of the player code and its proc tables still link. The
excluded procs are never entered in TP (their triggers - the ship, the Wind
Waker baton, bait - don't exist there). Idempotent.

  ww_exclude.py
"""

from __future__ import annotations

import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TWW = os.path.join(ROOT, "mod", "third_party", "tww", "src")
OUT = os.path.join(ROOT, "mod", "src", "ww_link", "player_unit", "excluded")

# Table literals kept whole, so pylint: disable=line-too-long
# file -> reason (also the excluded systems' rows in sheets/systems.json notes)
EXCLUDED = {
    "d_a_player_ship.inc": "riding the ship (no ship in TP)",
    "d_a_player_tact.inc": "the Wind Waker baton (not in TP)",
    "d_a_player_food.inc": "All-Purpose Bait / Hyoi Pear (not in TP)",
    "d_a_player_bottle.inc": "bottles: TP's own bottle code runs Link for these (handoff)",
    # Deferred to later stages (sheets/stages.json): compiled in when their
    # stage starts.
    "d_a_player_dproc.inc": "deferred: event/demo procs (events hand off to TP; stage handoff)",
    "d_a_player_vomit.inc": "deferred: being swallowed (Jabun/Big Octo) - not in TP",
}

DEF = re.compile(
    r"^((?:[A-Za-z_][\w:<>]*[\s\*&]+)+?)(daPy_\w+::~?\w+)\s*\(([^)]*)\)\s*(const)?\s*\{",
    re.M,
)
# static data members defined at file scope
# (e.g. "s16 daPy_dmEcallBack_c::m_timer;")
STATIC = re.compile(
    r"^([A-Za-z_][\w:<>\s\*]*?\s)(daPy_\w+::\w+)\s*(\[[^\]]*\])?\s*;\s*$", re.M
)
# pylint: enable=line-too-long


def neutral(ret: str) -> str:
    """Returns the body text for a stub returning a neutral `ret` value.

    Args:
      ret: The declared return type (may include static / inline).

    Returns:
      "" for void, else a " return ...;" statement: nullptr for pointers, 0
      for the known scalar types, {} for anything else.
    """
    ret_type = ret.replace("static", "").replace("inline", "").strip()
    if ret_type == "void":
        return ""
    if ret_type.endswith("*"):
        return " return nullptr;"
    if ret_type in (
        "BOOL",
        "bool",
        "int",
        "u8",
        "s8",
        "u16",
        "s16",
        "u32",
        "s32",
        "f32",
        "f64",
        "fpc_ProcID",
        "uint",
    ):
        return " return 0;"
    return " return {};"


def declared(member: str, header: str) -> bool:
    """Returns whether the header declares a function named like `member`.

    Args:
      member: A qualified name such as "daPy_lk_c::procShip"; only the part
        after the last "::" is looked for.
      header: The preprocessed text of d_a_player_main.h.
    """
    return (
        re.search(r"\b" + re.escape(member.split("::")[-1]) + r"\s*\(", header)
        is not None
    )


def ww_preprocess(src: str) -> str:
    """Keeps only the USA-release side of tww's VERSION conditionals.

    VERSION = VERSION_USA; a VERSION condition that cannot be evaluated counts
    as true. Inside a VERSION conditional, a nested #if (#ifdef, #ifndef)
    without VERSION counts as true: its #if, #else and #endif lines are
    dropped, its #else branch too. An #elif without VERSION is not recognised
    at all: its line stays in the text and its branch is kept like the one
    before it. Conditionals outside VERSION ones pass through unchanged.

    Args:
      src: C++ source text.

    Returns:
      The text without the inactive lines and without the VERSION
      conditionals' own #if / #elif / #else / #endif lines.
    """
    env = {
        "VERSION_DEMO": 0,
        "VERSION_JPN": 1,
        "VERSION_USA": 2,
        "VERSION_PAL": 3,
        "VERSION": 2,
    }
    out = []
    stack: list[tuple[bool, bool]] = []  # stack of (active, any_taken)
    for line in src.split("\n"):
        stripped = line.strip()
        match = re.match(r"#\s*(if|elif)\s+(.*VERSION.*)$", stripped)
        if match:
            expr = re.sub(
                r"\b(VERSION\w*)\b",
                lambda k: str(env.get(k.group(1), 0)),
                match.group(2),
            )
            expr = (
                expr.replace("&&", " and ")
                .replace("||", " or ")
                .replace("!", " not ")
                .replace("not =", "!=")
            )
            # tww's own #if VERSION lines only, turned into Python above; any
            # failure (e.g. a VERSION_SELECT macro) counts as true.
            try:
                val = bool(eval(expr, {}))  # pylint: disable=eval-used
            except Exception:  # pylint: disable=broad-exception-caught
                val = True
            if match.group(1) == "if":
                parent = all(a for a, _ in stack)
                stack.append((parent and val, val))
            else:
                _, taken = stack.pop()
                parent = all(a for a, _ in stack)
                stack.append((parent and val and not taken, taken or val))
            continue
        if re.match(r"#\s*if", stripped) and stack:
            stack.append((all(a for a, _ in stack), True))
            continue
        if re.match(r"#\s*else", stripped) and stack:
            _, taken = stack.pop()
            parent = all(a for a, _ in stack)
            stack.append((parent and not taken, True))
            continue
        if re.match(r"#\s*endif", stripped) and stack:
            stack.pop()
            continue
        if all(a for a, _ in stack):
            out.append(line)
    return "\n".join(out)


def stub(filename: str, header: str) -> str:
    """Returns the text of the generated stub for one excluded .inc file.

    Args:
      filename: The excluded file's name in tww's src (a key of EXCLUDED).
      header: The preprocessed text of d_a_player_main.h; only members it
        declares get a stub definition.
    """
    with open(os.path.join(TWW, filename), encoding="utf-8") as f:
        src = ww_preprocess(f.read())
    out = [
        "// Generated by tools/ww_exclude.py: stub for tww %s - %s."
        % (filename, EXCLUDED[filename]),
        "// These daPy_lk_c members exist so the player code and its proc tables link; TP never enters them.",  # C++ line kept whole, so pylint: disable=line-too-long
        "",
    ]
    seen = set()
    for match in DEF.finditer(src):
        ret, name, params, const = (
            match.group(1).strip(),
            match.group(2),
            match.group(3),
            match.group(4) or "",
        )
        sig = "%s %s(%s)%s" % (ret, name, params, " const" if const else "")
        if sig in seen or not declared(name, header):
            continue
        seen.add(sig)
        # drop default arguments (not allowed on out-of-class definitions
        # anyway)
        params_nodef = re.sub(r"\s*=\s*[^,]+", "", params)
        out.append(
            "%s %s(%s)%s {%s }"
            % (ret, name, params_nodef, " const" if const else "", neutral(ret))
        )
    for match in STATIC.finditer(src):
        if declared(match.group(2), header) or re.search(
            r"\b%s\s*;" % re.escape(match.group(2).split("::")[-1]), header
        ):
            out.append(
                "%s%s%s;"
                % (match.group(1), match.group(2), match.group(3) or "")
            )
    return "\n".join(out) + "\n"


def main() -> None:
    """Writes the stubs, points d_a_player_main.cpp at them; prints counts."""
    with open(
        os.path.join(
            ROOT, "mod", "third_party", "tww", "include", "d_a_player_main.h"
        ),
        encoding="utf-8",
    ) as f:
        header = ww_preprocess(f.read())
    os.makedirs(OUT, exist_ok=True)
    main_cpp = os.path.join(TWW, "d_a_player_main.cpp")
    with open(main_cpp, encoding="utf-8", newline="") as f:
        text = f.read()
    for filename, reason in EXCLUDED.items():
        with open(
            os.path.join(OUT, filename.replace(".inc", ".stub.inc")),
            "w",
            encoding="utf-8",
            newline="\n",
        ) as f:
            f.write(stub(filename, header))
        text = text.replace(
            '#include "third_party/tww/src/%s"' % filename,
            '#include "ww_link/player_unit/excluded/%s" // [zeldamix] %s'
            % (filename.replace(".inc", ".stub.inc"), reason),
        )
    # Subsystems taken off the list (their stage started) get tww's own file
    # back.
    restored = []
    for match in re.finditer(
        r'#include "ww_link/player_unit/excluded/(d_a_player_\w+)\.stub\.inc"[^\r\n]*',  # regex kept whole, so pylint: disable=line-too-long
        text,
    ):
        filename = match.group(1) + ".inc"
        if filename not in EXCLUDED:
            restored.append(
                (
                    match.group(0),
                    '#include "third_party/tww/src/%s"' % filename,
                    filename,
                )
            )
    for old, new, filename in restored:
        text = text.replace(old, new)
        stale = os.path.join(OUT, filename.replace(".inc", ".stub.inc"))
        if os.path.exists(stale):
            os.remove(stale)
    with open(main_cpp, "w", encoding="utf-8", newline="") as f:
        f.write(text)
    print(
        "excluded %d subsystems, restored %d: %s"
        % (len(EXCLUDED), len(restored), ", ".join(r[2] for r in restored))
    )


if __name__ == "__main__":
    main()

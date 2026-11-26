#!/usr/bin/env python3
"""Checks the design sheets and generates code from them.

The design sheets are the source of truth. This tool checks them and generates
code from them.

sheets.py preflight   overlay every sheet: unfilled cells and references
                      between sheets that don't resolve (blocking), and
                      references into the code (tww procs, Dusklight
                      functions, our converters) that don't exist yet:
                      blocking when the row is marked built/verified, listed
                      as not yet implemented when it is planned.
                      Exit code 1 when anything blocks.
sheets.py status      count rows per status (planned / built / verified) for
                      each sheet
sheets.py gen         write mod/src/generated/sheets.gen.h: one constexpr struct
                      per row
"""

from __future__ import annotations

import json
import os
import re
import sys
from typing import Any

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHEETS = os.path.join(ROOT, "sheets")
WORKSPACE = os.path.dirname(ROOT)
TWW = os.path.join(WORKSPACE, "tww")
DUSK = os.path.join(WORKSPACE, "dusklight")
MOD_SRC = os.path.join(ROOT, "mod", "src")
STATUSES = ("planned", "built", "verified")


def load() -> dict[str, dict[str, Any]]:
    """Reads every sheets/*.json file, in file name order.

    Returns:
      A dict mapping each sheet's "sheet" name to the sheet's parsed JSON.
    """
    out = {}
    for filename in sorted(os.listdir(SHEETS)):
        if filename.endswith(".json"):
            with open(os.path.join(SHEETS, filename), encoding="utf-8") as f:
                sheet = json.load(f)
            out[sheet["sheet"]] = sheet
    return out


def empty(value: Any) -> bool:
    """Returns whether a cell is unfilled: None or an empty str, list, dict."""
    return value is None or (
        isinstance(value, (str, list, dict)) and len(value) == 0
    )


def read_tree(root: str, exts: tuple[str, ...]) -> str:
    """Reads the source files under a folder into one text.

    Folders whose path contains a build, extern or .git folder name are
    skipped; so are files that cannot be opened.

    Args:
      root: The folder to walk.
      exts: The file name endings to read (e.g. (".cpp", ".inc")).

    Returns:
      The files' texts joined with newlines, in os.walk order.
    """
    text = []
    for dirpath, _, filenames in os.walk(root):
        if (
            os.sep + "build" in dirpath
            or os.sep + "extern" in dirpath
            or os.sep + ".git" in dirpath
        ):
            continue
        for filename in filenames:
            if filename.endswith(exts):
                try:
                    with open(
                        os.path.join(dirpath, filename),
                        encoding="utf-8",
                        errors="replace",
                    ) as f:
                        text.append(f.read())
                except OSError:
                    pass
    return "\n".join(text)


def preflight(sheets: dict[str, dict[str, Any]]) -> tuple[list[str], list[str]]:
    """Checks the sheets against each other and against the code.

    Args:
      sheets: The sheets as load() returns them.

    Returns:
      A tuple (problems, unimplemented): the blocking problems, and the code
      references of planned rows that don't exist yet; one message each.
    """
    problems = []
    ids = {
        name: {r["id"] for r in sheet["rows"] if "id" in r}
        for name, sheet in sheets.items()
    }

    # 1. Every row x column crossing is filled, and status is a known value.
    for name, sheet in sheets.items():
        for i, row in enumerate(sheet["rows"]):
            rid = row.get("id", "#%d" % i)
            for col in sheet["columns"]:
                if col not in row or empty(row[col]):
                    problems.append(
                        "%s/%s: unfilled cell '%s'" % (name, rid, col)
                    )
            if row.get("status") not in STATUSES:
                problems.append(
                    "%s/%s: status '%s' not one of %s"
                    % (name, rid, row.get("status"), STATUSES)
                )
            for col in row:
                if col not in sheet["columns"]:
                    problems.append(
                        "%s/%s: column '%s' not declared in the sheet"
                        % (name, rid, col)
                    )

    # 2. References between sheets.
    def ref(
        name: str,
        row: dict[str, Any],
        col: str,
        target: str,
        many: bool = False,
    ) -> None:
        """Adds a problem for each value of row[col] that is no id in target."""
        vals = row.get(col)
        if vals is None:
            return
        for v in (vals if many else [vals]):
            if v not in ids.get(target, ()):
                problems.append(
                    "%s/%s: %s '%s' is not a row in %s"
                    % (name, row.get("id"), col, v, target)
                )

    for sheet_name, col, target, many in [
        ("systems", "stage", "stages", False),
        ("systems", "hooks", "hooks", True),
        ("assets", "stage", "stages", False),
        ("moves", "stage", "stages", False),
        ("items", "stage", "stages", False),
        ("handoffs", "hook", "hooks", False),
    ]:
        for row in sheets.get(sheet_name, {}).get("rows", []):
            ref(sheet_name, row, col, target, many)

    # 3. References into the code.
    unimplemented = []
    for row, msg in code_refs(sheets):
        if row.get("status") in ("built", "verified"):
            problems.append(msg + " (row is marked %s)" % row["status"])
        else:
            unimplemented.append(msg)

    for row in sheets.get("symbols", {}).get("rows", []):
        if row.get("renamed_to") and row["renamed_to"] == row.get("name"):
            problems.append(
                "symbols/%s: renamed_to equals the original name"
                % row.get("id")
            )
    return problems, unimplemented


def code_refs(
    sheets: dict[str, dict[str, Any]],
) -> list[tuple[dict[str, Any], str]]:
    """Finds the code that rows point at and that doesn't exist yet.

    Reads tww's actor sources (the moves' and items' daPy_lk_c procs),
    Dusklight's sources (the hooks' host functions) and mod/src (the assets'
    parsers).

    Args:
      sheets: The sheets as load() returns them.

    Returns:
      A list of (row, message) tuples, one per missing piece of code.
    """
    refs = []
    tww_src = read_tree(
        os.path.join(TWW, "src", "d", "actor"), (".cpp", ".inc")
    )
    for row in sheets.get("moves", {}).get("rows", []):
        for proc in re.split(r"[ ,]+", row.get("ww_proc", "")):
            if proc.startswith("proc") and not re.search(
                r"daPy_lk_c::%s(_init)?\(" % re.escape(proc), tww_src
            ):
                refs.append(
                    (
                        row,
                        "moves/%s: tww has no daPy_lk_c::%s"
                        % (row["id"], proc),
                    )
                )
    for row in sheets.get("items", {}).get("rows", []):
        for proc in re.split(r"[ ,]+", row.get("ww_procs", "")):
            if proc.startswith("proc") and not re.search(
                r"daPy_lk_c::%s(_init)?\(" % re.escape(proc), tww_src
            ):
                refs.append(
                    (
                        row,
                        "items/%s: tww has no daPy_lk_c::%s"
                        % (row["id"], proc),
                    )
                )

    dusk_src = read_tree(os.path.join(DUSK, "src"), (".cpp", ".inc"))
    for row in sheets.get("hooks", {}).get("rows", []):
        host = row.get("host_function", "")
        match = re.match(r"(\w+::\w+|\w+)", host)
        if row.get("kind") in ("pre", "post", "replace") and match:
            name = match.group(1)
            pat = r"\b%s\s*\(" % re.escape(name)
            if not re.search(pat, dusk_src):
                refs.append(
                    (
                        row,
                        "hooks/%s: Dusklight has no function %s"
                        % (row["id"], name),
                    )
                )

    # ".gen.inc": the generated fragments were read as headers before they
    # took the fragment name; the scan stays the same set of files.
    mod_src = (
        read_tree(MOD_SRC, (".cc", ".h", ".gen.inc"))
        if os.path.isdir(MOD_SRC)
        else ""
    )
    for row in sheets.get("assets", {}).get("rows", []):
        parser = row.get("parser", "")
        if parser and not re.search(r"\b%s\s*\(" % re.escape(parser), mod_src):
            refs.append(
                (
                    row,
                    "assets/%s: parser %s() is not implemented in mod/src"
                    % (row["id"], parser),
                )
            )
    return refs


def status(sheets: dict[str, dict[str, Any]]) -> None:
    """Prints each sheet's row count and its rows per status."""
    for name, sheet in sheets.items():
        counts = {k: 0 for k in STATUSES}
        for row in sheet["rows"]:
            counts[row.get("status")] = counts.get(row.get("status"), 0) + 1
        print(
            "%-10s %3d rows  %s"
            % (
                name,
                len(sheet["rows"]),
                "  ".join("%s=%d" % kv for kv in counts.items()),
            )
        )


def cstr(value: Any) -> str:
    """Returns a cell as a C++ string literal (lists and dicts as JSON)."""
    if isinstance(value, (list, dict)):
        value = json.dumps(value, separators=(",", ":"))
    return '"' + str(value).replace("\\", "\\\\").replace('"', '\\"') + '"'


def ident(text: str) -> str:
    """Returns text with every non-word character replaced by "_"."""
    return re.sub(r"\W", "_", text)


def gen(sheets: dict[str, dict[str, Any]]) -> None:
    """Writes the generated headers for all sheets.

    Sheets without engine enumerators (no "_enum" column) go to
    sheets.gen.h; each other sheet gets its own sheet_<name>.gen.h.

    Args:
      sheets: The sheets as load() returns them.
    """
    plain = {
        n: s
        for n, s in sheets.items()
        if not any(c.endswith("_enum") for c in s["columns"])
    }
    engine = {n: s for n, s in sheets.items() if n not in plain}
    gen_file(plain, "sheets.gen.h", [])
    for name, sheet in engine.items():
        # sheets naming engine enumerators: include only where the engine
        # headers are included
        gen_file({name: sheet}, "sheet_%s.gen.h" % name, [])


def guard_name(filename: str) -> str:
    """Returns the #define guard of mod/src/generated/<filename>.

    Google C++ style: ZELDAMIX_<PATH>_<FILE>_H_, the path taken from
    mod/src, suffix _H_ whatever the extension.

    Args:
      filename: The header's file name in mod/src/generated.

    Returns:
      The guard name, for example ZELDAMIX_GENERATED_SHEETS_GEN_H_.
    """
    stem = re.sub(r"\.(hpp|h)$", "", filename)
    return "ZELDAMIX_GENERATED_%s_H_" % re.sub(r"\W", "_", stem).upper()


def gen_file(
    sheets: dict[str, dict[str, Any]], filename: str, includes: list[str]
) -> None:
    """Writes one generated header and prints its path.

    The file is rewritten only when its text changes.

    Args:
      sheets: The sheets for this header, as load() returns them.
      filename: The header's file name in mod/src/generated.
      includes: Header names for #include lines at the top.
    """
    # Generated C++ lines kept whole, so pylint: disable=line-too-long
    out = (
        [
            "// Generated by tools/sheets.py gen from sheets/*.json. Do not edit: change the sheet.",
            "#ifndef " + guard_name(filename),
            "#define " + guard_name(filename),
            "#include <cstdint>",
        ]
        + ['#include "%s"' % i for i in includes]
        + ["", "namespace zm::sheets {", ""]
    )
    # pylint: enable=line-too-long
    for name, sheet in sheets.items():
        row_type = "%sRow" % "".join(p.capitalize() for p in name.split("_"))
        cols = list(sheet["columns"])
        out.append("struct %s {" % row_type)
        for col in cols:
            sample = next((r[col] for r in sheet["rows"] if col in r), "")
            if col.endswith("_enum"):
                # emitted as the engine's own enumerator (resolved by the
                # compiler)
                ctype = "int"
            elif isinstance(sample, float) or (
                isinstance(sample, int)
                and not isinstance(sample, bool)
                and col != "id"
            ):
                ctype = "double"
            else:
                ctype = "const char*"
            out.append("    %s %s;" % (ctype, ident(col)))
        out.append("};")
        out.append("")
        for row in sheet["rows"]:
            vals = []
            for col in cols:
                sample = next((r[col] for r in sheet["rows"] if col in r), "")
                value = row.get(col, "")
                if col.endswith("_enum"):
                    vals.append(str(value))
                elif (
                    isinstance(sample, (int, float))
                    and not isinstance(sample, bool)
                    and col != "id"
                    and isinstance(value, (int, float))
                ):
                    vals.append(repr(float(value)))
                elif isinstance(sample, (int, float)) and col != "id":
                    vals.append("0.0")
                else:
                    vals.append(cstr(value))
            out.append(
                "inline constexpr %s k%s_%s{%s};"
                % (
                    row_type,
                    ident(name.capitalize()),
                    ident(str(row.get("id"))),
                    ", ".join(vals),
                )
            )
        out.append(
            "inline constexpr const %s* k%sAll[] = {%s};"
            % (
                row_type,
                ident(name.capitalize()),
                ", ".join(
                    "&k%s_%s"
                    % (ident(name.capitalize()), ident(str(r.get("id"))))
                    for r in sheet["rows"]
                ),
            )
        )
        out.append("")
    out.append("}  // namespace zm::sheets")
    out.append("")
    out.append("#endif  // " + guard_name(filename))
    dst = os.path.join(MOD_SRC, "generated", filename)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    text = "\n".join(out) + "\n"
    old = ""
    if os.path.exists(dst):
        # Universal newlines on purpose: a CRLF copy of the same text compares
        # equal and is left as it is.
        with open(dst, encoding="utf-8") as f:
            old = f.read()
    if old != text:
        with open(dst, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print("wrote %s" % dst)


def main() -> None:
    """Runs the command named on the command line (default: preflight).

    preflight exits with code 1 when anything blocks; an unknown command does
    nothing.
    """
    cmd = sys.argv[1] if len(sys.argv) > 1 else "preflight"
    sheets = load()
    if cmd == "preflight":
        problems, unimplemented = preflight(sheets)
        for p in unimplemented:
            print("  . not yet implemented (planned row): " + p)
        for p in problems:
            print("  X " + p)
        print(
            "preflight: %d blocking, %d planned-but-unimplemented"
            % (len(problems), len(unimplemented))
        )
        status(sheets)
        sys.exit(1 if problems else 0)
    elif cmd == "status":
        status(sheets)
    elif cmd == "gen":
        gen(sheets)


if __name__ == "__main__":
    main()

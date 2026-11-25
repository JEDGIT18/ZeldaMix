#!/usr/bin/env python3
"""The design sheets are the source of truth. This tool checks them and generates code from them.

sheets.py preflight   overlay every sheet: unfilled cells and references between sheets that don't
                      resolve (blocking), and references into the code (tww procs, Dusklight
                      functions, our converters) that don't exist yet: blocking when the row is
                      marked built/verified, listed as not yet implemented when it is planned.
                      Exit code 1 when anything blocks.
sheets.py status      count rows per status (planned / built / verified) for each sheet
sheets.py gen         write mod/src/gen/sheets.gen.hpp: one constexpr struct per row
"""

import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHEETS = os.path.join(ROOT, "sheets")
WORKSPACE = os.path.dirname(ROOT)
TWW = os.path.join(WORKSPACE, "tww")
DUSK = os.path.join(WORKSPACE, "dusklight")
MOD_SRC = os.path.join(ROOT, "mod", "src")
STATUSES = ("planned", "built", "verified")


def load():
    out = {}
    for fn in sorted(os.listdir(SHEETS)):
        if fn.endswith(".json"):
            with open(os.path.join(SHEETS, fn), encoding="utf-8") as f:
                s = json.load(f)
            out[s["sheet"]] = s
    return out


def empty(v):
    return v is None or (isinstance(v, (str, list, dict)) and len(v) == 0)


def read_tree(root, exts):
    text = []
    for dp, _d, files in os.walk(root):
        if (
            os.sep + "build" in dp
            or os.sep + "extern" in dp
            or os.sep + ".git" in dp
        ):
            continue
        for fn in files:
            if fn.endswith(exts):
                try:
                    with open(
                        os.path.join(dp, fn), encoding="utf-8", errors="replace"
                    ) as f:
                        text.append(f.read())
                except OSError:
                    pass
    return "\n".join(text)


def preflight(sheets):
    problems = []
    ids = {
        name: {r["id"] for r in s["rows"] if "id" in r}
        for name, s in sheets.items()
    }

    # 1. Every row x column crossing is filled, and status is a known value.
    for name, s in sheets.items():
        for i, row in enumerate(s["rows"]):
            rid = row.get("id", "#%d" % i)
            for col in s["columns"]:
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
                if col not in s["columns"]:
                    problems.append(
                        "%s/%s: column '%s' not declared in the sheet"
                        % (name, rid, col)
                    )

    # 2. References between sheets.
    def ref(name, row, col, target, many=False):
        vals = row.get(col)
        if vals is None:
            return
        for v in (vals if many else [vals]):
            if v not in ids.get(target, ()):
                problems.append(
                    "%s/%s: %s '%s' is not a row in %s"
                    % (name, row.get("id"), col, v, target)
                )

    for sheet, col, target, many in [
        ("systems", "stage", "stages", False),
        ("systems", "hooks", "hooks", True),
        ("assets", "stage", "stages", False),
        ("moves", "stage", "stages", False),
        ("items", "stage", "stages", False),
        ("handoffs", "hook", "hooks", False),
    ]:
        for row in sheets.get(sheet, {}).get("rows", []):
            ref(sheet, row, col, target, many)

    # 3. References into the code.
    code_refs = (
        []
    )  # (row, message): code a row points at that doesn't exist yet

    tww_src = read_tree(
        os.path.join(TWW, "src", "d", "actor"), (".cpp", ".inc")
    )
    for row in sheets.get("moves", {}).get("rows", []):
        for proc in re.split(r"[ ,]+", row.get("ww_proc", "")):
            if proc.startswith("proc") and not re.search(
                r"daPy_lk_c::%s(_init)?\(" % re.escape(proc), tww_src
            ):
                code_refs.append(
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
                code_refs.append(
                    (
                        row,
                        "items/%s: tww has no daPy_lk_c::%s"
                        % (row["id"], proc),
                    )
                )

    dusk_src = read_tree(os.path.join(DUSK, "src"), (".cpp", ".inc"))
    for row in sheets.get("hooks", {}).get("rows", []):
        fn = row.get("host_function", "")
        m = re.match(r"(\w+::\w+|\w+)", fn)
        if row.get("kind") in ("pre", "post", "replace") and m:
            name = m.group(1)
            pat = r"\b%s\s*\(" % re.escape(name)
            if not re.search(pat, dusk_src):
                code_refs.append(
                    (
                        row,
                        "hooks/%s: Dusklight has no function %s"
                        % (row["id"], name),
                    )
                )

    mod_src = (
        read_tree(MOD_SRC, (".cpp", ".hpp", ".h"))
        if os.path.isdir(MOD_SRC)
        else ""
    )
    for row in sheets.get("assets", {}).get("rows", []):
        p = row.get("parser", "")
        if p and not re.search(r"\b%s\s*\(" % re.escape(p), mod_src):
            code_refs.append(
                (
                    row,
                    "assets/%s: parser %s() is not implemented in mod/src"
                    % (row["id"], p),
                )
            )

    unimplemented = []
    for row, msg in code_refs:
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


def status(sheets):
    for name, s in sheets.items():
        counts = {k: 0 for k in STATUSES}
        for row in s["rows"]:
            counts[row.get("status")] = counts.get(row.get("status"), 0) + 1
        print(
            "%-10s %3d rows  %s"
            % (
                name,
                len(s["rows"]),
                "  ".join("%s=%d" % kv for kv in counts.items()),
            )
        )


def cstr(v):
    if isinstance(v, (list, dict)):
        v = json.dumps(v, separators=(",", ":"))
    return '"' + str(v).replace("\\", "\\\\").replace('"', '\\"') + '"'


def ident(s):
    return re.sub(r"\W", "_", s)


def gen(sheets):
    plain = {
        n: s
        for n, s in sheets.items()
        if not any(c.endswith("_enum") for c in s["columns"])
    }
    engine = {n: s for n, s in sheets.items() if n not in plain}
    gen_file(plain, "sheets.gen.hpp", [])
    for n, s in engine.items():
        # sheets naming engine enumerators: include only where the engine headers are included
        gen_file({n: s}, "sheet_%s.gen.hpp" % n, [])


def gen_file(sheets, filename, includes):
    out = (
        [
            "// Generated by tools/sheets.py gen from sheets/*.json. Do not edit: change the sheet.",
            "#pragma once",
            "#include <cstdint>",
        ]
        + ['#include "%s"' % i for i in includes]
        + ["", "namespace zm::sheets {", ""]
    )
    for name, s in sheets.items():
        T = "%sRow" % "".join(p.capitalize() for p in name.split("_"))
        cols = [c for c in s["columns"]]
        out.append("struct %s {" % T)
        for c in cols:
            sample = next((r[c] for r in s["rows"] if c in r), "")
            if c.endswith("_enum"):
                ctype = "int"  # emitted as the engine's own enumerator (resolved by the compiler)
            elif isinstance(sample, float) or (
                isinstance(sample, int)
                and not isinstance(sample, bool)
                and c != "id"
            ):
                ctype = "double"
            else:
                ctype = "const char*"
            out.append("    %s %s;" % (ctype, ident(c)))
        out.append("};")
        out.append("")
        for row in s["rows"]:
            vals = []
            for c in cols:
                sample = next((r[c] for r in s["rows"] if c in r), "")
                v = row.get(c, "")
                if c.endswith("_enum"):
                    vals.append(str(v))
                elif (
                    isinstance(sample, (int, float))
                    and not isinstance(sample, bool)
                    and c != "id"
                    and isinstance(v, (int, float))
                ):
                    vals.append(repr(float(v)))
                elif isinstance(sample, (int, float)) and c != "id":
                    vals.append("0.0")
                else:
                    vals.append(cstr(v))
            out.append(
                "inline constexpr %s k%s_%s{%s};"
                % (
                    T,
                    ident(name.capitalize()),
                    ident(str(row.get("id"))),
                    ", ".join(vals),
                )
            )
        out.append(
            "inline constexpr const %s* k%sAll[] = {%s};"
            % (
                T,
                ident(name.capitalize()),
                ", ".join(
                    "&k%s_%s"
                    % (ident(name.capitalize()), ident(str(r.get("id"))))
                    for r in s["rows"]
                ),
            )
        )
        out.append("")
    out.append("}  // namespace zm::sheets")
    dst = os.path.join(MOD_SRC, "gen", filename)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    text = "\n".join(out) + "\n"
    old = open(dst, encoding="utf-8").read() if os.path.exists(dst) else ""
    if old != text:
        with open(dst, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print("wrote %s" % dst)


def main():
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

#!/usr/bin/env python3
"""Source-level adaptations of the vendored tww player code (mod/ww/tww) to Dusklight's (TP's)
engine, where a compat definition in mod/src/ww/compat can't do it (member names of TP classes,
forward declarations that would hide TP classes). Each rule is a regex with the reason; the script
is idempotent and the result is committed, so `git log -p mod/ww/tww` shows every change.
"""
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "mod", "ww", "tww")

RULES = [
    # TP's dKy_tevstr_c names the same fields differently (d_kankyo_tev_str.h).
    (r"tevStr\.mColorK0\b", "tevStr.TevKColor", "dKy_tevstr_c: WW mColorK0 = TP TevKColor"),
    (r"tevStr\.mColorC0\b", "tevStr.TevColor", "dKy_tevstr_c: WW mColorC0 = TP TevColor"),
    (r"tevStr\.mFogColor\b", "tevStr.FogCol", "dKy_tevstr_c: WW mFogColor = TP FogCol"),
    (r"tevStr\.mRoomNo\b", "tevStr.room_no", "dKy_tevstr_c: WW mRoomNo = TP room_no"),
    (r"tevStr\.mEnvrIdxOverride\b", "tevStr.YukaCol", "dKy_tevstr_c: WW mEnvrIdxOverride = TP YukaCol (floor poly color)"),
    # 64-bit: tww passes Link's `this` through 32-bit integers (GameCube pointers are 32-bit).
    (r"\(u32 i_userArea", "(uintptr_t i_userArea", "joint callbacks carry a pointer: uintptr_t on PC"),
    (r"daPy_jointAfterCallback\(u32 userArea", "daPy_jointAfterCallback(uintptr_t userArea", "joint callbacks carry a pointer: uintptr_t on PC"),
    (r"u32 buffer_start = reinterpret_cast<u32>\(", "uintptr_t buffer_start = reinterpret_cast<uintptr_t>(", "heap pointer arithmetic: uintptr_t on PC"),
    (r"buffer_start = reinterpret_cast<u32>\(", "buffer_start = reinterpret_cast<uintptr_t>(", "heap pointer arithmetic: uintptr_t on PC"),
    (r"reinterpret_cast<void\*>\(reinterpret_cast<u32>\(tmp_img\)", "reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(tmp_img)", "texture pointer arithmetic: uintptr_t on PC"),
    # TP defines mDoExt_MtxCalcOldFrame; a forward declaration inside namespace ww would hide it.
    (r"^class mDoExt_MtxCalcOldFrame;\s*$", "// [zeldamix] uses TP's mDoExt_MtxCalcOldFrame", "TP has this class"),
]


def main():
    total = 0
    for d in ("src", "include"):
        for fn in sorted(os.listdir(os.path.join(ROOT, d))):
            if not fn.endswith((".cpp", ".inc", ".h")):
                continue
            path = os.path.join(ROOT, d, fn)
            text = open(path, encoding="utf-8", newline="").read()
            new = text
            for pat, rep, _why in RULES:
                new = re.sub(pat, rep, new, flags=re.M)
            if new != text:
                open(path, "w", encoding="utf-8", newline="").write(new)
                total += 1
    print("patched %d files" % total)


if __name__ == "__main__":
    main()

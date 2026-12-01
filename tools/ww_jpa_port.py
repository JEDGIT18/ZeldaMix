#!/usr/bin/env python3
"""Adapts the vendored tww particle runtime (JPA1) to Dusklight (TP) on PC.

The runtime is mod/third_party/tww/{include,src}/JParticle and d_particle; it is
adapted to Dusklight (TP) on PC, inside namespace ww. Run after
tools/ww_includes.py. Idempotent; the result is committed, so
`git log -p -- mod/ww/tww mod/third_party/tww` shows every change (the tree
was mod/ww/tww before the folder rename).

1. Endianness: the *Data structs overlay .jpc file bytes, which stay
   big-endian. Their multi-byte fields become Dusklight's BE(T)
   (helpers/endian.h), the way Dusklight adapts TP's own JParticle.
2. Source rules: each (file glob, regex, replacement, reason).

  ww_jpa_port.py
"""

from __future__ import annotations

import glob
import os
import re

ROOT = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
    "mod",
    "third_party",
    "tww",
)
JPA_H = os.path.join("include", "JParticle")

# The tables below keep their long regex and replacement literals whole
# (pyguide 3.2: a formatter cannot shorten them).
# pylint: disable=line-too-long

# ---- 1. big-endian file-data structs ----
BE_STRUCTS = {
    "JPABaseShape.h": "JPABaseShapeData",
    "JPADynamicsBlock.h": "JPADynamicsBlockData",
    "JPAExTexShape.h": "JPAExTexShapeData",
    "JPAExtraShape.h": "JPAExtraShapeData",
    "JPAFieldBlock.h": "JPAFieldBlockData",
    "JPASweepShape.h": "JPASweepShapeData",
}
FIELD = re.compile(
    r"^(\s*/\* 0x[0-9A-Fa-f]+ \*/\s*)(u16|s16|u32|s32|f32)(\s+\w+(\[\w+\])?;.*)$"
)
# pylint: enable=line-too-long


def be_struct(text: str, struct: str) -> str:
    """Makes the multi-byte fields of one file-data struct big-endian.

    Inside `struct <struct> {` up to the first line starting with "}", every
    commented-offset u16/s16/u32/s32/f32 field becomes BE(T), TVec3<f32|s16>
    becomes TVec3<BE(T)> and Mtx23 becomes BE(Mtx23). Line endings are kept.

    Args:
      text: The header's text (read with newline="").
      struct: The struct's name.

    Returns:
      The changed text.
    """
    out = []
    inside = False
    for line in text.splitlines(keepends=True):
        body = line.rstrip("\r\n")
        eol = line[len(body) :]
        if re.match(r"^struct %s\s*\{" % struct, body):
            inside = True
        elif inside and body.startswith("}"):
            inside = False
        elif inside:
            match = FIELD.match(body)
            if match:
                body = "%sBE(%s)%s" % (
                    match.group(1),
                    match.group(2),
                    match.group(3),
                )
            body = re.sub(
                r"JGeometry::TVec3<(f32|s16)>",
                r"JGeometry::TVec3<BE(\1)>",
                body,
            )
            body = re.sub(r"(\*/\s*)Mtx23 ", r"\1BE(Mtx23) ", body)
        out.append(body + eol)
    return "".join(out)


# Rule literals kept whole, so pylint: disable=line-too-long

# ---- 2. source rules ----
BE = "// [zeldamix] big-endian file data"
RULES = [
    # file data read through raw pointers: big-endian
    (
        JPA_H + "/JPABaseShape.h",
        r"^(\s*)s16 m00;(?=\r?$)",
        r"\1BE(s16) m00;  " + BE,
        "color key frame",
    ),
    (
        JPA_H + "/JPAKeyBlock.h",
        r"const f32\* getKeyDataPtr\(\)",
        "const BE(f32)* getKeyDataPtr()",
        "key data",
    ),
    (
        JPA_H + "/JPAKeyBlock.h",
        r"/\* 0x08 \*/ const f32\* mpKeyData;(?=\r?$)",
        "/* 0x08 */ const BE(f32)* mpKeyData;  " + BE,
        "key data",
    ),
    (
        "src/JParticle/JPAKeyBlock.cpp",
        r"reinterpret_cast<const f32\*>\(data\+0x20\)",
        "reinterpret_cast<const BE(f32)*>(data+0x20)",
        "key data",
    ),
    (
        JPA_H + "/JPAMath.h",
        r"f32 JPAGetKeyFrameValue\(f32, u16, const f32\*\);",
        "f32 JPAGetKeyFrameValue(f32, u16, const BE(f32)*);",
        "key data",
    ),
    (
        "src/JParticle/JPAMath.cpp",
        r"u16 frameNum, const f32\* pFrames\)",
        "u16 frameNum, const BE(f32)* pFrames)",
        "key data",
    ),
    (
        "src/JParticle/JPAEmitter.cpp",
        r"const f32\* dataPtr = key->getKeyDataPtr\(\);",
        "const BE(f32)* dataPtr = key->getKeyDataPtr();",
        "key data",
    ),
    (
        JPA_H + "/JPAEmitter.h",
        r"(?<!BE\()u16 \* getTextureDataBase\(\)",
        "BE(u16) * getTextureDataBase()",
        "texture index table",
    ),
    (
        JPA_H + "/JPAEmitter.h",
        r"/\* 0x1C \*/ u16 \* texDataBase;(?=\r?$)",
        "/* 0x1C */ BE(u16) * texDataBase;  " + BE,
        "texture index table",
    ),
    (
        JPA_H + "/JPADrawVisitor.h",
        r"/\* 0x20 \*/ u16\* pTexIdx;(?=\r?$)",
        "/* 0x20 */ BE(u16)* pTexIdx;  " + BE,
        "texture index table",
    ),
    (
        "src/JParticle/JPAEmitterLoader.cpp",
        r"texDataBase = \(u16\*\)&block->blockData;",
        "texDataBase = (BE(u16)*)&block->blockData;",
        "texture index table",
    ),
    (
        "src/JParticle/JPAEmitterLoader.cpp",
        r"/\* 0x(00|04) \*/ u32 (magic|version|type|size);",
        r"/* 0x\1 */ BE(u32) \2;",
        "jpc headers",
    ),
    (
        "src/JParticle/JPAEmitterLoader.cpp",
        r"/\* 0x0C \*/ u32 blockNum;",
        "/* 0x0C */ BE(u32) blockNum;",
        "jpc headers",
    ),
    (
        "src/JParticle/JPAEmitterLoader.cpp",
        r"/\* 0x(08|0A) \*/ u16 (emtrResNum|texResNum);",
        r"/* 0x\1 */ BE(u16) \2;",
        "jpc headers",
    ),
    (
        "src/JParticle/JPAEmitterLoader.cpp",
        r"/\* 0x18 \*/ u16 resID;",
        "/* 0x18 */ BE(u16) resID;",
        "jpc headers",
    ),
    (
        JPA_H + "/JPAExTexShape.h",
        r"virtual const Mtx23\* getIndTexMtx\(\) \{ return &mpData->mIndTexMtx; \}",
        "virtual const Mtx23* getIndTexMtx() { mpData->mIndTexMtx.to_host(mHostIndTexMtx); return &mHostIndTexMtx; }  "
        + BE,
        "indirect matrix",
    ),
    (
        JPA_H + "/JPAExTexShape.h",
        r"(/\* 0x04 \*/ const JPAExTexShapeData\* mpData;)(\r?\n)(?!    Mtx23 mHostIndTexMtx)",
        r"\1\2    Mtx23 mHostIndTexMtx;  // [zeldamix]\2",
        "indirect matrix",
    ),
    (
        JPA_H + "/JPAFieldBlock.h",
        r"\{ out = mpData->m(Pos|Dir); \};",
        r"{ out.set(mpData->m\1.x, mpData->m\1.y, mpData->m\1.z); };  " + BE,
        "field vectors",
    ),
    # Engine types: a forward declaration inside namespace ww would declare an
    # empty ww:: twin of TP's class (pre-included at global scope).
    (
        JPA_H + "/*.h",
        r"^(class|struct) (JKRHeap|JKRSolidHeap|ResTIMG|J3DModelData|JUTTexture);(?=\r?$)",
        r"// [zeldamix] TP's \2",
        "engine type",
    ),
    (
        "include/d_particle.h",
        r"^(class|struct) (JKRHeap|JKRSolidHeap|ResTIMG|J3DModelData|JUTTexture|mDoDvdThd_toMainRam_c|dKy_tevstr_c|cBgS_PolyInfo|csXyz);(?=\r?$)",
        r"// [zeldamix] TP's \2",
        "engine type",
    ),
    # TP's JMath::TRandom_fast_ has no get_bit16 (WW: get() >> 16)
    (
        JPA_H + "/JPAEmitter.h",
        r"mRandomSeed\.get_bit16\(\)",
        "s16(mRandomSeed.get_bit32() >> 16) /* [zeldamix] TP JMath */",
        "TP JMath",
    ),
    # TP's JGeometry::TVec3 lacks add(a, b) and squared(b)
    (
        "src/JParticle/JPAField.cpp",
        r"newPos\.add\(axisX, axisZ\);",
        "newPos = axisX; newPos.add(axisZ); // [zeldamix] TP TVec3",
        "TP JGeometry",
    ),
    (
        "src/JParticle/JPAField.cpp",
        r"ptcl->mGlobalPosition\.squared\(data->mPos\)",
        "::ww::WwDist2(ptcl->mGlobalPosition, data->mPos) /* [zeldamix] TP TVec3 */",
        "TP JGeometry",
    ),
    # GameCube transform-unit flush hint: nothing to do on PC, and the host
    # doesn't export GXSetMisc
    (
        "src/JParticle/*.cpp",
        r"^(\s*)GXSetMisc\(GX_MT_XF_FLUSH, (\d+)\);",
        r"\1// [zeldamix] GXSetMisc(GX_MT_XF_FLUSH, \2): GameCube-only hint",
        "GX hint",
    ),
    # Heap allocation: TP's JKRHeap operator new takes a heap token on PC
    # (JKR_NEW_ARGS)
    (
        "src/JParticle/*.cpp",
        r"\bnew\((\w+), 0\) ([\w:]+\**)\[([^\]]+)\]",
        r"JKR_NEW_ARRAY_ARGS(\2, \3, \1, 0)",
        "TP JKR new",
    ),
    (
        "src/JParticle/*.cpp",
        r"\bnew\((\w+), 0\) ",
        r"JKR_NEW_ARGS(\1, 0) ",
        "TP JKR new",
    ),
    (
        "src/d_particle.cpp",
        r"\bnew\((\w+), 0\) ",
        r"JKR_NEW_ARGS(\1, 0) ",
        "TP JKR new",
    ),
    # TP's JGeometry::TVec3 derives from the global Vec, so argument-dependent
    # lookup also finds TP's JParticle math (global JPAGet*/JPASet*): call WW's
    # explicitly.
    (
        "src/JParticle/*.cpp",
        r"^(\s+)(?<!::ww::)(JPA(?:Get|Set)\w*)\(",
        r"\1::ww::\2(",
        "ADL finds TP's JPA math",
    ),
    # explicit specializations defined in a header: inline, or every translation
    # unit defines them
    (
        JPA_H + "/JPAEmitter.h",
        r"^(template<>\r?\n)void (JPACallBackBase2?<)",
        r"\1inline void \2",
        "header specializations",
    ),
    # d_particle: what TP has under other names, and what WW Link never uses
    (
        "src/d_particle.cpp",
        r"\bnew \((\w+), 0\) ",
        r"JKR_NEW_ARGS(\1, 0) ",
        "TP JKR new",
    ),
    (
        "src/d_particle.cpp",
        r"(\w+)->mColorC0\b",
        r"\1->TevColor",
        "TP dKy_tevstr_c names",
    ),
    (
        "src/d_particle.cpp",
        r"(\w+)->mColorK0\b",
        r"\1->TevKColor",
        "TP dKy_tevstr_c names",
    ),
    # WW's actor toon colours (g_env_light.mActorC0/K0): TP has no counterpart
    # (toon_smoke_draw.inc)
    (
        "src/d_particle.cpp",
        r"g_env_light\.mActorC0\.",
        "WwActorC0(). /* [zeldamix] TP has none */ ",
        "TP env light",
    ),
    (
        "src/d_particle.cpp",
        r"g_env_light\.mActorK0\.",
        "WwActorK0(). /* [zeldamix] TP has none */ ",
        "TP env light",
    ),
    (
        "src/d_particle.cpp",
        r"^(\s*)mModelControl = new dPa_modelControl_c\([^;]*\);",
        r"\1mModelControl = NULL; // [zeldamix] particle-spawned models (WW's Always.arc pot shards): not in TP",
        "no particle models",
    ),
    (
        "src/d_particle.cpp",
        r"^(\s*)JUT_ASSERT\(VERSION_SELECT\(1329, 1329, 1332, 1333\), mModelControl != NULL\);",
        r"\1// [zeldamix] no particle models",
        "no particle models",
    ),
    (
        "src/d_particle.cpp",
        r"^(\s*)mModelControl->~dPa_modelControl_c\(\);",
        r"\1// [zeldamix] no particle models",
        "no particle models",
    ),
    # tww hasn't decompiled dPa_smokePcallBack::draw (the per-particle draw of
    # WW's toon-lit smoke: position + normal + color + texcoord, in the vertex
    # format smokeEcallBack sets up). Without it JPA's own particle draw writes
    # position + texcoord into that format and the GX stream desyncs (crash).
    # ZeldaMix's own version: WwSmokeParticleDraw
    # (mod/src/ww_link/player_unit/engine/toon_smoke_draw.inc).
    (
        "src/d_particle.cpp",
        r"(void dPa_smokePcallBack::draw\(JPABaseEmitter\* emtr, JPABaseParticle\* ptcl\) \{\r?\n)(\s*)/\* Nonmatching \*/",
        r"\1\2WwSmokeParticleDraw(emtr, ptcl); // [zeldamix] not decompiled in tww: toon_smoke_draw.inc",
        "smoke particle draw",
    ),
    # TP's system heap has only a few KB free: WW's particle heap comes from
    # TP's game heap instead
    (
        "src/d_particle.cpp",
        r"mHeap = mDoExt_createSolidHeapFromSystem\(0x16e800, 0\);",
        "mHeap = ::ww::WwParticleHeap(); // [zeldamix] TP's game heap",
        "TP system heap is tiny",
    ),
    (
        "src/d_particle.cpp",
        r"(\*param_2 = )mDoDvdThd_toMainRam_c::create\(jpcName, JKRArchive::DEFAULT_MOUNT_DIRECTION, NULL\);",
        r"\1NULL; // [zeldamix] WW stage particles (Pscene*.jpc) aren't loaded: WW Link's are all in common.jpc",
        "no stage particles",
    ),
]

# Blocks compiled out: (file, line the block starts at, line it ends before,
# label)
BLOCKS = [
    (
        "src/d_particle.cpp",
        "/* 8007A514-8007A804 ",
        "/* 8007B158-8007B194 ",
        "particle-spawned J3D models (WW pots/shards, WW's J3D API): not used by WW Link",
    ),
]
# pylint: enable=line-too-long


def apply_blocks(path: str, text: str) -> str:
    """Wraps the BLOCKS of one file in `#if 0 ... #endif`.

    A block whose label is already in the text is left alone. The added lines
    use CRLF if the text has any CRLF, else LF.

    Args:
      path: The file's path (picks its BLOCKS entries).
      text: The file's text (read with newline="").

    Returns:
      The changed text.

    Raises:
      ValueError: A block's start or end line is not in the text.
    """
    for rel, start, end, label in BLOCKS:
        if (
            os.path.normpath(os.path.join(ROOT, rel)) != os.path.normpath(path)
            or ("[zeldamix] " + label) in text
        ):
            continue
        eol = "\r\n" if "\r\n" in text else "\n"
        start_at, end_at = text.index(start), text.index(end)
        text = "%s#if 0 // [zeldamix] %s%s%s#endif // [zeldamix]%s%s%s" % (
            text[:start_at],
            label,
            eol,
            text[start_at:end_at],
            eol,
            eol,
            text[end_at:],
        )
    return text


def main() -> None:
    """Applies BE_STRUCTS, RULES and BLOCKS in place; prints the file count."""
    changed = set()
    for filename, struct in BE_STRUCTS.items():
        path = os.path.join(ROOT, JPA_H, filename)
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read()
        new = be_struct(text, struct)
        if new != text:
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write(new)
            changed.add(path)
    for file_glob, regex, replacement, _ in RULES:
        for path in glob.glob(os.path.join(ROOT, file_glob)):
            with open(path, encoding="utf-8", newline="") as f:
                text = f.read()
            new = re.sub(regex, replacement, text, flags=re.M)
            if new != text:
                with open(path, "w", encoding="utf-8", newline="") as f:
                    f.write(new)
                changed.add(path)
    for rel in sorted({b[0] for b in BLOCKS}):
        path = os.path.join(ROOT, rel)
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read()
        new = apply_blocks(path, text)
        if new != text:
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write(new)
            changed.add(path)
    print("patched %d files" % len(changed))


if __name__ == "__main__":
    main()

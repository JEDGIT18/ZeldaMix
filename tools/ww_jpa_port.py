#!/usr/bin/env python3
"""Adapts the vendored tww particle runtime (mod/ww/tww/{include,src}/JParticle, JPA1) and
d_particle to Dusklight (TP) on PC, inside namespace ww. Run after tools/ww_includes.py. Idempotent;
the result is committed, so `git log -p mod/ww/tww` shows every change.

1. Endianness: the *Data structs overlay .jpc file bytes, which stay big-endian. Their multi-byte
   fields become Dusklight's BE(T) (helpers/endian.h), the way Dusklight adapts TP's own JParticle.
2. Source rules: each (file glob, regex, replacement, reason).
"""
import glob
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "mod", "ww", "tww")
JPA_H = os.path.join("include", "JParticle")

# ---- 1. big-endian file-data structs ----
BE_STRUCTS = {
    "JPABaseShape.h": "JPABaseShapeData",
    "JPADynamicsBlock.h": "JPADynamicsBlockData",
    "JPAExTexShape.h": "JPAExTexShapeData",
    "JPAExtraShape.h": "JPAExtraShapeData",
    "JPAFieldBlock.h": "JPAFieldBlockData",
    "JPASweepShape.h": "JPASweepShapeData",
}
FIELD = re.compile(r"^(\s*/\* 0x[0-9A-Fa-f]+ \*/\s*)(u16|s16|u32|s32|f32)(\s+\w+(\[\w+\])?;.*)$")


def be_struct(text, struct):
    out, inside = [], False
    for line in text.splitlines(keepends=True):
        body = line.rstrip("\r\n")
        eol = line[len(body):]
        if re.match(r"^struct %s\s*\{" % struct, body):
            inside = True
        elif inside and body.startswith("}"):
            inside = False
        elif inside:
            m = FIELD.match(body)
            if m:
                body = "%sBE(%s)%s" % (m.group(1), m.group(2), m.group(3))
            body = re.sub(r"JGeometry::TVec3<(f32|s16)>", r"JGeometry::TVec3<BE(\1)>", body)
            body = re.sub(r"(\*/\s*)Mtx23 ", r"\1BE(Mtx23) ", body)
        out.append(body + eol)
    return "".join(out)


# ---- 2. source rules ----
BE = "// [zeldamix] big-endian file data"
RULES = [
    # file data read through raw pointers: big-endian
    (JPA_H + "/JPABaseShape.h", r"^(\s*)s16 m00;(?=\r?$)", r"\1BE(s16) m00;  " + BE, "color key frame"),
    (JPA_H + "/JPAKeyBlock.h", r"const f32\* getKeyDataPtr\(\)", "const BE(f32)* getKeyDataPtr()", "key data"),
    (JPA_H + "/JPAKeyBlock.h", r"/\* 0x08 \*/ const f32\* mpKeyData;(?=\r?$)", "/* 0x08 */ const BE(f32)* mpKeyData;  " + BE, "key data"),
    ("src/JParticle/JPAKeyBlock.cpp", r"reinterpret_cast<const f32\*>\(data\+0x20\)", "reinterpret_cast<const BE(f32)*>(data+0x20)", "key data"),
    (JPA_H + "/JPAMath.h", r"f32 JPAGetKeyFrameValue\(f32, u16, const f32\*\);", "f32 JPAGetKeyFrameValue(f32, u16, const BE(f32)*);", "key data"),
    ("src/JParticle/JPAMath.cpp", r"u16 frameNum, const f32\* pFrames\)", "u16 frameNum, const BE(f32)* pFrames)", "key data"),
    ("src/JParticle/JPAEmitter.cpp", r"const f32\* dataPtr = key->getKeyDataPtr\(\);", "const BE(f32)* dataPtr = key->getKeyDataPtr();", "key data"),
    (JPA_H + "/JPAEmitter.h", r"(?<!BE\()u16 \* getTextureDataBase\(\)", "BE(u16) * getTextureDataBase()", "texture index table"),
    (JPA_H + "/JPAEmitter.h", r"/\* 0x1C \*/ u16 \* texDataBase;(?=\r?$)", "/* 0x1C */ BE(u16) * texDataBase;  " + BE, "texture index table"),
    (JPA_H + "/JPADrawVisitor.h", r"/\* 0x20 \*/ u16\* pTexIdx;(?=\r?$)", "/* 0x20 */ BE(u16)* pTexIdx;  " + BE, "texture index table"),
    ("src/JParticle/JPAEmitterLoader.cpp", r"texDataBase = \(u16\*\)&block->blockData;", "texDataBase = (BE(u16)*)&block->blockData;", "texture index table"),
    ("src/JParticle/JPAEmitterLoader.cpp", r"/\* 0x(00|04) \*/ u32 (magic|version|type|size);", r"/* 0x\1 */ BE(u32) \2;", "jpc headers"),
    ("src/JParticle/JPAEmitterLoader.cpp", r"/\* 0x0C \*/ u32 blockNum;", "/* 0x0C */ BE(u32) blockNum;", "jpc headers"),
    ("src/JParticle/JPAEmitterLoader.cpp", r"/\* 0x(08|0A) \*/ u16 (emtrResNum|texResNum);", r"/* 0x\1 */ BE(u16) \2;", "jpc headers"),
    ("src/JParticle/JPAEmitterLoader.cpp", r"/\* 0x18 \*/ u16 resID;", "/* 0x18 */ BE(u16) resID;", "jpc headers"),
    (JPA_H + "/JPAExTexShape.h", r"virtual const Mtx23\* getIndTexMtx\(\) \{ return &mpData->mIndTexMtx; \}",
     "virtual const Mtx23* getIndTexMtx() { mpData->mIndTexMtx.to_host(mHostIndTexMtx); return &mHostIndTexMtx; }  " + BE, "indirect matrix"),
    (JPA_H + "/JPAExTexShape.h", r"(/\* 0x04 \*/ const JPAExTexShapeData\* mpData;)(\r?\n)(?!    Mtx23 mHostIndTexMtx)",
     r"\1\2    Mtx23 mHostIndTexMtx;  // [zeldamix]\2", "indirect matrix"),
    (JPA_H + "/JPAFieldBlock.h", r"\{ out = mpData->m(Pos|Dir); \};", r"{ out.set(mpData->m\1.x, mpData->m\1.y, mpData->m\1.z); };  " + BE, "field vectors"),
    # Engine types: a forward declaration inside namespace ww would declare an empty ww:: twin of
    # TP's class (pre-included at global scope).
    (JPA_H + "/*.h", r"^(class|struct) (JKRHeap|JKRSolidHeap|ResTIMG|J3DModelData|JUTTexture);(?=\r?$)", r"// [zeldamix] TP's \2", "engine type"),
    ("include/d_particle.h", r"^(class|struct) (JKRHeap|JKRSolidHeap|ResTIMG|J3DModelData|JUTTexture);(?=\r?$)", r"// [zeldamix] TP's \2", "engine type"),
    # TP's JMath::TRandom_fast_ has no get_bit16 (WW: get() >> 16)
    (JPA_H + "/JPAEmitter.h", r"mRandomSeed\.get_bit16\(\)", "s16(mRandomSeed.get_bit32() >> 16) /* [zeldamix] TP JMath */", "TP JMath"),
    # TP's JGeometry::TVec3 lacks add(a, b) and squared(b)
    ("src/JParticle/JPAField.cpp", r"newPos\.add\(axisX, axisZ\);", "newPos = axisX; newPos.add(axisZ); // [zeldamix] TP TVec3", "TP JGeometry"),
    ("src/JParticle/JPAField.cpp", r"ptcl->mGlobalPosition\.squared\(data->mPos\)", "::ww::ww_dist2(ptcl->mGlobalPosition, data->mPos) /* [zeldamix] TP TVec3 */", "TP JGeometry"),
    # GameCube transform-unit flush hint: nothing to do on PC, and the host doesn't export GXSetMisc
    ("src/JParticle/*.cpp", r"^(\s*)GXSetMisc\(GX_MT_XF_FLUSH, (\d+)\);", r"\1// [zeldamix] GXSetMisc(GX_MT_XF_FLUSH, \2): GameCube-only hint", "GX hint"),
    # Heap allocation: TP's JKRHeap operator new takes a heap token on PC (JKR_NEW_ARGS)
    ("src/JParticle/*.cpp", r"\bnew\((\w+), 0\) ([\w:]+\**)\[([^\]]+)\]", r"JKR_NEW_ARRAY_ARGS(\2, \3, \1, 0)", "TP JKR new"),
    ("src/JParticle/*.cpp", r"\bnew\((\w+), 0\) ", r"JKR_NEW_ARGS(\1, 0) ", "TP JKR new"),
    ("src/d_particle.cpp", r"\bnew\((\w+), 0\) ", r"JKR_NEW_ARGS(\1, 0) ", "TP JKR new"),
    # TP's JGeometry::TVec3 derives from the global Vec, so argument-dependent lookup also finds TP's
    # JParticle math (global JPAGet*/JPASet*): call WW's explicitly.
    ("src/JParticle/*.cpp", r"^(\s+)(?<!::ww::)(JPA(?:Get|Set)\w*)\(", r"\1::ww::\2(", "ADL finds TP's JPA math"),
]


def main():
    changed = set()
    for fn, struct in BE_STRUCTS.items():
        path = os.path.join(ROOT, JPA_H, fn)
        text = open(path, encoding="utf-8", newline="").read()
        new = be_struct(text, struct)
        if new != text:
            open(path, "w", encoding="utf-8", newline="").write(new)
            changed.add(path)
    for pattern, rx, rep, _why in RULES:
        for path in glob.glob(os.path.join(ROOT, pattern)):
            text = open(path, encoding="utf-8", newline="").read()
            new = re.sub(rx, rep, text, flags=re.M)
            if new != text:
                open(path, "w", encoding="utf-8", newline="").write(new)
                changed.add(path)
    print("patched %d files" % len(changed))


if __name__ == "__main__":
    main()

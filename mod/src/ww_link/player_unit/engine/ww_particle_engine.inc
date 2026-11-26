// Engine pieces Wind Waker's particle runtime (JPA1) uses that Dusklight (TP)
// doesn't have, for inclusion inside namespace ww before the vendored JParticle
// sources.
// Included by ww_only_engine.inc, so it is part of both player_unit.cc and
// particle_unit.cc.

// JSystem/JUtility/JUTDataHeader.h (tww, CC0). Overlays .jpc file data:
// big-endian.
struct JUTDataBlockHeader {
  /* 0x00 */ BE(u32) mType;
  /* 0x04 */ BE(u32) mSize;
};

// Wind Waker's JParticle classes, declared up front: TP's JParticle defines the
// same names at global scope, and MSVC binds a friend declaration
// (JPABaseEmitter's `friend class JPAEmitterManager`) to an already visible
// global class unless the ww:: one is declared first.
class JPABaseEmitter;
class JPABaseParticle;
class JPAEmitterManager;
class JPAResourceManager;
class JPAEmitterResource;
class JPATextureResource;
class JPADataBlockLinkInfo;
class JPABaseShape;
class JPAExtraShape;
class JPASweepShape;
class JPAExTexShape;
class JPADynamicsBlock;
class JPAFieldBlock;
class JPAKeyBlock;
class JPADraw;
class JPADrawClipBoard;
class JPAFieldManager;

// dPa_control_c's heap (particle_unit.cc): from TP's game heap, not the system
// heap
JKRSolidHeap* WwParticleHeap();

// Wind Waker's GX spellings (dolphin/gx/GXEnum.h in tww) for Aurora's; same
// values.
constexpr GXBlendFactor GX_BL_SRC_COLOR = GX_BL_SRCCLR;
constexpr GXBlendFactor GX_BL_DST_COLOR = GX_BL_DSTCLR;
constexpr GXBlendFactor GX_BL_INV_SRC_COLOR = GX_BL_INVSRCCLR;
constexpr GXBlendFactor GX_BL_INV_DST_COLOR = GX_BL_INVDSTCLR;
constexpr GXBlendFactor GX_BL_SRC_ALPHA = GX_BL_SRCALPHA;
constexpr GXBlendFactor GX_BL_INV_SRC_ALPHA = GX_BL_INVSRCALPHA;
constexpr GXBlendFactor GX_BL_DST_ALPHA = GX_BL_DSTALPHA;
constexpr GXBlendFactor GX_BL_INV_DST_ALPHA = GX_BL_INVDSTALPHA;
constexpr GXLogicOp GX_LO_REV_AND = GX_LO_REVAND;
constexpr GXLogicOp GX_LO_INV_AND = GX_LO_INVAND;
constexpr GXLogicOp GX_LO_REV_OR = GX_LO_REVOR;
constexpr GXLogicOp GX_LO_INV_COPY = GX_LO_INVCOPY;
constexpr GXLogicOp GX_LO_INV_OR = GX_LO_INVOR;

// Debug prints (dPa_control_c::newSimple): the host doesn't export OSReport
inline void OSReport(const char*, ...) {}

// tww JGeometry::TVec3<f32>::squared(b): squared distance (TP's TVec3 lacks it)
inline f32 WwDist2(const JGeometry::TVec3<f32>& a,
                   const JGeometry::TVec3<f32>& b) {
  return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
         (a.z - b.z) * (a.z - b.z);
}

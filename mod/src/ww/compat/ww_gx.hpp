// GX for WW Link's item actors (boomerang trail and lock-on sight), inside namespace ww.
// tww draws them with the GF "fast GX" calls and with material/geometry display lists that tww
// extracts from the game binary (not in the source). Dusklight has neither, so the GF calls map to
// their GX equivalents and the display lists are rebuilt as GX calls (ww_port_patch.py rules).

#ifndef ALIGN_DECL
#define ALIGN_DECL(a, decl) alignas(a) decl
#endif

inline void GFSetTevColor(GXTevRegID reg, GXColor color) { GXSetTevColor(reg, color); }
inline void GFSetVtxDescv(const GXVtxDescList* list) { GXSetVtxDescv(const_cast<GXVtxDescList*>(list)); }
inline void GFSetVtxAttrFmtv(GXVtxFmt fmt, const GXVtxAttrFmtList* list) { GXSetVtxAttrFmtv(fmt, list); }
inline void GFLoadPosMtxImm(MtxP mtx, u32 id) {
    GXLoadPosMtxImm(mtx, id);
    GXSetCurrentMtx(id);
}
inline void GFBegin(GXPrimitive prim, GXVtxFmt fmt, u16 n) { GXBegin(prim, fmt, n); }
inline void GFEnd() { GXEnd(); }
inline void GFPosition3f32(f32 x, f32 y, f32 z) { GXPosition3f32(x, y, z); }
inline void GFTexCoord2s16(s16 s, s16 t) { GXTexCoord2s16(s, t); }

// The boomerang trail's material: as WW's sword trail (daPy_swBlur_c::draw), which uses the same
// light yellow for its Elixir Soup color - texture alpha times C0 alpha, color C0, alpha blended,
// depth tested without writing.
inline void zm_boomerang_blur_material() {
    GXSetNumChans(0);
    GXSetNumTexGens(1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_A0, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_OR, GX_GREATER, 0);
}

// The lock-on sight (rock_mark texture, drawn in screen space at each locked target): the
// texture's alpha times C0's (its pulse), in C0's color, over everything.
inline void zm_boomerang_sight_material() {
    GXSetNumChans(0);
    GXSetNumTexGens(1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_A0, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_OR, GX_GREATER, 0);
}

// The sight's quad: centered on the target, one texture across (its matrix scales by the texture size).
inline void zm_boomerang_sight_quad() {
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3s8(-1, -1, 0);
    GXTexCoord2u8(0, 0);
    GXPosition3s8(1, -1, 0);
    GXTexCoord2u8(1, 0);
    GXPosition3s8(1, 1, 0);
    GXTexCoord2u8(1, 1);
    GXPosition3s8(-1, 1, 0);
    GXTexCoord2u8(0, 1);
    GXEnd();
}

// The HD blur texture's own size and format (the GameCube one was 16x4 I4 and tww hardcodes that).
inline void zm_boomerang_blur_texobj(GXTexObj* obj, void* image) {
    ResTIMG* img = (ResTIMG*)dComIfG_getObjectRes("Link", dRes_INDEX_LINK_BTI_BLUR_e);
    GXInitTexObj(obj, image, img->width, img->height, GXTexFmt(img->format), GX_CLAMP, GX_CLAMP, GX_FALSE);
}

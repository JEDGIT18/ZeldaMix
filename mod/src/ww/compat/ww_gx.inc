// GX for WW Link's item actors (boomerang trail and lock-on sight), inside
// namespace ww. tww draws them with the GF "fast GX" calls and with
// material/geometry display lists that tww extracts from the game binary (not
// in the source). Dusklight has neither, so the GF calls map to their GX
// equivalents and the display lists are rebuilt as GX calls (ww_port_patch.py
// rules). Included in player_tu.cpp before tww's player code.

#include "ww/tww/include/Link.h"  // Link resource indices

#ifndef ALIGN_DECL
#define ALIGN_DECL(a, decl) alignas(a) decl
#endif

// tww's GF calls as their GX equivalents. GFLoadPosMtxImm also makes the
// loaded matrix the current one.
inline void GFSetTevColor(GXTevRegID reg, GXColor color) {
  GXSetTevColor(reg, color);
}
// tww's GFSetVtxDescv writes the whole vertex descriptor (unlisted attributes
// off, GFGeometry.cpp); GXSetVtxDescv only sets the listed ones, so a color
// left on by the previous draw overran the boomerang's lock-mark quads ("draw
// vertex data overrun", 2026-10-14).
inline void GFSetVtxDescv(const GXVtxDescList* list) {
  GXClearVtxDesc();
  GXSetVtxDescv(const_cast<GXVtxDescList*>(list));
}
inline void GFSetVtxAttrFmtv(GXVtxFmt fmt, const GXVtxAttrFmtList* list) {
  GXSetVtxAttrFmtv(fmt, list);
}
inline void GFLoadPosMtxImm(MtxP mtx, u32 id) {
  GXLoadPosMtxImm(mtx, id);
  GXSetCurrentMtx(id);
}
inline void GFBegin(GXPrimitive prim, GXVtxFmt fmt, u16 n) {
  GXBegin(prim, fmt, n);
}
inline void GFEnd() { GXEnd(); }
inline void GFPosition3f32(f32 x, f32 y, f32 z) { GXPosition3f32(x, y, z); }
inline void GFTexCoord2s16(s16 s, s16 t) { GXTexCoord2s16(s, t); }

// The boomerang trail's material: as WW's sword trail (daPy_swBlur_c::draw),
// which uses the same light yellow for its Elixir Soup color - texture alpha
// times C0 alpha, color C0, alpha blended, depth tested without writing.
inline void zm_boomerang_blur_material() {
  GXSetNumChans(0);
  GXSetNumTexGens(1);
  GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
  GXSetNumTevStages(1);
  GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
  GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
  GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE,
                  GX_TEVPREV);
  GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_A0, GX_CA_TEXA, GX_CA_ZERO);
  GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE,
                  GX_TEVPREV);
  GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
  GXSetCullMode(GX_CULL_NONE);
  GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
  GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_OR, GX_GREATER, 0);
}

// The aim sights - his aiming dot (daPy_sightPacket_c) and the boomerang's
// lock-on marks (rock_mark texture at each locked target), drawn in screen
// space: the texture's alpha times C0's (their pulse), in C0's color, over
// everything.
inline void zm_sight_material() {
  GXSetNumChans(0);
  GXSetNumTexGens(1);
  GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
  GXSetNumTevStages(1);
  GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
  GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
  GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE,
                  GX_TEVPREV);
  GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_A0, GX_CA_TEXA, GX_CA_ZERO);
  GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE,
                  GX_TEVPREV);
  GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
  GXSetCullMode(GX_CULL_NONE);
  GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
  GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_OR, GX_GREATER, 0);
}

// A sight's quad: centered on its point, scaled by its matrix.
inline void zm_sight_quad() {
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

// The boomerang's lock marks: WWHD draws them solid (its texture's alpha only),
// not with the pulse alpha WW's draw puts in C0 (150-180, which made them
// see-through).
inline void zm_boomerang_sight_material() {
  zm_sight_material();
  GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
}
// A lock mark's quad: the same as the aiming dot's.
inline void zm_boomerang_sight_quad() { zm_sight_quad(); }

// His aiming dot's texture: WW's "Always" archive I4 ball128b (a soft round
// spot), which the HD dump doesn't carry - made here, 128x128 I8 (GX 8x4
// tiles), a solid core with a soft edge.
inline void zm_sight_ball_texobj(GXTexObj* obj) {
  alignas(32) static u8 s_ball[128 * 128];
  static bool s_made = false;
  if (!s_made) {
    for (int y = 0; y < 128; ++y) {
      for (int x = 0; x < 128; ++x) {
        const f32 dx = (x + 0.5f - 64.0f) / 64.0f,
                  dy = (y + 0.5f - 64.0f) / 64.0f;
        f32 v = 1.0f - std::sqrt(dx * dx + dy * dy);
        // HD's dot: a solid core over the inner 45% of the radius, then a
        // smooth fade to the rim
        f32 t = std::clamp((1.0f - v - 0.45f) / 0.55f, 0.0f, 1.0f);
        v = 1.0f - t * t * (3.0f - 2.0f * t);
        const int tile = (y / 4) * (128 / 8) + (x / 8);
        s_ball[tile * 32 + (y % 4) * 8 + (x % 8)] = static_cast<u8>(v * 255.0f);
      }
    }
    s_made = true;
  }
  GXInitTexObj(obj, s_ball, 128, 128, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
}

// The HD blur texture's own size and format (the GameCube one was 16x4 I4 and
// tww hardcodes that).
inline void zm_boomerang_blur_texobj(GXTexObj* obj, void* image) {
  ResTIMG* img = reinterpret_cast<ResTIMG*>(
      dComIfG_getObjectRes("Link", dRes_INDEX_LINK_BTI_BLUR_e));
  GXInitTexObj(obj, image, img->width, img->height,
               static_cast<GXTexFmt>(img->format), GX_CLAMP, GX_CLAMP,
               GX_FALSE);
}

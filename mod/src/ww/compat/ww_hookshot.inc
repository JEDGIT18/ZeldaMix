// His hookshot's chain (tww d_a_hookshot.cpp daHookshot_shape::draw), inside
// namespace ww, included in player_tu.cpp before the hookshot's code. tww draws
// each chain link from geometry, a texture and a material display list
// extracted from the GameCube game binary (not in the source; can't be shipped;
// Wind Waker HD's cking.rpx doesn't keep them in that layout either). The
// links' placement and spin are tww's; the link itself is rebuilt here: a thick
// oval tube (Wind Waker HD's links are chunky with a small hole; a flat ring
// read as wire), its texture coordinate around the tube's cross-section - HD's
// chain texture (ProgramTexture.szs chainS3TC, converter v37) is no link
// picture but an opaque light-to-dark ramp (128x128, rows bright at the top,
// darkest near the bottom) that shades a link's cross-section, so flat quads
// drew it as solid white ribbons. Shaded between the scene's light colours
// (GameCube's TEV registers 0/1).

namespace {
// along the chain (links 7 apart, so neighbours overlap)
constexpr f32 kChainLinkLen = 9.0f;
// the link's half width across the chain (outer edge)
constexpr f32 kChainLinkHalfW = 2.6f;
constexpr f32 kChainLinkTube = 1.0f;    // the tube's radius
constexpr int kChainLinkSegments = 12;  // around the oval

// Sets `obj` up with HD's chain texture. Returns false when it is not loaded.
bool ZmHookshotChainTexobj(GXTexObj* obj) {
  ResTIMG* img = static_cast<ResTIMG*>(::zm::WwResBti("chain"));
  if (!img) {
    return false;
  }
  void* image = reinterpret_cast<u8*>(img) + static_cast<s32>(img->imageOffset);
  GXInitTexObj(obj, image, img->width, img->height,
               static_cast<GXTexFmt>(img->format), GX_CLAMP, GX_CLAMP,
               GX_FALSE);
  GXInitTexObjLOD(obj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE,
                  GX_FALSE, GX_ANISO_1);
  return true;
}

// Sets GX up for the links: `tex` as the ramp between the shade and lit
// colours, cut out, both sides, the position and texture coordinate given
// directly.
void ZmHookshotChainMaterial(GXTexObj* tex) {
  GXLoadTexObj(tex, GX_TEXMAP0);
  GXSetNumChans(0);
  GXSetNumTexGens(1);
  GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
  GXSetNumTevStages(1);
  GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
  // colour: from the shade colour (C0) to the lit one (C1) by the texture;
  // alpha: the texture's
  GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_C0, GX_CC_C1, GX_CC_TEXC, GX_CC_ZERO);
  GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE,
                  GX_TEVPREV);
  GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
  GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE,
                  GX_TEVPREV);
  // cut-out links, drawn opaque
  GXSetAlphaCompare(GX_GREATER, 0x40, GX_AOP_AND, GX_ALWAYS, 0);
  GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_SET);
  GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
  GXSetZCompLoc(GX_FALSE);
  GXSetCullMode(GX_CULL_NONE);
  // shaded as his body is (hd_link.cpp DrawModel): its dark side the room's
  // ambient colour (TP's light setup for Link: tevStr AmbCol), its lit side his
  // white toon light
  GXColorS10 shade = zm_actor_c0();
  if (::fopAc_ac_c* tp = static_cast<::fopAc_ac_c*>(::dComIfGp_getPlayer(0))) {
    shade = tp->tevStr.AmbCol;
  }
  GXSetTevColorS10(GX_TEVREG0, shade);
  // light grey (HD's chain is no white)
  GXSetTevColor(GX_TEVREG1, GXColor{0xD0, 0xD0, 0xD0, 0xFF});
  GXClearVtxDesc();
  GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
  GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
  GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
  GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
}

// one link, along +z from its origin, its oval in the x-z plane
void ZmHookshotChainLink() {
  const f32 r = kChainLinkTube;
  // the tube's centre line
  const f32 a = 0.5f * kChainLinkLen - r, b = kChainLinkHalfW - r;
  // the cross-section's four corners (out along the oval / up) and where each
  // sits on the ramp
  static const f32 kOut[5] = {1.0f, 0.0f, -1.0f, 0.0f, 1.0f};
  static const f32 kUp[5] = {0.0f, 1.0f, 0.0f, -1.0f, 0.0f};
  static const f32 kRamp[5] = {0.5f, 0.2f, 0.5f, 0.9f, 0.5f};
  for (int side = 0; side < 4; ++side) {
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 2 * (kChainLinkSegments + 1));
    for (int i = 0; i <= kChainLinkSegments; ++i) {
      const s16 t = static_cast<s16>(i * 0x10000 / kChainLinkSegments);
      const f32 c = cM_scos(t), s = cM_ssin(t);
      const f32 u = static_cast<f32>(i) / kChainLinkSegments;
      for (int k = side; k <= side + 1; ++k) {
        // out along the oval's own outward direction (its normal, as a unit
        // vector)
        f32 nx = s / b, nz = c / a;
        const f32 n = std::sqrt(nx * nx + nz * nz);
        nx /= n;
        nz /= n;
        GXPosition3f32(b * s + r * kOut[k] * nx, r * kUp[k],
                       a + a * c + r * kOut[k] * nz);
        GXTexCoord2f32(u, kRamp[k]);
      }
    }
    GXEnd();
  }
}
}  // namespace

// tww's daHookshot_shape::draw with the rebuilt link (placement and spin as tww
// computes them): links 7 apart from `start` along the shape angles
void ZmHookshotChainLine(const cXyz& start, s16 ang_x, s16 ang_y,
                         int chain_count) {
  if (chain_count < 1) {
    return;
  }
  GXTexObj tex;
  if (!ZmHookshotChainTexobj(&tex)) {
    return;
  }
  j3dSys.reinitGX();
  GXSetNumIndStages(0);
  dKy_GxFog_set();
  ZmHookshotChainMaterial(&tex);
  GXSetCurrentMtx(0);

  cXyz chain_pos = start;
  cXyz chain_offset(7.0f * cM_scos(ang_x) * cM_ssin(ang_y),
                    -7.0f * cM_ssin(ang_x),
                    7.0f * cM_scos(ang_x) * cM_scos(ang_y));
  s16 z = (g_Counter.mTimer << 0x0C) + ((g_Counter.mTimer >> 0x04) & 0xFFF);
  for (int i = 0; i <= chain_count; ++i) {
    mDoMtx_stack_c::transS(chain_pos);
    mDoMtx_stack_c::ZXYrotM(ang_x, ang_y, z);
    z += (((((g_Counter.mTimer + i) << 0x0C) +
            (g_Counter.mTimer >> ((i & 0xF) + 1) & 0xFFF))) &
          0x1FFF) +
         0x3000;
    mDoMtx_stack_c::revConcat(j3dSys.getViewMtx());
    GXLoadPosMtxImm(mDoMtx_stack_c::get(), 0);
    ZmHookshotChainLink();
    chain_pos += chain_offset;
  }
  J3DShape::resetVcdVatCache();
}

// daHookshot_shape::draw (port rule): draws his hookshot's chain from his
// hookshot root along the hookshot's angles.
void zm_hookshot_chain_draw(daHookshot_c* hookshot) {
  ZmHookshotChainLine(daPy_getPlayerLinkActorClass()->getHookshotRootPos(),
                      hookshot->shape_angle.x, hookshot->shape_angle.y,
                      hookshot->getChainCnt());
}

// TP's Double Clawshot: the clawshot he hangs by keeps its chain to the hook
// while the other one aims and flies (TP draws both chains; WW has one
// hookshot, which is the firing one here)
namespace {
// That chain as a draw packet: `count` links from `start` along the angles.
struct ZmHeldChain : J3DPacket {
  cXyz start;
  s16 ang_x = 0, ang_y = 0;
  int count = 0;
  void draw() override { ZmHookshotChainLine(start, ang_x, ang_y, count); }
};
// The one held chain, set by ZmHeldChainEntry on each frame it shows.
ZmHeldChain g_held_chain;
}  // namespace

void ZmHeldChainEntry(const cXyz& from, const cXyz& to) {
  const cXyz d = to - from;
  g_held_chain.start = from;
  g_held_chain.ang_x = cM_atan2s(-d.y, d.absXZ());
  g_held_chain.ang_y = cM_atan2s(d.x, d.z);
  g_held_chain.count = static_cast<int>(d.abs() / 7.0f);
  if (g_held_chain.count < 1) {
    return;
  }
  dComIfGd_getOpaListP1()->entryImm(&g_held_chain, 0);
}

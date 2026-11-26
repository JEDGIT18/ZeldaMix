// Wind Waker's toon-lit smoke particle (dPa_smokePcallBack::draw, included by
// particle_tu.cpp inside namespace ww before d_particle.cpp). tww never
// decompiled it; this is ZeldaMix's own version, built for what WW's emitter
// callback (smokeEcallBack) sets up around it: vertices with position, normal,
// colour and texcoord; colour channel 0 lit by light 0 (material = vertex
// colour, alpha lit too); texcoord 1 generated from that lit colour (SRTG),
// indexing the emitter's texture 1 (the toon ramp) between C0 and K0; then the
// particle texture and the smoke colour (K1).
//
// Each particle is a camera-facing quad, sized like JPA's billboard, whose
// corner normals bulge toward the camera so the ramp shades it as a round puff.
// WW sets the scene's lights before its particles (dKy_setLight_again); TP's
// light 0 is whatever its last model left, so light 0 is loaded here, and TP's
// scene lights are put back after (light 0 is also its background lamp slot).

// WW's actor toon colours (g_env_light.mActorC0/K0, the two ends of the toon
// ramp): TP has none (its tevStr TevColor/TevKColor are ~0: the smoke drew
// black), so ww_engine.inc's daylight pair.
inline GXColorS10 ww_actor_c0() { return zm_actor_c0(); }
inline GXColorS10 ww_actor_k0() {
  const GXColor& k = zm_actor_k0();
  return GXColorS10{k.r, k.g, k.b, k.a};
}

// TP Link's tevStr: the light TP shades him with (his toon body uses its
// direction too).
inline ::dKy_tevstr_c* WwActorTevstr() {
  static ::dKy_tevstr_c s_none = {};
  ::fopAc_ac_c* player = ::dComIfGp_getPlayer(0);
  return player ? &player->tevStr : &s_none;
}

// Draws one smoke particle as the lit quad described at the top of this file;
// it is the body of dPa_smokePcallBack::draw. Does nothing when JPA's draw
// clip board or its draw matrix is missing. Marks the particle invisible so
// JPA's own billboard draw skips it.
inline void ww_smoke_particle_draw(JPABaseEmitter* emtr,
                                   JPABaseParticle* ptcl) {
  (void)emtr;
  JPADrawClipBoard* cb = JPADrawContext::pcb;
  if (!cb || !cb->mDrawMtxPtr) {
    return;
  }
  JPADrawParams* p = ptcl->getDrawParamPPtr();
  const f32 sx = p->mScaleX * cb->mGlobalScaleX,
            sy = p->mScaleY * cb->mGlobalScaleY;
  JGeometry::TVec3<f32> pt;
  ptcl->getGlobalPosition(pt);
  MTXMultVec(cb->mDrawMtxPtr, &pt, &pt);

  // light 0: TP's light on Link (the one his toon body is shaded by), in view
  // space as GX lights are
  const ::J3DLightInfo* li = WwActorTevstr()->mLightObj.getLightInfo();
  Vec light_pos = {li->mLightPosition.x, li->mLightPosition.y,
                   li->mLightPosition.z};
  MTXMultVec(cb->mDrawMtxPtr, &light_pos, &light_pos);
  GXLightObj light;
  GXInitLightPos(&light, light_pos.x, light_pos.y, light_pos.z);
  GXInitLightColor(&light, GXColor{0xFF, 0xFF, 0xFF, 0xFF});
  GXInitLightAttn(&light, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
  GXLoadLightObjImm(&light, GX_LIGHT0);

  Mtx ident;
  MTXIdentity(ident);
  GXLoadNrmMtxImm(ident, GX_PNMTX0);  // normals below are in view space
  GXClearVtxDesc();
  GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
  GXSetVtxDesc(GX_VA_NRM, GX_DIRECT);
  GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
  GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
  GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
  GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
  GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
  GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);

  // the particle's alpha as JPA's colour registers compute it (prm alpha x
  // alpha-out)
  const u8 a = static_cast<u8>(p->mAlphaOut *
                               JPA_U8_THRE(p->mPrmColor.a, cb->mPrmColor.a));
  static const f32 kCorner[4][2] = {
      {-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
  // how far corner normals lean out from facing the camera
  constexpr f32 kBulge = 0.8f;
  GXBegin(GX_QUADS, GX_VTXFMT0, 4);
  for (int i = 0; i < 4; ++i) {
    const f32 cx = kCorner[i][0], cy = kCorner[i][1];
    Vec n = {cx * kBulge, cy * kBulge, 1.0f};
    VECNormalize(&n, &n);
    GXPosition3f32(pt.x + cx * sx, pt.y + cy * sy, pt.z);
    GXNormal3f32(n.x, n.y, n.z);
    GXColor4u8(0xFF, 0xFF, 0xFF, a);
    GXTexCoord2f32(cb->mTexCoordPt[i].x, cb->mTexCoordPt[i].y);
  }
  GXEnd();
  // TP's lights back: its background keeps light 0 from the scene's load
  ::dKy_setLight_again();
  // JPA's own billboard draw (after this callback) skips it
  ptcl->setInvisibleParticleFlag();
}

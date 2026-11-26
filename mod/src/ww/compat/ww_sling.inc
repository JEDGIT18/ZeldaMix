// TP's Slingshot for WW Link (user, 2026-10-16): TP's slingshot model
// (al_pachi) in his hand, shaded with HD Link's toon lighting; WW's bow moves
// (draw, shoot, first-person view, Z-locked strafing); TP's own seed and rules
// (daArrow_c::makeSlingStone, TP's seed count, speed and range, no charge, TP's
// sounds). Included in player_tu.cpp after the player code, inside namespace
// ww.
//
// TP runs the slingshot as its bow (d_a_alink_bow.inc): setSlingModel
// (al_pachi.bmd + its band animations PWAIT / PRELORD / PSHOOT on the item
// model), and on release (checkUpperItemActionBow)
//     if (dComIfGs_getPachinkoNum() != 0 && daArrow_c::makeSlingStone(this,
//     &mHeldItemRootPos) != NULL)
//         dComIfGp_setItemPachinkoNumCount(-1);
// with Z2SE_AL_PACHINKO_SHOT. The seed (TP arrow type 4) aims itself from TP
// Link: daArrow_c:: arrowShooting: angle.x = -link->getBodyAngleX(), angle.y =
// link->shape_angle.y + link->getBodyAngleY(), speed/range from getArrowFlyData
// (mEquipItem == dItemNo_PACHINKO_e: mSlingshotSpeed/Distance). So WW's bow
// procs run with the slingshot model and TP's band animations in place of the
// bow's (port rules on d_a_player_bow.inc), and the shot makes TP's seed with
// his aim copied onto TP Link.

namespace {
// the model in his hand is the slingshot (set at each setBowModel)
bool s_sling = false;
bool s_sling_loaded = false;  // a seed in the pouch (makeArrow: TP seeds left)
// TP's slingshot model, toon-shaded (ZmSlingData; nullptr: not loaded).
J3DModelData* s_sling_data = nullptr;
J3DAnmTransform* s_sling_bck[3] = {};  // PWAIT, PRELORD, PSHOOT
// the resource heap they were loaded into (reload if it changed)
JKRHeap* s_sling_heap = nullptr;
// TP band animation frames per WW bow animation frame
f32 s_sling_frame_scale = 1.0f;
bool s_sling_hold_end = false;  // held drawn: the draw animation's last frame
J3DAnmTransform* s_sling_cur_tp = nullptr;  // the band animation playing
f32 s_sling_pull = 0.0f;  // how far the band is drawn (0 rest .. 1 held)
bool s_sling_fp = false;  // seen in first person
}  // namespace
// The pouch's joint callback, defined with g_zm_sling_pull below.
int ZmSlingPouchCb(J3DJoint* joint, int timing);
namespace {

// HD Link's toon material onto one of TP's: the same light channels, ramp
// lookup and TEV stages (converter j3d.cpp Describe() MatKind::kToon), TP's own
// texture as the albedo. TP materials loaded with room for only 2 TEV stages
// (TP's usual flags: the rod) get a 2-stage form of it - TP's own first stage
// (its colour), then times a ramp with the shadow level baked in
// (baked_tex_no).
// false = left as TP's. How a TP model is toon-shaded (ZmToonModelData). Its
// light is TP's (Lambert, TP's x4), so HD's band (0.55 in the shadow half) on
// top of it drew TP's dark gear at half TP's brightness: lo / hi = the band's
// shadow and lit level (0 = HD's 0.55 and 1), up to 2. D71's rule: within 15 %
// of TP's in the same light. tp_tone: TP's own tone where its material has it.
// TP's lit stage is 4 x (texture x lit colour + TevColor) (+ K0 x (1 - lit)):
// TP's textures are dark, made for this x4. HD's recipe clamps band x lit x 4
// at 1 before the texture, so those never got brighter than the texture itself
// (the Wooden Sword near black next to TP's). tp_tone = band, band x lit, then
// TP's stage with that in the lit colour's place: TP's brightness and TP's
// flash colours. TP's second stage (cloud shadow map) is left out, as in HD's
// recipe.
struct ZmToonGear {
  f32 lo = 0.0f, hi = 0.0f;
  bool tp_tone = false;
};
// the band of TP's wooden gear on WW Link (rod, Wooden Sword, Slingshot). dev
// ZM_DEV_GEARBAND=lo,hi
ZmToonGear ZmGearBand(bool tp_tone) {
  ZmToonGear g;
  g.lo = 0.95f, g.hi = 1.12f, g.tp_tone = tp_tone;
  if (const char* v = std::getenv("ZM_DEV_GEARBAND")) {
    std::sscanf(v, "%f,%f", &g.lo, &g.hi);
  }
  return g;
}
// True when `st` is TP's usual lit stage (the colour inputs below), read from
// the stage's raw bytes.
bool ZmTpLitStage(const J3DTevStage* st) {
  const u8* r = reinterpret_cast<const u8*>(st);
  return r[2] == 0xE8 && r[3] == 0xA2;  // A K0, B texture, C lit colour, D C0
}
// Gives TP material `m` HD Link's toon recipe from his material `ref`, as
// described above ZmToonGear. `ramp_tex_no` and `baked_tex_no` are the toon
// ramp and the baked ramp in the texture table of m's model. Returns false
// when m is left as TP's. The caller sets j3dSys's texture table to m's
// model's first: m's display list is rebuilt.
bool ZmToonMaterial(J3DMaterial* m, J3DMaterial* ref, u16 ramp_tex_no,
                    u16 baked_tex_no, const ZmToonGear& gear) {
  J3DTevBlock* tev = m->getTevBlock();
  J3DTevBlock* rtev = ref->getTevBlock();
  const u16 albedo = tev->getTexNo(0);
  if (albedo == 0xFFFF) {
    return false;  // untextured: left as TP draws it
  }
  const u32 tev_type = tev->getType(), cb_type = m->getColorBlock()->getType(),
            tg_type = m->getTexGenBlock()->getType();
  const u32 cap = tev_type == 'TV16'   ? 16
                  : tev_type == 'TVB4' ? 4
                  : tev_type == 'TVB2' ? 2
                                       : 0;
  J3DColorBlock* cb = m->getColorBlock();
  J3DColorBlock* rcb = ref->getColorBlock();
  J3DTexGenBlock* tg = m->getTexGenBlock();
  J3DTexGenBlock* rtg = ref->getTexGenBlock();
  const u32 tp_stages = tev->getTevStageNum(), tp_tex_gens = tg->getTexGenNum();
  u32 used_tex = 0;
  while (used_tex < cap && used_tex < 8 && tev->getTexNo(used_tex) != 0xFFFF) {
    ++used_tex;
  }
  if (cap == 0 || cb_type != 'CLON' || tg_type == 'TGNL' ||
      cb->getColorChanNum() > 1 || tp_stages + 1 > cap || tp_tex_gens + 1 > 4 ||
      used_tex + 1 > cap) {
    ::zm::Dev(
        "toon: material left as TP's (blocks tev {:#x} colour {:#x} texgen {:#x}, {} stages {} texgens)",
        tev_type, cb_type, tg_type, tp_stages, tp_tex_gens);
    return false;
  }
  // HD's whole recipe only for a plain material: one TP stage, plain UVs, lit
  // channel (the slingshot); any other (environment-mapped metal: the Ball and
  // Chain; 2-stage blocks: the rod) keeps TP's own stages and gets the toon
  // band multiplied on after them (a ramp with the shadow level baked in)
  J3DTexCoord* c0 = tg->getTexCoord(0);
  J3DColorChan* ch0 = cb->getColorChan(0);
  // (TP's slingshot: 2 stages / 2 coordinates in a 4-stage block - the band
  // path drew it invisible; the whole recipe, as before the Ball and Chain's
  // change, user)
  const bool simple = cap >= 4 && tp_stages <= 2 && tp_tex_gens <= 2 && c0 &&
                      c0->getTexGenType() == 1 && c0->getTexGenSrc() == 4 &&
                      ch0 && ch0->getEnable();
  // channel 0 stays TP's own (its material colour source - vertex colours on
  // the rod - and TP's lights); channel 1 is HD's: only his toon light, for the
  // ramp lookup
  cb->setColorChanNum(rcb->getColorChanNum());
  for (u32 i = 2; i < 4; ++i) {
    if (J3DColorChan* c = rcb->getColorChan(i)) {
      cb->setColorChan(i, *c);
    }
  }
  // HD Link's toon light (updated as his body draws)
  cb->setLight(1, ZmToonLight());
  // light 1 (TP's background lamp - warm here, it tinted the rod orange) is his
  // toon light now: out of channel 0, as on his body (HD chan0 light mask 0xFD)
  if (ch0) {
    J3DColorChan c = *ch0;
    c.setLightMask(c.getLightMask() & ~0x02);
    cb->setColorChan(0, c);
  }
  // TP's coordinates stay (its UVs may go through a texture matrix: the rod's
  // do); HD's light lookup (SRTG) into the ramp is added after them
  J3DTexCoord srtg = *rtg->getTexCoord(1);
  tg->setTexGenNum(tp_tex_gens + 1);
  tg->setTexCoord(tp_tex_gens, &srtg);
  if (simple) {
    // HD's coordinates as his body's: TP's UVs, then the light lookup as
    // coordinate 1 - HD's stages read the ramp through coordinate 1 (TP's
    // slingshot has a second coordinate of its own: the lookup landed at 2 and
    // the stages sampled the ramp with it, drawing the slingshot invisible)
    tg->setTexGenNum(rtg->getTexGenNum());
    for (u32 i = 1; i < rtg->getTexGenNum(); ++i) {
      tg->setTexCoord(i, rtg->getTexCoord(i));
    }
    // his toon recipe's band (its ramp lookup: the stage on coordinate 1) and
    // its last three stages: tone, albedo + C0,
    // + K0 (his recipe has grown to 5 stages: the one between takes TP's
    // ambient for him from C2, which only his own materials get each frame).
    // TP's gear keeps TP's lit colour (its channel ambient is TP's, reloaded by
    // TP's diff flags) on TP's x4: the tone stage reads the lit colour (RASC).
    // (All his stages overran TP's 4-stage blocks; taking band + the next three
    // put his C2 stage's tone x4 a second time and lost K0.)
    const u8 rstages = rtev->getTevStageNum();
    u8 band = 0;
    while (band < rstages && rtev->getTevOrder(band)->mTexCoord != 1) {
      ++band;
    }
    if (band + 4 > rstages) {
      band = static_cast<u8>(rstages - 4);
    }
    const u8 from[4] = {band, static_cast<u8>(rstages - 3),
                        static_cast<u8>(rstages - 2),
                        static_cast<u8>(rstages - 1)};
    const bool tp_tone = gear.tp_tone && ZmTpLitStage(tev->getTevStage(0));
    const J3DTevStage tp_stage = *tev->getTevStage(0);
    const J3DTevOrder tp_order = *tev->getTevOrder(0);
    const u8 tp_k_sel = tev->getTevKColorSel(0),
             tp_ka_sel = tev->getTevKAlphaSel(0);
    tev->setTevStageNum(4);
    for (u32 i = 0; i < 4; ++i) {
      tev->setTevStage(i, rtev->getTevStage(from[i]));
      tev->setTevOrder(i, rtev->getTevOrder(from[i]));
      tev->setTevKColorSel(i, rtev->getTevKColorSel(from[i]));
      tev->setTevKAlphaSel(i, rtev->getTevKAlphaSel(from[i]));
    }
    {
      J3DTevStage tone = *rtev->getTevStage(from[1]);  // tone = band x lit x4
      tone.setTevColorAB(0xF /* ZERO */, 0x0 /* CPREV */);
      tone.setTevColorCD(0xA /* RASC */, 0xF /* ZERO */);
      tone.setTevColorOp(0, 0, 2 /* x4 */, 1, 0);
      tev->setTevStage(1, tone);
      J3DTevOrderInfo oi;
      oi.mTexCoord = 0xFF;
      oi.mTexMap = 0xFF;
      oi.mColorChan = 4;  // COLOR0A0
      oi.field_0x3 = 0;
      tev->setTevOrder(1, J3DTevOrder(oi));
    }
    for (u32 i = 0; i < 4; ++i) {
      tev->setTevKColor(i, rtev->getTevKColor(i));
      tev->setTevSwapModeTable(i, rtev->getTevSwapModeTable(i));
    }
    tev->setTexNo(0, albedo);
    tev->setTexNo(1, ramp_tex_no);
    if (tp_tone) {
      const J3DGXColor* k1 = rtev->getTevKColor(1);
      const f32 lo_f = gear.lo > 0.0f ? gear.lo : k1->r / 255.0f,
                hi_f = gear.hi > 0.0f ? gear.hi : 1.0f;
      // (halves: the tone stage is x2)
      const s16 hi =
          static_cast<s16>(std::clamp(hi_f * 0.5f, 0.0f, 1.0f) * 255.0f + 0.5f);
      const J3DGXColorS10 lit = {GXColorS10{hi, hi, hi, 255}};
      J3DGXColor shade;
      shade.r = shade.g = shade.b =
          static_cast<u8>(std::clamp(lo_f * 0.5f, 0.0f, 1.0f) * 255.0f + 0.5f),
      shade.a = 255;
      tev->setTevColor(1, lit);
      tev->setTevKColor(1, &shade);
      // lerp(K1 shadow, C1 lit, ramp)
      J3DTevStage band_stage = *rtev->getTevStage(band);
      band_stage.setTevColorAB(0xE /* KONST */, 0x4 /* C1 */);
      tev->setTevStage(0, band_stage);
      J3DTevStage tone = *rtev->getTevStage(from[1]);  // x the lit colour
      tone.setTevColorAB(0xF /* ZERO */, 0x0 /* CPREV */);
      tone.setTevColorCD(0xA /* RASC */, 0xF /* ZERO */);
      tone.setTevColorOp(0, 0, 1 /* x2 */, 1, 0);
      tev->setTevStage(1, tone);
      J3DTevStage last = tp_stage;
      last.setTevColorCD(0x0 /* CPREV */, 0x2 /* C0 */);
      tev->setTevStage(2, last);
      // (its raster channel stays: TP's alpha reads the lit alpha)
      tev->setTevOrder(2, tp_order);
      tev->setTevKColorSel(2, tp_k_sel);
      tev->setTevKAlphaSel(2, tp_ka_sel);
      tev->setTevStageNum(3);
    }
  } else {
    // TP's stages stay; one more multiplies by the baked ramp: the toon band
    J3DTevStage sr = *tev->getTevStage(0);
    sr.setTevColorAB(0xF /* ZERO */, 0x0 /* CPREV */);
    sr.setTevColorCD(0x8 /* TEXC */, 0xF /* ZERO */);
    sr.setTevColorOp(0, 0, 1 /* x2: the baked ramp holds half the band */, 1,
                     0);
    sr.setAlphaABCD(7, 7, 7, 0 /* APREV */);
    sr.setTevAlphaOp(0, 0, 0, 1, 0);
    sr.setTexSel(0);
    sr.setRasSel(0);
    J3DTevOrderInfo oi;
    oi.mTexCoord = static_cast<u8>(tp_tex_gens);
    oi.mTexMap = static_cast<u8>(used_tex);
    oi.mColorChan = 0xFF;
    oi.field_0x3 = 0;
    J3DTevOrder tev_order(oi);
    tev->setTevStageNum(static_cast<u8>(tp_stages + 1));
    tev->setTevStage(tp_stages, sr);
    tev->setTevOrder(tp_stages, tev_order);
    tev->setTexNo(used_tex, baked_tex_no);
  }
  // its display list rebuilt - in a new one of the new size (TP's archive
  // models already have one, sized for TP's smaller material; single-buffered
  // as TP's loader makes them). The list embeds texture loads from j3dSys's
  // texture table: the caller sets it to this model's (TP's
  // J3DModelData::makeSharedDL does) - without it the rod drew another model's
  // textures, black.
  if (m->getSharedDisplayListObj() != nullptr) {
    m->mSharedDLObj = nullptr;
    m->newSingleSharedDisplayList(m->countDLSize());
    m->makeSharedDisplayList();
  }
  return true;
}

// J3DTexture keeps each palette's address in a private table (mpTlutDataPtr, PC
// only) with no getter: read through a layout twin (J3DTexture.h: num, pad,
// res, tlut objs, tex objs, img ptrs, tlut ptrs)
const u8* ZmTexTlutPtr(const J3DTexture* tex, u16 i) {
  struct Twin {
    void* vtbl;
    u16 num, pad;
    ResTIMG* res;
    void* tlut_obj;
    void* tex_obj;
    u8** img;
    u8** tlut;
  };
  const Twin* t = reinterpret_cast<const Twin*>(tex);
  return t->img[i] == tex->getImgDataPtr(i) ? t->tlut[i] : nullptr;
}

// A TP model shaded as his HD models: HD Link's toon recipe from one of his
// body's toon materials (four stages, the second texture coordinate looked up
// from the light - SRTG - in the toon ramp), the ramp added to its textures.
// Copies and new blocks come from heap (it must live as long as the model
// data). Returns the materials converted.
int ZmToonModelData(daPy_lk_c* b, J3DModelData* data, JKRHeap* heap,
                    const ZmToonGear& gear = {}) {
  J3DModelData* cl = b->mpCLModel->getModelData();
  J3DMaterial* ref = nullptr;
  for (u16 i = 0; i < cl->getMaterialNum() && ref == nullptr; ++i) {
    J3DMaterial* m = cl->getMaterialNodePointer(i);
    J3DTexCoord* c1 = m->getTexGenBlock()->getTexCoord(1);
    // a toon material of his body (its stage count has grown with his lighting:
    // 4, 5)
    if (m->getTevBlock()->getTevStageNum() >= 4 &&
        m->getTexGenBlock()->getTexGenNum() == 2 && c1 &&
        c1->getTexGenType() == GX_TG_SRTG &&
        m->getTevBlock()->getTexNo(1) != 0xFFFF) {
      ref = m;
    }
  }
  J3DTexture* tex = data->getTexture();
  if (ref == nullptr || tex == nullptr) {
    return 0;
  }
  ::zm::DevMatDump(data, "gear as TP loads it");
  static const bool kDevGearToonOff =
      std::getenv("ZM_DEV_GEARTOON") != nullptr &&
      std::getenv("ZM_DEV_GEARTOON")[0] == '0';
  // dev ZM_DEV_GEARTOON=0: TP's own materials (the reference in the same pose
  // and light)
  if (kDevGearToonOff) {
    return 0;
  }
  JKRHeap* old = mDoExt_setCurrentHeap(heap);
  // the ramp's header and texels copied next to TP's textures (cl's data can be
  // reloaded)
  const ResTIMG* src =
      cl->getTexture()->getResTIMG(ref->getTevBlock()->getTexNo(1));
  // I8
  const u32 size = static_cast<u32>(src->width) * static_cast<u32>(src->height);
  u8* copy = reinterpret_cast<u8*>(heap->alloc(0x20 + size, 0x20));
  std::memcpy(copy, src, sizeof(ResTIMG));
  std::memcpy(copy + 0x20,
              cl->getTexture()->getImgDataPtr(ref->getTevBlock()->getTexNo(1)),
              size);
  ResTIMG* ramp = reinterpret_cast<ResTIMG*>(copy);
  ramp->imageOffset = 0x20;
  // the same ramp with the shadow band's level baked in (2-stage form):
  // lerp(lo, hi, ramp) / 2
  u8* baked = reinterpret_cast<u8*>(heap->alloc(0x20 + size, 0x20));
  std::memcpy(baked, copy, 0x20 + size);
  {
    const J3DGXColor* k1 = ref->getTevBlock()->getTevKColor(1);
    const f32 lo = gear.lo > 0.0f ? gear.lo : (k1 ? k1->r : 140) / 255.0f,
              hi = gear.hi > 0.0f ? gear.hi : 1.0f;
    for (u32 i = 0; i < size; ++i) {
      baked[0x20 + i] = static_cast<u8>(std::min(
          255.0f, (lo + (hi - lo) * baked[0x20 + i] / 255.0f) * 127.5f + 0.5f));
    }
  }
  // TP's textures copied the same way: on PC the texels live apart from their
  // headers (J3DTexture getImgDataPtr), and a rebuilt table finds them at
  // header + imageOffset
  const u16 n = tex->getNum();
  ResTIMG** olds = new ResTIMG*[n];
  for (u16 i = 0; i < n; ++i) {
    const ResTIMG* t = tex->getResTIMG(i);
    const u32 bytes = GXGetTexBufferSize(t->width, t->height, t->format,
                                         t->mipmapEnabled ? GX_TRUE : GX_FALSE,
                                         t->mipmapEnabled ? t->mipmapCount : 0);
    // palette textures (C4/C8: the TP rod) bring their palette, which also
    // lives apart on PC
    const u32 pal = t->indexTexture
                        ? (static_cast<u32>(t->numColors) * 2 + 0x1F) & ~0x1Fu
                        : 0u;
    u8* c = reinterpret_cast<u8*>(heap->alloc(0x20 + bytes + pal, 0x20));
    std::memcpy(c, t, sizeof(ResTIMG));
    std::memcpy(c + 0x20, tex->getImgDataPtr(i), bytes);
    olds[i] = reinterpret_cast<ResTIMG*>(c);
    olds[i]->imageOffset = 0x20;
    if (pal && ZmTexTlutPtr(tex, i) != nullptr) {
      std::memcpy(c + 0x20 + bytes, ZmTexTlutPtr(tex, i),
                  static_cast<u32>(t->numColors) * 2);
      olds[i]->paletteOffset = static_cast<s32>(0x20 + bytes);
    }
  }
  tex->entryNum(n + 2);
  for (u16 i = 0; i < n; ++i) {
    tex->setResTIMG(i, *olds[i]);
  }
  tex->setResTIMG(n, *ramp);
  tex->setResTIMG(n + 1, *reinterpret_cast<ResTIMG*>(baked));
  int done = 0;
  // material display lists load this model's textures (makeSharedDL)
  j3dSys.setTexture(tex);
  for (u16 i = 0; i < data->getMaterialNum(); ++i) {
    done += ZmToonMaterial(data->getMaterialNodePointer(i), ref, n, n + 1, gear)
                ? 1
                : 0;
  }
  mDoExt_setCurrentHeap(old);
  return done;
}

// TP's band animations also turn the slingshot itself (joint 0) to suit TP
// Link's hand while he draws; on WW Link's hand that turned it sideways in the
// drawn first-person view (user). Joint 0 is held at the pose it has at rest
// after a shot (PSHOOT's end: the undrawn aim the user approved) in all three:
// its key tables point at that pose, appended to copies of the animation's
// value arrays.
void ZmSlingHoldRoot(J3DAnmTransformKey* a, const J3DTransformInfo& p,
                     JKRHeap* heap) {
  J3DAnmTransformKeyTable* t = a->mAnmTable;
  const u16 joints = a->field_0x1e;
  u32 n_s = 0, n_r = 0, n_t = 0;  // how far each value array is used
  auto end = [](const J3DAnmKeyTableBase& k) -> u32 {
    const u32 max_frame = k.mMaxFrame, off = k.mOffset, type = k.mType;
    return max_frame == 0   ? 0
           : max_frame == 1 ? off + 1
                            : off + max_frame * (type == 0 ? 3 : 4);
  };
  for (u32 i = 0; i < static_cast<u32>(joints) * 3; ++i) {
    n_s = std::max(n_s, end(t[i].mScaleInfo));
    n_r = std::max(n_r, end(t[i].mRotationInfo));
    n_t = std::max(n_t, end(t[i].mTranslateInfo));
  }
  f32* s = reinterpret_cast<f32*>(heap->alloc((n_s + 3) * sizeof(f32), 4));
  s16* r = reinterpret_cast<s16*>(heap->alloc((n_r + 3) * sizeof(s16), 4));
  f32* tr = reinterpret_cast<f32*>(heap->alloc((n_t + 3) * sizeof(f32), 4));
  if (!s || !r || !tr) {
    return;
  }
  std::memcpy(s, a->mScaleData, n_s * sizeof(f32));
  std::memcpy(r, a->mRotData, n_r * sizeof(s16));
  std::memcpy(tr, a->mTransData, n_t * sizeof(f32));
  const f32 ps[3] = {p.mScale.x, p.mScale.y, p.mScale.z};
  const s16 pr[3] = {p.mRotation.x, p.mRotation.y, p.mRotation.z};
  const f32 pt[3] = {p.mTranslate.x, p.mTranslate.y, p.mTranslate.z};
  for (int k = 0; k < 3; ++k) {
    s[n_s + k] = ps[k];
    r[n_r + k] = static_cast<s16>(pr[k] >> a->mDecShift);
    tr[n_t + k] = pt[k];
    t[k].mScaleInfo.mMaxFrame = 1;
    t[k].mScaleInfo.mOffset = static_cast<u16>(n_s + k);
    t[k].mRotationInfo.mMaxFrame = 1;
    t[k].mRotationInfo.mOffset = static_cast<u16>(n_r + k);
    t[k].mTranslateInfo.mMaxFrame = 1;
    t[k].mTranslateInfo.mOffset = static_cast<u16>(n_t + k);
  }
  a->mScaleData = s;
  a->mRotData = r;
  a->mTransData = tr;
}

// TP's slingshot model data, shaded as his HD models (loaded once into his
// resource heap)
J3DModelData* ZmSlingData(daPy_lk_c* b) {
  JKRHeap* heap = ::zm::WwResHeap();
  if (s_sling_data != nullptr && s_sling_heap == heap) {
    return s_sling_data;
  }
  s_sling_data = nullptr;
  for (J3DAnmTransform*& a : s_sling_bck) {
    a = nullptr;
  }
  s_sling_heap = heap;
  JKRHeap* old = mDoExt_setCurrentHeap(heap);
  // TP: daAlink_c::loadAramBmd(AL_PACHI, 0x2C00) - loaded with TP's 'BMWR'
  // flags, which give its materials room for four TEV stages (the toon
  // recipe's)
  u8* bmd = reinterpret_cast<u8*>(heap->alloc(0x2C00, 0x20));
  J3DModelData* data = nullptr;
  if (bmd && JKRReadIdxResource(bmd, 0x2C00, ::dRes_ID_ALANM_BMD_AL_PACHI_e,
                                ::dComIfGp_getAnmArchive())) {
    data = static_cast<J3DModelData*>(dRes_info_c::loaderBasicBmd('BMWR', bmd));
  }
  const u16 bcks[3] = {::dRes_ID_ALANM_BCK_PWAIT_e,
                       ::dRes_ID_ALANM_BCK_PRELORD_e,
                       ::dRes_ID_ALANM_BCK_PSHOOT_e};
  for (int i = 0; i < 3; ++i) {
    u8* buf = reinterpret_cast<u8*>(heap->alloc(0x2000, 0x20));
    if (buf &&
        JKRReadIdxResource(buf, 0x2000, bcks[i], ::dComIfGp_getAnmArchive())) {
      s_sling_bck[i] =
          static_cast<J3DAnmTransform*>(J3DAnmLoaderDataBase::load(buf));
    }
  }
  if (s_sling_bck[2] != nullptr && s_sling_bck[2]->getKind() == 8) {
    J3DAnmTransformKey* shoot =
        static_cast<J3DAnmTransformKey*>(s_sling_bck[2]);
    J3DTransformInfo rest;
    shoot->calcTransform(static_cast<f32>(shoot->getFrameMax()), 0, &rest);
    ::zm::Dev(
        "slingshot: root held at rot ({},{},{}) t ({:.1f},{:.1f},{:.1f})",
        static_cast<int>(rest.mRotation.x), static_cast<int>(rest.mRotation.y),
        static_cast<int>(rest.mRotation.z), static_cast<f32>(rest.mTranslate.x),
        static_cast<f32>(rest.mTranslate.y),
        static_cast<f32>(rest.mTranslate.z));
    for (J3DAnmTransform* a : s_sling_bck) {
      if (a != nullptr && a->getKind() == 8) {
        ZmSlingHoldRoot(static_cast<J3DAnmTransformKey*>(a), rest, heap);
      }
    }
  }
  if (data != nullptr) {
    const int n = ZmToonModelData(b, data, heap, ZmGearBand(true));
    ::zm::Dev("slingshot: TP model, {} of {} materials toon-shaded, {} joints",
              n, data->getMaterialNum(), data->getJointNum());
  }
  mDoExt_setCurrentHeap(old);
  s_sling_data = data;
  return data;
}
}  // namespace

// The slingshot on the button he readied (TP's slingshot is his bow here:
// sheets/items.json)
bool ZmSlingOn(daPy_lk_c* b) {
  return s_sling && b->checkBowItem(b->mEquipItem);
}

// setBowModel (port rule): TP's slingshot instead of WW's bow
BOOL zm_sling_set_model(daPy_lk_c* b) {
  s_sling = b->mReadyItemBtn <= 1 &&
            ::dComIfGp_getSelectItem(b->mReadyItemBtn) == ::dItemNo_PACHINKO_e;
  if (!s_sling) {
    return FALSE;
  }
  J3DModelData* data = ZmSlingData(b);
  if (data == nullptr || s_sling_bck[0] == nullptr) {
    s_sling = false;
    return FALSE;
  }
  JKRHeap* old_heap = b->setItemHeap();
  if (data->getJointNum() > 1) {
    data->getJointNodePointer(1)->setCallBack(ZmSlingPouchCb);
  }
  // (his items' diff flags + 4: TP's ambient each frame, as TP Link's models)
  b->mpEquipItemModel = mDoExt_J3DModel__create(data, 0x80000, 0x37221226);
  b->mSwordAnim.init(s_sling_bck[0], false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0,
                     -1, false);
  mDoExt_setCurrentHeap(old_heap);
  b->m35EC = 0.0f;
  s_sling_frame_scale = 1.0f;
  return TRUE;
}

// The bow's own animations (getItemAnimeResource, port rule): TP's band
// animation for that moment, its frames scaled to the WW one's length (WW plays
// the bow's animation in step with his arms: m35EC)
J3DAnmTransform* zm_bow_item_anime(daPy_lk_c* b, u16 idx) {
  J3DAnmTransform* ww = b->getItemAnimeResource(idx);
  if (!ZmSlingOn(b)) {
    return ww;
  }
  // TP: drawing plays PRELORD and the band stays at its end until the shot (no
  // other band animation while he holds it: d_a_alink_bow.inc changeItemBck),
  // so WW's held wait (BOWWAITA) holds PRELORD's end
  J3DAnmTransform* tp = s_sling_bck[0];
  s_sling_hold_end = false;
  if (idx == dRes_INDEX_LKANM_BCK_ARROWRELORDA_e) {
    tp = s_sling_bck[1];
  } else if (idx == dRes_INDEX_LKANM_BCK_ARROWSHOOTA_e) {
    tp = s_sling_bck[2];
  } else if (idx == dRes_INDEX_LKANM_BCK_BOWWAITA_e &&
             s_sling_bck[1] != nullptr) {
    tp = s_sling_bck[1], s_sling_hold_end = true;
  }
  if (tp == nullptr) {
    tp = s_sling_bck[0];
  }
  s_sling_cur_tp = tp;
  s_sling_frame_scale = (ww && ww->getFrameMax() > 0)
                            ? static_cast<f32>(tp->getFrameMax()) /
                                  static_cast<f32>(ww->getFrameMax())
                            : 1.0f;
  return tp;
}

// Returns the item animation's frame for WW's `frame`: unchanged for the bow;
// for the slingshot scaled to TP's band animation (PRELORD's end while he
// holds it drawn), noting how far the band is drawn (s_sling_pull).
f32 zm_item_anim_frame(daPy_lk_c* b, f32 frame) {
  if (!ZmSlingOn(b)) {
    return frame;
  }
  s_sling_pull = 0.0f;
  if (s_sling_hold_end && s_sling_bck[1] != nullptr) {
    s_sling_pull = 1.0f;
    return static_cast<f32>(s_sling_bck[1]->getFrameMax());
  }
  const f32 f = frame * s_sling_frame_scale;
  if (s_sling_cur_tp != nullptr && s_sling_cur_tp == s_sling_bck[1] &&
      s_sling_cur_tp->getFrameMax() > 0) {
    s_sling_pull = std::clamp(
        f / static_cast<f32>(s_sling_cur_tp->getFrameMax()), 0.0f, 1.0f);
  }
  return f;
}

// An item animation with fewer joints than the model would be read past its
// tracks for the rest (HD's cutfms animates the thrust effect's one bone, not
// the sword: NaN blade after a thrust, and it stayed, joint 1 then animated by
// nothing). The model keeps its bind pose (J3D's basic calc).
void zm_item_anim_entry(mDoExt_bckAnm& anm, J3DModelData* md, f32 frame) {
  J3DAnmTransform* bck = anm.getBckAnm();
  if (bck != nullptr && bck->field_0x1e < md->getJointNum()) {
    md->getJointNodePointer(0)->setMtxCalc(nullptr);
    return;
  }
  anm.entry(md, frame);
}

// First person: the band drawn on past the camera (user: its ends showed as
// fragments in view). TP pulls the pouch (joint 1) back toward TP Link's eye
// along joint 0's +y; it goes this much further (SLINGPULL=units in the tuning
// file), in step with the draw.
f32 g_zm_sling_pull = 40.0f;
// The pouch joint's callback (set in zm_sling_set_model): moves the pouch that
// far back while he is seen in first person; it does nothing otherwise.
int ZmSlingPouchCb(J3DJoint* joint, int timing) {
  if (timing != 0 || !s_sling_fp || s_sling_pull <= 0.0f) {
    return 1;
  }
  J3DModel* model = j3dSys.getModel();
  const u16 j = joint->getJntNo();
  mDoMtx_stack_c::copy(model->getAnmMtx(j));
  mDoMtx_stack_c::transM(0.0f, g_zm_sling_pull * s_sling_pull, 0.0f);
  model->setAnmMtx(j, mDoMtx_stack_c::get());
  return 1;
}

// Where the slingshot sits in his bow hand: dev ZM_DEV_LANTERN_FILE line
// SLING=x,y,z,rx,ry,rz,scale
//
// in his fist (cl_RhandA is the wrist), fork up, 10% under TP size (user)
f32 g_zm_sling_mount[7] = {6.0f, 0.0f, 0.0f, -32768.0f, 0.0f, 0.0f, 0.9f};
// the seed leaves from the fork's middle (TP: its pouch joint at rest, joint
// 0's (18.7, 1.6, 0) turned up by joint 0) - before the model's scale
// (SLINGSHOT=x,y,z)
f32 g_zm_sling_shot[3] = {-1.6f, 18.7f, 0.0f};

// Places his bow or slingshot model at `hand`, his bow hand's matrix: the
// slingshot at g_zm_sling_mount, upright along his aim while he aims. Also
// notes whether he is seen in first person (s_sling_fp).
void zm_bow_model_mtx(daPy_lk_c* b, MtxP hand) {
  if (!ZmSlingOn(b)) {
    b->mpEquipItemModel->setBaseTRMtx(hand);
    return;
  }
  s_sling_fp = b->checkPlayerNoDraw();
  mDoMtx_stack_c::copy(hand);
  mDoMtx_stack_c::transM(g_zm_sling_mount[0], g_zm_sling_mount[1],
                         g_zm_sling_mount[2]);
  mDoMtx_stack_c::XYZrotM(static_cast<s16>(g_zm_sling_mount[3]),
                          static_cast<s16>(g_zm_sling_mount[4]),
                          static_cast<s16>(g_zm_sling_mount[5]));
  if (b->checkBowAnime()) {
    // aiming: upright along his aim (WW's bow hand cants the bow as he draws; a
    // slingshot stays upright, user). In its own frame the shot leaves along
    // +x, the fork is up +y.
    cXyz pos;
    mDoMtx_stack_c::multVecZero(&pos);
    mDoMtx_stack_c::transS(pos.x, pos.y, pos.z);
    mDoMtx_stack_c::YrotM(static_cast<s16>(b->shape_angle.y + b->mBodyAngle.y));
    mDoMtx_stack_c::XrotM(b->mBodyAngle.x);
    mDoMtx_stack_c::YrotM(-0x4000);
  }
  b->mpEquipItemModel->setBaseTRMtx(mDoMtx_stack_c::get());
  const f32 s = g_zm_sling_mount[6];
  b->mpEquipItemModel->setBaseScale(cXyz(s, s, s));
}

// Ammo: TP's seeds for the slingshot, TP's arrows for the bow
u8 ZmBowAmmo(daPy_lk_c* b) {
  return ZmSlingOn(b) ? ::dComIfGs_getPachinkoNum() : ::dComIfGs_getArrowNum();
}

// makeArrow (port rule): the slingshot makes no WW arrow; a seed is in the
// pouch while TP has seeds
BOOL zm_sling_make(daPy_lk_c* b) {
  if (!ZmSlingOn(b)) {
    return FALSE;
  }
  s_sling_loaded = ::dComIfGs_getPachinkoNum() != 0;
  return TRUE;
}

// True when the slingshot is in his hand with a seed in the pouch.
bool zm_sling_loaded(daPy_lk_c* b) { return ZmSlingOn(b) && s_sling_loaded; }

// WW's draw sound for the bow (port rule): TP's slingshot sound
void zm_bow_draw_se(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (ZmSlingOn(b) && a != nullptr) {
    a->seStartOnlyReverb(Z2SE_AL_PACHINKO_DRAW);
  } else {
    b->seStartOnlyReverb(JA_SE_LK_DRAW_BOW);
  }
}

// The bow button let go (port rule): the slingshot fires TP's seed (TP
// checkUpperItemActionBow). FALSE = not the slingshot (WW's arrow).
BOOL zm_sling_shoot(daPy_lk_c* b) {
  if (!ZmSlingOn(b)) {
    return FALSE;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return TRUE;
  }
  a->seStartOnlyReverb(Z2SE_AL_PACHINKO_SHOT);
  ::dComIfGp_getVibration().StartShock(VIBMODE_S_POWER1, 1,
                                       cXyz(0.0f, 1.0f, 0.0f));
  if (s_sling_loaded && ::dComIfGs_getPachinkoNum() != 0) {
    // the seed aims from TP Link (arrowShooting): his aim and speed for the
    // moment it is made
    const u8 equip = a->mEquipItem;
    const csXyz body_angle = a->mBodyAngle;
    const csXyz shape = a->shape_angle;
    a->mEquipItem = ::dItemNo_PACHINKO_e;
    a->mBodyAngle.x = b->mBodyAngle.x;
    a->mBodyAngle.y = b->mBodyAngle.y;
    a->shape_angle.y = b->shape_angle.y;
    cXyz pos;
    const f32 sc = g_zm_sling_mount[6];
    const Vec shot = {g_zm_sling_shot[0] * sc, g_zm_sling_shot[1] * sc,
                      g_zm_sling_shot[2] * sc};
    mDoMtx_multVec(b->mpEquipItemModel->getBaseTRMtx(), &shot, &pos);
    fopAc_ac_c* seed = ::daArrow_c::makeSlingStone(a, &pos);
    a->mEquipItem = equip;
    a->mBodyAngle = body_angle;
    a->shape_angle = shape;
    if (seed != nullptr) {
      ::dComIfGp_setItemPachinkoNumCount(-1);
    }
    ::zm::Dev(
        "slingshot: seed {} from ({:.0f},{:.0f},{:.0f}) aim x {} y {}, {} seeds left",
        seed ? "shot" : "NOT made", pos.x, pos.y, pos.z,
        static_cast<int>(b->mBodyAngle.x),
        static_cast<int>(static_cast<s16>(b->shape_angle.y + b->mBodyAngle.y)),
        static_cast<int>(::dComIfGs_getPachinkoNum()));
  }
  s_sling_loaded = false;
  b->onResetFlg0(daPy_lk_c::daPyRFlg0_ARROW_SHOOT);
  return TRUE;
}

// checkNewItemChange (port rule): TP's rule for the bow's other forms on the
// other button. TP numbers the bow, its Bomb Arrows and the slingshot as
// different items, and so are the ring's bow + magic arrow (kTpBowFire..): a
// button whose item is not the one in his hand changes to it, also while aiming
// (d_a_alink.cpp checkItemChangeFromButton -> checkNewItemChange:
// ITEM_PROC_COMMON_CHANGE_ITEM -> itemEquip: TP Link leaves the aim
// (PROC_BOW_SUBJECT / MOVE -> PROC_WAIT), takes it out, and RFLG0_UNK_80 aims
// again with it). WW numbers all of them its bow (sheets/items.json), so WW's
// own check saw the same item and the button did nothing. Here: WW's take
// animation (setAnimeEquipItem) for the new button, out of the aim into WW's
// wait; at its frame WW sets the bow again and daPyRFlg0_UNK80 aims
// (checkNextBowMode). -1 = not this case.
int zm_bow_button(daPy_lk_c* b, u8 btn) {
  if (btn > 1 || b->mReadyItemBtn > 1 || btn == b->mReadyItemBtn) {
    return -1;
  }
  if (!b->checkBowItem(b->mEquipItem) ||
      !b->checkBowItem(dComIfGp_getSelectItem(btn))) {
    return -1;
  }
  const u8 in_hand = ::zm::WwRingSelect(b->mReadyItemBtn),
           other = ::zm::WwRingSelect(btn);
  if (in_hand == other) {
    return -1;  // (TP: the same item, nothing)
  }
  const bool aiming = b->mCurProc == daPy_lk_c::daPyProc_BOW_SUBJECT_e ||
                      b->mCurProc == daPy_lk_c::daPyProc_BOW_MOVE_e;
  ::zm::Dev("bow: {} pressed, item {:#x} -> {:#x}{}", btn == 0 ? "X" : "Y",
            static_cast<int>(in_hand), static_cast<int>(other),
            aiming ? ", leaves the aim" : "");
  b->mReadyItemBtn = btn;
  b->setAnimeEquipItem();
  if (!aiming) {
    return FALSE;
  }
  b->changeWaitProc();
  return TRUE;
}

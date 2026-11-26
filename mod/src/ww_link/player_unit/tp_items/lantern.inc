// TP's Lantern for WW Link (user, 2026-10-15): TP's lantern model and logic,
// carried in his relaxed left hand, swung with WW's bottle side swing
// (ANM_BINSWINGS), hung at his hip while he uses another item (TP: lit lantern
// on the waist). Included in player_unit.cc after the player code, inside
// namespace ww.
//
// TP Link's lantern is no actor: it lives in daAlink (d_a_alink_kandelaar.inc)
// - lit = FLG2_UNK_1, models mpKanteraModel (its joint 1 swings by TP's own
// pendulum callback, kandelaarModelCallBack, which also sets
// mKandelaarFlamePos) and mpKanteraGlowModel, flame/oil/scene light in
// setLight, swing hit mAtSph (AT_TYPE_LANTERN_SWING, fire). WW Link's execute
// and draw replace daAlink's, so that state stays on daAlink and is driven from
// here each frame (ZmLanternFrame) and drawn from TP Link's draw hook
// (::zm::WwLanternDraw). In his hand = lit and no WW item drawn: drawing the
// sword or another item puts it at his hip, putting that away brings it back
// (TP allUnequip).

namespace {
bool s_lantern_swing_at = false;  // in the swing's hit frames this frame
// its ring across his fist (side to side, user)
s16 s_lantern_hand_rot[3] = {0, 0x4000, 0};
cXyz s_lantern_hand_off(1.0f, 0.0f, 0.0f);  // the middle of his fist
// Its turn at his hip.
s16 s_lantern_hip_rot[3] = {0, 0x4000, 0};
// forward, up, left of his waist: his left hip at the belt
cXyz s_lantern_hip_off(1.0f, 6.0f, 18.0f);
// WW bottle swing frames the flame burns things in
f32 s_lantern_swing_from = 1.0f, s_lantern_swing_to = 8.0f;
// TP's lantern is sized for TP Link: smaller in WW Link's hand (user: 25%
// smaller). Its flame, glow and light keep TP's strength; the flame point (TP:
// a fixed 17 below the handle pivot, kandelaarModelCallBack) is scaled with the
// model so it stays inside it.
f32 s_lantern_scale = 0.75f;
// TP's lantern light on his body (::zm::g_lantern_light): from the flame moved
// up / forward / to his left in his own frame, where TP Link's flame is on TP
// Link's body (TP: 95 up, 46 forward, 36 left of his feet; eyes at 158 - x0.51
// for WW Link's eyes at 81: 49, 24, 18; his own flame hangs at about 19, 13,
// 7). mode 0 = at the flame, 1 = moved for his body only, 2 = moved for the
// world too (LANTERNLIGHT=mode,up,forward,left tuning line)
int s_lantern_light_mode = 1;
// The light's move: up, forward, left (the LANTERNLIGHT line's last values).
f32 s_lantern_light_off[3] = {30.0f, 11.0f, 11.0f};
// TP's own flame point (its pendulum's state), before the scale
cXyz s_lantern_raw_flame;
// It was lit at the last ZmLanternFrame (s_lantern_raw_flame is valid).
bool s_lantern_was_lit = false;
}  // namespace
// TP's larva / worm in his bottle (bottles.inc): x, y, z from his hand joint,
// scale, z turn - live through the tuning file's INSECT line
// (ZM_DEV_LANTERN_FILE)
//
// the worm (user: it poked out); ... z turn, x turn, y turn
f32 g_zm_insect_off[7] = {15.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f};
// the bee larva
constexpr f32 kZmLarvaOff[7] = {12.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
namespace {

// Reads the dev placement values: the ZM_DEV_LANTERN_* variables once, and the
// tuning file's lines (other items' too) on every 30th call.
void ZmLanternDevRead() {
  // dev: "x,y,z,rx,ry,rz" (offset from the joint, then turn) to place it by
  // eye; ZM_DEV_LANTERN_FILE = a file of NAME=value lines (HAND, HIP, SWING,
  // SCALE), re-read every 30 frames while he plays
  auto read = [](const char* v, cXyz& off, s16* rot) {
    int rx = 0, ry = 0, rz = 0;
    if (std::sscanf(v, "%f,%f,%f,%i,%i,%i", &off.x, &off.y, &off.z, &rx, &ry,
                    &rz) == 6) {
      rot[0] = static_cast<s16>(rx), rot[1] = static_cast<s16>(ry),
      rot[2] = static_cast<s16>(rz);
    }
  };
  auto apply = [&](const char* name, const char* v) {
    if (!std::strcmp(name, "HAND")) {
      read(v, s_lantern_hand_off, s_lantern_hand_rot);
    } else if (!std::strcmp(name, "HIP")) {
      read(v, s_lantern_hip_off, s_lantern_hip_rot);
    } else if (!std::strcmp(name, "SWING")) {
      std::sscanf(v, "%f,%f", &s_lantern_swing_from, &s_lantern_swing_to);
    } else if (!std::strcmp(name, "SCALE")) {
      s_lantern_scale = static_cast<f32>(std::atof(v));
    } else if (!std::strcmp(name, "LANTERNLIGHT")) {
      std::sscanf(v, "%i,%f,%f,%f", &s_lantern_light_mode,
                  &s_lantern_light_off[0], &s_lantern_light_off[1],
                  &s_lantern_light_off[2]);
    } else if (!std::strcmp(name, "SLING")) {
      // the slingshot in his bow hand (slingshot.inc)
      f32* m = g_zm_sling_mount;
      std::sscanf(v, "%f,%f,%f,%f,%f,%f,%f", &m[0], &m[1], &m[2], &m[3], &m[4],
                  &m[5], &m[6]);
    } else if (!std::strcmp(name, "SLINGPULL")) {
      g_zm_sling_pull = static_cast<f32>(std::atof(v));
    } else if (!std::strcmp(name, "ROD")) {
      // TP's rod on his right hand (fishing_rod.inc)
      f32* m = g_zm_rod_mount;
      std::sscanf(v, "%f,%f,%f,%f,%f,%f", &m[0], &m[1], &m[2], &m[3], &m[4],
                  &m[5]);
    } else if (!std::strcmp(name, "IBGRIP") || !std::strcmp(name, "IBHOLD")) {
      // ball_and_chain.inc
      f32* m = name[2] == 'G' ? g_zm_ib_grip : g_zm_ib_hold;
      std::sscanf(v, "%f,%f,%f,%f,%f,%f", &m[0], &m[1], &m[2], &m[3], &m[4],
                  &m[5]);
    } else if (!std::strcmp(name, "FANGAP")) {
      // quiet after the item-get fanfare (ww_link/audio/item_get_fanfare.cc)
      ::zm::g_zm_fanfare_gap = static_cast<f32>(std::atof(v));
    } else if (!std::strcmp(name, "CHESTDIST")) {
      std::sscanf(v, "%f,%f", &g_zm_chest_dist[0], &g_zm_chest_dist[1]);
    } else if (!std::strcmp(name, "TALKPITCH")) {
      g_zm_talk_pitch = static_cast<f32>(std::atof(v));
    } else if (!std::strcmp(name, "TALKEYE")) {
      g_zm_talk_eye_up = static_cast<f32>(std::atof(v));
    } else if (!std::strcmp(name, "EYEUP")) {
      g_zm_item_eye_up = static_cast<f32>(std::atof(v));
    } else if (!std::strcmp(name, "ITEMGET")) {
      // the gotten item over his hand (event_puppet.inc)
      std::sscanf(v, "%f,%f", &g_zm_item_get_up, &g_zm_item_get_in);
    } else if (!std::strcmp(name, "CROD")) {
      // the baton's tip (dominion_rod.inc)
      std::sscanf(v, "%f,%f,%f", &g_zm_crod_tip[0], &g_zm_crod_tip[1],
                  &g_zm_crod_tip[2]);
    } else if (!std::strcmp(name, "SLINGSHOT")) {
      std::sscanf(v, "%f,%f,%f", &g_zm_sling_shot[0], &g_zm_sling_shot[1],
                  &g_zm_sling_shot[2]);
    } else if (!std::strcmp(name, "INSECT")) {
      std::sscanf(v, "%f,%f,%f,%f,%f,%f,%f", &g_zm_insect_off[0],
                  &g_zm_insect_off[1], &g_zm_insect_off[2], &g_zm_insect_off[3],
                  &g_zm_insect_off[4], &g_zm_insect_off[5],
                  &g_zm_insect_off[6]);
    }
  };
  static bool s_env = false;
  if (!s_env) {
    s_env = true;
    if (const char* v = std::getenv("ZM_DEV_LANTERN_HAND")) {
      apply("HAND", v);
    }
    if (const char* v = std::getenv("ZM_DEV_LANTERN_HIP")) {
      apply("HIP", v);
    }
    if (const char* v = std::getenv("ZM_DEV_LANTERN_SWING")) {
      apply("SWING", v);
    }
  }
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_tick = 0;
  if (s_file == nullptr || (s_tick++ % 30) != 0) {
    return;
  }
  if (FILE* f = std::fopen(s_file, "r")) {
    char line[160];
    while (std::fgets(line, sizeof(line), f)) {
      if (char* eq = std::strchr(line, '=')) {
        *eq = 0;
        apply(line, eq + 1);
      }
    }
    std::fclose(f);
  }
}
}  // namespace

// True when TP Link's lantern is out and lit (false without TP Link).
bool ZmLanternLit() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && a->checkNoResetFlg2(::daPy_py_c::FLG2_UNK_1);
}

bool ZmLanternInHand(daPy_lk_c* b) {
  return ZmLanternLit() && b->mEquipItem == daPy_lk_c::daPyItem_NONE_e &&
         !ZmRodOut();
}

// checkNewItemChange (port rule): TP's Lantern on the pressed button. -1 = not
// the lantern. TP (checkNewItemChange / changeItemTriggerKeepProc): out of the
// water only; it takes the place of the item in his hand; pressed again in his
// hand it swings.
int ZmLanternButton(daPy_lk_c* b, u8 btn) {
  if (::dComIfGp_getSelectItem(btn) != ::dItemNo_KANTERA_e) {
    return -1;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return FALSE;
  }
  if (b->mCurProc == daPy_lk_c::daPyProc_SWIM_WAIT_e ||
      b->mCurProc == daPy_lk_c::daPyProc_SWIM_MOVE_e ||
      b->mCurProc == daPy_lk_c::daPyProc_SWIM_UP_e) {
    return FALSE;
  }
  if (ZmLanternInHand(b)) {
    // at an oil pot / the shop's oil / a yellow chu (bottles.inc)
    if (BOOL r = ZmLanternScoop(b)) {
      return r;
    }
    return b->procZmLanternSwing_init();
  }
  // what he held goes away; the lantern comes to his hand
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
    b->deleteEquipItem(TRUE);
  }
  if (!ZmLanternLit()) {
    // TP: out and lit (flame where his hand is, glow from nothing)
    a->setKandelaarModel();
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    ::zm::Dev("lantern: out (oil {} of {})",
              static_cast<int>(::dComIfGs_getOil()),
              static_cast<int>(::dComIfGs_getMaxOil()));
  }
  b->mReadyItemBtn = btn;
  return FALSE;
}

// A "Put away" (checkItemChangeFromButton, port rule): TP puts the hip lantern
// out first, then the item; in his hand it goes away (and out)
void ZmLanternPutAway(daPy_lk_c* b) {
  if (ZmRodPutAway(b)) {
    return;  // TP's rod first (fishing_rod.inc)
  }
  if (ZmIronballPutAway(b)) {
    return;  // TP's Ball and Chain (ball_and_chain.inc)
  }
  if (ZmCrodPutAway(b)) {
    return;  // TP's Dominion Rod (dominion_rod.inc)
  }
  if (ZmLanternLit()) {
    ::daAlink_getAlinkActorClass()->offKandelaarModel();
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    ::zm::Dev("lantern: put away");
    return;
  }
  b->setAnimeUnequip();
}

// An item taken off X and Y in TP's item wheel goes (user: the boomerang stayed
// in his hand after Y got the Dominion Rod, the lantern on his hip). TP:
// execute - the lit lantern, not in hand, on no button goes off
// (offKandelaarModel); checkItemChangeFromButton - free to act, no take-out
// playing, the item in hand on no button (checkItemSetButton == 2) ->
// allUnequip.
void ZmItemUnsetCheck(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  if (ZmLanternLit() && a->checkItemSetButton(::dItemNo_KANTERA_e) == 2) {
    a->offKandelaarModel();
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    ::zm::Dev("lantern: off X / Y - put away");
    return;
  }
  if (!b->checkModeFlg(daPy_lk_c::ModeFlg_00000004) || b->checkEquipAnime()) {
    return;
  }
  // TP's items TP Link holds for him (fishing rod, Ball and Chain, Dominion
  // Rod)
  if ((ZmRodOut() || ZmIronballOut() || ZmCrodOut()) &&
      a->checkItemSetButton(a->mEquipItem) == 2) {
    ::zm::Dev("tp item {:#x}: off X / Y - put away",
              static_cast<int>(a->mEquipItem));
    ZmLanternPutAway(b);
    return;
  }
  // his own item in hand
  // his items are < 0x100; none (0x100), the sword (0x103) ... aren't on
  // buttons
  const u16 held = b->mEquipItem;
  if (held >= daPy_lk_c::daPyItem_NONE_e) {
    return;
  }
  for (int btn = 0; btn < 2; ++btn) {
    if (dComIfGp_getSelectItem(btn) == held) {
      return;
    }
    if (b->checkBottleItem(held) &&
        ::daPy_py_c::checkBottleItem(::dComIfGp_getSelectItem(btn))) {
      return;
    }
  }
  ::zm::Dev("item {:#x}: off X / Y - put away", static_cast<int>(held));
  b->setAnimeUnequip();
}

// TP's lantern swing (procKandelaarSwing, initKandelaarSwing): WW's bottle side
// swing; a bit of oil, TP's swing sound, its fire sphere at the flame in the
// swing's hit frames
BOOL daPy_lk_c::procZmLanternSwing_init() {
  commonProcInit(daPyProc_ZM_LANTERN_SWING_e);
  current.angle.y = shape_angle.y;
  mNormalSpeed = 0.0f;
  setSingleMoveAnime(ANM_BINSWINGS, m_HIO->mItem.mBottle.m.field_0x10,
                     m_HIO->mItem.mBottle.m.field_0x14,
                     m_HIO->mItem.mBottle.m.field_0x0,
                     m_HIO->mItem.mBottle.m.field_0x1C);
  voiceStart(7);  // WW's bottle swing voice
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (::dComIfGs_getOil() != 0) {
    a->mZ2Link.getKantera().startSound(::Z2SE_AL_KANTERA_SWING, 0,
                                       a->mVoiceReverbIntensity);
  } else {
    a->mZ2Link.getKantera().startSound(::Z2SE_AL_KANTERA_OFF_SWING, 0,
                                       a->mVoiceReverbIntensity);
  }
  if (!a->checkEventRun()) {
    ::dComIfGp_setItemOilCount(-a->mpHIO->mItem.mLantern.m.mShakeOilLoss);
  }
  a->mAtSph.ResetAtHit();
  a->mAtSph.OffAtSetBit();
  a->mAtSph.SetR(50.0f);
  a->mAtSph.SetAtType(::AT_TYPE_LANTERN_SWING);
  a->mAtSph.SetAtHitMark(0);
  a->mAtSph.SetAtSe(::dCcD_SE_NONE);
  a->mAtSph.SetAtAtp(0);
  a->mAtSph.SetAtMtrl(::dCcD_MTRL_FIRE);
  ::zm::Dev("lantern: swing (oil {})", static_cast<int>(::dComIfGs_getOil()));
  return TRUE;
}

// The swing's frames: marks the frames the flame burns things in; once the
// swing animation has stopped, his next mode.
BOOL daPy_lk_c::procZmLanternSwing() {
  ZmLanternDevRead();
  const f32 frame = mFrameCtrlUnder[UNDER_MOVE0_e].getFrame();
  s_lantern_swing_at =
      frame >= s_lantern_swing_from && frame <= s_lantern_swing_to;
  if (mFrameCtrlUnder[UNDER_MOVE0_e].getRate() < 0.01f) {
    s_lantern_swing_at = false;
    return checkNextMode(0);
  }
  return TRUE;
}

// His body against the lantern (user: like TP Link's, it mustn't pass through
// him): capsules on his joints - waist to chest (his tunic's skirt), each thigh
// and shin - and the lantern's body (around its flame point) pushed out of
// them. TP's pendulum then swings on from there (it aims its joint at the flame
// point it kept), so the lantern rests against his leg. Radii include the
// lantern's (~4).
bool ZmLanternPushOut(daPy_lk_c* b, cXyz* c) {
  struct Cap {
    int from, to;
    f32 r;
  };
  static const Cap kCaps[] = {
      {CL_JNT_WAIST_JNT_e, CL_JNT_CHEST_JNT_e, 13.0f},
      {CL_JNT_LLEGA_JNT_e, CL_JNT_LLEGB_JNT_e, 9.0f},
      {CL_JNT_LLEGB_JNT_e, CL_JNT_LFOOT_JNT_e, 8.0f},
      {CL_JNT_RLEGA_JNT_e, CL_JNT_RLEGB_JNT_e, 9.0f},
      {CL_JNT_RLEGB_JNT_e, CL_JNT_RFOOT_JNT_e, 8.0f},
  };
  static f32 s_scale = [] {
    // dev: capsule radii scale
    const char* v = std::getenv("ZM_DEV_LANTERN_BODY");
    return v ? static_cast<f32>(std::atof(v)) : 1.0f;
  }();
  bool moved = false;
  for (const Cap& k : kCaps) {
    const MtxP ma = b->mpCLModel->getAnmMtx(k.from);
    const MtxP mb = b->mpCLModel->getAnmMtx(k.to);
    const cXyz a(ma[0][3], ma[1][3], ma[2][3]), e(mb[0][3], mb[1][3], mb[2][3]);
    const cXyz ab = e - a;
    const f32 len2 = ab.abs2();
    f32 t = len2 > 0.001f ? (*c - a).inprod(ab) / len2 : 0.0f;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    const cXyz q = a + ab * t;
    cXyz d = *c - q;
    const f32 r = k.r * s_scale;
    const f32 dl = d.abs();
    if (dl >= r) {
      continue;
    }
    if (dl < 0.001f) {  // on the axis: out to his side
      d.set(cM_scos(b->shape_angle.y), 0.0f, -cM_ssin(b->shape_angle.y));
    } else {
      d *= 1.0f / dl;
    }
    *c = q + d * r;
    moved = true;
  }
  return moved;
}

// After his execute: the lantern's TP state from his body (TP: setItemMatrix's
// lantern block, the swing collider in setCollision, then setLight)
void ZmLanternFrame(daPy_lk_c* b) {
  ::zm::LanternLightSet(false, nullptr, nullptr);
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || a->mpKanteraModel == nullptr) {
    return;
  }
  ZmLanternDevRead();
  const bool swinging = b->mCurProc == daPy_lk_c::daPyProc_ZM_LANTERN_SWING_e;
  if (!swinging) {
    s_lantern_swing_at = false;
  }
  if (ZmLanternLit()) {
    // under water it goes out (TP checkWaterInKandelaar: water 65 above his
    // feet)
    if (b->mWaterY > b->current.pos.y + 65.0f &&
        b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
      a->offKandelaarModel();
      b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
      ::zm::Dev("lantern: put out by the water");
    }
  }
  if (ZmLanternLit()) {
    a->simpleAnmPlay(a->mpKanteraGlowBtk);
    const bool hand = ZmLanternInHand(b);
    // its origin is the top of its ring: in his fist (an offset in the joint's
    // frame: x runs down his fingers), the lantern upright, turned with him
    // (the joint's own turn tipped the ring forward and lifted the lantern into
    // his hand, user); TP's pendulum swings it below
    const MtxP j =
        b->mpCLModel->getAnmMtx(hand ? CL_JNT_CL_LHANDA_e : CL_JNT_WAIST_JNT_e);
    const cXyz& off = hand ? s_lantern_hand_off : s_lantern_hip_off;
    const s16* rot = hand ? s_lantern_hand_rot : s_lantern_hip_rot;
    cXyz at;
    if (hand) {
      cMtx_multVec(j, &off, &at);
    } else {
      // at his hip: (forward, up, left) of his waist in his own frame (TP: on
      // his left hip)
      const cXyz fw(cM_ssin(b->shape_angle.y), 0.0f, cM_scos(b->shape_angle.y));
      const cXyz lf(fw.z, 0.0f, -fw.x);
      at.set(j[0][3] + fw.x * off.x + lf.x * off.z, j[1][3] + off.y,
             j[2][3] + fw.z * off.x + lf.z * off.z);
    }
    mDoMtx_stack_c::transS(at);
    mDoMtx_stack_c::YrotM(b->shape_angle.y);
    mDoMtx_stack_c::XYZrotM(rot[0], rot[1], rot[2]);
    mDoMtx_stack_c::scaleM(s_lantern_scale, s_lantern_scale, s_lantern_scale);
    a->mpKanteraModel->setBaseTRMtx(mDoMtx_stack_c::get());
    // TP's pendulum works on its own flame point (it read setKandelaarModel's
    // start when lit)
    if (s_lantern_was_lit) {
      a->mKandelaarFlamePos = s_lantern_raw_flame;
    }
    a->modelCalc(a->mpKanteraModel);  // TP's pendulum: mKandelaarFlamePos
    s_lantern_raw_flame = a->mKandelaarFlamePos;
    s_lantern_was_lit = true;
    // the flame point as far below the swinging joint as the smaller model's
    // flame
    const MtxP pivot = a->mpKanteraModel->getAnmMtx(1);
    const cXyz p(pivot[0][3], pivot[1][3], pivot[2][3]);
    a->mKandelaarFlamePos = p + (s_lantern_raw_flame - p) * s_lantern_scale;
    cXyz c = a->mKandelaarFlamePos;
    // kept out of his body
    if (s_lantern_scale > 0.01f && ZmLanternPushOut(b, &c)) {
      a->mKandelaarFlamePos = c;
      s_lantern_raw_flame = p + (c - p) * (1.0f / s_lantern_scale);
    }
    mDoMtx_stack_c::transS(a->mKandelaarFlamePos);
    a->mpKanteraGlowModel->setBaseTRMtx(mDoMtx_stack_c::get());
    a->modelCalc(a->mpKanteraGlowModel);
    // the swing's fire sphere (TP setCollision: oil left, in the hit frames)
    if (s_lantern_swing_at && ::dComIfGs_getOil() != 0) {
      if (a->mAtSph.ChkAtSet()) {
        a->mAtSph.MoveCAt(a->mKandelaarFlamePos);
      } else {
        a->mAtSph.OnAtSetBit();
        a->mAtSph.StartCAt(a->mKandelaarFlamePos);
      }
      ::dComIfG_Ccsp()->Set(&a->mAtSph);
      ::dComIfG_Ccsp()->SetMass(&a->mAtSph, 1);
    } else {
      a->mAtSph.ResetAtHit();
    }
  }
  if (!ZmLanternLit()) {
    s_lantern_was_lit = false;
  }
  // TP's flame, oil burn, sounds and the light he carries; swinging, TP's swing
  // flame (it checks its own swing proc)
  const auto proc = a->mProcID;
  if (swinging) {
    a->mProcID = ::daAlink_c::PROC_KANDELAAR_SWING;
  }
  // TP's light at the flame; on his body (and in mode 2 the world) from where
  // TP Link's flame is on TP Link
  const cXyz flame = a->mKandelaarFlamePos;
  const cXyz fw(cM_ssin(b->shape_angle.y), 0.0f, cM_scos(b->shape_angle.y));
  const cXyz lf(fw.z, 0.0f, -fw.x);
  const cXyz at(
      flame.x + fw.x * s_lantern_light_off[1] + lf.x * s_lantern_light_off[2],
      flame.y + s_lantern_light_off[0],
      flame.z + fw.z * s_lantern_light_off[1] + lf.z * s_lantern_light_off[2]);
  // TP's mZ2Link.framework doesn't run while WW Link does
  // (Z2LinkMgr.cpp:130-132): update reverb and mKantera's 3D position each
  // frame so setLight()'s Z2SE_AL_KANTERA_BURNING loop follows the lantern.
  a->mVoiceReverbIntensity = ::dComIfGp_getReverb(fopAcM_GetRoomNo(a));
  if (a->mZ2Link.getKantera().isAlive()) {
    const u32 map_info = (b->mAcch.ChkGroundHit() &&
                          ::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_gnd))
                             ? ::dKy_pol_sound_get(&b->mAcch.m_gnd)
                             : 0;
    a->mZ2Link.getKantera().framework(map_info, a->mVoiceReverbIntensity);
  }
  if (s_lantern_light_mode == 2) {
    a->mKandelaarFlamePos = at;
  }
  a->setLight();
  a->mKandelaarFlamePos = flame;
  a->mProcID = proc;
  const f32 light_at[3] = {at.x, at.y, at.z},
            light_flame[3] = {flame.x, flame.y, flame.z};
  ::zm::LanternLightSet(s_lantern_light_mode == 1 && ZmLanternLit(),
                        light_flame, light_at);
}

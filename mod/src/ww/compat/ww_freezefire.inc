// TP's freezing and burning as WW Link (user 2026-10-17: WW's frozen / burning
// look, TP's rules). Included in player_tu.cpp after the player code, inside
// namespace ww.
//
// TP (d_a_alink_damage.inc):
// - Freezing ice (checkIcePolygonDamage: attribute 0 8 with damage bits 0x60,
//   floor or wall): after mFreezeTime (10) frames on it (mIceDamageWaitTimer,
//   -3 a frame off it, 0 while invincible) one quarter heart and
//   procDamageInit(NULL): frozen. A wall with argument bit 0x20 (flag 0x40) -
//   or any ice wall in the air - blows him back frozen instead
//   (procCoLargeDamageInit(-5, .., 1)).
// - Ice blows (dCcD_MTRL_ICE: Freezards, ice keese / bubbles, Blizzeta): small
//   ones freeze him (procDamageInit), large / huge ones blow him back frozen
//   (procCoLargeDamageInit, FREEZE flag).
// - Frozen (procDamage, FLG1_FREEZE_DAMAGE): small damage anim at 0.5 to frame
//   7, held; timer 90, -1 a frame, -2 for each A / B press and each stick turn
//   over 0x1000; a quarter heart every 45 frames; at 0: FREEZE_RECOVER and
//   procStEscape (ANM_FROZEN_FREE from frame 7). Drawn tinted (mFreeze RGB 25
//   30 40 added to TevColor) inside an ice block particle (ZI_S_LK_FREEZ_A).
// - Fire blows (dCcD_MTRL_FIRE): the normal damage reaction, BURN_START, flames
//   on his body until they burn out or he is in water
//   (setFirePointDamageEffect).
// - Lava (procCoLavaReturn) and the freezing water at Snowpeak's top (F_SP114
//   room 0, procCoSwimFreezeReturn): TP's event and restart.
//
// WW (d_a_player_dproc.inc dProcFreezeDamage / dProcLavaDamage,
// d_a_player_particle.inc):
// - Frozen: daPyFlg1_FREEZE_STATE stops his animation where it is (animeUpdate,
//   hat) and draws him in the ice material (dMat_control_c::iceEntryDL),
//   JA_SE_LK_FREEZE, white smoke and sparkles (FREEZSMOKE00 / FREEZKIRA00 -
//   stage particles, not in common.jpc). WW has no struggle or break-out pose:
//   its freezes end in a room restart. Its frozen enemies shatter with
//   ICEHAHEN00 / ICETHAW00 and JA_SE_CM_ICE_BREAK.
// - Burning: setDamageFlameEmitter - BODYABLAZE00 on head, stomach and both
//   arms for 100 frames, JA_SE_LK_BURNING, a fire light; out in water
//   (EVAPORATION00).
// - Lava: ANM_LAVADAM (thrown up, on fire), voice 4, JA_SE_LK_FALL_MAGMA,
//   HIDARUMAFIRE (stage particle).
//
// Here: TP's rules and timing, WW's look. Frozen = WW's small damage pose
// (procDamage's DAMF / DAMB / DAML / DAMR toward the blow) played as TP to
// frame 7 and held with FREEZE_STATE (anim and hat stop), drawn in an ice tint;
// break-out (no WW pose): WW's frozen-enemy shatter and the rest of the same
// damage pose. Fire: WW's flames for TP's fire. Lava / freezing water: TP's
// event with WW Link drawn (ww_puppet.inc) in WW's lava pose / frozen.

namespace {
constexpr s16 kFreezeTime = 10;      // daAlinkHIO_damage_c0::m.mFreezeTime
constexpr s16 kFreezeTimer = 90;     // procDamageInit: mIceFreezeTimer
constexpr f32 kFreezeHoldFrame = 7;  // procDamageInit: frame_ctrl->setEnd(7)
s16 s_ice_wait = 0;                  // TP mIceDamageWaitTimer
// His stick's direction last frozen frame (a turn over 0x1000 counts).
s16 s_prev_stick = 0;
bool s_frozen_look = false;  // drawn frozen (TP FLG1_FREEZE_DAMAGE)
// -1 none; -2 the proc that follows an ice blow (taken in ZmFreezeFrame); -3
// TP's freezing water event (until a puppet frame outside it).
int s_frozen_proc = -1;  // ... while this proc runs
// The tint last written to TP Link's TevColor (ZmFreezeApplyTint).
GXColorS10 s_tint = {0, 0, 0, 0};
// WW's ice look as TP's TevColor (signed, added after his lighting: less red,
// more blue - icy)
s16 g_zm_freeze_tint[3] = {-10, 60, 150};  // dev ZM_DEV_FREEZETINT=r,g,b

// Reads ZM_DEV_FREEZETINT=r,g,b into g_zm_freeze_tint, on the first call only.
void ZmFreezeTintTune() {
  static bool s_done = false;
  if (s_done) {
    return;
  }
  s_done = true;
  if (const char* t = std::getenv("ZM_DEV_FREEZETINT")) {
    int r, g, bl;
    if (std::sscanf(t, "%d,%d,%d", &r, &g, &bl) == 3) {
      g_zm_freeze_tint[0] = static_cast<s16>(r);
      g_zm_freeze_tint[1] = static_cast<s16>(g);
      g_zm_freeze_tint[2] = static_cast<s16>(bl);
    }
  }
}

// TP's freezing ice (checkIcePolygonDamage)
bool ZmTpIcePoly(const cBgS_PolyInfo& p) {
  return ::dComIfG_Bgsp().ChkPolySafe(p) &&
         ::dComIfG_Bgsp().GetPolyAtt0(p) == 8 &&
         (::dKy_pol_argument_get(&p) & 0x60) != 0;
}

// TP's checkPolyDamage for his ice: 0 none, 1 floor, 2 wall, 3 wall that blows
// him back (argument 0x20). A damage floor that isn't ice comes first (TP: it
// wins over the walls); *angle = TP field_0x311e.
int ZmFreezePoly(daPy_lk_c* b, s16* angle) {
  if (b->mAcch.ChkGroundHit() && ZmTpDamagePolyAny(b->mAcch.m_gnd)) {
    if (!ZmTpIcePoly(b->mAcch.m_gnd)) {
      return 0;
    }
    cM3dGPla pla;
    ::dComIfG_Bgsp().GetTriPla(b->mAcch.m_gnd, &pla);
    *angle = pla.mNormal.atan2sX_Z();
    return 1;
  }
  // (his wall circles reach an ice wall he only stands at, where TP Link's no
  // longer touch it - after a freeze TP Link stands free: walls count while he
  // moves or pushes)
  if (b->mStickDistance < 0.05f && std::fabs(b->mNormalSpeed) < 1.0f) {
    return 0;
  }
  for (int i = 0; i < 3; ++i) {
    dBgS_AcchCir& c = b->mAcchCir[i];
    if (!c.ChkWallHit() || !ZmTpDamagePolyAny(c)) {
      continue;
    }
    if (!ZmTpIcePoly(c)) {
      return 0;
    }
    *angle = c.GetWallAngleY();
    return (::dKy_pol_argument_get(&c) & 0x20) ? 3 : 2;
  }
  return 0;
}

// Turns his frozen look (the ice tint) on or off; on, it ends when the proc he
// is in now ends (ZmFreezeFrame). TP Link's FLG1_FREEZE_DAMAGE follows it.
void ZmFrozenLook(daPy_lk_c* b, bool on) {
  s_frozen_look = on;
  s_frozen_proc = on ? b->mCurProc : -1;
  // TP's objects (Midna) read TP Link's
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
    if (on) {
      a->onNoResetFlg1(::daPy_py_c::FLG1_FREEZE_DAMAGE);
    } else {
      a->offNoResetFlg1(::daPy_py_c::FLG1_FREEZE_DAMAGE);
    }
  }
}

// WW's frozen-enemy shatter (WW has no pose for breaking out)
void ZmFreezeShatter(daPy_lk_c* b) {
  cXyz pos;
  mDoMtx_multVecZero(b->mpCLModel->getAnmMtx(CL_JNT_WAIST_JNT_e), &pos);
  // (sized for WW's big frozen enemies)
  static const cXyz kThawScale(0.3f, 0.3f, 0.3f);
  dComIfGp_particle_set(dPa_name::ID_AK_JN_ICEHAHEN00, &pos);
  ::ww::dComIfGp_particle_set(dPa_name::ID_AK_JN_ICETHAW00, &pos, nullptr,
                              &kThawScale);
  b->seStartMapInfo(JA_SE_CM_ICE_BREAK);
}

// WW dProcFreezeDamage_init_sub: white smoke on his arms, hat, neck and waist,
// sparkles on the last two (stage particles: the converter's link_scene.jpc)
void ZmFreezeSmoke(daPy_lk_c* b) {
  static const u16 kEffJoint[] = {CL_JNT_LARMB_JNT_e, CL_JNT_RARMB_JNT_e,
                                  CL_JNT_HATA_JNT_e, CL_JNT_NECK_JNT_e,
                                  CL_JNT_WAIST_JNT_e};
  for (int i = 0; i < 5; ++i) {
    cXyz pos;
    mDoMtx_multVecZero(b->mpCLModel->getAnmMtx(kEffJoint[i]), &pos);
    dComIfGp_particle_setP1(dPa_name::ID_IT_SN_LK_FREEZSMOKE00, &pos);
    if (i >= 3) {
      dComIfGp_particle_setP1(dPa_name::ID_IT_SN_LK_FREEZKIRA00, &pos);
    }
  }
}

// Sets or clears WW's FREEZE_STATE: his animation and hat stop while it is on.
void ZmFreezeState(daPy_lk_c* b, bool on) {
  if (on) {
    // (FADED_IN first: WW's freeze state fades the screen in from white once -
    // its room restart)
    b->onNoResetFlg1(daPy_lk_c::daPyFlg1_FREEZE_FADED_IN);
    b->onNoResetFlg1(daPy_lk_c::daPyFlg1_FREEZE_STATE);
  } else {
    b->offNoResetFlg1(daPy_lk_c::daPyFlg1_FREEZE_STATE);
  }
}

// The tint TP's draw would add (TevColor; his HD toon materials add C0):
// frozen, and building up on the ice (TP mIceDamageWaitTimer: FreezeInit ->
// Freeze)
void ZmFreezeApplyTint() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  GXColorS10 want = {0, 0, 0, 0};
  if (s_frozen_look) {
    want = {g_zm_freeze_tint[0], g_zm_freeze_tint[1], g_zm_freeze_tint[2], 0};
  } else if (s_ice_wait > 0) {
    const f32 t = static_cast<f32>(s_ice_wait) / static_cast<f32>(kFreezeTime);
    want = {static_cast<s16>(g_zm_freeze_tint[0] * t * 0.5f),
            static_cast<s16>(g_zm_freeze_tint[1] * t * 0.5f),
            static_cast<s16>(g_zm_freeze_tint[2] * t * 0.5f), 0};
  }
  a->tevStr.TevColor = want;
  s_tint = want;
}
}  // namespace

// TP's ice blows (dCcD_MTRL_ICE)
bool zm_tp_ice_hit(::dCcD_GObjInf* g) {
  return g != nullptr && g->GetAtMtrl() == ::dCcD_MTRL_ICE;
}
// TP's fire blows (dCcD_MTRL_FIRE): WW's flames (setDamageEmitter)
bool zm_tp_fire_hit(::dCcD_GObjInf* g) {
  return g != nullptr && g->GetAtMtrl() == ::dCcD_MTRL_FIRE;
}

// Frozen: TP's procDamage freeze, WW's look. dir: where the blow pushes him
// (world; TP's damage vector).
BOOL daPy_lk_c::procZmFreeze_init(s16 dir) {
  commonProcInit(daPyProc_ZM_FREEZE_e);
  mDamageWaitTimer = m_HIO->mDam.m.field_0x0;
  // WW procDamage_init's pose toward the blow
  const s16 rel = static_cast<s16>(dir - shape_angle.y);
  const int direction = getDirectionFromAngle(rel);
  daPy_ANM anm;
  if (direction == DIR_BACKWARD) {
    anm = ANM_DAMF;
  } else if (direction == DIR_LEFT) {
    anm = ANM_DAMR;
  } else if (direction == DIR_RIGHT) {
    anm = ANM_DAML;
  } else {
    anm = ANM_DAMB;
  }
  // TP: its small damage anim at mIceDamageASpeed (0.5) up to frame 7
  setSingleMoveAnime(anm, ::daAlinkHIO_damNormal_c0::m.mIceDamageASpeed, 0.0f,
                     -1, m_HIO->mDam.mDamage.m.field_0x8);
  current.angle.y = shape_angle.y;
  mNormalSpeed = 0.0f;
  speedF = 0.0f;
  mProcVar0.m34D0 = kFreezeTimer;  // TP mIceFreezeTimer
  // TP field_0x300a: frames frozen (a quarter heart every 45)
  mProcVar1.m34D2 = 0;
  mProcVar6.m3570 = 0;  // 0 freezing, 1 frozen (held), 2 breaking out
  s_prev_stick = m34DC;
  ZmFrozenLook(this, true);
  voiceStart(2);  // (TP: its freeze voice; WW's damage voice)
  seStartMapInfo(JA_SE_LK_FREEZE);
  ZmFreezeSmoke(this);
  offNoResetFlg0(daPyFlg0_UNK2);
  ::zm::Dev("freeze: frozen (anm {:#x}, pushed toward {:#x} rel {:#x})",
            static_cast<int>(anm), static_cast<int>(static_cast<u16>(dir)),
            static_cast<int>(static_cast<u16>(rel)));
  return TRUE;
}

// His frozen proc: TP's freezeTimerDamage (the timer, a quarter heart every 45
// frames, presses and stick turns shorten it), the pose held at frame 7, then
// the break out and the rest of the pose.
BOOL daPy_lk_c::procZmFreeze() {
  J3DFrameCtrl& fc = mFrameCtrlUnder[UNDER_MOVE0_e];
  mNormalSpeed = 0.0f;
  if (mProcVar6.m3570 == 2) {
    // breaking out: the rest of his damage pose (WW stand-in for TP's escape)
    // for TP's escape time (procStEscape: ANM_FROZEN_FREE frame 7 -> 59 at 1.5
    // = 35 frames, free to act from frame 35 = 19)
    ++mProcVar1.m34D2;
    const bool input =
        mStickDistance > 0.05f || (mItemTrigger & (BTN_A | BTN_B)) != 0;
    if (mProcVar1.m34D2 >= 35 || (mProcVar1.m34D2 >= 19 && input)) {
      checkNextMode(0);
    }
    return TRUE;
  }
  // TP freezeTimerDamage
  --mProcVar0.m34D0;
  ++mProcVar1.m34D2;
  if (mProcVar1.m34D2 % 45 == 0) {
    setDamagePoint(-1.0f);
  }
  if (mItemTrigger & (BTN_A | BTN_B)) {
    mProcVar0.m34D0 -= 2;
  }
  if (mStickDistance > 0.05f &&
      std::abs(static_cast<s16>(m34DC - s_prev_stick)) > 0x1000) {
    mProcVar0.m34D0 -= 2;
  }
  s_prev_stick = m34DC;
  if (mProcVar0.m34D0 < 0) {
    mProcVar0.m34D0 = 0;
  }
  if (mProcVar6.m3570 == 0 && fc.getFrame() >= kFreezeHoldFrame) {
    fc.setFrame(kFreezeHoldFrame);
    fc.setRate(0.0f);
    ZmFreezeState(this, true);  // WW: the pose and his hat stop
    mProcVar6.m3570 = 1;
  }
  if (mProcVar6.m3570 == 1 && mProcVar0.m34D0 == 0) {
    ZmFreezeState(this, false);
    ZmFrozenLook(this, false);
    ZmFreezeShatter(this);
    fc.setRate(m_HIO->mDam.mDamage.m.field_0x14);
    mProcVar6.m3570 = 2;
    // (TP: its invincibility ran out while he was frozen)
    mDamageWaitTimer = 0;
    ::zm::Dev("freeze: broke free after {} frames",
              static_cast<int>(mProcVar1.m34D2));
    mProcVar1.m34D2 = 0;
  }
  return TRUE;
}

// changeDamageProc, before WW's own damage (port rule): TP's freezing ice.
// TRUE: he froze.
BOOL zm_freeze_check(daPy_lk_c* b) {
  if (b->mCurProc == daPy_lk_c::daPyProc_ZM_FREEZE_e ||
      b->checkModeFlg(daPy_lk_c::ModeFlg_DAMAGE) || b->mDamageWaitTimer > 0 ||
      b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM) ||
      b->checkModeFlg(daPy_lk_c::ModeFlg_HANG)) {
    s_ice_wait = 0;  // TP: invincible (mDamageTimer) - the count starts again
    return FALSE;
  }
  s16 angle = 0;
  const int kind = ZmFreezePoly(b, &angle);
  if (kind == 0) {
    s_ice_wait =
        s_ice_wait > 3 ? static_cast<s16>(s_ice_wait - 3) : static_cast<s16>(0);
    return FALSE;
  }
  if (++s_ice_wait < kFreezeTime) {
    return FALSE;
  }
  s_ice_wait = 0;
  b->changePlayer(b);
  // TP: checkPolyDamage 0x80 -> the Zora Armor's weakness
  g_zm_ice_damage = true;
  b->setDamagePoint(-1.0f);
  g_zm_ice_damage = false;
  ::zm::Dev("freeze: on TP's freezing ice ({}) {} frames",
            kind == 1 ? "floor" : (kind == 2 ? "wall" : "wall, blown back"),
            static_cast<int>(kFreezeTime));
  if (kind == 3 || (kind == 2 && !b->mAcch.ChkGroundHit())) {
    // TP procCoLargeDamageInit(-5, TRUE, .., 1): blown back from the wall,
    // frozen
    b->current.angle.y = angle;
    b->procLargeDamage_init(-10, 1, 0, 0);
    ZmFrozenLook(b, true);
    b->seStartMapInfo(JA_SE_LK_FREEZE);
    ZmFreezeSmoke(b);
    return TRUE;
  }
  // (TP's damage vector for a polygon: field_0x311e, the surface's facing -
  // pushed away from it)
  return b->procZmFreeze_init(angle);
}

// changeDamageProc, an unguarded blow (port rule): TP's ice blows freeze him.
// TRUE: handled.
BOOL zm_freeze_hit(daPy_lk_c* b, int spl) {
  // TP: huge / large blows (and in the air) blow him back frozen; small ones
  // freeze him where he is
  if (spl == 7 || spl == 2 || spl == 10 || b->checkPlayerFly() || spl == 6 ||
      spl == 1 || spl == 9) {
    // WW's large damage follows (the proc changes: s_frozen_proc is set in the
    // frame)
    ZmFrozenLook(b, true);
    s_frozen_proc = -2;
    b->seStartMapInfo(JA_SE_LK_FREEZE);
    ZmFreezeSmoke(b);
    ::zm::Dev("freeze: ice blow (class {}) - blown back frozen", spl);
    return FALSE;
  }
  cXyz* v = b->getDamageVec(&b->mCyl);
  ::zm::Dev("freeze: ice blow (class {})", spl);
  return b->procZmFreeze_init(cM_atan2s(v->x, v->z));
}

// After his execute: the frozen look ends with its proc; the tint TP's draw
// would add (TevColor)
void ZmFreezeFrame(daPy_lk_c* b) {
  ZmFreezeTintTune();
  // the large damage the ice blow started
  if (s_frozen_proc == -2) {
    s_frozen_proc = b->mCurProc;
  }
  if (s_frozen_look && s_frozen_proc >= 0 && b->mCurProc != s_frozen_proc) {
    ZmFrozenLook(b, false);
  }
  if (b->mCurProc != daPy_lk_c::daPyProc_ZM_FREEZE_e &&
      b->checkNoResetFlg1(daPy_lk_c::daPyFlg1_FREEZE_STATE)) {
    ZmFreezeState(b, false);
  }
  ZmFreezeApplyTint();
  // dev ZM_DEV_FREEZE=1: frozen by an ice blow from the front every 12 s while
  // he stands (pose checks)
  // (=2: turned to face the camera first, a front view)
  static const int kDevFreezeOn = std::getenv("ZM_DEV_FREEZE")
                                      ? std::atoi(std::getenv("ZM_DEV_FREEZE"))
                                      : 0;
  static int s_t = 0;
  if (kDevFreezeOn && b->mCurProc == daPy_lk_c::daPyProc_WAIT_e &&
      ++s_t % 360 == 0) {
    ::zm::Dev("freeze: dev ice blow");
    if (kDevFreezeOn == 2) {
      b->shape_angle.y = b->current.angle.y =
          static_cast<s16>(b->shape_angle.y + 0x8000);
    }
    b->procZmFreeze_init(static_cast<s16>(b->shape_angle.y + 0x8000));
  }
}

// TP's events as WW Link (procZmPuppet): lava (procCoLavaReturn) - WW's lava
// pose, thrown up on fire; the freezing water at Snowpeak's top
// (procCoSwimFreezeReturn) - frozen as he swims. False: neither.
bool ZmPuppetFreezefire(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  // (each event frame, after what follows)
  struct Tint {
    ~Tint() { ZmFreezeApplyTint(); }
  } tint;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return false;
  }
  // (8: lava; quicksand is 4)
  if (tp_proc == ::daAlink_c::PROC_LAVA_RETURN && a->field_0x3198 == 8) {
    b->m34C2 = 0;
    if (puppet_anm != daPy_lk_c::ANM_LAVADAM) {
      // WW dProcLavaDamage_init (+ _sub): its pose, fire (HIDARUMAFIRE:
      // link_scene.jpc), voice and sound
      b->setSingleMoveAnime(daPy_lk_c::ANM_LAVADAM,
                            b->m_HIO->mRestart.m.field_0x0, 0.0f, -1,
                            b->m_HIO->mRestart.m.field_0x4);
      b->m32E4.makeEmitter(dPa_name::ID_AK_SN_HIDARUMAFIRE,
                           b->mpCLModel->getAnmMtx(CL_JNT_LINK_ROOT_e),
                           &b->current.pos, nullptr);
      b->voiceStart(4);
      b->seStartMapInfo(JA_SE_LK_FALL_MAGMA);
      puppet_anm = daPy_lk_c::ANM_LAVADAM;
      ::zm::Dev("event: WW lava burn");
    }
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_SWIM_FREEZE_RETURN) {
    b->m34C2 = 0;
    if (puppet_anm != daPy_lk_c::ANM_SWIMWAIT) {
      b->setSingleMoveAnime(daPy_lk_c::ANM_SWIMWAIT, 0.0f, 0.0f, -1, 5.0f);
      puppet_anm = daPy_lk_c::ANM_SWIMWAIT;
      ZmFrozenLook(b, true);
      // until the event ends (ZmFreezeFrame doesn't run in events)
      s_frozen_proc = -3;
      b->seStartMapInfo(JA_SE_LK_FREEZE);
      ZmFreezeSmoke(b);
      ::zm::Dev("event: WW frozen in TP's freezing water");
    }
    b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setRate(0.0f);
    return true;
  }
  if (s_frozen_proc == -3) {
    ZmFrozenLook(b, false);
  }
  return false;
}

// ZmPuppetFrame: where he is in TP's lava event - WW's throw out of the lava
// (dProcLavaDamage_init_sub: speed.y mRestart 0x8, gravity mAutoJump 0xC), from
// TP Link's place in it
void ZmPuppetFreezefirePlace(daPy_lk_c* b, ::daAlink_c* tp, cXyz* pos) {
  static f32 s_y = 0.0f, s_vy = 0.0f;
  static bool s_on = false;
  if (tp->mProcID != ::daAlink_c::PROC_LAVA_RETURN || tp->field_0x3198 != 8) {
    s_on = false;
    return;
  }
  if (!s_on) {
    s_on = true;
    s_y = 0.0f;
    s_vy = b->m_HIO->mRestart.m.field_0x8;
  }
  s_y += s_vy;
  s_vy += b->m_HIO->mAutoJump.m.field_0xC;
  if (s_y < 0.0f) {
    s_y = 0.0f;
    s_vy = 0.0f;
  }
  pos->y += s_y;
}

// The freezing water at Snowpeak's top (TP checkRestartRoom: swimming in
// F_SP114 room 0): TP's own procCoSwimFreezeReturn on TP Link - its event then
// runs it, WW Link drawn frozen (above)
void ZmFreezeWaterCheck(daPy_lk_c* b) {
  if (!b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM) ||
      std::strcmp(::dComIfGp_getStartStageName(), "F_SP114") != 0) {
    return;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || ::fopAcM_GetRoomNo(a) != 0) {
    return;
  }
  a->current.pos = b->current.pos;
  a->shape_angle.y = b->shape_angle.y;
  a->mWaterY = b->mWaterY;
  if (a->procCoSwimFreezeReturnInit()) {
    ::zm::Dev("freeze: Snowpeak's freezing water - TP's freeze return");
  }
}

// Lab: ZM_DEV_FIREJET=1 puts one of TP's fire columns (Obj_FirePillar, Goron
// Mines' lava jets: an AT capsule of fire, small blow, on 2 s / off 1 s) 200 in
// front of him (no foe: it only burns)
void WwLabFreezefire(::daAlink_c* alink) {
  static const bool kDevFireJetOn = [] {
    const char* v = std::getenv("ZM_DEV_FIREJET");
    return v && *v == '1';
  }();
  if (!kDevFireJetOn) {
    return;
  }
  static fpc_ProcID s_owner = fpcM_ERROR_PROCESS_ID_e;
  static int s_wait = 0;
  // (after a ZM_DEV_POS move, frame 30)
  if (s_owner == fopAcM_GetID(alink) || ++s_wait < 45) {
    return;
  }
  s_wait = 0;
  s_owner = fopAcM_GetID(alink);
  const s16 yaw = alink->shape_angle.y;
  cXyz pos(alink->current.pos.x + 200.0f * cM_ssin(yaw),
           alink->current.pos.y - 20.0f,
           alink->current.pos.z + 200.0f * cM_scos(yaw));
  csXyz ang(0, 0, 0);
  cXyz scale(1.0f, 2.0f, 1.0f);
  const fpc_ProcID id =
      ::fopAcM_create(fpcNm_Obj_FirePillar_e, 0xFFFFFFFFu, &pos,
                      ::fopAcM_GetRoomNo(alink), &ang, &scale, -1);
  ::zm::Dev("lab: fire column spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
            static_cast<int>(id), pos.x, pos.y, pos.z);
}

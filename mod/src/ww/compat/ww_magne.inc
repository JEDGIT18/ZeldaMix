// TP's Iron Boots on magnets for WW Link (user, 2026-10-15: build it, TP's
// rules). TP Link walks magnetic floors, walls and ceilings (Goron Mines) by
// turning his whole movement into the surface's frame: mMagneBootMtx (from the
// surface normal: setMagneBootsMtx), his step turned by it, held to the surface
// by the magnet line (commonMagneLineCheck along -mMagneBootsTopVec,
// autoGroundHit), the matrix turned a little each frame toward the polygon
// under him (curved corners carry him from floor to wall), wall checks in the
// surface plane, his model turned by it. WW's moves stay flat: after his
// posMove his step is taken as a step in the surface plane and turned onto it
// (port rule at his CrrPos); TP's own magnet math runs on TP Link (its matrix,
// line checks and setMagneBootsMtx are members), with WW Link's position and
// facing copied in and out. Included in player_tu.cpp after the player code,
// inside namespace ww.

namespace {
// The magnet holds WW Link (not set in puppet frames: TP's own magnet then).
bool s_zm_magne = false;
// the magnetic polygon he stands on (a crane's magnet moves him with it)
cBgS_PolyInfo s_zm_magne_poly;
bool s_zm_magne_poly_set = false;  // s_zm_magne_poly holds a polygon
// TP's strip edge (autoGroundHit FLG1_UNK_20000000 / field_0x3092): on a wall
// or ceiling his step left the magnet -> he is put back where he stood and
// stopped; walking on toward the edge is capped (setNormalSpeedF), until the
// line 10 ahead of his heading finds the magnet again
bool s_zm_edge = false;
// his heading when he was stopped (TP field_0x3092 = this + 0x8000)
s16 s_zm_edge_angle = 0;

// Copies WW Link's position and facing into TP Link before TP's magnet math
// runs on him.
void ZmMagneSyncIn(daPy_lk_c* b, ::daAlink_c* a) {
  a->current.pos = b->current.pos;
  a->old.pos = b->old.pos;
  a->shape_angle = b->shape_angle;
  a->current.angle = b->current.angle;
}

// Lets go of the magnet and clears TP Link's magnet state; `why` goes to the
// trace.
void ZmMagneOff(daPy_lk_c* b, const char* why) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  s_zm_magne = false;
  s_zm_magne_poly_set = false;
  s_zm_edge = false;
  if (a != nullptr) {
    a->offNoResetFlg0(::daPy_py_c::FLG0_MAGNE_BOOTS_ON);
    a->mZ2Link.setMagnetized(false);
    // off a wall or ceiling: a step out from it, the way up again (TP
    // cancelMagneBootsOn)
    if (!cBgW_CheckBGround(a->mMagneBootsTopVec.y)) {
      b->current.pos += a->mMagneBootsTopVec * 30.0f;
      b->old.pos = b->current.pos;
    }
    a->mMagneBootsTopVec = cXyz::BaseY;
    a->field_0x3114 = 0;
    a->field_0x3116 = 0;
    mDoMtx_identity(a->mMagneBootMtx);
    mDoMtx_identity(a->mMagneBootInvMtx);
  }
  ::zm::Dev("magnet: off ({})", why);
}

// TP autoGroundHit's second try: the magnet line moved back by his step (where
// he stood before it)
bool ZmMagneLineBack(::daAlink_c* a, const cXyz& s, const cXyz& e,
                     const cXyz& step) {
  cXyz s2 = s - step, e2 = e - step;
  return a->commonMagneLineCheck(&s2, &e2);
}
}  // namespace

// WW setStickData (port rule, after his stick's world angle m34E8 = stick +
// camera): on a magnet the stick goes through TP's turn into the surface frame
// (daAlink setStickData d_a_alink.cpp:9474 - field_0x2fb9 latched when the
// stick is pushed: 1 = as is, 2 = mirrored (a ceiling); a surface that turned
// over while the stick stays held keeps him going the same way: mirrored +
// 0x8000). WW's flat angle on a ceiling flipped each frame (U-turn loop,
// 2026-11-22).
namespace {
u8 s_zm_stick_mode = 0;  // TP field_0x2fb9
// the stick at his last setStickData (TP checkInputOnR: last frame's
// mMoveValue)
f32 s_zm_prev_stick = 0;
u32 s_zm_prev_stick_frame = 0;  // g_Counter's timer at that call
}  // namespace
s16 zm_magne_stick_angle(daPy_lk_c* b, s16 angle) {
  // TP: !checkInputOnR() - last frame's stick; a frame without this call
  // (event, demo, pause: TP zeroes mMoveValue there) counts as no stick
  const u32 now = static_cast<u32>(::g_Counter.mTimer);
  const bool prev_on =
      now - s_zm_prev_stick_frame == 1 && s_zm_prev_stick > 0.05f;
  s_zm_prev_stick = b->mStickDistance;
  s_zm_prev_stick_frame = now;
  if (!prev_on) {
    s_zm_stick_mode = 0;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (!s_zm_magne || a == nullptr ||
      b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    s_zm_stick_mode = 1;
    return angle;
  }
  const s16 tilt = a->field_0x3114;
  if (s_zm_stick_mode == 1 ||
      (s_zm_stick_mode == 0 && tilt != -0x8000 && tilt <= 0x6000)) {
    s_zm_stick_mode = 1;
  } else {
    s_zm_stick_mode = 2;
  }
  if ((s_zm_stick_mode == 1 && (tilt > 0x6000 || tilt == -0x8000)) ||
      (s_zm_stick_mode == 2 && tilt != -0x8000 && tilt < 0x4000)) {
    return static_cast<s16>(a->getMagneBootsLocalAngleY(angle, 0) + 0x8000);
  }
  return a->getMagneBootsLocalAngleY(angle, s_zm_stick_mode);
}

// WW setNormalSpeedF (port rule, after TP's slow carry): stopped at a strip's
// edge, his speed toward it is capped as TP's (setNormalSpeedF
// FLG1_UNK_20000000: within 90 deg of the way he was going: x (1 - cos), none
// within 0x600)
f32 zm_magne_edge_speed(daPy_lk_c* b, f32 speed) {
  if (!s_zm_edge || !s_zm_magne) {
    return speed;
  }
  const s16 d = static_cast<s16>(b->current.angle.y - s_zm_edge_angle);
  const int ad = abs(d);
  if (ad >= 0x4000) {
    return speed;
  }
  if (ad < 0x600) {
    return 0.0f;
  }
  return speed * (1.0f - cM_scos(d));
}

bool ZmMagneOn() { return s_zm_magne; }
bool zm_magne_hold(daPy_lk_c* b) {
  return s_zm_magne || b->mCurProc == daPy_lk_c::daPyProc_ZM_MAGNE_FLY_e;
}

// On a magnetic wall or ceiling (!cBgW_CheckBGround), TP
// (d_a_alink.cpp:14635,14640 -> ITEM_PROC_SET_HVYBOOTS ->
// d_a_alink_hvyboots.inc:63-66) takes Iron Boots off immediately without
// procBootsEquip and falls (procFallInit(1, 5.0f)). Floor magnets
// (cBgW_CheckBGround) keep procBootsEquip so WW bends and unequips at frame 11
// like TP.
bool zm_magne_boots_button(daPy_lk_c* b, u16 item_no) {
  if (item_no != dItemNo_IRON_BOOTS_e || !s_zm_magne ||
      !b->checkEquipHeavyBoots()) {
    return false;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || cBgW_CheckBGround(a->mMagneBootsTopVec.y)) {
    return false;
  }
  b->offNoResetFlg0(daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
  ZmMagneOff(b, "boots off");
  return b->procFall_init(1, 5.0f);
}

// After his neck look (port rule): off the floor, eased back to straight ahead
void zm_magne_neck(daPy_lk_c* b) {
  ZmHorseBody(b);  // (ww_horse.inc: TP's aim twist on Epona)
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  const bool off_floor = (s_zm_magne && a != nullptr &&
                          !cBgW_CheckBGround(a->mMagneBootsTopVec.y)) ||
                         b->mCurProc == daPy_lk_c::daPyProc_ZM_MAGNE_FLY_e;
  if (!off_floor) {
    return;
  }
  b->m3564.x = 0;
  b->m3564.y = 0;
  b->m3564.z = 0;
}

// After his ground check (port rule): standing on a magnetic polygon with the
// boots on, the magnet holds him (TP setItemAction: FLG0_MAGNE_BOOTS_ON,
// setMagneBootsMtx(ground, 1))
void zm_magne_check(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // drawn in TP Link's place (puppet: TP's own code runs Link, its own magnet
  // too - Dangoro's catch): TP Link's magnet state and position are TP's
  // (writing them made TP Link drift and drop the magnet)
  if (b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    s_zm_magne = false;
    s_zm_magne_poly_set = false;
    s_zm_edge = false;
    return;
  }
  if (a == nullptr || s_zm_magne || !b->checkEquipHeavyBoots() ||
      !b->mAcch.ChkGroundHit()) {
    return;
  }
  if (b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR) ||
      b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
    return;
  }
  if (!::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_gnd) ||
      !::daTagMagne_c::checkMagnetCode(b->mAcch.m_gnd)) {
    return;
  }
  ZmMagneSyncIn(b, a);
  a->onNoResetFlg0(::daPy_py_c::FLG0_MAGNE_BOOTS_ON);
  a->setMagneBootsMtx(&b->mAcch.m_gnd, 1);
  a->mZ2Link.setMagnetized(true);
  s_zm_magne = true;
  // (a moving magnet - Dangoro's sinking, tilting arena - carries him from the
  // first frame)
  s_zm_magne_poly.SetPolyInfo(b->mAcch.m_gnd);
  s_zm_magne_poly_set = true;
  ::zm::Dev("magnet: on at ({:.0f}, {:.0f}, {:.0f})", b->current.pos.x,
            b->current.pos.y, b->current.pos.z);
}

// At his CrrPos (port rule): held by the magnet, his flat step turned onto the
// surface, held to it, kept off its walls; TRUE = done (no flat ground check)
BOOL zm_magne_move(daPy_lk_c* b, const cXyz& start) {
  // flying to a magnet: no ground check
  if (b->mCurProc == daPy_lk_c::daPyProc_ZM_MAGNE_FLY_e) {
    return TRUE;
  }
  // (puppet: TP's magnet, zm_magne_check)
  if (!s_zm_magne || b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return FALSE;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return FALSE;
  }
  if (!b->checkEquipHeavyBoots()) {
    ZmMagneOff(b, "boots off");
    return FALSE;
  }
  // carried by a moving magnet (TP: his ground check moves him with moving
  // collision; the electromagnet cranes move - he stayed behind and fell, user)
  cXyz from0 = start;
  if (s_zm_magne_poly_set && ::dComIfG_Bgsp().ChkPolySafe(s_zm_magne_poly) &&
      ::dComIfG_Bgsp().ChkMoveBG(s_zm_magne_poly)) {
    const cXyz before = from0;
    const s16 shape_y = b->shape_angle.y, angle_y = b->current.angle.y;
    ::dComIfG_Bgsp().MoveBgTransPos(s_zm_magne_poly, true, &from0,
                                    &b->current.angle, &b->shape_angle);
    // TP MoveBgCrrPos on a magnet (d_a_alink.cpp:17890): upside down (a
    // ceiling) the magnet's turn is his mirrored
    if (a->field_0x3114 > 0x6000 || a->field_0x3114 == -0x8000) {
      b->shape_angle.y = static_cast<s16>(
          shape_y - static_cast<s16>(b->shape_angle.y - shape_y));
      b->current.angle.y = static_cast<s16>(
          angle_y - static_cast<s16>(b->current.angle.y - angle_y));
    }
    b->current.pos += from0 - before;
  }
  // his step, as WW took it on flat ground, in the surface plane
  const cXyz d = b->current.pos - from0;
  cXyz local(d.x, 0.0f, d.z), w;
  mDoMtx_multVecSR(a->mMagneBootMtx, &local, &w);
  b->current.pos = from0 + w;
  b->speed.y = 0.0f;
  b->gravity = 0.0f;
  // its walls (TP: 8 lines out from 30 above the surface, at his collision
  // radius, in its plane)
  {
    const cXyz top = a->mMagneBootsTopVec;
    cXyz from = b->current.pos + top * 30.0f;
    const f32 r = b->mAcchCir[0].GetWallR();
    s16 ang = -0x8000;
    for (int i = 0; i < 8; ++i) {
      Vec v = {r * cM_ssin(ang), 0.0f, r * cM_scos(ang)};
      cXyz out;
      mDoMtx_multVec(a->mMagneBootMtx, &v, &out);
      cXyz to = from + out;
      if (a->commonLineCheck(&from, &to)) {
        cM3dGPla pla;
        ::dComIfG_Bgsp().GetTriPla(a->mLinkLinChk, &pla);
        f32 depth = to.abs(a->mLinkLinChk.GetCross());
        cXyz n;
        mDoMtx_multVecSR(a->mMagneBootInvMtx, &pla.mNormal, &n);
        if (cBgW_CheckBWall(n.y) && n.absXZ() > 0.01f) {
          depth /= n.absXZ();
          n.x *= depth;
          n.y = 0.0f;
          n.z *= depth;
          mDoMtx_multVecSR(a->mMagneBootMtx, &n, &n);
          b->current.pos += n;
          from += n;
        }
      }
      ang += 0x2000;
    }
  }
  // held to the surface (TP autoGroundHit: 30 above it to 100 below, along its
  // normal)
  const cXyz top = a->mMagneBootsTopVec;
  cXyz s = b->current.pos + top * 30.0f;
  cXyz e = b->current.pos - top * 100.0f;
  ZmMagneSyncIn(b, a);
  if (a->commonMagneLineCheck(&s, &e)) {
    if (s_zm_edge) {
      // TP autoGroundHit, stopped at an edge last time: the same line 10 ahead
      // along his heading on the surface; the magnet there lets him go on, else
      // he stays stopped
      Vec f = {10.0f * cM_ssin(b->current.angle.y), 0.0f,
               10.0f * cM_scos(b->current.angle.y)};
      cXyz fw;
      mDoMtx_multVecSR(a->mMagneBootMtx, &f, &fw);
      cXyz s2 = s + fw, e2 = e + fw;
      if (a->commonLineCheck(&s2, &e2) &&
          ::daTagMagne_c::checkMagnetCode(a->mLinkLinChk)) {
        s_zm_edge = false;
        ::zm::Dev("magnet: edge - magnet ahead again (heading {:#x})",
                  static_cast<u16>(b->current.angle.y));
      } else {
        b->mNormalSpeed = 0.0f;
        b->speedF = 0.0f;
      }
    }
    b->current.pos = a->mMagneLineChk.GetCross();
    a->current.pos = b->current.pos;
    s_zm_magne_poly.SetPolyInfo(a->mMagneLineChk);
    s_zm_magne_poly_set = true;
    // turned toward the polygon under him (TP execute: setMagneBootsMtx(magnet
    // line, 0)); it turns his facing with the frame
    a->setMagneBootsMtx(&a->mMagneLineChk, 0);
    b->shape_angle.y = a->shape_angle.y;
    b->current.angle.y = a->current.angle.y;
    b->mAcch.SetGroundHit();
    // TP's mZ2Link.framework doesn't run while WW Link does (Z2LinkMgr.cpp:128,
    // 152-154): keep Z2Creature's 3D position / reverb current and drive the
    // magnetized boots hum loop.
    ZmZ2LinkFrameworkOnce(a, ::dKy_pol_sound_get(&a->mMagneLineChk));
    a->mZ2Link.startLinkSoundLevel(::Z2SE_AL_MAGNETIZED, 0, -1);
    static int s_trace = 0;  // dev
    if ((s_trace++ % 30) == 0) {
      ::zm::Dev(
          "magnet: pos ({:.0f}, {:.0f}, {:.0f}) up ({:.2f}, {:.2f}, {:.2f})",
          b->current.pos.x, b->current.pos.y, b->current.pos.z, top.x, top.y,
          top.z);
    }
  } else if (!cBgW_CheckBGround(top.y) &&
             ZmMagneLineBack(a, s, e, b->current.pos - from0)) {
    // TP autoGroundHit: on a wall or ceiling the step left the magnetic strip,
    // but it is under him where he stood: back there, stopped, held (TP Link
    // stops at a strip's edge; WW Link fell off it). Where he stood = TP
    // field_0x3798 = old.pos after a moving magnet carried it (MoveBgCrrPos),
    // here from0.
    if (!s_zm_edge) {
      ::zm::Dev(
          "magnet: edge - stopped at ({:.0f}, {:.0f}, {:.0f}) heading {:#x}",
          from0.x, from0.y, from0.z, static_cast<u16>(b->current.angle.y));
    }
    const s16 edge_angle = b->current.angle.y;
    b->current.pos = from0;
    a->current.pos = from0;
    b->mNormalSpeed = 0.0f;
    b->speedF = 0.0f;
    // TP: FLG0_UNK_2000 on -> setMagneBootsMtx(the line just found, 0) in its
    // execute
    s_zm_magne_poly.SetPolyInfo(a->mMagneLineChk);
    s_zm_magne_poly_set = true;
    a->setMagneBootsMtx(&a->mMagneLineChk, 0);
    b->shape_angle.y = a->shape_angle.y;
    b->current.angle.y = a->current.angle.y;
    s_zm_edge = true;
    s_zm_edge_angle = edge_angle;  // (TP: field_0x3092 is set before that turn)
    b->mAcch.SetGroundHit();
  } else {
    // dev: what the line found
    const bool any = ::dComIfG_Bgsp().LineCross(&a->mMagneLineChk);
    ::zm::Dev(
        "magnet: line ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f}) up ({:.2f},{:.2f},{:.2f}) start ({:.0f},{:.0f},{:.0f}) hit {} proc {}",
        s.x, s.y, s.z, e.x, e.y, e.z, top.x, top.y, top.z, start.x, start.y,
        start.z, static_cast<int>(any), static_cast<int>(b->mCurProc));
    ZmMagneOff(b, "no magnet under him");
    return FALSE;
  }
  return TRUE;
}

// TP's electromagnets (Obj_Mhole: its hit, AT_TYPE_40000, along its pull):
// wearing the boots he is pulled up to them (daAlink tgHitCallback ->
// checkMagneBootsFly -> procMagneBootsFly). Their hit reached WW Link as damage
// (user: knocked back, never rising). Before his execute: the hit taken as the
// pull (no damage), and if it reaches a magnet, the flight.
namespace {
// The flight's end on the magnet, its polygon and his speed toward it.
cXyz s_zm_fly_target;
cBgS_PolyInfo s_zm_fly_poly;
f32 s_zm_fly_speed = 0.0f;
}  // namespace

void ZmMagnePull(daPy_lk_c* b) {
  if (!b->mCyl.ChkTgHit()) {
    return;
  }
  dCcD_GObjInf* at = b->mCyl.GetTgHitGObj();
  if (at == nullptr || !at->ChkAtType(::AT_TYPE_40000)) {
    return;
  }
  fopAc_ac_c* mag = b->mCyl.GetTgHitAc();
  b->mCyl.ClrTgHit();  // the pull, not a blow
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || mag == nullptr || !b->checkEquipHeavyBoots() ||
      b->mCurProc == daPy_lk_c::daPyProc_ZM_MAGNE_FLY_e) {
    return;
  }
  // already up on it
  if (s_zm_magne && !cBgW_CheckBGround(a->mMagneBootsTopVec.y)) {
    return;
  }
  // TP procMagneBootsFlyInit: where the pull from the magnet crosses his plane,
  // then along it to the magnet's polygon
  const cXyz pull = *at->GetAtVecP();
  cXyz n = pull;
  if (n.abs() < 0.001f) {
    return;
  }
  n.normalizeZP();
  cM3dGPla plane(&n, -n.inprod(b->current.pos));
  cXyz far = mag->current.pos + pull, cross;
  if (!plane.crossInfLin(mag->current.pos, far, cross)) {
    return;
  }
  cXyz end = cross + pull * 2.0f;
  ZmMagneSyncIn(b, a);
  if (!a->commonMagneLineCheck(&cross, &end)) {
    return;
  }
  s_zm_fly_target = a->mMagneLineChk.GetCross();
  s_zm_fly_poly.SetPolyInfo(a->mMagneLineChk);
  if (s_zm_magne) {
    ZmMagneOff(b, "pulled up");
  }
  b->procZmMagneFly_init();
}

// Starts his flight up to the magnet ZmMagnePull found (s_zm_fly_target).
BOOL daPy_lk_c::procZmMagneFly_init() {
  commonProcInit(daPyProc_ZM_MAGNE_FLY_e);
  gravity = 0.0f;
  speed = cXyz::Zero;
  speedF = 0.0f;
  mNormalSpeed = 0.0f;
  // WW has no magnet kick: his fall pose
  setSingleMoveAnime(ANM_JMPEDS, 0.0f, 0.0f, -1, 5.0f);
  if (mEquipItem != daPyItem_SWORD_e) {
    deleteEquipItem(FALSE);
  }
  s_zm_fly_speed = 0.0f;
  voiceStart(2);
  ::zm::Dev("magnet: pulled up to ({:.0f}, {:.0f}, {:.0f})", s_zm_fly_target.x,
            s_zm_fly_target.y, s_zm_fly_target.z);
  return TRUE;
}

// TP procMagneBootsFly: speeding up toward the magnet (its tables), turned to
// land feet first; there the magnet holds him (TP: FLG0_MAGNE_BOOTS_ON, a heavy
// landing)
BOOL daPy_lk_c::procZmMagneFly() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || !checkEquipHeavyBoots() ||
      !::dComIfG_Bgsp().ChkPolySafe(s_zm_fly_poly)) {
    return procFall_init(1, 5.0f);
  }
  s_zm_fly_speed += a->mpHIO->mItem.mIronBoots.m.mMagneFlyAccelRate;
  if (s_zm_fly_speed > a->mpHIO->mItem.mIronBoots.m.mMaxMagneFlySpeed) {
    s_zm_fly_speed = a->mpHIO->mItem.mIronBoots.m.mMaxMagneFlySpeed;
  }
  gravity = 0.0f;
  speed = cXyz::Zero;
  cLib_chasePos(&current.pos, s_zm_fly_target, s_zm_fly_speed);
  old.pos = current.pos;
  if (s_zm_fly_target.abs(current.pos) < 50.0f) {
    current.pos = s_zm_fly_target;
    old.pos = current.pos;
    ZmMagneSyncIn(this, a);
    a->onNoResetFlg0(::daPy_py_c::FLG0_MAGNE_BOOTS_ON);
    a->setMagneBootsMtx(&s_zm_fly_poly, 1);
    s_zm_magne_poly.SetPolyInfo(s_zm_fly_poly);
    s_zm_magne_poly_set = true;
    a->mZ2Link.setMagnetized(true);
    s_zm_magne = true;
    shape_angle.y = a->shape_angle.y;
    current.angle.y = shape_angle.y;
    mAcch.SetGroundHit();
    ::zm::Dev("magnet: stuck to it (up {:.2f}, {:.2f}, {:.2f})",
              a->mMagneBootsTopVec.x, a->mMagneBootsTopVec.y,
              a->mMagneBootsTopVec.z);
    return procLandDamage_init(0);
  }
  return TRUE;
}

// His model turned onto the surface (port rule in setWorldMatrix: after his
// position, before his facing)
void zm_magne_concat(daPy_lk_c* b) {
  ZmSpinnerConcat(b);  // (ww_spinner.inc: riding TP's Spinner)
  ZmBoardConcat(b);    // (ww_board.inc: on TP's ice leaf)
  ZmHorseConcat(b);    // (ww_horse.inc: on TP's Epona)
  ZmSandConcat(b);     // (ww_sand.inc: sunk into TP's quicksand)
  if (!s_zm_magne) {
    return;
  }
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
    mDoMtx_stack_c::concat(a->mMagneBootMtx);
  }
}

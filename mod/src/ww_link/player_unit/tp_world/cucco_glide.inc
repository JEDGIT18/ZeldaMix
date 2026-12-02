// TP's cucco glide (user 2026-12-01): jumping off a ledge with a cucco (or
// Ooccoo Jr.) held overhead, he floats down slowly and far, steering with the
// stick; A lets go.
//
// The rules are TP's (d_a_alink.cpp procAutoJumpInit / procAutoJump, a held
// cucco = checkGrabGlide), with TP's own numbers read from TP Link's settings:
// - the jump leaves at TP's cucco angle and start speed;
// - ahead he gains up to TP's cucco speed (the stick pulled back slows him);
// - from the top of the jump: gravity -1 and TP's cucco fall speed, no fall
//   damage, the stick turns him, "Let go" on A drops the cucco and he falls;
// - with the Iron Boots on: TP's normal gravity at two thirds of its fall
//   speed;
// - a golden cucco jumps as without one, then glides at 30 ahead and 10 down;
//   at Lanayru Spring (F_SP115) every cucco is 27 ahead and 10 down.
// The jump and the fall are WW's own (procAutoJump: his ledge jump with a load
// in hand, WW's fall pose under his overhead carry).
// Not his: TP's updrafts under a glide (TP Link's wind is not worked out for
// him).
// Included in player_unit.cc after the player code, inside namespace ww.

namespace {
// This ledge jump began with a cucco in hand: TP's cucco jump.
bool s_cucco_jump = false;
// ... and is past its top: TP's slow fall is on.
bool s_cucco_glide = false;
// TP's speeds for this jump: ahead (most) and down (most, negative).
f32 s_cucco_ahead = 0.0f, s_cucco_fall = 0.0f;

// The cucco or Ooccoo Jr. in his hands; null when he holds anything else.
fopAc_ac_c* CuccoHeld(daPy_lk_c* b) {
  fopAc_ac_c* held = b->mActorKeepGrab.getActor();
  if (held == nullptr) {
    return nullptr;
  }
  const s16 name = fopAcM_GetName(held);
  return name == ::fpcNm_NI_e || name == ::fpcNm_NPC_TKJ2_e ? held : nullptr;
}

// The glide is over: WW's own fall speed again (its gravity comes back with
// his next move).
void CuccoEnd(daPy_lk_c* b) {
  if (s_cucco_glide) {
    b->gravity = b->m_HIO->mAutoJump.m.field_0xC;
    b->maxFallSpeed = b->m_HIO->mAutoJump.m.field_0x10;
    ::zm::Dev("cucco: glide over at ({:.0f}, {:.0f}, {:.0f})", b->current.pos.x,
              b->current.pos.y, b->current.pos.z);
  }
  s_cucco_jump = s_cucco_glide = false;
}
}  // namespace

// setGrabItemPos (port rule): a cucco stays in his hands in the air. WW lets a
// load drift up to 40 off his hands while he falls (a pot dropping with
// him); he hangs from a cucco, so it floated a head above his hands for the
// whole glide (user 2026-12-01).
bool ZmCuccoInHand(daPy_lk_c* b) { return CuccoHeld(b) != nullptr; }

// procAutoJump_init (port rule), after WW's jump speeds: TP's cucco jump.
void ZmCuccoJumpInit(daPy_lk_c* b) {
  s_cucco_jump = s_cucco_glide = false;
  fopAc_ac_c* held = CuccoHeld(b);
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (held == nullptr || a == nullptr) {
    return;
  }
  const auto& tp = a->mpHIO->mAutoJump.m;
  s_cucco_jump = true;
  s_cucco_fall = -10.0f;
  if (fopAcM_GetName(held) == ::fpcNm_NI_e &&
      reinterpret_cast<::ni_class*>(held)->checkGold()) {
    s_cucco_ahead = 30.0f;
    ::zm::Dev(
        "cucco: jump with a golden cucco (WW's jump, glide {:.0f} / {:.0f})",
        s_cucco_ahead, s_cucco_fall);
    return;
  }
  if (std::strcmp(::dComIfGp_getStartStageName(), "F_SP115") == 0) {
    s_cucco_ahead = 27.0f;
  } else {
    s_cucco_ahead = tp.mCuccoJumpMaxSpeed;
    s_cucco_fall = tp.mCuccoFallMaxSpeed;
  }
  // TP: his speed at the edge (between TP's least jump speed and the cucco
  // speed) times TP's jump rate, at the cucco angle up; ahead from the cucco
  // start speed. His run speed counts as TP Link's would.
  f32 speed_f =
      b->speedF * (a->mpHIO->mMove.m.mMaxSpeed / b->m_HIO->mMove.m.field_0x18);
  if (speed_f > s_cucco_ahead || tp.mAlwaysMaxSpeedJump) {
    speed_f = s_cucco_ahead;
  } else if (speed_f < tp.mMinJumpSpeed) {
    speed_f = tp.mMinJumpSpeed;
  }
  b->speed.y = speed_f * tp.mJumpSpeedRate * cM_ssin(tp.mCuccoJumpAngle);
  b->mNormalSpeed = tp.mCuccoStartSpeed;
  ::zm::Dev(
      "cucco: jump (TP speed {:.1f}: up {:.1f}, ahead {:.1f} -> {:.1f}, fall {:.1f}) at ({:.0f}, {:.0f}, {:.0f})",
      speed_f, b->speed.y, b->mNormalSpeed, s_cucco_ahead, s_cucco_fall,
      b->current.pos.x, b->current.pos.y, b->current.pos.z);
}

// procAutoJump (port rule), in place of WW's speed ahead: TP's cucco glide
// for this frame. False: no cucco jump (WW's own speeds).
bool ZmCuccoGlideFrame(daPy_lk_c* b) {
  if (!s_cucco_jump) {
    return false;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (CuccoHeld(b) == nullptr || a == nullptr) {
    CuccoEnd(b);
    return false;
  }
  const int dir = b->getDirectionFromCurrentAngle();
  const bool stick = b->mStickDistance > 0.05f;
  if (stick && dir == daPy_lk_c::DIR_BACKWARD) {
    cLib_chaseF(&b->mNormalSpeed, 0.0f, b->mStickDistance * 0.2f);
  } else {
    cLib_chaseF(&b->mNormalSpeed, s_cucco_ahead, 0.1f);
  }
  if (!s_cucco_glide && b->speed.y < -b->gravity) {
    s_cucco_glide = true;
    ::zm::Dev("cucco: glide from ({:.0f}, {:.0f}, {:.0f})", b->current.pos.x,
              b->current.pos.y, b->current.pos.z);
  }
  if (!s_cucco_glide) {
    return true;
  }
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_LET_GO, 0);
  if (b->doTrigger()) {
    b->freeGrabItem();
    ::zm::Dev("cucco: let go");
    CuccoEnd(b);
    return false;
  }
  if (!a->checkBootsOrArmorHeavy()) {
    b->m35F0 = b->current.pos.y;  // (TP mFallHeight: no fall damage)
    b->gravity = -1.0f;
    b->maxFallSpeed = s_cucco_fall;
  } else {
    const auto& tp = a->mpHIO->mAutoJump.m;
    b->gravity = tp.mGravity;
    b->maxFallSpeed = tp.mMaxFallSpeed * 0.6666667f;
  }
  if (stick && dir != daPy_lk_c::DIR_BACKWARD) {
    cLib_addCalcAngleS(&b->current.angle.y, b->m34E8, 5, 200, 50);
    b->shape_angle.y = b->current.angle.y;
  }
  return true;
}

// Before his update (body.inc WwBodyExecute): the glide ends with the jump
// (landed, into water, hit).
void ZmCuccoGlidePre(daPy_lk_c* b) {
  if (s_cucco_jump && b->mCurProc != daPy_lk_c::daPyProc_AUTO_JUMP_e) {
    CuccoEnd(b);
  }
}

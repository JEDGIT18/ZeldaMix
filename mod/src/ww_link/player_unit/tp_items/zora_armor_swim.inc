// The Zora Armor under water for WW Link (user 2026-10-17: swim freely like TP
// Link, TP's logic, his own swim animations). TP Link (d_a_alink_swim.inc,
// d_a_alink.cpp posMove), Zora Armor on, no boots:
// - at the surface A = Dive (setSpeedAndAngleSwim BUTTON_STATUS_DIVE;
//   procSwimDive ends with speed.y = mMaxFallSpeed and the pitch held at 0x2800
//   while ANM_SWIM_ZORA_START plays)
// - under water A = Swim (BUTTON_STATUS_SWIM); holding it (checkSwimButtonMove)
//   swims - the Zora swim (field_0x2f98 4) lasts 30 frames after it is let go
//   (field_0x3000)
// - swimming: the stick pitches (setSwimMoveAnime: 13653 * cos(stick), addCalc
//   5 0x200 0x80) and turns (setSpeedAndAngleSwim: shape + 16384 * sin(stick),
//   underwater turn rates); forward speed gains 3 * cos(turn) a frame up to
//   mMaxSpeed (mUnderwaterMaxSpeed, each A press +0.75 up to +
//   mUnderwaterButtonAdditionalSpeed, else back by 0.4); posMove moves speed *
//   cos(pitch) along the ground and -speed * sin(pitch) up
// - not swimming: deeper than mNormalBuoyancyWaterDepth he hovers
//   (mZoraClothesBuoyancy, never sinking), above it the normal buoyancy floats
//   him up
// - checkSwimUpAction: rising (speed.y >= 0) within mFloatUpHeight of the
//   surface, he surfaces
// WW's swim procs give the rest (horizontal swimming when not Zora-swimming,
// his swim animations). Included in player_unit.cc after
// iron_boots_underwater.inc, inside namespace ww.

namespace {
s16 s_zs_pitch = 0;  // TP field_0x3080: + is nose down
int s_zs_timer = 0;  // TP field_0x3000: Zora swim frames left after A is let go
// TP field_0x3010 == 1: the dive's pitch, held while ANM_SWIM_ZORA_START plays
int s_zs_dive_lock = 0;
f32 s_zs_speed = 0.0f;  // his speed along the pitch
f32 s_zs_max = 0.0f;    // TP mMaxSpeed while Zora-swimming
// his heading at the end of the last Zora-swim frame (WW's swim turned it
// since)
s16 s_zs_yaw = 0;
bool s_zs_tilted = false;  // his body is tilted (shape_angle.x)

// His body tilted to the swim's pitch (user: show which way he swims; TP turns
// its root joint, setOldRootQuaternion): WW's setWorldMatrix turns his model by
// shape_angle.x after his heading
void ZmZoraTilt(daPy_lk_c* b, s16 target) {
  cLib_addCalcAngleS(&b->shape_angle.x, target, 4, 0x800, 0x80);
  s_zs_tilted = b->shape_angle.x != 0;
}

// Returns TP Link's swim values (its HIO swim block).
const ::daAlinkHIO_swim_c1* ZmTpSwim(::daAlink_c* a) {
  return &a->mpHIO->mSwim.m;
}

// TP keeps him off the bed under the surface (checkSwimUpAction,
// d_a_alink_swim.inc:503-533): his place at least field_0x3480 over the ground
// - mStartHeight (140; a swim starts with it), 65 Zora-swimming, eased back by
// cLib_addCalc 0.5 / 15 / 1. His place swimming is ~98 over his feet, walking
// it is his feet: the Iron Boots taken off on the bed left him sunk in it up to
// the neck (WW's own rule, ground + 84.9, waits for a fall onto the ground; the
// Zora Armor hovers, so none came until he swam down). From WW's 84.9 (where
// his feet are) up to TP's in a few frames. That only in water TP swims in
// (deeper than mStartHeight): WW swims from 90 deep, where 140 would lift him
// out of it. Zora-swimming: WW's 84.9 instead of TP's 65 (his body hangs lower
// than TP Link's, stretched out).
constexpr f32 kZsFloorWw = 84.9f;
// The floor height over the bed in use now (eased from kZsFloorWw to TP's).
f32 s_zs_floor = kZsFloorWw;
u32 s_zs_floor_at = 0;  // frame of the last swim under the surface

// Keeps him at least s_zs_floor over the bed by the rule above; called each
// frame he swims under the surface. `zora_swim`: he is Zora-swimming.
void ZmZoraFloor(daPy_lk_c* b, const ::daAlinkHIO_swim_c1* sw, bool zora_swim) {
  const u32 now = static_cast<u32>(g_Counter.mTimer);
  if (now - s_zs_floor_at > 1) {
    s_zs_floor = kZsFloorWw;
  }
  s_zs_floor_at = now;
  if (zora_swim) {
    s_zs_floor = kZsFloorWw;
  } else {
    cLib_addCalc(&s_zs_floor, sw->mStartHeight, 0.5f, 15.0f, 1.0f);
  }
  const f32 g = b->mAcch.GetGroundH();
  if (g == -G_CM3D_F_INF ||
      (!zora_swim && b->mWaterY - g <= sw->mStartHeight) ||
      b->current.pos.y - s_zs_floor >= g) {
    return;
  }
  b->current.pos.y = g + s_zs_floor;
  if (b->speed.y < -1.0f) {
    b->speed.y = -1.0f;
  }
}

// Returns whether TP's Zora Armor swim applies: TP Link has the Zora Armor's
// ability and he is not heavy in the water (ZmWaterHeavy). `*out` receives
// TP Link then, and is left as it was otherwise.
bool ZmZoraFree(daPy_lk_c* b, ::daAlink_c** out) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || !a->checkZoraWearAbility() || ZmWaterHeavy(b)) {
    return false;
  }
  *out = a;
  return true;
}
}  // namespace

// At the surface, in WW's swim wait / move: A = Dive
BOOL ZmZoraDive(daPy_lk_c* b) {
  ::daAlink_c* a;
  if (!ZmZoraFree(b, &a)) {
    return FALSE;
  }
  const ::daAlinkHIO_swim_c1* sw = ZmTpSwim(a);
  // water deep enough to swim in, from its bed (at the surface his feet are
  // level with it)
  if (b->mWaterY - b->mAcch.GetGroundH() <= sw->mStartHeight) {
    return FALSE;
  }
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_DIVE, 0);
  if (!b->doTrigger()) {
    return FALSE;
  }
  // under the surface: WW's swim procs call changeSwimUpProc
  b->offNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
  b->speed.y = sw->mMaxFallSpeed;
  s_zs_pitch = 0x2800;
  s_zs_dive_lock = 30;
  s_zs_timer = 30;
  s_zs_speed = b->mNormalSpeed;
  s_zs_max = sw->mUnderwaterMaxSpeed;
  s_zs_yaw = b->shape_angle.y;
  ::zm::Dev("zora: dive");
  return FALSE;
}

// hookshot_swimming.inc: aiming the Clawshot while swimming
bool ZmSwimhookOn(daPy_lk_c* b);
void ZmSwimhookFrame(daPy_lk_c* b);

// Into the water from the air (WW changeSwimProc): TP's entry speed
// (checkSwimAction, d_a_alink_swim.inc:422-431): 0.75 of the fall, no faster
// than getSwimMaxFallSpeed (mStandingMaxFallSpeed, not Zora-swimming). WW's own
// is up to 50 a frame, which WW's strong buoyancy brings back up; TP's posMove
// under the Zora Armor takes 1 a frame off it and hovers from
// mNormalBuoyancyWaterDepth down: he sank ~1200 deep and stayed there where TP
// Link comes straight up.
void ZmZoraWaterEntry(daPy_lk_c* b) {
  ::daAlink_c* a;
  if (!ZmZoraFree(b, &a)) {
    return;
  }
  const f32 was = b->speed.y;
  b->speed.y = std::min(0.0f, std::max(0.75f * b->mOldSpeed.y,
                                       ZmTpSwim(a)->mStandingMaxFallSpeed));
  ::zm::Dev(
      "zora: into the water from the air, speed {:.1f} (WW {:.1f}, fall {:.1f})",
      b->speed.y, was, b->mOldSpeed.y);
}

// Under the surface, from WW's changeSwimUpProc: -1 = not the Zora Armor (WW's
// own), else its result
int ZmZoraSwimUp(daPy_lk_c* b) {
  ::daAlink_c* a;
  if (!ZmZoraFree(b, &a)) {
    s_zs_timer = s_zs_dive_lock = 0;
    s_zs_pitch = 0;
    if (s_zs_tilted) {
      ZmZoraTilt(b, 0);
    }
    return -1;
  }
  const ::daAlinkHIO_swim_c1* sw = ZmTpSwim(a);
  // (A is Back / its own there: he only hovers or rises)
  const bool hook_aim = ZmSwimhookOn(b);
  if (hook_aim) {
    s_zs_timer = 0;
  }
  if (!hook_aim) {
    ::dComIfGp_setDoStatus(::BUTTON_STATUS_SWIM, 0);
  }
  const bool held = !hook_aim && b->doButton() != 0;
  const bool was_swimming = s_zs_timer > 0;
  if (held) {
    s_zs_timer = 30;
  }
  const bool zora_swim = held || s_zs_timer > 0;
  if (!held && s_zs_timer > 0) {
    --s_zs_timer;
  }
  const bool stick_on = b->mStickDistance > 0.05f;
  if (zora_swim) {
    if (!was_swimming) {  // starting: from his speed and heading now
      s_zs_speed = b->mNormalSpeed;
      s_zs_max = sw->mUnderwaterMaxSpeed;
      s_zs_yaw = b->shape_angle.y;
    }
    // WW's swim turned him toward the stick (camera relative) this frame
    b->shape_angle.y = s_zs_yaw;
    // pitch: the stick's up / down (TP setSwimMoveAnime)
    if (s_zs_dive_lock > 0) {
      --s_zs_dive_lock;
      cLib_addCalcAngleS(&s_zs_pitch, 0x2800, 5, 0x1000, 0x100);
    } else {
      const s16 target =
          stick_on ? static_cast<s16>(13653.0f * cM_scos(b->m34DC)) : 0;
      cLib_addCalcAngleS(&s_zs_pitch, target, 5, 0x200, 0x80);
    }
    // turn: the stick's left / right (TP setSpeedAndAngleSwim, Zora swim)
    const s16 before = b->shape_angle.y;
    if (stick_on) {
      cLib_addCalcAngleS(
          &b->shape_angle.y,
          static_cast<s16>(b->shape_angle.y + 16384.0f * cM_ssin(b->m34DC)),
          sw->mUnderwaterTurnRate, sw->mUnderwaterMaxTurn,
          sw->mUnderwaterMinTurn);
    }
    b->current.angle.y = b->shape_angle.y;
    // top speed: each A press +0.75 (TP setSwimMoveAnime field_0x2f98 4), else
    // back to the base
    const f32 top =
        sw->mUnderwaterMaxSpeed + sw->mUnderwaterButtonAdditionalSpeed;
    if (s_zs_max < sw->mUnderwaterMaxSpeed) {
      s_zs_max = sw->mUnderwaterMaxSpeed;
    } else if (b->doTrigger()) {
      s_zs_max = std::min(s_zs_max + 0.75f, top);
    } else {
      cLib_chaseF(&s_zs_max, sw->mUnderwaterMaxSpeed, 0.4f);
    }
    // speed (TP setNormalSpeedF: + 3 * cos(turn) up to the top, over it slow by
    // mDeceleration)
    if (s_zs_speed > s_zs_max) {
      s_zs_speed = std::max(s_zs_max, s_zs_speed - sw->mDeceleration);
    } else {
      s_zs_speed = std::min(
          s_zs_max, s_zs_speed + 3.0f * cM_scos(static_cast<s16>(
                                            b->shape_angle.y - before)));
    }
    if (s_zs_speed < 0.0f) {
      s_zs_speed = 0.0f;
    }
    // TP posMove: along the ground speed * cos(pitch), up -speed * sin(pitch)
    b->mNormalSpeed = s_zs_speed * cM_scos(s_zs_pitch);
    b->speed.y = -s_zs_speed * cM_ssin(s_zs_pitch);
    s_zs_yaw = b->shape_angle.y;
  } else {
    s_zs_pitch = 0;
    s_zs_dive_lock = 0;
    // TP posMove, not Zora-swimming: hover deep down, float up near the surface
    if (b->speed.y > sw->mMaxFloatUpSpeed) {
      b->speed.y = sw->mMaxFloatUpSpeed;
    } else if (b->speed.y < sw->mStandingMaxFallSpeed) {
      b->speed.y += 1.0f;
    } else if (b->mWaterY > b->current.pos.y + sw->mNormalBuoyancyWaterDepth) {
      b->speed.y += sw->mZoraClothesBuoyancy;
      if (b->speed.y < 0.0f) {
        b->speed.y = 0.0f;
      }
    } else {
      b->speed.y += sw->mBuoyancy;
    }
    if (b->speed.y > sw->mMaxFloatUpSpeed) {
      b->speed.y = sw->mMaxFloatUpSpeed;
    }
  }
  ZmZoraTilt(b, zora_swim ? s_zs_pitch : 0);
  // TP checkSwimUpAction: rising near the surface, he surfaces
  if (b->speed.y >= 0.0f &&
      b->mWaterY - b->current.pos.y < sw->mFloatUpHeight) {
    s_zs_timer = s_zs_dive_lock = 0;
    s_zs_pitch = 0;
    b->shape_angle.x = 0;
    s_zs_tilted = false;
    return b->procSwimUp_init(TRUE);
  }
  ZmZoraFloor(b, sw, zora_swim);  // (TP: after that check)
  return FALSE;
}

// After his frame: upright again once he is no longer swimming under the
// surface (out on the shore, at the surface, a cutscene)
void ZmZoraTiltGuard(daPy_lk_c* b) {
  ZmSwimhookFrame(b);
  if (!s_zs_tilted) {
    return;
  }
  if (b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM) &&
      !b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100)) {
    return;
  }
  b->shape_angle.x = 0;
  s_zs_tilted = false;
}

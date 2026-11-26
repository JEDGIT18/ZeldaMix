// TP's throw damage as WW Link (user 2026-10-18): TP actors call
// daPy_py_c::setThrowDamage(angle, speedH, speedV, damage, anyTime, kind)
// (throw_damage.cc hands it here). TP (d_a_alink_damage.inc checkDamageAction):
// anyTime (ERFLG0_UNK_40) applies even during an event, otherwise (UNK_80) only
// when none runs (checkEventRun); kind 1 = commonFallInit(4) (a fall), 2 =
// procOctaIealSpitInit (spat out), else procCoLargeDamageInit(-3): flight along
// `angle` at TP's speeds, TP's large-damage gravity and deceleration
// (daAlinkHIO_damLarge_c0), setDamagePointNormal(damage), its direction (front
// / back / left / right) from the angle against Link's facing
// (getDirectionFromAngle), then the get-up. LOOK = WW: WW's large damage
// (procLargeDamage: WW's flight / landing / get-up animations, WW's
// direction-from-angle choice, procLargeDamage_init(-10)) for kinds 0 and 2,
// WW's fall for kind 1, moved at TP's speeds, gravity and deceleration, TP's
// damage through TP's damage path (ZmDamagePoint). TP's flight state
// (MODE_JUMP -> checkPlayerFly, FLG1_THROW_DAMAGE -> checkThrowDamage: the
// Goron waits for him to land before it decides, TP's camera follows the throw)
// is mirrored on TP Link. A thrower's demo camera (the trail Goron's) starts an
// event right after: his flight stays his (tp_player_hooks.cc handoff:
// WwBodyOwnEvent) until he is back up.
// Included in player_unit.cc after the player code, inside namespace ww.

namespace {
// The last setThrowDamage request (`req`: waiting for his next frame), its
// values as named above, and the throw it started.
struct ZmThrowDamage {
  bool req = false;
  s16 angle = 0;
  f32 h = 0.0f;
  f32 v = 0.0f;
  int damage = 0;
  int any_time = 0;
  int kind = 0;
  bool active = false;  // in the procs the throw started
  bool flying = false;  // TP's flight flags mirrored on TP Link (ours to clear)
  cXyz from;            // (dev trace)
};
// The throw now (one at a time).
ZmThrowDamage s_td;
}  // namespace

// TP's setThrowDamage for him (throw_damage.cc): keeps the request for
// ZmThrowDamagePre and marks TP Link flying at once.
void ZmThrowDamageRequest(s16 angle, f32 h, f32 v, int damage, int any_time,
                          int kind) {
  s_td.req = true;
  s_td.angle = angle;
  s_td.h = h;
  s_td.v = v;
  s_td.damage = damage;
  s_td.any_time = any_time;
  s_td.kind = kind;
  // TP Link would be flying from his next frame on (PROC_LARGE_DAMAGE /
  // PROC_FALL: MODE_JUMP): the trail Goron checks checkPlayerFly from its next
  // frame, which may come before his
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
    a->onModeFlg(::daAlink_c::MODE_JUMP);
    a->onNoResetFlg1(::daPy_py_c::FLG1_THROW_DAMAGE);
    s_td.flying = true;
  }
}

// Returns whether he is in the procs his throw started (the fall's or the
// large damage's).
static bool ZmThrowProc(const daPy_lk_c* b) {
  if (s_td.kind == 1) {
    return b->mCurProc == daPy_lk_c::daPyProc_FALL_e ||
           b->mCurProc == daPy_lk_c::daPyProc_LAND_e;
  }
  return b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_e ||
         b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_UP_e ||
         b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_WALL_e;
}

// His flight is his, not TP Link's, while a thrower's event runs
// (tp_player_hooks.cc handoff) - until he is up: WW's get-up then waits for the
// event's end (procLargeDamageUp: dComIfGp_evmng_cutEnd), and the rest of the
// event (the trail Goron's talk) is TP Link's, WW Link drawn for him
bool ZmThrowOwnEvent(daPy_lk_c* b) {
  if (b == nullptr) {
    return false;
  }
  if (s_td.req) {
    return true;
  }
  if (!s_td.active || !ZmThrowProc(b)) {
    return false;
  }
  return !(b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_UP_e &&
           b->mProcVar0.m34D0 <= 0 &&
           b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getRate() < 0.01f);
}

// Turns TP's flight flags on TP Link (MODE_JUMP, FLG1_THROW_DAMAGE) on or off
// when they change.
static void ZmThrowFlags(bool on) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || on == s_td.flying) {
    return;
  }
  s_td.flying = on;
  if (on) {
    a->onModeFlg(::daAlink_c::MODE_JUMP);
    a->onNoResetFlg1(::daPy_py_c::FLG1_THROW_DAMAGE);
  } else {
    a->offModeFlg(::daAlink_c::MODE_JUMP);
    a->offNoResetFlg1(::daPy_py_c::FLG1_THROW_DAMAGE);
  }
}

// Before his frame (body.inc): the throw TP Link's checkDamageAction would
// start, then TP's flight
void ZmThrowDamagePre(daPy_lk_c* b) {
  if (b == nullptr) {
    return;
  }
  if (s_td.req) {
    s_td.req = false;
    // (TP: commonProcInitNotSameProc)
    const bool same_proc =
        s_td.kind == 1 ? b->mCurProc == daPy_lk_c::daPyProc_FALL_e
                       : b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_e;
    if (same_proc || (!s_td.any_time && ::dComIfGp_event_runCheck())) {
      ::zm::Dev("throw damage: ignored ({})",
                same_proc ? "already thrown" : "event running");
      ZmThrowFlags(s_td.active && ZmThrowProc(b) && !b->mAcch.ChkGroundHit());
    } else {
      s_td.from = b->current.pos;
      b->current.angle.y = s_td.angle;
      if (s_td.kind == 1) {
        b->procFall_init(0, 4.0f);  // (TP procFallInit(4))
      } else {
        // WW: direction from current.angle.y against his facing
        b->procLargeDamage_init(-10, 1, 0, 0);
        b->seStartOnlyReverb(JA_SE_LK_DAMAGE_LARGE);
        b->gravity = ::daAlinkHIO_damLarge_c0::m.mGravity;
      }
      b->current.angle.y = s_td.angle;
      b->mNormalSpeed = s_td.h;
      // (TP's proc runs in its init's frame: its first deceleration comes
      // before the first move)
      if (s_td.kind != 1) {
        cLib_chaseF(&b->mNormalSpeed, 0.0f,
                    ::daAlinkHIO_damLarge_c0::m.mDeceleration);
      }
      b->speed.y = s_td.v;
      b->mAcch.ClrGroundHit();
      ::dComIfGp_getVibration().StartShock(6, 0x1F, ::cXyz(0.0f, 1.0f, 0.0f));
      const int life_before = ::dComIfGs_getLife();
      // TP setDamagePointNormal(damage): TP's damage path
      ZmDamagePoint(b, -static_cast<f32>(s_td.damage));
      s_td.active = true;
      ZmThrowFlags(true);
      ::zm::Dev(
          "throw damage: kind {} angle {:#x} H {:.1f} V {:.1f} damage {} (life {} -> {}) from ({:.0f}, {:.0f}, {:.0f}) proc {:#x}",
          s_td.kind, static_cast<u16>(s_td.angle), s_td.h, s_td.v, s_td.damage,
          life_before, static_cast<int>(::dComIfGs_getLife()), b->current.pos.x,
          b->current.pos.y, b->current.pos.z, static_cast<int>(b->mCurProc));
      return;
    }
  }
  if (!s_td.active) {
    return;
  }
  if (!ZmThrowProc(b)) {
    s_td.active = false;
    ZmThrowFlags(false);
    ::zm::Dev(
        "throw damage: done, proc {:#x} at ({:.0f}, {:.0f}, {:.0f}), {:.0f} from the hit",
        static_cast<int>(b->mCurProc), b->current.pos.x, b->current.pos.y,
        b->current.pos.z, (b->current.pos - s_td.from).absXZ());
    return;
  }
  const bool air =
      b->mCurProc == (s_td.kind == 1 ? daPy_lk_c::daPyProc_FALL_e
                                     : daPy_lk_c::daPyProc_LARGE_DAMAGE_e);
  if (air && s_td.kind != 1) {
    // TP procCoLargeDamage: TP's gravity, cLib_chaseF(&mNormalSpeed, 0.0f,
    // mDeceleration) each frame
    b->gravity = ::daAlinkHIO_damLarge_c0::m.mGravity;
    cLib_chaseF(&b->mNormalSpeed, 0.0f,
                ::daAlinkHIO_damLarge_c0::m.mDeceleration);
  }
  if (!air && s_td.flying) {
    ::zm::Dev(
        "throw damage: landed at ({:.0f}, {:.0f}, {:.0f}), {:.0f} from the hit, proc {:#x}",
        b->current.pos.x, b->current.pos.y, b->current.pos.z,
        (b->current.pos - s_td.from).absXZ(), static_cast<int>(b->mCurProc));
  }
  ZmThrowFlags(air);
}

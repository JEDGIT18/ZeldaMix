// TP's Clawshot on actors (inside namespace ww, after ww_hookhang.inc). TP's
// actors with status 0x200000 take TP Link TO them (d_a_alink_hook.inc
// setHookshotPos: mItemMode 5): Peahats (City in the Sky rooms 6 and 12, the
// Argorok arena), Argorok's tail, City's Clawshot pull switches (Obj_SwHang
// types 3/4). TP's rules, which WW's hookshot lacked (it flew him to the hit
// point and forgot the actor):
// - the hit marks the actor hook-carried (fopAcM_setHookCarryNow) and keeps the
//   hook point in the actor's own frame (inverse Z, X, Y of its shape angle);
//   the flight follows that point as the actor moves (setHookshotTopPosFly),
//   and ends (hookshot back) when the actor stops being carried;
// - the actor re-aims the hook point with daPy_py_c::setHookshotCarryOffset
//   (the Peahat: 80 under its middle; the switch: its pulled length; Argorok:
//   its eye) - hooked for him (tp_hookactor.cpp);
// - arriving at a Peahat, Argorok's tail or a pull switch he hangs ON it
//   (procHookshotRoofWaitInit(1, actor): mCargoCarryAcKeep, carry, status 1
//   0x10000) - his ceiling hang (ww_hookhang.inc, WW's rope poses) following
//   the hook point every frame, his facing turned by the actor's turn the way
//   TP writes it (setHookshotHangMoveBGCollect: shape_angle.y += last actor yaw
//   - actor yaw; main: as TP);
// - he drops off when the actor is gone or no longer carried, a wall or BG
//   crosses his chain (commonHookshotRoofWait -> checkNextHookPoint): Argorok
//   throws him (procCoLargeDamageInit), else a fall;
// - on Argorok (checkHookshotRoofLv7Boss) no aiming, no chain play, no Let go
//   while wearing the boots.
// Other 0x200000 actors (Zant, e_zs, ep, Aeralfos mid-pull): TP Link only flies
// to them, then falls.

// below (TP's boss body hang)
void ZmHookActorBossHang(daPy_lk_c* b, fopAc_ac_c* ac);
void ZmHookActorBossLabTick(::daAlink_c* link);  // lab (below)
// ww_throwdmg.inc
void ZmThrowDamageRequest(s16 angle, f32 h, f32 v, int damage, int any_time,
                          int kind);

namespace {
// the hang-kind actor his hookshot holds (shot -> flight)
fpc_ProcID s_ha_fly = fpcM_ERROR_PROCESS_ID_e;
// reached this frame (the flight's end)
fpc_ProcID s_ha_arrive = fpcM_ERROR_PROCESS_ID_e;
fpc_ProcID s_ha_hang = fpcM_ERROR_PROCESS_ID_e;  // the one he hangs on
// the one that let go of his Clawshot in flight
fpc_ProcID s_ha_drop = fpcM_ERROR_PROCESS_ID_e;
cXyz s_ha_local;   // the hook point in the actor's frame
s16 s_ha_yaw = 0;  // the actor's yaw last frame (TP mProcVar0.field_0x3008)
// Dev: his frames on a hang actor, for its trace (a line every 30).
int s_ha_trace = 0;
// TP's boss body hang runs (from his Clawshot flight)
bool s_boss_hang = false;
// it began under water: TP Link's water flags to set before TP's first frame
bool s_boss_hang_water = false;
}  // namespace

// The hook point: actor position + its shape angle (Z, X, Y) applied to the
// local offset (TP multVec)
cXyz ZmHookActorPoint(fopAc_ac_c* ac) {
  mDoMtx_stack_c::transS(ac->current.pos);
  mDoMtx_stack_c::ZXYrotM(ac->shape_angle);
  cXyz p;
  mDoMtx_stack_c::multVec(&s_ha_local, &p);
  return p;
}

// Returns the TP process name of `ac` for traces; "?" for null or none.
static const char* ZmHookActorName(fopAc_ac_c* ac) {
  const char* n = ac ? ::fopAcM_getProcNameString(ac) : nullptr;
  return n ? n : "?";
}

// What a shot of his takes hold of, by TP's rule (hookshotAtHitCallBack,
// d_a_alink_hook.inc:249-271): of all it touched in a frame the nearest; a part
// TP's Clawshot goes through (ChkTgHookshotThrough) isn't a hit; a shielded
// part (ChkTgShield) never holds - the Clawshot comes back. WW's hookshot took
// whatever actor the collision named last, shield or not: on Morpheel's fish it
// stuck in its armoured body instead of only its eye, and TP's fight (which
// waits for the eye's hit) never went on.
namespace {
// The nearest thing his shot touched in `frame`: the actor, the hit point,
// its distance from his hookshot root, whether that part is shielded.
struct HsHit {
  u32 frame = 0;
  fopAc_ac_c* ac = nullptr;
  cXyz pos;
  f32 dist = 0.0f;
  bool shield = false;
} s_hs_hit;
}  // namespace

// The hit callback of his shot's capsule (port rule in d_a_hookshot.cpp):
// keeps the nearest actor it touched this frame, skipping parts TP's
// Clawshot goes through.
void zm_hookshot_shot_hit(fopAc_ac_c* at_ac, dCcD_GObjInf* at, fopAc_ac_c* tg,
                          dCcD_GObjInf* tg_inf) {
  if (zm_hookshot_of_owner(at_ac) == nullptr || tg == nullptr ||
      !fopAcM_IsActor(tg) || tg_inf->ChkTgHookshotThrough()) {
    return;
  }
  const u32 now = static_cast<u32>(::g_Counter.mTimer);
  const f32 d = daPy_getPlayerLinkActorClass()->getHookshotRootPos().abs(
      *at->GetAtHitPosP());
  if (s_hs_hit.ac != nullptr && s_hs_hit.frame == now && d >= s_hs_hit.dist) {
    return;
  }
  s_hs_hit.frame = now;
  s_hs_hit.ac = tg;
  s_hs_hit.pos = *at->GetAtHitPosP();
  s_hs_hit.dist = d;
  s_hs_hit.shield = tg_inf->ChkTgShield() != 0;
}

// (WW procShot, its collider reports a hit) false: nothing that counts - it
// flies on
bool zm_hookshot_hit(daHookshot_c* hs) {
  if (s_hs_hit.ac == nullptr ||
      static_cast<u32>(::g_Counter.mTimer) - s_hs_hit.frame > 1) {
    s_hs_hit.ac = nullptr;
    return false;
  }
  if (s_hs_hit.shield) {
    ::zm::Dev("hookshot: a shielded part of {} (TP: back)",
              ZmHookActorName(s_hs_hit.ac));
    s_hs_hit.ac = nullptr;
    fopAcM_seStartCurrent(hs, JA_SE_LK_HS_REBOUND, 0x20);
  }
  return true;
}

// the actor hit (null: a shielded part, it comes back) and where
fopAc_ac_c* zm_hookshot_hit_ac() {
  fopAc_ac_c* ac = s_hs_hit.ac;
  s_hs_hit.ac = nullptr;
  return ac;
}
const cXyz& zm_hookshot_hit_pos() { return s_hs_hit.pos; }

// A shot under a lock turns after its target in flight (TP checkChaseHookshot,
// d_a_alink_hook.inc:363-382, 1080-1087): only in Morpheel's arena, or on a
// City falling block (Obj_FallObj), Argorok or a Peahat; only the target locked
// when it left, as long as it stays locked (let go or changed once: none any
// more for this shot); only while it isn't behind the tip. Straight at its eye
// each frame. WW's hookshot never turns.
namespace {
fpc_ProcID s_hs_chase = fpcM_ERROR_PROCESS_ID_e;  // TP field_0x2804
bool s_hs_chase_set = false;                      // asked since the shot left
}  // namespace

// Called as the shot leaves: no chase target yet.
void zm_hookshot_chase_start() {
  s_hs_chase = fpcM_ERROR_PROCESS_ID_e;
  s_hs_chase_set = false;
}

bool zm_hookshot_chasing() {
  fopAc_ac_c* t = daPy_getPlayerLinkActorClass()->mpAttnActorLockOn;
  const fpc_ProcID id =
      t != nullptr ? fopAcM_GetID(t) : fpcM_ERROR_PROCESS_ID_e;
  if (!s_hs_chase_set) {
    s_hs_chase_set = true;
    s_hs_chase = id;
  } else if (id != s_hs_chase) {
    s_hs_chase = fpcM_ERROR_PROCESS_ID_e;
  }
  if (t == nullptr || s_hs_chase != id) {
    return false;
  }
  const s16 n = fopAcM_GetName(t);
  return ::daAlink_c::checkStageName("D_MN01A") || n == ::fpcNm_Obj_FallObj_e ||
         n == ::fpcNm_B_DR_e || n == ::fpcNm_E_PH_e;
}

// (WW procShot, before it moves; mMoveVec is 7 a unit)
void zm_hookshot_chase(daHookshot_c* hs) {
  if (!zm_hookshot_chasing()) {
    return;
  }
  cXyz d = daPy_getPlayerLinkActorClass()->mpAttnActorLockOn->eyePos -
           hs->current.pos;
  if (d.inprod(hs->mMoveVec) < 0.0f || !d.normalizeRS()) {
    return;
  }
  d *= 7.0f;
  const f32 turn = (d - hs->mMoveVec).abs() / 7.0f;
  if (turn > 0.02f) {
    ::zm::Dev(
        "hookshot: turns after {} by {:.3f}",
        ZmHookActorName(daPy_getPlayerLinkActorClass()->mpAttnActorLockOn),
        turn);
  }
  hs->mMoveVec = d;
}

// His hookshot's tip hit a hang-kind actor (WW procShot, status 0x200000): TP's
// hit (hook:1053-1069)
void zm_hook_actor_hit(daHookshot_c* hs, fopAc_ac_c* ac) {
  // (Lakebed's jump-grab hang switches, Obj_SwHang types 0-2, take his hookshot
  // only for WW Link's own grab of them - ZmSwitchHangHookable, user choice
  // 2026-10-14: TP's Clawshot doesn't hook them, so none of TP's actor rules)
  if (fopAcM_GetName(ac) == ::fpcNm_Obj_SwHang_e &&
      (static_cast<::daObjSwHang_c*>(ac))->getType() <= 2) {
    return;
  }
  const cXyz d = hs->current.pos - ac->current.pos;
  mDoMtx_stack_c::ZrotS(-ac->shape_angle.z);
  mDoMtx_stack_c::XrotM(-ac->shape_angle.x);
  mDoMtx_stack_c::YrotM(-ac->shape_angle.y);
  mDoMtx_stack_c::multVecSR(&d, &s_ha_local);
  s_ha_fly = fopAcM_GetID(ac);
  ::fopAcM_setHookCarryNow(ac);
  ::zm::Dev(
      "hook actor: hit {} (profile {:#x}, id {}) at ({:.0f}, {:.0f}, {:.0f}) local ({:.0f}, {:.0f}, {:.0f})",
      ZmHookActorName(ac), static_cast<int>(fopAcM_GetName(ac)),
      static_cast<int>(s_ha_fly), hs->current.pos.x, hs->current.pos.y,
      hs->current.pos.z, s_ha_local.x, s_ha_local.y, s_ha_local.z);
}

// The flight (WW procPlayerPull, after WW's own follow): the tip at TP's hook
// point; false = the actor isn't carried any more (TP: mItemMode RETURN, no
// flight)
bool zm_hook_actor_follow(daHookshot_c* hs, fopAc_ac_c* ac) {
  // (not one of TP's hang actors: WW's own pull)
  if (fopAcM_GetID(ac) != s_ha_fly) {
    return true;
  }
  // (TP setHookshotTopPosFly: mItemMode RETURN - the flight ends,
  // zm_hook_actor_fly_end)
  if (!::fopAcM_checkHookCarryNow(ac)) {
    ::zm::Dev("hook actor: {} let go of the Clawshot in flight",
              ZmHookActorName(ac));
    s_ha_drop = s_ha_fly;
    s_ha_fly = fpcM_ERROR_PROCESS_ID_e;
    hs->setReturn();
    return false;
  }
  hs->current.pos = ZmHookActorPoint(ac);
  return true;
}

// The flight's end (WW procPlayerPull: chain wound in)
void zm_hook_actor_arrive(daHookshot_c* hs) {
  s_ha_arrive =
      hs->getCarryActorID() == s_ha_fly ? s_ha_fly : fpcM_ERROR_PROCESS_ID_e;
}

// Returns whether his hookshot holds a hang-kind actor (from its hit to the
// flight's end).
bool ZmHookActorFlying() { return s_ha_fly != fpcM_ERROR_PROCESS_ID_e; }

// The flight's end in TP's order, before WW's own (port rule at the top of
// d_a_player_hook.inc procHookshotFly). TP procHookshotFly:
// setHookshotTopPosFly sets mItemMode RETURN when the actor he flies to is gone
// or no longer carried, and the flight ends there (the arrival code,
// hook:1631-1709) - WW's hookshot instead wound back with him still flying and
// then hung him by the shot's pitch (a ceiling hang from nothing):
// - the actor gone (killed / despawned): on the ground he lands
//   (checkNextAction), else he falls (procFallInit where he is - its name reads
//   as Link's, no hang), the Clawshot winding back
// - the actor alive but no longer carrying the Clawshot (lab-proven with TP
//   Link, ZM_DEV_HOOKDROP=c): Morpheel / Argorok's back -> the boss body hang;
//   on the ground he lands; a Peahat, Argorok's tail or a pull switch ->
//   procHookshotRoofWaitInit(1, actor) puts him on its hook point at once and
//   initHookshotRoofWaitActor marks it carried again: he hangs on it; any other
//   actor: a fall.
// And arriving at Morpheel (B_OB) or Argorok's back the boss body hang comes
// first, ground or not (hook:1632-1636). True = handled (his proc changed).
static int ZmHookActorKind(fopAc_ac_c* ac);
BOOL zm_hook_actor_fly_end(daPy_lk_c* b, daHookshot_c* hs) {
  fpc_ProcID drop = s_ha_drop;
  if (drop == fpcM_ERROR_PROCESS_ID_e && s_ha_fly != fpcM_ERROR_PROCESS_ID_e &&
      hs->checkPull()) {
    fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ha_fly);
    if (ac == nullptr || !::fopAcM_checkHookCarryNow(ac)) {
      ::zm::Dev("hook actor: id {} {} in flight", static_cast<int>(s_ha_fly),
                ac == nullptr ? "gone" : "let go of the Clawshot");
      drop = s_ha_fly;
    }
  }
  if (drop != fpcM_ERROR_PROCESS_ID_e) {
    s_ha_drop = s_ha_fly = s_ha_arrive = fpcM_ERROR_PROCESS_ID_e;
    fopAc_ac_c* ac = ::fopAcM_SearchByID(drop);
    const int kind = ac != nullptr ? ZmHookActorKind(ac) : 0;
    if (kind == 2) {  // (TP: the boss body hang first)
      ::dComIfGp_getVibration().StartShock(1, 1, ::cXyz(0.0f, 1.0f, 0.0f));
      ::zm::Dev("hook actor: flight to {} over - its boss hang",
                ZmHookActorName(ac));
      hs->procWait_init(FALSE);
      ZmHookActorBossHang(b, ac);
      return TRUE;
    }
    // TP: he hangs on it at its hook point, carried again
    if (kind == 1 && !b->mAcch.ChkGroundHit()) {
      hs->procWait_init(TRUE);
      s_ha_arrive = drop;
      ::zm::Dev(
          "hook actor: flight to {} over - hangs on it at once (TP procHookshotRoofWaitInit)",
          ZmHookActorName(ac));
      if (b->procZmHookshotWall_init()) {
        return TRUE;
      }
    }
    // the Clawshot winds back from where it was (WW procReturn)
    if (!hs->checkWait()) {
      hs->setReturn();
      hs->mCurrProcFunc = &daHookshot_c::procReturn;
      hs->mCarryActorID = fpcM_ERROR_PROCESS_ID_e;
    }
    if (b->mAcch.ChkGroundHit()) {
      ::zm::Dev("hook actor: flight to {} over - on the ground",
                ZmHookActorName(ac));
      b->checkNextMode(0);
    } else {
      ::zm::Dev(
          "hook actor: flight to {} over - falls at ({:.0f}, {:.0f}, {:.0f})",
          ac != nullptr ? ZmHookActorName(ac) : "(gone)", b->current.pos.x,
          b->current.pos.y, b->current.pos.z);
      b->procFall_init(1, 0.0f);
    }
    return TRUE;
  }
  if (!hs->checkPull() && s_ha_arrive != fpcM_ERROR_PROCESS_ID_e) {
    fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ha_arrive);
    if (ac != nullptr && ZmHookActorKind(ac) == 2) {
      s_ha_arrive = s_ha_fly = fpcM_ERROR_PROCESS_ID_e;
      // (TP)
      ::dComIfGp_getVibration().StartShock(1, 1, ::cXyz(0.0f, 1.0f, 0.0f));
      ::zm::Dev("hook actor: reached {} {}", ZmHookActorName(ac),
                b->mAcch.ChkGroundHit() ? "on the ground" : "in the air");
      ZmHookActorBossHang(b, ac);
      return TRUE;
    }
  }
  // (TP: on the ground no actor hang)
  if (!hs->checkPull() && b->mAcch.ChkGroundHit()) {
    s_ha_arrive = fpcM_ERROR_PROCESS_ID_e;
  }
  return FALSE;
}

// TP actors' daPy_py_c::setHookshotCarryOffset for him (tp_hookactor.cpp): the
// actor he flies to or hangs on
bool ZmHookActorSetOffset(fpc_ProcID id, const cXyz& off) {
  if (id == fpcM_ERROR_PROCESS_ID_e || (id != s_ha_fly && id != s_ha_hang)) {
    return false;
  }
  s_ha_local = off;
  return true;
}

// Returns whether the actor he hangs on is Argorok (B_DR).
static bool ZmHookActorOnDragon() {
  fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ha_hang);
  return ac != nullptr && fopAcM_GetName(ac) == ::fpcNm_B_DR_e;
}

// TP's hang on this actor at the flight's end? (procHookshotFly hook:1631-1687)
static int ZmHookActorKind(fopAc_ac_c* ac) {
  const s16 n = fopAcM_GetName(ac);
  // boss body hang
  if (n == ::fpcNm_B_OB_e ||
      (n == ::fpcNm_B_DR_e && (static_cast<::daB_DR_c*>(ac))->isBack())) {
    return 2;
  }
  if (n == ::fpcNm_E_PH_e || n == ::fpcNm_B_DR_e) {
    return 1;
  }
  if (n == ::fpcNm_Obj_SwHang_e) {
    const int t = (static_cast<::daObjSwHang_c*>(ac))->getType();
    if (t == 3 || t == 4) {
      return 1;
    }
  }
  return 0;
}

// An Obj_SwHang type 3/4 whose BG his hookshot stuck in (not its sphere): the
// one at its tip
static fopAc_ac_c* ZmHookActorSwhangAt(const cXyz& p) {
  struct Q {
    cXyz p;
    fopAc_ac_c* best;
    f32 d2;
  } q{p, nullptr, 250.0f * 250.0f};
  ::fopAcM_Search(
      [](void* a, void* data) -> void* {
        fopAc_ac_c* ac = reinterpret_cast<fopAc_ac_c*>(a);
        Q* q = reinterpret_cast<Q*>(data);
        if (!fopAcM_IsActor(ac) || fopAcM_GetName(ac) != ::fpcNm_Obj_SwHang_e) {
          return nullptr;
        }
        const int t = (static_cast<::daObjSwHang_c*>(ac))->getType();
        if (t != 3 && t != 4) {
          return nullptr;
        }
        const f32 d2 =
            ((static_cast<::daObjSwHang_c*>(ac))->getHangPos() - q->p).abs2();
        if (d2 < q->d2) {
          q->d2 = d2;
          q->best = ac;
        }
        return nullptr;
      },
      &q);
  return q.best;
}

// The flight's end in mid-air (ww_hookhang.inc procZmHookshotWall_init first
// asks this): TP's actor rules. 1 = handled (hang / boss hang), -1 = TP falls
// here (another 0x200000 actor), 0 = not an actor
int ZmHookActorArrival(daPy_lk_c* b) {
  daHookshot_c* hs = static_cast<daHookshot_c*>(b->mActorKeepEquip.getActor());
  fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ha_arrive);
  s_ha_arrive = fpcM_ERROR_PROCESS_ID_e;
  if (ac == nullptr && hs != nullptr) {
    ac = ZmHookActorSwhangAt(hs->current.pos);  // (a pull switch's BG)
    if (ac != nullptr) {
      const cXyz d = hs->current.pos - ac->current.pos;
      mDoMtx_stack_c::ZrotS(-ac->shape_angle.z);
      mDoMtx_stack_c::XrotM(-ac->shape_angle.x);
      mDoMtx_stack_c::YrotM(-ac->shape_angle.y);
      mDoMtx_stack_c::multVecSR(&d, &s_ha_local);
    }
  }
  if (ac == nullptr) {
    return 0;
  }
  const int kind = ZmHookActorKind(ac);
  s_ha_fly = fpcM_ERROR_PROCESS_ID_e;
  if (kind == 2) {
    ZmHookActorBossHang(b, ac);
    return 1;
  }
  if (kind == 0) {
    // (TP cancelHookshotCarry as the Clawshot goes: Aeralfos pulled to on the
    // ground stayed in its pulled pose, no hits, till the next hook -
    // d_a_b_gg.cpp:3018)
    ::fopAcM_cancelHookCarryNow(ac);
    ::zm::Dev("hook actor: reached {} - TP falls here", ZmHookActorName(ac));
    return -1;
  }
  s_ha_hang = fopAcM_GetID(ac);
  s_ha_yaw = ac->shape_angle.y;
  ::fopAcM_setHookCarryNow(ac);
  // (TP checkHookshotRoofLv7Boss)
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
    a->mCargoCarryAcKeep.setData(ac);
  }
  s_ha_trace = 0;
  b->procZmHookshotRoof_init();
  s_roof_hook = ZmHookActorPoint(ac);
  ::zm::Dev("hook actor: hangs on {} (id {}) hook ({:.0f}, {:.0f}, {:.0f})",
            ZmHookActorName(ac), static_cast<int>(s_ha_hang), s_roof_hook.x,
            s_roof_hook.y, s_roof_hook.z);
  return 1;
}

// He leaves a hang on an actor (TP checkNextHookPoint): on Argorok, thrown off
// (procCoLargeDamageInit(-6)) only when the carry is gone (status 1 0x10000 +
// checkHookshotRoofLv7Boss + !checkHookCarryNow); every other way off (actor
// gone, wall, BG across the chain, ground at his feet) is a plain fall
// (procFallInit)
static void ZmHookActorLeave(daPy_lk_c* b, fopAc_ac_c* ac, const char* why) {
  const bool thrown = ac != nullptr && fopAcM_GetName(ac) == ::fpcNm_B_DR_e &&
                      !::fopAcM_checkHookCarryNow(ac);
  ::zm::Dev("hook actor: off {} ({}){}", ZmHookActorName(ac), why,
            thrown ? " - thrown (TP procCoLargeDamageInit)" : " - falls");
  s_roof_lower = 0.0f;
  ZmHangAimEnd(b);
  if (thrown) {
    // TP checkNextHookPoint: procCoLargeDamageInit(-6, ...) backwards from his
    // facing - his own large damage
    ZmThrowDamageRequest(static_cast<s16>(b->shape_angle.y + 0x8000), 0.0f,
                         0.0f, 0, 1, 0);
  }
  b->procFall_init(1, 0.0f);
}

// TP's other ways off any Clawshot ceiling hang (commonHookshotRoofWait),
// checked each frame after he is placed (his pose's joints as last calculated,
// taken from his position last frame):
// - his body hits a wall (mLinkAcch.ChkWallHit: TP's roof-hang circles, r 35,
//   from just under his hands down past his feet - setBgCheckParam
//   PROC_HOOKSHOT_ROOF_WAIT: 20 / 140 / 260 under TP Link's hands); TP's Acch
//   pushes him off the wall that frame, so does this
// - the ground comes up to his feet (checkLandHookshotHang: the ground under
//   his waist above either foot)
// Reason or nullptr.
const char* ZmHookRoofBgCheck(daPy_lk_c* b, const cXyz& last_pos) {
  J3DModel* m = b->mpCLModel;
  if (m == nullptr) {
    return nullptr;
  }
  auto jy = [&](int j) { return m->getAnmMtx(j)[1][3] - last_pos.y; };
  const f32 foot_y =
      std::min(std::min(jy(CL_JNT_LFOOT_JNT_e), jy(CL_JNT_RFOOT_JNT_e)),
               std::min(jy(CL_JNT_LTOE_JNT_e), jy(CL_JNT_RTOE_JNT_e)));
  const f32 hand_y = 0.5f * (jy(CL_JNT_CL_LHANDA_e) + jy(CL_JNT_CL_RHANDA_e));
  MtxP w = m->getAnmMtx(CL_JNT_WAIST_JNT_e);
  cXyz waist(b->current.pos.x + (w[0][3] - last_pos.x),
             b->current.pos.y + (w[1][3] - last_pos.y),
             b->current.pos.z + (w[2][3] - last_pos.z));
  // the ground at his feet. Looked for from just under his HANDS, not from his
  // waist: in the rope pose his waist is only ~12 over his feet, and letting
  // the chain out moves him 13 a frame (19.5 in the Iron Boots), so one frame
  // could carry the waist under the floor - after that the floor was never
  // found and he went on down through it (critic r2). TP looks from his root
  // joint, far over his feet, for the same reason. And from no lower than where
  // his hands were last frame: Argorok's fall carries him 50 a frame
  // (field_0x728), all of him through the floor in one (second pull: he hung
  // 900 under the arena through Argorok's demo).
  ::dBgS_LinkGndChk gc;
  cXyz probe(waist.x,
             std::max(waist.y,
                      std::max(b->current.pos.y, last_pos.y) + hand_y - 20.0f),
             waist.z);
  gc.SetPos(&probe);
  const f32 ground_y = ::dComIfG_Bgsp().GroundCross(&gc);
  if (ground_y > -1.0e9f && ground_y > b->current.pos.y + foot_y) {
    ::zm::Dev(
        "hook hang: ground {:.0f} over his feet {:.0f} (waist {:.0f}) - TP lets go (checkLandHookshotHang)",
        ground_y, b->current.pos.y + foot_y, waist.y);
    if (b->current.pos.y < ground_y) {
      b->current.pos.y = ground_y;
    }
    return "ground at his feet";
  }
  // his body against a wall
  ::dBgS_AcchCir cir[3];
  const f32 top = hand_y - 20.0f;
  const f32 h[3] = {top, 0.5f * (top + foot_y), foot_y};
  for (int i = 0; i < 3; ++i) {
    cir[i].SetWall(h[i], 35.0f);
  }
  cXyz pos = b->current.pos, old = b->current.pos, sp = cXyz::Zero;
  ::dBgS_LinkAcch acch;
  acch.Set(&pos, &old, static_cast<::fopAc_ac_c*>(::dComIfGp_getPlayer(0)), 3,
           cir, &sp, nullptr, nullptr);
  acch.SetGrndNone();
  acch.SetRoofNone();
  acch.SetWaterNone();
  acch.CrrPos(::dComIfG_Bgsp());
  if (acch.ChkWallHit()) {
    int hit = 0;
    for (int i = 0; i < 3; ++i) {
      if (cir[i].ChkWallHit()) {
        hit |= 1 << i;
      }
    }
    ::zm::Dev(
        "hook hang: wall hit (circles {:#x} at {:.0f} / {:.0f} / {:.0f} over his position) pushed ({:.0f}, {:.0f}) -> ({:.0f}, {:.0f}) - TP lets go",
        hit, h[0], h[1], h[2], b->current.pos.x, b->current.pos.z, pos.x,
        pos.z);
    b->current.pos.x = pos.x;
    b->current.pos.z = pos.z;
    return "wall";
  }
  return nullptr;
}

// procZmHookshotRoof, after he is placed: TP's ground / wall leave on any
// ceiling hang (actor or not). True = he left (proc changed).
bool ZmHookRoofLeaveCheck(daPy_lk_c* b, daHookshot_c* hs,
                          const cXyz& last_pos) {
  const char* why = ZmHookRoofBgCheck(b, last_pos);
  if (why == nullptr) {
    return false;
  }
  if (s_ha_hang != fpcM_ERROR_PROCESS_ID_e) {
    ZmHookActorLeave(b, ::fopAcM_SearchByID(s_ha_hang), why);
  } else {
    ::zm::Dev("hookshot hang: ceiling - off ({}) - falls", why);
    ZmHangAimEnd(b);
    ZmRoofLetGo(b, hs);
  }
  return true;
}

// Each frame of his ceiling hang (procZmHookshotRoof, first): on an actor, the
// hook point follows it, his facing turns as TP turns it, and he leaves by TP's
// rules. True = he left (proc changed).
bool ZmHookActorRoofFrame(daPy_lk_c* b) {
  if (s_ha_hang == fpcM_ERROR_PROCESS_ID_e) {
    return false;
  }
  fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ha_hang);
  const char* why = nullptr;
  if (ac == nullptr) {
    why = "the actor is gone";
  } else if (!::fopAcM_checkHookCarryNow(ac)) {
    why = "the actor let go";
  }
  if (why == nullptr) {
    s_roof_hook = ZmHookActorPoint(ac);
    // (TP, as written)
    b->shape_angle.y += static_cast<s16>(s_ha_yaw - ac->shape_angle.y);
    b->current.angle.y = b->shape_angle.y;
    s_ha_yaw = ac->shape_angle.y;
    // BG across his chain (TP: mRopeLinChk from his hands to the hook)
    ::dBgS_LinChk lc;
    cXyz from(b->current.pos.x + s_roof_hand.x,
              b->current.pos.y + s_roof_hand.y,
              b->current.pos.z + s_roof_hand.z);
    cXyz to = s_roof_hook;
    lc.Set(&from, &to, static_cast<::fopAc_ac_c*>(::dComIfGp_getPlayer(0)));
    if (s_roof_caught && ::dComIfG_Bgsp().LineCross(&lc)) {
      why = "BG across the chain";
    }
    if ((s_ha_trace++ % 30) == 0) {
      ::zm::Dev(
          "hook actor: on {} hook ({:.0f}, {:.0f}, {:.0f}) actor ({:.0f}, {:.0f}, {:.0f}) yaw {:#x} pos ({:.0f}, {:.0f}, {:.0f})",
          ZmHookActorName(ac), s_roof_hook.x, s_roof_hook.y, s_roof_hook.z,
          ac->current.pos.x, ac->current.pos.y, ac->current.pos.z,
          static_cast<u16>(ac->shape_angle.y), b->current.pos.x,
          b->current.pos.y, b->current.pos.z);
    }
  }
  if (why == nullptr) {
    return false;
  }
  ZmHookActorLeave(b, ac, why);
  return true;
}

// TP's limits on Argorok (checkHookshotRoofLv7Boss): no aim / chain play; no
// Let go with the boots on
bool ZmHookActorRoofNoAim() {
  return s_ha_hang != fpcM_ERROR_PROCESS_ID_e && ZmHookActorOnDragon();
}
bool ZmHookActorRoofNoLetGo(daPy_lk_c* b) {
  return ZmHookActorRoofNoAim() && b->checkEquipHeavyBoots();
}

// After his frame (ww_body.inc; puppet = TP ran Link): TP lets go of the actor
// when the flight or hang ends (d_a_alink.cpp:15084-15094, cancelHookshotCarry
// / mCargoCarryAcKeep)
void ZmHookActorFrame(daPy_lk_c* b, bool puppet) {
  // lab (ZM_DEV_BOSSHANG): the boss's shake / throw timer, once a frame while
  // TP runs the boss hang
  if (puppet) {
    if (::daAlink_c* a = ::daAlink_getAlinkActorClass();
        a != nullptr && s_boss_hang) {
      ZmHookActorBossLabTick(a);
    }
  }
  static const bool kAnmTrace = std::getenv("ZM_DEV_PEAHAT") != nullptr ||
                                std::getenv("ZM_DEV_HOOKTRACE") != nullptr;
  // dev (lab / trace switches): the Peahats' animation (TP: ANM_HANG_START 11 /
  // HANG_WAIT 12 / HANG_END 10 while he hangs on it)
  if (kAnmTrace) {
    static int s_anm[4] = {-1, -1, -1, -1};
    static fpc_ProcID s_ids[4] = {
        fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e,
        fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e};
    const fpc_ProcID cur[2] = {s_ha_fly, s_ha_hang};
    for (fpc_ProcID id : cur) {
      if (id == fpcM_ERROR_PROCESS_ID_e) {
        continue;
      }
      bool known = false;
      for (fpc_ProcID k : s_ids) {
        known |= k == id;
      }
      if (!known) {
        for (int i = 3; i > 0; --i) {
          s_ids[i] = s_ids[i - 1];
          s_anm[i] = s_anm[i - 1];
        }
        s_ids[0] = id;
        s_anm[0] = -1;
      }
    }
    for (int i = 0; i < 4; ++i) {
      fopAc_ac_c* ac = s_ids[i] != fpcM_ERROR_PROCESS_ID_e
                           ? ::fopAcM_SearchByID(s_ids[i])
                           : nullptr;
      if (ac == nullptr || fopAcM_GetName(ac) != ::fpcNm_E_PH_e) {
        continue;
      }
      const int anm = (static_cast<::daE_PH_c*>(ac))->mAnmID;
      if (anm != s_anm[i]) {
        ::zm::Dev(
            "hook actor: Peahat id {} animation {} -> {} (10 hang end, 11 hang start, 12 hang wait, 14 wait) carried {} status1 0x10000 {}",
            static_cast<int>(s_ids[i]), s_anm[i], anm,
            ::fopAcM_checkHookCarryNow(ac) ? 1 : 0,
            ::dComIfGp_checkPlayerStatus1(0, 0x10000) ? 1 : 0);
        s_anm[i] = anm;
      }
    }
  }
  daHookshot_c* hs =
      (b && !puppet) ? static_cast<daHookshot_c*>(b->mActorKeepEquip.getActor())
                     : nullptr;
  if (s_ha_fly != fpcM_ERROR_PROCESS_ID_e) {
    const bool keep = !puppet && b != nullptr && hs != nullptr &&
                      b->mEquipItem == dItemNo_HOOKSHOT_e &&
                      (hs->checkPull() || hs->checkShot() ||
                       b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e);
    if (!keep) {
      if (fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ha_fly);
          ac != nullptr && s_ha_fly != s_ha_hang) {
        ::fopAcM_cancelHookCarryNow(ac);
      }
      ::zm::Dev("hook actor: flight over, let go of id {}",
                static_cast<int>(s_ha_fly));
      s_ha_fly = fpcM_ERROR_PROCESS_ID_e;
    }
  }
  if (s_ha_hang != fpcM_ERROR_PROCESS_ID_e) {
    const bool keep = !puppet && b != nullptr &&
                      b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e;
    if (!keep) {
      if (fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ha_hang);
          ac != nullptr && s_ha_hang != s_ha_fly) {
        ::fopAcM_cancelHookCarryNow(ac);
      }
      if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
        a->mCargoCarryAcKeep.clearData();
      }
      ::zm::Dev("hook actor: hang over, let go of id {}",
                static_cast<int>(s_ha_hang));
      s_ha_hang = fpcM_ERROR_PROCESS_ID_e;
    }
  }
}

// ---- lab ----
// ZM_DEV_AIMACT=1: while he aims his hookshot (standing or from a hang) it
// points at the nearest TP hang actor (status 0x200000, not the one he hangs
// on) in front of him within 2500, led by its move; =2 also pull-kind actors
// (0x80000: Aeralfos, Morpheel's eye)
void ZmHookActorAimLab(daPy_lk_c* b) {
  static const bool kDevAimActOn = std::getenv("ZM_DEV_AIMACT") != nullptr;
  if (!kDevAimActOn || b == nullptr) {
    return;
  }
  const bool aiming =
      b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e ||
      ((b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e ||
        b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e) &&
       s_hang_aim);
  daHookshot_c* hs = static_cast<daHookshot_c*>(b->mActorKeepEquip.getActor());
  if (!aiming || hs == nullptr || !hs->checkWait()) {
    if (g_zm_aim_pitch_set != 0x7FFF && aiming == false) {
      g_zm_aim_pitch_set = 0x7FFF;
    }
    return;
  }
  struct Q {
    cXyz from;
    s16 yaw;
    fopAc_ac_c* best;
    f32 d2;
  } q{b->getHookshotRootPos(), b->shape_angle.y, nullptr, 2500.0f * 2500.0f};
  ::fopAcM_Search(
      [](void* a, void* data) -> void* {
        fopAc_ac_c* ac = reinterpret_cast<fopAc_ac_c*>(a);
        Q* q = reinterpret_cast<Q*>(data);
        // =2: pull-kind actors (0x80000) too
        static const bool kPull = std::getenv("ZM_DEV_AIMACT")[0] == '2';
        if (!fopAcM_IsActor(ac) ||
            !::fopAcM_CheckStatus(ac, kPull ? 0x280000 : 0x200000) ||
            fopAcM_GetID(ac) == s_ha_hang) {
          return nullptr;
        }
        const cXyz d = ac->current.pos - q->from;
        if (cLib_distanceAngleS(cM_atan2s(d.x, d.z), q->yaw) > 0x3000) {
          return nullptr;
        }
        if (d.abs2() < q->d2) {
          q->d2 = d.abs2();
          q->best = ac;
        }
        return nullptr;
      },
      &q);
  if (q.best == nullptr) {
    return;
  }
  cXyz t = q.best->current.pos;
  // (its sphere's middle)
  if (fopAcM_GetName(q.best) == ::fpcNm_E_PH_e) {
    t.y -= 10.0f;
  }
  // (its handle)
  if (fopAcM_GetName(q.best) == ::fpcNm_Obj_SwHang_e) {
    t = (static_cast<::daObjSwHang_c*>(q.best))->getHangPos();
  }
  // led by its own move over the shot's flight (WW's tip: 7 x 15 = 105 a frame,
  // procShot)
  t += (q.best->current.pos - q.best->old.pos) * ((t - q.from).abs() / 105.0f);
  const cXyz d = t - q.from;
  b->shape_angle.y = b->current.angle.y = cM_atan2s(d.x, d.z);
  b->mBodyAngle.y = 0;
  b->mBodyAngle.x = static_cast<s16>(-cM_atan2s(d.y, d.absXZ()));
  g_zm_aim_pitch_set = b->mBodyAngle.x;
  static fopAc_ac_c* s_last = nullptr;
  if (s_last != q.best) {
    s_last = q.best;
    ::zm::Dev("lab aim: at {} ({:.0f}, {:.0f}, {:.0f})",
              ZmHookActorName(q.best), t.x, t.y, t.z);
  }
}

// ZM_DEV_PEAHAT=1: two still TP Peahats (action 2, StopAction: TP's City room 6
// / Argorok-arena kind) in front of him - one 500 ahead 520 up, one 1100 ahead
// 650 up to the left; =2: the first one flies a circle (r 300, a turn in 12 s)
// so he rides a moving one; =3 / =4: a City pull switch alone (Obj_SwHang type
// 3 bura7B / type 4 bura7C, which needs the Iron Boots) 600 ahead, 800 up; =5:
// as =1, and the first one, 30 frames after he hangs on it, flies on along his
// first facing (+ ZM_DEV_PHDIR degrees) at ZM_DEV_PHSPEED (8) a frame, its
// height kept - into whatever wall is there (TP's wall leave). Works for TP
// Link too (ZM_DEV_TPLINK=1).
void ZmHookActorBossLab(::daAlink_c* link);  // below

// ZM_DEV_HOOKDROP=c|d|C|D[,frames]: the actor his Clawshot holds lets go of it
// (c: fopAcM_cancelHookCarryNow, as Argorok does) or is deleted (d: as killed)
// `frames` (default 3) frames into his flight to it; C / D the same `frames`
// (default
// 60) into his hang on it. Works for TP Link too (ZM_DEV_TPLINK=1: TP's
//     mHookTargetAcKeep / mCargoCarryAcKeep).
static void ZmHookActorDropLab(::daAlink_c* link) {
  static const char* s_on = std::getenv("ZM_DEV_HOOKDROP");
  if (s_on == nullptr) {
    return;
  }
  static const bool kHang = s_on[0] == 'C' || s_on[0] == 'D';
  static const bool kDel = s_on[0] == 'd' || s_on[0] == 'D';
  static const int kFrames = [] {
    int n = (s_on[0] == 'C' || s_on[0] == 'D') ? 60 : 3;
    std::sscanf(s_on + 1, ",%d", &n);
    return n;
  }();
  static const bool kDevTpLinkOn = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  static int s_n = 0;
  static bool s_done = false;
  if (s_done) {
    return;
  }
  fopAc_ac_c* ac = nullptr;
  if (kDevTpLinkOn) {
    if (!kHang && link->mProcID == ::daAlink_c::PROC_HOOKSHOT_FLY &&
        link->mItemMode == 5) {
      ac = link->mHookTargetAcKeep.getActor();
    }
    if (kHang && link->mProcID == ::daAlink_c::PROC_HOOKSHOT_ROOF_WAIT) {
      ac = link->mCargoCarryAcKeep.getActor();
    }
  } else if (daPy_lk_c* b = daPy_getPlayerLinkActorClass()) {
    if (!kHang && b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e &&
        s_ha_fly != fpcM_ERROR_PROCESS_ID_e) {
      ac = ::fopAcM_SearchByID(s_ha_fly);
    }
    if (kHang && b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e &&
        s_ha_hang != fpcM_ERROR_PROCESS_ID_e) {
      ac = ::fopAcM_SearchByID(s_ha_hang);
    }
  }
  if (ac == nullptr) {
    s_n = 0;
    return;
  }
  if (++s_n < kFrames) {
    return;
  }
  s_done = true;
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  const cXyz at =
      kDevTpLinkOn || b == nullptr ? link->current.pos : b->current.pos;
  ::zm::Dev(
      "lab drop: {} {} {} frames into his {} (Link at ({:.0f}, {:.0f}, {:.0f}))",
      ZmHookActorName(ac), kDel ? "deleted" : "lets go of the Clawshot", s_n,
      kHang ? "hang" : "flight", at.x, at.y, at.z);
  if (kDel) {
    ::fopAcM_delete(ac);
  } else {
    ::fopAcM_cancelHookCarryNow(ac);
  }
}

// ZM_DEV_HOOKWARP=frames: that many frames into a Clawshot ceiling hang (WW or,
// with ZM_DEV_TPLINK=1, TP Link) the stage is entered again (a scene change
// while he hangs: what is left of the hang afterwards)
static void ZmHookActorWarpLab(::daAlink_c* link) {
  static const char* s_on = std::getenv("ZM_DEV_HOOKWARP");
  if (s_on == nullptr) {
    return;
  }
  static const bool kDevTpLinkOn = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  static int s_n = 0;
  static bool s_done = false;
  if (s_done) {
    return;
  }
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  const bool hang =
      kDevTpLinkOn ? link->mProcID == ::daAlink_c::PROC_HOOKSHOT_ROOF_WAIT
                   : (b != nullptr &&
                      b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e);
  if (!hang) {
    s_n = 0;
    return;
  }
  if (++s_n < std::atoi(s_on)) {
    return;
  }
  s_done = true;
  const char* stage = ::dComIfGp_getStartStageName();
  ::dComIfGp_setNextStage(stage, ::dComIfGs_getStartPoint(),
                          ::dComIfGp_roomControl_getStayNo(), -1);
  ::zm::Dev("lab warp: {} entered again {} frames into his hang (on {})", stage,
            s_n,
            s_ha_hang != fpcM_ERROR_PROCESS_ID_e
                ? ZmHookActorName(::fopAcM_SearchByID(s_ha_hang))
                : "a ceiling / TP");
}

// Runs the Clawshot labs each frame (boss hang, warp, drop, ZM_DEV_PEAHAT's
// Peahats or pull switch) and the dev HUD trace.
void ZmHookActorLab(::daAlink_c* link) {
  ZmHookActorBossLab(link);
  ZmHookActorWarpLab(link);
  // dev: TP's HUD state
  if (static const bool kHudTrace = std::getenv("ZM_DEV_HOOKTRACE") != nullptr;
      kHudTrace) {
    static int s_t = 0;
    static u32 s_last = 0xFFFFFFFF;
    const ::dMeter2_c* meter = ::g_meter2_info.getMeterClass();
    if (meter != nullptr && meter->mpMeterDraw != nullptr) {
      const f32 al = meter->mpMeterDraw->mpLifeParent->getAlphaRate();
      const u32 key = meter->mStatus ^ (static_cast<u32>(al * 4.0f) << 28) ^
                      (static_cast<u32>(::dComIfGp_event_runCheck()) << 27);
      if (key != s_last || (s_t++ % 60) == 0) {
        s_last = key;
        ::zm::Dev(
            "hud: meter status {:#x} event {} life alpha {:.2f} A {:#x} do {:#x}",
            meter->mStatus, static_cast<int>(::dComIfGp_event_runCheck()), al,
            static_cast<int>(::dComIfGp_getAStatus()),
            static_cast<int>(::dComIfGp_getDoStatus()));
      }
    }
  }
  ZmHookActorDropLab(link);
  static const char* s_on = std::getenv("ZM_DEV_PEAHAT");
  static fpc_ProcID s_ph[2] = {fpcM_ERROR_PROCESS_ID_e,
                               fpcM_ERROR_PROCESS_ID_e};
  static cXyz s_centre;
  static int s_t = 0;
  static int s_wait = 0;
  if (!s_on || ++s_wait < 100) {
    return;  // (after ZM_DEV_POS)
  }
  if (s_ph[0] == fpcM_ERROR_PROCESS_ID_e) {
    const int room = fopAcM_GetRoomNo(link);
    struct P {
      f32 dist, up;
      s16 yaw_off;
    };
    static const P kP[2] = {{500.0f, 520.0f, 0}, {1100.0f, 650.0f, 0x1400}};
    // a City pull switch alone, 600 ahead, 800 up (type 3 bura7B / type 4
    // bura7C)
    if (*s_on == '3' || *s_on == '4') {
      // (its height over him: default 800 / type 4 1300)
      const char* upv = std::getenv("ZM_DEV_PHUP");
      cXyz pos(link->current.pos.x + 600.0f * cM_ssin(link->shape_angle.y),
               link->current.pos.y + (upv ? static_cast<f32>(std::atof(upv))
                                      : *s_on == '4' ? 1300.0f
                                                     : 800.0f),
               link->current.pos.z + 600.0f * cM_scos(link->shape_angle.y));
      csXyz ang(0, static_cast<s16>(link->shape_angle.y + 0x4000), 0);
      const u32 prm = *s_on == '3' ? 0x30000209u : 0x40000220u;
      s_ph[0] = ::fopAcM_create(::fpcNm_Obj_SwHang_e, prm, &pos, room, &ang,
                                nullptr, -1);
      ::zm::Dev(
          "lab: pull switch type {} (param {:#x}) spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f}) switch {:#x} on {}",
          *s_on == '3' ? 3 : 4, prm, static_cast<int>(s_ph[0]), pos.x, pos.y,
          pos.z, static_cast<int>(prm & 0xFF),
          static_cast<int>(::dComIfGs_isSwitch(prm & 0xFF, room)));
      return;
    }
    for (int i = 0; i < 2; ++i) {
      const s16 yaw = static_cast<s16>(link->shape_angle.y + kP[i].yaw_off);
      cXyz pos(link->current.pos.x + kP[i].dist * cM_ssin(yaw),
               link->current.pos.y + kP[i].up,
               link->current.pos.z + kP[i].dist * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      s_ph[i] = ::fopAcM_create(::fpcNm_E_PH_e, 0xFFFFFFF2, &pos, room, &ang,
                                nullptr, -1);
      ::zm::Dev(
          "lab: still Peahat {} spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          i, static_cast<int>(s_ph[i]), pos.x, pos.y, pos.z);
      if (i == 0) {
        s_centre = pos;
      }
    }
    return;
  }
  // dev: the switch's pull and its switch bit
  if (*s_on == '3' || *s_on == '4') {
    static int s_tr = 0;
    fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ph[0]);
    if (ac != nullptr && (s_tr++ % 30) == 0) {
      ::daObjSwHang_c* sw = static_cast<::daObjSwHang_c*>(ac);
      const u32 prm = fopAcM_GetParam(ac);
      ::zm::Dev("lab: pull switch hang y {:.0f} carried {} switch {:#x} on {}",
                sw->getHangPos().y, ::fopAcM_checkHookCarryNow(ac) ? 1 : 0,
                static_cast<int>(prm & 0xFF),
                static_cast<int>(
                    ::dComIfGs_isSwitch(prm & 0xFF, fopAcM_GetRoomNo(ac))));
    }
    return;
  }
  // the first one, once he hangs on it, flies on along his first facing (into a
  // wall)
  if (*s_on == '5') {
    fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ph[0]);
    if (ac == nullptr) {
      return;
    }
    static const bool kDevTpLinkOn = [] {
      const char* v = std::getenv("ZM_DEV_TPLINK");
      return v && *v == '1';
    }();
    static const f32 kSpeed = [] {
      const char* v = std::getenv("ZM_DEV_PHSPEED");
      return v ? static_cast<f32>(std::atof(v)) : 8.0f;
    }();
    static const s16 kDirOff = [] {
      const char* v = std::getenv("ZM_DEV_PHDIR");
      return v ? static_cast<s16>(std::atof(v) * 182.044f)
               : static_cast<s16>(0);
    }();
    static s16 s_dir = 0x7FFF;
    static f32 s_y = 0.0f;
    static int s_on5 = 0, s_tr = 0;
    if (s_dir == 0x7FFF) {
      const cXyz d = s_centre - link->current.pos;
      s_dir = static_cast<s16>(cM_atan2s(d.x, d.z) + kDirOff);
    }
    const bool hung =
        kDevTpLinkOn ? (link->mProcID == ::daAlink_c::PROC_HOOKSHOT_ROOF_WAIT &&
                        link->mCargoCarryAcKeep.getActor() == ac)
                     : s_ha_hang == s_ph[0];
    if (!hung) {
      if (s_on5 > 0) {
        ::zm::Dev("lab: Peahat 0 stops ({:.0f}, {:.0f}, {:.0f}) - he is off",
                  ac->current.pos.x, ac->current.pos.y, ac->current.pos.z);
      }
      s_on5 = 0;
      return;
    }
    if (++s_on5 == 30) {
      s_y = ac->current.pos.y;
      ::zm::Dev(
          "lab: Peahat 0 flies on at {:.0f} a frame, direction {:#x}, from ({:.0f}, {:.0f}, {:.0f})",
          kSpeed, static_cast<u16>(s_dir), ac->current.pos.x, ac->current.pos.y,
          ac->current.pos.z);
    }
    if (s_on5 < 30) {
      return;
    }
    ac->current.pos.x += kSpeed * cM_ssin(s_dir);
    ac->current.pos.z += kSpeed * cM_scos(s_dir);
    ac->current.pos.y = s_y;
    if ((s_tr++ % 15) == 0) {
      const cXyz lp = kDevTpLinkOn
                          ? link->current.pos
                          : daPy_getPlayerLinkActorClass()->current.pos;
      ::zm::Dev(
          "lab: Peahat 0 at ({:.0f}, {:.0f}, {:.0f}) Link at ({:.0f}, {:.0f}, {:.0f}) TP proc {:#x}",
          ac->current.pos.x, ac->current.pos.y, ac->current.pos.z, lp.x, lp.y,
          lp.z, static_cast<int>(link->mProcID));
    }
    return;
  }
  // the first one flies a circle (its own CC push / height chase stay TP's)
  if (*s_on == '2') {
    fopAc_ac_c* ac = ::fopAcM_SearchByID(s_ph[0]);
    if (ac == nullptr) {
      return;
    }
    ++s_t;
    const s16 a = static_cast<s16>(s_t * (0x10000 / 360));
    ac->current.pos.x = s_centre.x + 300.0f * cM_ssin(a);
    ac->current.pos.z = s_centre.z + 300.0f * cM_scos(a);
    ac->shape_angle.y = ac->current.angle.y = static_cast<s16>(a + 0x4000);
  }
}

// ---- TP's boss body hang (PROC_BOSS_BODY_HANG, d_a_alink_hang.inc:947-1120)
// ---- The Clawshot's flight to Morpheel (B_OB, always) or to Argorok's back
// (B_DR isBack()) ends with TP Link riding the boss (procHookshotFly
// hook:1632-1636): placed on its body each frame (B_OB: body joint 0 + (0,
// 424.9, 347.0); B_DR: its getMtx()), item put away; B stabs (CUT_TYPE_NM_STAB,
// the 4th a big one), A "Finish" once the boss is down (CUT_TYPE_FINISH_STAB);
// each stab sets the boss's onCutDownHitFlg, which it counts
// (b_ob.cpp:1050-1083); the boss shakes him (setOctaIealWildHang) and throws
// him off (cancelOctaIealHang / cancelDragonHangBackJump ->
// procOctaIealSpitInit / procBackJumpInit / large damage). Main (2026-11-21):
// TP runs the proc (hand-off "bosshang": every boss rule and count is TP's
// own), WW Link drawn in TP Link's place with his sword out. Poses until main
// picks from a TP vs WW sheet: hold = WW crouch, stabs = WW's downward
// jump-attack cut (JATTCKCUT; the 4th slower), Finish = WW's jump attack
// wind-up then the cut, clinging / shaken (WAIT_B) = his crouch with a small
// shake; Morpheel spitting him out (PROC_OCTAIEAL_SPIT): WW's knocked-back
// pose.
namespace {
// The pose the boss hang puppet plays (its key; -1: none yet).
int s_bh_key = -1;
}  // namespace

// ww_bootswater.inc
namespace {
bool ZmDeepWater(daPy_lk_c* b);
}  // namespace
// Starts TP's boss body hang on `ac`: his hookshot put away, TP Link where he
// is; TP runs it from here (ZmBosshangTpRuns). Without TP Link: a fall.
void ZmHookActorBossHang(daPy_lk_c* b, fopAc_ac_c* ac) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    b->procFall_init(1, 0.0f);
    return;
  }
  ZmHangAimEnd(b);
  // (TP: deleteEquipItem - his hookshot goes; the puppet draws his sword)
  b->deleteEquipItem(FALSE);
  // (the mirrored Clawshot: TP has no Clawshot models to put away)
  a->mEquipItem = ::dItemNo_NONE_e;
  a->mItemMode = 0;
  a->current.pos = a->old.pos = b->current.pos;
  a->shape_angle = b->shape_angle;
  a->current.angle.y = b->shape_angle.y;
  a->speed = ::cXyz::Zero;
  s_boss_hang_water = ZmDeepWater(b);
  a->procBossBodyHangInit(ac);
  s_boss_hang = true;
  s_bh_key = -1;
  ::zm::Dev(
      "boss hang: on {} (TP PROC_BOSS_BODY_HANG, {}) at ({:.0f}, {:.0f}, {:.0f})",
      ZmHookActorName(ac),
      fopAcM_GetName(ac) == ::fpcNm_B_DR_e ? "Argorok's back" : "Morpheel",
      a->current.pos.x, a->current.pos.y, a->current.pos.z);
}

// hooks.cpp TpHandoffReason: TP runs Link while the boss hang (and Morpheel's
// spit) lasts
void ZmBossLabHangTrace(::daAlink_c* link);  // ww_boss_lab.inc
bool ZmBosshangTpRuns(::daAlink_c* link) {
  if (!s_boss_hang || link == nullptr) {
    return false;
  }
  // TP Link's flight under water marks him moving in the water
  // (checkSwimAction: checkPossibleWaterInMode -> FLG0_WATER_IN_MOVE) and
  // leaves FLG0_SWIM_UP off. WW's frame that began the hang put TP's flags back
  // to "not swimming" (ZmBootsWaterFrame: SWIM_UP on), and TP's water code
  // held him under the arena's ceiling instead of on Morpheel - its stabs never
  // counted and the hang never ended (a Clawshot fired swimming:
  // ww_swimhook.inc)
  if (s_boss_hang_water) {
    s_boss_hang_water = false;
    link->onNoResetFlg0(::daPy_py_c::FLG0_WATER_IN_MOVE);
    link->offNoResetFlg0(::daPy_py_c::FLG0_SWIM_UP);
  }
  if (link->mProcID == ::daAlink_c::PROC_BOSS_BODY_HANG ||
      link->mProcID == ::daAlink_c::PROC_OCTAIEAL_SPIT) {
    ZmBossLabHangTrace(link);
    return true;
  }
  s_boss_hang = false;
  // (ridden tilted)
  if (daPy_lk_c* b = daPy_getPlayerLinkActorClass()) {
    b->shape_angle.z = 0;
  }
  ::zm::Dev(
      "boss hang: over - TP proc {:#x} at ({:.0f}, {:.0f}, {:.0f}) speed {:.1f} / {:.1f}",
      static_cast<int>(link->mProcID), link->current.pos.x, link->current.pos.y,
      link->current.pos.z, link->speedF, link->speed.y);
  return false;
}

// The puppet (ww_puppet.inc): TP's boss hang states as WW poses. False: not the
// boss hang.
bool ZmPuppetBosshang(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || (tp_proc != ::daAlink_c::PROC_BOSS_BODY_HANG &&
                       tp_proc != ::daAlink_c::PROC_OCTAIEAL_SPIT)) {
    s_bh_key = -1;
    return false;
  }
  const int st = tp_proc == ::daAlink_c::PROC_OCTAIEAL_SPIT
                     ? 0x1FF
                     : static_cast<int>(a->field_0x3198);
  const int stabs = a->mProcVar5.field_0x3012;
  const f32 tp_frame = a->mUnderFrameCtrl[0].getFrame();
  int ww = daPy_lk_c::ANM_CROUCH;
  f32 rate = 1.0f;
  bool loop = false;
  switch (st) {
    // clinging / shaken (ANM_*_HANG_WAIT_B; main: his crouch held, shaken a
    // little - ZmPuppetBosshangPlace)
    case 0x16B: break;
    case 0x16C:  // a stab (ANM_*_CUT)
      ww = daPy_lk_c::ANM_JATTCKCUT;
      break;
    case 0x16D:  // the 4th, a big stab (ANM_*_CUT_B)
      ww = daPy_lk_c::ANM_JATTCKCUT;
      rate = 0.6f;
      break;
    case 0x16E:  // Finish (ANM_*_CUT_FINAL: its stab at TP frame 61)
      ww = tp_frame < 55.0f ? daPy_lk_c::ANM_JATTACK : daPy_lk_c::ANM_JATTCKCUT;
      break;
    case 0x1FF:  // Morpheel spits him out
      ww = daPy_lk_c::ANM_DAMB;
      break;
    default:  // 0x169 caught on, 0x16A hold
      break;
  }
  const int key = st | (stabs << 12) | (ww << 16);
  if (key != s_bh_key || puppet_anm != ww) {
    s_bh_key = key;
    if (b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
      b->deleteEquipItem(FALSE);
      b->setSwordModel(FALSE);
    }
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(ww), rate, 0.0f, -1,
                          3.0f);
    if (loop) {
      b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setAttribute(
          J3DFrameCtrl::EMode_LOOP);
    }
    puppet_anm = ww;
    ::zm::Dev(
        "boss hang: TP state {:#x} stab {} frame {:.0f} -> WW pose {:#x} rate {:.1f}",
        st, stabs, tp_frame, ww, rate);
  }
  b->m34C2 = 0;
  static int s_tr = 0;
  if ((s_tr++ % 30) == 0) {  // dev
    const J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    ::zm::Dev(
        "boss hang: WW proc {:#x} anm {:#x} frame {:.1f} / {} rate {:.2f} sword {}",
        static_cast<int>(b->mCurProc), puppet_anm, fc.getFrame(),
        static_cast<int>(fc.getEnd()), fc.getRate(),
        b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e ? 1 : 0);
  }
  return true;
}

// The puppet's placing (ww_puppet.inc): TP turns Link with the boss's body in
// all three angles
void ZmPuppetBosshangPlace(daPy_lk_c* b, ::daAlink_c* tp) {
  if (tp->mProcID != ::daAlink_c::PROC_BOSS_BODY_HANG) {
    return;
  }
  b->shape_angle.x = tp->shape_angle.x;
  b->shape_angle.z = tp->shape_angle.z;
  // clinging (TP's WAIT_B): his crouch, shaken a little (main's pick)
  if (tp->field_0x3198 == 0x16B) {
    static int s_t = 0;
    ++s_t;
    b->shape_angle.z +=
        static_cast<s16>(0x300 * cM_ssin(static_cast<s16>(s_t * 0x1C00)));
    b->shape_angle.x +=
        static_cast<s16>(0x180 * cM_ssin(static_cast<s16>(s_t * 0x2500)));
  }
}

// TP's Iron Boots on the ceiling hang (checkLandHookshotHang: the boots item
// while hanging -> procHookshotRoofBoots, setHeavyBoots toggles them; on
// Argorok, once on they stay on): WW's boots flag (his boots drawn, TP's
// mirrored), his hang pose kept. True: the boots changed this frame.
bool ZmHookRoofBoots(daPy_lk_c* b) {
  // (TP: on Argorok with the boots on, no change)
  if (ZmHookActorRoofNoLetGo(b)) {
    return false;
  }
  for (u8 btn = 0; btn < 2; ++btn) {
    if (::dComIfGp_getSelectItem(btn) != ::dItemNo_HVY_BOOTS_e ||
        !(btn == 0 ? b->itemTriggerX() : b->itemTriggerY())) {
      continue;
    }
    if (b->checkEquipHeavyBoots()) {
      b->offNoResetFlg0(daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
    } else {
      b->onNoResetFlg0(daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
      // (TP procHookshotRoofBoots frame 10)
      ::dComIfGp_getVibration().StartShock(3, 1, ::cXyz(0.0f, 1.0f, 0.0f));
    }
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    ::zm::Dev("hook hang: Iron Boots {} (on {})",
              b->checkEquipHeavyBoots() ? "on" : "off",
              s_ha_hang != fpcM_ERROR_PROCESS_ID_e
                  ? ZmHookActorName(::fopAcM_SearchByID(s_ha_hang))
                  : "a ceiling");
    return true;
  }
  return false;
}

// lab: ZM_DEV_BOSSHANG=dr|ob[,secs[,wildSecs[,startSecs]]] - puts him on the
// boss's body as his Clawshot would (Argorok B_DR / Morpheel B_OB in their
// arenas: the real hook needs phase 2), startSecs (5) after he can play; after
// wildSecs (default 0 = never) the boss shakes him (setOctaIealWildHang), after
// secs (default 20) it throws him off (cancelDragonHangBackJump /
// cancelOctaIealHang) - B presses in a pad script stab
void ZmHookActorBossLab(::daAlink_c* link) {
  static const char* s_on = std::getenv("ZM_DEV_BOSSHANG");
  if (!s_on) {
    return;
  }
  static int s_wait = 0, s_t = -1;
  static f32 s_end = 20.0f, s_wild = 0.0f;
  static bool s_dragon = s_on[0] == 'd';
  static const bool kDevTpLinkOn = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  if (s_t < 0) {
    static f32 s_start = 5.0f;
    if (s_wait == 0) {
      std::sscanf(s_on + 2, ",%f,%f,%f", &s_end, &s_wild, &s_start);
    }
    // (WwLabSetup runs while he plays)
    if (++s_wait < static_cast<int>(s_start * 30.0f)) {
      return;
    }
    struct Q {
      s16 name;
      fopAc_ac_c* a;
    } q{s_dragon ? ::fpcNm_B_DR_e : ::fpcNm_B_OB_e, nullptr};
    ::fopAcM_Search(
        [](void* a, void* d) -> void* {
          Q* q = reinterpret_cast<Q*>(d);
          if (fopAcM_IsActor(reinterpret_cast<fopAc_ac_c*>(a)) &&
              fopAcM_GetName(reinterpret_cast<fopAc_ac_c*>(a)) == q->name &&
              q->a == nullptr) {
            q->a = reinterpret_cast<fopAc_ac_c*>(a);
          }
          return nullptr;
        },
        &q);
    daPy_lk_c* b = daPy_getPlayerLinkActorClass();
    if (q.a == nullptr || (b == nullptr && !kDevTpLinkOn)) {
      if (s_wait % 150 == 0) {
        ::zm::Dev("lab boss hang: no {} yet", s_dragon ? "B_DR" : "B_OB");
      }
      return;
    }
    s_t = 0;
    ::zm::Dev("lab boss hang: {} at ({:.0f}, {:.0f}, {:.0f})",
              s_dragon ? "B_DR" : "B_OB", q.a->current.pos.x,
              q.a->current.pos.y, q.a->current.pos.z);
    if (kDevTpLinkOn) {  // (TP Link references: TP's own proc, TP Link drawn)
      link->procBossBodyHangInit(q.a);
    } else {
      ZmHookActorBossHang(b, q.a);
    }
    return;
  }
  if (kDevTpLinkOn) {
    ZmHookActorBossLabTick(link);
  }
}

// (from ZmBosshangTpRuns: TP runs Link meanwhile)
void ZmHookActorBossLabTick(::daAlink_c* link) {
  static const char* s_on = std::getenv("ZM_DEV_BOSSHANG");
  if (!s_on || link->mProcID != ::daAlink_c::PROC_BOSS_BODY_HANG) {
    return;
  }
  static int s_t = 0;
  static f32 s_end = 20.0f, s_wild = 0.0f;
  static const bool kDragon = s_on[0] == 'd';
  if (s_t == 0) {
    std::sscanf(s_on + 2, ",%f,%f", &s_end, &s_wild);
  }
  ++s_t;
  // ZM_DEV_BHCAM=dist,height,angleDeg: the camera close on him (pose sheets;
  // angle 0 = in front of him)
  static f32 s_cam[3] = {0.0f, 0.0f, 0.0f};
  static const bool kDevBhCamOn = [] {
    const char* v = std::getenv("ZM_DEV_BHCAM");
    return v &&
           std::sscanf(v, "%f,%f,%f", &s_cam[0], &s_cam[1], &s_cam[2]) >= 2;
  }();
  if (kDevBhCamOn) {
    if (camera_process_class* cam =
            ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0))) {
      const s16 y = static_cast<s16>(link->shape_angle.y +
                                     static_cast<s16>(s_cam[2] * 182.044f));
      cXyz center = link->current.pos;
      center.y += 60.0f;
      cXyz eye(center.x + s_cam[0] * cM_ssin(y), center.y + s_cam[1],
               center.z + s_cam[0] * cM_scos(y));
      cam->mCamera.Stop();
      cam->mCamera.Set(center, eye, 55.0f, 0);
      if (s_t == static_cast<int>(s_end * 30.0f)) {
        cam->mCamera.Start();
      }
    }
  }
  if (s_wild > 0.0f && s_t == static_cast<int>(s_wild * 30.0f)) {
    ::zm::Dev("lab boss hang: the boss shakes him");
    link->setOctaIealWildHang();
  }
  if (s_t == static_cast<int>(s_end * 30.0f)) {
    ::zm::Dev("lab boss hang: the boss throws him off");
    if (kDragon) {
      link->cancelDragonHangBackJump();
    } else {
      link->cancelOctaIealHang();
    }
  }
}

// An event that runs while he hangs on his Clawshot (a City pull switch
// reaching its stop orders its own event) and gives Link no part (no "Alink"
// staff, no demo actor): TP Link stays in his hang through it (TP setDemoData:
// system demo mode 65, his proc kept); he does too, instead of being handed to
// TP's code (WwBodyOwnEvent).
bool ZmHookHangOwnEvent(daPy_lk_c* b) {
  if (b == nullptr || !::dComIfGp_event_runCheck()) {
    return false;
  }
  if (b->mCurProc != daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e &&
      b->mCurProc != daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e) {
    return false;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || ::dDemo_c::getActor(a->demoActorID) != nullptr) {
    return false;
  }
  const bool own = ::dComIfGp_evmng_getMyStaffId("Alink", a, 0) == -1;
  static bool s_last = false;
  if (own != s_last) {
    s_last = own;
    ::zm::Dev("hook hang: event {} - {}",
              ::dComIfGp_getEventManager().getRunEventName()
                  ? ::dComIfGp_getEventManager().getRunEventName()
                  : "?",
              own ? "no part for Link: he keeps hanging"
                  : "Link has a part: TP runs him");
  }
  return own;
}

// His grab / carry (inside namespace ww, after tww's player code; tww
// d_a_player_grab.inc runs as is). TP actors that put themselves in Link's
// hands call TP's daAlink_c::setForceGrab: the Helmasaur helmet pulled off by
// the Clawshot (d_a_e_mm_mt.cpp e_mm_hookCheck, when the hook carry ends), the
// hookshot bomb (d_a_nbomb.cpp). TP Link's own grab code doesn't run for him,
// so TP's setForceGrab left the helmet "carried" by nobody, floating where his
// hookshot let go of it. While he is active the call comes here
// (ww_link/moves/forced_grab.cc hook): he catches it WW style - he holds it
// over his head with WW's grab procs (procGrabWait and the moves with the grab
// upper body), A throws it (procGrabThrow), R puts it down - and TP's actor
// sees what TP Link's grab would give it (carry-now status, its position set at
// his hands every frame by WW's setGrabItemPos). Included in player_unit.cc
// after grappling_hook.inc; it leaves namespace ww briefly for declarations in
// namespace zm.

}  // namespace ww
namespace zm {
bool TpSwitchBall(fopAc_ac_c* actor);  // switch_ball.cc: a ball switch's ball
// what TP Link holds for him to take
fopAc_ac_c* TpGrabTakeBack(fopAc_ac_c* ww_held);
void TpGrabMirror(fopAc_ac_c* ww_held);  // TP Link's grab holds what he holds
// TP Link keeps it through a handoff
bool TpGrabHandover(fopAc_ac_c* ww_held);
// a ball switch's pedestal to put its ball on
bool TpForcePutPos(cXyz* pos);
// TP carries it slowly (checkGrabSlowMoveActor)
bool TpCarrySlow(fopAc_ac_c* actor);
bool TpBombPlayerMade(fopAc_ac_c* actor);  // one of Link's own TP bombs
}  // namespace zm
namespace ww {

namespace {
// caught this frame: his grab procs start next execute
fpc_ProcID s_zm_catch = fpcM_ERROR_PROCESS_ID_e;
// His put-down reach (WW m35C8: how far past his hands he sets his load down;
// TP field_0x33e4). His lift measures its own (tww procGrabUp_init: back where
// it stood). TP's setForceGrab gives 38 (d_a_alink_grab.inc:99)
constexpr f32 kForceGrabReach = 38.0f;
// caught (TP's force grab): that reach once his lift of it is over
fpc_ProcID s_zm_forced = fpcM_ERROR_PROCESS_ID_e;
// his load and its reach, last frame he held one
fpc_ProcID s_zm_held = fpcM_ERROR_PROCESS_ID_e;
f32 s_zm_held_reach = 0.0f;
}  // namespace

// TP's setForceGrab(actor, i_ignoreEvent, i_fromHookshot) rules
// (d_a_alink_grab.inc), in WW terms: not in an event (unless told to), and
// either on a horse (TP Link only) or (hookshot catch) holding his hookshot in
// its ready pose - TP: checkHookshotItem(mEquipItem) && checkHookshotAnime();
// here his hookshot ready upper body in his two hookshot procs (aim, L-locked
// move).
BOOL ZmForceGrab(daPy_lk_c* link, fopAc_ac_c* actor, int ignore_event,
                 int from_hookshot) {
  if (link == nullptr || actor == nullptr) {
    return FALSE;
  }
  if (!ignore_event && dComIfGp_event_runCheck()) {
    return FALSE;
  }
  const bool hookshot_ready =
      from_hookshot && link->mEquipItem == dItemNo_HOOKSHOT_e &&
      link->checkHookshotReadyAnime() &&
      (link->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e ||
       link->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_MOVE_e);
  if (!hookshot_ready || link->mActorKeepGrab.getActor() != nullptr) {
    ::zm::Dev("grab: TP force grab of {} refused (equip {:#x} proc {:#x})",
              static_cast<int>(fopAcM_GetName(actor)),
              static_cast<int>(link->mEquipItem),
              static_cast<int>(link->mCurProc));
    return FALSE;
  }
  // what TP's setGrabItemActor gives the actor right away (it checks carry-now
  // from its next frame)
  fopAcM_setCarryNow(actor, TRUE);
  link->mActorKeepGrab.setData(actor);
  s_zm_catch = fopAcM_GetID(actor);
  s_zm_forced = s_zm_catch;
  ::zm::Dev("grab: caught {} (proc id {}) from {}",
            static_cast<int>(fopAcM_GetName(actor)),
            static_cast<int>(fopAcM_GetID(actor)),
            hookshot_ready ? "his hookshot" : "TP");
  return TRUE;
}

// Start of his execute: he lifts a caught actor over his head with WW's lift
// (tww procGrabUp: GRABUP, carrying it from where it is to his hands, then
// initGrabNextMode -> procGrabWait). TP Link lifts it the same way (its grab-up
// animation); TP's helmet turns itself over while it rises (e_mm_mt_carry:
// rotation eased to upside down) - put straight over his head it swung through
// him (user).
void ZmGrabFlagsClear();
void ZmGrabPace(daPy_lk_c* link);
void ZmGrabExecute(daPy_lk_c* link) {
  // TP Link's grab reset flags of his last frame (ZmGrabAfter)
  ZmGrabFlagsClear();
  ZmGrabPace(link);      // his lift / throw over TP Link's time (below)
  ZmBombPutStart(link);  // a bombling to set down (bombs.inc)
  // TP Link kept a carried TP object through an event (or TP's scene start gave
  // it to him): his again
  if (fopAc_ac_c* held =
          ::zm::TpGrabTakeBack(link->mActorKeepGrab.getActor())) {
    link->mActorKeepGrab.setData(held);
    link->initGrabNextMode();  // held over his head, as after his lift
    // the load's own reach (a big pot lifted at 110 goes down at 110, not at
    // 85); one TP gave TP Link by its force grab (a Sol in his hands at a
    // scene's start, d_a_alink.cpp:5107): TP's 38 - his new body's was 0
    link->m35C8 =
        fopAcM_GetID(held) == s_zm_held ? s_zm_held_reach : kForceGrabReach;
    ::zm::Dev("grab: put reach {:.0f} ({})", link->m35C8,
              fopAcM_GetID(held) == s_zm_held ? "its own" : "TP's force grab");
  }
  if (fopAc_ac_c* held = link->mActorKeepGrab.getActor()) {
    if (fopAcM_GetID(held) == s_zm_forced &&
        link->mCurProc != daPy_lk_c::daPyProc_GRAB_UP_e &&
        s_zm_catch == fpcM_ERROR_PROCESS_ID_e) {
      s_zm_forced = fpcM_ERROR_PROCESS_ID_e;
      ::zm::Dev(
          "grab: caught load's put reach {:.0f} -> {:.0f} (TP setForceGrab)",
          link->m35C8, kForceGrabReach);
      link->m35C8 = kForceGrabReach;
    }
    s_zm_held = fopAcM_GetID(held);
    s_zm_held_reach = link->m35C8;
  }
  // TP's objects ask TP Link's grab (getGrabActorID)
  ::zm::TpGrabMirror(link->mActorKeepGrab.getActor());
  // TP's ball switches turn Link to their pedestal as he puts their ball down
  // (TP procGrabPutInit / procGrabPut: faces mForcePutPos, cLib_addCalcAngleS
  // 2, 0x2000, 0x800 each frame of the put)
  {
    static bool s_asked = false, s_turn = false;
    static cXyz s_asked_pos;
    static s16 s_turn_angle = 0;
    static int s_last_proc = -1;
    cXyz pos;
    const bool asked = ::zm::TpForcePutPos(&pos);
    if (link->mCurProc == daPy_lk_c::daPyProc_GRAB_PUT_e) {
      if (s_last_proc != daPy_lk_c::daPyProc_GRAB_PUT_e) {
        s_turn = asked || s_asked;
        if (s_turn) {
          s_turn_angle = cLib_targetAngleY(&link->current.pos,
                                           asked ? &pos : &s_asked_pos);
        }
      }
      if (s_turn) {
        cLib_addCalcAngleS(&link->shape_angle.y, s_turn_angle, 2, 0x2000,
                           0x800);
        link->current.angle.y = link->shape_angle.y;
      }
    }
    s_asked = asked;
    if (asked) {
      s_asked_pos = pos;
    }
    s_last_proc = link->mCurProc;
  }
  // dev: ZM_DEV_BALLPOS=x,y,z[,yawDeg][;x,y,z[,yawDeg]...] - each time he lifts
  // a ball switch's ball, he is put at the next spot with it (ball switch labs:
  // carry from the ball's spot to a far pedestal) (and again in each new room
  // he carries it into: carry-through-door labs)
  static fpc_ProcID s_zm_ball_lifted = fpcM_ERROR_PROCESS_ID_e;
  static int s_zm_ball_room = -1;
  if (const char* pv = std::getenv("ZM_DEV_BALLPOS");
      pv && link->mCurProc == daPy_lk_c::daPyProc_GRAB_WAIT_e &&
      ::zm::TpSwitchBall(link->mActorKeepGrab.getActor()) &&
      (link->mActorKeepGrab.getID() != s_zm_ball_lifted ||
       ::dComIfGp_roomControl_getStayNo() != s_zm_ball_room)) {
    s_zm_ball_lifted = link->mActorKeepGrab.getID();
    s_zm_ball_room = ::dComIfGp_roomControl_getStayNo();
    static int s_spot = 0;
    for (int i = 0; i < s_spot && pv != nullptr; ++i) {
      pv = std::strchr(pv, ';') ? std::strchr(pv, ';') + 1 : nullptr;
    }
    ++s_spot;
    cXyz p;
    f32 yaw = -1.0f;
    if (pv != nullptr &&
        std::sscanf(pv, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
      link->current.pos = link->old.pos = p;
      if (yaw >= 0.0f) {
        link->shape_angle.y = link->current.angle.y =
            static_cast<s16>(yaw * 182.044f);
      }
      link->mAcch.m_gnd.ClearPi();
      link->mAcch.ClrGroundHit();
      ::zm::Dev("lab: carried ball moved with him to ({:.0f}, {:.0f}, {:.0f})",
                p.x, p.y, p.z);
    }
  }
  if (s_zm_catch == fpcM_ERROR_PROCESS_ID_e) {
    return;
  }
  const fpc_ProcID id = s_zm_catch;
  s_zm_catch = fpcM_ERROR_PROCESS_ID_e;
  if (link->mActorKeepGrab.getID() != id ||
      link->mActorKeepGrab.getActor() == nullptr) {
    return;
  }
  // his hookshot goes away (TP's setForceGrab: deleteEquipItem)
  link->deleteEquipItem(FALSE);
  link->procGrabUp_init();
}

// WW's lift (A at an actor that offers carrying: TP's attention list, type
// CARRY) goes by TP Link's rule (d_a_alink.cpp setDoStatus, human Link, CARRY
// entry not carried yet): TP's goat-catch actors (Gorons, Dangoro, goats) are
// "Grab" (goron_catch.inc), nothing with magnet boots on, insects are
// "Catch", small keys and CARRY_ITEM actors (sticks, sign pieces, swords,
// lantern) a one-hand pick-up, call grass "Pick" (call_grass.inc), CARRY_TYPE_8
// (cat, dog) "Carry", no lift through a wall (checkGrabLineCheck), none at
// B_MGN; everything else TP Link lifts (BUTTON_STATUS_UNK_31,
// procGrabReadyInit): pots, boxes, barrels, skulls, Deku nuts, cannonballs,
// Sols (Obj_Carry), rocks (Obj_Stone), bombs, Bomblings, Bombfish, statues,
// pumpkins... The pick-ups, the catch, the arms carry and the cucco glide are
// not his yet (user 2026-10-29: liftable objects only) - no prompt for those.
// TP's objects ask TP Link's grab (getGrabActorID): it mirrors his
// (switch_ball.cc TpGrabMirror). (The Helmasaur helmet and Ordon's cradle
// stay as before: the helmet's carry is its own, the cradle carries like a TP
// chicken.)
bool ZmWwLiftable(daPy_lk_c* link, fopAc_ac_c* actor) {
  if (actor == nullptr) {
    return false;
  }
  const s16 name = fopAcM_GetName(actor);
  if (name == ::fpcNm_E_MM_MT_e || ::zm::TpSwitchBall(actor) ||
      name == ::fpcNm_OBJ_KAGO_e) {
    return true;
  }
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (tp == nullptr) {
    return false;
  }
  if (name == ::fpcNm_E_GOB_e || name == ::fpcNm_COW_e ||
      (name == ::fpcNm_OBJ_GRA_e && ::daAlink_c::checkSpecialNpc(actor))) {
    return false;
  }
  if (tp->checkMagneBootsOn() || tp->checkInsectActorName(actor)) {
    return false;
  }
  if (name == ::fpcNm_Obj_SmallKey_e || name == ::fpcNm_Obj_Yobikusa_e ||
      name == ::fpcNm_B_MGN_e) {
    return false;
  }
  // (TP's cucco glide: not his yet)
  if (name == ::fpcNm_NI_e || name == ::fpcNm_NPC_TKJ2_e) {
    return false;
  }
  if (::fopAcM_CheckCarryType(actor, ::fopAcM_CARRY_ITEM) ||
      ::fopAcM_CheckCarryType(actor, ::fopAcM_CARRY_TYPE_8)) {
    return false;
  }
  // TP checkGrabLineCheck: from Link's attention point (TP's, 150 up) to the
  // actor's, 10 higher - a wall between
  cXyz from(link->current.pos.x, link->current.pos.y + 150.0f,
            link->current.pos.z);
  cXyz to(actor->attention_info.position.x,
          actor->attention_info.position.y + 10.0f,
          actor->attention_info.position.z);
  if (::fopAcM_lc_c::lineCheck(&from, &to, actor) &&
      ::fopAcM_lc_c::checkWallHit()) {
    return false;
  }
  return true;
}

// TP's carry classes (fopAcM_CARRY_*) in the words of WW's grab code, which
// reads WW actor status bits: 0x10000 = heavy (WW: Power Bracelets, heavy
// stance, throw only), 0x8000000 = lifted with a strain and a rebound. On TP's
// actors those bits mean other things (Bomblings carry 0x10000, goats
// 0x8000000), so his grab reads TP's classes instead (port rule "grab: TP carry
// classes"): heavy = TP's HEAVY (cannonball, Dominion statue, big rock: TP's
// heavy throw), strain + rebound = TP's procGrabReady recoil + procGrabRebound
// set (UNK_40 | HEAVY | TYPE_1: also big pots, barrels, pumpkins).
BOOL ZmGrabStts(fopAc_ac_c* actor, u32 ww_mask) {
  if (actor == nullptr) {
    return FALSE;
  }
  const bool heavy = ::fopAcM_CheckCarryType(actor, ::fopAcM_CARRY_HEAVY) != 0;
  const bool rebound =
      ::fopAcM_CheckCarryType(
          actor, static_cast<::fopAcM_CARRY>(::fopAcM_CARRY_UNK_40 |
                                             ::fopAcM_CARRY_TYPE_1)) != 0;
  return ((ww_mask & 0x10000) && heavy) ||
         ((ww_mask & 0x8000000) && (heavy || rebound));
}
// TP Link lifts heavy things without gloves
bool ZmGrabNoGlove(fopAc_ac_c* actor) { return actor != nullptr; }

// User 2026-10-29: TP's heavy loads are carried in WW's heavy carry pose (WW's
// special heavy state: the big pig - GRABWAITB), but walking at TP's speed (not
// WW's heavy state: checkHeavyStateOn keeps WW's own)
BOOL ZmGrabSpecialHeavy(daPy_lk_c* link) {
  return link->checkGrabSpecialHeavyState() ||
         ZmGrabStts(link->mActorKeepGrab.getActor(), 0x10000);
}

// TP's slow carry (daAlink_c::setNormalSpeedF: checkGrabSlowMoveActor - HEAVY,
// big pots, barrels): his walk is capped at TP's indoor speed (TP's mMaxSpeed *
// mIndoorSpeedFactor, world units per frame: TP Link's pace - a share of his
// own top speed was slower than TP Link's, 229 vs 409 in the same second)
f32 ZmCarrySpeed(daPy_lk_c* link, f32 speed) {
  fopAc_ac_c* held = link->mActorKeepGrab.getActor();
  if (held == nullptr) {
    return speed;
  }
  const bool slow = ::zm::TpCarrySlow(held);
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (!slow || tp == nullptr) {
    return speed;
  }
  const f32 cap =
      tp->mpHIO->mMove.m.mMaxSpeed * tp->mpHIO->mBasic.m.mIndoorSpeedFactor;
  return speed > cap ? cap : speed;
}

// TP's carry controls (daAlink_c::checkNextActionGrab; user 2026-10-29): A =
// "Place" standing still, "Throw" moving (stick past getGrabThrowRate) or
// Z-targeting; things that can't be thrown are placed; A opens a door for a
// load that may go through (Sols); R does nothing (Dusklight's R+Y changes him
// with the load in hand, wolf_transform.inc; Z calls Midna: ZmMidnaZtalk).
// Replaces WW's (A throw, R put down).
BOOL ZmCarryNextAction(daPy_lk_c* link) {
  fopAc_ac_c* held = link->mActorKeepGrab.getActor();
  if (held == nullptr) {
    return FALSE;
  }
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  ::dComIfGp_setRStatus(::BUTTON_STATUS_NONE, 0);
  u8 st;
  if (link->mpAttnActorLockOn == nullptr && link->mpAttnEntryA != nullptr &&
      link->mpAttnEntryA->mType == fopAc_Attn_TYPE_DOOR_e &&
      fopAcM_CheckStatus(held, fopAcStts_UNK2000000_e)) {
    st = ::BUTTON_STATUS_OPEN;
  } else {
    // TP getGrabThrowRate (heavy state: * mHeavySpeedMultiplier)
    f32 rate = 0.6f;
    if (link->checkHeavyStateOn() && tp != nullptr) {
      rate *= tp->mHeavySpeedMultiplier;
    }
    // TP checkGrabNotThrow
    const bool no_throw =
        ::fopAcM_CheckCarryType(held, ::fopAcM_CARRY_TYPE_8) != 0;
    st = ((!link->checkAttentionLock() && link->mStickDistance <= rate) ||
          no_throw)
             ? static_cast<u8>(::BUTTON_STATUS_PLACE)
             : static_cast<u8>(::BUTTON_STATUS_THROW);
  }
  // TP's put prompts asked by objects (end-reset flags TP clears at its
  // execute's end, which doesn't run for him): Snowpeak's cannon "Insert"
  // (d_a_obj_Y_taihou onDoExchangePutIn), the cheese / pumpkin tray "Place"
  // emphasised (d_a_obj_lv5yiblltray onDoPutEmphasys) - A puts it down as for
  // Place; cleared after his frame (ZmGrabAfter)
  u8 flag = 0;
  if (tp != nullptr && st == ::BUTTON_STATUS_PLACE) {
    if (tp->checkEndResetFlg1(::daPy_py_c::ERFLG1_DO_EXCHANGE_PUT_IN)) {
      ::dComIfGp_setDoStatus(::BUTTON_STATUS_INSERT,
                             ::BUTTON_STATUS_FLAG_EMPHASIS);
      flag = 1;
    } else if (tp->checkEndResetFlg1(::daPy_py_c::ERFLG1_DO_PUT_EMPHASYS)) {
      flag = ::BUTTON_STATUS_FLAG_EMPHASIS;
    }
  }
  if (flag != 1) {
    ::dComIfGp_setDoStatus(st, flag);
  }
  if (link->doTrigger() && st == ::BUTTON_STATUS_OPEN) {
    fopAcM_orderDoorEvent(link, link->mpAttnActorA);
    return TRUE;
  }
  // TP: a bomb of his own also goes with its item button
  const bool bomb_btn = ::zm::TpBombPlayerMade(held) &&
                        link->checkSetItemTrigger(dItemNo_BOMB_BAG_e, FALSE);
  if (link->doTrigger() || bomb_btn) {
    if (st == ::BUTTON_STATUS_PLACE) {
      return link->procGrabPut_init();
    }
    if (st == ::BUTTON_STATUS_THROW) {
      return link->procGrabThrow_init(0);
    }
  }
  return FALSE;
}

// TP's throw (daAlink_c::setGrabItemThrow) at his release frame (WW's
// procGrabThrow, port rule): TP's throw speeds (its bomb HIO), the load set off
// 90 ahead and 15 up, pitched at a Z target (getBodyAngleXAtnActor: from his
// body, 40 below the target's eyes, within +-0x2000) - TP's carry objects fly
// by their own throw speeds and that pitch (daObjCarry_c mode_proc_carry); a
// one-hand (SIDE) load turns to the Z target. TP Link's GRAB_THROW reset flag
// (ZmGrabAfter mirrors the others).
void ZmTpGrabThrow(daPy_lk_c* link, fopAc_ac_c* held) {
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (held == nullptr || tp == nullptr) {
    return;
  }
  held->current.angle.y = link->shape_angle.y;
  held->speedF = tp->mpHIO->mItem.mBomb.m.mThrowSpeedH;
  held->speed.y = tp->mpHIO->mItem.mBomb.m.mThrowSpeedV;
  fopAc_ac_c* target = link->mpAttnActorLockOn;
  s16 pitch = 0;
  if (target != nullptr) {
    MtxP root = link->mpCLModel->getAnmMtx(CL_JNT_LINK_ROOT_e);
    cXyz d(target->eyePos.x - root[0][3], target->eyePos.y - root[1][3] - 40.0f,
           target->eyePos.z - root[2][3]);
    if (d.abs() >= 1.0f) {
      pitch = cLib_minMaxLimit<s16>(d.atan2sY_XZ(), -0x2000, 0x2000);
    }
  }
  held->current.angle.x = pitch;
  // Where TP's load starts its flight: TP Link's hands at TP's release frame +
  // the 90 / 15 set-off, from his feet in his facing - measured TP Link throws
  // (critic r1: from his WW hands it flew from 49-74 lower and landed short):
  // one-hand (SIDE: small pots, skulls, nuts, bombs) 78 ahead 168 up, heavy 137
  // / 172, others 75 / 197
  const bool heavy = ::fopAcM_CheckCarryType(held, ::fopAcM_CARRY_HEAVY) != 0;
  const bool side = ::fopAcM_CheckCarryType(held, ::fopAcM_CARRY_SIDE) != 0;
  const f32 fwd = heavy  ? 137.0f
                  : side ? 78.0f
                         : 75.0f,
            up = heavy  ? 172.0f
                 : side ? 168.0f
                        : 197.0f;
  // TP sets it off without a wall check: TP Link keeps further from walls (his
  // body is wider), WW Link's load set off from against a wall went through it
  // and fell out of the world (a skull at Arbiter's Grounds) - the set-off
  // stops short of a wall between his body and that place (TP's load then
  // breaks on the wall, as TP's did)
  const cXyz from(link->current.pos.x, link->current.pos.y + up,
                  link->current.pos.z);
  cXyz to(link->current.pos.x + fwd * cM_ssin(link->shape_angle.y),
          link->current.pos.y + up,
          link->current.pos.z + fwd * cM_scos(link->shape_angle.y));
  if (::fopAcM_lc_c::lineCheck(&from, &to, held)) {
    const cXyz cross = ::fopAcM_lc_c::getCross();
    to.set(cross.x - 30.0f * cM_ssin(link->shape_angle.y), to.y,
           cross.z - 30.0f * cM_scos(link->shape_angle.y));
    ::zm::Dev(
        "grab: TP throw set-off stopped at a wall ({:.0f}, {:.0f}, {:.0f})",
        cross.x, cross.y, cross.z);
  }
  held->current.pos = to;
  if (target != nullptr && ::fopAcM_CheckCarryType(held, ::fopAcM_CARRY_SIDE)) {
    cXyz d = target->eyePos - held->current.pos;
    held->current.angle.y = held->shape_angle.y = d.atan2sX_Z();
  }
  tp->onResetFlg0(::daPy_py_c::RFLG0_GRAB_THROW);
  ::zm::Dev("grab: TP throw of {} (speed {:.1f}/{:.1f}, pitch {:#x}{})",
            static_cast<int>(fopAcM_GetName(held)), held->speedF, held->speed.y,
            static_cast<int>(static_cast<u16>(pitch)),
            target != nullptr ? ", Z target" : "");
}

// Where TP Link holds a load while carrying it, for its collider
// (ww_link/moves/lift.cc, after the TP object's execute; its model stays in his
// hands). WW Link holds his loads 113 above his feet (heavy ones 86), TP Link
// standing 179 above his feet, 1-3 ahead (small pots, boxes, big pots, barrels,
// Deku nuts; the iron ball 181) - right on top of his body's three TG cylinders
// (up to 176, r 35; WW Link's one: to 118, r 30) - measured with ZM_DEV_CARRY
// (_cache/orch/CARRYBITE/hold_*.log). A Deku Baba's bite (its jaw sphere r 36
// aimed 100 over his feet, d_a_e_db.cpp:618) reaches TP Link's body under his
// load and catches him (:650 - only when the sphere's LAST hit is Link); it hit
// WW Link's lower pot as well, after his body in TP's hit list (c_cc_s.cpp
// SetAtTgCommonHitInf -> SetAtHit: the last one wins) - the pot broke, he was
// knocked back, never caught. Not copied: TP's one-hand side shift of small
// pots while running or Z-locked (172 up, 12 ahead, d_a_alink_grab.inc:310
// field_0x33e8) - ahead of WW Link's narrower body the jaws touched the pot
// there a frame before him. In his carry wait / walk only (his lift, put and
// throw move it his way; the throw's set-off is TP's, ZmTpGrabThrow).
bool ZmCarryTpHold(daPy_lk_c* link, fopAc_ac_c* held, cXyz* out) {
  if (link == nullptr || held == nullptr ||
      link->mActorKeepGrab.getActor() != held ||
      (link->mCurProc != daPy_lk_c::daPyProc_GRAB_WAIT_e &&
       link->mCurProc != daPy_lk_c::daPyProc_GRAB_HEAVY_WAIT_e)) {
    return false;
  }
  constexpr f32 kUp = 179.0f, kAhead = 2.0f;
  out->set(link->current.pos.x + kAhead * cM_ssin(link->shape_angle.y),
           link->current.pos.y + kUp,
           link->current.pos.z + kAhead * cM_scos(link->shape_angle.y));
  static fpc_ProcID s_traced = fpcM_ERROR_PROCESS_ID_e;
  if (s_traced != fopAcM_GetID(held)) {
    s_traced = fopAcM_GetID(held);
    const cXyz c = link->mCyl.GetC() - link->current.pos;
    ::zm::Dev(
        "grab: {} collider at TP Link's hold point ({:.0f} up, {:.0f} ahead; his hands {:.0f} up; his body from {:.0f} to "
        "{:.0f} up, {:.0f} ahead, r {:.0f})",
        static_cast<int>(fopAcM_GetName(held)), kUp, kAhead,
        held->current.pos.y - link->current.pos.y, c.y, c.y + link->mCyl.GetH(),
        c.x * cM_ssin(link->shape_angle.y) + c.z * cM_scos(link->shape_angle.y),
        link->mCyl.GetR());
  }
  return true;
}

// His lift and throw take TP Link's time (critic r1: his heavy lift was up at
// +0.8 s, TP Link's at +1.6 s; his throw let go 1 frame after A, TP Link's
// 5-17): WW's animations of each phase are slowed by WW frames / TP frames,
// measured with the same input (ZM_DEV_CARRY labs, proc changes at 30 fps) -
// lift crouch (GRAB_READY: TP PROC_GRAB_READY with its recoil), lift (GRAB_UP),
// rebound (GRAB_REBOUND); the throw until the load leaves his hands (then WW's
// speed). Light loads: crouch 5 / 6, lift 10 / 15, throw 1 / 7 one-hand, 1 / 5
// two-hand; big pots, barrels (TP TYPE_1): crouch 12 / 16, lift 6 / 15, rebound
// as WW; heavy: crouch 12 / 16, lift 6 / 15, rebound 3 / 14, throw 10 / 17;
// putting down 7 / 14 (all).
void ZmGrabPace(daPy_lk_c* link) {
  static int s_proc = -1;
  static f32 s_rate = 0.0f, s_base = 0.0f;  // the rate we set, the anim's own
  J3DFrameCtrl& fc = link->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  const int proc = link->mCurProc;
  fopAc_ac_c* held = link->mActorKeepGrab.getActor();
  if (proc == daPy_lk_c::daPyProc_GRAB_THROW_e && held == nullptr &&
      s_proc == proc && s_base > 0.0f) {
    // let go: the rest of the throw at WW's speed
    if (fc.getRate() == s_rate) {
      fc.setRate(s_base);
    }
    s_base = 0.0f;
    return;
  }
  if (held == nullptr || (proc != daPy_lk_c::daPyProc_GRAB_READY_e &&
                          proc != daPy_lk_c::daPyProc_GRAB_UP_e &&
                          proc != daPy_lk_c::daPyProc_GRAB_REBOUND_e &&
                          proc != daPy_lk_c::daPyProc_GRAB_THROW_e &&
                          proc != daPy_lk_c::daPyProc_GRAB_PUT_e)) {
    s_proc = -1;
    return;
  }
  const f32 rate = fc.getRate();
  if (proc == s_proc && rate == s_rate) {
    return;  // (ours, already slowed)
  }
  s_proc = proc;
  // (an animation at its end: the proc moves on; WW's put plays backwards)
  if (std::fabs(rate) < 0.02f) {
    return;
  }
  const bool heavy = ::fopAcM_CheckCarryType(held, ::fopAcM_CARRY_HEAVY) != 0;
  const bool big =
      !heavy && ::fopAcM_CheckCarryType(held, static_cast<::fopAcM_CARRY>(
                                                  ::fopAcM_CARRY_UNK_40 |
                                                  ::fopAcM_CARRY_TYPE_1)) != 0;
  const bool side = ::fopAcM_CheckCarryType(held, ::fopAcM_CARRY_SIDE) != 0;
  f32 k = 1.0f;
  switch (proc) {
    case daPy_lk_c::daPyProc_GRAB_READY_e:
      k = (heavy || big) ? 12.0f / 16.0f : 5.0f / 6.0f;
      break;
    case daPy_lk_c::daPyProc_GRAB_UP_e:
      k = (heavy || big) ? 6.0f / 15.0f : 10.0f / 15.0f;
      break;
    case daPy_lk_c::daPyProc_GRAB_REBOUND_e:
      k = heavy ? 3.0f / 14.0f : 1.0f;
      break;
    // (TP's put PROC_GRAB_PUT 14 frames, WW's 7)
    case daPy_lk_c::daPyProc_GRAB_PUT_e: k = 7.0f / 14.0f; break;
    default:
      k = heavy ? 10.0f / 17.0f : side ? 1.0f / 7.0f : 1.0f / 5.0f;
      break;
  }
  s_base = rate;
  s_rate = rate * k;
  fc.setRate(s_rate);
  ::zm::Dev("grab: TP pace proc {:#x} rate {:.2f} -> {:.2f}", proc, rate,
            s_rate);
}

// TP's objects read TP Link's grab reset flags the frame they happen (Obj_Carry
// shows its model - its shadow - from GRAB_UP_START, Dominion statues, signs,
// the cannon's put-in, the shop's price): his are mirrored after his frame and
// cleared at the start of the next (TP clears them at its execute's start,
// which doesn't run).
void ZmGrabFlagsClear() {
  if (::daAlink_c* tp = ::daAlink_getAlinkActorClass()) {
    tp->offResetFlg0(static_cast<::daPy_py_c::daPy_RFLG0>(
        ::daPy_py_c::RFLG0_GRAB_UP_START | ::daPy_py_c::RFLG0_GRAB_UP_END |
        ::daPy_py_c::RFLG0_GRAB_PUT_START | ::daPy_py_c::RFLG0_GRAB_THROW));
  }
}
// After his frame: his grab reset flags mirrored onto TP Link `tp`, and the put
// prompts objects asked for cleared (they ask again each frame). Does nothing
// when `tp` or `link` is null.
void ZmGrabAfter(::daAlink_c* tp, daPy_lk_c* link) {
  if (tp == nullptr || link == nullptr) {
    return;
  }
  // (the put prompts objects asked for this frame were read by
  // ZmCarryNextAction; they ask again each frame)
  tp->mEndResetFlg1 &=
      ~static_cast<u32>(::daPy_py_c::ERFLG1_DO_EXCHANGE_PUT_IN |
                        ::daPy_py_c::ERFLG1_DO_PUT_EMPHASYS);
  if (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_UP_START)) {
    tp->onResetFlg0(::daPy_py_c::RFLG0_GRAB_UP_START);
  }
  if (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_UP_END)) {
    tp->onResetFlg0(::daPy_py_c::RFLG0_GRAB_UP_END);
  }
  if (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_PUT_START)) {
    tp->onResetFlg0(::daPy_py_c::RFLG0_GRAB_PUT_START);
  }
  static int s_last = 0;  // dev: trace the lift / put moments
  const int now =
      (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_UP_START) ? 1 : 0) |
      (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_UP_END) ? 2 : 0) |
      (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_PUT_START) ? 4 : 0);
  if (now != 0 && now != s_last) {
    fopAc_ac_c* held = link->mActorKeepGrab.getActor();
    ::zm::Dev("grab: TP flags{}{}{} for {} at ({:.0f}, {:.0f}, {:.0f})",
              (now & 1) ? " up-start" : "", (now & 2) ? " up-end" : "",
              (now & 4) ? " put-start" : "",
              held ? static_cast<int>(fopAcM_GetName(held)) : -1,
              link->current.pos.x, link->current.pos.y, link->current.pos.z);
  }
  s_last = now;
}

// TP's event while TP Link holds his load for him (a Sol carried through a
// door, a pot while an NPC talks: TP's event keeps TP Link's grab,
// switch_ball.cc TpGrabHandover): WW Link, drawn in TP Link's place, holds it
// over his head as before the event - WW's carry upper body, and the ball at
// his hands by WW's setGrabItemPos in his frame (TP's own put it at TP Link's
// unseen hands, over the puppet's head). Called before (after = false) and
// after his WW frame in the puppet (event_puppet.inc).
void ZmPuppetCarry(daPy_lk_c* link, ::daAlink_c* tp, bool after) {
  static const bool kDevPupCarryOn = [] {
    const char* v = std::getenv("ZM_DEV_PUPCARRY");
    return v && *v == '0';
  }();
  fopAc_ac_c* held = tp->mGrabItemAcKeep.getActor();
  // (every TP load TP Link keeps for him - LIFT critic r1: an NPC's talk while
  // he carried a pot drew him empty-handed under the pot floating at TP Link's
  // hands; not the Helmasaur helmet, whose carry is its own)
  const bool carry = !kDevPupCarryOn && held != nullptr &&
                     fopAcM_GetName(held) != ::fpcNm_E_MM_MT_e &&
                     fopAcM_checkCarryNow(held);
  if (after) {
    // (TP Link's to hold; WW Link takes it back after)
    if (carry) {
      link->mActorKeepGrab.clearData();
    }
    return;
  }
  if (carry) {
    if (!link->checkGrabAnime()) {
      link->setActAnimeUpper(ZmGrabStts(held, 0x10000)
                                 ? dRes_INDEX_LKANM_BCK_GRABWAITB_e
                                 : dRes_INDEX_LKANM_BCK_GRABWAIT_e,
                             // (heavy: WW's heavy carry pose)
                             daPy_lk_c::UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
      link->m_pbCalc[daPy_lk_c::PART_UPPER_e]->setRatio(2, 1.0f);
    }
    link->mActorKeepGrab.setData(held);
  } else if (link->mActorKeepGrab.getActor() == nullptr &&
             link->checkGrabAnime()) {
    // (TP Link let go of it in the event)
    link->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
  }
}

// TP's event puts his load down (Midna's Z, an NPC's talk: d_a_alink_demo.inc
// commonGrabPutInit -> PROC_GRAB_PUT, PROC_GRAB_STAND) or throws it: WW Link
// drawn putting it down with WW's put (ANM_GRABUP backwards, procGrabPut_init's
// numbers, at TP's pace) or throwing it (GRABTHROW) - the load stays in his
// hands (ZmPuppetCarry) until TP lets go (LIFT critic r1: he stood holding it
// over his head while TP put it down, then it jumped to the ground)
bool ZmPuppetGrab(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  constexpr int kPut = 0x10000 | daPy_lk_c::ANM_GRABUP,
                kThrow = 0x10000 | daPy_lk_c::ANM_GRABTHROW;
  if (tp_proc == ::daAlink_c::PROC_GRAB_PUT) {
    if (puppet_anm != kPut) {
      b->setSingleMoveAnime(
          daPy_lk_c::ANM_GRABUP, 0.5f * b->m_HIO->mGrab.m.field_0x68,
          b->m_HIO->mGrab.m.field_0x6C, b->m_HIO->mGrab.m.field_0xC,
          b->m_HIO->mGrab.m.field_0x74);
      puppet_anm = kPut;
      ::zm::Dev("event: WW Link puts his load down (TP's put)");
    }
    // his whole body from the put (WW's grab wait standing: upper ratio 0) -
    // with the carry upper body on top his arms stayed over his head and the
    // load fell from there (critic r2)
    b->m_pbCalc[daPy_lk_c::PART_UPPER_e]->setRatio(2, 0.0f);
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_GRAB_STAND) {  // (his put / throw ends)
    if (puppet_anm == kPut) {
      b->m_pbCalc[daPy_lk_c::PART_UPPER_e]->setRatio(2, 0.0f);
    }
    return puppet_anm == kPut || puppet_anm == kThrow;
  }
  if (tp_proc == ::daAlink_c::PROC_GRAB_THROW) {
    if (puppet_anm != kThrow) {
      b->setSingleMoveAnime(
          daPy_lk_c::ANM_GRABTHROW, b->m_HIO->mGrab.m.field_0x58,
          b->m_HIO->mGrab.m.field_0x5C, b->m_HIO->mGrab.m.field_0xA,
          b->m_HIO->mGrab.m.field_0x64);
      puppet_anm = kThrow;
    }
    return true;
  }
  return false;
}

// TP takes Link over (events, handoffs): WW's grab code stops, so he lets go of
// what he holds.
void ZmGrabRelease(daPy_lk_c* link) {
  s_zm_catch = fpcM_ERROR_PROCESS_ID_e;
  if (link != nullptr && link->mActorKeepGrab.getActor() != nullptr) {
    // TP Link holds it on (a carried Sol)
    if (::zm::TpGrabHandover(link->mActorKeepGrab.getActor())) {
      link->mActorKeepGrab.clearData();
      return;
    }
    ::zm::Dev(
        "grab: let go of {} (TP runs Link)",
        static_cast<int>(fopAcM_GetName(link->mActorKeepGrab.getActor())));
    link->freeGrabItem();
  }
}

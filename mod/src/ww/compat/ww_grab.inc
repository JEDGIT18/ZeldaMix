// His grab / carry (inside namespace ww, after tww's player code; tww d_a_player_grab.inc runs as is).
// TP actors that put themselves in Link's hands call TP's daAlink_c::setForceGrab: the Helmasaur
// helmet pulled off by the Clawshot (d_a_e_mm_mt.cpp e_mm_hookCheck, when the hook carry ends), the
// hookshot bomb (d_a_nbomb.cpp). TP Link's own grab code doesn't run for him, so TP's setForceGrab
// left the helmet "carried" by nobody, floating where his hookshot let go of it. While he is active
// the call comes here (ww/tp_grab.cpp hook): he catches it WW style - he holds it over his head with
// WW's grab procs (procGrabWait and the moves with the grab upper body), A throws it (procGrabThrow),
// R puts it down - and TP's actor sees what TP Link's grab would give it (carry-now status, its
// position set at his hands every frame by WW's setGrabItemPos).

}  // namespace ww
namespace zm {
bool tp_switch_ball(fopAc_ac_c* actor);                // tp_sw_ball.cpp: a ball switch's ball
fopAc_ac_c* tp_grab_take_back(fopAc_ac_c* wwHeld);     // what TP Link holds for him to take
void tp_grab_mirror(fopAc_ac_c* wwHeld);               // TP Link's grab holds what he holds
bool tp_grab_handover(fopAc_ac_c* wwHeld);             // TP Link keeps it through a handoff
bool tp_force_put_pos(cXyz* pos);                      // a ball switch's pedestal to put its ball on
bool tp_carry_slow(fopAc_ac_c* actor);                 // TP carries it slowly (checkGrabSlowMoveActor)
bool tp_bomb_player_made(fopAc_ac_c* actor);           // one of Link's own TP bombs
}  // namespace zm
namespace ww {

namespace {
fpc_ProcID s_zmCatch = fpcM_ERROR_PROCESS_ID_e;  // caught this frame: his grab procs start next execute
}

// TP's setForceGrab(actor, i_ignoreEvent, i_fromHookshot) rules (d_a_alink_grab.inc), in WW terms:
// not in an event (unless told to), and either on a horse (TP Link only) or (hookshot catch) holding
// his hookshot in its ready pose - TP: checkHookshotItem(mEquipItem) && checkHookshotAnime(); here
// his hookshot ready upper body in his two hookshot procs (aim, L-locked move).
BOOL zm_force_grab(daPy_lk_c* link, fopAc_ac_c* actor, int ignoreEvent, int fromHookshot) {
    if (link == NULL || actor == NULL) return FALSE;
    if (!ignoreEvent && dComIfGp_event_runCheck()) return FALSE;
    const bool hookshotReady = fromHookshot && link->mEquipItem == dItemNo_HOOKSHOT_e &&
        link->checkHookshotReadyAnime() &&
        (link->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e || link->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_MOVE_e);
    if (!hookshotReady || link->mActorKeepGrab.getActor() != NULL) {
        ::zm::dev("grab: TP force grab of {} refused (equip {:#x} proc {:#x})", int(fopAcM_GetName(actor)),
            int(link->mEquipItem), int(link->mCurProc));
        return FALSE;
    }
    // what TP's setGrabItemActor gives the actor right away (it checks carry-now from its next frame)
    fopAcM_setCarryNow(actor, TRUE);
    link->mActorKeepGrab.setData(actor);
    s_zmCatch = fopAcM_GetID(actor);
    ::zm::dev("grab: caught {} (proc id {}) from {}", int(fopAcM_GetName(actor)), int(fopAcM_GetID(actor)),
        hookshotReady ? "his hookshot" : "TP");
    return TRUE;
}

// Start of his execute: he lifts a caught actor over his head with WW's lift (tww procGrabUp: GRABUP,
// carrying it from where it is to his hands, then initGrabNextMode -> procGrabWait). TP Link lifts
// it the same way (its grab-up animation); TP's helmet turns itself over while it rises (e_mm_mt_carry:
// rotation eased to upside down) - put straight over his head it swung through him (user).
void zm_grab_flags_clear();
void zm_grab_execute(daPy_lk_c* link) {
    zm_grab_flags_clear();  // TP Link's grab reset flags of his last frame (zm_grab_after)
    zm_bomb_put_start(link);  // a bombling to set down (ww_bomb.inc)
    // TP Link kept a carried TP object through an event (or TP's scene start gave it to him): his again
    if (fopAc_ac_c* held = ::zm::tp_grab_take_back(link->mActorKeepGrab.getActor())) {
        link->mActorKeepGrab.setData(held);
        link->initGrabNextMode();  // held over his head, as after his lift
    }
    ::zm::tp_grab_mirror(link->mActorKeepGrab.getActor());  // TP's objects ask TP Link's grab (getGrabActorID)
    // TP's ball switches turn Link to their pedestal as he puts their ball down (TP procGrabPutInit /
    // procGrabPut: faces mForcePutPos, cLib_addCalcAngleS 2, 0x2000, 0x800 each frame of the put)
    {
        static bool s_asked = false, s_turn = false;
        static cXyz s_askedPos;
        static s16 s_turnAngle = 0;
        static int s_lastProc = -1;
        cXyz pos;
        const bool asked = ::zm::tp_force_put_pos(&pos);
        if (link->mCurProc == daPy_lk_c::daPyProc_GRAB_PUT_e) {
            if (s_lastProc != daPy_lk_c::daPyProc_GRAB_PUT_e) {
                s_turn = asked || s_asked;
                if (s_turn) s_turnAngle = cLib_targetAngleY(&link->current.pos, asked ? &pos : &s_askedPos);
            }
            if (s_turn) {
                cLib_addCalcAngleS(&link->shape_angle.y, s_turnAngle, 2, 0x2000, 0x800);
                link->current.angle.y = link->shape_angle.y;
            }
        }
        s_asked = asked;
        if (asked) s_askedPos = pos;
        s_lastProc = link->mCurProc;
    }
    // dev: ZM_DEV_BALLPOS=x,y,z[,yawDeg][;x,y,z[,yawDeg]...] - each time he lifts a ball switch's ball, he
    // is put at the next spot with it (ball switch labs: carry from the ball's spot to a far pedestal)
    // (and again in each new room he carries it into: carry-through-door labs)
    static fpc_ProcID s_zmBallLifted = fpcM_ERROR_PROCESS_ID_e;
    static int s_zmBallRoom = -1;
    if (const char* pv = std::getenv("ZM_DEV_BALLPOS"); pv && link->mCurProc == daPy_lk_c::daPyProc_GRAB_WAIT_e &&
        ::zm::tp_switch_ball(link->mActorKeepGrab.getActor()) &&
        (link->mActorKeepGrab.getID() != s_zmBallLifted || ::dComIfGp_roomControl_getStayNo() != s_zmBallRoom)) {
        s_zmBallLifted = link->mActorKeepGrab.getID();
        s_zmBallRoom = ::dComIfGp_roomControl_getStayNo();
        static int s_spot = 0;
        for (int i = 0; i < s_spot && pv != NULL; i++) pv = std::strchr(pv, ';') ? std::strchr(pv, ';') + 1 : NULL;
        s_spot++;
        cXyz p;
        f32 yaw = -1.0f;
        if (pv != NULL && std::sscanf(pv, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
            link->current.pos = link->old.pos = p;
            if (yaw >= 0.0f) link->shape_angle.y = link->current.angle.y = s16(yaw * 182.044f);
            link->mAcch.m_gnd.ClearPi();
            link->mAcch.ClrGroundHit();
            ::zm::dev("lab: carried ball moved with him to ({:.0f}, {:.0f}, {:.0f})", p.x, p.y, p.z);
        }
    }
    if (s_zmCatch == fpcM_ERROR_PROCESS_ID_e) return;
    const fpc_ProcID id = s_zmCatch;
    s_zmCatch = fpcM_ERROR_PROCESS_ID_e;
    if (link->mActorKeepGrab.getID() != id || link->mActorKeepGrab.getActor() == NULL) return;
    link->deleteEquipItem(FALSE);  // his hookshot goes away (TP's setForceGrab: deleteEquipItem)
    link->procGrabUp_init();
}

// WW's lift (A at an actor that offers carrying: TP's attention list, type CARRY) goes by TP Link's rule
// (d_a_alink.cpp setDoStatus, human Link, CARRY entry not carried yet): TP's goat-catch actors (Gorons,
// Dangoro, goats) are "Grab" (ww_goroncatch.inc), nothing with magnet boots on, insects are "Catch",
// small keys and CARRY_ITEM actors (sticks, sign pieces, swords, lantern) a one-hand pick-up, call grass
// "Pick" (ww_whistle.inc), CARRY_TYPE_8 (cat, dog) "Carry", no lift through a wall (checkGrabLineCheck),
// none at B_MGN; everything else TP Link lifts (BUTTON_STATUS_UNK_31, procGrabReadyInit): pots, boxes,
// barrels, skulls, Deku nuts, cannonballs, Sols (Obj_Carry), rocks (Obj_Stone), bombs, Bomblings,
// Bombfish, statues, pumpkins... The pick-ups, the catch, the arms carry and the cucco glide are not his
// yet (user 2026-10-29: liftable objects only) - no prompt for those. TP's objects ask TP Link's grab
// (getGrabActorID): it mirrors his (tp_sw_ball.cpp tp_grab_mirror). (The Helmasaur helmet and Ordon's
// cradle stay as before: the helmet's carry is its own, the cradle carries like a TP chicken.)
bool zm_ww_liftable(daPy_lk_c* link, fopAc_ac_c* actor) {
    if (actor == NULL) return false;
    const s16 name = fopAcM_GetName(actor);
    if (name == ::fpcNm_E_MM_MT_e || ::zm::tp_switch_ball(actor) || name == ::fpcNm_OBJ_KAGO_e) return true;
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    if (tp == NULL) return false;
    if (name == ::fpcNm_E_GOB_e || name == ::fpcNm_COW_e || (name == ::fpcNm_OBJ_GRA_e && ::daAlink_c::checkSpecialNpc(actor))) return false;
    if (tp->checkMagneBootsOn() || tp->checkInsectActorName(actor)) return false;
    if (name == ::fpcNm_Obj_SmallKey_e || name == ::fpcNm_Obj_Yobikusa_e || name == ::fpcNm_B_MGN_e) return false;
    if (name == ::fpcNm_NI_e || name == ::fpcNm_NPC_TKJ2_e) return false;  // (TP's cucco glide: not his yet)
    if (::fopAcM_CheckCarryType(actor, ::fopAcM_CARRY_ITEM) || ::fopAcM_CheckCarryType(actor, ::fopAcM_CARRY_TYPE_8)) return false;
    // TP checkGrabLineCheck: from Link's attention point (TP's, 150 up) to the actor's, 10 higher - a wall between
    cXyz from(link->current.pos.x, link->current.pos.y + 150.0f, link->current.pos.z);
    cXyz to(actor->attention_info.position.x, actor->attention_info.position.y + 10.0f, actor->attention_info.position.z);
    if (::fopAcM_lc_c::lineCheck(&from, &to, actor) && ::fopAcM_lc_c::checkWallHit()) return false;
    return true;
}

// TP's carry classes (fopAcM_CARRY_*) in the words of WW's grab code, which reads WW actor status bits:
// 0x10000 = heavy (WW: Power Bracelets, heavy stance, throw only), 0x8000000 = lifted with a strain and a
// rebound. On TP's actors those bits mean other things (Bomblings carry 0x10000, goats 0x8000000), so his
// grab reads TP's classes instead (port rule "grab: TP carry classes"): heavy = TP's HEAVY (cannonball,
// Dominion statue, big rock: TP's heavy throw), strain + rebound = TP's procGrabReady recoil + procGrabRebound
// set (UNK_40 | HEAVY | TYPE_1: also big pots, barrels, pumpkins).
BOOL zm_grab_stts(fopAc_ac_c* actor, u32 wwMask) {
    if (actor == NULL) return FALSE;
    const bool heavy = ::fopAcM_CheckCarryType(actor, ::fopAcM_CARRY_HEAVY) != 0;
    const bool rebound = ::fopAcM_CheckCarryType(actor, ::fopAcM_CARRY(::fopAcM_CARRY_UNK_40 | ::fopAcM_CARRY_TYPE_1)) != 0;
    return ((wwMask & 0x10000) && heavy) || ((wwMask & 0x8000000) && (heavy || rebound));
}
// TP Link lifts heavy things without gloves
bool zm_grab_no_glove(fopAc_ac_c* actor) { return actor != NULL; }

// User 2026-10-29: TP's heavy loads are carried in WW's heavy carry pose (WW's special heavy state: the
// big pig - GRABWAITB), but walking at TP's speed (not WW's heavy state: checkHeavyStateOn keeps WW's own)
BOOL zm_grab_special_heavy(daPy_lk_c* link) {
    return link->checkGrabSpecialHeavyState() || zm_grab_stts(link->mActorKeepGrab.getActor(), 0x10000);
}

// TP's slow carry (daAlink_c::setNormalSpeedF: checkGrabSlowMoveActor - HEAVY, big pots, barrels): his walk
// is capped at TP's indoor speed (TP's mMaxSpeed * mIndoorSpeedFactor, world units per frame: TP Link's pace -
// a share of his own top speed was slower than TP Link's, 229 vs 409 in the same second)
f32 zm_carry_speed(daPy_lk_c* link, f32 speed) {
    fopAc_ac_c* held = link->mActorKeepGrab.getActor();
    if (held == NULL) return speed;
    const bool slow = ::zm::tp_carry_slow(held);
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    if (!slow || tp == NULL) return speed;
    const f32 cap = tp->mpHIO->mMove.m.mMaxSpeed * tp->mpHIO->mBasic.m.mIndoorSpeedFactor;
    return speed > cap ? cap : speed;
}

// TP's carry controls (daAlink_c::checkNextActionGrab; user 2026-10-29): A = "Place" standing still,
// "Throw" moving (stick past getGrabThrowRate) or Z-targeting; things that can't be thrown are placed; A
// opens a door for a load that may go through (Sols); R does nothing (Dusklight's R+Y changes him with the
// load in hand, ww_wolf.inc; Z calls Midna: zm_midna_ztalk). Replaces WW's (A throw, R put down).
BOOL zm_carry_next_action(daPy_lk_c* link) {
    fopAc_ac_c* held = link->mActorKeepGrab.getActor();
    if (held == NULL) return FALSE;
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    ::dComIfGp_setRStatus(::BUTTON_STATUS_NONE, 0);
    u8 st;
    if (link->mpAttnActorLockOn == NULL && link->mpAttnEntryA != NULL && link->mpAttnEntryA->mType == fopAc_Attn_TYPE_DOOR_e &&
        fopAcM_CheckStatus(held, fopAcStts_UNK2000000_e)) {
        st = ::BUTTON_STATUS_OPEN;
    } else {
        f32 rate = 0.6f;  // TP getGrabThrowRate (heavy state: * mHeavySpeedMultiplier)
        if (link->checkHeavyStateOn() && tp != NULL) rate *= tp->mHeavySpeedMultiplier;
        const bool noThrow = ::fopAcM_CheckCarryType(held, ::fopAcM_CARRY_TYPE_8) != 0;  // TP checkGrabNotThrow
        st = ((!link->checkAttentionLock() && link->mStickDistance <= rate) || noThrow) ? u8(::BUTTON_STATUS_PLACE)
                                                                                         : u8(::BUTTON_STATUS_THROW);
    }
    ::dComIfGp_setDoStatus(st, 0);
    if (link->doTrigger() && st == ::BUTTON_STATUS_OPEN) {
        fopAcM_orderDoorEvent(link, link->mpAttnActorA);
        return TRUE;
    }
    // TP: a bomb of his own also goes with its item button
    const bool bombBtn = ::zm::tp_bomb_player_made(held) && link->checkSetItemTrigger(dItemNo_BOMB_BAG_e, FALSE);
    if (link->doTrigger() || bombBtn) {
        if (st == ::BUTTON_STATUS_PLACE) return link->procGrabPut_init();
        if (st == ::BUTTON_STATUS_THROW) return link->procGrabThrow_init(0);
    }
    return FALSE;
}

// TP's throw (daAlink_c::setGrabItemThrow) at his release frame (WW's procGrabThrow, port rule): TP's throw
// speeds (its bomb HIO), the load set off 90 ahead and 15 up, pitched at a Z target (getBodyAngleXAtnActor:
// from his body, 40 below the target's eyes, within +-0x2000) - TP's carry objects fly by their own throw
// speeds and that pitch (daObjCarry_c mode_proc_carry); a one-hand (SIDE) load turns to the Z target. TP Link's
// GRAB_THROW reset flag (zm_grab_after mirrors the others).
void zm_tp_grab_throw(daPy_lk_c* link, fopAc_ac_c* held) {
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    if (held == NULL || tp == NULL) return;
    held->current.angle.y = link->shape_angle.y;
    held->speedF = tp->mpHIO->mItem.mBomb.m.mThrowSpeedH;
    held->speed.y = tp->mpHIO->mItem.mBomb.m.mThrowSpeedV;
    fopAc_ac_c* target = link->mpAttnActorLockOn;
    s16 pitch = 0;
    if (target != NULL) {
        MtxP root = link->mpCLModel->getAnmMtx(CL_JNT_LINK_ROOT_e);
        cXyz d(target->eyePos.x - root[0][3], target->eyePos.y - root[1][3] - 40.0f, target->eyePos.z - root[2][3]);
        if (d.abs() >= 1.0f) pitch = cLib_minMaxLimit<s16>(d.atan2sY_XZ(), -0x2000, 0x2000);
    }
    held->current.angle.x = pitch;
    // TP sets it off without a wall check: TP Link keeps further from walls (his body is wider), WW Link's load set
    // off from against a wall went through it and fell out of the world (a skull at Arbiter's Grounds) - the set-off
    // stops short of a wall between his body and that place (TP's load then breaks on the wall, as TP's did)
    const cXyz from(link->current.pos.x, held->current.pos.y, link->current.pos.z);
    cXyz to(held->current.pos.x + 90.0f * cM_ssin(link->shape_angle.y), held->current.pos.y + 15.0f,
            held->current.pos.z + 90.0f * cM_scos(link->shape_angle.y));
    if (::fopAcM_lc_c::lineCheck(&from, &to, held)) {
        const cXyz cross = ::fopAcM_lc_c::getCross();
        to.set(cross.x - 30.0f * cM_ssin(link->shape_angle.y), to.y, cross.z - 30.0f * cM_scos(link->shape_angle.y));
        ::zm::dev("grab: TP throw set-off stopped at a wall ({:.0f}, {:.0f}, {:.0f})", cross.x, cross.y, cross.z);
    }
    held->current.pos = to;
    if (target != NULL && ::fopAcM_CheckCarryType(held, ::fopAcM_CARRY_SIDE)) {
        cXyz d = target->eyePos - held->current.pos;
        held->current.angle.y = held->shape_angle.y = d.atan2sX_Z();
    }
    tp->onResetFlg0(::daPy_py_c::RFLG0_GRAB_THROW);
    ::zm::dev("grab: TP throw of {} (speed {:.1f}/{:.1f}, pitch {:#x}{})", int(fopAcM_GetName(held)), held->speedF, held->speed.y,
              int(u16(pitch)), target != NULL ? ", Z target" : "");
}

// TP's objects read TP Link's grab reset flags the frame they happen (Obj_Carry shows its model - its shadow -
// from GRAB_UP_START, Dominion statues, signs, the cannon's put-in, the shop's price): his are mirrored after
// his frame and cleared at the start of the next (TP clears them at its execute's start, which doesn't run).
void zm_grab_flags_clear() {
    if (::daAlink_c* tp = ::daAlink_getAlinkActorClass()) {
        tp->offResetFlg0(::daPy_py_c::daPy_RFLG0(::daPy_py_c::RFLG0_GRAB_UP_START | ::daPy_py_c::RFLG0_GRAB_UP_END |
                                                 ::daPy_py_c::RFLG0_GRAB_PUT_START | ::daPy_py_c::RFLG0_GRAB_THROW));
    }
}
void zm_grab_after(::daAlink_c* tp, daPy_lk_c* link) {
    if (tp == NULL || link == NULL) return;
    if (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_UP_START)) tp->onResetFlg0(::daPy_py_c::RFLG0_GRAB_UP_START);
    if (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_UP_END)) tp->onResetFlg0(::daPy_py_c::RFLG0_GRAB_UP_END);
    if (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_PUT_START)) tp->onResetFlg0(::daPy_py_c::RFLG0_GRAB_PUT_START);
    static int s_last = 0;  // dev: trace the lift / put moments
    const int now = (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_UP_START) ? 1 : 0) |
                    (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_UP_END) ? 2 : 0) |
                    (link->checkResetFlg0(daPy_lk_c::daPyRFlg0_GRAB_PUT_START) ? 4 : 0);
    if (now != 0 && now != s_last) {
        fopAc_ac_c* held = link->mActorKeepGrab.getActor();
        ::zm::dev("grab: TP flags{}{}{} for {} at ({:.0f}, {:.0f}, {:.0f})", (now & 1) ? " up-start" : "", (now & 2) ? " up-end" : "",
                  (now & 4) ? " put-start" : "", held ? int(fopAcM_GetName(held)) : -1, link->current.pos.x, link->current.pos.y,
                  link->current.pos.z);
    }
    s_last = now;
}

// TP's event while TP Link holds a ball switch's ball for him (a Sol carried through a door: TP's door
// event keeps TP Link's grab, tp_sw_ball.cpp tp_grab_handover): WW Link, drawn in TP Link's place, holds
// it over his head as before the door - WW's carry upper body, and the ball at his hands by WW's
// setGrabItemPos in his frame (TP's own put it at TP Link's unseen hands, over the puppet's head).
// Called before (after = false) and after his WW frame in the puppet (ww_puppet.inc).
void zm_puppet_carry(daPy_lk_c* link, ::daAlink_c* tp, bool after) {
    static const bool s_off = [] { const char* v = std::getenv("ZM_DEV_PUPCARRY"); return v && *v == '0'; }();
    fopAc_ac_c* held = tp->mGrabItemAcKeep.getActor();
    const bool carry = !s_off && held != NULL && (::zm::tp_switch_ball(held) || fopAcM_GetName(held) == ::fpcNm_OBJ_KAGO_e) &&
                       fopAcM_checkCarryNow(held);  // (a Sol, Ordon's cradle)
    if (after) {
        if (carry) link->mActorKeepGrab.clearData();  // (TP Link's to hold; WW Link takes it back after)
        return;
    }
    if (carry) {
        if (!link->checkGrabAnime()) {
            link->setActAnimeUpper(dRes_INDEX_LKANM_BCK_GRABWAIT_e, daPy_lk_c::UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
            link->m_pbCalc[daPy_lk_c::PART_UPPER_e]->setRatio(2, 1.0f);
        }
        link->mActorKeepGrab.setData(held);
    } else if (link->mActorKeepGrab.getActor() == NULL && link->checkGrabAnime()) {
        link->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);  // (TP Link let go of it in the event)
    }
}

// TP takes Link over (events, handoffs): WW's grab code stops, so he lets go of what he holds.
void zm_grab_release(daPy_lk_c* link) {
    s_zmCatch = fpcM_ERROR_PROCESS_ID_e;
    if (link != NULL && link->mActorKeepGrab.getActor() != NULL) {
        if (::zm::tp_grab_handover(link->mActorKeepGrab.getActor())) {  // TP Link holds it on (a carried Sol)
            link->mActorKeepGrab.clearData();
            return;
        }
        ::zm::dev("grab: let go of {} (TP runs Link)", int(fopAcM_GetName(link->mActorKeepGrab.getActor())));
        link->freeGrabItem();
    }
}

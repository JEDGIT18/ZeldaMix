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
void zm_grab_execute(daPy_lk_c* link) {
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

// WW's lift (A at an actor that offers carrying) is for TP actors whose carried state is theirs alone:
// TP's pots and barrels also ask TP Link's grab (getGrabActorID), which isn't his. TP's bombs (his own
// on the ground, Bomb Flower bombs) go by their carry status (daNbomb_c::procCarry / procFlowerWait),
// as both games let Link lift a bomb from the ground. The balls of TP's ball switches (Sols, Lv8 balls)
// too: TP Link's grab mirrors his for them (tp_sw_ball.cpp). And Ordon's cradle (daObj_Kago_c, mirrored the same way:
// Uli's carry tutorial asks TP Link's grab).
bool zm_ww_liftable(fopAc_ac_c* actor) {
    return actor != NULL && (fopAcM_GetName(actor) == ::fpcNm_E_MM_MT_e || fopAcM_GetName(actor) == ::fpcNm_NBOMB_e ||
        ::zm::tp_switch_ball(actor) || fopAcM_GetName(actor) == ::fpcNm_OBJ_KAGO_e);  // (Ordon's cradle: TP Link's grab mirrors it)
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

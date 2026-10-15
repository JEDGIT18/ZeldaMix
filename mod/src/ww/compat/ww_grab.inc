// His grab / carry (inside namespace ww, after tww's player code; tww d_a_player_grab.inc runs as is).
// TP actors that put themselves in Link's hands call TP's daAlink_c::setForceGrab: the Helmasaur
// helmet pulled off by the Clawshot (d_a_e_mm_mt.cpp e_mm_hookCheck, when the hook carry ends), the
// hookshot bomb (d_a_nbomb.cpp). TP Link's own grab code doesn't run for him, so TP's setForceGrab
// left the helmet "carried" by nobody, floating where his hookshot let go of it. While he is active
// the call comes here (ww/tp_grab.cpp hook): he catches it WW style - he holds it over his head with
// WW's grab procs (procGrabWait and the moves with the grab upper body), A throws it (procGrabThrow),
// R puts it down - and TP's actor sees what TP Link's grab would give it (carry-now status, its
// position set at his hands every frame by WW's setGrabItemPos).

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
// as both games let Link lift a bomb from the ground.
bool zm_ww_liftable(fopAc_ac_c* actor) {
    return actor != NULL && (fopAcM_GetName(actor) == ::fpcNm_E_MM_MT_e || fopAcM_GetName(actor) == ::fpcNm_NBOMB_e);
}

// TP takes Link over (events, handoffs): WW's grab code stops, so he lets go of what he holds.
void zm_grab_release(daPy_lk_c* link) {
    s_zmCatch = fpcM_ERROR_PROCESS_ID_e;
    if (link != NULL && link->mActorKeepGrab.getActor() != NULL) {
        ::zm::dev("grab: let go of {} (TP runs Link)", int(fopAcM_GetName(link->mActorKeepGrab.getActor())));
        link->freeGrabItem();
    }
}

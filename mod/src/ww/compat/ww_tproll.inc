// TP's roll rules for TP's actors (agent MINI, 2026-11-22). TP actors ask TP Link whether he is rolling
// (daAlink_c::checkFrontRoll = mProcID == PROC_FRONT_ROLL, d_a_alink.h:3221) and can make his roll crash into them:
// fopAcM_rollPlayerCrash (f_op_actor_mng.cpp:885: in range, rolling, facing it) calls onFrollCrashFlg, whose flags
// (FLG0_UNK_8 / FLG0_UNK_10, d_a_alink.cpp:15003) TP's procFrontRoll turns into the crash next frame (16278) - glancing
// rolls too, where the wall check alone would slide by. WW Link's roll is his own proc, so neither reached him:
// - Ook's pillars (d_a_obj_pillar.cpp:379) force the crash that shakes Ook off (WW's own wall check needs him square
//   on, cLib_distanceAngleS <= mRoll field_0x4),
// - the Darknut answers a roll within 250 with its shield bash (d_a_b_tn.cpp:3252 checkFrontRoll),
// - and the rest: Bomblings, windows (bmWindow), the fence of the Ordon ranch (taFence), ...
// Here: TP Link's proc reads PROC_FRONT_ROLL while WW rolls (what it held before comes back after), and TP's crash
// request becomes WW's own (daPyFlg0_FROLL_CRASH_FLG, m3620 = TP's material sound, as WW's onFrollCrashFlg does) - WW's
// procFrontRoll then crashes as WW does (LOOK: his ROLLFMIS bonk; TP Link's pillar bonk is its own recoil anim).

// Before his execute (ww_body.inc): a TP actor's crash request from last frame -> WW's
void zm_tp_roll_pre(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL) return;
    const u32 tpFlg = ::daPy_py_c::FLG0_UNK_8 | ::daPy_py_c::FLG0_UNK_10;
    if (!a->checkNoResetFlg0(::daPy_py_c::daPy_FLG0(tpFlg))) return;
    a->offNoResetFlg0(::daPy_py_c::daPy_FLG0(tpFlg));
    if (b->mCurProc != daPy_lk_c::daPyProc_FRONT_ROLL_e) return;  // (TP: only its roll proc reads them; cleared on change)
    b->onFrollCrashFlg(a->mRollCrashFlg);
    ::zm::dev("tp roll: crash asked by a TP actor (sound {:#x}) at ({:.0f}, {:.0f}, {:.0f})", int(a->mRollCrashFlg), b->current.pos.x,
              b->current.pos.y, b->current.pos.z);
}

// After his execute (ww_body.inc): TP Link's proc says "front roll" while he rolls, and goes back to what it was after
void zm_tp_roll_frame(daPy_lk_c* b) {
    static int s_keep = -1;  // TP Link's proc before the roll (-1: not set by us)
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL) return;
    const bool rolling = b->mCurProc == daPy_lk_c::daPyProc_FRONT_ROLL_e;
    if (rolling && a->mProcID != ::daAlink_c::PROC_FRONT_ROLL) {
        s_keep = a->mProcID;
        a->mProcID = ::daAlink_c::PROC_FRONT_ROLL;
    } else if (!rolling && s_keep >= 0) {
        if (a->mProcID == ::daAlink_c::PROC_FRONT_ROLL) a->mProcID = s_keep;
        s_keep = -1;
    }
}

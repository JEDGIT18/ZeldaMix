// TP's roll rules for TP's actors (agent MINI, 2026-11-22). TP actors ask TP Link whether he is rolling
// (daAlink_c::checkFrontRoll = mProcID == PROC_FRONT_ROLL, d_a_alink.h:3221) and can make his roll crash into them:
// fopAcM_rollPlayerCrash (f_op_actor_mng.cpp:885: in range, rolling, facing it) calls onFrollCrashFlg, whose flags
// (FLG0_UNK_8 / FLG0_UNK_10, d_a_alink.cpp:15003) TP's procFrontRoll turns into the crash next frame (16278) - glancing
// rolls too, where the wall check alone would slide by. WW Link's roll is his own proc, so neither reached him:
// - Ook's pillars (d_a_obj_pillar.cpp:379) force the crash that shakes Ook off (WW's own wall check needs him square
//   on, cLib_distanceAngleS <= mRoll field_0x4),
// - the Darknut answers a roll within 250 with its shield bash (d_a_b_tn.cpp:3252 checkFrontRoll),
// - and the rest that read checkFrontRoll / call fopAcM_rollPlayerCrash: breakable windows (d_a_obj_bmWindow.cpp:160),
//   d_a_ep.cpp:672, golden bugs (d_a_e_bug.cpp:299).
// Here: TP Link's proc reads PROC_FRONT_ROLL while WW rolls (what it held before comes back after), and TP's crash
// request becomes WW's own (daPyFlg0_FROLL_CRASH_FLG, m3620 = TP's material sound, as WW's onFrollCrashFlg does) - WW's
// procFrontRoll then crashes as WW does (LOOK: his ROLLFMIS bonk; TP Link's pillar bonk is its own recoil anim).

void zm_tp_roll_restore(::daAlink_c* a);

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

namespace {
int s_zmRollKeep = -1;  // TP Link's proc before WW's roll (-1: TP Link's proc not set by us)
fpc_ProcID s_zmRollOwner = fpcM_ERROR_PROCESS_ID_e;  // and whose it was (a new scene's daAlink keeps its own proc)
}

// After his execute (ww_body.inc): TP Link's proc says "front roll" while he rolls, and goes back to what it was after
void zm_tp_roll_frame(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL) return;
    const bool rolling = b->mCurProc == daPy_lk_c::daPyProc_FRONT_ROLL_e;
    if (rolling && a->mProcID != ::daAlink_c::PROC_FRONT_ROLL) {
        s_zmRollKeep = a->mProcID;
        s_zmRollOwner = fopAcM_GetID(a);
        a->mProcID = ::daAlink_c::PROC_FRONT_ROLL;
    } else if (!rolling) {
        zm_tp_roll_restore(a);
    }
}

// TP's own code is about to run TP Link (hooks.cpp: any hand-off, also one asked for in WW's frame after
// zm_tp_roll_frame - quicksand, lava, exits): his proc goes back to what it was, so TP's procs never see a
// PROC_FRONT_ROLL that its procFrontRoll did not set (setCollision, checkFallOrAutoJump, procFrontRollInit under
// DEMO_FRONT_ROLL read it: d_a_alink.cpp:6447, 10974, 16156). A proc TP set itself meanwhile stays. Also when a new
// daAlink (scene change mid-roll) gets its body (ww_body.inc): the old scene's proc is only forgotten.
void zm_tp_roll_restore(::daAlink_c* a) {
    if (s_zmRollKeep < 0) return;
    if (a != NULL && fopAcM_GetID(a) == s_zmRollOwner && a->mProcID == ::daAlink_c::PROC_FRONT_ROLL) {
        a->mProcID = s_zmRollKeep;
        ::zm::dev("tp roll: TP Link's proc back to {:#x}", s_zmRollKeep);
    } else {
        ::zm::dev("tp roll: kept proc {:#x} dropped (TP Link now {:#x}, {})", s_zmRollKeep, a != NULL ? int(a->mProcID) : -1,
                  a != NULL && fopAcM_GetID(a) == s_zmRollOwner ? "same daAlink" : "new daAlink");
    }
    s_zmRollKeep = -1;
}

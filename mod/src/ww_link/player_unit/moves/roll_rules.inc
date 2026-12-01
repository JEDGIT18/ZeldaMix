// TP's roll rules for TP's actors (agent MINI, 2026-11-22). TP actors ask TP
// Link whether he is rolling (daAlink_c::checkFrontRoll = mProcID ==
// PROC_FRONT_ROLL, d_a_alink.h:3221) and can make his roll crash into them:
// fopAcM_rollPlayerCrash (f_op_actor_mng.cpp:885: in range, rolling, facing it)
// calls onFrollCrashFlg, whose flags (FLG0_UNK_8 / FLG0_UNK_10,
// d_a_alink.cpp:15003) TP's procFrontRoll turns into the crash next frame
// (16278) - glancing rolls too, where the wall check alone would slide by. WW
// Link's roll is his own proc, so neither reached him:
// - Ook's pillars (d_a_obj_pillar.cpp:379) force the crash that shakes Ook off
//   (WW's own wall check needs him square on, cLib_distanceAngleS <= mRoll
//   field_0x4),
// - the Darknut answers a roll within 250 with its shield bash
//   (d_a_b_tn.cpp:3252 checkFrontRoll),
// - and the rest that read checkFrontRoll / call fopAcM_rollPlayerCrash:
//   breakable windows (d_a_obj_bmWindow.cpp:160), d_a_ep.cpp:672, golden bugs
//   (d_a_e_bug.cpp:299).
// Here: TP Link's proc reads PROC_FRONT_ROLL while WW rolls (what it held
// before comes back after), and TP's crash request becomes WW's own
// (daPyFlg0_FROLL_CRASH_FLG, m3620 = TP's material sound, as WW's
// onFrollCrashFlg does) - WW's procFrontRoll then crashes as WW does (LOOK: his
// ROLLFMIS bonk; TP Link's pillar bonk is its own recoil anim).
// Included in player_unit.cc inside namespace ww.

// Below: TP Link's proc back to what it held before WW's roll.
void ZmTpRollRestore(::daAlink_c* a);
bool ZmEmptyBottleSwing(const daPy_lk_c* b);  // bottles.inc

// Before his execute (body.inc): a TP actor's crash request from last frame
// -> WW's
void ZmTpRollPre(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  const u32 tp_flg = ::daPy_py_c::FLG0_UNK_8 | ::daPy_py_c::FLG0_UNK_10;
  if (!a->checkNoResetFlg0(static_cast<::daPy_py_c::daPy_FLG0>(tp_flg))) {
    return;
  }
  a->offNoResetFlg0(static_cast<::daPy_py_c::daPy_FLG0>(tp_flg));
  // (TP: only its roll proc reads them; cleared on change)
  if (b->mCurProc != daPy_lk_c::daPyProc_FRONT_ROLL_e) {
    return;
  }
  b->onFrollCrashFlg(a->mRollCrashFlg);
  ::zm::Dev(
      "tp roll: crash asked by a TP actor (sound {:#x}) at ({:.0f}, {:.0f}, {:.0f})",
      static_cast<int>(a->mRollCrashFlg), b->current.pos.x, b->current.pos.y,
      b->current.pos.z);
}

namespace {
// TP Link's proc before WW's roll / jump cut / charge walk (-1: not set by us)
int s_zm_roll_keep = -1;
int s_zm_roll_set = -1;  // and the one set
// TP Link's field_0x3198 kept with it (set to 2 for a jump cut).
s16 s_zm_roll_keep3198 = 0;
bool s_zm_guard = false;  // he guarded at the end of his frame (guard_query.cc)
bool s_zm_bottle_swing = false;  // he swings the empty bottle (guard_query.cc)
// and whose it was (a new scene's daAlink keeps its own proc)
fpc_ProcID s_zm_roll_owner = fpcM_ERROR_PROCESS_ID_e;

// The TP proc TP's actors test for in this WW proc (daAlink_c: checkFrontRoll,
// checkCutJumpMode, checkCutCharge)
int ZmTpProcFor(const daPy_lk_c* b) {
  switch (b->mCurProc) {
    case daPy_lk_c::daPyProc_FRONT_ROLL_e: return ::daAlink_c::PROC_FRONT_ROLL;
    // (Darknut, d_a_b_tn.cpp:4143)
    case daPy_lk_c::daPyProc_JUMP_CUT_e: return ::daAlink_c::PROC_CUT_JUMP;
    // (checkElecDamage: Bari, Puppet Zelda)
    case daPy_lk_c::daPyProc_ELEC_DAMAGE_e:
      return ::daAlink_c::PROC_ELEC_DAMAGE;
    // (Darknut 3291; butterflies)
    case daPy_lk_c::daPyProc_CUT_TURN_MOVE_e:
      return ::daAlink_c::PROC_CUT_TURN_MOVE;
  }
  return -1;
}
}  // namespace

// After his execute (body.inc): TP Link's proc says "front roll" while he
// rolls (jump cut, charge walk), and goes back to what it was after
void ZmTpRollFrame(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  const int want = ZmTpProcFor(b);
  if (want >= 0) {
    if (s_zm_roll_keep < 0 && a->mProcID != want) {
      s_zm_roll_keep = a->mProcID;
      s_zm_roll_keep3198 = a->field_0x3198;
      s_zm_roll_owner = fopAcM_GetID(a);
    }
    if (s_zm_roll_keep >= 0 && a->mProcID != want) {
      a->mProcID = want;
      s_zm_roll_set = want;
      // (TP procCutJumpInit; checkCutJumpCancelTurn: != 2)
      if (want == ::daAlink_c::PROC_CUT_JUMP) {
        a->field_0x3198 = 2;
      }
    }
  } else {
    ZmTpRollRestore(a);
  }
  s_zm_guard = b->checkPlayerGuard();
  s_zm_bottle_swing = ZmEmptyBottleSwing(b);
  // What TP's actors ask of TP Link and TP's own code only sets in his execute:
  // his sword can hit (getCutAtFlg: King Bulblin's guard d_a_e_rdb.cpp:986,
  // Ganondorf, Lizalfos, Dynalfos...)
  if (b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_CUT_AT_FLG)) {
    a->onNoResetFlg0(::daPy_py_c::FLG0_CUT_AT_FLG);
  } else {
    a->offNoResetFlg0(::daPy_py_c::FLG0_CUT_AT_FLG);
  }
  // his invincibility after a blow (getDamageWaitTimer: tadpoles
  // d_a_e_ot.cpp:399, Darknut d_a_b_tn.cpp:3827, Argorok, Stallord...). Not
  // counted down by TP while WW runs (a setPlayerDamage left it on for good).
  // In a blow's proc TP's whole time (it only counts once he is up,
  // damageTimerCount).
  a->mDamageTimer = b->checkModeFlg(daPy_lk_c::ModeFlg_DAMAGE)
                        ? a->mpHIO->mDamage.m.mInvincibleTime
                        : static_cast<s16>(b->mDamageWaitTimer);
}

// TP's own code is about to run TP Link (tp_player_hooks.cc: any hand-off, also
// one asked for in WW's frame after ZmTpRollFrame - quicksand, lava, exits):
// his proc goes back to what it was, so TP's procs never see a PROC_FRONT_ROLL
// that its procFrontRoll did not set (setCollision, checkFallOrAutoJump,
// procFrontRollInit under DEMO_FRONT_ROLL read it: d_a_alink.cpp:6447, 10974,
// 16156). A proc TP set itself meanwhile stays. Also when a new daAlink (scene
// change mid-roll) gets its body (body.inc): the old scene's proc is only
// forgotten.
void ZmTpRollRestore(::daAlink_c* a) {
  if (s_zm_roll_keep < 0) {
    return;
  }
  if (a != nullptr && fopAcM_GetID(a) == s_zm_roll_owner &&
      a->mProcID == s_zm_roll_set) {
    ::zm::Dev("tp roll: TP Link's proc {:#x} back to {:#x}", s_zm_roll_set,
              s_zm_roll_keep);
    a->mProcID = s_zm_roll_keep;
    if (s_zm_roll_set == ::daAlink_c::PROC_CUT_JUMP) {
      a->field_0x3198 = s_zm_roll_keep3198;
    }
  } else {
    ::zm::Dev("tp roll: kept proc {:#x} dropped (TP Link now {:#x}, {})",
              s_zm_roll_keep, a != nullptr ? static_cast<int>(a->mProcID) : -1,
              a != nullptr && fopAcM_GetID(a) == s_zm_roll_owner
                  ? "same daAlink"
                  : "new daAlink");
  }
  s_zm_roll_keep = s_zm_roll_set = -1;
}

// TP actors' guard question (guard_query.cc)
bool ZmTpPlayerGuard() { return s_zm_guard; }
// and whether he swings the empty bottle
bool ZmTpBottleSwing() { return s_zm_bottle_swing; }

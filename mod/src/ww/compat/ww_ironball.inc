// TP's Ball and Chain for WW Link (user, 2026-10-16): WW Link the whole time,
// TP's ball and chain (TP Link's own code, d_a_alink_ironball.inc - no actor)
// and rules, TP's models toon-lit, WW poses picked against TP Link's (hold
// grabwaitb, swing ropethrowwait, throw ropethrow, pull back walkpull).
// Included in player_tu.cpp after the player code, inside namespace ww.
//
// TP Link's ball state lives on daAlink (setIronBallModel: mHeldItemModel = the
// ball, mpHookChain the chain, mIronBallChainPos/Angle, mItemVar0.field_0x3018
// = its state: 0 held, 1-2 wound up / whirling, 3-6 thrown, 7 coming back, 8
// back) and is updated by setIronBallPos (ball + chain physics). That reads TP
// Link's model joints - 9 / 14 his hands, 10 / 15 his left / right item joints
// - which don't move while WW Link plays: before each update WW Link's hands
// are written into them, so that TP's own offsets on them (the chain's grip on
// joint 15, the held ball on joint 10) land on his hands.

void ZmIronballCollision();  // below
namespace {
// the throw's pitch (TP Link's mBodyAngle.x: toward a Z-target)
s16 s_ib_pitch = 0;
// TP's own local frames on its item joints (setIronBallPos): grip on joint 15,
// held ball on joint 10
void ZmIbLocal15(Mtx m) {
  mDoMtx_stack_c::transS(-1.0f, -6.0f, -3.6f);
  mDoMtx_stack_c::XYZrotM(cM_deg2s(150.0f), cM_deg2s(-81.0f), cM_deg2s(111.0f));
  MTXCopy(mDoMtx_stack_c::get(), m);
}
void ZmIbLocal10(Mtx m) {
  mDoMtx_stack_c::transS(-35.3f, -9.5f, -16.0f);
  mDoMtx_stack_c::XYZrotM(cM_deg2s(61.5f), cM_deg2s(-2.5f), cM_deg2s(50.3f));
  MTXCopy(mDoMtx_stack_c::get(), m);
}
}  // namespace

// Where the chain leaves his grip and where the held ball's chain starts: dev
// tuning lines IBGRIP=x,y,z,rx,ry,rz (on cl_RhandA) and IBHOLD=x,y,z,rx,ry,rz
// (between his hands, his facing)
f32 g_zm_ib_grip[6] = {6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
f32 g_zm_ib_hold[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

bool zm_ironball_out() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && a->mEquipItem == ::dItemNo_IRONBALL_e &&
         a->mHeldItemModel != nullptr;
}

namespace {
// TP's ball model shaded like his HD models (TP reloads it into TP Link's item
// heap at each take-out; the few KB of copies go in the archive heap, which
// outlives it)
void ZmIronballToon(daPy_lk_c* b, ::daAlink_c* a) {
  J3DModelData* d = a->mHeldItemModel->getModelData();
  const int n = ZmToonModelData(b, d, ::mDoExt_getArchiveHeap());
  ::zm::Dev("ironball: TP ball toon-shaded ({} of {} materials)", n,
            d->getMaterialNum());
}
}  // namespace

// checkNewItemChange (port rule): TP's Ball and Chain on the pressed button. -1
// = not it.
int zm_ironball_button(daPy_lk_c* b, u8 btn) {
  if (::dComIfGp_getSelectItem(btn) != ::dItemNo_IRONBALL_e) {
    return -1;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
    return FALSE;
  }
  if (zm_ironball_out()) {
    // pressed with it held: TP's swing (checkNextActionIronBall: wind-up, then
    // the whirl)
    if (::daAlink_getAlinkActorClass()->mItemVar0.field_0x3018 == 0 &&
        b->mCurProc != daPy_lk_c::daPyProc_ZM_IRONBALL_e) {
      return b->procZmIronBall_init();
    }
    return FALSE;
  }
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
    b->deleteEquipItem(TRUE);
  }
  ZmTpItemClear(a, ::dItemNo_IRONBALL_e);
  a->current.pos = b->current.pos;
  a->shape_angle = b->shape_angle;
  a->mEquipItem = ::dItemNo_IRONBALL_e;
  a->setIronBallModel();  // TP: its ball, chain and state on TP Link
  ZmIronballToon(b, a);
  b->mReadyItemBtn = btn;
  b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
  ::zm::Dev("ironball: out");
  return FALSE;
}

// A "Put away" (via zm_lantern_put_away): the ball goes
bool ZmIronballPutAway(daPy_lk_c* b) {
  if (!zm_ironball_out()) {
    return false;
  }
  ::daAlink_getAlinkActorClass()->deleteEquipItem(TRUE, FALSE);
  b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
  ::zm::Dev("ironball: put away");
  return true;
}

// The held ball blocks from the front (TP setCollision, d_a_alink.cpp:6785: the
// body's shield flag on while its hold anime plays, front range by his facing):
// held still (TP state 0), not in its swing, throw and pull-back (TP: other
// animes, no guard there either), not in his stand-in for TP's events (TP
// Link's own collision then).
bool zm_ironball_blocks(daPy_lk_c* b) {
  return zm_ironball_out() &&
         ::daAlink_getAlinkActorClass()->mItemVar0.field_0x3018 == 0 &&
         b->mCurProc != daPy_lk_c::daPyProc_ZM_IRONBALL_e &&
         b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e;
}

// It took a blow (from his damage check: his shield flag is the ball's while it
// is out; TP's d_a_alink_damage.inc:653-697): small hits (class 8) and blows in
// the air only sound; a guard breaker (9-11) puts it away (procGuardBreakInit;
// WW has no guard break pose: his guard slip, as with his shield); anything
// else TP's guard slip (heavy: zm_guard_slip_tp) - his hold stays up over WW's
// slip.
BOOL zm_ironball_guard(daPy_lk_c* b) {
  dCcD_GObjInf* hit = b->mCyl.GetTgHitGObj();
  // (TP's own class)
  const int spl = hit != nullptr ? static_cast<int>(hit->GetAtSpl()) : 0;
  ::zm::Dev("ironball: the held ball blocked a blow (class {})", spl);
  if (spl == 8 || b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR)) {
    return FALSE;
  }
  const bool breaks = spl == 9 || spl == 10 || spl == 11;
  const BOOL r = b->procGuardSlip_init();
  if (breaks) {
    ::daAlink_getAlinkActorClass()->deleteEquipItem(FALSE, FALSE);
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
    ::zm::Dev("ironball: put away (guard broken)");
  } else {
    if (!b->checkUpperAnime(dRes_INDEX_LKANM_BCK_GRABWAITB_e)) {
      b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_GRABWAITB_e,
                          daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
    }
    b->m_pbCalc[daPy_lk_c::PART_UPPER_e]->setRatio(2, 1.0f);
    // (TP: until ANM_IRONBALL_DEF ends, 15 frames - the heavy slide is over
    // sooner)
    b->mProcVar0.m34D0 = 16;
  }
  return r;
}

// TP's joints from his hands, then TP's ball and chain update (after his
// execute)
void ZmIronballFrame(daPy_lk_c* b) {
  if (!zm_ironball_out()) {
    return;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // TP checkIronBallDelete (d_a_alink_ironball.inc:55-67): out of the ball's
  // own procs while it is wound up or flying (state 1-3: a hit knocked him out
  // of the whirl) the ball is put away; the next press takes it out again.
  // Without it the state stayed 1-3 and every later press was refused
  // (zm_ironball_button swings only from state 0).
  if (b->mCurProc != daPy_lk_c::daPyProc_ZM_IRONBALL_e) {
    // TP Link's proc is no longer the ball's once something else took him (a
    // hit): his own procs set it while they run (zm_ib_*_init). Left on, TP's
    // ball read a throw that no longer runs - in state 4 its chain count ran on
    // past the chain (setIronBallPos, mIronBallChainPos[102]) and in states 4-6
    // checkIronBallReturnChange never pulled the ball back: with it off, TP's
    // own pull-back runs (state 7 -> 8 -> 0)
    if (a->mProcID == ::daAlink_c::PROC_IRON_BALL_SUBJECT ||
        a->mProcID == ::daAlink_c::PROC_IRON_BALL_MOVE ||
        a->mProcID == ::daAlink_c::PROC_IRON_BALL_THROW ||
        a->mProcID == ::daAlink_c::PROC_IRON_BALL_RETURN) {
      ::zm::Dev(
          "ironball: out of the ball's proc in state {} - TP proc {:#x} -> wait",
          static_cast<int>(a->mItemVar0.field_0x3018),
          static_cast<int>(a->mProcID));
      a->mProcID = ::daAlink_c::PROC_WAIT;
    }
    const int st = a->mItemVar0.field_0x3018;
    // TP checkIronBallDelete's second rule: held (0 / caught 8) in a proc
    // without TP's item-use mode 4 or with 0x70C52 (in the air, a hit, a climb,
    // a hang, the water...): put away. WW's mode flags for the same - his own
    // bit 4 (every proc he holds it in has it: wait, move, the Z-target moves,
    // turns, landings) and the air / hide / aim / hang / water bits. (TP's
    // commonProcInit drops its hold anime on every proc change, so its
    // wait-anime guard doesn't keep it.) Not in his event stand-in proc
    // (normally left before this runs: ZmPuppetLeave, ww_body.inc, ahead of
    // his execute): in events TP Link's own execute runs, and its setItemAction
    // -> checkIronBallDelete (d_a_alink.cpp:12505, called at :18279 for
    // non-wolf Link) applies this same rule; checkDemoAction puts the ball away
    // besides - as a tool demo starts (d_a_alink_demo.inc:637-647) and in demos
    // with a Link cut or of the original type, apart from the modes it names
    // (:757-761).
    const bool held = st == 0 || st == 8;
    const u32 no_hold = daPy_lk_c::ModeFlg_MIDAIR | daPy_lk_c::ModeFlg_DAMAGE |
                        daPy_lk_c::ModeFlg_WHIDE | daPy_lk_c::ModeFlg_HANG |
                        daPy_lk_c::ModeFlg_ROPE | daPy_lk_c::ModeFlg_CLIMB |
                        daPy_lk_c::ModeFlg_SWIM | daPy_lk_c::ModeFlg_LADDER |
                        daPy_lk_c::ModeFlg_CRAWL | daPy_lk_c::ModeFlg_IN_SHIP |
                        daPy_lk_c::ModeFlg_SUBJECT;
    // (nor in the slip of a blow it blocked: TP's procGuardSlip keeps its hold
    // anime)
    const bool no_hold_proc = b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e &&
                              b->mCurProc != daPy_lk_c::daPyProc_GUARD_SLIP_e &&
                              (!b->checkModeFlg(daPy_lk_c::ModeFlg_00000004) ||
                               b->checkModeFlg(no_hold));
    if (st == 1 || st == 2 || st == 3 || (held && no_hold_proc)) {
      a->deleteEquipItem(TRUE, FALSE);
      b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
      ::zm::Dev(
          "ironball: put away (state {}, WW proc {:#x}, TP checkIronBallDelete)",
          st, static_cast<int>(b->mCurProc));
      return;
    }
    // caught (8) and then knocked out of the catch before it settled: back in
    // his hands (TP's wait procs: setIronBallWaitUpperAnime turns 8 into 0,
    // d_a_alink_ironball.inc:43-53) - else no press swung it again
    if (st == 8) {
      a->mItemVar0.field_0x3018 = 0;
      ::zm::Dev(
          "ironball: caught ball settled out of the catch (state 8 -> 0, TP setIronBallWaitUpperAnime)");
    }
  }
  a->current.pos = b->current.pos;
  a->old.pos = b->old.pos;
  a->shape_angle = b->shape_angle;
  a->current.angle = b->current.angle;
  a->mBodyAngle = b->mBodyAngle;
  // (WW eases his own to 0)
  if (b->mCurProc == daPy_lk_c::daPyProc_ZM_IRONBALL_e) {
    a->mBodyAngle.x = s_ib_pitch;
  }
  J3DModel* tp = a->mpLinkModel;
  J3DModel* ww = b->mpCLModel;
  tp->setAnmMtx(9, ww->getAnmMtx(CL_JNT_CL_LHANDA_e));
  tp->setAnmMtx(14, ww->getAnmMtx(CL_JNT_CL_RHANDA_e));
  Mtx local, inv, m;
  // joint 15 = grip * inverse(TP's grip offset): TP's offset on it then gives
  // his grip
  mDoMtx_stack_c::copy(ww->getAnmMtx(CL_JNT_CL_RHANDA_e));
  mDoMtx_stack_c::transM(g_zm_ib_grip[0], g_zm_ib_grip[1], g_zm_ib_grip[2]);
  mDoMtx_stack_c::XYZrotM(static_cast<s16>(g_zm_ib_grip[3]),
                          static_cast<s16>(g_zm_ib_grip[4]),
                          static_cast<s16>(g_zm_ib_grip[5]));
  // the throw's wind-up (TP states 3-4): TP Link lifts the ball over his head,
  // WW's throw arm swings lower (the ball hit the ground and was taken as
  // landed) - the grip above his head then
  if (a->mItemVar0.field_0x3018 == 3 || a->mItemVar0.field_0x3018 == 4) {
    mDoMtx_stack_c::transS(b->mHeadTopPos.x, b->mHeadTopPos.y + 30.0f,
                           b->mHeadTopPos.z);
    mDoMtx_stack_c::YrotM(b->shape_angle.y);
    mDoMtx_stack_c::transM(0.0f, 0.0f, -10.0f);
  }
  MTXCopy(mDoMtx_stack_c::get(), m);
  ZmIbLocal15(local);
  MTXInverse(local, inv);
  MTXConcat(m, inv, m);
  tp->setAnmMtx(15, m);
  // joint 10 = held spot (between his hands - his heavy-carry pose holds it
  // overhead -, his facing) * inverse(TP's held offset)
  const MtxP lh = ww->getAnmMtx(CL_JNT_CL_LHANDA_e),
             rh = ww->getAnmMtx(CL_JNT_CL_RHANDA_e);
  mDoMtx_stack_c::transS((lh[0][3] + rh[0][3]) * 0.5f,
                         (lh[1][3] + rh[1][3]) * 0.5f,
                         (lh[2][3] + rh[2][3]) * 0.5f);
  mDoMtx_stack_c::YrotM(b->shape_angle.y);
  mDoMtx_stack_c::transM(g_zm_ib_hold[0], g_zm_ib_hold[1], g_zm_ib_hold[2]);
  mDoMtx_stack_c::XYZrotM(static_cast<s16>(g_zm_ib_hold[3]),
                          static_cast<s16>(g_zm_ib_hold[4]),
                          static_cast<s16>(g_zm_ib_hold[5]));
  MTXCopy(mDoMtx_stack_c::get(), m);
  ZmIbLocal10(local);
  MTXInverse(local, inv);
  MTXConcat(m, inv, m);
  tp->setAnmMtx(10, m);
  const int st0 = a->mItemVar0.field_0x3018;
  const int proc0 = a->mProcID;
  a->setIronBallPos();
  if (a->mItemVar0.field_0x3018 != st0) {  // dev
    ::zm::Dev(
        "ironball state {} -> {} (TP proc {:#x}, ball y {:.0f} feet {:.0f}, chain links {}, at hit {})",
        st0, static_cast<int>(a->mItemVar0.field_0x3018), proc0,
        a->mIronBallBgChkPos.y, a->current.pos.y,
        static_cast<int>(a->mItemMode), a->mAtSph.ChkAtHit() ? 1 : 0);
  }
  a->modelCalc(a->mHeldItemModel);  // (TP: before its draw)
  ZmIronballCollision();
  // his hold pose (user's pick: WW's heavy carry)
  if (a->mItemVar0.field_0x3018 == 0 &&
      b->mCurProc != daPy_lk_c::daPyProc_ZM_IRONBALL_e &&
      !b->checkUpperAnime(dRes_INDEX_LKANM_BCK_GRABWAITB_e)) {
    b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_GRABWAITB_e,
                        daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
  }
}

// TP's swing, throw and pull-back (d_a_alink_ironball.inc
// checkUpperItemActionIronBall, procIronBallThrow, procIronBallReturn) run on
// TP Link: its animation frame counters (under 0 / upper 2, set by TP's own
// setSingleAnime / setUpperAnimeBaseSpeed) time the ball, as in TP, and are
// advanced here; WW Link shows his poses (user's picks: swing ropethrowwait,
// throw ropethrow, pull back walkpull). TP's ball states: 1 wound up, 2
// whirling, 3 thrown (pre), 4 throw anim, 5 flying, 6 rebounding, 7 coming
// back, 8 caught.
namespace {
// Which of TP's procs runs on TP Link while procZmIronBall runs.
enum ZmIbPhase { kIbSwing, kIbThrow, kIbReturn };
int s_ib_phase = kIbSwing;
// TP's wind-up (under ANM_IRONBALL_ATTACK 0..21) before the whirl
bool s_ib_pre_swing = false;

// Plays WW pose `idx` on his upper body unless it plays already.
void ZmIbPose(daPy_lk_c* b, u16 idx) {
  if (!b->checkUpperAnime(idx)) {
    b->setActAnimeUpper(idx, daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 3.0f);
  }
}

// Starts TP's pull-back (PROC_IRON_BALL_RETURN; state 8: the catch) with WW's
// pull pose.
void ZmIbReturnInit(daPy_lk_c* b, ::daAlink_c* a) {
  s_ib_phase = kIbReturn;
  a->mProcID = ::daAlink_c::PROC_IRON_BALL_RETURN;
  if (a->mItemVar0.field_0x3018 == 8) {
    a->mProcVar2.field_0x300c = 1;
    a->setSingleAnimeParam(::daAlink_c::ANM_IRONBALL_CATCH,
                           &a->mpHIO->mItem.mIronBall.m.mCatchAnm);
  } else {
    a->setSingleAnimeBaseSpeed(::daAlink_c::ANM_IRONBALL_PULL,
                               a->mpHIO->mItem.mIronBall.m.mPullAnmSpeed,
                               a->mpHIO->mItem.mIronBall.m.mPullInterpolation);
    a->mProcVar2.field_0x300c = 0;
  }
  ZmIbPose(b, dRes_INDEX_LKANM_BCK_WALKPULL_e);
  ::zm::Dev("ironball: pulling back (state {})",
            static_cast<int>(a->mItemVar0.field_0x3018));
}

// Starts TP's throw (PROC_IRON_BALL_THROW, state 3) with WW's throw pose and
// his voice.
void ZmIbThrowInit(daPy_lk_c* b, ::daAlink_c* a) {
  s_ib_phase = kIbThrow;
  a->mProcID = ::daAlink_c::PROC_IRON_BALL_THROW;
  a->setSingleAnime(::daAlink_c::ANM_IRONBALL_ATTACK,
                    a->mpHIO->mItem.mIronBall.m.mPreThrowAnmSpeed, 22.0f, 30,
                    a->mpHIO->mItem.mIronBall.m.mPreThrowAnmInterpolation);
  a->mProcVar2.field_0x300c = 0;
  a->mItemVar0.field_0x3018 = 3;
  a->field_0x3024 = 0;
  a->field_0x3026 = 0;
  // (user: his own voice - WW's heavy swing, as his hammer; TP:
  // Z2SE_AL_V_THROW_IB)
  b->voiceStart(1);
  a->seStartOnlyReverb(::Z2SE_AL_IB_THROW);
  a->mAtSph.SetAtAtp(3);
  b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_ROPETHROW_e,
                      daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 3.0f);
  ::zm::Dev("ironball: thrown");
}

// TP setCollision's Ball and Chain part: its hit sphere while it swings or
// flies, its push sphere in flight
void ZmIbCollision(::daAlink_c* a) {
  const int st = a->mItemVar0.field_0x3018;
  if (st >= 2 && st <= 7) {
    if (a->mAtSph.ChkAtSet()) {
      a->mAtSph.MoveCAt(a->mIronBallCenterPos);
    } else {
      a->mAtSph.StartCAt(a->mIronBallCenterPos);
      a->mAtSph.OnAtSetBit();
    }
    ::dComIfG_Ccsp()->Set(&a->mAtSph);
    ::dComIfG_Ccsp()->SetMass(&a->mAtSph, 1);
    if (st == 5 || st == 6 || st == 7) {
      a->field_0x1778.SetC(a->mIronBallCenterPos);
      ::dComIfG_Ccsp()->Set(&a->field_0x1778);
    }
  } else {
    a->mAtSph.ResetAtHit();
    a->field_0x1778.ResetAtHit();
  }
}
}  // namespace

// Starts the swing: TP's wind-up on TP Link (PROC_IRON_BALL_SUBJECT) with
// WW's swing pose.
BOOL daPy_lk_c::procZmIronBall_init() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  commonProcInit(daPyProc_ZM_IRONBALL_e);
  mNormalSpeed = 0.0f;
  current.angle.y = shape_angle.y;
  s_ib_phase = kIbSwing;
  s_ib_pre_swing = true;
  s_ib_pitch = 0;
  a->mProcID = ::daAlink_c::PROC_IRON_BALL_SUBJECT;
  // TP setIronBallReadyAnime without its TP Link voice (user: his own noises):
  // the wind-up animation timing, the hit sphere's power
  a->resetUpperAnime(::daAlink_c::UPPER_2, -1.0f);
  a->setSingleAnime(::daAlink_c::ANM_IRONBALL_ATTACK,
                    a->mpHIO->mItem.mIronBall.m.mPrepareAnmSpeed, 0.0f, 21,
                    a->mpHIO->mItem.mIronBall.m.mPrepareInterpolation);
  a->setUpperAnimeBaseSpeed(::dRes_ID_ALANM_BCK_IBTHROW_e,
                            a->mpHIO->mItem.mIronBall.m.mPrepareAnmSpeed,
                            -1.0f);
  a->mNowAnmPackUpper[2].setRatio(0.0f);
  a->mAtSph.OffAtSetBit();
  a->mAtSph.ResetAtHit();
  a->mAtSph.SetAtAtp(2);
  a->field_0x301e = 10;
  a->field_0x3020 = 0;
  a->field_0x3494 = 5.0f;
  a->mSearchBallScale = 0.0f;
  // his own effort voice for the wind-up (TP: Z2SE_AL_V_SWING_IB)
  voiceStart(0);
  ZmIbPose(this, dRes_INDEX_LKANM_BCK_ROPETHROWWAIT_e);
  ::zm::Dev("ironball: swinging");
  return TRUE;
}

// Each frame: advances TP Link's animation counters and runs the phase. While
// it whirls he aims and walks, A puts it down and letting go throws it; then
// TP's throw and pull-back, until it is caught.
BOOL daPy_lk_c::procZmIronBall() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || !zm_ironball_out()) {
    return checkNextMode(0);
  }
  daPy_frameCtrl_c* under = &a->mUnderFrameCtrl[0];
  daPy_frameCtrl_c* upper = &a->mUpperFrameCtrl[2];
  under->updateFrame();
  upper->updateFrame();
  if (s_ib_phase == kIbSwing) {
    // Z-targeting: he faces the target and the throw pitches at it (TP
    // procIronBallMove: setShapeAngleToAtnActor, setBodyAngleXReadyAnime /
    // getBodyAngleXAtnActor - target eye - 40 from his body, +-0x2000, eased);
    // else the stick aims, turned like the Spinner's aim
    fopAc_ac_c* target = checkAttentionLock() ? mpAttnActorLockOn : nullptr;
    if (target != nullptr) {
      shape_angle.y = cLib_targetAngleY(&current.pos, &target->current.pos);
      // (whirling, his walk sets where he goes)
      if (s_ib_pre_swing) {
        current.angle.y = shape_angle.y;
      }
      cXyz d = target->eyePos -
               cXyz(current.pos.x, current.pos.y + 90.0f, current.pos.z);
      d.y -= 40.0f;
      const s16 want = d.abs() < 1.0f ? static_cast<s16>(0)
                                      : cLib_minMaxLimit<s16>(d.atan2sY_XZ(),
                                                              -0x2000, 0x2000);
      cLib_addCalcAngleS(&s_ib_pitch, want, 4, 0x0C00, 0x0180);
    } else {
      cLib_addCalcAngleS(&s_ib_pitch, 0, 4, 0x0C00, 0x0180);
    }
    // Z-targeting: he walks while it whirls (TP procIronBallMove: still during
    // the wind-up)
    if (target != nullptr && !s_ib_pre_swing) {
      // (WW procAtnActorMove: every direction, faces the target)
      setSpeedAndAngleAtnActor();
      f32 morf = -1.0f;
      if (std::fabs(mNormalSpeed) < 0.001f) {
        onModeFlg(ModeFlg_00000001);
        if (mDirection != DIR_RIGHT) {
          mDirection = DIR_RIGHT;
          morf = m_HIO->mBasic.m.field_0xC;
        }
        current.angle.y = shape_angle.y + -0x4000;
      } else {
        offModeFlg(ModeFlg_00000001);
      }
      setBlendAtnMoveAnime(morf);
    } else if (target == nullptr && !s_ib_pre_swing) {
      // not Z-targeting: he walks while it whirls too (user; TP stands still
      // aiming, procIronBallSubject), WW's heavy walk facing where he goes
      // (procMove), the throw that way
      offModeFlg(ModeFlg_00000001);
      setSpeedAndAngleNormal(m_HIO->mMove.m.field_0x0);
      setBlendMoveAnime(-1.0f);
    } else {
      mNormalSpeed = 0.0f;
      // the wind-up: the stick aims, turned like the Spinner's aim
      if (target == nullptr && mStickDistance > 0.05f) {
        const f32 x = mDoCPd_c::getStickX3D(PAD_1);
        shape_angle.y = static_cast<s16>(
            shape_angle.y - static_cast<s16>(600.0f * x * std::fabs(x)));
        current.angle.y = shape_angle.y;
      }
    }
    // A: put it down (TP: Back - caught at once)
    if (doTrigger()) {
      a->mItemVar0.field_0x3018 = 8;
      ZmIbReturnInit(this, a);
      return TRUE;
    }
    // let go: thrown at the next chance
    if (!itemButton()) {
      a->field_0x3020 = 1;
    }
    if (s_ib_pre_swing) {
      if (a->field_0x3020 != 0 && under->checkPass(19.0f)) {
        ZmIbThrowInit(this, a);
      } else if (under->checkAnmEnd()) {
        s_ib_pre_swing = false;
        a->setUpperAnimeBaseSpeed(
            a->getMainBckData(::daAlink_c::ANM_IRONBALL_TURN)->m_upperID,
            a->mpHIO->mItem.mIronBall.m.mTurnAnmSpeed,
            a->mpHIO->mItem.mIronBall.m.mTurnInterpolation);
        a->mItemVar0.field_0x3018 = 2;
        a->seStartOnlyReverb(::Z2SE_AL_IB_SWING);
      } else if (under->getFrame() > 13.0f) {
        a->mItemVar0.field_0x3018 = 1;
      }
    } else {
      if (a->field_0x3020 != 0 && upper->checkPass(18.0f)) {
        ZmIbThrowInit(this, a);
      } else if (upper->checkPass(0.0f)) {
        a->seStartOnlyReverb(::Z2SE_AL_IB_SWING);
      }
    }
  } else if (s_ib_phase == kIbThrow) {
    mNormalSpeed = 0.0f;
    // TP procIronBallThrow
    if (a->mItemVar0.field_0x3018 == 8) {
      ZmIbReturnInit(this, a);
    } else {
      if (a->mItemVar0.field_0x3018 == 4 && under->checkPass(6.0f)) {
        a->mItemVar0.field_0x3018 = 5;
        mDoMtx_stack_c::ZXYrotS(a->mBodyAngle.x, a->shape_angle.y, 0);
        Vec throw_vec = {0.0f, a->mpHIO->mItem.mIronBall.m.mThrowSpeedY,
                         a->mpHIO->mItem.mIronBall.m.mThrowSpeedZ};
        mDoMtx_stack_c::multVec(&throw_vec, a->field_0x3848);
        a->field_0x3022 = 0;
      }
      if (under->checkAnmEnd()) {
        if (a->mProcVar2.field_0x300c == 0) {
          a->mProcVar2.field_0x300c = 1;
          a->setSingleAnimeBaseSpeed(
              ::daAlink_c::ANM_IRONBALL_THROW,
              a->mpHIO->mItem.mIronBall.m.mThrowAnmSpeed,
              a->mpHIO->mItem.mIronBall.m.mThrowInterpolation);
          a->mItemVar0.field_0x3018 = 4;
        } else if (a->mItemVar0.field_0x3018 == 7) {
          ZmIbReturnInit(this, a);
        }
      }
    }
  } else {
    mNormalSpeed = 0.0f;
    // TP procIronBallReturn
    if (a->mItemVar0.field_0x3018 == 8 && a->mProcVar2.field_0x300c == 0) {
      a->mProcVar2.field_0x300c = 1;
      a->setSingleAnimeParam(::daAlink_c::ANM_IRONBALL_CATCH,
                             &a->mpHIO->mItem.mIronBall.m.mCatchAnm);
      a->seStartOnlyReverb(::Z2SE_AL_IB_CATCH);
      ::dComIfGp_getVibration().StartShock(3, 1, cXyz(0.0f, 1.0f, 0.0f));
    } else if (a->mItemVar0.field_0x3018 == 8 &&
               (under->checkAnmEnd() ||
                under->getFrame() >
                    a->mpHIO->mItem.mIronBall.m.mCatchAnm.mCancelFrame)) {
      a->mItemVar0.field_0x3018 = 0;
      a->mProcID = ::daAlink_c::PROC_WAIT;
      ::zm::Dev("ironball: caught");
      resetActAnimeUpper(UPPER_MOVE2_e, 5.0f);
      return checkNextMode(0);
    }
  }
  return TRUE;
}

// After his execute (from ZmIronballFrame): the ball's hit spheres as TP's
// setCollision places them
void ZmIronballCollision() {
  if (zm_ironball_out()) {
    ZmIbCollision(::daAlink_getAlinkActorClass());
  }
}

// His swing, throw and pull-back poses mirrored (user: the hand that holds the
// chain - his right, TP's grip joint - is the one up and spinning; WW's rope
// whirl raises his left): the Double Clawshot's arm / torso mirror (ww_body.inc
// zm_fp_arm_pose)
bool ZmIronballMirror(daPy_lk_c* b) {
  return b->mCurProc == daPy_lk_c::daPyProc_ZM_IRONBALL_e && zm_ironball_out();
}

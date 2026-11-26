// TP's Dominion Rod for WW Link (user, 2026-10-16): WW's Wind Waker baton in
// his (left) hand - the Command Melody's nod - while TP's rod logic runs on TP
// Link's state (d_a_alink_copyrod.inc) and TP's light ball (daCrod_c,
// d_a_crod.cpp) sits at the baton's tip. TP's own rod model is made (TP's ball
// and statues read it: getCopyRodMtx) but not drawn; it is placed so its ball
// point (l_localRodPos) is the baton's tip.

// CROD=x,y,z: the baton's tip on his cl_LhandA joint (WW l_tact_top; live
// tuning file)
f32 g_zm_crod_tip[3] = {38.0f, 7.5f, 12.5f};

namespace {
// WW's baton (Link archive takt), made once in the archive heap
J3DModel* s_crod_baton = nullptr;
// TP d_a_crod.cpp l_localRodPos
constexpr Vec kCrodLocalBall = {81.0f, -12.5f, -12.0f};

// TP's rod placed so its ball point is the baton's tip (his hand's orientation)
void ZmCrodPlace(daPy_lk_c* b, ::daAlink_c* a) {
  MtxP hand = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
  mDoMtx_stack_c::copy(hand);
  mDoMtx_stack_c::transM(g_zm_crod_tip[0] - kCrodLocalBall.x,
                         g_zm_crod_tip[1] - kCrodLocalBall.y,
                         g_zm_crod_tip[2] - kCrodLocalBall.z);
  a->mHeldItemModel->setBaseTRMtx(mDoMtx_stack_c::get());
  a->mHeldItemModel->calc();
  mDoMtx_multVec(hand, reinterpret_cast<const Vec*>(g_zm_crod_tip),
                 &a->field_0x3720);
}

// TP setSwordPos + setAtCollision (d_a_alink.cpp:5890, 6386-6395): active swing
// capsule along his swinging baton (hand grip to g_zm_crod_tip;
// a->mHeldItemModel is offset back so its ball sits at g_zm_crod_tip) Aiming in
// first person with the rod's power: TP's sight probe (d_a_alink.cpp:6396
// setAtCollision, initLockAt, setCopyRodSight)
// - a thin capsule along his aim, as far as the ball can go; on a statue the
//   sight locks and the ball goes the whole way, else
// 500 short (checkUpperItemActionCopyRod). It was missing: a statue past the
// short reach could not be hit (user, Darknut's room)
bool s_crod_probe = false;  // the probe is set
bool s_crod_lock = false;   // it touches something the rod takes
// Sets the sight probe on TP Link's first rod capsule while he aims with the
// rod's power and its ball, and takes it off after.
void ZmCrodProbe(daPy_lk_c* b, ::daAlink_c* a) {
  const bool on = b->mCurProc == daPy_lk_c::daPyProc_ZM_CROD_SUBJECT_e &&
                  a->checkCopyRodTopUse() &&
                  a->mItemAcKeep.getActor() != nullptr;
  if (!on) {
    if (s_crod_probe) {  // (TP cancelLockAt)
      s_crod_probe = false;
      a->mAtCps[0].OffAtSPrmBit(0x20);
      a->mAtCps[0].OffAtNoHitMark();
      a->mAtCps[0].OnAtNoConHit();
      a->mAtCps[0].ResetAtHit();
      a->mCcStts.SetAtApid(fpcM_ERROR_PROCESS_ID_e);
    }
    return;
  }
  if (!s_crod_probe) {  // (TP setCopyRodModel, setCopyRodReadyAnime)
    s_crod_probe = true;
    s_crod_lock = false;
    a->mAtCps[0].SetAtSpl(::dCcG_At_Spl_UNK_0);
    a->mAtCps[0].SetAtAtp(0);
    a->mAtCps[0].SetAtSe(::dCcD_SE_COPYROD);
    a->mAtCps[0].SetAtHitMark(1);
    a->mAtCps[0].OnAtSetBit();
    a->mAtCps[0].SetAtHitCallback(nullptr);
    a->mAtCps[0].SetAtMtrl(::dCcD_MTRL_NONE);
    a->mAtCps[0].SetR(20.0f);
    a->mAtCps[0].SetAtType(0x1000000);
    a->mAtCps[0].OnAtSPrmBit(0x20);
    a->mAtCps[0].OnAtNoHitMark();
    a->mAtCps[0].OffAtNoConHit();
    a->mAtCps[0].ResetAtHit();
  } else {
    const bool hit = a->mAtCps[0].ChkAtHit();  // (the last frame's probe)
    if (hit != s_crod_lock) {
      fopAc_ac_c* ac = hit ? a->mAtCps[0].GetAtHitAc() : nullptr;
      ::zm::Dev("dominion rod: sight {} (actor {:#x})", hit ? "locked" : "free",
                ac != nullptr ? static_cast<int>(fopAcM_GetName(ac)) : -1);
    }
    s_crod_lock = hit;
  }
  MtxP waist = b->mpCLModel->getAnmMtx(CL_JNT_WAIST_JNT_e);
  cXyz start, end, way;
  const cXyz top(0.0f, ::daCrod_c::getFlyInitY(), 0.0f);  // (TP rodTopOffset)
  mDoMtx_stack_c::transS(waist[0][3], waist[1][3], waist[2][3]);
  mDoMtx_stack_c::ZXYrotM(
      b->mBodyAngle.x, static_cast<s16>(b->shape_angle.y + b->mBodyAngle.y), 0);
  mDoMtx_stack_c::multVec(&top, &start);
  const cXyz reach(0.0f, 0.0f,
                   a->getCopyRodBallDisMax() + ::daCrod_c::getFlyInitZ());
  mDoMtx_stack_c::multVecSR(&reach, &way);
  end = start + way;
  a->mAtCps[0].SetStartEnd(start, end);
  a->mAtCps[0].SetAtVec(way);
  ::dComIfG_Ccsp()->Set(&a->mAtCps[0]);
}

// Sets TP Link's rod capsule each frame: the sight probe while he aims, else
// the swing capsule along his baton (see the note above ZmCrodProbe) in
// the swing's hit frames.
void ZmCrodUpdateAt(daPy_lk_c* b, ::daAlink_c* a) {
  ZmCrodProbe(b, a);
  if (s_crod_probe) {
    return;
  }
  MtxP hand = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
  cXyz rod_start, rod_end;
  mDoMtx_multVecZero(hand, &rod_start);
  mDoMtx_multVec(hand, reinterpret_cast<const Vec*>(g_zm_crod_tip), &rod_end);
  a->field_0x3720 = rod_end;
  if (b->mCurProc == daPy_lk_c::daPyProc_ZM_CROD_SWING_e &&
      a->mProcVar3.field_0x300e != 0) {
    if (a->mAtCps[0].ChkAtHit()) {
      fopAc_ac_c* hit_ac = a->mAtCps[0].GetAtHitAc();
      ::zm::Dev("dominion rod: swing hit actor {:#x} (shield {})",
                hit_ac ? static_cast<int>(fopAcM_GetName(hit_ac)) : -1,
                a->mAtCps[0].ChkAtShieldHit() ? 1 : 0);
    }
    a->mAtCps[0].SetStartEnd(rod_start, rod_end);
    cXyz at_vec(5.0f * cM_ssin(b->shape_angle.y), 0.0f,
                5.0f * cM_scos(b->shape_angle.y));
    a->mAtCps[0].SetAtVec(at_vec);
    ::dComIfG_Ccsp()->Set(&a->mAtCps[0]);
  } else {
    if (b->mCurProc != daPy_lk_c::daPyProc_ZM_CROD_SWING_e &&
        a->mProcID == ::daAlink_c::PROC_COPY_ROD_SWING) {
      a->mProcID = ::daAlink_c::PROC_WAIT;
      a->mProcVar3.field_0x300e = 0;
    }
    if (a->mAtCps[0].ChkAtHit()) {
      fopAc_ac_c* hit_ac = a->mAtCps[0].GetAtHitAc();
      ::zm::Dev("dominion rod: swing hit actor {:#x} (shield {})",
                hit_ac ? static_cast<int>(fopAcM_GetName(hit_ac)) : -1,
                a->mAtCps[0].ChkAtShieldHit() ? 1 : 0);
    }
    a->mAtCps[0].ResetAtHit();
  }
}
}  // namespace

// Another item comes out: the TP item TP Link holds for him goes the TP way
// (deleteEquipItem: its model and its actor - the Dominion Rod's light ball
// stayed floating when the Ball and Chain came out, user)
void ZmTpItemClear(::daAlink_c* a, u8 keep) {
  if (a == nullptr || a->mEquipItem == ::dItemNo_NONE_e ||
      a->mEquipItem == keep) {
    return;
  }
  ::zm::Dev("tp item {:#x} put away for {:#x}", static_cast<int>(a->mEquipItem),
            static_cast<int>(keep));
  a->deleteEquipItem(FALSE, FALSE);
}

bool zm_crod_out() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && a->mEquipItem == ::dItemNo_COPY_ROD_e &&
         a->mHeldItemModel != nullptr;
}

// his draw list (WwBodyDrawList): the baton while the rod is out
J3DModel* ZmCrodModel(daPy_lk_c* b) {
  (void)b;
  return zm_crod_out() ? s_crod_baton : nullptr;
}

// checkNewItemChange (port rule): TP's Dominion Rod on the pressed button. -1 =
// not it.
int zm_crod_button(daPy_lk_c* b, u8 btn) {
  if (::dComIfGp_getSelectItem(btn) != ::dItemNo_COPY_ROD_e) {
    return -1;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
    return FALSE;
  }
  if (zm_crod_out()) {
    // pressed while it controls a statue: the swing (TP checkNextAction:
    // procCopyRodSwingInit)
    if (a->getCopyRodControllActor() != nullptr) {
      return b->mCurProc == daPy_lk_c::daPyProc_ZM_CROD_SWING_e
                 ? FALSE
                 : b->procZmCrodSwing_init();
    }
    // pressed with the ball on the baton: aim it (WW's boomerang aim; TP
    // setCopyRodReadyAnime's sound)
    if (a->mItemAcKeep.getActor() == nullptr) {
      return FALSE;
    }
    a->seStartSwordCut(a->checkCopyRodTopUse() ? ::Z2SE_AL_COPYROD_READY
                                               : ::Z2SE_AL_COPYROD_READY_OFF);
    return b->checkAttentionLock() ? b->procZmCrodMove_init()
                                   : b->procZmCrodSubject_init();
  }
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
    b->deleteEquipItem(TRUE);
  }
  // (WW setTactModel's model; its d_a_player_tact.inc is stubbed out here)
  if (s_crod_baton == nullptr) {
    JKRHeap* old_heap = mDoExt_setCurrentHeap(::mDoExt_getArchiveHeap());
    b->initModel(&s_crod_baton, dRes_INDEX_LINK_BDL_TAKT_e, 0x37221222);
    mDoExt_setCurrentHeap(old_heap);
  }
  ZmTpItemClear(a, ::dItemNo_COPY_ROD_e);
  a->current.pos = b->current.pos;
  a->shape_angle = b->shape_angle;
  a->mEquipItem = ::dItemNo_COPY_ROD_e;
  // TP setItemModel: its rod (hit capsule, colour brk) on TP Link
  a->setCopyRodModel();
  ZmCrodPlace(b, a);
  // TP setItemActor: its light ball
  fopAc_ac_c* ball =
      ::fopAcM_fastCreate(::fpcNm_CROD_e, 0, &a->current.pos, -1, nullptr,
                          nullptr, -1, nullptr, nullptr);
  if (ball == nullptr) {
    a->deleteEquipItem(FALSE, FALSE);
    ::zm::Dev("dominion rod: no light ball");
    return FALSE;
  }
  a->mItemAcKeep.setData(ball);
  a->field_0x2f94 = 2;
  b->mReadyItemBtn = btn;
  b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
  ::zm::Dev("dominion rod: out (power {})", a->checkCopyRodTopUse() ? 1 : 0);
  return FALSE;
}

// setDoStatusBasic (port rule): A is "Quit" while the rod controls a statue
// (TP); true: set
bool zm_crod_do_status(daPy_lk_c* b) {
  if (!zm_crod_out() || !b->checkModeFlg(daPy_lk_c::ModeFlg_00000004)) {
    return false;
  }
  if (::daAlink_getAlinkActorClass()->getCopyRodControllActor() == nullptr) {
    return false;
  }
  dComIfGp_setDoStatus(dActStts_STOP_e);
  return true;
}

// A "Put away" (via zm_lantern_put_away): the rod and its ball go (TP
// deleteEquipItem)
bool ZmCrodPutAway(daPy_lk_c* b) {
  (void)b;
  if (!zm_crod_out()) {
    return false;
  }
  ::daAlink_getAlinkActorClass()->deleteEquipItem(TRUE, FALSE);
  ::zm::Dev("dominion rod: put away");
  return true;
}

// After his execute: TP Link's state follows his, the baton in his hand, TP's
// rod at its tip
void ZmCrodFrame(daPy_lk_c* b) {
  if (!zm_crod_out()) {
    return;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // another of his items came out: the rod goes
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
    a->deleteEquipItem(FALSE, FALSE);
    ::zm::Dev("dominion rod: put away for his item {:#x}",
              static_cast<int>(b->mEquipItem));
    return;
  }
  a->current.pos = b->current.pos;
  a->old.pos = b->old.pos;
  a->shape_angle = b->shape_angle;
  a->current.angle = b->current.angle;
  a->mBodyAngle = b->mBodyAngle;
  if (s_crod_baton != nullptr) {
    s_crod_baton->setBaseTRMtx(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e));
    s_crod_baton->calc();
  }
  ZmCrodPlace(b, a);
  ZmCrodUpdateAt(b, a);
  // the statue copies TP Link's speed and its animation's own movement
  // (daCstatue_c::setAnime): his
  a->speed = b->speed;
  a->field_0x3464 = 0.0f;
  a->field_0x3468 = 0.0f;
  static fopAc_ac_c* s_ctrl = nullptr;
  fopAc_ac_c* ctrl = a->getCopyRodControllActor();
  if (ctrl != s_ctrl) {
    ::zm::Dev("dominion rod: {} (actor {:#x})",
              ctrl ? "controlling" : "control ended",
              ctrl ? static_cast<int>(fopAcM_GetName(ctrl)) : -1);
    s_ctrl = ctrl;
  }
  // A while it controls: "Quit" - the statue is let go and the ball comes back
  // (TP decideCommonDoStatus: BUTTON_STATUS_QUIT while
  // checkCopyRodControllAnime)
  if (ctrl != nullptr && b->doTrigger() &&
      dComIfGp_getDoStatus() == dActStts_STOP_e) {
    (static_cast<::daCrod_c*>(a->mCopyRodAcKeep.getActor()))->offControll();
    ::zm::Dev("dominion rod: statue let go (A)");
  }
  // his hold while it controls (TP: RODD; user's pick: WW's baton held down at
  // his side)
  const bool hold = b->checkUpperAnime(dRes_INDEX_LKANM_BCK_WAITTAKTLHANDD_e);
  if (ctrl != nullptr && b->mCurProc != daPy_lk_c::daPyProc_ZM_CROD_SWING_e) {
    if (!hold && b->checkNoUpperAnime()) {
      b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_WAITTAKTLHANDD_e,
                          daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
    }
  } else if (ctrl == nullptr && hold) {
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
  }
  // TP's root (the throw starts 40 up, 50 ahead of it: d_a_crod.cpp
  // shootInitLocalPos) = his waist; the ball comes back to the baton's tip (TP:
  // getBoomerangCatchPos)
  MtxP waist = b->mpCLModel->getAnmMtx(CL_JNT_WAIST_JNT_e);
  *a->getRootPosP() = cXyz(waist[0][3], waist[1][3], waist[2][3]);
  mDoMtx_multVec(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e),
                 reinterpret_cast<const Vec*>(g_zm_crod_tip), &a->field_0x3534);
}

// WW's throw frame of his boomerang throw (port rule in front of
// throwBoomerang): TP's rod throw (throwCopyRod: the ball flies when the rod
// has its power) with WW's after-throw turn. False: not the rod.
bool zm_crod_throw(daPy_lk_c* b) {
  if (!zm_crod_out()) {
    return false;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  ::daCrod_c* ball = static_cast<::daCrod_c*>(a->mItemAcKeep.getActor());
  if (ball == nullptr) {
    return true;
  }
  // TP checkUpperItemActionCopyRod: its reach, 500 short unless its sight is on
  // something (the probe, or Z-target)
  a->mSearchBallScale = a->getCopyRodBallDisMax();
  if (b->mpAttnActorLockOn == nullptr && !(s_crod_probe && s_crod_lock)) {
    a->mSearchBallScale -= 500.0f;
  }
  a->mBodyAngle = b->mBodyAngle;
  a->shape_angle = b->shape_angle;
  if (a->checkCopyRodTopUse()) {
    ball->setThrow();
    a->mCopyRodAcKeep = a->mItemAcKeep;
    a->onNoResetFlg3(::daPy_py_c::FLG3_COPY_ROD_THROW_AFTER);
    a->mItemAcKeep.clearData();
  }
  a->seStartSwordCut(::Z2SE_AL_COPYROD_SWING);
  dComIfGp_clearPlayerStatus0(0, daPyStts0_BOOMERANG_AIM_e);
  // WW throwBoomerang: he turns to where he aimed
  b->shape_angle.y += b->mBodyAngle.y;
  b->current.angle.y = b->shape_angle.y;
  b->mBodyAngle.y = 0;
  b->voiceStart(0);
  if (b->mAcch.ChkGroundHit()) {
    b->procWait_init();
  }
  ::zm::Dev("dominion rod: thrown (power {}, reach {:.0f})",
            a->checkCopyRodTopUse() ? 1 : 0, a->mSearchBallScale);
  return true;
}

// His aim with the rod (WW procBoomerangSubject / procBoomerangMove without the
// boomerang actor): first person unlocked, strafing Z-locked, WW's boomerang
// ready pose; WW's release check and throw frame then throw TP's ball
// (zm_crod_throw)
BOOL daPy_lk_c::procZmCrodSubject_init() {
  if (mCurProc == daPyProc_ZM_CROD_SUBJECT_e) {
    return false;
  }
  commonProcInit(daPyProc_ZM_CROD_SUBJECT_e);
  mNormalSpeed = 0.0f;
  setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOOMWAIT_e, UPPER_MOVE2_e, 0.0f, 0.0f,
                   -1, -1.0f);
  setSingleMoveAnime(ANM_ATNRS, 0.0f, 0.0f, -1, m_HIO->mBasic.m.field_0xC);
  dComIfGp_setPlayerStatus0(0, daPyStts0_BOOMERANG_AIM_e);
  current.angle.y = shape_angle.y;
  ::zm::Dev("dominion rod: aiming");
  return true;
}

// Each frame of the aim without Z: the sight and its lock mark. Ends when the
// rod or its ball is gone.
BOOL daPy_lk_c::procZmCrodSubject() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (!zm_crod_out() || a->mItemAcKeep.getActor() == nullptr) {
    return checkNextMode(0);
  }
  if (checkBoomerangReadyAnime()) {
    dComIfGp_setDoStatus(dActStts_RETURN_e);
  }
  setShapeAngleToAtnActor();
  if (checkAttentionLock()) {
    setSpeedAndAngleAtn();
  }
  if (checkNextMode(0) == 0) {
    if (setBodyAngleToCamera()) {
      cXyz sight;
      checkSightLine(a->getCopyRodBallDisMax(), &sight);
      mSightPacket.setPos(&sight);
      mSightPacket.onDrawFlg();
      if (s_crod_probe && s_crod_lock) {
        mSightPacket.onLockFlg();
      } else {
        mSightPacket.offLockFlg();
      }
    }
  } else {
    mSightPacket.offDrawFlg();
  }
  return true;
}

// Starts the Z-locked aim: strafing with WW's boomerang ready pose.
BOOL daPy_lk_c::procZmCrodMove_init() {
  if (mCurProc == daPyProc_ZM_CROD_MOVE_e) {
    return false;
  }
  commonProcInit(daPyProc_ZM_CROD_MOVE_e);
  if (mDirection == DIR_LEFT) {
    current.angle.y = shape_angle.y + 0x4000;
  } else {
    mDirection = DIR_RIGHT;
    current.angle.y = shape_angle.y + -0x4000;
  }
  setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOOMWAIT_e, UPPER_MOVE2_e,
                   m_HIO->mItem.mBoom.m.field_0x18, 0.0f, -1, -1.0f);
  setBlendAtnMoveAnime(m_HIO->mBasic.m.field_0xC);
  dComIfGp_setPlayerStatus0(0, daPyStts0_BOOMERANG_AIM_e);
  ::zm::Dev("dominion rod: aiming (Z)");
  return true;
}

// Each frame of the Z-locked aim. Ends when the rod or its ball is gone.
BOOL daPy_lk_c::procZmCrodMove() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (!zm_crod_out() || a->mItemAcKeep.getActor() == nullptr) {
    return checkNextMode(0);
  }
  if (mpAttnActorLockOn != nullptr) {
    setSpeedAndAngleAtnActor();
  } else {
    setSpeedAndAngleAtn();
  }
  if (!checkNextMode(0)) {
    f32 morf = -1.0f;
    if (std::fabs(mNormalSpeed) < 0.001f) {
      onModeFlg(ModeFlg_00000001);
      if (mDirection != DIR_RIGHT) {
        mDirection = DIR_RIGHT;
        morf = m_HIO->mBasic.m.field_0xC;
      }
    } else {
      offModeFlg(ModeFlg_00000001);
    }
    setBlendAtnMoveAnime(morf);
    setBodyAngleXReadyAnime();
  }
  return true;
}

// The swing while the rod controls a statue (TP procCopyRodSwingInit /
// procCopyRodSwing on TP Link's state: the statue strikes with it, timed by
// TP's swing frame - checkCopyRodSwingModeInit for one frame,
// getBaseAnimeFrame); his pose is WW's forward cut (user's pick)
namespace {
// The swing's hit frames (from, up to) and its cancel frame on TP's swing
// animation, set by procZmCrodSwing_init for the statue's size.
f32 s_crod_hit_from = 0.0f, s_crod_hit_to = 0.0f, s_crod_cancel = 0.0f;
}  // namespace

// Starts the swing: WW's forward cut, TP Link in PROC_COPY_ROD_SWING with
// TP's swing animation for the statue's size, TP's rod capsule.
BOOL daPy_lk_c::procZmCrodSwing_init() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  commonProcInit(daPyProc_ZM_CROD_SWING_e);
  mNormalSpeed = 0.0f;
  current.angle.y = shape_angle.y;
  setSingleMoveAnime(
      ANM_CUTF, m_HIO->mCut.mCutF.m.field_0x4, m_HIO->mCut.mCutF.m.field_0x8,
      m_HIO->mCut.mCutF.m.field_0x2, m_HIO->mCut.mCutF.m.field_0x24);
  voiceStart(0);
  a->mProcID = ::daAlink_c::PROC_COPY_ROD_SWING;
  ::daCstatue_c* statue =
      static_cast<::daCstatue_c*>(a->getCopyRodControllActor());
  if (statue != nullptr && (fopAcM_GetName(statue) != ::fpcNm_CSTATUE_e ||
                            statue->checkNotSmallType())) {
    a->setSingleAnimeParam(::daAlink_c::ANM_COPYROD_SWING_LARGE,
                           &a->mpHIO->mItem.mCopyRod.m.mBigSwingAnm);
    s_crod_hit_from = 13.0f;
    s_crod_hit_to = 21.0f;
    s_crod_cancel = a->mpHIO->mItem.mCopyRod.m.mBigSwingAnm.mCancelFrame;
  } else {
    a->setSingleAnimeParam(::daAlink_c::ANM_COPYROD_SWING,
                           &a->mpHIO->mItem.mCopyRod.m.mSwingAnm);
    s_crod_hit_from = 4.0f;
    s_crod_hit_to = 8.0f;
    s_crod_cancel = a->mpHIO->mItem.mCopyRod.m.mSwingAnm.mCancelFrame;
  }
  a->mProcVar2.field_0x300c = 1;
  a->mProcVar3.field_0x300e = 0;
  // TP setCopyRodModel + procCopyRodSwingInit + cancelLockAt
  // (d_a_alink_copyrod.inc:117-123, 372-374; d_a_alink.cpp:6703-6709)
  a->mAtCps[0].SetAtSpl(::dCcG_At_Spl_UNK_0);
  a->mAtCps[0].SetAtAtp(0);
  a->mAtCps[0].SetAtSe(::dCcD_SE_COPYROD);
  a->mAtCps[0].SetAtHitMark(1);
  a->mAtCps[0].SetAtHitCallback(nullptr);
  a->mAtCps[0].SetAtMtrl(::dCcD_MTRL_NONE);
  a->mAtCps[0].SetR(40.0f);
  a->mAtCps[0].SetAtType(::AT_TYPE_COPY_ROD);
  a->mAtCps[0].OnAtSetBit();
  a->mAtCps[0].OffAtSPrmBit(0x20);
  a->mAtCps[0].OffAtNoHitMark();
  a->mAtCps[0].OnAtNoConHit();
  a->mAtCps[0].ResetAtHit();
  a->mCcStts.SetAtApid(fpcM_ERROR_PROCESS_ID_e);
  ::zm::Dev("dominion rod: swing");
  return true;
}

// Each frame of the swing, on TP's animation frame: the hit window (a shield
// hit recoils, TP's), then the cancel frame and the end.
BOOL daPy_lk_c::procZmCrodSwing() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (!zm_crod_out()) {
    a->mProcID = ::daAlink_c::PROC_WAIT;
    a->mProcVar3.field_0x300e = 0;
    a->mAtCps[0].ResetAtHit();
    return checkNextMode(0);
  }
  daPy_frameCtrl_c* under = &a->mUnderFrameCtrl[0];
  under->updateFrame();
  a->mProcVar2.field_0x300c = 0;
  if (under->checkAnmEnd()) {
    a->mProcID = ::daAlink_c::PROC_WAIT;
    a->mProcVar3.field_0x300e = 0;
    a->mAtCps[0].ResetAtHit();
    return checkNextMode(0);
  }
  if (under->getFrame() > s_crod_cancel && checkNextMode(1)) {
    a->mProcID = ::daAlink_c::PROC_WAIT;
    a->mProcVar3.field_0x300e = 0;
    a->mAtCps[0].ResetAtHit();
    return true;
  }
  if (under->getFrame() >= s_crod_hit_from &&
      under->getFrame() < s_crod_hit_to) {
    if (a->mProcVar3.field_0x300e == 0) {
      a->seStartSwordCut(::Z2SE_AL_COPYROD_SWING);
    }
    a->mProcVar3.field_0x300e = 1;
    // TP changeCutReverseProc shield hit recoil (d_a_alink_copyrod.inc:395,
    // d_a_alink_cut.inc:376)
    if (a->mAtCps[0].ChkAtHit() && a->mAtCps[0].ChkAtShieldHit()) {
      a->mProcID = ::daAlink_c::PROC_WAIT;
      a->mProcVar3.field_0x300e = 0;
      a->mAtCps[0].ResetAtHit();
      return procCutReverse_init(ANM_CUTRER);
    }
  } else {
    a->mProcVar3.field_0x300e = 0;
  }
  return true;
}

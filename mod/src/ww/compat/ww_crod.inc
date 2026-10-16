// TP's Dominion Rod for WW Link (user, 2026-10-16): WW's Wind Waker baton in his (left) hand - the
// Command Melody's nod - while TP's rod logic runs on TP Link's state (d_a_alink_copyrod.inc) and TP's
// light ball (daCrod_c, d_a_crod.cpp) sits at the baton's tip. TP's own rod model is made (TP's ball and
// statues read it: getCopyRodMtx) but not drawn; it is placed so its ball point (l_localRodPos) is the
// baton's tip.

// CROD=x,y,z: the baton's tip on his cl_LhandA joint (WW l_tact_top; live tuning file)
f32 g_zmCrodTip[3] = {38.0f, 7.5f, 12.5f};

namespace {
J3DModel* s_crodBaton = nullptr;  // WW's baton (Link archive takt), made once in the archive heap
const Vec kCrodLocalBall = {81.0f, -12.5f, -12.0f};  // TP d_a_crod.cpp l_localRodPos

// TP's rod placed so its ball point is the baton's tip (his hand's orientation)
void zm_crod_place(daPy_lk_c* b, ::daAlink_c* a) {
    MtxP hand = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
    mDoMtx_stack_c::copy(hand);
    mDoMtx_stack_c::transM(g_zmCrodTip[0] - kCrodLocalBall.x, g_zmCrodTip[1] - kCrodLocalBall.y, g_zmCrodTip[2] - kCrodLocalBall.z);
    a->mHeldItemModel->setBaseTRMtx(mDoMtx_stack_c::get());
    a->mHeldItemModel->calc();
}
}  // namespace

bool zm_crod_out() {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    return a != NULL && a->mEquipItem == ::dItemNo_COPY_ROD_e && a->mHeldItemModel != NULL;
}

// his draw list (ww_body_draw_list): the baton while the rod is out
J3DModel* zm_crod_model(daPy_lk_c* b) {
    (void)b;
    return zm_crod_out() ? s_crodBaton : nullptr;
}

// checkNewItemChange (port rule): TP's Dominion Rod on the pressed button. -1 = not it.
int zm_crod_button(daPy_lk_c* b, u8 btn) {
    if (::dComIfGp_getSelectItem(btn) != ::dItemNo_COPY_ROD_e) return -1;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) return FALSE;
    if (zm_crod_out()) {
        // pressed with the ball on the baton: aim it (WW's boomerang aim; TP setCopyRodReadyAnime's sound)
        if (a->mItemAcKeep.getActor() == NULL) return FALSE;
        a->seStartSwordCut(a->checkCopyRodTopUse() ? ::Z2SE_AL_COPYROD_READY : ::Z2SE_AL_COPYROD_READY_OFF);
        return b->checkAttentionLock() ? b->procZmCrodMove_init() : b->procZmCrodSubject_init();
    }
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) b->deleteEquipItem(TRUE);
    if (s_crodBaton == nullptr) {  // (WW setTactModel's model; its d_a_player_tact.inc is stubbed out here)
        JKRHeap* oldHeap = mDoExt_setCurrentHeap(::mDoExt_getArchiveHeap());
        b->initModel(&s_crodBaton, dRes_INDEX_LINK_BDL_TAKT_e, 0x37221222);
        mDoExt_setCurrentHeap(oldHeap);
    }
    a->current.pos = b->current.pos;
    a->shape_angle = b->shape_angle;
    a->mEquipItem = ::dItemNo_COPY_ROD_e;
    a->setCopyRodModel();  // TP setItemModel: its rod (hit capsule, colour brk) on TP Link
    zm_crod_place(b, a);
    // TP setItemActor: its light ball
    fopAc_ac_c* ball = ::fopAcM_fastCreate(::fpcNm_CROD_e, 0, &a->current.pos, -1, NULL, NULL, -1, NULL, NULL);
    if (ball == NULL) {
        a->deleteEquipItem(FALSE, FALSE);
        ::zm::dev("dominion rod: no light ball");
        return FALSE;
    }
    a->mItemAcKeep.setData(ball);
    a->field_0x2f94 = 2;
    b->mReadyItemBtn = btn;
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    ::zm::dev("dominion rod: out (power {})", a->checkCopyRodTopUse() ? 1 : 0);
    return FALSE;
}

// A "Put away" (via zm_lantern_put_away): the rod and its ball go (TP deleteEquipItem)
bool zm_crod_put_away(daPy_lk_c* b) {
    (void)b;
    if (!zm_crod_out()) return false;
    ::daAlink_getAlinkActorClass()->deleteEquipItem(TRUE, FALSE);
    ::zm::dev("dominion rod: put away");
    return true;
}

// After his execute: TP Link's state follows his, the baton in his hand, TP's rod at its tip
void zm_crod_frame(daPy_lk_c* b) {
    if (!zm_crod_out()) return;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {  // another of his items came out: the rod goes
        a->deleteEquipItem(FALSE, FALSE);
        ::zm::dev("dominion rod: put away for his item {:#x}", int(b->mEquipItem));
        return;
    }
    a->current.pos = b->current.pos;
    a->old.pos = b->old.pos;
    a->shape_angle = b->shape_angle;
    a->current.angle = b->current.angle;
    a->mBodyAngle = b->mBodyAngle;
    if (s_crodBaton != nullptr) {
        s_crodBaton->setBaseTRMtx(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e));
        s_crodBaton->calc();
    }
    zm_crod_place(b, a);
    // TP's root (the throw starts 40 up, 50 ahead of it: d_a_crod.cpp shootInitLocalPos) = his waist; the
    // ball comes back to the baton's tip (TP: getBoomerangCatchPos)
    MtxP waist = b->mpCLModel->getAnmMtx(CL_JNT_WAIST_JNT_e);
    *a->getRootPosP() = cXyz(waist[0][3], waist[1][3], waist[2][3]);
    mDoMtx_multVec(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e), (const Vec*)g_zmCrodTip, &a->field_0x3534);
}

// WW's throw frame of his boomerang throw (port rule in front of throwBoomerang): TP's rod throw
// (throwCopyRod: the ball flies when the rod has its power) with WW's after-throw turn. False: not the rod.
bool zm_crod_throw(daPy_lk_c* b) {
    if (!zm_crod_out()) return false;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    ::daCrod_c* ball = (::daCrod_c*)a->mItemAcKeep.getActor();
    if (ball == NULL) return true;
    // TP checkUpperItemActionCopyRod: its reach, 500 short unless its sight is on something (here: Z-target)
    a->mSearchBallScale = a->getCopyRodBallDisMax();
    if (b->mpAttnActorLockOn == NULL) a->mSearchBallScale -= 500.0f;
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
    if (b->mAcch.ChkGroundHit()) b->procWait_init();
    ::zm::dev("dominion rod: thrown (power {}, reach {:.0f})", a->checkCopyRodTopUse() ? 1 : 0, a->mSearchBallScale);
    return true;
}

// His aim with the rod (WW procBoomerangSubject / procBoomerangMove without the boomerang actor): first
// person unlocked, strafing Z-locked, WW's boomerang ready pose; WW's release check and throw frame then
// throw TP's ball (zm_crod_throw)
BOOL daPy_lk_c::procZmCrodSubject_init() {
    if (mCurProc == daPyProc_ZM_CROD_SUBJECT_e) return false;
    commonProcInit(daPyProc_ZM_CROD_SUBJECT_e);
    mNormalSpeed = 0.0f;
    setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOOMWAIT_e, UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
    setSingleMoveAnime(ANM_ATNRS, 0.0f, 0.0f, -1, m_HIO->mBasic.m.field_0xC);
    dComIfGp_setPlayerStatus0(0, daPyStts0_BOOMERANG_AIM_e);
    current.angle.y = shape_angle.y;
    ::zm::dev("dominion rod: aiming");
    return true;
}

BOOL daPy_lk_c::procZmCrodSubject() {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (!zm_crod_out() || a->mItemAcKeep.getActor() == NULL) return checkNextMode(0);
    if (checkBoomerangReadyAnime()) dComIfGp_setDoStatus(dActStts_RETURN_e);
    setShapeAngleToAtnActor();
    if (checkAttentionLock()) setSpeedAndAngleAtn();
    if (checkNextMode(0) == 0) {
        if (setBodyAngleToCamera()) {
            cXyz sight;
            checkSightLine(a->getCopyRodBallDisMax(), &sight);
            mSightPacket.setPos(&sight);
            mSightPacket.onDrawFlg();
        }
    } else {
        mSightPacket.offDrawFlg();
    }
    return true;
}

BOOL daPy_lk_c::procZmCrodMove_init() {
    if (mCurProc == daPyProc_ZM_CROD_MOVE_e) return false;
    commonProcInit(daPyProc_ZM_CROD_MOVE_e);
    if (mDirection == DIR_LEFT) {
        current.angle.y = shape_angle.y + 0x4000;
    } else {
        mDirection = DIR_RIGHT;
        current.angle.y = shape_angle.y + -0x4000;
    }
    setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOOMWAIT_e, UPPER_MOVE2_e, m_HIO->mItem.mBoom.m.field_0x18, 0.0f, -1, -1.0f);
    setBlendAtnMoveAnime(m_HIO->mBasic.m.field_0xC);
    dComIfGp_setPlayerStatus0(0, daPyStts0_BOOMERANG_AIM_e);
    ::zm::dev("dominion rod: aiming (Z)");
    return true;
}

BOOL daPy_lk_c::procZmCrodMove() {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (!zm_crod_out() || a->mItemAcKeep.getActor() == NULL) return checkNextMode(0);
    if (mpAttnActorLockOn != NULL) {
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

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
    if (zm_crod_out()) return FALSE;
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
}

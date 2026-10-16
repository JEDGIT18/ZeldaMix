// TP's Ball and Chain for WW Link (user, 2026-10-16): WW Link the whole time, TP's ball and chain (TP
// Link's own code, d_a_alink_ironball.inc - no actor) and rules, TP's models toon-lit, WW poses picked
// against TP Link's (hold grabwaitb, swing ropethrowwait, throw ropethrow, pull back walkpull).
// Included in player_tu.cpp after the player code, inside namespace ww.
//
// TP Link's ball state lives on daAlink (setIronBallModel: mHeldItemModel = the ball, mpHookChain the
// chain, mIronBallChainPos/Angle, mItemVar0.field_0x3018 = its state: 0 held, 1-2 wound up / whirling,
// 3-6 thrown, 7 coming back, 8 back) and is updated by setIronBallPos (ball + chain physics). That
// reads TP Link's model joints - 9 / 14 his hands, 10 / 15 his left / right item joints - which don't
// move while WW Link plays: before each update WW Link's hands are written into them, so that TP's
// own offsets on them (the chain's grip on joint 15, the held ball on joint 10) land on his hands.

namespace {
bool s_ibTrig = false;  // his Ball and Chain button pressed this frame
// TP's own local frames on its item joints (setIronBallPos): grip on joint 15, held ball on joint 10
void zm_ib_local15(Mtx m) {
    mDoMtx_stack_c::transS(-1.0f, -6.0f, -3.6f);
    mDoMtx_stack_c::XYZrotM(cM_deg2s(150.0f), cM_deg2s(-81.0f), cM_deg2s(111.0f));
    MTXCopy(mDoMtx_stack_c::get(), m);
}
void zm_ib_local10(Mtx m) {
    mDoMtx_stack_c::transS(-35.3f, -9.5f, -16.0f);
    mDoMtx_stack_c::XYZrotM(cM_deg2s(61.5f), cM_deg2s(-2.5f), cM_deg2s(50.3f));
    MTXCopy(mDoMtx_stack_c::get(), m);
}
}  // namespace

// Where the chain leaves his grip and where the held ball's chain starts: dev tuning lines
// IBGRIP=x,y,z,rx,ry,rz (on cl_RhandA) and IBHOLD=x,y,z,rx,ry,rz (between his hands, his facing)
f32 g_zmIbGrip[6] = {6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
f32 g_zmIbHold[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

bool zm_ironball_out() {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    return a != NULL && a->mEquipItem == ::dItemNo_IRONBALL_e && a->mHeldItemModel != NULL;
}

namespace {
// TP's ball model shaded like his HD models (TP reloads it into TP Link's item heap at each take-out;
// the few KB of copies go in the archive heap, which outlives it)
void zm_ironball_toon(daPy_lk_c* b, ::daAlink_c* a) {
    J3DModelData* d = a->mHeldItemModel->getModelData();
    const int n = zm_toon_model_data(b, d, ::mDoExt_getArchiveHeap());
    ::zm::dev("ironball: TP ball toon-shaded ({} of {} materials)", n, d->getMaterialNum());
}
}  // namespace

// checkNewItemChange (port rule): TP's Ball and Chain on the pressed button. -1 = not it.
int zm_ironball_button(daPy_lk_c* b, u8 btn) {
    if (::dComIfGp_getSelectItem(btn) != ::dItemNo_IRONBALL_e) return -1;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) return FALSE;
    if (zm_ironball_out()) {
        s_ibTrig = true;
        return FALSE;
    }
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) b->deleteEquipItem(TRUE);
    a->current.pos = b->current.pos;
    a->shape_angle = b->shape_angle;
    a->mEquipItem = ::dItemNo_IRONBALL_e;
    a->setIronBallModel();  // TP: its ball, chain and state on TP Link
    zm_ironball_toon(b, a);
    b->mReadyItemBtn = btn;
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    ::zm::dev("ironball: out");
    return FALSE;
}

// A "Put away" (via zm_lantern_put_away): the ball goes
bool zm_ironball_put_away(daPy_lk_c* b) {
    if (!zm_ironball_out()) return false;
    ::daAlink_getAlinkActorClass()->deleteEquipItem(TRUE, FALSE);
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
    ::zm::dev("ironball: put away");
    return true;
}

// TP's joints from his hands, then TP's ball and chain update (after his execute)
void zm_ironball_frame(daPy_lk_c* b) {
    s_ibTrig = false;
    if (!zm_ironball_out()) return;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    a->current.pos = b->current.pos;
    a->old.pos = b->old.pos;
    a->shape_angle = b->shape_angle;
    a->current.angle = b->current.angle;
    a->mBodyAngle = b->mBodyAngle;
    J3DModel* tp = a->mpLinkModel;
    J3DModel* ww = b->mpCLModel;
    tp->setAnmMtx(9, ww->getAnmMtx(CL_JNT_CL_LHANDA_e));
    tp->setAnmMtx(14, ww->getAnmMtx(CL_JNT_CL_RHANDA_e));
    Mtx local, inv, m;
    // joint 15 = grip * inverse(TP's grip offset): TP's offset on it then gives his grip
    mDoMtx_stack_c::copy(ww->getAnmMtx(CL_JNT_CL_RHANDA_e));
    mDoMtx_stack_c::transM(g_zmIbGrip[0], g_zmIbGrip[1], g_zmIbGrip[2]);
    mDoMtx_stack_c::XYZrotM(s16(g_zmIbGrip[3]), s16(g_zmIbGrip[4]), s16(g_zmIbGrip[5]));
    MTXCopy(mDoMtx_stack_c::get(), m);
    zm_ib_local15(local);
    MTXInverse(local, inv);
    MTXConcat(m, inv, m);
    tp->setAnmMtx(15, m);
    // joint 10 = held spot (between his hands - his heavy-carry pose holds it overhead -, his facing) *
    // inverse(TP's held offset)
    const MtxP lh = ww->getAnmMtx(CL_JNT_CL_LHANDA_e), rh = ww->getAnmMtx(CL_JNT_CL_RHANDA_e);
    mDoMtx_stack_c::transS((lh[0][3] + rh[0][3]) * 0.5f, (lh[1][3] + rh[1][3]) * 0.5f, (lh[2][3] + rh[2][3]) * 0.5f);
    mDoMtx_stack_c::YrotM(b->shape_angle.y);
    mDoMtx_stack_c::transM(g_zmIbHold[0], g_zmIbHold[1], g_zmIbHold[2]);
    mDoMtx_stack_c::XYZrotM(s16(g_zmIbHold[3]), s16(g_zmIbHold[4]), s16(g_zmIbHold[5]));
    MTXCopy(mDoMtx_stack_c::get(), m);
    zm_ib_local10(local);
    MTXInverse(local, inv);
    MTXConcat(m, inv, m);
    tp->setAnmMtx(10, m);
    a->setIronBallPos();
    a->modelCalc(a->mHeldItemModel);  // (TP: before its draw)
    // his hold pose (user's pick: WW's heavy carry)
    if (a->mItemVar0.field_0x3018 == 0 && !b->checkUpperAnime(dRes_INDEX_LKANM_BCK_GRABWAITB_e)) {
        b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_GRABWAITB_e, daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
    }
}

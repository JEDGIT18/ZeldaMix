// TP's Fishing Rod for WW Link (user, 2026-10-16): WW Link the whole time, TP's rod actor (MG_ROD,
// d_a_mg_rod.cpp) and TP's rules, TP's rod toon-lit, WW poses picked against TP Link's (hold waittakt,
// cast ropethrowwait > ropethrow, wait salvrwait, reel walkpull; hold changed to waitboko by the user). Included in player_tu.cpp after the
// player code, inside namespace ww.
//
// TP Link's rod is a TP actor he holds (daAlink_c::setGroundFishingRodActor: fopAcM_create(MG_ROD,
// 0xFFFF011D, &mLeftHandPos) + initFishingRodHand, kept in mItemAcKeep, mEquipItem = the rod). The rod
// does the fishing itself - it reads the pad, places itself on TP Link's right-hand item joint
// (getRightItemMatrix) facing getFishingRodAngleY, and talks to TP Link through flags: it starts the
// cast when TP Link allows it (RFLG0_FISHINGROD_USE_ACCEPT) and the stick goes down or the item
// button is pressed (RFLG0_FISHINGROD_USE_START), then sets FLG2_FISHING_CAST_WAIT (startFishingCastWait),
// which TP Link answers with procFishingCast. That state stays on daAlink and is driven from here.

namespace {
bool s_rodUseStart = false;  // his rod button pressed this frame (TP: checkItemAction with the rod)
int s_rodNoActor = 0;         // frames the asked-for rod actor hasn't shown up
}  // namespace

// (the rod actor is made a few frames after setGroundFishingRodActor asks for it: its id counts)
bool zm_rod_out() {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    return a != NULL && ::daAlink_c::checkFishingRodItem(a->mEquipItem) && a->mItemAcKeep.getID() != ::fpcM_ERROR_PROCESS_ID_e;
}

// the rod actor itself, once made
fopAc_ac_c* zm_rod_actor() {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    return zm_rod_out() ? a->mItemAcKeep.getActor() : NULL;
}

// TP's lantern or rod in his hand (no WW item): WW's "Put away" is offered for them too
bool zm_tp_item_in_hand(daPy_lk_c* b) { return zm_lantern_in_hand(b) || zm_rod_out(); }

// checkNewItemChange (port rule): TP's rod on the pressed button. -1 = not the rod. Out of deep water
// only (TP: mWaterY - pos.y > 70 refuses it); pressed again with it in his hand, TP's rod casts.
int zm_rod_button(daPy_lk_c* b, u8 btn) {
    const u8 item = ::dComIfGp_getSelectItem(btn);
    if (!::daAlink_c::checkFishingRodItem(item)) return -1;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) return FALSE;
    if (zm_rod_out()) {
        s_rodUseStart = true;
        return FALSE;
    }
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) b->deleteEquipItem(TRUE);
    a->mEquipItem = item;
    a->mItemAcKeep.clearData();
    a->current.pos = b->current.pos;
    a->shape_angle = b->shape_angle;
    a->setGroundFishingRodActor();  // TP: the rod actor at his hand, TP's rod hand state
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    b->mReadyItemBtn = btn;
    ::zm::dev("rod: out (item {:#x}, actor id {:#x})", int(item), u32(a->mItemAcKeep.getID()));
    return FALSE;
}

// A "Put away" (port rule via zm_lantern_put_away): the rod goes first
bool zm_rod_put_away(daPy_lk_c* b) {
    if (!zm_rod_out()) return false;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (fopAc_ac_c* rod = a->mItemAcKeep.getActor()) ::fopAcM_delete(rod);
    a->mItemAcKeep.clearData();
    a->mEquipItem = ::dItemNo_NONE_e;
    a->offNoResetFlg2(::daPy_py_c::FLG2_FISHING_CAST_WAIT);
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    ::zm::dev("rod: put away");
    return true;
}

// Where TP's rod sits on his right hand (TP: its right-hand item joint): dev tuning file line
// ROD=x,y,z,rx,ry,rz (offset along cl_RhandA, then turn)
f32 g_zmRodMount[6] = {6.0f, 0.0f, 0.0f, 0.0f, -3000.0f, -20000.0f};  // in his fist, upright, tipped out to his side (TP Link's hold)

// TP's item joints for TP code while he holds the rod (daAlink getRight/LeftItemMatrix, hooked):
// his hands
bool zm_rod_item_mtx(daPy_lk_c* b, bool right, Mtx out) {
    if (!zm_rod_out()) return false;
    mDoMtx_stack_c::copy(b->mpCLModel->getAnmMtx(right ? CL_JNT_CL_RHANDA_e : CL_JNT_CL_LHANDA_e));
    if (right) {
        mDoMtx_stack_c::transM(g_zmRodMount[0], g_zmRodMount[1], g_zmRodMount[2]);
        mDoMtx_stack_c::XYZrotM(s16(g_zmRodMount[3]), s16(g_zmRodMount[4]), s16(g_zmRodMount[5]));
    }
    MTXCopy(mDoMtx_stack_c::get(), out);
    return true;
}

// After his execute: TP's rod state from his body and buttons
void zm_rod_frame(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    const bool useStart = s_rodUseStart;
    s_rodUseStart = false;
    if (a == NULL) return;
    // TP's reset flags are cleared by TP's own execute, which doesn't run for him: set or cleared here
    a->offResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_START);
    a->offResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_ACCEPT);
    // the rod went away by itself (or was never made)
    // TP Link's actor keeps look their actor up in TP's execute (daPy_actorKeep_c::setActor), which
    // doesn't run for him
    // (setActor drops the id when the search fails - so while it is still being made too: looked up here)
    if (zm_rod_out()) {
        if (fopAc_ac_c* rod = ::fopAcM_SearchByID(a->mItemAcKeep.getID())) a->mItemAcKeep.setData(rod);
    }
    // (its create request waits in TP's queue a frame or more first: 2 s grace)
    if (zm_rod_out() && a->mItemAcKeep.getActor() == NULL) {
        if (++s_rodNoActor > 60) {
            ::zm::dev("rod: its actor never came (id {:#x})", u32(a->mItemAcKeep.getID()));
            a->mItemAcKeep.clearData();
        }
    } else {
        s_rodNoActor = 0;
    }
    if (!zm_rod_out()) {
        if (::daAlink_c::checkFishingRodItem(a->mEquipItem)) {
            a->mEquipItem = ::dItemNo_NONE_e;
            b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
            ::zm::dev("rod: gone");
        }
        return;
    }
    // TP checkItemAction / checkNextAction: casting allowed on the ground, not in deep water
    if (b->mAcch.ChkGroundHit() && !(b->mWaterY - b->current.pos.y > 70.0f)) {
        a->onResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_ACCEPT);
        if (useStart) a->onResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_START);
    }
    // the rod's facing (getFishingRodAngleY = shape_angle.y + mBodyAngle.y) and its hold pose
    a->mBodyAngle.y = 0;
    // held as he carries a Boko stick (user: TP Link holds the rod upright at his chest): standing,
    // walking and running versions as TP swaps WALKFISHR / DASHFISHR by speed
    const f32 speed = std::fabs(b->mNormalSpeed);
    const u16 hold = speed < 1.0f ? dRes_INDEX_LKANM_BCK_WAITBOKO_e
                   : speed < 12.0f ? dRes_INDEX_LKANM_BCK_WALKBOKO_e : dRes_INDEX_LKANM_BCK_DASHBOKO_e;
    if (!b->checkUpperAnime(hold)) {
        b->setActAnimeUpper(hold, daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
    }
    b->mRightHandIdx = HANDS_JNT_CL_RHANDC_e;  // a closed grip around the rod
}

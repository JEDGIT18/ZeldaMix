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
int s_castPhase = 0;          // his cast swing: 0 holding out, 1 wind-up, 2 throw
int s_castFrame = 0;          // frames into the swing (TP: the cast animation's frame)
bool s_castStopped = false;   // the rod stopped TP's cast animation since his last swing
u8 s_rodItem = 0xFF;          // the rod item he holds (an event run by TP Link may put it away)
char s_castWhy[96] = "";      // dev: the rod's cancel checks last frame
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

// Bobber rod (MG_ROD_KIND_UKI) actively hooking or showing off a catch (never Hena's lure rod)
bool zm_rod_is_uki_catching(const ::dmg_rod_class* rod) {
    return rod != NULL && rod->kind == ::MG_ROD_KIND_UKI && (rod->action == ::ACTION_UKI_HIT || rod->action == ::ACTION_UKI_CATCH);
}

// TP's lantern or rod in his hand (no WW item): WW's "Put away" is offered for them too
bool zm_tp_item_in_hand(daPy_lk_c* b) { return zm_lantern_in_hand(b) || zm_rod_out() || zm_ironball_out() || zm_crod_out(); }

// TP's rod segments (TP Link's archive Alink: ROD_UKIA/B/C, 40-42 - the rod actor builds the float
// rod from them) shaded like his HD models (user: toon-lit), once; TP's archive keeps them all game,
// so the copies go in its heap. The line, float, hook and bait stay TP's.
void zm_rod_toon(daPy_lk_c* b) {
    static J3DModelData* s_done[3] = {};
    for (int i = 0; i < 3; i++) {
        J3DModelData* d = (J3DModelData*)::dComIfG_getObjectRes("Alink", 40 + i);
        if (d == NULL || d == s_done[i]) continue;
        const int n = zm_toon_model_data(b, d, ::mDoExt_getArchiveHeap(), zm_gear_band(false));
        ::zm::dev("rod: TP rod part {} toon-shaded ({} of {} materials)", 40 + i, n, d->getMaterialNum());
        s_done[i] = d;
    }
}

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
    zm_tp_item_clear(a, item);
    a->mEquipItem = item;
    a->mItemAcKeep.clearData();
    a->current.pos = b->current.pos;
    a->shape_angle = b->shape_angle;
    zm_rod_toon(b);
    a->setGroundFishingRodActor();  // TP: the rod actor at his hand, TP's rod hand state
    b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
    b->mReadyItemBtn = btn;
    ::zm::dev("rod: out (item {:#x}, actor id {:#x})", int(item), u32(a->mItemAcKeep.getID()));
    return FALSE;
}

// A "Put away" (port rule via zm_lantern_put_away): the rod goes first
bool zm_rod_put_away(daPy_lk_c* b) {
    if (!zm_rod_out()) return false;
    if (::dComIfGp_event_runCheck() || zm_rod_is_uki_catching((::dmg_rod_class*)zm_rod_actor())) return false;
    s_rodItem = 0xFF;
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
f32 g_zmRodMount[6] = {4.0f, 0.0f, 0.0f, 0.0f, 0.0f, -20000.0f};  // in his fist, upright (user: perfect)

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
    {  // dev: rod state changes
        static u32 s_last = 0xFFFFFFFF;
        const u32 st = (u32(a->mEquipItem) << 16) | (a->mItemAcKeep.getID() == ::fpcM_ERROR_PROCESS_ID_e ? 0u : 0x100u) |
                       (a->mItemAcKeep.getActor() ? 1u : 0u);
        if (st != s_last) {
            ::zm::dev("rod state: TP equip {:#x} id {:#x} actor {} upper anim {:#x}", int(a->mEquipItem), u32(a->mItemAcKeep.getID()),
                a->mItemAcKeep.getActor() ? "yes" : "no", int(b->m_anm_heap_upper[daPy_lk_c::UPPER_MOVE2_e].mIdx));
            s_last = st;
        }
    }
    // TP's reset flags are cleared by TP's own execute, which doesn't run for him: set or cleared here
    a->offResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_START);
    a->offResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_ACCEPT);
    // a TP event (the fish caught: TP Link runs it) put his rod away: back in his hand afterwards, as
    // TP Link holds it after the catch
    if (!zm_rod_out() && s_rodItem != 0xFF && !::dComIfGp_event_runCheck() && b->mEquipItem == daPy_lk_c::daPyItem_NONE_e &&
        a->mEquipItem == ::dItemNo_NONE_e && ::daAlink_c::checkFishingRodItem(::dComIfGp_getSelectItem(b->mReadyItemBtn))) {
        a->mEquipItem = ::dComIfGp_getSelectItem(b->mReadyItemBtn);
        a->mItemAcKeep.clearData();
        a->current.pos = b->current.pos;
        a->shape_angle = b->shape_angle;
        a->setGroundFishingRodActor();
        ::zm::dev("rod: back in his hand after the event");
    }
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
    if (zm_rod_out()) s_rodItem = a->mEquipItem;
    if (!zm_rod_out()) {
        if (s_rodItem != 0xFF && ::dComIfGp_event_runCheck()) return;  // held for after the event
        if (s_rodItem != 0xFF || ::daAlink_c::checkFishingRodItem(a->mEquipItem)) {
            s_rodItem = 0xFF;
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
    if (b->mCurProc == daPy_lk_c::daPyProc_ZM_FISH_CAST_e) return;  // the cast proc poses him
    // the rod asks for the cast (startFishingCastWait): TP Link answers with procFishingCast
    if (a->checkNoResetFlg2(::daPy_py_c::FLG2_FISHING_CAST_WAIT) && b->mAcch.ChkGroundHit()) {
        b->procZmFishCast_init();
        return;
    }
    const f32 speed = std::fabs(b->mNormalSpeed);
    const u16 hold = speed < 1.0f ? dRes_INDEX_LKANM_BCK_WAITBOKO_e
                   : speed < 12.0f ? dRes_INDEX_LKANM_BCK_WALKBOKO_e : dRes_INDEX_LKANM_BCK_DASHBOKO_e;
    if (!b->checkUpperAnime(hold)) {
        b->setActAnimeUpper(hold, daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
    }
    b->mRightHandIdx = HANDS_JNT_CL_RHANDC_e;  // a closed grip around the rod
}

// TP's fishing cast (procFishingCastInit / procFishingCast): he stands (turning with the stick) holding
// the rod out while the rod's cast wait lasts (FLG2_FISHING_CAST_WAIT). TP Link plays its cast
// animation (WAITFISHR) whenever the rod lets it run (fishingCastWaitAnimeStart: mProcVar3.field_0x300e
// = 0) and the rod stops it when the animation is back at frame 0 (fishingCastWaitAnimeStop, checked
// against getFishingReelFrame = mUpperFrameCtrl[2]). His swing (user's picks): the Grappling Hook's
// wind-up (ropethrowwait) then its throw (ropethrow), then held out over the water (salvrwait); TP
// Link's frame is reported as 0 except while he swings.
namespace {
void zm_cast_swing_start(daPy_lk_c* b) {
    s_castPhase = 1;
    s_castFrame = 0;
    b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_ROPETHROWWAIT_e, daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 3.0f);
    ::zm::dev("rod: cast swing");
}
}  // namespace

BOOL daPy_lk_c::procZmFishCast_init() {
    commonProcInit(daPyProc_ZM_FISH_CAST_e);
    mNormalSpeed = 0.0f;
    current.angle.y = shape_angle.y;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    a->mProcID = ::daAlink_c::PROC_FISHING_CAST;
    a->mProcVar3.field_0x300e = 0;  // TP: the cast animation runs from the start
    s_castStopped = false;
    zm_cast_swing_start(this);
    ::zm::dev("rod: cast wait");
    return TRUE;
}

BOOL daPy_lk_c::procZmFishCast() {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    mNormalSpeed = 0.0f;
    if (a == NULL || !zm_rod_out() || !a->checkNoResetFlg2(::daPy_py_c::FLG2_FISHING_CAST_WAIT)) {
        if (a != NULL && a->mProcID == ::daAlink_c::PROC_FISHING_CAST) a->mProcID = ::daAlink_c::PROC_WAIT;
        s_castPhase = 0;
        ::zm::dev("rod: cast wait over (last frame: {})", s_castWhy);
        return checkNextMode(0);
    }
    a->mProcID = ::daAlink_c::PROC_FISHING_CAST;
    if (dmg_rod_class* rod = (dmg_rod_class*)zm_rod_actor()) {  // dev: the rod's cancel checks (uki_standby)
        ::dBgS_LinChk lin;
        lin.SetRope();
        cXyz from = a->current.pos, to = rod->rod_tip_pos;
        from.y += 100.0f;
        to.y += 30.0f;
        lin.Set(&from, &to, &rod->actor);
        std::snprintf(s_castWhy, sizeof(s_castWhy), "t0 %d A %d stts %d co %d event %d bg %d deep %d 102e %d", int(rod->timers[0]),
            mDoCPd_c::getTrigA(PAD_1) ? 1 : 0, ::dComIfGp_checkPlayerStatus0(0, 0x100000) ? 1 : 0, rod->ccSph.ChkCoHit() ? 1 : 0,
            ::dComIfGp_event_runCheck() ? 1 : 0, ::dComIfG_Bgsp().LineCross(&lin) ? 1 : 0,
            (rod->is_hook_in_water == 0 && a->current.pos.y - rod->actor.current.pos.y > 350.0f) ? 1 : 0, int(rod->field_0x102e));
    }
    if (dmg_rod_class* rod = (dmg_rod_class*)zm_rod_actor()) {  // dev: what the rod sees while he waits
        static int s_t = 0;
        if ((s_t++ % 6) == 0) {
            // uki_rod_bg_check: BG between TP Link's chest (pos + 100) and the rod tip (+30) ends the wait
            ::dBgS_LinChk lin;
            lin.SetRope();
            cXyz from = a->current.pos, to = rod->rod_tip_pos;
            from.y += 100.0f;
            to.y += 30.0f;
            lin.Set(&from, &to, &rod->actor);
            const bool bg = ::dComIfG_Bgsp().LineCross(&lin);
            ::zm::dev("rod wait: action {} cam {} bg {} stts 100000 {} t0 {} hook in water {} co hit {} 102e {} hook ({:.0f},{:.0f},{:.0f}) tip ({:.0f},{:.0f},{:.0f})",
                int(rod->action), int(rod->play_cam_mode), bg ? 1 : 0, ::dComIfGp_checkPlayerStatus0(0, 0x100000) ? 1 : 0,
                int(rod->timers[0]), int(rod->is_hook_in_water), rod->ccSph.ChkCoHit() ? 1 : 0,
                int(rod->field_0x102e), rod->hook_pos.x, rod->hook_pos.y, rod->hook_pos.z, rod->rod_tip_pos.x,
                rod->rod_tip_pos.y, rod->rod_tip_pos.z);
        }
    }
    // TP: he turns toward the stick while waiting (checkInputOnR: turn rate from TP's move HIO)
    if (mStickDistance > 0.05f) {
        cLib_addCalcAngleS(&shape_angle.y, m34E8, a->mpHIO->mMove.m.mTurnAngleRate, a->mpHIO->mMove.m.mMaxTurnAngle,
                           a->mpHIO->mMove.m.mMinTurnAngle);
        current.angle.y = shape_angle.y;
    }
    // a fish took the bait (TP: the bait is used up, the rod back to the plain rod)
    if (a->mEndResetFlg0 & ::daPy_py_c::ERFLG0_FISHING_HIT) {
        a->mEndResetFlg0 &= ~u32(::daPy_py_c::ERFLG0_FISHING_HIT);
        if (a->mItemMode != 0xFF) {
            a->mItemMode = 0xFF;
            ::dComIfGs_setBaitItem(0xFF);
            a->mEquipItem = (a->mEquipItem == ::dItemNo_JEWEL_WORM_ROD_e || a->mEquipItem == ::dItemNo_JEWEL_BEE_ROD_e)
                                ? ::dItemNo_JEWEL_ROD_e : ::dItemNo_FISHING_ROD_1_e;
        }
        ::zm::dev("rod: a fish bit");
    }
    // the swing whenever the rod lets TP's cast animation run
    // (the rod starts it again as its camera settles and stops it once back at frame 0: a new swing
    // only after a stop)
    if (a->mProcVar3.field_0x300e != 0) s_castStopped = true;
    if (s_castPhase == 0 && a->mProcVar3.field_0x300e == 0 && s_castStopped) {
        s_castStopped = false;
        zm_cast_swing_start(this);
    }
    // lab: ZM_DEV_FISHBITE=1 deterministically triggers a bobber fish bite 0.5 s after the hook hits water
    static const bool s_devBite = [] { const char* v = std::getenv("ZM_DEV_FISHBITE"); return v && *v == '1'; }();
    if (s_devBite) {
        static int s_biteWait = 0;
        dmg_rod_class* rod = (dmg_rod_class*)zm_rod_actor();
        if (rod != NULL && rod->kind == ::MG_ROD_KIND_UKI && rod->action == ::ACTION_UKI_STANDBY && rod->is_hook_in_water != 0) {
            if (rod->field_0x10a5 == 0 && ++s_biteWait >= 15) {
                auto findFish = [](void* ac, void*) -> void* {
                    return ::fopAcM_GetName(static_cast<fopAc_ac_c*>(ac)) == ::fpcNm_MG_FISH_e ? ac : nullptr;
                };
                if (::mg_fish_class* fish = static_cast<::mg_fish_class*>(::fopAcIt_Judge(findFish, nullptr))) {
                    fish->actor.current.pos = rod->hook_pos;
                    rod->mg_fish_id = ::fopAcM_GetID(&fish->actor);
                    rod->timers[2] = 0;
                    rod->field_0x10a5 = 45;
                    s_biteWait = 0;
                    ::zm::dev("lab: ZM_DEV_FISHBITE forced bobber bite (fish id {:#x})", u32(rod->mg_fish_id));
                }
            }
        } else {
            s_biteWait = 0;
        }
    }
    if (s_castPhase != 0) {
        s_castFrame++;
        auto& fc = mFrameCtrlUpper[UPPER_MOVE2_e];
        if (s_castPhase == 1 && s_castFrame >= 12) {  // wound up: throw
            s_castPhase = 2;
            setActAnimeUpper(dRes_INDEX_LKANM_BCK_ROPETHROW_e, UPPER_MOVE2_e, 1.0f, 0.0f, -1, 3.0f);
        } else if (s_castPhase == 2 && fc.getRate() < 0.01f) {  // thrown: holding it out
            s_castPhase = 0;
            setActAnimeUpper(dRes_INDEX_LKANM_BCK_SALVRWAIT_e, UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
        }
    } else {
        // a fish on the line, hauled up (the rod's hit / catch; TP lifts the rod overhead: user's pick holdup), else held out
        dmg_rod_class* rod = (dmg_rod_class*)zm_rod_actor();
        const bool pulling = zm_rod_is_uki_catching(rod);
        const u16 pose = pulling ? dRes_INDEX_LKANM_BCK_HOLDUP_e : dRes_INDEX_LKANM_BCK_SALVRWAIT_e;
        if (!checkUpperAnime(pose)) {
            setActAnimeUpper(pose, UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
            if (pulling) ::zm::dev("rod: pulling a fish in");
        }
    }
    a->mUpperFrameCtrl[2].setFrame(s_castPhase != 0 ? f32(s_castFrame) : 0.0f);
    return TRUE;
}

// TP's fish-caught event (d_a_mg_rod.cpp ACTION_UKI_CATCH: potential event -> ww_puppet.inc): hold
// the fishing rod up in WW Link's hand while showing off the catch (R19). False: not catching a fish.
bool zm_puppet_rod(daPy_lk_c* b, int tpProc, int& puppetAnm) {
    (void)tpProc;
    static bool s_on = false;
    dmg_rod_class* rod = (dmg_rod_class*)zm_rod_actor();
    if (!zm_rod_is_uki_catching(rod)) {
        if (s_on) {
            s_on = false;
            if (!zm_rod_out()) b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
        }
        return false;
    }
    s_on = true;
    b->m34C2 = 0;
    if (puppetAnm != daPy_lk_c::ANM_WAITS) {
        b->setSingleMoveAnime(daPy_lk_c::ANM_WAITS, 1.0f, 0.0f, -1, 5.0f);
        puppetAnm = daPy_lk_c::ANM_WAITS;
        ::zm::dev("event: WW fish-caught holdup (rod action {})", int(rod->action));
    }
    if (!b->checkUpperAnime(dRes_INDEX_LKANM_BCK_HOLDUP_e)) {
        b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_HOLDUP_e, daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
    }
    b->mRightHandIdx = HANDS_JNT_CL_RHANDC_e;
    return true;
}

// dev: holds one full-body animation, frozen (ZM_DEV_ANIMFULL pose comparisons, ww_body.inc)
BOOL daPy_lk_c::procZmDevPose_init(int anm) {
    commonProcInit(daPyProc_ZM_DEV_POSE_e);
    mNormalSpeed = 0.0f;
    static const f32 s_frame = [] { const char* v = std::getenv("ZM_DEV_ANIMFRAME"); return v ? f32(std::atof(v)) : 6.0f; }();
    setSingleMoveAnime(daPy_ANM(anm), s_frame < 0.0f ? 1.0f : 0.0f, s_frame < 0.0f ? 0.0f : s_frame, -1, 0.0f);  // (< 0: played)
    return TRUE;
}

BOOL daPy_lk_c::procZmDevPose() {
    mNormalSpeed = 0.0f;
    // ZM_DEV_ANIMYAW=deg: faces the camera turned by deg (front / side views of the pose)
    static const char* s_yaw = std::getenv("ZM_DEV_ANIMYAW");
    if (s_yaw != nullptr) {
        if (camera_class* cam = (camera_class*)::dComIfGp_getCamera(0)) {
            shape_angle.y = current.angle.y = s16(::fopCamM_GetAngleY(cam) + 0x8000 + s16(f32(std::atof(s_yaw)) * 182.044f));
        }
    }
    return TRUE;
}

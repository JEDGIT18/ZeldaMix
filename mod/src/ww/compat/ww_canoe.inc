// TP's canoe "Get on" for WW Link (FIXES 2026-11-22, main D56). The ride itself is TP's (hooks.cpp hand-off
// "canoe", TP Link drawn); WW Link only needs TP's way in, with TP's rule and prompt:
//  - on foot (TP setDoStatus d_a_alink.cpp:10574): attention entry of type ETC on the canoe -> BUTTON_STATUS_GET_ON;
//    A (checkNextAction :11617) -> procSmallJumpInit(1): TP's hop toward the canoe, then TP's fall lands him in it
//    (checkCanoeJumpRide -> procCanoeJumpRideInit);
//  - swimming at the surface (d_a_alink_swim.inc:325: attention ETC on the canoe, FLG0_SWIM_UP) -> "Get on";
//    A -> procCanoeRideInit (climbs in).
// TP's own code runs from that frame (hand-off "canoe": zm_canoe_boarding keeps it through the hop, before
// checkCanoeRide() holds); a hop that misses the canoe ends back with WW Link when TP Link stands again.

namespace {
bool s_cnBoarding = false;        // TP's hop / climb into the canoe started, not riding yet
int s_cnFrames = 0;
fopAc_ac_c* s_cnStart = nullptr;  // A pressed this frame at this canoe: TP's get-on starts after his pose went to TP Link
bool s_cnSwim = false;
}  // namespace

bool zm_canoe_boarding(::daAlink_c* a) {
    if (!s_cnBoarding || a == NULL) return false;
    if (a->checkCanoeRide()) {  // in: the ride's own hand-off from now on
        s_cnBoarding = false;
        return false;
    }
    // (the hop: PROC_SMALL_JUMP, then TP's fall / landing; missing the canoe ends in TP's wait or move)
    const int p = a->mProcID;
    if (++s_cnFrames > 8 && p != ::daAlink_c::PROC_SMALL_JUMP && p != ::daAlink_c::PROC_FALL && p != ::daAlink_c::PROC_LAND &&
        p != ::daAlink_c::PROC_CANOE_RIDE && p != ::daAlink_c::PROC_CANOE_JUMP_RIDE) {
        s_cnBoarding = false;
        ::zm::dev("canoe: hop over without the canoe (TP proc {:#x}) - WW Link again", p);
        return false;
    }
    return true;
}

// checkNextActionFromButton (on foot) and his swim procs (port rules): TP's "Get on" by a canoe; A gets on.
bool zm_canoe_check(daPy_lk_c* b) {
    if (b->mpAttnEntryA == NULL || b->mpAttnActorA == NULL || b->mpAttnActorLockOn != NULL) return false;
    if (b->mpAttnEntryA->mType != ::fopAc_attn_ETC_e || fopAcM_GetName(b->mpAttnActorA) != ::fpcNm_CANOE_e) return false;
    const bool swim = b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM);
    if (!swim && !b->mAcch.ChkGroundHit()) return false;
    ::dComIfGp_setDoStatus(::BUTTON_STATUS_GET_ON, 0);
    if (!b->doTrigger()) return false;
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) b->deleteEquipItem(FALSE);  // (TP's canoe ride puts everything away)
    b->mNormalSpeed = 0.0f;
    b->speedF = 0.0f;
    s_cnStart = b->mpAttnActorA;
    s_cnSwim = swim;
    ::zm::ww_request_handoff("canoe");  // TP's code runs from this frame (zm_canoe_handoff starts its get-on)
    return true;
}

// ww_body.inc, after his position, angles and ground went to TP Link as he hands over: TP's own get-on on TP Link
void zm_canoe_handoff(::daAlink_c* a) {
    if (s_cnStart == nullptr || a == NULL) return;
    fopAc_ac_c* canoe = s_cnStart;
    s_cnStart = nullptr;
    a->shape_angle.x = a->shape_angle.z = 0;
    a->current.angle = a->shape_angle;
    a->field_0x27f4 = canoe;
    if (s_cnSwim) {
        a->onNoResetFlg0(::daPy_py_c::FLG0_SWIM_UP);
        a->procCanoeRideInit();
    } else {
        a->procSmallJumpInit(1);
    }
    s_cnBoarding = true;
    s_cnFrames = 0;
    ::zm::dev("canoe: get on ({}) at ({:.0f}, {:.0f}, {:.0f})", s_cnSwim ? "from the water: procCanoeRideInit" : "hop: procSmallJumpInit(1)",
              canoe->current.pos.x, canoe->current.pos.y, canoe->current.pos.z);
}

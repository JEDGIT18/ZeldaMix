// Ledges above WW's reach (user 2026-10-17). WW Link climbs ledges up to 170 (mWallCatch: hop < 75,
// climb < 110, jump-climb < 130, jump-and-hang < 170); TP Link climbs up to 250 (daAlinkHIO_wallHang:
// small jump 100, climb 150, jump climb 200, jump hang 250) and TP's levels are built for it. User: keep
// WW's climbs up to 170; 170-250 a hop and climb: WW's jump-and-hang (type 9, procVerticalJump ->
// procHangStart) with a real hop for the height above 170, so he catches the ledge where WW's animations
// expect it (procHangStart puts him at the ledge top; VJMP / VJMPCHA cover 170 of rise).

namespace {
f32 s_vjBaseY = 0.0f;   // where the hop started
f32 s_vjExtra = 0.0f;   // the rise above WW's reach (0: WW's own jump)
}  // namespace

// setFrontWallType's reach: TP's 250 on foot; WW's own in the air and swimming (TP has its own limits there)
f32 zm_ledge_max(daPy_lk_c* b) {
    if (b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR | daPy_lk_c::ModeFlg_SWIM)) return b->m_HIO->mWallCatch.m.field_0x18;
    return 250.0f;
}

void zm_vjump_init(daPy_lk_c* b) {
    s_vjBaseY = b->current.pos.y;
    s_vjExtra = std::max(0.0f, (b->m3724.y - b->current.pos.y) - b->m_HIO->mWallCatch.m.field_0x18);
    if (s_vjExtra > 0.0f) ::zm::dev("climb: ledge {:.0f} up, hop {:.0f}", b->m3724.y - b->current.pos.y, s_vjExtra);
}

// No auto fall (changeAutoJumpProc falls once the ground is 30 below him): during that hop, and while he
// pushes / pulls with the floor only a little lower (a pushed Kakariko grave moves 50 and he follows 51,
// one unit over the hole it leaves: he dropped in and let go; TP Link keeps pushing)
bool zm_no_auto_fall(daPy_lk_c* b) {
    if (s_vjExtra > 0.0f && b->mCurProc == daPy_lk_c::daPyProc_VERTICAL_JUMP_e) return true;
    return b->checkModeFlg(daPy_lk_c::ModeFlg_PUSHPULL) && b->mAcch.GetGroundH() - b->current.pos.y > -60.0f;
}

// over the jump animation, eased like a hop (fast off the ground, slowing at the top)
void zm_vjump_rise(daPy_lk_c* b) {
    if (s_vjExtra <= 0.0f) return;
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    const f32 len = f32(fc.getEnd() - fc.getStart());
    f32 t = len > 0.0f ? (fc.getFrame() - f32(fc.getStart())) / len : 1.0f;
    if (fc.getRate() < 0.01f) t = 1.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    b->current.pos.y = s_vjBaseY + s_vjExtra * (1.0f - (1.0f - t) * (1.0f - t));
    b->speed.y = 0.0f;
}

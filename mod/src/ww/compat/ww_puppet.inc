// WW Link in TP's events (user, 2026-10-16: events play as WW Link with WW animations): TP Link keeps
// running the event - TP's door, talk and exit walks place him, turn him and move him - while WW Link
// is drawn in his place, following TP Link's position and facing and playing his own wait / walk / run
// by how fast TP Link moves; at TP's knob doors his own door opening (WW dooropenalink / blink).

namespace {
s16 s_puppetYaw = 0;
int s_puppetAnm = -1;  // his wait / walk / dash / door now

// What TP Link does this frame (set before his WW frame)
struct ZmPuppetTp {
    int proc = -1;
    int param0 = 0;     // TP's demo parameter (door: bit 1 the other hand, 2 from the far side, 4 locked)
    f32 frame = 0.0f;   // TP's animation frame and length
    f32 length = 1.0f;
    bool lockRattle = false;
};
ZmPuppetTp s_tp;

// TP's knob door (procDoorOpen: ANM_DOOR_OPEN_LEFT / RIGHT by param bit 1) -> WW's door animation,
// held at TP's frame scaled to WW's length so the door
// and his hand move together; a locked door's rattle (no WW anim) holds where his push stopped.
// False: not a door.
bool zm_puppet_door(daPy_lk_c* b) {
    if (s_tp.proc != ::daAlink_c::PROC_DOOR_OPEN || s_tp.param0 == 4 || s_tp.param0 == 5) return false;
    // WW has one hand-on-door animation (dooropenblink: raised-hand push) and a hands-free walk-through
    // (dooropenalink); no pull. Doors opening toward or away from him: the walk-through (user); a locked
    // door's try: the push
    const int anm = (s_tp.param0 & 4) ? daPy_lk_c::ANM_DOOROPENBLINK : daPy_lk_c::ANM_DOOROPENALINK;
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (anm != s_puppetAnm) {
        b->setSingleMoveAnime(daPy_lk_c::daPy_ANM(anm), 0.0f, 0.0f, -1, 0.0f);
        s_puppetAnm = anm;
        ::zm::dev("event: WW door opening ({}, TP param {:#x})", anm == daPy_lk_c::ANM_DOOROPENBLINK ? "blink" : "alink", s_tp.param0);
    }
    if (!s_tp.lockRattle) {
        const f32 end = f32(fc.getEnd());
        f32 f = s_tp.length > 1.0f ? s_tp.frame * end / s_tp.length : 0.0f;
        if (!(f >= 0.0f)) f = 0.0f;
        if (f > end - 1.0f) f = end - 1.0f;
        fc.setFrame(f);
    }
    fc.setRate(0.0f);
    return true;
}

// TP Link's ground speed -> his animation and its rate (WW's walk and dash at their own pace: walk
// rate 1 at ~8 per frame, dash 1 at ~17)
void zm_puppet_anime(daPy_lk_c* b, f32 v) {
    int anm;
    f32 rate;
    if (v < 0.6f) {
        anm = daPy_lk_c::ANM_WAITS;
        rate = 1.0f;
    } else if (v < 11.0f) {
        anm = daPy_lk_c::ANM_WALK;
        rate = v / 8.0f;
    } else {
        anm = daPy_lk_c::ANM_DASH;
        rate = v / 17.0f;
    }
    if (!(rate > 0.0f) || rate > 3.0f) rate = 1.0f;
    if (anm != s_puppetAnm) {
        b->setSingleMoveAnime(daPy_lk_c::daPy_ANM(anm), rate, 0.0f, -1, 5.0f);
        s_puppetAnm = anm;
    } else {
        b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setRate(rate);
    }
}

// any animation rate gone infinite / NaN stops: J3DFrameCtrl::update loops forever on one
void zm_puppet_rates(daPy_lk_c* b) {
    for (J3DFrameCtrl& c : b->mFrameCtrlUnder) {
        if (!std::isfinite(c.getRate()) || !std::isfinite(c.getFrame())) { c.setRate(0.0f); c.setFrame(0.0f); }
    }
    for (J3DFrameCtrl& c : b->mFrameCtrlUpper) {
        if (!std::isfinite(c.getRate()) || !std::isfinite(c.getFrame())) { c.setRate(0.0f); c.setFrame(0.0f); }
    }
}
}  // namespace

BOOL daPy_lk_c::procZmPuppet_init() {
    if (mCurProc == daPyProc_ZM_PUPPET_e) return FALSE;
    commonProcInit(daPyProc_ZM_PUPPET_e);
    mNormalSpeed = 0.0f;
    speedF = 0.0f;
    s_puppetAnm = -1;
    resetActAnimeUpper(UPPER_MOVE2_e, -1.0f);
    zm_puppet_anime(this, 0.0f);
    ::zm::dev("event: WW Link drawn for TP Link");
    return TRUE;
}

BOOL daPy_lk_c::procZmPuppet() {
    if (!zm_puppet_door(this)) zm_puppet_anime(this, mNormalSpeed);
    mNormalSpeed = 0.0f;
    return TRUE;
}

// Each event frame after TP Link's execute (hooks.cpp): his position and facing are TP Link's, his
// walk speed TP Link's ground speed; his WW frame runs (animation, face, hands) and nothing of his
// moves him
void zm_puppet_frame(daPy_lk_c* b, ::daAlink_c* tp, f32 tpSpeed) {
    s_tp.proc = tp->mProcID;
    s_tp.param0 = tp->mDemo.getParam0();
    s_tp.frame = tp->mUnderFrameCtrl[0].getFrame();
    J3DAnmTransform* anm = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    s_tp.length = anm != NULL ? f32(anm->getFrameMax()) : 1.0f;
    s_tp.lockRattle = (s_tp.param0 & 4) != 0 && tp->mProcVar0.field_0x3008 == 0;  // (TP: after the push, the rattle)
    if (b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) b->procZmPuppet_init();
    const cXyz pos = tp->current.pos;
    const s16 yaw = tp->shape_angle.y;
    b->current.pos = b->old.pos = pos;
    b->shape_angle.y = b->current.angle.y = yaw;
    b->speed = cXyz::Zero;
    b->speedF = 0.0f;
    b->mNormalSpeed = (tpSpeed >= 0.0f) ? tpSpeed : 0.0f;  // (capped in the proc)
    // TP's door animation walks TP Link's position through the door; WW's walks his body away from
    // his position (root motion): drawn on top of TP's moving position that went twice as far, beside
    // the door. During the door his body's root is kept on TP Link's (last frame's offset taken off).
    static cXyz s_rootOff = cXyz::Zero;
    const bool door = s_puppetAnm == daPy_lk_c::ANM_DOOROPENALINK || s_puppetAnm == daPy_lk_c::ANM_DOOROPENBLINK;
    if (door) {
        MtxP tr = tp->mpLinkModel->getAnmMtx(0);
        b->current.pos.x = tr[0][3] - s_rootOff.x;
        b->current.pos.z = tr[2][3] - s_rootOff.z;
        b->old.pos = b->current.pos;
    }
    const cXyz drawnAt = b->current.pos;
    zm_puppet_rates(b);
    b->execute();
    if (door) {
        MtxP wr = b->mpCLModel->getAnmMtx(0);
        s_rootOff.set(wr[0][3] - drawnAt.x, 0.0f, wr[2][3] - drawnAt.z);
    } else {
        s_rootOff = cXyz::Zero;
    }
    b->current.pos = b->old.pos = pos;  // (his move and collision step ran)
    b->shape_angle.y = b->current.angle.y = yaw;
    s_puppetYaw = yaw;
}

bool zm_puppet_on(daPy_lk_c* b) { return b != NULL && b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e; }

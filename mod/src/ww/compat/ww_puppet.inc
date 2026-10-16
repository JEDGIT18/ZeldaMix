// WW Link in TP's events (user, 2026-10-16: events play as WW Link with WW animations): TP Link keeps
// running the event - TP's door, talk and exit walks place him, turn him and move him - while WW Link
// is drawn in his place, following TP Link's position and facing and playing his own wait / walk / run
// by how fast TP Link moves (WW's setBlendMoveAnime, as his own walk picks them).

namespace {
s16 s_puppetYaw = 0;
int s_puppetAnm = -1;  // his wait / walk / dash now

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
    zm_puppet_anime(this, mNormalSpeed);
    mNormalSpeed = 0.0f;
    return TRUE;
}

// Each event frame after TP Link's execute (hooks.cpp): his position and facing are TP Link's, his
// walk speed TP Link's ground speed; his WW frame runs (animation, face, hands) and nothing of his
// moves him
void zm_puppet_frame(daPy_lk_c* b, const fopAc_ac_c* tp, f32 tpSpeed) {
    if (b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) b->procZmPuppet_init();
    const cXyz pos = tp->current.pos;
    const s16 yaw = tp->shape_angle.y;
    b->current.pos = b->old.pos = pos;
    b->shape_angle.y = b->current.angle.y = yaw;
    b->speed = cXyz::Zero;
    b->speedF = 0.0f;
    b->mNormalSpeed = (tpSpeed >= 0.0f) ? tpSpeed : 0.0f;  // (capped in the proc)
    zm_puppet_rates(b);
    b->execute();
    b->current.pos = b->old.pos = pos;  // (his move and collision step ran)
    b->shape_angle.y = b->current.angle.y = yaw;
    s_puppetYaw = yaw;
}

bool zm_puppet_on(daPy_lk_c* b) { return b != NULL && b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e; }

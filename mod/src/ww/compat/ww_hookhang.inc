// His hookshot hang (inside namespace ww, after tww's player and hookshot code). TP's Clawshot puzzles
// leave Link hanging where the Clawshot sticks - on wall targets and vine walls (d_a_alink_hook.inc
// procHookshotWallWait), where he aims and fires at the next one (TP's column climbs) - while WW's
// hookshot always drops him on arrival (procHookshotFly: land or fall). User choice (2026-10-14): a
// WW-style hang: on a wall he takes WW's vine-climbing pose (user); he aims in first person and
// fires again from there, A lets go. Entered where WW's flight would drop him (port rule in
// d_a_player_hook.inc procHookshotFly), only on the TP surfaces his hookshot sticks to.
// Ceiling hangs (grates, ceiling targets): next step.

fopAc_ac_c* zm_switch_hang_near(const cXyz& now, const cXyz& last, f32 rxz);  // below
bool zm_switch_hang_let_go(bool onGround);  // below
fopAc_ac_c* zm_switch_hang_at(const cXyz& p);  // below

namespace {
cXyz s_hangPos;          // where he hangs (WW's arrival point, lowered until his hands are at the hook)
f32 s_hookY = 0.0f;      // the hook point's height
bool s_hangAim = false;  // aiming from the hang (first person)
}  // namespace

BOOL daPy_lk_c::procZmHookshotWall_init() {
    daHookshot_c* hs = (daHookshot_c*)mActorKeepEquip.getActor();
    if (mEquipItem != dItemNo_HOOKSHOT_e || hs == NULL) return FALSE;
    // pulled to a TP hang bar: grab it (user: straight away, not the wall hang) - the one his hookshot
    // is stuck in (its sphere), else one whose handle it stuck to (the handle's own collision), else
    // one within reach
    fopAc_ac_c* sw = ::fopAcM_SearchByID(hs->getCarryActorID());
    if (sw == NULL || fopAcM_GetName(sw) != fpcNm_Obj_SwHang_e || ((::daObjSwHang_c*)sw)->getType() > 2) {
        sw = zm_switch_hang_at(hs->current.pos);
    }
    if (sw == NULL) sw = zm_switch_hang_near(current.pos, old.pos, 120.0f);
    if (sw != NULL) return procZmSwitchHang_init(sw);
    // the surface it stuck to (daHookshot_c::procShot: x = the polygon normal's pitch, y = facing into it)
    const s16 pitch = hs->getHookAngle()->x;
    if (pitch < -0x2000) return procZmHookshotRoof_init();  // a ceiling (its normal facing down)
    if (pitch > 0x1000 || pitch < -0x1000) return FALSE;  // not a wall (a floor)
    commonProcInit(daPyProc_ZM_HOOKSHOT_WALL_e);
    gravity = 0.0f;
    speed = cXyz::Zero;
    speedF = 0.0f;
    mNormalSpeed = 0.0f;
    s_hangPos = current.pos;
    s_hookY = hs->current.pos.y;  // where it stuck (its tip, at arrival)
    shape_angle.x = 0;
    shape_angle.y = current.angle.y = hs->getHookAngle()->y;  // facing the wall
    // WW's vine/ladder climbing pose (user): WW climbs ivy with its ladder animations
    // (d_a_player_climb.inc procClimbMoveUpDown: LADDERRTOL / LADDERLTOR), held at the start
    setSingleMoveAnime(ANM_LADDERRTOL, 0.0f, 0.0f, -1, 5.0f);
    s_hangAim = false;
    m355E = 0;
    ::zm::dev("hookshot hang: wall at ({:.0f}, {:.0f}, {:.0f})", current.pos.x, current.pos.y, current.pos.z);
    return TRUE;
}

BOOL daPy_lk_c::procZmHookshotWall() {
    if (!checkItemModeActorPointer()) return TRUE;
    daHookshot_c* hs = (daHookshot_c*)mActorKeepEquip.getActor();
    // his hands at the hook point (user: his feet were there): the pose's hands, as last calculated,
    // brought to the hook's height
    const f32 handY = 0.5f * (mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e)[1][3] + mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e)[1][3]);
    s_hangPos.y += 0.5f * (s_hookY - handY);
    current.pos = s_hangPos;
    speed = cXyz::Zero;
    gravity = 0.0f;
    if (hs->checkPull()) {  // stuck at the next spot: fly there (and hang again if it's a wall)
        dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
        s_hangAim = false;
        return procHookshotFly_init();
    }
    if (hs->checkWait()) {
        if (!s_hangAim) dComIfGp_setDoStatus(dActStts_LET_GO_e);
        if (!s_hangAim && doTrigger()) {
            dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
            return procFall_init(1, 0.0f);
        }
        if (itemButton() && mEquipItem == getReadyItem()) {  // aim, as procHookshotSubject
            if (!s_hangAim) {
                s_hangAim = true;
                setActAnimeUpper(dRes_INDEX_LKANM_BCK_HOOKSHOTWAIT_e, UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
            }
            dComIfGp_setPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
            m355E = 1;
            if (setBodyAngleToCamera()) setHookshotSight();
        } else if (m355E != 0) {  // released: fire (checkNextActionHookshotReady)
            m355E = 0;
            hs->setShot();
            seStartOnlyReverb(JA_SE_LK_HS_SHOOT);
            voiceStart(41);
        } else if (s_hangAim) {
            s_hangAim = false;
            dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
            mBodyAngle.x = 0;
            mBodyAngle.y = 0;
        }
    } else if (hs->checkShot() && itemTrigger() && mEquipItem == getReadyItem()) {
        hs->setReturn();  // as WW: the item button again pulls it back
    }
    return TRUE;
}

// TP's jump-grab hang switch (Obj_SwHang, types 0-2: Lakebed's ceiling handles): TP Link grabs it on
// touching it in mid-air and hangs by his hands while his weight pulls it down (d_a_alink_hang.inc
// procRoofSwitchHang / setRoofHangSwitch: every frame at the handle's hang point, setHangPlayer).
// User choice (2026-10-14): WW's ledge-hang pose (ANM_HANGING), A lets go. Entered from his body's
// update when he touches one in mid-air (ww_body.inc ww_switch_hang_check).
// WW Link is shorter than TP Link and jumps lower, so TP's bars (placed for TP Link's reach) pass
// over his head (user). Two fixes (user: both): he grabs within TP Link's reach (TP hangs him with his
// position 214 below the bar: setRoofHangSwitch), and his hookshot grabs bars too (their sphere set up
// as TP's Clawshot hang switches' are, types 3/4: l_sph_src2, hookshot target + pull-Link status).
constexpr f32 kSwReachTp = 214.0f;  // TP Link: his position below the bar while hanging
constexpr f32 kSwHandRaise = 8.0f;  // his wrists above TP's hang point (his hands over the bar; user)
constexpr f32 kSwHandBack = 8.0f;   // and back from the bar's middle (his arms clear of it; user)

struct ZmSwSearch {
    cXyz now, last;  // his position this frame and last (he falls up to ~100 a frame)
    f32 rxz, below, above;
};

void* zm_switch_hang_find(void* a, void* data) {
    fopAc_ac_c* ac = (fopAc_ac_c*)a;
    if (!fopAcM_IsActor(ac) || fopAcM_GetName(ac) != fpcNm_Obj_SwHang_e) return NULL;
    if (((::daObjSwHang_c*)ac)->getType() > 2) return NULL;  // types 3-4: TP's own Clawshot hang (City in the Sky)
    const ZmSwSearch* q = (const ZmSwSearch*)data;
    const cXyz hang = ((::daObjSwHang_c*)ac)->getHangPos();
    const f32 dx = hang.x - q->now.x, dz = hang.z - q->now.z;
    const f32 lo = std::min(q->now.y, q->last.y) + q->below, hi = std::max(q->now.y, q->last.y) + q->above;
    return (dx * dx + dz * dz < q->rxz * q->rxz && hang.y >= lo && hang.y <= hi) ? ac : NULL;
}

// A bar within his reach (feet now / last frame): hands from 60 up to TP Link's 214 (+40)
fopAc_ac_c* zm_switch_hang_near(const cXyz& now, const cXyz& last, f32 rxz) {
    ZmSwSearch q = {now, last, rxz, 60.0f, kSwReachTp + 40.0f};
    return (fopAc_ac_c*)::fopAcM_Search(zm_switch_hang_find, &q);
}

// A bar whose handle is at this point (his hookshot's tip): the crossbar around its hang point and the
// shaft above it
fopAc_ac_c* zm_switch_hang_at(const cXyz& p) {
    ZmSwSearch q = {p, p, 150.0f, -300.0f, 60.0f};
    return (fopAc_ac_c*)::fopAcM_Search(zm_switch_hang_find, &q);
}

// Bars take his hookshot while he is WW Link (every frame: TP's sphere setup is redone in its execute)
void* zm_switch_hang_hookable(void* a, void*) {
    fopAc_ac_c* ac = (fopAc_ac_c*)a;
    if (!fopAcM_IsActor(ac) || fopAcM_GetName(ac) != fpcNm_Obj_SwHang_e) return NULL;
    ::daObjSwHang_c* sw = (::daObjSwHang_c*)ac;
    if (sw->getType() > 2) return NULL;
    fopAcM_OnStatus(sw, fopAcStts_UNK200000_e);  // pull Link to it (WW's hookshot: Mode_Pull)
    sw->mCcSph.SetTgType(::AT_TYPE_HOOKSHOT);
    sw->mCcSph.SetTgSPrm(0x11);  // l_sph_src2's
    return NULL;
}

namespace {
fpc_ProcID s_swHang = fpcM_ERROR_PROCESS_ID_e;
cXyz s_swHand;            // his hands' midpoint from his position, settled each frame
bool s_swLetGo = false;   // let go: no grabbing again until he lands
cXyz s_swTarget;          // where he is held this frame (re-set after his move and collision)
int s_swTrace = 0;        // dev
}  // namespace

// After his body's execute: back to where the hang holds him (WW's move and collision run after the
// proc, and the handle's own collision around his hands pushed him off the bar - user: position wrong)
void zm_switch_hang_hold(daPy_lk_c* b) {
    // TP's camera takes its Clawshot ceiling-hang style from TP's player status 1 0x10000 (d_camera.cpp:
    // CAM_TYPE_HOOK_ROOF; set by procHookshotRoofWaitInit) - else it framed him from inside the ceiling
    static bool s_roofCam = false;
    const bool roof = b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e;
    if (roof != s_roofCam) {
        s_roofCam = roof;
        if (roof) {
            ::dComIfGp_setPlayerStatus1(0, 0x10000);
        } else {
            ::dComIfGp_clearPlayerStatus1(0, 0x10000);
        }
    }
    if (roof) {  // the ceiling hang too
        b->current.pos = b->old.pos = s_swTarget;
        b->speed = cXyz::Zero;
        return;
    }
    if (b->mCurProc != daPy_lk_c::daPyProc_ZM_SWITCH_HANG_e) return;
    if ((s_swTrace++ % 30) == 0) {
        ::zm::dev("switch hang: after move ({:.0f}, {:.0f}, {:.0f}) held at ({:.0f}, {:.0f}, {:.0f})", b->current.pos.x,
            b->current.pos.y, b->current.pos.z, s_swTarget.x, s_swTarget.y, s_swTarget.z);
    }
    b->current.pos = s_swTarget;
    b->old.pos = s_swTarget;
    b->speed = cXyz::Zero;
}

bool zm_switch_hang_let_go(bool onGround) {
    if (onGround) s_swLetGo = false;
    return s_swLetGo;
}

BOOL daPy_lk_c::procZmSwitchHang_init(fopAc_ac_c* sw) {
    commonProcInit(daPyProc_ZM_SWITCH_HANG_e);
    deleteEquipItem(FALSE);  // TP puts his item away to hang (procRoofSwitchHangInit)
    // WW's ledge hang as held (procHangWait_init: the wall-catch pose, both hands up; ANM_HANGING is
    // the one-handed fall-and-catch before it)
    setSingleMoveAnime(ANM_VJMPCHA, 0.0f, m_HIO->mWallCatch.m.field_0x2, -1, 5.0f);
    gravity = 0.0f;
    speed = cXyz::Zero;
    speedF = 0.0f;
    mNormalSpeed = 0.0f;
    s_swHang = fopAcM_GetID(sw);
    ::daObjSwHang_c* swhang = (::daObjSwHang_c*)sw;
    // face along the handle, the way he is closer to (TP: angle or angle + 0x8000)
    const s16 a = swhang->getAngleY();
    shape_angle.y = current.angle.y = cLib_distanceAngleS(a, shape_angle.y) > 0x4000 ? s16(a + 0x8000) : a;
    shape_angle.x = 0;
    s_swHand.set(0.0f, 0.0f, 0.0f);
    s_swTarget = current.pos;
    s_swTrace = 0;
    ::zm::dev("switch hang: grabbed (proc id {}, {})", int(s_swHang), (mCurProc == daPyProc_ZM_HOOKSHOT_WALL_e || mCurProc == daPyProc_HOOKSHOT_FLY_e) ? "hookshot" : "jump");
    return TRUE;
}

BOOL daPy_lk_c::procZmSwitchHang() {
    ::daObjSwHang_c* swhang = (::daObjSwHang_c*)::fopAcM_SearchByID(s_swHang);
    if (swhang == NULL) return procFall_init(1, 0.0f);
    swhang->setHangPlayer();  // his weight: TP's switch pulls down while this is set (every frame)
    // his hands on the bar (user): their midpoint (the pose's hands as last calculated) at TP's hang
    // point's height (on the drawn bar: the handle model's lowest point is 17 below it), across at the
    // handle's middle (TP's hang point sits 10 off it, toward where TP's roof-hang pose holds his
    // hands: l_hang_offset)
    // his hand joints are his wrists: raised so his hands close over the bar, and back a little so his
    // arms clear it (user)
    static const f32 s_raise = [] {
        const char* v = std::getenv("ZM_DEV_SWHANG_RAISE");  // dev: tuning
        return v ? f32(std::atof(v)) : kSwHandRaise;
    }();
    static const f32 s_back = [] {
        const char* v = std::getenv("ZM_DEV_SWHANG_BACK");  // dev: tuning
        return v ? f32(std::atof(v)) : kSwHandBack;
    }();
    const cXyz grip(swhang->current.pos.x - s_back * cM_ssin(shape_angle.y), swhang->getHangPos().y + s_raise,
                    swhang->current.pos.z - s_back * cM_scos(shape_angle.y));
    MtxP l = mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
    MtxP r = mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
    const cXyz hand(0.5f * (l[0][3] + r[0][3]) - current.pos.x, 0.5f * (l[1][3] + r[1][3]) - current.pos.y,
                    0.5f * (l[2][3] + r[2][3]) - current.pos.z);
    s_swHand += (hand - s_swHand) * 0.5f;
    current.pos = grip - s_swHand;
    s_swTarget = current.pos;
    if ((s_swTrace % 30) == 0) {
        ::zm::dev("switch hang: grip ({:.0f}, {:.0f}, {:.0f}) left hand y {:.0f} right hand y {:.0f} hands ({:.0f}, {:.0f}, {:.0f})", grip.x, grip.y, grip.z,
            l[1][3], r[1][3],
            0.5f * (l[0][3] + r[0][3]), 0.5f * (l[1][3] + r[1][3]), 0.5f * (l[2][3] + r[2][3]));
    }
    speed = cXyz::Zero;
    gravity = 0.0f;
    dComIfGp_setDoStatus(dActStts_LET_GO_e);
    if (doTrigger()) {
        s_swLetGo = true;
        return procFall_init(1, 0.0f);
    }
    return TRUE;
}

// His hookshot ceiling hang (TP's Clawshot roof targets: d_a_alink_hook.inc procHookshotRoofWait - TP
// Link hangs below the hook, aims and fires at the next one, A lets go). User choice (2026-10-14): WW's
// rope poses (d_a_player_rope.inc procRopeHangWait: ROPECATCH, then ROPEWAIT). Entered where WW's
// flight would drop him, when the surface it stuck to faces down.
// TP's stick on the hang (d_a_alink_hook.inc hookshotRoofTurn, user: as TP): left/right turns him
// (1024 x stick^2 a frame), forward winds him up toward the hook (5 x stick), back lets the chain out
// (13 x stick) down to the Clawshot's length (daAlinkHIO_hookshot_c0: mMaxLength 2000,
// mRoofHangRiseSpeed 5, mRoofHangDecendSpeed 13). TP Link lands when his feet reach the floor
// (checkLandHookshotHang). While he is let down, the hookshot's tip stays at the hook with its chain
// to his hand (zm_roof_chain_hold); letting go there reels it back in, as WW's hookshot returns.
constexpr f32 kRoofHandDrop = 40.0f;  // his hands below the hook point (the hookshot in his hands)
constexpr f32 kRoofTurn = 1024.0f;
constexpr f32 kRoofRise = 5.0f;
constexpr f32 kRoofDescend = 13.0f;
constexpr f32 kRoofMaxLength = 2000.0f;
// the highest he hangs: a short chain under the hook (user: right under it his head was in the
// ceiling - vine ceilings hang their drawn leaves ~50 below their collision)
constexpr f32 kRoofMinLower = 50.0f;

namespace {
cXyz s_roofHook;          // the hook point
cXyz s_roofHand;          // his hands' midpoint from his position, settled each frame
bool s_roofCaught = false;  // ROPECATCH played out: ROPEWAIT
f32 s_roofLower = 0.0f;   // let down on the chain, below where he caught the hook
}  // namespace

// Let go of the ceiling: a chain let out reels back in from the hook (WW's return: procReturn winds
// it 9 links a frame), then he falls
BOOL zm_roof_let_go(daPy_lk_c* b, daHookshot_c* hs) {
    if (s_roofLower > 0.5f && hs->checkWait()) {
        hs->current.pos = s_roofHook;
        hs->mChainCnt = int((s_roofHook - b->getHookshotRootPos()).abs() / 7.0f);
        hs->setReturn();
        hs->mCurrProcFunc = &daHookshot_c::procReturn;
    }
    s_roofLower = 0.0f;
    dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
    return b->procFall_init(1, 0.0f);
}

// After his item actors run (the hookshot's procWait puts its tip back in his hand): while he hangs
// let down, its tip at the hook and the chain from his hand to it (as tww's execute places a shot
// hookshot: shape angles along the chain, tip matrix at its position, a link every 7)
void zm_roof_chain_hold(daPy_lk_c* b) {
    if (b->mCurProc != daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e || s_roofLower <= 0.5f || s_hangAim) return;
    daHookshot_c* hs = (daHookshot_c*)b->mActorKeepEquip.getActor();
    if (hs == NULL || !hs->checkWait()) return;
    const cXyz d = s_roofHook - b->getHookshotRootPos();
    hs->current.pos = s_roofHook;
    hs->shape_angle.x = cM_atan2s(-d.y, d.absXZ());
    hs->shape_angle.y = cM_atan2s(d.x, d.z);
    hs->mChainCnt = int(d.abs() / 7.0f);
    mDoMtx_stack_c::transS(hs->current.pos);
    mDoMtx_stack_c::ZXYrotM(hs->shape_angle.x, hs->shape_angle.y, 0);
    mDoMtx_stack_c::YrotM(-0x4000);
    MTXCopy(mDoMtx_stack_c::get(), hs->mMtx);
}

BOOL daPy_lk_c::procZmHookshotRoof_init() {
    daHookshot_c* hs = (daHookshot_c*)mActorKeepEquip.getActor();
    commonProcInit(daPyProc_ZM_HOOKSHOT_ROOF_e);
    gravity = 0.0f;
    speed = cXyz::Zero;
    speedF = 0.0f;
    mNormalSpeed = 0.0f;
    s_roofHook = hs->current.pos;
    s_roofHand.set(0.0f, 0.0f, 0.0f);
    shape_angle.x = 0;
    current.angle.y = shape_angle.y;
    setSingleMoveAnime(ANM_ROPECATCH, 1.0f, 0.0f, -1, 5.0f);
    s_roofCaught = false;
    s_roofLower = kRoofMinLower;  // on a short chain, clear of what hangs below the ceiling
    s_hangAim = false;
    m355E = 0;
    s_swTarget = current.pos;
    ::zm::dev("hookshot hang: ceiling at ({:.0f}, {:.0f}, {:.0f})", s_roofHook.x, s_roofHook.y, s_roofHook.z);
    return TRUE;
}

BOOL daPy_lk_c::procZmHookshotRoof() {
    if (!checkItemModeActorPointer()) return TRUE;
    daHookshot_c* hs = (daHookshot_c*)mActorKeepEquip.getActor();
    if (!s_roofCaught && mFrameCtrlUnder[UNDER_MOVE0_e].getRate() < 0.01f) {  // ROPECATCH played out (WW: rate drops to 0)
        s_roofCaught = true;
        setSingleMoveAnime(ANM_ROPEWAIT, m_HIO->mItem.mRope.m.field_0x24, 0.0f, -1, m_HIO->mItem.mRope.m.field_0x28);
    }
    // his hands under the hook point (the pose's hands as last calculated)
    static const f32 s_drop = [] {
        const char* v = std::getenv("ZM_DEV_HSROOF_DROP");  // dev: tuning
        return v ? f32(std::atof(v)) : kRoofHandDrop;
    }();
    MtxP l = mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
    MtxP r = mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
    const cXyz hand(0.5f * (l[0][3] + r[0][3]) - current.pos.x, 0.5f * (l[1][3] + r[1][3]) - current.pos.y,
                    0.5f * (l[2][3] + r[2][3]) - current.pos.z);
    s_roofHand += (hand - s_roofHand) * 0.5f;
    const cXyz grip(s_roofHook.x, s_roofHook.y - s_drop - s_roofLower, s_roofHook.z);
    current.pos = grip - s_roofHand;
    // and his head under the ceiling (user: in the ceiling - the rope poses hold his hands at his
    // chest): the top of his head (as last calculated) 10 below the hook point
    const f32 headUp = mHeadTopPos.y - (s_swTarget.y);  // above his position, last frame
    if (s_roofCaught || mFrameCtrlUnder[UNDER_MOVE0_e].getFrame() > 2.0f) {
        current.pos.y = std::min(current.pos.y, s_roofHook.y - 10.0f - headUp - s_roofLower);
    }
    static int s_roofTrace = 0;
    if ((s_roofTrace++ % 30) == 0) {
        ::zm::dev("hookshot hang: ceiling hook y {:.0f} pos y {:.0f} hands up {:.0f} head up {:.0f} let down {:.0f} yaw {:#x}", s_roofHook.y,
            current.pos.y, s_roofHand.y, headUp, s_roofLower, u16(shape_angle.y));
    }
    s_swTarget = current.pos;
    speed = cXyz::Zero;
    gravity = 0.0f;
    if (hs->checkPull()) {  // stuck at the next spot: fly there
        dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
        s_hangAim = false;
        return procHookshotFly_init();
    }
    if (hs->checkWait()) {
        if (!s_hangAim) dComIfGp_setDoStatus(dActStts_LET_GO_e);
        if (!s_hangAim && doTrigger()) return zm_roof_let_go(this, hs);
        if (!s_hangAim && s_roofCaught && mStickDistance > 0.05f) {  // TP's hookshotRoofTurn
            const int dir = getDirectionFromAngle(m34DC);
            if (dir == DIR_LEFT) {
                shape_angle.y += s16(kRoofTurn * mStickDistance * mStickDistance);
            } else if (dir == DIR_RIGHT) {
                shape_angle.y -= s16(kRoofTurn * mStickDistance * mStickDistance);
            }
            current.angle.y = shape_angle.y;
            if (dir == DIR_FORWARD && s_roofLower > kRoofMinLower) {  // wound up: the chain winding in (WW's return sounds)
                s_roofLower = std::max(kRoofMinLower, s_roofLower - kRoofRise * mStickDistance);
                seStartOnlyReverb(JA_SE_LK_HS_CHAIN);
                seStartOnlyReverb(JA_SE_LK_HS_WIND_UP);
            } else if (dir == DIR_BACKWARD && s_roofLower < kRoofMaxLength - s_drop) {  // let down: the chain paying out
                s_roofLower = std::min(kRoofMaxLength - s_drop, s_roofLower + kRoofDescend * mStickDistance);
                seStartOnlyReverb(JA_SE_LK_HS_CHAIN);
                // his feet on the floor: he lands (TP: checkLandHookshotHang)
                ::dBgS_ObjGndChk gc;
                cXyz at(current.pos.x, current.pos.y + 50.0f, current.pos.z);
                gc.SetPos(&at);
                const f32 groundY = ::dComIfG_Bgsp().GroundCross(&gc);
                const f32 nextY = s_roofHook.y - s_drop - s_roofLower - s_roofHand.y;
                if (groundY > -1e9f && nextY <= groundY) {
                    current.pos.y = groundY;
                    s_swTarget = current.pos;
                    ::zm::dev("hookshot hang: ceiling let down to the floor ({:.0f})", groundY);
                    return zm_roof_let_go(this, hs);
                }
            }
        }
        if (itemButton() && mEquipItem == getReadyItem()) {  // aim, as procHookshotSubject
            if (!s_hangAim) {
                s_hangAim = true;
                setActAnimeUpper(dRes_INDEX_LKANM_BCK_HOOKSHOTWAIT_e, UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
            }
            dComIfGp_setPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
            m355E = 1;
            if (setBodyAngleToCamera()) setHookshotSight();
        } else if (m355E != 0) {  // released: fire (checkNextActionHookshotReady)
            m355E = 0;
            hs->setShot();
            seStartOnlyReverb(JA_SE_LK_HS_SHOOT);
            voiceStart(41);
        } else if (s_hangAim) {
            s_hangAim = false;
            dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
            mBodyAngle.x = 0;
            mBodyAngle.y = 0;
        }
    } else if (hs->checkShot() && itemTrigger() && mEquipItem == getReadyItem()) {
        hs->setReturn();  // as WW: the item button again pulls it back
    }
    return TRUE;
}

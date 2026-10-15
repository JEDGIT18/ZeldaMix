// His hookshot hang (inside namespace ww, after tww's player and hookshot code). TP's Clawshot puzzles
// leave Link hanging where the Clawshot sticks - on wall targets and vine walls (d_a_alink_hook.inc
// procHookshotWallWait), where he aims and fires at the next one (TP's column climbs) - while WW's
// hookshot always drops him on arrival (procHookshotFly: land or fall). User choice (2026-10-14): a
// WW-style hang: on a wall he takes WW's vine-climbing pose (user); he aims in first person and
// fires again from there, A lets go. Entered where WW's flight would drop him (port rule in
// d_a_player_hook.inc procHookshotFly), only on the TP surfaces his hookshot sticks to.
// Ceiling hangs (grates, ceiling targets): next step.

namespace {
cXyz s_hangPos;          // where he hangs (WW's arrival point, lowered until his hands are at the hook)
f32 s_hookY = 0.0f;      // the hook point's height
bool s_hangAim = false;  // aiming from the hang (first person)
}  // namespace

BOOL daPy_lk_c::procZmHookshotWall_init() {
    daHookshot_c* hs = (daHookshot_c*)mActorKeepEquip.getActor();
    if (mEquipItem != dItemNo_HOOKSHOT_e || hs == NULL) return FALSE;
    // the surface it stuck to (daHookshot_c::procShot: x = the polygon normal's pitch, y = facing into it)
    const s16 pitch = hs->getHookAngle()->x;
    if (pitch > 0x1000 || pitch < -0x1000) return FALSE;  // not a wall (a floor or a ceiling)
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

// TP's turning switches (Obj_SwTurn: Arbiter's Grounds walls / elevator cranks; Obj_Lv6SwTurn: Temple of Time
// elevator crank) and other push/pull move BG. WW's own push/pull procs (R 'Grab' at a push wall, push / pull
// with the stick) drive them through TP's dBgS::PushPullCallBack, like TP Link's procCoPushMove /
// procPullMove do. Once the charge is done, the switch turns on its own and keeps the push going with
// onPushPullKeep() - on TP's Link (dComIfGp_getPlayer), which WW's procPushMove / procPullMove never see.

// TP shows "Grab" (and R takes it) at a push/pull wall he stands within 51 of, touching or not (TP
// setFrontWallType: wall code 3 and getSignedLenPos <= 51 pass without a wall hit); WW only while he walks
// into it. setFrontWallType (port rule) also looks when this says such a wall is right ahead.
bool zm_push_wall_near(daPy_lk_c* b) {
    if (b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR | daPy_lk_c::ModeFlg_SWIM) || !b->mAcch.ChkGroundHit()) return false;
    const f32 s = cM_ssin(b->shape_angle.y), c = cM_scos(b->shape_angle.y);
    const f32 reach = 25.0f + b->mAcchCir[0].GetWallR();
    ::dBgS_LinChk lin;
    cXyz from(b->current.pos.x, b->current.pos.y + b->mAcchCir[0].GetWallH(), b->current.pos.z);
    cXyz to(from.x + s * reach, from.y, from.z + c * reach);
    lin.Set(&from, &to, nullptr);
    ::dBgS& bg = ::dComIfG_Bgsp();
    if (!bg.LineCross(&lin) || bg.GetWallCode(lin) != 3) return false;
    dBgW_Base* bgw = bg.GetBgWBasePointer(lin);
    if (bgw == nullptr || !bgw->ChkPushPullOk()) return false;
    cM3dGPla pla;
    bg.GetTriPla(lin, &pla);
    return std::fabs(pla.mNormal.y) <= 0.05f && pla.getSignedLenPos(&b->current.pos) <= 51.0f;
}

// Mirror TP Link's push-pull keep flag onto him before his execute (same bit 0x800 in both games).
inline void zm_pushpull_keep(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == nullptr) return;
    if (a->checkNoResetFlg0(::daPy_py_c::FLG0_PUSH_PULL_KEEP)) {
        b->onNoResetFlg0(daPy_lk_c::daPyFlg0_PUSH_PULL_KEEP);
    } else {
        b->offNoResetFlg0(daPy_lk_c::daPyFlg0_PUSH_PULL_KEEP);
    }
}

// dev: ZM_DEV_NOFOE=profile - lab only: actors of that TP profile are removed (Arbiter's Grounds room 15's flying
// skull, E_bu 0x1eb, kept knocking him off the turn switch's handle in tests)
void ww_lab_swturn(::daAlink_c*) {
    static const int s_foe = [] { const char* v = std::getenv("ZM_DEV_NOFOE"); return v ? int(std::strtol(v, nullptr, 0)) : -1; }();
    if (s_foe < 0) return;
    ::fopAcIt_Judge([](void* ac, void* foe) -> void* {
        if (::fopAcM_GetName((::fopAc_ac_c*)ac) == *(const int*)foe) ::fopAcM_delete((::fopAc_ac_c*)ac);
        return nullptr; }, (void*)&s_foe);
}

// TP's Iron Boots on magnets for WW Link (user, 2026-10-15: build it, TP's rules). TP Link walks
// magnetic floors, walls and ceilings (Goron Mines) by turning his whole movement into the surface's
// frame: mMagneBootMtx (from the surface normal: setMagneBootsMtx), his step turned by it, held to the
// surface by the magnet line (commonMagneLineCheck along -mMagneBootsTopVec, autoGroundHit), the matrix
// turned a little each frame toward the polygon under him (curved corners carry him from floor to
// wall), wall checks in the surface plane, his model turned by it.
// WW's moves stay flat: after his posMove his step is taken as a step in the surface plane and turned
// onto it (port rule at his CrrPos); TP's own magnet math runs on TP Link (its matrix, line checks and
// setMagneBootsMtx are members), with WW Link's position and facing copied in and out. Included in
// player_tu.cpp after the player code, inside namespace ww.

namespace {
bool s_zmMagne = false;

void zm_magne_sync_in(daPy_lk_c* b, ::daAlink_c* a) {
    a->current.pos = b->current.pos;
    a->old.pos = b->old.pos;
    a->shape_angle = b->shape_angle;
    a->current.angle = b->current.angle;
}

void zm_magne_off(daPy_lk_c* b, const char* why) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    s_zmMagne = false;
    if (a != NULL) {
        a->offNoResetFlg0(::daPy_py_c::FLG0_MAGNE_BOOTS_ON);
        a->mZ2Link.setMagnetized(false);
        // off a wall or ceiling: a step out from it, the way up again (TP cancelMagneBootsOn)
        if (!cBgW_CheckBGround(a->mMagneBootsTopVec.y)) {
            b->current.pos += a->mMagneBootsTopVec * 30.0f;
            b->old.pos = b->current.pos;
        }
        a->mMagneBootsTopVec = cXyz::BaseY;
        a->field_0x3114 = 0;
        a->field_0x3116 = 0;
        mDoMtx_identity(a->mMagneBootMtx);
        mDoMtx_identity(a->mMagneBootInvMtx);
    }
    ::zm::dev("magnet: off ({})", why);
}
}  // namespace

bool zm_magne_on() { return s_zmMagne; }

// After his ground check (port rule): standing on a magnetic polygon with the boots on, the magnet
// holds him (TP setItemAction: FLG0_MAGNE_BOOTS_ON, setMagneBootsMtx(ground, 1))
void zm_magne_check(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL || s_zmMagne || !b->checkEquipHeavyBoots() || !b->mAcch.ChkGroundHit()) return;
    if (b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR) || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) return;
    if (!::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_gnd) || !::daTagMagne_c::checkMagnetCode(b->mAcch.m_gnd)) return;
    zm_magne_sync_in(b, a);
    a->onNoResetFlg0(::daPy_py_c::FLG0_MAGNE_BOOTS_ON);
    a->setMagneBootsMtx(&b->mAcch.m_gnd, 1);
    a->mZ2Link.setMagnetized(true);
    s_zmMagne = true;
    ::zm::dev("magnet: on at ({:.0f}, {:.0f}, {:.0f})", b->current.pos.x, b->current.pos.y, b->current.pos.z);
}

// At his CrrPos (port rule): held by the magnet, his flat step turned onto the surface, held to it,
// kept off its walls; TRUE = done (no flat ground check)
BOOL zm_magne_move(daPy_lk_c* b, const cXyz& start) {
    if (!s_zmMagne) return FALSE;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL) return FALSE;
    if (!b->checkEquipHeavyBoots()) {
        zm_magne_off(b, "boots off");
        return FALSE;
    }
    // his step, as WW took it on flat ground, in the surface plane
    const cXyz d = b->current.pos - start;
    cXyz local(d.x, 0.0f, d.z), w;
    mDoMtx_multVecSR(a->mMagneBootMtx, &local, &w);
    b->current.pos = start + w;
    b->speed.y = 0.0f;
    b->gravity = 0.0f;
    // its walls (TP: 8 lines out from 30 above the surface, at his collision radius, in its plane)
    {
        const cXyz top = a->mMagneBootsTopVec;
        cXyz from = b->current.pos + top * 30.0f;
        const f32 r = b->mAcchCir[0].GetWallR();
        s16 ang = -0x8000;
        for (int i = 0; i < 8; i++) {
            Vec v = {r * cM_ssin(ang), 0.0f, r * cM_scos(ang)};
            cXyz out;
            mDoMtx_multVec(a->mMagneBootMtx, &v, &out);
            cXyz to = from + out;
            if (a->commonLineCheck(&from, &to)) {
                cM3dGPla pla;
                ::dComIfG_Bgsp().GetTriPla(a->mLinkLinChk, &pla);
                f32 depth = to.abs(a->mLinkLinChk.GetCross());
                cXyz n;
                mDoMtx_multVecSR(a->mMagneBootInvMtx, &pla.mNormal, &n);
                if (cBgW_CheckBWall(n.y) && n.absXZ() > 0.01f) {
                    depth /= n.absXZ();
                    n.x *= depth;
                    n.y = 0.0f;
                    n.z *= depth;
                    mDoMtx_multVecSR(a->mMagneBootMtx, &n, &n);
                    b->current.pos += n;
                    from += n;
                }
            }
            ang += 0x2000;
        }
    }
    // held to the surface (TP autoGroundHit: 30 above it to 100 below, along its normal)
    const cXyz top = a->mMagneBootsTopVec;
    cXyz s = b->current.pos + top * 30.0f;
    cXyz e = b->current.pos - top * 100.0f;
    zm_magne_sync_in(b, a);
    if (a->commonMagneLineCheck(&s, &e)) {
        b->current.pos = a->mMagneLineChk.GetCross();
        a->current.pos = b->current.pos;
        // turned toward the polygon under him (TP execute: setMagneBootsMtx(magnet line, 0)); it
        // turns his facing with the frame
        a->setMagneBootsMtx(&a->mMagneLineChk, 0);
        b->shape_angle.y = a->shape_angle.y;
        b->current.angle.y = a->current.angle.y;
        b->mAcch.SetGroundHit();
        static int s_trace = 0;  // dev
        if ((s_trace++ % 30) == 0) {
            ::zm::dev("magnet: pos ({:.0f}, {:.0f}, {:.0f}) up ({:.2f}, {:.2f}, {:.2f})", b->current.pos.x, b->current.pos.y, b->current.pos.z,
                top.x, top.y, top.z);
        }
    } else {
        zm_magne_off(b, "no magnet under him");
        return FALSE;
    }
    return TRUE;
}

// His model turned onto the surface (port rule in setWorldMatrix: after his position, before his facing)
void zm_magne_concat(daPy_lk_c* b) {
    (void)b;
    if (!s_zmMagne) return;
    if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) mDoMtx_stack_c::concat(a->mMagneBootMtx);
}

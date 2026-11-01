#undef mDoHIO_createChild  // (ww_himo2.hpp)
#undef mDoHIO_deleteChild

// His Grappling Hook in TP's world (after tww d_a_himo2.cpp in player_tu.cpp, inside namespace ww). See
// ww_himo2.hpp for the user's picks.

namespace {
// The stand-in Kui WW's hook wraps (search_target's result, himo2's m217C): one actor-shaped block, never a TP
// process. WW reads its position, its parameters (0x00FF0000: no preset rope length - procRopeReady_init takes
// WW's ground rule for the hang height; type 0: an ordinary post) and its name (WW's Kui).
alignas(16) u8 g_zmKuiMem[sizeof(fopAc_ac_c)];
fopAc_ac_c* zm_kui() {
    static fopAc_ac_c* s_kui = [] {
        std::memset(g_zmKuiMem, 0, sizeof(g_zmKuiMem));
        fopAc_ac_c* a = (fopAc_ac_c*)g_zmKuiMem;
        base_process_class* p = (base_process_class*)a;
        p->name = p->profname = fpcNm_KUI_e;
        p->id = fpc_ProcID(0x7E7E0000);
        fopAcM_SetParam(a, 0x00FF0000);
        a->scale.set(1.0f, 1.0f, 1.0f);
        return a;
    }();
    return s_kui;
}
}  // namespace

// The point on a TP Clawshot surface under his aim dot (camera eye through the dot, WW's 2200 sight), if it is
// overhead: facing down (a ceiling, a grate, a target plate under a beam) or well above him and not a floor.
// TP's own test for a Clawshot surface (TP Link's checkHookshotStickBG: HSStick polygon on a BG that allows it,
// or Dusklight's "super Clawshot" setting).
fopAc_ac_c* zm_grapple_target(himo2_class*, cXyz sight) {
    daPy_lk_c* link = daPy_getPlayerLinkActorClass();
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    if (link == nullptr || tp == nullptr) return nullptr;
    camera_process_class* cam = dComIfGp_getCamera(link->mCameraInfoIdx);
    cXyz eye = *fopCamM_GetEye_p(cam);
    cXyz dir = sight - eye;
    const f32 len = dir.abs();
    if (len < 1.0f) return nullptr;
    cXyz end = sight + dir * (30.0f / len);
    static ::dBgS_ObjLinChk s_lin;
    s_lin.Set(&eye, &end, tp);
    if (!::dComIfG_Bgsp().LineCross(&s_lin)) return nullptr;
    if (!tp->checkHookshotStickBG(s_lin)) return nullptr;
    cM3dGPla pla;
    if (!::dComIfG_Bgsp().GetTriPla(s_lin, &pla)) return nullptr;
    const cXyz p = s_lin.GetCross();
    const cXyz n = *pla.GetNP();
    const f32 above = p.y - link->current.pos.y;
    const f32 flat = std::sqrt((p.x - link->current.pos.x) * (p.x - link->current.pos.x) +
                               (p.z - link->current.pos.z) * (p.z - link->current.pos.z));
    const bool overhead = n.y <= -0.5f || (above >= 300.0f && n.y < 0.5f);
    if (!overhead || above < 150.0f || flat < 100.0f || (p - link->current.pos).abs() > 2200.0f) return nullptr;
    fopAc_ac_c* kui = zm_kui();
    kui->current.pos = p + n * 5.0f;  // (the rope wraps just off the surface)
    kui->old.pos = kui->home.pos = kui->eyePos = kui->current.pos;
    kui->current.angle.y = cM_atan2s(link->current.pos.x - p.x, link->current.pos.z - p.z);
    return kui;
}

namespace {
// WW steals from what TP has of WW's enemies (WW stealItemLeft per enemy: Bokoblin 3, Armos 3, Stalfos 3,
// Darknut 5; TP's Bulblin as WW's Bokoblin), each item from that enemy's TP drop table (the enemy id it hands
// fopAcM_createDisappear when it dies). Other TP enemies: nothing to steal (WW: stealItemLeft 0).
int zm_steal_kind(fopAc_ac_c* e, u8* id) {
    const s16 name = fopAcM_GetName(e);
    if (name == ::fpcNm_E_OC_e) { *id = 4; return 3; }  // Bokoblin (d_a_e_oc.cpp: 4 for E_OC)
    if (name == ::fpcNm_E_RD_e) { *id = ::fopAcM_SearchByName(::fpcNm_NPC_COACH_e) != nullptr ? 51 : 11; return 3; }  // Bulblin
    if (name == ::fpcNm_E_AI_e) { *id = 0x1E; return 3; }  // Armos
    if (name == ::fpcNm_E_SF_e) { *id = 0x29; return 3; }  // Stalfos
    if (name == ::fpcNm_B_TN_e) { *id = 29; return 5; }    // Darknut
    return 0;
}
struct ZmStolen {
    fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
    u8 left = 0;
};
ZmStolen g_zmStolen[32];
int g_zmStolenNext = 0;

void zm_grapple_steal(fopAc_ac_c* e) {
    u8 enemyId = 0;
    const int count = zm_steal_kind(e, &enemyId);
    if (count == 0) {
        ::zm::dev("grapple hit: {:#x} (nothing to steal)", u32(fopAcM_GetName(e)));
        return;
    }
    ZmStolen* s = nullptr;
    for (ZmStolen& x : g_zmStolen) {
        if (x.id == fopAcM_GetID(e)) s = &x;
    }
    if (s == nullptr) {
        s = &g_zmStolen[g_zmStolenNext++ % 32];
        s->id = fopAcM_GetID(e);
        s->left = u8(count);
    }
    if (s->left == 0) {
        ::zm::dev("grapple hit: {:#x} (stolen out)", u32(fopAcM_GetName(e)));
        return;
    }
    s->left--;
    const fpc_ProcID item = ::fopAcM_createItemFromEnemyID(enemyId, &e->current.pos, -1, fopAcM_GetRoomNo(e), nullptr, nullptr,
                                                           nullptr, nullptr);
    ::zm::dev("grapple steal: {:#x} enemy id {} -> item proc {:#x}, {} left", u32(fopAcM_GetName(e)), int(enemyId), u32(item),
              int(s->left));
}
}  // namespace

// Before each execute of his hook (ww_actors.inc): last frame's hit (TP's collision ran since) - a TP enemy struck
// by the hook gives up an item if it has one left (WW cc_at_check: himo2 hit + stealItemLeft)
void zm_himo2_pre_execute(himo2_class* h) {
    if (!h->m2050.ChkAtHit()) return;
    fopAc_ac_c* hit = h->m2050.GetAtHitAc();
    if (hit != nullptr && ::fopAcM_GetGroup(hit) == ::fopAc_ENEMY_e) zm_grapple_steal(hit);
}

// Lab (once per frame from zm_actors_execute): ZM_DEV_GRAPPLE=dist,up[,aim] - a flat TP Clawshot target (Obj_HsTarget:
// its collision is Clawshot BG, underside facing down) dist ahead of him and up high, 3 s in; aim = 1: while he aims the
// hook (ROPE_SUBJECT) his aim points at its underside (as ZM_DEV_AIMAT does for the hookshot)
void zm_grapple_lab() {
    static const char* s_cfg = std::getenv("ZM_DEV_GRAPPLE");
    if (s_cfg == nullptr) return;
    static f32 s_dist = 600.0f, s_up = 500.0f;
    static int s_aim = 0, s_wait = 0;
    static bool s_done = false;
    static cXyz s_target;
    daPy_lk_c* b = daPy_getPlayerLinkActorClass();
    if (b == nullptr) return;
    if (!s_done) {
        if (++s_wait < 90) return;
        s_done = true;
        std::sscanf(s_cfg, "%f,%f,%d", &s_dist, &s_up, &s_aim);
        const s16 yaw = b->shape_angle.y;
        s_target.set(b->current.pos.x + s_dist * cM_ssin(yaw), b->current.pos.y + s_up, b->current.pos.z + s_dist * cM_scos(yaw));
        csXyz ang(0, s16(yaw + 0x8000), 0);
        const fpc_ProcID id = ::fopAcM_create(::fpcNm_Obj_HsTarget_e, 0xFFFFFFF0, &s_target, fopAcM_GetRoomNo(b), &ang, nullptr, -1);
        ::zm::dev("lab: grapple target (proc id {}) at ({:.0f}, {:.0f}, {:.0f})", int(id), s_target.x, s_target.y, s_target.z);
        return;
    }
    if (s_aim && b->mCurProc == daPy_lk_c::daPyProc_ROPE_SUBJECT_e && fopAcM_GetParam(b->mActorKeepEquip.getActor()) == 0) {
        // steered by the camera's own sight line (camera eye -> centre: his dot), half the error per frame
        camera_process_class* cam = dComIfGp_getCamera(b->mCameraInfoIdx);
        const cXyz eye = *fopCamM_GetEye_p(cam);
        const cXyz want = s_target - cXyz(0.0f, 20.0f, 0.0f) - eye;  // (the plate's underside)
        const cXyz have = *fopCamM_GetCenter_p(cam) - eye;
        const s16 dYaw = s16(cM_atan2s(want.x, want.z) - cM_atan2s(have.x, have.z));
        const s16 dPitch = s16(cM_atan2s(want.y, want.absXZ()) - cM_atan2s(have.y, have.absXZ()));
        b->shape_angle.y = b->current.angle.y = s16(b->shape_angle.y + dYaw / 2);
        b->mBodyAngle.x = s16(b->mBodyAngle.x - dPitch / 2);  // (WW: positive = looking down)
        g_zmAimPitchSet = b->mBodyAngle.x;
    } else if (s_aim) {
        g_zmAimPitchSet = 0x7FFF;
    }
}

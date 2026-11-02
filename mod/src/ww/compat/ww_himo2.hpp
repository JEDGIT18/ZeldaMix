// His Grappling Hook (tww d_a_himo2.cpp, inside namespace ww, before it in player_tu.cpp).
//
// User picks (2026-11-01): the hook latches onto TP's OVERHEAD Clawshot surfaces (BG polygons TP's Clawshot sticks
// to - dBgS ChkPolyHSStick + ChkPushPullOk, d_a_alink_hook.inc checkHookshotStickBG - facing down or well above
// him) within WW's 2200 sight; he swings, climbs and lets go as in WW. Z-locked: WW's wrap round the enemy, each
// wrap steals one item from that enemy's TP drop table (WW's counts), no damage; its hits are TP Clawshot hits.
//
// WW's hook latches only onto Kui actors (himo2 search_target, fpcNm_KUI_e: placed wooden posts / a bell); TP has
// none, so search_target asks zm_grapple_target here: the point on such a surface under his aim dot, as a stand-in
// Kui (one static actor at that point, parameters "no preset rope length": procRopeReady_init then takes WW's
// ground rule for the hang height).

// WW bosses / enemies his hook has special cases for (Gohdan, Helmaroc King, WW Bokoblin): not in TP, never found
// (their searches are off: port rules "Grappling Hook"), only the fields the dead branches touch.
struct btd_class {
    fopAc_ac_c actor;
    u8 m6190;
    u8 m6E15;
};
struct dr2_class {
    fopAc_ac_c actor;
    u8 unk_40A;
    f32 unk_414;
    s16 unk_4BA;
    s16 unk_4CA;
    bool unk_50C;
};
struct bk_class {
    fopAc_ac_c actor;
    struct {
        u8 mAction;
        u8 mMode;
    } dr;
};

struct himo2_class;
fopAc_ac_c* zm_grapple_target(himo2_class* hook, cXyz sight);  // ww_himo2.inc

// WW's Dragon Roost wind (the Helmaroc fight's): not in TP
struct daYkgr_c {
    static void hide() {}
    static void show() {}
};

// WW c_lib.cpp (TP's c_lib has MtxTrans / MtxScale only)
inline void MtxRotX(f32 rot, u8 concat) {
    if (concat == 0) {
        MTXRotRad(*calc_mtx, 'X', rot);
    } else {
        Mtx m;
        MTXRotRad(m, 'X', rot);
        MTXConcat(*calc_mtx, m, *calc_mtx);
    }
}
inline void MtxRotZ(f32 rot, u8 concat) {
    if (concat == 0) {
        MTXRotRad(*calc_mtx, 'Z', rot);
    } else {
        Mtx m;
        MTXRotRad(m, 'Z', rot);
        MTXConcat(*calc_mtx, m, *calc_mtx);
    }
}

// WW dBgS_Acch::GetOnePolyInfo (d_bg_s_acch.cpp), on TP's acch: the ground, else a wall, else the roof it touches
inline bool zm_acch_one_poly(::dBgS_Acch& a, cBgS_PolyInfo* dst) {
    if (a.ChkGroundHit()) {
        dst->SetPolyInfo(a.m_gnd);
        return false;
    }
    if (a.ChkWallHit()) {
        for (s32 i = 0; i < a.m_tbl_size; i++) {
            if (a.pm_acch_cir[i].ChkWallHit()) dst->SetPolyInfo(a.pm_acch_cir[i]);
        }
        return false;
    }
    if (a.ChkRoofHit()) {
        dst->SetPolyInfo(a.m_roof);
        return false;
    }
    return true;
}

// the rope colour (WW passes a temporary; TP's mDoExt_3DlineMat1_c::update takes GXColor&)
inline GXColor& zm_rope_color() {
    static GXColor c;
    c = {200, 0x96, 50, 0xFF};
    return c;
}

// the C stick (only read by the Helmaroc branch, never in TP)
#define CPad_GET_SUBSTICK_POS_X(p) (0.0f)
#define CPad_GET_SUBSTICK_POS_Y(p) (0.0f)

// WW's debug tuning menu (HIO): not in the game (undefined after d_a_himo2.cpp, ww_himo2.inc)
#define mDoHIO_createChild(name, node) (s8(-1))
#define mDoHIO_deleteChild(no) ((void)(no))

// The hook striking BG (himo2_bg_check): WW's wood chips on WW WOOD (2), sparks on WW STONE (3). TP numbers its surfaces
// differently (TP Link's sword, d_a_alink_cut.inc: att0 5 / 14 = wood -> chips, 2 / 10 = hard -> sparks, 8 ice, 3 sand):
// TP's wood and hard surfaces as WW's, none of WW's effects on the others
inline int zm_hook_attr(int tpAtt0) {
    if (tpAtt0 == 5 || tpAtt0 == 14) return 2;   // WW dBgS_Attr_WOOD_e
    if (tpAtt0 == 2 || tpAtt0 == 10) return 3;   // WW dBgS_Attr_STONE_e
    return 0;
}

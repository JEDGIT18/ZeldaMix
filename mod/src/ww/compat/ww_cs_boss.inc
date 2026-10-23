// Boss and miniboss demos (cutscene group D, user picks 2026-10-22). TP's boss code gives TP Link a demo
// mode, TP's procs play it; WW Link (the event puppet) is drawn with WW's own animations keyed on TP Link's
// proc, so one rule covers every boss:
//   intro, mode 23 (d_a_e_fm.cpp, d_a_b_bq.cpp, d_a_e_mk.cpp, ..., Snowpeak LV5R05BT) -> PROC_ATN_ACTOR_WAIT /
//     MOVE (TP: swordEquip, then the attention stance): WW's own sword draw (setAnimeEquipSword: upper REST,
//     the sword in his hand at its frame 7) and WW's Z-target stance ANM_ATNRS - what WW's own boss intros
//     give him (DEMO_A_WAIT, d_a_btd.cpp); a step: ATNWLS / ATNWRS by TP's side speed
//   win, mode 30 -> PROC_SWORD_UNEQUIP_SP (TP: ANM_FINISH flourish, ANM_FINISH_END sheath held at frame 13):
//     WW's own boss win (d_a_btd.cpp / d_a_bwd.cpp / d_a_bst.cpp: smile, then DEMO 29 = dProcDance, ANM_GLAD
//     the cheer) - the cheer from the start of TP's flourish, then WW's own sheath (setAnimeUnequip) and his
//     smile (dProcSmile: wait, face texture 143) while TP holds its sheathed pose
//   boss clear (BOSSCLEAR01-07, d_a_obj_bosswarp.cpp): mode 12 -> PROC_UNEQUIP (prm1 0 put away: WW's own put
//     away REST / TAKE; prm1 1 draw), mode 48 -> PROC_LOOK_UP_TO_GET_ITEM: WW's ANM_LOOKUP (dProcLookUp)

namespace {
int s_csbProc = -1;  // the TP proc this branch played last
int s_csbStep = 0;   // the win: 0 cheer, 1 sheathed and smiling
int s_csbFrames = 0; // frames into it (the cheer's length is known once its animation is in)
}  // namespace

// His sword in his hand by his own draw (unless it is there, coming, or he has none)
void zm_csb_draw(daPy_lk_c* b) {
    if (b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e || b->checkEquipAnime() || !b->checkSwordEquip()) return;
    b->setAnimeEquipSword(TRUE);
    ::zm::dev("boss demo: WW sword draw");
}

// What he holds put away by his own put-away (sword: REST, items: TAKE)
void zm_csb_put_away(daPy_lk_c* b) {
    if (b->mEquipItem == daPy_lk_c::daPyItem_NONE_e || b->checkEquipAnime()) return;
    b->setAnimeUnequip();
    ::zm::dev("boss demo: WW put away");
}

// The event puppet (ww_puppet.inc): false = not one of these procs
bool zm_puppet_csboss(daPy_lk_c* b, int tpProc, int& puppetAnm) {
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    if (tp == NULL) return false;
    // dev: ZM_DEV_EQUIP=1 gives the lab sword once Link is up (ww_lab_setup) - a boss intro at the lab's room
    // load comes before that: the sword now, as a save has it
    static bool s_devSword = [] { const char* v = std::getenv("ZM_DEV_EQUIP"); return v && *v == '1'; }();
    if (s_devSword) {
        s_devSword = false;
        ::dComIfGs_setSelectEquipSword(::dItemNo_SWORD_e);
        ::dComIfGs_setSelectEquipShield(::dItemNo_SHIELD_e);
    }
    const bool fresh = tpProc != s_csbProc;
    s_csbProc = tpProc;
    if (tpProc == ::daAlink_c::PROC_ATN_ACTOR_WAIT || tpProc == ::daAlink_c::PROC_ATN_ACTOR_MOVE) {
        if (fresh) ::zm::dev("boss demo: TP attention stance (demo {} prm1 {}) -> WW draw + atnrs", int(tp->mDemo.getDemoMode()), int(tp->mDemo.getParam1()));
        zm_csb_draw(b);
        b->m34C2 = 0;
        int anm = daPy_lk_c::ANM_ATNRS;
        f32 rate = b->m_HIO->mAtnMove.m.field_0x24;
        const f32 v = b->mNormalSpeed;
        if (tpProc == ::daAlink_c::PROC_ATN_ACTOR_MOVE && v >= 0.6f) {  // TP's side step: by his move direction
            const f32 side = cM_ssin(s16(tp->current.angle.y - tp->shape_angle.y));
            anm = side > 0.0f ? daPy_lk_c::ANM_ATNWLS : daPy_lk_c::ANM_ATNWRS;
            rate = cLib_minMaxLimit(v / 6.0f, 0.3f, 2.0f);
        }
        if (anm != puppetAnm) {
            b->setSingleMoveAnime(daPy_lk_c::daPy_ANM(anm), rate, 0.0f, -1, 5.0f);
            puppetAnm = anm;
        } else {
            b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setRate(rate);
        }
        return true;
    }
    if (tpProc == ::daAlink_c::PROC_SWORD_UNEQUIP_SP) {
        b->m34C2 = 0;
        if (fresh) {
            s_csbStep = 0;
            s_csbFrames = 0;
            b->setSingleMoveAnime(daPy_lk_c::ANM_GLAD, 1.0f, 0.0f, -1, 5.0f);  // (dProcDance_init)
            puppetAnm = daPy_lk_c::ANM_GLAD;
            ::zm::dev("boss demo: TP flourish (demo {} prm0 {}) -> WW cheer (glad)", int(tp->mDemo.getDemoMode()), int(tp->mDemo.getParam0()));
        }
        J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
        if (s_csbStep == 0 && ++s_csbFrames > 10 &&
            (puppetAnm != daPy_lk_c::ANM_GLAD || s_csbFrames > 120 || (fc.getEnd() > 2 && fc.getFrame() >= f32(fc.getEnd()) - 1.0f))) {
            s_csbStep = 1;
            zm_csb_put_away(b);
            b->setSingleMoveAnime(daPy_lk_c::ANM_WAITS, 1.0f, 0.0f, -1, 5.0f);  // (dProcSmile_init)
            b->setTextureAnime(143, 0);
            puppetAnm = daPy_lk_c::ANM_WAITS;
            ::zm::dev("boss demo: WW cheer done (TP frame {:.0f}) -> sheath + smile", tp->mUnderFrameCtrl[0].getFrame());
        }
        return true;
    }
    if (tpProc == ::daAlink_c::PROC_UNEQUIP) {
        if (fresh) {
            const int p1 = tp->mDemo.getParam1();
            ::zm::dev("boss demo: TP unequip prm1 {}", p1);
            if (p1 == 0) zm_csb_put_away(b);
            else if (p1 == 1) zm_csb_draw(b);
        }
        return false;  // (his wait / walk by TP's speed)
    }
    if (tpProc == ::daAlink_c::PROC_LOOK_UP_TO_GET_ITEM) {
        b->m34C2 = 0;
        if (fresh) {
            zm_csb_put_away(b);
            b->setSingleMoveAnime(daPy_lk_c::ANM_LOOKUP, 1.0f, 0.0f, -1, 5.0f);  // (dProcLookUp_init)
            puppetAnm = daPy_lk_c::ANM_LOOKUP;
            ::zm::dev("boss demo: TP look up to the heart -> WW lookup");
        }
        return true;
    }
    return false;
}

// Lab: ZM_DEV_BOSSCLEAR=1 - the boss warp (Obj_BossWarp, first time: param bit 27, switch 0xFF = shown) 300 in
// front of Link once he is up; in a boss stage (D_MN05A, D_MN04A, D_MN01A, D_MN10A, D_MN11A, D_MN06A, D_MN07A,
// D_MN08A) it orders that stage's BOSSCLEARxx event itself, as after the boss
void zm_csboss_lab(::daAlink_c* a) {
    static const bool s_on = [] { const char* v = std::getenv("ZM_DEV_BOSSCLEAR"); return v && *v == '1'; }();
    static int s_wait = 0;
    if (!s_on || a == NULL || s_wait < 0 || ++s_wait < 60) return;
    s_wait = -1;
    const s16 yaw = a->shape_angle.y;
    ::cXyz pos(a->current.pos.x + 300.0f * ::cM_ssin(yaw), a->current.pos.y, a->current.pos.z + 300.0f * ::cM_scos(yaw));
    ::csXyz ang(0, s16(yaw + 0x8000), 0);
    const u32 param = (1u << 27) | 0xFF00u | 0xFFu;
    const fpc_ProcID id = ::fopAcM_create(::fpcNm_Obj_BossWarp_e, param, &pos, ::fopAcM_GetRoomNo(a), &ang, nullptr, -1);
    ::zm::dev("lab: boss warp spawned (proc id {}, param {:#x})", int(id), param);
}

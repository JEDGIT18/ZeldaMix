// TP's Wooden Sword (dItemNo_WOOD_STICK_e) drawn as WWHD's Boko Stick (Boko.bfres 'boko', converted to
// models/boko.bmd). Included at the end of player_tu.cpp, after ww_body.inc. User picks 2026-11-03:
//  - LOGIC stays TP's sword: WW's sword moves run (sheets/equipment.json: WW Hero's Sword code), TP's attack power.
//  - The stick is full size (1:1) and WW's own Boko-weapon carry poses play while it is out: idle, walk, run,
//    lock-on (tww mBokoAnmIndexTable 0x00-0x14: WAITBOKO / WALKBOKO / DASHBOKO / ATNBOKO upper body, the
//    same lower body as the sword's); swings, spin, jump attack, parry are WW's sword moves with the stick as blade.
//  - Put away: not drawn, and nothing on his back (TP's Wooden Sword has no sheath: d_a_alink.cpp setSelectEquipItem /
//    draw): the Hero's Sword hilt (swgripa) and cl's sheath mesh (podA) are hidden while it is equipped.
//  - TP's wood rules (d_a_alink_cut.inc / _effect.inc / d_a_alink.cpp, checkWoodSwordEquip): wood hit sound
//    (dCcD_SE_WOOD), no sparks or chips when it strikes walls (WW's wood-weapon wall sound, JA_SE_LK_W_WEP_HIT),
//    no charge glint, no metal draw / sheathe sound (WW's item take-out sound), reach to the held model's tip
//    (TP measures it on the sword model it holds). The trail is WW's white sword trail from the stick's root to tip.
//  - TP's Wooden Sword icon stays on B (TP's HUD).
//  - Round 2 (user picks): in the spin charge and the jump attack's landing the stick tilts up at his grip just enough
//    that its tip clears the ground (WW's body pose and the 1:1 size kept, eased like the mounts); WW's green
//    parry-chance flash stays (a gameplay cue), on the stick - the charge glint / sparks and blade glow stay off.
// Where the stick sits: in the carry poses at WW's own mount for a held Boko weapon (tww setItemModel: cl_LhandA x
// transS(40, 47, 2.1) x XYZrotM(0x3E38, -0x5D4, 0x66F8) - his fists on the stick's wrap); in his sword moves the same
// grip turned onto the Hero's Sword blade line (the SWAroot joint the sword animations move, tip nsword_top), so the
// stick follows WW's swings and their trail paths; eased between the two as the carry pose blends in / out.
// Port rules (tools/ww_port_patch.py, "Wooden Sword"): anim table, hands, shield, tip / root, hit sound, wall hit,
// charge, glint, draw sounds, trail. Draw: zm::ww_wood_draw_list (hooks.cpp). Lab: ZM_DEV_EQUIP=3 (Wooden Sword +
// Wooden Shield), ZM_DEV_WOODTRACE=1 (stick / trail / lift trace), ZM_DEV_WOODNOLIFT=1 (no lift: before shots),
// ZM_DEV_WOODPARRY=1 (a parry chance whenever locked on, to see the flash). Always traced: draw / put-away sound, wall hits,
// sword hits with their TP hit-sound type, the parry flash.

namespace ww {
namespace {
const f32 kMountT[3] = {40.0f, 47.0f, 2.1f};    // tww setItemModel, daPyItem_BOKO_e
const s16 kMountR[3] = {0x3E38, -0x5D4, 0x66F8};
const Vec kStickTop = {0.0f, 0.0f, 85.0f};       // tww daBoko_c::m_top_offset (stick)
const Vec kStickRoot = {0.0f, 0.0f, -45.0f};     // tww daBoko_c::m_blur_root_offset (stick)
const Vec kBladeTop = {45.0f, -31.0f, 0.0f};     // tww nsword_top (Hero's Sword, on SWAroot)
const f32 kTipClear = 25.0f;                     // the lifted stick's tip at least this far over his feet

struct Wood {
    JKRHeap* heap = nullptr;
    J3DModelData* data = nullptr;
    J3DModel* model = nullptr;
    bool missing = false;
    bool placed = false;    // the stick was placed this frame (he holds it)
    f32 carry = 0.0f;       // 1 = carry pose mount, 0 = blade mount
    Mtx carryHand;          // the carry mount in his hand's frame
    Mtx bladeRoot;          // the blade mount in the SWAroot joint's frame
    bool mountsReady = false;
    J3DModelData* podData = nullptr;  // cl whose sheath (podA) we hid
    // the trail: the Hero's Sword trail paths' root / tip from his fist, along the blade (measured; ZM_DEV_WOODTRACE)
    f32 pathRoot = 29.5f, pathTip = 71.5f;  // (measured at swing starts: 28.9-30.6 / 71.0-72.6, 4-9 off the line)
    f32 raise = 0.0f;       // 1 = the stick tilted up at his grip (spin charge, jump attack landing)
    Mtx mtx;                // the stick's matrix this frame (his parry flash)
};
Wood s_wood;

bool wood_trace() {
    static const bool s = std::getenv("ZM_DEV_WOODTRACE") != nullptr;
    return s;
}

J3DModel* wood_model() {
    JKRHeap* heap = ::zm::ww_res_heap();
    if (!heap) return nullptr;
    if (heap != s_wood.heap) {  // HD Link (re)loaded: his heap is new
        s_wood.heap = heap;
        s_wood.data = nullptr;
        s_wood.model = nullptr;
        s_wood.missing = false;
    }
    if (s_wood.model || s_wood.missing) return s_wood.model;
    u8* bmd = ::zm::ww_res_load("models/boko.bmd");
    if (!bmd) {
        ::zm::dev("wood: models/boko.bmd missing (reconvert)");
        s_wood.missing = true;
        return nullptr;
    }
    JKRHeap* old = heap->becomeCurrentHeap();
    s_wood.data = ::dRes_info_c::loaderBasicBmd('BMDR', bmd);
    if (s_wood.data) {
        // WW hides the stick's broken piece (d_a_boko.cpp create: BOKO_JNT_CL_BOKOPIECEA_e)
        if (JUTNameTab* names = s_wood.data->getJointName()) {
            const s32 piece = names->getIndex("cl_BokoPieceA");
            if (piece >= 0 && s_wood.data->getJointNodePointer(u16(piece))->getMesh()) {
                s_wood.data->getJointNodePointer(u16(piece))->getMesh()->getShape()->hide();
            }
        }
        s_wood.model = ::mDoExt_J3DModel__create(s_wood.data, 0x80000, 0x37221222);  // his item models' diff flags
    }
    old->becomeCurrentHeap();
    if (!s_wood.model) s_wood.missing = true;
    return s_wood.model;
}

// The two mounts (constant): carry = WW's Boko mount; blade = that grip turned about his fist onto the blade line
void wood_mounts(J3DModel* blade) {
    if (s_wood.mountsReady) return;
    s_wood.mountsReady = true;
    ::mDoMtx_stack_c::transS(kMountT[0], kMountT[1], kMountT[2]);
    ::mDoMtx_stack_c::XYZrotM(kMountR[0], kMountR[1], kMountR[2]);
    MTXCopy(::mDoMtx_stack_c::get(), s_wood.carryHand);
    // SWAroot's rest place in his hand's frame (cl_SWA sits on his hand)
    Mtx rest, restInv;
    ::J3DGetTranslateRotateMtx(blade->getModelData()->getJointNodePointer(SWA_JNT_SWAROOT_JNT_e)->getTransformInfo(), rest);
    MTXInverse(rest, restInv);
    // the stick's axis and the blade's, in his hand's frame
    Vec a, b, bRoot;
    const Vec z = {0.0f, 0.0f, 1.0f};
    ::mDoMtx_multVecSR(s_wood.carryHand, &z, &a);
    ::mDoMtx_multVecSR(rest, &kBladeTop, &bRoot);
    const f32 bl = std::sqrt(bRoot.x * bRoot.x + bRoot.y * bRoot.y + bRoot.z * bRoot.z);
    b = {bRoot.x / bl, bRoot.y / bl, bRoot.z / bl};
    // the smallest turn taking a onto b, about his fist (the hand frame's origin)
    Vec axis = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    const f32 s = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    const f32 c = a.x * b.x + a.y * b.y + a.z * b.z;
    Mtx turn;
    if (s < 1e-5f) {
        MTXIdentity(turn);
    } else {
        axis = {axis.x / s, axis.y / s, axis.z / s};
        ::PSMTXRotAxisRad(turn, &axis, std::atan2(s, c));
    }
    Mtx bladeHand;
    MTXConcat(turn, s_wood.carryHand, bladeHand);
    MTXConcat(restInv, bladeHand, s_wood.bladeRoot);  // in SWAroot's frame: follows the blade's own animation
    ::zm::dev("wood: mounts ready (stick-to-blade turn {:.1f} deg)", std::atan2(s, c) * 57.29578f);
}

// the carry poses' upper-body animations (tww mBokoAnmIndexTable)
bool wood_carry_anim(const daPy_lk_c* b) {
    const u16 idx = b->m_anm_heap_upper[daPy_lk_c::UPPER_MOVE0_e].mIdx;
    return idx == dRes_INDEX_LKANM_BCK_WAITBOKO_e || idx == dRes_INDEX_LKANM_BCK_WALKBOKO_e ||
           idx == dRes_INDEX_LKANM_BCK_DASHBOKO_e || idx == dRes_INDEX_LKANM_BCK_ATNBOKO_e;
}

// cl's sheath (podA): hidden while the Wooden Sword is equipped (TP: no sheath for it)
void wood_sheath(daPy_lk_c* b, bool hide) {
    J3DModelData* d = b->mpCLModel ? b->mpCLModel->getModelData() : nullptr;
    if (!d) return;
    if (s_wood.podData && s_wood.podData != d) s_wood.podData = nullptr;  // a new body: its shapes are new
    if (hide == (s_wood.podData != nullptr)) return;
    for (J3DMaterial* m = d->getJointNodePointer(CL_JNT_CL_PODA_e)->getMesh(); m != nullptr; m = m->getNext()) {
        if (J3DShape* sh = m->getShape()) {
            if (hide) {
                sh->hide();
            } else {
                sh->show();
            }
        }
    }
    s_wood.podData = hide ? d : nullptr;
}
}  // namespace

bool zm_wood_sword() { return ::dComIfGs_getSelectEquipSword() == ::dItemNo_WOOD_STICK_e; }

u8 zm_wood_se(u8 tpSe) {
    // TP setSwordAtParam / setCylAtParam: checkWoodSwordEquip() and a sword hit sound -> dCcD_SE_WOOD
    daPy_lk_c* b = ::zm::g_body;
    if (zm_wood_sword() && b != nullptr && b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e && (tpSe ==::dCcD_SE_SWORD_STAB || tpSe == ::dCcD_SE_SWORD || tpSe == ::dCcD_SE_SWORD_RUN)) {
        return ::dCcD_SE_WOOD;
    }
    return tpSe;
}

// After his item models are placed (tww d_a_player_main.cpp, right after mSwordTopPos is set): the stick, its tip
// (his reach: the sword colliders run from m36C4 to mSwordTopPos) and its trail root
void zm_wood_frame(daPy_lk_c* b) {
    const bool wood = zm_wood_sword();
    wood_sheath(b, wood);
    s_wood.placed = false;
    if (!wood || b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e || b->mpEquipItemModel == nullptr) {
        s_wood.carry = 1.0f;  // (drawn again: from the carry pose)
        return;
    }
    J3DModel* stick = wood_model();
    if (!stick) return;
    wood_mounts(b->mpEquipItemModel);
    const f32 want = wood_carry_anim(b) ? 1.0f : 0.0f;
    s_wood.carry += std::max(-0.25f, std::min(0.25f, want - s_wood.carry));
    Mtx carry, blade, m;
    MTXConcat(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e), s_wood.carryHand, carry);
    MTXConcat(b->mpEquipItemModel->getAnmMtx(SWA_JNT_SWAROOT_JNT_e), s_wood.bladeRoot, blade);
    if (s_wood.carry >= 1.0f) {
        MTXCopy(carry, m);
    } else if (s_wood.carry <= 0.0f) {
        MTXCopy(blade, m);
    } else {
        Quaternion qa, qb, q;
        C_QUATMtx(&qa, blade);
        C_QUATMtx(&qb, carry);
        C_QUATSlerp(&qa, &qb, &q, s_wood.carry);
        MTXQuat(m, &q);
        for (int r = 0; r < 3; r++) m[r][3] = blade[r][3] + (carry[r][3] - blade[r][3]) * s_wood.carry;
    }
    // User pick 2026-11-03: in the spin charge and the jump attack's landing WW's sword poses put the 1:1 stick's tip in
    // the ground - there the stick tilts up at his grip just enough that its tip clears the ground (WW's body pose kept)
    // (also the slash that leads into the charge: a cut with B still held, tww daPyFlg0_UNK4 - it drags the tip along
    // the ground as he goes into the charge pose). Lab: ZM_DEV_WOODNOLIFT=1 turns it off (before / after shots).
    static const bool s_noLift = std::getenv("ZM_DEV_WOODNOLIFT") != nullptr;
    const int proc = b->mCurProc;
    const bool chargeLeadIn = b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK4) &&
                              (proc == daPy_lk_c::daPyProc_CUT_A_e || proc == daPy_lk_c::daPyProc_CUT_F_e ||
                               proc == daPy_lk_c::daPyProc_CUT_R_e || proc == daPy_lk_c::daPyProc_CUT_L_e);
    const bool lift = !s_noLift && (proc == daPy_lk_c::daPyProc_CUT_TURN_CHARGE_e || proc == daPy_lk_c::daPyProc_CUT_TURN_MOVE_e ||
                                    proc == daPy_lk_c::daPyProc_JUMP_CUT_LAND_e || chargeLeadIn);
    s_wood.raise += std::max(-0.25f, std::min(0.25f, (lift ? 1.0f : 0.0f) - s_wood.raise));
    if (s_wood.raise > 0.0f) {
        cXyz fist, tip;
        ::mDoMtx_multVecZero(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e), &fist);
        ::mDoMtx_multVec(m, &kStickTop, &tip);
        cXyz d = tip - fist;
        const f32 len = d.abs();
        if (len > 1.0f) {
            d *= 1.0f / len;
            const f32 floorY = b->current.pos.y + kTipClear;
            const f32 pitch = std::asin(std::max(-1.0f, std::min(1.0f, d.y)));
            const f32 need = std::asin(std::max(-1.0f, std::min(1.0f, (floorY - fist.y) / len)));
            const f32 angle = std::max(0.0f, need - pitch) * s_wood.raise;
            Vec axis = {-d.z, 0.0f, d.x};  // d x up: turning about it lifts d toward up
            const f32 al = std::sqrt(axis.x * axis.x + axis.z * axis.z);
            if (angle > 0.0f && al > 1e-4f) {
                axis.x /= al;
                axis.z /= al;
                Mtx rot, lifted;
                ::PSMTXRotAxisRad(rot, &axis, angle);
                ::mDoMtx_stack_c::transS(fist.x, fist.y, fist.z);
                ::mDoMtx_stack_c::concat(rot);
                ::mDoMtx_stack_c::transM(-fist.x, -fist.y, -fist.z);
                MTXConcat(::mDoMtx_stack_c::get(), m, lifted);
                MTXCopy(lifted, m);
                if (wood_trace()) {
                    cXyz tip2;
                    ::mDoMtx_multVec(m, &kStickTop, &tip2);
                    ::zm::dev("wood: lift proc {} by {:.1f} deg (weight {:.2f}): tip {:.0f} -> {:.0f} over his feet", proc,
                        angle * 57.29578f, s_wood.raise, tip.y - b->current.pos.y, tip2.y - b->current.pos.y);
                }
            }
        }
    }
    MTXCopy(m, s_wood.mtx);
    stick->setBaseTRMtx(m);
    stick->calc();
    s_wood.placed = true;
    ::mDoMtx_multVec(m, &kStickTop, &b->mSwordTopPos);
    ::mDoMtx_multVec(m, &kStickRoot, &b->m36C4);
    // his sword colliders' hits this frame, with their TP hit-sound type (dCcD_SE_WOOD = 5)
    for (int i = 0; i < 3; i++) {
        if (b->mAtCps[i].ChkAtHit()) {
            ::fopAc_ac_c* hit = b->mAtCps[i].GetAtHitAc();
            ::zm::dev("wood: hit {} (profile {:#x}) se {} (TP dCcD_SE_WOOD = {})", (const void*)hit, hit ? int(::fopAcM_GetName(hit)) : -1,
                int(b->mAtCps[i].GetAtSe()), int(::dCcD_SE_WOOD));
            break;
        }
    }
    if (wood_trace()) {
        static int s_n = 0;
        if ((s_n++ % 15) == 0) {
            ::zm::dev("wood: proc {} carry {:.2f} tip ({:.0f},{:.0f},{:.0f}) root ({:.0f},{:.0f},{:.0f})", int(b->mCurProc),
                s_wood.carry, b->mSwordTopPos.x, b->mSwordTopPos.y, b->mSwordTopPos.z, b->m36C4.x, b->m36C4.y, b->m36C4.z);
        }
    }
}

// His sword trail (daPy_swBlur_c, WW's swing paths: tip, root pairs along the Hero's Sword blade) moved onto the
// stick: root -> the stick's trail root, tip -> its tip, along each pair's own line. WW's trail top rate is 0 for
// it (getBlurTopRate, as for WW's Boko stick).
void zm_wood_blur(cXyz& top, cXyz& root) {
    daPy_lk_c* b = ::zm::g_body;
    if (b == nullptr || !zm_wood_sword() || b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) return;
    // distances from his fist along the stick (its fist sits 61.5 from the grip end at z -87; root z -45, tip z 85)
    const f32 rootD = kStickRoot.z + 61.5f, tipD = kStickTop.z + 61.5f;
    const f32 span = s_wood.pathTip - s_wood.pathRoot;
    if (span < 1.0f) return;
    const f32 ka = (rootD - s_wood.pathRoot) / span, kb = (tipD - s_wood.pathRoot) / span;
    const cXyz d = top - root;
    if (wood_trace()) {
        static int s_n = 0;
        if ((s_n++ % 40) == 0) {
            cXyz fist;
            ::mDoMtx_multVecZero(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e), &fist);
            const f32 len = d.abs();
            const cXyz u = d * (1.0f / len);
            const cXyz rf = root - fist;
            const f32 along = rf.x * u.x + rf.y * u.y + rf.z * u.z;  // the path root along its line, from his fist's foot
            ::zm::dev("wood blur: path root {:.1f} tip {:.1f} along the line from his fist (off the line {:.1f}, len {:.1f})", along,
                along + len, (rf - u * along).abs(), len);
        }
    }
    const cXyz r0 = root;
    root = r0 + d * ka;
    top = r0 + d * kb;
}

// setLightSaver with the Wooden Sword (user pick 2026-11-03): no blade glow or glint (TP: none for the Wooden Sword),
// but WW's green parry-chance flash stays - a gameplay cue - on the stick. tww: in the parry chance (checkChanceMode)
// with A = Parry, once per 30 frames (m355C): LIGHTSAVER01 in g_prm1 green and a rumble.
BOOL zm_wood_parry_flash(daPy_lk_c* b) {
    if (!zm_wood_sword() || b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) return FALSE;
    // Lab: ZM_DEV_WOODPARRY=1 - a parry chance whenever he is locked on (the mod has no WW parry chance yet: the
    // ww_enemy_bt_* battle windows are stand-ins, sheets/buttons.json "parry" planned), to see the flash
    static const bool s_devChance = std::getenv("ZM_DEV_WOODPARRY") != nullptr;
    const bool chance = s_devChance ? b->mpAttnActorLockOn != NULL
                                    : (b->checkChanceMode() && dComIfGp_getDoStatus() == dActStts_PARRY_e);
    if (s_wood.placed && !b->checkDemoSwordNoDraw(0) && chance && b->m355C == 0) {
        static const GXColor g_prm1 = {0x80, 0xFF, 0x64, 0xFF};
        JPABaseEmitter* e = dComIfGp_particle_setP1(dPa_name::ID_AK_JN_LIGHTSAVER01, &b->current.pos, NULL, NULL, 0xFF, NULL, -1,
                                                    &g_prm1, &g_prm1, NULL);
        dComIfGp_getVibration().StartShock(6, 1, cXyz(0.0f, 1.0f, 0.0f));
        if (e != NULL) {
            // on the stick, its length along the flash's x (WW puts it on the blade joint, blade along x)
            ::mDoMtx_stack_c::copy(s_wood.mtx);
            ::mDoMtx_stack_c::transM(0.0f, 0.0f, 20.0f);
            ::mDoMtx_stack_c::YrotM(-0x4000);
            e->setGlobalRTMatrix(::mDoMtx_stack_c::get());
            b->m355C = 0x1e;
        }
        ::zm::dev("wood: parry-chance flash on the stick (LIGHTSAVER01 green, emitter {})", (const void*)e);
    }
    if (b->m355C > 0 && !b->checkChanceMode()) b->m355C--;
    return TRUE;
}

// Draw / put-away with the Wooden Sword: WW's item take-out sound, not the metal sword sounds (TP: Z2SE_AL_ITEM_TAKEOUT_FAST)
u32 zm_wood_draw_se(u32 se) {
    if (!zm_wood_sword()) return se;
    ::zm::dev("wood: {} sound {:#x} (WW JA_SE_LK_ITEM_TAKEOUT) instead of {:#x} (WW metal {})",
        se == u32(JA_SE_LK_SW_PULLOUT_S) ? "draw" : "put-away", u32(JA_SE_LK_ITEM_TAKEOUT), se,
        se == u32(JA_SE_LK_SW_PULLOUT_S) ? "JA_SE_LK_SW_PULLOUT_S" : "JA_SE_LK_SW_PUTIN_S");
    return JA_SE_LK_ITEM_TAKEOUT;
}

// The stick striking a wall (tww changeCutReverseProc): WW's wood-weapon sound as for WW's Boko stick; the port rule
// skips the sparks / chips (TP: no wall effects for the Wooden Sword)
bool zm_wood_wall_hit(daPy_lk_c* b) {
    if (!zm_wood_sword() || b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) return false;
    ::zm::dev("wood: wall hit at ({:.0f},{:.0f},{:.0f}) - sound {:#x} (WW JA_SE_LK_W_WEP_HIT, wood weapon), no sparks / chips",
        b->mLinkLinChk.GetCrossP()->x, b->mLinkLinChk.GetCrossP()->y, b->mLinkLinChk.GetCrossP()->z, u32(JA_SE_LK_W_WEP_HIT));
    return true;
}
}  // namespace ww

namespace zm {
// His draw list (hooks.cpp, after ww_body_draw_list): with the Wooden Sword, the stick instead of the Hero's Sword
// blade while he holds it; no hilt, glow or stab flash (TP: no sheath, no glint); nothing at all when put away.
void ww_wood_draw_list(J3DModel** list, bool* update, bool* effect, int* n) {
    ww::daPy_lk_c* b = g_body;
    if (b == nullptr || !ww::zm_wood_sword()) return;
    J3DModel* stick = ww::s_wood.placed ? ww::s_wood.model : nullptr;
    int k = 0;
    for (int i = 0; i < *n; i++) {
        J3DModel* m = list[i];
        if (m == b->mpEquippedSwordModel || m == b->mpSwordModel1 || m == b->mpSwordTipStabModel || m == b->mpPodmsModel) continue;
        if (m == b->mpEquipItemModel && b->mEquipItem == ww::daPy_lk_c::daPyItem_SWORD_e) {
            if (!stick) continue;
            m = stick;  // placed and calculated in his frame (zm_wood_frame)
            update[i] = false;
            effect[i] = false;
        }
        list[k] = m;
        update[k] = update[i];
        effect[k] = effect[i];
        k++;
    }
    *n = k;
}

// Lab: ZM_DEV_EQUIP=3 - TP's Wooden Sword and Wooden Shield, once per Link, TP Link's models too (his draw hook)
void ww_wood_lab(daAlink_c* link) {
    static const bool s_on = [] { const char* v = std::getenv("ZM_DEV_EQUIP"); return v && *v == '3'; }();
    static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
    static int s_frames = 0;
    if (!s_on || link == nullptr || s_done == fopAcM_GetID(link)) return;
    if (++s_frames < 30) return;
    s_done = fopAcM_GetID(link);
    s_frames = 0;
    ::dComIfGs_onItemFirstBit(::dItemNo_WOOD_STICK_e);
    ::dComIfGs_onItemFirstBit(::dItemNo_WOOD_SHIELD_e);
    ::dComIfGs_setSelectEquipSword(::dItemNo_WOOD_STICK_e);
    ::dComIfGs_setSelectEquipShield(::dItemNo_WOOD_SHIELD_e);
    link->setSelectEquipItem(FALSE);
    dev("lab: equipped TP Wooden Sword and Wooden Shield");
}
}  // namespace zm

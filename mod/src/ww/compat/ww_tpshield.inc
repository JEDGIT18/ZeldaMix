// TP's wooden shields on WW Link (decision D10, 2026-11-21: TP's own shield model toon-lit, TP's burn rule).
// Included at the end of player_tu.cpp, after ww_body.inc.
//
// TP (d_a_player.cpp / d_a_alink_swindow.inc): two wooden shields - the Ordon Shield (dItemNo_WOOD_SHIELD_e 0x2A,
// "carving": archive CWShd, model al_shb) and the shop Wooden Shield (dItemNo_SHIELD_e 0x2B: SWShd, al_shc), two
// models; checkWoodShieldEquip is true for both. The Hylian Shield (HyShd al_sha) is not wood and stays as today:
// WW Link carries his Mirror Shield for it (sheets/equipment.json), untouched here.
//
// LOOK: TP's model, toon-shaded like his other TP gear (ww_sling.inc zm_toon_model_data), drawn where WW puts his
// Hero's Shield (sha) in every state - hand, back, guard (its shield animation atngsha moves sha's root joint: the
// TP model follows that joint), rolls, Epona, swimming, the Collection screen's preview - lined up on the Hero's face
// and sized like it (as his Wooden Sword is sized like the Hero's Sword).
//
// LOGIC (TP, d_a_alink_damage.inc / d_a_alink.cpp / d_a_alink_guard.inc / d_a_alink_effect.inc):
// - Catches fire when a fire blow (dCcD_MTRL_FIRE) hits it in his hand (TG shield hit, not in the guard slip, not
//   while the Magic Armor takes the damage): timer field_0x2fcb = 120, Z2SE_AL_BURN_START. Also when a fire arrow
//   sticks in it (d_a_e_arrow -> setArrowShieldActor: TP's own code sets the timer on TP Link).
// - Burns while it is in his hand above water: -1 a frame; flames ZI_J_LK_SH_BURN_A/B on the shield, the
//   Z2SE_AL_BURNING loop, the shield darkened (TevColor down to -32). Put on his back or in water: it goes out.
// - At 0: the shield is gone - dMeter2Info_setShield(NONE, true) (equip none, its item bit off), arrows stuck in it
//   fall (stickArrowIncrement(1)), burn-out puff ZI_J_LK_SH_BURN_C/D, "Your shield burned up..." (message 2047,
//   90 frames), Z2SE_AL_WOOD_SHIELD_BURN; in a LV2 save-table stage (Goron Mines) without the Hylian Shield owned:
//   switch 0x6F on.
// - Guard sound with a wooden shield: TP's setGuardSe - the blow's hit sound against wood (startCollisionSE(hit,
//   0x29), no rebound; bombs Z2SE_HIT_METAL_WEAPON) instead of WW's metal clang.
// TP Link's own fields carry the state (field_0x2fcb, field_0x3260 flames, stuck arrows): his shield matrix is set to
// WW Link's TP shield each frame, so TP's arrows that stick in it (setArrowShieldPos -> getShieldMtx) sit on it.
// Not on TP's event frames (the puppet: TP's own execute runs his burn rule then).
//
// Port rules (tools/ww_port_patch.py "TP wooden shields"): zm_tpshield_frame after his item models, zm_tpshield_guard
// in his guard clang. ww_body.inc: zm_tpshield_pre before his execute. Draw: zm::ww_tpshield_draw_list (hooks.cpp,
// the preview in ww_linkswitch.inc), burning tint zm::ww_tpshield_tint (hooks.cpp).
// Lab: ZM_DEV_SHIELD=ordon|wooden|hylian|none (equip that shield once; WW and TP Link labs), ZM_DEV_SHIELDTUNE=<file>
// (live placement lines, re-read every 30 frames: HAND / BACK tx ty tz rxDeg ryDeg rzDeg, SCALE s, BOTH 1 = the Hero's
// Shield drawn too, BURN n = set the burn timer to n once), ZM_DEV_SHIELDTRACE=1 (placement every second).
// Always traced: model loads, burn start / out / put out, guard sounds, stuck arrows let go.

namespace ww {
namespace {
struct TpShieldKind {
    const char* arc;
    const char* bmd;
    const char* name;
};
const TpShieldKind kTpShields[2] = {
    {"/res/Object/CWShd.arc", "al_shb.bmd", "Ordon Shield"},
    {"/res/Object/SWShd.arc", "al_shc.bmd", "Wooden Shield"},
};

// Placement on the Hero's Shield root joint (sharoot): there his face is centred at (3.8, -7.7, 5.2) (where sha's four
// face pieces sha1-4 sit), up +y, out +z; TP's model: hand at its origin, up +y (the point at -y), out +z, face centre
// (-15, 0, 18) (TP's arrow centre, d_a_alink_guard.inc getArrowShieldOffset). Same axes, so the TP face centre goes on
// the Hero's: t = (3.8, -7.7, 5.2) - scale * (-15, 0, 18). Scale 0.8: as big as the Hero's Shield on him (TP's round
// shield ~60 across, the Hero's ~45 tall / ~31 wide; checked over it in the lab with ZM_DEV_SHIELDTUNE BOTH 1).
struct TpShieldTune {
    f32 hand[6] = {15.8f, -7.7f, -9.2f, 0.0f, 0.0f, 0.0f};
    f32 back[6] = {15.8f, -7.7f, -9.2f, 0.0f, 0.0f, 0.0f};
    f32 scale = 0.8f;
    f32 gain = 2.0f;  // lit mid-tone gain (D71, tpshield_gain)
    bool both = false;
    int burn = -1;
};
TpShieldTune s_shdTune;

struct TpShield {
    JKRHeap* heap = nullptr;
    J3DModelData* data[2] = {};
    J3DModel* model[2] = {};
    bool missing[2] = {};
    f32 gain[2] = {0.0f, 0.0f};  // toon gain applied to each (tpshield_gain)
    int cur = -1;         // the TP shield placed this frame (0 Ordon, 1 Wooden), -1 none
    bool inHand = false;  // ... in his hand (TP: its collision on; burning goes on)
    Mtx mtx;
    bool preFire = false;    // zm_tpshield_pre started the fire this frame (trace)
    bool arrowReset = false;  // TP's STICK_ARROW_RESET set by us last frame (TP clears it in its execute)
};
TpShield s_shd;

int tpshield_kind() {
    const u8 s = ::dComIfGs_getSelectEquipShield();
    return s == ::dItemNo_WOOD_SHIELD_e ? 0 : s == ::dItemNo_SHIELD_e ? 1 : -1;
}

void tpshield_tune_read() {
    static const char* s_path = std::getenv("ZM_DEV_SHIELDTUNE");
    static int s_n = 0;
    if (s_path == nullptr || (s_n++ % 30) != 0) return;
    FILE* f = std::fopen(s_path, "r");
    if (f == nullptr) return;
    char line[160];
    bool backSet = false;
    TpShieldTune t = s_shdTune;
    t.burn = -1;
    while (std::fgets(line, sizeof(line), f)) {
        f32 v[6];
        if (std::sscanf(line, "HAND %f %f %f %f %f %f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 6) {
            std::memcpy(t.hand, v, sizeof(v));
        } else if (std::sscanf(line, "BACK %f %f %f %f %f %f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 6) {
            std::memcpy(t.back, v, sizeof(v));
            backSet = true;
        } else if (std::sscanf(line, "SCALE %f", &v[0]) == 1) {
            t.scale = v[0];
        } else if (std::sscanf(line, "GAIN %f", &v[0]) == 1) {
            t.gain = v[0];
        } else if (int i = 0; std::sscanf(line, "BOTH %d", &i) == 1) {
            t.both = i != 0;
        } else if (std::sscanf(line, "BURN %d", &i) == 1) {
            t.burn = i;
        }
    }
    std::fclose(f);
    if (!backSet) std::memcpy(t.back, t.hand, sizeof(t.hand));
    static int s_lastBurn = -1;
    const bool changed = std::memcmp(t.hand, s_shdTune.hand, sizeof(t.hand)) != 0 || std::memcmp(t.back, s_shdTune.back, sizeof(t.back)) != 0 ||
                         t.scale != s_shdTune.scale || t.gain != s_shdTune.gain || t.both != s_shdTune.both;
    const int burn = t.burn;
    s_shdTune = t;
    if (changed) {
        ::zm::dev("shield tune: hand {:.2f} {:.2f} {:.2f} {:.0f} {:.0f} {:.0f} back {:.2f} {:.2f} {:.2f} {:.0f} {:.0f} {:.0f} scale {:.3f} gain {:.2f} both {}",
                  t.hand[0], t.hand[1], t.hand[2], t.hand[3], t.hand[4], t.hand[5], t.back[0], t.back[1], t.back[2], t.back[3], t.back[4],
                  t.back[5], t.scale, t.gain, int(t.both));
    }
    if (burn != s_lastBurn) {
        s_lastBurn = burn;
        if (burn > 0) {
            if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
                a->field_0x2fcb = u8(burn);
                s_shd.preFire = true;  // (not TP's own code: the trace below must not say so)
                ::zm::dev("shield tune: burn timer set to {}", burn);
            }
        }
    }
}

// dev (ZM_DEV_SHIELDTRACE): a model's materials - colour channel 0, colours, TEV stages (raw)
void tpshield_dump(J3DModelData* d, const char* what) {
    for (u16 i = 0; i < d->getMaterialNum(); i++) {
        J3DMaterial* m = d->getMaterialNodePointer(i);
        J3DColorBlock* cb = m->getColorBlock();
        J3DTevBlock* tev = m->getTevBlock();
        J3DColorChan* c0 = cb->getColorChan(0);
        const J3DGXColor* mc = cb->getMatColor(0);
        const J3DGXColor* ac = cb->getAmbColor(0);
        ::zm::dev("shield mat {} {}: chans {} c0 en {} mat {} amb {} lights {:#x} | mat {} {} {} amb {} {} {} | stages {} tex {} {}", what, i,
                  int(cb->getColorChanNum()), c0 ? int(c0->getEnable()) : -1, c0 ? int(c0->getMatSrc()) : -1, c0 ? int(c0->getAmbSrc()) : -1,
                  c0 ? int(c0->getLightMask()) : -1, mc ? int(mc->r) : -1, mc ? int(mc->g) : -1, mc ? int(mc->b) : -1, ac ? int(ac->r) : -1,
                  ac ? int(ac->g) : -1, ac ? int(ac->b) : -1, int(tev->getTevStageNum()), int(tev->getTexNo(0)), int(tev->getTexNo(1)));
        for (u32 st = 0; st < tev->getTevStageNum(); st++) {
            const u8* r = (const u8*)tev->getTevStage(st);
            const J3DTevOrder* o = tev->getTevOrder(st);
            ::zm::dev("shield mat {} {} stage {}: {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} order {} {} {} ksel {} {}", what, i, st, r[0], r[1],
                      r[2], r[3], r[4], r[5], r[6], r[7], o ? int(o->mTexCoord) : -1, o ? int(o->getTexMap()) : -1, o ? int(o->mColorChan) : -1,
                      int(tev->getTevKColorSel(st)), int(tev->getTevKAlphaSel(st)));
        }
        for (u32 r = 0; r < 4; r++) {
            const J3DGXColorS10* c = tev->getTevColor(r);
            const J3DGXColor* kc = tev->getTevKColor(r);
            ::zm::dev("shield mat {} {} C{} {} {} {} {} K{} {} {} {} {}", what, i, r, c ? int(c->r) : -1, c ? int(c->g) : -1, c ? int(c->b) : -1,
                      c ? int(c->a) : -1, r, kc ? int(kc->r) : -1, kc ? int(kc->g) : -1, kc ? int(kc->b) : -1, kc ? int(kc->a) : -1);
        }
    }
}

// D71: TP's shield textures are dark wood; toon-lit (albedo x band x TP's light x 4) the shield came out near black-brown
// against TP's tan in the same light. The knob is the material's toon band, per material, nothing global: the band's lit
// level is read from the free TEV colour register C1 instead of ONE (stage 0: lerp(K1 shadow, C1 lit, ramp)), stage 2
// (albedo x tone + C0) outputs x2, and C1 / K1 carry gain / 2 - so lit and shadow tones both scale by the gain, the toon
// banding and TP's colours stay, the GX clamp caps highlights. (C0 - TP's TevColor flashes - comes out x2 too: the burn
// darkening halves its value to stay TP's.) Gain 2.0 from TP Link's vs WW Link's shield face median luma (gain 1): ranch
// daylight 80 vs 46, Faron Woods path (dim) 133 vs 56 (at 1.7: 95) - 2.0 puts both within ~15 % (TP's forest light reaches its
// shield through TP's light 1, which his toon materials leave out of channel 0: the darker the scene, the more TP leads).
void tpshield_gain(J3DModelData* d, f32 gain) {
    const f32 h = gain * 0.5f;
    auto c8 = [](f32 v) { return u8(v < 0.0f ? 0.0f : v > 255.0f ? 255.0f : v); };
    for (u16 i = 0; i < d->getMaterialNum(); i++) {
        J3DMaterial* m = d->getMaterialNodePointer(i);
        J3DTevBlock* tev = m->getTevBlock();
        if (tev->getTevStageNum() != 4 || tev->getTexNo(1) == 0xFFFF) continue;  // (HD's toon recipe only: zm_toon_material simple)
        J3DTevStage s0 = *tev->getTevStage(0);
        s0.setTevColorAB(0xE /* KONST: K1 shadow */, 0x4 /* C1: lit */);
        tev->setTevStage(0, s0);
        J3DTevStage s2 = *tev->getTevStage(2);
        s2.setTevColorOp(0, 0, 1 /* x2 */, 1, 0);
        tev->setTevStage(2, s2);
        const s16 lit = s16(255.0f * h + 0.5f);
        J3DGXColorS10 c1;
        c1.r = c1.g = c1.b = lit;
        c1.a = 255;
        tev->setTevColor(1, c1);
        J3DGXColor k1;
        k1.r = c8(140.0f * h); k1.g = c8(140.0f * h); k1.b = c8(150.0f * h); k1.a = 255;  // (HD's shadow band 140,140,150)
        tev->setTevKColor(1, k1);
        if (m->getSharedDisplayListObj() != nullptr) {
            m->mSharedDLObj = nullptr;
            m->newSingleSharedDisplayList(m->countDLSize());
            m->makeSharedDisplayList();
        }
    }
}

// TP's shield model data (read fresh from its archive on the disc, as the Wooden Sword's: TP Link's loaded copy is
// TP's own and already turned into his models), shaded like his HD models; once into his resource heap
J3DModel* tpshield_model(daPy_lk_c* b, int k) {
    JKRHeap* heap = ::zm::ww_res_heap();
    if (!heap) return nullptr;
    if (heap != s_shd.heap) {  // HD Link (re)loaded: his heap is new
        s_shd = TpShield{};
        s_shd.heap = heap;
    }
    if (s_shd.model[k] || s_shd.missing[k]) return s_shd.model[k];
    s_shd.missing[k] = true;
    const TpShieldKind& kind = kTpShields[k];
    JKRHeap* old = mDoExt_setCurrentHeap(heap);
    constexpr u32 kSize = 0x6000;  // al_shb.bmd 0x3AC0, al_shc.bmd 0x4200
    u8* bmd = (u8*)heap->alloc(kSize, 0x20);
    u32 got = 0;
    if (bmd != nullptr) {
        if (JKRArchive* arc = JKRArchive::mount(kind.arc, JKRArchive::MOUNT_DVD, heap, JKRArchive::MOUNT_DIRECTION_HEAD)) {
            got = arc->readResource(bmd, kSize, u32(0), kind.bmd);
            arc->unmount();
        }
    }
    if (got != 0) s_shd.data[k] = (J3DModelData*)::dRes_info_c::loaderBasicBmd('BMWR', bmd);
    if (s_shd.data[k] != nullptr) {
        if (std::getenv("ZM_DEV_SHIELDTRACE")) tpshield_dump(s_shd.data[k], "TP's");
        static const bool s_noToon = std::getenv("ZM_DEV_SHIELDNOTOON") != nullptr;  // dev: TP's own materials (look checks)
        const int n = s_noToon ? 0 : zm_toon_model_data(b, s_shd.data[k], heap);
        if (n > 0) {
            j3dSys.setTexture(s_shd.data[k]->getTexture());  // (its display lists load this model's textures)
            tpshield_gain(s_shd.data[k], s_shdTune.gain);
            s_shd.gain[k] = s_shdTune.gain;
        }
        if (std::getenv("ZM_DEV_SHIELDTRACE")) tpshield_dump(s_shd.data[k], "toon");
        s_shd.model[k] = ::mDoExt_J3DModel__create(s_shd.data[k], 0x80000, 0x37221222);  // his item models' diff flags
        ::zm::dev("shield: TP's {} ({} from {}, {} bytes), {} of {} materials toon-shaded", kind.name, kind.bmd, kind.arc, got, n,
                  int(s_shd.data[k]->getMaterialNum()));
    } else {
        ::zm::dev("shield: {} not read from {} ({} bytes) - the Hero's Shield stays", kind.bmd, kind.arc, got);
    }
    mDoExt_setCurrentHeap(old);
    s_shd.missing[k] = s_shd.model[k] == nullptr;
    return s_shd.model[k];
}

void tpshield_stick_arrows(::daAlink_c* a, int all) {
    int before = 0;
    for (int i = 0; i < 16; i++) before += a->mShieldArrowIDs[i] != fpcM_ERROR_PROCESS_ID_e ? 1 : 0;
    a->stickArrowIncrement(all);
    if (a->checkResetFlg0(::daPy_py_c::RFLG0_STICK_ARROW_RESET)) {
        s_shd.arrowReset = true;
        int after = 0;
        for (int i = 0; i < 16; i++) after += a->mShieldArrowIDs[i] != fpcM_ERROR_PROCESS_ID_e ? 1 : 0;
        ::zm::dev("shield: {} arrows stuck in it let go ({})", before - after, all ? "all: shield gone / not wood" : "on his back");
    }
}

// TP setWoodShieldBurnEffect / setWoodShieldBurnOutEffect on WW Link's TP shield (sized with it)
void tpshield_flames(::daAlink_c* a) {
    static const u16 kName[2] = {::ID_ZI_J_LK_SH_BURN_A, ::ID_ZI_J_LK_SH_BURN_B};
    const JGeometry::TVec3<f32> sc(s_shdTune.scale, s_shdTune.scale, s_shdTune.scale);
    for (int i = 0; i < 2; i++) {
        if (::JPABaseEmitter* e = a->setEmitter(&a->field_0x3260[i], kName[i], &a->current.pos, NULL)) {
            e->setGlobalRTMatrix(s_shd.mtx);
            e->setGlobalScale(sc);
        }
    }
    a->seStartOnlyReverbLevel(::Z2SE_AL_BURNING);
}

void tpshield_burn_out(::daAlink_c* a, daPy_lk_c* b) {
    static const u16 kName[2] = {::ID_ZI_J_LK_SH_BURN_C, ::ID_ZI_J_LK_SH_BURN_D};
    const u8 was = ::dComIfGs_getSelectEquipShield();
    ::dMeter2Info_setShield(::dItemNo_NONE_e, true);
    tpshield_stick_arrows(a, 1);
    const JGeometry::TVec3<f32> sc(s_shdTune.scale, s_shdTune.scale, s_shdTune.scale);
    for (int i = 0; i < 2; i++) {
        if (::JPABaseEmitter* e = ::dComIfGp_particle_setColor(kName[i], &a->current.pos, &a->tevStr, NULL, NULL, 0.0f, -1)) {
            e->setGlobalRTMatrix(s_shd.mtx);
            e->setGlobalScale(sc);
        }
    }
    a->field_0x2fcb = 1;
    a->clearWoodShieldBurnEffect();
    ::dMeter2Info_setFloatingMessage(2047, 90, false);  // "Your shield burned up..."
    bool sw = false;
    if (::dStage_stagInfo_GetSaveTbl(::dComIfGp_getStage()->getStagInfo()) == ::dStage_SaveTbl_LV2 &&
        !::dComIfGs_isItemFirstBit(::dItemNo_HYLIA_SHIELD_e)) {
        ::fopAcM_onSwitch(a, 0x6F);
        sw = true;
    }
    a->seStartOnlyReverb(::Z2SE_AL_WOOD_SHIELD_BURN);
    ::zm::dev("shield: burned up (TP) - {:#x} -> equip {:#x}, item bit {:#x} {}, message 2047, Z2SE_AL_WOOD_SHIELD_BURN{} | proc {} at ({:.0f},{:.0f},{:.0f})",
              int(was), int(::dComIfGs_getSelectEquipShield()), int(was), ::dComIfGs_isItemFirstBit(was) ? "still on" : "off",
              sw ? ", switch 0x6F on (LV2)" : "", int(b->mCurProc), b->current.pos.x, b->current.pos.y, b->current.pos.z);
}

void tpshield_put_out(::daAlink_c* a, const char* why) {
    if (a->field_0x2fcb == 0) return;
    ::zm::dev("shield: fire out ({}) at timer {}", why, int(a->field_0x2fcb));
    a->clearWoodShieldBurnEffect();
}

// Lab: ZM_DEV_SHIELD=ordon|wooden|hylian|none - that shield equipped (and owned) once per Link, 40 frames in
// (after ZM_DEV_EQUIP's at 30); TP Link reloads his shield model (setShieldChange)
void tpshield_lab(::daAlink_c* link) {
    static const char* s_v = std::getenv("ZM_DEV_SHIELD");
    static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
    static int s_frames = 0;
    if (s_v == nullptr || link == nullptr || s_done == fopAcM_GetID(link)) return;
    if (++s_frames < 40) return;
    s_done = fopAcM_GetID(link);
    s_frames = 0;
    u8 item = ::dItemNo_NONE_e;
    if (std::strcmp(s_v, "ordon") == 0) item = ::dItemNo_WOOD_SHIELD_e;
    if (std::strcmp(s_v, "wooden") == 0) item = ::dItemNo_SHIELD_e;
    if (std::strcmp(s_v, "hylian") == 0) item = ::dItemNo_HYLIA_SHIELD_e;
    if (item != ::dItemNo_NONE_e) ::dComIfGs_onItemFirstBit(item);
    ::dMeter2Info_setShield(item, false);
    link->setShieldChange();
    ::zm::dev("lab: shield {} ({:#x}) equipped", s_v, int(item));
}

// (TP reloads its shield model only in the Collection screen's preview, statusWindowExecute: the lab does it)
void tpshield_lab_load(::daAlink_c* link) {
    static const bool s_on = std::getenv("ZM_DEV_SHIELD") != nullptr || std::getenv("ZM_DEV_SHIELDSWAP") != nullptr;
    if (s_on && link != nullptr && link->getShieldChangeWaitTimer() != 0 && link->loadShieldModelDVD()) {
        ::zm::dev("lab: TP Link's shield model reloaded");
    }
}

// Lab: ZM_DEV_SHIELDFIRE=secs[,dist] - one of TP's fire columns (Obj_FirePillar, Goron Mines' jets: fire material) dist
// (default 170) in front of Link that long after he starts, or (secs < 0) once L / R has been held -secs seconds;
// ZM_DEV_SHIELDSWAP=secs:shield[,secs:shield...] - the shield changed then as the Collection screen changes it
// (dMeter2Info_setShield + setShieldChange; shield = ordon|wooden|hylian|none)
void tpshield_lab_timed(::daAlink_c* link) {
    static const char* s_fire = std::getenv("ZM_DEV_SHIELDFIRE");
    static const char* s_swap = std::getenv("ZM_DEV_SHIELDSWAP");
    if ((s_fire == nullptr && s_swap == nullptr && std::getenv("ZM_DEV_SHIELDARROW") == nullptr) || link == nullptr) return;
    static fpc_ProcID s_owner = fpcM_ERROR_PROCESS_ID_e;
    static int s_frames = 0;
    if (s_owner != fopAcM_GetID(link)) {
        s_owner = fopAcM_GetID(link);
        s_frames = 0;
    }
    s_frames++;
    if (s_fire != nullptr) {
        f32 secs = 0.0f, dist = 170.0f;
        std::sscanf(s_fire, "%f,%f", &secs, &dist);
        // (secs < 0: once L or R has been held for -secs seconds - a guard already up when it comes)
        static int s_held = 0;
        static bool s_spawned = false;
        s_held = (::mDoCPd_c::getHoldL(PAD_1) || ::mDoCPd_c::getHoldR(PAD_1)) ? s_held + 1 : 0;
        const bool now = secs >= 0.0f ? s_frames == int(secs * 30.0f) : (!s_spawned && s_held == int(-secs * 30.0f));
        if (now) {
            s_spawned = true;
            const bool ww = ::zm::g_body != nullptr && ::zm::ww_link_active();  // (WW Link: his own facing and place)
            const s16 yaw = ww ? ::zm::g_body->shape_angle.y : link->shape_angle.y;
            const cXyz at = ww ? ::zm::g_body->current.pos : link->current.pos;
            cXyz pos(at.x + dist * cM_ssin(yaw), at.y - 20.0f, at.z + dist * cM_scos(yaw));
            csXyz ang(0, 0, 0);
            cXyz scale(1.0f, 2.0f, 1.0f);
            const fpc_ProcID id = ::fopAcM_create(fpcNm_Obj_FirePillar_e, 0xFFFFFFFFu, &pos, ::fopAcM_GetRoomNo(link), &ang, &scale, -1);
            ::zm::dev("lab: shield fire column (proc id {}) at ({:.0f}, {:.0f}, {:.0f}), {:.0f} in front", int(id), pos.x, pos.y, pos.z, dist);
        }
    }
    // ZM_DEV_SHIELDARROW=secs: once L / R has been held that long, one of TP's enemy fire arrows (E_ARROW, param 1 =
    // ARROW_TYPE_FIRE, as a Bulblin archer shoots: d_a_e_rd.cpp) 450 in front of Link, at his chest, flying at him
    static const char* s_arrow = std::getenv("ZM_DEV_SHIELDARROW");
    if (s_arrow != nullptr) {
        static int s_held = 0;
        static bool s_done = false;
        s_held = (::mDoCPd_c::getHoldL(PAD_1) || ::mDoCPd_c::getHoldR(PAD_1)) ? s_held + 1 : 0;
        if (!s_done && s_held == int(f32(std::atof(s_arrow)) * 30.0f)) {
            s_done = true;
            const bool ww = ::zm::g_body != nullptr && ::zm::ww_link_active();
            const s16 yaw = ww ? ::zm::g_body->shape_angle.y : link->shape_angle.y;
            const cXyz at = ww ? ::zm::g_body->current.pos : link->current.pos;
            cXyz pos(at.x + 450.0f * cM_ssin(yaw), at.y + 35.0f, at.z + 450.0f * cM_scos(yaw));
            csXyz ang(0, s16(yaw + 0x8000), 0);
            const fpc_ProcID id = ::fopAcM_create(fpcNm_E_ARROW_e, 1u, &pos, ::fopAcM_GetRoomNo(link), &ang, nullptr, -1);
            ::zm::dev("lab: TP fire arrow (E_ARROW type fire, proc id {}) shot at Link from ({:.0f}, {:.0f}, {:.0f})", int(id), pos.x, pos.y, pos.z);
        }
    }
    if (s_swap != nullptr) {
        for (const char* p = s_swap; p != nullptr && *p; ) {
            f32 secs = 0.0f;
            char name[16] = {};
            if (std::sscanf(p, "%f:%15[a-z]", &secs, name) == 2 && s_frames == int(secs * 30.0f)) {
                u8 item = ::dItemNo_NONE_e;
                if (std::strcmp(name, "ordon") == 0) item = ::dItemNo_WOOD_SHIELD_e;
                if (std::strcmp(name, "wooden") == 0) item = ::dItemNo_SHIELD_e;
                if (std::strcmp(name, "hylian") == 0) item = ::dItemNo_HYLIA_SHIELD_e;
                if (item != ::dItemNo_NONE_e) ::dComIfGs_onItemFirstBit(item);
                ::dMeter2Info_setShield(item, false);
                link->setShieldChange();
                ::zm::dev("lab: shield swapped to {} ({:#x}) as the Collection screen does", name, int(item));
            }
            p = std::strchr(p, ',');
            if (p != nullptr) p++;
        }
    }
}
}  // namespace

bool zm_tpshield_wood() { return tpshield_kind() >= 0; }

// Before his execute (ww_body.inc): last frame's blows (TP's collision runs after the actors). TP's damage check:
// a fire blow on his shield, in his hand, catches the wooden shield
void zm_tpshield_pre(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == nullptr || b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) return;
    // TP: the guard is held only with a shield (setShieldGuard -> checkGuardAccept -> checkShieldGet, every frame): when
    // it burns up (or goes) mid-guard TP Link drops the guard at once and blocks nothing. WW's crouch guard would stay
    // until R is let go, still blocking: it ends, into what R does without a shield (WW's crouch; its recoil plays out)
    if (!b->checkShieldEquip() && b->mCurProc == daPy_lk_c::daPyProc_CROUCH_DEFENSE_e) {
        b->procCrouch_init();
        ::zm::dev("shield: none in his crouch guard (burned up / taken off) - guard dropped as TP, R crouch (proc {})", int(b->mCurProc));
    }
    if (!b->mCyl.ChkTgHit() || !b->mCyl.ChkTgShieldHit() || b->checkGuardSlip()) return;
    ::dCcD_GObjInf* g = b->mCyl.GetTgHitGObj();
    const int mtrl = g != NULL ? int(g->GetAtMtrl()) : int(::dCcD_MTRL_NONE);
    const fopAc_ac_c* at = b->mCyl.GetTgHitAc();
    ::zm::dev("shield: blow on his shield from profile {:#x} material {} (fire {}) | wood {} timer {} in hand {} magic armor {}",
              at ? int(fopAcM_GetName(const_cast<fopAc_ac_c*>(at))) : -1, mtrl, int(::dCcD_MTRL_FIRE), int(zm_tpshield_wood()), int(a->field_0x2fcb),
              int(s_shd.inHand), int(a->checkMagicArmorNoDamage()));
    if (mtrl == ::dCcD_MTRL_FIRE && zm_tpshield_wood() && a->field_0x2fcb == 0 && s_shd.inHand && !a->checkMagicArmorNoDamage()) {
        a->field_0x2fcb = 120;
        s_shd.preFire = true;
        a->seStartOnlyReverb(::Z2SE_AL_BURN_START);
        ::zm::dev("shield: caught fire (TP) - timer 120, Z2SE_AL_BURN_START | proc {} at ({:.0f},{:.0f},{:.0f})", int(b->mCurProc),
                  b->current.pos.x, b->current.pos.y, b->current.pos.z);
    }
}

// After his item models (port rule after zm_wood_frame; the preview after its setItemModel): TP's shield where WW
// put his Hero's Shield; then TP's burn rule as TP's execute runs it (not for the preview, not on TP's event frames)
void zm_tpshield_frame(daPy_lk_c* b, bool preview) {
    tpshield_tune_read();
    const int k = tpshield_kind();
    s_shd.cur = -1;
    if (k >= 0 && b->checkShieldEquip() && b->mpEquippedShieldModel != nullptr && b->mpCLModel != nullptr) {
        if (J3DModel* m = tpshield_model(b, k)) {
            if (s_shd.gain[k] > 0.0f && s_shd.gain[k] != s_shdTune.gain) {  // dev: GAIN tuning line changed
                j3dSys.setTexture(s_shd.data[k]->getTexture());
                tpshield_gain(s_shd.data[k], s_shdTune.gain);
                s_shd.gain[k] = s_shdTune.gain;
            }
            const MtxP base = b->mpEquippedShieldModel->getBaseTRMtx();
            const MtxP hand = b->mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
            s_shd.inHand = std::memcmp(base, hand, sizeof(Mtx)) == 0;
            const f32* t = s_shd.inHand ? s_shdTune.hand : s_shdTune.back;
            ::mDoMtx_stack_c::copy(b->mpEquippedShieldModel->getAnmMtx(SHA_JNT_SHAROOT_JNT_e));
            ::mDoMtx_stack_c::transM(t[0], t[1], t[2]);
            ::mDoMtx_stack_c::XYZrotM(s16(cM_deg2s(t[3])), s16(cM_deg2s(t[4])), s16(cM_deg2s(t[5])));
            ::mDoMtx_stack_c::scaleM(s_shdTune.scale, s_shdTune.scale, s_shdTune.scale);
            MTXCopy(::mDoMtx_stack_c::get(), s_shd.mtx);
            m->setBaseTRMtx(s_shd.mtx);
            m->calc();
            s_shd.cur = k;
            static const bool s_trace = std::getenv("ZM_DEV_SHIELDTRACE") != nullptr;
            static int s_n = 0;
            if (s_trace && (s_n++ % 30) == 0) {
                ::zm::dev("shield: {} {} proc {} at ({:.0f},{:.0f},{:.0f}){}", kTpShields[k].name, s_shd.inHand ? "in hand" : "on back",
                          int(b->mCurProc), s_shd.mtx[0][3], s_shd.mtx[1][3], s_shd.mtx[2][3], preview ? " (preview)" : "");
            }
        }
    }
    if (preview) return;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == nullptr || b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) return;  // TP's own execute runs his burn rule
    if (s_shd.arrowReset) {
        a->offResetFlg0(::daPy_py_c::RFLG0_STICK_ARROW_RESET);
        s_shd.arrowReset = false;
    }
    const bool wood = s_shd.cur >= 0;
    // TP Link's shield = his TP shield: TP's arrows stuck in it and its flames follow it
    if (wood && a->mShieldModel != nullptr) a->mShieldModel->setBaseTRMtx(s_shd.mtx);
    {  // trace: arrows stuck in it (TP setArrowShieldActor) and a timer TP's own code started (a fire arrow)
        static u8 s_lastTimer = 0;
        static int s_lastArrows = 0;
        int arrows = 0;
        for (int i = 0; i < 16; i++) arrows += a->mShieldArrowIDs[i] != fpcM_ERROR_PROCESS_ID_e ? 1 : 0;
        if (arrows != s_lastArrows) ::zm::dev("shield: {} arrows stuck in it (TP's list)", arrows);
        if (s_lastTimer == 0 && a->field_0x2fcb != 0 && !s_shd.preFire) {
            ::zm::dev("shield: caught fire through TP's own code (timer {}, {} arrows stuck in it: setArrowShieldActor, a fire arrow)",
                      int(a->field_0x2fcb), arrows);
        }
        s_lastArrows = arrows;
        s_lastTimer = a->field_0x2fcb;
        s_shd.preFire = false;
    }
    // TP's execute: the burn countdown (wood, in his hand, above water)
    if (a->field_0x2fcb != 0) {
        if (wood && s_shd.inHand && b->mWaterY < s_shd.mtx[1][3]) {
            a->field_0x2fcb--;
            if (a->field_0x2fcb == 0) tpshield_burn_out(a, b);
        } else {
            tpshield_put_out(a, !wood ? "not a wooden shield" : !s_shd.inHand ? "on his back" : "in water");
        }
    }
    // TP: a shield that is not wood lets go of arrows stuck in it
    if (::daPy_py_c::checkShieldGet() && !::daPy_py_c::checkWoodShieldEquip()) tpshield_stick_arrows(a, 1);
    // TP setItemMatrix: in his hand stuck arrows stay; on his back they fall after 10 frames
    if (wood) {
        if (s_shd.inHand) {
            std::memset(a->field_0x2f7c, 0, sizeof(a->field_0x2f7c));
        } else {
            tpshield_stick_arrows(a, 0);
        }
    }
    // TP setEffect: the flames on it
    if (a->field_0x2fcb != 0 && wood) tpshield_flames(a);
}

// His guard clang (port rule in tww's damage check): with a wooden shield TP's setGuardSe - the blow's hit sound
// against wood, no rebound (bombs: metal) - instead of WW's metal-shield clang
bool zm_tpshield_guard(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    // TP setGuardSe: wood (0x29, no rebound) only for checkWoodShieldEquipNotIronBall and not while the Magic Armor takes
    // the blow; otherwise TP's metal guard (0x28, rebound) - WW's own metal clang stays
    if (a == nullptr || !a->checkWoodShieldEquipNotIronBall() || a->checkMagicArmorNoDamage()) return false;
    ::dCcD_GObjInf* g = b->mCyl.GetTgHitGObj();
    const u32 se = (g != NULL && g->GetAtType() == ::AT_TYPE_BOMB) ? u32(::Z2SE_HIT_METAL_WEAPON) : b->mCyl.GetTgHitObjHitSeID(FALSE);
    a->mZ2Link.startCollisionSE(se, 0x29);
    ::zm::dev("shield: guard sound TP wood (hit se {:#x}, TP hit type {}, material 0x29) instead of WW's clang", se, int(b->mCyl.GetTgHitObjSe()));
    return true;
}
}  // namespace ww

namespace zm {
void ww_tpshield_lab(daAlink_c* link) {
    ww::tpshield_lab(link);
    ww::tpshield_lab_timed(link);
    ww::tpshield_lab_load(link);
}  // hooks.cpp, beside ww_wood_lab (WW and TP Link labs)

// His draw list (hooks.cpp after ww_wood_draw_list; the Collection screen's preview): TP's shield instead of the
// Hero's. Without TP's model (not read) the Hero's Shield stays.
void ww_tpshield_draw_list(J3DModel** list, bool* update, bool* effect, int* n) {
    ww::daPy_lk_c* b = g_body;
    if (b == nullptr || ww::s_shd.cur < 0 || ww::s_shd.cur != ww::tpshield_kind()) return;
    J3DModel* tp = ww::s_shd.model[ww::s_shd.cur];
    if (tp == nullptr) return;
    for (int i = 0; i < *n; i++) {
        if (list[i] != b->mpEquippedShieldModel) continue;
        if (ww::s_shdTune.both && *n < 24) {  // dev: the Hero's Shield too (placement checks)
            list[*n] = list[i];
            update[*n] = update[i];
            effect[*n] = effect[i];
            (*n)++;
        }
        list[i] = tp;
        update[i] = false;  // placed and calculated in his frame (zm_tpshield_frame)
        effect[i] = false;
        break;
    }
}

// Around each of his models' draw (hooks.cpp): TP darkens a burning wooden shield (its draw: TevColor down to -32
// over the 120 frames, x4 in TP's material) and every other TevColor scaled for its x2 stage. true = changed (call again
// with on = false after its draw)
bool ww_tpshield_tint(daAlink_c* link, J3DModel* m, bool on) {
    static GXColorS10 s_keep;
    if (!on) {
        link->tevStr.TevColor = s_keep;
        return false;
    }
    if (ww::s_shd.cur < 0 || m != ww::s_shd.model[ww::s_shd.cur]) return false;
    s_keep = link->tevStr.TevColor;
    // TP's shield material adds TevColor x4 ((lerp + C0) x4): TP's burn darkening -32 (d_a_alink.cpp:19749, which
    // replaces TevColor) is -128/255 at full burn. This shield's toon stage adds C0 x2 (tpshield_gain), so: the burn
    // value x2; any other TevColor on Link (flashes, the transformation's colour) is set for his HD materials, which add
    // it x1 already pre-scaled to TP's x4 look (hooks.cpp WolfTint) - halved here, the shield shows it as his body does
    s16 r = s16(s_keep.r / 2), g = s16(s_keep.g / 2), b = s16(s_keep.b / 2);
    if (link->field_0x2fcb != 0 && link->mProcID != daAlink_c::PROC_METAMORPHOSE) {
        r = g = b = s16(-((120 - int(link->field_0x2fcb)) * 64) / 120);
    }
    link->tevStr.TevColor.r = r;
    link->tevStr.TevColor.g = g;
    link->tevStr.TevColor.b = b;
    return true;
}
}  // namespace zm

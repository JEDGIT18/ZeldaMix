// TP's Slingshot for WW Link (user, 2026-10-16): TP's slingshot model (al_pachi) in his hand, shaded
// with HD Link's toon lighting; WW's bow moves (draw, shoot, first-person view, Z-locked strafing);
// TP's own seed and rules (daArrow_c::makeSlingStone, TP's seed count, speed and range, no charge,
// TP's sounds). Included in player_tu.cpp after the player code, inside namespace ww.
//
// TP runs the slingshot as its bow (d_a_alink_bow.inc): setSlingModel (al_pachi.bmd + its band
// animations PWAIT / PRELORD / PSHOOT on the item model), and on release (checkUpperItemActionBow)
//     if (dComIfGs_getPachinkoNum() != 0 && daArrow_c::makeSlingStone(this, &mHeldItemRootPos) != NULL)
//         dComIfGp_setItemPachinkoNumCount(-1);
// with Z2SE_AL_PACHINKO_SHOT. The seed (TP arrow type 4) aims itself from TP Link: daArrow_c::
// arrowShooting: angle.x = -link->getBodyAngleX(), angle.y = link->shape_angle.y + link->getBodyAngleY(),
// speed/range from getArrowFlyData (mEquipItem == dItemNo_PACHINKO_e: mSlingshotSpeed/Distance).
// So WW's bow procs run with the slingshot model and TP's band animations in place of the bow's
// (port rules on d_a_player_bow.inc), and the shot makes TP's seed with his aim copied onto TP Link.

namespace {
bool s_sling = false;        // the model in his hand is the slingshot (set at each setBowModel)
bool s_slingLoaded = false;  // a seed in the pouch (makeArrow: TP seeds left)
J3DModelData* s_slingData = nullptr;
J3DAnmTransform* s_slingBck[3] = {};  // PWAIT, PRELORD, PSHOOT
JKRHeap* s_slingHeap = nullptr;       // the resource heap they were loaded into (reload if it changed)
f32 s_slingFrameScale = 1.0f;         // TP band animation frames per WW bow animation frame

// HD Link's toon material onto one of TP's: the same light channels, ramp lookup and TEV stages
// (converter j3d.cpp describe() MatKind::Toon), TP's own texture as the albedo
void zm_sling_toon_material(J3DMaterial* m, J3DMaterial* ref, u16 rampTexNo) {
    J3DTevBlock* tev = m->getTevBlock();
    J3DTevBlock* rtev = ref->getTevBlock();
    const u16 albedo = tev->getTexNo(0);
    if (albedo == 0xFFFF) return;  // untextured: left as TP draws it
    J3DColorBlock* cb = m->getColorBlock();
    J3DColorBlock* rcb = ref->getColorBlock();
    cb->setColorChanNum(rcb->getColorChanNum());
    for (u32 i = 0; i < 4; i++) {
        if (J3DColorChan* c = rcb->getColorChan(i)) cb->setColorChan(i, *c);
    }
    J3DTexGenBlock* tg = m->getTexGenBlock();
    J3DTexGenBlock* rtg = ref->getTexGenBlock();
    tg->setTexGenNum(rtg->getTexGenNum());
    for (u32 i = 0; i < rtg->getTexGenNum(); i++) tg->setTexCoord(i, rtg->getTexCoord(i));
    const u8 stages = rtev->getTevStageNum();
    tev->setTevStageNum(stages);
    for (u32 i = 0; i < stages; i++) {
        tev->setTevStage(i, rtev->getTevStage(i));
        tev->setTevOrder(i, rtev->getTevOrder(i));
        tev->setTevKColorSel(i, rtev->getTevKColorSel(i));
        tev->setTevKAlphaSel(i, rtev->getTevKAlphaSel(i));
    }
    for (u32 i = 0; i < 4; i++) {
        tev->setTevKColor(i, rtev->getTevKColor(i));
        tev->setTevSwapModeTable(i, rtev->getTevSwapModeTable(i));
    }
    tev->setTexNo(0, albedo);
    tev->setTexNo(1, rampTexNo);
    if (m->getSharedDisplayListObj() != nullptr) m->makeSharedDisplayList();
}

// TP's slingshot model data, shaded as his HD models (loaded once into his resource heap)
J3DModelData* zm_sling_data(daPy_lk_c* b) {
    JKRHeap* heap = ::zm::ww_res_heap();
    if (s_slingData != nullptr && s_slingHeap == heap) return s_slingData;
    s_slingData = nullptr;
    for (J3DAnmTransform*& a : s_slingBck) a = nullptr;
    s_slingHeap = heap;
    JKRHeap* old = mDoExt_setCurrentHeap(heap);
    // TP: daAlink_c::loadAramBmd(AL_PACHI, 0x2C00) - loaded with TP's 'BMWR' flags, which give its
    // materials room for four TEV stages (the toon recipe's)
    u8* bmd = (u8*)heap->alloc(0x2C00, 0x20);
    J3DModelData* data = nullptr;
    if (bmd && JKRReadIdxResource(bmd, 0x2C00, ::dRes_ID_ALANM_BMD_AL_PACHI_e, ::dComIfGp_getAnmArchive())) {
        data = (J3DModelData*)dRes_info_c::loaderBasicBmd('BMWR', bmd);
    }
    const u16 bcks[3] = {::dRes_ID_ALANM_BCK_PWAIT_e, ::dRes_ID_ALANM_BCK_PRELORD_e, ::dRes_ID_ALANM_BCK_PSHOOT_e};
    for (int i = 0; i < 3; i++) {
        u8* buf = (u8*)heap->alloc(0x2000, 0x20);
        if (buf && JKRReadIdxResource(buf, 0x2000, bcks[i], ::dComIfGp_getAnmArchive())) {
            s_slingBck[i] = (J3DAnmTransform*)J3DAnmLoaderDataBase::load(buf);
        }
    }
    if (data != nullptr) {
        // HD Link's toon recipe from one of his body's toon materials: four stages, the second texture
        // coordinate looked up from the light (SRTG) in the toon ramp
        J3DModelData* cl = b->mpCLModel->getModelData();
        J3DMaterial* ref = nullptr;
        for (u16 i = 0; i < cl->getMaterialNum() && ref == nullptr; i++) {
            J3DMaterial* m = cl->getMaterialNodePointer(i);
            J3DTexCoord* c1 = m->getTexGenBlock()->getTexCoord(1);
            if (m->getTevBlock()->getTevStageNum() == 4 && m->getTexGenBlock()->getTexGenNum() == 2 && c1 &&
                c1->getTexGenType() == GX_TG_SRTG) {
                ref = m;
            }
        }
        J3DTexture* tex = data->getTexture();
        static const int s_devToon = [] { const char* v = std::getenv("ZM_DEV_SLINGTOON"); return v ? std::atoi(v) : 2; }();
        for (u16 i = 0; tex != nullptr && i < tex->getNum(); i++) {
            const ResTIMG* t = tex->getResTIMG(i);
            ::zm::dev("slingshot: TP texture {} format {} {}x{} offset {:#x} data {} (header+offset {})", i, int(t->format),
                int(t->width), int(t->height), u32(t->imageOffset), (void*)tex->getImgDataPtr(i), (void*)((const u8*)t + t->imageOffset));
        }
        if (s_devToon == 0) ref = nullptr;
        if (ref != nullptr && tex != nullptr) {
            // the ramp's header and texels copied next to TP's textures (cl's data can be reloaded)
            const ResTIMG* src = cl->getTexture()->getResTIMG(ref->getTevBlock()->getTexNo(1));
            const u32 size = u32(src->width) * u32(src->height);  // I8
            u8* copy = (u8*)heap->alloc(0x20 + size, 0x20);
            std::memcpy(copy, src, sizeof(ResTIMG));
            std::memcpy(copy + 0x20, cl->getTexture()->getImgDataPtr(ref->getTevBlock()->getTexNo(1)), size);
            ResTIMG* ramp = (ResTIMG*)copy;
            ramp->imageOffset = 0x20;
            // TP's textures copied the same way: on PC the texels live apart from their headers
            // (J3DTexture getImgDataPtr), and a rebuilt table finds them at header + imageOffset
            const u16 n = tex->getNum();
            ResTIMG** olds = new ResTIMG*[n];
            for (u16 i = 0; i < n; i++) {
                const ResTIMG* t = tex->getResTIMG(i);
                const u32 bytes = GXGetTexBufferSize(t->width, t->height, t->format, t->mipmapEnabled ? GX_TRUE : GX_FALSE,
                    t->mipmapEnabled ? t->mipmapCount : 0);
                u8* c = (u8*)heap->alloc(0x20 + bytes, 0x20);
                std::memcpy(c, t, sizeof(ResTIMG));
                std::memcpy(c + 0x20, tex->getImgDataPtr(i), bytes);
                olds[i] = (ResTIMG*)c;
                olds[i]->imageOffset = 0x20;
            }
            tex->entryNum(n + 1);
            for (u16 i = 0; i < n; i++) tex->setResTIMG(i, *olds[i]);
            tex->setResTIMG(n, *ramp);
            for (u16 i = 0; i < data->getMaterialNum() && s_devToon >= 2; i++) zm_sling_toon_material(data->getMaterialNodePointer(i), ref, n);
            ::zm::dev("slingshot: TP model, {} materials toon-shaded, {} joints", data->getMaterialNum(), data->getJointNum());
        } else {
            ::zm::dev("slingshot: no toon material found on his body: TP's shading");
        }
    }
    mDoExt_setCurrentHeap(old);
    s_slingData = data;
    return data;
}
}  // namespace

// The slingshot on the button he readied (TP's slingshot is his bow here: sheets/items.json)
bool zm_sling_on(daPy_lk_c* b) { return s_sling && b->checkBowItem(b->mEquipItem); }

// setBowModel (port rule): TP's slingshot instead of WW's bow
BOOL zm_sling_set_model(daPy_lk_c* b) {
    s_sling = b->mReadyItemBtn <= 1 && ::dComIfGp_getSelectItem(b->mReadyItemBtn) == ::dItemNo_PACHINKO_e;
    if (!s_sling) return FALSE;
    J3DModelData* data = zm_sling_data(b);
    if (data == nullptr || s_slingBck[0] == nullptr) {
        s_sling = false;
        return FALSE;
    }
    JKRHeap* oldHeap = b->setItemHeap();
    b->mpEquipItemModel = mDoExt_J3DModel__create(data, 0x80000, 0x37221222);
    b->mSwordAnim.init(s_slingBck[0], false, J3DFrameCtrl::EMode_LOOP, 1.0f, 0, -1, false);
    mDoExt_setCurrentHeap(oldHeap);
    b->m35EC = 0.0f;
    s_slingFrameScale = 1.0f;
    return TRUE;
}

// The bow's own animations (getItemAnimeResource, port rule): TP's band animation for that moment, its
// frames scaled to the WW one's length (WW plays the bow's animation in step with his arms: m35EC)
J3DAnmTransform* zm_bow_item_anime(daPy_lk_c* b, u16 idx) {
    J3DAnmTransform* ww = b->getItemAnimeResource(idx);
    if (!zm_sling_on(b)) return ww;
    J3DAnmTransform* tp = s_slingBck[0];
    if (idx == dRes_INDEX_LKANM_BCK_ARROWRELORDA_e) tp = s_slingBck[1];
    else if (idx == dRes_INDEX_LKANM_BCK_ARROWSHOOTA_e) tp = s_slingBck[2];
    if (tp == nullptr) tp = s_slingBck[0];
    s_slingFrameScale = (ww && ww->getFrameMax() > 0) ? f32(tp->getFrameMax()) / f32(ww->getFrameMax()) : 1.0f;
    return tp;
}

f32 zm_item_anim_frame(daPy_lk_c* b, f32 frame) { return zm_sling_on(b) ? frame * s_slingFrameScale : frame; }

// Where the slingshot sits in his bow hand: dev ZM_DEV_LANTERN_FILE line SLING=x,y,z,rx,ry,rz,scale
f32 g_zmSlingMount[7] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
f32 g_zmSlingShot[3] = {0.0f, 0.0f, 0.0f};  // the seed leaves from here on the slingshot (SLINGSHOT=x,y,z)

void zm_bow_model_mtx(daPy_lk_c* b, MtxP hand) {
    if (!zm_sling_on(b)) {
        b->mpEquipItemModel->setBaseTRMtx(hand);
        return;
    }
    mDoMtx_stack_c::copy(hand);
    mDoMtx_stack_c::transM(g_zmSlingMount[0], g_zmSlingMount[1], g_zmSlingMount[2]);
    mDoMtx_stack_c::XYZrotM(s16(g_zmSlingMount[3]), s16(g_zmSlingMount[4]), s16(g_zmSlingMount[5]));
    b->mpEquipItemModel->setBaseTRMtx(mDoMtx_stack_c::get());
    const f32 s = g_zmSlingMount[6];
    b->mpEquipItemModel->setBaseScale(cXyz(s, s, s));
}

// Ammo: TP's seeds for the slingshot, TP's arrows for the bow
u8 zm_bow_ammo(daPy_lk_c* b) { return zm_sling_on(b) ? ::dComIfGs_getPachinkoNum() : ::dComIfGs_getArrowNum(); }

// makeArrow (port rule): the slingshot makes no WW arrow; a seed is in the pouch while TP has seeds
BOOL zm_sling_make(daPy_lk_c* b) {
    if (!zm_sling_on(b)) return FALSE;
    s_slingLoaded = ::dComIfGs_getPachinkoNum() != 0;
    return TRUE;
}

bool zm_sling_loaded(daPy_lk_c* b) { return zm_sling_on(b) && s_slingLoaded; }

// WW's draw sound for the bow (port rule): TP's slingshot sound
void zm_bow_draw_se(daPy_lk_c* b) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (zm_sling_on(b) && a != NULL) a->seStartOnlyReverb(Z2SE_AL_PACHINKO_DRAW);
    else b->seStartOnlyReverb(JA_SE_LK_DRAW_BOW);
}

// The bow button let go (port rule): the slingshot fires TP's seed (TP checkUpperItemActionBow). FALSE =
// not the slingshot (WW's arrow).
BOOL zm_sling_shoot(daPy_lk_c* b) {
    if (!zm_sling_on(b)) return FALSE;
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (a == NULL) return TRUE;
    a->seStartOnlyReverb(Z2SE_AL_PACHINKO_SHOT);
    ::dComIfGp_getVibration().StartShock(VIBMODE_S_POWER1, 1, cXyz(0.0f, 1.0f, 0.0f));
    if (s_slingLoaded && ::dComIfGs_getPachinkoNum() != 0) {
        // the seed aims from TP Link (arrowShooting): his aim and speed for the moment it is made
        const u8 equip = a->mEquipItem;
        const csXyz bodyAngle = a->mBodyAngle;
        const csXyz shape = a->shape_angle;
        a->mEquipItem = ::dItemNo_PACHINKO_e;
        a->mBodyAngle.x = b->mBodyAngle.x;
        a->mBodyAngle.y = b->mBodyAngle.y;
        a->shape_angle.y = b->shape_angle.y;
        cXyz pos;
        mDoMtx_multVec(b->mpEquipItemModel->getBaseTRMtx(), (Vec*)g_zmSlingShot, &pos);
        fopAc_ac_c* seed = ::daArrow_c::makeSlingStone(a, &pos);
        a->mEquipItem = equip;
        a->mBodyAngle = bodyAngle;
        a->shape_angle = shape;
        if (seed != NULL) ::dComIfGp_setItemPachinkoNumCount(-1);
        ::zm::dev("slingshot: seed {} from ({:.0f},{:.0f},{:.0f}) aim x {} y {}, {} seeds left", seed ? "shot" : "NOT made",
            pos.x, pos.y, pos.z, int(b->mBodyAngle.x), int(s16(b->shape_angle.y + b->mBodyAngle.y)), int(::dComIfGs_getPachinkoNum()));
    }
    s_slingLoaded = false;
    b->onResetFlg0(daPy_lk_c::daPyRFlg0_ARROW_SHOOT);
    return TRUE;
}

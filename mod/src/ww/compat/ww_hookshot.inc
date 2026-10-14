// His hookshot's chain (tww d_a_hookshot.cpp daHookshot_shape::draw), inside namespace ww, included
// in player_tu.cpp before the hookshot's code. tww draws each chain link from geometry, a texture and
// a material display list extracted from the GameCube game binary (not in the source; can't be
// shipped). The links' placement and spin are tww's; the link itself is rebuilt here: two crossed
// quads along the chain with HD's chain texture (ProgramTexture.szs chainS3TC, converter v37),
// shaded between WW's actor toon colours (GameCube's TEV registers 0/1 = tevStr C0/K0).

namespace {
constexpr f32 kChainLinkLen = 9.0f;    // along the chain (links 7 apart, so they overlap)
constexpr f32 kChainLinkHalfW = 2.5f;  // half width of each crossed quad

bool zm_hookshot_chain_texobj(GXTexObj* obj) {
    ResTIMG* img = static_cast<ResTIMG*>(::zm::ww_res_bti("chain"));
    if (!img) return false;
    void* image = reinterpret_cast<u8*>(img) + s32(img->imageOffset);
    GXInitTexObj(obj, image, img->width, img->height, GXTexFmt(img->format), GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(obj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    return true;
}

void zm_hookshot_chain_material(GXTexObj* tex) {
    GXLoadTexObj(tex, GX_TEXMAP0);
    GXSetNumChans(0);
    GXSetNumTexGens(1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    // colour: from the shade colour (C0) to the lit one (C1) by the texture; alpha: the texture's
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_C0, GX_CC_C1, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetAlphaCompare(GX_GREATER, 0x40, GX_AOP_AND, GX_ALWAYS, 0);  // cut-out links, drawn opaque
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_SET);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetZCompLoc(GX_FALSE);
    GXSetCullMode(GX_CULL_NONE);
    GXSetTevColorS10(GX_TEVREG0, zm_actor_c0());
    const GXColor& k = zm_actor_k0();
    GXSetTevColor(GX_TEVREG1, k);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
}

void zm_hookshot_chain_link() {  // one link, along +z from its origin
    GXBegin(GX_QUADS, GX_VTXFMT0, 8);
    for (int q = 0; q < 2; q++) {
        const f32 x = q == 0 ? kChainLinkHalfW : 0.0f, y = q == 0 ? 0.0f : kChainLinkHalfW;
        GXPosition3f32(-x, -y, 0.0f);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition3f32(x, y, 0.0f);
        GXTexCoord2f32(1.0f, 0.0f);
        GXPosition3f32(x, y, kChainLinkLen);
        GXTexCoord2f32(1.0f, 1.0f);
        GXPosition3f32(-x, -y, kChainLinkLen);
        GXTexCoord2f32(0.0f, 1.0f);
    }
    GXEnd();
}
}  // namespace

// tww's daHookshot_shape::draw with the rebuilt link (placement and spin as tww computes them)
void zm_hookshot_chain_draw(daHookshot_c* hookshot) {
    int chain_count = hookshot->getChainCnt();
    if (chain_count < 1) return;
    GXTexObj tex;
    if (!zm_hookshot_chain_texobj(&tex)) return;
    j3dSys.reinitGX();
    GXSetNumIndStages(0);
    dKy_GxFog_set();
    zm_hookshot_chain_material(&tex);
    GXSetCurrentMtx(0);

    cXyz chain_pos = daPy_getPlayerLinkActorClass()->getHookshotRootPos();
    cXyz chain_offset(
        7.0f * cM_scos(hookshot->shape_angle.x) * cM_ssin(hookshot->shape_angle.y),
        -7.0f * cM_ssin(hookshot->shape_angle.x),
        7.0f * cM_scos(hookshot->shape_angle.x) * cM_scos(hookshot->shape_angle.y)
    );
    s16 z = (g_Counter.mTimer << 0x0C) + ((g_Counter.mTimer >> 0x04) & 0xFFF);
    for (int i = 0; i <= chain_count; i++) {
        mDoMtx_stack_c::transS(chain_pos);
        mDoMtx_stack_c::ZXYrotM(hookshot->shape_angle.x, hookshot->shape_angle.y, z);
        z += (((((g_Counter.mTimer + i) << 0x0C) + (g_Counter.mTimer >> ((i & 0xF) + 1) & 0xFFF))) & 0x1FFF) + 0x3000;
        mDoMtx_stack_c::revConcat(j3dSys.getViewMtx());
        GXLoadPosMtxImm(mDoMtx_stack_c::get(), 0);
        zm_hookshot_chain_link();
        chain_pos += chain_offset;
    }
    J3DShape::resetVcdVatCache();
}

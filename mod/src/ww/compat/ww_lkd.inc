// Wind Waker's Link demo animations (WW dProcTool's LkD00 / LkD01 archive) for WW Link in TP's events, shared
// by the cutscene work (ww_cs_pedestal.inc: the Master Sword pull at TP's pedestal; others may add theirs).
// The converter (hd/convert.cpp kLkdPrefixes) writes the wanted ones to lkd/<name>.bck from the player's
// Wind Waker HD dump; nothing of the game is in the repository. Included in player_tu.cpp inside namespace ww.

// A WW demo animation by name (converted from LkD00 / LkD01: lkd/<name>.bck), loaded once into his
// resource heap. nullptr: not converted.
J3DAnmTransform* zm_lkd_anim(const char* name) {
    struct Entry {
        char name[40];
        J3DAnmTransform* anm;
    };
    static Entry s_cache[16];
    static int s_n = 0;
    for (int i = 0; i < s_n; i++) {
        if (std::strcmp(s_cache[i].name, name) == 0) return s_cache[i].anm;
    }
    J3DAnmTransform* anm = nullptr;
    if (u8* data = ::zm::ww_res_load(std::string("lkd/") + name + ".bck")) {
        JKRHeap* old = ::zm::ww_res_heap()->becomeCurrentHeap();
        anm = (J3DAnmTransform*)J3DAnmLoaderDataBase::load(data);
        old->becomeCurrentHeap();
    }
    ::zm::dev("cs: WW demo animation {} {}", name, anm ? "loaded" : "MISSING");
    if (s_n < 16) {
        std::snprintf(s_cache[s_n].name, sizeof(s_cache[0].name), "%s", name);
        s_cache[s_n++].anm = anm;
    }
    return anm;
}

// His body on a WW demo animation, as WW's dProcTool sets one (both halves, no blend partner)
void zm_cs_set_lkd(daPy_lk_c* b, J3DAnmTransform* anm, f32 rate, f32 from) {
    b->m_pbCalc[daPy_lk_c::PART_UPPER_e]->setRatio(0, 1.0f);
    b->m_pbCalc[daPy_lk_c::PART_UPPER_e]->setRatio(1, 0.0f);
    b->m_pbCalc[daPy_lk_c::PART_UNDER_e]->setRatio(0, 1.0f);
    b->m_pbCalc[daPy_lk_c::PART_UNDER_e]->setRatio(1, 0.0f);
    b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE1_e].setAnmTransform(NULL);
    b->mAnmRatioUpper[daPy_lk_c::UPPER_MOVE1_e].setAnmTransform(NULL);
    b->setFrameCtrl(&b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e], anm->getAttribute(), 0, anm->getFrameMax(), rate, from);
    anm->setFrame(from);
    // (his next move animation loads into the buffer again)
    b->m_anm_heap_under[daPy_lk_c::UNDER_MOVE0_e].mIdx = -1;
    b->m_anm_heap_under[daPy_lk_c::UNDER_MOVE0_e].field_0x4 = -1;
    b->m_anm_heap_upper[daPy_lk_c::UPPER_MOVE0_e].mIdx = -1;
    b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].setAnmTransform(anm);
    b->mAnmRatioUpper[daPy_lk_c::UPPER_MOVE0_e].setAnmTransform(anm);
    b->m34C3 = 0;
    b->m_old_fdata->initOldFrameMorf(5.0f, 0, CL_NUM_JNTS_e);
}

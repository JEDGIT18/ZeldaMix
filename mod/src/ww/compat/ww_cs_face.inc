// TP's cutscene / puppet face animations mapped onto WW Link (R27, also covers R24 sumo faces).
// Included in player_tu.cpp inside namespace ww, before ww_puppet.inc.
//
// While WW Link runs as the event / sumo / puppet stand-in (ww_puppet.inc), TP Link's own
// setFaceBasicTexture / setFacePriTexture / setFaceBasicAnime still updates mFaceBtpHeap,
// mFaceBtkHeap, mpFaceBtp and mpFaceBtk on every frame of cutscenes, talks and sumo bouts.
// Here we mirror TP's expressive face BTP/BTK onto WW Link via setPriTextureAnime, leaving
// neutral blink faces (FA / FMABA01..03) and procs whose WW animation already supplies WW's
// own face (whistle, chest, door, item get, bottle drink, trade, death, Ganondorf finish,
// wolf transform) untouched.

namespace {
bool s_csFaceOn = false;
int s_csFaceIdx = -1;
daPy_lk_c* s_csFaceBody = nullptr;

// Procs whose WW animation or puppet handler already owns WW Link's face (do not clobber with TP's
// face BTP/BTK). Includes boss win GLAD/smile (PROC_SWORD_UNEQUIP_SP), boss intro/clear, pedestal,
// twilight gate, lava/sand, ending blow, horse item aims (setPriTextureAnime in ww_horse.inc), etc.
bool zm_cs_face_skip_proc(int proc) {
    return proc == ::daAlink_c::PROC_OPEN_TREASURE || proc == ::daAlink_c::PROC_DOOR_OPEN ||
           proc == ::daAlink_c::PROC_GET_ITEM || proc == ::daAlink_c::PROC_BOTTLE_DRINK ||
           proc == ::daAlink_c::PROC_TRADE_ITEM_OUT || proc == ::daAlink_c::PROC_DEAD ||
           proc == ::daAlink_c::PROC_GANON_FINISH || proc == ::daAlink_c::PROC_METAMORPHOSE ||
           proc == ::daAlink_c::PROC_METAMORPHOSE_ONLY || proc == ::daAlink_c::PROC_SWORD_UNEQUIP_SP ||
           proc == ::daAlink_c::PROC_BOSS_ATN_WAIT || proc == ::daAlink_c::PROC_LOOK_UP_TO_GET_ITEM ||
           proc == ::daAlink_c::PROC_MASTER_SWORD_STICK || proc == ::daAlink_c::PROC_MASTER_SWORD_PULL ||
           proc == ::daAlink_c::PROC_COPY_ROD_REVIVE || proc == ::daAlink_c::PROC_TW_GATE ||
           proc == ::daAlink_c::PROC_LAVA_RETURN || proc == ::daAlink_c::PROC_SWIM_FREEZE_RETURN ||
           proc == ::daAlink_c::PROC_CUT_DOWN || proc == ::daAlink_c::PROC_CUT_DOWN_LAND ||
           proc == ::daAlink_c::PROC_HORSE_BOW_SUBJECT || proc == ::daAlink_c::PROC_HORSE_BOW_MOVE ||
           proc == ::daAlink_c::PROC_HORSE_BOOMERANG_SUBJECT || proc == ::daAlink_c::PROC_HORSE_BOOMERANG_MOVE ||
           proc == ::daAlink_c::PROC_HORSE_HOOKSHOT_SUBJECT || proc == ::daAlink_c::PROC_HORSE_HOOKSHOT_MOVE;
}

// syncSrc: 0 = free-running WW face, 1 = sync to TP mpFaceBtp, 2 = sync to TP mpFaceBtk
bool zm_cs_face_pick(::daAlink_c* tp, int& wwFace, int& syncSrc) {
    const u16 btpArc = tp->mFaceBtpHeap.getArcNo();
    const u16 btkArc = tp->mFaceBtkHeap.getArcNo();
    const u16 btp = (btpArc == 0xFFFF && !tp->mFaceBtpHeap.checkNoSetPriIdx()) ? tp->mFaceBtpHeap.mPriIdx : tp->mFaceBtpHeap.mIdx;
    const u16 btk = (btkArc == 0xFFFF && !tp->mFaceBtkHeap.checkNoSetPriIdx()) ? tp->mFaceBtkHeap.mPriIdx : tp->mFaceBtkHeap.mIdx;
    syncSrc = 1;
    // Sumo archive (mArcNo == 1): TP d_a_alink.cpp:957-965 encodes sumo faces as id | (1 << 12),
    // which setIdxMask splits into mArcNo == 1 and mIdx == id (0x3F..0x47).
    if (btpArc == 1) {
        switch (btp) {
        case 0x45:  // FTANM_UNK_94 (ANM_SUMOU_TACKLE_WAIT: locked, pushing)
            wwFace = daPy_lk_c::daPyFace_TWALKPUSH;
            return true;
        case 0x46:  // FTANM_UNK_95 (ANM_SUMOU_TACKLE_STAGGER/_GORON, ANM_SUMOU_PULL_BACK: pushed back)
            wwFace = daPy_lk_c::daPyFace_TWALKPULL;
            return true;
        case 0x40:  // FTANM_UNK_100 (ANM_SUMOU_WIN/_GORON: final shove)
            wwFace = daPy_lk_c::daPyFace_TGRABTHROW;
            return true;
        case 0x47:  // FTANM_UNK_99 (ANM_SUMOU_TACKLE_SHOCK_RETURN: tackles clash)
            wwFace = daPy_lk_c::daPyFace_TGRABNG;
            return true;
        case 0x3F:  // FTANM_UNK_102 (ANM_SUMOU_LOSE/_GORON: thrown back)
        case 0x41:  // FTANM_UNK_96 (ANM_SUMOU_PUNCH_SHOCK: slapped)
        case 0x42:  // FTANM_UNK_97 (ANM_SUMOU_PUNCH_MISS_SHOCK: slap into tackle)
        case 0x43:  // FTANM_UNK_98 (ANM_SUMOU_PUNCH_MISS_SHOCK_RETURN: slaps clash)
        case 0x44:  // FTANM_UNK_101 (ANM_SUMOU_STAGGER: dazed)
            wwFace = daPy_lk_c::daPyFace_TDAM;
            return true;
        default:
            return false;
        }
    }
    if (btpArc == 0xFFFF) {
        switch (btp) {
        case ::dRes_ID_ALANM_BTP_FODOROKU_e:
            wwFace = daPy_lk_c::daPyFace_TSURPRISED;
            return true;
        case ::dRes_ID_ALANM_BTP_FB_e:
            wwFace = daPy_lk_c::daPyFace_TMABAB;
            syncSrc = 0;
            return true;
        case ::dRes_ID_ALANM_BTP_FGETSWL_e:
            wwFace = daPy_lk_c::daPyFace_TGLAD;
            return true;
        case ::dRes_ID_ALANM_BTP_FC_e:
        case ::dRes_ID_ALANM_BTP_FWAITST_e:
        case ::dRes_ID_ALANM_BTP_FFINISHA_e:
            wwFace = daPy_lk_c::daPyFace_TMABAC;
            syncSrc = 0;
            return true;
        case ::dRes_ID_ALANM_BTP_FE_e:
            wwFace = daPy_lk_c::daPyFace_TMABAD;
            syncSrc = 0;
            return true;
        case ::dRes_ID_ALANM_BTP_FCUTST_e:
        case ::dRes_ID_ALANM_BTP_FCUTUNG_e:
        case ::dRes_ID_ALANM_BTP_FCUTRE_e:
        case ::dRes_ID_ALANM_BTP_FCUTUED_e:
            wwFace = daPy_lk_c::daPyFace_TCUT;
            return true;
        case ::dRes_ID_ALANM_BTP_FENTRANCE_e:
            wwFace = daPy_lk_c::daPyFace_TCOMEOUT;
            return true;
        case ::dRes_ID_ALANM_BTP_FASHIMOTO_e:
            wwFace = daPy_lk_c::daPyFace_TMABAE_TEDW;
            syncSrc = 0;
            return true;
        case ::dRes_ID_ALANM_BTP_FWAITINSECT_e:
            wwFace = daPy_lk_c::daPyFace_TWAITQ;
            syncSrc = 0;
            return true;
        case ::dRes_ID_ALANM_BTP_FI_e:
        case ::dRes_ID_ALANM_BTP_FJ_e:
        case ::dRes_ID_ALANM_BTP_FK_e:
            wwFace = daPy_lk_c::daPyFace_TMABAG;
            syncSrc = 0;
            return true;
        case ::dRes_ID_ALANM_BTP_FDAM01_e:
        case ::dRes_ID_ALANM_BTP_FDAMFBW_e:
        case ::dRes_ID_ALANM_BTP_FATDEFNG_e:
            wwFace = daPy_lk_c::daPyFace_TDAM;
            return true;
        case ::dRes_ID_ALANM_BTP_FDAMFFUP_e:
            wwFace = daPy_lk_c::daPyFace_TDAMFFUP;
            return true;
        case ::dRes_ID_ALANM_BTP_FDAMFBUP_e:
            wwFace = daPy_lk_c::daPyFace_TDAMFBUP;
            return true;
        case ::dRes_ID_ALANM_BTP_FDAMFRLUP_e:
            wwFace = daPy_lk_c::daPyFace_TDAMFLUP;
            return true;
        case ::dRes_ID_ALANM_BTP_FPUSHW_e:
            wwFace = daPy_lk_c::daPyFace_TWALKPUSH;
            return true;
        case ::dRes_ID_ALANM_BTP_FPULLW_e:
            wwFace = daPy_lk_c::daPyFace_TWALKPULL;
            return true;
        case ::dRes_ID_ALANM_BTP_FGRABP_e:
            wwFace = daPy_lk_c::daPyFace_TGRABP;
            return true;
        case ::dRes_ID_ALANM_BTP_FGRABUP_e:
            wwFace = daPy_lk_c::daPyFace_TGRABUP;
            return true;
        case ::dRes_ID_ALANM_BTP_FGRABNG_e:
        case ::dRes_ID_ALANM_BTP_FCOWCATCHST_e:
            wwFace = daPy_lk_c::daPyFace_TGRABNG;
            return true;
        case ::dRes_ID_ALANM_BTP_FHEAVYTHROW_e:
        case ::dRes_ID_ALANM_BTP_FCOWTHROW_e:
            wwFace = daPy_lk_c::daPyFace_TGRABTHROW;
            return true;
        case ::dRes_ID_ALANM_BTP_FDEMOTALKC_e:
            wwFace = daPy_lk_c::daPyFace_TSEYYES;
            return true;
        case ::dRes_ID_ALANM_BTP_FDASHWIND_e:
            wwFace = daPy_lk_c::daPyFace_TDASHKAZE;
            return true;
        case ::dRes_ID_ALANM_BTP_FDEMOMHOP_e:
            wwFace = daPy_lk_c::daPyFace_TJMP;
            return true;
        default:
            break;
        }
        if (btkArc == 0xFFFF && (btp == ::dRes_ID_ALANM_BTP_FA_e || btp == ::dRes_ID_ALANM_BTP_FMABA01_e)) {
            syncSrc = 2;
            switch (btk) {
            case ::dRes_ID_ALANM_BTK_FUNAZUKU_e:
                wwFace = daPy_lk_c::daPyFace_TSEYYES;
                return true;
            case ::dRes_ID_ALANM_BTK_FL_e:
                wwFace = daPy_lk_c::daPyFace_TMABAE_TEL;
                syncSrc = 0;
                return true;
            case ::dRes_ID_ALANM_BTK_FR_e:
                wwFace = daPy_lk_c::daPyFace_TMABAE_TER;
                syncSrc = 0;
                return true;
            case ::dRes_ID_ALANM_BTK_FTURNBACK_e:
                wwFace = daPy_lk_c::daPyFace_TTURNBACK;
                return true;
            default:
                break;
            }
        }
    }
    return false;
}
}  // namespace

void zm_cs_face_reset() {
    s_csFaceOn = false;
    s_csFaceIdx = -1;
    s_csFaceBody = nullptr;
}

void zm_cs_face_off(daPy_lk_c* b) {
    if (!s_csFaceOn) return;
    const bool sameBody = b != NULL && b == s_csFaceBody;
    zm_cs_face_reset();
    if (sameBody) b->resetPriTextureAnime();
    ::zm::dev("csface: off");
}

// After his puppet frame (ww_puppet.inc zm_puppet_frame, right after zm_whistle_puppet_after):
// mirror TP Link's cutscene / sumo face expression onto WW Link.
void zm_cs_face_puppet_after(daPy_lk_c* b, ::daAlink_c* tp) {
    if (b != s_csFaceBody) {
        zm_cs_face_reset();
        s_csFaceBody = b;
    }
    if (b == NULL || tp == NULL || zm_whistle_puppet_on() || zm_cs_face_skip_proc(tp->mProcID)) {
        zm_cs_face_off(b);
        return;
    }
    int wwFace = -1;
    int syncSrc = 0;
    if (!zm_cs_face_pick(tp, wwFace, syncSrc)) {
        zm_cs_face_off(b);
        return;
    }
    if (!s_csFaceOn || wwFace != s_csFaceIdx) {
        b->setPriTextureAnime(u16(wwFace), 0);
        s_csFaceOn = true;
        s_csFaceIdx = wwFace;
        s_csFaceBody = b;
        ::zm::dev("csface: TP proc {:#x} -> WW face {:#x} (sync {})", int(tp->mProcID), wwFace, syncSrc);
    }
    if (syncSrc != 0 && b->mpAnmTexPatternData != NULL) {
        const s16 wwBtpMax = b->mpAnmTexPatternData->getFrameMax();
        f32 t = 0.0f;
        if (syncSrc == 2 && tp->mpFaceBtk != NULL && tp->mpFaceBtk->getFrameMax() > 1) {
            t = tp->mpFaceBtk->getFrame() / f32(tp->mpFaceBtk->getFrameMax());
        } else if (tp->mpFaceBtp != NULL && tp->mpFaceBtp->getFrameMax() > 1) {
            t = tp->mpFaceBtp->getFrame() / f32(tp->mpFaceBtp->getFrameMax());
        } else if (tp->mpFaceBtk != NULL && tp->mpFaceBtk->getFrameMax() > 1) {
            t = tp->mpFaceBtk->getFrame() / f32(tp->mpFaceBtk->getFrameMax());
        }
        if (!(t >= 0.0f)) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        const f32 btpF = wwBtpMax > 1 ? t * f32(wwBtpMax - 1) : 0.0f;
        b->m3530 = u16(btpF);
        if (b->mpTexScrollResData != NULL) {
            const s16 wwBtkMax = b->mpTexScrollResData->getFrameMax();
            b->m3532 = wwBtkMax > 1 ? u16(t * f32(wwBtkMax - 1)) : 0;
        }
    }
}

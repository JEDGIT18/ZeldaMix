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

bool zm_cs_face_skip_proc(int proc) {
    return proc == ::daAlink_c::PROC_OPEN_TREASURE || proc == ::daAlink_c::PROC_DOOR_OPEN ||
           proc == ::daAlink_c::PROC_GET_ITEM || proc == ::daAlink_c::PROC_BOTTLE_DRINK ||
           proc == ::daAlink_c::PROC_TRADE_ITEM_OUT || proc == ::daAlink_c::PROC_DEAD ||
           proc == ::daAlink_c::PROC_GANON_FINISH || proc == ::daAlink_c::PROC_METAMORPHOSE ||
           proc == ::daAlink_c::PROC_METAMORPHOSE_ONLY;
}

bool zm_cs_face_pick(::daAlink_c* tp, int& wwFace, bool& syncFrame) {
    const u16 btp = !tp->mFaceBtpHeap.checkNoSetPriIdx() ? tp->mFaceBtpHeap.mPriIdx : tp->mFaceBtpHeap.mIdx;
    const u16 btk = !tp->mFaceBtkHeap.checkNoSetPriIdx() ? tp->mFaceBtkHeap.mPriIdx : tp->mFaceBtkHeap.mIdx;
    syncFrame = true;
    switch (btp) {
    case ::dRes_ID_ALANM_BTP_FODOROKU_e:
        wwFace = daPy_lk_c::daPyFace_TSURPRISED;
        return true;
    case ::dRes_ID_ALANM_BTP_FB_e:
        wwFace = daPy_lk_c::daPyFace_TMABAB;
        syncFrame = false;
        return true;
    case ::dRes_ID_ALANM_BTP_FGETSWL_e:
        wwFace = daPy_lk_c::daPyFace_TGLAD;
        return true;
    case ::dRes_ID_ALANM_BTP_FC_e:
    case ::dRes_ID_ALANM_BTP_FWAITST_e:
    case ::dRes_ID_ALANM_BTP_FFINISHA_e:
        wwFace = daPy_lk_c::daPyFace_TMABAC;
        syncFrame = false;
        return true;
    case ::dRes_ID_ALANM_BTP_FE_e:
        wwFace = daPy_lk_c::daPyFace_TMABAD;
        syncFrame = false;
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
        syncFrame = false;
        return true;
    case ::dRes_ID_ALANM_BTP_FWAITINSECT_e:
        wwFace = daPy_lk_c::daPyFace_TWAITQ;
        syncFrame = false;
        return true;
    case ::dRes_ID_ALANM_BTP_FI_e:
    case ::dRes_ID_ALANM_BTP_FJ_e:
    case ::dRes_ID_ALANM_BTP_FK_e:
        wwFace = daPy_lk_c::daPyFace_TMABAG;
        syncFrame = false;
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
    if (btp == ::dRes_ID_ALANM_BTP_FA_e || btp == ::dRes_ID_ALANM_BTP_FMABA01_e) {
        switch (btk) {
        case ::dRes_ID_ALANM_BTK_FUNAZUKU_e:
            wwFace = daPy_lk_c::daPyFace_TSEYYES;
            return true;
        case ::dRes_ID_ALANM_BTK_FL_e:
            wwFace = daPy_lk_c::daPyFace_TMABAE_TEL;
            syncFrame = false;
            return true;
        case ::dRes_ID_ALANM_BTK_FR_e:
            wwFace = daPy_lk_c::daPyFace_TMABAE_TER;
            syncFrame = false;
            return true;
        case ::dRes_ID_ALANM_BTK_FTURNBACK_e:
            wwFace = daPy_lk_c::daPyFace_TTURNBACK;
            return true;
        default:
            break;
        }
    }
    return false;
}
}  // namespace

void zm_cs_face_off(daPy_lk_c* b) {
    if (!s_csFaceOn) return;
    s_csFaceOn = false;
    s_csFaceIdx = -1;
    if (b != NULL) b->resetPriTextureAnime();
    ::zm::dev("csface: off");
}

// After his puppet frame (ww_puppet.inc zm_puppet_frame, right after zm_whistle_puppet_after):
// mirror TP Link's cutscene / sumo face expression onto WW Link.
void zm_cs_face_puppet_after(daPy_lk_c* b, ::daAlink_c* tp) {
    if (b == NULL || tp == NULL || zm_whistle_puppet_on() || zm_cs_face_skip_proc(tp->mProcID)) {
        zm_cs_face_off(b);
        return;
    }
    int wwFace = -1;
    bool syncFrame = false;
    if (!zm_cs_face_pick(tp, wwFace, syncFrame)) {
        zm_cs_face_off(b);
        return;
    }
    if (!s_csFaceOn || wwFace != s_csFaceIdx) {
        b->setPriTextureAnime(u16(wwFace), 0);
        s_csFaceOn = true;
        s_csFaceIdx = wwFace;
        ::zm::dev("csface: TP proc {:#x} -> WW face {:#x} (sync {})", int(tp->mProcID), wwFace, syncFrame ? 1 : 0);
    }
    if (syncFrame && b->mpAnmTexPatternData != NULL) {
        const s16 wwBtpMax = b->mpAnmTexPatternData->getFrameMax();
        f32 t = 0.0f;
        if (tp->mpFaceBtp != NULL && tp->mpFaceBtp->getFrameMax() > 1) {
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

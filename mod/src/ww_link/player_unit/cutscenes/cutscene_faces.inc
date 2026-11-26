// TP's cutscene / puppet face animations mapped onto WW Link (R27, also covers
// R24 sumo faces). Included in player_unit.cc inside namespace ww, before
// event_puppet.inc.
//
// While WW Link runs as the event / sumo / puppet stand-in (event_puppet.inc),
// TP Link's own setFaceBasicTexture / setFacePriTexture / setFaceBasicAnime
// still updates mFaceBtpHeap, mFaceBtkHeap, mpFaceBtp and mpFaceBtk on every
// frame of cutscenes, talks and sumo bouts. Here we mirror TP's expressive face
// BTP/BTK onto WW Link via setPriTextureAnime, leaving neutral blink faces (FA
// / FMABA01..03) and procs whose WW animation already supplies WW's own face
// (whistle, chest, door, item get, bottle drink, trade, death, Ganondorf
// finish, wolf transform) untouched.

namespace {
// A TP face is shown on WW Link through his pri texture animation.
bool s_cs_face_on = false;
// The WW face (daPyFace_*) shown (-1: none).
int s_cs_face_idx = -1;
// The body the state above belongs to.
daPy_lk_c* s_cs_face_body = nullptr;

// Procs whose WW animation or puppet handler already owns WW Link's face (do
// not clobber with TP's face BTP/BTK). Includes boss win GLAD/smile
// (PROC_SWORD_UNEQUIP_SP), boss intro/clear, pedestal, twilight gate,
// lava/sand, ending blow, horse item aims (setPriTextureAnime in epona.inc),
// etc.
bool ZmCsFaceSkipProc(int proc) {
  return proc == ::daAlink_c::PROC_OPEN_TREASURE ||
         proc == ::daAlink_c::PROC_DOOR_OPEN ||
         proc == ::daAlink_c::PROC_GET_ITEM ||
         proc == ::daAlink_c::PROC_BOTTLE_DRINK ||
         proc == ::daAlink_c::PROC_TRADE_ITEM_OUT ||
         proc == ::daAlink_c::PROC_DEAD ||
         proc == ::daAlink_c::PROC_GANON_FINISH ||
         proc == ::daAlink_c::PROC_METAMORPHOSE ||
         proc == ::daAlink_c::PROC_METAMORPHOSE_ONLY ||
         proc == ::daAlink_c::PROC_SWORD_UNEQUIP_SP ||
         proc == ::daAlink_c::PROC_BOSS_ATN_WAIT ||
         proc == ::daAlink_c::PROC_LOOK_UP_TO_GET_ITEM ||
         proc == ::daAlink_c::PROC_MASTER_SWORD_STICK ||
         proc == ::daAlink_c::PROC_MASTER_SWORD_PULL ||
         proc == ::daAlink_c::PROC_COPY_ROD_REVIVE ||
         proc == ::daAlink_c::PROC_TW_GATE ||
         proc == ::daAlink_c::PROC_LAVA_RETURN ||
         proc == ::daAlink_c::PROC_SWIM_FREEZE_RETURN ||
         proc == ::daAlink_c::PROC_CUT_DOWN ||
         proc == ::daAlink_c::PROC_CUT_DOWN_LAND ||
         proc == ::daAlink_c::PROC_HORSE_BOW_SUBJECT ||
         proc == ::daAlink_c::PROC_HORSE_BOW_MOVE ||
         proc == ::daAlink_c::PROC_HORSE_BOOMERANG_SUBJECT ||
         proc == ::daAlink_c::PROC_HORSE_BOOMERANG_MOVE ||
         proc == ::daAlink_c::PROC_HORSE_HOOKSHOT_SUBJECT ||
         proc == ::daAlink_c::PROC_HORSE_HOOKSHOT_MOVE;
}

// Picks the WW face (daPyFace_*) for TP Link's face BTP / BTK now into
// `ww_face`; false: no mapping (TP's neutral faces and unmapped ones).
// sync_src: 0 = free-running WW face, 1 = sync to TP mpFaceBtp, 2 = sync to TP
// mpFaceBtk
bool ZmCsFacePick(::daAlink_c* tp, int& ww_face, int& sync_src) {
  const u16 btp_arc = tp->mFaceBtpHeap.getArcNo();
  const u16 btk_arc = tp->mFaceBtkHeap.getArcNo();
  const u16 btp = (btp_arc == 0xFFFF && !tp->mFaceBtpHeap.checkNoSetPriIdx())
                      ? tp->mFaceBtpHeap.mPriIdx
                      : tp->mFaceBtpHeap.mIdx;
  const u16 btk = (btk_arc == 0xFFFF && !tp->mFaceBtkHeap.checkNoSetPriIdx())
                      ? tp->mFaceBtkHeap.mPriIdx
                      : tp->mFaceBtkHeap.mIdx;
  sync_src = 1;
  // Sumo archive (mArcNo == 1): TP d_a_alink.cpp:957-965 encodes sumo faces as
  // id | (1 << 12), which setIdxMask splits into mArcNo == 1 and mIdx == id
  // (0x3F..0x47, alSumou.h:60-68).
  if (btp_arc == 1) {
    switch (btp) {
      case 0x46:  // ALS_FTACKLE_STAGGER (FTANM_UNK_95: stagger)
        ww_face = daPy_lk_c::daPyFace_TWALKPULL;
        return true;
      case 0x44:  // ALS_FPUSHBACK (FTANM_UNK_101: Link's own shove)
        ww_face = daPy_lk_c::daPyFace_TGRABTHROW;
        return true;
      case 0x47:  // ALS_FTACKLESHOCK_RETURN (FTANM_UNK_99: tackles clash)
        ww_face = daPy_lk_c::daPyFace_TGRABNG;
        return true;
      case 0x3F:  // ALS_FLOSE (FTANM_UNK_102: thrown back)
      case 0x40:  // ALS_FPULLBACK (FTANM_UNK_100: shoved off)
      case 0x41:  // ALS_FPUNCH_SHOCK (FTANM_UNK_96: slapped)
      case 0x42:  // ALS_FPUNCHMISS_TACKLESHOCK (FTANM_UNK_97: slap into tackle)
      case 0x43:  // ALS_FPUNCHSHOCK_RETURN (FTANM_UNK_98: slaps clash)
      case 0x45:  // ALS_FTACKLE_SHOCK (FTANM_UNK_94: tackled)
        ww_face = daPy_lk_c::daPyFace_TDAM;
        return true;
      default: return false;
    }
  }
  if (btp_arc == 0xFFFF) {
    switch (btp) {
      case ::dRes_ID_ALANM_BTP_FODOROKU_e:
        ww_face = daPy_lk_c::daPyFace_TSURPRISED;
        return true;
      case ::dRes_ID_ALANM_BTP_FB_e:
        ww_face = daPy_lk_c::daPyFace_TMABAB;
        sync_src = 0;
        return true;
      case ::dRes_ID_ALANM_BTP_FGETSWL_e:
        ww_face = daPy_lk_c::daPyFace_TGLAD;
        return true;
      case ::dRes_ID_ALANM_BTP_FC_e:
      case ::dRes_ID_ALANM_BTP_FWAITST_e:
      case ::dRes_ID_ALANM_BTP_FFINISHA_e:
        ww_face = daPy_lk_c::daPyFace_TMABAC;
        sync_src = 0;
        return true;
      case ::dRes_ID_ALANM_BTP_FE_e:
        ww_face = daPy_lk_c::daPyFace_TMABAD;
        sync_src = 0;
        return true;
      case ::dRes_ID_ALANM_BTP_FCUTST_e:
      case ::dRes_ID_ALANM_BTP_FCUTUNG_e:
      case ::dRes_ID_ALANM_BTP_FCUTRE_e:
      case ::dRes_ID_ALANM_BTP_FCUTUED_e:
        ww_face = daPy_lk_c::daPyFace_TCUT;
        return true;
      case ::dRes_ID_ALANM_BTP_FENTRANCE_e:
        ww_face = daPy_lk_c::daPyFace_TCOMEOUT;
        return true;
      case ::dRes_ID_ALANM_BTP_FASHIMOTO_e:
        ww_face = daPy_lk_c::daPyFace_TMABAE_TEDW;
        sync_src = 0;
        return true;
      case ::dRes_ID_ALANM_BTP_FWAITINSECT_e:
        ww_face = daPy_lk_c::daPyFace_TWAITQ;
        sync_src = 0;
        return true;
      case ::dRes_ID_ALANM_BTP_FI_e:
      case ::dRes_ID_ALANM_BTP_FJ_e:
      case ::dRes_ID_ALANM_BTP_FK_e:
        ww_face = daPy_lk_c::daPyFace_TMABAG;
        sync_src = 0;
        return true;
      case ::dRes_ID_ALANM_BTP_FDAM01_e:
      case ::dRes_ID_ALANM_BTP_FDAMFBW_e:
      case ::dRes_ID_ALANM_BTP_FATDEFNG_e:
        ww_face = daPy_lk_c::daPyFace_TDAM;
        return true;
      case ::dRes_ID_ALANM_BTP_FDAMFFUP_e:
        ww_face = daPy_lk_c::daPyFace_TDAMFFUP;
        return true;
      case ::dRes_ID_ALANM_BTP_FDAMFBUP_e:
        ww_face = daPy_lk_c::daPyFace_TDAMFBUP;
        return true;
      case ::dRes_ID_ALANM_BTP_FDAMFRLUP_e:
        ww_face = daPy_lk_c::daPyFace_TDAMFLUP;
        return true;
      case ::dRes_ID_ALANM_BTP_FPUSHW_e:
        ww_face = daPy_lk_c::daPyFace_TWALKPUSH;
        return true;
      case ::dRes_ID_ALANM_BTP_FPULLW_e:
        ww_face = daPy_lk_c::daPyFace_TWALKPULL;
        return true;
      case ::dRes_ID_ALANM_BTP_FGRABP_e:
        ww_face = daPy_lk_c::daPyFace_TGRABP;
        return true;
      case ::dRes_ID_ALANM_BTP_FGRABUP_e:
        ww_face = daPy_lk_c::daPyFace_TGRABUP;
        return true;
      case ::dRes_ID_ALANM_BTP_FGRABNG_e:
      case ::dRes_ID_ALANM_BTP_FCOWCATCHST_e:
        ww_face = daPy_lk_c::daPyFace_TGRABNG;
        return true;
      case ::dRes_ID_ALANM_BTP_FHEAVYTHROW_e:
      case ::dRes_ID_ALANM_BTP_FCOWTHROW_e:
        ww_face = daPy_lk_c::daPyFace_TGRABTHROW;
        return true;
      case ::dRes_ID_ALANM_BTP_FDEMOTALKC_e:
        ww_face = daPy_lk_c::daPyFace_TSEYYES;
        return true;
      case ::dRes_ID_ALANM_BTP_FDASHWIND_e:
        ww_face = daPy_lk_c::daPyFace_TDASHKAZE;
        return true;
      case ::dRes_ID_ALANM_BTP_FDEMOMHOP_e:
        ww_face = daPy_lk_c::daPyFace_TJMP;
        return true;
      default: break;
    }
    if (btk_arc == 0xFFFF && (btp == ::dRes_ID_ALANM_BTP_FA_e ||
                              btp == ::dRes_ID_ALANM_BTP_FMABA01_e)) {
      sync_src = 2;
      switch (btk) {
        case ::dRes_ID_ALANM_BTK_FUNAZUKU_e:
          ww_face = daPy_lk_c::daPyFace_TSEYYES;
          return true;
        case ::dRes_ID_ALANM_BTK_FL_e:
          ww_face = daPy_lk_c::daPyFace_TMABAE_TEL;
          sync_src = 0;
          return true;
        case ::dRes_ID_ALANM_BTK_FR_e:
          ww_face = daPy_lk_c::daPyFace_TMABAE_TER;
          sync_src = 0;
          return true;
        case ::dRes_ID_ALANM_BTK_FTURNBACK_e:
          ww_face = daPy_lk_c::daPyFace_TTURNBACK;
          return true;
        default: break;
      }
    }
  }
  return false;
}
}  // namespace

// Forgets the face state without touching the body (his body is gone or new).
void ZmCsFaceReset() {
  s_cs_face_on = false;
  s_cs_face_idx = -1;
  s_cs_face_body = nullptr;
}

// Ends a mirrored TP face, if one is on: the pri face is reset on `b` when it
// is the body that got it. Called by WwBodyExecute before WW's execute, and
// from the puppet frame when no TP face applies.
void ZmCsFaceOff(daPy_lk_c* b) {
  if (!s_cs_face_on) {
    return;
  }
  const bool same_body = b != nullptr && b == s_cs_face_body;
  ZmCsFaceReset();
  if (same_body) {
    b->resetPriTextureAnime();
  }
  ::zm::Dev("csface: off");
}

// After his puppet frame (event_puppet.inc ZmPuppetFrame, right after
// ZmWhistlePuppetAfter): mirror TP Link's cutscene / sumo face expression
// onto WW Link.
void ZmCsFacePuppetAfter(daPy_lk_c* b, ::daAlink_c* tp) {
  if (b != s_cs_face_body) {
    ZmCsFaceReset();
    s_cs_face_body = b;
  }
  if (b == nullptr || tp == nullptr || ZmWhistlePuppetOn() ||
      ZmCsFaceSkipProc(tp->mProcID)) {
    ZmCsFaceOff(b);
    return;
  }
  int ww_face = -1;
  int sync_src = 0;
  if (!ZmCsFacePick(tp, ww_face, sync_src)) {
    ZmCsFaceOff(b);
    return;
  }
  if (!s_cs_face_on || ww_face != s_cs_face_idx) {
    b->setPriTextureAnime(static_cast<u16>(ww_face), 0);
    s_cs_face_on = true;
    s_cs_face_idx = ww_face;
    s_cs_face_body = b;
    ::zm::Dev("csface: TP proc {:#x} -> WW face {:#x} (sync {})",
              static_cast<int>(tp->mProcID), ww_face, sync_src);
  }
  if (sync_src != 0 && b->mpAnmTexPatternData != nullptr) {
    const s16 ww_btp_max = b->mpAnmTexPatternData->getFrameMax();
    f32 t = 0.0f;
    if (sync_src == 2 && tp->mpFaceBtk != nullptr &&
        tp->mpFaceBtk->getFrameMax() > 1) {
      t = tp->mpFaceBtk->getFrame() /
          static_cast<f32>(tp->mpFaceBtk->getFrameMax());
    } else if (tp->mpFaceBtp != nullptr && tp->mpFaceBtp->getFrameMax() > 1) {
      t = tp->mpFaceBtp->getFrame() /
          static_cast<f32>(tp->mpFaceBtp->getFrameMax());
    } else if (tp->mpFaceBtk != nullptr && tp->mpFaceBtk->getFrameMax() > 1) {
      t = tp->mpFaceBtk->getFrame() /
          static_cast<f32>(tp->mpFaceBtk->getFrameMax());
    }
    if (!(t >= 0.0f)) {
      t = 0.0f;
    }
    if (t > 1.0f) {
      t = 1.0f;
    }
    const f32 btp_f =
        ww_btp_max > 1 ? t * static_cast<f32>(ww_btp_max - 1) : 0.0f;
    b->m3530 = static_cast<u16>(btp_f);
    if (b->mpTexScrollResData != nullptr) {
      const s16 ww_btk_max = b->mpTexScrollResData->getFrameMax();
      b->m3532 = ww_btk_max > 1
                     ? static_cast<u16>(t * static_cast<f32>(ww_btk_max - 1))
                     : 0;
    }
  }
}

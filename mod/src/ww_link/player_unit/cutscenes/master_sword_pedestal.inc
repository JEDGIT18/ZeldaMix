// TP's Master Sword pedestal and the sword / rod revive as WW Link (cutscene
// group C, user picks 2026-10-22). Included in player_unit.cc inside namespace
// ww, after scripted_cutscenes.inc (its WW demo animations) and before
// event_puppet.inc.
//
// TP (d_a_alink.cpp setDoStatus / checkNextActionFromButton,
// d_a_tag_Lv6Gate.cpp, d_a_tag_kmsg.cpp):
//  - "Strike": the attention action entry is ETC on a Tag_Lv6Gate (Temple of
//    Time ruins, F_SP117 room 2) or a type 3 Tag_KMsg (Sacred Grove pedestal,
//    room 1), no equip animation, Master / Light Sword selected; A -> the tag's
//    stabMasterSword() and his wait. The tag then orders its event
//    (LV6_GATE_APPEAR / EXTINCTION): TP Link's cuts 079 PROC_MASTER_SWORD_STICK
//    (ANM_DEMO_MASTER_SWORD_STICK, the hold ANM_DEMO_MASTER_SWORD_WAIT after
//    it) and 080 PROC_MASTER_SWORD_PULL, then PROC_UNEQUIP; the tag keeps his
//    shield on his back (onShieldBackBone) the whole event.
//  - procCopyRodRevive (ANM_GET_MASTER_SWORD, the raise): prm0 1 the Master
//    Sword turned Light Sword in the Palace of Twilight (Obj_SwBallC "lbsw"
//    REVIVE_MASTER_SWORD, switches 0x3d + 0x3e), prm0 0 the Dominion Rod
//    (Shad's SHAD_TO_CHANT_SPELL1, TP's rod model on TP Link).
// Here: the A trigger is his (TP's rule), TP's event runs TP Link and WW Link,
// the event puppet, is drawn with:
//  - stick: Wind Waker's own Master Sword pull (its demo animations, LkD
//    "21_*", Demo21) timed to TP's phases (ZmPedDefaults; PEDSTICK tuning
//    lines), his sword in his hands, his shield on his back;
//  - pull: WW's power-up raise (ANM_POWUP), then WW's own sheath
//    (boss_demos.inc PROC_UNEQUIP);
//  - revive: prm0 1 ANM_POWUP with his sword; prm0 0 the baton
//    (dominion_rod.inc) and actiontaktrup.

namespace {
// One phase of TP's stick: from TP's frame 'tp_from' (phase 0: the stick, 1:
// the hold after it) WW Link shows the WW demo animation 'lkd' at frame ww_from
// + (TP frame - tp_from) * scale (scale 0: held)
struct ZmPedRow {
  int phase;
  f32 tp_from;
  char lkd[40];
  f32 ww_from, scale;
};
// The stick table in use (ZmPedDefaults or the PEDSTICK lines) and its row
// count.
ZmPedRow s_ped_rows[8] = {};
int s_ped_row_n = 0;
int s_ped_pull = daPy_lk_c::ANM_POWUP;  // PEDPULL=ww_anm_hex[,rate]
// The rate WW's pull animation plays at (PEDPULL).
f32 s_ped_pull_rate = 1.0f;
const void* s_ped_anm = nullptr;  // the WW demo animation on his body
// TP's onShieldBackBone through the pedestal event
bool s_ped_shield_back = false;
// TP Link's proc at the last puppet frame (-1: none yet); a new one restarts
// the WW animation.
int s_ped_proc = -1;
u32 s_ped_strike_at = 0xFFFFFFFF;  // the frame TP's "Strike" was shown
bool s_ped_upper = false;  // his upper body on actiontaktrup (the rod revive)

// the default stick table (PEDSTICK lines replace it)
void ZmPedDefaults() {
  static bool s_done = false;
  if (s_done) {
    return;
  }
  s_done = true;
  // (user: WW's own Master Sword pull, Demo21 21_cl_cut2: from his grip on the
  // sword standing in the pedestal (frame 0) he lifts it up two-handed (frame
  // 89); TP's stab is that lift played forward then back: TP frames 0-30 raise
  // it (WW 29 -> 89), 30-40 the stab down to the grip (WW 89 -> 0), then the
  // grip held through TP's hold)
  const ZmPedRow rows[] = {
      {0, 0.0f, "21_cl_cut2_o", 29.0f, 2.0f},
      {0, 30.0f, "21_cl_cut2_o", 89.0f, -9.0f},
      {0, 40.0f, "21_cl_cut2_o", 0.0f, 0.0f},
      {1, 0.0f, "21_cl_cut2_o", 0.0f, 0.0f},
  };
  s_ped_row_n = 0;
  for (const ZmPedRow& r : rows) {
    s_ped_rows[s_ped_row_n++] = r;
  }
}

// PEDSTICK=phase,tp_from,lkd,ww_from,scale (all lines: the table) /
// PEDPULL=ww_anm_hex,rate (live tuning file)
void ZmPedRead() {
  ZmPedDefaults();
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_tick = 0;
  if (s_file == nullptr || (s_tick++ % 15) != 0) {
    return;
  }
  FILE* f = std::fopen(s_file, "r");
  if (f == nullptr) {
    return;
  }
  char line[160];
  ZmPedRow rows[8];
  int n = 0;
  while (std::fgets(line, sizeof(line), f)) {
    ZmPedRow r{};
    char nm[40] = {};
    if (n < 8 && std::sscanf(line, "PEDSTICK=%d,%f,%39[^,],%f,%f", &r.phase,
                             &r.tp_from, nm, &r.ww_from, &r.scale) == 5) {
      std::snprintf(r.lkd, sizeof(r.lkd), "%s", nm);
      rows[n++] = r;
    }
    int a = 0;
    f32 rate = 1.0f;
    if (std::sscanf(line, "PEDPULL=%x,%f", &a, &rate) >= 1) {
      s_ped_pull = a;
      s_ped_pull_rate = rate;
    }
  }
  std::fclose(f);
  if (n > 0) {
    for (int i = 0; i < n; ++i) {
      s_ped_rows[i] = rows[i];
    }
    s_ped_row_n = n;
  }
}

// his sword in his hand (no draw animation: TP's event has it there)
void ZmPedSword(daPy_lk_c* b) {
  if (b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e || !b->checkSwordEquip()) {
    return;
  }
  b->deleteEquipItem(FALSE);
  b->setSwordModel(FALSE);
}
}  // namespace

// checkNextActionFromButton (port rule), after the call grass: TP's "Strike" by
// the pedestal (TP setDoStatus: attention ETC on Tag_Lv6Gate / Tag_KMsg type 3,
// no equip animation, Master Sword selected); A -> the tag's stabMasterSword()
// (TP checkNextActionFromButton). True: he struck it.
bool ZmPedestalCheck(daPy_lk_c* b) {
  // lab: ZM_DEV_LBSW=1 - both Sols placed in the Palace of Twilight (switches
  // 0x3d + 0x3e of the lbsw pedestal's room): its REVIVE_MASTER_SWORD event
  // starts (D_MN08 room 0 layer 14)
  if (static const bool kDevLbswOn = std::getenv("ZM_DEV_LBSW") != nullptr;
      kDevLbswOn) {
    static int s_frames = 0, s_done = 0;
    if (!s_done && ++s_frames > 90) {
      if (fopAc_ac_c* sw = static_cast<fopAc_ac_c*>(
              ::fopAcM_SearchByName(::fpcNm_Obj_SwBallC_e))) {
        ::fopAcM_onSwitch(sw, 0x3d);
        ::fopAcM_onSwitch(sw, 0x3e);
        ::zm::Dev("lab: lbsw switches 0x3d + 0x3e on (Light Sword revive)");
      } else {
        ::zm::Dev("lab: no lbsw pedestal here");
      }
      s_done = 1;
    }
  }
  if (b->mpAttnEntryA == nullptr || b->mpAttnActorA == nullptr) {
    return false;
  }
  if (b->mpAttnEntryA->mType != ::fopAc_attn_ETC_e) {
    return false;
  }
  fopAc_ac_c* tag = b->mpAttnActorA;
  const s16 nm = fopAcM_GetName(tag);
  const bool gate = nm == ::fpcNm_Tag_Lv6Gate_e;
  if (!gate && !(nm == ::fpcNm_TAG_KMSG_e &&
                 (static_cast<::daTag_KMsg_c*>(tag))->getType() == 3)) {
    return false;
  }
  if (b->checkEquipAnime() || !::daPy_py_c::checkMasterSwordEquip()) {
    return false;
  }
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_STRIKE, 0);
  s_ped_strike_at = static_cast<u32>(g_Counter.mTimer);
  if (!b->doTrigger()) {
    return false;
  }
  if (gate) {
    (static_cast<::daTagLv6Gate_c*>(tag))->stabMasterSword();
  } else {
    (static_cast<::daTag_KMsg_c*>(tag))->stabMasterSword();
  }
  b->mNormalSpeed = 0.0f;
  b->speedF = 0.0f;
  ::zm::Dev("pedestal: Strike - {} stabMasterSword",
            gate ? "Tag_Lv6Gate" : "Tag_KMsg type 3");
  return true;
}

// execute's end (port rule): WW turns its jump-attack label (dActStts_UNK43,
// which TP's "Strike" reads back as: sheets/buttons.json jump_attack) into
// "Jump" - not TP's Strike set this frame. True: keep it.
bool ZmPedestalStrike() {
  return s_ped_strike_at == static_cast<u32>(g_Counter.mTimer);
}

// setItemModel (port rule): his shield on his back with his sword in his hand
// (TP onShieldBackBone)
bool ZmShieldBack(daPy_lk_c* b) {
  return (s_ped_shield_back &&
          b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) ||
         ZmHorseShieldBack(b);
}

// The event puppet (event_puppet.inc): TP's stick / pull / revive procs. False:
// not one of them.
bool ZmPuppetPedestal(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (tp == nullptr) {
    return false;
  }
  ZmPedRead();
  const bool fresh = tp_proc != s_ped_proc;
  s_ped_proc = tp_proc;
  if (tp_proc == ::daAlink_c::PROC_MASTER_SWORD_STICK ||
      tp_proc == ::daAlink_c::PROC_MASTER_SWORD_PULL) {
    s_ped_shield_back = true;
  } else if (tp_proc != ::daAlink_c::PROC_UNEQUIP) {
    s_ped_shield_back = false;
  }
  const f32 tp_frame = tp->mUnderFrameCtrl[0].getFrame();
  if (tp_proc == ::daAlink_c::PROC_MASTER_SWORD_STICK) {
    ZmPedSword(b);
    b->m34C2 = 0;
    // (TP: the hold after the stick)
    const int phase = tp->mProcVar2.field_0x300c != 0 ? 1 : 0;
    int row = -1;
    for (int i = 0; i < s_ped_row_n; ++i) {
      if (s_ped_rows[i].phase == phase && tp_frame >= s_ped_rows[i].tp_from) {
        row = i;
      }
    }
    if (row < 0) {
      return true;
    }
    const ZmPedRow& r = s_ped_rows[row];
    J3DAnmTransform* anm = ZmLkdAnim(r.lkd);
    if (anm == nullptr) {
      return true;
    }
    if (anm != s_ped_anm || puppet_anm != -2) {
      s_ped_anm = anm;
      ZmCsSetLkd(b, anm, 0.0f, 0.0f);
      puppet_anm = -2;
      ::zm::Dev("pedestal: TP stick phase {} frame {:.0f} -> WW {} ({} frames)",
                phase, tp_frame, r.lkd, static_cast<int>(anm->getFrameMax()));
    }
    const f32 end = static_cast<f32>(anm->getFrameMax());
    f32 f = (r.ww_from < 0.0f ? end - 1.0f : r.ww_from) +
            (tp_frame - r.tp_from) * r.scale;
    f = cLib_minMaxLimit(f, 0.0f, end - 1.0f);
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    fc.setRate(0.0f);
    fc.setFrame(f);
    anm->setFrame(f);
    return true;
  }
  s_ped_anm = nullptr;
  if (tp_proc == ::daAlink_c::PROC_MASTER_SWORD_PULL ||
      (tp_proc == ::daAlink_c::PROC_COPY_ROD_REVIVE &&
       tp->mDemo.getParam0() != 0)) {
    ZmPedSword(b);
    b->m34C2 = 0;
    const int anm = tp_proc == ::daAlink_c::PROC_MASTER_SWORD_PULL
                        ? s_ped_pull
                        : static_cast<int>(daPy_lk_c::ANM_POWUP);
    if (fresh || puppet_anm != anm) {
      b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm),
                            tp_proc == ::daAlink_c::PROC_MASTER_SWORD_PULL
                                ? s_ped_pull_rate
                                : 1.0f,
                            0.0f, -1, 5.0f);
      puppet_anm = anm;
      ::zm::Dev("pedestal: TP {} -> WW {:#x}",
                tp_proc == ::daAlink_c::PROC_MASTER_SWORD_PULL
                    ? "pull"
                    : "Light Sword revive",
                anm);
    }
    return true;
  }
  // prm0 0: the Dominion Rod (the baton, actiontaktrup)
  if (tp_proc == ::daAlink_c::PROC_COPY_ROD_REVIVE) {
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
      b->deleteEquipItem(FALSE);
    }
    if (s_crod_baton == nullptr) {
      JKRHeap* old_heap = mDoExt_setCurrentHeap(::mDoExt_getArchiveHeap());
      b->initModel(&s_crod_baton, dRes_INDEX_LINK_BDL_TAKT_e, 0x37221222);
      mDoExt_setCurrentHeap(old_heap);
    }
    b->m34C2 = 0;
    if (fresh || puppet_anm != daPy_lk_c::ANM_WAITS) {
      b->setSingleMoveAnime(daPy_lk_c::ANM_WAITS, 1.0f, 0.0f, -1, 5.0f);
      b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_ACTIONTAKTRUP_e,
                          daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
      puppet_anm = daPy_lk_c::ANM_WAITS;
      s_ped_upper = true;
      ::zm::Dev("pedestal: TP rod revive -> WW baton actiontaktrup");
    }
    return true;
  }
  return false;
}

// After his puppet frame (event_puppet.inc): the baton in his left hand while
// TP's rod revive runs
void ZmPedestalPuppetAfter(daPy_lk_c* b, ::daAlink_c* tp) {
  if (s_ped_upper && tp->mProcID != ::daAlink_c::PROC_COPY_ROD_REVIVE) {
    s_ped_upper = false;
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
  }
  if (s_crod_baton == nullptr ||
      tp->mProcID != ::daAlink_c::PROC_COPY_ROD_REVIVE ||
      tp->mDemo.getParam0() != 0) {
    return;
  }
  s_crod_baton->setBaseTRMtx(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e));
  s_crod_baton->calc();
}

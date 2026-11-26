// Boss and miniboss demos (cutscene group D, user picks 2026-10-22). TP's boss
// code gives TP Link a demo mode, TP's procs play it; WW Link (the event
// puppet) is drawn with WW's own animations keyed on TP Link's proc, so one
// rule covers every boss:
//   intro, mode 23 (d_a_e_fm.cpp, d_a_b_bq.cpp, d_a_e_mk.cpp, ..., Snowpeak
//   LV5R05BT) -> PROC_ATN_ACTOR_WAIT /
//     MOVE (TP: swordEquip, then the attention stance): WW's own sword draw
//     (setAnimeEquipSword: upper REST, the sword in his hand at its frame 7)
//     and WW's Z-target stance ANM_ATNRS - what WW's own boss intros give him
//     (DEMO_A_WAIT, d_a_btd.cpp); a step: ATNWLS / ATNWRS by TP's side speed
//   the brace as the boss shows itself, mode 34 -> PROC_BOSS_ATN_WAIT (TP:
//   ANM_APPEARANCE): WW's own reaction to a
//     boss (dProcSurprised: ANM_SURPRISED, then ANM_SURPRISEDWAIT)
//   win, mode 30 -> PROC_SWORD_UNEQUIP_SP (TP: ANM_FINISH flourish,
//   ANM_FINISH_END sheath held at frame 13):
//     WW's own boss win (d_a_btd.cpp / d_a_bwd.cpp / d_a_bst.cpp: smile, then
//     DEMO 29 = dProcDance, ANM_GLAD the cheer) - the cheer from the start of
//     TP's flourish, then WW's own sheath (setAnimeUnequip) and his smile
//     (dProcSmile: wait, face texture 143) while TP holds its sheathed pose
//   boss clear (BOSSCLEAR01-07, d_a_obj_bosswarp.cpp): mode 12 -> PROC_UNEQUIP
//   (prm1 0 put away: WW's own put
//     away REST / TAKE; prm1 1 draw), mode 48 -> PROC_LOOK_UP_TO_GET_ITEM: WW's
//     ANM_LOOKUP (dProcLookUp)
// Included in player_unit.cc inside namespace ww.

namespace {
int s_csb_proc = -1;  // the TP proc this branch played last
int s_csb_step = 0;   // the win: 0 cheer, 1 sheathed and smiling
// frames into it (the cheer's length is known once its animation is in)
int s_csb_frames = 0;
}  // namespace

// His sword in his hand by his own draw (unless it is there, coming, or he has
// none)
void ZmCsbDraw(daPy_lk_c* b) {
  if (b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e || b->checkEquipAnime() ||
      !b->checkSwordEquip()) {
    return;
  }
  b->setAnimeEquipSword(TRUE);
  ::zm::Dev("boss demo: WW sword draw");
}

// What he holds put away by his own put-away (sword: REST, items: TAKE)
void ZmCsbPutAway(daPy_lk_c* b) {
  if (b->mEquipItem == daPy_lk_c::daPyItem_NONE_e || b->checkEquipAnime()) {
    return;
  }
  b->setAnimeUnequip();
  ::zm::Dev("boss demo: WW put away");
}

// The event puppet (event_puppet.inc): false = not one of these procs
bool ZmPuppetCsboss(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (tp == nullptr) {
    return false;
  }
  // dev: ZM_DEV_EQUIP=1 gives the lab sword once Link is up (WwLabSetup) - a
  // boss intro at the lab's room load comes before that: the sword now, as a
  // save has it
  static bool s_dev_sword = [] {
    const char* v = std::getenv("ZM_DEV_EQUIP");
    return v && *v == '1';
  }();
  if (s_dev_sword) {
    s_dev_sword = false;
    ::dComIfGs_setSelectEquipSword(::dItemNo_SWORD_e);
    ::dComIfGs_setSelectEquipShield(::dItemNo_SHIELD_e);
  }
  const bool fresh = tp_proc != s_csb_proc;
  s_csb_proc = tp_proc;
  // (TP's attention stance outside an event is no boss demo: TP Link watching
  // his boomerang after he got off Epona mid-throw, a puppet frame on the
  // hand-back - it drew his sword)
  if ((tp_proc == ::daAlink_c::PROC_ATN_ACTOR_WAIT ||
       tp_proc == ::daAlink_c::PROC_ATN_ACTOR_MOVE) &&
      ::dComIfGp_event_runCheck()) {
    if (fresh) {
      ::zm::Dev(
          "boss demo: TP attention stance (demo {} prm1 {}) -> WW draw + atnrs",
          static_cast<int>(tp->mDemo.getDemoMode()),
          static_cast<int>(tp->mDemo.getParam1()));
    }
    ZmCsbDraw(b);
    b->m34C2 = 0;
    int anm = daPy_lk_c::ANM_ATNRS;
    f32 rate = b->m_HIO->mAtnMove.m.field_0x24;
    const f32 v = b->mNormalSpeed;
    // TP's side step: by his move direction
    if (tp_proc == ::daAlink_c::PROC_ATN_ACTOR_MOVE && v >= 0.6f) {
      const f32 side =
          cM_ssin(static_cast<s16>(tp->current.angle.y - tp->shape_angle.y));
      anm = side > 0.0f ? daPy_lk_c::ANM_ATNWLS : daPy_lk_c::ANM_ATNWRS;
      rate = cLib_minMaxLimit(v / 6.0f, 0.3f, 2.0f);
    }
    if (anm != puppet_anm) {
      b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm), rate, 0.0f,
                            -1, 5.0f);
      puppet_anm = anm;
    } else {
      b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setRate(rate);
    }
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_BOSS_ATN_WAIT) {
    // mode 34, every boss intro (TP: ANM_APPEARANCE, the brace as the boss
    // shows itself): what WW Link does when a boss shows itself in WW's own
    // intros (d_a_btd.cpp, d_a_bwd.cpp, d_a_bmd.cpp: DEMO_SURPRISED =
    // dProcSurprised) - ANM_SURPRISED, then ANM_SURPRISEDWAIT; his sword drawn
    // only when TP's is
    b->m34C2 = 0;
    if (tp->mEquipItem == 0x103) {
      ZmCsbDraw(b);
    }
    if (fresh) {
      s_csb_frames = 0;
      b->setSingleMoveAnime(daPy_lk_c::ANM_SURPRISED, 1.0f, 0.0f, -1, 3.0f);
      puppet_anm = daPy_lk_c::ANM_SURPRISED;
      ::zm::Dev(
          "boss demo: TP boss brace (demo {}) -> WW surprised (TP sword {})",
          static_cast<int>(tp->mDemo.getDemoMode()), tp->mEquipItem == 0x103);
    }
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (puppet_anm == daPy_lk_c::ANM_SURPRISED && ++s_csb_frames > 10 &&
        fc.getEnd() > 2 &&
        fc.getFrame() >= static_cast<f32>(fc.getEnd()) - 1.0f) {
      // (dProcSurprised: the face keeps its frame)
      const u16 t0 = b->m3530, t1 = b->m3532;
      b->setSingleMoveAnime(daPy_lk_c::ANM_SURPRISEDWAIT, 1.0f, 0.0f, -1, 3.0f);
      b->m3530 = t0;
      b->m3532 = t1;
      puppet_anm = daPy_lk_c::ANM_SURPRISEDWAIT;
    }
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_SWORD_UNEQUIP_SP) {
    b->m34C2 = 0;
    if (fresh) {
      s_csb_step = 0;
      s_csb_frames = 0;
      // (dProcDance_init)
      b->setSingleMoveAnime(daPy_lk_c::ANM_GLAD, 1.0f, 0.0f, -1, 5.0f);
      puppet_anm = daPy_lk_c::ANM_GLAD;
      ::zm::Dev("boss demo: TP flourish (demo {} prm0 {}) -> WW cheer (glad)",
                static_cast<int>(tp->mDemo.getDemoMode()),
                static_cast<int>(tp->mDemo.getParam0()));
    }
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (s_csb_step == 0 && ++s_csb_frames > 10 &&
        (puppet_anm != daPy_lk_c::ANM_GLAD || s_csb_frames > 120 ||
         (fc.getEnd() > 2 &&
          fc.getFrame() >= static_cast<f32>(fc.getEnd()) - 1.0f))) {
      s_csb_step = 1;
      ZmCsbPutAway(b);
      // (dProcSmile_init)
      b->setSingleMoveAnime(daPy_lk_c::ANM_WAITS, 1.0f, 0.0f, -1, 5.0f);
      b->setTextureAnime(143, 0);
      puppet_anm = daPy_lk_c::ANM_WAITS;
      ::zm::Dev("boss demo: WW cheer done (TP frame {:.0f}) -> sheath + smile",
                tp->mUnderFrameCtrl[0].getFrame());
    }
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_UNEQUIP) {
    if (fresh) {
      const int p1 = tp->mDemo.getParam1();
      ::zm::Dev("boss demo: TP unequip prm1 {}", p1);
      if (p1 == 0) {
        ZmCsbPutAway(b);
      } else if (p1 == 1) {
        ZmCsbDraw(b);
      }
    }
    return false;  // (his wait / walk by TP's speed)
  }
  if (tp_proc == ::daAlink_c::PROC_LOOK_UP) {
    // mode 47 (TP: ANM_GET_A_WAIT2, his face up to the heart or the mirror
    // shard; d_a_b_dre.cpp:577, 629 Argorok's death, d_a_b_yo.cpp:2594,
    // d_a_b_tn.cpp:1767, d_a_b_ds.cpp:1334): WW's LOOKUP, held (D107). TP does
    // not put the sword away here (the boss clear's own mode 12 does)
    b->m34C2 = 0;
    if (fresh) {
      // (dProcLookUp_init)
      b->setSingleMoveAnime(daPy_lk_c::ANM_LOOKUP, 1.0f, 0.0f, -1, 5.0f);
      puppet_anm = daPy_lk_c::ANM_LOOKUP;
      ::zm::Dev("boss demo: TP look up (demo {} prm0 {}) -> WW lookup",
                static_cast<int>(tp->mDemo.getDemoMode()),
                static_cast<int>(tp->mDemo.getParam0()));
    }
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_LOOK_UP_TO_GET_ITEM) {
    b->m34C2 = 0;
    if (fresh) {
      ZmCsbPutAway(b);
      // (the boss clear's one frame of PROC_LOOK_UP started it)
      // (dProcLookUp_init)
      if (puppet_anm != daPy_lk_c::ANM_LOOKUP) {
        b->setSingleMoveAnime(daPy_lk_c::ANM_LOOKUP, 1.0f, 0.0f, -1, 5.0f);
      }
      puppet_anm = daPy_lk_c::ANM_LOOKUP;
      ::zm::Dev("boss demo: TP look up to the heart -> WW lookup");
    }
    return true;
  }
  return false;
}

// Lab: ZM_DEV_BOSSCLEAR=1 - the boss warp (Obj_BossWarp, first time: param bit
// 27, switch 0xFF = shown) 300 in front of Link once he is up; in a boss stage
// (D_MN05A, D_MN04A, D_MN01A, D_MN10A, D_MN11A, D_MN06A, D_MN07A, D_MN08A) it
// orders that stage's BOSSCLEARxx event itself, as after the boss
void ZmCsbossLab(::daAlink_c* a) {
  static const bool kDevBossClearOn = [] {
    const char* v = std::getenv("ZM_DEV_BOSSCLEAR");
    return v && *v == '1';
  }();
  static int s_wait = 0;
  if (!kDevBossClearOn || a == nullptr || s_wait < 0 || ++s_wait < 60) {
    return;
  }
  s_wait = -1;
  const s16 yaw = a->shape_angle.y;
  ::cXyz pos(a->current.pos.x + 300.0f * ::cM_ssin(yaw), a->current.pos.y,
             a->current.pos.z + 300.0f * ::cM_scos(yaw));
  ::csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
  const u32 param = (1u << 27) | 0xFF00u | 0xFFu;
  const fpc_ProcID id =
      ::fopAcM_create(::fpcNm_Obj_BossWarp_e, param, &pos,
                      ::fopAcM_GetRoomNo(a), &ang, nullptr, -1);
  ::zm::Dev("lab: boss warp spawned (proc id {}, param {:#x})",
            static_cast<int>(id), param);
}

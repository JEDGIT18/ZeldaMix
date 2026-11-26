// The Hero's Shade's lessons (cutscene group C, user picks 2026-10-22: option A
// for every skill). Stage F_SP200 (room 0 layer 7, daNpc_Kn_c). TP's events
// (KN_tch01D..07D / KN_a event lists) give TP Link demo modes that run his own
// skill procs as demonstrations; WW Link (the event puppet) is drawn with WW's
// own animations keyed on TP Link's proc, one phase per TP proc (two-animation
// chains play on as TP moves on), his sword and shield in his hands where TP's
// are:
//   ready: 76 PROC_SWORD_READY / 23 PROC_ATN_ACTOR_WAIT -> WW's sword draw +
//   WAITB (his battle stance) nod: 60 PROC_NOD -> SEYYES Ending Blow: 81
//   PROC_CUT_DOWN / _LAND, 16 PROC_BACK_JUMP / _LAND -> JATTACK, JATTACKLAND,
//   ROLLB, ROLLBLAND
//     (as WW Link's own Ending Blow, ending_blow.inc)
//   Shield Attack: 75 PROC_GUARD_ATTACK -> DIFENCEA
//   Back Slice: 82 PROC_TURN_MOVE, then PROC_CUT_FINISH_JUMP_UP / _LAND ->
//   MROLLLC (WW's roll-around parry cut)
//     through all three, then WAITB
//   Helm Splitter: 83 PROC_CUT_HEAD / _LAND -> MJMPC (WW's jump-over parry cut)
//   through both, then WAITB Mortal Draw: 87 PROC_CUT_FAST_READY -> WW's sheath
//   + CROUCH; 84 PROC_CUT_FINISH -> sword in hand + CUTR Jump Strike: 92
//   PROC_CUT_LARGE_JUMP_CHARGE / PROC_CUT_TURN_MOVE -> CUTTURNP (held); 86
//   PROC_CUT_LARGE_JUMP /
//     _LAND -> JATTACK, JATTACKLAND
//   Great Spin: 36 prm0 51 PROC_CUT_TURN -> CUTTURNB (WW's Hurricane Spin: his
//   model turned by m34EC as WW's
//     procCutRoll turns it, cutRoll HIO turn speed and length), the last turn
//     finished to his facing, then WAITB
//   flourish: 30 prm0 1 PROC_SWORD_UNEQUIP_SP -> POWUP (WW's Master Sword
//   raise); prm0 0 -> WW's sheath + WAITS
// Included in player_unit.cc inside namespace ww.
namespace {
int s_sh_key = -1;  // TP proc * 16 + its demo prm0 the phase was started for
// after this phase's animation: this one (WAITB), or -1 hold / -2 the Hurricane
// Spin
int s_sh_next = -1;
// the Hurricane Spin: frames of full turn left (WW procCutRoll
// mProcVar0.m34D0); -1 finishing the turn
int s_sh_spin = 0;
// his body turned by m34EC (WW's spin turns his model, not his facing)
bool s_sh_twist = false;
}  // namespace

// Returns whether the stage is the Shade's arena (F_SP200).
bool ZmShadeStage() {
  const char* st = ::dComIfGp_getStartStageName();
  return st != nullptr && std::strcmp(st, "F_SP200") == 0;
}

// His sword (and shield) in his hands at once, as TP's are
void ZmShadeSwordInHand(daPy_lk_c* b) {
  if (b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e || !b->checkSwordEquip()) {
    return;
  }
  b->deleteEquipItem(FALSE);
  b->setSwordModel(FALSE);
}

// His own draw (upper REST, the sword in his hand at its frame 7)
void ZmShadeDraw(daPy_lk_c* b) {
  if (b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e || b->checkEquipAnime() ||
      !b->checkSwordEquip()) {
    return;
  }
  b->setAnimeEquipSword(TRUE);
}

// His own sheath
void ZmShadeSheath(daPy_lk_c* b) {
  if (b->mEquipItem == daPy_lk_c::daPyItem_NONE_e || b->checkEquipAnime()) {
    return;
  }
  b->setAnimeUnequip();
}

// Plays WW animation `anm` on the puppet and records it in `puppet_anm`.
void ZmShadePlay(daPy_lk_c* b, int& puppet_anm, int anm, f32 rate = 1.0f,
                 f32 start = 0.0f, s16 end = -1, f32 blend = 5.0f) {
  b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm), rate, start, end,
                        blend);
  puppet_anm = anm;
}

// The Shade's gift (ww_link/cutscenes/heros_shade_lessons.cc: his "My Nth gift
// is... X!" line): WW's item-get holdup (itemget, played once and held) with
// the item in his raised left hand - the Deku Leaf and the Skull Hammer are
// WW's own left-hand items; for an arrow gift his bow, moved to the left hand
// after his frame (ZmShadePuppetAfter)
namespace {
int s_gift_on = -1;  // the item being held up, or -1
s16 s_gift_yaw = 0;  // from him to the gift's camera
cXyz s_gift_pos;     // where he stands
// dist, eye up, centre up, fovy, angle from his facing (degrees)
f32 s_gift_cam[5] = {420.0f, 105.0f, 110.0f, 55.0f, 150.0f};
}  // namespace
// (only while it is shown: a reset in the title card leaves s_gift_on set)
bool ZmShadeGiftOn() {
  return s_gift_on >= 0 && ::zm::ShadeGiftShow() >= 0 && ZmShadeStage();
}
// The gift's view (user, 2026-11-24: WW's item get): a still camera in front of
// him until the title card is over - TP's own event camera circles the two, so
// he was seen from the side and from behind. TP's camera goes on underneath
// (item_cameras.cc gives it its own view back before its next frame).
bool ZmShadeGiftCamera(cXyz* eye, cXyz* center, f32* fovy) {
  if (!ZmShadeGiftOn()) {
    return false;
  }
  *center = s_gift_pos;
  center->y += s_gift_cam[2];
  eye->set(s_gift_pos.x + s_gift_cam[0] * cM_ssin(s_gift_yaw),
           s_gift_pos.y + s_gift_cam[1],
           s_gift_pos.z + s_gift_cam[0] * cM_scos(s_gift_yaw));
  *fovy = s_gift_cam[3];
  return true;
}
// The gift's holdup on the puppet while TP shows the gift's line. Returns
// false when no gift is shown (and ends the holdup that was).
bool ZmShadeGift(daPy_lk_c* b, int& puppet_anm) {
  const int gift = ::zm::ShadeGiftShow();
  if (gift < 0) {
    if (s_gift_on >= 0) {
      s_gift_on = -1;
      b->deleteEquipItem(FALSE);
      s_sh_key = -1;
      ::zm::Dev("shade: gift holdup over");
    }
    return false;
  }
  if (s_gift_on != gift) {
    s_gift_on = gift;
    if (const char* v = std::getenv("ZM_DEV_GIFTCAM")) {
      std::sscanf(v, "%f,%f,%f,%f,%f", &s_gift_cam[0], &s_gift_cam[1],
                  &s_gift_cam[2], &s_gift_cam[3], &s_gift_cam[4]);
    }
    // (over his shoulder: the Shade stays in the picture)
    s_gift_yaw = static_cast<s16>(b->shape_angle.y +
                                  static_cast<s16>(s_gift_cam[4] * 182.044f));
    b->deleteEquipItem(FALSE);
    if (gift == ::zm::kRingDekuLeaf) {
      b->mEquipItem = dItemNo_DEKU_LEAF_e;
      b->setFanModel();
    } else if (gift == ::zm::kRingSkullHammer) {
      b->mEquipItem = dItemNo_SKULL_HAMMER_e;
      b->setHammerModel();
    } else {
      b->mEquipItem = dItemNo_BOW_e;
      b->setBowModel();
    }
    ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_ITEMGET, 1.0f, 0.0f, -1, 3.0f);
    ::zm::Dev("shade: gift holdup (item {}, WW equip {:#x})", gift,
              static_cast<int>(b->mEquipItem));
  }
  s_gift_pos = b->current.pos;
  // (itemget held at its end)
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  if (fc.getFrame() >= static_cast<f32>(fc.getEnd()) - 1.0f) {
    fc.setRate(0.0f);
  }
  b->m34C2 = 0;
  return true;
}

// After his frame: an arrow gift's bow upright over his raised left hand (WW
// draws the bow in the right)
void ZmShadePuppetAfter(daPy_lk_c* b) {
  if (s_gift_on < 0 || !b->checkBowItem(b->mEquipItem) ||
      b->mpEquipItemModel == nullptr) {
    return;
  }
  MtxP hand = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
  mDoMtx_stack_c::transS(hand[0][3], hand[1][3] + 35.0f, hand[2][3]);
  mDoMtx_stack_c::YrotM(b->shape_angle.y);
  b->mpEquipItemModel->setBaseTRMtx(mDoMtx_stack_c::get());
  b->mpEquipItemModel->calc();
}

// The SKILL_GET demo for WW Link (user pick 2026-11-21): where TP Link shows
// off the lesson's hidden skill, WW Link shows off the WW item the Shade gave:
// Deku Leaf swing (lesson 2), Skull Hammer smash (3), his bow drawn and shot
// (4-6: fire / ice / light); lesson 7 keeps the Hurricane Spin above. Played
// once through TP's skill procs.
namespace {
int s_demo_item = -1;  // the lesson's item shown, or -1
// The demo's step (its animations, one after the other) and its frames so far.
int s_demo_step = 0;
int s_demo_t = 0;
// Returns whether TP proc `p` is one of the skill procs TP's demos run.
bool SkillDemoProc(int p) {
  switch (p) {
    case ::daAlink_c::PROC_GUARD_ATTACK:
    case ::daAlink_c::PROC_TURN_MOVE:
    case ::daAlink_c::PROC_CUT_FINISH_JUMP_UP:
    case ::daAlink_c::PROC_CUT_FINISH_JUMP_UP_LAND:
    case ::daAlink_c::PROC_CUT_HEAD:
    case ::daAlink_c::PROC_CUT_HEAD_LAND:
    case ::daAlink_c::PROC_CUT_FAST_READY:
    case ::daAlink_c::PROC_CUT_FINISH:
    case ::daAlink_c::PROC_CUT_LARGE_JUMP_CHARGE:
    case ::daAlink_c::PROC_CUT_TURN_MOVE:
    case ::daAlink_c::PROC_CUT_LARGE_JUMP:
    case ::daAlink_c::PROC_CUT_LARGE_JUMP_LAND: return true;
    default: return false;
  }
}
}  // namespace

// Ends the item demo, if one runs: his item (and his bow's upper pose) put
// away.
void ZmShadeDemoEnd(daPy_lk_c* b) {
  if (s_demo_item < 0) {
    return;
  }
  if (s_demo_item >= ::zm::kRingFireArrow) {
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
  }
  b->deleteEquipItem(FALSE);
  ::zm::Dev("shade: item demo over (item {})", s_demo_item);
  s_demo_item = -1;
}

// The SKILL_GET demo on the puppet with the lesson's WW item, started by TP's
// skill procs and played to its end. Returns false when it does not run.
bool ZmShadeItemDemo(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  // (-1: lesson 7 / not WW lessons)
  const int item = ::zm::ShadeLessonItem();
  // (TP's skill procs can be shorter than his show: it plays to its end over
  // TP's next one, the flourish)
  const bool done = s_demo_item == ::zm::kRingDekuLeaf
                        ? (s_demo_step >= 1 && s_demo_t > 45)
                    : s_demo_item == ::zm::kRingSkullHammer ? s_demo_step >= 3
                                                            : s_demo_t >= 55;
  if (item < 0 || (!SkillDemoProc(tp_proc) && (s_demo_item < 0 || done))) {
    ZmShadeDemoEnd(b);
    return false;
  }
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  const bool anim_end =
      fc.getEnd() > 2 && fc.getFrame() >= static_cast<f32>(fc.getEnd()) - 1.0f;
  const auto& it = b->m_HIO->mItem;
  if (s_demo_item != item) {
    s_demo_item = item;
    s_demo_step = 0;
    s_demo_t = 0;
    b->deleteEquipItem(FALSE);
    if (item == ::zm::kRingDekuLeaf) {
      b->mEquipItem = dItemNo_DEKU_LEAF_e;
      b->setFanModel();
      ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_USEFANA, it.mFan.m.field_0xC,
                  it.mFan.m.field_0x10, it.mFan.m.field_0x2,
                  it.mFan.m.field_0x14);
    } else if (item == ::zm::kRingSkullHammer) {
      b->mEquipItem = dItemNo_SKULL_HAMMER_e;
      b->setHammerModel();
      ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_HAMSWINGBPRE);
    } else {
      b->mEquipItem = dItemNo_BOW_e;
      b->setBowModel();
      b->setBowReadyAnime();
      ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_ATNRS);
    }
    ::zm::Dev("shade: item demo (item {}) for TP proc {:#x}", item, tp_proc);
  }
  ++s_demo_t;
  // smash: wind-up, hit, recover, ready
  if (item == ::zm::kRingSkullHammer && anim_end) {
    if (s_demo_step == 0) {
      ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_HAMSWINGBHIT);
    } else if (s_demo_step == 1) {
      ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_HAMSWINGBEND);
    } else if (s_demo_step == 2) {
      ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_WAITB);
    }
    ++s_demo_step;
  } else if (item == ::zm::kRingDekuLeaf && anim_end && s_demo_step == 0) {
    ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_WAITB);
    s_demo_step = 1;
  } else if (item >= ::zm::kRingFireArrow && s_demo_t == 25) {
    b->setBowReloadAnime();  // (the string let go: his shot)
  }
  b->m34C2 = 0;
  return true;
}

// The event puppet (event_puppet.inc): false = not the Shade's arena or not one
// of these procs
bool ZmPuppetShade(daPy_lk_c* b, int tp_proc, int prm0, int& puppet_anm) {
  if (s_sh_twist && tp_proc != ::daAlink_c::PROC_CUT_TURN) {
    b->m34EC = 0;
    s_sh_twist = false;
  }
  if (!ZmShadeStage()) {
    return false;
  }
  if (ZmShadeGift(b, puppet_anm)) {
    return true;
  }
  if (ZmShadeItemDemo(b, tp_proc, puppet_anm)) {
    return true;
  }
  const int key = tp_proc * 16 + (prm0 & 15);
  const bool fresh = key != s_sh_key;
  const auto& cut = b->m_HIO->mCut;
  const auto& bj = b->m_HIO->mBackJump;
  switch (tp_proc) {
    case ::daAlink_c::PROC_SWORD_READY:
    case ::daAlink_c::PROC_ATN_ACTOR_WAIT:
      ZmShadeDraw(b);
      if (puppet_anm != daPy_lk_c::ANM_WAITB) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_WAITB);
      }
      s_sh_next = -1;
      break;
    case ::daAlink_c::PROC_NOD:
      if (fresh) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_SEYYES, 1.0f, 0.0f, -1, 3.0f);
      }
      s_sh_next = -1;
      break;
    case ::daAlink_c::PROC_CUT_DOWN:
    case ::daAlink_c::PROC_CUT_LARGE_JUMP:
      ZmShadeSwordInHand(b);
      if (fresh) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_JATTACK,
                    cut.mCutJump.m.field_0x8, cut.mCutJump.m.field_0xC,
                    cut.mCutJump.m.field_0x0, cut.mCutJump.m.field_0x10);
      }
      s_sh_next = -1;
      break;
    case ::daAlink_c::PROC_CUT_DOWN_LAND:
    case ::daAlink_c::PROC_CUT_LARGE_JUMP_LAND:
      ZmShadeSwordInHand(b);
      if (fresh) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_JATTACKLAND,
                    cut.mCutJump.m.field_0x38, cut.mCutJump.m.field_0x3C,
                    cut.mCutJump.m.field_0x2, cut.mCutJump.m.field_0x40);
      }
      s_sh_next = -1;
      break;
    case ::daAlink_c::PROC_BACK_JUMP:
      if (fresh) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_ROLLB, bj.m.field_0x4,
                    bj.m.field_0x8, bj.m.field_0x0, bj.m.field_0xC);
      }
      s_sh_next = -1;
      break;
    case ::daAlink_c::PROC_BACK_JUMP_LAND:
      if (fresh) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_ROLLBLAND, bj.m.field_0x24,
                    bj.m.field_0x28, bj.m.field_0x2, bj.m.field_0x2C);
      }
      s_sh_next = -1;
      break;
    case ::daAlink_c::PROC_GUARD_ATTACK:
      ZmShadeSwordInHand(b);
      if (fresh) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_DIFENCEA);
      }
      s_sh_next = daPy_lk_c::ANM_WAITB;
      break;
    case ::daAlink_c::PROC_TURN_MOVE:
    case ::daAlink_c::PROC_CUT_FINISH_JUMP_UP:
    case ::daAlink_c::PROC_CUT_FINISH_JUMP_UP_LAND:
      ZmShadeSwordInHand(b);
      // (one animation through TP's three procs: it goes on, then WAITB)
      if (fresh && tp_proc == ::daAlink_c::PROC_TURN_MOVE) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_MROLLLC);
      }
      s_sh_next = daPy_lk_c::ANM_WAITB;
      break;
    case ::daAlink_c::PROC_CUT_HEAD:
    case ::daAlink_c::PROC_CUT_HEAD_LAND:
      ZmShadeSwordInHand(b);
      if (fresh && tp_proc == ::daAlink_c::PROC_CUT_HEAD) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_MJMPC);
      }
      s_sh_next = daPy_lk_c::ANM_WAITB;
      break;
    case ::daAlink_c::PROC_CUT_FAST_READY:
      ZmShadeSheath(b);
      if (puppet_anm != daPy_lk_c::ANM_CROUCH) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_CROUCH);
      }
      s_sh_next = -1;
      break;
    case ::daAlink_c::PROC_CUT_FINISH:
      ZmShadeSwordInHand(b);
      if (fresh) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_CUTR);
      }
      s_sh_next = daPy_lk_c::ANM_WAITB;
      break;
    case ::daAlink_c::PROC_CUT_LARGE_JUMP_CHARGE:
    case ::daAlink_c::PROC_CUT_TURN_MOVE:
      ZmShadeSwordInHand(b);
      if (puppet_anm != daPy_lk_c::ANM_CUTTURNP) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_CUTTURNP);
      }
      s_sh_next = -1;
      break;
    case ::daAlink_c::PROC_CUT_TURN:
      ZmShadeSwordInHand(b);
      if (fresh) {
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_CUTTURNB,
                    cut.mCutRoll.m.field_0x8, cut.mCutRoll.m.field_0xC,
                    cut.mCutRoll.m.field_0x0, cut.mCutRoll.m.field_0x10);
        s_sh_spin = cut.mCutRoll.m.field_0x2;
        b->m34EC = 0;
        s_sh_twist = true;
        s_sh_next = -2;
      }
      break;
    case ::daAlink_c::PROC_SWORD_UNEQUIP_SP:
      if (prm0 != 0) {
        ZmShadeSwordInHand(b);
        if (fresh) {
          ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_POWUP, 1.0f, 0.0f, -1,
                      3.0f);
        }
      } else {
        ZmShadeSheath(b);
        if (puppet_anm != daPy_lk_c::ANM_WAITS) {
          ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_WAITS);
        }
      }
      s_sh_next = -1;
      break;
    default:
      s_sh_key = -1;
      ZmShadeDemoEnd(b);
      return false;
  }
  if (fresh) {
    s_sh_key = key;
    ::zm::Dev("shade: TP proc {:#x} prm0 {} -> WW anm {:#x} (sword {})",
              tp_proc, prm0, puppet_anm,
              b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e ? "in hand"
                                                           : "not in hand");
  }
  // the phase's animation is over: the next one, or the same again (the Great
  // Spin)
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  if (s_sh_next != -1 && fc.getEnd() > 2 &&
      (fc.getRate() < 0.01f ||
       fc.getFrame() >= static_cast<f32>(fc.getEnd()) - 1.0f)) {
    if (s_sh_next == -2) {
      // WW procCutRoll: the start pose is held while his model turns field_0x4
      // a frame for field_0x2 frames; then the turn he is in is finished up to
      // his facing (TP's facing is his) and he stands ready
      const s16 step = cut.mCutRoll.m.field_0x4;
      if (s_sh_spin > 0) {
        --s_sh_spin;
        b->m34EC -= step;
      } else if (s_sh_spin == 0 || std::abs(static_cast<int>(b->m34EC)) >
                                       std::abs(static_cast<int>(step))) {
        s_sh_spin = -1;
        b->m34EC -= step;
        if (std::abs(static_cast<int>(b->m34EC)) <=
            std::abs(static_cast<int>(step))) {
          s_sh_spin = -2;
        }
      } else {
        b->m34EC = 0;
        s_sh_next = -1;
        ZmShadePlay(b, puppet_anm, daPy_lk_c::ANM_WAITB);
        ::zm::Dev("shade: Hurricane Spin over");
      }
    } else if (puppet_anm != s_sh_next) {
      ZmShadePlay(b, puppet_anm, s_sh_next);
    }
  }
  b->m34C2 = 0;
  return true;
}

// TP's Fishing Rod for WW Link (user, 2026-10-16): WW Link the whole time, TP's
// rod actor (MG_ROD, d_a_mg_rod.cpp) and TP's rules, TP's rod toon-lit, WW
// poses picked against TP Link's (hold waittakt, cast ropethrowwait >
// ropethrow, wait salvrwait, reel walkpull; hold changed to waitboko by the
// user). Included in player_unit.cc after the player code, inside namespace ww.
//
// TP Link's rod is a TP actor he holds (daAlink_c::setGroundFishingRodActor:
// fopAcM_create(MG_ROD, 0xFFFF011D, &mLeftHandPos) + initFishingRodHand, kept
// in mItemAcKeep, mEquipItem = the rod). The rod does the fishing itself - it
// reads the pad, places itself on TP Link's right-hand item joint
// (getRightItemMatrix) facing getFishingRodAngleY, and talks to TP Link through
// flags: it starts the cast when TP Link allows it
// (RFLG0_FISHINGROD_USE_ACCEPT) and the stick goes down or the item button is
// pressed (RFLG0_FISHINGROD_USE_START), then sets FLG2_FISHING_CAST_WAIT
// (startFishingCastWait), which TP Link answers with procFishingCast. That
// state stays on daAlink and is driven from here.

namespace {
// his rod button pressed this frame (TP: checkItemAction with the rod)
bool s_rod_use_start = false;
int s_rod_no_actor = 0;  // frames the asked-for rod actor hasn't shown up
int s_cast_phase = 0;    // his cast swing: 0 holding out, 1 wind-up, 2 throw
int s_cast_frame = 0;  // frames into the swing (TP: the cast animation's frame)
// the rod stopped TP's cast animation since his last swing
bool s_cast_stopped = false;
// the rod item he holds (an event run by TP Link may put it away)
u8 s_rod_item = 0xFF;
char s_cast_why[96] = "";  // dev: the rod's cancel checks last frame
}  // namespace

// (the rod actor is made a few frames after setGroundFishingRodActor asks for
// it: its id counts)
bool ZmRodOut() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && ::daAlink_c::checkFishingRodItem(a->mEquipItem) &&
         a->mItemAcKeep.getID() != ::fpcM_ERROR_PROCESS_ID_e;
}

// the rod actor itself, once made
fopAc_ac_c* ZmRodActor() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return ZmRodOut() ? a->mItemAcKeep.getActor() : nullptr;
}

// Bobber rod (MG_ROD_KIND_UKI) actively hooking or showing off a catch (never
// Hena's lure rod)
bool ZmRodIsUkiCatching(const ::dmg_rod_class* rod) {
  return rod != nullptr && rod->kind == ::MG_ROD_KIND_UKI &&
         (rod->action == ::ACTION_UKI_HIT || rod->action == ::ACTION_UKI_CATCH);
}

// TP's lantern or rod in his hand (no WW item): WW's "Put away" is offered for
// them too
bool ZmTpItemInHand(daPy_lk_c* b) {
  return ZmLanternInHand(b) || ZmRodOut() || ZmIronballOut() || ZmCrodOut();
}

// TP's rod segments (TP Link's archive Alink: ROD_UKIA/B/C, 40-42 - the rod
// actor builds the float rod from them) shaded like his HD models (user:
// toon-lit), once; TP's archive keeps them all game, so the copies go in its
// heap. The line, float, hook and bait stay TP's.
void ZmRodToon(daPy_lk_c* b) {
  static J3DModelData* s_done[3] = {};
  for (int i = 0; i < 3; ++i) {
    J3DModelData* d = reinterpret_cast<J3DModelData*>(
        ::dComIfG_getObjectRes("Alink", 40 + i));
    if (d == nullptr || d == s_done[i]) {
      continue;
    }
    const int n =
        ZmToonModelData(b, d, ::mDoExt_getArchiveHeap(), ZmGearBand(false));
    ::zm::Dev("rod: TP rod part {} toon-shaded ({} of {} materials)", 40 + i, n,
              d->getMaterialNum());
    s_done[i] = d;
  }
}

// checkNewItemChange (port rule): TP's rod on the pressed button. -1 = not the
// rod. Out of deep water only (TP: mWaterY - pos.y > 70 refuses it); pressed
// again with it in his hand, TP's rod casts.
int ZmRodButton(daPy_lk_c* b, u8 btn) {
  const u8 item = ::dComIfGp_getSelectItem(btn);
  if (!::daAlink_c::checkFishingRodItem(item)) {
    return -1;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
    return FALSE;
  }
  if (ZmRodOut()) {
    s_rod_use_start = true;
    return FALSE;
  }
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
    b->deleteEquipItem(TRUE);
  }
  ZmTpItemClear(a, item);
  a->mEquipItem = item;
  a->mItemAcKeep.clearData();
  a->current.pos = b->current.pos;
  a->shape_angle = b->shape_angle;
  ZmRodToon(b);
  // TP: the rod actor at his hand, TP's rod hand state
  a->setGroundFishingRodActor();
  b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
  b->mReadyItemBtn = btn;
  ::zm::Dev("rod: out (item {:#x}, actor id {:#x})", static_cast<int>(item),
            static_cast<u32>(a->mItemAcKeep.getID()));
  return FALSE;
}

// A "Put away" (port rule via ZmLanternPutAway): the rod goes first
bool ZmRodPutAway(daPy_lk_c* b) {
  if (!ZmRodOut()) {
    return false;
  }
  if (::dComIfGp_event_runCheck() ||
      ZmRodIsUkiCatching(reinterpret_cast<::dmg_rod_class*>(ZmRodActor()))) {
    return false;
  }
  s_rod_item = 0xFF;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (fopAc_ac_c* rod = a->mItemAcKeep.getActor()) {
    ::fopAcM_delete(rod);
  }
  a->mItemAcKeep.clearData();
  a->mEquipItem = ::dItemNo_NONE_e;
  a->offNoResetFlg2(::daPy_py_c::FLG2_FISHING_CAST_WAIT);
  b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
  b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
  ::zm::Dev("rod: put away");
  return true;
}

// Where TP's rod sits on his right hand (TP: its right-hand item joint): dev
// tuning file line ROD=x,y,z,rx,ry,rz (offset along cl_RhandA, then turn)
//
// in his fist, upright (user: perfect)
f32 g_zm_rod_mount[6] = {4.0f, 0.0f, 0.0f, 0.0f, 0.0f, -20000.0f};

// TP's item joints for TP code while he holds the rod (daAlink
// getRight/LeftItemMatrix, hooked): his hands
bool ZmRodItemMtx(daPy_lk_c* b, bool right, Mtx out) {
  if (!ZmRodOut()) {
    return false;
  }
  mDoMtx_stack_c::copy(
      b->mpCLModel->getAnmMtx(right ? CL_JNT_CL_RHANDA_e : CL_JNT_CL_LHANDA_e));
  if (right) {
    mDoMtx_stack_c::transM(g_zm_rod_mount[0], g_zm_rod_mount[1],
                           g_zm_rod_mount[2]);
    mDoMtx_stack_c::XYZrotM(static_cast<s16>(g_zm_rod_mount[3]),
                            static_cast<s16>(g_zm_rod_mount[4]),
                            static_cast<s16>(g_zm_rod_mount[5]));
  }
  MTXCopy(mDoMtx_stack_c::get(), out);
  return true;
}

// After his execute: TP's rod state from his body and buttons
void ZmRodFrame(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  const bool use_start = s_rod_use_start;
  s_rod_use_start = false;
  if (a == nullptr) {
    return;
  }
  {  // dev: rod state changes
    static u32 s_last = 0xFFFFFFFF;
    const u32 st =
        (static_cast<u32>(a->mEquipItem) << 16) |
        (a->mItemAcKeep.getID() == ::fpcM_ERROR_PROCESS_ID_e ? 0u : 0x100u) |
        (a->mItemAcKeep.getActor() ? 1u : 0u);
    if (st != s_last) {
      ::zm::Dev(
          "rod state: TP equip {:#x} id {:#x} actor {} upper anim {:#x}",
          static_cast<int>(a->mEquipItem),
          static_cast<u32>(a->mItemAcKeep.getID()),
          a->mItemAcKeep.getActor() ? "yes" : "no",
          static_cast<int>(b->m_anm_heap_upper[daPy_lk_c::UPPER_MOVE2_e].mIdx));
      s_last = st;
    }
  }
  // TP's reset flags are cleared by TP's own execute, which doesn't run for
  // him: set or cleared here
  a->offResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_START);
  a->offResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_ACCEPT);
  // a TP event (the fish caught: TP Link runs it) put his rod away: back in his
  // hand afterwards, as TP Link holds it after the catch
  if (!ZmRodOut() && s_rod_item != 0xFF && !::dComIfGp_event_runCheck() &&
      b->mEquipItem == daPy_lk_c::daPyItem_NONE_e &&
      a->mEquipItem == ::dItemNo_NONE_e &&
      ::daAlink_c::checkFishingRodItem(
          ::dComIfGp_getSelectItem(b->mReadyItemBtn))) {
    a->mEquipItem = ::dComIfGp_getSelectItem(b->mReadyItemBtn);
    a->mItemAcKeep.clearData();
    a->current.pos = b->current.pos;
    a->shape_angle = b->shape_angle;
    a->setGroundFishingRodActor();
    ::zm::Dev("rod: back in his hand after the event");
  }
  // the rod went away by itself (or was never made)
  // TP Link's actor keeps look their actor up in TP's execute
  // (daPy_actorKeep_c::setActor), which doesn't run for him (setActor drops the
  // id when the search fails - so while it is still being made too: looked up
  // here)
  if (ZmRodOut()) {
    if (fopAc_ac_c* rod = ::fopAcM_SearchByID(a->mItemAcKeep.getID())) {
      a->mItemAcKeep.setData(rod);
    }
  }
  // (its create request waits in TP's queue a frame or more first: 2 s grace)
  if (ZmRodOut() && a->mItemAcKeep.getActor() == nullptr) {
    if (++s_rod_no_actor > 60) {
      ::zm::Dev("rod: its actor never came (id {:#x})",
                static_cast<u32>(a->mItemAcKeep.getID()));
      a->mItemAcKeep.clearData();
    }
  } else {
    s_rod_no_actor = 0;
  }
  if (ZmRodOut()) {
    s_rod_item = a->mEquipItem;
  }
  if (!ZmRodOut()) {
    // held for after the event
    if (s_rod_item != 0xFF && ::dComIfGp_event_runCheck()) {
      return;
    }
    if (s_rod_item != 0xFF || ::daAlink_c::checkFishingRodItem(a->mEquipItem)) {
      s_rod_item = 0xFF;
      a->mEquipItem = ::dItemNo_NONE_e;
      b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
      ::zm::Dev("rod: gone");
    }
    return;
  }
  // TP checkItemAction / checkNextAction: casting allowed on the ground, not in
  // deep water
  if (b->mAcch.ChkGroundHit() && !(b->mWaterY - b->current.pos.y > 70.0f)) {
    a->onResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_ACCEPT);
    if (use_start) {
      a->onResetFlg1(::daPy_py_c::RFLG0_FISHINGROD_USE_START);
    }
  }
  // the rod's facing (getFishingRodAngleY = shape_angle.y + mBodyAngle.y) and
  // its hold pose
  a->mBodyAngle.y = 0;
  // held as he carries a Boko stick (user: TP Link holds the rod upright at his
  // chest): standing, walking and running versions as TP swaps WALKFISHR /
  // DASHFISHR by speed
  //
  // the cast proc poses him
  if (b->mCurProc == daPy_lk_c::daPyProc_ZM_FISH_CAST_e) {
    return;
  }
  // the rod asks for the cast (startFishingCastWait): TP Link answers with
  // procFishingCast
  if (a->checkNoResetFlg2(::daPy_py_c::FLG2_FISHING_CAST_WAIT) &&
      b->mAcch.ChkGroundHit()) {
    b->procZmFishCast_init();
    return;
  }
  const f32 speed = std::fabs(b->mNormalSpeed);
  const u16 hold = speed < 1.0f    ? dRes_INDEX_LKANM_BCK_WAITBOKO_e
                   : speed < 12.0f ? dRes_INDEX_LKANM_BCK_WALKBOKO_e
                                   : dRes_INDEX_LKANM_BCK_DASHBOKO_e;
  if (!b->checkUpperAnime(hold)) {
    b->setActAnimeUpper(hold, daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
  }
  b->mRightHandIdx = HANDS_JNT_CL_RHANDC_e;  // a closed grip around the rod
}

// TP's fishing cast (procFishingCastInit / procFishingCast): he stands (turning
// with the stick) holding the rod out while the rod's cast wait lasts
// (FLG2_FISHING_CAST_WAIT). TP Link plays its cast animation (WAITFISHR)
// whenever the rod lets it run (fishingCastWaitAnimeStart:
// mProcVar3.field_0x300e = 0) and the rod stops it when the animation is back
// at frame 0 (fishingCastWaitAnimeStop, checked against getFishingReelFrame =
// mUpperFrameCtrl[2]). His swing (user's picks): the Grappling Hook's wind-up
// (ropethrowwait) then its throw (ropethrow), then held out over the water
// (salvrwait); TP Link's frame is reported as 0 except while he swings.
namespace {
// Starts his cast swing with the wind-up.
void ZmCastSwingStart(daPy_lk_c* b) {
  s_cast_phase = 1;
  s_cast_frame = 0;
  b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_ROPETHROWWAIT_e,
                      daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 3.0f);
  ::zm::Dev("rod: cast swing");
}
}  // namespace

// Starts the cast wait: TP Link's proc set to PROC_FISHING_CAST, the swing
// begun.
BOOL daPy_lk_c::procZmFishCast_init() {
  commonProcInit(daPyProc_ZM_FISH_CAST_e);
  mNormalSpeed = 0.0f;
  current.angle.y = shape_angle.y;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  a->mProcID = ::daAlink_c::PROC_FISHING_CAST;
  a->mProcVar3.field_0x300e = 0;  // TP: the cast animation runs from the start
  s_cast_stopped = false;
  ZmCastSwingStart(this);
  ::zm::Dev("rod: cast wait");
  return TRUE;
}

// The cast wait, each frame: turns with the stick, swings when the rod lets
// TP's cast animation run, reports the swing's frame to the rod; over when
// the rod's cast wait ends.
BOOL daPy_lk_c::procZmFishCast() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  mNormalSpeed = 0.0f;
  if (a == nullptr || !ZmRodOut() ||
      !a->checkNoResetFlg2(::daPy_py_c::FLG2_FISHING_CAST_WAIT)) {
    if (a != nullptr && a->mProcID == ::daAlink_c::PROC_FISHING_CAST) {
      a->mProcID = ::daAlink_c::PROC_WAIT;
    }
    s_cast_phase = 0;
    ::zm::Dev("rod: cast wait over (last frame: {})", s_cast_why);
    // a cast that ends mid-swing: drop the Grappling Hook's throw pose, or WW's
    // next-action check takes him for holding the hook out
    if (checkRopeAnime()) {
      resetActAnimeUpper(UPPER_MOVE2_e, 5.0f);
    }
    return checkNextMode(0);
  }
  a->mProcID = ::daAlink_c::PROC_FISHING_CAST;
  // dev: the rod's cancel checks (uki_standby)
  if (dmg_rod_class* rod = reinterpret_cast<dmg_rod_class*>(ZmRodActor())) {
    ::dBgS_LinChk lin;
    lin.SetRope();
    cXyz from = a->current.pos, to = rod->rod_tip_pos;
    from.y += 100.0f;
    to.y += 30.0f;
    lin.Set(&from, &to, &rod->actor);
    std::snprintf(
        s_cast_why, sizeof(s_cast_why),
        "t0 %d A %d stts %d co %d event %d bg %d deep %d 102e %d",
        static_cast<int>(rod->timers[0]), mDoCPd_c::getTrigA(PAD_1) ? 1 : 0,
        ::dComIfGp_checkPlayerStatus0(0, 0x100000) ? 1 : 0,
        rod->ccSph.ChkCoHit() ? 1 : 0, ::dComIfGp_event_runCheck() ? 1 : 0,
        ::dComIfG_Bgsp().LineCross(&lin) ? 1 : 0,
        (rod->is_hook_in_water == 0 &&
         a->current.pos.y - rod->actor.current.pos.y > 350.0f)
            ? 1
            : 0,
        static_cast<int>(rod->field_0x102e));
  }
  // dev: what the rod sees while he waits
  if (dmg_rod_class* rod = reinterpret_cast<dmg_rod_class*>(ZmRodActor())) {
    static int s_t = 0;
    if ((s_t++ % 6) == 0) {
      // uki_rod_bg_check: BG between TP Link's chest (pos + 100) and the rod
      // tip (+30) ends the wait
      ::dBgS_LinChk lin;
      lin.SetRope();
      cXyz from = a->current.pos, to = rod->rod_tip_pos;
      from.y += 100.0f;
      to.y += 30.0f;
      lin.Set(&from, &to, &rod->actor);
      const bool bg = ::dComIfG_Bgsp().LineCross(&lin);
      ::zm::Dev(
          "rod wait: action {} cam {} bg {} stts 100000 {} t0 {} hook in water {} co hit {} 102e {} hook ({:.0f},{:.0f},{:.0f}) tip ({:.0f},{:.0f},{:.0f})",
          static_cast<int>(rod->action), static_cast<int>(rod->play_cam_mode),
          bg ? 1 : 0, ::dComIfGp_checkPlayerStatus0(0, 0x100000) ? 1 : 0,
          static_cast<int>(rod->timers[0]),
          static_cast<int>(rod->is_hook_in_water),
          rod->ccSph.ChkCoHit() ? 1 : 0, static_cast<int>(rod->field_0x102e),
          rod->hook_pos.x, rod->hook_pos.y, rod->hook_pos.z, rod->rod_tip_pos.x,
          rod->rod_tip_pos.y, rod->rod_tip_pos.z);
    }
  }
  // TP: he turns toward the stick while waiting (checkInputOnR: turn rate from
  // TP's move HIO)
  if (mStickDistance > 0.05f) {
    cLib_addCalcAngleS(&shape_angle.y, m34E8, a->mpHIO->mMove.m.mTurnAngleRate,
                       a->mpHIO->mMove.m.mMaxTurnAngle,
                       a->mpHIO->mMove.m.mMinTurnAngle);
    current.angle.y = shape_angle.y;
  }
  // a fish took the bait (TP: the bait is used up, the rod back to the plain
  // rod)
  if (a->mEndResetFlg0 & ::daPy_py_c::ERFLG0_FISHING_HIT) {
    a->mEndResetFlg0 &= ~static_cast<u32>(::daPy_py_c::ERFLG0_FISHING_HIT);
    if (a->mItemMode != 0xFF) {
      a->mItemMode = 0xFF;
      ::dComIfGs_setBaitItem(0xFF);
      a->mEquipItem = (a->mEquipItem == ::dItemNo_JEWEL_WORM_ROD_e ||
                       a->mEquipItem == ::dItemNo_JEWEL_BEE_ROD_e)
                          ? ::dItemNo_JEWEL_ROD_e
                          : ::dItemNo_FISHING_ROD_1_e;
    }
    ::zm::Dev("rod: a fish bit");
  }
  // the swing whenever the rod lets TP's cast animation run
  // (the rod starts it again as its camera settles and stops it once back at
  // frame 0: a new swing only after a stop)
  if (a->mProcVar3.field_0x300e != 0) {
    s_cast_stopped = true;
  }
  if (s_cast_phase == 0 && a->mProcVar3.field_0x300e == 0 && s_cast_stopped) {
    s_cast_stopped = false;
    ZmCastSwingStart(this);
  }
  if (s_cast_phase != 0) {
    ++s_cast_frame;
    auto& fc = mFrameCtrlUpper[UPPER_MOVE2_e];
    if (s_cast_phase == 1 && s_cast_frame >= 12) {  // wound up: throw
      s_cast_phase = 2;
      setActAnimeUpper(dRes_INDEX_LKANM_BCK_ROPETHROW_e, UPPER_MOVE2_e, 1.0f,
                       0.0f, -1, 3.0f);
    } else if (s_cast_phase == 2 && fc.getRate() < 0.01f) {
      // thrown: holding it out
      s_cast_phase = 0;
      setActAnimeUpper(dRes_INDEX_LKANM_BCK_SALVRWAIT_e, UPPER_MOVE2_e, 1.0f,
                       0.0f, -1, 5.0f);
    }
  } else {
    // a fish on the line, hauled up (the rod's hit / catch; TP lifts the rod
    // overhead: user's pick holdup), else held out
    dmg_rod_class* rod = reinterpret_cast<dmg_rod_class*>(ZmRodActor());
    const bool pulling = ZmRodIsUkiCatching(rod);
    const u16 pose = pulling ? dRes_INDEX_LKANM_BCK_HOLDUP_e
                             : dRes_INDEX_LKANM_BCK_SALVRWAIT_e;
    if (!checkUpperAnime(pose)) {
      setActAnimeUpper(pose, UPPER_MOVE2_e, 1.0f, 0.0f, -1, 5.0f);
      if (pulling) {
        ::zm::Dev("rod: pulling a fish in");
      }
    }
  }
  a->mUpperFrameCtrl[2].setFrame(
      s_cast_phase != 0 ? static_cast<f32>(s_cast_frame) : 0.0f);
  return TRUE;
}

// TP's fish-caught event (d_a_mg_rod.cpp ACTION_UKI_CATCH: potential event ->
// event_puppet.inc): hold the fishing rod up in WW Link's hand while showing
// off the catch (R19). False: not catching a fish.
bool ZmPuppetRod(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  (void)tp_proc;
  static bool s_on = false;
  dmg_rod_class* rod = reinterpret_cast<dmg_rod_class*>(ZmRodActor());
  if (!ZmRodIsUkiCatching(rod)) {
    if (s_on) {
      s_on = false;
      if (!ZmRodOut()) {
        b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
      }
    }
    return false;
  }
  s_on = true;
  b->m34C2 = 0;
  if (puppet_anm != daPy_lk_c::ANM_WAITS) {
    b->setSingleMoveAnime(daPy_lk_c::ANM_WAITS, 1.0f, 0.0f, -1, 5.0f);
    puppet_anm = daPy_lk_c::ANM_WAITS;
    ::zm::Dev("event: WW fish-caught holdup (rod action {})",
              static_cast<int>(rod->action));
  }
  if (!b->checkUpperAnime(dRes_INDEX_LKANM_BCK_HOLDUP_e)) {
    b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_HOLDUP_e, daPy_lk_c::UPPER_MOVE2_e,
                        1.0f, 0.0f, -1, 5.0f);
  }
  b->mRightHandIdx = HANDS_JNT_CL_RHANDC_e;
  return true;
}

// dev: holds one full-body animation, frozen (ZM_DEV_ANIMFULL pose comparisons,
// body.inc)
BOOL daPy_lk_c::procZmDevPose_init(int anm) {
  commonProcInit(daPyProc_ZM_DEV_POSE_e);
  mNormalSpeed = 0.0f;
  static const f32 kFrame = [] {
    const char* v = std::getenv("ZM_DEV_ANIMFRAME");
    return v ? static_cast<f32>(std::atof(v)) : 6.0f;
  }();
  // (< 0: played)
  setSingleMoveAnime(static_cast<daPy_ANM>(anm), kFrame < 0.0f ? 1.0f : 0.0f,
                     kFrame < 0.0f ? 0.0f : kFrame, -1, 0.0f);
  return TRUE;
}

// The held pose, each frame: he stands still; ZM_DEV_ANIMYAW sets his facing.
BOOL daPy_lk_c::procZmDevPose() {
  mNormalSpeed = 0.0f;
  // ZM_DEV_ANIMYAW=deg: faces the camera turned by deg (front / side views of
  // the pose)
  static const char* s_yaw = std::getenv("ZM_DEV_ANIMYAW");
  if (s_yaw != nullptr) {
    if (camera_class* cam =
            static_cast<camera_class*>(::dComIfGp_getCamera(0))) {
      shape_angle.y = current.angle.y = static_cast<s16>(
          ::fopCamM_GetAngleY(cam) + 0x8000 +
          static_cast<s16>(static_cast<f32>(std::atof(s_yaw)) * 182.044f));
    }
  }
  return TRUE;
}

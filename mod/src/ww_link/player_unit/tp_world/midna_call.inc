// TP's Midna call on Z for WW Link (user 2026-10-22: Z didn't call her). TP
// Link (d_a_alink.cpp orderTalk(TRUE) -> orderZTalk, from checkNormalAction in
// his free procs, after the A talk and the X / Y trade items) - his execute
// doesn't run while WW Link plays, so these are TP's rules on WW's state:
//  - none while notTalk: mMidnaTalkDelayTimer (30 frames after a Midna demo,
//    counted down while events may start: setDemoData), Iron Boots on a wall /
//    ceiling, or on ground that isn't safe walkable ground;
//  - none in the air, climbing, hanging, on ropes and ladders (swimming is
//    fine; Iron Boots only on Dangoro's arena floor), with his boomerang out,
//    crawling through a gap (status0 0x8000000 / PROC_CRAWL_END), with Zelda on
//    the horse, in the Cloud Sea, Palace of Twilight D_MN08A, Hyrule Castle
//    D_MN09A room 51 (room 50 layer 0), or before Midna comes out of the
//    shadows (F_0800);
//  - with Midna riding (checkMidnaRide): the Z button is lit
//    (dMeter2Info_onUseButton Z; "Check" with a Midna hint near:
//    setMidnaTalkStatus), and Z (midnaTalkTrigger: Z, or Dusklight's Call Midna
//    bind) orders the hint tag's event, the hint's talk, or her talk
//    (fopAcM_orderTalkEvent Link, Midna; her message tag gets the message
//    camera). TP then runs the talk (his event puppet: WW talk stance, his head
//    to her - head_turn.inc).
// WW's own Z is an item button (X / Y / Z); TP has no Z item, so WW never sees
// it pressed (dComIfGp_getButtonActionMode 0x0F): Z is TP's Midna call only.
// Included by head_turn.inc (namespace ww, in player_unit.cc).

// WW's orderTalk, after his A talk and TP's trade items (port rule "midna z
// talk")
bool ZmMidnaZtalk(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return false;
  }
  // TP's "flying" modes (MODE_PLAYER_FLY: jump, climb, hang, ladder, rope,
  // swim) as WW's
  const u32 kFly = daPy_lk_c::ModeFlg_MIDAIR | daPy_lk_c::ModeFlg_HANG |
                   daPy_lk_c::ModeFlg_CLIMB | daPy_lk_c::ModeFlg_LADDER |
                   daPy_lk_c::ModeFlg_ROPE | daPy_lk_c::ModeFlg_SWIM;
  const bool fly = b->checkModeFlg(kFly) != 0;
  const bool swim = b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM) != 0;
  const bool ground = b->mAcch.ChkGroundHit() != 0;
  // (mirrored from his boots, iron_boots_magnets.inc)
  const bool magne = a->checkMagneBootsOn() != 0;
  // notTalk
  const bool safe = ground && ::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_gnd) &&
                    ::dBgS_CheckBGroundPoly(b->mAcch.m_gnd);
  if (a->mMidnaTalkDelayTimer != 0 ||
      (magne && !cBgW_CheckBGround(a->mMagneBootsTopVec.y)) ||
      (!fly && !safe)) {
    return false;
  }
  // orderZTalk
  const int proc = static_cast<int>(b->mCurProc);
  const int room = b->current.roomNo;
  if ((!swim && !magne && (!ground || fly)) ||
      b->mActorKeepThrow.getActor() != nullptr ||
      ::dComIfGp_checkPlayerStatus0(0, 0x8000000) ||
      proc == daPy_lk_c::daPyProc_CRAWL_AUTO_MOVE_e ||
      proc == daPy_lk_c::daPyProc_CRAWL_END_e || a->checkHorseZelda() ||
      a->checkCloudSea() || ::daAlink_c::checkStageName("D_MN08A") ||
      (::daAlink_c::checkStageName("D_MN09A") &&
       ((room == 50 && ::dComIfG_play_c::getLayerNo(0) == 0) || room == 51)) ||
      (magne && (!::daAlink_c::checkStageName("D_MN04B") ||
                 !cBgW_CheckBGround(a->mMagneBootsTopVec.y))) ||
      ::dComIfGs_isEventBit(::dSv_event_flag_c::F_0800)) {
    return false;
  }
  if (!a->checkMidnaRide()) {
    return false;
  }
  fopAc_ac_c* zhint = ::dComIfGp_att_getZHint();
  if (zhint != nullptr) {
    a->setMidnaTalkStatus(::BUTTON_STATUS_CHECK);
  }
  ::dMeter2Info_onUseButton(::METER2_USEBUTTON_Z);
  // midnaTalkTrigger reads TP Link's item trigger (set in his execute from the
  // pad) or the bind
  a->mItemTrigger =
      static_cast<u8>((a->mItemTrigger & ~::daAlink_c::BTN_Z) |
                      (::mDoCPd_c::getTrigZ(PAD_1) ? ::daAlink_c::BTN_Z : 0));
  if (!a->midnaTalkTrigger()) {
    return false;
  }
  if (zhint != nullptr) {
    if (fopAcM_GetName(zhint) == ::fpcNm_Tag_Mhint_e &&
        (static_cast<::daTagMhint_c*>(zhint))->checkEventID()) {
      ::fopAcM_orderOtherEventId(
          zhint, (static_cast<::daTagMhint_c*>(zhint))->getEventID(),
          (static_cast<::daTagMhint_c*>(zhint))->getToolEventID(), 0xFFFF, 0,
          1);
    } else {
      ::fopAcM_orderTalkEvent(a, zhint, 0, 0);
    }
  } else {
    if (a->mMidnaMsg != nullptr) {
      ::dComIfGp_setMesgCameraInfoActor(a->mMidnaMsg, nullptr, nullptr, nullptr,
                                        nullptr, nullptr, nullptr, nullptr,
                                        nullptr, nullptr);
    }
    ::fopAcM_orderTalkEvent(
        a, static_cast<fopAc_ac_c*>(::daPy_py_c::getMidnaActor()), 0, 0);
  }
  a->field_0x35a0 = a->field_0x3594;
  ::zm::Dev("midna call: Z ({})", zhint != nullptr ? "hint" : "Midna");
  return true;
}

// Every frame he runs (WwBodyExecute): TP's setDemoData counts the delay down
// while events may start
void ZmMidnaTick(::daAlink_c* a) {
  if (a->mMidnaTalkDelayTimer != 0 && ::dComIfGp_getEvent()->isOrderOK()) {
    --a->mMidnaTalkDelayTimer;
  }
}

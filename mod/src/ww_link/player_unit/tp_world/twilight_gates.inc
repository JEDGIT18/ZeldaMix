// TP's twilight gates (Eldin, Lanayru: d_a_tag_TWgate.cpp; events TW_GATE_*_IN)
// with WW Link. Included in player_unit.cc inside namespace ww, before
// event_puppet.inc.
//
// TP: the gate's IN event puts Link in procCoTwGateInit
// (d_a_alink_demo.inc:3592, PROC_TW_GATE 0x158): a hand out of the twilight
// pulls him in (ANM_TWGATE_PULLED_IN, TP voice TW_PULL); procCoTwGate ends the
// event cut at that animation's end (checkAnmEnd(mUnderFrameCtrl)), then the
// event changes him into the wolf (PROC_METAMORPHOSE, wolf_transform.inc). TP
// runs it (event hand-off); WW Link is drawn as the puppet. The pull crosses
// into the gate's other room; TP's setRoomInfo skips its room check in
// PROC_TW_GATE, so the event's NEXT cut (dEvDt_Next_Stage) reads the gate
// room's scene list. WW's own room check in his puppet frame moved the stay
// room on and the scene changed to "" (black screen, story audit T7): port rule
// "puppet: TP's room check" leaves the room check to TP's execute in TP's
// events. WW look: being pulled away by a hand = WW's own "caught" demo (tww
// dProcCaught_init, param 1: ANM_FM_BATA, the flailing as a Floormaster drags
// him off), looped over TP's pull. On the far side TP gets him up off the
// ground (PROC_LARGE_DAMAGE_UP, its land anim field_0x32cc) before the change:
// WW's get-up from the same fall (DAMFBUP from his back, DAMFFUP from his
// front, DAMFLUP / DAMFRUP from a side), spread over TP's.

// The puppet (event_puppet.inc procZmPuppet) on TP's PROC_TW_GATE and on the
// PROC_LARGE_DAMAGE_UP right after it: WW's pose for TP's, `cur_anm` updated.
// False: neither.
bool ZmPuppetTwgate(daPy_lk_c* b, int proc, int& cur_anm) {
  static bool s_gate = false;  // (TP's get-up right after the gate's pull)
  if (proc == ::daAlink_c::PROC_LARGE_DAMAGE_UP && s_gate) {
    ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
    if (tp == nullptr) {
      return false;
    }
    const int land = tp->field_0x32cc;
    const int anm =
        land == ::daAlink_c::ANM_DMG_LARGE_LAND       ? daPy_lk_c::ANM_DAMFBUP
        : land == ::daAlink_c::ANM_DMG_AIR_LEFT_LAND  ? daPy_lk_c::ANM_DAMFLUP
        : land == ::daAlink_c::ANM_DMG_AIR_RIGHT_LAND ? daPy_lk_c::ANM_DAMFRUP
                                                      : daPy_lk_c::ANM_DAMFFUP;
    b->m34C2 = 1;
    J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (cur_anm != anm) {
      b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm), 0.0f, 0.0f,
                            -1, 3.0f);
      cur_anm = anm;
      ::zm::Dev("twilight gate: WW get-up {:#x} over TP's (TP land anim {:#x})",
                anm, land);
    }
    J3DAnmTransform* t = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    const f32 len = t != nullptr ? static_cast<f32>(t->getFrameMax()) : 1.0f;
    f32 k = len > 1.0f ? tp->mUnderFrameCtrl[0].getFrame() / len : 1.0f;
    k = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
    fc.setFrame((static_cast<f32>(fc.getEnd()) - 0.01f) * k);
    fc.setRate(0.0f);
    return true;
  }
  s_gate = proc == ::daAlink_c::PROC_TW_GATE;
  if (proc != ::daAlink_c::PROC_TW_GATE) {
    return false;
  }
  b->m34C2 = 1;  // (his root on TP Link's place: TP's pull moves him)
  if (cur_anm != daPy_lk_c::ANM_FM_BATA) {
    // (WW dProcCaught_init's rate and blend)
    b->setSingleMoveAnime(daPy_lk_c::ANM_FM_BATA, 1.0f, 0.0f, -1, 3.0f);
    cur_anm = daPy_lk_c::ANM_FM_BATA;
    ::zm::Dev("twilight gate: WW pose FM_BATA over TP's pull-in");
  }
  return true;
}

// dev trace (each 10th frame of TP's pull-in): TP's animation frame / end /
// rate and whether it has ended
void ZmTwgateTrace(::daAlink_c* tp) {
  if (tp->mProcID != ::daAlink_c::PROC_TW_GATE) {
    return;
  }
  static int s_n = 0;
  if (s_n++ % 10 != 0) {
    return;
  }
  daPy_frameCtrl_c& fc = tp->mUnderFrameCtrl[0];
  J3DAnmTransform* anm = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
  ::zm::Dev(
      "twilight gate: TP frame {:.1f} end {} rate {:.2f} attr {} anm {} max {} ended {}",
      fc.getFrame(), static_cast<int>(fc.getEnd()), fc.getRate(),
      static_cast<int>(fc.getAttribute()), anm != nullptr ? 1 : 0,
      anm != nullptr ? static_cast<int>(anm->getFrameMax()) : -1,
      tp->checkAnmEnd(&fc) ? 1 : 0);
  if ((s_n - 1) % 30 != 0) {
    return;
  }
  {
    const int stay = ::dComIfGp_roomControl_getStayNo();
    ::stage_scls_info_dummy_class* info =
        stay == -1
            ? ::dComIfGp_getStageSclsInfo()
            : ::dComIfGp_roomControl_getStatusRoomDt(stay)->getSclsInfo();
    ::zm::Dev("twilight gate: stay room {} TP Link room {} scls {}", stay,
              static_cast<int>(fopAcM_GetRoomNo(tp)),
              info != nullptr ? static_cast<int>(info->num) : -1);
  }
  ::dEvent_manager_c& em = ::dComIfGp_getEventManager();
  ::dEvDtEvent_c* ev =
      em.mCurrentEvId != -1 ? em.getEventData(em.mCurrentEvId) : nullptr;
  for (int i = 0; ev != nullptr && i < ev->getNStaff(); ++i) {
    ::dEvDtStaff_c* st = em.getBase().getStaffP(ev->getStaff(i));
    const int c = st->getCurrentCut();
    ::zm::Dev("twilight gate: staff {} type {} cut {} '{}'", st->getName(),
              static_cast<int>(st->getType()), c,
              c >= 0 ? em.getBase().getCutP(c)->getName() : "-");
  }
}

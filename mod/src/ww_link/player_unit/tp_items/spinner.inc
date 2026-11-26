// TP's Spinner for WW Link (user, 2026-10-16): WW Link rides TP's spinner actor
// (d_a_spinner.cpp) the whole time, TP's rules, TP's spinner toon-lit, WW's
// Z-target jump landing held (ANM_ATNJLLAND frame 6; user switched from the
// sailing stance) against TP Link's ride crouch). Included in player_unit.cc
// after the player code, inside namespace ww.
//
// TP Link (d_a_alink_spinner.inc): procSpinnerReadyInit makes the spinner
// (fpcNm_SPINNER, wait arg 0) under him, keeps it in mRideAcKeep and hops
// (speed.y 26); procSpinnerReady drops him onto it; procSpinnerWait rides
// (mRideStatus RIDETYPE_SPINNER): while the item button is held the stick turns
// him (384 * v^2 a frame), letting go launches it
// (spinner->setMove(getSpinnerRideSpeedF, getSpinnerRideMoveTime)); the button
// again or a sword swing jumps off. Each frame he is placed on it
// (setSpinnerSyncPos). The spinner reads TP Link: checkSpinnerRide/mRideAcKeep
// (whose it is), PROC_SPINNER_READY while he hops on (else an unridden waiting
// spinner deletes itself), his current.angle.y before the launch; it reads the
// stick (steering) and A (jump) itself.

namespace {
int s_spin_phase = 0;  // 0 hopping on, 1 riding
// Hop frames left before he may land on it; below -30 he lands anyway.
int s_spin_timer = 0;
bool s_spin_moving = false;   // launched
bool s_spin_trig = false;     // his Spinner button pressed this frame
f32 s_spin_phase_bob = 0.0f;  // the ride bob's phase
// TP mProcVar5.field_0x3012: the spinner has turned a spinner switch
bool s_spin_tag_rot = false;
}  // namespace

// Returns the actor in TP Link's ride keep as TP's spinner, or null (no TP Link
// or an empty keep).
daSpinner_c* ZmSpinnerActor() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr ? static_cast<daSpinner_c*>(a->mRideAcKeep.getActor())
                      : nullptr;
}

// Returns whether he is in his Spinner proc (hopping on or riding).
bool ZmSpinnerRiding(daPy_lk_c* b) {
  return b->mCurProc == daPy_lk_c::daPyProc_ZM_SPINNER_e;
}

// Start of TP Link's every frame (tp_player_hooks.cc), whoever runs him: TP's
// ride status and its keep must agree. TP's code that moves Link with his ride
// assumes the spinner is there when the status says so (setPlayerPosAndAngle,
// d_a_alink.cpp:9290: rideActor->current.pos = ...) - Stallord's opening demo
// placed him the frame after the spinner had deleted itself while TP's event
// ran him (WW's leave never ran) and crashed on the empty keep. TP Link's own
// spinner procs ride off when it goes (procSpinnerWait); with WW Link that is
// ZmSpinnerLeave, here for every frame. (A safety net: TP's own ride-off now
// runs when TP takes him over - MODE_RIDING is mirrored, procZmSpinner.)
void ZmSpinnerRideGuard(::daAlink_c* a) {
  if (a == nullptr || a->mRideStatus != ::daAlink_c::RIDETYPE_SPINNER) {
    return;
  }
  // (the keep's pointer, looked up again by its id: a deleted spinner reads
  // NULL)
  a->mRideAcKeep.setActor();
  if (a->mRideAcKeep.getActor() != nullptr) {
    return;
  }
  a->mRideStatus = 0;
  a->mRideAcKeep.clearData();
  a->offModeFlg(::daAlink_c::MODE_RIDING);
  if (a->mProcID == ::daAlink_c::PROC_SPINNER_WAIT ||
      a->mProcID == ::daAlink_c::PROC_SPINNER_READY) {
    a->mProcID = ::daAlink_c::PROC_WAIT;
  }
  ::zm::Dev(
      "spinner: gone while TP's ride status said spinner - ride status cleared (TP ride-off)");
}

// checkNewItemChange (port rule): TP's Spinner on the pressed button. -1 = not
// the Spinner.
int ZmSpinnerButton(daPy_lk_c* b, u8 btn) {
  if (::dComIfGp_getSelectItem(btn) != ::dItemNo_SPINNER_e) {
    return -1;
  }
  if (ZmSpinnerRiding(b)) {
    s_spin_trig = true;
    return FALSE;
  }
  if (!b->mAcch.ChkGroundHit() || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
    return FALSE;
  }
  b->mReadyItemBtn = btn;
  return b->procZmSpinner_init();
}

namespace {
// Gets him off: TP's ride-off on TP Link (the spinner deleted with its end
// sound, the ride status and keep cleared). `why` is for the trace only.
void ZmSpinnerLeave(daPy_lk_c* b, const char* why) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // TP's ride-off (d_a_alink_horse.inc, checkSpinnerRide): the spinner goes
  // with him getting off
  if (a != nullptr && a->mRideAcKeep.getActor() != nullptr) {
    (static_cast<daSpinner_c*>(a->mRideAcKeep.getActor()))->forceDelete();
    a->seStartOnlyReverb(::Z2SE_AL_SPINNER_END);
  }
  if (a != nullptr) {
    a->mRideStatus = 0;
    a->mRideAcKeep.clearData();
    a->offModeFlg(::daAlink_c::MODE_RIDING);
    if (a->mProcID == ::daAlink_c::PROC_SPINNER_WAIT ||
        a->mProcID == ::daAlink_c::PROC_SPINNER_READY) {
      a->mProcID = ::daAlink_c::PROC_WAIT;
    }
  }
  s_spin_phase = 0;
  ::zm::Dev("spinner: off ({})", why);
}
}  // namespace

// TP's procSpinnerReadyInit for him: TP's spinner made under him, kept in TP
// Link's ride keep, and his hop up onto it. FALSE: no TP Link, or no spinner.
BOOL daPy_lk_c::procZmSpinner_init() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return FALSE;
  }
  // TP's spinner model (TP Link's archive Alink 0x21, d_a_spinner.cpp) shaded
  // like his HD models, once
  {
    static J3DModelData* s_done = nullptr;
    J3DModelData* d =
        reinterpret_cast<J3DModelData*>(::dComIfG_getObjectRes("Alink", 0x21));
    if (d == nullptr) {
      ::zm::Dev("spinner: TP model not found (Alink 0x21)");
    }
    if (d != nullptr && d != s_done) {
      const int n = ZmToonModelData(this, d, ::mDoExt_getArchiveHeap());
      ::zm::Dev("spinner: TP model toon-shaded ({} of {} materials)", n,
                d->getMaterialNum());
      s_done = d;
    }
  }
  a->current.pos = current.pos;
  a->shape_angle = shape_angle;
  fopAc_ac_c* sp = static_cast<fopAc_ac_c*>(::fopAcM_fastCreate(
      ::fpcNm_SPINNER_e, ::daSpinner_c::getWaitArg(), &current.pos,
      fopAcM_GetRoomNo(a), &shape_angle, nullptr, -1, nullptr, nullptr));
  if (sp == nullptr) {
    return FALSE;
  }
  commonProcInit(daPyProc_ZM_SPINNER_e);
  deleteEquipItem(TRUE);
  a->mRideAcKeep.setData(sp);
  a->mProcID = ::daAlink_c::PROC_SPINNER_READY;
  s_spin_phase = 0;
  s_spin_timer = 8;
  s_spin_moving = false;
  mNormalSpeed = 0.0f;
  speedF = 0.0f;
  speed.y = 26.0f;  // TP's hop up onto it
  current.angle.y = shape_angle.y;
  setSingleMoveAnime(ANM_JMPST, 1.0f, 0.0f, -1, 3.0f);
  // (this room's, for the start sound)
  a->mVoiceReverbIntensity = ::dComIfGp_getReverb(fopAcM_GetRoomNo(a));
  a->seStartOnlyReverb(::Z2SE_AL_SPINNER_START);
  ::zm::Dev("spinner: out, hopping on");
  return TRUE;
}

// His Spinner proc: down onto it (TP procSpinnerReady), then riding it by TP's
// procSpinnerWait. He falls off when it is gone, at a track end, or on its
// button again or a sword swing.
BOOL daPy_lk_c::procZmSpinner() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  daSpinner_c* sp = ZmSpinnerActor();
  const bool trig = s_spin_trig;
  s_spin_trig = false;
  if (a == nullptr || sp == nullptr || sp->getDeleteFlg()) {
    ZmSpinnerLeave(this, "spinner gone");
    return procFall_init(1, 0.0f);
  }
  mNormalSpeed = 0.0f;
  speedF = 0.0f;
  // TP procSpinnerReady: over it until he comes down onto it
  if (s_spin_phase == 0) {
    current.pos.x = sp->current.pos.x;
    current.pos.z = sp->current.pos.z;
    --s_spin_timer;
    if ((s_spin_timer < 0 && current.pos.y <= sp->getModelMtx()[1][3]) ||
        s_spin_timer < -30) {
      s_spin_phase = 1;
      current.pos.y = sp->getModelMtx()[1][3];
      speed.y = 0.0f;
      a->mProcID = ::daAlink_c::PROC_SPINNER_WAIT;
      a->mRideStatus = ::daAlink_c::RIDETYPE_SPINNER;
      // (PROC_SPINNER_WAIT's mode 0x2500: see below)
      a->onModeFlg(::daAlink_c::MODE_RIDING);
      a->mProcVar2.field_0x300c = 0;
      s_spin_tag_rot = false;
      // TP Link's sound frame hasn't run while WW Link walked: its last
      // position and idle count are stale (a 255 speed on the first frame;
      // after a cutscene TP's 180 idle count faded the ride loop out at once)
      a->current.pos = current.pos;
      a->mZ2Link.field_0xb4 = a->current.pos;
      a->mZ2Link.mMoveSpeed = 0;
      a->mZ2Link.mMovingTime = 0;
      // held at frame 6, as the user picked it (pose grid)
      setSingleMoveAnime(ANM_ATNJLLAND, 0.0f, 6.0f, -1, 4.0f);
      ::zm::Dev("spinner: riding");
    }
    return TRUE;
  }
  // TP procSpinnerWait
  // dev: spin speed in a switch (TP's switch turns at > 3000 for 200 frames)
  if (sp->mSpinnerTag >= 3) {
    static int s_t = 0;
    if ((s_t++ % 15) == 0) {
      ::zm::Dev("spinner spin: speed {} dir {}",
                static_cast<int>(sp->field_0xa82),
                static_cast<int>(sp->field_0xa76));
    }
  }
  {  // dev: the spinner's tag (switch slot) / rail / jump state as it changes
    static int s_last = -1;
    const int st = static_cast<int>(sp->mSpinnerTag) |
                   (sp->checkPathMoveNow() != nullptr ? 0x10 : 0) |
                   (sp->getJumpFlg() ? 0x20 : 0);
    if (st != s_last) {
      ::zm::Dev(
          "spinner state: tag {} rail {} jump {} at ({:.0f},{:.0f},{:.0f})",
          static_cast<int>(sp->mSpinnerTag), sp->checkPathMoveNow() ? 1 : 0,
          sp->getJumpFlg() ? 1 : 0, sp->current.pos.x, sp->current.pos.y,
          sp->current.pos.z);
      s_last = st;
    }
  }
  a->mProcID = ::daAlink_c::PROC_SPINNER_WAIT;
  a->mRideStatus = ::daAlink_c::RIDETYPE_SPINNER;
  // TP's ride mode (PROC_SPINNER_WAIT: mode 0x2500, MODE_RIDING in it): when TP
  // takes him over (an event, a boss demo) its first commonProcInit sees he was
  // riding and gets him off - TP's rideGetOff: the spinner deleted, its end
  // sound, the ride status and keep cleared (d_a_alink.cpp:15379,
  // d_a_alink_horse.inc:200). Back with WW, the spinner is gone: off it
  // (above).
  a->onModeFlg(::daAlink_c::MODE_RIDING);
  if (sp->checkSpinnerTagEnd()) {
    ZmSpinnerLeave(this, "spinner track end");
    speed.y = 20.0f;
    return procFall_init(1, 0.0f);
  }
  if (!s_spin_moving) {
    if (!itemButton()) {  // let go: off it goes
      s_spin_moving = true;
      a->mProcVar2.field_0x300c = 1;
      sp->setMove(a->getSpinnerRideSpeedF(), a->getSpinnerRideMoveTime());
      ::zm::Dev("spinner: launched");
    } else if (mStickDistance > 0.05f) {
      // aiming: the stick turns him (TP: 384 * v^2 a frame)
      const f32 x = mDoCPd_c::getStickX3D(PAD_1);
      const s16 turn = static_cast<s16>(384.0f * x * std::fabs(x));
      shape_angle.y = static_cast<s16>(shape_angle.y - turn);
      current.angle.y = shape_angle.y;
    }
  } else {
    // TP checkSetItemTrigger(dItemNo_SPINNER_e): the Spinner's button pressed
    // again (his item change check doesn't run in this proc: the press never
    // came through ZmSpinnerButton)
    bool btn_trig = trig;
    for (u8 btn = 0; btn < 2 && !btn_trig; ++btn) {
      if (::dComIfGp_getSelectItem(btn) == ::dItemNo_SPINNER_e &&
          (btn == 0 ? itemTriggerX() : itemTriggerY())) {
        btn_trig = true;
      }
    }
    // TP: the Spinner button again or a sword swing jumps off
    if (btn_trig || swordTrigger()) {
      ZmSpinnerLeave(this, btn_trig ? "button" : "sword");
      speed.y = 20.0f;
      return procFall_init(1, 0.0f);
    }
    // TP's A prompt (procSpinnerWait setSpinnerStatus): Attack off a rail, Jump
    // on one (the spinner reads A itself: getButtonJump), Spin in a spinner
    // switch (held on once it turns it)
    // TP's ride / rail loop sound (procSpinnerWait: seStartOnlyReverbLevel on
    // TP Link, every frame while launched)
    a->seStartOnlyReverbLevel(sp->checkPathMoveNow() == nullptr
                                  ? ::Z2SE_AL_SPINNER_RIDE
                                  : ::Z2SE_AL_SPINNER_RAIL);
    u8 do_st;
    // TP's push sound as he kicks the switch round (procSpinnerWait,
    // d_a_alink_spinner.inc:235-260): TP Link's kick pose and its sound start
    // once the pose before it has blended in (mFastPushInterpolation /
    // mStandInterpolation frames: the old frame's rate is 0 after n - 1 of
    // them), not on every press
    static bool s_kick = false, s_wait = false;
    static f32 s_blend = 0.0f;
    if (s_blend > 0.0f) {
      s_blend -= 1.0f;
    }
    if (sp->checkSpinnerTagIntoIncRot()) {
      if (!s_kick && s_blend <= 0.0f) {
        s_kick = true;
        s_wait = false;
        s_blend = ::daAlinkHIO_board_c0::m.mFastPushInterpolation - 1.0f;
        ::fopAcM_seStartCurrent(sp, ::Z2SE_OBJ_SPNR_SW_PUSH, 0);
        ::zm::Dev("spinner: switch push sound (TP Z2SE_OBJ_SPNR_SW_PUSH)");
      }
    } else if (sp->checkSpinnerTagInto()) {
      if ((s_kick && s_blend <= 0.0f) || (!s_kick && !s_wait)) {
        s_kick = false;
        s_wait = true;
        s_blend = ::daAlinkHIO_board_c0::m.mStandInterpolation - 1.0f;
      }
    } else {
      s_kick = s_wait = false;
      s_blend = 0.0f;
    }
    if (sp->checkSpinnerTagIntoIncRot()) {
      s_spin_tag_rot = true;
      do_st = ::BUTTON_STATUS_SPIN;
      ::dComIfGp_setDoStatus(do_st, ::BUTTON_STATUS_FLAG_CONTINUATION);
    } else if (sp->checkSpinnerTagInto()) {
      do_st = ::BUTTON_STATUS_SPIN;
      ::dComIfGp_setDoStatus(do_st, s_spin_tag_rot
                                        ? ::BUTTON_STATUS_FLAG_CONTINUATION
                                        : ::BUTTON_STATUS_FLAG_NONE);
    } else if (sp->checkPathMoveNow() == nullptr) {
      do_st = ::BUTTON_STATUS_ATTACK;
      ::dComIfGp_setDoStatus(do_st, ::BUTTON_STATUS_FLAG_NONE);
    } else {
      do_st = ::BUTTON_STATUS_UNK_101;
      ::dComIfGp_setDoStatus(do_st, ::BUTTON_STATUS_FLAG_NONE);
    }
    if (static int s_last_do = -1; do_st != s_last_do) {  // dev
      ::zm::Dev("spinner: A prompt {:#x} (TP setSpinnerStatus)",
                static_cast<int>(do_st));
      s_last_do = do_st;
    }
    current.angle.y = sp->current.angle.y;
  }
  a->current.angle.y = current.angle.y;
  // a gentle bob (user): his knees flex through the frames around the held one,
  // quicker at speed
  {
    // (ATNJLLAND is only 6 frames: the whole crouch-to-rise range, 1..6)
    const f32 rate =
        0.06f +
        0.10f * std::min(1.0f, std::fabs(sp->speedF) /
                                   std::max(1.0f, a->getSpinnerRideSpeedF()));
    s_spin_phase_bob += rate;
    const f32 f = 3.5f + 2.5f * std::sin(s_spin_phase_bob);
    mFrameCtrlUnder[UNDER_MOVE0_e].setFrame(f);
    mFrameCtrlUpper[UPPER_MOVE0_e].setFrame(f);
    if (J3DAnmTransform* t = mAnmRatioUnder[UNDER_MOVE0_e].getAnmTransform()) {
      t->setFrame(f);
    }
    if (J3DAnmTransform* t = mAnmRatioUpper[UPPER_MOVE0_e].getAnmTransform()) {
      t->setFrame(f);
    }
  }
  return TRUE;
}

// setWorldMatrix (via ZmMagneConcat): tilted with the spinner as it banks and
// rides slopes (TP setSpinnerSyncPos: his angles = the spinner's tilt, then his
// own facing)
void ZmSpinnerConcat(daPy_lk_c* b) {
  if (!ZmSpinnerRiding(b) || s_spin_phase != 1) {
    return;
  }
  daSpinner_c* sp = ZmSpinnerActor();
  if (sp == nullptr) {
    return;
  }
  // drawn where the spinner is now (user: centred on it when grinding a rail):
  // his position was set after last frame's execute and the spinner has moved
  // on since - at rail speed he trailed beside it
  cXyz on;
  mDoMtx_multVecZero(sp->getModelMtx(), &on);
  mDoMtx_stack_c::transM(on.x - b->current.pos.x, on.y - b->current.pos.y,
                         on.z - b->current.pos.z);
  Mtx tilt;
  mDoMtx_ZXYrotS(tilt, sp->shape_angle.x, sp->shape_angle.y, sp->shape_angle.z);
  Mtx unyaw;
  mDoMtx_YrotS(unyaw, static_cast<s16>(-sp->shape_angle.y));
  mDoMtx_concat(tilt, unyaw, tilt);
  mDoMtx_stack_c::concat(tilt);
  // balancing (user: less rigid): a slight sway side to side, half the bob's
  // pace
  mDoMtx_stack_c::ZrotM(
      static_cast<s16>(600.0f * std::sin(s_spin_phase_bob * 0.5f)));
}

// TP Link's sound frame for the ride (his execute calls mZ2Link.framework each
// frame; it doesn't run while WW Link does): the ride / rail loops
// (seStartOnlyReverbLevel) are placed at TP Link each frame by
// Z2Creature::framework (else they stay where the ride began) and take their
// pitch / volume from the speed Z2CreatureLink::framework works out
// (Z2LinkMgr.cpp: 156-173, 305-316). Only those two parts: the rest of it
// (lantern, underwater bubbles, magnet) reads flags WW Link's frames don't
// keep.
void ZmSpinnerSoundFrame(::daAlink_c* a) {
  ::Z2CreatureLink& z = a->mZ2Link;
  ZmZ2LinkFrameworkOnce(a, 0);
  z.mMoveSpeed = 0;
  if (z.getCurrentPos() != nullptr) {
    z.field_0xb4.y = z.getCurrentPos()->y;
    z.mMoveSpeed = static_cast<u8>(std::min(
        255.0f,
        std::sqrt(VECSquareDistance(z.getCurrentPos(), &z.field_0xb4))));
    z.field_0xb4.x = z.getCurrentPos()->x;
    z.field_0xb4.z = z.getCurrentPos()->z;
  }
  if (z.mMoveSpeed < 5) {
    if (z.mMovingTime < 180) {
      ++z.mMovingTime;
    }
  } else if (z.mMovingTime != 0) {
    --z.mMovingTime;
  }
  static const bool kDevSpinSoundOn =
      std::getenv("ZM_DEV_SPINSOUND") != nullptr;
  if (static int s_n = 0; kDevSpinSoundOn && (s_n++ % 15) == 0) {  // dev
    ::zm::Dev("spinner sound: speed {} moving time {} reverb {}",
              static_cast<int>(z.mMoveSpeed), static_cast<int>(z.mMovingTime),
              static_cast<int>(a->mVoiceReverbIntensity));
  }
}

// After his execute: on the spinner (TP setSpinnerSyncPos: its model's
// position, tilted with it)
void ZmSpinnerHold(daPy_lk_c* b) {
  if (!ZmSpinnerRiding(b) || s_spin_phase != 1) {
    return;
  }
  daSpinner_c* sp = ZmSpinnerActor();
  if (sp == nullptr) {
    return;
  }
  mDoMtx_multVecZero(sp->getModelMtx(), &b->current.pos);
  b->old.pos = b->current.pos;
  b->speed.y = 0.0f;
  if (!s_spin_moving) {
    // facing his aim until launched; then the spinner's heading (TP shape_angle
    // kept from the aim)
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a != nullptr) {
    a->current.pos = b->current.pos;
    a->old.pos = b->current.pos;
    ZmSpinnerSoundFrame(a);
  }
}

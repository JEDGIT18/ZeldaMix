// TP's ice leaf snowboarding for WW Link (user, 2026-10-17): TP's rules, WW's
// look. Included in player_unit.cc inside namespace ww, before
// event_puppet.inc.
//
// TP (d_a_alink_iceleaf.inc, d_a_obj_iceleaf.cpp): the leaf (Obj_IceLeaf) waits
// in a tree on the Snowpeak summit until Yeto's first meeting is done (event
// bit F_0308) and Link rolls into the tree within 250 of it (its modeDropWait
// reads TP Link's reset flag RFLG0_FRONT_ROLL_CRASH, set by TP's roll crash) or
// a Ball and Chain hits it; it falls in its own event and lies there with
// attention type ETC. TP Link's setDoStatus shows "Get on"
// (BUTTON_STATUS_GET_ON) for it; A -> procBoardRideInit hops onto it (speed.y
// 24, mNormalSpeed from the distance), procBoardRide lands on it ->
// procBoardWaitInit (mRideStatus RIDETYPE_BOARD, mRideAcKeep = the leaf,
// leaf->onRide()). From there TP Link's own code rides it: boardCommon
// (steering by stick, slope speed, max speed, wall crash -> large damage then
// back on the board when grounded: checkBoardRestart), crouch on A and jump on
// release (procBoardJump), the 180 hop (procBoardTurn), push (procBoardRow),
// the sword (procBoardCut / procBoardCutTurn), first-person look, TP's gravity
// / ground / scene changes (a void out before event bit F_0266 restarts on a
// new leaf: start mode 11). Ground that isn't snow ends the ride:
// procBackJumpInit and the leaf breaks. The leaf is drawn from TP Link's model
// matrix (+13 up, shape_angle x / z tilt) and feet.
//
// Here TP's own code runs Link the whole ride (tp_player_hooks.cc: handoff
// "board", like TP's horse) and WW Link is drawn on the leaf in TP Link's place
// (event_puppet.inc puppet), in the same stance he rides the Spinner with
// (user: "they look the same"): WW's Z-target jump landing (ANM_ATNJLLAND) held
// around frame 6 with a gentle bob, tilted as TP Link is. What starts it is
// his: the roll crash mirrored to TP Link, the "Get on" prompt and A (TP's
// procBoardRideInit, with WW's jump voice).

namespace {
// drawn on the board last frame (puppet on TP's board procs)
bool s_bd_shown = false;
f32 s_bd_bob = 0.0f;      // the stance bob's phase (as the Spinner's)
f32 s_bd_crouch = 0.0f;   // 0 standing .. 1 crouched (TP's A crouch)
int s_bd_land = 0;        // frames of TP's landing dip left (setBoardLandAnime)
int s_bd_last_proc = -1;  // TP Link's proc last frame
// TP's ride ended in its back jump (not snow): WW's back flip takes over
bool s_bd_back_jump = false;
// Set by each puppet frame (ZmPuppetBoard), cleared by ZmBoardFrame: the
// ZM_DEV_ICELEAFPOS lab restarts its count while TP's event runs Link.
bool s_bd_puppet_frame = false;
bool s_bd_lab_put = false;   // lab: put at ZM_DEV_ICELEAFPOS
int s_bd_puppet_frames = 0;  // lab (ZM_DEV_ICELEAFPOS): TP's event ran Link

// TP restarted its board cut this frame (its swing voice): WW swings again
bool s_bd_reswing = false;
bool s_bd_start = false;      // he got on this frame (ZmBoardStart)
f32 s_bd_start_speed = 0.0f;  // TP's hop speed
s16 s_bd_start_yaw = 0;       // and its facing

// Returns whether `p` is one of TP Link's board procs (PROC_BOARD_RIDE to
// PROC_BOARD_CUT_TURN).
bool ZmBoardProc(int p) {
  return p >= ::daAlink_c::PROC_BOARD_RIDE &&
         p <= ::daAlink_c::PROC_BOARD_CUT_TURN;
}
}  // namespace

// TP's procBoardRideInit (d_a_alink_iceleaf.inc) on TP Link, from his position:
// TP's own hop onto the leaf (TP Link's jump voice inlined there - WW's
// instead). TP's code rides from the next frame.
BOOL ZmBoardStart(daPy_lk_c* b, fopAc_ac_c* leaf) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || leaf == nullptr) {
    return FALSE;
  }
  // TP puts every item away but a drawn sword (mEquipItem 0x103); his sword
  // goes back too - TP Link has no drawn sword of its own here (B draws TP's
  // while riding, and he shows his)
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
    b->deleteEquipItem(FALSE);
  }
  a->current.pos = a->old.pos = b->current.pos;
  a->shape_angle = b->shape_angle;
  a->shape_angle.x = a->shape_angle.z = 0;
  a->current.angle = a->shape_angle;
  a->field_0x27f4 = leaf;
  a->commonProcInit(::daAlink_c::PROC_BOARD_RIDE);
  a->setSingleAnime(
      ::daAlink_c::ANM_VJUMP_START,
      a->mpHIO->mWallHang.mSmallJump.m.mSmallJumpAnm.mSpeed, 6.0f,
      a->mpHIO->mWallHang.mSmallJump.m.mSmallJumpAnm.mEndFrame,
      a->mpHIO->mWallHang.mSmallJump.m.mSmallJumpAnm.mInterpolation);
  a->setHeavyBoots(0);
  if (a->mEquipItem != 0x103) {
    a->deleteEquipItem(TRUE, TRUE);
  } else {
    a->offKandelaarModel();
  }
  b->voiceStart(7);  // (TP: Z2SE_AL_V_JUMP_S) WW's jump voice
  a->field_0x2f99 = 0xF;
  const cXyz d = leaf->current.pos - a->current.pos;
  a->speed.y = 24.0f;
  a->shape_angle.y = d.atan2sX_Z();
  a->mNormalSpeed = 0.020833334f * (-a->gravity * d.absXZ());
  a->current.angle.y = a->shape_angle.y;
  const cXyz wait_base(1.24279f, 102.00054f, 5.0f);  // (TP l_waitBaseAnime)
  a->field_0x3588 = wait_base;
  a->field_0x33b0 = a->field_0x3588.y;
  a->field_0x34d4 = wait_base;
  a->field_0x280c.setData(leaf);
  // (ZmBoardHandoff: his ground, speed and pose go to TP Link after this)
  s_bd_start_speed = a->mNormalSpeed;
  s_bd_start = true;
  s_bd_start_yaw = a->shape_angle.y;
  b->mNormalSpeed = 0.0f;
  b->speedF = 0.0f;
  ::zm::WwRequestHandoff("board");  // TP's code runs the hop this frame
  ::zm::Dev(
      "board: get on the ice leaf at ({:.0f}, {:.0f}, {:.0f}), {:.0f} away",
      leaf->current.pos.x, leaf->current.pos.y, leaf->current.pos.z, d.absXZ());
  return TRUE;
}

// body.inc, after his ground, speed and pose went to TP Link (CopyPose), as
// he hands over: TP's hop (procBoardRideInit: speed.y 24, the speed and facing
// to the leaf, off the ground) put back. TP's execute runs procBoardRide this
// same frame, before its own ground check (TP: the hop's speed.y lifts him off
// before procBoardRide looks) - with his ground and speed it put him on the
// leaf with no hop
void ZmBoardHandoff(::daAlink_c* a) {
  if (!s_bd_start) {
    return;
  }
  s_bd_start = false;
  a->mLinkAcch.ClrGroundHit();
  a->mNormalSpeed = s_bd_start_speed;
  a->speed.y = 24.0f;                        // (TP procBoardRideInit's hop)
  a->shape_angle.set(0, s_bd_start_yaw, 0);  // (its facing: toward the leaf)
  a->current.angle.y = s_bd_start_yaw;
  a->onModeFlg(2);  // (PROC_BOARD_RIDE: mode 0x22, in the air)
}

// checkNextActionFromButton (port rule), after setDoStatus: TP's "Get on" by
// the leaf (TP setDoStatus: attention type ETC on an Obj_IceLeaf ->
// BUTTON_STATUS_GET_ON), A gets on. True: he got on.
bool ZmBoardCheck(daPy_lk_c* b) {
  if (b->mpAttnEntryA == nullptr || b->mpAttnActorA == nullptr ||
      b->mpAttnActorLockOn != nullptr) {
    return false;
  }
  if (b->mpAttnEntryA->mType != ::fopAc_attn_ETC_e ||
      fopAcM_GetName(b->mpAttnActorA) != ::fpcNm_Obj_IceLeaf_e) {
    return false;
  }
  if (!b->mAcch.ChkGroundHit() || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
    return false;
  }
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_GET_ON, 0);
  if (!b->doTrigger()) {
    return false;
  }
  return ZmBoardStart(b, b->mpAttnActorA) != FALSE;
}

// Before his execute (body.inc, ahead of ZmPuppetLeave): back from TP's
// board. TP's ride ended on ground that isn't snow with TP's back jump
// (boardCommon: procBackJumpInit, the leaf breaks): WW's back flip
// (procBackJump) from there; his tilt off. (TP's back jump frame has no puppet
// frame: TP Link's ride is over then, so its proc is read here)
void ZmBoardPre(daPy_lk_c* b) {
  if (!s_bd_shown) {
    return;
  }
  s_bd_shown = false;
  b->shape_angle.x = b->current.angle.x = 0;
  b->shape_angle.z = b->current.angle.z = 0;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a != nullptr &&
      (s_bd_back_jump || a->mProcID == ::daAlink_c::PROC_BACK_JUMP) &&
      b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    b->shape_angle.y = a->shape_angle.y;
    b->procBackJump_init();
    ::zm::Dev("board: off the leaf - WW back flip (TP back jump)");
  }
  s_bd_back_jump = false;
}

// After his execute (body.inc): TP Link's roll crash flag from his (TP
// objects - the ice leaf's tree, and many others - read
// daPy_py_c::checkFrontRollCrash; TP's execute sets it for one frame)
void ZmBoardFrame(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  // lab: ZM_DEV_ICELEAF=1 - Yeto's first meeting on the summit done (event bit
  // F_0308): the ice leaf in the tree drops when he rolls into it (Snowpeak
  // summit F_SP114 room 1, leaf at -14444, 1760, -9598)
  if (static bool s_lab = std::getenv("ZM_DEV_ICELEAF") != nullptr; s_lab) {
    s_lab = false;
    ::dComIfGs_onEventBit(::dSv_event_flag_c::saveBitLabels[0x134]);
    ::zm::Dev("lab: event bit F_0308 on (ice leaf drops)");
  }
  // lab: ZM_DEV_ICELEAFPOS=x,y,z,yawDeg - put there once, after Yeto's summit
  // scene (which places Link)
  if (static const char* s_pos = std::getenv("ZM_DEV_ICELEAFPOS"); s_pos) {
    static int s_n = 0;
    // (after the scene: it starts as he arrives; a puppet frame = an event)
    static bool s_done = false;
    // (Yeto's scene: a long one - not the stage's arrival)
    if (s_bd_puppet_frame || s_bd_puppet_frames < 300) {
      s_n = 0;
    }
    s_bd_puppet_frame = false;
    cXyz p;
    f32 yaw = 0.0f;
    if (!s_done && ++s_n == 45 &&
        std::sscanf(s_pos, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) == 4) {
      s_done = true;
      s_bd_lab_put = true;
      b->current.pos = b->old.pos = p;
      a->current.pos = a->old.pos = p;
      b->mAcch.m_gnd.ClearPi();
      b->mAcch.ClrGroundHit();
      b->mAcch.m_ground_h = -G_CM3D_F_INF;
      b->shape_angle.y = b->current.angle.y = static_cast<s16>(yaw * 182.044f);
      ::zm::Dev("lab: ice leaf spot ({:.0f}, {:.0f}, {:.0f})", p.x, p.y, p.z);
    }
  }
  // dev: the ice leaf's mode as it changes (0 in the tree, 1 falling, 2 lying
  // there, 3 ridden)
  {
    static int s_mode = -1;
    if (::daObjIceLeaf_c* lf = static_cast<::daObjIceLeaf_c*>(
            ::fopAcM_SearchByName(::fpcNm_Obj_IceLeaf_e))) {
      if (static_cast<int>(lf->mMode) != s_mode) {
        s_mode = lf->mMode;
        ::zm::Dev(
            "board: ice leaf mode {} action {} at ({:.0f}, {:.0f}, {:.0f}), Link {:.0f} away",
            s_mode, static_cast<int>(lf->mAction), lf->current.pos.x,
            lf->current.pos.y, lf->current.pos.z,
            lf->current.pos.abs(b->current.pos));
        // lab: ZM_DEV_ICELEAF=2 - once it lies there, he is put 100 in front of
        // it, facing it
        static const bool kNear = std::getenv("ZM_DEV_ICELEAF") &&
                                  std::getenv("ZM_DEV_ICELEAF")[0] >= '2';
        if (kNear && s_mode == ::daObjIceLeaf_c::MODE_PLAYER_WAIT_e) {
          const s16 ang = static_cast<s16>(
              cLib_targetAngleY(&lf->current.pos, &b->current.pos));
          cXyz p(lf->current.pos.x + 100.0f * cM_ssin(ang),
                 lf->current.pos.y + 30.0f,
                 lf->current.pos.z + 100.0f * cM_scos(ang));
          b->current.pos = b->old.pos = p;
          a->current.pos = a->old.pos = p;
          b->mAcch.m_gnd.ClearPi();
          b->mAcch.ClrGroundHit();
          b->mAcch.m_ground_h = -G_CM3D_F_INF;
          b->shape_angle.y = b->current.angle.y =
              static_cast<s16>(ang + 0x8000);
          ::zm::Dev("lab: put by the ice leaf");
        }
      }
    }
  }
  if (b->checkResetFlg0(daPy_lk_c::daPyRFlg0_FRONT_ROLL_CRASH)) {
    a->onResetFlg0(::daPy_py_c::RFLG0_FRONT_ROLL_CRASH);
    ::zm::Dev("roll crash at ({:.0f}, {:.0f}, {:.0f})", b->current.pos.x,
              b->current.pos.y, b->current.pos.z);
  } else {
    a->offResetFlg0(::daPy_py_c::RFLG0_FRONT_ROLL_CRASH);
  }
  // lab: ZM_DEV_ICELEAF=3 - the leaf drops without the roll: TP's roll crash
  // flag once, 60 frames after he was put at ZM_DEV_ICELEAFPOS (within 250 of
  // the tree's leaf)
  if (static const bool kFake = std::getenv("ZM_DEV_ICELEAF") &&
                                std::getenv("ZM_DEV_ICELEAF")[0] == '3';
      kFake) {
    static int s_wait = 0;
    if (s_bd_lab_put && ++s_wait == 60) {
      a->onResetFlg0(::daPy_py_c::RFLG0_FRONT_ROLL_CRASH);
      ::zm::Dev("lab: roll crash flag set (ice leaf drop)");
    }
  }
}

// The puppet (event_puppet.inc procZmPuppet) on TP's board procs: his Spinner
// stance on the leaf. False: TP Link isn't on the board.
bool ZmPuppetBoard(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return false;
  }
  const int last = s_bd_last_proc;
  s_bd_last_proc = tp_proc;
  s_bd_puppet_frame = true;
  ++s_bd_puppet_frames;
  if (tp_proc == ::daAlink_c::PROC_BACK_JUMP && ZmBoardProc(last)) {
    s_bd_back_jump = true;
  }
  if (!ZmBoardProc(tp_proc)) {
    return false;
  }
  s_bd_shown = true;
  // lab: ZM_DEV_BOARDPOS=x,y,z,yawDeg - once on the leaf, TP Link (the leaf
  // rides on him) put there once: a spot down the course (the bottom: getting
  // off)
  if (static const char* s_bp = std::getenv("ZM_DEV_BOARDPOS");
      s_bp && tp_proc == ::daAlink_c::PROC_BOARD_WAIT) {
    static int s_n = 0;
    cXyz p;
    f32 yaw = 0.0f;
    if (++s_n == 30 &&
        std::sscanf(s_bp, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) == 4) {
      a->current.pos = a->old.pos = p;
      a->shape_angle.y = a->current.angle.y = static_cast<s16>(yaw * 182.044f);
      ::zm::Dev("lab: board put at ({:.0f}, {:.0f}, {:.0f})", p.x, p.y, p.z);
    }
  }
  b->m34C2 = 0;
  // the hop onto it (as onto the Spinner)
  if (tp_proc == ::daAlink_c::PROC_BOARD_RIDE) {
    if (puppet_anm != daPy_lk_c::ANM_JMPST) {
      b->setSingleMoveAnime(daPy_lk_c::ANM_JMPST, 1.0f, 0.0f, -1, 3.0f);
      puppet_anm = daPy_lk_c::ANM_JMPST;
    }
    return true;
  }
  // TP's sword on the board (B draws it, B again swings: procBoardCut; held B:
  // procBoardCutTurn) - his sword in his hand while TP Link's is out
  const bool tp_sword = a->mEquipItem == 0x103;
  if (tp_sword && b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
      b->deleteEquipItem(FALSE);
    }
    b->setSwordModel(TRUE);
    ::zm::Dev("board: sword out");
  } else if (!tp_sword && b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e) {
    b->deleteEquipItem(FALSE);
  }
  // TP's spin on the board: WW's spin attack
  if (tp_proc == ::daAlink_c::PROC_BOARD_CUT_TURN) {
    if (puppet_anm != daPy_lk_c::ANM_CUTTURN) {
      b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
      b->setSingleMoveAnime(daPy_lk_c::ANM_CUTTURN, 1.0f, 0.0f, -1, 2.0f);
      puppet_anm = daPy_lk_c::ANM_CUTTURN;
      ::zm::Dev("board: spin attack");
    }
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_BOARD_CUT &&
      (last != ::daAlink_c::PROC_BOARD_CUT || s_bd_reswing)) {
    s_bd_reswing = false;
    // TP's board swing (setCutDash: its upper body, left / right by combo):
    // WW's swing on his upper body, the stance below
    const bool left = a->mCutType == ::daPy_py_c::CUT_TYPE_DASH_LEFT_BOARD;
    b->setActAnimeUpper(
        left ? dRes_INDEX_LKANM_BCK_CUTL_e : dRes_INDEX_LKANM_BCK_CUTR_e,
        daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 2.0f);
    ::zm::Dev("board: swing {}", left ? "left" : "right");
  } else if (tp_proc != ::daAlink_c::PROC_BOARD_CUT &&
             last == ::daAlink_c::PROC_BOARD_CUT) {
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 4.0f);
  }
  if (puppet_anm != daPy_lk_c::ANM_ATNJLLAND) {
    // the Spinner stance (user)
    b->setSingleMoveAnime(daPy_lk_c::ANM_ATNJLLAND, 0.0f, 6.0f, -1, 4.0f);
    puppet_anm = daPy_lk_c::ANM_ATNJLLAND;
    ::zm::Dev("board: riding (WW stance)");
  }
  // TP's landing (setBoardLandAnime: JUMP / TURN / CUT_TURN back on the snow):
  // a dip
  const bool air = a->checkModeFlg(2) != 0;
  if ((last == ::daAlink_c::PROC_BOARD_JUMP ||
       last == ::daAlink_c::PROC_BOARD_TURN ||
       last == ::daAlink_c::PROC_BOARD_CUT_TURN) &&
      tp_proc == ::daAlink_c::PROC_BOARD_WAIT) {
    s_bd_land = 10;
  }
  // TP's A crouch (procBoardWait mProcVar5 1 until A is let go: the jump)
  const bool crouch =
      tp_proc == ::daAlink_c::PROC_BOARD_WAIT && a->mProcVar5.field_0x3012 != 0;
  cLib_addCalc(&s_bd_crouch, crouch ? 1.0f : 0.0f, 0.4f, 0.15f, 0.01f);
  const f32 max_speed = a->mMaxSpeed > 1.0f ? a->mMaxSpeed : 1.0f;
  const f32 v = std::min(1.0f, std::fabs(a->mNormalSpeed) / max_speed);
  s_bd_bob += 0.06f + 0.10f * v;
  // (ATNJLLAND: 6 frames, crouched 1 .. up 6)
  f32 f = 3.5f + 2.5f * std::sin(s_bd_bob);
  if (air) {
    f = 5.5f;
  }
  f = f + (1.0f - f) * s_bd_crouch;
  if (s_bd_land > 0) {  // down to the crouch and back up over 10 frames
    const f32 t = static_cast<f32>(s_bd_land) / 10.0f;
    f = f + (1.0f - f) * std::sin(t * 3.1415926f);
    --s_bd_land;
  }
  b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setRate(0.0f);
  b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setFrame(f);
  b->mFrameCtrlUpper[daPy_lk_c::UPPER_MOVE0_e].setFrame(f);
  if (J3DAnmTransform* t =
          b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].getAnmTransform()) {
    t->setFrame(f);
  }
  if (J3DAnmTransform* t =
          b->mAnmRatioUpper[daPy_lk_c::UPPER_MOVE0_e].getAnmTransform()) {
    t->setFrame(f);
  }
  return true;
}

// setWorldMatrix (via ZmMagneConcat): drawn as TP draws TP Link on the leaf
// (setMatrix: 13 up while riding, TP Link's shape_angle x / z - the slope pitch
// and the lean into turns)
void ZmBoardConcat(daPy_lk_c* b) {
  if (b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e ||
      !ZmBoardProc(s_bd_last_proc)) {
    return;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  if (a->checkBoardRide()) {
    mDoMtx_stack_c::transM(0.0f, 13.0f, 0.0f);
  }
  b->shape_angle.x = a->shape_angle.x;
  b->shape_angle.z = a->shape_angle.z;
}

// TP's board procs run Link and voice him through TP's own calls
// (setSwordVoiceSe / voiceStart, inlined, ending in
// Z2Creature::startCreatureVoice - sumo.cc's hook): while he rides, WW
// Link's own voice plays instead (user: he had TP Link's voice on board
// swings). WW numbers as his own sword/jump/damage: 0 cut, 1 big swing / spin,
// 7 jump, 2 small damage, 3 big damage.
bool ZmBoardTpVoice(u32 tp_voice) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (a == nullptr || b == nullptr || !ZmBoardProc(a->mProcID)) {
    return false;
  }
  int v;
  switch (tp_voice) {
    case ::Z2SE_AL_V_ATTACK_S:
    case ::Z2SE_AL_V_ATTACK_S_FREE:
    case ::Z2SE_AL_V_ATTACK_M:
    case ::Z2SE_AL_V_ATTACK_M_FREE:
    case ::Z2SE_AL_V_TAME: v = 0; break;
    case ::Z2SE_AL_V_ATTACK_L:
    case ::Z2SE_AL_V_ATTACK_L_FREE:
    case ::Z2SE_AL_V_ATTACK_RUN:
    case ::Z2SE_AL_V_ATTACK_RUN_FREE:
    case ::Z2SE_AL_V_KAITEN:
    case ::Z2SE_AL_V_KAITEN_FREE:
    case ::Z2SE_AL_V_KAITENGIRI_L: v = 1; break;
    case ::Z2SE_AL_V_JUMP_S:
    case ::Z2SE_AL_V_JUMP_L: v = 7; break;
    case ::Z2SE_AL_V_DAMAGE_S:
    case ::Z2SE_AL_V_LANDING_FAIL:
    case ::Z2SE_AL_V_LANDING_FAIL_2: v = 2; break;
    case ::Z2SE_AL_V_DAMAGE_L:
    case ::Z2SE_AL_V_FALL: v = 3; break;
    default: return false;
  }
  // (mashing B: TP restarts its cut inside PROC_BOARD_CUT and voices each swing
  // - his swing restarts with it)
  if (a->mProcID == ::daAlink_c::PROC_BOARD_CUT && v <= 1) {
    s_bd_reswing = true;
  }
  b->voiceStart(static_cast<u32>(v));
  ::zm::Dev("board: TP voice {:#x} -> WW voice {}", tp_voice, v);
  return true;
}

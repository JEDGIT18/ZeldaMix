// TP's monkey chain (d_a_obj_sw type 8, Forest Temple room 12: the eight
// rescued monkeys hang from the ceiling as a swinging chain over the gap before
// the boss door). When the bottom monkey's eyes come within 250 of the player's
// left hand (TP Link's mLeftHandPos - mirrored from his WW hand), the chain
// starts a potential event: TP Link plays it (demo 19 PROC_MONKEY_MOVE: hung
// from the monkey's hands, placed there every frame by setPlayerPosAndAngle,
// tilted by the swing; A = demo 24, TP's auto jump off). The other Obj_sw types
// are the ropes the monkeys cross (rooms 0 / 2; the bridge is Obj_brg) -
// nothing of the player's.
// Included in player_tu.cpp inside namespace ww.
#include "d/actor/d_a_obj_sw.h"

// ZM_DEV_MONKEYCHAIN=1 (Forest Temple D_MN05 room 12): the chain already built,
// as TP's own create does when its switch is on (all eight monkeys rescued in a
// real save): TP's sc_action "built" branch.
void WwLabMonkey(::daAlink_c* alink) {
  static const bool kDevMonkeyChainOn = [] {
    const char* v = std::getenv("ZM_DEV_MONKEYCHAIN");
    return v && (*v == '1' || *v == '2');
  }();
  if (!kDevMonkeyChainOn) {
    return;
  }
  static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
  static int s_wait = 0;
  static fpc_ProcID s_sw = fpcM_ERROR_PROCESS_ID_e;
  if (s_done == fopAcM_GetID(alink)) {
    // dev: the chain, its end and his left hand (TP: caught within 250, height
    // x 0.4)
    {
      obj_sw_class* c =
          reinterpret_cast<obj_sw_class*>(::fopAcM_SearchByID(s_sw));
      static int t = 0;
      if (c != nullptr && (t++ % 15) == 0) {
        const cXyz h = alink->getLeftHandPos();
        cXyz d = c->actor.eyePos - h;
        d.y *= 0.4f;
        ::zm::Dev(
            "monkey: demo {} amp {:.0f} end ({:.0f}, {:.0f}, {:.0f}) hand ({:.0f}, {:.0f}, {:.0f}) d {:.0f} link ({:.0f}, {:.0f}, {:.0f})",
            static_cast<int>(c->mDemoMode), c->field_0x588, c->actor.eyePos.x,
            c->actor.eyePos.y, c->actor.eyePos.z, h.x, h.y, h.z, d.abs(),
            alink->current.pos.x, alink->current.pos.y, alink->current.pos.z);
      }
      // ZM_DEV_MONKEYCHAIN=2: the chain catches him at its next swing toward
      // him wherever he stands (TP's sc_move grab, minus the bottom monkey's
      // reach animation) - tests the hang without the jump
      static const bool kAuto = std::getenv("ZM_DEV_MONKEYCHAIN")[0] == '2';
      static f32 s_last_d = 1.0e9f;
      static bool s_caught = false;  // (once: then he jumps off and stays off)
      if (kAuto && !s_caught && c != nullptr && c->mDemoMode == 0 &&
          c->field_0x57a[2] == 0 && c->field_0x584 > 500.0f) {
        const f32 dd = c->actor.eyePos.abs(alink->current.pos);
        // nearest point of this swing just passed
        if (dd > s_last_d && dd < 1200.0f) {
          c->mDemoMode = 1;
          // (TP's anm_init(&sc[7], 13, 2, 0, 1): the bottom monkey's
          // catch-and-hold; without it it kept clapping in its idle)
          obj_sc_s& m = c->field_0x5a8[7];
          m.mpModelMorf->setAnm(reinterpret_cast<J3DAnmTransform*>(
                                    ::dComIfG_getObjectRes("Npc_ksw", 13)),
                                0, 2.0f, 1.0f, 0.0f, -1.0f, nullptr);
          m.field_0x3c = 13;
          c->field_0x580 = -0x1E9B;
          c->field_0x588 = 1400.0f;
          c->field_0x594 = 0;
          c->field_0x590 = 0.0f;
          ::zm::Dev("lab: monkey chain catches him (end {:.0f} away)", dd);
          s_caught = true;
        }
        s_last_d = dd;
      }
    }
    return;
  }
  if (++s_wait < 20) {
    return;
  }
  obj_sw_class* sw = reinterpret_cast<obj_sw_class*>(::fopAcIt_Judge(
      [](void* ac, void*) -> void* {
        fopAc_ac_c* a = reinterpret_cast<fopAc_ac_c*>(ac);
        return (fopAcM_GetName(a) == ::fpcNm_OBJ_SW_e &&
                (reinterpret_cast<obj_sw_class*>(a))->field_0x570 == 8)
                   ? ac
                   : nullptr;
      },
      nullptr));
  if (sw == nullptr) {
    return;
  }
  s_done = fopAcM_GetID(alink);
  s_sw = fopAcM_GetID(&sw->actor);
  if (sw->field_0x576 == 0) {
    sw->actor.eyePos = sw->actor.home.pos;
    sw->field_0x576 = 2;
    sw->field_0x57a[1] = 120;
    for (int i = 0; i < 8; ++i) {
      sw->field_0x5a8[i].field_0x0 = 10;
      sw->field_0x5a8[i].field_0x28.x = -0x8000;
    }
  }
  ::zm::Dev("lab: monkey chain built (pos {:.0f}, {:.0f}, {:.0f} yaw {:#x})",
            sw->actor.current.pos.x, sw->actor.current.pos.y,
            sw->actor.current.pos.z,
            static_cast<u16>(sw->actor.current.angle.y));
}

// WW Link in TP's monkey hang (event puppet, ww_puppet.inc): TP Link hangs from
// the bottom monkey's hands (PROC_MONKEY_MOVE: ANM_ROPE_SWING held, tilted by
// the swing). WW Link: his rope hang (WW's grappling-hook catch pose, both
// hands up together on the rope), his hands in the monkey's (its hand_L /
// hand_R joints, which close together in its catch-and-hold animation), tilted
// as TP tilts TP Link.
//
// MONKEY=anm,frame,tilt (ZM_DEV_MONKEY_FILE tuning)
int g_zm_monkey_anm = daPy_lk_c::ANM_ROPECATCH;
f32 g_zm_monkey_frame = -1.0f;  // (-1: the last frame)
f32 g_zm_monkey_tilt = 1.0f;    // (scales TP Link's tilt)
// GRIP=x,y,z: world offset of his hands from the monkey's (tuning)
cXyz g_zm_monkey_grip(0.0f, 0.0f, 0.0f);

// Reads the MONKEY= and GRIP= lines of the ZM_DEV_MONKEY_FILE tuning file into
// the globals above, on every 30th call.
void ZmMonkeyTune() {
  static const char* s_file = std::getenv("ZM_DEV_MONKEY_FILE");
  static int s_tick = 0;
  if (s_file == nullptr || (s_tick++ % 30) != 0) {
    return;
  }
  if (FILE* f = std::fopen(s_file, "r")) {
    char line[160];
    while (std::fgets(line, sizeof(line), f)) {
      int a;
      f32 fr, t;
      f32 gx, gy, gz;
      if (std::sscanf(line, "GRIP=%f,%f,%f", &gx, &gy, &gz) == 3) {
        g_zm_monkey_grip.set(gx, gy, gz);
      }
      if (std::sscanf(line, "MONKEY=%i,%f,%f", &a, &fr, &t) == 3) {
        g_zm_monkey_anm = a;
        g_zm_monkey_frame = fr;
        g_zm_monkey_tilt = t;
      }
    }
    std::fclose(f);
  }
}

// this event hung him from the chain (TP's jump off follows in the same event)
bool g_zm_monkey_hung = false;

// procZmPuppet: his hang pose while TP Link hangs from the monkey. False: not
// hanging.
bool ZmPuppetMonkey(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  bool& s_hung = g_zm_monkey_hung;
  if (tp_proc == ::daAlink_c::PROC_AUTO_JUMP && s_hung) {
    // A: TP's jump off (demo 24 -> procAutoJumpInit) - WW's jump
    // (procAutoJump_init's jmpst)
    b->m34C2 = 0;
    if (puppet_anm != daPy_lk_c::ANM_JMPST) {
      b->setSingleMoveAnime(
          daPy_lk_c::ANM_JMPST, b->m_HIO->mAutoJump.m.field_0x20,
          b->m_HIO->mAutoJump.m.field_0x2C, b->m_HIO->mAutoJump.m.field_0x2,
          b->m_HIO->mAutoJump.m.field_0x30);
      puppet_anm = daPy_lk_c::ANM_JMPST;
      ::zm::Dev("event: WW jump off the monkey chain");
    }
    return true;
  }
  s_hung = tp_proc == ::daAlink_c::PROC_MONKEY_MOVE;
  if (!s_hung) {
    return false;
  }
  ZmMonkeyTune();
  b->m34C2 = 0;
  if (puppet_anm != g_zm_monkey_anm) {
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(g_zm_monkey_anm),
                          0.0f, 0.0f, -1, 5.0f);
    puppet_anm = g_zm_monkey_anm;
    ::zm::Dev("event: WW monkey hang (anm {:#x})", g_zm_monkey_anm);
  }
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  const f32 end = static_cast<f32>(fc.getEnd());
  fc.setFrame(g_zm_monkey_frame < 0.0f || g_zm_monkey_frame > end - 1.0f
                  ? end - 1.0f
                  : g_zm_monkey_frame);
  fc.setRate(0.0f);
  return true;
}

// The bottom monkey's grip: the midpoint of its hand joints (its model as its
// execute posed it this frame: Obj_sw runs before Link - list 4 before 5).
// False: no chain.
bool ZmMonkeyGrip(cXyz* out) {
  static fpc_ProcID s_id = fpcM_ERROR_PROCESS_ID_e;
  obj_sw_class* sw = reinterpret_cast<obj_sw_class*>(::fopAcM_SearchByID(s_id));
  if (sw == nullptr) {
    sw = reinterpret_cast<obj_sw_class*>(::fopAcIt_Judge(
        [](void* ac, void*) -> void* {
          fopAc_ac_c* a = reinterpret_cast<fopAc_ac_c*>(ac);
          return (fopAcM_GetName(a) == ::fpcNm_OBJ_SW_e &&
                  (reinterpret_cast<obj_sw_class*>(a))->field_0x570 == 8)
                     ? ac
                     : nullptr;
        },
        nullptr));
    if (sw == nullptr) {
      return false;
    }
    s_id = fopAcM_GetID(&sw->actor);
  }
  obj_sc_s& m = sw->field_0x5a8[7];
  if (m.mpModelMorf == nullptr || m.mpModelMorf->getModel() == nullptr) {
    return false;
  }
  J3DModel* model = m.mpModelMorf->getModel();
  J3DModelData* data = model->getModelData();
  static int s_hand[2] = {-1, -1};
  static bool s_found = false;
  if (!s_found) {
    s_found = true;
    int n = 0;
    for (u16 j = 0; j < data->getJointNum(); ++j) {
      const char* nm = data->getJointName()->getName(j);
      if (nm != nullptr && n < 2) {
        std::string l(nm);
        for (char& c : l) {
          c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (l.find("hand") != std::string::npos) {
          s_hand[n++] = j;
        }
      }
    }
    ::zm::Dev("monkey chain: grip joints {} {} (hand_L / hand_R)", s_hand[0],
              s_hand[1]);
  }
  if (s_hand[0] < 0) {
    return false;
  }
  MtxP a = model->getAnmMtx(static_cast<u16>(s_hand[0]));
  MtxP b = model->getAnmMtx(static_cast<u16>(s_hand[s_hand[1] >= 0 ? 1 : 0]));
  out->set((a[0][3] + b[0][3]) * 0.5f + g_zm_monkey_grip.x,
           (a[1][3] + b[1][3]) * 0.5f + g_zm_monkey_grip.y,
           (a[2][3] + b[2][3]) * 0.5f + g_zm_monkey_grip.z);
  return true;
}

// ZmPuppetFrame: where he is drawn while TP Link hangs from the monkey - his
// hands (wrists' midpoint, as posed last frame) in the monkey's, his body
// tilted as TP Link's (shape_angle.x: TP's swing / 2).
void ZmPuppetMonkeyPlace(daPy_lk_c* b, ::daAlink_c* tp, cXyz* pos, s16 yaw) {
  static bool s_tilted = false;
  if (tp->mProcID != ::daAlink_c::PROC_MONKEY_MOVE) {
    if (s_tilted) {
      b->shape_angle.x = b->current.angle.x = 0;
      s_tilted = false;
    }
    return;
  }
  s_tilted = true;
  const s16 tilt =
      static_cast<s16>(static_cast<f32>(tp->shape_angle.x) * g_zm_monkey_tilt);
  b->shape_angle.x = tilt;
  // his hands in his model's frame (last frame's pose: the hang is held still)
  MtxP base = b->mpCLModel->getBaseTRMtx();
  MtxP lh = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
  MtxP rh = b->mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
  const cXyz hw((lh[0][3] + rh[0][3]) * 0.5f, (lh[1][3] + rh[1][3]) * 0.5f,
                (lh[2][3] + rh[2][3]) * 0.5f);
  Mtx inv;
  cMtx_inverse(base, inv);
  cXyz local;
  cMtx_multVec(inv, &hw, &local);
  // the same hands placed with this frame's facing and tilt (setWorldMatrix:
  // translate, then ZXY)
  mDoMtx_stack_c::ZXYrotS(tilt, yaw, 0);
  cXyz turned;
  mDoMtx_stack_c::multVec(&local, &turned);
  cXyz tp_hands = (tp->mLeftHandPos + tp->mRightHandPos) * 0.5f;
  cXyz grip;
  // (TP Link's own sit at the chain's end, ~20 below its hands)
  if (ZmMonkeyGrip(&grip)) {
    tp_hands = grip;
  }
  *pos = tp_hands - turned;
  // dev (lab ZM_DEV_MONKEYCHAIN): where he hangs, every other frame
  // (_cache/objsw_test.sh times its A by it)
  static const bool kDevMonkeyChainOn =
      std::getenv("ZM_DEV_MONKEYCHAIN") != nullptr;
  static int t = 0;
  if (kDevMonkeyChainOn && (t++ % 2) == 0) {
    ::zm::Dev(
        "monkey hang: tp pos ({:.0f}, {:.0f}, {:.0f}) grip ({:.0f}, {:.0f}, {:.0f}) tilt {:#x} -> ww pos ({:.0f}, {:.0f}, {:.0f})",
        tp->current.pos.x, tp->current.pos.y, tp->current.pos.z, tp_hands.x,
        tp_hands.y, tp_hands.z, static_cast<u16>(tilt), pos->x, pos->y, pos->z);
  }
}

// Each frame his own code runs (ww_body.inc, before his execute): still TP's
// event stand-in (proc 0xED) after the event ended - WW leaves it through
// endDemoMode only when he had a WW demo type and stands on ground; TP's
// potential events (the monkey chain) give him none, and its jump off ends in
// the air - he stayed the stand-in, frozen. He goes on from TP Link's last
// move: waiting on the ground, else falling with TP Link's speed.
void ZmPuppetLeave(daPy_lk_c* b) {
  // (WW's last blow on Ganondorf: ww_cs_duel.inc)
  if (b->mCurProc == daPy_lk_c::daPyProc_DEMO_LAST_COMBO_e) {
    b->procWait_init();
  }
  if (b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return;
  }
  // (a later event's TP auto jump - a void out's - is no jump off the chain)
  g_zm_monkey_hung = false;
  b->shape_angle.x = b->current.angle.x = 0;
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (b->mAcch.ChkGroundHit() || tp == nullptr) {
    b->procWait_init();
    ::zm::Dev("event over: WW Link waits");
    return;
  }
  // (knocked off Epona: WW large damage at TP's knock, ww_horse_story.inc)
  if (ZmHstoryLeaveLarge(b)) {
    return;
  }
  b->current.angle.y = tp->current.angle.y;
  b->procFall_init(0, 5.0f);
  b->mNormalSpeed = tp->speedF;
  b->speed.y = tp->speed.y;
  ::zm::Dev("event over: WW Link falls (speed {:.1f}, {:.1f})", tp->speedF,
            tp->speed.y);
}

// WW's void out (checkFallCode -> dStage_restartRoom, a handoff): TP's restart,
// started here. Handed to TP Link falling in the pit, TP's own restart never
// came: WW's startRestartRoom had taken the compulsory event
// (dComIfGp_event_compulsory in Link's name) before its dStage_restartRoom
// stub, so TP's restart couldn't order one, and the event no one ran kept the
// screen black. TP's rule for a void (checkRestartRoom: ground code 4 / no
// ground -> startRestartRoom: 1 heart, back at the room's restart point)
// applied at once. Its damage is TP's (1 heart, applied at the room's start;
// WW's own quarter heart is gone - port rule "restart damage tp"). Low on
// hearts TP's restart kills him instead (checkRestartDead: PROC_DEAD, game
// over): then no handoff this frame - TP's execute run now, before the death
// event starts (isOrderOK), ended its special demo (setDemoData -> endDemoMode)
// and turned the death into a fall (checkAutoJumpAction): black screen. The
// event takes him next frame. False: it killed him.
bool zm_tp_void_out() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return true;
  }
  // (WW's own startRestartRoom already ordered the compulsory event in Link's
  // name - TP's order then failed and nothing ran it: TP's restart goes on in
  // that event)
  const int r = a->startRestartRoom(5, 0xC9, 4, TRUE);
  const bool dead = a->mProcID == ::daAlink_c::PROC_DEAD;
  ::zm::Dev("void out: TP restart room {} ({}){}",
            static_cast<int>(::dComIfGs_getRestartRoomNo()), r,
            dead ? " - dead (game over)" : "");
  return !dead;
}

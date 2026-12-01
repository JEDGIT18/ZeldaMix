// TP's story cannons as WW Link (Fyer's cannon house at Lake Hylia, the Sky
// Cannon). TP runs them as events (d_a_obj_tobyhouse.cpp, d_a_obj_scannon.cpp):
// TP Link is placed in or hidden inside the cannon (onPlayerNoDraw), the cannon
// fires and the event changes the scene. WW Link is TP's event puppet
// (event_puppet.inc) there. Included in player_unit.cc inside namespace ww,
// after event_puppet.inc.

// Lab: ZM_DEV_CANNON=desert|rakka - Fyer's cannon fires (TP: his message flow
// sets one-zone switch 6 to the desert, 5 to the lake's top, after he is paid;
// daObjTobyHouse_c::actionWait then orders the event)
// ZM_DEV_STORY=lakebed|skywarp|skycannon - the story so far for these rides
// (the lab boots an empty save: Lake Hylia in twilight, no Fyer): Faron / Eldin
// / Lanayru twilights cleared, Lakebed Temple cleared (0x0904: Lake Hylia layer
// 2), + Sky Cannon warped to the lake (0x3120: layer 1), + repaired (0x3B08:
// layer 3); then the stage is entered again so its layer and actors follow
// (d_com_inf_game.cpp getLayerNo_common_common) ZM_DEV_STORY=eldin - Faron and
// Eldin twilights cleared only: Death Mountain's trail Gorons (F_SP110) as
// before Goron Mines (they roll at Link; the stone ones launch him:
// procZmRollJump below)
void WwLabStory() {
  static const char* s_story = std::getenv("ZM_DEV_STORY");
  static bool s_done = false;
  if (!s_story || s_done) {
    return;
  }
  s_done = true;
  // eldin: Faron and Eldin twilights only (Death Mountain's Gorons)
  const bool eldin = std::strcmp(s_story, "eldin") == 0;
  for (int lv = 0; lv < (eldin ? 2 : 3); ++lv) {
    ::dComIfGs_onDarkClearLV(lv);
  }
  if (!eldin) {
    ::dComIfGs_onEventBit(0x0904);  // Lakebed Temple cleared
  }
  if (std::strcmp(s_story, "skywarp") == 0 ||
      std::strcmp(s_story, "skycannon") == 0) {
    ::dComIfGs_onEventBit(0x3120);  // Sky Cannon warped to Lake Hylia
    // Auru's note handed to Fyer (his type 3 at the cannon)
    ::dComIfGs_onEventBit(::dSv_event_flag_c::saveBitLabels[0x136]);
    // warped the Sky Cannon (Fyer's flag)
    ::dComIfGs_onEventBit(::dSv_event_flag_c::saveBitLabels[0x190]);
  }
  // Sky Cannon repaired
  if (std::strcmp(s_story, "skycannon") == 0) {
    ::dComIfGs_onEventBit(0x3B08);
  }
  const char* stage = ::dComIfGp_getStartStageName();
  ::dComIfGp_setNextStage(stage, ::dComIfGs_getStartPoint(),
                          ::dComIfGp_roomControl_getStayNo(), -1);
  ::zm::Dev("lab story: {} - flags set, {} entered again", s_story, stage);
}

// Lab, once a frame from WwLabSetup: ZM_DEV_STORY and ZM_DEV_CANNON (above),
// and ZM_DEV_AIMAT (below). Nothing runs without them.
void WwLabCannon(::daAlink_c* alink) {
  WwLabStory();
  // ZM_DEV_AIMAT=x,y,z: while he aims his hookshot it points there (Sky Cannon
  // target: the hookshot surface inside its barrel, -102070,-17836,54055; aim
  // from -102070,-18470,53391)
  if (static const char* s_aim = std::getenv("ZM_DEV_AIMAT"); s_aim) {
    cXyz t;
    daPy_lk_c* b = daPy_getPlayerLinkActorClass();
    if (b && std::sscanf(s_aim, "%f,%f,%f", &t.x, &t.y, &t.z) == 3 &&
        b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e) {
      const cXyz d = t - b->current.pos;
      const f32 up = d.y - 51.4f - 41.1f;  // (from about his eyes)
      b->shape_angle.y = b->current.angle.y = cM_atan2s(d.x, d.z);
      b->mBodyAngle.x =
          static_cast<s16>(-cM_atan2s(up, std::sqrt(d.x * d.x + d.z * d.z)));
      // (ZmCalcSubjectAngle keeps its own pitch)
      g_zm_aim_pitch_set = b->mBodyAngle.x;
    } else {
      g_zm_aim_pitch_set = 0x7FFF;
    }
  }
  static const char* s_on = std::getenv("ZM_DEV_CANNON");
  if (!s_on) {
    return;
  }
  static const fpc_ProcID kFirst = fopAcM_GetID(alink);
  // (after the stage is entered again)
  if (std::getenv("ZM_DEV_STORY") && fopAcM_GetID(alink) == kFirst) {
    return;
  }
  static int s_wait = 0;
  static bool s_done = false;
  // ZM_DEV_CANNON=fyer3|fyer4: put in front of Fyer of that type (3: at the
  // warped cannon, talk = the repair; 4: at the repaired one), 10 s in (after
  // the arrival events)
  if (s_done || ++s_wait < (s_on[0] == 'f' ? 300 : 60)) {
    return;
  }
  s_done = true;
  if (s_on[0] == 'f') {
    struct F {
      int type;
      fopAc_ac_c* a;
    } f{std::atoi(s_on + 4), nullptr};
    ::fopAcIt_Judge(
        [](void* ac, void* d) -> void* {
          F* f = reinterpret_cast<F*>(d);
          fopAc_ac_c* a = reinterpret_cast<fopAc_ac_c*>(ac);
          if (fopAcM_GetName(a) == ::fpcNm_NPC_TOBY_e &&
              static_cast<int>(fopAcM_GetParam(a) & 0xFF) == f->type) {
            f->a = a;
          }
          return nullptr;
        },
        &f);
    daPy_lk_c* b = daPy_getPlayerLinkActorClass();
    if (f.a != nullptr && b != nullptr) {
      const s16 ang = f.a->shape_angle.y;
      cXyz p(f.a->current.pos.x + 140.0f * cM_ssin(ang),
             f.a->current.pos.y + 20.0f,
             f.a->current.pos.z + 140.0f * cM_scos(ang));
      b->current.pos = b->old.pos = p;
      alink->current.pos = alink->old.pos = p;
      b->shape_angle.y = b->current.angle.y = static_cast<s16>(ang + 0x8000);
      ::zm::Dev(
          "lab cannon: in front of Fyer type {} at ({:.0f}, {:.0f}, {:.0f})",
          f.type, f.a->current.pos.x, f.a->current.pos.y, f.a->current.pos.z);
    } else {
      ::zm::Dev("lab cannon: no Fyer of type {}", f.type);
    }
    return;
  }
  if (std::strcmp(s_on, "desert") == 0 || std::strcmp(s_on, "rakka") == 0) {
    const int sw = s_on[0] == 'd' ? 6 : 5;
    ::dComIfGs_onOneZoneSwitch(sw, -1);
    ::zm::Dev("lab cannon: one-zone switch {} on (Fyer's cannon to the {})", sw,
              s_on);
  }
}

// TP's Clawshot stuck in a moving BG actor's surface marks that actor
// hook-carried (d_a_alink_hook.inc: fopAcM_setHookCarryNow on
// dComIfG_Bgsp().GetActorPointer when ChkMoveBG_NoDABg) and lets go when the
// Clawshot does (cancelHookshotCarry: out of the hookshot fly / hookshot
// poses). The Sky Cannon (daSCannon_c::exeModeWait, d_a_obj_scannon_ten.cpp)
// fires on it: hook-carried while status1 0x10 (the fly, which WW's
// procHookshotFly_init sets too). Port rule "hook bg carry" (d_a_hookshot.cpp).
namespace {
// The moving BG actor his hookshot made hook-carried (fpcM_ERROR_PROCESS_ID_e:
// none).
fpc_ProcID s_hook_bg_carry = fpcM_ERROR_PROCESS_ID_e;
}  // namespace

// His hookshot stuck in `poly`: the moving BG actor it belongs to is
// hook-carried (nothing for other BG).
void ZmHookBgCarry(const cBgS_PolyInfo& poly) {
  if (!::dComIfG_Bgsp().ChkMoveBG_NoDABg(poly)) {
    return;
  }
  fopAc_ac_c* a = ::dComIfG_Bgsp().GetActorPointer(poly);
  if (a == nullptr) {
    return;
  }
  ::fopAcM_OnStatus(a, ::fopAcStts_HOOK_CARRY_NOW_e);
  s_hook_bg_carry = fopAcM_GetID(a);
  ::zm::Dev("hookshot: stuck in moving BG of profile {:#x} (hook carried)",
            static_cast<int>(fopAcM_GetName(a)));
}

// Each frame (his own and TP's events): TP lets go once its Clawshot is no
// longer pulling or holding him; in a TP event TP Link isn't flying any more
// (the Sky Cannon's LINK_IN waits for it to let go) The Sky Cannon
// (Obj_SCannon) fires its event (SKY_CANNON_FIRE_FIRST) the moment the hookshot
// sticks in its barrel; TP Link isn't one of its staff and flies on in his
// Clawshot fly; the LINK_IN cut waits for the hook carry to end - TP cancels it
// as Link leaves PROC_HOOKSHOT_FLY (d_a_alink.cpp:15084), i.e. when he arrives
// inside - then hides him there. WW Link (DECISIONS D8: seen flying in like TP
// Link): his own fly keeps running through that event (WwBodyOwnEvent, not
// the event hand-off), and the carry ends when his fly does.
bool ZmCannonHookFly(daPy_lk_c* b) {
  if (s_hook_bg_carry == fpcM_ERROR_PROCESS_ID_e || b == nullptr ||
      b->mCurProc != daPy_lk_c::daPyProc_HOOKSHOT_FLY_e) {
    return false;
  }
  fopAc_ac_c* a = ::fopAcM_SearchByID(s_hook_bg_carry);
  return a != nullptr && fopAcM_GetName(a) == ::fpcNm_Obj_SCannon_e;
}

// After his execute (`puppet` false) and in each TP event frame he stands in
// for (`puppet` true): the hook carry ends once his hookshot no longer holds
// him (the Sky Cannon: once his fly ends); in a TP event it ends at once.
void ZmHookBgCarryFrame(daPy_lk_c* b, bool puppet) {
  if (s_hook_bg_carry == fpcM_ERROR_PROCESS_ID_e) {
    return;
  }
  bool keep = false;
  fopAc_ac_c* carried = ::fopAcM_SearchByID(s_hook_bg_carry);
  if (carried != nullptr && fopAcM_GetName(carried) == ::fpcNm_Obj_SCannon_e) {
    // (TP: until his fly ends)
    keep = !puppet && b != nullptr &&
           b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e;
  } else if (!puppet && b != nullptr) {
    daHookshot_c* hs =
        static_cast<daHookshot_c*>(b->mActorKeepEquip.getActor());
    keep = b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e ||
           b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e ||
           b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e ||
           (hs != nullptr && hs->checkPull());
  }
  if (keep) {
    return;
  }
  if (fopAc_ac_c* a = ::fopAcM_SearchByID(s_hook_bg_carry)) {
    ::fopAcM_OffStatus(a, ::fopAcStts_HOOK_CARRY_NOW_e);
  }
  ::zm::Dev("hookshot: lets go of the moving BG ({})",
            puppet ? "TP event" : "hookshot done");
  s_hook_bg_carry = fpcM_ERROR_PROCESS_ID_e;
}

// Each frame of a TP event he stands in for (dev trace): the event's name and
// whether TP hides Link
void ZmCannonEventTrace(::daAlink_c* tp) {
  static std::string s_last;
  static int s_hidden = -1;
  const char* name = ::dComIfGp_getEventManager().getRunEventName();
  const int hidden =
      tp->checkNoResetFlg0(::daPy_py_c::FLG0_PLAYER_NO_DRAW) ? 1 : 0;
  if ((name && s_last != name) || hidden != s_hidden) {
    ::zm::Dev(
        "event run: {} | TP Link hidden {} proc {:#x} pos ({:.0f}, {:.0f}, {:.0f})",
        name ? name : "?", hidden, static_cast<int>(tp->mProcID),
        tp->current.pos.x, tp->current.pos.y, tp->current.pos.z);
    s_last = name ? name : "";
    s_hidden = hidden;
  }
}

// TP's Goron launch (Death Mountain, Kakariko: daObj_GrA_c soldier,
// d_a_obj_gra2_soldier.inc): a Goron he stands on (its ride callback: TP Link
// riding) trembles 90 frames, then calls daPy_py_c::setRollJump(speedH, speedV,
// Link's facing) - TP Link (checkNextAction: ERFLG0_UNK_100, on the ground)
// goes procRollJumpInit: ANM_ROLL_JUMP, speed H / V, TP's gravity (-3.4), a
// forward somersault (shape_angle.x += 12287 a frame) while rising, the stick
// adding up to 10 forward (accel 1), then procFallInit(3) once speed.y < 0. WW
// look (user rule): WW's own launched-in-the-air spin, the Boko Baba bud launch
// (d_a_player_vomit.inc procVomitJump: ANM_VOMITJMP, shape_angle.x somersault,
// WW voice 0, JA_SE_LK_JUMP_FLOWER_OUT each turn), on TP's speeds and rules.
namespace {
struct ZmRollJump {
  bool req = false;  // TP's setRollJump this frame
  f32 h = 0.0f, v = 0.0f;
  s16 angle = 0;
  f32 base = 0.0f;  // TP field_0x3478: the launch's forward speed
  f32 add = 0.0f;   // TP field_0x347c: the stick's
  // in WW's fall after the launch: TP's fall speed (ZmRollJumpPre)
  bool falling = false;
};
// His launch: its request, then its flight.
ZmRollJump s_rj;
constexpr f32 kTpRollGravity = -3.4f;   // daAlinkHIO_autoJump_c0::m.mGravity
constexpr s16 kTpRollSpin = 12287;      // mSpinJumpRotateSpeed
constexpr f32 kTpRollAddSpeed = 10.0f;  // mSpinJumpAddSpeed
constexpr f32 kTpRollAccel = 1.0f;      // mSpinJumpAccel
}  // namespace

// TP's setRollJump while he plays (goron_launch.cc): the launch's forward and
// up speeds and its facing, started at his next ZmRollJumpPre if he stands on
// the ground then (else dropped).
void ZmRollJumpRequest(f32 h, f32 v, s16 angle) {
  s_rj.req = true;
  s_rj.h = h;
  s_rj.v = v;
  s_rj.angle = angle;
}

// TP's stone Goron ride (daAlink_c::checkGoronRide: ground poly in the moving
// BG of an Obj_grA)
fopAc_ac_c* ZmGoronUnder(daPy_lk_c* b) {
  if (!b->mAcch.ChkGroundHit() ||
      !::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_gnd) ||
      !::dComIfG_Bgsp().ChkMoveBG_NoDABg(b->mAcch.m_gnd)) {
    return nullptr;
  }
  fopAc_ac_c* a = ::dComIfG_Bgsp().GetActorPointer(b->mAcch.m_gnd);
  return (a != nullptr && fopAcM_GetName(a) == ::fpcNm_OBJ_GRA_e) ? a : nullptr;
}

// Before his frame: a launch asked for while he stands (TP: only on the ground,
// not as a wolf); TP's checkNextAction puts Link on a curled-up Goron into
// procGoronRideWait (from his free procs here)
void ZmRollJumpPre(daPy_lk_c* b) {
  if (b == nullptr) {
    return;
  }
  // TP's camera (d_camera.cpp: checkRollJump / checkGoronRideWait = TP Link's
  // proc) pulls back for these: mirrored while his procs run, cleared once he
  // is out of them
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass();
      a != nullptr &&
      (a->mProcID == ::daAlink_c::PROC_ROLL_JUMP ||
       a->mProcID == ::daAlink_c::PROC_GORON_RIDE_WAIT) &&
      b->mCurProc != daPy_lk_c::daPyProc_ZM_ROLL_JUMP_e &&
      b->mCurProc != daPy_lk_c::daPyProc_ZM_GORON_RIDE_e) {
    a->mProcID = ::daAlink_c::PROC_WAIT;
  }
  // TP procFall: cLib_chaseF(&mNormalSpeed, 0.0f, 0.1f) (WW's own fall keeps
  // it)
  if (s_rj.falling) {
    if (b->mCurProc == daPy_lk_c::daPyProc_FALL_e) {
      cLib_chaseF(&b->mNormalSpeed, 0.0f, 0.1f);
    } else {
      s_rj.falling = false;
    }
  }
  if (s_rj.req) {
    s_rj.req = false;
    if (b->mAcch.ChkGroundHit() &&
        !b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR)) {
      b->procZmRollJump_init();
      return;
    }
  }
  switch (b->mCurProc) {
    case daPy_lk_c::daPyProc_WAIT_e:
    case daPy_lk_c::daPyProc_FREE_WAIT_e:
    case daPy_lk_c::daPyProc_MOVE_e:
    case daPy_lk_c::daPyProc_ATN_MOVE_e:
    case daPy_lk_c::daPyProc_ATN_ACTOR_WAIT_e:
    case daPy_lk_c::daPyProc_ATN_ACTOR_MOVE_e:
    case daPy_lk_c::daPyProc_WAIT_TURN_e:
    case daPy_lk_c::daPyProc_MOVE_TURN_e:
    case daPy_lk_c::daPyProc_LAND_e:
      if (!dComIfGp_event_runCheck() && ZmGoronUnder(b) != nullptr) {
        b->procZmGoronRide_init();
      }
      break;
    default: break;
  }
}

// TP procGoronRideWaitInit / procGoronRideWait: Link is put on the Goron's
// middle, stands, and the stick only turns him
// (cLib_addCalcAngleS(shape_angle.y, stick, 2, 500, 100)); no walking or
// actions until the Goron launches him (or he isn't on it any more). WW look:
// wait, WW's turn-in-place (ANM_ROT) while turning.
BOOL daPy_lk_c::procZmGoronRide_init() {
  fopAc_ac_c* g = ZmGoronUnder(this);
  if (g == nullptr) {
    return FALSE;
  }
  commonProcInit(daPyProc_ZM_GORON_RIDE_e);
  mNormalSpeed = 0.0f;
  speedF = 0.0f;
  current.pos.x = g->current.pos.x;
  current.pos.z = g->current.pos.z;
  current.angle.y = shape_angle.y;
  setBlendMoveAnime(m_HIO->mBasic.m.field_0xC);
  mProcVar6.m3570 = 0;  // turning anim on
  ::zm::Dev("goron ride: on the stone Goron at ({:.0f}, {:.0f}, {:.0f})",
            g->current.pos.x, g->current.pos.y, g->current.pos.z);
  return TRUE;
}

// Each frame on the Goron: the stick only turns him; off it, his next mode.
BOOL daPy_lk_c::procZmGoronRide() {
  // TP's camera
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
    a->mProcID = ::daAlink_c::PROC_GORON_RIDE_WAIT;
  }
  mNormalSpeed = 0.0f;
  speedF = 0.0f;
  if (ZmGoronUnder(this) == nullptr) {
    return checkNextMode(0);
  }
  s16 turned = 0;
  if (mStickDistance > 0.05f) {
    turned = cLib_addCalcAngleS(&shape_angle.y, m34E8, 2, 500, 100);
  }
  current.angle.y = shape_angle.y;
  const bool turning = turned != 0;
  if (turning != (mProcVar6.m3570 != 0)) {
    mProcVar6.m3570 = turning;
    if (turning) {
      setSingleMoveAnime(ANM_ROT, m_HIO->mBasic.m.field_0x4, 0.0f, -1,
                         m_HIO->mBasic.m.field_0xC);
    } else {
      setBlendMoveAnime(m_HIO->mBasic.m.field_0xC);
    }
  }
  return TRUE;
}

// Starts the launch ZmRollJumpRequest asked for: WW's bud launch spin on
// TP's speeds and gravity.
BOOL daPy_lk_c::procZmRollJump_init() {
  commonProcInit(daPyProc_ZM_ROLL_JUMP_e);
  setSingleMoveAnime(ANM_VOMITJMP, 1.0f, 0.0f, -1, 3.0f);
  s_rj.base = s_rj.h;
  s_rj.add = 0.0f;
  mNormalSpeed = s_rj.h;
  speed.y = s_rj.v;
  shape_angle.y = current.angle.y = s_rj.angle;
  gravity = kTpRollGravity;
  mAcch.ClrGroundHit();
  shape_angle.x = 1;
  voiceStart(0);  // (WW procVomitJump_init)
  ::zm::Dev("roll jump: Goron launch H {:.1f} V {:.1f}", s_rj.h, s_rj.v);
  return TRUE;
}

// Each frame of the launch: the somersault while rising, the stick's forward
// speed added; landing, or WW's fall once he comes down.
BOOL daPy_lk_c::procZmRollJump() {
  // TP's camera
  if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
    a->mProcID = ::daAlink_c::PROC_ROLL_JUMP;
  }
  gravity = kTpRollGravity;
  if (mAcch.ChkGroundHit()) {
    shape_angle.x = 0;
    return changeLandProc(m_HIO->mAutoJump.m.field_0x24);
  }
  // TP: the fall from the top (procFallInit(3): forward speed eases off 0.1 a
  // frame)
  if (speed.y < 0.0f) {
    shape_angle.x = 0;
    s_rj.falling = true;
    return procFall_init(0, 4.0f);
  }
  const s16 old = shape_angle.x;
  shape_angle.x = static_cast<s16>(shape_angle.x + kTpRollSpin);
  if (old < 0 && shape_angle.x >= 0) {
    seStartOnlyReverb(JA_SE_LK_JUMP_FLOWER_OUT);
  }
  cLib_chaseF(&s_rj.add,
              mStickDistance *
                  cM_scos(static_cast<s16>(m34E8 - shape_angle.y)) *
                  kTpRollAddSpeed,
              kTpRollAccel);
  mNormalSpeed = s_rj.base + s_rj.add;
  return TRUE;
}

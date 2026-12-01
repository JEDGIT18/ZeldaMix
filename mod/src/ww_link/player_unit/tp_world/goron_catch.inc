// TP's Goron / goat catch for WW Link (user, 2026-10-18): TP's logic, WW's
// look. Included in player_unit.cc inside namespace ww, after call_grass.inc
// and before event_puppet.inc. Its lab and dev part at the end is in namespace
// zm (it leaves namespace ww and opens it again).
//
// TP (d_a_alink_grab.inc, d_a_obj_gra2_soldier.inc, d_a_npc_bou.cpp,
// d_a_cow.cpp, d_a_e_gob.cpp):
//  - a rolling Goron on Death Mountain's trail (daObj_GrA_c rollAttack: the
//    first one always, the others when Link wears the Iron Boots) calls
//    setGoronSideMove (mMode SMODE_GORON_THROW, the Goron in
//    mCargoCarryAcKeep); TP Link's checkNextAction (checkGroundSpecialMode)
//    turns that into procGoronMoveInit (PROC_GORON_MOVE): he faces the Goron
//    (setShapeAngleToAtnActor) and only side-steps (ANM_ATN_RIGHT standing,
//    ANM_COW_MOVE_LEFT_RIGHT at TP's lock-on side speeds), X/Y puts the Iron
//    Boots on (procBootsEquipInit), "Grab" (BUTTON_STATUS_UNK_145) shows while
//    the Goron offers carrying (its setCarryStatus: in front, within 800) and
//    A, held, catches it within 300 (getGoatCatchDistance2);
//  - Bo's runaway goat (d_a_npc_bou.cpp event cut 7: onGoatStopGame, mMode
//    SMODE_GOAT_STOP) works the same way through procGoatMoveInit
//    (PROC_GOAT_MOVE: "Grab" while the goat comes, A catches);
//  - Dangoro (E_GOB) and the cows (COW) are caught from TP's normal "Grab"
//    (attention CARRY on a checkGoatCatchActor actor, A within 300; A pressed
//    earlier is kept while held: FLG0_UNK_10000000);
//  - procGoatCatchInit / procGoatCatch (PROC_GOAT_CATCH): a compulsory event;
//    ANM_COW_CATCH_START, then ANM_COW_CATCH sliding back at 30 (x0.75 with the
//    boots) while A is held; a Goron without the Iron Boots wins (field_0x3198
//    counts, speed back to 30 -> setGoatStopGameFail: Link thrown,
//    procCoLargeDamageInit); else at speed 0 ANM_COW_PRESS, then the throw to
//    the stick's side (ANM_COW_THROW_LEFT / RIGHT: setCrazyThrowLeft / Right,
//    voice THROW_GORON) that turns him round; a Goron: ANM_WAIT_B for 30
//    frames, cancelGoronThrowEvent, procWaitInit.
// Here TP's own procs run Link for all of it (tp_player_hooks.cc handoff
// "goroncatch"; the goat's start is Bo's event: "event") and WW Link is drawn
// in TP Link's place (the event_puppet.inc puppet) with the WW pose picked for
// each TP pose (s_catch_poses, user to approve), side steps by TP's side speed.
// What starts it is his: the side move / goat game as soon as he stands free
// (TP: checkNextAction), and TP's "Grab" + A for Dangoro and the cows. Thrown
// (the Goron rolled into him, or won the catch): WW's own large damage at TP's
// speeds (throw_damage.inc), as for every other TP throw.

// throw_damage.inc
void ZmThrowDamageRequest(s16 angle, f32 h, f32 v, int damage, int any_time,
                          int kind);

namespace {
bool s_gc_shown = false;  // the puppet stood in for TP's catch procs last frame
int s_gc_tp_anm = -1;     // the TP animation shown
int s_gc_prev_proc = -1;  // TP Link's proc in the last puppet frame
// A pressed on "Grab" (TP FLG0_UNK_10000000): held, it catches when near
bool s_gc_latch = false;
bool s_gc_started = false;  // (lab ZM_DEV_BOOTSON: his first catch began)
// TP Link's root joint facing against his shape angle at rest (catch turn)
s16 s_gc_yaw_off = 0;
// GORONHOLD=up,fwd tuning line: the Goron's position over his hands' midpoint
f32 g_zm_gc_hold_up = 30.0f;
f32 g_zm_gc_hold_fwd = 0.0f;
// GOATHOLD=up tuning line: a goat / cow over his hands' midpoint
f32 g_zm_gc_animal_up = -10.0f;
// GOATDRAW=n tuning line (dev): 0 = the old ease back to TP's hold before the
// release
int g_zm_gc_goat_draw = 1;
// GOATFLY=n tuning line: TP flight frames the drawn goat takes to join TP's
int g_zm_gc_goat_fly_in = 8;

// dev: ZM_DEV_CATCHTRACE=1 - per-frame traces of TP's catch (input, attention,
// distances, camera, poses)
bool ZmGcTrace() {
  static const bool kDevCatchTraceOn =
      std::getenv("ZM_DEV_CATCHTRACE") != nullptr;
  return kDevCatchTraceOn;
}

// True for TP Link's catch procs (Goron side move, goat game, the catch).
bool ZmGcTpProc(int p) {
  return p == ::daAlink_c::PROC_GORON_MOVE ||
         p == ::daAlink_c::PROC_GOAT_CATCH || p == ::daAlink_c::PROC_GOAT_MOVE;
}

// The WW pose for each TP pose of the catch: TP's frames up to tp_end of its
// length map onto [from, to] of the WW animation's length (then held); loop:
// the WW animation plays at its own pace instead
// ("CATCHPOSE" tuning line swaps the WW ids)
struct ZmCatchPose {
  int tp;
  int ww;
  f32 from, to;
  bool loop;
  const char* what;
  f32 tp_end = 1.0f;
};
ZmCatchPose s_catch_poses[] = {
    {::daAlink_c::ANM_ATN_RIGHT, daPy_lk_c::ANM_ATNRS, 0.0f, 0.0f, false,
     "facing it, standing (WW lock-on stance)"},
    {::daAlink_c::ANM_COW_MOVE_LEFT_RIGHT, daPy_lk_c::ANM_ATNWRS, 0.0f, 1.0f,
     true, "side steps (WW lock-on strafe, by TP's side speed)"},
    {::daAlink_c::ANM_ATN_COW, daPy_lk_c::ANM_WAITPUSHPULL, 0.0f, 1.0f, false,
     "ready for the goat"},
    {::daAlink_c::ANM_HVY_BOOTS_PUT_ON, daPy_lk_c::ANM_SETBOOTS, 0.0f, 1.0f,
     false, "Iron Boots on / off"},
    {::daAlink_c::ANM_COW_CATCH_START, daPy_lk_c::ANM_WAITPUSHPULL, 0.0f, 1.0f,
     false, "catch: braced, hands on it"},
    {::daAlink_c::ANM_COW_CATCH, daPy_lk_c::ANM_WALKPUSH, 0.0f, 1.0f, true,
     "catch: pushed back, pushing"},
    {::daAlink_c::ANM_COW_PRESS, daPy_lk_c::ANM_WAITPUSHPULL, 0.0f, 1.0f, true,
     "stopped it: hands on it, lifts (WW push stance)"},
    // (TP's throw turns him round over its first ~45 of ~90 frames, then he
    // straightens up)
    {::daAlink_c::ANM_COW_THROW_LEFT, daPy_lk_c::ANM_GRABTHROW, 0.0f, 1.0f,
     false, "throw to the left (turns with TP's)", 0.5f},
    {::daAlink_c::ANM_COW_THROW_RIGHT, daPy_lk_c::ANM_GRABTHROW, 0.0f, 1.0f,
     false, "throw to the right (turns with TP's)", 0.5f},
    {::daAlink_c::ANM_WAIT_B, daPy_lk_c::ANM_WAITB, 0.0f, 1.0f, true,
     "after the throw (catches breath)"},
};

// dev tuning: CATCHPOSE=tpAnmHex,wwAnmHex[,from,to,loop] lines of the live
// tuning file (ZM_DEV_LANTERN_FILE)
void ZmGcDevRead() {
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_tick = 0;
  if (s_file == nullptr || (s_tick++ % 30) != 0) {
    return;
  }
  FILE* f = std::fopen(s_file, "r");
  if (f == nullptr) {
    return;
  }
  char line[160];
  while (std::fgets(line, sizeof(line), f)) {
    unsigned tp = 0, ww = 0;
    f32 from = -1.0f, to = -1.0f;
    int loop = -1;
    if (std::sscanf(line, "GORONHOLD=%f,%f", &g_zm_gc_hold_up,
                    &g_zm_gc_hold_fwd) >= 1) {
      continue;
    }
    if (std::sscanf(line, "GOATHOLD=%f", &g_zm_gc_animal_up) == 1) {
      continue;
    }
    if (std::sscanf(line, "GOATDRAW=%d", &g_zm_gc_goat_draw) == 1) {
      continue;
    }
    if (std::sscanf(line, "GOATFLY=%d", &g_zm_gc_goat_fly_in) == 1) {
      continue;
    }
    if (std::sscanf(line, "CATCHPOSE=%x,%x,%f,%f,%d", &tp, &ww, &from, &to,
                    &loop) < 2) {
      continue;
    }
    for (ZmCatchPose& p : s_catch_poses) {
      if (p.tp != static_cast<int>(tp)) {
        continue;
      }
      p.ww = static_cast<int>(ww);
      if (from >= 0.0f) {
        p.from = from;
      }
      if (to >= 0.0f) {
        p.to = to;
      }
      if (loop >= 0) {
        p.loop = loop != 0;
      }
    }
  }
  std::fclose(f);
}

// TP Link's catch animation now (his under animation's resource), or -1
int ZmGcTpAnime(::daAlink_c* a) {
  const u16 idx = a->mUnderAnmHeap[0].getIdx();
  for (const ZmCatchPose& p : s_catch_poses) {
    const ::daAlink_BckData* d =
        a->getMainBckData(static_cast<::daAlink_c::daAlink_ANM>(p.tp));
    if (d != nullptr && (d->m_underID & 0xFFF) == idx) {
      return p.tp;
    }
  }
  return -1;
}

// TP Link's body facing: his root joint's y axis (at rest it points where his
// shape angle does; TP's throws turn it round smoothly: -0x8000 over the right
// throw's first ~45 frames)
s16 ZmGcRootYaw(::daAlink_c* a) {
  if (a->mpLinkModel == nullptr) {
    return a->shape_angle.y;
  }
  MtxP m = a->mpLinkModel->getAnmMtx(0);
  return cM_atan2s(m[0][1], m[2][1]);
}

// lab: ZM_DEV_EVBITS=hex[,hex...] - those save event bits on (TP's
// dSv_event_flag_c values, e.g. 0x4A40 Ordon day 1 done), then the stage is
// entered again so its layer follows (Bo's runaway goat: Ordon's WILDGOAT
// layers). Once, from TP Link's or his first free frame.
void ZmGcLabEvbits() {
  static const char* s_bits = std::getenv("ZM_DEV_EVBITS");
  static bool s_done = false;
  if (s_bits == nullptr || s_done || ::dComIfGp_event_runCheck()) {
    return;
  }
  s_done = true;
  for (const char* p = s_bits; p && *p;) {
    const unsigned v = static_cast<unsigned>(std::strtoul(p, nullptr, 16));
    if (v != 0) {
      ::dComIfGs_onEventBit(static_cast<u16>(v));
    }
    p = std::strchr(p, ',');
    if (p) {
      ++p;
    }
  }
  const char* stage = ::dComIfGp_getStartStageName();
  ::dComIfGp_setNextStage(stage, ::dComIfGs_getStartPoint(),
                          ::dComIfGp_roomControl_getStayNo(), -1);
  ::zm::Dev("lab: event bits {} on, {} entered again", s_bits, stage);
}

// TP Link takes over from where he stands (as TP's procs start from TP Link's
// own frame)
void ZmGcSync(daPy_lk_c* b, ::daAlink_c* a) {
  // (TP: procPreActionUnequip)
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
    b->deleteEquipItem(FALSE);
  }
  ZmTpItemClear(a, ::dItemNo_NONE_e);
  a->current.pos = a->old.pos = b->current.pos;
  a->shape_angle = b->shape_angle;
  a->shape_angle.x = a->shape_angle.z = 0;
  a->current.angle = a->shape_angle;
  a->speedF = 0.0f;
  a->speed = cXyz::Zero;
  a->mNormalSpeed = 0.0f;
  // (TP's procGoatCatch reads it before TP's own ground check runs)
  a->mLinkAcch.SetGroundHit();
  b->mNormalSpeed = 0.0f;
  b->speedF = 0.0f;
}
// one-shot per body so X can unequip Iron Boots cleanly
daPy_lk_c* s_boots_applied_body = nullptr;
}  // namespace

// His body is gone: forgets which body the lab put in the Iron Boots.
void ZmGoroncatchReset() { s_boots_applied_body = nullptr; }

// checkNextActionFromButton (port rule), after setDoStatus: as TP's
// checkNextAction - a Goron rolling at him (TP's side move) or Bo's goat game:
// TP's procs take him; TP's "Grab" on Dangoro / a cow, A (held) within 300
// catches it. True: TP Link runs him from here (tp_player_hooks.cc
// "goroncatch").
bool ZmGoroncatchCheck(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  ZmGcLabEvbits();
  // lab: he starts in the Iron Boots
  static const bool kDevBootsOn = std::getenv("ZM_DEV_BOOTSON") != nullptr;
  // Equip once per WW Link body (reset in WwBodyDestroy) so taking boots off
  // with X is never overridden
  if (kDevBootsOn && s_boots_applied_body != b && !s_gc_started) {
    s_boots_applied_body = b;
    if (!b->checkEquipHeavyBoots()) {
      b->onNoResetFlg0(daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
      ::zm::Dev("lab: WW Link in the Iron Boots");
    }
  }
  // (not while he gets up or reels: TP Link's damage procs end before
  // checkNextAction runs; WW's get-up looks for its next move ~0.25 s before
  // its end)
  const bool hurt = b->checkModeFlg(daPy_lk_c::ModeFlg_DAMAGE) ||
                    b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_UP_e;
  if (a == nullptr || hurt || !b->mAcch.ChkGroundHit() ||
      b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
    s_gc_latch = false;
    return false;
  }
  if (a->checkGoronSideMove() || a->checkGoatStopGame()) {
    const bool goron = a->checkGoronSideMove();
    // (TP's own code already took it there - Bo's goat game starts inside his
    // event)
    if (a->mProcID ==
        (goron ? ::daAlink_c::PROC_GORON_MOVE : ::daAlink_c::PROC_GOAT_MOVE)) {
      return s_gc_started = true;
    }
    ZmGcSync(b, a);
    const int r = goron ? a->procGoronMoveInit() : a->procGoatMoveInit();
    ::zm::Dev(
        "goron catch: {} -> TP {} ({}), TP proc {:#x} at ({:.0f}, {:.0f}, {:.0f})",
        goron ? "Goron rolls at him" : "Bo's goat game",
        goron ? "procGoronMoveInit" : "procGoatMoveInit", r,
        static_cast<int>(a->mProcID), b->current.pos.x, b->current.pos.y,
        b->current.pos.z);
    if (ZmGcTpProc(a->mProcID)) {
      return s_gc_started = true;
    }
    // (TP: no Goron to face - procGoronMoveInit gave up)
    if (goron) {
      a->offGoronSideMove();
    }
    return false;
  }
  // TP setDoStatus: "Grab" (UNK_145) on a goat-catch actor offering carrying,
  // not carried
  fopAc_ac_c* t = b->mpAttnActorA;
  // dev
  if (static int s_dt = 0; ZmGcTrace() && t != nullptr && (s_dt++ % 30) == 0 &&
                           a->checkGoatCatchActor(t)) {
    ::zm::Dev("goron catch: attention A {:#x} type {} carried {} at {:.0f}",
              static_cast<int>(fopAcM_GetName(t)),
              b->mpAttnEntryA ? static_cast<int>(b->mpAttnEntryA->mType) : -1,
              ::fopAcM_checkCarryNow(t) ? 1 : 0,
              std::sqrt(t->current.pos.abs2XZ(b->current.pos)));
  }
  if (b->mpAttnEntryA == nullptr || t == nullptr ||
      b->mpAttnEntryA->mType != ::fopAc_attn_CARRY_e ||
      !a->checkGoatCatchActor(t) || ::fopAcM_checkCarryNow(t)) {
    s_gc_latch = false;
    return false;
  }
  // (UNK_145, which TP's code names, shows no text; the HUD's "Grab" is GRAB)
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_GRAB, 0);
  // (lab aid: A held counts as pressed)
  static const bool kDevGrabHoldOn = std::getenv("ZM_DEV_GRABHOLD") != nullptr;
  if (b->doTrigger() || (kDevGrabHoldOn && b->doButton())) {
    s_gc_latch = true;
  }
  if (!b->doButton()) {
    s_gc_latch = false;
  }
  if (static int s_dl = 0; ZmGcTrace() && (s_dl++ % 30) == 0) {  // dev
    ::zm::Dev("goron catch: Grab shown, A {} trig {} latch {} at {:.0f}",
              b->doButton() ? 1 : 0, b->doTrigger() ? 1 : 0, s_gc_latch ? 1 : 0,
              std::sqrt(t->current.pos.abs2XZ(b->current.pos)));
  }
  if (!s_gc_latch) {
    return false;
  }
  a->field_0x27f4 = t;
  if (t->current.pos.abs2XZ(b->current.pos) >= a->getGoatCatchDistance2()) {
    return false;
  }
  ZmGcSync(b, a);
  const int r = a->procGoatCatchInit(t, 0.0f);
  ::zm::Dev(
      "goron catch: Grab {:#x} at {:.0f} -> TP procGoatCatchInit ({}), TP proc {:#x}",
      static_cast<int>(fopAcM_GetName(t)),
      std::sqrt(t->current.pos.abs2XZ(b->current.pos)), r,
      static_cast<int>(a->mProcID));
  s_gc_latch = false;
  return r != 0 && ZmGcTpProc(a->mProcID);
}

// Gorons (the trail Gorons, Dangoro) are lifted overhead (user, 2026-10-18):
// once TP's catch stops one, in place of TP's press WW Link lifts it
// (ANM_GRABUP over TP's press), holds it up while TP's throw turns him
// (ANM_GRABWAIT) and throws it (ANM_GRABTHROW at its own pace, timed so its
// release frame is the frame TP's Goron starts its flight). The Goron is held
// over his hands meanwhile (ZmGcHold, from TP's position-setting calls:
// goron_catch.cc) and back where TP holds it on the last held frame, so TP's
// flight, landing and story flags are TP's own. Goats and cows keep the
// push-and-throw poses.
namespace {
bool s_gc_throwing = false;  // his GRABTHROW started in this throw
// his hands' midpoint right after his puppet frame (ZmGoroncatchPuppetAfter)
cXyz s_gc_hands;
// s_gc_hands is this frame's (set while the puppet stands in for the catch).
bool s_gc_hands_set = false;

// goats and cows (COW): picked up and thrown the same way (user, 2026-10-19)
bool ZmGcIsAnimal(fopAc_ac_c* t) {
  return t != nullptr && fopAcM_GetName(t) == ::fpcNm_COW_e;
}
bool s_gc_lifted = false;  // an animal: his own-paced lift (GRABUP) is done
f32 s_gc_lift_k = 0.0f;    // an animal: how far up the lift is (0..1)

// True for the ones lifted overhead: the trail Gorons and Dangoro.
bool ZmGcIsGoron(fopAc_ac_c* t) {
  return t != nullptr && (fopAcM_GetName(t) == ::fpcNm_OBJ_GRA_e ||
                          fopAcM_GetName(t) == ::fpcNm_E_GOB_e);
}

// TP's frames left before the thrown Goron's flight starts (trail Goron: crazy
// throw countdown 34 -> flight at 0; Dangoro: glab mode 2, flight at its
// counter 32); not counting yet: the whole count; flying (trail Goron crazy
// jumping, Dangoro glab mode 3 on or out of glab): 0
int ZmGcReleaseLeft(fopAc_ac_c* t) {
  if (fopAcM_GetName(t) == ::fpcNm_OBJ_GRA_e) {
    const ::daObj_GrA_c* g = static_cast<const ::daObj_GrA_c*>(t);
    return g->field_0x1ff0 == 3 ? static_cast<int>(g->field_0x1ff8)
                                : (g->field_0x1ff0 >= 4 ? 0 : 34);
  }
  // (its crazy throw: the flight at its fall animation's frame 34)
  if (fopAcM_GetName(t) == ::fpcNm_COW_e) {
    const ::daCow_c* c = static_cast<const ::daCow_c*>(t);
    if (c->mCrazy != ::daCow_c::Crazy_Throw) {
      return 34;
    }
    if (c->mExecute != ::daCow_c::Execute_0) {
      return 0;
    }
    // (mpMorf->play() can reach frame 34.0 before executeCrazyThrow's
    // checkFrame(34.0f) flips mExecute to Execute_1 on the next frame; keep >=
    // 1 while Execute_0 so goron_catch.cc holds s_cow.held true into
    // Execute_1 and runs the GOATFLY blend)
    const int left = 34 - static_cast<int>(c->mpMorf->getFrame());
    return left > 1 ? left : 1;
  }
  const ::e_gob_class* e = static_cast<const ::e_gob_class*>(t);
  if (e->mAction != 8 || e->mMode >= 3) {
    return 0;  // (8: ACTION_GLAB)
  }
  return e->mMode == 2 ? 32 - static_cast<int>(e->mCounter) : 32;
}

// How far the Goron sits over his hands (0: where TP holds it, 1: over his
// hands)
f32 ZmGcHoldWeight(::daAlink_c* a, fopAc_ac_c* t) {
  if (a == nullptr || !s_gc_shown ||
      a->mProcID != ::daAlink_c::PROC_GOAT_CATCH ||
      a->field_0x280c.getActor() != t) {
    return 0.0f;
  }
  const int anm = ZmGcTpAnime(a);
  // (his own-paced lift, then held; back in TP's hold over the last 3 held
  // frames)
  if (ZmGcIsAnimal(t)) {
    if (anm != ::daAlink_c::ANM_COW_PRESS &&
        anm != ::daAlink_c::ANM_COW_THROW_LEFT &&
        anm != ::daAlink_c::ANM_COW_THROW_RIGHT) {
      return 0.0f;
    }
    f32 k = s_gc_lifted ? 1.0f : s_gc_lift_k;
    k = k * k * (3.0f - 2.0f * k);
    // (held up to TP's release: goron_catch.cc joins it onto TP's flight
    // after)
    if (g_zm_gc_goat_draw != 0) {
      return ZmGcReleaseLeft(t) > 0 ? (k < 0.0f ? 0.0f : k) : 0.0f;
    }
    const f32 r = static_cast<f32>(ZmGcReleaseLeft(t) - 1) / 2.0f;
    return k < r ? (k < 0.0f ? 0.0f : k) : (r < 0.0f ? 0.0f : r);
  }
  if (!ZmGcIsGoron(t)) {
    return 0.0f;
  }
  if (anm == ::daAlink_c::ANM_COW_PRESS) {
    J3DAnmTransform* pk = a->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    const f32 len = pk != nullptr ? static_cast<f32>(pk->getFrameMax()) : 1.0f;
    f32 k = len > 1.0f ? a->mUnderFrameCtrl[0].getFrame() / len : 1.0f;
    k = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
    return k * k * (3.0f - 2.0f * k);
  }
  if (anm == ::daAlink_c::ANM_COW_THROW_LEFT ||
      anm == ::daAlink_c::ANM_COW_THROW_RIGHT) {
    // (back in TP's hold over the last 3 held frames: its flight is TP's)
    f32 k = static_cast<f32>(ZmGcReleaseLeft(t) - 1) / 2.0f;
    return k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
  }
  return 0.0f;
}

// An animal in TP's throw (daCow_c::executeCrazyThrow): where TP puts it down.
// At the release its position moves with its fall animation's root - measured
// (ZM_DEV_CATCHTRACE "released, moved"): this far in its own frame (it faces
// Link) for the right throw and the left one - then a line from where it was
// caught (100 up) to there stops at a wall, 50 off it. Not stopped there it
// flies on, 10 a frame for ~8 frames, TP Link's facing turned by 0x7000 (right)
// or -0x6800 (left), before it lands. False: not before TP's release.
cXyz g_zm_gc_land_off(262.0f, 7.0f, 619.0f);  // right (its fall animation R)
cXyz g_zm_gc_land_off_l(-214.0f, 50.0f, 558.0f);  // left (L)
// How far it flies on when no wall stops it.
f32 g_zm_gc_land_fly = 80.0f;
// Puts that landing spot into `out`; `link_shape` is TP Link's facing.
bool ZmGcAnimalLanding(fopAc_ac_c* t, s16 link_shape, cXyz* out) {
  ::daCow_c* c = static_cast<::daCow_c*>(t);
  if (c->mCrazy != ::daCow_c::Crazy_Throw ||
      c->mExecute != ::daCow_c::Execute_0) {
    return false;
  }
  cXyz off = c->mAction != ::daCow_c::Action_Wait ? g_zm_gc_land_off
                                                  : g_zm_gc_land_off_l;
  mDoMtx_stack_c::YrotS(c->shape_angle.y);
  mDoMtx_stack_c::multVecSR(&off, &off);
  cXyz p = c->mTarget + off;
  cXyz from = c->mTarget;
  from.y += 100.0f;
  ::dBgS_LinChk lc;
  lc.Set(&from, &p, nullptr);
  if (::dComIfG_Bgsp().LineCross(&lc)) {
    p = lc.GetCross();
    cM3dGPla pl;
    ::dComIfG_Bgsp().GetTriPla(lc, &pl);
    p.x += pl.GetNP()->x * 50.0f;
    p.z += pl.GetNP()->z * 50.0f;
  } else {
    const s16 fly = static_cast<s16>(
        link_shape + (c->mAction != ::daCow_c::Action_Wait ? 0x7000 : -0x6800));
    p.x += g_zm_gc_land_fly * cM_ssin(fly);
    p.z += g_zm_gc_land_fly * cM_scos(fly);
  }
  *out = p;
  return true;
}

// An animal thrown: he turns (the way TP Link's throw turns) to face where TP
// puts it down by the release, throws it that way, then eases back onto TP
// Link's turn by the throw's end (user: "adjust the turn for Link to make it
// line up")
bool s_gc_turn_set = false;  // this throw's turn started
s16 s_gc_turn_start = 0;     // his facing as TP's throw started
s16 s_gc_turn_to = 0;        // facing the landing
// s_gc_turn_to is known for this throw.
bool s_gc_turn_to_set = false;
// his facing this frame (the held animal turns with him)
s16 s_gc_turn_now = 0;
}  // namespace

// goron_catch.cc: how far the held animal has turned with him in TP's throw
s16 ZmGcHoldTurn(fopAc_ac_c* t) {
  return (s_gc_turn_set && ZmGcIsAnimal(t))
             ? static_cast<s16>(s_gc_turn_now - s_gc_turn_start)
             : static_cast<s16>(0);
}

// dev (ZM_DEV_CATCHTRACE), goron_catch.cc after the held thing's matrices
// for this frame: where it is drawn (its root joint) against TP's place and his
// hands, in his frame (fwd along his facing, side, up), from the lift to 20
// frames past TP's release - a backward step or a jump shows here
void ZmGcTraceDrawn(fopAc_ac_c* t, const cXyz& root, f32 w) {
  if (!ZmGcTrace()) {
    return;
  }
  static int s_after = 0;
  static cXyz s_prev;
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (a == nullptr || b == nullptr) {
    return;
  }
  const bool held = a->mProcID == ::daAlink_c::PROC_GOAT_CATCH &&
                    a->field_0x280c.getActor() == t && w > 0.0f;
  const int left = (a->mProcID == ::daAlink_c::PROC_GOAT_CATCH &&
                    a->field_0x280c.getActor() == t)
                       ? ZmGcReleaseLeft(t)
                       : 0;
  if (held || (a->mProcID == ::daAlink_c::PROC_GOAT_CATCH &&
               a->field_0x280c.getActor() == t && left > 0)) {
    s_after = 20;
  } else if (s_after > 0) {
    --s_after;
  } else {
    return;
  }
  const s16 yaw = b->shape_angle.y;
  auto rel = [&](const cXyz& p, f32* f, f32* sd) {
    const cXyz d = p - b->current.pos;
    *f = d.x * cM_ssin(yaw) + d.z * cM_scos(yaw);
    *sd = d.x * cM_scos(yaw) - d.z * cM_ssin(yaw);
  };
  f32 f, sd, tf, ts, hf, hs;
  rel(root, &f, &sd);
  rel(t->current.pos, &tf, &ts);
  rel(s_gc_hands, &hf, &hs);
  const f32 step = (root - s_prev).abs();
  s_prev = root;
  const J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  ::zm::Dev(
      "catch trace: drawn {:#x} left {} w {:.2f} root fwd {:.0f} side {:.0f} up {:.0f} step {:.0f} | TP pos fwd {:.0f} side {:.0f} up {:.0f} | hands fwd {:.0f} side {:.0f} up {:.0f} | WW throw {} lifted {} f {:.1f} yaw {:#x}",
      static_cast<u16>(fopAcM_GetName(t)), left, w, f, sd,
      root.y - b->current.pos.y, step, tf, ts,
      t->current.pos.y - b->current.pos.y, hf, hs,
      s_gc_hands.y - b->current.pos.y, s_gc_throwing ? 1 : 0,
      s_gc_lifted ? 1 : 0, fc.getFrame(), static_cast<u16>(yaw));
}

// goron_catch.cc, after TP places the caught Goron
// (daObj_GrA_c::calcCatchPos, Dangoro's execute): where it is drawn instead -
// over his hands. False: TP's place.
f32 ZmGcHoldW(fopAc_ac_c* t) {
  return ZmGcHoldWeight(::daAlink_getAlinkActorClass(), t);
}
// goron_catch.cc: where a goat is held over his hands now (whatever the
// weight); false: no hands yet
bool ZmGcHoldSpot(fopAc_ac_c* t, cXyz* out) {
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (!s_gc_hands_set || b == nullptr) {
    return false;
  }
  out->set(
      s_gc_hands.x + g_zm_gc_hold_fwd * cM_ssin(b->shape_angle.y),
      s_gc_hands.y + (ZmGcIsAnimal(t) ? g_zm_gc_animal_up : g_zm_gc_hold_up),
      s_gc_hands.z + g_zm_gc_hold_fwd * cM_scos(b->shape_angle.y));
  return true;
}
// goron_catch.cc: the GOATDRAW and GOATFLY tuning values.
bool ZmGcGoatDrawOn() { return g_zm_gc_goat_draw != 0; }
int ZmGcGoatFlyIn() { return g_zm_gc_goat_fly_in; }

// goron_catch.cc: where the caught one TP placed at `tp_pos` is drawn, into
// `out`: moved toward its spot over his hands by ZmGcHoldWeight. False: no
// weight or no hands this frame (TP's place stays).
bool ZmGcHold(fopAc_ac_c* t, const cXyz& tp_pos, cXyz* out) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  const f32 w = ZmGcHoldWeight(a, t);
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (!(w > 0.0f) || b == nullptr || b->mpCLModel == nullptr) {
    return false;
  }
  // (his hands as his own frame left them: read later - from the Goron's
  // execute - his model's matrices can be a drawn in-between frame's, which
  // threw the Goron from side to side, user)
  if (!s_gc_hands_set) {
    return false;
  }
  cXyz target(
      s_gc_hands.x,
      s_gc_hands.y + (ZmGcIsAnimal(t) ? g_zm_gc_animal_up : g_zm_gc_hold_up),
      s_gc_hands.z);
  target.x += g_zm_gc_hold_fwd * cM_ssin(b->shape_angle.y);
  target.z += g_zm_gc_hold_fwd * cM_scos(b->shape_angle.y);
  *out = tp_pos + (target - tp_pos) * w;
  return true;
}

// The puppet (event_puppet.inc procZmPuppet) on TP's catch procs: the WW pose
// for TP's at TP's frame, his boots TP Link's. False: not catching.
bool ZmPuppetGoroncatch(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  const bool boots = tp_proc == ::daAlink_c::PROC_BOOTS_EQUIP && a != nullptr &&
                     (a->checkGoronSideMove() || a->checkGoatStopGame());
  s_gc_shown =
      a != nullptr && (ZmGcTpProc(tp_proc) ||
                       tp_proc == ::daAlink_c::PROC_GOAT_STOP_READY || boots);
  if (!s_gc_shown) {
    s_gc_tp_anm = -1;
    return false;
  }
  ZmGcDevRead();
  // his Iron Boots are TP Link's while TP runs him (TP's X puts them on here)
  if ((a->checkEquipHeavyBoots() != FALSE) !=
      (b->checkEquipHeavyBoots() != FALSE)) {
    if (a->checkEquipHeavyBoots()) {
      b->onNoResetFlg0(daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
    } else {
      b->offNoResetFlg0(daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
    }
    ::zm::Dev("goron catch: Iron Boots {} (TP)",
              a->checkEquipHeavyBoots() ? "on" : "off");
  }
  const int tp_anm = ZmGcTpAnime(a);
  // dev: TP's catch (speed, Goron's count, ground, A, boots)
  if (tp_proc == ::daAlink_c::PROC_GOAT_CATCH && ZmGcTrace()) {
    static int s_ct = 0;
    if ((s_ct++ % 1) == 0) {
      MtxP rt = a->mpLinkModel->getAnmMtx(0);
      ::zm::Dev(
          "goron catch: TP catch anm {:#x} frame {:.0f} speed {:.1f} count {} ground {} A {} boots {} yaw {:#x} body yaw {:#x} TP pos ({:.0f}, {:.0f}) root ({:.0f}, {:.0f}) WW ({:.0f}, {:.0f})",
          tp_anm, a->mUnderFrameCtrl[0].getFrame(), a->mNormalSpeed,
          static_cast<int>(a->field_0x3198),
          a->mLinkAcch.ChkGroundHit() ? 1 : 0, a->doButton() ? 1 : 0,
          a->checkEquipHeavyBoots() ? 1 : 0, static_cast<u16>(a->shape_angle.y),
          static_cast<u16>(ZmGcRootYaw(a)), a->current.pos.x, a->current.pos.z,
          rt[0][3], rt[2][3], b->current.pos.x, b->current.pos.z);
    }
  }
  const ZmCatchPose* pose = &s_catch_poses[0];  // (unknown: the stance)
  for (const ZmCatchPose& p : s_catch_poses) {
    if (p.tp == tp_anm) {
      pose = &p;
    }
  }
  // a Goron: lifted overhead, held while TP's throw turns him, thrown on TP's
  // release frame
  static ZmCatchPose s_lift = {
      ::daAlink_c::ANM_COW_PRESS, daPy_lk_c::ANM_GRABUP, 0.0f, 1.0f, false,
      "Goron: lifts it overhead"};
  static ZmCatchPose s_hold = {0,    daPy_lk_c::ANM_GRABWAIT,      0.0f, 1.0f,
                               true, "Goron: holds it up, turning"};
  static ZmCatchPose s_throw = {0,    daPy_lk_c::ANM_GRABTHROW, 0.0f, 1.0f,
                                true, "Goron: throws it"};
  const bool tp_throw = tp_anm == ::daAlink_c::ANM_COW_THROW_LEFT ||
                        tp_anm == ::daAlink_c::ANM_COW_THROW_RIGHT;
  fopAc_ac_c* caught = tp_proc == ::daAlink_c::PROC_GOAT_CATCH
                           ? a->field_0x280c.getActor()
                           : nullptr;
  if (!tp_throw) {
    s_gc_throwing = false;
  }
  // a goat / cow: TP goes from its catch to its throw within ~0.3 s when it
  // stood still, so he lifts it at his own pace from TP's press or throw on
  // (its flight comes 34 frames into TP's throw), holds it, and throws on TP's
  // release frame
  static ZmCatchPose s_lift_own = {0,    daPy_lk_c::ANM_GRABUP,      0.0f, 1.0f,
                                   true, "animal: lifts it overhead"};
  const bool lift_phase = tp_anm == ::daAlink_c::ANM_COW_PRESS || tp_throw;
  if (ZmGcIsAnimal(caught) && lift_phase) {
    const daPy_HIO_grab_c1& gh = b->m_HIO->mGrab.m;
    const f32 lead = gh.field_0x58 > 0.01f
                         ? (gh.field_0x8C - gh.field_0x5C) / gh.field_0x58
                         : 0.0f;
    const int left = ZmGcReleaseLeft(caught);
    J3DFrameCtrl& lf = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
    if (tp_throw && !s_gc_throwing &&
        left <= static_cast<int>(std::ceil(lead))) {
      s_gc_throwing = true;
      b->setSingleMoveAnime(daPy_lk_c::ANM_GRABTHROW, gh.field_0x58,
                            gh.field_0x5C, gh.field_0xA, gh.field_0x64);
      puppet_anm = daPy_lk_c::ANM_GRABTHROW;
      ::zm::Dev(
          "goron catch: animal thrown - WW GRABTHROW {} frames before TP's release",
          left);
    }
    if (s_gc_throwing) {
      pose = &s_throw;
    } else if (!s_gc_lifted) {
      pose = &s_lift_own;
      if (puppet_anm == daPy_lk_c::ANM_GRABUP) {
        const f32 end = static_cast<f32>(lf.getEnd());
        s_gc_lift_k = end > 1.0f ? lf.getFrame() / (end - 1.0f) : 1.0f;
        if (s_gc_lift_k >= 1.0f || lf.getRate() < 0.01f) {
          s_gc_lifted = true;
          s_gc_lift_k = 1.0f;
          pose = &s_hold;
        }
      } else {
        s_gc_lift_k = 0.0f;
      }
    } else {
      pose = &s_hold;
    }
  } else if (!lift_phase) {
    s_gc_lifted = false;
    s_gc_lift_k = 0.0f;
  }
  if (ZmGcIsGoron(caught)) {
    if (tp_anm == ::daAlink_c::ANM_COW_PRESS) {
      pose = &s_lift;
    } else if (tp_throw) {
      const daPy_HIO_grab_c1& gh = b->m_HIO->mGrab.m;
      // (WW's frames to its release)
      const f32 lead = gh.field_0x58 > 0.01f
                           ? (gh.field_0x8C - gh.field_0x5C) / gh.field_0x58
                           : 0.0f;
      const int left = ZmGcReleaseLeft(caught);
      if (!s_gc_throwing && left <= static_cast<int>(std::ceil(lead))) {
        s_gc_throwing = true;
        b->setSingleMoveAnime(daPy_lk_c::ANM_GRABTHROW, gh.field_0x58,
                              gh.field_0x5C, gh.field_0xA, gh.field_0x64);
        puppet_anm = daPy_lk_c::ANM_GRABTHROW;
        ::zm::Dev(
            "goron catch: Goron thrown - WW GRABTHROW {} frames before TP's release (lead {:.1f})",
            left, lead);
      }
      pose = s_gc_throwing ? &s_throw : &s_hold;
    }
  }
  int ww = pose->ww;
  // side steps: WW's strafe to the side TP Link moves (his right: TP's
  // field_0x2f98 3 / -0x4000)
  f32 rate = 1.0f;
  if (tp_anm == ::daAlink_c::ANM_COW_MOVE_LEFT_RIGHT) {
    const s16 move = static_cast<s16>(a->current.angle.y - a->shape_angle.y);
    const bool right = (move < 0) == (a->mNormalSpeed >= 0.0f);
    ww = right ? daPy_lk_c::ANM_ATNWRS : daPy_lk_c::ANM_ATNWLS;
    const f32 max_speed = a->mMaxSpeed > 1.0f ? a->mMaxSpeed : 1.0f;
    f32 k = std::fabs(a->mNormalSpeed) / max_speed;
    if (k > 1.0f) {
      k = 1.0f;
    }
    rate = (0.3f + 0.7f * k) * b->m_HIO->mAtnMove.m.field_0x28;
  } else if (tp_anm == ::daAlink_c::ANM_COW_CATCH) {
    // (pushing harder the faster he slides)
    rate = 0.5f + std::fabs(a->mNormalSpeed) / 30.0f;
  } else if (pose == &s_throw) {
    // (WW's throw at its own pace: its release on TP's)
    rate = b->m_HIO->mGrab.m.field_0x58;
  }
  if (!(rate > 0.0f) || rate > 3.0f) {
    rate = 1.0f;
  }
  // TP's procs place TP Link's body: his root stays on that place (root mode
  // 1), no WW root motion
  b->m34C2 = 1;
  // nor collision pushes (his posMove adds his body cylinder's push: the caught
  // Goron's own colliders, right in front of TP Link, pushed his drawn body
  // back and forth - user: he hopped round the Goron)
  cXyz* cc = b->mStts.GetCCMoveP();
  cc->x = cc->y = cc->z = 0.0f;
  // (an animal's lift runs on through TP's press -> throw change: not
  // restarted)
  if (puppet_anm != ww ||
      (tp_anm != s_gc_tp_anm && !(ZmGcIsAnimal(caught) && lift_phase))) {
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(ww),
                          pose->loop ? rate : 0.0f, 0.0f, -1, 4.0f);
    puppet_anm = ww;
    ::zm::Dev(
        "goron catch: TP {:#x} -> WW {:#x} ({}), TP proc {:#x} speed {:.1f}",
        tp_anm, ww, pose->what, tp_proc, a->mNormalSpeed);
  }
  s_gc_tp_anm = tp_anm;
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  if (pose->loop) {
    fc.setRate(rate);
    return true;
  }
  const f32 end = static_cast<f32>(fc.getEnd());
  J3DAnmTransform* tp_pack = a->getNowAnmPackUnder(::daAlink_c::UNDER_0);
  const f32 tp_len =
      tp_pack != nullptr ? static_cast<f32>(tp_pack->getFrameMax()) : 1.0f;
  f32 t = tp_len > 1.0f
              ? a->mUnderFrameCtrl[0].getFrame() / (tp_len * pose->tp_end)
              : 0.0f;
  if (!(t >= 0.0f)) {
    t = 0.0f;
  }
  if (t > 1.0f) {
    t = 1.0f;
  }
  f32 f = (pose->from + (pose->to - pose->from) * t) * end;
  if (f > end - 1.0f) {
    f = end - 1.0f;
  }
  if (!(f >= 0.0f)) {
    f = 0.0f;
  }
  fc.setRate(0.0f);
  fc.setFrame(f);
  if (J3DAnmTransform* tr =
          b->mAnmRatioUnder[daPy_lk_c::UNDER_MOVE0_e].getAnmTransform()) {
    tr->setFrame(f);
  }
  return true;
}

// Around his puppet frame (event_puppet.inc): TP's prompts ("Grab", TP's do / R
// status set by TP's catch procs) kept through his WW frame, which resets them
namespace {
// dComIfG_item_info_class mRStatus .. mNunZSetFlag (as call_grass.inc)
u8 s_gc_status[0x4A];
bool s_gc_status_saved = false;
}  // namespace
// Before his puppet frame: keeps the prompts while TP Link (may be null) is on
// a catch proc.
void ZmGoroncatchPuppetBefore(::daAlink_c* tp) {
  s_gc_status_saved =
      tp != nullptr && (ZmGcTpProc(tp->mProcID) ||
                        tp->mProcID == ::daAlink_c::PROC_GOAT_STOP_READY);
  if (s_gc_status_saved) {
    std::memcpy(s_gc_status, &::g_dComIfG_gameInfo.play.mItemInfo.mRStatus,
                sizeof(s_gc_status));
  }
}
// After his puppet frame: puts the kept prompts back and notes his hands'
// midpoint (s_gc_hands).
void ZmGoroncatchPuppetAfter() {
  if (s_gc_status_saved) {
    std::memcpy(&::g_dComIfG_gameInfo.play.mItemInfo.mRStatus, s_gc_status,
                sizeof(s_gc_status));
  }
  s_gc_status_saved = false;
  // his hands as his frame just posed them (the Goron held over them:
  // ZmGcHold)
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  s_gc_hands_set = b != nullptr && b->mpCLModel != nullptr && s_gc_shown;
  if (s_gc_hands_set) {
    MtxP l = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
    MtxP r = b->mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
    s_gc_hands.set(0.5f * (l[0][3] + r[0][3]), 0.5f * (l[1][3] + r[1][3]),
                   0.5f * (l[2][3] + r[2][3]));
    if (ZmGcTrace()) {
      MtxP root = b->mpCLModel->getAnmMtx(0);
      ::daAlink_c* a = ::daAlink_getAlinkActorClass();
      ::zm::Dev(
          "catch trace: his hands ({:.0f}, {:.0f}, {:.0f}) root ({:.0f}, {:.0f}) pos ({:.0f}, {:.0f}) old ({:.0f}, {:.0f}) TP ({:.0f}, {:.0f}) yaw {:#x} m34C2 {} spd {:.1f} {:.1f} ns {:.1f} wall {} proc {:#x}",
          s_gc_hands.x, s_gc_hands.y, s_gc_hands.z, root[0][3], root[2][3],
          b->current.pos.x, b->current.pos.z, b->old.pos.x, b->old.pos.z,
          a ? a->current.pos.x : 0.0f, a ? a->current.pos.z : 0.0f,
          static_cast<u16>(b->shape_angle.y), static_cast<int>(b->m34C2),
          b->speed.x, b->speed.z, b->mNormalSpeed,
          b->mAcch.ChkWallHit() ? 1 : 0, static_cast<int>(b->mCurProc));
    }
  }
}

// ZmPuppetFrame: on TP's catch his place is TP Link's body (root joint x / z:
// TP's catch and throw animations carry it), his facing TP Link's body's (the
// throw turns him round before TP turns his shape)
void ZmPuppetGoroncatchPlace(::daAlink_c* tp, cXyz* pos, s16* yaw) {
  if (tp == nullptr || tp->mpLinkModel == nullptr) {
    return;
  }
  if (tp->mProcID == ::daAlink_c::PROC_GORON_MOVE ||
      tp->mProcID == ::daAlink_c::PROC_GOAT_MOVE) {
    // (at rest: the root joint's own facing)
    s_gc_yaw_off = static_cast<s16>(ZmGcRootYaw(tp) - tp->shape_angle.y);
  }
  if (tp->mProcID != ::daAlink_c::PROC_GOAT_CATCH) {
    s_gc_turn_set = false;
    return;
  }
  *yaw = static_cast<s16>(ZmGcRootYaw(tp) - s_gc_yaw_off);
  {
    fopAc_ac_c* t = tp->field_0x280c.getActor();
    const int tanm = ZmGcTpAnime(tp);
    const bool right = tanm == ::daAlink_c::ANM_COW_THROW_RIGHT;
    if (ZmGcIsAnimal(t) && (right || tanm == ::daAlink_c::ANM_COW_THROW_LEFT)) {
      if (!s_gc_turn_set) {
        s_gc_turn_set = true;
        s_gc_turn_to_set = false;
        s_gc_turn_start = *yaw;
      }
      cXyz land;
      if (ZmGcAnimalLanding(t, tp->shape_angle.y, &land)) {
        s_gc_turn_to = cLib_targetAngleY(&tp->current.pos, &land);
        s_gc_turn_to_set = true;
      }
      const f32 f = tp->mUnderFrameCtrl[0].getFrame();
      s16 now = *yaw;
      if (s_gc_turn_to_set) {
        // (the way TP's throw turns: right clockwise)
        int d = static_cast<s16>(s_gc_turn_to - s_gc_turn_start);
        if (right && d > 0x1000) {
          d -= 0x10000;
        }
        if (!right && d < -0x1000) {
          d += 0x10000;
        }
        // (facing it by his GRABTHROW, 2 frames before TP's release at 34)
        f32 k = f / 31.0f;
        k = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
        k = k * k * (3.0f - 2.0f * k);
        now = static_cast<s16>(s_gc_turn_start +
                               static_cast<int>(static_cast<f32>(d) * k));
        J3DAnmTransform* pk = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
        const f32 end =
            pk != nullptr ? static_cast<f32>(pk->getFrameMax()) : 90.0f;
        // (thrown: back onto TP Link's turn by the end)
        if (f > 44.0f && end > 45.0f) {
          f32 b = (f - 44.0f) / (end - 1.0f - 44.0f);
          b = b < 0.0f ? 0.0f : (b > 1.0f ? 1.0f : b);
          b = b * b * (3.0f - 2.0f * b);
          now = static_cast<s16>(
              now + static_cast<int>(
                        static_cast<f32>(static_cast<s16>(*yaw - now)) * b));
        }
      }
      s_gc_turn_now = now;
      *yaw = now;
      if (ZmGcTrace()) {
        ::zm::Dev(
            "catch trace: animal throw turn frame {:.0f} TP body {:#x} -> his {:#x} (landing {:#x} set {})",
            f,
            static_cast<u16>(static_cast<s16>(ZmGcRootYaw(tp) - s_gc_yaw_off)),
            static_cast<u16>(now), static_cast<u16>(s_gc_turn_to),
            s_gc_turn_to_set ? 1 : 0);
      }
    } else {
      s_gc_turn_set = false;
    }
  }
  // a Goron lifted, held and thrown: he stays planted on TP Link's place and
  // turns there (TP's press and throw swing TP Link's body around the Goron he
  // holds in front: on its root he hopped from side to side under the Goron
  // held over his head - user)
  const int anm = ZmGcTpAnime(tp);
  if ((ZmGcIsGoron(tp->field_0x280c.getActor()) ||
       ZmGcIsAnimal(tp->field_0x280c.getActor())) &&
      (anm == ::daAlink_c::ANM_COW_PRESS ||
       anm == ::daAlink_c::ANM_COW_THROW_LEFT ||
       anm == ::daAlink_c::ANM_COW_THROW_RIGHT)) {
    return;
  }
  MtxP root = tp->mpLinkModel->getAnmMtx(0);
  pos->x = root[0][3];
  pos->z = root[2][3];
}

// After TP Link's frame in the catch (body.inc, puppet frames): thrown out
// of it - the Goron rolled into him (setThrowDamage -> TP's checkDamageAction)
// or won the catch (setGoatStopGameFail) - TP's procCoLargeDamageInit set his
// flight: WW's large damage takes it at TP's speeds (throw_damage.inc, as every
// TP throw), TP Link back to waiting. True: handed back to WW Link.
bool ZmGoroncatchAfter(::daAlink_c* a) {
  if (a == nullptr) {
    return false;
  }
  const int prev = s_gc_prev_proc;
  s_gc_prev_proc = a->mProcID;
  if (!ZmGcTpProc(prev) || a->mProcID != ::daAlink_c::PROC_LARGE_DAMAGE) {
    return false;
  }
  const s16 angle = a->current.angle.y;
  const f32 h = a->mNormalSpeed, v = a->speed.y;
  a->procWaitInit();
  s_gc_prev_proc = a->mProcID;
  // (TP's setDamagePoint already took the damage)
  ZmThrowDamageRequest(angle, h, v, 0, 1, 0);
  ::zm::Dev(
      "goron catch: thrown (TP proc {:#x} -> large damage) angle {:#x} H {:.1f} V {:.1f}: WW's knock-back",
      prev, static_cast<u16>(angle), h, v);
  return true;
}

}  // namespace ww
namespace zm {
namespace {
// fopAcIt_Judge callback: Dangoro (E_GOB), else nullptr.
void* ZmGcFindGob(void* a, void*) {
  return fopAcM_GetName(static_cast<fopAc_ac_c*>(a)) == fpcNm_E_GOB_e ? a
                                                                      : nullptr;
}

// lab: ZM_DEV_GOBBALL=1 - Dangoro (D_MN04B room 51) curls up and rolls at Link
// right as each of his fights, as TP's strong hit does (damage: ACTION_BALL),
// so the catch can be tested without the sword fight
void ZmGcLabGob() {
  static const bool kDevGobBallOn = std::getenv("ZM_DEV_GOBBALL") != nullptr;
  if (!kDevGobBallOn) {
    return;
  }
  e_gob_class* g =
      static_cast<e_gob_class*>(fopAcIt_Judge(ZmGcFindGob, nullptr));
  static int s_wait = 0;
  // (2: ACTION_FIGHT)
  if (g == nullptr || ::dComIfGp_event_runCheck() || g->mAction != 2) {
    s_wait = 0;
    return;
  }
  if (++s_wait < 10) {
    return;
  }
  s_wait = 0;
  g->mAction = 5;  // ACTION_BALL
  g->mMode = 0;
  ::zm::Dev("lab: Dangoro curls up (ball)");
}
}  // namespace

// dev (ZM_DEV_CATCHTRACE): each trail Goron's throw camera
void* ZmGcTraceGra(void* a, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(a);
  if (fopAcM_GetName(ac) != fpcNm_OBJ_GRA_e) {
    return nullptr;
  }
  daObj_GrA_c* g = static_cast<daObj_GrA_c*>(ac);
  static const void* s_dumped[16] = {};  // (once each: where it looks for Link)
  bool seen = false;
  for (const void* d : s_dumped) {
    seen = seen || d == g;
  }
  if (!seen && (g->getTagNo() == 0 || g->field_0x2032 != 0)) {
    for (const void*& d : s_dumped) {
      if (d == nullptr) {
        d = g;
        break;
      }
    }
    ::zm::Dev(
        "catch trace: Goron {} home ({:.0f}, {:.0f}, {:.0f}) first {} tag {} gra mode {} area ({:.0f}, {:.0f}, {:.0f}) r {:.0f} h {:.0f} srch {:.0f}",
        reinterpret_cast<const void*>(g), g->home.pos.x, g->home.pos.y,
        g->home.pos.z, g->isFirstGra() ? 1 : 0, static_cast<int>(g->getTagNo()),
        static_cast<int>(g->mGraMode), g->mGraPos.x, g->mGraPos.y, g->mGraPos.z,
        g->mGraExtent, g->mGraHeight, g->getSrchLinkR());
  }
  if (g->getDemoMode() == 0 && dComIfGoat_GetThrow() != ac) {
    return nullptr;
  }
  ::zm::Dev(
      "catch trace: Goron {} demo cam {} throw actor {} crazy {} at ({:.0f}, {:.0f}, {:.0f})",
      reinterpret_cast<const void*>(g), static_cast<int>(g->getDemoMode()),
      dComIfGoat_GetThrow() == ac ? "this" : "other", g->field_0x1ff0,
      g->current.pos.x, g->current.pos.y, g->current.pos.z);
  return nullptr;
}

// a trail Goron running its own camera (demo / throw camera)
void* ZmGcFindGraDemo(void* a, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(a);
  return fopAcM_GetName(ac) == fpcNm_OBJ_GRA_e &&
                 static_cast<daObj_GrA_c*>(ac)->getDemoMode() != 0
             ? a
             : nullptr;
}
// fopAcIt_Judge callback: a trail Goron, else nullptr.
void* ZmGcFindGra(void* a, void*) {
  return fopAcM_GetName(static_cast<fopAc_ac_c*>(a)) == fpcNm_OBJ_GRA_e
             ? a
             : nullptr;
}

// After a trail Goron's catch: the thrown Goron's graThrowDemo stopped TP's
// camera (Stop) and starts it again only from rollEscape when it is still TP's
// goat-throw actor (dComIfGoat_GetThrow) - but another trail Goron that sees
// Link (the one at -1769,-2713,20868 searches 5200 around it: Link stood near
// 24900) takes that global over in its rollDemo, so the camera stayed stopped
//        for good (user: "camera
// is stuck"; TP Link the same at that spot; from where the first Goron's talk
// starts on the way up, ~z 26200, TP's own pairing works). The camera is
// started again once no event runs and no trail Goron runs a camera of its own,
// 1 s on.
void ZmGcCameraRestart() {
  dCamera_c* cam = dCam_getBody();
  static int s_stopped = 0;
  if (cam == nullptr || cam->mCurState != 3 || ::dComIfGp_event_runCheck() ||
      fopAcIt_Judge(ZmGcFindGra, nullptr) == nullptr ||
      fopAcIt_Judge(ZmGcFindGraDemo, nullptr) != nullptr) {
    s_stopped = 0;
    return;
  }
  if (++s_stopped < 30) {
    return;
  }
  s_stopped = 0;
  cam->Start();
  ::zm::Dev(
      "goron catch: TP's camera left stopped after a Goron's throw camera - started again");
}

// dev: a thrown Goron's flight and landing
void* ZmGcTraceFlight(void* a, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(a);
  if (fopAcM_GetName(ac) == fpcNm_OBJ_GRA_e) {
    daObj_GrA_c* g = static_cast<daObj_GrA_c*>(ac);
    if (g->field_0x1ff0 >= 2 || g->getDemoMode() != 0) {
      dCamera_c* cam = dCam_getBody();
      ::zm::Dev(
          "catch trace: thrown Goron crazy {} left {} demo {} at ({:.0f}, {:.0f}, {:.0f}) cam state {} eye ({:.0f}, {:.0f}, {:.0f}) centre ({:.0f}, {:.0f}, {:.0f}) demo eye ({:.0f}, {:.0f}, {:.0f}) alt {}",
          g->field_0x1ff0, static_cast<int>(g->field_0x1ff8),
          static_cast<int>(g->getDemoMode()), g->current.pos.x,
          g->current.pos.y, g->current.pos.z, cam ? cam->mCurState : -1,
          cam ? cam->mEye.x : 0.0f, cam ? cam->mEye.y : 0.0f,
          cam ? cam->mEye.z : 0.0f, cam ? cam->mCenter.x : 0.0f,
          cam ? cam->mCenter.y : 0.0f, cam ? cam->mCenter.z : 0.0f,
          g->mDemoCamEye.x, g->mDemoCamEye.y, g->mDemoCamEye.z,
          static_cast<int>(g->field_0x20a0));
    }
  } else if (fopAcM_GetName(ac) == fpcNm_E_GOB_e) {
    e_gob_class* e = static_cast<e_gob_class*>(ac);
    static int s_gt = 0;
    if (e->mAction == 8 || (s_gt++ % 6) == 0) {
      ::zm::Dev(
          "catch trace: Dangoro action {} mode {} counter {} demo {} at ({:.0f}, {:.0f}, {:.0f})",
          static_cast<int>(e->mAction), static_cast<int>(e->mMode),
          static_cast<int>(e->mCounter), static_cast<int>(e->mDemoCamMode),
          e->current.pos.x, e->current.pos.y, e->current.pos.z);
    }
  }
  return nullptr;
}

// tp_player_hooks.cc, each of Link's frames (dev, ZM_DEV_CATCHTRACE): thrown
// Gorons every 3rd frame, events too
void WwGoroncatchDev() {
  static int s_t = 0;
  if (ww::ZmGcTrace() && (s_t++ % 1) == 0) {
    fopAcIt_Judge(ZmGcTraceFlight, nullptr);
  }
  daAlink_c* link = daAlink_getAlinkActorClass();
  if (ww::ZmGcTrace() && link != nullptr &&
      link->mProcID == daAlink_c::PROC_GOAT_CATCH) {
    MtxP rt = link->mpLinkModel != nullptr ? link->mpLinkModel->getAnmMtx(0)
                                           : nullptr;
    ww::daPy_lk_c* b = ww::daPy_getPlayerLinkActorClass();
    const bool ww =
        b != nullptr && b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_PUPPET_e;
    ::zm::Dev(
        "catch trace: TP catch anm {:#x} f {:.0f} magne {} ground {} TP pos ({:.0f}, {:.0f}, {:.0f}) shape {:#x} root ({:.0f}, {:.0f}) WW pos ({:.0f}, {:.0f}) WW yaw {:#x}",
        static_cast<int>(ww::ZmGcTpAnime(link)),
        link->mUnderFrameCtrl[0].getFrame(), link->checkMagneBootsOn() ? 1 : 0,
        link->mLinkAcch.ChkGroundHit() ? 1 : 0, link->current.pos.x,
        link->current.pos.y, link->current.pos.z,
        static_cast<u16>(link->shape_angle.y), rt ? rt[0][3] : 0.0f,
        rt ? rt[2][3] : 0.0f, ww ? b->current.pos.x : 0.0f,
        ww ? b->current.pos.z : 0.0f,
        ww ? static_cast<u16>(b->shape_angle.y) : 0);
  }
}

// tp_player_hooks.cc TpHandoffReason: TP's catch procs run Link ("goroncatch").
// Also the lab aid ZM_DEV_GRABHOLD=1 (scripted tests, TP Link and WW Link
// alike): A held through TP's side move counts as pressed when "Grab" comes up
// (TP needs the press while it shows).
bool WwGoroncatchTpRuns(daAlink_c* link) {
  if (link == nullptr) {
    return false;
  }
  ZmGcLabGob();
  if (static int s_gt = 0; ww::ZmGcTrace() && (s_gt++ % 15) == 0) {
    fopAcIt_Judge(ZmGcTraceGra, nullptr);
    if (dCamera_c* cam = dCam_getBody()) {
      ::zm::Dev(
          "catch trace: camera state {} mode {} type {} eye ({:.0f}, {:.0f}, {:.0f}) centre ({:.0f}, {:.0f}, {:.0f}) throw actor {} Link at ({:.0f}, {:.0f}, {:.0f}) attn ({:.0f}, {:.0f}, {:.0f}) evt {}",
          cam->mCurState, cam->Mode(), cam->Type(), cam->mEye.x, cam->mEye.y,
          cam->mEye.z, cam->mCenter.x, cam->mCenter.y, cam->mCenter.z,
          reinterpret_cast<const void*>(dComIfGoat_GetThrow()),
          link->current.pos.x, link->current.pos.y, link->current.pos.z,
          link->attention_info.position.x, link->attention_info.position.y,
          link->attention_info.position.z, ::dComIfGp_event_runCheck() ? 1 : 0);
    }
  }
  // (references)
  static const bool kDevTpLinkOn = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  static const bool kDevGrabHoldOn = std::getenv("ZM_DEV_GRABHOLD") != nullptr;
  if (kDevGrabHoldOn && link->mProcID == daAlink_c::PROC_GORON_MOVE &&
      link->doButton()) {
    link->mProcVar3.field_0x300e = 1;
  }
  // (and TP's plain "Grab" - Dangoro, cows: TP keeps an A pressed on it while
  // held, FLG0_UNK_10000000) (the game shows TP's "Grab" as GRAB 0x15 - this
  // source's UNK_145 is 0x91: either)
  if (kDevGrabHoldOn && link->doButton() &&
      (::dComIfGp_getDoStatus() == ::BUTTON_STATUS_UNK_145 ||
       ::dComIfGp_getDoStatus() == ::BUTTON_STATUS_GRAB)) {
    link->onNoResetFlg0(daPy_py_c::FLG0_UNK_10000000);
  }
  // lab: ZM_DEV_BOOTSON=1 - TP Link starts in the Iron Boots (the trail Goron's
  // talk comes first on load)
  static bool s_boots_on =
      kDevTpLinkOn && std::getenv("ZM_DEV_BOOTSON") != nullptr;
  if (s_boots_on && link->mProcID == daAlink_c::PROC_WAIT &&
      !::dComIfGp_event_runCheck()) {
    s_boots_on = false;
    link->setHeavyBoots(1);
    ::zm::Dev("lab: TP Link in the Iron Boots");
  }
  // dev (ZM_DEV_CATCHTRACE): TP Link's catch each frame (references: TP's
  // procs, animation, speed, body facing)
  if (ww::ZmGcTrace() && (link->mProcID == daAlink_c::PROC_GORON_MOVE ||
                          link->mProcID == daAlink_c::PROC_GOAT_CATCH ||
                          link->mProcID == daAlink_c::PROC_GOAT_MOVE ||
                          link->mProcID == daAlink_c::PROC_BOOTS_EQUIP)) {
    if (link->mpLinkModel != nullptr) {
      MtxP m0 = link->mpLinkModel->getAnmMtx(0);
      MtxP m1 = link->mpLinkModel->getAnmMtx(1);
      ::zm::Dev(
          "catch trace: TP proc {:#x} anm {:#x} frame {:.0f} speed {:.1f} shape {:#x} move {:#x} root z-yaw {:#x} x-yaw {:#x} j1 z-yaw {:#x} root ({:.0f}, {:.0f}) pos ({:.0f}, {:.0f}, {:.0f}) mode {:#x} boots {}",
          static_cast<int>(link->mProcID),
          static_cast<int>(link->mUnderAnmHeap[0].getIdx()),
          link->mUnderFrameCtrl[0].getFrame(), link->mNormalSpeed,
          static_cast<u16>(link->shape_angle.y),
          static_cast<u16>(link->current.angle.y),
          static_cast<u16>(cM_atan2s(m0[0][2], m0[2][2])),
          static_cast<u16>(cM_atan2s(m0[0][0], m0[2][0])),
          static_cast<u16>(cM_atan2s(m1[0][2], m1[2][2])), m0[0][3], m0[2][3],
          link->current.pos.x, link->current.pos.y, link->current.pos.z,
          static_cast<int>(link->mMode), link->checkEquipHeavyBoots() ? 1 : 0);
      if (dCamera_c* cam = dCam_getBody()) {
        ::zm::Dev(
            "catch trace: camera mode {} trim {} type {} status0 {:#x} status1 {:#x}",
            cam->Mode(), cam->mTrimSize, static_cast<int>(cam->mCurType),
            static_cast<u32>(::dComIfGp_checkPlayerStatus0(0, 0xFFFFFFFF)),
            static_cast<u32>(::dComIfGp_checkPlayerStatus1(0, 0xFFFFFFFF)));
      }
      fopAc_ac_c* cargo = link->mCargoCarryAcKeep.getActor();
      dAttList_c* btn_b = link->mAttention != nullptr
                              ? link->mAttention->getActionBtnB()
                              : nullptr;
      ::zm::Dev(
          "catch trace: A held {} trig {} latch {} attn B type {} actor {:#x} target27f4 {:#x} cargo dist {:.0f} do status {:#x}",
          link->doButton() ? 1 : 0, link->doTrigger() ? 1 : 0,
          static_cast<int>(link->mProcVar3.field_0x300e),
          btn_b ? static_cast<int>(btn_b->mType) : -1,
          btn_b && btn_b->getActor()
              ? static_cast<int>(fopAcM_GetName(btn_b->getActor()))
              : -1,
          link->field_0x27f4
              ? static_cast<int>(fopAcM_GetName(link->field_0x27f4))
              : -1,
          cargo ? std::sqrt(cargo->current.pos.abs2XZ(link->current.pos))
                : -1.0f,
          static_cast<int>(::dComIfGp_getDoStatus()));
      if (fopAc_ac_c* goat = link->field_0x280c.getActor();
          goat != nullptr && link->mProcID == daAlink_c::PROC_GOAT_MOVE) {
        // (TP procGoatMove: in his frame, z ahead)
        cXyz rel = goat->current.pos - link->current.pos;
        mDoMtx_stack_c::YrotS(-link->shape_angle.y);
        mDoMtx_stack_c::multVecSR(&rel, &rel);
        ::zm::Dev("catch trace: goat at x {:.0f} z {:.0f} speed {:.1f}", rel.x,
                  rel.z, goat->speedF);
      }
      // (TP procGoatCatchInit: no catch with BG within 300 / 600 behind him)
      if (cargo != nullptr) {
        const s16 to =
            cLib_targetAngleY(&link->current.pos, &cargo->current.pos);
        cXyz from(link->current.pos.x, link->current.pos.y + 100.0f,
                  link->current.pos.z);
        cXyz back(from.x - 600.0f * cM_ssin(to), from.y,
                  from.z - 600.0f * cM_scos(to));
        ::zm::Dev(
            "catch trace: room behind him (600) {}",
            fopAcM_lc_c::lineCheck(&from, &back, cargo) ? "BLOCKED" : "clear");
      }
    }
  }
  if (kDevTpLinkOn && link->mProcID == daAlink_c::PROC_WAIT) {
    ww::ZmGcLabEvbits();
  }
  if (kDevTpLinkOn) {
    return false;  // (TP Link references: TP's own camera as is)
  }
  ZmGcCameraRestart();
  if (ww::ZmGcTpProc(link->mProcID)) {
    return true;
  }
  // (TP's X in its side move: the boots go on in TP's procBootsEquip, back to
  // the side move after)
  return ww::s_gc_shown && link->mProcID == daAlink_c::PROC_BOOTS_EQUIP &&
         (link->checkGoronSideMove() || link->checkGoatStopGame());
}
}  // namespace zm
namespace ww {

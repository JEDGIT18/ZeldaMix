// WW Link in TP's events (user, 2026-10-16: events play as WW Link with WW
// animations): TP Link keeps running the event - TP's door, talk and exit walks
// place him, turn him and move him - while WW Link is drawn in his place,
// following TP Link's position and facing and playing his own wait / walk / run
// by how fast TP Link moves; at TP's knob doors his own door opening (WW
// dooropenalink / blink).
// Included in player_unit.cc inside namespace ww, after the files whose
// ZmPuppet* parts procZmPuppet calls.

cXyz g_zm_puppet_look;  // what he looks at in TP's event (ZmPuppetLook)
// He looks at g_zm_puppet_look (set by head_turn.inc for talks and by
// epona_story.inc for the look on horseback).
bool g_zm_puppet_look_on = false;
// ITEMGET=up[,in]: the item he gets: over his hand, toward his head (tuning)
f32 g_zm_item_get_up = 20.0f;
f32 g_zm_item_get_in = 0.0f;
// CHESTDIST=large,big: where he stands in front of a chest's centre (tuning)
f32 g_zm_chest_dist[2] = {70.0f, 90.0f};
// EYEUP=offset: his pupils' texture offset up during the item get (tuning)
f32 g_zm_item_eye_up = 0.12f;
// TALKEYE=offset: pupils up for one looked at ~34 deg up while talking (tuning)
f32 g_zm_talk_eye_up = 0.12f;
// TALKPITCH=deg: pitch to a partner's eyes that gives the full TALKEYE (tuning)
f32 g_zm_talk_pitch = 40.0f;

namespace {
// His facing as the last puppet frame left it (nothing reads it now).
s16 s_puppet_yaw = 0;
int s_puppet_anm = -1;  // his wait / walk / dash / door now

// What TP Link does this frame (set before his WW frame)
struct ZmPuppetTp {
  int proc = -1;  // (TP Link's mProcID; -1 before the first puppet frame)
  // TP's demo parameter (door: bit 1 the other hand, 2 from the far side, 4
  // locked)
  int param0 = 0;
  f32 frame = 0.0f;  // TP's animation frame and length
  f32 length = 1.0f;
  bool lock_rattle = false;  // (a locked door: after the push, the rattle)
  // the chest he opens (daTbox_c: 0 small, 1 large, 2 big ornate)
  int chest_shape = 0;
  // (set while TP opens one; null: TP's partner is no chest)
  fopAc_ac_c* chest = nullptr;
};
// Set by ZmPuppetFrame before his frame; read by the ZmPuppet* parts.
ZmPuppetTp s_tp;

// TP's knob door (procDoorOpen: ANM_DOOR_OPEN_LEFT / RIGHT by param bit 1) ->
// WW's door animation, held at TP's frame scaled to WW's length so the door and
// his hand move together; a locked door's rattle (no WW anim) holds where his
// push stopped. False: not a door.
bool ZmPuppetDoor(daPy_lk_c* b) {
  if (s_tp.proc != ::daAlink_c::PROC_DOOR_OPEN || s_tp.param0 == 4 ||
      s_tp.param0 == 5) {
    return false;
  }
  // WW has one hand-on-door animation (dooropenblink: raised-hand push) and a
  // hands-free walk-through (dooropenalink); no pull. Doors opening toward or
  // away from him: the walk-through (user); a locked door's try: the push
  const int anm = (s_tp.param0 & 4) ? daPy_lk_c::ANM_DOOROPENBLINK
                                    : daPy_lk_c::ANM_DOOROPENALINK;
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  // TP's door walks TP Link's position through the door; WW's walks his body
  // off his position (root motion) - on top of TP's moving position he went
  // twice as far. WW's own root mode 1 (its door proc: m34C2 3 -> 1) keeps the
  // root's x / z off the pose: his body stays on TP Link's position.
  b->m34C2 = 1;
  if (anm != s_puppet_anm) {
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm), 0.0f, 0.0f, -1,
                          4.0f);
    s_puppet_anm = anm;
    ::zm::Dev("event: WW door opening ({}, TP param {:#x})",
              anm == daPy_lk_c::ANM_DOOROPENBLINK ? "blink" : "alink",
              s_tp.param0);
  }
  if (!s_tp.lock_rattle) {
    const f32 end = static_cast<f32>(fc.getEnd());
    f32 f = s_tp.length > 1.0f ? s_tp.frame * end / s_tp.length : 0.0f;
    if (!(f >= 0.0f)) {
      f = 0.0f;
    }
    if (f > end - 1.0f) {
      f = end - 1.0f;
    }
    fc.setFrame(f);
  }
  fc.setRate(0.0f);
  return true;
}

// TP's chest opening (procCoOpenTreasure: small / kick / big) -> WW's
// (dProcOpenTreasure: boxopenlink, boxopenshortlink for param 1), held at TP's
// frame scaled to WW's length, root locked as at doors. False: not opening a
// chest.
bool ZmPuppetChest(daPy_lk_c* b) {
  if (s_tp.proc != ::daAlink_c::PROC_OPEN_TREASURE) {
    return false;
  }
  // small chests: WW's short opening; large and the big ornate one: WW's full
  // lid lift (user)
  const int anm = s_tp.chest_shape == 0 ? daPy_lk_c::ANM_BOXOPENSHORTLINK
                                        : daPy_lk_c::ANM_BOXOPENLINK;
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  if (s_tp.chest_shape != 0) {
    // large and big ornate chests as WWHD (user): WW's dProcOpenTreasure -
    // boxopenlink at its own pace from where WW stands him (ZmPuppetFrame),
    // its root motion in the pose (m34C2 0), held at its end
    b->m34C2 = 0;
    if (anm != s_puppet_anm) {
      b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm), 1.0f, 0.0f,
                            -1, 3.0f);
      s_puppet_anm = anm;
      ::zm::Dev(
          "event: WW chest opening, WW timing (TP param {:#x}, chest shape {})",
          s_tp.param0, s_tp.chest_shape);
    }
    return true;
  }
  b->m34C2 = 1;
  if (anm != s_puppet_anm) {
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm), 0.0f, 0.0f, -1,
                          4.0f);
    s_puppet_anm = anm;
    ::zm::Dev("event: WW chest opening (TP param {:#x}, chest shape {})",
              s_tp.param0, s_tp.chest_shape);
  }
  const f32 end = static_cast<f32>(fc.getEnd());
  f32 f = s_tp.length > 1.0f ? s_tp.frame * end / s_tp.length : 0.0f;
  if (!(f >= 0.0f)) {
    f = 0.0f;
  }
  if (f > end - 1.0f) {
    f = end - 1.0f;
  }
  fc.setFrame(f);
  fc.setRate(0.0f);
  return true;
}

// TP's talk (procTalk) -> WW's talk stance (dProcTalk: talka at WW's turn-anim
// rate). False: not talking.
bool ZmPuppetTalk(daPy_lk_c* b) {
  if (s_tp.proc != ::daAlink_c::PROC_TALK) {
    return false;
  }
  b->m34C2 = 0;
  if (s_puppet_anm != daPy_lk_c::ANM_TALKA) {
    b->setSingleMoveAnime(daPy_lk_c::ANM_TALKA, b->m_HIO->mTurn.m.field_0x14,
                          0.0f, -1, b->m_HIO->mTurn.m.field_0x18);
    s_puppet_anm = daPy_lk_c::ANM_TALKA;
    ::zm::Dev("event: WW talk stance");
  }
  return true;
}

// TP's item get (procCoGetItem) -> WW's holdup (dProcGetItem: itemget, played
// once at its own pace and held at its end). False: not getting an item.
bool ZmPuppetGetItem(daPy_lk_c* b) {
  if (s_tp.proc != ::daAlink_c::PROC_GET_ITEM) {
    return false;
  }
  b->m34C2 = 0;
  if (s_puppet_anm != daPy_lk_c::ANM_ITEMGET) {
    b->setSingleMoveAnime(daPy_lk_c::ANM_ITEMGET, 1.0f, 0.0f, -1, 3.0f);
    s_puppet_anm = daPy_lk_c::ANM_ITEMGET;
    ::zm::Dev("event: WW item get holdup");
  }
  return true;
}

// TP's look around at a new place (procCoLookAround: the overview tours) ->
// WW's look up (dProcLookUp: lookup, held at its end); TP's startled one (param
// 1, ANM_ODOROKU) -> WW's surprise. False: not looking around.
bool ZmPuppetLookAround(daPy_lk_c* b) {
  if (s_tp.proc != ::daAlink_c::PROC_LOOK_AROUND) {
    return false;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // (JStudio: the tours only)
  if (a == nullptr ||
      a->mDemo.getDemoType() != ::daPy_demo_c::DEMO_TYPE_TOOL_e) {
    return false;
  }
  const daPy_lk_c::daPy_ANM anm = a->mProcVar3.field_0x300e == 0
                                      ? daPy_lk_c::ANM_SURPRISED
                                      : daPy_lk_c::ANM_LOOKUP;
  b->m34C2 = 0;
  if (s_puppet_anm != anm) {
    b->setSingleMoveAnime(anm, 1.0f, 0.0f, -1, 5.0f);
    s_puppet_anm = anm;
    ::zm::Dev("event: WW looks {}",
              anm == daPy_lk_c::ANM_LOOKUP ? "up" : "startled");
  }
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  if (fc.getFrame() >= static_cast<f32>(fc.getEnd()) - 1.0f) {
    fc.setRate(0.0f);
  }
  return true;
}

// TP Link's ground speed -> his animation and its rate (WW's walk and dash at
// their own pace: walk rate 1 at ~8 per frame, dash 1 at ~17)
void ZmPuppetAnime(daPy_lk_c* b, f32 v) {
  int anm;
  f32 rate;
  if (v < 0.6f) {
    anm = daPy_lk_c::ANM_WAITS;
    rate = 1.0f;
  } else if (v < 11.0f) {
    anm = daPy_lk_c::ANM_WALK;
    rate = v / 8.0f;
  } else {
    anm = daPy_lk_c::ANM_DASH;
    rate = v / 17.0f;
  }
  if (!(rate > 0.0f) || rate > 3.0f) {
    rate = 1.0f;
  }
  if (anm != s_puppet_anm) {
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm), rate, 0.0f, -1,
                          5.0f);
    s_puppet_anm = anm;
  } else {
    b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].setRate(rate);
  }
}

// any animation rate gone infinite / NaN stops: J3DFrameCtrl::update loops
// forever on one
void ZmPuppetRates(daPy_lk_c* b) {
  for (J3DFrameCtrl& c : b->mFrameCtrlUnder) {
    if (!std::isfinite(c.getRate()) || !std::isfinite(c.getFrame())) {
      c.setRate(0.0f);
      c.setFrame(0.0f);
    }
  }
  for (J3DFrameCtrl& c : b->mFrameCtrlUpper) {
    if (!std::isfinite(c.getRate()) || !std::isfinite(c.getFrame())) {
      c.setRate(0.0f);
      c.setFrame(0.0f);
    }
  }
}
}  // namespace

// Starts his puppet proc: drawn in TP Link's place while TP's code runs Link.
// FALSE: already in it.
BOOL daPy_lk_c::procZmPuppet_init() {
  if (mCurProc == daPyProc_ZM_PUPPET_e) {
    return FALSE;
  }
  commonProcInit(daPyProc_ZM_PUPPET_e);
  mNormalSpeed = 0.0f;
  speedF = 0.0f;
  s_puppet_anm = -1;
  resetActAnimeUpper(UPPER_MOVE2_e, -1.0f);
  ZmPuppetAnime(this, 0.0f);
  ::zm::Dev("event: WW Link drawn for TP Link");
  return TRUE;
}

// His puppet proc, each event frame: the first part below that takes TP Link's
// proc poses him; with none, his wait / walk / dash by TP Link's ground speed.
BOOL daPy_lk_c::procZmPuppet() {
  // TP's death: WW death anims (death.inc)
  if (!ZmPuppetDead(this, s_tp.proc, s_puppet_anm) &&
      // TP's boss body hang: Morpheel, Argorok's back (hookshot_on_actors.inc)
      !ZmPuppetBosshang(this, s_tp.proc, s_puppet_anm) &&
      // TP's duel / boss demos (duel_demos.inc)
      !ZmPuppetCsduel(this, s_tp.proc, s_tp.param0, s_puppet_anm) &&
      // the Hero's Shade lessons (heros_shade_demos.inc)
      !ZmPuppetShade(this, s_tp.proc, s_tp.param0, s_puppet_anm) &&
      // TP's pedestal, sword / rod revive (master_sword_pedestal.inc)
      !ZmPuppetPedestal(this, s_tp.proc, s_puppet_anm) &&
      // TP's boss demos (boss_demos.inc)
      !ZmPuppetCsboss(this, s_tp.proc, s_puppet_anm) &&
      // TP's sumo (sumo.inc)
      !ZmPuppetSumo(this, s_tp.proc, s_puppet_anm) &&
      // TP's Goron / goat catch (goron_catch.inc)
      !ZmPuppetGoroncatch(this, s_tp.proc, s_puppet_anm) &&
      // TP's ice leaf (snowboard.inc)
      !ZmPuppetBoard(this, s_tp.proc, s_puppet_anm) &&
      // TP's Epona (epona.inc)
      !ZmPuppetHorse(this, s_tp.proc, s_puppet_anm) &&
      // TP's transformation (wolf_transform.inc)
      !ZmPuppetWolf(this, s_tp.proc, s_puppet_anm) &&
      // TP's twilight gate pull-in (twilight_gates.inc)
      !ZmPuppetTwgate(this, s_tp.proc, s_puppet_anm) &&
      // TP's call grass and hawk (call_grass.inc)
      !ZmPuppetWhistle(this, s_tp.proc, s_puppet_anm) &&
      // TP's lava / freezing water (freeze_and_burn.inc)
      !ZmPuppetFreezefire(this, s_tp.proc, s_puppet_anm) &&
      // TP's sand pitfall: on down into the sand (quicksand.inc)
      !ZmPuppetSand(this, s_tp.proc, s_puppet_anm) &&
      // TP's fish-caught scene: holds rod up (fishing_rod.inc)
      !ZmPuppetRod(this, s_tp.proc, s_puppet_anm) &&
      // TP's item show / shop drink (item_handoff.inc)
      !ZmPuppetHandoff(this, s_tp.proc, s_puppet_anm) &&
      // TP's event puts his load down (grab_and_lift.inc)
      !ZmPuppetGrab(this, s_tp.proc, s_puppet_anm) &&
      // TP's doors, chests, item gets, look-arounds and talks (this file)
      !ZmPuppetDoor(this) && !ZmPuppetChest(this) && !ZmPuppetGetItem(this) &&
      !ZmPuppetLookAround(this) && !ZmPuppetTalk(this) &&
      // (switch_monkey_chain.inc)
      !ZmPuppetMonkey(this, s_tp.proc, s_puppet_anm) &&
      // Ganondorf's end (ending_blow.inc)
      !ZmPuppetCutDown(this, s_tp.proc, s_puppet_anm)) {
    m34C2 = 0;
    ZmPuppetAnime(this, mNormalSpeed);
  }
  mNormalSpeed = 0.0f;
  return TRUE;
}

// Each event frame after TP Link's execute (tp_player_hooks.cc): his position
// and facing are TP Link's, his walk speed TP Link's ground speed; his WW frame
// runs (animation, face, hands) and nothing of his moves him
void ZmPuppetFrame(daPy_lk_c* b, ::daAlink_c* tp, f32 tp_speed) {
  s_tp.proc = tp->mProcID;
  ZmTwgateTrace(tp);  // (dev: TP's twilight gate pull-in, twilight_gates.inc)
  s_tp.param0 = tp->mDemo.getParam0();
  s_tp.frame = tp->mUnderFrameCtrl[0].getFrame();
  J3DAnmTransform* anm = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
  s_tp.length = anm != nullptr ? static_cast<f32>(anm->getFrameMax()) : 1.0f;
  // (TP: after the push, the rattle)
  s_tp.lock_rattle = (s_tp.param0 & 4) != 0 && tp->mProcVar0.field_0x3008 == 0;
  if (s_tp.proc == ::daAlink_c::PROC_OPEN_TREASURE) {
    fopAc_ac_c* box = ::fopAcM_getEventPartner(tp);
    s_tp.chest = (box != nullptr && fopAcM_GetName(box) == ::fpcNm_TBOX_e)
                     ? box
                     : nullptr;
    s_tp.chest_shape = s_tp.chest != nullptr
                           ? (static_cast<::daTbox_c*>(box))->getShapeType()
                           : 0;
  }
  // (TP's finish on Ganondorf: WW's own last blow runs instead -
  // duel_demos.inc)
  if (!ZmCsduelFinish(b, s_tp.proc) &&
      b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    b->procZmPuppet_init();
  }
  cXyz pos = tp->current.pos;
  // through a door: TP Link's body (root joint), which moves smoothly - TP
  // moves its position after the body in steps (up to ~35 at a time); his root
  // sits on his position there (root mode 1)
  s16 yaw = tp->shape_angle.y;
  if (s_tp.proc == ::daAlink_c::PROC_OPEN_TREASURE && s_tp.chest_shape != 0 &&
      s_tp.chest != nullptr) {
    // WW dProcOpenTreasure: facing the chest, dist in front of its centre
    // (CHESTDIST tuning: large, big)
    yaw = static_cast<s16>(s_tp.chest->shape_angle.y + 0x8000);
    const f32 d =
        s_tp.chest_shape == 2 ? g_zm_chest_dist[1] : g_zm_chest_dist[0];
    pos.x = s_tp.chest->current.pos.x - d * cM_ssin(yaw);
    pos.z = s_tp.chest->current.pos.z - d * cM_scos(yaw);
  } else if ((s_tp.proc == ::daAlink_c::PROC_DOOR_OPEN && s_tp.param0 != 4 &&
              s_tp.param0 != 5) ||
             s_tp.proc == ::daAlink_c::PROC_OPEN_TREASURE) {
    MtxP tr = tp->mpLinkModel->getAnmMtx(0);
    pos.x = tr[0][3];
    pos.z = tr[2][3];
  }
  // hung from TP's monkey chain (switch_monkey_chain.inc)
  ZmPuppetMonkeyPlace(b, tp, &pos, yaw);
  // thrown up out of TP's lava (freeze_and_burn.inc)
  ZmPuppetFreezefirePlace(b, tp, &pos);
  // TP's sumo moves TP Link's body (sumo.inc)
  ZmPuppetSumoPlace(tp, &pos);
  // TP's ground death moves TP Link's body under camera 9 (death.inc)
  ZmPuppetDeadPlace(tp, &pos);
  // TP's catch and throw move and turn it (goron_catch.inc)
  ZmPuppetGoroncatchPlace(tp, &pos, &yaw);
  ZmCsduelPlace(tp, &pos);  // his last blow on Ganondorf (duel_demos.inc)
  // on TP's Epona: his hips on TP Link's (epona.inc)
  ZmPuppetHorsePlace(tp, &pos, &yaw);
  // riding a boss: tilted with it (hookshot_on_actors.inc)
  ZmPuppetBosshangPlace(b, tp);
  // caught by a TP Deku Baba: drawn up to its mouth (deku_baba_catch.inc)
  ZmPuppetDkcaughtPlace(b, tp);
  b->current.pos = b->old.pos = pos;
  b->shape_angle.y = b->current.angle.y = yaw;
  b->speed = cXyz::Zero;
  b->speedF = 0.0f;
  // (capped in the proc)
  b->mNormalSpeed = (tp_speed >= 0.0f) ? tp_speed : 0.0f;
  // the item-get holdup turns him to the camera (WW dProcGetItem: frames 10-17
  // of itemget take his facing from where he stood to the camera's angle, then
  // he holds it; TP's camera frames his front)
  static s16 s_get_from = 0, s_get_delta = 0;
  static bool s_get_on = false;
  if (s_puppet_anm == daPy_lk_c::ANM_ITEMGET &&
      (s_tp.proc == ::daAlink_c::PROC_GET_ITEM || ZmShadeGiftOn())) {
    const f32 f = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getFrame();
    if (!s_get_on || f < 10.0f) {
      s_get_on = true;
      s_get_from = tp->shape_angle.y;
      camera_class* cam = static_cast<camera_class*>(::dComIfGp_getCamera(0));
      s_get_delta =
          cam != nullptr
              ? static_cast<s16>(tp->shape_angle.y - ::fopCamM_GetAngleY(cam))
              : static_cast<s16>(0);
    }
    s16 turn;
    if (f < 10.0f) {
      turn = 0;
    } else if (f <= 17.0f) {
      const f32 t = (f - 10.0f) / 7.0f;
      turn = s_get_delta > 0x4000
                 ? static_cast<s16>(static_cast<f32>(0x10000 - s_get_delta) * t)
                 : static_cast<s16>(-static_cast<f32>(s_get_delta) * t);
    } else {
      turn = s_get_delta > 0x4000 ? static_cast<s16>(0x10000 - s_get_delta)
                                  : static_cast<s16>(-s_get_delta);
    }
    yaw = static_cast<s16>(s_get_from + turn);
  } else {
    s_get_on = false;
  }
  b->shape_angle.y = b->current.angle.y = yaw;
  ZmPuppetRates(b);
  // a Sol TP Link holds for him: over his head (grab_and_lift.inc)
  ZmPuppetCarry(b, tp, false);
  // TP's prompts kept through his frame (call_grass.inc)
  ZmWhistlePuppetBefore(tp);
  // (and TP's catch prompts: goron_catch.inc)
  ZmGoroncatchPuppetBefore(tp);
  // TP's transformation: its phase and frame (wolf_transform.inc)
  ZmPuppetWolfTp(tp);
  // talking: his head turns to the one he talks to (head_turn.inc)
  ZmHeadturnTalk(b, tp, s_tp.proc);
  b->execute();
  ZmWhistlePuppetAfter(b);  // TP's reed in his hand (call_grass.inc)
  // TP's cutscene / sumo face expressions (cutscene_faces.inc)
  ZmCsFacePuppetAfter(b, tp);
  ZmDeadPuppetAfter(b);  // Epona horseback death face frame (death.inc)
  // the baton in his hand at TP's rod revive (master_sword_pedestal.inc)
  ZmPedestalPuppetAfter(b, tp);
  ZmGoroncatchPuppetAfter();
  // TP's present item on his palm, his bottle (item_handoff.inc)
  ZmHandoffPuppetAfter(b, tp);
  // the Shade's arrow gift: his bow in the raised hand (heros_shade_demos.inc)
  ZmShadePuppetAfter(b);
  ZmPuppetCarry(b, tp, true);
  ZmPuppetHorseAfter(b, tp);  // (epona.inc: his hips measured)
  ZmWolfPuppetAfter(b, tp);  // TP's wolf shell on his head (wolf_transform.inc)
  b->current.pos = b->old.pos = pos;  // (his move and collision step ran)
  b->shape_angle.y = b->current.angle.y = yaw;
  // the item he gets: over his raised (left) hand - TP places it from TP Link's
  // position and facing (d_a_demo_item set_pos), which still face the chest;
  // TP's own fixed-position mode (arg flag 0x8, mOffsetPos) holds it where his
  // hand is
  if (s_tp.proc == ::daAlink_c::PROC_GET_ITEM) {
    fopAc_ac_c* item = ::fopAcM_getItemEventPartner(tp);
    if (item != nullptr && fopAcM_GetName(item) == ::fpcNm_Demo_Item_e) {
      ::daDitem_c* di = static_cast<::daDitem_c*>(item);
      MtxP hand = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
      // (WWHD: beside his raised hand, level with it, toward his head - his
      // right of the left hand)
      const s16 fy = b->shape_angle.y;
      const f32 in_x = -cM_scos(fy) * g_zm_item_get_in,
                in_z = cM_ssin(fy) * g_zm_item_get_in;
      // (on her: epona_story.inc)
      cXyz at(hand[0][3] + in_x,
              hand[1][3] + ZmHstoryItemgetUp(g_zm_item_get_up),
              hand[2][3] + in_z);
      di->field_0x93d |= 0x8;
      di->setOffsetPos(at);
      di->current.pos = at;
      // (his head turn toward it - setNeckAngle with mode flag 0x80 - twisted
      // the HD head away in every variant tried: off until the neck angles are
      // understood for the HD rig)
      g_zm_puppet_look = at;
      g_zm_puppet_look_on = false;
      // (user) only his eyes go up to it: WW's eye scroll (daPy_matAnm_c - what
      // setNeckAngle moves the pupils with), eased in once his arm is up
      if (b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getFrame() >= 11.0f &&
          b->m_tex_eye_scroll[0] && b->m_tex_eye_scroll[1]) {
        daPy_matAnm_c::onEyeMoveFlg();
        daPy_matAnm_c::setMorfFrame(0);
        static f32 s_get_eye = 0.0f;
        cLib_addCalc(&s_get_eye, g_zm_item_eye_up, 0.5f, 0.08f, 0.02f);
        for (int e = 0; e < 2; ++e) {
          b->m_tex_eye_scroll[e]->setNowOffsetY(s_get_eye);
          b->m_tex_eye_scroll[e]->setNowOffsetX(0.0f);
        }
      }
    }
  } else {
    g_zm_puppet_look_on = false;
  }

  s_puppet_yaw = yaw;
}

// setNeckAngle (port rule): during TP's item get he looks up at the item over
// his hand. False: his own look.
bool ZmPuppetLook(daPy_lk_c* b, cXyz* out) {
  if (!g_zm_puppet_look_on || b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return false;
  }
  *out = g_zm_puppet_look;
  return true;
}

// Returns whether `b` (may be null) is in his puppet proc.
bool ZmPuppetOn(daPy_lk_c* b) {
  return b != nullptr && b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e;
}

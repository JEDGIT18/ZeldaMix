// TP's sumo for WW Link (user, 2026-10-17): TP's logic, WW's look. Included in
// player_unit.cc inside namespace ww, after clothes.inc and before
// event_puppet.inc.
//
// TP (d_a_alink_sumou.inc, d_a_npc_wrestler.cpp): the wrestler (Bo in his
// house: type 0; Gor Coron at the Goron Mines' gate: type 1) starts the match
// from its talk event: setSumouReady (TP Link mMode 1 = SMODE_SUMO_READY, the
// wrestler kept in mCargoCarryAcKeep) -> procSumouReadyInit (from TP's demo /
// wait code). From there TP Link's procs run the bout - PROC_SUMOU_READY
// (squat, A/B accepted from mode 2, "hakkeyoi" at mode 3), SIDE_MOVE (stick:
// side steps around the opponent), ACTION (A = grab / tackle, B = slap; what
// happens depends on the wrestler's action and both sides' modes), MOVE
// (locked: mash A to push, the opponent pushes back), STAGGER (slapped: 30
// frames), WIN_LOSE (the wrestler sets mMode 0xB-0xE). The wrestler reads TP
// Link's mMode (checkSumou*), his animation frame (getBaseAnimeFrame, it syncs
// its own) and his feet (ring-out). Against a Goron without Iron Boots every
// push fails (checkEquipHeavyBoots). Bo's matches put TP Link in his sumo
// outfit (wrestler setClothesChange(1) -> FLG2_UNK_200000 -> changeLink:
// alSumou model, FLG2_UNK_80000), which TP draws without sword or shield
// (checkSwordDraw / checkShieldDraw: FLG2_UNK_2080000 / 4080000).
//
// Here TP's own code runs Link for the whole bout (tp_player_hooks.cc: handoff
// "sumo", like the board and the horse) and WW Link is drawn in TP Link's place
// (the event_puppet.inc puppet) with the WW animation closest to each TP sumo
// pose, held at TP's frame scaled to WW's length, so TP's timing - which the
// wrestler follows - shows. In TP's sumo outfit he wears the optional sumo body
// (wwhd_converter/convert.cc SumoPack: BigSharkZ's "Vacation Link" bare chest,
// arms and blue shorts, appended to cl as zm_sumo_*; HD's tunic, hat, belt and
// sleeves hidden, his casual hair) and, as TP, no sword or shield.

namespace {
bool s_sm_shown = false;         // drawn on TP's sumo procs last frame
int s_sm_tp_anm = -1;            // the TP sumo animation shown (ANM_SUMOU_*)
daPy_lk_c* s_sm_body = nullptr;  // his body (for his voice)

// Returns true for TP's sumo procs (PROC_SUMOU_READY to PROC_SUMOU_SHIKO).
bool ZmSumoProc(int p) {
  return p >= ::daAlink_c::PROC_SUMOU_READY &&
         p <= ::daAlink_c::PROC_SUMOU_SHIKO;
}

// The WW animation for each TP sumo animation: TP's frames map onto [from, to]
// of the WW animation's length (to < from plays it backwards)
struct ZmSumoPose {
  int tp;
  int ww;
  f32 from, to;
  const char* what;
};
// The table; a TP animation not in it shows row 2, the stance.
constexpr ZmSumoPose kSumoPoses[] = {
    {::daAlink_c::ANM_SUMOU_MIAU, daPy_lk_c::ANM_CROUCH, 0.0f, 1.0f,
     "squat (miau)"},
    {::daAlink_c::ANM_SUMOU_HAKEYOI, daPy_lk_c::ANM_WAITPUSHPULL, 0.0f, 1.0f,
     "up into the stance (hakkeyoi)"},
    {::daAlink_c::ANM_SUMOU_FIGHT_WAIT, daPy_lk_c::ANM_WAITPUSHPULL, 0.0f, 1.0f,
     "stance"},
    {::daAlink_c::ANM_SUMOU_FIGHT_STEP_LEFT, daPy_lk_c::ANM_ATNWLS, 0.0f, 1.0f,
     "side step left"},
    {::daAlink_c::ANM_SUMOU_FIGHT_STEP_RIGHT, daPy_lk_c::ANM_ATNWRS, 0.0f, 1.0f,
     "side step right"},
    {::daAlink_c::ANM_SUMOU_FIGHT_STEP, daPy_lk_c::ANM_ATNWLS, 0.0f, 1.0f,
     "side step"},
    {::daAlink_c::ANM_SUMOU_TACKLE, daPy_lk_c::ANM_WALKPUSH, 0.0f, 1.0f,
     "tackle"},
    {::daAlink_c::ANM_SUMOU_TACKLE_GORON, daPy_lk_c::ANM_WALKPUSH, 0.0f, 1.0f,
     "tackle (Goron)"},
    {::daAlink_c::ANM_SUMOU_DODGE_TACKLE, daPy_lk_c::ANM_WALKPUSH, 0.0f, 1.0f,
     "tackle past a slap"},
    {::daAlink_c::ANM_SUMOU_TACKLE_MISS, daPy_lk_c::ANM_SLIP, 0.0f, 1.0f,
     "tackle misses"},
    {::daAlink_c::ANM_SUMOU_TACKLE_SHOCK, daPy_lk_c::ANM_DAMF, 0.0f, 1.0f,
     "tackled"},
    {::daAlink_c::ANM_SUMOU_TACKLE_WAIT, daPy_lk_c::ANM_WALKPUSH, 0.0f, 1.0f,
     "locked, pushing"},
    {::daAlink_c::ANM_SUMOU_TACKLE_WAIT_GORON, daPy_lk_c::ANM_WALKPUSH, 0.0f,
     1.0f, "locked, pushing (Goron)"},
    {::daAlink_c::ANM_SUMOU_TACKLE_STAGGER, daPy_lk_c::ANM_WALKPULL, 0.0f, 1.0f,
     "locked, pushed back"},
    {::daAlink_c::ANM_SUMOU_TACKLE_STAGGER_GORON, daPy_lk_c::ANM_WALKPULL, 0.0f,
     1.0f, "locked, pushed back (Goron)"},
    {::daAlink_c::ANM_SUMOU_TACKLE_SHOCK_RETURN, daPy_lk_c::ANM_DAMF, 0.0f,
     1.0f, "tackles clash"},
    {::daAlink_c::ANM_SUMOU_PUNCH, daPy_lk_c::ANM_CUTF, 0.0f, 1.0f, "slap"},
    {::daAlink_c::ANM_SUMOU_PUNCH_MISS_SHOCK, daPy_lk_c::ANM_DAMF, 0.0f, 1.0f,
     "slap into a tackle"},
    {::daAlink_c::ANM_SUMOU_PUNCH_MISS_SHOCK_RETURN, daPy_lk_c::ANM_DAMF, 0.0f,
     1.0f, "slaps clash"},
    {::daAlink_c::ANM_SUMOU_PUNCH_SHOCK, daPy_lk_c::ANM_DAM, 0.0f, 1.0f,
     "slapped"},
    {::daAlink_c::ANM_SUMOU_STAGGER, daPy_lk_c::ANM_LANDDAMA, 0.0f, 1.0f,
     "dazed"},
    {::daAlink_c::ANM_SUMOU_PUSH_BACK, daPy_lk_c::ANM_GRABTHROW, 0.0f, 1.0f,
     "shoves free"},
    {::daAlink_c::ANM_SUMOU_PULL_BACK, daPy_lk_c::ANM_WALKPULL, 0.0f, 1.0f,
     "shoved off"},
    {::daAlink_c::ANM_SUMOU_PULL_BACK_GORON, daPy_lk_c::ANM_WALKPULL, 0.0f,
     1.0f, "shoved off (Goron)"},
    {::daAlink_c::ANM_SUMOU_WIN, daPy_lk_c::ANM_GRABTHROW, 0.0f, 1.0f,
     "win: last shove"},
    {::daAlink_c::ANM_SUMOU_WIN_GORON, daPy_lk_c::ANM_GRABTHROW, 0.0f, 1.0f,
     "win: last shove (Goron)"},
    {::daAlink_c::ANM_SUMOU_LOSE, daPy_lk_c::ANM_DAMFB, 0.0f, 1.0f,
     "lose: thrown back"},
    {::daAlink_c::ANM_SUMOU_LOSE_GORON, daPy_lk_c::ANM_DAMFB, 0.0f, 1.0f,
     "lose: thrown back (Goron)"},
    {::daAlink_c::ANM_SUMOU_KNOCKED_DOWN, daPy_lk_c::ANM_DAMFB, 1.0f, 1.0f,
     "down"},
    {::daAlink_c::ANM_SUMOU_GET_UP, daPy_lk_c::ANM_DAMFFUP, 7.0f / 37.0f, 1.0f,
     "gets up"},
    {::daAlink_c::ANM_SUMOU_SHIKO, daPy_lk_c::ANM_SETBOOTS, 0.0f, 1.0f,
     "stomp (shiko)"},
    {::daAlink_c::ANM_SUMOU_SHIKO_WAIT, daPy_lk_c::ANM_WAITPUSHPULL, 0.0f, 1.0f,
     "after the stomp"},
};

// Poses that do not follow TP's frame in proportion (user, 2026-11-24: he
// floated through the stomp and hung upright in the fall): the stomp, played at
// WW's own pace so it lands on TP's (its frame 127), and the loss - thrown off
// backwards as WW throws him (procLargeDamage: DAMFF tipped back, then flat on
// his back, DAMFFUP from its frame 7). False: in proportion.
constexpr f32 kShikoLand = 127.0f, kLoseLand = 37.0f;
// the loss: 0 standing .. 1 on his back (his place follows TP's root joint:
// ZmPuppetSumoPlace)
f32 s_sm_lie = 0.0f;
// The loss: he lies on the floor (his height then the floor's).
bool s_sm_landed = false;
// For the poses not in proportion (the stomp, the loss, knocked down): sets
// `ww`, `frame` and `tip` (his tilt back) for TP's animation `tp_anm` at TP's
// frame `f` and returns true. Returns false for the others, with `tip` 0.
bool ZmSumoOwn(int tp_anm, f32 f, int* ww, f32* frame, s16* tip) {
  *tip = 0;
  switch (tp_anm) {
    case ::daAlink_c::ANM_SUMOU_SHIKO:
      // (user's pick, 2026-11-25: heavy steps, then WW's power-up brace, its
      // arms up on TP's stomp)
      if (f < kShikoLand - 45.0f) {
        *ww = daPy_lk_c::ANM_WALKHBOOTS;
        *frame = std::fmod(f, 33.0f);
      } else {
        *ww = daPy_lk_c::ANM_POWUP;
        *frame = f - (kShikoLand - 45.0f);
      }
      return true;
    case ::daAlink_c::ANM_SUMOU_LOSE:
    case ::daAlink_c::ANM_SUMOU_LOSE_GORON:
      if (f < kLoseLand) {
        // (eased: a slap throws him from TP's frame 24 on at once)
        cLib_chaseF(&s_sm_lie,
                    std::clamp((f - 14.0f) / (kLoseLand - 14.0f), 0.0f, 1.0f),
                    0.1f);
        s_sm_landed = false;
        *ww = daPy_lk_c::ANM_DAMFF;
        *frame = 0.0f;
        *tip = static_cast<s16>(-16383.0f * s_sm_lie);
      } else {
        s_sm_lie = 1.0f;
        s_sm_landed = true;
        *ww = daPy_lk_c::ANM_DAMFFUP;
        *frame = std::min(f - kLoseLand, 7.0f);
      }
      return true;
    case ::daAlink_c::ANM_SUMOU_KNOCKED_DOWN:
      s_sm_lie = 1.0f;
      s_sm_landed = true;
      *ww = daPy_lk_c::ANM_DAMFFUP;
      *frame = 7.0f;
      return true;
    default: return false;
  }
}

// TP Link's sumo animation now (his under animation's resource), or -1
int ZmSumoTpAnime(::daAlink_c* a) {
  const u16 idx = a->mUnderAnmHeap[0].getIdx();
  for (const ZmSumoPose& p : kSumoPoses) {
    const ::daAlink_BckData* d =
        a->getMainBckData(static_cast<::daAlink_c::daAlink_ANM>(p.tp));
    if (d != nullptr && (d->m_underID & 0xFFF) == idx) {
      return p.tp;
    }
  }
  // (what TP's sumo procs say they set)
  const int f = static_cast<int>(a->field_0x3198);
  for (const ZmSumoPose& p : kSumoPoses) {
    if (p.tp == f) {
      return f;
    }
  }
  return -1;
}

// Returns true when `md` (may be null) has a material named `name`.
bool ZmHasMaterial(J3DModelData* md, const char* name) {
  JUTNameTab* names = md ? md->getMaterialName() : nullptr;
  if (!names) {
    return false;
  }
  for (u16 i = 0; i < md->getMaterialNum(); ++i) {
    if (std::strcmp(names->getName(i), name) == 0) {
      return true;
    }
  }
  return false;
}
}  // namespace

// TP Link wears TP's sumo outfit (Bo's matches): TP draws no sword or shield
// then
bool ZmSumoOutfit() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && a->checkNoResetFlg2(::daPy_py_c::FLG2_UNK_80000);
}

// Every frame from ZmArmourTunic (clothes.inc), after his clothes: in TP's
// sumo outfit, with the sumo pack converted into cl, his bare body (zm_sumo_*)
// instead of HD's tunic body, sleeves, legs and back strap; no hat or buckle,
// his casual hair (katsura). Without the pack his own clothes stay.
void ZmSumoLook(daPy_lk_c* b) {
  J3DModelData* md = b->mpCLModelData;
  static J3DModelData* s_md = nullptr;
  static bool s_pack = false;
  if (md != s_md) {
    s_md = md;
    s_pack = ZmHasMaterial(md, "zm_sumo_body");
    ::zm::Dev("sumo: body pack {}",
              s_pack ? "in cl (zm_sumo_*)"
                     : "not installed (his own clothes in sumo)");
  }
  if (!s_pack) {
    return;
  }
  const bool on = ZmSumoOutfit();
  static int s_was = -1;
  if (on) {
    // (his hair: the draw list's katsura)
    b->onNoResetFlg1(daPy_lk_c::daPyFlg1_CASUAL_CLOTHES);
    ShowMaterial(md, "ear_3_", false);  // his hat
    ShowMaterial(md, "ear_8_", false);  // his belt buckle
  }
  for (const char* hd : {"ear", "sleeve", "ear_4_", "podA"}) {
    ShowMaterial(md, hd, !on);
  }
  for (const char* sm :
       {"zm_sumo_ears", "zm_sumo_body", "zm_sumo_arms", "zm_sumo_legs"}) {
    ShowMaterial(md, sm, on);
  }
  if (static_cast<int>(on) != s_was) {
    s_was = static_cast<int>(on);
    ::zm::Dev("sumo: {}",
              on ? "TP's sumo outfit - bare body (Vacation Link pack)"
                 : "own clothes");
  }
}

// The puppet (event_puppet.inc procZmPuppet) on TP's sumo procs: the WW pose
// for TP's sumo animation at TP's frame. Also keeps his clothes right on every
// puppet frame (TP's events change them for the bout). False: TP Link isn't
// wrestling.
bool ZmPuppetSumo(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  s_sm_body = b;
  // (his clothes run in his own frames only: TP's events dress him for the
  // bout)
  ZmArmourTunic(b);
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  s_sm_shown = a != nullptr && ZmSumoProc(tp_proc);
  if (!s_sm_shown) {
    if (s_sm_tp_anm != -1) {
      b->m34F2 = 0;
    }
    s_sm_tp_anm = -1;
    return false;
  }
  const int tp_anm = ZmSumoTpAnime(a);
  const ZmSumoPose* pose = &kSumoPoses[2];  // (unknown: the stance)
  for (const ZmSumoPose& p : kSumoPoses) {
    if (p.tp == tp_anm) {
      pose = &p;
    }
  }
  // TP's procs place TP Link's body (its root joint, below): his root stays on
  // that place (root mode 1, as through doors), so WW's root motion doesn't
  // move him a second time
  b->m34C2 = 1;
  if (tp_anm != ::daAlink_c::ANM_SUMOU_LOSE &&
      tp_anm != ::daAlink_c::ANM_SUMOU_LOSE_GORON) {
    s_sm_lie = 0.0f;
  }
  s_sm_landed = tp_anm == ::daAlink_c::ANM_SUMOU_GET_UP;
  int ww = pose->ww;
  f32 own = -1.0f;
  s16 tip = 0;
  if (!ZmSumoOwn(tp_anm, a->mUnderFrameCtrl[0].getFrame(), &ww, &own, &tip)) {
    own = -1.0f;
  }
  const s16 old_tip = b->m34F2;
  b->m34F2 = tip;  // (WW's throw tips him back: joint 0)
  if (puppet_anm != ww || (tp_anm != s_sm_tp_anm && own < 0.0f)) {
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(ww), 0.0f, 0.0f, -1,
                          4.0f);
    // (the blend starts tipped, as in WW's procLargeDamageUp_init)
    if (old_tip != 0) {
      b->setOldRootQuaternion(old_tip, 0, 0);
    }
    puppet_anm = ww;
    ::zm::Dev(
        "sumo: TP {:#x} f {:.0f} -> WW {:#x} ({}), TP proc {:#x} mode {:#x}",
        tp_anm, a->mUnderFrameCtrl[0].getFrame(), ww, pose->what, tp_proc,
        static_cast<int>(a->mMode));
  }
  s_sm_tp_anm = tp_anm;
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  const f32 end = static_cast<f32>(fc.getEnd());
  J3DAnmTransform* tp_pack = a->getNowAnmPackUnder(::daAlink_c::UNDER_0);
  const f32 tp_len =
      tp_pack != nullptr ? static_cast<f32>(tp_pack->getFrameMax()) : 1.0f;
  f32 t = tp_len > 1.0f ? a->mUnderFrameCtrl[0].getFrame() / tp_len : 0.0f;
  if (!(t >= 0.0f)) {
    t = 0.0f;
  }
  if (t > 1.0f) {
    t = 1.0f;
  }
  f32 f = own >= 0.0f ? own : (pose->from + (pose->to - pose->from) * t) * end;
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

// ZmPuppetFrame: on TP's sumo procs his place is TP Link's body (root joint)
// - TP's sumo animations carry TP Link's body away from his position (thrown
// out of the ring, shoved back)
void ZmPuppetSumoPlace(::daAlink_c* tp, cXyz* pos) {
  if (tp == nullptr || !ZmSumoProc(tp->mProcID) || tp->mpLinkModel == nullptr) {
    return;
  }
  // (not the stomp: TP's root sways over his standing leg there, and WW's stomp
  // stands on both - he slid)
  if (s_sm_tp_anm == ::daAlink_c::ANM_SUMOU_SHIKO ||
      s_sm_tp_anm == ::daAlink_c::ANM_SUMOU_SHIKO_WAIT) {
    return;
  }
  MtxP root = tp->mpLinkModel->getAnmMtx(0);
  pos->x = root[0][3];
  pos->z = root[2][3];
  // thrown off: TP's root is 102 over his feet standing, 20 lying (TP's
  // position itself jumps up 70 at the start of the throw:
  // d_a_alink_sumou.inc:818); on the floor, the floor's
  if (s_sm_landed) {
    if (const f32 g = tp->mLinkAcch.GetGroundH(); g > -1.0e8f) {
      pos->y = g;
    }
  } else if (s_sm_tp_anm == ::daAlink_c::ANM_SUMOU_LOSE ||
             s_sm_tp_anm == ::daAlink_c::ANM_SUMOU_LOSE_GORON) {
    pos->y = root[1][3] - 102.0f + 82.0f * s_sm_lie;
  }
}

// ww_link/tp_world/sumo.cc: TP Link's sumo voice -> his own WW voice
// (sheets/ww_voices.json), while TP's code wrestles for him. True: played (TP's
// is dropped).
bool ZmSumoTpVoice(u32 tp_voice) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || s_sm_body == nullptr ||
      !(a->getSumouMode() || ZmSumoProc(a->mProcID))) {
    return false;
  }
  int v;
  switch (tp_voice) {
    // slap: his attack shout
    case ::Z2SE_AL_V_SUMO_HARITE_ATK: v = 0; break;
    // tackle: his big swing shout
    case ::Z2SE_AL_V_SUMO_TUCKLE_ATK: v = 1; break;
    // the winning shove
    case ::Z2SE_AL_V_SUMO_PUSH_LAST: v = 1; break;
    // pushing: his push / pull effort
    case ::Z2SE_AL_V_SUMO_PUSH: v = 19; break;
    case ::Z2SE_AL_V_SUMO_HOLD_BACK: v = 19; break;
    case ::Z2SE_AL_V_SUMO_SHIKO: v = 0; break;       // the stomp
    case ::Z2SE_AL_V_SUMO_HARITE_DMG: v = 2; break;  // slapped: his damage cry
    case ::Z2SE_AL_V_SUMO_HOLDED: v = 2; break;      // caught by a tackle
    case ::Z2SE_AL_V_SUMO_PUSHED_BACK: v = 2; break;
    // thrown out: his big damage cry
    case ::Z2SE_AL_V_SUMO_FALL_LOSE: v = 3; break;
    default: return false;
  }
  s_sm_body->voiceStart(static_cast<u32>(v));
  ::zm::Dev("sumo: TP voice {:#x} -> WW voice {}", tp_voice, v);
  return true;
}

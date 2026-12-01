// TP's transformation into Wolf Link and back, with WW Link drawn in TP Link's
// place (user 2026-10-29: the wolf stays TP's wolf, model and play; only the
// change itself is ours). LOOK = WW, LOGIC = TP. Included in player_unit.cc
// inside namespace ww.
//
// TP (d_a_alink.cpp procCoMetamorphoseInit / procCoMetamorphose,
// PROC_METAMORPHOSE 0x14d):
//  - Link -> wolf: ANM_TRANSFORM_TO_WOLF (he hunches in pain and drops to all
//    fours) + setMetamorphoseModel(TRUE): TP's AL_WF shell (the wolf growing
//    out of him, bck WFCHANGEATOW) on his joint 4. TevColor (TP's draw:
//    mProcVar3.field_0x300e; his materials add it x4, -64 = black, +64 = white)
//    goes 0 -> -15 over frames 0-9, -15 -> -64 over 9-14: a black silhouette.
//    At the animation's end: mClothesChangeWaitTimer 4 - TP draws only
//    WL_CHANGE (a black wolf) while it swaps the archives (loadModelDVD), then
//    the wolf, -64 -> 0 over 26 frames.
//  - Wolf -> Link: WANM_TRANSFORM_TO_HUMAN (the wolf goes black, -64 over 14
//    frames), WL_CHANGE 4 frames, then ANM_TRANSFORM_TO_HUMAN (TP Link rises
//    from all fours) + AL_WF (bck WFCHANGEWTOA: a white wolf shrinking into
//    him), TevColor +64 -> +15 over frames 0-14, -> 0 over 14-19: TP Link out
//    of a white flash.
//  - mProcVar5.field_0x3012: 0 before the swap, 1 after;
//    mProcVar1.field_0x300a: done (TP waits for the event's end).
// Here (TP runs it all; tp_player_hooks.cc hands off "event" / "transform" and
// draws, event_puppet.inc puppets him):
//  - his pose: WW animations held at frames spread over TP's frames (WOLFTO /
//    WOLFBACK, user picks);
//  - his colour: TP's TevColor on his materials (x4: his toon materials add C0
//    once), eyes and brows hidden while he is mostly black / white (their masks
//    add no C0); TP's AL_WF shell and WL_CHANGE drawn as TP does
//    (tp_player_hooks.cc zm_wolf_draw);
//  - Dusklight's Quick Transform (R+Y, handleQuickTransform) and TP's forced
//    change (kytag12 mist, ERFLG0_FORCE_WOLF_CHANGE -> checkGroundSpecialMode)
//    on his state: TP's own rules, TP's own init.
//
// dev tuning (live tuning file ZM_DEV_LANTERN_FILE, re-read every 30 frames):
//   WOLFTO=anm,from,to,tp_from,tp_to[,anm,from,to,tp_from,tp_to ...]
//                       his pose on the way to the wolf: from TP frame tp_from
//                       that WW animation (hex or decimal) moves from frame
//                       'from' to 'to' (either < 0: its end) by TP frame tp_to
//                       (held there)
//   WOLFBACK=...        the same on the way back (TP's human frames)
//   WOLFMORF=n          blend frames between segments (default 3)
//   WOLFDBG=1           per-frame trace (TP phase, frame, colour, his animation
//                       and frame)
//   WOLFFORCE=n         a new n requests TP's forced change once, as
//                       d_a_kytag12's mist does (onForceWolfChange)

// WOLFSHELL (ZmWolfPuppetAfter)
f32 g_zm_wolf_shell[4] = {6.0f, 16.0f, 4.0f, 16.0f};
// WOLFSHELLHIDE=from,to,head: on the way back TP's shell shrinks away over TP
// frames from -> to (TP's stays inside TP Link's big head and back, barely
// seen; on his small head it showed as a grey block until the proc's end) and
// is scaled to 'head' x while on his head
f32 g_zm_wolf_shell_hide[3] = {6.0f, 12.0f, 0.6f};
bool g_zm_wolf_shell_off = false;  // (tp_player_hooks.cc: TP's shell not drawn)
// WOLFCROUCH=from,morf: R+Y from his R crouch: the pain crouch starts at its
// crouched frame 'from' (frames 0-5 stand him up, arms raised: he bobbed up out
// of the crouch) with a longer blend from his crouch
f32 g_zm_wolf_crouch[2] = {6.0f, 5.0f};
// WOLFLOAD=x,y,z: where his load is let go at the change, from his feet in his
// facing (x: TP's +x at facing 0; y < 0: his hands' height). Default: TP Link's
// hold point across (3, 1), dropped from his hands' height (LIFT critic r2:
// from TP's 181, over TP Link's taller head, the load popped up a Sol's height
// on the let-go frame) - one rule for every load
f32 g_zm_wolf_load[3] = {3.0f, -1.0f, 1.0f};

namespace {
// One pose segment of a WOLFTO / WOLFBACK line: WW animation `anm` from frame
// `from` to `to` (< 0: its end) over TP frames `tp_from` to `tp_to`.
struct ZmWolfSeg {
  int anm = -1;
  f32 from = 0.0f, to = 0.0f, tp_from = 0.0f, tp_to = 1.0f;
};
constexpr int kZmWolfSegMax = 4;  // segments a line may give
// the user's picks (2026-10-29, proposals A): to the wolf WW's hard-landing
// pain crouch held over TP frames 0-14, back the rise from it over TP frames
// 2-18
ZmWolfSeg s_wf_to[kZmWolfSegMax] = {
    {daPy_lk_c::ANM_LANDDAMA, 0.0f, -1.0f, 0.0f, 14.0f}};
int s_wf_to_n = 1;  // segments in use
ZmWolfSeg s_wf_back[kZmWolfSegMax] = {
    {daPy_lk_c::ANM_LANDDAMAST, 0.0f, -1.0f, 2.0f, 18.0f}};
int s_wf_back_n = 1;  // segments in use
// The built-in segments, kept at the first tuning read to put back when a line
// goes; their counts are 0 until then.
ZmWolfSeg s_wf_to_def[kZmWolfSegMax], s_wf_back_def[kZmWolfSegMax];
int s_wf_to_def_n = 0, s_wf_back_def_n = 0;
f32 s_wf_morf = 3.0f;  // WOLFMORF: blend frames between segments
// WOLFFORCE=n: TP's forced change requested once per new n (lab)
int s_wf_force = 0, s_wf_force_done = 0;
// WOLFDBG: 1 the per-frame trace, 2 also TP Link's place and load
// (ZmWolfTraceTp).
int s_wf_dbg = 0;

// TP Link's transformation this frame (ZmPuppetWolfTp, before his frame)
struct ZmWolfTp {
  bool on = false;    // PROC_METAMORPHOSE, TP Link human (the wolf is TP's own)
  bool back = false;  // after the swap: wolf -> Link
  bool done = false;  // TP waits for the event's end
  f32 frame = 0.0f;   // TP Link's animation frame
  int seg = -1;       // the segment he plays
  bool from_crouch = false;  // started from his R crouch (Quick Transform)
};
ZmWolfTp s_wf;

// Reads up to kZmWolfSegMax segments of five numbers (hex with 0x, else
// decimal) from `s` into `out`; returns how many were complete.
int ZmWolfParse(const char* s, ZmWolfSeg* out) {
  f32 v[kZmWolfSegMax * 5];
  int n = 0;
  while (*s && n < kZmWolfSegMax * 5) {
    char* e = nullptr;
    const f32 x = (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
                      ? static_cast<f32>(std::strtol(s, &e, 16))
                      : std::strtof(s, &e);
    if (e == s) {
      break;
    }
    v[n++] = x;
    s = e;
    while (*s == ',' || *s == ' ' || *s == ';') {
      ++s;
    }
  }
  const int segs = n / 5;
  for (int i = 0; i < segs; ++i) {
    out[i] = {static_cast<int>(v[i * 5]), v[i * 5 + 1], v[i * 5 + 2],
              v[i * 5 + 3], v[i * 5 + 4]};
  }
  return segs;
}

// Reads the WOLF* lines of the tuning file every 30 frames. WOLFTO, WOLFBACK,
// WOLFMORF and WOLFDBG go back to their defaults when their line is gone; the
// others keep their last values.
void ZmWolfDevRead() {
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_tick = 0;
  if (s_file == nullptr || (s_tick++ % 30) != 0) {
    return;
  }
  if (s_wf_to_def_n == 0) {  // (the built-in poses, put back when a line goes)
    std::memcpy(s_wf_to_def, s_wf_to, sizeof(s_wf_to));
    std::memcpy(s_wf_back_def, s_wf_back, sizeof(s_wf_back));
    s_wf_to_def_n = s_wf_to_n;
    s_wf_back_def_n = s_wf_back_n;
  }
  FILE* f = std::fopen(s_file, "r");
  if (f == nullptr) {
    return;
  }
  char line[200];
  bool to = false, back = false;
  s_wf_morf = 3.0f;
  s_wf_dbg = 0;
  while (std::fgets(line, sizeof(line), f)) {
    if (std::strncmp(line, "WOLFTO=", 7) == 0) {
      const int n = ZmWolfParse(line + 7, s_wf_to);
      if (n > 0) {
        s_wf_to_n = n;
        to = true;
      }
      continue;
    }
    if (std::strncmp(line, "WOLFBACK=", 9) == 0) {
      const int n = ZmWolfParse(line + 9, s_wf_back);
      if (n > 0) {
        s_wf_back_n = n;
        back = true;
      }
      continue;
    }
    if (std::sscanf(line, "WOLFMORF=%f", &s_wf_morf) == 1) {
      continue;
    }
    if (std::sscanf(line, "WOLFDBG=%d", &s_wf_dbg) == 1) {
      continue;
    }
    if (std::sscanf(line, "WOLFFORCE=%d", &s_wf_force) == 1) {
      continue;
    }
    if (std::sscanf(line, "WOLFSHELL=%f,%f,%f,%f", &g_zm_wolf_shell[0],
                    &g_zm_wolf_shell[1], &g_zm_wolf_shell[2],
                    &g_zm_wolf_shell[3]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "WOLFSHELLHIDE=%f,%f,%f", &g_zm_wolf_shell_hide[0],
                    &g_zm_wolf_shell_hide[1], &g_zm_wolf_shell_hide[2]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "WOLFCROUCH=%f,%f", &g_zm_wolf_crouch[0],
                    &g_zm_wolf_crouch[1]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "WOLFLOAD=%f,%f,%f", &g_zm_wolf_load[0],
                    &g_zm_wolf_load[1], &g_zm_wolf_load[2]) >= 1) {
      continue;
    }
  }
  std::fclose(f);
  if (!to) {
    std::memcpy(s_wf_to, s_wf_to_def, sizeof(s_wf_to));
    s_wf_to_n = s_wf_to_def_n;
  }
  if (!back) {
    std::memcpy(s_wf_back, s_wf_back_def, sizeof(s_wf_back));
    s_wf_back_n = s_wf_back_def_n;
  }
}
}  // namespace

// Each puppet frame before his WW frame (event_puppet.inc): what TP's
// transformation does now
void ZmPuppetWolfTp(::daAlink_c* tp) {
  ZmWolfDevRead();
  const bool on =
      tp->mProcID == ::daAlink_c::PROC_METAMORPHOSE && !tp->checkWolf();
  if (on && !s_wf.on) {
    ::zm::Dev(
        "wolf: TP transformation with WW Link ({}, demo mode {}, param0 {})",
        tp->mProcVar5.field_0x3012 ? "back to Link" : "to the wolf",
        static_cast<int>(tp->mDemo.getDemoMode()),
        static_cast<int>(tp->mDemo.getParam0()));
  }
  s_wf.on = on;
  if (!on) {
    s_wf.seg = -1;
    s_wf.from_crouch = false;
    g_zm_wolf_shell_off = false;
    return;
  }
  s_wf.back = tp->mProcVar5.field_0x3012 != 0;
  s_wf.done = tp->mProcVar1.field_0x300a != 0;
  s_wf.frame = tp->mUnderFrameCtrl[0].getFrame();
  if (s_wf_dbg) {
    J3DAnmTransform* anm = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    ::zm::Dev("wolf: TP {} frame {:.1f}/{} colour {} timer {} done {}",
              s_wf.back ? "back" : "to", s_wf.frame,
              anm ? static_cast<int>(anm->getFrameMax()) : -1,
              static_cast<int>(tp->mProcVar3.field_0x300e),
              static_cast<int>(tp->mClothesChangeWaitTimer),
              static_cast<int>(s_wf.done));
  }
}

// His pose in TP's transformation (procZmPuppet). False: not transforming (or
// TP waits: his wait stance).
bool ZmPuppetWolf(daPy_lk_c* b, int proc, int& cur_anm) {
  if (!s_wf.on || proc != ::daAlink_c::PROC_METAMORPHOSE || s_wf.done) {
    return false;
  }
  const ZmWolfSeg* segs = s_wf.back ? s_wf_back : s_wf_to;
  const int n = s_wf.back ? s_wf_back_n : s_wf_to_n;
  if (n <= 0) {
    return false;
  }
  int i = 0;
  while (i + 1 < n && s_wf.frame >= segs[i + 1].tp_from) {
    ++i;
  }
  const ZmWolfSeg& s = segs[i];
  if (s.anm < 0 || s.anm >= daPy_lk_c::ANM_TAKTCHISIN + 1) {
    return false;
  }
  b->m34C2 = 1;  // (his root on TP Link's place: no root motion)
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  const int key = (s_wf.back ? 0x10000 : 0) | (i << 12) | s.anm;
  // (from his R crouch: the pain crouch from its crouched part, blended from
  // his crouch - no stand-up bob)
  const bool crouch_start = s_wf.from_crouch && !s_wf.back && i == 0;
  if (s_wf.seg != key || cur_anm != s.anm) {
    const f32 morf = s_wf.seg == -1
                         ? (crouch_start ? g_zm_wolf_crouch[1] : 2.0f)
                         : s_wf_morf;
    b->setSingleMoveAnime(
        static_cast<daPy_lk_c::daPy_ANM>(s.anm), 0.0f,
        crouch_start ? g_zm_wolf_crouch[0] : (s.from < 0.0f ? 0.0f : s.from),
        -1, morf);
    cur_anm = s.anm;
    s_wf.seg = key;
    ::zm::Dev(
        "wolf: WW pose {:#x} frames {:.0f}-{:.0f} (of {}) over TP {} frames {:.0f}-{:.0f}",
        s.anm, s.from, s.to, static_cast<int>(fc.getEnd()),
        s_wf.back ? "back" : "to", s.tp_from, s.tp_to);
  }
  const f32 span = s.tp_to - s.tp_from;
  f32 t = span > 0.0f ? (s_wf.frame - s.tp_from) / span : 1.0f;
  t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
  const f32 end = static_cast<f32>(fc.getEnd());
  // (< 0: its last frame)
  const f32 from = crouch_start ? g_zm_wolf_crouch[0]
                                : (s.from < 0.0f ? end - 1.0f : s.from),
            to = s.to < 0.0f ? end - 1.0f : s.to;
  f32 f = from + (to - from) * t;
  if (!(f >= 0.0f)) {
    f = 0.0f;
  }
  if (f > end - 0.01f) {
    f = end - 0.01f;
  }
  fc.setFrame(f);
  fc.setRate(0.0f);
  if (s_wf_dbg) {
    ::zm::Dev("wolf: WW {:#x} frame {:.1f}", s.anm, f);
  }
  return true;
}

// After his puppet frame (event_puppet.inc): TP's AL_WF shell sits on TP Link's
// joint 4 (his head: TP's draw sets it there in TP's execute) - TP Link is
// taller and bent elsewhere, so on him it floated off his head (a wolf head
// beside him while it shrank back into Link). It is moved onto his head joint
// while it is small: on the way to the wolf from his head out to TP's wolf (TP
// frames 6 -> 16, as it grows), on the way back from TP's wolf into his head
// (frames 4 -> 16, as it shrinks). WOLFSHELL=to0,to1,back0,back1 (lab tuning).
void ZmWolfPuppetAfter(daPy_lk_c* b, ::daAlink_c* tp) {
  if (!s_wf.on || tp->mEquipItem != 0x106 || tp->mHeldItemModel == nullptr ||
      tp->mClothesChangeWaitTimer != 0) {
    return;
  }
  const f32 a0 = s_wf.back ? g_zm_wolf_shell[2] : g_zm_wolf_shell[0],
            a1 = s_wf.back ? g_zm_wolf_shell[3] : g_zm_wolf_shell[1];
  f32 t = a1 > a0 ? (s_wf.frame - a0) / (a1 - a0) : 1.0f;
  t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
  t = t * t * (3.0f - 2.0f * t);
  const f32 w = s_wf.back ? t : 1.0f - t;  // (1: on his head)
  // its size: his head's while on it; on the way back it shrinks away (TP:
  // hidden inside TP Link)
  f32 sc = 1.0f - (1.0f - g_zm_wolf_shell_hide[2]) * w;
  if (s_wf.back) {
    const f32 h0 = g_zm_wolf_shell_hide[0], h1 = g_zm_wolf_shell_hide[1];
    f32 u = h1 > h0 ? (s_wf.frame - h0) / (h1 - h0) : 1.0f;
    u = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
    sc *= 1.0f - u * u * (3.0f - 2.0f * u);
  }
  g_zm_wolf_shell_off = sc < 0.02f;
  if (g_zm_wolf_shell_off) {
    sc = 0.02f;
  }
  MtxP tj = tp->mpLinkModel->getAnmMtx(4);
  MtxP hj = b->mpCLModel->getAnmMtx(CL_JNT_HEAD_JNT_e);
  Mtx m;
  cMtx_copy(tj, m);
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      m[r][c] *= sc;
    }
  }
  m[0][3] += (hj[0][3] - tj[0][3]) * w;
  m[1][3] += (hj[1][3] - tj[1][3]) * w;
  m[2][3] += (hj[2][3] - tj[2][3]) * w;
  tp->mHeldItemModel->setBaseTRMtx(m);
  tp->mHeldItemModel->calc();
  if (s_wf_dbg) {
    ::zm::Dev(
        "wolf: shell on his head {:.2f} size {:.2f} (TP joint 4 ({:.0f}, {:.0f}, {:.0f}), his head ({:.0f}, {:.0f}, {:.0f}))",
        w, sc, tj[0][3], tj[1][3], tj[2][3], hj[0][3], hj[1][3], hj[2][3]);
  }
}

// TP Link's voice in the transformation (sumo.cc's
// Z2Creature::startCreatureVoice hook; TP's voiceStart is inlined): WW Link's
// own instead - TP's transform groan (Z2SE_AL_V_TRANSFORM,
// procCoMetamorphoseInit) -> WW's large damage cry (voice 3, as his
// knock-backs); others muted and traced. True: handled (TP's not played).
bool ZmWolfTpVoice(u32 tp_voice) {
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (!s_wf.on || b == nullptr ||
      b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return false;
  }
  if (tp_voice == static_cast<u32>(::Z2SE_AL_V_TRANSFORM)) {
    b->voiceStart(3u);
    ::zm::Dev("wolf: TP voice {:#x} -> WW voice 3", tp_voice);
  } else {
    ::zm::Dev("wolf: TP voice {:#x} muted (no WW voice)", tp_voice);
  }
  return true;
}

// TP's "mode flag 4" procs (wait, move, Z-target moves, turns, landings, item
// aims, grab wait - d_a_alink.cpp's proc table) as WW's; and his R crouch /
// crouch guard: R is half of the R+Y combo, TP Link's R guard plays in his wait
// / move procs
bool ZmWolfFreeProc(daPy_lk_c* b) {
  switch (b->mCurProc) {
    case daPy_lk_c::daPyProc_WAIT_e:
    case daPy_lk_c::daPyProc_FREE_WAIT_e:
    case daPy_lk_c::daPyProc_MOVE_e:
    case daPy_lk_c::daPyProc_ATN_MOVE_e:
    case daPy_lk_c::daPyProc_ATN_ACTOR_WAIT_e:
    case daPy_lk_c::daPyProc_ATN_ACTOR_MOVE_e:
    case daPy_lk_c::daPyProc_SIDE_STEP_LAND_e:
    case daPy_lk_c::daPyProc_CROUCH_DEFENSE_e:
    case daPy_lk_c::daPyProc_CROUCH_e:
    case daPy_lk_c::daPyProc_WAIT_TURN_e:
    case daPy_lk_c::daPyProc_MOVE_TURN_e:
    case daPy_lk_c::daPyProc_SLIDE_FRONT_LAND_e:
    case daPy_lk_c::daPyProc_SLIDE_BACK_LAND_e:
    case daPy_lk_c::daPyProc_BACK_JUMP_LAND_e:
    case daPy_lk_c::daPyProc_LAND_e:
    case daPy_lk_c::daPyProc_GRAB_WAIT_e:
    case daPy_lk_c::daPyProc_BOOMERANG_SUBJECT_e:
    case daPy_lk_c::daPyProc_BOOMERANG_MOVE_e:
    case daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e:
    case daPy_lk_c::daPyProc_HOOKSHOT_MOVE_e:
    case daPy_lk_c::daPyProc_BOW_SUBJECT_e:
    case daPy_lk_c::daPyProc_BOW_MOVE_e: return true;
    default: return false;
  }
}

// TP's "flying" modes (MODE_PLAYER_FLY: jump, climb, hang, ladder, rope, swim)
// as WW's
bool ZmWolfFly(daPy_lk_c* b) {
  const u32 kFly = daPy_lk_c::ModeFlg_MIDAIR | daPy_lk_c::ModeFlg_HANG |
                   daPy_lk_c::ModeFlg_CLIMB | daPy_lk_c::ModeFlg_LADDER |
                   daPy_lk_c::ModeFlg_ROPE | daPy_lk_c::ModeFlg_SWIM;
  return b->checkModeFlg(kFly) != 0;
}

// TP Link's state that TP's transform checks and init read, from his (before
// calling TP)
void ZmWolfMirror(::daAlink_c* a, daPy_lk_c* b) {
  a->current.pos = a->old.pos = b->current.pos;
  a->shape_angle = b->shape_angle;
  a->current.angle = b->current.angle;
  if (b->mAcch.ChkGroundHit()) {
    a->mLinkAcch.SetGroundHit();
  } else {
    a->mLinkAcch.ClrGroundHit();
  }
}

// The load he carried at the change (its proc id), for the trace below; set
// there and by ZmWolfStarted.
fpc_ProcID s_wf_load = fpcM_ERROR_PROCESS_ID_e;
// dev WOLFDBG=2: TP Link's place and the load he carried, every frame of TP's
// change and a second after (WW and TP labs; tp_player_hooks.cc after TP's
// execute)
void ZmWolfTraceTp(::daAlink_c* a) {
  ZmWolfDevRead();
  if (s_wf_dbg < 2) {
    return;
  }
  static int s_after = 0;
  const bool in = a->mProcID == ::daAlink_c::PROC_METAMORPHOSE;
  // (TP frees it in its init)
  if (a->mGrabItemAcKeep.getActor() != nullptr) {
    s_wf_load = fopAcM_GetID(a->mGrabItemAcKeep.getActor());
  }
  if (in) {
    s_after = 30;
  } else if (s_after > 0) {
    --s_after;
  } else {
    return;
  }
  fopAc_ac_c* load =
      s_wf_load != fpcM_ERROR_PROCESS_ID_e
          ? static_cast<fopAc_ac_c*>(::fopAcM_SearchByID(s_wf_load))
          : nullptr;
  ::zm::Dev(
      "wolf: place TP ({:.0f}, {:.0f}, {:.0f}) proc {:#x} frame {:.0f} | load ({:.0f}, {:.0f}, {:.0f}) carry {}",
      a->current.pos.x, a->current.pos.y, a->current.pos.z,
      static_cast<int>(a->mProcID), a->mUnderFrameCtrl[0].getFrame(),
      load ? load->current.pos.x : 0.0f, load ? load->current.pos.y : 0.0f,
      load ? load->current.pos.z : 0.0f,
      load ? static_cast<int>(fopAcM_checkCarryNow(load) != 0) : -1);
}

// TP's change started from his frame: his item away (TP: deleteEquipItem), TP
// takes over next frame
void ZmWolfStarted(daPy_lk_c* b, const char* why) {
  if (fopAc_ac_c* load = b->mActorKeepGrab.getActor()) {
    // TP lets go of what TP Link carries where TP Link's hands hold it
    // (freeGrabItem: TP's carry is over his head, traced (3, 181, 1) from his
    // feet; Faron small pot (1, 180, 1)); it falls on his spot and pushes him
    // aside. Let go of there across (LIFT critic r1: let go 20 to his side at
    // his WW hands' height, a small pot stayed tilted against the wolf and he
    // came back standing inside it), from his hands' height (critic r2: TP's
    // 181 popped it up). Traced TP vs WW: Palace Sol lands 15 from TP's, he
    // ends 27 from TP Link (on his level); Faron pot lands 14 from TP's, 95
    // from him (TP: 65).
    s_wf_load = fopAcM_GetID(load);
    const s16 y = b->shape_angle.y;
    const f32 lx = g_zm_wolf_load[0], lz = g_zm_wolf_load[2];
    load->current.pos.set(b->current.pos.x + lx * cM_scos(y) + lz * cM_ssin(y),
                          // (< 0: his hands' height)
                          g_zm_wolf_load[1] < 0.0f
                              ? load->current.pos.y
                              : b->current.pos.y + g_zm_wolf_load[1],
                          b->current.pos.z - lx * cM_ssin(y) + lz * cM_scos(y));
    load->old.pos = load->current.pos;
  }
  s_wf.from_crouch = b->mCurProc == daPy_lk_c::daPyProc_CROUCH_e ||
                     b->mCurProc == daPy_lk_c::daPyProc_CROUCH_DEFENSE_e;
  b->deleteEquipItem(FALSE);
  ::zm::Dev("wolf: {} - TP's transformation starts (WW proc {:#x})", why,
            static_cast<int>(b->mCurProc));
}

// Dusklight's Quick Transform (R+Y, hooks on daAlink_c::handleQuickTransform:
// wolf_transform.cc) while he plays: TP's own function on TP Link with his
// state mirrored (as TP's Midna call: midna_call.inc): TP Link's mode flags =
// TP's "flying" (2) from his, TP's free-proc flag 4 from his proc. orig = TP's
// handleQuickTransform.
void ZmWolfQuick(::daAlink_c* a, daPy_lk_c* b, void (*orig)(::daAlink_c*)) {
  ZmWolfMirror(a, b);
  const u32 keep_mode = a->mModeFlg;
  const bool fly = ZmWolfFly(b), free = ZmWolfFreeProc(b);
  a->mModeFlg = (fly ? 2u : 0u) | (free ? 4u : 0u);
  const int proc0 = a->mProcID;
  orig(a);
  if (a->mProcID == ::daAlink_c::PROC_METAMORPHOSE &&
      proc0 != ::daAlink_c::PROC_METAMORPHOSE) {
    ZmWolfStarted(b, "Quick Transform (R+Y)");
  } else {
    a->mModeFlg = keep_mode;
    // (TP's checks, for the trace)
    ::dMeter2_c* meter = ::g_meter2_info.getMeterClass();
    ::dMeter2Draw_c* md = meter != nullptr ? meter->getMeterDrawPtr() : nullptr;
    ::daMidna_c* midna =
        static_cast<::daMidna_c*>(::daPy_py_c::getMidnaActor());
    ::zm::Dev(
        "wolf: Quick Transform refused by TP's rules (WW proc {:#x}, fly {}, free {}, ground {}, midna ride {}, M_077 {}, event {}, Z alpha {:.2f}, swim up {}, "
        "midna base {}, midna enable {}, magne {}, equip {:#x})",
        static_cast<int>(b->mCurProc), static_cast<int>(fly),
        static_cast<int>(free), static_cast<int>(b->mAcch.ChkGroundHit()),
        static_cast<int>(a->checkMidnaRide()),
        static_cast<int>(::dComIfGs_isEventBit(::dSv_event_flag_c::M_077)),
        static_cast<int>(a->checkEventRun()),
        md != nullptr ? md->getButtonZAlpha() : -1.0f,
        static_cast<int>(a->checkNoResetFlg0(::daPy_py_c::FLG0_SWIM_UP) != 0),
        midna ? midna->checkMetamorphoseEnableBase() : -1,
        midna ? midna->checkMetamorphoseEnable() : -1,
        static_cast<int>(a->checkMagneBootsOn()),
        static_cast<int>(a->mEquipItem));
  }
}

// After his frame (tp_player_hooks.cc): TP's forced change (d_a_kytag12: the
// Palace of Twilight's mist without a Sol sets ERFLG0_FORCE_WOLF_CHANGE; TP
// Link's checkGroundSpecialMode starts the change on the ground, not flying, no
// magnet boots). TP clears end-reset flags at its execute's end, which doesn't
// run for him.
void ZmWolfAfterWw(::daAlink_c* a, daPy_lk_c* b) {
  ZmWolfDevRead();  // (lab tuning lines: read while he plays too)
  // TP Link's R guard plays in his wait / move procs, whose orderTalk lights
  // Midna's Z (orderZTalk); his R is WW's crouch, which orders no talk: TP's Z
  // rules there too (Quick Transform wants the Z button lit, as TP's) Likewise
  // carrying (TP procGrabWait calls orderTalk(1): Z calls Midna, TP's talk
  // event puts the load down first - d_a_alink_demo.inc commonGrabPutInit);
  // WW's grab wait orders no talk
  if (b->mCurProc == daPy_lk_c::daPyProc_CROUCH_e ||
      b->mCurProc == daPy_lk_c::daPyProc_CROUCH_DEFENSE_e ||
      b->mCurProc == daPy_lk_c::daPyProc_GRAB_WAIT_e ||
      b->mCurProc == daPy_lk_c::daPyProc_GRAB_HEAVY_WAIT_e) {
    ZmMidnaZtalk(b);
  }
  if (s_wf_force != s_wf_force_done) {  // (lab: what d_a_kytag12's mist does)
    s_wf_force_done = s_wf_force;
    a->onForceWolfChange();
    ::zm::Dev("wolf: lab WOLFFORCE - TP's forced change requested");
  }
  if (!a->checkEndResetFlg0(::daPy_py_c::ERFLG0_FORCE_WOLF_CHANGE)) {
    return;
  }
  a->mEndResetFlg0 &= ~static_cast<u32>(::daPy_py_c::ERFLG0_FORCE_WOLF_CHANGE);
  if (b->mAcch.ChkGroundHit() && !ZmWolfFly(b) && !a->checkMagneBootsOn()) {
    ZmWolfMirror(a, b);
    // (procCoMetamorphoseInit reads it: D_MN08)
    a->onEndResetFlg0(::daPy_py_c::ERFLG0_FORCE_WOLF_CHANGE);
    if (a->procCoMetamorphoseInit() &&
        a->mProcID == ::daAlink_c::PROC_METAMORPHOSE) {
      ZmWolfStarted(b, "forced (TP mist)");
    }
    a->mEndResetFlg0 &=
        ~static_cast<u32>(::daPy_py_c::ERFLG0_FORCE_WOLF_CHANGE);
  }
}

// Horseback story parts as WW Link (EPONA2, 2026-11-21; main's picks from the
// survey _cache/orch/EPONA2/SURVEY.md). Included by epona.inc (namespace ww)
// before ZmPuppetHorse. TP's horse procs keep running Link; these are the WW
// moves drawn for the TP moments the riding puppet had no pose for.
//
// TP's DASHHBSUP upper animation (d_a_alink_horse.inc setHorseSwordUpAnime) is
// two things:
//   - the Whoop: A on Epona in the goat herding (procHorseWait: checkCowGame ->
//     BUTTON_STATUS_WHOOP, RFLG0_COW_GAME_LEASH) -> WW YOBU (his calling-out)
//     on his upper body (pick Q1 A),
//   - his sword raised at a full gallop with the sword out (setHorseSwordUp) ->
//     WW's sword raise (GLAD's raised arm).
// Each is spread over TP's frames of DASHHBSUP (WW frames from..to: HORSEWHOOP
// / HORSERAISE tuning lines).
//
// dev tuning (ZM_DEV_LANTERN_FILE):
//   HORSEWHOOP=bck,from,to   his Whoop (LKANM bck, WW frames over TP's; to < 0:
//                            the anim's end)
//   HORSERAISE=bck,from,to   his sword raised at a gallop

// ww_link/tp_world/epona_story.cc (lab helpers on TP's actors)
void ZmHstoryTpLab(::daAlink_c* a);

// HORSERODEO=anm,frame,blend,rollDeg,armDeg,lift
int g_zm_hs_rodeo[6] = {daPy_lk_c::ANM_LIEFORWARD, 0, 10, 30, 110, 60};
// (the cling's weight, eased 0..1: roll and arm follow it)
f32 s_hs_rodeo_w = 0.0f;
f32 s_hs_rodeo_roll = 0.0f;  // (deg, + = his right side down)
f32 s_hs_rodeo_arm = 0.0f;   // (deg of his left arm up)
// (frames since TP's rodeo ended: the riding pose blended back in)
int s_hs_rodeo_after = 0;
// (the cling is TP's boar dash, not Epona's rodeo)
bool s_hs_rodeo_boar = false;
// (her rodeo side's share of his roll, -0.5..0.5, eased: only while she bucks)
f32 s_hs_rodeo_side = 0.0f;
// HORSEBOARCLING=lift: the cling's lift on a boar's dash (Epona's rodeo:
// HORSERODEO's 6th value, 60 - on the boar that held him ~50 over TP Link's
// hips, floating over its shell; traced dash2)
f32 g_zm_hs_boar_cling = 0.0f;
f32 ZmHstoryRodeoLift() {
  return s_hs_rodeo_w * (s_hs_rodeo_boar ? g_zm_hs_boar_cling
                                         : static_cast<f32>(g_zm_hs_rodeo[5]));
}
int g_zm_hs_whoop[3] = {0x149, 0, -1};  // (YOBU)
int g_zm_hs_raise[3] = {0x8F, 0, -1};   // (GLAD)
// (an LKANM bck index: the ANM_ITEMGET enum (0x90) here played bck 0x90 =
// GRABNG, his hands pulled to his chest - critic r1)
//
// HORSEKEY=bck,from,to (main D81: C, WW's receiving gesture)
int g_zm_hs_key[3] = {dRes_INDEX_LKANM_BCK_ITEMGET_e, 0, -1};
// HORSEKEYARM=on,headDeg,fwdDeg,upDeg: in TP's key catch his left arm flung out
// (TP f5..10 out, held to f14, in by f20) toward his left, fwdDeg forward of it
// and upDeg up, elbow straight (TP Link's open hand out for the key's light);
// head down to his hands from TP f30..36 (main D81)
f32 g_zm_hs_key_arm[4] = {1.0f, 25.0f, 30.0f, 10.0f};
// (now: the arm's weight 0..1 (ZmHstoryArmCb), the head deg
// (ZmHorseJntCb))
f32 s_hs_key_arm = 0.0f, s_hs_key_elbow = 0.0f, s_hs_key_head = 0.0f;
// HORSEBACK=anm,sitF,frame,blend: WW anim held at frame until TP frame sitF
int g_zm_hs_back[4] = {daPy_lk_c::ANM_LIEFORWARD, 66, 0, 10};
// HORSEJUMPLEAN=deg: his forward lean over TP's horse jump
f32 g_zm_hs_jump_lean = 18.0f;
f32 s_hs_jump_lean_now = 0.0f;  // (the lean on now, eased)
// (frames of her landing recovery after TP's jump procs: seat kept, lean eased
// out)
int s_hs_jump_after = 0;
// his hips over her saddle joint while riding (TP Link's, eased; -1e9: not
// measured)
f32 s_hs_seat_dy = -1.0e9f;
// HORSELANDUP=deg: how much further forward than riding his upper body may tip
// over TP's jump / landing
f32 g_zm_hs_land_up = 0.0f;
f32 s_hs_land_up_now = 0.0f;  // (that, eased, deg)
// her saddle's pitch while plainly riding (eased mean, deg)
f32 s_hs_pitch_base = -1.0e9f;
// HORSELOOKDOWN=yawMax,pitchDown (deg): his look in TP's LOOK_DOWN (main D57:
// straight ahead, down)
f32 g_zm_hs_look_down[2] = {0.0f, 30.0f};
// HORSEDAM=f,b,l,r,d: his flinch for TP's small hit on her (DAMF/B/L/R, DAM)
int g_zm_hs_dam[5] = {0x65, 0x62, 0x6E, 0x6F, 0x61};
// a WW upper-body move of his own on her: his arms not dropped to the reins
bool s_hs_upper_free = false;
// Counts his Whoops / sword raises: ZmHorseUpper's key, so each new one
// starts his upper animation again.
int s_hs_story_key = 0;
// HORSEGETITEM=frame,up: his itemget on her in TP's item get held at frame (<
// 0: played to its end, as on foot); the item up from his hand (-1e9: ITEMGET's
// own, as on foot)
f32 g_zm_hs_get_item[2] = {-1.0f, -1.0e9f};

// (HORSEBOARMOUNT's 4th value: the blend into the seated pose, frames)
int g_zm_hs_boar_mount_morf = 24;
// HORSEBOARMOUNT=anm,f0,f1: on a boar's mount (TP ANM_HORSE_RIDE_L/R, ~59
// frames: TP Link clambers over its shell, legs hanging, till his hands take
// the reins at f46) WW anim anm spread over TP's frames f0..f1 (LIEFORWARD:
// draped over the shell as TP Link, main D75; 0: off)
int g_zm_hs_boar_mount[3] = {daPy_lk_c::ANM_LIEFORWARD, 17, 40};
// HORSEBOARSEAT=x,y,z: his hips on a boar from TP Link's (ZmHstoryBoarSeat;
// -25: down in its shell saddle, main D67)
cXyz g_zm_hs_boar_seat(0.0f, -25.0f, 0.0f);
// HORSEGO=n,x,y,z,deg: (lab) Epona with him on her put there, once per new n
int g_zm_hs_go[2] = {0, 0};
// HORSEGO's place and facing (deg).
cXyz g_zm_hs_go_pos;
f32 g_zm_hs_go_deg = 0.0f;

// Reads one tuning file line into the values above. True: it was one of them.
bool ZmHstoryTune(const char* line) {
  if (std::sscanf(line, "HORSEGO=%d,%f,%f,%f,%f", &g_zm_hs_go[0],
                  &g_zm_hs_go_pos.x, &g_zm_hs_go_pos.y, &g_zm_hs_go_pos.z,
                  &g_zm_hs_go_deg) >= 5) {
    return true;
  }
  if (std::sscanf(line, "HORSEJUMPLEAN=%f", &g_zm_hs_jump_lean) == 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEBOARMOUNT=%x,%d,%d,%d",
                  reinterpret_cast<unsigned*>(&g_zm_hs_boar_mount[0]),
                  &g_zm_hs_boar_mount[1], &g_zm_hs_boar_mount[2],
                  &g_zm_hs_boar_mount_morf) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEBOARCLING=%f", &g_zm_hs_boar_cling) == 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEBOARSEAT=%f,%f,%f", &g_zm_hs_boar_seat.x,
                  &g_zm_hs_boar_seat.y, &g_zm_hs_boar_seat.z) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSELANDUP=%f", &g_zm_hs_land_up) == 1) {
    return true;
  }
  if (std::sscanf(line, "HORSERODEO=%x,%d,%d,%d,%d,%d",
                  reinterpret_cast<unsigned*>(&g_zm_hs_rodeo[0]),
                  &g_zm_hs_rodeo[1], &g_zm_hs_rodeo[2], &g_zm_hs_rodeo[3],
                  &g_zm_hs_rodeo[4], &g_zm_hs_rodeo[5]) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSELOOKDOWN=%f,%f", &g_zm_hs_look_down[0],
                  &g_zm_hs_look_down[1]) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEWHOOP=%x,%d,%d",
                  reinterpret_cast<unsigned*>(&g_zm_hs_whoop[0]),
                  &g_zm_hs_whoop[1], &g_zm_hs_whoop[2]) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEBACK=%x,%d,%d,%d",
                  reinterpret_cast<unsigned*>(&g_zm_hs_back[0]),
                  &g_zm_hs_back[1], &g_zm_hs_back[2], &g_zm_hs_back[3]) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEDAM=%x,%x,%x,%x,%x",
                  reinterpret_cast<unsigned*>(&g_zm_hs_dam[0]),
                  reinterpret_cast<unsigned*>(&g_zm_hs_dam[1]),
                  reinterpret_cast<unsigned*>(&g_zm_hs_dam[2]),
                  reinterpret_cast<unsigned*>(&g_zm_hs_dam[3]),
                  reinterpret_cast<unsigned*>(&g_zm_hs_dam[4])) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEGETITEM=%f,%f", &g_zm_hs_get_item[0],
                  &g_zm_hs_get_item[1]) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEKEYARM=%f,%f,%f,%f", &g_zm_hs_key_arm[0],
                  &g_zm_hs_key_arm[1], &g_zm_hs_key_arm[2],
                  &g_zm_hs_key_arm[3]) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSEKEY=%x,%d,%d",
                  reinterpret_cast<unsigned*>(&g_zm_hs_key[0]), &g_zm_hs_key[1],
                  &g_zm_hs_key[2]) >= 1) {
    return true;
  }
  if (std::sscanf(line, "HORSERAISE=%x,%d,%d",
                  reinterpret_cast<unsigned*>(&g_zm_hs_raise[0]),
                  &g_zm_hs_raise[1], &g_zm_hs_raise[2]) >= 1) {
    return true;
  }
  return false;
}

// every frame (ZmHorseLab): lab HORSEGO - her (and TP Link riding her:
// setSyncHorsePos) moved, a lab shortcut to a story spot (the ranch gate, a
// bridge's end)
void ZmHstoryLab(::daAlink_c* a) {
  if (g_zm_hs_go[0] != g_zm_hs_go[1]) {
    g_zm_hs_go[1] = g_zm_hs_go[0];
    if (::daHorse_c* h = ::dComIfGp_getHorseActor(); h != nullptr) {
      h->setHorsePosAndAngle(&g_zm_hs_go_pos,
                             static_cast<s16>(g_zm_hs_go_deg * 182.044f));
      h->speedF = 0.0f;
      ::zm::Dev(
          "lab HORSEGO: Epona put at ({:.0f}, {:.0f}, {:.0f}) facing {:.0f} deg",
          g_zm_hs_go_pos.x, g_zm_hs_go_pos.y, g_zm_hs_go_pos.z, g_zm_hs_go_deg);
    }
  }
}

// his upper body from a WW animation, held at the frame frac 0..1 of the way
// from..to (to < 0: its last frame)
void ZmHstoryUpperFrac(daPy_lk_c* b, int bck, f32 frac, int from, int to,
                       int key) {
  ZmHorseUpper(b, bck, static_cast<f32>(from), 0.0f, key);
  J3DFrameCtrl& c = b->mFrameCtrlUpper[daPy_lk_c::UPPER_MOVE2_e];
  const f32 end = static_cast<f32>(c.getEnd()) - 1.0f;
  const f32 t = to < 0 ? end : std::min(static_cast<f32>(to), end);
  c.setFrame(
      std::min(end, static_cast<f32>(from) + std::clamp(frac, 0.0f, 1.0f) *
                                                 (t - static_cast<f32>(from))));
  c.setRate(0.0f);
  if (J3DAnmTransform* an = b->getNowAnmPackUpper(daPy_lk_c::UPPER_MOVE2_e)) {
    an->setFrame(c.getFrame());
  }
}

// event_puppet.inc's item placement over his hand: the height on her
// (HORSEGETITEM's up), else up
f32 ZmHstoryItemgetUp(f32 up) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && a->checkHorseRide() && g_zm_hs_get_item[1] > -1.0e8f
             ? g_zm_hs_get_item[1]
             : up;
}

// TP's frame fraction of one of TP Link's upper animations (UPPER_2)
f32 ZmHstoryTpUpperFrac(::daAlink_c* a) {
  daPy_frameCtrl_c& fc = a->mUpperFrameCtrl[2];
  const f32 len = static_cast<f32>(fc.getEnd() - fc.getStart());
  return len > 0.0f ? (fc.getFrame() - static_cast<f32>(fc.getStart())) / len
                    : 1.0f;
}

// ZmPuppetHorse, before the riding pose: whole-body poses of his own for TP
// moments on her. True: set here.
//   TP's PROC_HORSE_COMEBACK (back on her after a void restart, e.g. fallen off
//   a joust bridge: ANM_HORSE_DIE_RECOVER, ~80 frames): TP Link lies slumped
//   forward along her neck, sits up ~frame 27, draws his sword at the end ->
//   WW's LIEFORWARD held (pick Q2 A) until HORSEBACK's frame (66: TP Link stays
//   slumped to ~f66-70, critic), then the riding pose blended in over its
//   frames; his sword not in his hand before TP's frame 75 (TP draws it there:
//   mRightHandIndex 5). TP's PROC_HORSE_RUN (0x4f, Epona's rodeo "Hold on":
//   ANM_HORSE_TAME_WAIT_B, TP Link thrown about on her neck, an arm flung up on
//   her bucks, swaying with his balance) -> (main D58, pick C) WW's LIEFORWARD
//   held as a cling on her neck, his whole body rolled toward TP's balance side
//   (mProcVar5.field_0x3012, +-10000: her rodeo side pulls it), his free (left)
//   arm swung up on her bucks - the buck of TP's own sway
//   (mProcVar4.field_0x3010: sin(2pi(t - 0.7)) of TP's animation frame). Eased
//   in at the start and back to the riding pose when she calms (morf
//   HORSERODEO's blend).
void ZmHstoryRodeoFrame(::daAlink_c* a, int tp_proc) {
  // (TP's PROC_BOAR_RUN 0x53 - the boar's dash: A on it (BUTTON_STATUS_DASH ->
  // changeBoarRunRide: e_wb S_DAMAGE then PL_RIDE2), or a small hit; TP Link
  // holds on with the same TAME_WAIT animations as Epona's rodeo - the same
  // cling, its buck timing from TP's boar sway (mProcVar4, the boar's run
  // cycle))
  const bool boar = tp_proc == ::daAlink_c::PROC_BOAR_RUN;
  const bool on = tp_proc == ::daAlink_c::PROC_HORSE_RUN || boar;
  if (on) {
    s_hs_rodeo_boar = boar;
  }
  static int s_last_proc = -1;
  if (tp_proc == ::daAlink_c::PROC_HORSE_RIDE && s_last_proc != tp_proc) {
    ::zm::Dev("horse mount: rodeo cling w {:.2f} lift {:.1f}", s_hs_rodeo_w,
              ZmHstoryRodeoLift());
  }
  s_last_proc = tp_proc;
  s_hs_rodeo_after = on ? 0 : std::min(s_hs_rodeo_after + 1, 999);
  // (the cling's weight - its lift onto her back, its roll and arm - goes in
  // step with the pose's blend: WW's whole-body morph over HORSERODEO's blend
  // frames takes the new pose's share up 1/blend a frame (m_old_fdata), so does
  // this. It was eased on its own: the lying pose was in at once while the lift
  // came over ~10 frames - he lay inside her: critic r1)
  const f32 step = 1.0f / std::max(1.0f, static_cast<f32>(g_zm_hs_rodeo[2]));
  s_hs_rodeo_w = on ? std::fmin(1.0f, s_hs_rodeo_w + step)
                    : std::fmax(0.0f, s_hs_rodeo_w - step);
  f32 roll = 0.0f, arm = 0.0f;
  if (boar) {
    // TP: mProcVar4 = sway * (1 + sin(2pi(rate - 0.2))) - 2000 (rate: the
    // boar's run-cycle fraction): his arm on its buck (no roll: TP's boar run
    // tips TP Link's whole body only forward / back (mProcVar4 pitch about a
    // point ahead of him, d_a_alink.cpp setMatrix) and his neck (field_0x3088,
    // joint 16); its yaw / roll mProcVar5 stays 0 - EPONA2's roll from
    // field_0x3088 (always >= 0) held him tipped 30 deg to one side the whole
    // run)
    roll = 0.0f;
    arm = std::clamp((static_cast<f32>(a->mProcVar4.field_0x3010) + 2000.0f) /
                             6000.0f -
                         0.5f,
                     0.0f, 0.5f) *
          2.0f * static_cast<f32>(g_zm_hs_rodeo[4]);
  } else if (on) {
    // (her rodeo side (FLG0_RODEO_LEFT) tips him half way that way; TP's
    // balance, which her side pulls, the rest) (only while she bucks: TP's
    // procHorseRun runs her rodeo while her speedF > 0; once she stands (speed
    // 0, TP's "Seize", mProcVar2 1) TP Link sits on her centre line at balance
    // 0 - the side term held him 15 deg off her right flank as she reared:
    // critic r1. Eased out / in, never a step)
    ::daHorse_c* hz = ::dComIfGp_getHorseActor();
    const bool bucking =
        hz != nullptr && hz->speedF > 0.0f && a->mProcVar2.field_0x300c == 0;
    const f32 side = !bucking ? 0.0f : hz->checkRodeoLeft() ? -0.5f : 0.5f;
    cLib_addCalc2(&s_hs_rodeo_side, side, 0.25f, 0.05f);
    roll =
        std::clamp(s_hs_rodeo_side +
                       static_cast<f32>(a->mProcVar5.field_0x3012) / 10000.0f,
                   -1.0f, 1.0f) *
        static_cast<f32>(g_zm_hs_rodeo[3]);
    const daPy_frameCtrl_c& fc = a->mUnderFrameCtrl[0];
    const f32 t =
        fc.getEnd() > 0 ? fc.getFrame() / static_cast<f32>(fc.getEnd()) : 0.0f;
    arm = std::fmax(0.0f, cM_fsin(6.2831853f * (t - 0.7f))) *
          static_cast<f32>(g_zm_hs_rodeo[4]);
  }
  cLib_addCalc2(&s_hs_rodeo_roll, roll * s_hs_rodeo_w, 0.3f, 3.0f);
  cLib_addCalc2(&s_hs_rodeo_arm, arm * s_hs_rodeo_w, 0.5f, 20.0f);
  if (on && (g_Counter.mTimer % 15) == 0) {
    ::zm::Dev(
        "horse rodeo{}: TP balance {} side {} f {:.1f} -> roll {:.1f} arm {:.1f} w {:.2f}",
        boar ? " (boar)" : "", static_cast<int>(a->mProcVar5.field_0x3012),
        ::dComIfGp_getHorseActor() != nullptr &&
                ::dComIfGp_getHorseActor()->checkRodeoLeft()
            ? "left"
            : "right",
        a->mUnderFrameCtrl[0].getFrame(), s_hs_rodeo_roll, s_hs_rodeo_arm,
        s_hs_rodeo_w);
  }
}
// the rodeo cling's state cleared (ZmPuppetHorse: TP Link off her - a
// knock-off from the rodeo left the weight at 1, and the next mount lifted him
// +60 over her: critic r1)
void ZmHstoryRodeoClear() {
  if (s_hs_rodeo_w > 0.0f) {
    ::zm::Dev("horse rodeo: cling cleared off her (w {:.2f})", s_hs_rodeo_w);
  }
  s_hs_rodeo_w = s_hs_rodeo_roll = s_hs_rodeo_arm = s_hs_rodeo_side = 0.0f;
  s_hs_rodeo_after = 999;
}
f32 ZmHstoryRodeoRoll() { return s_hs_rodeo_roll; }
// The whole-body poses described above ZmHstoryRodeoFrame: the rodeo cling
// and TP's comeback. True: his pose is set here.
bool ZmHstoryPose(daPy_lk_c* b, ::daAlink_c* a, int tp_proc, int& puppet_anm) {
  if (tp_proc == ::daAlink_c::PROC_HORSE_RUN ||
      tp_proc == ::daAlink_c::PROC_BOAR_RUN) {
    ZmHorsePose(b, puppet_anm, g_zm_hs_rodeo[0],
                static_cast<f32>(g_zm_hs_rodeo[1]), -1.0f,
                static_cast<f32>(g_zm_hs_rodeo[2]));
    ZmHorseUpper(b, 0);
    s_hs_upper_free = true;
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_HORSE_COMEBACK) {
    const f32 f = a->mUnderFrameCtrl[0].getFrame();
    if (f < static_cast<f32>(g_zm_hs_back[1])) {
      ZmHorsePose(b, puppet_anm, g_zm_hs_back[0],
                  static_cast<f32>(g_zm_hs_back[2]));
      ZmHorseUpper(b, 0);
      s_hs_upper_free = true;
      return true;
    }
  }
  return false;
}
bool ZmHstorySwordHidden(::daAlink_c* a, int tp_proc) {
  return tp_proc == ::daAlink_c::PROC_HORSE_COMEBACK &&
         a->mUnderFrameCtrl[0].getFrame() < 75.0f;
}
// The blend frames into his riding pose: HORSEBACK's in TP's comeback, the
// rodeo's blend just after its cling, else 4.
f32 ZmHstoryPoseMorf(int tp_proc) {
  if (tp_proc == ::daAlink_c::PROC_HORSE_COMEBACK) {
    return static_cast<f32>(g_zm_hs_back[3]);
  }
  // (out of the rodeo's cling: blended back as it was blended in)
  return s_hs_rodeo_after < 3 ? static_cast<f32>(g_zm_hs_rodeo[2]) : 4.0f;
}

// ZmPuppetHorse's upper-body choice, after TP's sword procs: true = his upper
// body is set here
bool ZmHstoryUpper(daPy_lk_c* b, ::daAlink_c* a, int tp_proc) {
  static bool s_on = false;
  if (a->checkHorseSwordUpAnime()) {
    const int* m = ::daAlink_c::checkCowGame() ? g_zm_hs_whoop : g_zm_hs_raise;
    if (!s_on) {
      ++s_hs_story_key;
      ::zm::Dev("horse: TP DASHHBSUP ({}) -> WW upper {:#x}",
                ::daAlink_c::checkCowGame() ? "Whoop" : "sword up", m[0]);
    }
    s_on = true;
    ZmHstoryUpperFrac(b, m[0], ZmHstoryTpUpperFrac(a), m[1], m[2],
                      1000 + s_hs_story_key);
    s_hs_upper_free = true;
    return true;
  }
  s_on = false;
  // TP's key catch on Epona (joust 2's end: e_wb demo 95 -> TP demo 59,
  // PROC_HORSE_GET_KEY: ANM_KEY_CATCH, his left hand reaching up for the key's
  // light from frame 5, closed on it at 12, let down from 34) -> a WW catch on
  // his upper body over TP's frames (HORSEKEY; the pick is main's - candidates
  // in _cache/orch/EPONA3)
  static int s_key_n = 0;
  static bool s_key = false;
  if (tp_proc == ::daAlink_c::PROC_HORSE_GET_KEY) {
    if (!s_key) {
      ++s_key_n;
      ::zm::Dev("horse: TP key catch -> WW upper {:#x} frames {}..{}",
                g_zm_hs_key[0], g_zm_hs_key[1], g_zm_hs_key[2]);
    }
    s_key = true;
    const daPy_frameCtrl_c& fc = a->mUnderFrameCtrl[0];
    const f32 len = static_cast<f32>(fc.getEnd() - fc.getStart());
    // (TP Link's beat: the left arm flung out for the key's light, f5..10, fist
    // closed f14, back to the chest by f20; head down to the key from f30)
    const f32 f = fc.getFrame();
    // (TP Link's frames, frozen side by side - EPONA4
    // proof/2_keycatch_frozen_tp_vs_ww.png: his arm out from f2, straight out
    // f5..11, the elbow bent with the fist up by his head f14..18, down to his
    // chest from f22)
    auto ramp = [f](f32 a0, f32 a1, f32 b0, f32 b1) {
      return f < a0   ? 0.0f
             : f < a1 ? (f - a0) / (a1 - a0)
             : f < b0 ? 1.0f
             : f < b1 ? 1.0f - (f - b0) / (b1 - b0)
                      : 0.0f;
    };
    // (upper arm out: ZmHstoryArmCb)
    s_hs_key_arm = g_zm_hs_key_arm[0] * ramp(2.0f, 5.0f, 16.0f, 22.0f);
    // (forearm straight)
    s_hs_key_elbow = g_zm_hs_key_arm[0] * ramp(2.0f, 5.0f, 11.0f, 14.0f);
    s_hs_key_head =
        g_zm_hs_key_arm[1] * std::clamp((f - 30.0f) / 6.0f, 0.0f, 1.0f);
    ZmHstoryUpperFrac(
        b, g_zm_hs_key[0],
        len > 0.0f ? (fc.getFrame() - static_cast<f32>(fc.getStart())) / len
                   : 1.0f,
        g_zm_hs_key[1], g_zm_hs_key[2], 3000 + s_key_n);
    s_hs_upper_free = true;
    return true;
  }
  s_key = false;
  s_hs_key_arm = s_hs_key_elbow = s_hs_key_head = 0.0f;
  // TP's item get on her (PROC_GET_ITEM after the key catch: TP Link holds the
  // key up by his face through the message) -> WW's holdup on his upper body
  // (dProcGetItem's itemget, played at its own pace and held at its end), so
  // his left hand is raised where event_puppet.inc places TP's demo item (on
  // the reins the key hung over his face: critic). Straight on from the key
  // catch's itemget when that is on (same animation, no restart).
  static f32 s_get_f = -1.0f;
  if (tp_proc == ::daAlink_c::PROC_GET_ITEM) {
    const int bck = dRes_INDEX_LKANM_BCK_ITEMGET_e;
    const bool cont = s_get_f < 0.0f && s_hs_upper == bck;
    if (s_get_f < 0.0f) {
      s_get_f =
          cont ? b->mFrameCtrlUpper[daPy_lk_c::UPPER_MOVE2_e].getFrame() : 0.0f;
      ::zm::Dev("horse: TP item get on her -> WW upper itemget from f {:.0f}",
                s_get_f);
    } else {
      s_get_f += 1.0f;
    }
    if (g_zm_hs_get_item[0] >= 0.0f) {
      s_get_f = g_zm_hs_get_item[0];
    }
    ZmHorseUpper(b, bck, s_get_f, 0.0f,
                 s_hs_upper == bck ? s_hs_upper_key : 4000);
    s_hs_upper_free = true;
    return true;
  }
  s_get_f = -1.0f;
  // TP's small hit on her (PROC_HORSE_DAMAGE: at_spl 8 hits, and every hit
  // while Zelda rides with him): TP's upper-body flinch DAMH F / B / L / R /
  // D(no direction) by where the blow came from -> WW's DAMF / DAMB / DAML /
  // DAMR / DAM on his upper body over TP's frames (pick Q3 A)
  static int s_dam_key = 0, s_dam_proc = -1;
  if (tp_proc == ::daAlink_c::PROC_HORSE_DAMAGE) {
    const u16 tp_anm = a->mUpperAnmHeap[2].getIdx();
    const u16 kTp[5] = {dRes_ID_ALANM_BCK_DAMHFS_e, dRes_ID_ALANM_BCK_DAMHBS_e,
                        dRes_ID_ALANM_BCK_DAMHLS_e, dRes_ID_ALANM_BCK_DAMHRS_e,
                        dRes_ID_ALANM_BCK_DAMHDS_e};
    int i = 0;
    while (i < 5 && kTp[i] != tp_anm) {
      ++i;
    }
    if (i < 5) {
      if (s_dam_proc != tp_proc) {
        ++s_dam_key;
        ::zm::Dev("horse: TP small hit on her (upper {:#x}) -> WW upper {:#x}",
                  tp_anm, g_zm_hs_dam[i]);
      }
      s_dam_proc = tp_proc;
      ZmHstoryUpperFrac(b, g_zm_hs_dam[i], ZmHstoryTpUpperFrac(a), 0, -1,
                        2000 + s_dam_key);
      s_hs_upper_free = true;
      return true;
    }
  }
  s_dam_proc = tp_proc;
  return false;
}

// WW's void-out fall (checkFallCode, port rule "tp void drop"): TP's drop
// before a void restart (daAlink_c::checkRestartRoom): 1000 in a King Bulblin
// joust (checkBoarSingleBattle: knocked off the bridge he is back on her at
// once), 3000 in Snowpeak (F_SP114), else 2000 (= WW's own 100 * fall HIO 20).
// The joust fall took him 3.2 s to restart, TP Link 1.0 s.
f32 ZmTpVoidDrop() {
  if (::daAlink_c::checkStageName("F_SP114")) {
    return 3000.0f;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a != nullptr && a->checkBoarSingleBattle()) {
    return 1000.0f;
  }
  return 2000.0f;
}

// His head on her (picks Q4 A, Q6): TP Link's lock-on target from her back
// (mTargetedActor: L on her) and, in TP's PROC_HORSE_LOOK_DOWN (Ganondorf
// fallen from his horse: ANM_GANON_ON_HORSE, sword out), Ganondorf - WW's own
// head look (setNeckAngle with mode flag 0x80 aiming at ZmPuppetLook's point,
// as his talks: head_turn.inc). Called from ZmPuppetHorse each frame he
// rides.
extern cXyz g_zm_puppet_look;  // (event_puppet.inc)
extern bool g_zm_puppet_look_on;
namespace {
// Ganondorf, as ZmHstoryFindGanon found him (nullptr: not found).
fopAc_ac_c* s_hs_ganon = nullptr;
// fopAcIt_Executor callback: keeps Ganondorf (B_GND) in s_hs_ganon; returns 1
// for him, else 0.
int ZmHstoryFindGanon(void* p, void*) {
  fopAc_ac_c* ac = reinterpret_cast<fopAc_ac_c*>(p);
  if (fopAcM_GetName(ac) != ::fpcNm_B_GND_e) {
    return 0;
  }
  s_hs_ganon = ac;
  return 1;
}
// His head is turned by ZmHstoryLook (let go once there is no target).
bool s_hs_looking = false;
}  // namespace
void ZmHstoryLook(daPy_lk_c* b, ::daAlink_c* a, int tp_proc) {
  fopAc_ac_c* t = nullptr;
  if (tp_proc == ::daAlink_c::PROC_HORSE_LOOK_DOWN) {
    s_hs_ganon = nullptr;
    ::fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(ZmHstoryFindGanon),
                       nullptr);
    t = s_hs_ganon;
  } else if (a->mTargetedActor != nullptr) {
    t = a->mTargetedActor;
  }
  if (t != nullptr) {
    g_zm_puppet_look = t->eyePos;
    if (tp_proc == ::daAlink_c::PROC_HORSE_LOOK_DOWN) {
      // (main, after D2: TP Link looks down and forward with his face in
      // profile - his head pitched down, turned toward Ganondorf by at most
      // HORSELOOKDOWN yaw degrees off her heading, so his face stays in TP's
      // shot)
      const cXyz from = a->eyePos;
      const cXyz d = t->eyePos - from;
      // (TP Link's facing along her saddle: her facing angle is not her drawn
      // heading here)
      const s16 base = a->shape_angle.y;
      const s16 lim = static_cast<s16>(g_zm_hs_look_down[0] * 182.044f);
      const s16 yaw = static_cast<s16>(
          base + std::clamp<int>(static_cast<s16>(cM_atan2s(d.x, d.z) - base),
                                 -lim, lim));
      const s16 pitch = static_cast<s16>(g_zm_hs_look_down[1] * 182.044f);
      g_zm_puppet_look =
          from + cXyz(cM_ssin(yaw) * cM_scos(pitch), -cM_ssin(pitch),
                      cM_scos(yaw) * cM_scos(pitch)) *
                     400.0f;
    }
    g_zm_puppet_look_on = true;
    b->onModeFlg(daPy_lk_c::ModeFlg_00000080);
    if (!s_hs_looking) {
      ::zm::Dev("horse: his head looks at {} (TP proc {:#x})",
                fopAcM_getProcNameString(t), tp_proc);
    }
    s_hs_looking = true;
  } else if (s_hs_looking) {
    g_zm_puppet_look_on = false;
    b->offModeFlg(daPy_lk_c::ModeFlg_00000080);
    s_hs_looking = false;
  }
}

// TP's jump on her (PROC_HORSE_JUMP 0x3e / LAND 0x3f: fences, the ranch gate;
// main, after A4: Q5 B): TP Link leans forward over the jump - his upper body
// leans forward too (HORSEJUMPLEAN deg on his body-lean joint, eased in and out
// on TP's frames); and at the landing TP Link's hips drop low into her back,
// his stay at the saddle height they had riding (ZmPuppetHorsePlace: his
// hips not lower than the saddle + his riding hip height).
bool ZmHstoryJumpProc(int p) {
  return p == ::daAlink_c::PROC_HORSE_JUMP || p == ::daAlink_c::PROC_HORSE_LAND;
}
// Each riding frame: his lean over TP's jump and how far it may tip at the
// landing; while he plainly rides, his seat height and her mean pitch measured.
void ZmHstoryJumpFrame(::daAlink_c* a, int tp_proc) {
  const bool jump = ZmHstoryJumpProc(tp_proc);
  if (jump) {
    s_hs_jump_after = 24;
  } else if (s_hs_jump_after > 0) {
    --s_hs_jump_after;
  }
  // (TP Link leans from the take-off through the whole flight to the landing:
  // on for all of PROC_HORSE_JUMP, eased out during PROC_HORSE_LAND - critic
  // r1)
  ::daHorse_c* h = static_cast<::daHorse_c*>(a->mRideAcKeep.getActor());
  const int tj = g_zm_hs_jnt[0];
  const bool mare = h != nullptr && fopAcM_GetName(h) == ::fpcNm_HORSE_e;
  // her saddle's pitch (+: nose down, as ZmHorseTilt tips him) over her
  // plain-riding mean
  const f32 pitch = mare ? ZmHorseTilt(a).x * (360.0f / 65536.0f) : 0.0f;
  const f32 down =
      mare && s_hs_pitch_base > -1.0e8f ? pitch - s_hs_pitch_base : 0.0f;
  // At the jump's tail (she noses down to land) and the landing TP Link's upper
  // body stays about upright while she pitches nose-down; his hips follow her
  // saddle (seat), so (main, critic r1 A: his head was almost on her neck) his
  // upper body is never tipped further forward in the world than when plainly
  // riding (her mean saddle pitch + his riding lean, + HORSELANDUP deg):
  // whatever her pitch plus his flight lean would put past that is taken back
  // out at his body-lean joint. Early in the flight (her nose up) that never
  // bites - his flight lean shows as before; as she noses down his lean gives
  // way smoothly (her pitch is smooth), into the upright landing.
  const bool window = jump || s_hs_jump_after > 0;
  cLib_addCalc2(
      &s_hs_jump_lean_now,
      tp_proc == ::daAlink_c::PROC_HORSE_JUMP ? g_zm_hs_jump_lean : 0.0f, 0.35f,
      4.0f);
  // (his upper body's tip past his riding one, deg)
  const f32 over = s_hs_jump_lean_now + down - g_zm_hs_land_up;
  if (window && mare && s_hs_pitch_base > -1.0e8f) {
    s_hs_land_up_now = std::fmax(0.0f, over);
  } else {
    cLib_addCalc2(&s_hs_land_up_now, 0.0f, 0.5f, 6.0f);
  }
  if (!mare || a->mpLinkModel == nullptr || tj < 0) {
    return;
  }
  // (dev: his lean and TP Link's hips over her saddle through the jump)
  if (jump || s_hs_jump_after > 0) {
    ::zm::Dev(
        "hjump TP proc {:#x} f {:.0f} lean {:.1f} up {:.1f} (her pitch {:.1f} base {:.1f}) tpHipDy {:.1f} seatDy {:.1f}",
        tp_proc, a->mUnderFrameCtrl[0].getFrame(), s_hs_jump_lean_now,
        s_hs_land_up_now, pitch, s_hs_pitch_base,
        a->mpLinkModel->getAnmMtx(static_cast<u16>(tj))[1][3] -
            h->getSaddleMtx()[1][3],
        s_hs_seat_dy);
  }
  if (!jump && s_hs_jump_after == 0 &&
      tp_proc != ::daAlink_c::PROC_HORSE_RIDE &&
      tp_proc != ::daAlink_c::PROC_HORSE_GETOFF &&
      tp_proc != ::daAlink_c::PROC_HORSE_HANG) {
    const f32 dy = a->mpLinkModel->getAnmMtx(static_cast<u16>(tj))[1][3] -
                   h->getSaddleMtx()[1][3];
    s_hs_seat_dy = s_hs_seat_dy < -1.0e8f
                       ? dy
                       : s_hs_seat_dy + (dy - s_hs_seat_dy) * 0.05f;
    s_hs_pitch_base = s_hs_pitch_base < -1.0e8f
                          ? pitch
                          : s_hs_pitch_base + (pitch - s_hs_pitch_base) * 0.05f;
  }
}
// ZmPuppetHorsePlace: TP Link's hip height for his hips (kept from sinking
// under the saddle in TP's jump / landing) Through TP's jump, its landing and
// her recovery after it he stays seated astride as when riding: his hips at his
// own riding height over her saddle joint, following the saddle (TP Link stands
// in the stirrups there, +42..49 over it: his short legs following that height
// perched him on top of the saddle - critic r1). Only in the riding procs it is
// for: any other TP proc (getting off, the backflip, a knock-off, a hang, the
// next mount) clears the window.
bool ZmHstorySeatProc(int p) {
  return p == ::daAlink_c::PROC_HORSE_JUMP ||
         p == ::daAlink_c::PROC_HORSE_RUN ||
         p == ::daAlink_c::PROC_HORSE_LAND ||
         p == ::daAlink_c::PROC_HORSE_WAIT ||
         p == ::daAlink_c::PROC_HORSE_TURN ||
         p == ::daAlink_c::PROC_HORSE_CUT ||
         p == ::daAlink_c::PROC_HORSE_CUT_CHARGE_READY ||
         p == ::daAlink_c::PROC_HORSE_CUT_TURN ||
         p == ::daAlink_c::PROC_HORSE_DAMAGE;
}
// On a boar (TP's checkBoarRide, seated: not getting on / off): his hips from
// TP Link's by HORSEBOARSEAT=x,y,z (in its frame: x left, y up, z forward) -
// the boar's saddle is a raised shell TP Link sits down in, legs hanging
// outside it
cXyz ZmHstoryBoarSeat(::daAlink_c* a) {
  if (a == nullptr || !a->checkBoarRide()) {
    return cXyz::Zero;
  }
  if (a->mProcID == ::daAlink_c::PROC_HORSE_GETOFF) {
    // (getting off: eased out over TP's first frames of the slide off (0..10) -
    // it went in the first frame, a 25 pop up: critic r1)
    const f32 t =
        std::clamp(a->mUnderFrameCtrl[0].getFrame() / 10.0f, 0.0f, 1.0f);
    return g_zm_hs_boar_seat * (1.0f - t);
  }
  if (a->mProcID == ::daAlink_c::PROC_HORSE_RIDE) {
    // (getting on: eased in over TP's clamber, frames 17..46 - no 25 drop as
    // the mount ends)
    const f32 t = std::clamp((a->mUnderFrameCtrl[0].getFrame() - 17.0f) / 29.0f,
                             0.0f, 1.0f);
    return g_zm_hs_boar_seat * t;
  }
  return g_zm_hs_boar_seat;
}
// The blend from a boar's mount pose into the seated pose (HORSEBOARMOUNT's 4th
// value, frames; Epona: HORSEMOUNTMORF)
f32 ZmHstoryBoarMountMorf(::daAlink_c* a, f32 morf) {
  return a->checkBoarRide() && g_zm_hs_boar_mount[0] != 0
             ? static_cast<f32>(g_zm_hs_boar_mount_morf)
             : morf;
}
// ZmPuppetHorse, getting on: a boar's slower mount (HORSEBOARMOUNT). True:
// his pose set here.
bool ZmHstoryBoarMount(daPy_lk_c* b, ::daAlink_c* a, int tp_proc,
                       int& puppet_anm) {
  if (g_zm_hs_boar_mount[0] == 0 || tp_proc != ::daAlink_c::PROC_HORSE_RIDE ||
      !a->checkBoarRide()) {
    return false;
  }
  const f32 f = a->mUnderFrameCtrl[0].getFrame(),
            f0 = static_cast<f32>(g_zm_hs_boar_mount[1]),
            f1 = static_cast<f32>(g_zm_hs_boar_mount[2]);
  if (f < f0 || f >= f1) {
    return false;
  }
  ZmHorseUpper(b, 0);
  ZmHorsePose(b, puppet_anm, g_zm_hs_boar_mount[0], -1.0f,
              (f - f0) / std::max(1.0f, f1 - f0));
  return true;
}
f32 ZmHstorySeatY(::daAlink_c* a, f32 hip_y) {
  if (!a->checkHorseRide() || !ZmHstorySeatProc(a->mProcID)) {
    s_hs_jump_after = 0;
    return hip_y;
  }
  if ((!ZmHstoryJumpProc(a->mProcID) && s_hs_jump_after == 0 &&
       a->mProcID != ::daAlink_c::PROC_HORSE_RUN) ||
      s_hs_seat_dy < -1.0e8f) {
    return hip_y;
  }
  ::daHorse_c* h = static_cast<::daHorse_c*>(a->mRideAcKeep.getActor());
  if (h == nullptr || fopAcM_GetName(h) != ::fpcNm_HORSE_e) {
    return hip_y;
  }
  return h->getSaddleMtx()[1][3] + s_hs_seat_dy;
}

// Knocked off her (TP's PROC_LARGE_DAMAGE after a hit on her: King Bulblin's
// joust, Ganondorf's charge, a rider's club; pick Q7: WW's own large damage):
// ZmPuppetLeave hands him back as WW's large damage at TP's knock - TP's
// angle and speeds, TP's gravity and deceleration (throw_damage.inc, as TP's
// own throw damage) - not a plain fall keeping TP's speed with WW's gravity:
// that flew him ~5x as far off a joust bridge and 3-4 s to the void restart (TP
// Link: ~1 s). True: handed back here.
//
// (throw_damage.inc)
void ZmThrowDamageRequest(s16 angle, f32 h, f32 v, int damage, int any_time,
                          int kind);
bool ZmHstoryLeaveLarge(daPy_lk_c* b) {
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  if (tp == nullptr || tp->mProcID != ::daAlink_c::PROC_LARGE_DAMAGE ||
      b->mAcch.ChkGroundHit()) {
    return false;
  }
  ZmThrowDamageRequest(tp->current.angle.y, tp->speedF, tp->speed.y, 0, 1, 0);
  ::zm::Dev(
      "event over: WW Link knocked off (TP large damage: angle {:#x} speed {:.1f}, {:.1f})",
      static_cast<u16>(tp->current.angle.y), tp->speedF, tp->speed.y);
  return true;
}

// The key catch's arm (main D81, critic r1: turning his shoulder about his
// forward axis on top of itemget's raised, bent arm swept it across his
// forehead): his upper arm (LARMA) aimed out toward his left - HORSEKEYARM's
// fwdDeg forward of it, upDeg up - and his forearm (LARMB) straightened along
// it, both by s_hs_key_arm's weight (TP f5..10 out, held to f14, in by f20): TP
// Link's arm flung out, hand open, for the key's light. Joint callbacks at his
// model's calc (children follow).
//
// (his upper arm's direction after the aim: the forearm straightened along it)
cXyz s_hs_key_arm_dir(0.0f, 1.0f, 0.0f);
// The arm joints' callbacks before ours: called first, and put back by
// ZmHstoryArmRemove.
::J3DJointCallBack s_hs_key_cb_prev[2] = {nullptr, nullptr};
// the world direction of a joint's bone: its child's offset turned by the
// joint's matrix
cXyz ZmHstoryBoneDir(const Mtx& m, int child) {
  const Vec& t = ::j3dSys.getModel()
                     ->getModelData()
                     ->getJointNodePointer(static_cast<u16>(child))
                     ->getTransformInfo()
                     .mTranslate;
  cXyz d(m[0][0] * t.x + m[0][1] * t.y + m[0][2] * t.z,
         m[1][0] * t.x + m[1][1] * t.y + m[1][2] * t.z,
         m[2][0] * t.x + m[2][1] * t.y + m[2][2] * t.z);
  if (d.abs() > 0.0001f) {
    d.normalizeZP();
  }
  return d;
}
// the joint's matrix turned about its own position by the turn taking dir d to
// t, weight w; returns where d went
cXyz ZmHstoryAimJoint(int jnt, const cXyz& d, const cXyz& t, f32 w) {
  Mtx& cur = ::J3DSys::mCurrentMtx;
  const cXyz ax(d.y * t.z - d.z * t.y, d.z * t.x - d.x * t.z,
                d.x * t.y - d.y * t.x);
  const f32 sn = ax.abs();
  if (sn < 0.0001f) {
    return d;
  }
  const f32 ang = std::atan2(sn, d.x * t.x + d.y * t.y + d.z * t.z) * w;
  const Vec axis = {ax.x / sn, ax.y / sn, ax.z / sn};
  const cXyz p(cur[0][3], cur[1][3], cur[2][3]);
  Mtx r, m, out;
  MTXRotAxisRad(r, &axis, ang);
  MTXCopy(cur, m);
  m[0][3] = m[1][3] = m[2][3] = 0.0f;
  MTXConcat(r, m, out);
  out[0][3] = p.x;
  out[1][3] = p.y;
  out[2][3] = p.z;
  MTXCopy(out, cur);
  ::j3dSys.getModel()->setAnmMtx(static_cast<u16>(jnt), out);
  cXyz nd;
  MTXMultVecSR(r, &d, &nd);
  return nd;
}
// The callback on LARMA (`i` 0) or LARMB (`i` 1).
template <int i>
int ZmHstoryArmCb(::J3DJoint* node, int timing) {
  if (s_hs_key_cb_prev[i]) {
    s_hs_key_cb_prev[i](node, timing);
  }
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (timing != 0 || s_hs_key_arm <= 0.0f || b == nullptr ||
      b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return 1;
  }
  const f32 w = std::fmin(1.0f, i == 0 ? s_hs_key_arm : s_hs_key_elbow);
  Mtx& cur = ::J3DSys::mCurrentMtx;
  if (i == 0) {  // (LARMA: out to his left, forward, up)
    const s16 yaw = b->shape_angle.y;
    const f32 fw = g_zm_hs_key_arm[2] * 0.0174533f,
              up = g_zm_hs_key_arm[3] * 0.0174533f;
    const cXyz left(cM_scos(yaw), 0.0f, -cM_ssin(yaw)),
        fwd(cM_ssin(yaw), 0.0f, cM_scos(yaw));
    const cXyz h = left * std::cos(fw) + fwd * std::sin(fw);
    const cXyz t = h * std::cos(up) + cXyz(0.0f, std::sin(up), 0.0f);
    s_hs_key_arm_dir = ZmHstoryAimJoint(
        CL_JNT_LARMA_JNT_e, ZmHstoryBoneDir(cur, CL_JNT_LARMB_JNT_e), t, w);
  } else {  // (LARMB: straight along the upper arm)
    ZmHstoryAimJoint(CL_JNT_LARMB_JNT_e,
                     ZmHstoryBoneDir(cur, CL_JNT_CL_LHANDA_e), s_hs_key_arm_dir,
                     w);
  }
  return 1;
}
// A new body (scene change): his model's joints outlive the old one. Off again
// before the body hooks its own arm callbacks (FpArmInstall): hooked over
// this one, whose "previous" is that same callback, the two called each other
// for ever - the game crashed on the next scene after any ride on Epona (stack
// overflow, cdb trace 2026-11-24 D_MN09B restart)
void ZmHstoryArmRemove(daPy_lk_c* b) {
  static const ::J3DJointCallBack kCb[2] = {ZmHstoryArmCb<0>, ZmHstoryArmCb<1>};
  const int jnt[2] = {CL_JNT_LARMA_JNT_e, CL_JNT_LARMB_JNT_e};
  for (int i = 0; i < 2; ++i) {
    ::J3DJoint* j =
        b->mpCLModelData->getJointNodePointer(static_cast<u16>(jnt[i]));
    if (j->getCallBack() == kCb[i]) {
      j->setCallBack(s_hs_key_cb_prev[i]);
    }
  }
}
// Puts the key catch's arm callbacks on his model's LARMA / LARMB, keeping the
// ones there before; never twice.
void ZmHstoryArmInstall(daPy_lk_c* b) {
  static const ::J3DJointCallBack kCb[2] = {ZmHstoryArmCb<0>, ZmHstoryArmCb<1>};
  const int jnt[2] = {CL_JNT_LARMA_JNT_e, CL_JNT_LARMB_JNT_e};
  for (int i = 0; i < 2; ++i) {
    ::J3DJoint* j =
        b->mpCLModelData->getJointNodePointer(static_cast<u16>(jnt[i]));
    if (j->getCallBack() != kCb[i]) {
      s_hs_key_cb_prev[i] = j->getCallBack();
      j->setCallBack(kCb[i]);
    }
  }
}

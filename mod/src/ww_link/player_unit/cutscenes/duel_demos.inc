// Cutscene group D (CS_DUEL): TP's duel / boss demos that put an item in TP
// Link's hands, drawn as WW Link (LOOK = WW, LOGIC = TP: TP keeps running them,
// the event puppet plays WW poses - user picks 2026-10-22):
//   Ganondorf's sword push (d_a_b_gnd.cpp: changeDemoMode 89, prm0 0-4 ->
//                          procSwordPush, ANM_GANON_CHANCE + prm0),
//   his finish (90 -> procGanonFinish), Phantom Zant's cut (d_a_e_pz.cpp: 0x24
//                          prm0 0x16 -> procCutFinishInit(2), the
//   stab), Ook's boomerang (d_a_e_mk.cpp: 28 -> procDemoBoomerangCatch), Fyrus'
//                          chain (d_a_e_fm.cpp: 0x43 ->
//   procFmChainStrongPull).
// Lab previews (nothing runs without the live tuning file ZM_DEV_LANTERN_FILE),
// lines of the tuning file:
//   CSDEMO=mode,prm0,prm1  TP Link gets an event of his own and that demo mode,
//                          as those actors give it (changeOriginalDemo +
//                          changeDemoMode); a new line changes the mode
//   CSPOSE=tpProcHex,prm0,wwAnmHex,rate,item[,from] while TP Link runs that
//   proc (prm0 -1: any) WW Link (the event
//                          puppet) plays that WW animation from frame 'from' at
//                          'rate' (0: held there); item 0 none, 1 his sword in
//                          hand, 2 his boomerang in hand
//   CSARC=name             an object archive TP Link's demo animations come
//                          from (daPy_anmHeap_c::loadData arc list: "B_gnd"
//                          holds the sword push / finish, arc no. 7) loaded
//                          first, as the boss has it
//   CSFIN=up,fwd,frame,rate,scale WW's last blow on Ganondorf: lowered / moved
//   by its end, start frame, rate,
//                          leap height scale
//   CSCAM=dist,height,angleDeg the event camera close on him (angle from his
//   front; 0 = facing him)
// Included in player_unit.cc inside namespace ww.
namespace {
// One TP proc -> WW pose row (a CSPOSE line or a kCsDuelPoses row): TP's proc
// and demo prm0 (-1: any), the WW animation, its rate and start frame, and
// what is in his hand (0 nothing, 1 his sword, 2 his boomerang).
struct ZmCsPose {
  int proc, prm0, ww;
  f32 rate, from;
  int item;
};
// The CSPOSE lines of the tuning file (ZmCsduelRead).
ZmCsPose s_cs_poses[16];
int s_cs_pose_n = 0;
int s_cs_mode = -1, s_cs_prm0 = 0, s_cs_prm1 = 0;  // wanted (CSDEMO)
// given to TP Link
int s_cs_on_mode = -1, s_cs_on_prm0 = -1, s_cs_on_prm1 = -1;
// TP Link is in the event of his own (CSDEMO).
bool s_cs_event = false;
// the pose the puppet plays (CSPOSE line or kCsDuelPoses row)
int s_cs_key = -1;
f32 s_cs_cam[3] = {0.0f, 0.0f, 0.0f};  // CSCAM
char s_cs_arc[16] = {};                // CSARC
// The load of the CSARC archive, and whether it is done.
request_of_phase_process_class s_cs_arc_phase = {};
bool s_cs_arc_done = false;
}  // namespace
// His last blow on Ganondorf (ZmCsduelFinish): WW's leap starts at frame 27
// of ANM_COMBO_LINK (0-26: WW's run around Ganondorf's legs, no room for it on
// TP's fallen Ganondorf), played so its stab (frame 75, the sword driven down
// into Ganondorf's forehead) lands on TP's (TP's sword goes in at frame 28: 48
// / 28 = 1.71x). WW leaps to a standing Ganondorf's forehead: body 680 up at
// the top, 233 when the sword is in (traced); TP's Ganondorf lies on the ground
// and TP Link's leap tops out lower. His leap's height is scaled 0.6 and he is
// lowered 125 by the stab (user: the sword comes DOWN into the fallen
// Ganondorf): ~300 at the top, the blade's tip at TP's (just under TP Link's
// feet). CSFIN=end lowering,forward,startFrame,rate,heightScale (lab tuning)
// replaces these.
f32 s_cs_fin[5] = {-125.0f, 0.0f, 27.0f, 1.71f, 0.6f};
// his body's height in the animation (last frame: root joint over his position)
f32 s_cs_fin_root_up = 0.0f;
f32 s_cs_fin_base_y = 0.0f;  // (his position's height last frame)
f32 s_cs_fin_t = 0.0f;  // its progress (0 at the start frame, 1 at the stab)

// Reads the CS lines of the live tuning file, every other frame. Without a
// CSDEMO line the lab demo is off.
void ZmCsduelRead() {
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_tick = 0;
  // (every other frame: recordings line up with the lines)
  if (s_file == nullptr || (s_tick++ % 2) != 0) {
    return;
  }
  FILE* f = std::fopen(s_file, "r");
  if (f == nullptr) {
    return;
  }
  char line[160];
  int n = 0;
  bool demo = false;
  s_cs_cam[0] = 0.0f;
  while (std::fgets(line, sizeof(line), f)) {
    int m = -1, p0 = 0, p1 = 0;
    if (std::sscanf(line, "CSDEMO=%i,%i,%i", &m, &p0, &p1) >= 1) {
      s_cs_mode = m;
      s_cs_prm0 = p0;
      s_cs_prm1 = p1;
      demo = true;
      continue;
    }
    if (std::sscanf(line, "CSARC=%15s", s_cs_arc) == 1) {
      continue;
    }
    if (std::sscanf(line, "CSFIN=%f,%f,%f,%f,%f", &s_cs_fin[0], &s_cs_fin[1],
                    &s_cs_fin[2], &s_cs_fin[3], &s_cs_fin[4]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "CSCAM=%f,%f,%f", &s_cs_cam[0], &s_cs_cam[1],
                    &s_cs_cam[2]) >= 1) {
      continue;
    }
    ZmCsPose p{0, -1, 0, 1.0f, 0.0f, 0};
    if (n < 16 && std::sscanf(line, "CSPOSE=%x,%i,%x,%f,%d,%f", &p.proc,
                              &p.prm0, &p.ww, &p.rate, &p.item, &p.from) >= 3) {
      s_cs_poses[n++] = p;
    }
  }
  std::fclose(f);
  s_cs_pose_n = n;
  if (!demo) {
    s_cs_mode = -1;
  }
}

// Each frame before TP or WW runs Link (tp_player_hooks.cc)
void ZmDuelLab(::daAlink_c* a);  // parry.inc
// Runs the lab previews of the tuning file (CSARC, CSDEMO, CSCAM) and the
// parry lab (ZmDuelLab).
void ZmCsduelLab(::daAlink_c* a) {
  ZmDuelLab(a);
  ZmCsduelRead();
  if (s_cs_arc[0] != 0 && !s_cs_arc_done) {
    const int r = ::dComIfG_resLoad(&s_cs_arc_phase, s_cs_arc);
    if (r != cPhs_COMPLEATE_e) {
      return;
    }
    s_cs_arc_done = true;
    ::zm::Dev("csduel: archive {} loaded", s_cs_arc);
  }
  if (s_cs_mode < 0 || a == nullptr) {
    return;
  }
  if (!s_cs_event) {
    if (!a->eventInfo.checkCommandDemoAccrpt()) {
      ::fopAcM_orderPotentialEvent(a, 2, 0xFFFF, 0);
      a->eventInfo.onCondition(2);
      return;
    }
    s_cs_event = true;
    a->changeOriginalDemo();
    ::zm::Dev("csduel: TP Link in an event of his own");
  }
  if (s_cs_mode != s_cs_on_mode || s_cs_prm0 != s_cs_on_prm0 ||
      s_cs_prm1 != s_cs_on_prm1) {
    s_cs_on_mode = s_cs_mode;
    s_cs_on_prm0 = s_cs_prm0;
    s_cs_on_prm1 = s_cs_prm1;
    a->changeDemoMode(static_cast<u32>(s_cs_mode), s_cs_prm0, s_cs_prm1, 0);
    ::zm::Dev("csduel: TP demo mode {} prm0 {:#x} prm1 {}", s_cs_mode,
              s_cs_prm0, s_cs_prm1);
  }
  if (s_cs_cam[0] > 0.0f) {
    if (camera_process_class* cam =
            ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0))) {
      const s16 y = static_cast<s16>(a->shape_angle.y +
                                     static_cast<s16>(s_cs_cam[2] * 182.044f));
      cXyz center = a->current.pos;
      center.y += 70.0f;
      cXyz eye(center.x + s_cs_cam[0] * cM_ssin(y), center.y + s_cs_cam[1],
               center.z + s_cs_cam[0] * cM_scos(y));
      cam->mCamera.Stop();
      cam->mCamera.Set(center, eye, 55.0f, 0);
    }
  }
}

// TP Link's demo procs -> WW poses (user picks, 2026-10-22): TP's proc and its
// demo prm0 (-1: any) give the WW animation, its rate, start frame and what is
// in his hand (0 nothing, 1 his sword, 2 his boomerang). Single animations:
// they hold their last frame.
constexpr ZmCsPose kCsDuelPoses[] = {
    // Ganondorf's sword push (d_a_b_gnd.cpp, changeDemoMode 89 with prm0 = TP's
    // stage; TP Link mashes A):
    // WW's block push/pull poses with the sword drawn
    //
    // even: braced
    {::daAlink_c::PROC_SWORD_PUSH, 0, daPy_lk_c::ANM_WAITPUSHPULL, 1.0f, 0.0f,
     1},
    // losing: pushed back
    {::daAlink_c::PROC_SWORD_PUSH, 1, daPy_lk_c::ANM_WALKPULL, 0.6f, 0.0f, 1},
    // winning: pushing
    {::daAlink_c::PROC_SWORD_PUSH, 2, daPy_lk_c::ANM_WALKPUSH, 0.6f, 0.0f, 1},
    // he wins: forward slash
    {::daAlink_c::PROC_SWORD_PUSH, 3, daPy_lk_c::ANM_CUTR, 1.0f, 0.0f, 1},
    // he loses: knocked back
    {::daAlink_c::PROC_SWORD_PUSH, 4, daPy_lk_c::ANM_DAMB, 1.0f, 0.0f, 1},
    // Phantom Zant's scripted cut (d_a_e_pz.cpp, mode 0x24 prm0 0x16 -> TP's
    // finishing stab): WW's lunge stab
    {::daAlink_c::PROC_CUT_FINISH, 0x16, daPy_lk_c::ANM_CUTF, 1.0f, 0.0f, 1},
    // Ook drops the Gale Boomerang (d_a_e_mk.cpp, mode 28 ->
    // procDemoBoomerangCatch, which equips it): WW's
    // boomerang catch, the boomerang in his hand
    {::daAlink_c::PROC_DEMO_BOOMERANG_CATCH, -1, daPy_lk_c::ANM_BOOMCATCH, 1.0f,
     0.0f, 2},
    // Fyrus' chain (d_a_e_fm.cpp, mode 0x43 -> procFmChainStrongPull, the
    // yank): WW's pull walk, twice its
    // speed, in place
    {::daAlink_c::PROC_CHAIN_STRONG_PULL, -1, daPy_lk_c::ANM_WALKPULL, 2.0f,
     0.0f, 0},
    // TP's Deku Baba catch (tp_player_hooks.cc "dkcaught", main D59; pose
    // candidate B
    // pending main's pick): WW's struggle,
    // then WW's forward roll for TP's roll out
    {::daAlink_c::PROC_DK_CAUGHT, -1, daPy_lk_c::ANM_LINK_MOGAKI, 1.0f, 0.0f,
     0},
    {::daAlink_c::PROC_FRONT_ROLL_SUCCESS, -1, daPy_lk_c::ANM_ROLLF, 1.0f, 0.0f,
     0},
};

// Puts pose `p` on the puppet when `key` (the row it came from) or the
// puppet's animation changed: the item in his hand, then the WW animation.
// Always returns true.
bool ZmCsduelApply(daPy_lk_c* b, const ZmCsPose& p, int key, int tp_proc,
                   int prm0, int& puppet_anm) {
  if (key != s_cs_key || puppet_anm != p.ww) {
    s_cs_key = key;
    if (p.item == 1 && b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
      b->deleteEquipItem(FALSE);
      b->setSwordModel(FALSE);
    } else if (p.item == 2 && b->mEquipItem != dItemNo_BOOMERANG_e) {
      b->deleteEquipItem(FALSE);
      b->mEquipItem = dItemNo_BOOMERANG_e;
      b->makeItemType();
    } else if (p.item == 0 && b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
      b->deleteEquipItem(FALSE);
    }
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(p.ww), p.rate,
                          p.from, -1, 5.0f);
    puppet_anm = p.ww;
    ::zm::Dev("csduel: WW pose {:#x} for TP proc {:#x} prm0 {} (item {})", p.ww,
              tp_proc, prm0, p.item);
  }
  b->m34C2 = 0;
  return true;
}

// The event puppet (event_puppet.inc): TP Link's proc now as a WW pose (a
// CSPOSE line first). False: not one of these.
bool ZmPuppetCsduel(daPy_lk_c* b, int tp_proc, int prm0, int& puppet_anm) {
  for (int i = 0; i < s_cs_pose_n; ++i) {
    const ZmCsPose& p = s_cs_poses[i];
    if (p.proc != tp_proc || (p.prm0 >= 0 && p.prm0 != prm0)) {
      continue;
    }
    return ZmCsduelApply(b, p,
                         i * 256 + (prm0 & 0xFF) + (p.ww << 16) +
                             (static_cast<int>(p.from) << 25),
                         tp_proc, prm0, puppet_anm);
  }
  int i = 0;
  for (const ZmCsPose& p : kCsDuelPoses) {
    ++i;
    if (p.proc != tp_proc || (p.prm0 >= 0 && p.prm0 != prm0)) {
      continue;
    }
    return ZmCsduelApply(b, p, 0x40000000 + i * 256 + (prm0 & 0xFF), tp_proc,
                         prm0, puppet_anm);
  }
  s_cs_key = -1;
  return false;
}

// Ganondorf's end (d_a_b_gnd.cpp: changeDemoMode 90 -> procGanonFinish, TP Link
// on the fallen Ganondorf's chest, his sword down into him; user: "in WW Link
// jumps and stabs Ganon in the head"): WW's own last blow, Link's leap and stab
// into Ganondorf's forehead at the end of The Wind Waker - tww
// dProcLastCombo(_init) (d_a_player_dproc.inc, not compiled here: its stub does
// nothing), done here under WW's proc id so WW's draw treats it as his (the
// shield follows its own animation, no sword-blur top): ANM_COMBO_LINK, his
// sword's COMBO_KEN and his shield's COMBO_TATE at the body's frame, its
// voices; from the frame TP's finish starts, where TP Link is. True: it runs
// (the puppet stays out). Lab tuning line CSFIN=up,forward,startFrame.
bool ZmCsduelFinish(daPy_lk_c* b, int tp_proc) {
  if (tp_proc != ::daAlink_c::PROC_GANON_FINISH) {
    if (b->mCurProc == daPy_lk_c::daPyProc_DEMO_LAST_COMBO_e) {
      // (his shield's own animation back: tww makeBgWait's ATNGSHA)
      if (J3DAnmTransform* bck = reinterpret_cast<J3DAnmTransform*>(
              dComIfG_getObjectRes("Link", dRes_INDEX_LINK_BCK_ATNGSHA_e))) {
        b->mAtngshaBck.init(bck, false, J3DFrameCtrl::EMode_NONE, 1.0f, 0, -1,
                            false);
      }
      b->m35E8 = b->m35EC = 0.0f;
    }
    return false;
  }
  J3DFrameCtrl& fc = b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e];
  if (b->mCurProc != daPy_lk_c::daPyProc_DEMO_LAST_COMBO_e) {
    b->commonProcInit(daPy_lk_c::daPyProc_DEMO_LAST_COMBO_e);
    b->setSingleMoveAnime(daPy_lk_c::ANM_COMBO_LINK, s_cs_fin[3], s_cs_fin[2],
                          -1, -1.0f);
    b->mNormalSpeed = 0.0f;
    if (b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
      b->deleteEquipItem(FALSE);
      b->setSwordModel(FALSE);
    }
    b->mSwordAnim.changeBckOnly(
        b->getItemAnimeResource(dRes_INDEX_LKANM_BCK_COMBO_KEN_e));
    b->m35E8 = b->m35EC = 0.0f;
    s_cs_fin_t = 0.0f;
    s_cs_fin_root_up = 0.0f;
    if (J3DAnmTransform* bck = reinterpret_cast<J3DAnmTransform*>(
            dComIfG_getObjectRes("Link", dRes_INDEX_LINK_BCK_COMBO_TATE_e))) {
      b->mAtngshaBck.init(bck, false, J3DFrameCtrl::EMode_NONE, 0.0f, 0, -1,
                          true);
    }
    b->setFootEffectPosType(4);
    b->setBlurPosResource(dRes_INDEX_LKANM__LASTCOMBO_POS_e);
    // (WW: his voice turning to Ganondorf at frame 0, the attack's at the leap,
    // frame 27)
    b->seStartOnlyReverb(s_cs_fin[2] >= 27.0f ? JA_SE_LK_V_GN_LAST_ATTACK
                                              : JA_SE_LK_V_TURN_INTO_GN);
    ::zm::Dev("csduel: WW's last blow on Ganondorf ({} frames)",
              static_cast<int>(fc.getEnd()));
  }
  // (tww dProcLastCombo: sword and shield at the body's frame; the stab's voice
  // at frame 27)
  b->m35EC = b->m35E8 = fc.getFrame();
  const f32 len = static_cast<f32>(fc.getEnd()) - s_cs_fin[2];
  s_cs_fin_t = len > 0.0f ? cLib_minMaxLimit(
                                (fc.getFrame() - s_cs_fin[2]) / len, 0.0f, 1.0f)
                          : 1.0f;
  if (s_cs_fin_t > 0.0f) {
    s_cs_fin_root_up = b->mpCLModel->getAnmMtx(0)[1][3] - s_cs_fin_base_y;
  }
  if (fc.checkPass(27.0f)) {
    b->resetFootEffect();
    b->seStartOnlyReverb(JA_SE_LK_V_GN_LAST_ATTACK);
  }
  return true;
}

// Where he is during it: TP Link's place, lowered (and moved) over the leap
// (s_cs_fin)
void ZmCsduelPlace(::daAlink_c* tp, cXyz* pos) {
  if (tp->mProcID != ::daAlink_c::PROC_GANON_FINISH) {
    return;
  }
  pos->y += s_cs_fin[0] * s_cs_fin_t - (1.0f - s_cs_fin[4]) * s_cs_fin_root_up;
  s_cs_fin_base_y = pos->y;
  pos->x += s_cs_fin[1] * s_cs_fin_t * cM_ssin(tp->shape_angle.y);
  pos->z += s_cs_fin[1] * s_cs_fin_t * cM_scos(tp->shape_angle.y);
}

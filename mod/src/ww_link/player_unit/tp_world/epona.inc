// TP's Epona for WW Link (user, 2026-10-27): TP's rules, WW's look. Included in
// player_unit.cc inside namespace ww, before event_puppet.inc.
//
// TP (d_a_horse.cpp, d_a_alink_horse.inc, d_a_alink.cpp): Epona waiting (her
// proc WAIT, not with Link as a wolf) gives attention type ETC when Link stands
// more than 0x2800 (~56 deg) off her facing (daHorse_c::acceptPlayerRide;
// riding with Zelda also less than 0x5800). TP Link's setDoStatus shows "Get
// on" (BUTTON_STATUS_GET_ON) for her when !checkMagicArmorHeavy and
// checkReinRideBgCheck (no wall between Link and her side); A ->
// procHorseRideInit (in Ordon F_SP103 with Colin's no-ride talk ready:
// procWaitInit, Colin's event). From there TP's horse procs ride her (spurs,
// turning, stopping, the sword, items, getting off), TP Link's position is her
// saddle (setSyncHorsePos), his animations follow her gait (setSyncHorse).
//
// Here TP's own code runs Link the whole ride (tp_player_hooks.cc: handoff
// "horse") and WW Link is drawn on Epona in TP Link's place (event_puppet.inc
// puppet), his hips on TP Link's hips. What starts it is his: TP's "Get on" by
// her and A (TP's procHorseRideInit on TP Link).

// (epona_story.inc: the story parts' lines)
bool ZmHstoryTune(const char* line);
// (epona_story.inc: his seat in TP's jumps)
f32 ZmHstorySeatY(::daAlink_c* a, f32 hip_y);
// (epona_story.inc: no sword yet in TP's comeback)
bool ZmHstorySwordHidden(::daAlink_c* a, int tp_proc);
// (epona_story.inc: his rodeo cling lifted onto her back)
f32 ZmHstoryRodeoLift();
f32 ZmHstoryRodeoRoll();  // (epona_story.inc: his rodeo roll, deg)
// (epona_story.inc: his seat on a boar)
cXyz ZmHstoryBoarSeat(::daAlink_c* a);
// (epona_story.inc: the boar mount's blend into the seat)
f32 ZmHstoryBoarMountMorf(::daAlink_c* a, f32 morf);
namespace {
// dev tuning (live tuning file ZM_DEV_LANTERN_FILE, re-read every 30 frames):
//   HORSEPOSE=wwAnmHex,frame   his pose riding (frame < 0: played at its own
//                              pace)
//   HORSEMOUNT=a,b,n           getting on: WW anim a spread over TP's mount
//                              frames 0..n, then b (0xFF: riding pose)
//   HORSEDOWN=a,b,n            getting off: the same
//   HORSEHIP=x,y,z             his hips from TP Link's (in her frame: x left, y
//                              up, z forward)
//   HORSEJNT=tp,ww             the hip joints matched (TP Link's, his)
//   HORSEUPPER=bckIdxHex,frame his upper body from another animation (LKANM bck
//                              index; none: 0)
//   HORSEYAW=deg               his pose turned
//   HORSECAM=dist,height,deg   lab camera on her rider (angle from her front)
//
// (ANM_WALKPULL round 12: the user's pick, 5.png; played to and fro: HORSEPLAY)
int g_zm_hs_pose[2] = {0x80, 12};
// HORSEUPPER=bck,frame: his arms at the reins (user: lower, at TP Link's hands)
// - WW walkpull's low-fist frames on his upper body, swung with the pose
// (HORSEARMS)
int g_zm_hs_upper[2] = {0x133, 0};
// HORSELEAN=deg: his body tipped forward (ZmHorseJntCb)
f32 g_zm_hs_lean = 2.0f;
f32 g_zm_hs_head = 3.0f;  // HORSEHEAD=deg: his head tipped down
// HORSEARMDROP=deg: his shoulders turned down (zm_horse_arm_cb)
f32 g_zm_hs_arm_drop = 28.0f;
// HORSEARMS=k: his arms' frame swing per frame of the pose's swing
f32 g_zm_hs_arms = 0.5f;
// HORSEBOOMCAM=dist,height: lab camera beside the thrown boomerang
f32 g_zm_hs_boom_cam[2] = {0.0f, 0.0f};
// HORSEARROWCAM=dist,height: lab camera on his last arrow lying about
f32 g_zm_hs_arrow_cam[2] = {0.0f, 0.0f};
// HORSESWORDUP=bck,frame: his upper body while his sword is out between swings
// (user pick B:
// WW's sword idle WAITS, the sword down at his side as TP's; 0: the reins)
int g_zm_hs_sword_up[2] = {0x126, 0};
// HORSESHOOTF=n: his release n frames into TP's ASHOOT (TP's arms let go there)
int g_zm_hs_shoot_delay = 3;
// HORSECAMFOOT=1: HORSECAM on Link on foot too (lab references)
int g_zm_hs_cam_foot = 0;
// HORSEAIM=0|1: TP's bow aim on her seen from TP's camera (0) or WW's on-foot
// bow camera (1, user pick)
int g_zm_hs_aim = 1;
// HORSEPUTNOW=n: (lab) put her beside Link again (each new n)
int g_zm_hs_put_now = 0;
// HORSESPINTRAIL=0: (dev) TP's spin streak instead of his WW sword trail
int g_zm_hs_spin_trail = 1;
// HORSEARROWAIM=0|1: (dev) TP's arrow from her first-person view on its own
// line (0) or to the view's point (1)
int g_zm_hs_arrow_aim = 1;
// HORSEFREEZE=f: (dev) TP's mount / get off / hit held at its frame f
f32 g_zm_hs_freeze = 0.0f;
// HORSEFREEZE=f,phase: (dev) the hang held only in its phase (0 knocked, 1
// climbing back)
int g_zm_hs_freeze_phase = -1;
// HORSEDBG=1: his and TP Link's hands in her frame, every 2 s (dev)
int g_zm_hs_dbg = 0;
// HORSECUT=left,right,charge,chargeFrame,spin (bck: cutl, cutr, cutturnp,
// cutturn)
int g_zm_hs_cut[5] = {0x4F, 0x52, 0x5D, 5, 0x58};
// HORSEPLAY=centre,swing,cycles per stride,still rate: his pose played to and
// fro
// round its frame (user: WALKPULL playing, not frozen), on her gait
f32 g_zm_hs_play[4] = {12.0f, 4.0f, 1.0f, 0.04f};
// That swing's phase (radians), eased onto her stride.
f32 s_hs_phase = 0.0f;
f32 s_hs_play = 12.0f;  // (the pose's frame this frame)
// HORSESPUR=bck,frame,play (user: WW walkpull played on his arms, a rein snap)
int g_zm_hs_spur[3] = {0x133, 0, 1};
int g_zm_hs_tilt = 1;  // HORSETILT=0 her facing / 1 her saddle's tilt
// TP's proc when ZmPuppetHorse last ran to its end (a new swing or spin
// starts where it differs).
int s_hs_last_cut_proc = -1;
// (HORSESWORDUP pose on: his arms not dropped to the reins)
bool s_hs_sword_rest = false;
bool s_hs_lash = false;  // his spur move is on (a new lash starts it again)
f32 g_zm_hs_yaw = 0.0f;  // HORSEYAW=deg: his pose turned
// HORSELOOKDOWNBODY=deg: his body turned to his left in TP's LOOK_DOWN (main
// D57)
f32 g_zm_hs_look_down_body = 65.0f;
// (user: WW jump start over TP's hop - TP frames 0..17, its rise onto her -
// then the riding pose, from where TP Link's hips sit on the saddle. EPONA2's
// 39 hid a low TP mount: ZmHorseStart's posMove)
int g_zm_hs_mount[3] = {0x3C, 0xFF, 17};
// HORSEMOUNTMORF=frames: the blend into the riding pose (lab)
f32 g_zm_hs_mount_morf = 4.0f;
// HORSEHANG=a,b: TP's hit on her (PROC_HORSE_HANG: knocked off her side, then
// climbs back) - WW anim a over TP's knock, b over its climb (user pick A: WW's
// ledge hang HANGING, then its climb HANGUP; 0xFF the riding pose, 0 none)
int g_zm_hs_hang[2] = {0x50, 0x51};
// HORSEHANGUPMAX=k: how much of HANGUP he plays climbing back
f32 g_zm_hs_hang_up_max = 0.5f;
// HORSEHANGCLIMB=k: his climb (HANGUP) over this part of TP's climb back, then
// seated (HANGUP ends standing on the ledge: he stood on her saddle)
f32 g_zm_hs_hang_climb = 0.35f;
// (user: WW Z-target side hop over TP's frames 0..30, then its landing; TP's
// side)
int g_zm_hs_down[3] = {0x10, 0x12, 30};
f32 g_zm_hs_hip[3] = {0.0f, 0.0f, 0.0f};  // HORSEHIP=x,y,z
int g_zm_hs_jnt[2] = {1, 0x1E};           // HORSEJNT=tp,ww
// (4th: the look point's height over TP Link's place)
f32 g_zm_hs_cam[4] = {0.0f, 0.0f, 0.0f, 10.0f};
// A lab camera (HORSECAM, HORSEARROWCAM, HORSEBOOMCAM) holds the camera.
bool s_hs_cam_on = false;

bool s_hs_start = false;  // he got on this frame (ZmHorseStart)
// TP's procHorseRideInit place and facing (put back after the mirror)
cXyz s_hs_start_pos;
csXyz s_hs_start_angle;
f32 s_hs_start_y = 0.0f;       // (TP's place's height then)
f32 s_hs_start_feet_y = 0.0f;  // (his feet when he got on)
// (getting on: TP Link's hip height over his feet less his)
f32 s_hs_mount_drop = 0.0f;
// HORSEMOUNTRISE=from,to: TP's rise onto her (procHorseRide: frames 11..16)
f32 g_zm_hs_mount_rise[2] = {11.0f, 16.0f};
bool s_hs_tilted = false;  // drawn tilted with her last frame
bool s_hs_hip_ok = false;  // s_hs_hip_local measured
// his hip joint from his position last frame (in his drawn frame)
cXyz s_hs_hip_local;
// his hands' midpoint from his position last frame (in his drawn frame)
cXyz s_hs_hand_local;
// HORSEHANGGLUE=0|1|2: hanging on her side / climbing back, his hands on TP
// Link's hands (1), his hips on TP's (0), hands only climbing (2)
int g_zm_hs_hang_glue = 1;
// TP's proc in his last puppet frame on her (-1: that frame was not on her).
int s_hs_last_proc = -1;
s16 s_hs_yaw = 0;  // his drawn facing

// Returns true for TP's horse and boar procs (PROC_HORSE_RIDE to
// PROC_BOAR_RUN).
bool ZmHorseProc(int p) {
  return (p >= ::daAlink_c::PROC_HORSE_RIDE && p <= ::daAlink_c::PROC_BOAR_RUN);
}
// TP's Clawshot pulling him off her (critic: TP's rules - on a hookable spot
// TP's procHorseHookshot* flies TP Link off Epona: PROC_HOOKSHOT_FLY 0xc6, then
// its wall / ceiling hang 0xc7..0xcb): TP's code keeps running him through
// those procs (tp_player_hooks.cc TpHorse: the "horse" hand-off), he drawn in
// WW's own hookshot flight and hang poses with his claw and chain at TP's; WW's
// code takes him back once TP is in a plain proc again, his hookshot put away
// first (WW's hookshot without its WW actor crashed WW's next item check).
// Worked out once a frame in ZmHorseLab.
bool ZmHorsePullProc(int p) {
  return p >= ::daAlink_c::PROC_HOOKSHOT_FLY &&
         p <= ::daAlink_c::PROC_HOOKSHOT_WALL_SHOOT;
}
bool s_hs_pull = false;    // TP's clawshot pull that started on her runs now
bool s_hs_on_her = false;  // last frame: TP rode her or its pull ran (he drawn)
// Returns true while the clawshot pull that started on her runs on TP Link `a`.
bool ZmHsPulled(::daAlink_c* a) {
  return s_hs_pull && a != nullptr && ZmHorsePullProc(a->mProcID);
}
// R+A on her (user, 2026-10-30: WW's backflip off her rump, landing behind her
// facing her way). TP's own rule: R on her crouches TP Link along her neck
// (checkHorseLieAnime), which shows "Dismount", and A then backflips him off
// her (setHorseGetOff: procBackJumpInit - TP's ride cleared by its
// commonProcInit -> rideGetOff; procHorseTurn the same in TP's turn). TP
// decides when (in the open, by a wall, sword out alike); his WW backflip
// (procBackJump_init: WW's arc and landing) flies him from that frame on, his
// code running.
bool s_hs_flip = false;  // TP's backflip off her started: his WW backflip next
// his WW backflip off her flies (ZmHorseNoCollision)
bool s_hs_flip_fly = false;
f32 s_hs_flip_ground = 0.0f;  // the ground under TP Link as he starts it
// his WW backflip from her saddle (ZmHorsePullFrame saw TP's backflip off
// her start: this one, TP's turn R+A, TP's enemy-near get off)
void ZmHorseFlipStart(::daAlink_c* a) {
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  static const bool kDevTpLinkOn = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  // (lab: TP's own Link - TP's backflip, no WW body)
  if (b == nullptr || kDevTpLinkOn) {
    return;
  }
  // (TP keeps its sword drawn)
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e &&
      b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
    b->deleteEquipItem(FALSE);
  }
  b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
  b->mSightPacket.offDrawFlg();
  b->shape_angle.x = b->shape_angle.z = b->current.angle.x =
      b->current.angle.z = 0;
  // (facing her way)
  if (fopAc_ac_c* h = ::dComIfGp_getHorseActor()) {
    b->shape_angle.y = h->shape_angle.y;
  }
  b->current.angle.y = b->shape_angle.y;
  // from TP Link's place (her centre line, TP's backflip's start): his seated
  // place is his hips' glue, ~80 to her side of it - his backflip landed that
  // far off her line (user: not directly behind her)
  b->current.pos = a->current.pos;
  b->old = b->current;
  // (her push on his body cylinder from the frame before: ~70 to her side in
  // his first frame)
  b->mStts.ClrCcMove();
  b->procBackJump_init();
  s_hs_flip_fly = true;
  // (WW drops into its fall 30 under the jump's start: from her saddle that is
  // still in the air - the landing behind her)
  b->m3688.y = s_hs_flip_ground + b->m_HIO->mBackJump.m.field_0x1C + 1.0f;
  // (TP's back jump's 5 frames of it: TP's proc no longer runs)
  a->offModeFlg(0x2000);
  ::zm::Dev(
      "horse: WW backflip off her from ({:.0f},{:.0f},{:.0f}) facing {:#x}",
      b->current.pos.x, b->current.pos.y, b->current.pos.z,
      static_cast<int>(static_cast<u16>(b->shape_angle.y)));
}

// (dev: where the backflip off her lands - TP Link's and his - in her frame: x
// her left, z ahead; yaw from hers)
void ZmHorseFlipLog(::daAlink_c* a) {
  static int s_tp_proc = -1, s_ww_proc = -1;
  static cXyz s_h_pos;
  static s16 s_h_yaw = 0;
  static bool s_watch = false;
  fopAc_ac_c* h = ::dComIfGp_getHorseActor();
  if (h == nullptr) {
    return;
  }
  if (a->mProcID == ::daAlink_c::PROC_BACK_JUMP &&
      s_tp_proc != ::daAlink_c::PROC_BACK_JUMP && s_hs_on_her) {
    s_watch = true;
    s_h_pos = h->current.pos;
    s_h_yaw = h->shape_angle.y;
    ::zm::Dev(
        "flipland start: her ({:.0f},{:.0f},{:.0f}) yaw {:#x} spd {:.1f} | TP ({:.0f},{:.0f},{:.0f})",
        s_h_pos.x, s_h_pos.y, s_h_pos.z,
        static_cast<int>(static_cast<u16>(s_h_yaw)), h->speedF,
        a->current.pos.x, a->current.pos.y, a->current.pos.z);
  }
  auto local = [&](const cXyz& p) {
    const cXyz d = p - s_h_pos;
    return cXyz(d.x * cM_scos(s_h_yaw) - d.z * cM_ssin(s_h_yaw), d.y,
                d.x * cM_ssin(s_h_yaw) + d.z * cM_scos(s_h_yaw));
  };
  if (s_watch && a->mProcID != s_tp_proc &&
      (a->mProcID == ::daAlink_c::PROC_BACK_JUMP_LAND ||
       a->mProcID == ::daAlink_c::PROC_LAND)) {
    const cXyz l = local(a->current.pos);
    ::zm::Dev(
        "flipland TP: side {:.0f} back {:.0f} (ahead {:.0f}) yaw off {:#x}",
        l.x, -l.z, l.z,
        static_cast<int>(
            static_cast<u16>(static_cast<s16>(a->shape_angle.y - s_h_yaw))));
  }
  s_tp_proc = a->mProcID;
  if (daPy_lk_c* b = daPy_getPlayerLinkActorClass();
      b != nullptr && s_watch && g_zm_hs_dbg == 8) {
    const cXyz l = local(b->current.pos);
    ::zm::Dev(
        "flipfly WW proc {} side {:.1f} back {:.1f} y {:.1f} | speed ({:.1f},{:.1f},{:.1f}) spF {:.1f} ang {:#x} m34C2 {} ccmove ({:.1f},{:.1f})",
        static_cast<int>(b->mCurProc), l.x, -l.z, b->current.pos.y, b->speed.x,
        b->speed.y, b->speed.z, b->speedF,
        static_cast<int>(static_cast<u16>(b->current.angle.y)),
        static_cast<int>(b->m34C2), b->mStts.GetCCMoveP()->x,
        b->mStts.GetCCMoveP()->z);
  }
  if (daPy_lk_c* b = daPy_getPlayerLinkActorClass(); b != nullptr && s_watch) {
    if (b->mCurProc != s_ww_proc &&
        (b->mCurProc == daPy_lk_c::daPyProc_BACK_JUMP_LAND_e ||
         b->mCurProc == daPy_lk_c::daPyProc_LAND_e)) {
      const cXyz l = local(b->current.pos);
      ::zm::Dev(
          "flipland WW: side {:.0f} back {:.0f} (ahead {:.0f}) yaw off {:#x}",
          l.x, -l.z, l.z,
          static_cast<int>(
              static_cast<u16>(static_cast<s16>(b->shape_angle.y - s_h_yaw))));
      s_watch = false;
    }
    s_ww_proc = b->mCurProc;
  }
}

// Each frame (ZmHorseLab): follows TP's backflip off her and TP's clawshot
// pull off her. Once neither ride nor pull runs: his WW backflip if TP's
// backflip ended the ride, and the items he and TP Link held put away.
void ZmHorsePullFrame(::daAlink_c* a) {
  ZmHorseFlipLog(a);
  if (s_hs_on_her && a->mProcID == ::daAlink_c::PROC_BACK_JUMP && !s_hs_flip) {
    s_hs_flip = true;
    // (the ground there)
    cXyz p(a->current.pos.x, a->current.pos.y, a->current.pos.z);
    a->mLinkGndChk.SetPos(&p);
    s_hs_flip_ground = ::dComIfG_Bgsp().GroundCross(&a->mLinkGndChk);
  } else if (a->mProcID != ::daAlink_c::PROC_BACK_JUMP) {
    s_hs_flip = false;
  }
  const bool horse =
      a->checkHorseRide() || a->checkBoarRide() || ZmHorseProc(a->mProcID);
  if (ZmHorsePullProc(a->mProcID)) {
    if (s_hs_on_her && !s_hs_pull) {
      ::zm::Dev("horse: TP's clawshot pulls him off her (TP proc {:#x})",
                static_cast<int>(a->mProcID));
    }
    s_hs_pull = s_hs_pull || s_hs_on_her;
  } else {
    s_hs_pull = false;
  }
  const bool on = horse || s_hs_pull;
  if (s_hs_on_her && !on && s_hs_flip) {
    ZmHorseFlipStart(a);
    s_hs_flip_ground = 0.0f;
  }
  if (s_hs_on_her && !on) {
    // the hand-back to his own code: TP's items he held for TP on her put away
    // (his WW bow / hookshot have no WW actor)
    if (daPy_lk_c* b = daPy_getPlayerLinkActorClass();
        b != nullptr &&
        (b->mEquipItem == dItemNo_HOOKSHOT_e ||
         b->checkBowItem(b->mEquipItem)) &&
        b->mActorKeepEquip.getActor() == nullptr) {
      b->deleteEquipItem(FALSE);
      b->mSightPacket.offDrawFlg();
      b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
      ::zm::Dev("horse: hand-back - his item put away (TP proc {:#x})",
                static_cast<int>(a->mProcID));
    }
    // and TP Link's clawshot, put away by TP's own code (deleteEquipItem): his
    // code clears TP Link's equip item without TP's model and animation going
    // (body.inc) - riding again, TP's next clawshot drew a freed one (crash)
    if (a->mEquipItem == ::dItemNo_HOOKSHOT_e ||
        a->mEquipItem == ::dItemNo_W_HOOKSHOT_e) {
      a->deleteEquipItem(FALSE, FALSE);
      ::zm::Dev("horse: hand-back - TP Link's clawshot put away");
    }
  }
  s_hs_on_her = on;
}

// Reads the HORSE* lines (and epona_story.inc's) of the tuning file every
// 30 frames. Many values go back to their defaults when their line is gone;
// the others keep their last values.
void ZmHorseDevRead() {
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
  bool cam = false, up = false, yaw = false, hip = false, dbg = false;
  g_zm_hs_cam[3] = 10.0f;
  g_zm_hs_aim = 1;
  g_zm_hs_arrow_aim = 1;
  g_zm_hs_spin_trail = 1;
  g_zm_hs_cam_foot = 0;
  g_zm_hs_sword_up[0] = 0x126;
  g_zm_hs_hang_climb = 0.35f;
  g_zm_hs_hang[0] = 0x50;
  g_zm_hs_hang[1] = 0x51;
  g_zm_hs_sword_up[1] = 0;
  g_zm_hs_shoot_delay = 3;
  g_zm_hs_boom_cam[0] = 0.0f;
  g_zm_hs_arrow_cam[0] = 0.0f;
  g_zm_hs_freeze = 0.0f;
  g_zm_hs_freeze_phase = -1;
  g_zm_hs_hang_glue = 1;
  while (std::fgets(line, sizeof(line), f)) {
    if (std::sscanf(line, "HORSEPOSE=%x,%d",
                    reinterpret_cast<unsigned*>(&g_zm_hs_pose[0]),
                    &g_zm_hs_pose[1]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEMOUNTMORF=%f", &g_zm_hs_mount_morf) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEMOUNTRISE=%f,%f", &g_zm_hs_mount_rise[0],
                    &g_zm_hs_mount_rise[1]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEMOUNT=%x,%x,%d",
                    reinterpret_cast<unsigned*>(&g_zm_hs_mount[0]),
                    reinterpret_cast<unsigned*>(&g_zm_hs_mount[1]),
                    &g_zm_hs_mount[2]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEHANGCLIMB=%f", &g_zm_hs_hang_climb) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEHANGUPMAX=%f", &g_zm_hs_hang_up_max) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEHANGGLUE=%d", &g_zm_hs_hang_glue) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEHANG=%x,%x",
                    reinterpret_cast<unsigned*>(&g_zm_hs_hang[0]),
                    reinterpret_cast<unsigned*>(&g_zm_hs_hang[1])) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEDOWN=%x,%x,%d",
                    reinterpret_cast<unsigned*>(&g_zm_hs_down[0]),
                    reinterpret_cast<unsigned*>(&g_zm_hs_down[1]),
                    &g_zm_hs_down[2]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEHIP=%f,%f,%f", &g_zm_hs_hip[0], &g_zm_hs_hip[1],
                    &g_zm_hs_hip[2]) >= 1) {
      hip = true;
      continue;
    }
    if (std::sscanf(line, "HORSEJNT=%i,%i", &g_zm_hs_jnt[0], &g_zm_hs_jnt[1]) >=
        1) {
      continue;
    }
    if (std::sscanf(line, "HORSEUPPER=%x,%d",
                    reinterpret_cast<unsigned*>(&g_zm_hs_upper[0]),
                    &g_zm_hs_upper[1]) >= 1) {
      up = true;
      continue;
    }
    if (std::sscanf(line, "HORSECUT=%x,%x,%x,%d,%x",
                    reinterpret_cast<unsigned*>(&g_zm_hs_cut[0]),
                    reinterpret_cast<unsigned*>(&g_zm_hs_cut[1]),
                    reinterpret_cast<unsigned*>(&g_zm_hs_cut[2]),
                    &g_zm_hs_cut[3],
                    reinterpret_cast<unsigned*>(&g_zm_hs_cut[4])) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSESPUR=%x,%d,%d",
                    reinterpret_cast<unsigned*>(&g_zm_hs_spur[0]),
                    &g_zm_hs_spur[1], &g_zm_hs_spur[2]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSETILT=%d", &g_zm_hs_tilt) == 1) {
      continue;
    }
    if (ZmHstoryTune(line)) {
      continue;
    }
    if (std::sscanf(line, "HORSEARMS=%f", &g_zm_hs_arms) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEARMDROP=%f", &g_zm_hs_arm_drop) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSELEAN=%f", &g_zm_hs_lean) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEHEAD=%f", &g_zm_hs_head) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEAIM=%d", &g_zm_hs_aim) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSESPINTRAIL=%d", &g_zm_hs_spin_trail) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEPUTNOW=%d", &g_zm_hs_put_now) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEARROWAIM=%d", &g_zm_hs_arrow_aim) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSECAMFOOT=%d", &g_zm_hs_cam_foot) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSESWORDUP=%x,%d",
                    reinterpret_cast<unsigned*>(&g_zm_hs_sword_up[0]),
                    &g_zm_hs_sword_up[1]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSESHOOTF=%d", &g_zm_hs_shoot_delay) == 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEBOOMCAM=%f,%f", &g_zm_hs_boom_cam[0],
                    &g_zm_hs_boom_cam[1]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEARROWCAM=%f,%f", &g_zm_hs_arrow_cam[0],
                    &g_zm_hs_arrow_cam[1]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEFREEZE=%f,%d", &g_zm_hs_freeze,
                    &g_zm_hs_freeze_phase) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSEDBG=%d", &g_zm_hs_dbg) == 1) {
      dbg = true;
      continue;
    }
    if (std::sscanf(line, "HORSEPLAY=%f,%f,%f,%f", &g_zm_hs_play[0],
                    &g_zm_hs_play[1], &g_zm_hs_play[2],
                    &g_zm_hs_play[3]) >= 1) {
      continue;
    }
    if (std::sscanf(line, "HORSELOOKDOWNBODY=%f", &g_zm_hs_look_down_body) ==
        1) {
      continue;
    }
    if (std::sscanf(line, "HORSEYAW=%f", &g_zm_hs_yaw) == 1) {
      yaw = true;
      continue;
    }
    if (std::sscanf(line, "HORSECAM=%f,%f,%f,%f", &g_zm_hs_cam[0],
                    &g_zm_hs_cam[1], &g_zm_hs_cam[2], &g_zm_hs_cam[3]) >= 1) {
      cam = true;
      continue;
    }
  }
  std::fclose(f);
  if (!cam) {
    g_zm_hs_cam[0] = 0.0f;
  }
  if (!up) {
    g_zm_hs_upper[0] = 0x133;
    g_zm_hs_upper[1] = 0;
  }
  if (!yaw) {
    g_zm_hs_yaw = 0.0f;
  }
  if (!dbg) {
    g_zm_hs_dbg = 0;
  }
  if (!hip) {
    g_zm_hs_hip[0] = g_zm_hs_hip[1] = g_zm_hs_hip[2] = 0.0f;
  }
}

// her rotation (TP Link rides in it): local (x left, y up, z forward) <-> world
void ZmHorseRot(const csXyz& a, Mtx m) {
  mDoMtx_stack_c::ZXYrotS(a.x, a.y, a.z);
  mDoMtx_copy(mDoMtx_stack_c::get(), m);
}
// Turns `v` from her frame `m` (ZmHorseRot) into the world.
cXyz ZmHorseToWorld(const Mtx m, const cXyz& v) {
  return cXyz(m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
              m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
              m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z);
}
// Turns `v` from the world into her frame `m` (the transposed rotation).
cXyz ZmHorseToLocal(const Mtx m, const cXyz& v) {
  return cXyz(m[0][0] * v.x + m[1][0] * v.y + m[2][0] * v.z,
              m[0][1] * v.x + m[1][1] * v.y + m[2][1] * v.z,
              m[0][2] * v.x + m[1][2] * v.y + m[2][2] * v.z);
}

// TP Link's facing seen from his root joint (TP's mount / get off animations
// turn him from her side)
s16 ZmHorseTpRootYaw(::daAlink_c* a) {
  MtxP r = a->mpLinkModel->getAnmMtx(0);
  // (TP's root joint: its z axis is TP Link's left)
  return static_cast<s16>(cM_atan2s(r[0][2], r[2][2]) - 0x4000);
}

// his tilt on her: her facing's pitch / roll, or (HORSETILT=1) her saddle's as
// TP's setSyncHorsePos reads it for its saddle-bound animations (MtxToRot of
// the saddle joint, roll - 0x4000): rearing, galloping
csXyz ZmHorseTilt(::daAlink_c* a) {
  ::daHorse_c* h = static_cast<::daHorse_c*>(a->mRideAcKeep.getActor());
  if (h == nullptr) {
    return csXyz(0, 0, 0);
  }
  // (a boar: TP's setSyncBoarPos sets TP Link's own angles from the boar's ride
  // matrix every frame - its pitch / roll)
  if (fopAcM_GetName(h) == ::fpcNm_E_WB_e) {
    return csXyz(a->shape_angle.x, a->shape_angle.y, a->shape_angle.z);
  }
  if (g_zm_hs_tilt == 0 || fopAcM_GetName(h) != ::fpcNm_HORSE_e) {
    return csXyz(h->shape_angle.x, h->shape_angle.y, h->shape_angle.z);
  }
  csXyz r;
  mDoMtx_MtxToRot(h->getSaddleMtx(), &r);
  return csXyz(r.x, r.y, static_cast<s16>(r.z - 0x4000));
}

// Colin's "no riding" talk in Ordon (TP daAlink_searchKolin: orders his event)
void* ZmHorseSearchKolin(void* ac, void*) {
  fopAc_ac_c* a = reinterpret_cast<fopAc_ac_c*>(ac);
  if (fopAcM_GetName(a) == ::fpcNm_NPC_KOLIN_e &&
      (static_cast<::daNpc_Kolin_c*>(a))->orderNoRideEvt()) {
    return a;
  }
  return nullptr;
}
}  // namespace

// tp_player_hooks.cc TpHorse: TP's clawshot pull off her runs (TP's code keeps
// him)
bool ZmHorsePulled(::daAlink_c* a) { return ZmHsPulled(a); }

// The A press on "Get on" (TP checkNextActionFromButton BUTTON_STATUS_GET_ON
// for fpcNm_HORSE_e / E_WB): TP's procHorseRideInit on TP Link from his place.
// TP's code rides from the next frame.
BOOL ZmHorseStart(daPy_lk_c* b, fopAc_ac_c* horse) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || horse == nullptr) {
    return FALSE;
  }
  if (::daAlink_c::checkStageName("F_SP103") &&
      ::fopAcIt_Judge(static_cast<fopAcIt_JudgeFunc>(ZmHorseSearchKolin),
                      nullptr)) {
    ::zm::Dev("horse: get on - Colin's no-ride talk (TP procWaitInit)");
    return TRUE;  // (TP: procWaitInit; Colin's event runs)
  }
  // TP puts every item away (procHorseRideInit: deleteEquipItem)
  if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
    b->deleteEquipItem(FALSE);
  }
  a->current.pos = a->old.pos = b->current.pos;
  a->shape_angle = b->shape_angle;
  a->shape_angle.x = a->shape_angle.z = 0;
  a->current.angle = a->shape_angle;
  a->field_0x27f4 = horse;
  a->procHorseRideInit();
  // TP calls procHorseRideInit from inside its execute, and the same execute's
  // posMove then takes the mount's first root step (transAnimeProc's one-shot
  // field_0x2f99 0x10: TP Link's place goes up to his hips, ~100). Called here
  // from his WW frame, TP's next execute ran procHorseRide first, which sets
  // field_0x2f99 to 7 before posMove: that step was lost and TP's whole mount
  // ran ~100 low (hips at her flank, him drawn inside her until setSyncHorsePos
  // put TP Link on the saddle at the end: the pop). TP's order: the proc's
  // init, then posMove.
  a->posMove();
  s_hs_start = true;
  s_hs_start_pos = a->current.pos;
  s_hs_start_angle = a->shape_angle;
  s_hs_start_y = a->current.pos.y;
  s_hs_start_feet_y = b->current.pos.y;
  // (TP's place is TP Link's hips from here on - its first step put them ~100
  // over his feet. His hips stand lower: on TP's they lifted him off the ground
  // before TP Link's hop - the critic's "mount ahead of TP". The difference is
  // let go over TP's rise onto her: ZmPuppetHorsePlace)
  {
    MtxP w = b->mpCLModel->getAnmMtx(static_cast<u16>(g_zm_hs_jnt[1]));
    s_hs_mount_drop = std::max(0.0f, (a->current.pos.y - b->current.pos.y) -
                                         (w[1][3] - b->current.pos.y));
    ::zm::Dev("horse: get on - TP hips {:.0f} over his feet, his {:.0f}",
              a->current.pos.y - b->current.pos.y, w[1][3] - b->current.pos.y);
  }
  b->mNormalSpeed = 0.0f;
  b->speedF = 0.0f;
  s_hs_hip_ok = false;
  ::zm::WwRequestHandoff("horse");
  ::zm::Dev("horse: get on ({}) at ({:.0f}, {:.0f}, {:.0f}), TP mount side {}",
            fopAcM_GetName(horse) == ::fpcNm_HORSE_e ? "Epona" : "boar",
            horse->current.pos.x, horse->current.pos.y, horse->current.pos.z,
            static_cast<int>(a->field_0x2fc0));
  return TRUE;
}

// body.inc, after his pose was mirrored onto TP Link as he hands over: TP's
// procHorseRideInit place and facing put back (the mirror wrote his)
void ZmHorseHandoff(::daAlink_c* a) {
  if (!s_hs_start) {
    return;
  }
  s_hs_start = false;
  a->current.pos = a->old.pos = s_hs_start_pos;
  a->shape_angle = s_hs_start_angle;
  a->current.angle.y = s_hs_start_angle.y;
  a->speed = cXyz::Zero;
  a->speedF = 0.0f;
  a->mNormalSpeed = 0.0f;
}

// checkNextActionFromButton (port rule), after setDoStatus: TP's "Get on" by
// Epona (attention type ETC from her acceptPlayerRide, !checkMagicArmorHeavy,
// checkReinRideBgCheck), A gets on. True: he got on.
bool ZmHorseCheck(daPy_lk_c* b) {
  // (dev HORSEDBG=9: what his attention holds, for a missing "Get on")
  if (g_zm_hs_dbg == 9 && (g_Counter.mTimer % 30) == 0) {
    ::zm::Dev(
        "hgeton: attn {} type {} lock {} ground {} | WW pos ({:.0f}, {:.0f}, {:.0f})",
        b->mpAttnActorA != nullptr ? fopAcM_getProcNameString(b->mpAttnActorA)
                                   : "-",
        b->mpAttnEntryA != nullptr ? static_cast<int>(b->mpAttnEntryA->mType)
                                   : -1,
        b->mpAttnActorLockOn != nullptr ? 1 : 0,
        static_cast<int>(b->mAcch.ChkGroundHit()), b->current.pos.x,
        b->current.pos.y, b->current.pos.z);
  }
  if (b->mpAttnEntryA == nullptr || b->mpAttnActorA == nullptr ||
      b->mpAttnActorLockOn != nullptr) {
    return false;
  }
  if (b->mpAttnEntryA->mType != ::fopAc_attn_ETC_e) {
    return false;
  }
  const s16 name = fopAcM_GetName(b->mpAttnActorA);
  if (name != ::fpcNm_HORSE_e && name != ::fpcNm_E_WB_e) {
    return false;
  }
  if (!b->mAcch.ChkGroundHit() || b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) {
    return false;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || a->checkMagicArmorHeavy()) {
    return false;
  }
  // (TP's wall check runs from TP Link's place: his)
  const cXyz keep = a->current.pos;
  a->current.pos = b->current.pos;
  a->field_0x27f4 = b->mpAttnActorA;
  const BOOL clear = a->checkReinRideBgCheck();
  a->current.pos = keep;
  if (g_zm_hs_dbg == 9 && (g_Counter.mTimer % 30) == 0) {
    ::zm::Dev("hgeton: {} by its side, TP wall check clear {}",
              fopAcM_getProcNameString(b->mpAttnActorA),
              static_cast<int>(clear));
  }
  if (!clear) {
    return false;
  }
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_GET_ON, 0);
  if (!b->doTrigger()) {
    return false;
  }
  return ZmHorseStart(b, b->mpAttnActorA) != FALSE;
}

// TP's hit on her (PROC_HORSE_HANG): its phase (mProcVar3 0 knocked, 1 climbing
// back), his WW anim for it (HORSEHANG), and whether he is off her side (his
// pose not a seated one: TP Link's root's facing)
f32 ZmHorseHangFrac(::daAlink_c* tp) {
  J3DAnmTransform* an = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
  const f32 len = an != nullptr ? static_cast<f32>(an->getFrameMax()) : 1.0f;
  return tp->mUnderFrameCtrl[0].getFrame() / std::max(1.0f, len);
}
// Returns his WW anim for the hang now: HORSEHANG's a or b, 0xFF (the riding
// pose) once he is seated again in the climb back.
int ZmHorseHangAnim(::daAlink_c* tp) {
  if (tp->mProcVar3.field_0x300e != 0 && g_zm_hs_hang[1] != 0xFF &&
      ZmHorseHangFrac(tp) >= g_zm_hs_hang_climb) {
    return 0xFF;
  }
  const int anm =
      tp->mProcVar3.field_0x300e == 0 ? g_zm_hs_hang[0] : g_zm_hs_hang[1];
  // (TP: knocked to his right)
  if (anm == daPy_lk_c::ANM_DAML && tp->mProcVar4.field_0x3010 == 2) {
    return daPy_lk_c::ANM_DAMR;
  }
  return anm;
}
// Returns true while that anim has him off her side (not none, not the riding
// pose, not WW's DAML / DAMR).
bool ZmHorseHangOff(::daAlink_c* tp) {
  const int anm = ZmHorseHangAnim(tp);
  return anm != 0 && anm != 0xFF && anm != daPy_lk_c::ANM_DAML &&
         anm != daPy_lk_c::ANM_DAMR;
}

// TP's HUD prompts on her (A Dismount / Back, the item buttons) kept through
// his puppet frame: WW's execute blanks the do / R / A statuses each frame (as
// ZmWhistlePuppetBefore / after)
u8 s_hs_status[0x4A];  // dComIfG_item_info_class mRStatus .. mNunZSetFlag
bool s_hs_status_saved = false;  // s_hs_status holds this frame's, to put back
cXyz s_hs_mouth_off;  // his barrel's mouth from his place, after his frame
bool s_hs_mouth_ok = false;  // s_hs_mouth_off measured
// ZmPuppetFrame: on TP's horse procs his hips go on TP Link's hips (TP's
// riding animations bob them with her gait), facing her way (getting on / off:
// TP Link's root's way)
void ZmPuppetHorsePlace(::daAlink_c* tp, cXyz* pos, s16* yaw) {
  s_hs_status_saved = false;
  // hanging from TP's clawshot after its pull off her: his barrel's mouth on TP
  // Link's clawshot (TP's root of it in TP Link's hand), as his own hookshot
  // hangs from its claw
  if (tp != nullptr && ZmHsPulled(tp) &&
      tp->mProcID != ::daAlink_c::PROC_HOOKSHOT_FLY && s_hs_mouth_ok) {
    // (TP Link's place in its hookshot hangs is the hook, TP Link facing out
    // from the wall; he hangs facing it, as his own wall hang on foot - his
    // mouth a claw's length out from the hook)
    const s16 y = tp->shape_angle.y;
    *yaw = static_cast<s16>(y + 0x8000);
    *pos = tp->current.pos + cXyz(cM_ssin(y), 0.0f, cM_scos(y)) * 30.0f -
           s_hs_mouth_off;
    if (g_zm_hs_dbg == 7 && (g_Counter.mTimer % 10) == 0) {
      daPy_lk_c* b = daPy_getPlayerLinkActorClass();
      ::zm::Dev(
          "hhook hang: place ({:.0f},{:.0f},{:.0f}) mouthOff ({:.0f},{:.0f},{:.0f}) hidden {} proc {}",
          pos->x, pos->y, pos->z, s_hs_mouth_off.x, s_hs_mouth_off.y,
          s_hs_mouth_off.z, b ? static_cast<int>(b->checkPlayerNoDraw()) : -1,
          b ? static_cast<int>(b->mCurProc) : -1);
    }
    return;
  }
  if (tp == nullptr || tp->mpLinkModel == nullptr ||
      !(tp->checkHorseRide() || tp->checkBoarRide() ||
        ZmHorseProc(tp->mProcID))) {
    return;
  }
  s_hs_status_saved = true;
  std::memcpy(s_hs_status, &::g_dComIfG_gameInfo.play.mItemInfo.mRStatus,
              sizeof(s_hs_status));
  fopAc_ac_c* horse = tp->mRideAcKeep.getActor();
  const bool on_her =
      horse != nullptr && tp->mProcID != ::daAlink_c::PROC_HORSE_RIDE &&
      tp->mProcID != ::daAlink_c::PROC_HORSE_GETOFF &&
      !(tp->mProcID == ::daAlink_c::PROC_HORSE_HANG && ZmHorseHangOff(tp));
  *yaw = on_her && tp->checkHorseRide() ? horse->shape_angle.y
                                        : ZmHorseTpRootYaw(tp);
  if (on_her && tp->mProcID == ::daAlink_c::PROC_HORSE_LOOK_DOWN) {
    // (TP's LOOK_DOWN close-up, main D57: TP Link sits facing along her, face
    // in profile; her facing, her saddle and TP Link's facing all agree there -
    // he showed his back to TP's shot because of his riding pose's turn, below)
    // his WW riding pose (WALKPULL) sits turned to his right of his body's
    // facing; in this side-on shot he is turned back by HORSELOOKDOWN's third
    // value (deg, + = to his left) so he faces along her as TP Link does
    *yaw =
        static_cast<s16>(tp->shape_angle.y +
                         static_cast<s16>(g_zm_hs_look_down_body * 182.044f));
  }
  if (tp->mProcID == ::daAlink_c::PROC_HORSE_GETOFF) {
    // TP's root turns from her facing to face her side as TP Link slides off
    // backwards; his WW side hop goes off facing away from her: the same turn
    // the other way round (her facing at the start - it was turned 180 at once
    // while TP still sat: critic)
    //
    // (her facing: TP lets go of her before the landing)
    static s16 s_off_horse_yaw = 0;
    if (horse != nullptr) {
      s_off_horse_yaw = horse->shape_angle.y;
    }
    *yaw = static_cast<s16>(2 * s_off_horse_yaw - *yaw);
    // landed (WW's landing from TP's frame HORSEDOWN n): TP's animation turns
    // him round to TP Link's facing, which his own body takes when TP's proc
    // ends - turned with it, no snap at the hand-back
    J3DAnmTransform* an = tp->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    const f32 f = tp->mUnderFrameCtrl[0].getFrame(),
              n = static_cast<f32>(g_zm_hs_down[2]),
              end = an != nullptr ? static_cast<f32>(an->getFrameMax()) - 6.0f
                                  : n + 20.0f;
    if (f > n && end > n) {
      const f32 t = std::min(1.0f, (f - n) / (end - n));
      *yaw = static_cast<s16>(
          *yaw + static_cast<s16>(static_cast<f32>(static_cast<s16>(
                                      tp->shape_angle.y - *yaw)) *
                                  t));
    }
  }
  if (on_her) {
    *yaw = static_cast<s16>(*yaw + static_cast<s16>(g_zm_hs_yaw * 182.044f));
  }
  s_hs_yaw = *yaw;
  const int tj = g_zm_hs_jnt[0];
  if (!s_hs_hip_ok || tj < 0 ||
      tj >= static_cast<int>(tp->mpLinkModel->getModelData()->getJointNum())) {
    // (the mount's first puppet frame, his hips not measured yet: on his feet,
    // not at TP's place - TP Link's hips - one frame of him at saddle height
    // before dropping back, critic)
    if (tp->mProcID == ::daAlink_c::PROC_HORSE_RIDE) {
      pos->y = s_hs_start_feet_y + (pos->y - s_hs_start_y);
    }
    return;
  }
  MtxP hip = tp->mpLinkModel->getAnmMtx(static_cast<u16>(tj));
  csXyz ang(0, *yaw, 0);
  if (on_her && (tp->checkHorseRide() || tp->checkBoarRide())) {
    const csXyz t = ZmHorseTilt(tp);
    ang.x = t.x;
    // (with the rodeo's roll (ZmHorseConcat): his hips stay on TP Link's as
    // he rolls - it pivoted his lifted, lying body about his root, swinging him
    // off her flank: critic r1)
    ang.z = static_cast<s16>(t.z +
                             static_cast<s16>(ZmHstoryRodeoRoll() * 182.044f));
  }
  Mtx m;
  ZmHorseRot(ang, m);
  // knocked to her side and climbing back (PROC_HORSE_HANG in his WW ledge hang
  // / climb): TP Link hangs from her saddle by his hands, lying low along her -
  // his hands on TP Link's hands, as WW hangs from a ledge (on the hips his
  // hang's raised arms and his climb stood far above TP Link: critic)
  if (g_zm_hs_hang_glue && tp->mProcID == ::daAlink_c::PROC_HORSE_HANG &&
      ZmHorseHangOff(tp) &&
      (g_zm_hs_hang_glue != 2 || tp->mProcVar3.field_0x300e != 0)) {
    MtxP l = tp->mpLinkModel->getAnmMtx(9), r = tp->mpLinkModel->getAnmMtx(14);
    const cXyz hands((l[0][3] + r[0][3]) * 0.5f, (l[1][3] + r[1][3]) * 0.5f,
                     (l[2][3] + r[2][3]) * 0.5f);
    const cXyz off_h =
        ZmHorseToWorld(m, cXyz(g_zm_hs_hip[0], g_zm_hs_hip[1], g_zm_hs_hip[2]) -
                              s_hs_hand_local);
    pos->set(hands.x + off_h.x, hands.y + off_h.y, hands.z + off_h.z);
    if (g_zm_hs_dbg == 2) {
      ::zm::Dev(
          "htrace place hands ({:.0f},{:.1f},{:.0f}) -> pos ({:.0f},{:.1f},{:.0f})",
          hands.x, hands.y, hands.z, pos->x, pos->y, pos->z);
    }
    return;
  }
  const cXyz off =
      ZmHorseToWorld(m, cXyz(g_zm_hs_hip[0], g_zm_hs_hip[1], g_zm_hs_hip[2]) +
                            ZmHstoryBoarSeat(tp) - s_hs_hip_local);
  pos->set(hip[0][3] + off.x, ZmHstorySeatY(tp, hip[1][3]) + off.y,
           hip[2][3] + off.z);
  // (the rodeo cling: his lying pose's low hips lifted onto her back)
  pos->y += ZmHstoryRodeoLift();
  // getting on: his hips TP Link's hip height lower until TP's rise onto her
  // (TP's frames 11..16), then on them
  if (tp->mProcID == ::daAlink_c::PROC_HORSE_RIDE && tp->field_0x2fc0 != 2) {
    const f32 f = tp->mUnderFrameCtrl[0].getFrame();
    const f32 t = std::clamp(
        (f - g_zm_hs_mount_rise[0]) /
            std::max(1.0f, g_zm_hs_mount_rise[1] - g_zm_hs_mount_rise[0]),
        0.0f, 1.0f);
    pos->y -= s_hs_mount_drop * (1.0f - t);
  }
  if (g_zm_hs_dbg == 2) {
    ::zm::Dev("htrace place pos ({:.0f},{:.1f},{:.0f}) hipLocal y {:.1f}",
              pos->x, pos->y, pos->z, s_hs_hip_local.y);
  }
}

// dev (HORSEDBG=2): per frame of TP's mount / get off / hit on her, where he is
// at a point of the frame
void ZmHorseTrace(const char* where) {
  if (g_zm_hs_dbg != 2) {
    return;
  }
  ::daAlink_c* tp = ::daAlink_getAlinkActorClass();
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (tp == nullptr || tp->mpLinkModel == nullptr ||
      !ZmHorseProc(tp->mProcID)) {
    return;
  }
  MtxP th = tp->mpLinkModel->getAnmMtx(static_cast<u16>(g_zm_hs_jnt[0]));
  if (b == nullptr || b->mpCLModel == nullptr) {  // (TP lab: TP Link's only)
    MtxP t0 = tp->mpLinkModel->getAnmMtx(0),
         th2 = tp->mpLinkModel->getAnmMtx(2),
         tb = tp->mpLinkModel->getBaseTRMtx();
    ::zm::Dev(
        "htrace {} proc {:#x} f {:.1f} | TP pos y {:.1f} 3478 {:.1f} 2b98 {:.1f} 2b9c {:.1f} old y {:.1f} | base y {:.1f} j0 ({:.0f},{:.1f},{:.0f}) hip ({:.0f},{:.1f},{:.0f}) j2 y {:.1f}",
        where, static_cast<int>(tp->mProcID), tp->mUnderFrameCtrl[0].getFrame(),
        tp->current.pos.y, tp->field_0x3478, tp->field_0x2b98, tp->field_0x2b9c,
        tp->old.pos.y, tb[1][3], t0[0][3], t0[1][3], t0[2][3], th[0][3],
        th[1][3], th[2][3], th2[1][3]);
    return;
  }
  MtxP base = b->mpCLModel->getBaseTRMtx();
  MtxP w = b->mpCLModel->getAnmMtx(static_cast<u16>(g_zm_hs_jnt[1]));
  MtxP r = b->mpCLModel->getAnmMtx(0);
  MtxP hd = b->mpCLModel->getAnmMtx(CL_JNT_HEAD_JNT_e);
  ::zm::Dev(
      "htrace {} proc {:#x} f {:.1f} | TP pos y {:.1f} hip ({:.0f},{:.1f},{:.0f}) | WW pos ({:.0f},{:.1f},{:.0f}) base y {:.1f} root y {:.1f} "
      "waist ({:.0f},{:.1f},{:.0f}) head y {:.1f} | proc {} f {:.2f} m34C2 {} m35C4 {:.1f} m3608 {:.1f}",
      where, static_cast<int>(tp->mProcID), tp->mUnderFrameCtrl[0].getFrame(),
      tp->current.pos.y, th[0][3], th[1][3], th[2][3], b->current.pos.x,
      b->current.pos.y, b->current.pos.z, base[1][3], r[1][3], w[0][3], w[1][3],
      w[2][3], hd[1][3], static_cast<int>(b->mCurProc),
      b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e].getFrame(),
      static_cast<int>(b->m34C2), b->m35C4, b->m3608);
}

// TP's spin on her (PROC_HORSE_CUT_TURN) as WW's spin on foot (user pick: WW's
// sword trail, not TP's green streak): WW's procCutTurn / setAtCollision trail
// - ROUNDATTACK 00 / 01 / 02 emitters fed with the sword's blur-root points
// (dPa_cutTurnEcallBack_c), started on the first frame of WW's attack window
// (mCutTurn frames field_0x30..0x34 of his cutturn), 10 points a frame, faded
// out at its end, WW's colours by his sword. On foot the points come from WW's
// baked cutturn path (CUTTURN_POS); seated on her his spin is on his upper body
// only, so they come from his drawn sword (m36C4, set by his frame), swept
// round his body joint between frames. TP's own spin streak
// (setHorseCutTurnEffect: KAITENGIRIH A / B) hidden.
void ZmHorseSpinTrail(daPy_lk_c* b, ::daAlink_c* tp) {
  static bool s_on = false, s_faded = false;
  static cXyz s_last;
  const bool spin = tp->mProcID == ::daAlink_c::PROC_HORSE_CUT_TURN &&
                    b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e;
  if (!spin || !g_zm_hs_spin_trail) {
    if (s_on) {
      b->m331C.end();
      b->m332C.end();
      b->m333C.end();
      s_on = false;
    }
    s_faded = false;
    return;
  }
  for (u32 id : {tp->field_0x3204[0], tp->field_0x3204[1]}) {
    if (::JPABaseEmitter* e = ::dComIfGp_particle_getEmitter(id)) {
      e->stopDrawParticle();
    }
  }
  const f32 f = b->mFrameCtrlUpper[daPy_lk_c::UPPER_MOVE2_e].getFrame();
  const auto& hio = b->m_HIO->mCut.mCutTurn.m;
  if (f >= hio.field_0x30 && f < hio.field_0x34) {
    cXyz* pts = &b->mSwBlur.field_0x304[0];
    if (!s_on) {
      // (WW's colours: normal sword green, Master Sword blue, the fully powered
      // one bright blue)
      static const GXColor kNormalPrm0 = {0x40, 0x60, 0x40, 0xFF},
                           kNormalPrm1 = {0xDC, 0xE6, 0xDC, 0xFF},
                           kNormalEnv = {0xA0, 0xE6, 0xA0, 0xFF};
      static const GXColor kMasterPrm0 = {0x40, 0x40, 0x60, 0xFF},
                           kMasterPrm1 = {0xDC, 0xDC, 0xE6, 0xFF},
                           kMasterEnv = {0xA0, 0xA0, 0xE6, 0xFF};
      static const GXColor kFullPrm0 = {0x40, 0x40, 0xFF, 0xFF},
                           kFullPrm1 = {0xDC, 0xDC, 0xFF, 0xFF},
                           kFullEnv = {0x78, 0x78, 0xFF, 0xFF};
      const GXColor *prm0 = &kMasterPrm0, *prm1 = &kMasterPrm1,
                    *env = &kMasterEnv;
      f32 width = hio.field_0x3C;
      if (b->checkNormalSwordEquip()) {
        prm0 = &kNormalPrm0;
        prm1 = &kNormalPrm1;
        env = &kNormalEnv;
        width = hio.field_0x38;
      } else if (b->checkFinalMasterSwordEquip()) {
        prm0 = &kFullPrm0;
        prm1 = &kFullPrm1;
        env = &kFullEnv;
      }
      const int room = fopAcM_GetRoomNo(b);
      JPABaseEmitter* e1 = dComIfGp_particle_setP1(
          dPa_name::ID_AK_JN_ROUNDATTACK00, &b->current.pos, &b->shape_angle,
          nullptr, 0xFF, &b->m331C, room, prm0, env, nullptr);
      JPABaseEmitter* e2 = dComIfGp_particle_setP1(
          dPa_name::ID_AK_JN_ROUNDATTACK01, &b->current.pos, &b->shape_angle,
          nullptr, 0xFF, &b->m332C, room, prm1, env, nullptr);
      JPABaseEmitter* e3 = dComIfGp_particle_setP1(
          dPa_name::ID_AK_JN_ROUNDATTACK02, &b->current.pos, &b->shape_angle,
          nullptr, 0xFF, &b->m333C, room, prm0, env, nullptr);
      for (JPABaseEmitter* e : {e1, e2, e3}) {
        if (e != nullptr) {
          e->setGlobalParticleWidthScale(width);
        }
      }
      s_on = true;
      s_last = b->m36C4;
      pts[0] = s_last;
      ::zm::Dev("horse: WW spin trail on (upper frame {:.1f})", f);
      return;
    }
    // 10 points from last frame's sword to this one, swept round his body joint
    // (the spin's pivot)
    MtxP chn = b->mpCLModel->getAnmMtx(CL_JNT_BODY_CHN_e);
    const cXyz pv(chn[0][3], chn[1][3], chn[2][3]);
    const cXyz a0 = s_last - pv, a1 = b->m36C4 - pv;
    const f32 r0 = std::sqrt(a0.x * a0.x + a0.z * a0.z),
              r1 = std::sqrt(a1.x * a1.x + a1.z * a1.z);
    const s16 y0 = cM_atan2s(a0.x, a0.z), y1 = cM_atan2s(a1.x, a1.z);
    const s16 dy = static_cast<s16>(y1 - y0);
    for (int i = 0; i < 10; ++i) {  // (pts[0] the newest)
      const f32 t = 1.0f - i / 10.0f;
      const s16 y =
          static_cast<s16>(y0 + static_cast<s16>(static_cast<f32>(dy) * t));
      const f32 r = r0 + (r1 - r0) * t;
      pts[i].set(pv.x + r * cM_ssin(y), pv.y + a0.y + (a1.y - a0.y) * t,
                 pv.z + r * cM_scos(y));
    }
    s_last = b->m36C4;
    if (b->m331C.getAlpha() == 0xFF) {
      b->m331C.setPosArray(pts, 10);
      b->m332C.setPosArray(pts, 10);
      b->m333C.setPosArray(pts, 10);
    }
  } else if (s_on && f >= hio.field_0x34 && !s_faded) {
    // (WW: frame field_0x34 passed - half, then gone)
    s_faded = true;
    b->m331C.setAlpha(0x80);
    b->m332C.setAlpha(0x80);
    b->m333C.setAlpha(0x80);
  } else if (s_on && b->m331C.getAlpha() == 0x80) {
    b->m331C.setAlpha(0x00);
    b->m332C.setAlpha(0x00);
    b->m333C.setAlpha(0x00);
  }
}

// TP's Clawshot claw on her drawn as his WW hookshot's (user pick): its tip at
// TP's claw (getHookshotTopPos) while TP's flies (TP's hits and pulls), along
// the chain from his barrel's mouth (WW's hookshot_root, 22 along his left
// hand), WW's chain to it (ZmHeldChainEntry at the draw); home at the mouth.
// Set after his frame (WW calcs the model in it).
bool s_hs_hook_chain = false;
cXyz s_hs_hook_from, s_hs_hook_to;  // the chain's ends while s_hs_hook_chain
void ZmHorseHookTip(daPy_lk_c* b, ::daAlink_c* tp) {
  s_hs_hook_chain = false;
  if (b->mEquipItem != dItemNo_HOOKSHOT_e || b->mpEquipItemModel == nullptr) {
    return;
  }
  MtxP lh = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
  static const Vec kRoot = {22.0f, 0.0f, 0.0f};
  cXyz mouth;
  cMtx_multVec(lh, &kRoot, &mouth);
  s_hs_mouth_off = mouth - b->current.pos;
  s_hs_mouth_ok = true;
  static Mtx s_tip;
  const int mode = tp->mItemMode;
  const cXyz top = *tp->getHookshotTopPos();
  const bool hang =
      ZmHsPulled(tp) && tp->mProcID != ::daAlink_c::PROC_HOOKSHOT_FLY;
  // (hanging: the claw in the hook, TP Link's place)
  const cXyz hook = hang ? tp->current.pos : top;
  if ((mode == 3 || mode == 4 || mode == 5 || mode == 6 || hang) &&
      (hook - mouth).abs() > 10.0f) {
    const cXyz d = hook - mouth;
    mDoMtx_stack_c::transS(hook);
    mDoMtx_stack_c::ZXYrotM(cM_atan2s(-d.y, d.absXZ()), cM_atan2s(d.x, d.z), 0);
    mDoMtx_stack_c::YrotM(-0x4000);
    MTXCopy(mDoMtx_stack_c::get(), s_tip);
    s_hs_hook_chain = true;
    s_hs_hook_from = mouth;
    s_hs_hook_to = hook;
  } else {
    MTXCopy(lh, s_tip);
    s_tip[0][3] = mouth.x;
    s_tip[1][3] = mouth.y;
    s_tip[2][3] = mouth.z;
  }
  b->mpEquipItemModel->setAnmMtx(HOOKSHOT_JNT_HSHOTTIP_e, s_tip);
  // the claw bouncing off what it can't stick in (TP: out -> back short of its
  // reach): WW's spark there, as his own hookshot's (daHookshot_c::procShot:
  // ID_AK_JN_NG along the wall's normal); a stuck claw has none in WW either
  static int s_last_mode = 0;
  static cXyz s_last_top;
  if (s_last_mode == 3 && mode == 6) {
    f32 reach = tp->mpHIO->mItem.mHookshot.m.mMaxLength;
    if ((top - mouth).abs() < reach - 40.0f) {
      ::cM3dGPla plane;
      csXyz ang(0, 0, 0);
      if (::dComIfG_Bgsp().GetTriPla(tp->mRopeLinChk, &plane)) {
        ::cM3d_CalcVecZAngle(plane.mNormal, &ang);
      }
      const cXyz at = top;
      dComIfGp_particle_setP1(dPa_name::ID_AK_JN_NG, &at, &ang);
      ::zm::Dev(
          "horse: claw bounced - WW spark at ({:.0f},{:.0f},{:.0f}) reach {:.0f}",
          at.x, at.y, at.z, reach);
    }
  }
  s_last_mode = mode;
  s_last_top = top;
  if (g_zm_hs_dbg == 7) {
    static int s_lm = -1;
    if (mode != s_lm || mode != 0) {
      ::zm::Dev(
          "hhook TP pos ({:.0f},{:.0f},{:.0f}) WW pos ({:.0f},{:.0f},{:.0f}) yaw {:#x}",
          tp->current.pos.x, tp->current.pos.y, tp->current.pos.z,
          b->current.pos.x, b->current.pos.y, b->current.pos.z,
          static_cast<int>(static_cast<u16>(tp->shape_angle.y)));
    }
    ::zm::Dev(
        "hhook mode {} proc {:#x} top ({:.0f},{:.0f},{:.0f}) mouth ({:.0f},{:.0f},{:.0f}) dist {:.0f} chain {}",
        mode, static_cast<int>(tp->mProcID), top.x, top.y, top.z, mouth.x,
        mouth.y, mouth.z, (top - mouth).abs(),
        static_cast<int>(s_hs_hook_chain));
    s_lm = mode;
  }
}
// TP's draw for Link, he drawn on her (tp_player_hooks.cc): his hookshot's
// chain
void ZmHorseDraw() {
  if (s_hs_hook_chain) {
    ZmHeldChainEntry(s_hs_hook_from, s_hs_hook_to);
  }
}

// ZmPuppetFrame, after his frame: where his hip joint sits from his position
// (next frame's place)
void ZmPuppetHorseAfter(daPy_lk_c* b, ::daAlink_c* tp) {
  if (tp != nullptr && b->mpCLModel != nullptr &&
      (tp->checkHorseRide() || ZmHorseProc(tp->mProcID) || ZmHorsePulled(tp))) {
    ZmHorseHookTip(b, tp);
  }
  ZmHorseTrace("after");
  if (tp != nullptr && b->mpCLModel != nullptr) {
    ZmHorseSpinTrail(b, tp);
  }
  if (s_hs_status_saved) {
    std::memcpy(&::g_dComIfG_gameInfo.play.mItemInfo.mRStatus, s_hs_status,
                sizeof(s_hs_status));
  }
  s_hs_status_saved = false;
  if (tp == nullptr || !(tp->checkHorseRide() || tp->checkBoarRide() ||
                         ZmHorseProc(tp->mProcID))) {
    s_hs_hip_ok = false;
    return;
  }
  if (g_zm_hs_jnt[1] < 0 || g_zm_hs_jnt[1] >= CL_NUM_JNTS_e) {
    return;
  }
  MtxP hip = b->mpCLModel->getAnmMtx(static_cast<u16>(g_zm_hs_jnt[1]));
  Mtx m;
  ZmHorseRot(b->shape_angle, m);
  s_hs_hip_local =
      ZmHorseToLocal(m, cXyz(hip[0][3], hip[1][3], hip[2][3]) - b->current.pos);
  {
    MtxP l = b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e),
         r = b->mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
    const cXyz hands((l[0][3] + r[0][3]) * 0.5f, (l[1][3] + r[1][3]) * 0.5f,
                     (l[2][3] + r[2][3]) * 0.5f);
    s_hs_hand_local = ZmHorseToLocal(m, hands - b->current.pos);
  }
  s_hs_hip_ok = true;
  static int s_n = 0;
  // dev: hands in her frame, from TP Link's hips
  if (g_zm_hs_dbg && tp->mpLinkModel != nullptr && (s_n++ % 60) == 0) {
    MtxP th = tp->mpLinkModel->getAnmMtx(static_cast<u16>(g_zm_hs_jnt[0]));
    const cXyz o(th[0][3], th[1][3], th[2][3]);
    auto loc = [&](MtxP j) {
      return ZmHorseToLocal(m, cXyz(j[0][3], j[1][3], j[2][3]) - o);
    };
    const cXyz tl = loc(tp->mpLinkModel->getAnmMtx(9)),
               tr = loc(tp->mpLinkModel->getAnmMtx(14));
    const cXyz wl = loc(b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e)),
               wr = loc(b->mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e));
    ::zm::Dev(
        "horse: hands TP L ({:.0f},{:.0f},{:.0f}) R ({:.0f},{:.0f},{:.0f}) | WW L ({:.0f},{:.0f},{:.0f}) R ({:.0f},{:.0f},{:.0f}) pose {:.1f}",
        tl.x, tl.y, tl.z, tr.x, tr.y, tr.z, wl.x, wl.y, wl.z, wr.x, wr.y, wr.z,
        s_hs_play);
  }
}

int s_hs_upper = 0;  // (ZmHorseUpper: the upper-body animation on)

// his pose: anim at a frame (rate 0), at its own pace (frame < 0), or at a
// fraction 0..1 of it (frac >= 0)
void ZmHorsePose(daPy_lk_c* b, int& cur, int anm, f32 frame, f32 frac = -1.0f,
                 f32 morf = 4.0f) {
  if (anm != cur) {
    // (setSingleMoveAnime morphs his whole body - all joints - over morf frames
    // from the drawn pose (WW's m_old_fdata); it leaves his UPPER_MOVE2
    // animation alone. It used to force the upper body to be set again
    // (s_hs_upper = -1): that set/resetActAnimeUpper re-armed the one morph as
    // 4 frames on joints 2..28 only - the blend cut short, his root, waist and
    // legs snapped in one frame (gemini, EPONA_MORPH.md; critic r1))
    b->setSingleMoveAnime(static_cast<daPy_lk_c::daPy_ANM>(anm),
                          frame < 0.0f && frac < 0.0f ? 1.0f : 0.0f,
                          frame < 0.0f ? 0.0f : frame, -1, morf);
    cur = anm;
    ::zm::Dev("horse: WW pose {:#x} (blend {:.0f})", anm, morf);
  }
  if (frame >= 0.0f || frac >= 0.0f) {
    J3DFrameCtrl* ctrls[2] = {&b->mFrameCtrlUnder[daPy_lk_c::UNDER_MOVE0_e],
                              &b->mFrameCtrlUpper[daPy_lk_c::UPPER_MOVE0_e]};
    J3DAnmTransform* anms[2] = {
        b->getNowAnmPackUnder(daPy_lk_c::UNDER_MOVE0_e),
        b->getNowAnmPackUpper(daPy_lk_c::UPPER_MOVE0_e)};
    for (int i = 0; i < 2; ++i) {
      J3DFrameCtrl* c = ctrls[i];
      const f32 end = static_cast<f32>(c->getEnd()) - 1.0f;
      const f32 f = frac >= 0.0f ? std::min(frac, 1.0f) * end : frame;
      c->setFrame(f > end ? end : f);
      c->setRate(0.0f);
      // (the animation itself to that frame too: his execute updated it from
      // the frame controls before his proc ran - the first frame of a pose
      // otherwise showed its frame 0)
      if (anms[i] != nullptr) {
        anms[i]->setFrame(c->getFrame());
      }
    }
  }
}
// his upper-body morph: none while his whole body is blending into a new pose
// (one morph at a time, WW's m_old_fdata: a 4-frame upper-body one cut the
// whole-body blend short), else WW's 4 frames
f32 ZmHorseUpperMorf(daPy_lk_c* b) {
  mDoExt_MtxCalcOldFrame* o = b->m_old_fdata;
  return o != nullptr && o->getOldFrameMorfCounter() > 0.0f &&
                 o->getOldFrameStartJoint() == 0
             ? -1.0f
             : 4.0f;
}

// his upper body from another animation (LKANM bck index; 0: none): held at a
// frame (rate 0) or played at rate from frame; key: a new key starts it again
// (a new swing)
int s_hs_upper_key = 0;  // the key the upper-body animation on was started with
void ZmHorseUpper(daPy_lk_c* b, int bck, f32 frame = -1.0f, f32 rate = 0.0f,
                  int key = 0) {
  if (frame < 0.0f) {
    frame = static_cast<f32>(g_zm_hs_upper[1]);
  }
  if (bck != s_hs_upper || key != s_hs_upper_key) {
    if (bck > 0) {
      b->setActAnimeUpper(static_cast<u16>(bck), daPy_lk_c::UPPER_MOVE2_e, rate,
                          frame, -1, ZmHorseUpperMorf(b));
    } else {
      b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, ZmHorseUpperMorf(b));
    }
    s_hs_upper = bck;
    s_hs_upper_key = key;
    ::zm::Dev("horse: WW upper {:#x} (key {})", bck, key);
  }
  if (s_hs_upper > 0 && rate == 0.0f) {
    J3DFrameCtrl& c = b->mFrameCtrlUpper[daPy_lk_c::UPPER_MOVE2_e];
    c.setFrame(std::min(frame, static_cast<f32>(c.getEnd()) - 1.0f));
    c.setRate(0.0f);
    if (J3DAnmTransform* an = b->getNowAnmPackUpper(daPy_lk_c::UPPER_MOVE2_e)) {
      an->setFrame(c.getFrame());
    }
  }
}

// his riding pose's frame: HORSEPOSE's frame swung to and fro (HORSEPLAY) with
// her gait - one swing per stride at a walk, trot and gallop (her animation's
// own frame), slowly at a stop; HORSEPOSE frame < 0: its own pace
f32 ZmHorsePlayFrame(::daAlink_c* a) {
  if (g_zm_hs_pose[1] < 0) {
    return -1.0f;
  }
  if (g_zm_hs_play[1] <= 0.0f) {
    return s_hs_play = static_cast<f32>(g_zm_hs_pose[1]);
  }
  ::daHorse_c* h = static_cast<::daHorse_c*>(a->mRideAcKeep.getActor());
  const bool horse = h != nullptr && fopAcM_GetName(h) == ::fpcNm_HORSE_e;
  const f32 speed = h != nullptr ? std::fabs(h->speedF) : 0.0f;
  if (horse && speed > 1.0f && h->getAnmFrameMax(0) > 1.0f) {
    // (0..1 through her step)
    const f32 stride = h->getAnmFrame(0) / h->getAnmFrameMax(0);
    f32 target = 6.2831853f * stride * g_zm_hs_play[2];
    f32 d = std::fmod(target - s_hs_phase, 6.2831853f);
    if (d < -3.1415926f) {
      d += 6.2831853f;
    }
    if (d > 3.1415926f) {
      d -= 6.2831853f;
    }
    // (eased onto her step: no jump from the stop's sway)
    s_hs_phase += d * 0.5f;
  } else {
    s_hs_phase += g_zm_hs_play[3];
  }
  // (slower than her: a smaller swing when she barely moves)
  const f32 amp =
      g_zm_hs_play[1] * (0.4f + 0.6f * std::min(1.0f, speed / 20.0f));
  s_hs_play = std::max(0.0f, g_zm_hs_play[0] + amp * std::sin(s_hs_phase));
  return s_hs_play;
}

// TP's bow / boomerang on her -> his WW item and WW's moves on his upper body
// (user). TP Link's upper animation says where TP is: bow ARELORD (nocking: WW
// ARROWRELORD), ASHOOTWAIT / ARELORDTAME (drawn: WW BOWWAIT), ASHOOT (the shot:
// WW ARROWSHOOT); boomerang BOOMWAIT / BOOMTHROW / BOOMCATCH -> WW's. His bow
// is his own WW model (WW's own bow placement and string from mEquipItem); the
// boomerang and arrows are TP's actors drawn as his (ZmHorseShotHide). 0: no
// item out (his bow put away).
//
// 1 nock, 2 drawn, 3 shot, 11 boomerang ready, 12 throw, 13 catch
int s_hs_item_state = 0;
// Each puppet frame on her: TP Link's item state read, his WW item and its
// upper-body move set to match; returns the state (21: TP's clawshot aimed or
// out).
int ZmHorseItem(daPy_lk_c* b, ::daAlink_c* a) {
  int st = 0;
  if (a->checkBowReloadAnime()) {
    st = 1;
  } else if (a->checkBowWaitAnime() || a->checkBowChargeWaitAnime()) {
    st = 2;
  } else if (a->checkBowShootAnime()) {
    // TP sets its shoot animation on the frame the arrow leaves, but its arms
    // hold the draw for its first frames: his WW release waits for TP's arms
    // (critic: he let go ~0.2 s before TP Link)
    const f32 into =
        a->mUpperFrameCtrl[2].getFrame() -
        static_cast<f32>(a->mpHIO->mItem.mBow.m.mShootAnm.mStartFrame);
    st = into >= static_cast<f32>(g_zm_hs_shoot_delay) ? 3 : 2;
  } else if (a->checkBoomerangReadyAnime()) {
    st = 11;
  } else if (a->checkBoomerangThrowAnime()) {
    st = 12;
  } else if (a->checkBoomerangCatchAnime()) {
    st = 13;
  }
  // TP's Clawshot on her (procHorseHookshotSubject 0x4a / Move 0x4b, user pick:
  // his WW hookshot as on foot): his WW hookshot in his left hand while TP's is
  // out, WW's hookshot aim pose (HOOKSHOTWAIT, as procHookshotSubject / Move
  // hold it, aiming and while it flies) through TP's aim procs and its flight;
  // held on the reins between
  const bool tp_hook = a->mEquipItem == ::dItemNo_HOOKSHOT_e ||
                       a->mEquipItem == ::dItemNo_W_HOOKSHOT_e;
  if (st == 0 && tp_hook &&
      (a->mProcID == ::daAlink_c::PROC_HORSE_HOOKSHOT_SUBJECT ||
       a->mProcID == ::daAlink_c::PROC_HORSE_HOOKSHOT_MOVE ||
       a->mItemMode != 0)) {
    st = 21;
  }
  if (tp_hook && b->mEquipItem != dItemNo_HOOKSHOT_e) {
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
      b->deleteEquipItem(FALSE);
    }
    b->setHookshotModel();
    b->mEquipItem = dItemNo_HOOKSHOT_e;
    ::zm::Dev("horse: WW hookshot out");
  } else if (!tp_hook && b->mEquipItem == dItemNo_HOOKSHOT_e) {
    b->deleteEquipItem(FALSE);
  }
  // (TP keeps the bow in his hand after a shot, riding with it until it is put
  // away: his WW bow too)
  const bool bow = (st >= 1 && st <= 3) ||
                   (st == 0 && ::daPy_py_c::checkBowItem(a->mEquipItem));
  if (bow && b->mEquipItem != dItemNo_BOW_e) {
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
      b->deleteEquipItem(FALSE);
    }
    b->setBowModel();
    b->mEquipItem = dItemNo_BOW_e;
    ::zm::Dev("horse: WW bow out");
  } else if (!bow && b->mEquipItem == dItemNo_BOW_e) {
    b->deleteEquipItem(FALSE);
  }
  if (st != s_hs_item_state) {
    ::zm::Dev("horse: item state {} -> {}", s_hs_item_state, st);
    const daPy_HIO_c* hio = b->m_HIO;
    switch (st) {
      case 1: b->setBowReloadAnime(); break;
      case 2:
        b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOWWAIT_e,
                            daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, -1.0f);
        b->mSwordAnim.changeBckOnly(
            ZmBowItemAnime(b, dRes_INDEX_LKANM_BCK_BOWWAITA_e));
        b->m35EC = 0.0f;
        // (WW's aiming face: setActAnimeUpper put his base face back)
        b->setPriTextureAnime(0x70, 0);
        break;
      case 3:
        b->setActAnimeUpper(
            dRes_INDEX_LKANM_BCK_ARROWSHOOT_e, daPy_lk_c::UPPER_MOVE2_e,
            hio->mItem.mBow.m.field_0x4, hio->mItem.mBow.m.field_0x8,
            hio->mItem.mBow.m.field_0x0, hio->mItem.mBow.m.field_0xC);
        b->mSwordAnim.changeBckOnly(
            ZmBowItemAnime(b, dRes_INDEX_LKANM_BCK_ARROWSHOOTA_e));
        b->m35EC = 0.0f;
        // (WW's face for the shot, as checkNextActionBowReady: no wide-eyed
        // flash)
        b->setPriTextureAnime(0x70, 0);
        break;
      case 11:
        b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOOMWAIT_e,
                            daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 4.0f);
        break;
      case 12:
        b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOOMTHROW_e,
                            daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 3.0f);
        b->setPriTextureAnime(0x48, 0);  // (WW's throw face)
        break;
      case 21:
        b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_HOOKSHOTWAIT_e,
                            daPy_lk_c::UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
        break;
      case 13:
        b->setActAnimeUpper(dRes_INDEX_LKANM_BCK_BOOMCATCH_e,
                            daPy_lk_c::UPPER_MOVE2_e, 1.0f, 0.0f, -1, 3.0f);
        b->setPriTextureAnime(0x49, 0);  // (WW's catch face)
        break;
      default: break;
    }
    s_hs_item_state = st;
    // (the reins' upper body is put back once the item is away)
    if (st != 0) {
      s_hs_upper = 0x7FFF;
    }
  }
  return st;
}

// TP's arrow / Gale Boomerang drawn as his WW arrow / boomerang while TP Link
// rides (ww_link/ww_items/arrows.cc, boomerang.cc, before TP's draw): TP's own
// model is drawn collapsed (TP calcs it in its draw: base scale 0), his WW
// model at TP's place - held: in his left hand as WW holds them (daArrow_c /
// daBoomerang_c setKeepMatrix). Returns TP's model to put back
// (zm_horse_shot_show).
// his WW boomerang model for TP's (made once)
J3DModel* s_hs_ww_boom = nullptr;
// Returns `m`, made first from Link's resource `idx` in a solid heap of its own
// if it is null; null if the resource is missing.
J3DModel* ZmHorseWwModel(J3DModel*& m, int idx) {
  if (m != nullptr) {
    return m;
  }
  J3DModelData* data =
      reinterpret_cast<J3DModelData*>(dComIfG_getObjectRes("Link", idx));
  if (data == nullptr) {
    return nullptr;
  }
  JKRSolidHeap* heap = mDoExt_createSolidHeapFromGameToCurrent(0x4000, 0x20);
  m = mDoExt_J3DModel__create(data, 0x80000, 0x37221222);
  mDoExt_restoreCurrentHeap();
  mDoExt_adjustSolidHeap(heap);
  return m;
}
// One WW arrow model per TP arrow, as WW's arrows each have their own
// (daArrow_c::_createHeap). A J3D model is entered into the draw list once per
// frame: one model shared by two TP arrows (a stuck one and the next nocked
// one) linked its packets into the list twice - a loop that drew without end
// until the renderer's vertex buffer ran out (user crash, 2026-10-28: Z-target
// + bow, second arrow). A model is kept per live TP arrow and reused once that
// arrow is gone.
bool ZmHorseShotMode();  // (below)
// A WW arrow model and the TP arrow it stands for.
struct HsArrowModel {
  ::fpc_ProcID id = ::fpcM_ERROR_PROCESS_ID_e;
  J3DModel* model = nullptr;
};
// (TP keeps up to 6 stuck arrows, plus the nocked and flying ones)
HsArrowModel s_hs_arrows[16];
// a TP arrow shot from her: drawn as his WW one its whole life (stuck, after he
// gets off too)
J3DModel* ZmHorseArrowOf(fopAc_ac_c* tp) {
  const ::fpc_ProcID id = ::fopAcM_GetID(tp);
  for (HsArrowModel& e : s_hs_arrows) {
    if (e.id == id && e.model != nullptr) {
      return e.model;
    }
  }
  return nullptr;
}
// Returns the WW arrow model of TP arrow `tp`, giving it a free one first;
// null when all are taken by live arrows.
J3DModel* ZmHorseArrowModel(fopAc_ac_c* tp) {
  const ::fpc_ProcID id = ::fopAcM_GetID(tp);
  HsArrowModel* free = nullptr;
  for (HsArrowModel& e : s_hs_arrows) {
    if (e.id == id && e.model != nullptr) {
      return e.model;
    }
    if (free == nullptr && (e.id == ::fpcM_ERROR_PROCESS_ID_e ||
                            ::fopAcM_SearchByID(e.id) == nullptr)) {
      free = &e;
    }
  }
  // (more TP arrows than models: TP's own drawn)
  if (free == nullptr) {
    return nullptr;
  }
  free->id = id;
  J3DModel* m = ZmHorseWwModel(free->model, dRes_INDEX_LINK_BDL_ARROW_e);
  // all its arrowheads hidden in the shared model data, as WW's first arrow
  // does (daArrow_c::createInit) - each draw shows its own (the normal one):
  // before he ever shot on foot the fire and ice heads showed too (user: black
  // and white shapes at his grip in first person on her)
  if (m != nullptr) {
    J3DModelData* d = m->getModelData();
    for (int j :
         {ARROW_JNT_TIPNOMAL_e, ARROW_JNT_TIPFIRE_e, ARROW_JNT_TIPICE_e}) {
      for (J3DMaterial* mat =
               d->getJointNodePointer(static_cast<u16>(j))->getMesh();
           mat != nullptr; mat = mat->getNext()) {
        mat->getShape()->hide();
      }
    }
  }
  return m;
}

// TP's boomerang flying from her looks as his on foot (user): WW's spin, roll
// and yellow blur trail (tww daBoomerang_c procWait / procMove: initBlur at the
// throw, copyBlur each frame of the flight, the trail shrinking back while
// held; the model turns -0x1F00 a frame about its own axis, rolled 0x2000). Run
// after TP's execute (boomerang.cc), so draws in between frames show the
// same pose.
daBoomerang_blur_c s_hs_blur;
Mtx s_hs_boom_mtx;              // its model matrix in flight
bool s_hs_boom_flying = false;  // in flight: the trail has started
s16 s_hs_boom_rot_y = 0;        // its spin about its own axis
// TP's boomerang thrown from her stays his WW one its whole life: getting off
// while it flies (TP lets go of her at once: checkHorseRide off) drew TP's
// boomerang and its grey whirlwind for the rest of its flight and in his hand
// after the catch (user: the tornado on horseback)
::fpc_ProcID s_hs_boom_id = ::fpcM_ERROR_PROCESS_ID_e;
// Returns true when `tp` (may be null) is that boomerang: TP's, seen while he
// is drawn on her, or the one kept by id since.
bool ZmHorseBoomOurs(fopAc_ac_c* tp) {
  if (tp == nullptr || fopAcM_GetName(tp) != ::fpcNm_BOOMERANG_e) {
    return false;
  }
  if (ZmHorseShotMode()) {
    s_hs_boom_id = ::fopAcM_GetID(tp);
    return true;
  }
  return s_hs_boom_id != ::fpcM_ERROR_PROCESS_ID_e &&
         ::fopAcM_GetID(tp) == s_hs_boom_id;
}
// After TP's boomerang's execute: its WW spin and trail (see above); put away
// if caught after he got off.
void ZmHorseBoomExecute(fopAc_ac_c* tp) {
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (b == nullptr || !ZmHorseBoomOurs(tp)) {
    return;
  }
  // caught after he got off (TP's boomerang back in TP Link's hand while WW's
  // code runs him): put away, as after a plain get off - TP's held boomerang
  // stayed in his hand for good (WW knows nothing of it)
  if (fopAcM_GetParam(tp) == 0 && !ZmHorseShotMode() &&
      b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    if (::daAlink_c* a = ::daAlink_getAlinkActorClass();
        a != nullptr && a->mEquipItem == ::dItemNo_BOOMERANG_e) {
      a->deleteEquipItem(FALSE, FALSE);
      ::zm::Dev("horse: TP boomerang caught after getting off - put away");
    }
    s_hs_boom_id = ::fpcM_ERROR_PROCESS_ID_e;
    return;
  }
  if (s_hs_blur.imageData == nullptr) {
    if (ResTIMG* img = reinterpret_cast<ResTIMG*>(
            dComIfG_getObjectRes("Link", dRes_INDEX_LINK_BTI_BLUR_e))) {
      s_hs_blur.imageData = reinterpret_cast<u8*>(img) + img->imageOffset;
    }
  }
  if (fopAcM_GetParam(tp) == 0) {  // held
    s_hs_boom_flying = false;
    if (s_hs_blur.numTrailSegments > 0) {
      s_hs_blur.numTrailSegments -= daBoomerang_blur_c::SEGMENTS_PER_STEP;
    }
    if (s_hs_blur.numTrailSegments < 0) {
      s_hs_blur.numTrailSegments = 0;
    }
    return;
  }
  if (!s_hs_boom_flying) {  // the throw: the trail starts at his hand
    s_hs_boom_flying = true;
    s_hs_boom_rot_y = 0;
    mDoMtx_stack_c::copy(b->getLeftHandMatrix());
    mDoMtx_stack_c::transM(10.3f, 36.6f, 1.1f);
    mDoMtx_stack_c::XYZrotM(-0x39f4, -0x357, -0x2af3);
    s_hs_blur.initBlur(mDoMtx_stack_c::get(), 0);
  }
  s_hs_boom_rot_y -= 0x1F00;
  mDoMtx_stack_c::transS(tp->current.pos);
  mDoMtx_stack_c::ZXYrotM(tp->current.angle.x, tp->current.angle.y, 0x2000);
  mDoMtx_stack_c::YrotM(s_hs_boom_rot_y);
  mDoMtx_copy(mDoMtx_stack_c::get(), s_hs_boom_mtx);
  s_hs_blur.copyBlur(mDoMtx_stack_c::get(),
                     ::dComIfGp_event_runCheck() ? 0 : s_hs_boom_rot_y);
}

// Before TP's draw of arrow or boomerang `tp`: the swap described above
// s_hs_ww_boom. Returns TP's model with its scale in `keep_scale`, or null when
// TP's own is drawn.
J3DModel* ZmHorseShotHide(fopAc_ac_c* tp, cXyz* keep_scale) {
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  const bool arrow_of_hers = fopAcM_GetName(tp) == ::fpcNm_ARROW_e &&
                             fopAcM_GetParam(tp) != 0 &&
                             ZmHorseArrowOf(tp) != nullptr;
  if (!ZmHorseShotMode() && !arrow_of_hers && !ZmHorseBoomOurs(tp)) {
    return nullptr;
  }
  J3DModel* tp_model = nullptr;
  J3DModel* ww = nullptr;
  const bool held = fopAcM_GetParam(tp) == 0;
  if (fopAcM_GetName(tp) == ::fpcNm_ARROW_e) {
    tp_model = (static_cast<::daArrow_c*>(tp))->mpModel;
    ww = ZmHorseArrowModel(tp);
    if (ww == nullptr || tp_model == nullptr) {
      return nullptr;
    }
    if (held) {
      mDoMtx_stack_c::transS(7.6f, -0.8f, -0.5f);
      mDoMtx_stack_c::XYZrotM(static_cast<s16>(0xB0B6), 0x238E, -0x6333);
      mDoMtx_stack_c::revConcat(b->getLeftHandMatrix());
      ww->setBaseTRMtx(mDoMtx_stack_c::get());
    } else {
      // TP's place for its model (setNormalMatrix): stuck in the ground / a
      // wall (param 4) TP's position is the buried tip and the model sits its
      // length (95) back from it, half that for param 5. His WW arrow (65 long:
      // daArrow_c's fopAcM_SetMax) the same way - drawn from the tip on, it was
      // under the ground (critic: stuck arrows not seen)
      const u32 prm = fopAcM_GetParam(tp);
      mDoMtx_stack_c::transS(tp->current.pos);
      mDoMtx_stack_c::ZXYrotM(tp->shape_angle.x, tp->shape_angle.y, 0);
      if (prm == 4) {
        mDoMtx_stack_c::transM(0.0f, 0.0f, -65.0f);
      } else if (prm == 5) {
        mDoMtx_stack_c::transM(0.0f, 0.0f, -32.5f);
      }
      ww->setBaseTRMtx(mDoMtx_stack_c::get());
    }
  } else if (fopAcM_GetName(tp) == ::fpcNm_BOOMERANG_e) {
    tp_model = (static_cast<::daBoomerang_c*>(tp))->mp_boomModel;
    ww = ZmHorseWwModel(s_hs_ww_boom, dRes_INDEX_LINK_BDL_BOOMERANG_e);
    if (ww == nullptr || tp_model == nullptr) {
      return nullptr;
    }
    if (held) {
      mDoMtx_stack_c::copy(b->getLeftHandMatrix());
      mDoMtx_stack_c::transM(10.3f, 36.6f, 1.1f);
      mDoMtx_stack_c::XYZrotM(-0x39f4, -0x357, -0x2af3);
      ww->setBaseTRMtx(mDoMtx_stack_c::get());
    } else {
      ww->setBaseTRMtx(s_hs_boom_mtx);  // (ZmHorseBoomExecute)
    }
    if (s_hs_blur.numTrailSegments > 0 && s_hs_blur.imageData != nullptr) {
      dComIfGd_entryZSortXluList(&s_hs_blur, tp->current.pos);
    }
  } else {
    return nullptr;
  }
  *keep_scale = *tp_model->getBaseScale();
  tp_model->setBaseScale(cXyz(0.0f, 0.0f, 0.0f));
  // the arrowhead: WW's arrow shows its tip's shapes only while it draws
  // (daArrow_c::_draw; the model data is shared), so it is shown for this entry
  // and hidden again
  J3DMaterial* tip = fopAcM_GetName(tp) == ::fpcNm_ARROW_e
                         ? ww->getModelData()
                               ->getJointNodePointer(ARROW_JNT_TIPNOMAL_e)
                               ->getMesh()
                         : nullptr;
  if (tip != nullptr) {
    tip->getShape()->show();
    if (tip->getNext() != nullptr) {
      tip->getNext()->getShape()->show();
    }
  }
  ::zm::WwDrawHdItem(ww);
  if (tip != nullptr) {
    tip->getShape()->hide();
    if (tip->getNext() != nullptr) {
      tip->getNext()->getShape()->hide();
    }
  }
  return tp_model;
}

// TP Link's voices while TP rides her and he is drawn (sumo.cc
// Z2Creature::startCreatureVoice hook): his WW voice instead (user: WW Link's
// voices on horseback). TP's horse procs call (d_a_alink_horse.inc): the spur
// RUSH_HORSE (setSyncHorse, procHorseRide), her jump JUMP_L, the swing
// ATTACK_S, the spin KAITEN, a hit DAMAGE_S, the hit that throws him to her
// side DAMAGE_ON_HORSE, climbing back CLING_HORSE, the hard landing
// LANDING_FAIL_2; the boomerang throw ATTACK_S; the knock off her DAMAGE_L
// (TP's large damage, its first frame: muted, his WW large damage voices it).
// Ids after TP's startLinkVoice swaps (the _FREE ones with no enemy about). WW
// voices (sheets/ww_voices.json): 0 attack, 1 big attack, 2 damage, 3 large
// damage, 6 jump, 32 ledge climb. Other TP voices on her: muted (logged), never
// TP Link's.
bool ZmHorseTpVoice(u32 tp_voice) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  if (a == nullptr || b == nullptr ||
      b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return false;
  }
  // (his last puppet frame was on her)
  const bool knock_off =
      s_hs_last_proc != -1 && a->mProcID == ::daAlink_c::PROC_LARGE_DAMAGE;
  if (!(a->checkHorseRide() || a->checkBoarRide() || ZmHorseProc(a->mProcID) ||
        knock_off)) {
    return false;
  }
  int v;
  switch (tp_voice) {
    case ::Z2SE_AL_V_ATTACK_S:
    case ::Z2SE_AL_V_ATTACK_S_FREE:
    case ::Z2SE_AL_V_ATTACK_M:
    case ::Z2SE_AL_V_ATTACK_M_FREE:
    case ::Z2SE_AL_V_RUSH_HORSE: v = 0; break;
    case ::Z2SE_AL_V_ATTACK_L:
    case ::Z2SE_AL_V_ATTACK_L_FREE:
    case ::Z2SE_AL_V_KAITEN:
    case ::Z2SE_AL_V_KAITEN_FREE: v = 1; break;
    case ::Z2SE_AL_V_DAMAGE_S:
    case ::Z2SE_AL_V_DAMAGE_ON_HORSE:
    case ::Z2SE_AL_V_LANDING_FAIL:
    case ::Z2SE_AL_V_LANDING_FAIL_2: v = 2; break;
    case ::Z2SE_AL_V_DAMAGE_L:
      // (the knock off her: his own WW large damage follows - throw_damage.cc
      // -> procLargeDamage_init, which voices it (WW voice 3) - once)
      if (knock_off) {
        ::zm::Dev("horse: TP voice {:#x} muted (his WW large damage voices it)",
                  tp_voice);
        return true;
      }
      v = 3;
      break;
    case ::Z2SE_AL_V_JUMP_S:
    case ::Z2SE_AL_V_JUMP_L: v = 6; break;
    case ::Z2SE_AL_V_CLING_HORSE: v = 32; break;
    case ::Z2SE_AL_V_DIE:
    // (death voices handled by TpVoiceCatchAll -> WW 22 / 23)
    case ::Z2SE_AL_V_DIE_SHORT: return false;
    default:
      ::zm::Dev("horse: TP voice {:#x} muted (no WW voice)", tp_voice);
      return true;
  }
  // TP's setSyncHorse calls voiceStart(Z2SE_AL_V_RUSH_HORSE) on doTrigger()
  // (d_a_alink_horse.inc:751, which overwrites UNDER_0 with ANM_HORSE_LASH) and
  // again at line 829 when Epona enters/is in ANM_HORSE_DASH_START (same frame
  // or 1 frame later; likewise after procHorseRide line 1505). TP plays it only
  // once because Z2SoundObjBase::startSound (Z2SoundObject.cpp:113-120) on
  // Link's 1-handle voice object (mSoundObjSimple1) skips a duplicate soundID
  // that is already playing (without SOUND_SW_POOL_FLAG_1). Our voice hook
  // intercepts before startSound, and WwVoice always cuts & restarts, so match
  // TP here.
  static u32 s_last_tp_voice = 0;
  static u32 s_last_voice_handle = 0;
  static u32 s_last_voice_frame = 0;
  const u32 now = static_cast<u32>(::g_Counter.mTimer);
  if (tp_voice == ::Z2SE_AL_V_RUSH_HORSE && s_last_tp_voice == tp_voice &&
      ((s_last_voice_handle != 0 && ::zm::WwSeAlive(s_last_voice_handle)) ||
       (now - s_last_voice_frame) <= 2)) {
    ::zm::Dev("horse: TP voice {:#x} skipped (already playing)", tp_voice);
    return true;
  }
  b->voiceStart(static_cast<u32>(v));
  s_last_tp_voice = tp_voice;
  s_last_voice_handle = ::zm::WwVoiceHandle();
  s_last_voice_frame = now;
  ::zm::Dev("horse: TP voice {:#x} -> WW voice {}", tp_voice, v);
  return true;
}

// (the horseback story parts' moves)
#include "ww_link/player_unit/tp_world/epona_story.inc"

// The puppet (event_puppet.inc procZmPuppet) on TP's horse procs. False: TP
// Link isn't on a horse.
bool ZmPuppetHorse(daPy_lk_c* b, int tp_proc, int& puppet_anm) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a != nullptr && ZmHorsePulled(a)) {
    // TP's clawshot pull off her: WW's own hookshot flight (procHookshotFly:
    // HOOKSHOTJMP) and, on arrival, his hookshot hangs (hookshot_hang.inc: the
    // wall one LADDERRTOL held, the ceiling one ROPEWAIT), his hookshot raised
    b->m34C2 = 1;
    if (tp_proc == ::daAlink_c::PROC_HOOKSHOT_FLY) {
      ZmHorsePose(b, puppet_anm, daPy_lk_c::ANM_HOOKSHOTJMP, -1.0f);
    } else if (tp_proc == ::daAlink_c::PROC_HOOKSHOT_WALL_WAIT ||
               tp_proc == ::daAlink_c::PROC_HOOKSHOT_WALL_SHOOT) {
      ZmHorsePose(b, puppet_anm, daPy_lk_c::ANM_LADDERRTOL, 0.0f);
    } else {
      ZmHorsePose(b, puppet_anm, daPy_lk_c::ANM_ROPEWAIT, -1.0f);
    }
    ZmHorseUpper(b, dRes_INDEX_LKANM_BCK_HOOKSHOTWAIT_e, 0.0f);
    if (tp_proc != s_hs_last_proc) {
      ::zm::Dev("horse: TP proc {:#x} (clawshot pull off her)", tp_proc);
      s_hs_last_proc = tp_proc;
    }
    return true;
  }
  if (a == nullptr ||
      !(a->checkHorseRide() || a->checkBoarRide() || ZmHorseProc(tp_proc))) {
    s_hs_last_proc = -1;
    // (off her: his upper body set again on the next ride - other puppets may
    // have used UPPER_MOVE2)
    s_hs_upper = -1;
    // (off her: no rodeo cling carried into the next mount)
    ZmHstoryRodeoClear();
    return false;
  }
  if (tp_proc != s_hs_last_proc) {
    J3DAnmTransform* tp_a = a->getNowAnmPackUnder(::daAlink_c::UNDER_0);
    ::zm::Dev("horse: TP proc {:#x} (anim under {:#x}, {} frames, side {})",
              tp_proc, static_cast<int>(a->mUnderAnmHeap[0].getIdx()),
              tp_a != nullptr ? static_cast<int>(tp_a->getFrameMax()) : -1,
              static_cast<int>(a->field_0x2fc0));
    s_hs_last_proc = tp_proc;
  }
  b->m34C2 = 1;  // (his root stays on his place: TP's hips place him)
  // (the rodeo cling's weight, every frame on her - mounts and hangs too:
  // epona_story.inc)
  ZmHstoryRodeoFrame(a, tp_proc);
  const f32 tp_frame = a->mUnderFrameCtrl[0].getFrame();
  // getting on / off: WW anim a held through TP's frames 0..n (its frames
  // spread over them), then b (0xFF: the riding pose) at its own pace; side-hop
  // anims take TP's side (WW's L / R pairs: TP 0 left, 1 right)
  const int* seq = tp_proc == ::daAlink_c::PROC_HORSE_RIDE     ? g_zm_hs_mount
                   : tp_proc == ::daAlink_c::PROC_HORSE_GETOFF ? g_zm_hs_down
                                                               : nullptr;
  // (a boar's mount: epona_story.inc)
  if (seq != nullptr && ZmHstoryBoarMount(b, a, tp_proc, puppet_anm)) {
    return true;
  }
  if (seq != nullptr) {
    const bool right = a->field_0x2fc0 == 1;
    auto side = [right](int anm) {
      const bool lr =
          anm == daPy_lk_c::ANM_ATNJL || anm == daPy_lk_c::ANM_ATNJLLAND ||
          anm == daPy_lk_c::ANM_ATNWLS || anm == daPy_lk_c::ANM_ATNLS ||
          anm == daPy_lk_c::ANM_ATNGAL;
      return lr && right ? anm + 1 : anm;
    };
    if (seq[1] < 0 || tp_frame < static_cast<f32>(seq[2])) {
      ZmHorseUpper(b, 0);
      ZmHorsePose(b, puppet_anm, side(seq[0]), -1.0f,
                  seq[2] > 0 ? tp_frame / static_cast<f32>(seq[2]) : 1.0f);
    } else if (seq[1] == 0xFF) {
      ZmHorsePose(b, puppet_anm, g_zm_hs_pose[0], ZmHorsePlayFrame(a), -1.0f,
                  seq == g_zm_hs_mount
                      ? ZmHstoryBoarMountMorf(a, g_zm_hs_mount_morf)
                      : 4.0f);
      ZmHorseUpper(
          b, g_zm_hs_upper[0],
          std::max(0.0f, static_cast<f32>(g_zm_hs_upper[1]) +
                             (s_hs_play - (g_zm_hs_play[0] - g_zm_hs_play[1])) *
                                 g_zm_hs_arms));
    } else {
      ZmHorseUpper(b, 0);
      ZmHorsePose(b, puppet_anm, side(seq[1]), -1.0f);
    }
    return true;
  }
  if (tp_proc == ::daAlink_c::PROC_HORSE_HANG && g_zm_hs_hang[0] != 0) {
    const int anm = ZmHorseHangAnim(a);
    if (anm != 0xFF && anm != 0) {
      f32 frac = ZmHorseHangFrac(a);
      // (his climb only to HANGUP's knee on the ledge - g_zm_hs_hang_up_max of
      // it - then seated: its end stands him up, far above TP Link lying along
      // her neck: critic)
      if (a->mProcVar3.field_0x300e != 0) {
        frac = std::min(1.0f, frac / std::max(0.01f, g_zm_hs_hang_climb)) *
               g_zm_hs_hang_up_max;
      }
      ZmHorseUpper(b, 0);
      ZmHorsePose(b, puppet_anm, anm, -1.0f, frac);
      b->onModeFlg(daPy_lk_c::ModeFlg_00000100);
      return true;
    }
  }
  // (his own whole-body moments: epona_story.inc)
  if (ZmHstoryPose(b, a, tp_proc, puppet_anm)) {
    return true;
  }
  ZmHorsePose(b, puppet_anm, g_zm_hs_pose[0], ZmHorsePlayFrame(a), -1.0f,
              ZmHstoryPoseMorf(tp_proc));
  // (his face: WW's own blinks and looks, as in his wait - the puppet proc has
  // none)
  b->onModeFlg(daPy_lk_c::ModeFlg_00000100);
  // (TP's jumps on her: his lean, his seat: epona_story.inc)
  ZmHstoryJumpFrame(a, tp_proc);
  // (his head to TP's lock-on target / Ganondorf: epona_story.inc)
  ZmHstoryLook(b, a, tp_proc);
  // his sword in his hand while TP Link's is out (TP: B draws it on her; the
  // first swing draws it in the swing itself, TP's equip item set after it
  // started)
  const bool tp_sword =
      (a->mEquipItem == 0x103 || tp_proc == ::daAlink_c::PROC_HORSE_CUT ||
       tp_proc == ::daAlink_c::PROC_HORSE_CUT_CHARGE_READY ||
       tp_proc == ::daAlink_c::PROC_HORSE_CUT_TURN) &&
      !ZmHstorySwordHidden(a, tp_proc);
  // TP's bow / boomerang on her (procHorseBow* / procHorseBoomerang*: TP's
  // arrow and Gale Boomerang fly, TP's hits): his WW bow / boomerang and WW's
  // moves on his upper body (user), timed by TP Link's upper animation
  const int item = ZmHorseItem(b, a);
  // his red aim dot while TP's boomerang is ready on her (user: the WW look, as
  // on foot - WW's procBoomerangSubject: checkSightLine to the boomerang's
  // reach, WW's sight packet), yellow on a lock
  static bool s_hs_dot = false;
  // (TP's aim view; not its ready-to-aim step 0x49)
  if (item == 11 && tp_proc == ::daAlink_c::PROC_HORSE_BOOMERANG_SUBJECT) {
    cXyz sight;
    b->checkSightLine(a->getBoomFlyMax(), &sight);
    b->mSightPacket.setPos(&sight);
    b->mSightPacket.onDrawFlg();
    fopAc_ac_c* held = a->mItemAcKeep.getActor();
    if (held != nullptr && fopAcM_GetName(held) == ::fpcNm_BOOMERANG_e &&
        (static_cast<::daBoomerang_c*>(held))->m_lockCnt > 0) {
      b->mSightPacket.onLockFlg();
    } else {
      b->mSightPacket.offLockFlg();
    }
    s_hs_dot = true;
  } else if (item == 21 &&
             tp_proc == ::daAlink_c::PROC_HORSE_HOOKSHOT_SUBJECT &&
             a->mSight.getDrawFlg()) {
    // (his clawshot: TP's sight - setHookshotSight along the view to TP's
    // reach, yellow on a hookable spot - as WW's red dot, as on foot)
    b->mSightPacket.setPos(a->mSight.getPosP());
    b->mSightPacket.onDrawFlg();
    if (a->mSight.getLockFlg()) {
      b->mSightPacket.onLockFlg();
    } else {
      b->mSightPacket.offLockFlg();
    }
    s_hs_dot = true;
  } else if (s_hs_dot) {
    b->mSightPacket.offDrawFlg();
    b->mSightPacket.offLockFlg();
    s_hs_dot = false;
  }
  // (TP puts the sword away when an item comes out on her - TP's equip item
  // becomes the item: his WW sword goes back on his back too, as WW's own item
  // draw does on foot; the bow swaps itself in: ZmHorseItem)
  const bool tp_item =
      a->mEquipItem != ::dItemNo_NONE_e && a->mEquipItem != 0x103;
  if ((item != 0 || tp_item) && b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e) {
    b->deleteEquipItem(FALSE);
    ::zm::Dev("horse: sword away for TP item {:#x}",
              static_cast<int>(a->mEquipItem));
  }
  if (item != 0) {
  } else if (tp_sword && !tp_item &&
             b->mEquipItem != daPy_lk_c::daPyItem_SWORD_e) {
    if (b->mEquipItem != daPy_lk_c::daPyItem_NONE_e) {
      b->deleteEquipItem(FALSE);
    }
    b->setSwordModel(TRUE);
    ::zm::Dev("horse: sword out");
  } else if (!tp_sword && b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e) {
    b->deleteEquipItem(FALSE);
  }
  // his upper body by TP's: the swing (procHorseCut: TP cut type left / right
  // -> WW cutl / cutr, each new swing again), the charge
  // (procHorseCutChargeReady: held), the spin (procHorseCutTurn: WW cutturn),
  // the spur (TP's lash on its under-body slot 2: HORSESPUR), else the reins
  // (HORSEUPPER)
  static int s_cut_n = 0;
  static int s_last_cut = -1;
  s_hs_upper_free = false;
  if (item != 0) {  // (his bow / boomerang moves: ZmHorseItem)
  } else if (tp_proc == ::daAlink_c::PROC_HORSE_CUT) {
    const int ct = static_cast<int>(a->mCutType);
    const f32 f = a->mUpperFrameCtrl[0].getFrame();
    static f32 s_last_f = 0.0f;
    // (a new swing: TP's restart)
    if (s_hs_last_cut_proc != tp_proc || ct != s_last_cut ||
        f < s_last_f - 1.0f) {
      ++s_cut_n;
    }
    s_last_f = f;
    s_last_cut = ct;
    const bool left = ct == ::daPy_py_c::CUT_TYPE_HORSE_LEFT_A ||
                      ct == ::daPy_py_c::CUT_TYPE_HORSE_LEFT_B;
    ZmHorseUpper(b, left ? g_zm_hs_cut[0] : g_zm_hs_cut[1], 0.0f, 1.0f,
                 s_cut_n);
  } else if (tp_proc == ::daAlink_c::PROC_HORSE_CUT_CHARGE_READY) {
    ZmHorseUpper(b, g_zm_hs_cut[2], static_cast<f32>(g_zm_hs_cut[3]));
  } else if (tp_proc == ::daAlink_c::PROC_HORSE_CUT_TURN) {
    if (s_hs_last_cut_proc != tp_proc) {
      ++s_cut_n;
    }
    // (WW's charged spin, procCutTurn_init(TRUE): cutturn from its charged
    // start frame at its rate - from 0 his wind-up held the sweep ~0.3 s behind
    // TP Link's)
    const auto& ct = b->m_HIO->mCut.mCutTurn.m;
    ZmHorseUpper(b, g_zm_hs_cut[4], ct.field_0xC, ct.field_0x4, s_cut_n);
  } else if (ZmHstoryUpper(b, a, tp_proc)) {
    // (the Whoop, his sword raised at a gallop...: epona_story.inc)
    s_hs_lash = false;
  } else if (a->checkHorseUnderLashAnime() ||
             a->checkHorseUnderDashStartAnime()) {
    if (!s_hs_lash) {
      ++s_cut_n;
    }
    s_hs_lash = true;
    ZmHorseUpper(b, g_zm_hs_spur[0], static_cast<f32>(g_zm_hs_spur[1]),
                 g_zm_hs_spur[2] > 0 ? 1.0f : 0.0f, s_cut_n);
  } else if (tp_sword && g_zm_hs_sword_up[0] > 0) {
    // (lab: his pose with the sword out between swings)
    s_hs_lash = false;
    ZmHorseUpper(b, g_zm_hs_sword_up[0], static_cast<f32>(g_zm_hs_sword_up[1]));
  } else {
    s_hs_lash = false;
    ZmHorseUpper(
        b, g_zm_hs_upper[0],
        std::max(0.0f, static_cast<f32>(g_zm_hs_upper[1]) +
                           (s_hs_play - (g_zm_hs_play[0] - g_zm_hs_play[1])) *
                               g_zm_hs_arms));
  }
  s_hs_sword_rest = tp_sword && g_zm_hs_sword_up[0] > 0;
  // the spin charge on her (procHorseCutChargeReady): TP's charge sparkles
  // (setSwordChargeEffect: KIRARI A / B / C on TP Link's sword, held out where
  // his isn't - user: TP's charge effect behind him) hidden; his own WW charge
  // effect by WW's rule (procCutTurnMove_init: CHARGEPOWER 00 / 01 on his left
  // hand with the power-up bit, his sword and 2 magic - none without them, as
  // on foot)
  if (tp_proc == ::daAlink_c::PROC_HORSE_CUT_CHARGE_READY ||
      tp_proc == ::daAlink_c::PROC_HORSE_CUT_TURN) {
    for (u32 id : {a->field_0x321c, a->field_0x3220, a->field_0x3224}) {
      if (::JPABaseEmitter* e = ::dComIfGp_particle_getEmitter(id)) {
        e->stopDrawParticle();
      }
    }
  }
  static bool s_hs_charge = false;
  if (tp_proc == ::daAlink_c::PROC_HORSE_CUT_CHARGE_READY) {
    if (!s_hs_charge) {
      s_hs_charge = true;
      const bool power = dComIfGs_isEventBit(dSv_event_flag_c::UNK_0B20) ||
                         dComIfGs_isTmpBit(dSv_event_tmp_flag_c::UNK_0402);
      if (power && b->mEquipItem == daPy_lk_c::daPyItem_SWORD_e &&
          dComIfGs_getMagic() >= 2) {
        static Vec eff_scale = {1.5f, 1.5f, 1.5f};
        cXyz* sc = b->checkNormalSwordEquip() ? nullptr
                                              : static_cast<cXyz*>(&eff_scale);
        b->m32E4.makeEmitter(dPa_name::ID_AK_JN_CHARGEPOWER00,
                             b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e),
                             &b->current.pos, sc);
        b->m32F0.makeEmitter(dPa_name::ID_AK_JN_CHARGEPOWER01,
                             b->mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e),
                             &b->current.pos, sc);
        ::zm::Dev("horse: WW spin charge effect");
      }
    }
  } else if (s_hs_charge) {
    s_hs_charge = false;
    b->m32E4.end();
    b->m32F0.end();
  }
  s_hs_last_cut_proc = tp_proc;
  return true;
}

// TP's item aim on her: TP Link's upper body turns to his aim (mBodyAngle: yaw
// from her facing, pitch; procHorseBow* / procHorseBoomerang*:
// setRideSubjectAngle, setBodyAngleRideReadyAnime) - his WW upper body turns
// the same (WW's BODY_CHN joint reads mBodyAngle, as when he aims on foot). Set
// after WW's execute eased it back to 0 (setNeckAngle's neighbour), before his
// joints are calculated.
bool ZmHorseAimProc(int p) {
  return p == ::daAlink_c::PROC_HORSE_BOW_SUBJECT ||
         p == ::daAlink_c::PROC_HORSE_BOW_MOVE ||
         p == ::daAlink_c::PROC_HORSE_BOOMERANG_SUBJECT ||
         p == ::daAlink_c::PROC_HORSE_BOOMERANG_MOVE ||
         p == ::daAlink_c::PROC_HORSE_HOOKSHOT_SUBJECT ||
         p == ::daAlink_c::PROC_HORSE_HOOKSHOT_MOVE;
}
// Copies TP Link's aim angles to his body in those procs, on her.
void ZmHorseBody(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e ||
      !a->checkHorseRide() || !ZmHorseAimProc(a->mProcID)) {
    return;
  }
  b->mBodyAngle.x = a->mBodyAngle.x;
  b->mBodyAngle.y = a->mBodyAngle.y;
}

// TP's bow aim view on her (PROC_HORSE_BOW_SUBJECT): TP's camera sits at his
// eyes, so WW's first-person rule hides his body; his first-person bow is drawn
// as on foot (body.inc: his sleeves and bow placed for the camera) - from
// TP's camera (HORSEAIM=0) or WW's on-foot bow camera (HORSEAIM=1). Proposal,
// pick pending.
int ZmHorseAimView() { return g_zm_hs_aim; }
// Returns true in that view: TP's bow aim with his WW bow out, or TP's
// clawshot aim with his hookshot out.
bool ZmHorseBowSubject(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && b != nullptr &&
         b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e &&
         a->checkHorseRide() &&
         ((a->mProcID == ::daAlink_c::PROC_HORSE_BOW_SUBJECT &&
           b->checkBowItem(b->mEquipItem)) ||
          // (his clawshot view too)
          (a->mProcID == ::daAlink_c::PROC_HORSE_HOOKSHOT_SUBJECT &&
           b->mEquipItem == dItemNo_HOOKSHOT_e));
}
// (that view with his hookshot: WW's hookshot framing - body.inc
// WwBowCamera)
bool ZmHorseHookSubject(daPy_lk_c* b) {
  return ZmHorseBowSubject(b) && b->mEquipItem == dItemNo_HOOKSHOT_e;
}

// TP rides with Link's shield on his back, sword out or not (TP never guards on
// her): his WW shield too (WW's draw puts it in his hand while his sword is
// out: ZmShieldBack, d_a_player_main.cpp)
bool ZmHorseShieldBack(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e &&
         (a->checkHorseRide() || a->checkBoarRide() || ZmHorseProc(a->mProcID));
}

// setCollision (port rule "epona no ww collider"): while TP's horse procs run
// him only TP Link's colliders take hits and pushes - his WW body cylinder (at
// his drawn place) took the enemies' swings at other moments
bool ZmHorseNoCollision(daPy_lk_c* b) {
  // (and the puppet frame TP leaves her in: TP's knock off her - its damage is
  // TP's) (and his backflip off her: TP's back jump off her has no push from
  // her (TP Link's riding colliders); his WW body cylinder, starting inside
  // hers, was shoved ~80 to her side through the flight - user: not directly
  // behind her)
  if (s_hs_flip_fly && b->mCurProc != daPy_lk_c::daPyProc_BACK_JUMP_e) {
    s_hs_flip_fly = false;
  }
  return ZmHorseShieldBack(b) ||
         (b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e &&
          s_hs_last_proc != -1) ||
         s_hs_flip_fly;
}

// TP's arrows / boomerang flying from her (TP Link on Epona, he drawn): drawn
// as his WW ones
bool ZmHorseShotMode() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  return a != nullptr && b != nullptr &&
         b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e &&
         (a->checkHorseRide() || a->checkBoarRide());
}

// Each frame (tp_player_hooks.cc), lab only: the HORSE* tuning lines; HORSECAM
// puts the camera on Epona's rider (TP Link's place: the same shot for TP Link
// references)
void ZmHorseLab(::daAlink_c* a) {
  ZmHorseDevRead();
  if (a == nullptr) {
    return;
  }
  // (TP's clawshot pull off her: tp_player_hooks.cc TpHorse)
  ZmHorsePullFrame(a);
  // (lab helpers for the horseback story parts:
  // ww_link/tp_world/epona_story.cc)
  ZmHstoryTpLab(a);
  ZmHstoryLab(a);  // (and HORSEGO: epona_story.inc)
  // (lab HORSEPUTNOW=n: her put 150 to Link's right again, facing his way, once
  // per new n - getting back on her)
  if (static int s_put_n = 0; g_zm_hs_put_now != s_put_n) {
    s_put_n = g_zm_hs_put_now;
    if (::daHorse_c* h = ::dComIfGp_getHorseActor();
        h != nullptr && !a->checkHorseRide() && !ZmHorseProc(a->mProcID)) {
      const s16 y = a->shape_angle.y;
      const cXyz p(a->current.pos.x - 150.0f * cM_scos(y),
                   a->current.pos.y + 20.0f,
                   a->current.pos.z + 150.0f * cM_ssin(y));
      h->current.pos = h->old.pos = p;
      h->shape_angle.y = h->current.angle.y = y;
      h->speedF = 0.0f;
      ::zm::Dev("lab: horse put again at ({:.0f}, {:.0f}, {:.0f})", p.x, p.y,
                p.z);
    }
  }
  // (dev: TP's sword charge / spin emitters)
  if (g_zm_hs_dbg == 6 && ZmHorseProc(a->mProcID)) {
    static int s_last = -1;
    auto on = [](u32 id) {
      return ::dComIfGp_particle_getEmitter(id) != nullptr ? 1 : 0;
    };
    const int st = on(a->field_0x321c) | on(a->field_0x3220) << 1 |
                   on(a->field_0x3224) << 2 | on(a->field_0x3204[0]) << 3 |
                   on(a->field_0x3204[1]) << 4;
    if (st != s_last) {
      ::zm::Dev(
          "hfx TP proc {:#x} f {:.1f} emitters kirariA {} B {} C {} spinA {} B {} swordBtk {:.1f}",
          static_cast<int>(a->mProcID), a->mUnderFrameCtrl[0].getFrame(),
          st & 1, (st >> 1) & 1, (st >> 2) & 1, (st >> 3) & 1, (st >> 4) & 1,
          a->m_nSwordBtk != nullptr ? a->m_nSwordBtk->getFrame() : -1.0f);
      s_last = st;
    }
  }
  // (dev: TP's field items about - when they come and go, where, Link / her
  // place)
  if (g_zm_hs_dbg == 5) {
    static ::fpc_ProcID s_items[32];
    static int s_n_items = 0;
    struct Scan {
      ::fpc_ProcID ids[32];
      int n;
    };
    Scan now{{}, 0};
    ::fopAcIt_Judge(
        [](void* ac, void* d) -> void* {
          Scan* sc = reinterpret_cast<Scan*>(d);
          fopAc_ac_c* it = reinterpret_cast<fopAc_ac_c*>(ac);
          if (fopAcM_GetName(it) == ::fpcNm_ITEM_e && sc->n < 32) {
            sc->ids[sc->n++] = ::fopAcM_GetID(it);
          }
          return nullptr;
        },
        &now);
    fopAc_ac_c* hs = a->mRideAcKeep.getActor();
    if (hs == nullptr) {
      hs = ::dComIfGp_getHorseActor();
    }
    static int s_pf = 0;
    if (hs != nullptr && (s_pf++ % 5) == 0) {
      ::zm::Dev(
          "hpath TP proc {:#x} Link ({:.0f},{:.0f},{:.0f}) horse ({:.0f},{:.0f},{:.0f}) y {:#x} spd {:.1f}",
          static_cast<int>(a->mProcID), a->current.pos.x, a->current.pos.y,
          a->current.pos.z, hs->current.pos.x, hs->current.pos.y,
          hs->current.pos.z,
          static_cast<int>(static_cast<u16>(hs->shape_angle.y)), hs->speedF);
    }
    for (int i = 0; i < now.n; ++i) {
      bool known = false;
      for (int j = 0; j < s_n_items; ++j) {
        known |= s_items[j] == now.ids[i];
      }
      if (!known) {
        fopAc_ac_c* it = ::fopAcM_SearchByID(now.ids[i]);
        ::zm::Dev(
            "hitem new {} param {:#x} at ({:.0f},{:.0f},{:.0f}) | Link ({:.0f},{:.0f},{:.0f}) horse ({:.0f},{:.0f},{:.0f})",
            static_cast<int>(now.ids[i]), it ? fopAcM_GetParam(it) : 0u,
            it ? it->current.pos.x : 0.0f, it ? it->current.pos.y : 0.0f,
            it ? it->current.pos.z : 0.0f, a->current.pos.x, a->current.pos.y,
            a->current.pos.z, hs ? hs->current.pos.x : 0.0f,
            hs ? hs->current.pos.y : 0.0f, hs ? hs->current.pos.z : 0.0f);
        // (who is near it: its maker)
        struct Near {
          cXyz at;
        } nr{it ? it->current.pos : cXyz::Zero};
        ::fopAcIt_Judge(
            [](void* ac, void* d) -> void* {
              fopAc_ac_c* o = reinterpret_cast<fopAc_ac_c*>(ac);
              const cXyz& at = (reinterpret_cast<Near*>(d))->at;
              const f32 dist = (o->current.pos - at).abs();
              if (dist < 400.0f) {
                ::zm::Dev("hitem   near {} name {:#x} dist {:.0f} parent {}",
                          static_cast<int>(::fopAcM_GetID(o)),
                          static_cast<int>(fopAcM_GetName(o)), dist,
                          static_cast<int>(::fopAcM_GetLinkId(o)));
              }
              return nullptr;
            },
            &nr);
      }
    }
    for (int j = 0; j < s_n_items; ++j) {
      bool still = false;
      for (int i = 0; i < now.n; ++i) {
        still |= s_items[j] == now.ids[i];
      }
      if (!still) {
        ::zm::Dev("hitem gone {} | Link ({:.0f},{:.0f},{:.0f}) rupees {}",
                  static_cast<int>(s_items[j]), a->current.pos.x,
                  a->current.pos.y, a->current.pos.z,
                  static_cast<int>(::dComIfGs_getRupee()));
      }
    }
    s_n_items = now.n;
    for (int i = 0; i < now.n; ++i) {
      s_items[i] = now.ids[i];
    }
  }
  if (g_zm_hs_dbg == 3) {  // (dev: his WW item changes, TP's)
    static int s_ww_eq = -1, s_tp_eq = -1, s_keep = -1;
    daPy_lk_c* b = daPy_getPlayerLinkActorClass();
    static int s_anime = -1;
    if (b != nullptr && (static_cast<int>(b->mEquipItem) != s_ww_eq ||
                         static_cast<int>(a->mEquipItem) != s_tp_eq ||
                         static_cast<int>(b->mKeepItem) != s_keep ||
                         static_cast<int>(b->mAnimeEquipItem) != s_anime)) {
      s_anime = static_cast<int>(b->mAnimeEquipItem);
      ::zm::Dev(
          "hdbg equip WW {:#x} -> {:#x} keep {:#x} anime {:#x} equipAnm {} rest {} TP {:#x} -> {:#x} (TP proc {:#x}, WW proc {})",
          s_ww_eq, static_cast<int>(b->mEquipItem),
          static_cast<int>(b->mKeepItem), static_cast<int>(b->mAnimeEquipItem),
          static_cast<int>(b->checkEquipAnime()),
          static_cast<int>(b->checkUpperAnime(dRes_INDEX_LKANM_BCK_REST_e)),
          s_tp_eq, static_cast<int>(a->mEquipItem),
          static_cast<int>(a->mProcID), static_cast<int>(b->mCurProc));
      s_keep = static_cast<int>(b->mKeepItem);
      s_ww_eq = static_cast<int>(b->mEquipItem);
      s_tp_eq = static_cast<int>(a->mEquipItem);
    }
  }
  if (g_zm_hs_dbg == 2 && ZmHorseProc(a->mProcID) &&
      a->mProcID == ::daAlink_c::PROC_HORSE_RIDE &&
      a->mUnderFrameCtrl[0].getFrame() < 3.0f) {
    daPy_lk_c* b = daPy_getPlayerLinkActorClass();
    ::zm::Dev(
        "htrace pre f {:.1f} TP pos y {:.1f} old y {:.1f} 3478 {:.1f} | WW y {:.1f}",
        a->mUnderFrameCtrl[0].getFrame(), a->current.pos.y, a->old.pos.y,
        a->field_0x3478, b != nullptr ? b->current.pos.y : -9999.0f);
  }
  // lab: ZM_DEV_HORSEPUT=1 - the stage's horse put 150 to Link's right, facing
  // his way, 3 s in (fields where she stands far off: a place to spur - TP has
  // no spurs in Ordon, checkHorseDashAccept) (ZM_DEV_HORSEPUT=2: to his left -
  // he gets on from her right side)
  if (static const char* s_put = std::getenv("ZM_DEV_HORSEPUT");
      s_put != nullptr && *s_put != 0) {
    static int s_n = 0;
    // (=3: held there, still, until he gets on - the ranch's Epona wanders off)
    static cXyz s_p;
    static s16 s_y = 0;
    ::daHorse_c* hk = ::dComIfGp_getHorseActor();
    // (=4: held there and in her WAIT - the ranch's roaming Epona gives "Get
    // on" only in WAIT: acceptPlayerRide)
    static int s_h_proc = -1;
    if (hk != nullptr && hk->m_procID != s_h_proc) {
      s_h_proc = hk->m_procID;
      ::zm::Dev("lab: horse proc {}", s_h_proc);
    }
    // (held only until he first gets on: after a get off she stays where he
    // left her - user: she teleported back)
    static bool s_ridden = false;
    if (a->checkHorseRide() || ZmHorseProc(a->mProcID)) {
      s_ridden = true;
    }
    if (++s_n > 90 && !s_ridden && (*s_put == '3' || *s_put == '4') &&
        hk != nullptr) {
      hk->current.pos = hk->old.pos = s_p;
      hk->shape_angle.y = hk->current.angle.y = s_y;
      hk->speedF = 0.0f;
      if (*s_put == '4' && hk->m_procID != ::daHorse_c::PROC_WAIT_e) {
        hk->procWaitInit();
      }
    }
    if (s_n == 90) {
      if (::daHorse_c* h = ::dComIfGp_getHorseActor()) {
        const s16 y = a->shape_angle.y;
        const f32 side = *s_put == '2' ? -150.0f : 150.0f;
        const cXyz p(a->current.pos.x - side * cM_scos(y),
                     a->current.pos.y + 20.0f,
                     a->current.pos.z + side * cM_ssin(y));
        h->current.pos = h->old.pos = p;
        h->shape_angle.y = h->current.angle.y = y;
        s_p = p;
        s_y = y;
        ::zm::Dev("lab: horse put at ({:.0f}, {:.0f}, {:.0f})", p.x, p.y, p.z);
      } else {
        ::zm::Dev("lab: no horse in this stage");
      }
    }
  }
  // (dev: no hits in a held hang)
  if (g_zm_hs_freeze > 0.0f && a->mProcID == ::daAlink_c::PROC_HORSE_HANG &&
      a->mDamageTimer < 2) {
    a->mDamageTimer = 2;
  }
  // (dev HORSEFREEZE=f: TP's mount / get off / hit on her held at its frame f -
  // still looks at one frame)
  if (g_zm_hs_freeze > 0.0f &&
      (a->mProcID == ::daAlink_c::PROC_HORSE_RIDE ||
       a->mProcID == ::daAlink_c::PROC_HORSE_GETOFF ||
       a->mProcID == ::daAlink_c::PROC_HORSE_GET_KEY ||
       a->mProcID == ::daAlink_c::PROC_HORSE_HANG) &&
      a->mUnderFrameCtrl[0].getFrame() >= g_zm_hs_freeze &&
      (g_zm_hs_freeze_phase < 0 ||
       (a->mProcID == ::daAlink_c::PROC_HORSE_HANG &&
        a->mProcVar3.field_0x300e == g_zm_hs_freeze_phase))) {
    // (rate kept: TP's rate 0 is its animation's end)
    a->mUnderFrameCtrl[0].setFrame(g_zm_hs_freeze -
                                   a->mUnderFrameCtrl[0].getRate());
    if (a->mDamageTimer < 2) {
      a->mDamageTimer = 2;  // (no hits while held)
    }
  }
  fopAc_ac_c* horse = a->mRideAcKeep.getActor();
  // (dev ZM_DEV_HORSERNG=n: n draws from TP's random numbers 2 s after he got
  // on - the same run with another random state, to tell TP's chance from a WW
  // difference)
  if (static const char* s_rng = std::getenv("ZM_DEV_HORSERNG");
      s_rng != nullptr && horse != nullptr && a->checkHorseRide()) {
    static int s_ride_f = 0;
    if (++s_ride_f == 60) {
      for (int i = std::atoi(s_rng); i > 0; --i) {
        (void)::cM_rnd();
      }
      ::zm::Dev("lab: {} random draws", std::atoi(s_rng));
    }
  }
  // lab: ZM_DEV_HORSETARGET=dist - TP's clawshot target (Obj_HsTarget, stood
  // upright facing her) dist ahead of her at her rider's height, 2 s after he
  // got on (TP's clawshot rules on her)
  if (static const char* s_tg = std::getenv("ZM_DEV_HORSETARGET");
      s_tg != nullptr && horse != nullptr) {
    static int s_ride_t = 0;
    if (a->checkHorseRide() && ++s_ride_t == 60) {
      const f32 dist = static_cast<f32>(std::atof(s_tg));
      const s16 y = horse->shape_angle.y;
      cXyz pos(horse->current.pos.x + dist * cM_ssin(y),
               a->current.pos.y + 20.0f,
               horse->current.pos.z + dist * cM_scos(y));
      csXyz ang(0x4000, static_cast<s16>(y + 0x8000), 0);
      const ::fpc_ProcID id =
          ::fopAcM_create(::fpcNm_Obj_HsTarget_e, 0xFFFFFFF0, &pos,
                          fopAcM_GetRoomNo(a), &ang, nullptr, -1);
      ::zm::Dev(
          "lab: clawshot target ahead of her (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          static_cast<int>(id), pos.x, pos.y, pos.z);
    }
  }
  // lab: ZM_DEV_HORSEBOKO=1 - a hostile Bokoblin (TP E_OC, the lab's) 2 s after
  // he got on, 500 ahead of her and facing her, health kept up (TP: no "Get on"
  // with an enemy about, so it comes after): hits on her
  if (static const bool kDevHorseBokoOn =
          std::getenv("ZM_DEV_HORSEBOKO") != nullptr;
      kDevHorseBokoOn && horse != nullptr) {
    static int s_ride_n = 0;
    static ::fpc_ProcID s_boko_id = ::fpcM_ERROR_PROCESS_ID_e;
    if (a->checkHorseRide() && ++s_ride_n == 60) {
      const s16 y = horse->shape_angle.y;
      cXyz pos(horse->current.pos.x + 500.0f * cM_ssin(y), horse->current.pos.y,
               horse->current.pos.z + 500.0f * cM_scos(y));
      csXyz ang(0, static_cast<s16>(y + 0x8000), 0);
      s_boko_id = ::fopAcM_create(::fpcNm_E_OC_e, 0xFFFF00FF, &pos,
                                  fopAcM_GetRoomNo(a), &ang, nullptr, -1);

      ::zm::Dev(
          "lab: Bokoblin after getting on (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          static_cast<int>(s_boko_id), pos.x, pos.y, pos.z);
    }
    if (fopAc_ac_c* e = s_boko_id != ::fpcM_ERROR_PROCESS_ID_e
                            ? ::fopAcM_SearchByID(s_boko_id)
                            : nullptr;
        e != nullptr && e->health > 0 && e->health < 20000) {
      e->health = 30000;
    }
    // (dev HORSEDBG=4: the Bokoblin and what it reads of Link, each frame - TP
    // vs WW runs side by side)
    if (fopAc_ac_c* e = s_boko_id != ::fpcM_ERROR_PROCESS_ID_e
                            ? ::fopAcM_SearchByID(s_boko_id)
                            : nullptr;
        e != nullptr && g_zm_hs_dbg == 4) {
      static int s_f = 0;
      const u8* raw = reinterpret_cast<const u8*>(e);
      const cXyz* sub = a->getSubjectEyePos();
      ::zm::Dev(
          "bk {} | boko ({:.1f},{:.1f},{:.1f}) y {:#x} spd {:.2f} act {} st {} t {} {} {} | TP proc {:#x} f {:.1f} pos ({:.1f},{:.1f},{:.1f}) eye ({:.1f},{:.1f},{:.1f}) "
          "attn ({:.1f},{:.1f},{:.1f}) head ({:.1f},{:.1f},{:.1f}) sub ({:.1f},{:.1f},{:.1f}) | horse ({:.1f},{:.1f},{:.1f}) | lock {} | dmgT {} m8 {} tg {}{}{}",
          s_f++, e->current.pos.x, e->current.pos.y, e->current.pos.z,
          static_cast<int>(static_cast<u16>(e->shape_angle.y)), e->speedF,
          *reinterpret_cast<const int*>(raw + 0x6a8),
          *reinterpret_cast<const int*>(raw + 0x6b0),
          static_cast<int>(*reinterpret_cast<const s16*>(raw + 0x6bc)),
          static_cast<int>(*reinterpret_cast<const s16*>(raw + 0x6be)),
          static_cast<int>(*reinterpret_cast<const s16*>(raw + 0x6c0)),
          static_cast<int>(a->mProcID), a->mUnderFrameCtrl[0].getFrame(),
          a->current.pos.x, a->current.pos.y, a->current.pos.z, a->eyePos.x,
          a->eyePos.y, a->eyePos.z, a->attention_info.position.x,
          a->attention_info.position.y, a->attention_info.position.z,
          a->field_0x34e0.x, a->field_0x34e0.y, a->field_0x34e0.z, sub->x,
          sub->y, sub->z, horse->current.pos.x, horse->current.pos.y,
          horse->current.pos.z,
          ::dComIfGp_getAttention()->LockonTruth() ? 1 : 0,
          static_cast<int>(a->mDamageTimer), a->checkModeFlg(8) ? 1 : 0,
          a->mTgCyls[0].ChkTgHit() ? 1 : 0, a->mTgCyls[1].ChkTgHit() ? 1 : 0,
          a->mTgCyls[2].ChkTgHit() ? 1 : 0);
    }
  }
  // (HORSEARROWCAM=dist,height: the camera on the last of his WW arrows shot
  // from her that still lies about)
  if (g_zm_hs_arrow_cam[0] > 0.0f) {
    fopAc_ac_c* last = nullptr;
    for (HsArrowModel& e : s_hs_arrows) {
      if (e.model != nullptr && e.id != ::fpcM_ERROR_PROCESS_ID_e) {
        if (fopAc_ac_c* ar = ::fopAcM_SearchByID(e.id);
            ar != nullptr && fopAcM_GetParam(ar) != 0) {
          last = ar;
        }
      }
    }
    camera_process_class* cam =
        ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0));
    if (last != nullptr && cam != nullptr) {
      const s16 y =
          static_cast<s16>(cM_atan2s(a->current.pos.x - last->current.pos.x,
                                     a->current.pos.z - last->current.pos.z));
      const cXyz eye(last->current.pos.x + g_zm_hs_arrow_cam[0] * cM_ssin(y),
                     last->current.pos.y + g_zm_hs_arrow_cam[1],
                     last->current.pos.z + g_zm_hs_arrow_cam[0] * cM_scos(y));
      cam->mCamera.Stop();
      cam->mCamera.Set(last->current.pos, eye, 50.0f, 0);
      s_hs_cam_on = true;
      return;
    }
  }
  // (HORSEBOOMCAM=dist,height: the camera on the thrown boomerang, from beside
  // its flight - close looks)
  fopAc_ac_c* boom = a->getThrowBoomerangAcKeep()->getActor();
  if (g_zm_hs_boom_cam[0] > 0.0f && boom != nullptr &&
      fopAcM_GetParam(boom) != 0) {
    if (camera_process_class* cam =
            ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0))) {
      // (its place when drawn: it runs after this)
      const cXyz at = boom->current.pos + (boom->current.pos - boom->old.pos);
      const s16 y = static_cast<s16>(
          cM_atan2s(at.x - a->current.pos.x, at.z - a->current.pos.z) + 0x4000);
      const cXyz eye(at.x + g_zm_hs_boom_cam[0] * cM_ssin(y),
                     at.y + g_zm_hs_boom_cam[1],
                     at.z + g_zm_hs_boom_cam[0] * cM_scos(y));
      cam->mCamera.Stop();
      cam->mCamera.Set(at, eye, 40.0f, 0);
      s_hs_cam_on = true;
      return;
    }
  }
  // (HORSECAMFOOT=1: the same camera on Link on foot, facing his way - on-foot
  // references)
  const bool foot =
      g_zm_hs_cam_foot && !a->checkHorseRide() && !a->checkBoarRide();
  // (getting on / off too)
  const bool on_off =
      horse != nullptr && (a->mProcID == ::daAlink_c::PROC_HORSE_RIDE ||
                           a->mProcID == ::daAlink_c::PROC_HORSE_GETOFF);
  // (a boar too)
  if (g_zm_hs_cam[0] > 0.0f &&
      ((horse != nullptr && (a->checkHorseRide() || a->checkBoarRide())) ||
       foot || on_off)) {
    if (camera_process_class* cam =
            ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0))) {
      const s16 y =
          static_cast<s16>((foot ? a->shape_angle.y : horse->shape_angle.y) +
                           static_cast<s16>(g_zm_hs_cam[2] * 182.044f));
      cXyz center = a->current.pos;
      center.y += g_zm_hs_cam[3];
      cXyz eye(center.x + g_zm_hs_cam[0] * cM_ssin(y),
               center.y + g_zm_hs_cam[1],
               center.z + g_zm_hs_cam[0] * cM_scos(y));
      cam->mCamera.Stop();
      cam->mCamera.Set(center, eye, 55.0f, 0);
      s_hs_cam_on = true;
    }
  } else if (s_hs_cam_on) {
    s_hs_cam_on = false;
    if (camera_process_class* cam =
            ::dComIfGp_getCamera(::dComIfGp_getPlayerCameraID(0))) {
      cam->mCamera.Start();
    }
  }
}

// his riding pose evened out in the model's joint calc (children follow), each
// joint turned about his side axis (+: forward / down): his shoulders down to
// the reins (user: fists at TP Link's rein hands; the sword arm - his left,
// WW's sword hand - free in TP's sword procs), his body forward out of
// WALKPULL's lean back and his head down to her path (user: he looked at the
// sky)
//
// (set each frame by ZmHorseConcat)
bool s_hs_jnt_on[4] = {false, false, false, false};
s16 s_hs_arm_yaw = 0;  // his facing, for the side axis
// The joints' callbacks before ours (ours call them first).
::J3DJointCallBack s_hs_jnt_prev[4] = {nullptr, nullptr, nullptr, nullptr};
// The joints turned: left and right shoulder, stomach (his lean), neck.
constexpr int kHsJnt[4] = {CL_JNT_LSHOULDER_JNT_e, CL_JNT_RSHOULDER_JNT_e,
                           CL_JNT_STOMACH_JNT_e, CL_JNT_NECK_JNT_e};
// Returns joint `i`'s turn in degrees (the rodeo's arm, the arm drop, the
// lean with the jump's, the head tip).
f32 ZmHorseJntDeg(int i) {
  return i == 0 && s_hs_rodeo_w > 0.01f ? -s_hs_rodeo_arm
         : i < 2                        ? g_zm_hs_arm_drop
         : i == 2 ? g_zm_hs_lean + s_hs_jump_lean_now - s_hs_land_up_now
                  : g_zm_hs_head + s_hs_key_head;
}
// J3D callback of joint kHsJnt[i]: after the callback it replaced, the joint
// turned about his side axis by ZmHorseJntDeg(i) while s_hs_jnt_on[i].
template <int i>
int ZmHorseJntCb(::J3DJoint* node, int timing) {
  if (s_hs_jnt_prev[i]) {
    s_hs_jnt_prev[i](node, timing);
  }
  const f32 deg = ZmHorseJntDeg(i);
  if (timing != 0 || !s_hs_jnt_on[i] || deg == 0.0f) {
    return 1;
  }
  Mtx& cur = ::J3DSys::mCurrentMtx;
  const cXyz p(cur[0][3], cur[1][3], cur[2][3]);
  // (his left: turning about it tips forward / down; the key catch's arm:
  // ZmHstoryArmCb)
  const Vec axis = {cM_scos(s_hs_arm_yaw), 0.0f, -cM_ssin(s_hs_arm_yaw)};
  Mtx r, m, out;
  MTXRotAxisRad(r, &axis, deg * 0.0174533f);
  MTXCopy(cur, m);
  m[0][3] = m[1][3] = m[2][3] = 0.0f;
  MTXConcat(r, m, out);
  out[0][3] = p.x;
  out[1][3] = p.y;
  out[2][3] = p.z;
  MTXCopy(out, cur);
  ::j3dSys.getModel()->setAnmMtx(static_cast<u16>(kHsJnt[i]), out);
  return 1;
}
// TP's bow aim on her seen through his on-foot bow camera (HORSEAIM=1, user
// pick): the camera frames his hands and bow from his upper body's root
// (BODY_CHN), which stands upright on foot (only his aim's pitch tips it).
// Seated, WALKPULL and her saddle tipped it ~7 deg forward: his drawing hand
// came ~5 units nearer the eye and its forearm crossed the view. In that view
// his upper body's root is stood up along his aim's up (as on foot); his arms
// and head follow.
bool s_hs_chn_upright = false;
int s_hs_subject_ago = 999;  // frames since his on-foot bow view on her ended

// Leaving that view, TP's camera pulls back out of the rider's head over a few
// frames while TP's subject status is already off: his body drew filling the
// screen (from inside his head). He stays hidden as in first person until TP's
// camera is 100 clear of his eyes (WW's own rule hides him with the camera at
// his eyes).
bool ZmHorseFpHold() {
  if (s_hs_subject_ago > 30) {
    return false;
  }
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  ::camera_class* cam = static_cast<::camera_class*>(::dComIfGp_getCamera(0));
  if (b == nullptr || cam == nullptr ||
      b->mCurProc != daPy_lk_c::daPyProc_ZM_PUPPET_e) {
    return false;
  }
  return (cam->view.lookat.eye - b->eyePos).abs() < 100.0f;
}
// (that hold after the view ended: nothing of him drawn, not even his
// first-person arms and bow - they were placed for the bow camera, which is
// gone)
bool ZmHorseFpHoldAfter() { return s_hs_subject_ago >= 1 && ZmHorseFpHold(); }
// TP's arrow shot in his first-person bow view on her (HORSEAIM=1, WW's on-foot
// bow camera): true while that view is on or just ended (TP lets the arrow go
// on the release frame). HORSEARROWAIM=0: TP's own aim line (dev)
bool ZmHorseFpShot() {
  daPy_lk_c* b = daPy_getPlayerLinkActorClass();
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return g_zm_hs_aim == 1 && b != nullptr && a != nullptr &&
         b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e &&
         a->checkHorseRide() && s_hs_subject_ago <= 2;
}
int ZmHorseArrowAim() { return g_zm_hs_arrow_aim; }  // HORSEARROWAIM

cXyz s_hs_chn_up(0.0f, 1.0f, 0.0f);          // his aim's up (ZmHorseConcat)
::J3DJointCallBack s_hs_chn_prev = nullptr;  // BODY_CHN's callback before ours
// J3D callback of BODY_CHN: after the callback it replaced, while
// s_hs_chn_upright, the joint turned so its y axis lies along s_hs_chn_up.
int ZmHorseChnCb(::J3DJoint* node, int timing) {
  if (s_hs_chn_prev) {
    s_hs_chn_prev(node, timing);
  }
  if (timing != 0 || !s_hs_chn_upright) {
    return 1;
  }
  Mtx& cur = ::J3DSys::mCurrentMtx;
  cXyz y(cur[0][1], cur[1][1], cur[2][1]);
  if (y.abs() < 0.001f) {
    return 1;
  }
  y.normalizeZP();
  const cXyz ax(y.y * s_hs_chn_up.z - y.z * s_hs_chn_up.y,
                y.z * s_hs_chn_up.x - y.x * s_hs_chn_up.z,
                y.x * s_hs_chn_up.y - y.y * s_hs_chn_up.x);
  const f32 sn = ax.abs();
  if (sn < 0.0001f) {
    return 1;
  }
  const f32 ang = std::atan2(
      sn, y.x * s_hs_chn_up.x + y.y * s_hs_chn_up.y + y.z * s_hs_chn_up.z);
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
  ::j3dSys.getModel()->setAnmMtx(static_cast<u16>(CL_JNT_BODY_CHN_e), out);
  return 1;
}
// Puts the joint callbacks above on his cl model data's joints, keeping the
// ones they replace.
void ZmHorseArmInstall(daPy_lk_c* b) {
  static const ::J3DJointCallBack kCb[4] = {ZmHorseJntCb<0>, ZmHorseJntCb<1>,
                                            ZmHorseJntCb<2>, ZmHorseJntCb<3>};
  for (int i = 0; i < 4; ++i) {
    ::J3DJoint* j =
        b->mpCLModelData->getJointNodePointer(static_cast<u16>(kHsJnt[i]));
    if (j->getCallBack() != kCb[i]) {
      s_hs_jnt_prev[i] = j->getCallBack();
      j->setCallBack(kCb[i]);
    }
  }
  ::J3DJoint* c = b->mpCLModelData->getJointNodePointer(
      static_cast<u16>(CL_JNT_BODY_CHN_e));
  if (c->getCallBack() != ZmHorseChnCb) {
    s_hs_chn_prev = c->getCallBack();
    c->setCallBack(ZmHorseChnCb);
  }
}

// setWorldMatrix (via ZmMagneConcat): tilted with her (her pitch on slopes
// and jumps, her lean)
void ZmHorseConcat(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  const bool on = a != nullptr &&
                  b->mCurProc == daPy_lk_c::daPyProc_ZM_PUPPET_e &&
                  (a->checkHorseRide() || a->checkBoarRide()) &&
                  a->mRideAcKeep.getActor() != nullptr &&
                  a->mProcID != ::daAlink_c::PROC_HORSE_RIDE &&
                  a->mProcID != ::daAlink_c::PROC_HORSE_GETOFF &&
                  !(a->mProcID == ::daAlink_c::PROC_HORSE_HANG &&
                    (ZmHorseHangOff(a) || g_zm_hs_hang[0] != 0));
  // his arms at the reins on her (not while getting on / off; his sword arm
  // free in TP's sword procs)
  const bool sword_proc =
      on && (a->mProcID == ::daAlink_c::PROC_HORSE_CUT ||
             a->mProcID == ::daAlink_c::PROC_HORSE_CUT_CHARGE_READY ||
             a->mProcID == ::daAlink_c::PROC_HORSE_CUT_TURN);
  if (on) {
    ZmHorseArmInstall(b);
    ZmHstoryArmInstall(b);  // (the key catch's arm: epona_story.inc)
  }
  const bool dead = on && a->mProcID == ::daAlink_c::PROC_DEAD;
  // (his bow / boomerang arms: WW's own)
  const bool item_out = on && s_hs_item_state != 0;
  // (his arm on her bucks)
  s_hs_jnt_on[0] = (!dead && on && !sword_proc && !item_out &&
                    !s_hs_sword_rest && !s_hs_upper_free) ||
                   (!dead && on && s_hs_rodeo_w > 0.01f);
  s_hs_jnt_on[1] = !dead && on &&
                   a->mProcID != ::daAlink_c::PROC_HORSE_CUT_TURN &&
                   !item_out && !s_hs_sword_rest && !s_hs_upper_free;
  s_hs_jnt_on[2] = s_hs_jnt_on[3] = on && !dead;
  s_hs_arm_yaw = b->shape_angle.y;
  // aiming his bow / boomerang on her (and his on-foot bow view): his upper
  // body's root stood up along his aim's up (ZmHorseChnCb), so his arms hold
  // them as on foot (seated, WALKPULL and her saddle hunched him forward: the
  // bow arm bent, the bow by his chest - TP Link sits up to aim too)
  const bool fp_view = !dead && on && g_zm_hs_aim == 1 && ZmHorseBowSubject(b);
  s_hs_chn_upright = fp_view || (!dead && on && s_hs_item_state != 0);
  s_hs_subject_ago = fp_view ? 0 : std::min(s_hs_subject_ago + 1, 999);
  if (s_hs_chn_upright) {
    const s16 yaw = static_cast<s16>(b->shape_angle.y + b->mBodyAngle.y),
              pitch = b->mBodyAngle.x;
    const cXyz dir(cM_ssin(yaw) * cM_scos(pitch), -cM_ssin(pitch),
                   cM_scos(yaw) * cM_scos(pitch));
    const cXyz left(cM_scos(yaw), 0.0f, -cM_ssin(yaw));
    s_hs_chn_up.set(dir.y * left.z - dir.z * left.y,
                    dir.z * left.x - dir.x * left.z,
                    dir.x * left.y - dir.y * left.x);
    if (s_hs_chn_up.abs() > 0.001f) {
      s_hs_chn_up.normalizeZP();
    }
    // (no seated lean / head tip in that view)
    s_hs_jnt_on[2] = s_hs_jnt_on[3] = false;
  }
  if (on) {
    const csXyz t = ZmHorseTilt(a);
    b->shape_angle.x = t.x;
    // (rolled with TP's balance in the rodeo)
    b->shape_angle.z =
        static_cast<s16>(t.z + static_cast<s16>(s_hs_rodeo_roll * 182.044f));
    s_hs_tilted = true;
  } else if (s_hs_tilted) {
    s_hs_tilted = false;
    b->shape_angle.x = b->current.angle.x = 0;
    b->shape_angle.z = b->current.angle.z = 0;
  }
}

// His hookshot hang (inside namespace ww, after tww's player and hookshot
// code). TP's Clawshot puzzles leave Link hanging where the Clawshot sticks -
// on wall targets and vine walls (d_a_alink_hook.inc procHookshotWallWait),
// where he aims and fires at the next one (TP's column climbs) - while WW's
// hookshot always drops him on arrival (procHookshotFly: land or fall). User
// choice (2026-10-14): a WW-style hang: on a wall he takes WW's vine-climbing
// pose (user); he aims in first person and fires again from there, A lets go.
// Entered where WW's flight would drop him (port rule in d_a_player_hook.inc
// procHookshotFly), only on the TP surfaces his hookshot sticks to. Ceiling
// hangs (grates, ceiling targets): next step.

// below
fopAc_ac_c* ZmSwitchHangNear(const cXyz& now, const cXyz& last, f32 rxz);
bool ZmSwitchHangLetGo(bool on_ground);           // below
fopAc_ac_c* ZmSwitchHangAt(const cXyz& p);        // below
bool ZmMonkeyBarsAt(const cXyz& p, f32* roof_y);  // below
// hookshot_on_actors.inc: TP's actor hang
int ZmHookActorArrival(daPy_lk_c* b);
// hookshot_on_actors.inc: his ceiling hang on a TP actor, each frame; true when
// he left it (proc changed).
bool ZmHookActorRoofFrame(daPy_lk_c* b);
// hookshot_on_actors.inc: TP's limits on Argorok: no aim or chain play, no Let
// go with the boots on.
bool ZmHookActorRoofNoAim();
bool ZmHookActorRoofNoLetGo(daPy_lk_c* b);
// hookshot_on_actors.inc: TP's Iron Boots on the ceiling hang; true when the
// boots changed this frame.
bool ZmHookRoofBoots(daPy_lk_c* b);
// hookshot_on_actors.inc: TP's wall / ground leave
bool ZmHookRoofLeaveCheck(daPy_lk_c* b, daHookshot_c* hs, const cXyz& last_pos);

namespace {
// where he hangs (WW's arrival point, lowered until his hands are at the hook)
cXyz s_hang_pos;
cXyz s_wall_hook;         // where the hookshot stuck in the wall
f32 s_hook_y = 0.0f;      // the hook point's height
bool s_hang_aim = false;  // aiming from the hang (first person)
}  // namespace

// Where his hookshot flight ends in mid-air (port rule in procHookshotFly):
// hands TP actors, hang bars, monkey bars and ceilings to their own hangs,
// else hangs on the wall. FALSE: no hang here, he falls as in WW.
BOOL daPy_lk_c::procZmHookshotWall_init() {
  daHookshot_c* hs = static_cast<daHookshot_c*>(mActorKeepEquip.getActor());
  if (mEquipItem != dItemNo_HOOKSHOT_e || hs == nullptr) {
    return FALSE;
  }
  // a TP actor it holds (Peahat, Argorok, pull switch): TP's actor rules
  // (hookshot_on_actors.inc)
  if (const int r = ZmHookActorArrival(this); r != 0) {
    return r > 0;
  }
  // pulled to a TP hang bar: grab it (user: straight away, not the wall hang) -
  // the one his hookshot is stuck in (its sphere), else one whose handle it
  // stuck to (the handle's own collision), else one within reach
  fopAc_ac_c* sw = ::fopAcM_SearchByID(hs->getCarryActorID());
  if (sw == nullptr || fopAcM_GetName(sw) != fpcNm_Obj_SwHang_e ||
      (static_cast<::daObjSwHang_c*>(sw))->getType() > 2) {
    sw = ZmSwitchHangAt(hs->current.pos);
  }
  if (sw == nullptr) {
    sw = ZmSwitchHangNear(current.pos, old.pos, 120.0f);
  }
  if (sw != nullptr) {
    return procZmSwitchHang_init(sw);
  }
  // the surface it stuck to (daHookshot_c::procShot: x = the polygon normal's
  // pitch, y = facing into it)
  const s16 pitch = hs->getHookAngle()->x;
  if (pitch < -0x2000) {  // a ceiling (its normal facing down)
    // monkey bars: he hangs from them by his hands to climb (TP
    // procHookshotFly: GetMonkeyBarsCode
    // -> procRoofHangStartInit), else he hangs on the hookshot. Lakebed's vine
    // ceilings are two layers: the hookshot passes the monkey-bar plane (Link's
    // roof, ~45 under) and sticks in the ceiling above it, so the bars are
    // looked for from well below the hook, up to the hook.
    cXyz below(hs->current.pos.x, hs->current.pos.y - 150.0f,
               hs->current.pos.z);
    ::dBgS_LinkRoofChk rc;
    rc.SetPos(below);
    const f32 roof_y = ::dComIfG_Bgsp().RoofChk(&rc);
    if (roof_y <= hs->current.pos.y + 5.0f &&
        ::dComIfG_Bgsp().GetMonkeyBarsCode(rc)) {
      return procZmRoofHang_init(cXyz(below.x, roof_y, below.z));
    }
    return procZmHookshotRoof_init();
  }
  if (pitch > 0x1000 || pitch < -0x1000) {
    return FALSE;  // not a wall (a floor)
  }
  commonProcInit(daPyProc_ZM_HOOKSHOT_WALL_e);
  gravity = 0.0f;
  speed = cXyz::Zero;
  speedF = 0.0f;
  mNormalSpeed = 0.0f;
  s_hang_pos = current.pos;
  s_hook_y = hs->current.pos.y;  // where it stuck (its tip, at arrival)
  s_wall_hook = hs->current.pos;
  shape_angle.x = 0;
  shape_angle.y = current.angle.y = hs->getHookAngle()->y;  // facing the wall
  // WW's vine/ladder climbing pose (user): WW climbs ivy with its ladder
  // animations (d_a_player_climb.inc procClimbMoveUpDown: LADDERRTOL /
  // LADDERLTOR), held at the start
  setSingleMoveAnime(ANM_LADDERRTOL, 0.0f, 0.0f, -1, 5.0f);
  s_hang_aim = false;
  m355E = 0;
  ::zm::Dev("hookshot hang: wall at ({:.0f}, {:.0f}, {:.0f})", current.pos.x,
            current.pos.y, current.pos.z);
  return TRUE;
}

// aiming from a hang ends (the shot came home, or he leaves the hang): WW's
// procHookshotMove drops the hookshot hold pose once the hookshot is home and
// the button is up (resetActAnimeUpper UPPER_MOVE2)
void ZmHangAimEnd(daPy_lk_c* b) {
  if (s_hang_aim) {
    b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, -1.0f);
  }
  s_hang_aim = false;
  b->offModeFlg(daPy_lk_c::ModeFlg_SUBJECT);
  dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
  b->mSightPacket.offDrawFlg();
  b->mBodyAngle.x = 0;
  b->mBodyAngle.y = 0;
}

// The wall hang, each frame: his hands held at the hook; A lets go, the item
// button aims and fires, a shot that sticks flies him on.
BOOL daPy_lk_c::procZmHookshotWall() {
  if (!checkItemModeActorPointer()) {
    return TRUE;
  }
  daHookshot_c* hs = static_cast<daHookshot_c*>(mActorKeepEquip.getActor());
  // his hands at the hook point (user: his feet were there): the pose's hands,
  // as last calculated, brought to the hook's height
  const f32 hand_y = 0.5f * (mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e)[1][3] +
                             mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e)[1][3]);
  s_hang_pos.y += 0.5f * (s_hook_y - hand_y);
  current.pos = s_hang_pos;
  speed = cXyz::Zero;
  gravity = 0.0f;
  // WW's procHookshotSubject: on again below only while aiming
  mSightPacket.offDrawFlg();
  // an event he plays no part in (ZmHookHangOwnEvent): hold on, no input
  if (::dComIfGp_event_runCheck()) {
    return TRUE;
  }
  static int s_shot_mode = 0;
  // dev: a shot from the hang (where it goes, his aim)
  if (static_cast<int>(fopAcM_GetParam(hs)) != s_shot_mode) {
    s_shot_mode = static_cast<int>(fopAcM_GetParam(hs));
    const cXyz mv = hs->getMoveVec(), rp = getHookshotRootPos();
    ::zm::Dev(
        "hang shot: mode {} at ({:.0f},{:.0f},{:.0f}) move ({:.1f},{:.1f},{:.1f}) root ({:.0f},{:.0f},{:.0f}) yaw {:#x} body {:#x},{:#x}",
        static_cast<int>(fopAcM_GetParam(hs)), hs->current.pos.x,
        hs->current.pos.y, hs->current.pos.z, mv.x, mv.y, mv.z, rp.x, rp.y,
        rp.z, static_cast<u16>(shape_angle.y), static_cast<u16>(mBodyAngle.x),
        static_cast<u16>(mBodyAngle.y));
  }
  // stuck at the next spot: fly there (and hang again if it's a wall)
  if (hs->checkPull()) {
    dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
    s_hang_aim = false;
    return procHookshotFly_init();
  }
  if (hs->checkWait()) {
    if (!s_hang_aim) {
      dComIfGp_setDoStatus(dActStts_LET_GO_e);
    }
    if (!s_hang_aim && doTrigger()) {
      dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
      return procFall_init(1, 0.0f);
    }
    // aim, as procHookshotSubject
    if (itemButton() && mEquipItem == getReadyItem()) {
      if (!s_hang_aim) {
        s_hang_aim = true;
        setActAnimeUpper(dRes_INDEX_LKANM_BCK_HOOKSHOTWAIT_e, UPPER_MOVE2_e,
                         0.0f, 0.0f, -1, -1.0f);
      }
      dComIfGp_setPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
      // WW eases his aim pitch back to level every frame outside a subject
      // (aiming) mode (d_a_player_main.cpp execute: ModeFlg_SUBJECT): without
      // it the shot left at about half the pitch the sight locked with and
      // passed under the target (user: misses with marker)
      onModeFlg(ModeFlg_SUBJECT);
      m355E = 1;
      if (setBodyAngleToCamera()) {
        setHookshotSight();
      }
    } else if (m355E != 0) {  // released: fire (checkNextActionHookshotReady)
      m355E = 0;
      hs->setShot();
      seStartOnlyReverb(JA_SE_LK_HS_SHOOT);
      voiceStart(41);
    } else if (s_hang_aim) {
      // home and not aiming: the hold pose goes (procHookshotMove)
      ZmHangAimEnd(this);
    }
  } else if (hs->checkShot() && itemTrigger() && mEquipItem == getReadyItem()) {
    hs->setReturn();  // as WW: the item button again pulls it back
  }
  return TRUE;
}

// TP's jump-grab hang switch (Obj_SwHang, types 0-2: Lakebed's ceiling
// handles): TP Link grabs it on touching it in mid-air and hangs by his hands
// while his weight pulls it down (d_a_alink_hang.inc procRoofSwitchHang /
// setRoofHangSwitch: every frame at the handle's hang point, setHangPlayer).
// User choice (2026-10-14): WW's ledge-hang pose (ANM_HANGING), A lets go.
// Entered from his body's update when he touches one in mid-air (body.inc
// WwSwitchHangCheck). WW Link is shorter than TP Link and jumps lower, so
// TP's bars (placed for TP Link's reach) pass over his head (user). Two fixes
// (user: both): he grabs within TP Link's reach (TP hangs him with his position
// 214 below the bar: setRoofHangSwitch), and his hookshot grabs bars too (their
// sphere set up as TP's Clawshot hang switches' are, types 3/4: l_sph_src2,
// hookshot target + pull-Link status).
//
// TP Link: his position below the bar while hanging
constexpr f32 kSwReachTp = 214.0f;
// his wrists above TP's hang point (his hands over the bar; user)
constexpr f32 kSwHandRaise = 8.0f;
// and back from the bar's middle (his arms clear of it; user)
constexpr f32 kSwHandBack = 8.0f;

// What ZmSwitchHangFind looks for: a hang point within `rxz` across, from
// `below` under the lower of his two heights to `above` over the higher.
struct ZmSwSearch {
  // his position this frame and last (he falls up to ~100 a frame)
  cXyz now, last;
  f32 rxz, below, above;
};

// fopAcM_Search callback: returns `a` when it is a jump-grab hang bar (types
// 0-2) whose hang point fits `data` (a ZmSwSearch), else null.
void* ZmSwitchHangFind(void* a, void* data) {
  fopAc_ac_c* ac = reinterpret_cast<fopAc_ac_c*>(a);
  if (!fopAcM_IsActor(ac) || fopAcM_GetName(ac) != fpcNm_Obj_SwHang_e) {
    return nullptr;
  }
  // types 3-4: TP's own Clawshot hang (City in the Sky)
  if ((static_cast<::daObjSwHang_c*>(ac))->getType() > 2) {
    return nullptr;
  }
  const ZmSwSearch* q = reinterpret_cast<const ZmSwSearch*>(data);
  const cXyz hang = (static_cast<::daObjSwHang_c*>(ac))->getHangPos();
  const f32 dx = hang.x - q->now.x, dz = hang.z - q->now.z;
  const f32 lo = std::min(q->now.y, q->last.y) + q->below,
            hi = std::max(q->now.y, q->last.y) + q->above;
  return (dx * dx + dz * dz < q->rxz * q->rxz && hang.y >= lo && hang.y <= hi)
             ? ac
             : nullptr;
}

// A bar within his reach (feet now / last frame): hands from 60 up to TP Link's
// 214 (+40)
fopAc_ac_c* ZmSwitchHangNear(const cXyz& now, const cXyz& last, f32 rxz) {
  ZmSwSearch q = {now, last, rxz, 60.0f, kSwReachTp + 40.0f};
  return static_cast<fopAc_ac_c*>(::fopAcM_Search(ZmSwitchHangFind, &q));
}

// A bar whose handle is at this point (his hookshot's tip): the crossbar around
// its hang point and the shaft above it
fopAc_ac_c* ZmSwitchHangAt(const cXyz& p) {
  ZmSwSearch q = {p, p, 150.0f, -300.0f, 60.0f};
  return static_cast<fopAc_ac_c*>(::fopAcM_Search(ZmSwitchHangFind, &q));
}

// Bars take his hookshot while he is WW Link (every frame: TP's sphere setup is
// redone in its execute)
void* ZmSwitchHangHookable(void* a, void*) {
  fopAc_ac_c* ac = reinterpret_cast<fopAc_ac_c*>(a);
  if (!fopAcM_IsActor(ac) || fopAcM_GetName(ac) != fpcNm_Obj_SwHang_e) {
    return nullptr;
  }
  ::daObjSwHang_c* sw = static_cast<::daObjSwHang_c*>(ac);
  if (sw->getType() > 2) {
    return nullptr;
  }
  // pull Link to it (WW's hookshot: Mode_Pull)
  fopAcM_OnStatus(sw, fopAcStts_UNK200000_e);
  sw->mCcSph.SetTgType(::AT_TYPE_HOOKSHOT);
  sw->mCcSph.SetTgSPrm(0x11);  // l_sph_src2's
  return nullptr;
}

namespace {
// The hang bar he holds (its proc id).
fpc_ProcID s_sw_hang = fpcM_ERROR_PROCESS_ID_e;
cXyz s_sw_hand;  // his hands' midpoint from his position, settled each frame
bool s_sw_let_go = false;  // let go: no grabbing again until he lands
// where he is held this frame (re-set after his move and collision)
cXyz s_sw_target;
int s_sw_trace = 0;  // dev
}  // namespace

// After his body's execute: back to where the hang holds him (WW's move and
// collision run after the proc, and the handle's own collision around his hands
// pushed him off the bar - user: position wrong)
void ZmSwitchHangHold(daPy_lk_c* b) {
  // TP's camera takes its Clawshot ceiling-hang style from TP's player status 1
  // 0x10000 (d_camera.cpp: CAM_TYPE_HOOK_ROOF; set by procHookshotRoofWaitInit)
  // - else it framed him from inside the ceiling
  static bool s_roof_cam = false;
  const bool roof = b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e;
  if (roof != s_roof_cam) {
    s_roof_cam = roof;
    if (roof) {
      ::dComIfGp_setPlayerStatus1(0, 0x10000);
    } else {
      ::dComIfGp_clearPlayerStatus1(0, 0x10000);
    }
  }
  // and its monkey-bar camera from status 1 0x100000 (CAM_TYPE_ROOF_HUNG;
  // procRoofHangWaitInit etc.)
  static bool s_bar_cam = false;
  const bool bars = b->mCurProc == daPy_lk_c::daPyProc_ZM_ROOF_HANG_e;
  if (bars != s_bar_cam) {
    s_bar_cam = bars;
    if (bars) {
      ::dComIfGp_setPlayerStatus1(0, 0x100000);
    } else {
      ::dComIfGp_clearPlayerStatus1(0, 0x100000);
    }
  }
  if (roof || bars) {  // the ceiling hang and the monkey bars too
    b->current.pos = b->old.pos = s_sw_target;
    b->speed = cXyz::Zero;
    return;
  }
  if (b->mCurProc != daPy_lk_c::daPyProc_ZM_SWITCH_HANG_e) {
    return;
  }
  if ((s_sw_trace++ % 30) == 0) {
    ::zm::Dev(
        "switch hang: after move ({:.0f}, {:.0f}, {:.0f}) held at ({:.0f}, {:.0f}, {:.0f})",
        b->current.pos.x, b->current.pos.y, b->current.pos.z, s_sw_target.x,
        s_sw_target.y, s_sw_target.z);
  }
  b->current.pos = s_sw_target;
  b->old.pos = s_sw_target;
  b->speed = cXyz::Zero;
}

// Returns true from his letting go of a bar until he is on the ground
// (`on_ground` clears it): no grabbing a bar again meanwhile.
bool ZmSwitchHangLetGo(bool on_ground) {
  if (on_ground) {
    s_sw_let_go = false;
  }
  return s_sw_let_go;
}

// Starts his hang from the bar `sw` (not null; jumped at or reached by his
// hookshot), facing along its handle.
BOOL daPy_lk_c::procZmSwitchHang_init(fopAc_ac_c* sw) {
  commonProcInit(daPyProc_ZM_SWITCH_HANG_e);
  // TP puts his item away to hang (procRoofSwitchHangInit)
  deleteEquipItem(FALSE);
  // WW's ledge hang as held (procHangWait_init: the wall-catch pose, both hands
  // up; ANM_HANGING is the one-handed fall-and-catch before it)
  setSingleMoveAnime(ANM_VJMPCHA, 0.0f, m_HIO->mWallCatch.m.field_0x2, -1,
                     5.0f);
  gravity = 0.0f;
  speed = cXyz::Zero;
  speedF = 0.0f;
  mNormalSpeed = 0.0f;
  s_sw_hang = fopAcM_GetID(sw);
  ::daObjSwHang_c* swhang = static_cast<::daObjSwHang_c*>(sw);
  // face along the handle, the way he is closer to (TP: angle or angle +
  // 0x8000)
  const s16 a = swhang->getAngleY();
  shape_angle.y = current.angle.y =
      cLib_distanceAngleS(a, shape_angle.y) > 0x4000
          ? static_cast<s16>(a + 0x8000)
          : a;
  shape_angle.x = 0;
  s_sw_hand.set(0.0f, 0.0f, 0.0f);
  s_sw_target = current.pos;
  s_sw_trace = 0;
  ::zm::Dev("switch hang: grabbed (proc id {}, {})",
            static_cast<int>(s_sw_hang),
            (mCurProc == daPyProc_ZM_HOOKSHOT_WALL_e ||
             mCurProc == daPyProc_HOOKSHOT_FLY_e)
                ? "hookshot"
                : "jump");
  return TRUE;
}

// The bar hang, each frame: his weight on the switch, his hands held on the
// bar; A lets go. He falls if the bar is gone.
BOOL daPy_lk_c::procZmSwitchHang() {
  ::daObjSwHang_c* swhang =
      static_cast<::daObjSwHang_c*>(::fopAcM_SearchByID(s_sw_hang));
  if (swhang == nullptr) {
    return procFall_init(1, 0.0f);
  }
  // his weight: TP's switch pulls down while this is set (every frame)
  swhang->setHangPlayer();
  // his hands on the bar (user): their midpoint (the pose's hands as last
  // calculated) at TP's hang point's height (on the drawn bar: the handle
  // model's lowest point is 17 below it), across at the handle's middle (TP's
  // hang point sits 10 off it, toward where TP's roof-hang pose holds his
  // hands: l_hang_offset)
  // his hand joints are his wrists: raised so his hands close over the bar, and
  // back a little so his arms clear it (user)
  static const f32 kRaise = [] {
    const char* v = std::getenv("ZM_DEV_SWHANG_RAISE");  // dev: tuning
    return v ? static_cast<f32>(std::atof(v)) : kSwHandRaise;
  }();
  static const f32 kBack = [] {
    const char* v = std::getenv("ZM_DEV_SWHANG_BACK");  // dev: tuning
    return v ? static_cast<f32>(std::atof(v)) : kSwHandBack;
  }();
  const cXyz grip(swhang->current.pos.x - kBack * cM_ssin(shape_angle.y),
                  swhang->getHangPos().y + kRaise,
                  swhang->current.pos.z - kBack * cM_scos(shape_angle.y));
  MtxP l = mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
  MtxP r = mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
  const cXyz hand(0.5f * (l[0][3] + r[0][3]) - current.pos.x,
                  0.5f * (l[1][3] + r[1][3]) - current.pos.y,
                  0.5f * (l[2][3] + r[2][3]) - current.pos.z);
  s_sw_hand += (hand - s_sw_hand) * 0.5f;
  current.pos = grip - s_sw_hand;
  s_sw_target = current.pos;
  if ((s_sw_trace % 30) == 0) {
    ::zm::Dev(
        "switch hang: grip ({:.0f}, {:.0f}, {:.0f}) left hand y {:.0f} right hand y {:.0f} hands ({:.0f}, {:.0f}, {:.0f})",
        grip.x, grip.y, grip.z, l[1][3], r[1][3], 0.5f * (l[0][3] + r[0][3]),
        0.5f * (l[1][3] + r[1][3]), 0.5f * (l[2][3] + r[2][3]));
  }
  speed = cXyz::Zero;
  gravity = 0.0f;
  dComIfGp_setDoStatus(dActStts_LET_GO_e);
  if (doTrigger()) {
    s_sw_let_go = true;
    return procFall_init(1, 0.0f);
  }
  return TRUE;
}

// His hookshot ceiling hang (TP's Clawshot roof targets: d_a_alink_hook.inc
// procHookshotRoofWait - TP Link hangs below the hook, aims and fires at the
// next one, A lets go). User choice (2026-10-14): WW's rope poses
// (d_a_player_rope.inc procRopeHangWait: ROPECATCH, then ROPEWAIT). Entered
// where WW's flight would drop him, when the surface it stuck to faces down.
// TP's stick on the hang (d_a_alink_hook.inc hookshotRoofTurn, user: as TP):
// left/right turns him (1024 x stick^2 a frame), forward winds him up toward
// the hook (5 x stick), back lets the chain out (13 x stick) down to the
// Clawshot's length (daAlinkHIO_hookshot_c0: mMaxLength 2000,
// mRoofHangRiseSpeed 5, mRoofHangDecendSpeed 13). TP Link lets go when his feet
// reach the floor (checkLandHookshotHang, every frame: hookshot_on_actors.inc
// ZmHookRoofLeaveCheck). While he is let down, the hookshot's tip stays at
// the hook with its chain to his hand (ZmRoofChainHold); letting go there
// reels it back in, as WW's hookshot returns.
//
// his hands below the hook point (the hookshot in his hands)
constexpr f32 kRoofHandDrop = 40.0f;
// TP's turn, wind-up and let-down a frame at full stick, and the chain's
// length.
constexpr f32 kRoofTurn = 1024.0f;
constexpr f32 kRoofRise = 5.0f;
constexpr f32 kRoofDescend = 13.0f;
constexpr f32 kRoofMaxLength = 2000.0f;
// the highest he hangs: a short chain under the hook (user: right under it his
// head was in the ceiling - vine ceilings hang their drawn leaves ~50 below
// their collision)
constexpr f32 kRoofMinLower = 50.0f;

namespace {
cXyz s_roof_hook;  // the hook point
cXyz s_roof_hand;  // his hands' midpoint from his position, settled each frame
bool s_roof_caught = false;  // ROPECATCH played out: ROPEWAIT
// let down on the chain, below where he caught the hook
f32 s_roof_lower = 0.0f;
// frames since he caught the hook (his pose's joints are a frame old)
int s_roof_frame = 0;
}  // namespace

// Let go of the ceiling: a chain let out reels back in from the hook (WW's
// return: procReturn winds it 9 links a frame), then he falls
BOOL ZmRoofLetGo(daPy_lk_c* b, daHookshot_c* hs) {
  if (s_roof_lower > 0.5f && hs->checkWait()) {
    hs->current.pos = s_roof_hook;
    hs->mChainCnt =
        static_cast<int>((s_roof_hook - b->getHookshotRootPos()).abs() / 7.0f);
    hs->setReturn();
    hs->mCurrProcFunc = &daHookshot_c::procReturn;
  }
  s_roof_lower = 0.0f;
  dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
  return b->procFall_init(1, 0.0f);
}

// After his item actors run (the hookshot's procWait puts its tip back in his
// hand): while he hangs let down, its tip at the hook and the chain from his
// hand to it (as tww's execute places a shot hookshot: shape angles along the
// chain, tip matrix at its position, a link every 7)
void ZmRoofChainHold(daPy_lk_c* b) {
  if (b->mCurProc != daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e ||
      s_roof_lower <= 0.5f || s_hang_aim) {
    return;
  }
  // the Double Clawshot: the other claw holds (ZmHangHeldHook)
  if (ZmHookDouble(b)) {
    return;
  }
  daHookshot_c* hs = static_cast<daHookshot_c*>(b->mActorKeepEquip.getActor());
  if (hs == nullptr || !hs->checkWait()) {
    return;
  }
  const cXyz d = s_roof_hook - b->getHookshotRootPos();
  hs->current.pos = s_roof_hook;
  hs->shape_angle.x = cM_atan2s(-d.y, d.absXZ());
  hs->shape_angle.y = cM_atan2s(d.x, d.z);
  hs->mChainCnt = static_cast<int>(d.abs() / 7.0f);
  mDoMtx_stack_c::transS(hs->current.pos);
  mDoMtx_stack_c::ZXYrotM(hs->shape_angle.x, hs->shape_angle.y, 0);
  mDoMtx_stack_c::YrotM(-0x4000);
  MTXCopy(mDoMtx_stack_c::get(), hs->mMtx);
}

// Starts the ceiling hang under the hook (WW's ROPECATCH, then ROPEWAIT), on a
// short chain.
BOOL daPy_lk_c::procZmHookshotRoof_init() {
  daHookshot_c* hs = static_cast<daHookshot_c*>(mActorKeepEquip.getActor());
  commonProcInit(daPyProc_ZM_HOOKSHOT_ROOF_e);
  gravity = 0.0f;
  speed = cXyz::Zero;
  speedF = 0.0f;
  mNormalSpeed = 0.0f;
  s_roof_hook = hs->current.pos;
  s_roof_hand.set(0.0f, 0.0f, 0.0f);
  shape_angle.x = 0;
  current.angle.y = shape_angle.y;
  setSingleMoveAnime(ANM_ROPECATCH, 1.0f, 0.0f, -1, 5.0f);
  s_roof_caught = false;
  // on a short chain, clear of what hangs below the ceiling
  s_roof_lower = kRoofMinLower;
  s_roof_frame = 0;
  s_hang_aim = false;
  m355E = 0;
  s_sw_target = current.pos;
  ::zm::Dev("hookshot hang: ceiling at ({:.0f}, {:.0f}, {:.0f})", s_roof_hook.x,
            s_roof_hook.y, s_roof_hook.z);
  return TRUE;
}

// The ceiling hang, each frame: held under the hook; the stick turns him,
// winds him up or lets him down; A lets go, the item button aims and fires.
BOOL daPy_lk_c::procZmHookshotRoof() {
  if (!checkItemModeActorPointer()) {
    return TRUE;
  }
  // on a TP actor: its hook point, TP's leave rules
  if (ZmHookActorRoofFrame(this)) {
    return TRUE;
  }
  daHookshot_c* hs = static_cast<daHookshot_c*>(mActorKeepEquip.getActor());
  // ROPECATCH played out (WW: rate drops to 0)
  if (!s_roof_caught && mFrameCtrlUnder[UNDER_MOVE0_e].getRate() < 0.01f) {
    s_roof_caught = true;
    setSingleMoveAnime(ANM_ROPEWAIT, m_HIO->mItem.mRope.m.field_0x24, 0.0f, -1,
                       m_HIO->mItem.mRope.m.field_0x28);
  }
  // his hands under the hook point (the pose's hands as last calculated)
  static const f32 kDrop = [] {
    const char* v = std::getenv("ZM_DEV_HSROOF_DROP");  // dev: tuning
    return v ? static_cast<f32>(std::atof(v)) : kRoofHandDrop;
  }();
  MtxP l = mpCLModel->getAnmMtx(CL_JNT_CL_LHANDA_e);
  MtxP r = mpCLModel->getAnmMtx(CL_JNT_CL_RHANDA_e);
  const cXyz hand(0.5f * (l[0][3] + r[0][3]) - current.pos.x,
                  0.5f * (l[1][3] + r[1][3]) - current.pos.y,
                  0.5f * (l[2][3] + r[2][3]) - current.pos.z);
  s_roof_hand += (hand - s_roof_hand) * 0.5f;
  const cXyz grip(s_roof_hook.x, s_roof_hook.y - kDrop - s_roof_lower,
                  s_roof_hook.z);
  current.pos = grip - s_roof_hand;
  // and his head under the ceiling (user: in the ceiling - the rope poses hold
  // his hands at his chest): the top of his head (as last calculated) 10 below
  // the hook point
  //
  // above his position, last frame
  const f32 head_up = mHeadTopPos.y - (s_sw_target.y);
  if (s_roof_caught || mFrameCtrlUnder[UNDER_MOVE0_e].getFrame() > 2.0f) {
    current.pos.y =
        std::min(current.pos.y, s_roof_hook.y - 10.0f - head_up - s_roof_lower);
  }
  static int s_roof_trace = 0;
  if ((s_roof_trace++ % 30) == 0) {
    ::zm::Dev(
        "hookshot hang: ceiling hook y {:.0f} pos y {:.0f} hands up {:.0f} head up {:.0f} let down {:.0f} yaw {:#x}",
        s_roof_hook.y, current.pos.y, s_roof_hand.y, head_up, s_roof_lower,
        static_cast<u16>(shape_angle.y));
  }
  // TP's wall and ground leave (commonHookshotRoofWait /
  // checkLandHookshotHang), from his second frame on
  const cXyz last_pos = s_sw_target;
  s_sw_target = current.pos;
  // TP (commonHookshotRoofWait: setJumpMode every frame): a fall from here
  // counts from here, not from where he caught on (let down on the chain,
  // carried down by a Peahat or Argorok: he landed hurt from a fall of a few
  // units)
  m3688 = current.pos;
  m35F0 = m35F4 = current.pos.y;
  if (++s_roof_frame > 2 && ZmHookRoofLeaveCheck(this, hs, last_pos)) {
    s_sw_target = current.pos;
    return TRUE;
  }
  speed = cXyz::Zero;
  gravity = 0.0f;
  // WW's procHookshotSubject: on again below only while aiming
  mSightPacket.offDrawFlg();
  // an event he plays no part in (ZmHookHangOwnEvent): hold on, no input
  if (::dComIfGp_event_runCheck()) {
    return TRUE;
  }
  static int s_shot_mode = 0;
  // dev: a shot from the hang (where it goes, his aim)
  if (static_cast<int>(fopAcM_GetParam(hs)) != s_shot_mode) {
    s_shot_mode = static_cast<int>(fopAcM_GetParam(hs));
    const cXyz mv = hs->getMoveVec(), rp = getHookshotRootPos();
    ::zm::Dev(
        "hang shot: mode {} at ({:.0f},{:.0f},{:.0f}) move ({:.1f},{:.1f},{:.1f}) root ({:.0f},{:.0f},{:.0f}) yaw {:#x} body {:#x},{:#x}",
        static_cast<int>(fopAcM_GetParam(hs)), hs->current.pos.x,
        hs->current.pos.y, hs->current.pos.z, mv.x, mv.y, mv.z, rp.x, rp.y,
        rp.z, static_cast<u16>(shape_angle.y), static_cast<u16>(mBodyAngle.x),
        static_cast<u16>(mBodyAngle.y));
  }
  if (hs->checkPull()) {  // stuck at the next spot: fly there
    dComIfGp_clearPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
    s_hang_aim = false;
    return procHookshotFly_init();
  }
  if (hs->checkWait()) {
    // TP: on Argorok with the boots on
    const bool no_let_go = ZmHookActorRoofNoLetGo(this);
    if (!s_hang_aim && !no_let_go) {
      dComIfGp_setDoStatus(dActStts_LET_GO_e);
    }
    if (!s_hang_aim && !no_let_go && doTrigger()) {
      return ZmRoofLetGo(this, hs);
    }
    // TP's hookshotRoofTurn
    if (!s_hang_aim && s_roof_caught && mStickDistance > 0.05f &&
        !ZmHookActorRoofNoAim()) {
      const int dir = getDirectionFromAngle(m34DC);
      if (dir == DIR_LEFT) {
        shape_angle.y +=
            static_cast<s16>(kRoofTurn * mStickDistance * mStickDistance);
      } else if (dir == DIR_RIGHT) {
        shape_angle.y -=
            static_cast<s16>(kRoofTurn * mStickDistance * mStickDistance);
      }
      current.angle.y = shape_angle.y;
      // wound up: the chain winding in (WW's return sounds)
      if (dir == DIR_FORWARD && s_roof_lower > kRoofMinLower) {
        s_roof_lower =
            std::max(kRoofMinLower, s_roof_lower - kRoofRise * mStickDistance);
        seStartOnlyReverb(JA_SE_LK_HS_CHAIN);
        seStartOnlyReverb(JA_SE_LK_HS_WIND_UP);
      } else if (dir == DIR_BACKWARD && s_roof_lower < kRoofMaxLength - kDrop) {
        // let down: the chain paying out
        // (TP: x1.5 heavy)
        s_roof_lower =
            std::min(kRoofMaxLength - kDrop,
                     s_roof_lower + kRoofDescend * mStickDistance *
                                        (checkEquipHeavyBoots() ? 1.5f : 1.0f));
        seStartOnlyReverb(JA_SE_LK_HS_CHAIN);
        // (his feet on the floor: he lands - TP checkLandHookshotHang, every
        // frame: ZmHookRoofLeaveCheck)
      }
    }
    // TP: the Iron Boots on / off while hanging (checkLandHookshotHang)
    if (!s_hang_aim && ZmHookRoofBoots(this)) {
    } else if (itemButton() && mEquipItem == getReadyItem() &&
               !ZmHookActorRoofNoAim()) {
      // aim, as procHookshotSubject (TP: not on Argorok)
      if (!s_hang_aim) {
        s_hang_aim = true;
        setActAnimeUpper(dRes_INDEX_LKANM_BCK_HOOKSHOTWAIT_e, UPPER_MOVE2_e,
                         0.0f, 0.0f, -1, -1.0f);
      }
      dComIfGp_setPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
      // WW eases his aim pitch back to level every frame outside a subject
      // (aiming) mode (d_a_player_main.cpp execute: ModeFlg_SUBJECT): without
      // it the shot left at about half the pitch the sight locked with and
      // passed under the target (user: misses with marker)
      onModeFlg(ModeFlg_SUBJECT);
      m355E = 1;
      if (setBodyAngleToCamera()) {
        setHookshotSight();
      }
    } else if (m355E != 0) {  // released: fire (checkNextActionHookshotReady)
      m355E = 0;
      hs->setShot();
      seStartOnlyReverb(JA_SE_LK_HS_SHOOT);
      voiceStart(41);
    } else if (s_hang_aim) {
      // home and not aiming: the hold pose goes (procHookshotMove)
      ZmHangAimEnd(this);
    }
  } else if (hs->checkShot() && itemTrigger() && mEquipItem == getReadyItem()) {
    hs->setReturn();  // as WW: the item button again pulls it back
  }
  return TRUE;
}

// TP's monkey bars: vine ceilings whose polygons carry TP's monkey-bars code
// (GetMonkeyBarsCode; Lakebed room 2). TP Link hangs by both hands and climbs
// hand over hand (d_a_alink_hang.inc
// procRoofHangStart/Wait/FrontMove/SideMove/Turn); he gets on from his Clawshot
// (procHookshotFly: a hook in monkey bars starts the roof hang, not the
// Clawshot ceiling hang) or by climbing a vine wall up into them
// (procClimbToRoof). WW has no monkey bars; user choice (2026-10-15): WW's held
// two-handed hang (ANM_VJMPCHA, as on TP's hang switches) while still, WW's
// rope climb (ANM_ROPECLIMB, one play per hand-over-hand step) to move. TP's
// logic: each frame the ceiling above must still be monkey bars
// (commonRoofHangProc) and the next spot 60 ahead too (checkRoofHangMovePos); A
// drops ("Drop"); moving speed rises and falls over each step
// (procRoofHangFrontMove: 10..13 by stick x sin), heading turns toward the
// stick (daAlinkHIO_roofHang: rate 4, steps 100..2400). placed by his head,
// whatever the pose (VJMPCHA's root sits at his hands, ROPECLIMB's at his
// feet): the top of his head this far under the bars, his hands up among the
// vines
constexpr f32 kBarHeadGap = 20.0f;
// TP: the next spot checked ahead (checkRoofHangMovePos)
constexpr f32 kBarAhead = 60.0f;
constexpr f32 kBarSpeedMin = 10.0f;  // TP mVertMoveMinSpeed / MaxSpeed
constexpr f32 kBarSpeedMax = 13.0f;

namespace {
f32 s_bar_roof_y = 0.0f;  // the ceiling's height where he hangs
// the top of his head above his position (as last calculated), settled
f32 s_bar_head_up = 0.0f;
bool s_bar_moving = false;  // a ROPECLIMB step is playing
}  // namespace

// The monkey-bars ceiling above a point (TP commonRoofHangProc: within 50
// above, its code set)
bool ZmMonkeyBarsAt(const cXyz& p, f32* roof_y) {
  ::dBgS_LinkRoofChk rc;
  rc.SetPos(p);
  const f32 y = ::dComIfG_Bgsp().RoofChk(&rc);
  if (y < p.y + 50.0f && ::dComIfG_Bgsp().GetMonkeyBarsCode(rc)) {
    if (roof_y) {
      *roof_y = y;
    }
    return true;
  }
  return false;
}

// Starts the monkey-bar hang at `roof` (x, z, and the bars' height there).
BOOL daPy_lk_c::procZmRoofHang_init(const cXyz& roof) {
  commonProcInit(daPyProc_ZM_ROOF_HANG_e);
  deleteEquipItem(FALSE);  // TP puts his item away (procRoofHangStartInit)
  setSingleMoveAnime(ANM_VJMPCHA, 0.0f, m_HIO->mWallCatch.m.field_0x2, -1,
                     5.0f);
  gravity = 0.0f;
  speed = cXyz::Zero;
  speedF = 0.0f;
  mNormalSpeed = 0.0f;
  shape_angle.x = 0;
  current.angle.y = shape_angle.y;
  current.pos.x = roof.x;
  current.pos.z = roof.z;
  s_bar_roof_y = roof.y;
  // first estimate (the flight's pose); settled below
  s_bar_head_up = mHeadTopPos.y - current.pos.y;
  current.pos.y = s_bar_roof_y - kBarHeadGap - s_bar_head_up;
  s_sw_target = current.pos;
  s_bar_moving = false;
  ::zm::Dev("monkey bars: on at ({:.0f}, {:.0f}, {:.0f})", roof.x, roof.y,
            roof.z);
  return TRUE;
}

// The monkey-bar hang, each frame: A drops; with the stick he turns and climbs
// hand over hand while bars lie ahead; he falls where the bars end.
BOOL daPy_lk_c::procZmRoofHang() {
  dComIfGp_setDoStatus(dActStts_DROP_e);
  if (doTrigger()) {
    s_sw_let_go = true;  // no grabbing a hang bar again until he lands
    return procFall_init(1, 0.0f);
  }
  // still under monkey bars (TP: checked 10 under his reach each frame)
  cXyz above(current.pos.x, s_bar_roof_y - 10.0f, current.pos.z);
  f32 roof_y;
  if (!ZmMonkeyBarsAt(above, &roof_y)) {
    ::zm::Dev("monkey bars: off the bars at ({:.0f}, {:.0f}, {:.0f})",
              current.pos.x, current.pos.y, current.pos.z);
    return procFall_init(1, 0.0f);
  }
  s_bar_roof_y = roof_y;
  s_bar_head_up += (mHeadTopPos.y - s_sw_target.y - s_bar_head_up) * 0.3f;
  const bool stick = mStickDistance > 0.2f;
  // turn toward the stick (TP: cLib_addCalcAngleS toward the move angle)
  if (stick) {
    cLib_addCalcAngleS(&shape_angle.y, m34E8, 4, 2400, 100);
    current.angle.y = shape_angle.y;
  }
  // the step played out
  if (s_bar_moving && mFrameCtrlUnder[UNDER_MOVE0_e].getRate() < 0.01f) {
    s_bar_moving = false;
    // held again
    if (!stick) {
      setSingleMoveAnime(ANM_VJMPCHA, 0.0f, m_HIO->mWallCatch.m.field_0x2, -1,
                         5.0f);
    }
  }
  if (!s_bar_moving && stick) {
    const cXyz next(current.pos.x + kBarAhead * cM_ssin(shape_angle.y),
                    s_bar_roof_y - 10.0f,
                    current.pos.z + kBarAhead * cM_scos(shape_angle.y));
    // a hand-over-hand step (WW's rope climb, played once)
    if (ZmMonkeyBarsAt(next, nullptr)) {
      s_bar_moving = true;
      setSingleMoveAnime(ANM_ROPECLIMB, m_HIO->mItem.mRope.m.field_0x30, 0.0f,
                         -1, 4.0f);
      mFrameCtrlUnder[UNDER_MOVE0_e].setAttribute(J3DFrameCtrl::EMode_NONE);
    }
  }
  if (s_bar_moving) {
    // forward along the step, fastest mid-step (TP: speed x sin(pi * frame /
    // 12) over its 17-frame step)
    const J3DFrameCtrl& fc = mFrameCtrlUnder[UNDER_MOVE0_e];
    const f32 len = std::max(1.0f, static_cast<f32>(fc.getEnd()));
    const f32 sp =
        (kBarSpeedMin + (kBarSpeedMax - kBarSpeedMin) * mStickDistance) *
        cM_fsin(M_PI * fc.getFrame() / len);
    cXyz next(current.pos.x + sp * cM_ssin(shape_angle.y), s_bar_roof_y - 10.0f,
              current.pos.z + sp * cM_scos(shape_angle.y));
    if (sp > 0.0f && ZmMonkeyBarsAt(next, nullptr)) {
      // no wall in the way (his collision correction is off while he hangs)
      ::dBgS_LinChk lc;
      cXyz from(current.pos.x, current.pos.y + 50.0f, current.pos.z),
          to(next.x, current.pos.y + 50.0f, next.z);
      to.x += 30.0f * cM_ssin(shape_angle.y);
      to.z += 30.0f * cM_scos(shape_angle.y);
      lc.Set(&from, &to, static_cast<::fopAc_ac_c*>(::dComIfGp_getPlayer(0)));
      if (!::dComIfG_Bgsp().LineCross(&lc)) {
        current.pos.x = next.x;
        current.pos.z = next.z;
      }
    }
  }
  current.pos.y = s_bar_roof_y - kBarHeadGap - s_bar_head_up;
  s_sw_target = current.pos;
  speed = cXyz::Zero;
  speedF = 0.0f;
  gravity = 0.0f;
  static int s_trace = 0;
  if ((s_trace++ % 30) == 0) {
    ::zm::Dev(
        "monkey bars: pos ({:.0f}, {:.0f}, {:.0f}) roof {:.0f} head up {:.0f} moving {} yaw {:#x}",
        current.pos.x, current.pos.y, current.pos.z, s_bar_roof_y,
        s_bar_head_up, static_cast<int>(s_bar_moving),
        static_cast<u16>(shape_angle.y));
  }
  return TRUE;
}

// TP's camera frames the monkey bars from TP Link's position
// (CAM_TYPE_ROOF_HUNG), which TP keeps 214 under the bars
// (procRoofHangStartInit / commonRoofHangProc); his own sits higher (placed by
// his head), so TP's Link is given TP's (after his pose is copied to it each
// frame)
void ZmMonkeyBarsTpPos(fopAc_ac_c* alink, daPy_lk_c* b) {
  if (b->mCurProc != daPy_lk_c::daPyProc_ZM_ROOF_HANG_e) {
    return;
  }
  alink->current.pos.y = alink->old.pos.y = s_bar_roof_y - 214.0f;
}

// Up a vine wall into the monkey bars (TP changeClimbMoveProc: climbing up with
// monkey bars within 110 above his head, checked 15 out from the wall ->
// procClimbToRoof: ROOF_UP turns him away from the wall, then the bars 95 out
// start the roof hang). WW has no climb-to-ceiling animation: he turns and
// takes the bars straight away.
bool ZmClimbToMonkeyBars(daPy_lk_c* b) {
  const s16 yaw = b->shape_angle.y;  // facing the wall
  cXyz p(b->current.pos.x - cM_ssin(yaw) * 15.0f, b->mHeadTopPos.y,
         b->current.pos.z - cM_scos(yaw) * 15.0f);
  ::dBgS_LinkRoofChk rc;
  rc.SetPos(p);
  const f32 roof_y = ::dComIfG_Bgsp().RoofChk(&rc);
  if (!(roof_y < p.y + 110.0f && ::dComIfG_Bgsp().GetMonkeyBarsCode(rc))) {
    return false;
  }
  cXyz out(b->current.pos.x - cM_ssin(yaw) * 95.0f, roof_y - 30.0f,
           b->current.pos.z - cM_scos(yaw) * 95.0f);
  f32 bar_y;
  if (!ZmMonkeyBarsAt(out, &bar_y)) {
    return false;
  }
  b->shape_angle.y = static_cast<s16>(yaw + 0x8000);
  b->current.angle.y = b->shape_angle.y;
  ::zm::Dev("monkey bars: from the vine wall (roof {:.0f})", bar_y);
  return b->procZmRoofHang_init(cXyz(out.x, bar_y, out.z)) != FALSE;
}

// ---- TP's Double Clawshot (user: two WW hookshots, alternating hands with
// WW's pose mirrored) ---- TP alternates the firing hand at every hang
// (d_a_alink_hook.inc procHookshotRoofWaitInit / procHookshotWallWaitInit:
// field_0x3020 toggles; reset to the left hand when the Clawshot is drawn), so
// from a hang the next shot leaves the other hand. His left hand is WW's own
// hookshot hand; shots from the right use WW's hookshot pose mirrored onto the
// right arm (body.inc ZmFpArmPose).
bool ZmHookDouble(daPy_lk_c* b) {
  return b->mEquipItem == dItemNo_HOOKSHOT_e && b->mReadyItemBtn <= 1 &&
         ::dComIfGp_getSelectItem(b->mReadyItemBtn) == ::dItemNo_W_HOOKSHOT_e;
}

// The Double Clawshot's holding claw: hanging, the hand that fired last holds
// its claw in the hook (TP: both clawshots, the hanging one's chain stays out
// while the other aims and shoots); the hookshot actor is the firing one, home
// in the other hand. The holding hand is the one the next shot doesn't leave
// from.
bool ZmHangHeldHook(daPy_lk_c* b, cXyz* hook) {
  if (!ZmHookDouble(b)) {
    return false;
  }
  if (b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e) {
    *hook = s_roof_hook;
    return true;
  }
  if (b->mCurProc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e) {
    *hook = s_wall_hook;
    return true;
  }
  return false;
}

// Both hands grip a hookshot; the aiming hand takes WW's aiming grip (D)
void ZmDoubleHands(daPy_lk_c* b, u8* l_hand, u8* r_hand) {
  // TP's Lantern: its handle in his grip
  if (ZmLanternInHand(b)) {
    *l_hand = HANDS_JNT_CL_LHANDC_e;
  }
  if (!ZmHookDouble(b)) {
    return;
  }
  const bool aiming = b->checkHookshotReadyAnime();
  if (g_zm_hook_right) {
    *l_hand = HANDS_JNT_CL_LHANDC_e;
    *r_hand = aiming ? HANDS_JNT_CL_RHANDD_e : HANDS_JNT_CL_RHANDC_e;
  } else {
    *l_hand = aiming ? HANDS_JNT_CL_LHANDD_e : HANDS_JNT_CL_LHANDC_e;
    *r_hand = HANDS_JNT_CL_RHANDC_e;
  }
}

// After his execute: arriving at a hang from a flight hands the next shot to
// the other hand; anything but flying or hanging puts it back in the left
void ZmHookSideUpdate(daPy_lk_c* b) {
  static int s_last_proc = -1;
  const int proc = b->mCurProc;
  const bool hang = proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e ||
                    proc == daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e;
  const bool fly = proc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e;
  if (!ZmHookDouble(b) || (!hang && !fly)) {
    g_zm_hook_right = false;
  } else if (hang && s_last_proc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e) {
    g_zm_hook_right = !g_zm_hook_right;
    ::zm::Dev("double clawshot: next shot from the {} hand",
              g_zm_hook_right ? "right" : "left");
  }
  s_last_proc = proc;
  // dev: always the right hand
  static const bool kDevHookRightOn =
      std::getenv("ZM_DEV_HOOKRIGHT") != nullptr;
  if (kDevHookRightOn && ZmHookDouble(b)) {
    g_zm_hook_right = true;
  }
}

// TP's chain switches (Obj_SwChain, "chainSw": Arbiter's Grounds gates and
// chandeliers). TP Link grabs the chain's end with R (decideDoStatus:
// searchFmChainPos - within 120 of the end, 100 up/down - shows the chain
// status on R; checkNormalAction: procFmChainUp), holds it while R is held
// (checkUpperItemAction) and walks back pulling it out, facing the chain
// (checkAttentionState: like a Z-target, max speed 13). The chain does the rest
// from TP Link's state (d_a_obj_swchain.cpp):
//  - it "carries" only while daPy_py_c::setFmChainPos says so: TP Link's
//    field_0x2fa3 names this chain (chain no. + 1) and his upper animation is
//    the chain hold (checkFmChainGrabAnime);
//  - its end follows his right hand (getRightHandPos, shape_angle) and reads
//    his speed, heading, boots (checkBootsOrArmorHeavy: tension 1.5 instead of
//    10) and base animation frame;
//  - it pushes back on him: setOutPower (field_0x3400/3404, the taut chain
//    holds him) and setGrabCollisionOffset (field_0x342c/3430, its end against
//    walls), applied by TP's execute;
//  - fully out and pulled hard (speed > 10, > 1.5 in Iron Boots) while his
//    frame is < 20: onChainForcePull (TP: procFmChainStrongPull, a big yank
//    standing still; the switch turns on 30 frames after he stops); taut at
//    full length: onChainPullEnd (TP: the strain walk, straight back).
// WW Link has no chain grab: a proc of his own does TP's part with WW poses.
// Placeholders (no WW chain poses exist; not asked): WW's block push/pull poses
// - WAITPUSHPULL holding, WALKPULL walking back (and the yank, faster, in
// place), WALKPUSH walking toward it.
// Included in player_tu.cpp inside namespace ww, after the player code.
//
// TP: mMaxSpeed while holding a chain (checkAttentionState)
constexpr f32 kChainMaxSpeed = 13.0f;
// His speed change a frame while he holds it: speeding up, slowing down.
constexpr f32 kChainAccel = 2.0f;
constexpr f32 kChainDecel = 3.0f;
// his speed at WW's own pull-anim rate (placeholder pose)
constexpr f32 kChainPullRef = 8.0f;
// TP ANM_CHAIN_PULL length (the chain reads frames of it)
constexpr f32 kChainTpPullLen = 24.0f;
// TP ANM_CHAIN_PULL rate on chain switches (checkChainBlockPushPull)
constexpr f32 kChainTpPullRate = 0.7f;
// TP ANM_CHAIN_PULL_FYRUS (the yank) length
constexpr int kChainYankFrames = 31;

namespace {
// He holds a chain (and TP Link's chain hold is set).
bool s_ch_held = false;
// TP Link's upper animation id before (restored on letting go)
u16 s_ch_old_upper = 0xFFFF;
int s_ch_yank = 0;         // frames left of the yank
bool s_ch_strain = false;  // TP's pull-end: taut at full length
bool s_ch_by_a = false;    // taken with A (held while A is), else R (TP)
int s_ch_anm = 0;          // his pose now (daPy_lk_c::daPy_ANM)
int s_ch_trace = 0;        // dev
}  // namespace

// TP's chain hold on TP Link (what the chain checks) taken off again
void ZmSwchainRelease(::daAlink_c* a) {
  if (!s_ch_held) {
    return;
  }
  s_ch_held = false;
  if (a == nullptr) {
    return;
  }
  if (a->mUpperAnmHeap[2].getIdx() == ::dRes_ID_ALANM_BCK_CHAIN_e) {
    a->mUpperAnmHeap[2].setIdx(s_ch_old_upper);
  }
  a->cancelFmChainGrabFromOut();
  a->field_0x3400 = a->field_0x3404 = 0.0f;
  a->field_0x342c = a->field_0x3430 = 0.0f;
  a->mEndResetFlg1 &= ~static_cast<u32>(::daPy_py_c::ERFLG1_CHAIN_FORCE_PULL |
                                        ::daPy_py_c::ERFLG1_CHAIN_PULL_END);
  ::zm::Dev("swchain: let go");
}

// A chain's end within TP Link's reach (TP decideDoStatus: searchFmChainPos -
// 120 across, 100 up/down from his position), where he could take it (on the
// ground, not Z-targeting): its no. + 1, else 0
int ZmSwchainNear(daPy_lk_c* b, ::daAlink_c* a) {
  if (a == nullptr || s_ch_held || b->mpAttnActorLockOn != nullptr ||
      !b->checkModeFlg(daPy_lk_c::ModeFlg_00000004) ||
      !b->mAcch.ChkGroundHit() || b->mEquipItem == daPy_lk_c::daPyItem_BOKO_e) {
    return 0;
  }
  // (TP measures from his position; his frame copies it again later)
  a->current.pos = b->current.pos;
  return a->searchFmChainPos();
}

// TP's chain prompt: decideDoStatus puts BUTTON_STATUS_UNK_150 on R and the end
// of TP's execute shows it as "Grab" (BUTTON_STATUS_GRAB, emphasised as
// checkChainEmphasys says). Written in TP's values after his frame: WW has no
// chain label, and WW's own R logic put "Crouch" / "Defend" there (user). One
// prompt only (user): R's, as TP; A, which takes it too (user), shows nothing
// of its own here (TP: decideDoStatus leaves A blank by a chain end).
void ZmSwchainPrompt(::daAlink_c* a) {
  const u8 flag = a != nullptr ? a->checkChainEmphasys()
                               : static_cast<u8>(::BUTTON_STATUS_FLAG_EMPHASIS);
  ::dComIfGp_setRStatus(::BUTTON_STATUS_GRAB, flag);
  ::dComIfGp_setDoStatus(::BUTTON_STATUS_NONE, 0);
}

// checkNextActionFromButton (port rule), after setDoStatus: R (TP
// checkNormalAction: wallGrabTrigger) or A (user) takes the chain. True: he
// took it.
bool zm_swchain_check(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  const int no = ZmSwchainNear(b, a);
  if (no == 0) {
    return false;
  }
  ZmSwchainPrompt(a);
  if (b->spActionTrigger()) {
    return b->procZmChain_init(no, false);
  }
  if (b->doTrigger()) {
    return b->procZmChain_init(no, true);
  }
  return false;
}

// After his execute (ww_body.inc): off the chain whenever he left the hold
// (hit, fall, event - before TP's code would run Link with the chain hold still
// set); TP's prompt over WW's own labels
void ZmSwchainFrame(daPy_lk_c* b) {
  if (s_ch_held) {
    if (b->mCurProc != daPy_lk_c::daPyProc_ZM_CHAIN_e ||
        ::dComIfGp_event_runCheck()) {
      ZmSwchainRelease(::daAlink_getAlinkActorClass());
      if (b->mCurProc == daPy_lk_c::daPyProc_ZM_CHAIN_e) {
        b->procWait_init();
      }
    } else {
      // TP's hold: R keeps it
      ZmSwchainPrompt(::daAlink_getAlinkActorClass());
    }
    return;
  }
  if (::dComIfGp_event_runCheck()) {
    return;
  }
  if (b->mCurProc == daPy_lk_c::daPyProc_WAIT_e ||
      b->mCurProc == daPy_lk_c::daPyProc_MOVE_e) {
    ::daAlink_c* a = ::daAlink_getAlinkActorClass();
    if (ZmSwchainNear(b, a) != 0) {
      ZmSwchainPrompt(a);
    }
  }
}

// Takes chain `no` (its number + 1, as ZmSwchainNear gives it), with A when
// `by_a`, else R: WW's hold pose, and TP Link gets TP's chain hold. FALSE
// without TP Link.
BOOL daPy_lk_c::procZmChain_init(int no, bool by_a) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return FALSE;
  }
  commonProcInit(daPyProc_ZM_CHAIN_e);
  // TP puts his item away first
  if (mEquipItem != daPyItem_NONE_e) {
    deleteEquipItem(FALSE);
  }
  if (checkEquipAnime()) {
    resetActAnimeUpper(UPPER_MOVE2_e, -1.0f);
  }
  mNormalSpeed = 0.0f;
  speedF = 0.0f;
  m3598 = 0.0f;
  setSingleMoveAnime(ANM_WAITPUSHPULL, m_HIO->mPushpull.m.field_0x0, 0.0f, -1,
                     m_HIO->mPushpull.m.field_0x4);
  s_ch_anm = ANM_WAITPUSHPULL;
  // TP Link holds it: this chain, his chain hold animation (TP procFmChainUp,
  // then setUpperAnime CHAIN)
  a->field_0x2fa3 = static_cast<u8>(no);
  const u16 up = a->mUpperAnmHeap[2].getIdx();
  s_ch_old_upper =
      up == ::dRes_ID_ALANM_BCK_CHAIN_e ? static_cast<u16>(0xFFFF) : up;
  a->mUpperAnmHeap[2].setIdx(::dRes_ID_ALANM_BCK_CHAIN_e);
  a->field_0x3400 = a->field_0x3404 = 0.0f;
  a->field_0x342c = a->field_0x3430 = 0.0f;
  a->mEndResetFlg1 &= ~static_cast<u32>(::daPy_py_c::ERFLG1_CHAIN_FORCE_PULL |
                                        ::daPy_py_c::ERFLG1_CHAIN_PULL_END);
  s_ch_held = true;
  s_ch_by_a = by_a;
  s_ch_yank = 0;
  s_ch_strain = false;
  s_ch_trace = 0;
  ::zm::Dev("swchain: grabbed chain {} with {} (actor {})", no,
            by_a ? "A" : "R",
            reinterpret_cast<const void*>(a->field_0x2844.getActor()));
  return TRUE;
}

// Each frame of the hold: lets go when the button is released (not during the
// yank) or the chain is gone; else applies what the chain did to TP Link,
// moves him by the stick (TP's top speed) and picks his pose.
BOOL daPy_lk_c::procZmChain() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  fopAc_ac_c* chain = a != nullptr ? a->field_0x2844.getActor() : nullptr;
  if (a == nullptr || chain == nullptr || a->field_0x2fa3 == 0 || !s_ch_held) {
    ZmSwchainRelease(a);
    return checkNextMode(0);
  }
  // let go of R (or A, if A took it): let go of it (TP checkUpperItemAction:
  // !wallGrabButton)
  if (!(s_ch_by_a ? doButton() : spActionButton()) && s_ch_yank == 0) {
    ZmSwchainRelease(a);
    return checkNextMode(0);
  }
  // what the chain did to TP Link since his last frame
  if (a->checkEndResetFlg1(::daPy_py_c::ERFLG1_CHAIN_FORCE_PULL) &&
      s_ch_yank == 0) {
    // TP procFmChainStrongPull: the yank, standing
    s_ch_yank = kChainYankFrames;
    setSingleMoveAnime(ANM_WALKPULL, 2.0f * m_HIO->mPushpull.m.field_0x10, 0.0f,
                       -1, 3.0f);
    s_ch_anm = ANM_WALKPULL;
    voiceStart(19);  // (WW's push/pull strain voice)
    ::zm::Dev("swchain: force pull");
  }
  s_ch_strain = a->checkEndResetFlg1(::daPy_py_c::ERFLG1_CHAIN_PULL_END) != 0;
  a->mEndResetFlg1 &= ~static_cast<u32>(::daPy_py_c::ERFLG1_CHAIN_FORCE_PULL |
                                        ::daPy_py_c::ERFLG1_CHAIN_PULL_END);
  // the chain holds him back (TP execute: current.pos += field_0x3400/3404 and
  // the end's wall push field_0x342c/3430, before collision - his move and
  // collision come after this proc)
  current.pos.x += a->field_0x3400 + a->field_0x342c;
  current.pos.z += a->field_0x3404 + a->field_0x3430;
  const bool taut = a->field_0x3400 != 0.0f || a->field_0x3404 != 0.0f;
  a->field_0x3400 = a->field_0x3404 = 0.0f;
  a->field_0x342c = a->field_0x3430 = 0.0f;
  // he faces the chain (TP: it is his attention target)
  const s16 face = cLib_targetAngleY(&current.pos, &chain->home.pos);
  cLib_addCalcAngleS(&shape_angle.y, face, 2, 0x2000, 0x800);
  m3598 = 0.0f;
  if (s_ch_yank > 0) {
    --s_ch_yank;
    mNormalSpeed = 0.0f;
    current.angle.y = shape_angle.y;
    // TP's frame of the yank (the chain only checked < 20 to start it)
    a->mUnderFrameCtrl[0].setFrame(
        static_cast<f32>(kChainYankFrames - s_ch_yank));
    if (s_ch_yank == 0) {
      setSingleMoveAnime(ANM_WAITPUSHPULL, m_HIO->mPushpull.m.field_0x0, 0.0f,
                         -1, 3.0f);
      s_ch_anm = ANM_WAITPUSHPULL;
    }
    return TRUE;
  }
  // the stick: every way, he keeps facing it (TP setNormalSpeedF: max = 13 x
  // stick^2, Iron Boots scale the stick by mInputFactor); taut at full length
  // only straight back (getChainStickAngleY) (WW's setStickData already scaled
  // the stick by its own heavy factor: TP's instead)
  f32 stick = mStickDistance;
  if (checkHeavyStateOn() && m_HIO->mMove.m.field_0x80 > 0.01f) {
    stick /= m_HIO->mMove.m.field_0x80;
  }
  if (checkEquipHeavyBoots()) {
    stick *= ::daAlinkHIO_magneBoots_c0::m.mInputFactor;
  }
  const f32 want =
      mStickDistance > 0.05f ? kChainMaxSpeed * stick * stick : 0.0f;
  if (mStickDistance > 0.05f) {
    s16 move = m34E8;
    if (s_ch_strain) {
      const s16 d = static_cast<s16>(move - shape_angle.y);
      if (d >= 0x3800 && d < 0x7F80) {
        move = static_cast<s16>(shape_angle.y + 0x7F80);
      } else if (d <= -0x3800 && d > -0x7F80) {
        move = static_cast<s16>(shape_angle.y - 0x7F80);
      }
    }
    current.angle.y = move;
  }
  cLib_chaseF(&mNormalSpeed, want,
              want > mNormalSpeed ? kChainAccel : kChainDecel);
  // pose: back (or sideways) = pull, toward it = push, still = hold
  const bool away =
      std::abs(static_cast<s16>(current.angle.y - shape_angle.y)) >= 0x3800;
  daPy_ANM anm = mNormalSpeed < 0.5f ? ANM_WAITPUSHPULL
                                     : (away ? ANM_WALKPULL : ANM_WALKPUSH);
  if (anm != s_ch_anm) {
    if (anm == ANM_WAITPUSHPULL) {
      setSingleMoveAnime(anm, m_HIO->mPushpull.m.field_0x0, 0.0f, -1,
                         m_HIO->mPushpull.m.field_0x4);
    } else if (anm == ANM_WALKPULL) {
      setSingleMoveAnime(anm, m_HIO->mPushpull.m.field_0x10, 0.0f, -1,
                         m_HIO->mPushpull.m.field_0x14);
    } else {
      setSingleMoveAnime(anm, m_HIO->mPushpull.m.field_0x8, 0.0f, -1,
                         m_HIO->mPushpull.m.field_0xC);
    }
    s_ch_anm = anm;
  }
  J3DFrameCtrl& fc = mFrameCtrlUnder[UNDER_MOVE0_e];
  if (taut && anm == ANM_WALKPULL && fc.getEnd() > 0) {
    // pulling it taut: TP Link's pull animation runs at its own rate whatever
    // his speed (setAtnMoveAnime: ANM_CHAIN_PULL at 0.7 for chain switches) -
    // in Iron Boots too, where he walks at 2 - so the chain's heavy pull
    // (Arbiter's chandeliers: steps on frames 6-8) goes as fast as TP's; his
    // pose keeps that pace
    fc.setRate(kChainTpPullRate * static_cast<f32>(fc.getEnd()) /
               kChainTpPullLen);
  } else if (anm != ANM_WAITPUSHPULL) {
    const f32 base = anm == ANM_WALKPULL ? m_HIO->mPushpull.m.field_0x10
                                         : m_HIO->mPushpull.m.field_0x8;
    fc.setRate(base *
               cLib_minMaxLimit(mNormalSpeed / kChainPullRef, 0.3f, 2.5f));
  }
  // TP's base frame the chain reads (chandeliers step on 6-8, the yank starts
  // below 20): his pull's phase on TP's pull animation while pulling it taut,
  // else 0
  const f32 end = static_cast<f32>(fc.getEnd());
  a->mUnderFrameCtrl[0].setFrame((taut && anm == ANM_WALKPULL && end > 0.0f)
                                     ? fc.getFrame() / end * kChainTpPullLen
                                     : 0.0f);
  if ((s_ch_trace++ % 30) == 0) {
    ::zm::Dev(
        "swchain: hold speed {:.1f} taut {} strain {} face {:#x} move {:#x} hand {:.0f},{:.0f},{:.0f}",
        mNormalSpeed, static_cast<int>(taut), static_cast<int>(s_ch_strain),
        static_cast<u16>(shape_angle.y), static_cast<u16>(current.angle.y),
        mRightHandPos.x, mRightHandPos.y, mRightHandPos.z);
  }
  return TRUE;
}

// Lab: ZM_DEV_SWCHAIN=1 lays a TP chain switch on the ground in front of him
// (=2: to his right), Arbiter's Grounds room 2's params: 10 links, 2 out,
// switch bit 0x7C here (traced); angle x = hookshot length, high byte 0xFF =
// always active; its end ~100 ahead. =3: no spawn - the stage's own chains made
// active (their second switch, set by an earlier puzzle in TP).
void WwLabSwchain(::daAlink_c* alink) {
  static const int kDevSwChainOn = [] {
    const char* v = std::getenv("ZM_DEV_SWCHAIN");
    return v ? std::atoi(v) : 0;
  }();
  if (!kDevSwChainOn) {
    return;
  }
  static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
  static int s_wait = 0;
  if (s_done == fopAcM_GetID(alink)) {
    static int s_sw = -1;
    const int sw = ::dComIfGs_isSwitch(0x7C, fopAcM_GetRoomNo(alink)) ? 1 : 0;
    if (sw != s_sw) {
      ::zm::Dev("lab swchain: switch 0x7C {}", sw);
    }
    s_sw = sw;
    return;
  }
  if (++s_wait < 20) {
    return;
  }
  s_done = fopAcM_GetID(alink);
  // 3: the stage's own chains made active (their second switch: an earlier
  // puzzle in TP)
  if (kDevSwChainOn == 3) {
    ::fopAcIt_Judge(
        [](void* ac, void*) -> void* {
          fopAc_ac_c* c = reinterpret_cast<fopAc_ac_c*>(ac);
          if (fopAcM_GetName(c) != ::fpcNm_Obj_SwChain_e) {
            return nullptr;
          }
          const u8 sw2 = (static_cast<::daObjSwChain_c*>(c))->getSwbit2();
          if (sw2 != 0xFF) {
            ::fopAcM_onSwitch(c, sw2);
          }
          ::zm::Dev(
              "lab swchain: chain at ({:.0f}, {:.0f}, {:.0f}) switch 2 {:#x} on, its switch {:#x}",
              c->home.pos.x, c->home.pos.y, c->home.pos.z,
              static_cast<int>(sw2),
              static_cast<int>(
                  (static_cast<::daObjSwChain_c*>(c))->getSwbit()));
          return nullptr;
        },
        nullptr);
    return;
  }
  // 2: to his right (side view)
  const s16 yaw = static_cast<s16>(alink->shape_angle.y -
                                   (kDevSwChainOn == 2 ? 0x4000 : 0));
  cXyz pos(alink->current.pos.x + 190.0f * cM_ssin(yaw), alink->current.pos.y,
           alink->current.pos.z + 190.0f * cM_scos(yaw));
  csXyz ang(static_cast<s16>(0xFF0A), static_cast<s16>(yaw + 0x8000), 0);
  const fpc_ProcID id =
      ::fopAcM_create(::fpcNm_Obj_SwChain_e, 0x00020A7C, &pos,
                      fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
  ::zm::Dev("lab swchain: spawned {} at ({:.0f}, {:.0f}, {:.0f})",
            static_cast<int>(id), pos.x, pos.y, pos.z);
}

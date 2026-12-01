// TP's Clawshot while swimming (decision D95: WW's own hookshot aim, TP's
// rules). TP Link aims and fires the Clawshot / Double Clawshot at the surface
// and under water (checkAcceptUseItemInWater d_a_alink_swim.inc:15;
// checkNextActionHookshot d_a_alink_hook.inc:712-746 -> procSwimHookshotSubject
// / procSwimHookshotMove, d_a_alink_swim.inc:1204-1366); WW Link only on the
// bottom with the Iron Boots on. Here: the item button while he swims -> WW's
// first-person hookshot aim (as on land), his legs in WW's swim wait, let go =
// shot.
// - no lock (procSwimHookshotSubject): he floats in place (mNormalSpeed 0),
//   hovers / rises as swimming (the Zora Armor hover, else the buoyancy), A =
//   Back
// - locked (procSwimHookshotMove): TP's swim goes on while the Clawshot is home
//   (setSpeedAndAngleSwim), facing the target, none while it is out; with the
//   Zora Armor A = Dive / Swim as swimming, else A = Back
// - Iron Boots put on: he sinks (iron_boots_underwater.inc, ModeFlg_SWIM); out
//   of the water, surfacing, hurt under water: aim over
// - the pull: his flight, hang, TP's boss hang as from land; a flight from the
//   water isn't cut short by the water (checkPossibleWaterInMode:
//   PROC_HOOKSHOT_FLY), and where it ends under water he swims
// Included in player_unit.cc after zora_armor_swim.inc, inside namespace ww.

namespace {
bool s_sh_fly = false;     // the flight (and the fall after it) began swimming
bool s_sh_status = false;  // the aim's player status is set
}  // namespace

// Returns true while he is in the swim Clawshot proc.
bool ZmSwimhookOn(daPy_lk_c* b) {
  return b->mCurProc == daPy_lk_c::daPyProc_ZM_SWIM_HOOK_e;
}

// first person: aiming, no lock (body.inc's hookshot camera)
bool ZmSwimhookSubject(daPy_lk_c* b) {
  return ZmSwimhookOn(b) && s_sh_status &&
         dComIfGp_checkPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e) &&
         !b->checkAttentionLock();
}

// Clears the aim's player status and hides the sight, if the aim set them.
static void ZmSwimhookStatusOff(daPy_lk_c* b) {
  if (!s_sh_status) {
    return;
  }
  s_sh_status = false;
  dComIfGp_clearPlayerStatus0(0,
                              daPyStts0_HOOKSHOT_AIM_e | daPyStts0_UNK40000_e);
  b->mSightPacket.offDrawFlg();
}

// the Clawshot put away, swimming again (or still)
static void ZmSwimhookEnd(daPy_lk_c* b, const char* why) {
  ::zm::Dev("swim clawshot: over ({})", why);
  ZmSwimhookStatusOff(b);
  b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
  b->deleteEquipItem(FALSE);
  if (ZmSwimhookOn(b)) {
    b->procSwimWait_init(FALSE);
  }
}

// From WW's swim wait / move (port rule, checkNextModeSwim): TRUE = the aim
// starts
BOOL ZmSwimhookStart(daPy_lk_c* b) {
  // (surfaced or back from a flight with it in his hand: put away, he swims
  // empty-handed)
  if (b->mEquipItem == dItemNo_HOOKSHOT_e) {
    daHookshot_c* hs =
        static_cast<daHookshot_c*>(b->mActorKeepEquip.getActor());
    if (hs == nullptr || hs->checkWait()) {
      b->resetActAnimeUpper(daPy_lk_c::UPPER_MOVE2_e, 5.0f);
      b->deleteEquipItem(FALSE);
    }
  }
  if (::dComIfGp_event_runCheck() || ZmWaterHeavy(b)) {
    return FALSE;
  }
  for (u8 btn = 0; btn < 2; ++btn) {
    if (!(btn == 0 ? b->itemTriggerX() : b->itemTriggerY())) {
      continue;
    }
    if (dComIfGp_getSelectItem(btn) != dItemNo_HOOKSHOT_e) {
      continue;
    }
    b->deleteEquipItem(FALSE);
    b->mReadyItemBtn = btn;
    b->mEquipItem = dItemNo_HOOKSHOT_e;
    b->makeItemType();
    if (b->mEquipItem != dItemNo_HOOKSHOT_e ||
        b->mActorKeepEquip.getActor() == nullptr) {
      return FALSE;
    }
    return b->procZmSwimHook_init();
  }
  return FALSE;
}

// Starts the aim from swimming: his legs in WW's swim wait, the hookshot held
// ready, at the surface kept at the water line.
BOOL daPy_lk_c::procZmSwimHook_init() {
  commonProcInit(daPyProc_ZM_SWIM_HOOK_e);
  gravity = 0.0f;
  // (procSwimHookshotSubjectInit)
  if (!checkAttentionLock()) {
    mNormalSpeed = 0.0f;
  }
  current.angle.y = shape_angle.y;
  setSingleMoveAnime(ANM_SWIMWAIT, m_HIO->mSwim.m.field_0x40, 0.0f, -1,
                     m_HIO->mSwim.m.field_0x44);
  setActAnimeUpper(dRes_INDEX_LKANM_BCK_HOOKSHOTWAIT_e, UPPER_MOVE2_e, 0.0f,
                   0.0f, -1, -1.0f);
  dComIfGp_setPlayerStatus0(0, daPyStts0_SWIM_e);
  if (checkNoResetFlg0(daPyFlg0_UNK100)) {
    current.pos.y = mWaterY;
    speed.y = 0.0f;
  }
  m35C4 = m_HIO->mSwim.m.field_0x48;
  mProcVar2.m34D4 = 0;
  mProcVar6.m3570 = 0;
  m355C = 10;  // (checkNextHookshotMode: taken out, then the button counts)
  m355E = 0;
  seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
  ::zm::Dev("swim clawshot: aim ({}, lock {}, water {:.0f} over him)",
            checkNoResetFlg0(daPyFlg0_UNK100) ? "surface" : "under water",
            static_cast<int>(checkAttentionLock() != 0),
            mWaterY - current.pos.y);
  return TRUE;
}

// The aim, each frame: swims or floats, shoots when the held button is let
// go; ends on A, an event, a hit under water, or the pull (his flight).
BOOL daPy_lk_c::procZmSwimHook() {
  daHookshot_c* hs = static_cast<daHookshot_c*>(mActorKeepEquip.getActor());
  mSightPacket.offDrawFlg();
  if (mEquipItem != dItemNo_HOOKSHOT_e || hs == nullptr) {
    ZmSwimhookEnd(this, "Clawshot gone");
    return TRUE;
  }
  const bool lock = checkAttentionLock() != 0;
  const bool home = hs->checkWait() != 0;
  if (lock && home) {
    setSpeedAndAngleSwim();  // (procSwimHookshotMove, item mode 0)
  } else {
    cLib_chaseF(&mNormalSpeed, 0.0f, m_HIO->mSwim.m.field_0x20);
  }
  // (procSwimWait: his bob)
  mProcVar2.m34D4 +=
      static_cast<s16>((cM_rndF(0.3f) + 0.85f) * m_HIO->mSwim.m.field_0x2);
  m35C4 = cM_ssin(mProcVar2.m34D4) * m_HIO->mSwim.m.field_0x4C +
          m_HIO->mSwim.m.field_0x48;
  if (changeSwimOutProc()) {
    return TRUE;
  }
  if (!checkNoResetFlg0(daPyFlg0_UNK100)) {
    if (changeSwimUpProc()) {
      return TRUE;  // (checkSwimUpAction: surfacing)
    }
    if (mEquipItem != dItemNo_HOOKSHOT_e) {
      return TRUE;
    }
  } else {
    current.pos.y = mWaterY;
  }
  setSwimTimerStartStop();
  if (::dComIfGp_event_runCheck()) {
    ZmSwimhookEnd(this, "event");
    return TRUE;
  }
  // (TP procSwimDamageInit: at the surface a hit leaves him swimming as he is;
  // under water it takes him out of the aim)
  if (!checkNoResetFlg0(daPyFlg0_UNK100) && mCyl.ChkTgHit() &&
      mCyl.GetTgHitObj() != nullptr && mCyl.GetTgHitObj()->GetAtAtp() > 0) {
    ZmSwimhookEnd(this, "hit under water");
    return TRUE;
  }
  if (hs->checkPull()) {
    ZmSwimhookStatusOff(this);
    s_sh_fly = true;
    ::zm::Dev("swim clawshot: pulled from ({:.0f}, {:.0f}, {:.0f})",
              current.pos.x, current.pos.y, current.pos.z);
    return procHookshotFly_init();
  }
  dComIfGp_setPlayerStatus0(0, daPyStts0_HOOKSHOT_AIM_e);
  s_sh_status = true;
  if (!home) {
    if (!lock) {
      dComIfGp_setPlayerStatus0(0, daPyStts0_UNK40000_e);
    } else if (ZmHookshotChasing()) {
      // (as on land: his body follows the shot's turn, TP checkChaseHookshot)
      setBodyAngleXReadyAnime();
    }
    // (WW: the button again)
    if (hs->checkShot() && itemTrigger() && mEquipItem == getReadyItem()) {
      hs->setReturn();
    }
    return TRUE;
  }
  dComIfGp_clearPlayerStatus0(0, daPyStts0_UNK40000_e);
  const bool zora = ::daAlink_getAlinkActorClass() != nullptr &&
                    ::daAlink_getAlinkActorClass()->checkZoraWearAbility();
  if (lock && zora) {  // (setSpeedAndAngleSwim: Dive / Swim on A)
    ::dComIfGp_setDoStatus(checkNoResetFlg0(daPyFlg0_UNK100)
                               ? ::BUTTON_STATUS_DIVE
                               : ::BUTTON_STATUS_SWIM,
                           0);
    if (doTrigger()) {
      ZmSwimhookEnd(this, "A: swims on");
      if (checkNoResetFlg0(daPyFlg0_UNK100)) {
        ZmZoraDive(this);
      }
      return TRUE;
    }
  } else {
    dComIfGp_setDoStatus(dActStts_RETURN_e);
    if (doTrigger()) {
      seStartOnlyReverb(JA_SE_CANCEL_1);
      ZmSwimhookEnd(this, "A: back");
      return TRUE;
    }
  }
  onModeFlg(ModeFlg_SUBJECT);
  if (!lock) {
    if (setBodyAngleToCamera()) {
      setHookshotSight();
    }
  } else {
    // (procHookshotMove: his body toward the target)
    setBodyAngleXReadyAnime();
  }
  // (checkNextActionHookshotReady: held, then let go = shot; not held he keeps
  // aiming until A)
  if (m355C > 0) {
    --m355C;
  }
  if (itemButton() && mEquipItem == getReadyItem() && m355C == 0) {
    m355E = 1;
  } else if (!itemButton() && m355E != 0) {
    m355E = 0;
    hs->setShot();
    mNormalSpeed = 0.0f;
    seStartOnlyReverb(JA_SE_LK_HS_SHOOT);
    voiceStart(41);
    ::zm::Dev("swim clawshot: shot (body {:#x}, yaw {:#x}, lock {})",
              static_cast<u16>(mBodyAngle.x), static_cast<u16>(shape_angle.y),
              static_cast<int>(lock));
  }
  return TRUE;
}

// changeSwimProc (from ZmBootsNoSwim): TRUE = not now - on his way from a
// swim shot
bool ZmSwimhookNoSwim(daPy_lk_c* b) {
  if (!s_sh_fly) {
    return false;
  }
  if (b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e) {
    return true;
  }
  s_sh_fly = false;
  // the flight over under water: he swims where he is (not WW's dive in from
  // the air, with its splash at the surface)
  if (b->mCurProc == daPy_lk_c::daPyProc_FALL_e && ZmDeepWater(b) &&
      b->mWaterY > b->mHeadTopPos.y && !ZmWaterHeavy(b)) {
    b->offNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
    b->current.pos.y += b->m_HIO->mSwim.m.field_0x24;
    b->speed.y = 0.0f;
    b->shape_angle.x = 0;
    b->procSwimWait_init(FALSE);
    ::zm::Dev("swim clawshot: flight over under water - swims");
    return true;
  }
  return false;
}

// After his frame (from ZmZoraTiltGuard): the aim's status off once
// something else took him; the flight's memory
void ZmSwimhookFrame(daPy_lk_c* b) {
  if (b == nullptr) {
    return;  // (TP Link running, no WW body)
  }
  if (!ZmSwimhookOn(b)) {
    ZmSwimhookStatusOff(b);
  }
  if (s_sh_fly && b->mCurProc != daPy_lk_c::daPyProc_HOOKSHOT_FLY_e &&
      b->mCurProc != daPy_lk_c::daPyProc_FALL_e) {
    s_sh_fly = false;
  }
}

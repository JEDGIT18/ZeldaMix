// TP's Iron Boots under water for WW Link (user, 2026-10-15: build it, TP's
// rules). WW's own iron boots come off in deep water (changeSwimProc) and he
// swims; TP Link keeps them on and walks the bottom: his land moves with TP's
// water gravity and fall speed (d_a_alink.cpp setSpecialGravity:
// FLG0_WATER_IN_MOVE -> mSwim mBootsGravity / mBootsMaxFallSpeed), the air
// meter counting down (checkOxygenTimer; out of air = TP's death,
// tp_player_hooks.cc handoff), only TP's water items
// (checkAcceptUseItemInWater: boots, water bombs, clawshot), boots put on while
// swimming sink him, boots taken off float him up (procSwimUp). TP's numbers
// are read from TP Link's own tables. Included in player_unit.cc after the
// player code, inside namespace ww.

namespace {
// walking under water with the boots (TP: FLG0_WATER_IN_MOVE)
bool s_zm_water_in = false;
// TP field_0x2fbe: frames before the meter shows / hides
int s_zm_oxygen_wait = 90;
// Sinking where TP Link sinks in his swim procs (steered:
// setSpeedAndAngleSwim), until he lands: boots put on while swimming
// (procSwimUp / Wait), into deep water from the air (checkSwimAction: MODE_JUMP
// -> procSwimWaitInit), handed back from TP's swim procs (Morpheel's spit-out
// -> procSwimWaitInit). Walking off an underwater ledge is TP's land fall
// (FLG0_WATER_IN_MOVE, procFall): not steered.
bool s_zm_sink_steer = false;
// his max fall speed is the water's (restored to WW's when the water walk ends)
bool s_zm_water_fall = false;
// TP's frame counter at his last own frame (a gap: TP ran Link in between)
u32 s_zm_last_pre = 0;

// deep enough that he would swim (WW changeSwimProc: water this far above his
// feet)
bool ZmDeepWater(daPy_lk_c* b) {
  return b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK80) &&
         b->mWaterY - b->current.pos.y > b->m_HIO->mSwim.m.field_0x24;
}

// TP's checkOxygenTimer, his head under water = the timer runs
void ZmOxygenFrame(bool under) {
  // TP sets 600 when a game starts (d_com_inf_game.cpp); a stage loaded
  // directly (the lab) has 0
  if (::dComIfGp_getMaxOxygen() <= 0) {
    ::dComIfGp_setMaxOxygen(600);
  }
  // the Zora Armor: he breathes under water, no meter (TP: checkZoraWearAbility
  // -> offOxygenTimer)
  const daAlink_c* alink = ::daAlink_getAlinkActorClass();
  if (alink != nullptr && alink->checkZoraWearAbility()) {
    if (::dComIfGp_getOxygenShowFlag()) {
      ::dComIfGp_offOxygenShowFlag();
    }
    if (::dComIfGp_getOxygen() != ::dComIfGp_getMaxOxygen()) {
      ::dComIfGp_setOxygen(::dComIfGp_getMaxOxygen());
    }
    s_zm_oxygen_wait = 90;
    return;
  }
  if (::dComIfGp_getOxygenShowFlag()) {
    if (!under) {
      ::dComIfGp_setOxygenCount(::dComIfGp_getMaxOxygen());
      if (s_zm_oxygen_wait < 90) {
        ++s_zm_oxygen_wait;
      } else {
        ::dComIfGp_offOxygenShowFlag();
        ::dComIfGp_setOxygen(::dComIfGp_getMaxOxygen());
        s_zm_oxygen_wait = 90;
      }
    } else if (!::dComIfGp_event_runCheck()) {
      ::dComIfGp_setOxygenCount(-1);
    }
  } else if (!under) {
    // hidden and out of the water: full (TP offOxygenTimer on every swim exit;
    // the meter's shown value starts from this - from 0 it read as drowned the
    // moment it showed)
    if (::dComIfGp_getOxygen() != ::dComIfGp_getMaxOxygen()) {
      ::dComIfGp_setOxygen(::dComIfGp_getMaxOxygen());
    }
  } else {
    if (s_zm_oxygen_wait != 0) {
      --s_zm_oxygen_wait;
    } else {
      ::dComIfGp_onOxygenShowFlag();
      ::dComIfGp_setOxygen(::dComIfGp_getMaxOxygen());
    }
  }
}
}  // namespace

void ZmLavaCheck(daPy_lk_c* b);  // below

// TP's hot spring (d_a_alink.cpp:18672, TP Link's execute - not run for WW
// Link): standing in Obj_Onsen's water deeper than 40 over his feet, or
// swimming in it, outside events: a quarter heart every mHotspringRecoverTime
// frames (TP Link's own timer kept). WW Link got none in the Kakariko spring
// (2026-11-22).
void ZmHotSpringHeal(daPy_lk_c* b, ::daAlink_c* a) {
  const bool in =
      !::dComIfGp_event_runCheck() &&
      b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK80) &&
      (b->mWaterY > b->current.pos.y + 40.0f ||
       b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM)) &&
      ::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_wtr) &&
      ::dComIfG_Bgsp().GetActorPointer(b->mAcch.m_wtr) != nullptr &&
      fopAcM_GetName(::dComIfG_Bgsp().GetActorPointer(b->mAcch.m_wtr)) ==
          ::fpcNm_Obj_Onsen_e;
  if (!in) {
    a->mHotspringRecoverTimer =
        static_cast<u8>(a->mpHIO->mBasic.m.mHotspringRecoverTime);
  } else if (a->mHotspringRecoverTimer != 0) {
    --a->mHotspringRecoverTimer;
  } else {
    a->mHotspringRecoverTimer =
        static_cast<u8>(a->mpHIO->mBasic.m.mHotspringRecoverTime);
    ::dComIfGp_setItemLifeCount(1.0f, 1);
  }
}

// TP checkBootsOrArmorHeavy: the boots, or the Magic Armor out of rupees
// (magic_armor.inc)
bool ZmWaterHeavy(daPy_lk_c* b) {
  return b->checkEquipHeavyBoots() || ZmMagicArmorHeavy();
}

// Returns whether he walks the bottom with something heavy on (boots, or the
// Magic Armor out of rupees).
bool ZmBootsWater(daPy_lk_c* b) { return s_zm_water_in && ZmWaterHeavy(b); }

// TP's swim sink (the Iron Boots put on swimming, into the water from the air,
// spat out): checkSwimUpAction's heavy branch (d_a_alink_swim.inc:539-547)
// always lands him with procLandInit(0.0f) - no hard landing, no fall damage,
// however deep. WW's changeLandProc measured the whole sink as a fall: 2.1 s of
// hard landing and one or two hits' damage. (A fall off a ledge while walking
// the bottom is TP's land fall - PROC_FALL, checkLandAction d_a_alink.cpp:10733
// - with its fall damage: WW's own.)
// Set by ZmBootsWaterPre on the frame a steered sink lands; read once.
bool s_zm_sink_land = false;
bool ZmBootsSinkLand(daPy_lk_c* b) {
  if (!s_zm_sink_land) {
    return false;
  }
  s_zm_sink_land = false;
  if (!ZmBootsWater(b)) {
    return false;
  }
  ::zm::Dev("boots: sink over - plain landing (TP), {:.0f} fallen",
            b->m35F0 - b->current.pos.y);
  return true;
}

// changeSwimProc (port rule): with the boots on he doesn't swim - he walks the
// bottom (TP)
bool ZmSwimhookNoSwim(daPy_lk_c* b);  // hookshot_swimming.inc
BOOL ZmBootsNoSwim(daPy_lk_c* b) {
  // (on his way from a Clawshot shot fired swimming)
  if (ZmSwimhookNoSwim(b)) {
    return TRUE;
  }
  if (!ZmWaterHeavy(b) || !ZmDeepWater(b)) {
    return FALSE;
  }
  if (!s_zm_water_in) {
    s_zm_water_in = true;
    b->offNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);  // not at the surface
    // into it from the air: TP's swim sink (checkSwimAction, MODE_JUMP:
    // procSwimWaitInit, mMaxSpeed = getSwimFrontMaxSpeed, the speed x0.75 and
    // no more than that); walking in on the ground stays his land walk
    // (FLG0_WATER_IN_MOVE)
    const bool air =
        !b->mAcch.ChkGroundHit() && b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR);
    if (air) {
      ::daAlink_c* a = ::daAlink_getAlinkActorClass();
      b->mNormalSpeed *= 0.75f;
      if (a != nullptr) {
        b->mNormalSpeed = std::min(b->mNormalSpeed,
                                   a->mpHIO->mSwim.m.mUnderwaterFallMaxSpeed);
      }
      s_zm_sink_steer = true;
    }
    ::zm::Dev("boots: under water (water {:.0f} above his feet){}",
              b->mWaterY - b->current.pos.y,
              air ? " - from the air: TP's swim sink (steered)" : "");
  }
  return TRUE;
}

// checkNewItemChange (port rule): under water only TP's water items
// (checkAcceptUseItemInWater)
BOOL ZmBootsWaterItemOk(daPy_lk_c* b, u8 btn) {
  if (!s_zm_water_in) {
    return TRUE;
  }
  const u8 tp = ::dComIfGp_getSelectItem(btn);
  return tp == ::dItemNo_HVY_BOOTS_e || tp == ::dItemNo_WATER_BOMB_e ||
         ::daPy_py_c::checkHookshotItem(tp);
}

// Before his execute: TP's water gravity and fall speed while he walks the
// bottom
void ZmBootsWaterPre(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  // handed back from TP's swim procs (TP ran Link the frames before:
  // ZmPuppetLeave made it a fall): TP's swim sink goes on
  const u32 now = static_cast<u32>(::g_Counter.mTimer);
  const bool back = s_zm_last_pre != 0 && now - s_zm_last_pre > 1;
  s_zm_last_pre = now;
  if (a != nullptr && back && ZmWaterHeavy(b) && ZmDeepWater(b) &&
      !b->mAcch.ChkGroundHit() &&
      ((a->mProcID >= ::daAlink_c::PROC_SWIM_UP &&
        a->mProcID <= ::daAlink_c::PROC_SWIM_DAMAGE) ||
       a->mProcID == ::daAlink_c::PROC_OCTAIEAL_SPIT)) {
    s_zm_water_in = true;
    s_zm_sink_steer = true;
    ::zm::Dev(
        "boots: back from TP's swim proc {:#x} - TP's swim sink (steered)",
        static_cast<int>(a->mProcID));
  }
  if (!ZmBootsWater(b) || a == nullptr) {
    s_zm_sink_steer = false;
    // out of the water walk (walked out, boots off, handed over): WW's own fall
    // speed again. WW keeps maxFallSpeed (commonProcInit doesn't reset it): the
    // water's -20 stayed and every later fall on land was slow.
    if (s_zm_water_fall) {
      s_zm_water_fall = false;
      b->maxFallSpeed = b->m_HIO->mAutoJump.m.field_0x10;
      ::zm::Dev("boots: out of the water walk - max fall speed {:.1f} (WW's)",
                b->maxFallSpeed);
    }
    return;
  }
  const auto& sw = a->mpHIO->mSwim.m;
  // (his proc lands him this frame)
  s_zm_sink_land = s_zm_sink_steer && b->mAcch.ChkGroundHit();
  if (b->mAcch.ChkGroundHit()) {
    s_zm_sink_steer = false;
  }
  // procs that keep their own gravity under water (TP setSpecialGravity(.., 0),
  // not initGravity's water one): large damage (procCoLargeDamageInit /
  // WallInit: mDamLarge - a Water Bomb's blast floated WW Link ~1950 away where
  // TP Link landed near it, 2026-11-22), the Clawshot's pull
  // (procHookshotFlyInit: 0) and a shock in midair (procElecDamageInit: 0)
  if (b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_e ||
      b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_WALL_e ||
      b->mCurProc == daPy_lk_c::daPyProc_HOOKSHOT_FLY_e ||
      (b->mCurProc == daPy_lk_c::daPyProc_ELEC_DAMAGE_e &&
       b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR))) {
    return;
  }
  // TP initGravity in the water with the boots: mBootsGravity /
  // getSwimMaxFallSpeed (mBootsMaxFallSpeed), and TP's posMove doesn't multiply
  // them for heavy there (d_a_alink.cpp:13156 !FLG0_WATER_IN_MOVE) - nor does
  // WW's now (port rule "boots: no heavy gravity under water")
  b->gravity = sw.mBootsGravity;
  b->maxFallSpeed = sw.mBootsMaxFallSpeed;
  s_zm_water_fall = true;
  // TP's swim sink steered (setSpeedAndAngleSwim, heavy:
  // d_a_alink_swim.inc:227-260): the stick turns him at TP's underwater rates
  // and drives him up to mUnderwaterFallMaxSpeed (getSwimFrontMaxSpeed) by TP's
  // setNormalSpeedF (max = stick^2 x max; above it he slows by the
  // deceleration). WW's sink is a plain fall: this on it. (Morpheel spits him
  // out above its mouth: unsteered he sank straight back in.)
  if (s_zm_sink_steer && b->mCurProc == daPy_lk_c::daPyProc_FALL_e) {
    // WW's stick values (last frame's setStickData), with TP's heavy factor
    // instead of WW's: TP setStickData, heavy and not walking the bottom: stick
    // x mIronBoots mInputFactor (1 with Dusklight's Fast Iron Boots)
    f32 stick = b->mStickDistance;
    if (b->checkHeavyStateOn() && b->m_HIO->mMove.m.field_0x80 > 0.0f) {
      stick /= b->m_HIO->mMove.m.field_0x80;
    }
    if (!::zm::WwFastIronBootsOn()) {
      stick *= a->mpHIO->mItem.mIronBoots.m.mInputFactor;
    }
    stick = std::min(1.0f, stick);
    f32 add = 0.0f;
    if (stick > 0.05f) {
      const s16 was = b->shape_angle.y;
      cLib_addCalcAngleS(&b->shape_angle.y, b->m34E8, sw.mUnderwaterTurnRate,
                         sw.mUnderwaterMaxTurn, sw.mUnderwaterMinTurn);
      add = 3.0f * stick * cM_scos(static_cast<s16>(b->shape_angle.y - was));
      cLib_addCalcAngleS(&b->current.angle.y, b->shape_angle.y, 2, 0x2000,
                         0x1000);
    }
    const f32 max_sp = sw.mUnderwaterFallMaxSpeed * stick * stick;
    const f32 decel = sw.mForwardMaxSpeed < b->mNormalSpeed
                          ? sw.mDashDeceleration
                          : sw.mDeceleration;
    if (max_sp < b->mNormalSpeed || max_sp == 0.0f) {
      cLib_chaseF(&b->mNormalSpeed, max_sp,
                  std::min(decel, b->mNormalSpeed - max_sp));
    } else if (add != 0.0f) {
      b->mNormalSpeed = std::min(max_sp, b->mNormalSpeed + add);
    } else {
      cLib_chaseF(&b->mNormalSpeed, 0.0f, decel);
    }
  }
}

// After his execute: in / out of the water, boots off (float up), boots put on
// while swimming (sink), the air meter, TP Link's water flags for TP's code
void ZmBootsWaterFrame(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr) {
    return;
  }
  ZmLavaCheck(b);
  // dev: ZM_DEV_FALLTRACE=1 - his fall per frame while off the ground (gravity,
  // max fall, speed.y, water walk, heavy)
  static const bool kDevFallTraceOn =
      std::getenv("ZM_DEV_FALLTRACE") != nullptr;
  if (kDevFallTraceOn && !b->mAcch.ChkGroundHit()) {
    ::zm::Dev(
        "fall: proc {} y {:.1f} speed.y {:.2f} gravity {:.2f} maxFall {:.2f} waterWalk {} heavy {}",
        static_cast<int>(b->mCurProc), b->current.pos.y, b->speed.y, b->gravity,
        b->maxFallSpeed, static_cast<int>(ZmBootsWater(b)),
        static_cast<int>(b->checkHeavyStateOn()));
  }
  ZmHotSpringHeal(b, a);
  bool heavy = ZmWaterHeavy(b);
  const bool deep = ZmDeepWater(b);
  static int s_trace = 0;  // dev: the water around him, once a second
  if ((s_trace++ % 60) == 0 &&
      (b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK80) || s_zm_water_in)) {
    ::zm::Dev(
        "boots: water {:.0f} feet {:.0f} head {:.0f} in {} heavy {} under {} air {}/{} proc {} steer {} speed {:.1f}",
        b->mWaterY, b->current.pos.y, b->mHeadTopPos.y,
        static_cast<int>(s_zm_water_in), static_cast<int>(heavy),
        static_cast<int>(b->mWaterY > b->mHeadTopPos.y),
        static_cast<int>(::dComIfGp_getNowOxygen()),
        static_cast<int>(::dComIfGp_getOxygen()), static_cast<int>(b->mCurProc),
        static_cast<int>(s_zm_sink_steer), b->mNormalSpeed);
  }
  // the boots button while he sinks: off at once (TP, off the ground:
  // checkNextActionSwim -> checkNextActionFromButton -> ITEM_PROC_SET_HVYBOOTS
  // -> setHeavyBoots, d_a_alink.cpp:14632-14640, 14550; a land fall: :16883).
  // WW takes them off only standing: Morpheel's spit put him back over its
  // mouth with the boots on and he sank in again without end
  if (s_zm_water_in && b->checkEquipHeavyBoots() &&
      b->mCurProc == daPy_lk_c::daPyProc_FALL_e && !b->mAcch.ChkGroundHit()) {
    for (u8 btn = 0; btn < 2; ++btn) {
      if (::dComIfGp_getSelectItem(btn) == ::dItemNo_HVY_BOOTS_e &&
          (btn == 0 ? b->itemTriggerX() : b->itemTriggerY())) {
        b->offNoResetFlg0(daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
        heavy = ZmWaterHeavy(b);
        ::zm::Dev("boots: button while sinking - off");
        break;
      }
    }
  }
  // boots put on while swimming (TP procSwimUp/Wait: setHeavyBoots, then he
  // sinks) swimming with the boots on (they went on while he rose): he sinks
  // (TP: heavy in the water)
  if (b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM) && heavy && deep) {
    b->offNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
    dComIfGp_clearPlayerStatus0(0, daPyStts0_SWIM_e);
    s_zm_water_in = true;
    s_zm_sink_steer = true;
    b->procFall_init(1, 0.0f);
    ::zm::Dev("boots: swimming with the boots on - sinking (steered)");
  } else if (b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM) && !heavy) {
    for (u8 btn = 0; btn < 2; ++btn) {
      if (::dComIfGp_getSelectItem(btn) == ::dItemNo_HVY_BOOTS_e &&
          (btn == 0 ? b->itemTriggerX() : b->itemTriggerY())) {
        b->onNoResetFlg0(daPy_lk_c::daPyFlg0_EQUIP_HEAVY_BOOTS);
        b->offNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
        dComIfGp_clearPlayerStatus0(0, daPyStts0_SWIM_e);
        s_zm_water_in = true;
        s_zm_sink_steer = true;
        b->seStartOnlyReverb(JA_SE_LK_ITEM_TAKEOUT);
        b->procFall_init(1, 0.0f);
        ::zm::Dev("boots: on while swimming - sinking (steered)");
        // this frame too (was read as boots off: user could not dive again)
        heavy = true;
        break;
      }
    }
  }
  if (s_zm_water_in && !heavy) {
    // boots off under water: he floats up (WW: under water, not at the surface,
    // swim wait rises)
    s_zm_water_in = false;
    if (deep) {
      dComIfGp_setItemTimeCount(900);
      // under the surface: WW's swim wait snaps him to the surface when it
      // thinks he is at it (daPyFlg0_UNK100) - here he rises with its buoyancy
      // instead (user: slowly, not at once)
      b->offNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
      b->procSwimWait_init(FALSE);
      ::zm::Dev("boots: off under water - floating up");
    }
  } else if (s_zm_water_in && !deep && b->mAcch.ChkGroundHit()) {
    // walked out (not the first sinking frame)
    s_zm_water_in = false;  // walked out
    b->onNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
    ::zm::Dev("boots: out of the water");
  }
  // his head under the surface (TP: FLG0_SWIM_UP off and the water over him) -
  // also rising without the boots (TP: the timer runs until he reaches the
  // surface)
  const bool under = (s_zm_water_in || deep) &&
                     b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK80) &&
                     b->mWaterY > b->mHeadTopPos.y;
  ZmOxygenFrame(under);
  if (s_zm_water_in) {
    // not at the surface while he walks the bottom
    b->offNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
    a->onNoResetFlg0(::daPy_py_c::FLG0_WATER_IN_MOVE);
    a->offNoResetFlg0(::daPy_py_c::FLG0_SWIM_UP);
  } else {
    a->offNoResetFlg0(::daPy_py_c::FLG0_WATER_IN_MOVE);
    // swimming under the surface (the Zora Armor, rising): TP's FLG0_SWIM_UP is
    // off there
    if (b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM) &&
        !b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100)) {
      a->offNoResetFlg0(::daPy_py_c::FLG0_SWIM_UP);
    } else {
      a->onNoResetFlg0(::daPy_py_c::FLG0_SWIM_UP);
    }
  }
  // TP's mZ2Link.framework doesn't run while WW Link does (Z2LinkMgr.cpp:128,
  // 142-150): sync in_water and drive the underwater bubbles loop when the
  // camera is submerged (Iron Boots bottom-walk or Zora Armor underwater swim;
  // scaled by camera underwater depth ratio).
  const bool in_water =
      s_zm_water_in || (b->checkModeFlg(daPy_lk_c::ModeFlg_SWIM) &&
                        !b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100));
  a->mZ2Link.setInWater(in_water);
  if (in_water) {
    // TP's audio manager through its exported pointer (JASGlobalInstance
    // singletons aren't shared with mods)
    ::Z2AudioMgr* audio = ::Z2AudioMgr::getInterface();
    const f32 ratio =
        audio != nullptr
            ? static_cast<::Z2StatusMgr*>(audio)->getCameraInWaterDepthRatio()
            : 0.0f;
    if (ratio > 0.0f) {
      a->current.pos = b->current.pos;
      const u32 map_info = (b->mAcch.ChkGroundHit() &&
                            ::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_gnd))
                               ? ::dKy_pol_sound_get(&b->mAcch.m_gnd)
                               : 0;
      ZmZ2LinkFrameworkOnce(a, map_info);
      if (::JAISoundHandle* h = a->mZ2Link.startLinkSoundLevel(
              ::Z2SE_AL_UNDERWATER_BUBBLE, 0, -1);
          h != nullptr && *h) {
        (*h)->getAuxiliary().moveVolume(ratio, 0);
      }
    }
  }
}

// TP's lava (Goron Mines): water polygons whose material is lava (GetPolyAtt0
// 6) or which carry the void flag (dKy_pol_argument 0x80). WW knows only water
// and swam in it (user: lava doesn't work); TP Link burns and is put back on
// land (daAlink checkSwimAction... procCoLavaReturn / startRestartRoom): handed
// to TP's code, which does that, and he comes back after (as a void out)
void ZmLavaCheck(daPy_lk_c* b) {
  if (!b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK80) ||
      !::dComIfG_Bgsp().ChkPolySafe(b->mAcch.m_wtr)) {
    return;
  }
  // the surface below his feet: not in it yet
  if (b->mWaterY < b->current.pos.y - 1.0f) {
    return;
  }
  const int att0 = ::dComIfG_Bgsp().GetPolyAtt0(b->mAcch.m_wtr);
  const bool void_flag = (::dKy_pol_argument_get(&b->mAcch.m_wtr) & 0x80) != 0;
  if (att0 != 6 && !void_flag) {
    return;
  }
  // TP's void water needs him under the surface (checkWaterPolygonUnder: pos.y
  // < mWaterY): Snowpeak's frozen floors are void water with ice level with it
  // (room 3) - standing on them voided him out
  if (att0 != 6 && !(b->current.pos.y < b->mWaterY - 1.0f)) {
    return;
  }
  ::zm::Dev("lava: into it (material {}, void {}) - TP's lava", att0,
            static_cast<int>(void_flag));
  if (att0 == 6) {
    if (::daAlink_c* a = ::daAlink_getAlinkActorClass()) {
      a->current.pos = a->old.pos = a->field_0x3834 = b->current.pos;
      a->shape_angle.y = a->current.angle.y = b->shape_angle.y;
      a->mWaterY = b->mWaterY;
      if (a->procCoLavaReturnInit(FALSE)) {
        return;
      }
    }
  }
  ::zm::WwRequestHandoff(att0 == 6 ? "lava" : "void out");
}

// TP's death when out of air (daAlink_c::checkDeadHP: meter shown and empty) -
// tp_player_hooks.cc hands off
bool ZmOutOfAir() {
  return ::dComIfGp_getOxygenShowFlag() && ::dComIfGp_getNowOxygen() == 0 &&
         ::dComIfGp_getOxygen() == 0;
}

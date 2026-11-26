// TP's electric damage as WW Link (ENDFIX 2026-11-24): TP's rules and timing,
// WW's shock (procElecDamage: its DAMBIRI pose, thunder particles, sound,
// voice). Included in player_unit.cc after the player code, inside namespace
// ww.
//
// TP (d_a_alink_damage.inc): a blow of dCcD_MTRL_ELECTRIC (Temple of Time's
// gate, Bari, Puppet Zelda's ball, :743) or a sword swing that meets an
// electrified target (Tg Spl 1, :613, damage 2) -> procCoElecDamageInit
// (:1670): a compulsory event (hind 0xFFEF, the attacker runs on in it), held
// 45 frames, the camera stopped (unless locked on); then (procCoElecDamage,
// :1750) thrown along the blow if he is in the air or the blow's class is large
// / huge, else he stands (or swims) again. WW reads the attack class 11 for it,
// which no TP blow has (TP's 11 is a guard break), so he was only knocked back.
// TP actors that ask checkElecDamage: roll_rules.inc (his TP proc).
namespace {
bool s_elec_cam = false;    // the camera stopped by it
bool s_elec_large = false;  // TP's large / huge attack class: thrown
bool s_elec_sword = false;  // his own blow on an electrified target
// swimming under the surface (the Zora Armor, rising)
bool s_elec_under = false;
f32 s_elec_y = 0.0f;             // ... his place's height before it
u32 s_elec_end_at = 0xFFFF0000;  // frame it ended (its event may run one more)
bool s_elec_on = false;  // it runs: its event and camera stop are his to end
bool s_elec_thrown = false;  // thrown by it, until he is up again
// cut short: frames its event is still ended in (it may only start in the next
// one)
int s_elec_release = 0;
fpc_ProcID s_elec_owner = fpcM_ERROR_PROCESS_ID_e;  // the daAlink it runs for

// the event that runs is the shock's: compulsory, in Link's name
bool ZmElecEventRuns() {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && ::dComIfGp_event_runCheck() &&
         ::dComIfGp_getEvent()->getMode() == ::dEvt_mode_COMPULSORY_e &&
         ::dComIfGp_getEvent()->getPt1() == static_cast<fopAc_ac_c*>(a);
}

// ended, it counts as running for a frame more, its mode back to none
// (dEvt_control_c endProc)
bool ZmElecEventEnds() {
  return static_cast<u32>(g_Counter.mTimer) - s_elec_end_at <= 2 &&
         ::dComIfGp_event_runCheck() &&
         (ZmElecEventRuns() ||
          ::dComIfGp_getEvent()->getMode() == ::dEvt_mode_WAIT_e);
}
constexpr s16 kElecHold = 0x2D;  // TP procCoElecDamageInit: mProcVar0
}  // namespace

bool ZmTpElecHit(::dCcD_GObjInf* g) {
  return g != nullptr && g->GetAtMtrl() == ::dCcD_MTRL_ELECTRIC;
}

// its event, as TP orders it (port rule)
bool ZmElecEvent(daPy_lk_c* b) {
  return ::dComIfGp_event_compulsory(::zm::WwTpActor(b), nullptr, 0xFFEF) != 0;
}

// procElecDamage_init, swimming (port rule): WW takes him for leaving the water
// (swimOutAfter), his next swim wait then snaps him to the surface; under it he
// swims on where he was (TP: procSwimWaitInit there). His place swimming is ~98
// over his feet: WW's change to a standing pose moves it down (posMove, m34C2
// 10), back up with the swim
void ZmElecSwim(daPy_lk_c* b) {
  s_elec_under = !b->checkNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
  s_elec_y = b->current.pos.y;
}

// procElecDamage_init (port rule): the time held; TP's camera, attacker and
// class
s16 ZmElecStart(daPy_lk_c* b, bool sword) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  s_elec_sword = sword;
  s_elec_large = false;
  if (!sword && b->mCyl.ChkTgHit() && a != nullptr) {
    ::dCcD_GObjInf* g = b->mCyl.GetTgHitGObj();
    // (TP's own class number)
    const int spl = g != nullptr ? static_cast<int>(g->GetAtSpl())
                                 : static_cast<int>(b->mStts.GetAtSpl());
    s_elec_large = a->checkLargeAttack(spl) || a->checkHugeAttack(spl);
    if (fopAc_ac_c* by = b->mCyl.GetTgHitAc()) {
      by->actor_status |= ::fopAcStts_STAFF_EXTRA_e;
    }
  }
  s_elec_cam = a != nullptr &&
               !::dComIfGp_checkCameraAttentionStatus(a->field_0x317c, 2) &&
               !::dComIfGp_checkCameraAttentionStatus(a->field_0x317c, 0x20);
  if (s_elec_cam) {
    ::dCam_getBody()->Stop();
  }
  s_elec_on = true;
  s_elec_thrown = false;
  s_elec_release = 0;
  s_elec_owner = a != nullptr ? fopAcM_GetID(a) : fpcM_ERROR_PROCESS_ID_e;
  // (WW's shock line 44 has no sound known: the one TP Link's shock voice plays
  // as, tp_link_voices.cc)
  b->voiceStart(2);
  ::zm::Dev("elec: shocked{} ({}, {}) at ({:.0f}, {:.0f}, {:.0f})",
            sword ? " by his own blow" : "", s_elec_large ? "large" : "small",
            b->mAcch.ChkGroundHit() ? "ground" : "air / water",
            b->current.pos.x, b->current.pos.y, b->current.pos.z);
  return kElecHold;
}

// its end (port rule): 0 thrown, 1 he stands again, 2 he swims again (done
// here)
int ZmElecEnd(daPy_lk_c* b) {
  if (ZmElecEventRuns()) {
    ::dComIfGp_event_reset();
  }
  if (s_elec_cam) {
    ::dCam_getBody()->Start();
  }
  s_elec_cam = false;
  s_elec_on = false;
  s_elec_end_at = static_cast<u32>(g_Counter.mTimer);
  // (TP: no blow's direction - back from where he faces)
  if (s_elec_sword) {
    b->mProcVar3.m34D6 = 0;
  }
  const bool swim = b->mProcVar2.m34D4 != 0;
  const bool thrown =
      s_elec_large || b->checkModeFlg(daPy_lk_c::ModeFlg_MIDAIR);
  ::zm::Dev("elec: over - {}", thrown ? "thrown" : swim ? "swims" : "stands");
  s_elec_thrown = thrown;
  if (thrown) {
    return 0;
  }
  if (swim && s_elec_under) {
    b->offNoResetFlg0(daPy_lk_c::daPyFlg0_UNK100);
    b->current.pos.y = s_elec_y;
  }
  // (WW's swim time, cleared by swimOutAfter: at 0 he drowns)
  if (swim) {
    dComIfGp_setItemTimeCount(900);
  }
  if (swim && b->procSwimWait_init(0)) {
    return 2;
  }
  return 1;
}

// the shock's event is his (tp_player_hooks.cc handoff: WwBodyOwnEvent), to the
// frames it ends in - not another event that came first (TP runs that one, the
// watch below lets the shock go)
bool ZmElecOwnEvent(const daPy_lk_c* b) {
  return (b->mCurProc == daPy_lk_c::daPyProc_ELEC_DAMAGE_e &&
          ZmElecEventRuns()) ||
         ZmElecEventEnds();
}

// Dying of it (tp_player_hooks.cc handoff "dead"): TP's checkDeadAction waits
// for the event's end (checkEventRun) and for the throw to be over (not in
// PROC_LARGE_DAMAGE / _WALL, nor on the ground of it: TP Link dies once its
// get-up ends). Handed to TP in the middle of it the event had no one left to
// end it: the game stood still.
bool ZmElecHoldsDeath(const daPy_lk_c* b) {
  if (b->mCurProc == daPy_lk_c::daPyProc_ELEC_DAMAGE_e) {
    return true;
  }
  if (ZmElecEventEnds()) {
    return true;
  }
  return s_elec_thrown &&
         (b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_e ||
          b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_UP_e ||
          b->mCurProc == daPy_lk_c::daPyProc_LARGE_DAMAGE_WALL_e);
}

// Every frame of TP Link's execute, once it is known who runs him
// (tp_player_hooks.cc): however the shock was cut short (TP took him over,
// another proc, no body, a new scene's Link), its event ends and the camera
// goes on
void ZmElecWatch(::daAlink_c* a, daPy_lk_c* b, bool ww_ran) {
  if (s_elec_thrown &&
      (b == nullptr ||
       (b->mCurProc != daPy_lk_c::daPyProc_ELEC_DAMAGE_e &&
        b->mCurProc != daPy_lk_c::daPyProc_LARGE_DAMAGE_e &&
        b->mCurProc != daPy_lk_c::daPyProc_LARGE_DAMAGE_UP_e &&
        b->mCurProc != daPy_lk_c::daPyProc_LARGE_DAMAGE_WALL_e))) {
    s_elec_thrown = false;
  }
  // TP's fairy comes as soon as the event is over, in the throw
  // (checkDeadAction's else branch)
  if (s_elec_thrown && ww_ran && ::dComIfGs_getLife() == 0 &&
      !::dComIfGp_event_runCheck() &&
      ::dComIfGs_checkBottle(::dItemNo_FAIRY_e)) {
    a->makeFairy(&b->current.pos, 0);
    ::dComIfGs_setBottleItemIn(::dItemNo_FAIRY_e, ::dItemNo_EMPTY_BOTTLE_e);
    ::zm::Dev("elec: TP's fairy");
  }
  if (s_elec_on && !(ww_ran && b != nullptr &&
                     b->mCurProc == daPy_lk_c::daPyProc_ELEC_DAMAGE_e &&
                     fopAcM_GetID(a) == s_elec_owner)) {
    s_elec_on = false;
    // (a new scene's Link: its event control and camera are new)
    const bool same = fopAcM_GetID(a) == s_elec_owner;
    if (same && s_elec_cam) {
      ::dCam_getBody()->Start();
    }
    s_elec_cam = false;
    s_elec_release = same ? 3 : 0;
    // (his body still in it when he is back: over, no throw)
    if (b != nullptr && b->mCurProc == daPy_lk_c::daPyProc_ELEC_DAMAGE_e) {
      b->mProcVar0.m34D0 = 0;
      s_elec_large = false;
    }
    ::zm::Dev("elec: cut short (proc {}, WW ran {}, same Link {})",
              b != nullptr ? static_cast<int>(b->mCurProc) : -1,
              static_cast<int>(ww_ran), static_cast<int>(same));
  }
  if (s_elec_release > 0) {
    --s_elec_release;
    if (ZmElecEventRuns()) {
      s_elec_release = 0;
      s_elec_end_at = static_cast<u32>(g_Counter.mTimer);
      ::dComIfGp_event_reset();
      ::zm::Dev("elec: its event ended");
    }
  }
}

// TP's Magic Armor on WW Link (user 2026-10-17: TP's logic; his look is the red
// tunic, ww_clothes.inc). TP Link (d_a_alink.cpp, d_a_alink_damage.inc),
// Dusklight's "Magic Armor" setting (armorRupeeDrain):
// - damage goes through daAlink_c::setDamagePoint: Dusklight's damage
//   multiplier / instant death, then checkMagicArmorNoDamage -> rupees (damage
//   * 10) instead of hearts (INVINCIBLE: none), DOUBLE_DEFENSE halves heart
//   damage. WW Link's own damage went straight to the hearts and skipped all of
//   it.
// - NORMAL: one rupee every 10 frames while he wears it outside events
//   (execute: field_0x2fc3); with none left it is heavy (checkMagicArmorHeavy:
//   TP's heavy walk, sinks in water) and hurts hearts again; it turns off /
//   back on with Z2SE_AL_M_ARMER_TURNOFF / _RECOVER (setMagicArmorBrk: its glow
//   - the WW red tunic has none)
// TP Link's own execute doesn't run while WW Link plays, so the drain runs
// here. Included in player_tu.cpp, inside namespace ww.

namespace {
int s_armor_drain_wait = 0;  // TP field_0x2fc3
// TP field_0x2fd7: the armor powered (1) / out of rupees (0), -1 unknown
int s_armor_on = -1;

// Dusklight's setting is NORMAL (rupees drain): TP's own checkMagicArmorHeavy
// says so with no rupees - asked with the count at 0 for a moment (the
// setting's header is not in the mod's reach)
bool ZmArmorRupeeMode(const ::daAlink_c* a) {
  const u16 rupees = ::dComIfGs_getRupee();
  ::dComIfGs_setRupee(0);
  const bool normal = a->checkMagicArmorHeavy();
  ::dComIfGs_setRupee(rupees);
  return normal;
}
}  // namespace

// WW HD's Magic Armor glow while TP's armor protects him (user): WW's red aura
// and shell (setAuraEffect, its magic armour = dragon shield look) without WW's
// magic drain or its damage block - TP's checkMagicArmorNoDamage (worn, rupees
// left in NORMAL; Dusklight's other modes as TP decides)
bool zm_magic_armor_glow() {
  // dev: always (look checks)
  static const bool kDevArmorGlowOn =
      std::getenv("ZM_DEV_ARMORGLOW") != nullptr;
  if (kDevArmorGlowOn) {
    return true;
  }
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && a->checkMagicArmorNoDamage();
}

// TP's checkMagicArmorHeavy: worn with no rupees left (NORMAL mode)
bool zm_magic_armor_heavy() {
  const ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  return a != nullptr && a->checkMagicArmorHeavy();
}

// the damage being dealt is TP's freezing ice (ww_freezefire.inc)
bool g_zm_ice_damage = false;

// setDamagePoint (port rule): damage through TP Link's setDamagePoint (TP's
// multipliers and Magic Armor). TP's i_checkZoraMag (the Zora Armor's weakness,
// x10 in damageMagnification): fire / ice blows (procDamage: at_mtrl FIRE or
// ICE), freezing ice (checkPolyDamage 0x80) and the frozen struggle
void zm_damage_point(daPy_lk_c* b, f32 amount) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (amount < 0.0f && a != nullptr) {
    const bool tg_hit = b->mCyl.ChkTgHit();
    const bool zora_mag = g_zm_ice_damage ||
                          b->mCurProc == daPy_lk_c::daPyProc_ZM_FREEZE_e ||
                          (tg_hit && (zm_tp_ice_hit(b->mCyl.GetTgHitGObj()) ||
                                      zm_tp_fire_hit(b->mCyl.GetTgHitGObj())));
    a->setDamagePoint(static_cast<int>(std::ceil(-amount)),
                      zora_mag ? TRUE : FALSE, FALSE, 0);
    return;
  }
  ::dComIfGp_setItemLifeCount(amount, 0);
}

// Each frame he plays (ww_body.inc): TP execute's Magic Armor block
void ZmMagicArmorFrame(daPy_lk_c* b) {
  ::daAlink_c* a = ::daAlink_getAlinkActorClass();
  if (a == nullptr || !a->checkMagicArmorWearAbility() ||
      !ZmArmorRupeeMode(a)) {
    s_armor_on = -1;
    return;
  }
  if (a->checkMagicArmorNoDamage() && !::dComIfGp_event_runCheck()) {
    if (s_armor_drain_wait == 0) {
      s_armor_drain_wait = 10;
      ::dComIfGp_setItemRupeeCount(-1);
    } else {
      --s_armor_drain_wait;
    }
  }
  const int on = ::dComIfGs_getRupee() != 0 ? 1 : 0;
  if (s_armor_on >= 0 && on != s_armor_on) {
    ::mDoAud_seStart(on ? ::Z2SE_AL_M_ARMER_RECOVER : ::Z2SE_AL_M_ARMER_TURNOFF,
                     nullptr, 0, 0);
    ::zm::Dev("magic armor: {}",
              on ? "back on (rupees)" : "out of rupees - heavy");
  }
  s_armor_on = on;
}

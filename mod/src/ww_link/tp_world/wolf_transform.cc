// TP's transformation for WW Link (wolf_transform.inc): Dusklight's Quick
// Transform (R+Y: dusk/game_combos.cpp -> daAlink_c::handleQuickTransform,
// d_a_alink_dusk.cpp) checks TP Link's state - his mode flags, ground, Z button
// - which TP's execute keeps and which is stale while WW Link plays. While he
// plays, TP's own function runs on TP Link with his state mirrored
// (ww::ZmWolfQuick); otherwise (TP runs Link: the wolf) it runs as it is.

#include "mod.h"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "dusk/settings.h"

DEFINE_HOOK(&daAlink_c::handleQuickTransform, AlinkQuickTransform);
// Dusklight's settings (not exported to mods: its address from the symbol
// manifest)
DEFINE_HOOK_SYMBOL("dusk::getSettings", dusk::UserSettings&(), DuskGetSettings);
#include "tp_player_hooks.h"
#include "ww_link/player_unit.h"
#include "ww_link/tp_side_modules.h"

namespace ww {
class daPy_lk_c;
}  // namespace ww

namespace zm {

namespace {
// WW Link ran Link last frame (the combos run before Link's execute)
bool s_ww_ran = false;

// TP's own handleQuickTransform, handed to ZmWolfQuick.
void OrigQuick(daAlink_c* a) { AlinkQuickTransform::g_orig(a); }

// Replaces daAlink_c::handleQuickTransform: TP's own function, with WW Link's
// state mirrored when he ran last frame.
void OnQuickTransform(ModContext*, void* args, void*, void*) {
  daAlink_c* a = mods::arg<daAlink_c*>(args, 0);
  ww::daPy_lk_c* b = WwBody();
  if (s_ww_ran && b != nullptr) {
    ww::ZmWolfQuick(a, b, OrigQuick);
  } else {
    AlinkQuickTransform::g_orig(a);
  }
}
}  // namespace

// Dusklight's Quick Transform setting (R+Y) is on (was for his carry R; since
// TP's carry controls R does nothing while he carries - grab_and_lift.inc
// ZmCarryNextAction - kept for lab checks)
bool WwQuickTransformOn() {
  using Fn = dusk::UserSettings& (*)();
  static Fn s_fn = reinterpret_cast<Fn>(DuskGetSettings::resolved_target());
  return s_fn != nullptr && s_fn().game.enableQuickTransform.getValue();
}

// Dusklight's Fast Iron Boots setting (TP setStickData: no heavy stick factor -
// iron_boots_underwater.inc)
bool WwFastIronBootsOn() {
  using Fn = dusk::UserSettings& (*)();
  static Fn s_fn = reinterpret_cast<Fn>(DuskGetSettings::resolved_target());
  return s_fn != nullptr && s_fn().game.enableFastIronBoots.getValue();
}

// After each of Link's frames (tp_player_hooks.cc): who ran him, and TP's
// forced change on his frames
void WwWolfFrame(daAlink_c* a) {
  s_ww_ran = WwLinkActive();
  if (s_ww_ran && WwBody() != nullptr) {
    ww::ZmWolfAfterWw(a, WwBody());
  }
}

ModResult InstallWolfHooks(ModError* error) {
  if (mods::hook::replace<AlinkQuickTransform>(OnQuickTransform) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::handleQuickTransform");
  }
  return MOD_OK;
}
}  // namespace zm

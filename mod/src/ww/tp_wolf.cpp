// TP's transformation for WW Link (ww_wolf.inc): Dusklight's Quick Transform
// (R+Y: dusk/game_combos.cpp -> daAlink_c::handleQuickTransform,
// d_a_alink_dusk.cpp) checks TP Link's state - his mode flags, ground, Z button
// - which TP's execute keeps and which is stale while WW Link plays. While he
// plays, TP's own function runs on TP Link with his state mirrored
// (ww::zm_wolf_quick); otherwise (TP runs Link: the wolf) it runs as it is.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "dusk/settings.h"

DEFINE_HOOK(&daAlink_c::handleQuickTransform, AlinkQuickTransform);
// Dusklight's settings (not exported to mods: its address from the symbol
// manifest)
DEFINE_HOOK_SYMBOL("dusk::getSettings", dusk::UserSettings&(), DuskGetSettings);

namespace ww {
class daPy_lk_c;
// ww_wolf.inc
// Runs orig (TP's handleQuickTransform) on TP Link with WW Link's state
// mirrored.
void zm_wolf_quick(daAlink_c* a, daPy_lk_c* b, void (*orig)(daAlink_c*));
// After his frame: TP's forced change (the Palace of Twilight's mist).
void zm_wolf_after_ww(daAlink_c* a, daPy_lk_c* b);  // ww_wolf.inc
}  // namespace ww

namespace zm {
bool ww_link_shown();  // hooks.cpp
// WW Link's code ran Link this frame (hooks.cpp).
bool ww_link_active();
// WW Link's body; null while there is none.
ww::daPy_lk_c* ww_body();  // ww_body.inc

namespace {
// WW Link ran Link last frame (the combos run before Link's execute)
bool s_wwRan = false;

// TP's own handleQuickTransform, handed to zm_wolf_quick.
void orig_quick(daAlink_c* a) { AlinkQuickTransform::g_orig(a); }

// Replaces daAlink_c::handleQuickTransform: TP's own function, with WW Link's
// state mirrored when he ran last frame.
void on_quick_transform(ModContext*, void* args, void*, void*) {
  daAlink_c* a = mods::arg<daAlink_c*>(args, 0);
  ww::daPy_lk_c* b = ww_body();
  if (s_wwRan && b != nullptr) {
    ww::zm_wolf_quick(a, b, orig_quick);
  } else {
    AlinkQuickTransform::g_orig(a);
  }
}
}  // namespace

// Dusklight's Quick Transform setting (R+Y) is on (was for his carry R; since
// TP's carry controls R does nothing while he carries - ww_grab.inc
// zm_carry_next_action - kept for lab checks)
bool ww_quick_transform_on() {
  using Fn = dusk::UserSettings& (*)();
  static Fn s_fn = reinterpret_cast<Fn>(DuskGetSettings::resolved_target());
  return s_fn != nullptr && s_fn().game.enableQuickTransform.getValue();
}

// Dusklight's Fast Iron Boots setting (TP setStickData: no heavy stick factor -
// ww_bootswater.inc)
bool ww_fast_iron_boots_on() {
  using Fn = dusk::UserSettings& (*)();
  static Fn s_fn = reinterpret_cast<Fn>(DuskGetSettings::resolved_target());
  return s_fn != nullptr && s_fn().game.enableFastIronBoots.getValue();
}

// After each of Link's frames (hooks.cpp): who ran him, and TP's forced change
// on his frames
void ww_wolf_frame(daAlink_c* a) {
  s_wwRan = ww_link_active();
  if (s_wwRan && ww_body() != nullptr) {
    ww::zm_wolf_after_ww(a, ww_body());
  }
}

ModResult install_wolf_hooks(ModError* error) {
  if (mods::hook::replace<AlinkQuickTransform>(on_quick_transform) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::handleQuickTransform");
  }
  return MOD_OK;
}
}  // namespace zm

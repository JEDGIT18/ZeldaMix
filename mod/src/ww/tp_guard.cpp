// TP's actors ask Link whether he guards (daPy_py_c::checkPlayerGuard: Aeralfos
// d_a_b_gg.cpp:3861, Ook's boomerang d_a_e_mk_bo.cpp:61, Bulblins
// d_a_e_rd.cpp:1539, Keese, Lizalfos, ~17 actors). TP reads its own upper guard
// anime, which TP Link doesn't play while WW Link runs: the answer is WW's (his
// shield up, crouched behind it, knocked back on it).
#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK_SYMBOL("daAlink_c::checkPlayerGuard", BOOL(const daAlink_c*),
                   AlinkCheckPlayerGuard);
DEFINE_HOOK_SYMBOL("daAlink_c::checkEmptyBottleSwing", BOOL(const daAlink_c*),
                   AlinkCheckEmptyBottleSwing);

namespace ww {
bool zm_tp_player_guard();  // ww_tproll.inc
// ww_tproll.inc: whether WW Link swings the empty bottle now.
bool zm_tp_bottle_swing();
}  // namespace ww

namespace zm {
bool ww_link_active();  // hooks.cpp

namespace {
// Hook of daAlink_c::checkPlayerGuard: while WW Link is active the answer is
// WW Link's guard (see the file comment); TP's own otherwise.
void on_check_player_guard(ModContext*, void* args, void* retval, void*) {
  const daAlink_c* self = mods::arg<const daAlink_c*>(args, 0);
  const BOOL r = ww_link_active() ? static_cast<BOOL>(ww::zm_tp_player_guard())
                                  : AlinkCheckPlayerGuard::g_orig(self);
  if (retval) {
    *static_cast<BOOL*>(retval) = r;
  }
}

// (the empty bottle's swing, WW Link's: Puppet Zelda's ball goes back from it)
void on_check_bottle_swing(ModContext*, void* args, void* retval, void*) {
  const daAlink_c* self = mods::arg<const daAlink_c*>(args, 0);
  const BOOL r = ww_link_active() ? static_cast<BOOL>(ww::zm_tp_bottle_swing())
                                  : AlinkCheckEmptyBottleSwing::g_orig(self);
  if (retval) {
    *static_cast<BOOL*>(retval) = r;
  }
}
}  // namespace

// Hooks daAlink_c::checkPlayerGuard and checkEmptyBottleSwing (called once by
// install_hooks, hooks.cpp).
ModResult install_guard_hooks(ModError* error) {
  if (mods::hook::replace<AlinkCheckPlayerGuard>(on_check_player_guard) !=
      MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::checkPlayerGuard");
  }
  if (mods::hook::replace<AlinkCheckEmptyBottleSwing>(on_check_bottle_swing) !=
      MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::checkEmptyBottleSwing");
  }
  return MOD_OK;
}
}  // namespace zm

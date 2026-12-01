// TP's actors ask Link whether he guards (daPy_py_c::checkPlayerGuard: Aeralfos
// d_a_b_gg.cpp:3861, Ook's boomerang d_a_e_mk_bo.cpp:61, Bulblins
// d_a_e_rd.cpp:1539, Keese, Lizalfos, ~17 actors). TP reads its own upper guard
// anime, which TP Link doesn't play while WW Link runs: the answer is WW's (his
// shield up, crouched behind it, knocked back on it).
#include "mod.h"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK_SYMBOL("daAlink_c::checkPlayerGuard", BOOL(const daAlink_c*),
                   AlinkCheckPlayerGuard);
DEFINE_HOOK_SYMBOL("daAlink_c::checkEmptyBottleSwing", BOOL(const daAlink_c*),
                   AlinkCheckEmptyBottleSwing);
#include "tp_player_hooks.h"
#include "ww_link/player_unit.h"
#include "ww_link/tp_side_modules.h"

namespace zm {

namespace {
// Hook of daAlink_c::checkPlayerGuard: while WW Link is active the answer is
// WW Link's guard (see the file comment); TP's own otherwise.
void OnCheckPlayerGuard(ModContext*, void* args, void* retval, void*) {
  const daAlink_c* self = mods::arg<const daAlink_c*>(args, 0);
  const BOOL r = WwLinkActive() ? static_cast<BOOL>(ww::ZmTpPlayerGuard())
                                : AlinkCheckPlayerGuard::g_orig(self);
  if (retval) {
    *static_cast<BOOL*>(retval) = r;
  }
}

// (the empty bottle's swing, WW Link's: Puppet Zelda's ball goes back from it)
void OnCheckBottleSwing(ModContext*, void* args, void* retval, void*) {
  const daAlink_c* self = mods::arg<const daAlink_c*>(args, 0);
  const BOOL r = WwLinkActive() ? static_cast<BOOL>(ww::ZmTpBottleSwing())
                                : AlinkCheckEmptyBottleSwing::g_orig(self);
  if (retval) {
    *static_cast<BOOL*>(retval) = r;
  }
}
}  // namespace

// Hooks daAlink_c::checkPlayerGuard and checkEmptyBottleSwing (called once by
// InstallHooks, tp_player_hooks.cc).
ModResult InstallGuardHooks(ModError* error) {
  if (mods::hook::replace<AlinkCheckPlayerGuard>(OnCheckPlayerGuard) !=
      MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::checkPlayerGuard");
  }
  if (mods::hook::replace<AlinkCheckEmptyBottleSwing>(OnCheckBottleSwing) !=
      MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::checkEmptyBottleSwing");
  }
  return MOD_OK;
}
}  // namespace zm

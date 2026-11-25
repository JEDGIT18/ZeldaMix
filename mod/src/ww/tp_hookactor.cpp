// TP's actors re-aim the Clawshot's hook point on them with
// daPy_py_c::setHookshotCarryOffset (the Peahat: 80 under its middle; City's
// pull switches: their pulled length; Argorok: its eye), which daAlink_c keeps
// only for TP's own Clawshot (d_a_alink_hook.inc:402: mHookTargetAcKeep /
// mCargoCarryAcKeep). While WW Link plays, the offset goes to his hookshot's
// flight or hang on that actor (ww_hookactor.inc).

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK_SYMBOL("daAlink_c::setHookshotCarryOffset",
                   bool(daAlink_c*, fpc_ProcID, const cXyz*),
                   AlinkSetHookshotCarryOffset);

namespace ww {
// ww_hookactor.inc
// Sets the hook point's offset on actor `id` when his hookshot flies to or
// hangs on it; false for any other actor.
bool zm_hook_actor_set_offset(fpc_ProcID id, const cXyz& off);
}  // namespace ww

namespace zm {
bool ww_link_active();  // hooks.cpp

namespace {
// Replaces daAlink_c::setHookshotCarryOffset: while WW Link plays, the offset
// goes to his hookshot; otherwise TP's own.
void on_set_hookshot_carry_offset(ModContext*, void* args, void* retval,
                                  void*) {
  daAlink_c* self = mods::arg<daAlink_c*>(args, 0);
  const fpc_ProcID id = mods::arg<fpc_ProcID>(args, 1);
  const cXyz* off = mods::arg<const cXyz*>(args, 2);
  bool r;
  if (ww_link_active() && off != nullptr) {
    r = ww::zm_hook_actor_set_offset(id, *off);
  } else {
    r = AlinkSetHookshotCarryOffset::g_orig(self, id, off);
  }
  if (retval) {
    *static_cast<bool*>(retval) = r;
  }
}
}  // namespace

ModResult install_hook_actor_hooks(ModError* error) {
  if (mods::hook::replace<AlinkSetHookshotCarryOffset>(
          on_set_hookshot_carry_offset) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::setHookshotCarryOffset");
  }
  return MOD_OK;
}
}  // namespace zm

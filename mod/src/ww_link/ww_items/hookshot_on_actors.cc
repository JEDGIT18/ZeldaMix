// TP's actors re-aim the Clawshot's hook point on them with
// daPy_py_c::setHookshotCarryOffset (the Peahat: 80 under its middle; City's
// pull switches: their pulled length; Argorok: its eye), which daAlink_c keeps
// only for TP's own Clawshot (d_a_alink_hook.inc:402: mHookTargetAcKeep /
// mCargoCarryAcKeep). While WW Link plays, the offset goes to his hookshot's
// flight or hang on that actor (hookshot_on_actors.inc).

#include "mod.h"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK_SYMBOL("daAlink_c::setHookshotCarryOffset",
                   bool(daAlink_c*, fpc_ProcID, const cXyz*),
                   AlinkSetHookshotCarryOffset);
#include "tp_player_hooks.h"
#include "ww_link/player_unit.h"
#include "ww_link/tp_side_modules.h"

namespace zm {

namespace {
// Replaces daAlink_c::setHookshotCarryOffset: while WW Link plays, the offset
// goes to his hookshot; otherwise TP's own.
void OnSetHookshotCarryOffset(ModContext*, void* args, void* retval, void*) {
  daAlink_c* self = mods::arg<daAlink_c*>(args, 0);
  const fpc_ProcID id = mods::arg<fpc_ProcID>(args, 1);
  const cXyz* off = mods::arg<const cXyz*>(args, 2);
  bool r;
  if (WwLinkActive() && off != nullptr) {
    r = ww::ZmHookActorSetOffset(id, *off);
  } else {
    r = AlinkSetHookshotCarryOffset::g_orig(self, id, off);
  }
  if (retval) {
    *static_cast<bool*>(retval) = r;
  }
}
}  // namespace

ModResult InstallHookActorHooks(ModError* error) {
  if (mods::hook::replace<AlinkSetHookshotCarryOffset>(
          OnSetHookshotCarryOffset) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::setHookshotCarryOffset");
  }
  return MOD_OK;
}
}  // namespace zm

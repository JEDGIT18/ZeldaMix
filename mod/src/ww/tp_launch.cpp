// TP's Goron launch (daObj_GrA_c soldier, d_a_obj_gra2_soldier.inc: Death
// Mountain's and Kakariko's Gorons that throw Link up a ledge): the Goron calls
// daPy_py_c::setRollJump(speedH, speedV, angle) on TP Link
// (daAlink_c::setRollJump: stores them + ERFLG0_UNK_100, which TP Link's
// checkNextAction turns into procRollJumpInit when he stands). TP Link's code
// doesn't run while WW Link plays: he launches himself (ww_cannon.inc
// procZmRollJump); otherwise TP's own code runs.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_obj_gra2.h"

#include <cstdlib>

DEFINE_HOOK_SYMBOL("daAlink_c::setRollJump", int(daAlink_c*, f32, f32, s16),
                   AlinkSetRollJump);
// lab only
DEFINE_HOOK_SYMBOL("daObj_GrA_c::Execute", int(daObj_GrA_c*, Mtx**),
                   GraExecuteDev);

namespace ww {
// Queues TP's roll jump for WW Link (procZmRollJump).
void zm_roll_jump_request(f32 h, f32 v, s16 angle);  // ww_cannon.inc
}  // namespace ww

namespace zm {
bool ww_link_active();  // hooks.cpp

namespace {
// Replaces daAlink_c::setRollJump: TP's own runs first; while WW Link plays,
// its flag is cleared again and the launch goes to him.
void on_set_roll_jump(ModContext*, void* args, void* retval, void*) {
  daAlink_c* self = mods::arg<daAlink_c*>(args, 0);
  const f32 h = mods::arg<f32>(args, 1);
  const f32 v = mods::arg<f32>(args, 2);
  const s16 angle = mods::arg<s16>(args, 3);
  int r = AlinkSetRollJump::g_orig(self, h, v, angle);
  if (ww_link_active()) {
    // TP clears its end-reset flags at the end of its execute, which doesn't
    // run for WW Link: a stale ERFLG0_UNK_100 would launch TP Link at the next
    // hand-over
    self->mEndResetFlg0 &= ~static_cast<u32>(daPy_py_c::ERFLG0_UNK_100);
    ww::zm_roll_jump_request(h, v, angle);
  }
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}

// dev: ZM_DEV_GRASTONE=1 - a hostile trail Goron (mode 2) within 700 of Link
// curls up where it stands, by its own code (modeChangeCheck: what it does
// after a roll stops), so the launch can be tested on its own
void on_gra_execute_dev(ModContext*, void* args, void* retval, void*) {
  daObj_GrA_c* g = mods::arg<daObj_GrA_c*>(args, 0);
  int r = GraExecuteDev::g_orig(g, mods::arg<Mtx**>(args, 1));
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
  fopAc_ac_c* pl = daPy_getPlayerActorClass();
  if (pl != nullptr && g->mMode == 2 &&
      g->current.pos.abs(pl->current.pos) < 700.0f) {
    g->field_0x2030 = 0;
    g->speedF = 0.0f;
    if (g->modeChangeCheck()) {
      zm::dev("lab: Goron curled up at ({:.0f}, {:.0f}, {:.0f})",
              g->current.pos.x, g->current.pos.y, g->current.pos.z);
    }
  }
}
}  // namespace

// Installs the setRollJump hook, and the Goron lab hook only with
// ZM_DEV_GRASTONE set.
ModResult install_launch_hooks(ModError* error) {
  if (mods::hook::replace<AlinkSetRollJump>(on_set_roll_jump) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::setRollJump");
  }
  if (std::getenv("ZM_DEV_GRASTONE") != nullptr &&
      mods::hook::replace<GraExecuteDev>(on_gra_execute_dev) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daObj_GrA_c::Execute");
  }
  return MOD_OK;
}
}  // namespace zm

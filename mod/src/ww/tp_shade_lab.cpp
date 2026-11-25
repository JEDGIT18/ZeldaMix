// LAB ONLY (CS_SHADE cutscene previews): the Hero's Shade (daNpc_Kn_c, F_SP200
// room 0 layer 7; one Kn per lesson, param 1..7 = TP type 0..6, d_a_npc_kn.cpp
// getType / isDelete event bits 0x153..0x158).
//   ZM_DEV_KNTYPE=N  only lesson N's Shade (TP type 0-6) stays, whatever the
//                    save's event bits
//   ZM_DEV_KNEVT=N   that Shade orders nothing for ~7 s (Link free: the lab
//                    equips him), then his event N (l_evtList index: 7
//                    FIRST_SKILL_GET, 11 SECOND_, 14 THIRD_, 16 FOURTH_, 19
//                    FIFTH_, 21 SIXTH_, 24 SEVENTH_SKILL_GET)
// Nothing is installed without one of the two.
#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_npc_kn.h"
#include "d/d_com_inf_game.h"

#include <cstdlib>

DEFINE_HOOK_SYMBOL("daNpc_Kn_c::isDelete", BOOL(daNpc_Kn_c*), KnIsDelete);
DEFINE_HOOK_SYMBOL("daNpc_Kn_c::evtOrder", void(daNpc_Kn_c*), KnEvtOrder);

namespace zm {
namespace {
// Returns environment variable `name` as a number, or -1 when it is not set.
int env_int(const char* name) {
  const char* v = std::getenv(name);
  return v ? std::atoi(v) : -1;
}

// Hook of daNpc_Kn_c::isDelete (ZM_DEV_KNTYPE): keeps only the Shade of that
// TP type.
void on_kn_is_delete(ModContext*, void* args, void* retval, void*) {
  daNpc_Kn_c* kn = mods::arg<daNpc_Kn_c*>(args, 0);
  const BOOL r = kn->mType == env_int("ZM_DEV_KNTYPE") ? FALSE : TRUE;
  zm::dev("lab: Shade type {} {}", static_cast<int>(kn->mType),
          r ? "removed" : "kept");
  if (retval) {
    *static_cast<BOOL*>(retval) = r;
  }
}

// Hook of daNpc_Kn_c::evtOrder (ZM_DEV_KNEVT): makes the Shade order event N
// (see the file comment).
void on_kn_evt_order(ModContext*, void* args, void*, void*) {
  daNpc_Kn_c* kn = mods::arg<daNpc_Kn_c*>(args, 0);
  static const int s_evt = env_int("ZM_DEV_KNEVT");
  // his first 200 orders dropped: Link free first (the lab gives him sword and
  // shield then)
  static int s_calls = 0;
  if (s_evt > 0 && s_calls < 200) {
    ++s_calls;
    return;
  }
  // then his next 30 orders are that event (one is enough once nothing else
  // runs)
  static int s_tries = 0;
  if (s_evt > 0 && s_tries < 30) {
    if (s_tries++ == 0) {
      zm::dev("lab: Shade type {} orders event {}", static_cast<int>(kn->mType),
              s_evt);
    }
    kn->mEvtNo = static_cast<u16>(s_evt);
  }
  KnEvtOrder::g_orig(kn);
}
}  // namespace

// ww/tp_shade_lessons.cpp
ModResult install_shade_lesson_hooks(ModError* error);

// Installs the Hero's Shade lesson hooks, then each lab hook only when its
// switch is set; a lab hook that cannot be installed is only traced. Called
// once by install_hooks (hooks.cpp).
ModResult install_shade_lab_hooks(ModError* error) {
  if (ModResult r = install_shade_lesson_hooks(error); r != MOD_OK) {
    return r;
  }
  if (std::getenv("ZM_DEV_KNTYPE") != nullptr &&
      mods::hook::replace<KnIsDelete>(on_kn_is_delete) != MOD_OK) {
    zm::dev("lab: could not hook daNpc_Kn_c::isDelete");
  }
  if (std::getenv("ZM_DEV_KNEVT") != nullptr &&
      mods::hook::replace<KnEvtOrder>(on_kn_evt_order) != MOD_OK) {
    zm::dev("lab: could not hook daNpc_Kn_c::evtOrder");
  }
  return MOD_OK;
}
}  // namespace zm

// TP's Fishing Rod held by WW Link (ww_rod.inc): TP's rod actor places itself
// on TP Link's item joints (d_a_mg_rod.cpp rod_control: getRightItemMatrix;
// uki_ready: getLeftItemMatrix), which come from TP Link's model - not animated
// while WW Link plays (TP's execute doesn't run), so the rod hung where TP Link
// last stood. While he holds the rod, TP's item joints are his hands.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_mg_rod.h"

DEFINE_HOOK_SYMBOL("daAlink_c::getRightItemMatrix", MtxP(daAlink_c*),
                   AlinkGetRightItemMatrix);
DEFINE_HOOK_SYMBOL("daAlink_c::getLeftItemMatrix", MtxP(daAlink_c*),
                   AlinkGetLeftItemMatrix);

namespace zm {
// hooks.cpp (exact current-frame visibility: playing or event puppet)
bool ww_link_shown_now();
// ww_body.inc: his hand while he holds TP's rod
bool ww_rod_item_mtx(bool right, Mtx out);
// ww_body.inc: his hand while TP's hawk perches on it
bool ww_hawk_hand_mtx(Mtx out);

namespace {
// His hands' matrices, handed to TP in place of its item joints.
Mtx s_right, s_left;

// Returns whether TP Link's held item is TP's rod of kind MG_ROD_KIND_UKI.
bool is_uki_rod(daAlink_c* link) {
  fopAc_ac_c* a = link->mItemAcKeep.getActor();
  return a != nullptr && fopAcM_GetName(a) == fpcNm_MG_ROD_e &&
         (reinterpret_cast<dmg_rod_class*>(a))->kind == MG_ROD_KIND_UKI;
}

// dev: the rod's action as it changes, whoever plays (the rod asks for the
// right item joint every frame): 1 ready, 2 cast wait, 5 a fish on, 6 landing
// it
void trace_rod(daAlink_c* link) {
  static int s_last = -1;
  fopAc_ac_c* a = link->mItemAcKeep.getActor();
  if (a == nullptr || fopAcM_GetName(a) != fpcNm_MG_ROD_e) {
    return;
  }
  const int action = (reinterpret_cast<dmg_rod_class*>(a))->action;
  if (action != s_last) {
    zm::dev("rod action {} -> {}", s_last, action);
  }
  s_last = action;
}

// Hook of daAlink_c::getRightItemMatrix: his right hand while WW Link is shown
// holding the rod; TP's joint otherwise.
void on_get_right(ModContext*, void* args, void* retval, void*) {
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  trace_rod(link);
  MtxP m = (ww_link_shown_now() && is_uki_rod(link) &&
            ww_rod_item_mtx(true, s_right))
               ? s_right
               : AlinkGetRightItemMatrix::g_orig(link);
  if (retval) {
    *static_cast<MtxP*>(retval) = m;
  }
}

// Hook of daAlink_c::getLeftItemMatrix: his left hand while WW Link is shown
// holding the rod, or while TP's hawk perches on it; TP's joint otherwise.
void on_get_left(ModContext*, void* args, void* retval, void*) {
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  MtxP m = ((ww_link_shown_now() && is_uki_rod(link) &&
             ww_rod_item_mtx(false, s_left)) ||
            ww_hawk_hand_mtx(s_left))
               ? s_left
               : AlinkGetLeftItemMatrix::g_orig(link);
  if (retval) {
    *static_cast<MtxP*>(retval) = m;
  }
}
}  // namespace

// Hooks TP Link's item joint matrices (called once by install_hooks,
// hooks.cpp).
ModResult install_fishing_hooks(ModError* error) {
  if (mods::hook::replace<AlinkGetRightItemMatrix>(on_get_right) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::getRightItemMatrix");
  }
  if (mods::hook::replace<AlinkGetLeftItemMatrix>(on_get_left) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::getLeftItemMatrix");
  }
  return MOD_OK;
}

}  // namespace zm

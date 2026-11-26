// TP's Fishing Rod held by WW Link (fishing_rod.inc): TP's rod actor places
// itself on TP Link's item joints (d_a_mg_rod.cpp rod_control:
// getRightItemMatrix; uki_ready: getLeftItemMatrix), which come from TP Link's
// model - not animated while WW Link plays (TP's execute doesn't run), so the
// rod hung where TP Link last stood. While he holds the rod, TP's item joints
// are his hands.

#include "mod.h"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_mg_rod.h"

DEFINE_HOOK_SYMBOL("daAlink_c::getRightItemMatrix", MtxP(daAlink_c*),
                   AlinkGetRightItemMatrix);
DEFINE_HOOK_SYMBOL("daAlink_c::getLeftItemMatrix", MtxP(daAlink_c*),
                   AlinkGetLeftItemMatrix);
#include "tp_player_hooks.h"
#include "ww_link/player_unit.h"
#include "ww_link/tp_side_modules.h"

namespace zm {

namespace {
// His hands' matrices, handed to TP in place of its item joints.
Mtx s_right, s_left;

// Returns whether TP Link's held item is TP's rod of kind MG_ROD_KIND_UKI.
bool IsUkiRod(daAlink_c* link) {
  fopAc_ac_c* a = link->mItemAcKeep.getActor();
  return a != nullptr && fopAcM_GetName(a) == fpcNm_MG_ROD_e &&
         (reinterpret_cast<dmg_rod_class*>(a))->kind == MG_ROD_KIND_UKI;
}

// dev: the rod's action as it changes, whoever plays (the rod asks for the
// right item joint every frame): 1 ready, 2 cast wait, 5 a fish on, 6 landing
// it
void TraceRod(daAlink_c* link) {
  static int s_last = -1;
  fopAc_ac_c* a = link->mItemAcKeep.getActor();
  if (a == nullptr || fopAcM_GetName(a) != fpcNm_MG_ROD_e) {
    return;
  }
  const int action = (reinterpret_cast<dmg_rod_class*>(a))->action;
  if (action != s_last) {
    zm::Dev("rod action {} -> {}", s_last, action);
  }
  s_last = action;
}

// Hook of daAlink_c::getRightItemMatrix: his right hand while WW Link is shown
// holding the rod; TP's joint otherwise.
void OnGetRight(ModContext*, void* args, void* retval, void*) {
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  TraceRod(link);
  MtxP m = (WwLinkShownNow() && IsUkiRod(link) && WwRodItemMtx(true, s_right))
               ? s_right
               : AlinkGetRightItemMatrix::g_orig(link);
  if (retval) {
    *static_cast<MtxP*>(retval) = m;
  }
}

// Hook of daAlink_c::getLeftItemMatrix: his left hand while WW Link is shown
// holding the rod, or while TP's hawk perches on it; TP's joint otherwise.
void OnGetLeft(ModContext*, void* args, void* retval, void*) {
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  MtxP m =
      ((WwLinkShownNow() && IsUkiRod(link) && WwRodItemMtx(false, s_left)) ||
       WwHawkHandMtx(s_left))
          ? s_left
          : AlinkGetLeftItemMatrix::g_orig(link);
  if (retval) {
    *static_cast<MtxP*>(retval) = m;
  }
}
}  // namespace

// Hooks TP Link's item joint matrices (called once by InstallHooks,
// tp_player_hooks.cc).
ModResult InstallFishingHooks(ModError* error) {
  if (mods::hook::replace<AlinkGetRightItemMatrix>(OnGetRight) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::getRightItemMatrix");
  }
  if (mods::hook::replace<AlinkGetLeftItemMatrix>(OnGetLeft) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::getLeftItemMatrix");
  }
  return MOD_OK;
}

}  // namespace zm

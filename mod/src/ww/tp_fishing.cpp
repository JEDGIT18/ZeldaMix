// TP's Fishing Rod held by WW Link (ww_rod.inc): TP's rod actor places itself on TP Link's item joints
// (d_a_mg_rod.cpp rod_control: getRightItemMatrix; uki_ready: getLeftItemMatrix), which come from TP
// Link's model - not animated while WW Link plays (TP's execute doesn't run), so the rod hung where TP
// Link last stood. While he holds the rod, TP's item joints are his hands.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK_SYMBOL("daAlink_c::getRightItemMatrix", MtxP(daAlink_c*), AlinkGetRightItemMatrix);
DEFINE_HOOK_SYMBOL("daAlink_c::getLeftItemMatrix", MtxP(daAlink_c*), AlinkGetLeftItemMatrix);

namespace zm {
bool ww_link_active();                     // hooks.cpp
bool ww_rod_item_mtx(bool right, Mtx out);  // ww_body.inc: his hand while he holds TP's rod

namespace {
Mtx s_right, s_left;

void on_get_right(ModContext*, void* args, void* retval, void*) {
    daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
    MtxP m = (ww_link_active() && ww_rod_item_mtx(true, s_right)) ? s_right : AlinkGetRightItemMatrix::g_orig(link);
    if (retval) *static_cast<MtxP*>(retval) = m;
}

void on_get_left(ModContext*, void* args, void* retval, void*) {
    daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
    MtxP m = (ww_link_active() && ww_rod_item_mtx(false, s_left)) ? s_left : AlinkGetLeftItemMatrix::g_orig(link);
    if (retval) *static_cast<MtxP*>(retval) = m;
}
}  // namespace

ModResult install_fishing_hooks(ModError* error) {
    if (mods::hook::replace<AlinkGetRightItemMatrix>(on_get_right) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daAlink_c::getRightItemMatrix");
    }
    if (mods::hook::replace<AlinkGetLeftItemMatrix>(on_get_left) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daAlink_c::getLeftItemMatrix");
    }
    return MOD_OK;
}

}  // namespace zm

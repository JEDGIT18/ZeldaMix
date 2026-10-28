// WW Link's arrows as TP's real arrow processes (sheets/items.json "bow"), as his boomerang runs in
// TP's Gale Boomerang (tp_boomerang.cpp): each arrow he nocks is created through TP (daArrow_c, the
// normal arrow), so TP's enemies, targets and switches see TP's arrow (by name, parameter 1 flying /
// 2 stuck, speed); while WW Link is active its execute and draw run WW's arrow
// (ww/compat/ww_actors.inc), whose colliders this process owns.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_arrow.h"

// The process methods (static, called through TP's method table)
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_arrow.cpp#daArrow_execute", int(daArrow_c*), ArrowExecute);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_arrow.cpp#daArrow_draw", int(daArrow_c*), ArrowDraw);

namespace ww {
bool zm_shell_execute(fopAc_ac_c* shell);  // ww_actors.inc: false = not one of his
bool zm_shell_draw(fopAc_ac_c* shell);
J3DModel* zm_horse_shot_hide(fopAc_ac_c* tp, cXyz* keepScale);  // ww_horse.inc: TP Link's own on Epona, drawn as his WW one
}  // namespace ww

namespace zm {

fopAc_ac_c* tp_arrow_create(const cXyz* pos, int roomNo) {
    return fopAcM_fastCreate(fpcNm_ARROW_e, 0, pos, roomNo, nullptr, nullptr, -1, nullptr, nullptr);  // normal arrow
}

void tp_arrow_delete(fopAc_ac_c* shell) { fopAcM_delete(shell); }

namespace {
void on_arrow_execute(ModContext*, void* args, void* retval, void*) {
    daArrow_c* a = mods::arg<daArrow_c*>(args, 0);
    int result = 1;
    if (!ww::zm_shell_execute(a)) result = ArrowExecute::g_orig(a);
    if (retval) *static_cast<int*>(retval) = result;
}

void on_arrow_draw(ModContext*, void* args, void* retval, void*) {
    daArrow_c* a = mods::arg<daArrow_c*>(args, 0);
    int result = 1;
    if (!ww::zm_shell_draw(a)) {
        cXyz keep;
        J3DModel* hidden = ww::zm_horse_shot_hide(a, &keep);
        result = ArrowDraw::g_orig(a);
        if (hidden) hidden->setBaseScale(keep);
    }
    if (retval) *static_cast<int*>(retval) = result;
}
}  // namespace

ModResult install_arrow_hooks(ModError* error) {
    if (mods::hook::replace<ArrowExecute>(on_arrow_execute) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daArrow_execute");
    }
    if (mods::hook::replace<ArrowDraw>(on_arrow_draw) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daArrow_draw");
    }
    return MOD_OK;
}

}  // namespace zm

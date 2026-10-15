// TP actors that put themselves in Link's hands (daAlink_c::setForceGrab): the Helmasaur helmet his
// hookshot pulls off (d_a_e_mm_mt.cpp e_mm_hookCheck), TP's hookshot bomb. TP's own setForceGrab
// marks the actor carried by TP Link's grab, whose code doesn't run while WW Link is active - the
// helmet then hung in the air where his hookshot let go of it. While he is active he catches it
// (ww_grab.inc); otherwise TP's own code runs.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"

DEFINE_HOOK_SYMBOL("daAlink_c::setForceGrab", BOOL(daAlink_c*, fopAc_ac_c*, BOOL, BOOL), AlinkSetForceGrab);

namespace zm {
bool ww_link_active();                                                   // hooks.cpp
bool ww_force_grab(fopAc_ac_c* actor, int ignoreEvent, int fromHookshot);  // ww_body.inc

namespace {
void on_set_force_grab(ModContext*, void* args, void* retval, void*) {
    daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
    fopAc_ac_c* actor = mods::arg<fopAc_ac_c*>(args, 1);
    const BOOL ignoreEvent = mods::arg<BOOL>(args, 2);
    const BOOL fromHookshot = mods::arg<BOOL>(args, 3);
    BOOL result;
    if (ww_link_active()) {
        result = ww_force_grab(actor, ignoreEvent, fromHookshot) ? TRUE : FALSE;
    } else {
        result = AlinkSetForceGrab::g_orig(link, actor, ignoreEvent, fromHookshot);
    }
    if (retval) *static_cast<BOOL*>(retval) = result;
}
}  // namespace

ModResult install_grab_hooks(ModError* error) {
    if (mods::hook::replace<AlinkSetForceGrab>(on_set_force_grab) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daAlink_c::setForceGrab");
    }
    return MOD_OK;
}

}  // namespace zm

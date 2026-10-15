// TP actors that put themselves in Link's hands (daAlink_c::setForceGrab): the Helmasaur helmet his
// hookshot pulls off (d_a_e_mm_mt.cpp e_mm_hookCheck), TP's hookshot bomb. TP's own setForceGrab
// marks the actor carried by TP Link's grab, whose code doesn't run while WW Link is active - the
// helmet then hung in the air where his hookshot let go of it. While he is active he catches it
// (ww_grab.inc); otherwise TP's own code runs.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_e_mm_mt.h"

DEFINE_HOOK_SYMBOL("daAlink_c::setForceGrab", BOOL(daAlink_c*, fopAc_ac_c*, BOOL, BOOL), AlinkSetForceGrab);

namespace zm {
bool ww_link_active();                                                   // hooks.cpp
bool ww_force_grab(fopAc_ac_c* actor, int ignoreEvent, int fromHookshot);  // ww_body.inc

namespace {
// The Helmasaur helmet turns itself upside down while it is carried (e_mm_mt_carry: its rotation
// eased toward his facing + 0x4000 (+0x8000 when it came the other way round), z flipped; the turn
// speed builds up from 0). TP Link's lift takes long enough to hide that in front of him; his WW lift
// is short, and the helmet swung around him over his head (user). Caught, it starts the way it ends up.
void settle_helmet(fopAc_ac_c* actor, const fopAc_ac_c* link) {
    if (fopAcM_GetName(actor) != fpcNm_E_MM_MT_e) return;
    e_mm_mt_class* helmet = (e_mm_mt_class*)actor;
    const s16 base = s16(link->shape_angle.y + 0x4000);
    const s16 delta = s16(helmet->m_rotation.y - base);
    const s16 carry = (delta > 0x4000 || delta < -0x4000) ? s16(-0x8000) : s16(0);
    helmet->m_rotation.y = s16(base + carry);
    helmet->m_rotation.z = s16(0x8000);
    // caught from its pulled-off update (e_mm_mt_hagare), which then copies its shape angles into
    // m_rotation (daE_MM_MT_Execute action 1): those too
    actor->shape_angle.y = helmet->m_rotation.y;
    actor->shape_angle.z = helmet->m_rotation.z;
    helmet->m_carryAngleSpeed = 0x2000;
}

void on_set_force_grab(ModContext*, void* args, void* retval, void*) {
    daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
    fopAc_ac_c* actor = mods::arg<fopAc_ac_c*>(args, 1);
    const BOOL ignoreEvent = mods::arg<BOOL>(args, 2);
    const BOOL fromHookshot = mods::arg<BOOL>(args, 3);
    BOOL result;
    if (ww_link_active()) {
        result = ww_force_grab(actor, ignoreEvent, fromHookshot) ? TRUE : FALSE;
        if (result) settle_helmet(actor, link);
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

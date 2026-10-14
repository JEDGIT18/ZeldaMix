// WW Link's boomerang as TP's real Gale Boomerang process (sheets/items.json "boomerang"). When his code
// takes the boomerang out, TP's daBoomerang_c is created through TP as TP Link does
// (daAlink_c::setItemActor), so it has a process id and the name TP's enemies, objects and collision
// look for (cc_at_check: boomerang hits are not Link's hits, so no hit stop). While WW Link is active its
// execute and draw run WW's boomerang (ww/compat/ww_actors.inc), whose colliders this process owns;
// TP's own boomerang code doesn't run on it.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_boomerang.h"

// The process methods (static, called through TP's method table: the members may be inlined into them)
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_boomerang.cpp#daBoomerang_Execute", int(daBoomerang_c*), BoomerangExecute);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_boomerang.cpp#daBoomerang_Draw", int(daBoomerang_c*), BoomerangDraw);

namespace ww {
bool zm_shell_execute(fopAc_ac_c* shell);  // ww_actors.inc: false = not his boomerang
bool zm_shell_draw(fopAc_ac_c* shell);
}  // namespace ww

namespace zm {

fopAc_ac_c* tp_boomerang_create(const cXyz* pos, int roomNo) {
    return fopAcM_fastCreate(fpcNm_BOOMERANG_e, 0, pos, roomNo, nullptr, nullptr, -1, nullptr, nullptr);
}

// Each frame after his boomerang ran: what TP reads of a Gale Boomerang follows WW's. Returns true when
// TP asked for it to go (onForceDelete: sumo, events).
bool tp_boomerang_sync(fopAc_ac_c* shell, u32 mode, bool returning) {
    daBoomerang_c* b = static_cast<daBoomerang_c*>(shell);
    fopAcM_SetParam(b, mode);  // 0 held, 1 thrown: the same in both games
    if (returning) b->onStateFlg0(daBoomerang_c::FLG0_1);
    else b->offStateFlg0(daBoomerang_c::FLG0_1);
    b->attention_info.position = b->current.pos;
    b->eyePos = b->current.pos;
    // TP Link keeps the thrown boomerang in mThrowBoomerangAcKeep (procBoomerangThrow); TP's actors
    // find it there (daPy_py_c::getThrowBoomerangActor)
    if (daAlink_c* link = daAlink_getAlinkActorClass()) {
        daPy_actorKeep_c* keep = link->getThrowBoomerangAcKeep();
        if (mode == 1) {
            if (keep->getActor() != shell) keep->setData(shell);
        } else if (keep->getActor() == shell) {
            keep->clearData();
        }
    }
    return b->checkForceDelete();
}

// His boomerang is gone: so is TP's process.
void tp_boomerang_delete(fopAc_ac_c* shell) {
    if (daAlink_c* link = daAlink_getAlinkActorClass()) {
        daPy_actorKeep_c* keep = link->getThrowBoomerangAcKeep();
        if (keep->getActor() == shell) keep->clearData();
    }
    fopAcM_delete(shell);
}

namespace {
void on_boomerang_execute(ModContext*, void* args, void* retval, void*) {
    daBoomerang_c* b = mods::arg<daBoomerang_c*>(args, 0);
    int result = 1;
    if (!ww::zm_shell_execute(b)) result = BoomerangExecute::g_orig(b);
    if (retval) *static_cast<int*>(retval) = result;
}

void on_boomerang_draw(ModContext*, void* args, void* retval, void*) {
    daBoomerang_c* b = mods::arg<daBoomerang_c*>(args, 0);
    int result = 1;
    if (!ww::zm_shell_draw(b)) result = BoomerangDraw::g_orig(b);
    if (retval) *static_cast<int*>(retval) = result;
}
}  // namespace

ModResult install_boomerang_hooks(ModError* error) {
    if (mods::hook::replace<BoomerangExecute>(on_boomerang_execute) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daBoomerang_Execute");
    }
    if (mods::hook::replace<BoomerangDraw>(on_boomerang_draw) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook daBoomerang_Draw");
    }
    return MOD_OK;
}

}  // namespace zm

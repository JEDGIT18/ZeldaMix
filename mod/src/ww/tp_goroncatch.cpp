// A caught Goron held over WW Link's hands (ww/compat/ww_goroncatch.inc zm_gc_hold): TP places it from
// TP Link's hands - the trail Goron in daObj_GrA_c::calcCatchPos (its crazy catch / throw, chasing the
// spot from where it was), Dangoro in its execute (glab: towards TP Link's item joints). Each frame TP's
// own placement runs from TP's own last place (kept here), and the Goron is then moved to where WW Link
// holds it; on its last held frame it is back where TP holds it, so TP's throw starts from TP's place.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_obj_gra2.h"
#include "d/actor/d_a_e_gob.h"

DEFINE_HOOK_SYMBOL("daObj_GrA_c::calcCatchPos", void(daObj_GrA_c*, f32, int), GraCalcCatchPos);
DEFINE_HOOK_SYMBOL("daObj_GrA_c::graThrowDemo", void(daObj_GrA_c*), GraThrowDemo);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_e_gob.cpp#daE_GOB_Execute", int(e_gob_class*), GobExecute);

namespace ww {
bool zm_gc_hold(fopAc_ac_c* t, const cXyz& tpPos, cXyz* out);  // ww_goroncatch.inc
}

namespace zm {
namespace {
fopAc_ac_c* s_heldBy = nullptr;  // the Goron moved off TP's place last frame
cXyz s_tpPos;                    // TP's own place for it

void on_gra_calc_catch_pos(ModContext*, void* args, void*, void*) {
    daObj_GrA_c* g = mods::arg<daObj_GrA_c*>(args, 0);
    if (s_heldBy == g) g->current.pos = s_tpPos;  // (TP chases its spot from its own last place)
    GraCalcCatchPos::g_orig(g, mods::arg<f32>(args, 1), mods::arg<int>(args, 2));
    cXyz held;
    if (ww::zm_gc_hold(g, g->current.pos, &held)) {
        s_tpPos = g->current.pos;
        s_heldBy = g;
        g->current.pos = held;
    } else if (s_heldBy == g) {
        s_heldBy = nullptr;
    }
}

// The thrown Goron's throw camera (graThrowDemo: centre on the Goron, eye behind Link along Link -> Goron)
// is TP's from TP's place: held over his head the Goron is right above Link, and that direction spun the
// camera round (user: "camera freaking out")
void on_gra_throw_demo(ModContext*, void* args, void*, void*) {
    daObj_GrA_c* g = mods::arg<daObj_GrA_c*>(args, 0);
    if (s_heldBy != g) {
        GraThrowDemo::g_orig(g);
        return;
    }
    const cXyz held = g->current.pos;
    g->current.pos = s_tpPos;
    GraThrowDemo::g_orig(g);
    g->current.pos = held;
}

// Dangoro: its whole execute places and draws it (model matrices from its position): TP's place before,
// moved after - its position and its model's matrices
int on_gob_execute(ModContext*, void* args, void* retval, void*) {
    e_gob_class* e = mods::arg<e_gob_class*>(args, 0);
    if (s_heldBy == e) e->current.pos = s_tpPos;
    const int r = GobExecute::g_orig(e);
    cXyz held;
    if (ww::zm_gc_hold(e, e->current.pos, &held)) {
        const cXyz d = held - e->current.pos;
        s_tpPos = e->current.pos;
        s_heldBy = e;
        e->current.pos = held;
        if (e->mpModelMorf != nullptr) {
            J3DModel* m = e->mpModelMorf->getModel();
            for (u16 i = 0; i < m->getModelData()->getJointNum(); i++) {
                MtxP j = m->getAnmMtx(i);
                j[0][3] += d.x;
                j[1][3] += d.y;
                j[2][3] += d.z;
            }
        }
    } else if (s_heldBy == e) {
        s_heldBy = nullptr;
    }
    if (retval) *static_cast<int*>(retval) = r;
    return r;
}
void on_gob_execute_hook(ModContext* c, void* args, void* retval, void* u) { on_gob_execute(c, args, retval, u); }
}  // namespace

ModResult install_goroncatch_hooks(ModError* error) {
    (void)error;
    // (optional: without them the Goron stays where TP Link holds it)
    if (mods::hook::replace<GraCalcCatchPos>(on_gra_calc_catch_pos) != MOD_OK) mods::log::warn("goron catch: no daObj_GrA_c::calcCatchPos hook");
    if (mods::hook::replace<GobExecute>(on_gob_execute_hook) != MOD_OK) mods::log::warn("goron catch: no daE_GOB_Execute hook");
    if (mods::hook::replace<GraThrowDemo>(on_gra_throw_demo) != MOD_OK) mods::log::warn("goron catch: no daObj_GrA_c::graThrowDemo hook");
    return MOD_OK;
}
}  // namespace zm

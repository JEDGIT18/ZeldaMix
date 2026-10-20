// A caught Goron drawn over WW Link's hands (ww/compat/ww_goroncatch.inc zm_gc_hold): TP places it at
// TP Link's hands - the trail Goron in daObj_GrA_c::calcCatchPos (drawn moved in its setMtx), Dangoro in its execute (glab) - and
// there it stays for everything else (its collision, TP's throw camera, the magnet arena's tilt); only
// its model is drawn where WW Link holds it, back on TP's place by the release, so TP's throw is TP's.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include <cstdlib>

#include "d/actor/d_a_obj_gra2.h"
#include "d/actor/d_a_e_gob.h"
#include "d/actor/d_a_cow.h"
#include "d/d_com_inf_game.h"
#include "f_op/f_op_camera_mng.h"

DEFINE_HOOK_SYMBOL("daObj_GrA_c::setMtx", void(daObj_GrA_c*, int), GraSetMtx);
DEFINE_HOOK_SYMBOL("daObj_GrA_c::graThrowDemo", void(daObj_GrA_c*), GraThrowDemo);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_e_gob.cpp#daE_GOB_Execute", int(e_gob_class*), GobExecute);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_cow.cpp#daCow_Execute", int(void*), CowExecute);

namespace ww {
bool zm_gc_hold(fopAc_ac_c* t, const cXyz& tpPos, cXyz* out);  // ww_goroncatch.inc
f32 zm_gc_hold_w(fopAc_ac_c* t);
s16 zm_gc_hold_turn(fopAc_ac_c* t);
}

namespace zm {
namespace {

void shift_model(J3DModel* m, const cXyz& d) {
    for (u16 i = 0; i < m->getModelData()->getJointNum(); i++) {
        MtxP j = m->getAnmMtx(i);
        j[0][3] += d.x;
        j[1][3] += d.y;
        j[2][3] += d.z;
    }
}

// The trail Goron stays where TP holds it - its position, collision, TP's throw camera (moved over his
// head, its collision pushed his body: he hopped round it, user); only its model is drawn over his
// hands: its base matrix moved in its own setMtx, before its joints are calculated from it (shifting
// the calculated joints at Draw did nothing - the frame interpolation draws from the execute's pose).
// Placed here, every frame it sets its matrix (TP's calcCatchPos hook missed the throw's frames).
void on_gra_set_mtx(ModContext*, void* args, void*, void*) {
    daObj_GrA_c* g = mods::arg<daObj_GrA_c*>(args, 0);
    cXyz held;
    if (g->mpModelMorf == nullptr || !ww::zm_gc_hold(g, g->current.pos, &held)) {
        GraSetMtx::g_orig(g, mods::arg<int>(args, 1));
        return;
    }
    // (setMtx builds the model's base from its position and calculates the joints at its end: run it
    // from the held place, then put its position - and its stone collision's matrix - back on TP's)
    const cXyz tp = g->current.pos;
    const cXyz d = held - tp;
    g->current.pos = held;
    GraSetMtx::g_orig(g, mods::arg<int>(args, 1));
    g->current.pos = tp;
    if (g->field_0x109c != 0) {  // (setMtx wrote its collision matrix this time)
        g->mBgMtx[0][3] -= d.x;
        g->mBgMtx[1][3] -= d.y;
        g->mBgMtx[2][3] -= d.z;
    }
    static const bool s_trace = std::getenv("ZM_DEV_CATCHTRACE") != nullptr;  // dev
    if (s_trace) {
        ::zm::dev("catch trace: held Goron TP ({:.0f}, {:.0f}, {:.0f}) -> drawn ({:.0f}, {:.0f}, {:.0f})", tp.x, tp.y, tp.z, held.x, held.y, held.z);
    }
}

// TP's throw camera (graThrowDemo: eye 150 up, 200 behind Link, on the Goron's place in front of him)
// looked up into the Goron held over his head and hid him: while it is held there, the same view from
// higher up and further back, on the held Goron and him (user: show it over his head, arms up)
void on_gra_throw_demo(ModContext*, void* args, void*, void*) {
    daObj_GrA_c* g = mods::arg<daObj_GrA_c*>(args, 0);
    GraThrowDemo::g_orig(g);
    cXyz held;
    if (g->getDemoMode() == 0 || !ww::zm_gc_hold(g, g->current.pos, &held)) return;
    camera_process_class* cam = dComIfGp_getCamera(dComIfGp_getPlayerCameraID(0));
    if (cam == nullptr) return;
    cXyz center = (g->mDemoCamCenter + held) * 0.5f;
    cXyz back = g->mDemoCamEye - g->mDemoCamCenter;
    back.y = 0.0f;
    const f32 len = back.abs();
    if (len > 1.0f) back *= 260.0f / len;
    cXyz eye = g->mDemoCamEye + back;
    eye.y += 60.0f;
    cam->mCamera.Set(center, eye, g->mDemoCamFovy, 0);
}

// A goat / cow held over his head: its execute (setMtx: base from its position, joints calculated) left
// as TP's - position, collision, attention - and its model placed again from the held place, lying
// level (TP holds it tilted up in front of Link)
int on_cow_execute_impl(daCow_c* c) {
    const int r = CowExecute::g_orig(c);
    static const bool s_trace = std::getenv("ZM_DEV_CATCHTRACE") != nullptr;  // dev: where TP's throw puts it
    if (s_trace && c->mpMorf != nullptr && c->mCrazy == daCow_c::Crazy_Throw && c->mExecute <= 3) {
        static u8 s_lastExec = 0xFF;
        static int s_n = 0;
        fopAc_ac_c* pl = daPy_getPlayerActorClass();
        if (pl != nullptr && c->current.pos.absXZ(pl->current.pos) < 800.0f && (c->mExecute != s_lastExec || (s_n++ % 3) == 0)) {
            MtxP j = c->mpMorf->getModel()->getAnmMtx(0);
            const cXyz jp(j[0][3], j[1][3], j[2][3]);
            ::zm::dev("catch trace: thrown goat exec {} frame {:.0f} pos rel yaw {:#x} dist {:.0f} root rel yaw {:#x} dist {:.0f} (Link shape {:#x})",
                      int(c->mExecute), c->mpMorf->getFrame(), u16(s16(cLib_targetAngleY(&pl->current.pos, &c->current.pos) - pl->shape_angle.y)),
                      c->current.pos.absXZ(pl->current.pos), u16(s16(cLib_targetAngleY(&pl->current.pos, &jp) - pl->shape_angle.y)),
                      jp.absXZ(pl->current.pos), u16(pl->shape_angle.y));
        }
        if (c->mExecute == 1 && s_lastExec == 0) {  // TP's release: its move from where it was caught, in its own frame
            cXyz d = c->current.pos - c->mTarget;
            mDoMtx_stack_c::YrotS(s16(-c->shape_angle.y));
            mDoMtx_stack_c::multVecSR(&d, &d);
            ::zm::dev("catch trace: thrown goat released, moved ({:.0f}, {:.0f}, {:.0f}) in its frame, action {} (shape {:#x})", d.x, d.y, d.z,
                      int(c->mAction), u16(c->shape_angle.y));
        }
        s_lastExec = c->mExecute;
    }
    cXyz held;
    if (c->mpMorf == nullptr || !ww::zm_gc_hold(c, c->current.pos, &held)) return r;
    const f32 w = ww::zm_gc_hold_w(c);
    csXyz ang = c->mSavedAngle;
    ang.x = s16(f32(ang.x) * (1.0f - w));
    ang.y = s16(ang.y + int(f32(ww::zm_gc_hold_turn(c)) * w));  // (turning with him in TP's throw)
    // (its joint callback keeps TP's state: on the throw's first frame it stores its root joint, which
    // TP's release later moves its position by - the held root there flung it from the wrong place)
    const cXyz jointPos = c->mJointPos;
    const cXyz pos = c->current.pos;
    mDoMtx_stack_c::transS(held);
    mDoMtx_stack_c::ZXYrotM(c->mGroundTransform);
    mDoMtx_stack_c::ZXYrotM(ang);
    c->mpMorf->getModel()->setBaseTRMtx(mDoMtx_stack_c::get());
    c->mpMorf->modelCalc();
    c->mJointPos = jointPos;
    c->current.pos = pos;
    return r;
}
void on_cow_execute(ModContext*, void* args, void* retval, void*) {
    const int r = on_cow_execute_impl(static_cast<daCow_c*>(mods::arg<void*>(args, 0)));
    if (retval) *static_cast<int*>(retval) = r;
}

// Dangoro: only drawn over his hands - its execute's model matrices moved after it; its position stays
// TP's (Goron Mines' tilting magnet arena tilts by where Dangoro is: moved over WW Link's head, near the
// edge, it tipped TP Link off before the release - user: "Dangoro isn't falling in lava")
int on_gob_execute(ModContext*, void* args, void* retval, void*) {
    e_gob_class* e = mods::arg<e_gob_class*>(args, 0);
    const int r = GobExecute::g_orig(e);
    cXyz held;
    if (ww::zm_gc_hold(e, e->current.pos, &held) && e->mpModelMorf != nullptr) {
        const cXyz d = held - e->current.pos;
        shift_model(e->mpModelMorf->getModel(), d);
    }
    if (retval) *static_cast<int*>(retval) = r;
    return r;
}
void on_gob_execute_hook(ModContext* c, void* args, void* retval, void* u) { on_gob_execute(c, args, retval, u); }
}  // namespace

ModResult install_goroncatch_hooks(ModError* error) {
    (void)error;
    // (optional: without them the Goron stays where TP Link holds it)
    if (mods::hook::replace<GobExecute>(on_gob_execute_hook) != MOD_OK) mods::log::warn("goron catch: no daE_GOB_Execute hook");
    if (mods::hook::replace<CowExecute>(on_cow_execute) != MOD_OK) mods::log::warn("goron catch: no daCow_Execute hook");
    if (mods::hook::replace<GraSetMtx>(on_gra_set_mtx) != MOD_OK) mods::log::warn("goron catch: no daObj_GrA_c::setMtx hook");
    if (mods::hook::replace<GraThrowDemo>(on_gra_throw_demo) != MOD_OK) mods::log::warn("goron catch: no daObj_GrA_c::graThrowDemo hook");
    return MOD_OK;
}
}  // namespace zm

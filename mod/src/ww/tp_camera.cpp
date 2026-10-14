// WW Link's item cameras on TP's camera. TP's camera keeps running (its modes, its state); where Wind
// Waker's camera frames an item differently, its view (eye, centre, field of view) is replaced right
// after TP computes it (dCamera_c::Run: its mEye/mCenter/mFovy) and before TP stores it for rendering
// (camera_execute: store, record for interpolation, view_setup), so all of that stays TP's.
// Bow aim: WW's subject camera with its bow style SX01 (ww/compat/ww_body.inc ww_bow_camera).

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/d_camera.h"
#include "d/d_com_inf_game.h"
#include "f_op/f_op_camera_mng.h"

DEFINE_HOOK(&dCamera_c::Run, CameraRun);

namespace zm {
bool ww_bow_camera(const cXyz& tpEye, const cXyz& tpCenter, f32 tpFovy, cXyz* eye, cXyz* center, f32* fovy);  // ww_body.inc

namespace {
void on_camera_run(ModContext*, void* args, void* retval, void*) {
    dCamera_c* cam = mods::arg<dCamera_c*>(args, 0);
    const bool result = CameraRun::g_orig(cam);
    if (retval) *static_cast<bool*>(retval) = result;
    camera_class* c = dComIfGp_getCamera(0);
    if (!c || cam != &((camera_process_class*)c)->mCamera) return;  // the player's camera only
    cXyz eye, center;
    f32 fovy;
    // TP's store() takes the view from the camera's own eye/centre/fovy (dCamera_c::Eye/Center/Fovy)
    if (ww_bow_camera(cam->mEye, cam->mCenter, cam->mFovy, &eye, &center, &fovy)) {
        cam->mEye = eye;
        cam->mCenter = center;
        cam->mFovy = fovy;
    }
}
}  // namespace

ModResult install_camera_hooks(ModError* error) {
    if (mods::hook::replace<CameraRun>(on_camera_run) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook dCamera_c::Run");
    }
    return MOD_OK;
}

}  // namespace zm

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
DEFINE_HOOK_SYMBOL("src/d/d_camera.cpp#store", void(camera_process_class*), CameraStore);

namespace zm {
bool ww_bow_camera(const cXyz& tpEye, const cXyz& tpCenter, f32 tpFovy, cXyz* eye, cXyz* center, f32* fovy);  // ww_body.inc
bool ww_bow_camera_active();  // ww_body.inc: his first-person bow view this frame
bool ww_lockon_camera(dCamera_c* cam);  // ww_lockon_camera.cpp: WW's Z-targeting camera
void ww_lockon_trace(const camera_class* c);  // ww_lockon_camera.cpp: lab ZM_DEV_CAMTRACE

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
    } else {
        ww_lockon_camera(cam);  // Z-targeting: Wind Waker's GameCube lock-on camera
    }
    // dev: ZM_DEV_CAMFOVY = "fovy[,down]": a narrow field of view for close looks at him (item
    // placement), the view lowered by `down`
    static f32 s_devFovy = 0.0f, s_devDown = 0.0f;
    static const bool s_devRead = [] {
        if (const char* v = std::getenv("ZM_DEV_CAMFOVY")) std::sscanf(v, "%f,%f", &s_devFovy, &s_devDown);
        return true;
    }();
    (void)s_devRead;
    if (s_devFovy > 0.0f) {
        cam->mFovy = s_devFovy;
        cam->mEye.y -= s_devDown;
        cam->mCenter.y -= s_devDown;
    }
}

// His first-person bow view clips what is closer than 16 to the eye (TP's own subjective views
// raise the near plane too: d_camera.cpp store, 30 while the attention status has 0x8). With the bow
// held undrawn, his drawing hand rests by his cheek and drew as a big shape over the top left;
// Wind Waker HD doesn't show it there (user, 2026-10-14). Swept 8-30: from 20 the bow fist at full
// draw starts to clip, 16 keeps it. store() sets the near plane after Run, so this follows it.
void on_camera_store(ModContext*, void* args, void*, void*) {
    camera_process_class* cam = mods::arg<camera_process_class*>(args, 0);
    CameraStore::g_orig(cam);
    if (cam == (camera_process_class*)dComIfGp_getCamera(0)) ww_lockon_trace((camera_class*)cam);
    if (cam == (camera_process_class*)dComIfGp_getCamera(0) && ww_bow_camera_active()) {
        fopCamM_SetNear(cam, 16.0f);
    }
}
}  // namespace

ModResult install_camera_hooks(ModError* error) {
    if (mods::hook::replace<CameraRun>(on_camera_run) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook dCamera_c::Run");
    }
    if (mods::hook::replace<CameraStore>(on_camera_store) != MOD_OK) {
        return mods::set_error(error, MOD_ERROR, "could not hook the camera's store");
    }
    return MOD_OK;
}

}  // namespace zm

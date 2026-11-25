// WW Link's item cameras on TP's camera. TP's camera keeps running (its modes,
// its state); where Wind Waker's camera frames an item differently, its view
// (eye, centre, field of view) is replaced right after TP computes it
// (dCamera_c::Run: its mEye/mCenter/mFovy) and before TP stores it for
// rendering (camera_execute: store, record for interpolation, view_setup), so
// all of that stays TP's. Bow aim: WW's subject camera with its bow style SX01
// (ww/compat/ww_body.inc ww_bow_camera).

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/d_camera.h"
#include "d/d_com_inf_game.h"
#include "f_op/f_op_camera_mng.h"

DEFINE_HOOK(&dCamera_c::Run, CameraRun);
DEFINE_HOOK_SYMBOL("src/d/d_camera.cpp#store", void(camera_process_class*),
                   CameraStore);

namespace zm {
// ww_body.inc
bool ww_bow_camera(const cXyz& tp_eye, const cXyz& tp_center, f32 tp_fovy,
                   cXyz* eye, cXyz* center, f32* fovy);
// ww_body.inc: his first-person bow view this frame
bool ww_bow_camera_active();
// the Shade's gift held up (ww_cs_shade.inc)
bool ww_shade_gift_camera(cXyz* eye, cXyz* center, f32* fovy);
// ww_lockon_camera.cpp: WW's Z-targeting camera
bool ww_lockon_camera(dCamera_c* cam);
int ww_lockon_parry_mode();  // ww_lockon_camera.cpp
// ww_lockon_camera.cpp: lab ZM_DEV_CAMTRACE
void ww_lockon_trace(const camera_class* c);

namespace {
// ---- the stick's reference while WW's view is on screen ----
// TP's controls (the player's stick: dCam_getControledAngleY) read
// mControlledYaw, which Run takes from TP's OWN view (mDirection). With WW's
// lock-on view on screen instead (a parry's held yaw, its ease back, a
// hand-back) the stick turned against a view nobody sees: about 20 degrees
// apart in any lock-on, up to 180 after a parry (TP's camera has swung behind
// him at once) - his controls were inverted. The stick follows the view on
// screen. TP also keeps the direction of a held stick when the view turns
// (mFakeAngleSys, "USO": the yaw at the time it starts); that yaw is the view
// on screen's too. TP's own value is put back before its next Run, so its
// camera is untouched.
bool s_ctlOver = false;   // mControlledYaw is ours this frame
cSAngle s_ctlTp;          // ... and TP's own
bool s_fakeWas = false;   // TP's fake angle was on last frame
bool s_fakeOurs = false;  // its yaw is the view on screen's
cSAngle s_fakeYaw;        // ... the view's yaw when the fake angle started
cSAngle s_prevView;       // the view's yaw (eye -> centre) last frame

// Puts TP's own mControlledYaw back, before TP's Run uses it.
void ctl_restore(dCamera_c* cam) {
  if (s_ctlOver) {
    cam->mControlledYaw = s_ctlTp;
  }
  s_ctlOver = false;
}

// After TP's Run: points TP's mControlledYaw at the view on screen while
// `shown` (WW's lock-on view is on screen this frame), or while a fake angle
// that started then lasts. ctl_restore undoes it before the next Run.
void ctl_follow_view(dCamera_c* cam, bool shown) {
  const cSAngle view(
      cM_atan2s(cam->mCenter.x - cam->mEye.x, cam->mCenter.z - cam->mEye.z));
  const bool fake = cam->mFakeAngleSys.field_0x0 != 0;
  if (!fake) {
    s_fakeOurs = false;
  } else if (!s_fakeWas && shown) {
    // it starts with WW's view on screen: the view as it was then
    s_fakeOurs = true;
    s_fakeYaw = s_prevView;
  }
  // (a held stick's yaw stays to its end, also into TP's own view)
  const bool ours = fake ? s_fakeOurs : shown;
  if (ours) {
    s_ctlTp = cam->mControlledYaw;
    s_ctlOver = true;
    cam->mControlledYaw = fake ? s_fakeYaw : view;
  }
  static const bool s_trace = std::getenv("ZM_DEV_CTLTRACE") != nullptr;
  if (s_trace && shown) {
    static int s_n = 0, s_off = 0, s_offTp = 0;
    const cSAngle tp = s_ctlOver ? s_ctlTp : cam->mControlledYaw;
    const int d = std::abs(static_cast<int>(
                      static_cast<s16>(view - cam->mControlledYaw))) *
                  180 / 32768;
    const int d_tp =
        std::abs(static_cast<int>(static_cast<s16>(view - tp))) * 180 / 32768;
    ++s_n;
    if (!fake && d > 2) {
      ++s_off;
    }
    if (d_tp > 20) {
      ++s_offTp;
    }
    if (s_n % 150 == 0) {
      ::zm::dev(
          "ctl: {} frames: the stick {} off the view (no held stick), TP's own more than 20 degrees off in {}",
          s_n, s_off, s_offTp);
    }
    static int s_every = 0;
    if (d_tp > 60 && ++s_every % 10 == 1) {
      ::zm::dev(
          "ctl: view yaw {} TP's {} the stick's {} fake {} {}",
          static_cast<int>(static_cast<s16>(view)) * 180 / 32768,
          static_cast<int>(static_cast<s16>(tp)) * 180 / 32768,
          static_cast<int>(static_cast<s16>(cam->mControlledYaw)) * 180 / 32768,
          fake ? 1 : 0, s_fakeOurs ? "ours" : "");
    }
  }
  // (dev: where he really goes with the stick up, against the view)
  if (s_trace) {
    static int s_k = 0;
    fopAc_ac_c* p = dComIfGp_getPlayer(0);
    if (p != nullptr && p->speedF > 8.0f &&
        cam->mPadInfo.mMainStick.mLastValue > 0.8f && ++s_k % 8 == 1) {
      ::zm::dev("ctl: goes {} view {} apart {} (fake {} {}) parry mode {}",
                static_cast<int>(p->current.angle.y) * 180 / 32768,
                static_cast<int>(static_cast<s16>(view)) * 180 / 32768,
                static_cast<int>(
                    static_cast<s16>(cSAngle(p->current.angle.y) - view)) *
                    180 / 32768,
                fake ? 1 : 0, s_fakeOurs ? "ours" : "", ww_lockon_parry_mode());
    }
  }
  s_fakeWas = fake;
  s_prevView = view;
}

// Hook of dCamera_c::Run. For the player's camera, after TP's Run: WW's bow
// view or the Shade's gift view replaces TP's (TP's own view is put back before
// the next Run after a gift view), otherwise WW's lock-on camera may.
void on_camera_run(ModContext*, void* args, void* retval, void*) {
  dCamera_c* cam = mods::arg<dCamera_c*>(args, 0);
  camera_class* c = dComIfGp_getCamera(0);
  // the player's camera only
  const bool mine =
      c && cam == &(static_cast<camera_process_class*>(c))->mCamera;
  if (mine) {
    ctl_restore(cam);
  }
  static cXyz s_tpEye, s_tpCenter;  // TP's own view under the Shade's gift
  static f32 s_tpFovy = 0.0f;
  static bool s_gift = false;
  if (mine && s_gift) {
    cam->mEye = s_tpEye;
    cam->mCenter = s_tpCenter;
    cam->mFovy = s_tpFovy;
    s_gift = false;
  }
  const bool result = CameraRun::g_orig(cam);
  if (retval) {
    *static_cast<bool*>(retval) = result;
  }
  if (!mine) {
    return;
  }
  cXyz eye, center;
  f32 fovy;
  // TP's store() takes the view from the camera's own eye/centre/fovy
  // (dCamera_c::Eye/Center/Fovy)
  const bool bow =
      ww_bow_camera(cam->mEye, cam->mCenter, cam->mFovy, &eye, &center, &fovy);
  if (bow || ww_shade_gift_camera(&eye, &center, &fovy)) {
    if (!bow) {
      s_gift = true;
      s_tpEye = cam->mEye;
      s_tpCenter = cam->mCenter;
      s_tpFovy = cam->mFovy;
    }
    cam->mEye = eye;
    cam->mCenter = center;
    cam->mFovy = fovy;
  } else {
    // Z-targeting: Wind Waker's GameCube lock-on camera
    ctl_follow_view(cam, ww_lockon_camera(cam));
  }
  // dev: ZM_DEV_CAMFOVY = "fovy[,down]": a narrow field of view for close looks
  // at him (item placement), the view lowered by `down`
  static f32 s_devFovy = 0.0f, s_devDown = 0.0f;
  static const bool s_devRead = [] {
    if (const char* v = std::getenv("ZM_DEV_CAMFOVY")) {
      std::sscanf(v, "%f,%f", &s_devFovy, &s_devDown);
    }
    return true;
  }();
  (void)s_devRead;
  if (s_devFovy > 0.0f) {
    cam->mFovy = s_devFovy;
    cam->mEye.y -= s_devDown;
    cam->mCenter.y -= s_devDown;
  }
}

// His first-person bow view clips what is closer than 16 to the eye (TP's own
// subjective views raise the near plane too: d_camera.cpp store, 30 while the
// attention status has 0x8). With the bow held undrawn, his drawing hand rests
// by his cheek and drew as a big shape over the top left; Wind Waker HD doesn't
// show it there (user, 2026-10-14). Swept 8-30: from 20 the bow fist at full
// draw starts to clip, 16 keeps it. store() sets the near plane after Run, so
// this follows it.
void on_camera_store(ModContext*, void* args, void*, void*) {
  camera_process_class* cam = mods::arg<camera_process_class*>(args, 0);
  CameraStore::g_orig(cam);
  if (cam == static_cast<camera_process_class*>(dComIfGp_getCamera(0))) {
    ww_lockon_trace(static_cast<camera_class*>(cam));
  }
  if (cam == static_cast<camera_process_class*>(dComIfGp_getCamera(0)) &&
      ww_bow_camera_active()) {
    fopCamM_SetNear(cam, 16.0f);
  }
}
}  // namespace

// Hooks dCamera_c::Run and the camera's store (called once by install_hooks,
// hooks.cpp).
ModResult install_camera_hooks(ModError* error) {
  if (mods::hook::replace<CameraRun>(on_camera_run) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook dCamera_c::Run");
  }
  if (mods::hook::replace<CameraStore>(on_camera_store) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook the camera's store");
  }
  return MOD_OK;
}

}  // namespace zm

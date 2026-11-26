// WW Link's item cameras on TP's camera. TP's camera keeps running (its modes,
// its state); where Wind Waker's camera frames an item differently, its view
// (eye, centre, field of view) is replaced right after TP computes it
// (dCamera_c::Run: its mEye/mCenter/mFovy) and before TP stores it for
// rendering (camera_execute: store, record for interpolation, view_setup), so
// all of that stays TP's. Bow aim: WW's subject camera with its bow style SX01
// (ww_link/player_unit/moves/body.inc WwBowCamera).

#include "mod.h"  // before the game headers: they break fmt otherwise
#include "ww_link/player_unit/engine/tp_engine_headers.h"

#include "mods/svc/hook.hpp"

#include "d/d_camera.h"
#include "d/d_com_inf_game.h"
#include "f_op/f_op_camera_mng.h"

DEFINE_HOOK(&dCamera_c::Run, CameraRun);
DEFINE_HOOK_SYMBOL("src/d/d_camera.cpp#store", void(camera_process_class*),
                   CameraStore);
#include "ww_link/camera/lock_on_camera.h"
#include "ww_link/player_unit.h"
#include "ww_link/tp_side_modules.h"

namespace zm {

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
bool s_ctl_over = false;   // mControlledYaw is ours this frame
cSAngle s_ctl_tp;          // ... and TP's own
bool s_fake_was = false;   // TP's fake angle was on last frame
bool s_fake_ours = false;  // its yaw is the view on screen's
cSAngle s_fake_yaw;        // ... the view's yaw when the fake angle started
cSAngle s_prev_view;       // the view's yaw (eye -> centre) last frame

// Puts TP's own mControlledYaw back, before TP's Run uses it.
void CtlRestore(dCamera_c* cam) {
  if (s_ctl_over) {
    cam->mControlledYaw = s_ctl_tp;
  }
  s_ctl_over = false;
}

// After TP's Run: points TP's mControlledYaw at the view on screen while
// `shown` (WW's lock-on view is on screen this frame), or while a fake angle
// that started then lasts. CtlRestore undoes it before the next Run.
void CtlFollowView(dCamera_c* cam, bool shown) {
  const cSAngle view(
      cM_atan2s(cam->mCenter.x - cam->mEye.x, cam->mCenter.z - cam->mEye.z));
  const bool fake = cam->mFakeAngleSys.field_0x0 != 0;
  if (!fake) {
    s_fake_ours = false;
  } else if (!s_fake_was && shown) {
    // it starts with WW's view on screen: the view as it was then
    s_fake_ours = true;
    s_fake_yaw = s_prev_view;
  }
  // (a held stick's yaw stays to its end, also into TP's own view)
  const bool ours = fake ? s_fake_ours : shown;
  if (ours) {
    s_ctl_tp = cam->mControlledYaw;
    s_ctl_over = true;
    cam->mControlledYaw = fake ? s_fake_yaw : view;
  }
  static const bool kDevCtlTraceOn = std::getenv("ZM_DEV_CTLTRACE") != nullptr;
  if (kDevCtlTraceOn && shown) {
    static int s_n = 0, s_off = 0, s_off_tp = 0;
    const cSAngle tp = s_ctl_over ? s_ctl_tp : cam->mControlledYaw;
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
      ++s_off_tp;
    }
    if (s_n % 150 == 0) {
      ::zm::Dev(
          "ctl: {} frames: the stick {} off the view (no held stick), TP's own more than 20 degrees off in {}",
          s_n, s_off, s_off_tp);
    }
    static int s_every = 0;
    if (d_tp > 60 && ++s_every % 10 == 1) {
      ::zm::Dev(
          "ctl: view yaw {} TP's {} the stick's {} fake {} {}",
          static_cast<int>(static_cast<s16>(view)) * 180 / 32768,
          static_cast<int>(static_cast<s16>(tp)) * 180 / 32768,
          static_cast<int>(static_cast<s16>(cam->mControlledYaw)) * 180 / 32768,
          fake ? 1 : 0, s_fake_ours ? "ours" : "");
    }
  }
  // (dev: where he really goes with the stick up, against the view)
  if (kDevCtlTraceOn) {
    static int s_k = 0;
    fopAc_ac_c* p = dComIfGp_getPlayer(0);
    if (p != nullptr && p->speedF > 8.0f &&
        cam->mPadInfo.mMainStick.mLastValue > 0.8f && ++s_k % 8 == 1) {
      ::zm::Dev("ctl: goes {} view {} apart {} (fake {} {}) parry mode {}",
                static_cast<int>(p->current.angle.y) * 180 / 32768,
                static_cast<int>(static_cast<s16>(view)) * 180 / 32768,
                static_cast<int>(
                    static_cast<s16>(cSAngle(p->current.angle.y) - view)) *
                    180 / 32768,
                fake ? 1 : 0, s_fake_ours ? "ours" : "", WwLockonParryMode());
    }
  }
  s_fake_was = fake;
  s_prev_view = view;
}

// Hook of dCamera_c::Run. For the player's camera, after TP's Run: WW's bow
// view or the Shade's gift view replaces TP's (TP's own view is put back before
// the next Run after a gift view), otherwise WW's lock-on camera may.
void OnCameraRun(ModContext*, void* args, void* retval, void*) {
  dCamera_c* cam = mods::arg<dCamera_c*>(args, 0);
  camera_class* c = dComIfGp_getCamera(0);
  // the player's camera only
  const bool mine =
      c && cam == &(static_cast<camera_process_class*>(c))->mCamera;
  if (mine) {
    CtlRestore(cam);
  }
  static cXyz s_tp_eye, s_tp_center;  // TP's own view under the Shade's gift
  static f32 s_tp_fovy = 0.0f;
  static bool s_gift = false;
  if (mine && s_gift) {
    cam->mEye = s_tp_eye;
    cam->mCenter = s_tp_center;
    cam->mFovy = s_tp_fovy;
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
      WwBowCamera(cam->mEye, cam->mCenter, cam->mFovy, &eye, &center, &fovy);
  if (bow || WwShadeGiftCamera(&eye, &center, &fovy)) {
    if (!bow) {
      s_gift = true;
      s_tp_eye = cam->mEye;
      s_tp_center = cam->mCenter;
      s_tp_fovy = cam->mFovy;
    }
    cam->mEye = eye;
    cam->mCenter = center;
    cam->mFovy = fovy;
  } else {
    // Z-targeting: Wind Waker's GameCube lock-on camera
    CtlFollowView(cam, WwLockonCamera(cam));
  }
  // dev: ZM_DEV_CAMFOVY = "fovy[,down]": a narrow field of view for close looks
  // at him (item placement), the view lowered by `down`
  static f32 s_dev_fovy = 0.0f, s_dev_down = 0.0f;
  static const bool kDevRead = [] {
    if (const char* v = std::getenv("ZM_DEV_CAMFOVY")) {
      // <cstdio> comes from mod.h: no standard-header block (exception 1).
      // NOLINTNEXTLINE(build/include_what_you_use)
      std::sscanf(v, "%f,%f", &s_dev_fovy, &s_dev_down);
    }
    return true;
  }();
  (void)kDevRead;
  if (s_dev_fovy > 0.0f) {
    cam->mFovy = s_dev_fovy;
    cam->mEye.y -= s_dev_down;
    cam->mCenter.y -= s_dev_down;
  }
}

// His first-person bow view clips what is closer than 16 to the eye (TP's own
// subjective views raise the near plane too: d_camera.cpp store, 30 while the
// attention status has 0x8). With the bow held undrawn, his drawing hand rests
// by his cheek and drew as a big shape over the top left; Wind Waker HD doesn't
// show it there (user, 2026-10-14). Swept 8-30: from 20 the bow fist at full
// draw starts to clip, 16 keeps it. store() sets the near plane after Run, so
// this follows it.
void OnCameraStore(ModContext*, void* args, void*, void*) {
  camera_process_class* cam = mods::arg<camera_process_class*>(args, 0);
  CameraStore::g_orig(cam);
  if (cam == static_cast<camera_process_class*>(dComIfGp_getCamera(0))) {
    WwLockonTrace(static_cast<camera_class*>(cam));
  }
  if (cam == static_cast<camera_process_class*>(dComIfGp_getCamera(0)) &&
      WwBowCameraActive()) {
    fopCamM_SetNear(cam, 16.0f);
  }
}
}  // namespace

// Hooks dCamera_c::Run and the camera's store (called once by InstallHooks,
// tp_player_hooks.cc).
ModResult InstallCameraHooks(ModError* error) {
  if (mods::hook::replace<CameraRun>(OnCameraRun) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook dCamera_c::Run");
  }
  if (mods::hook::replace<CameraStore>(OnCameraStore) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook the camera's store");
  }
  return MOD_OK;
}

}  // namespace zm

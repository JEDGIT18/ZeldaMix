// WW's Z-target camera on TP's camera (ww_link/camera/lock_on_camera.cc).
#ifndef ZELDAMIX_WW_LINK_CAMERA_LOCK_ON_CAMERA_H_
#define ZELDAMIX_WW_LINK_CAMERA_LOCK_ON_CAMERA_H_

class camera_class;
class dCamera_c;

namespace zm {

// The lock-on camera's parry framing (0 off, 1 the move, 2 easing back, 3 into
// TP's view).
int WwLockonParryMode();
// The lock-on camera's eye is inside him: he is not drawn.
bool WwLockonHidesLink();
// The camera trace of lab switch ZM_DEV_CAMTRACE.
void WwLockonTrace(const camera_class* c);
// WW's Z-targeting camera.
bool WwLockonCamera(dCamera_c* cam);

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_CAMERA_LOCK_ON_CAMERA_H_

// WW's Z-target camera on TP's camera (ww/ww_lockon_camera.cpp).
#ifndef ZELDAMIX_WW_WW_LOCKON_CAMERA_H_
#define ZELDAMIX_WW_WW_LOCKON_CAMERA_H_

class camera_class;
class dCamera_c;

namespace zm {

// The lock-on camera's parry framing (0 off, 1 the move, 2 easing back, 3 into
// TP's view).
int ww_lockon_parry_mode();
// The lock-on camera's eye is inside him: he is not drawn.
bool ww_lockon_hides_link();
// The camera trace of lab switch ZM_DEV_CAMTRACE.
void ww_lockon_trace(const camera_class* c);
// WW's Z-targeting camera.
bool ww_lockon_camera(dCamera_c* cam);

}  // namespace zm

#endif  // ZELDAMIX_WW_WW_LOCKON_CAMERA_H_

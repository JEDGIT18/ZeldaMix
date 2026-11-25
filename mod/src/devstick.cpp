// Lab only (ZM_DEV_KEYSTICK=1): WASD as the main stick for WW Link's code even
// while a real controller is on port 1 (its stick overrides the keyboard's in
// Dusklight's input merge), so automated tests can drive stick moves. Windows
// keyboard state only; kept out of game headers.
#include <cmath>
#include <cstdlib>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace zm {

bool dev_key_stick(float* x, float* y) {
  static const bool kDevKeyStickOn = [] {
    const char* v = std::getenv("ZM_DEV_KEYSTICK");
    return v && *v == '1';
  }();
  if (!kDevKeyStickOn) {
    return false;
  }
  auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
  // ZM_DEV_KEYSTICKMAG=0..1: a part-pushed stick, as a pad's (direction unit
  // length times it)
  static const float kMag = [] {
    const char* v = std::getenv("ZM_DEV_KEYSTICKMAG");
    return v ? static_cast<float>(std::atof(v)) : 1.0f;
  }();
  *x = static_cast<float>(down('D')) - static_cast<float>(down('A'));
  *y = static_cast<float>(down('W')) - static_cast<float>(down('S'));
  if (*x == 0.0f && *y == 0.0f) {
    return false;
  }
  const float k = kMag / std::sqrt(*x * *x + *y * *y);
  *x *= k;
  *y *= k;
  return true;
}

}  // namespace zm

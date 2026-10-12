// Lab only (ZM_DEV_KEYSTICK=1): WASD as the main stick for WW Link's code even while a real
// controller is on port 1 (its stick overrides the keyboard's in Dusklight's input merge), so
// automated tests can drive stick moves. Windows keyboard state only; kept out of game headers.
#include <cstdlib>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace zm {

bool dev_key_stick(float* x, float* y) {
    static const bool enabled = [] {
        const char* v = std::getenv("ZM_DEV_KEYSTICK");
        return v && *v == '1';
    }();
    if (!enabled) return false;
    auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    *x = float(down('D')) - float(down('A'));
    *y = float(down('W')) - float(down('S'));
    return *x != 0.0f || *y != 0.0f;
}

}  // namespace zm

// Lab only (ZM_DEV_PADSCRIPT=<file>): a timed pad script written into TP's pad
// 1 right after the pad read (mDoCPd_c::read, hooks.cpp on_pad_read), so lab
// runs need no window focus and no key presses. TP's actors and WW Link's code
// both read that pad. The file is re-read when it changes; its clock starts at
// the change (write the script once the lab is up). While a script runs it is
// the whole pad (stick, C-stick, buttons, L/R); after its last line the real
// pad is back.
//
// Lines (game time in seconds at 30 sim ticks per second; '#' comments):
//   t=1.0 A 120ms            button held for a time (default 100ms); A B X Y Z
//                            L R START UP DOWN LEFT RIGHT
//   t=2.0 L down / t=4.0 L up held until its "up"
//   t=2.0 stick 0,1 3000ms   main stick x,y (-1..1, y up), held for a time (or
//                            down / up)
//   t=2.0 hstick 0,1 3000ms  main stick relative to Epona's heading (or Link's
//                            on foot): the same ride under any camera (TP reads
//                            the stick camera-relative)
//   t=2.0 cstick 1,0 500ms   C stick
//   t=3.0 switch             Switch Link, as picking the Collection screen's
//                            button (swap at menu close)
//   t=3.0 auto joust 20000ms a reactive pilot (ww/tp_horse_story.cpp
//                            zm_pad_auto) steers / presses on top of the lines
//   t=9.0 end                the script's end (else its last release)
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <sys/stat.h>

#include <algorithm>

#include "mod.hpp"
#include "m_Do/m_Do_controller_pad.h"
#include "d/d_com_inf_game.h"
#include "d/d_camera.h"
#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_horse.h"
#include "dev.hpp"

namespace ww {
// ww/tp_horse_story.cpp
// The pilot of an "auto" line: adds its buttons to `hold` and puts its stick,
// relative to Epona's heading, in hx / hy. False: no stick from it this frame.
bool zm_pad_auto(const char* name, unsigned& hold, float& hx, float& hy);
// (ww/tp_horse_story.cpp: the pilot's stick this frame is the raw pad stick,
// not heading-relative)
extern bool g_zmPadRaw;
}  // namespace ww
namespace zm {
// Asks for a Switch Link swap, as picking the Collection screen's button.
void link_switch_dev_request();  // ww_linkswitch.inc
namespace {
// One line of the script, as a span of ticks.
struct PadEv {
  int start, end;  // sim ticks from the script's start, [start, end)
  // 0 button, 1 stick, 2 C stick, 3 heading stick (4 switch, 5 pilot)
  int kind;
  // The button's PAD_* mask (kind 0).
  u32 mask;
  // The stick position (kinds 1 to 3).
  float x, y;
  // The line's key word; for a pilot (kind 5) its name.
  std::string key;
};
// The loaded script's events, in file order.
std::vector<PadEv> s_ev;
int s_tick = -1;  // ticks since the script started (-1: none running)
// The tick the script ends at ("end", else its last release).
int s_endTick = 0;
// Last tick's buttons, L and R, for the pressed-this-tick flags.
u32 s_prevHold = 0;
bool s_prevL = false, s_prevR = false;
// The script file's last seen stamp (mtime * 1000 + size; -2 missing, -1 not
// looked at yet): a new stamp reloads and restarts the script.
long long s_mtime = -1;

// Returns seconds as sim ticks (30 per second).
int to_tick(float sec) { return static_cast<int>(std::lround(sec * 30.0f)); }

// Returns the PAD_* mask of a script button name; 0 if it is not one.
u32 button_mask(const char* k) {
  struct {
    const char* n;
    u32 m;
  } button_table[] = {
      {"A", PAD_BUTTON_A},       {"B", PAD_BUTTON_B},
      {"X", PAD_BUTTON_X},       {"Y", PAD_BUTTON_Y},
      {"Z", PAD_TRIGGER_Z},      {"L", PAD_TRIGGER_L},
      {"R", PAD_TRIGGER_R},      {"START", PAD_BUTTON_START},
      {"UP", PAD_BUTTON_UP},     {"DOWN", PAD_BUTTON_DOWN},
      {"LEFT", PAD_BUTTON_LEFT}, {"RIGHT", PAD_BUTTON_RIGHT},
  };
  for (auto& e : button_table) {
    if (std::strcmp(e.n, k) == 0) {
      return e.m;
    }
  }
  return 0;
}

// Reads the script at `path` into s_ev and s_endTick. Unknown lines are
// skipped; a file that cannot be opened leaves an empty script.
void load(const char* path) {
  s_ev.clear();
  s_endTick = 0;
  int explicit_end = -1;
  FILE* f = std::fopen(path, "r");
  if (f == nullptr) {
    return;
  }
  char line[200];
  while (std::fgets(line, sizeof(line), f)) {
    if (line[0] == '#') {
      continue;
    }
    float t = 0.0f;
    char key[32] = {}, a1[64] = {}, a2[64] = {};
    const int n = std::sscanf(line, "t=%f %31s %63s %63s", &t, key, a1, a2);
    if (n < 2) {
      continue;
    }
    if (std::strcmp(key, "end") == 0) {
      explicit_end = to_tick(t);
      continue;
    }
    PadEv e{to_tick(t), 0, 0, 0, 0.0f, 0.0f, key};
    const char* dur = a1;
    // (a reactive pilot: its name in key, its time in a2)
    if (std::strcmp(key, "auto") == 0) {
      e.kind = 5;
      e.key = a1;
      float ms = 100.0f;
      std::sscanf(a2, "%fms", &ms);
      e.end = e.start + std::max(1, to_tick(ms / 1000.0f));
      s_ev.push_back(e);
      continue;
    }
    if (std::strcmp(key, "switch") == 0) {  // (an instant: no buttons)
      e.kind = 4;
      e.end = e.start + 1;
      s_ev.push_back(e);
      continue;
    }
    if (std::strcmp(key, "stick") == 0 || std::strcmp(key, "cstick") == 0 ||
        std::strcmp(key, "hstick") == 0) {
      e.kind = key[0] == 's' ? 1 : key[0] == 'c' ? 2 : 3;
      if (std::sscanf(a1, "%f,%f", &e.x, &e.y) != 2) {
        continue;
      }
      dur = a2;
    } else {
      e.mask = button_mask(key);
      if (e.mask == 0) {
        continue;
      }
    }
    // the last open "down" of this key ends here
    if (std::strcmp(dur, "up") == 0) {
      for (auto it = s_ev.rbegin(); it != s_ev.rend(); ++it) {
        if (it->key == e.key && it->end == INT_MAX) {
          it->end = e.start;
          break;
        }
      }
      continue;
    }
    if (std::strcmp(dur, "down") == 0) {
      e.end = INT_MAX;
    } else {
      float ms = 100.0f;
      if (dur[0] != 0) {
        std::sscanf(dur, "%fms", &ms);
      }
      e.end = e.start + std::max(1, to_tick(ms / 1000.0f));
    }
    s_ev.push_back(e);
  }
  std::fclose(f);
  for (auto& e : s_ev) {
    // (unclosed: to the end)
    if (e.end == INT_MAX) {
      e.end = explicit_end > 0 ? explicit_end : e.start + 30 * 60;
    }
    s_endTick = std::max(s_endTick, e.end);
  }
  if (explicit_end > 0) {
    s_endTick = explicit_end;
  }
}
}  // namespace

// lab (ww_boss_lab.inc STEER): a main stick it wants this frame - written into
// the pad right after the pad read (and after a pad script), so every reader of
// the pad sees it, TP's actors too (the Spinner reads the stick itself)
float g_labStickX = 0.0f, g_labStickY = 0.0f;
// Pad reads left that get g_labStickX / g_labStickY (counted down by each).
int g_labStickFrames = 0;
// lab: buttons pressed (trigger + hold) for one frame at the pad read
// (ww_boss_lab.inc)
u32 g_labPress = 0;
// lab: buttons held this frame (pressed on the first frame of the hold)
u32 g_labHold = 0;
namespace {
// Plays one tick of the pad script (ZM_DEV_PADSCRIPT): reloads the file when it
// changed, then writes the tick's buttons and sticks over TP's pad 1.
void dev_pad_script_run();
}  // namespace

// on_pad_read (hooks.cpp), after TP's pad read
void dev_pad_script() {
  dev_pad_script_run();
  if (g_labStickFrames > 0) {
    --g_labStickFrames;
    interface_of_controller_pad& p = mDoCPd_c::getCpadInfo(PAD_1);
    p.mMainStickPosX = g_labStickX;
    p.mMainStickPosY = g_labStickY;
    p.mMainStickValue = std::min(
        1.0f, std::sqrt(g_labStickX * g_labStickX + g_labStickY * g_labStickY));
    p.mMainStickAngle = static_cast<s16>((0x8000 / 3.1415926f) *
                                         std::atan2(g_labStickX, -g_labStickY));
  }
  if (g_labPress != 0) {
    interface_of_controller_pad& p = mDoCPd_c::getCpadInfo(PAD_1);
    p.mButtonFlags |= g_labPress;
    p.mPressedButtonFlags |= g_labPress;
    g_labPress = 0;
  }
  static u32 s_labHeld = 0;
  if (g_labHold != 0 || s_labHeld != 0) {
    interface_of_controller_pad& p = mDoCPd_c::getCpadInfo(PAD_1);
    p.mButtonFlags |= g_labHold;
    p.mPressedButtonFlags |= g_labHold & ~s_labHeld;
    // (the lock reads the trigger)
    if (((g_labHold | s_labHeld) & PAD_TRIGGER_L) != 0) {
      p.mHoldLockL = (g_labHold & PAD_TRIGGER_L) != 0;
      p.mTrigLockL = p.mHoldLockL && (s_labHeld & PAD_TRIGGER_L) == 0;
      p.mTriggerLeft = p.mHoldLockL ? 1.0f : 0.0f;
    }
    s_labHeld = g_labHold;
    g_labHold = 0;
  }
}

namespace {
void dev_pad_script_run() {
  static const char* s_path = std::getenv("ZM_DEV_PADSCRIPT");
  static int s_poll = 0;
  if (s_path == nullptr) {
    return;
  }
  if ((s_poll++ % 10) == 0) {
    struct _stat64 st;
    const long long m = _stat64(s_path, &st) == 0
                            ? static_cast<long long>(st.st_mtime) * 1000 +
                                  static_cast<long long>(st.st_size)
                            : -2;
    if (m != s_mtime) {
      s_mtime = m;
      load(s_path);
      s_tick = s_ev.empty() ? -1 : 0;
      s_prevHold = 0;
      s_prevL = s_prevR = false;
      ::zm::dev("padscript: start ({} lines, {:.1f} s)", s_ev.size(),
                s_endTick / 30.0f);
    }
  }
  if (s_tick < 0) {
    return;
  }
  if (s_tick >= s_endTick) {
    ::zm::dev("padscript: done");
    s_tick = -1;
    return;
  }
  u32 hold = 0;
  float sx = 0.0f, sy = 0.0f, cx = 0.0f, cy = 0.0f;
  for (const PadEv& e : s_ev) {
    if (s_tick < e.start || s_tick >= e.end) {
      continue;
    }
    if (e.kind == 4) {
      link_switch_dev_request();
      continue;
    }
    float ex = e.x, ey = e.y;
    if (e.kind == 5) {  // (the pilot: heading-relative stick, buttons added)
      if (!ww::zm_pad_auto(e.key.c_str(), hold, ex, ey)) {
        continue;
      }
      // (TP's rodeo balance reads the raw stick: mStickAngle)
      if (ww::g_zmPadRaw) {
        sx = ex, sy = ey;
        continue;
      }
    }
    if (e.kind == 0) {
      hold |= e.mask;
    } else if (e.kind == 1) {
      sx = e.x, sy = e.y;
    } else if (e.kind == 2) {
      cx = e.x, cy = e.y;
    } else {
      // TP: move angle = camera's controlled yaw + stick angle - 0x8000
      // (daHorse_c::setStickData, daAlink's the same); the stick turned by
      // (heading - camera yaw) moves along the heading
      fopAc_ac_c* ref = dComIfGp_getHorseActor();
      daAlink_c* link = daAlink_getAlinkActorClass();
      if (ref == nullptr || link == nullptr || !link->checkHorseRide()) {
        ref = link;
      }
      camera_class* cam = dComIfGp_getCamera(dComIfGp_getPlayerCameraID(0));
      const s16 d = ref != nullptr && cam != nullptr
                        ? static_cast<s16>(ref->shape_angle.y -
                                           dCam_getControledAngleY(cam))
                        : 0;
      const float m = std::sqrt(ex * ex + ey * ey);
      const s16 a = static_cast<s16>(
          static_cast<s16>((0x8000 / 3.1415926f) * std::atan2(ex, -ey)) + d);
      const float ar = a * (3.1415926f / 0x8000);
      sx = m * std::sin(ar);
      sy = -m * std::cos(ar);
    }
  }
  interface_of_controller_pad& p = mDoCPd_c::getCpadInfo(PAD_1);
  p.mButtonFlags = hold;
  p.mPressedButtonFlags = hold & ~s_prevHold;
  s_prevHold = hold;
  p.mMainStickPosX = sx;
  p.mMainStickPosY = sy;
  p.mMainStickValue = std::min(1.0f, std::sqrt(sx * sx + sy * sy));
  p.mMainStickAngle =
      static_cast<s16>((0x8000 / 3.1415926f) * std::atan2(sx, -sy));
  p.mCStickPosX = cx;
  p.mCStickPosY = cy;
  p.mCStickValue = std::min(1.0f, std::sqrt(cx * cx + cy * cy));
  p.mCStickAngle =
      static_cast<s16>((0x8000 / 3.1415926f) * std::atan2(cx, -cy));
  p.mAnalogA = (hold & PAD_BUTTON_A) ? 1.0f : 0.0f;
  p.mAnalogB = (hold & PAD_BUTTON_B) ? 1.0f : 0.0f;
  // L / R as TP's LRlockCheck reads them (held all the way)
  const bool l = (hold & PAD_TRIGGER_L) != 0, r = (hold & PAD_TRIGGER_R) != 0;
  p.mTriggerLeft = l ? 1.0f : 0.0f;
  p.mTriggerRight = r ? 1.0f : 0.0f;
  p.mHoldLockL = l;
  p.mTrigLockL = l && !s_prevL;
  p.mHoldLockR = r;
  p.mTrigLockR = r && !s_prevR;
  s_prevL = l;
  s_prevR = r;
  ++s_tick;
}

}  // namespace

}  // namespace zm

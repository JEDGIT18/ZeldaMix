// WW Link's Z-targeting camera: Wind Waker's GameCube lock-on camera (tww
// d_camera.cpp dCamera_c::lockonCamera, the Field camera type's lock-on style
// LL01 from d_cam_style.cpp and the dCamSetup_c defaults from d_cam_param.cpp).
// User (2026-10-15): TP's camera framed his Z-targeting low and from the side
// ("locked to the ground"); make it Wind Waker's. TP's camera keeps running;
// while he holds Z (TP's attention Lockon(), which his own lock reads too) its
// eye, centre and field of view are replaced with this one's
// (ww_link/camera/item_cameras.cc), and TP's camera carries on from there. Not
// ported: WW's attention edge flags (TP's differ), the force lock-off when a
// wall hides the target, the boomerang-flight latitude case and the 0x80080
// "player out of sight" camera flags.

#include "mod.h"  // before the game headers: they break fmt otherwise
#include "ww_link/player_unit/engine/tp_engine_headers.h"

#include "SSystem/SComponent/c_counter.h"
#include "d/actor/d_a_player.h"
#include "d/d_attention.h"
#include "d/d_bg_s_lin_chk.h"
#include "d/d_camera.h"
#include "f_op/f_op_camera_mng.h"
#include "d/d_com_inf_game.h"
#include "m_Do/m_Do_controller_pad.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "ww_link/camera/lock_on_camera.h"
#include "ww_link/player_unit.h"

namespace zm {
// his state for the camera (body.inc)
struct WwLockonPlayer {
  cXyz attn_pos;  // attention position (WW: 92.5 over his feet)
  s16 yaw = 0;    // shape angle
  bool on_ground = true;
  // WW status0 UNK1/UNK20/UNK40 (wall-hide moves): parallel framing
  bool wall_hide = false;
  bool charging = false;  // WW status1 UNK20000 (spin charge): charge latitude
  // WW status0 UNK400 / UNK4 / UNK2: his parry moves (from the A press until he
  // lands)
  bool parry = false;
  // his head top and feet (the parry framing keeps both in sight)
  cXyz head, feet;
};

namespace {
// ---- tww d_cam_param.cpp (dCamMath) ----
// tww's rationalBezierRatio: |x| eased along a rational Bezier curve of weight
// y, with the sign of x.
f32 RationalBezierRatio(f32 x, f32 y) {
  f64 sign;
  if (x >= 0.0f) {
    sign = 1.0;
  } else {
    sign = -1.0;
    x = -x;
  }
  const f64 a = 2.0 * x * y - 2.0 * x - 2.0 * y;
  const f64 b = -a - 1.0;
  const f64 disc = a * a - 4.0 * b * x;
  const f64 n = -a - (disc > 0.0 ? std::sqrt(disc) : 0.0);
  const f64 d = b * 2.0;
  if (d > 1.0e-07 || d < -1.0e-07) {
    const f64 t = n / d;
    const f64 t2 = t * t, u = 1.0 - t;
    const f64 den = t2 + (u * u + y * (2.0 * u * t));
    if (den > 1.0e-07f) {
      return static_cast<f32>(sign * (t2 / den));
    }
  }
  return 0.0f;
}
// tww's customRBRatio: rationalBezierRatio of x scaled by the square root of 2;
// 1 above 0.7071.
f32 CustomRbRatio(f32 x, f32 y) {
  if (x > 0.70710678f) {
    return x < 0.0f ? -1.0f : 1.0f;
  }
  return RationalBezierRatio(x * 1.41421356f, y);
}
f32 XzDist(const cXyz& a, const cXyz& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}

// ZM_DEV_CAMOLD=1 (lab A/B): the camera as it was before CAMERA's fixes
// (2026-11-22)
const bool kCamOld = std::getenv("ZM_DEV_CAMOLD") != nullptr;

// ---- dCamSetup_c defaults (tww d_cam_param.cpp) ----
constexpr f32 kCusCus = 0.2f;
constexpr f32 kM028 = 0.33f;
constexpr f32 kBaseCushion = 0.28f;  // Cushion4Base
constexpr f32 kJumpCushion = 1.0f;   // Cushion4Jump
constexpr f32 kCurveWeight = 1.0f;
constexpr f32 kParallelDist = 60.0f;
constexpr f32 kChargeLatitude = 27.0f;
constexpr int kChargeTimer = 20;
constexpr f32 kChargeBRatio = 2.0f;
constexpr int kM0B0 = 60;
constexpr f32 kM0B4 = 0.15f;
// CheckLatitudeRange (m060, m05C)
constexpr f32 kLatUpper = 80.0f, kLatLower = -60.0f;

// ---- LL01: the Field camera type's lock-on style (tww d_cam_style.cpp; Field
// = types[] "Field") ----
constexpr f32 kLL01[30] = {-99999.99f, -99999.99f, -99999.99f, 0.4f,   0.2f,
                           7.5f,       -17.5f,     20.0f,      -22.5f, 5.0f,
                           450.0f,     125.0f,     750.0f,     480.0f, 420.0f,
                           0.0f,       -60.0f,     60.0f,      20.0f,  -5.0f,
                           0.04f,      0.02f,      -99999.99f, 75.0f,  20.0f,
                           55.0f,      52.5f,      54.5f,      48.0f,  62.0f};
// Indices into kLL01 (Pn: the style's parameter n).
enum {
  kP3 = 3,
  kP4 = 4,
  kLockChMin = 8,
  kLockChMax = 9,
  kP10 = 10,
  kP11 = 11,
  kP12 = 12,
  kP13 = 13,
  kP14 = 14,
  kP20 = 20,
  kP21 = 21,
  kLockLatMin = 18,
  kLockLatMax = 19,
  kLockLonMin = 23,
  kLockLonMax = 24,
  kLockFovyMin = 28,
  kLockFovyMax = 29
};
// LL01's lock-on longitude, latitude, field of view and centre height at t,
// from its MIN value (t = 0) to its MAX (t = 1).
cSAngle LockonLongitude(f32 t) {
  cSAngle r(kLL01[kLockLonMin]);
  r += (cSAngle(kLL01[kLockLonMax]) - r) * t;
  return r;
}
cSAngle LockonLatitude(f32 t) {
  cSAngle r(kLL01[kLockLatMin]);
  r += (cSAngle(kLL01[kLockLatMax]) - r) * t;
  return r;
}
f32 LockonFovy(f32 t) {
  return kLL01[kLockFovyMin] + t * (kLL01[kLockFovyMax] - kLL01[kLockFovyMin]);
}
f32 LockonCenterHeight(f32 t) {
  return kLL01[kLockChMin] + t * (kLL01[kLockChMax] - kLL01[kLockChMin]);
}
// Where distance r lies about LL01's kP10: 0 at kP10, -1 at kP11 or nearer, 1
// at kP12 or farther, linear between.
f32 RadiusRatio(f32 r) {
  const f32 c = kLL01[kP10];
  if (r < c) {
    const f32 d = c - r, span = c - kLL01[kP11];
    if (d >= span) {
      return -1.0f;
    }
    if (span > 0.0001f) {
      return -d / span;
    }
  } else if (r > c) {
    const f32 d = r - c, span = kLL01[kP12] - c;
    if (d >= span) {
      return 1.0f;
    }
    if (span > 0.0001f) {
      return d / span;
    }
  }
  return 0.0f;
}
// within [kP14, kP13] + extra: true; else clamped, false
bool DefaultRadius(f32* r, f32 extra = 0.0f) {
  const f32 lo = std::min(kLL01[kP13], kLL01[kP14]) + extra,
            hi = std::max(kLL01[kP13], kLL01[kP14]) + extra;
  if (*r > hi) {
    *r = hi;
    return false;
  }
  if (*r < lo) {
    *r = lo;
    return false;
  }
  return true;
}

// tww pointInSight: the point on screen in the current view (here from the
// view's eye/centre/fovy, 16:9, with a small margin)
bool PointInSight(const cXyz& p, const cXyz& eye, const cXyz& center,
                  f32 fovy) {
  cXyz fwd = center - eye;
  const f32 fl = fwd.abs();
  if (fl < 1.0f) {
    return true;
  }
  fwd *= 1.0f / fl;
  cXyz right(fwd.z, 0.0f, -fwd.x);
  const f32 rl = right.abs();
  if (rl < 0.001f) {
    return true;
  }
  right *= 1.0f / rl;
  const cXyz up(right.y * fwd.z - right.z * fwd.y,
                right.z * fwd.x - right.x * fwd.z,
                right.x * fwd.y - right.y * fwd.x);
  const cXyz d = p - eye;
  const f32 z = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
  if (z <= 1.0f) {
    return false;
  }
  const f32 t = std::tan(fovy * 0.5f * 0.017453293f) * 0.9f;
  const f32 x = std::fabs(d.x * right.x + d.y * right.y + d.z * right.z) / z;
  const f32 y = std::fabs(d.x * up.x + d.y * up.y + d.z * up.z) / z;
  return y < t && x < t * (16.0f / 9.0f);
}

// Whether the camera's line check a -> b hits the background; *cross (may be
// null) gets the hit point.
bool LineBg(const cXyz& a, const cXyz& b, cXyz* cross = nullptr) {
  dBgS_CamLinChk chk;
  chk.Set(&a, &b, nullptr);
  if (!dComIfG_Bgsp().LineCross(&chk)) {
    return false;
  }
  if (cross) {
    *cross = chk.GetCross();
  }
  return true;
}
// The eye in front of a wall hit on the line centre c -> eye e (LineBg(c, e,
// &cross)): 10 units back toward the centre, but never past it (half the way at
// most) and never on it (0.5 at least), along the line c -> e. Stepping a full
// 10 back from a hit nearer than 10 to the centre put the eye behind the centre
// and turned the view round for a frame (critic d89 r2: Blizzeta, hit 7.1 from
// the centre); a hit on the centre itself left no direction at all.
cXyz WallFront(const cXyz& c, const cXyz& cross, const cXyz& e) {
  cXyz dir = e - c;
  const f32 dl = dir.abs();
  if (dl < 0.001f) {
    return cross;
  }
  dir *= 1.0f / dl;
  const f32 l = (cross - c).abs();
  return c + dir * std::max(0.5f, l - std::min(10.0f, l * 0.5f));
}

// ---- the view (WW: mViewCache) and lock-on work area (WW: mWork.lockon) ----
struct View {
  cXyz center, eye;
  cSGlobe dir;  // centre -> eye
  f32 fovy = 55.0f;
};
struct Work {
  int frames = 0;               // WW m108 / m11C: frames in this mode
  bool settled = false;         // WW flag 0x100
  int charge_t = 0;             // m380
  int hidden = 0;               // m388
  int side = 0, hide_side = 0;  // m3A0, m3A4
  cXyz base;                    // m390
  cSGlobe offset;               // m3A8: centre from base
  f32 w4 = 0.0f, w3 = 0.0f;     // m3B0, m3B4
  f32 cushion = kBaseCushion;   // m3B8
};
View s_view;
Work s_work;
// This camera has the view (from the frame the lock starts until it ends).
bool s_active = false;
// The right stick while locked on: Wind Waker's manual camera (mode 12). tww
// d_camera.cpp nextMode: the C-stick past mManualStartCThreshold (0.3,
// dCamSetup) switches to manual mode before the lock-on modes are even looked
// at - the lock stays, the lock-on camera stops - and manual stays after the
// stick is let go (it ends on stick released + radius under m098 60, i.e.
// practically not). The GameCube's manualCamera wasn't decompiled; Wind Waker
// HD's (0250FDC8, wwhd-recomp decomp-notes): bezier-shaped stick -> turning
// speed chased +0.25 a frame -> yaw += speed x 0.92 x 8 degrees, the drawn U/V
// smoothed. Matches the user's WWHD recordings: the camera stays where the
// stick puts it, centred on Link, while the target stays locked. Vertical rate:
// 4 degrees a frame (not measured). Ends with the Z (TP's camera carries on
// from it). Smooth hand-overs (user: transitions not smooth): leaving Z, the
// view eases from this camera's last view into what TP's camera has (TP kept
// its own view underneath, which popped in at once); entering manual, the
// centre eases from the lock-on centre to Link.
constexpr int kBlendOutFrames = 20;
// Frames left of the ease out into TP's view.
int s_blend_out = 0;
// The view on screen last frame (this camera's or TP's).
cXyz s_last_eye, s_last_center;
f32 s_last_fovy = 55.0f;
// The manual camera's centre, eased toward the lock-on's base.
cXyz s_manual_center;
bool s_user = false;      // manual (this Z)
cSGlobe s_user_dir;       // centre -> eye in manual
f32 s_turn_speed = 0.0f;  // HD this+0x154

// ---- his parry moves (main 2026-11-21) ----
// The lock-on view re-faces the enemy, and a parry puts him on its other side:
// WW's parry style (LA01) plus a reset of the work at the move's start and end
// gave a half turn after every landing and lost him off the bottom edge (critic
// r2). Here the lock-on work is never reset and, from the A press, the view
// keeps its yaw, looks at the middle of Link and the enemy, and backs off only
// as far as both need to stay in frame; after the move it eases back into the
// lock-on view over at least a second with its yaw turning at most kParryYawCap
// a frame (also into TP's camera if the lock ends meanwhile). Outside parries
// nothing here runs. ZM_DEV_PARRYCAM=0: off (the plain lock-on view, as
// before). ZM_DEV_PARRYCAMCAP=deg/s (default 110: under 120 a second with what
// follows it).
const f32 kParryYawCap = [] {
  const char* v = std::getenv("ZM_DEV_PARRYCAMCAP");
  // degrees a game frame (30 a second)
  return (v ? static_cast<f32>(std::atof(v)) : 110.0f) / 30.0f;
}();
const bool kParryCamOn = [] {
  const char* v = std::getenv("ZM_DEV_PARRYCAM");
  return !(v && v[0] == '0');
}();
constexpr f32 kParryCenterStep = 6.0f;  // units a frame (CAMERA, critic E1)
// units a frame apart from his own move (CAMERA2, critic d80 nit)
constexpr f32 kParryRelStep = 20.0f;
constexpr int kParryEaseMin = 30;   // frames easing back, at least (1 s)
constexpr int kParryEaseMax = 150;  // ... at most
// The parry framing: off, his move, easing back into the lock-on view, easing
// into TP's view (the lock ended).
enum { kPcamOff = 0, kPcamMove = 1, kPcamEase = 2, kPcamEaseTp = 3 };
int s_pmode = kPcamOff;
// Frames in the move or the ease.
int s_pframes = 0;
cSAngle s_pyaw;       // the yaw it holds (centre -> eye), from the A press
cSAngle s_plat;       // its latitude
f32 s_p_r = 450.0f;   // its distance
f32 s_p_r0 = 450.0f;  // ... at the A press
// The parry view's centre.
cXyz s_pcenter;

// p on screen (-1..1 each way) for this eye / centre / fovy: TP's view is fovy
// high; across, Dusklight's window keeps TP's 4:3 width (d_camera.cpp
// widezoom_correction), so 1.33 x as wide - the narrower of the two is used
bool ViewNdc(const cXyz& p, const cXyz& eye, const cXyz& center, f32 fovy,
             f32* nx, f32* ny) {
  cXyz fwd = center - eye;
  const f32 fl = fwd.abs();
  if (fl < 1.0f) {
    return false;
  }
  fwd *= 1.0f / fl;
  cXyz right(fwd.z, 0.0f, -fwd.x);
  const f32 rl = right.abs();
  if (rl < 0.001f) {
    return false;
  }
  right *= 1.0f / rl;
  const cXyz up(right.y * fwd.z - right.z * fwd.y,
                right.z * fwd.x - right.x * fwd.z,
                right.x * fwd.y - right.y * fwd.x);
  const cXyz d = p - eye;
  const f32 z = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
  if (z <= 30.0f) {
    return false;
  }
  const f32 t = std::tan(fovy * 0.5f * 0.017453293f);
  *nx = (d.x * right.x + d.y * right.y + d.z * right.z) / (z * t * 1.33f);
  *ny = (d.x * up.x + d.y * up.y + d.z * up.z) / (z * t);
  return true;
}
// p is inside `lim` of the frame each way (ViewNdc).
bool InFrame(const cXyz& p, const cXyz& eye, const cXyz& center, f32 fovy,
             f32 lim) {
  f32 x, y;
  return ViewNdc(p, eye, center, fovy, &x, &y) && std::fabs(x) < lim &&
         std::fabs(y) < lim;
}

// Walls between the centre and the eye: first lift the view over them (a few
// degrees a frame, back down when clear), what is still blocked comes in front
// of the wall as the lock-on view does. The pull-in alone put the eye against
// his face next to a cliff (lab f_oc: head at 1.7 screen heights). d stays the
// unblocked direction.
f32 s_lift = 0.0f;  // degrees of latitude added
// The lock-on view against walls (CAMERA 2026-11-22, main's Blizzeta case:
// backed against her arena's wall the eye was pulled in front of the wall,
// right behind his head - his hair, or the ice, filled the screen; TP's own
// camera went into his body there too, though TP's rule is to slide the eye up
// the wall, bumpCheck WallUpDistance): the same lift as the parry camera's -
// the view rises over him (6 degrees a frame, up to +60; back down 1.5 a frame
// when clear), only what is still blocked comes in front of the wall.
f32 s_lock_lift = 0.0f;
// ... and the safety net (main D80, redone D89): his body is hidden only while
// the eye is really at him - within kHideIn of his body (the line feet -> head
// top; the view's centre plays no part: in a lock-on it sits between him and
// the enemy, critic d80 H1). Shown again once the eye has been beyond kHideOut
// for kShowAfter frames (no giant-Link flash between hides, critic H2), or at
// once beyond kShowFar. One hide lasts kHideMax frames at most: after that he
// is drawn (even with the eye close) until the eye has been clear again. On /
// off: WW Link's materials are opaque toon cut-outs (no blend stage to fade
// them through). Each hidden frame is traced ("lockcam: hide").
constexpr f32 kHideIn = 45.0f, kHideOut = 80.0f, kShowFar = 160.0f;
constexpr int kShowAfter = 10, kHideMax = 15;
// The game frame (g_Counter) he was last hidden in (WwLockonHidesLink).
int s_hide_frame = -10;
// He is hidden now.
bool s_hiding = false;
int s_hide_n = 0;   // frames of this hide
int s_clear_n = 0;  // frames the eye has been beyond kHideOut
// false after a capped hide, until the eye has been clear kShowAfter frames
bool s_hide_armed = true;
// Ends any hide and arms the next (the lock and its hand-back are over).
void HideReset() {
  s_hiding = false;
  s_hide_n = 0;
  s_clear_n = 0;
  s_hide_armed = true;
}
// Rooms too small for any lift (main D89, Link's house): when no lift angle
// puts the eye kTightIn from his body, the view eases into TP's own camera's
// (TP Link's view there; he is never hidden in it) over kTightInFrames; it
// eases back once some lift gives kTightOut for kTightClear frames.
constexpr f32 kTightIn = 90.0f, kTightOut = 110.0f;
constexpr int kTightClear = 15, kTightInFrames = 8, kTightOutFrames = 12;
// The view goes to TP's camera's (the room is too tight).
bool s_tight = false;
// Frames some lift has given kTightOut.
int s_tight_clear_n = 0;
f32 s_tight_k = 0.0f;  // 0 = this camera's view, 1 = TP's
f32 s_room = 0.0f;  // the lift scan's best eye distance from his body (traced)
// The eye's way back out after a wall pulled it in (main D89 ruling 4): in at
// once, out at a limited speed (from kOutV0 a frame, +kOutAcc a frame, up to
// kOutVmax).
constexpr f32 kOutV0 = 4.0f, kOutAcc = 3.0f, kOutVmax = 30.0f;
struct OutLim {
  // The eye is on its limited way out.
  bool on = false;
  f32 r = 0.0f;  // the eye's distance from the centre last frame
  // How much farther out it may go this frame.
  f32 v = kOutV0;
} s_out;
// Returns the distance from p to the segment a - b (defined below).
f32 SegDist(const cXyz& p, const cXyz& a, const cXyz& b);
// The lock-on's wall eye: its lift goes to the lowest of 0, 6 ... 60 degrees
// whose eye (in front of whatever still blocks) is about as far from his body
// as the best one. Rises at most 6 degrees (and 35 units of eye) a frame;
// lowers 1.5 a frame, only while the eye at the lower angle is still clear
// (scores at least best - 3, not pulled in closer - critic d80 H3: an angle
// between two candidates can be blocked); it does not rise again within
// kLiftRiseHold frames of starting to lower unless its eye is pulled in by a
// wall (the bob, critic nit). On a frame its eye would be pulled in, the lifts
// within this frame's reach are tried first (D89 ruling 4). A low room's
// ceiling stops the lift helping (Link's house) - see s_tight. *room: the best
// candidate's distance from his body.
constexpr int kLiftRiseHold = 10;
int s_lift_since_lower = 99;  // frames since the lift started lowering
// The lift lowered last frame.
bool s_lift_lowering = false;
cXyz LockWallEye(const cXyz& c, const cSGlobe& d, const cXyz& feet,
                 const cXyz& head, f32* room) {
  auto eye_at = [&](f32 lift, bool* pulled) {
    cSGlobe dl;
    dl.Val(d.R(), cSAngle(std::min(75.0f, d.V().Degree() + lift)), d.U());
    cXyz e = c + dl.Xyz();
    cXyz cross;
    *pulled = false;
    if (LineBg(c, e, &cross)) {
      e = WallFront(c, cross, e);
      *pulled = true;
    }
    return e;
  };
  auto score = [&](const cXyz& e) {
    return std::min(SegDist(e, feet, head), 200.0f) + (e - c).abs() * 0.01f;
  };
  // the lowest lift (0, 6 ... 60) whose eye is about as far from him as the
  // best one
  f32 sc[11], best = -1.0f, best_seg = 0.0f;
  for (int i = 0; i <= 10; ++i) {
    bool p;
    const cXyz e = eye_at(6.0f * static_cast<f32>(i), &p);
    sc[i] = score(e);
    best = std::max(best, sc[i]);
    best_seg = std::max(best_seg, std::min(SegDist(e, feet, head), 200.0f));
  }
  *room = best_seg;
  f32 goal = 60.0f;
  for (int i = 0; i <= 10; ++i) {
    if (sc[i] >= best - 3.0f) {
      goal = 6.0f * static_cast<f32>(i);
      break;
    }
  }
  const f32 up = std::min(6.0f, (35.0f / std::max(1.0f, d.R())) * 57.29578f);
  bool p_cur;
  const cXyz e_cur = eye_at(s_lock_lift, &p_cur);
  const f32 cur_r = (e_cur - c).abs();
  const bool blocked = p_cur && cur_r < d.R() - 10.0f;
  f32 next = s_lock_lift;
  bool lowering = false;
  if (kCamOld) {
    next = goal > s_lock_lift ? std::min(goal, s_lock_lift + 6.0f)
                              : std::max(goal, s_lock_lift - 1.5f);
  } else if (goal > s_lock_lift + 0.01f) {
    if (s_lift_since_lower >= kLiftRiseHold || blocked) {
      next = std::min(goal, s_lock_lift + up);
    }
  } else if (goal < s_lock_lift - 0.01f) {
    const f32 lower = std::max(goal, s_lock_lift - 1.5f);
    bool pl;
    const cXyz e_l = eye_at(lower, &pl);
    if (score(e_l) >= best - 3.0f && (e_l - c).abs() >= cur_r - 2.0f) {
      next = lower;
      lowering = true;
    }
  }
  if (lowering && !s_lift_lowering) {
    s_lift_since_lower = 0;
  }
  s_lift_lowering = lowering;
  if (s_lift_since_lower < 99) {
    ++s_lift_since_lower;
  }
  bool p_next;
  cXyz e = eye_at(next, &p_next);
  // (lift first: the lowest clear lift within this frame's reach, if any)
  if (p_next && !kCamOld) {
    for (int k = 1; k <= 4; ++k) {
      const f32 l =
          std::min(75.0f, s_lock_lift + up * static_cast<f32>(k) / 4.0f);
      if (l <= next) {
        continue;
      }
      bool p;
      const cXyz e2 = eye_at(l, &p);
      if (!p) {
        next = l;
        e = e2;
        break;
      }
    }
  }
  s_lock_lift = next;
  return e;
}

// (see OutLim) the shown eye e about centre c, free_r = its distance with no
// wall in the way
void LimitEyeOut(const cXyz& c, cXyz* e, f32 free_r, bool fresh) {
  if (kCamOld) {
    return;
  }
  const cXyz d = *e - c;
  f32 r = d.abs();
  if (s_out.on && fresh) {
    const f32 allowed = s_out.r + s_out.v;
    if (r > allowed && r > 1.0f) {
      // (on the clear line from the centre to the eye)
      *e = c + d * (allowed / r);
      r = allowed;
      s_out.v = std::min(kOutVmax, s_out.v + kOutAcc);
    }
    if (r >= free_r - 2.0f) {
      s_out.on = false;
    }
  }
  // pulled in by a wall (or further in)
  if (r < free_r - 20.0f && (!s_out.on || r < s_out.r - 20.0f)) {
    s_out.on = true;
    s_out.v = kOutV0;
  }
  if (!fresh) {
    s_out.on = false;
  }
  s_out.r = r;
}
f32 SegDist(const cXyz& p, const cXyz& a, const cXyz& b) {
  const cXyz ab = b - a;
  const f32 l2 = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z;
  f32 t =
      l2 > 0.001f
          ? ((p.x - a.x) * ab.x + (p.y - a.y) * ab.y + (p.z - a.z) * ab.z) / l2
          : 0.0f;
  t = std::max(0.0f, std::min(1.0f, t));
  return (p - (a + ab * t)).abs();
}
// The parry views' eye for centre c and unblocked direction d, lifted over
// walls as s_lift says (`lift` is kept between frames).
cXyz WallEye(const cXyz& c, const cSGlobe& d, f32& lift = s_lift) {
  auto eye_at = [&](f32 lift) {
    cSGlobe dl;
    dl.Val(d.R(), cSAngle(std::min(75.0f, d.V().Degree() + lift)), d.U());
    return c + dl.Xyz();
  };
  cXyz e = eye_at(lift);
  if (LineBg(c, e)) {
    for (int k = 0; k < 3 && LineBg(c, e); ++k) {
      lift = std::min(60.0f, lift + 6.0f);
      e = eye_at(lift);
    }
  } else if (lift > 0.0f) {
    const f32 lower = std::max(0.0f, lift - 1.5f);
    const cXyz e2 = eye_at(lower);
    if (!LineBg(c, e2)) {
      lift = lower;
      e = e2;
    }
  }
  cXyz cross;
  if (LineBg(c, e, &cross)) {
    e = WallFront(c, cross, e);
  }
  return e;
}

// The ease back (its own centre and unblocked direction; the yaw's speed
// smoothed and capped at kParryYawCap: the lock-on view's own proposal flips
// side when the enemy is right by him, the turn must not)
cXyz s_ec;
cSGlobe s_ed;
f32 s_yaw_vel = 0.0f;
cXyz s_ec_v;     // the ease's centre speed
cXyz s_eck_v;    // ... and its keep-inside pull's
cXyz s_pc_step;  // the parry view's centre step last frame
// One frame toward (c1, d1); the centre pulled toward him while he would leave
// the frame (pl). True: there.
bool EaseView(const cXyz& c1, const cSGlobe& d1, int frames,
              const WwLockonPlayer* pl, f32 fovy) {
  const f32 dy = (d1.U() - s_ed.U()).Degree();
  const f32 want = std::max(-kParryYawCap, std::min(kParryYawCap, dy));
  s_yaw_vel += (want - s_yaw_vel) * 0.35f;
  s_yaw_vel = std::max(-kParryYawCap, std::min(kParryYawCap, s_yaw_vel));
  const cSAngle yaw = s_ed.U() + cSAngle(s_yaw_vel);
  const cSAngle lat = s_ed.V() + (d1.V() - s_ed.V()) * 0.15f;
  const f32 r = s_ed.R() + (d1.R() - s_ed.R()) * 0.15f;
  const cXyz dc = c1 - s_ec;
  // a tenth of the gap a frame, its speed changing by at most 3 units a frame,
  // at most 40 (the follow's cap: letting go of L in the ease after a parry
  // moved it 28-107 units in a frame, critic d77)
  {
    cXyz want_v = dc * 0.1f;
    const f32 wl = want_v.abs();
    if (wl > 40.0f) {
      want_v *= 40.0f / wl;
    }
    cXyz dv = want_v - s_ec_v;
    const f32 dvl = dv.abs();
    if (dvl > 3.0f && !kCamOld) {
      dv *= 3.0f / dvl;
    }
    s_ec_v += dv;
    s_ec += s_ec_v;
  }
  s_ed.Val(r, lat, yaw);
  // (the centre toward him while he would leave 70 % of the frame, its speed
  // changing by at most 8 units a frame - the 25 % passes jumped it 72-98
  // units, CAMERA critic d77 follow-up)
  if (pl != nullptr) {
    const cXyz mid = (pl->head + pl->feet) * 0.5f;
    cXyz cc = s_ec;
    for (int i = 0; i < 12; ++i) {
      const cXyz e = cc + s_ed.Xyz();
      if (InFrame(pl->head, e, cc, fovy, 0.7f) &&
          InFrame(pl->feet, e, cc, fovy, 0.7f)) {
        break;
      }
      cc += (mid - cc) * 0.25f;
    }
    const cXyz want = cc - s_ec;
    if (kCamOld) {
      s_ec = cc;
    } else {
      // (its speed changing by at most 8 units a frame, at most 80, braking so
      // it arrives without overshoot)
      const f32 wl = want.abs();
      cXyz want_v(0.0f, 0.0f, 0.0f);
      if (wl > 0.01f) {
        want_v =
            want * (std::min({80.0f, wl, std::sqrt(2.0f * 8.0f * wl)}) / wl);
      }
      cXyz dv = want_v - s_eck_v;
      const f32 dvl = dv.abs();
      if (dvl > 8.0f) {
        dv *= 8.0f / dvl;
      }
      s_eck_v += dv;
      s_ec += s_eck_v;
    }
  }
  return frames >= kParryEaseMin && std::fabs(dy) < 0.5f &&
         std::fabs(s_yaw_vel) < 0.3f && dc.abs() < 5.0f &&
         std::fabs(d1.R() - s_ed.R()) < 5.0f &&
         std::fabs((d1.V() - s_ed.V()).Degree()) < 1.0f && s_lift < 0.5f;
}

// While he parries: the yaw held, centred between him and the enemy, as far
// back as both need (him well inside)
void ParryView(const WwLockonPlayer& pl, const fopAc_ac_c* target, f32 fovy,
               cXyz* center, cXyz* eye) {
  const cXyz link_mid = (pl.head + pl.feet) * 0.5f;
  cXyz want = link_mid;
  cXyz e_top, e_feet;
  if (target) {
    e_feet = target->current.pos;
    e_top = target->attention_info.position;
    want = (link_mid + (e_feet + e_top) * 0.5f) * 0.5f;
  }
  // (40 % a frame, but at most kParryCenterStep a frame more than the goal
  // itself moved: it jumped 35-70 units in the move's first frame, critic E1)
  static cXyz s_pwant_last;
  if (s_pframes == 0) {
    s_pwant_last = want;
  }
  const cXyz goal_move = want - s_pwant_last;
  s_pwant_last = want;
  cXyz dc = (want - s_pcenter) * 0.4f;
  const cXyz extra = dc - goal_move;
  const f32 el = extra.abs();
  if (el > kParryCenterStep && !kCamOld) {
    dc = goal_move + extra * (kParryCenterStep / el);
  }
  // ... and at most kParryRelStep a frame apart from his own move: the goal is
  // half the enemy's, whose knock-back moved the centre up to 55 units a frame
  // (critic d80 nit)
  {
    static cXyz s_plink_last;
    if (s_pframes == 0) {
      s_plink_last = link_mid;
    }
    const cXyz link_move = link_mid - s_plink_last;
    s_plink_last = link_mid;
    const cXyz rel = dc - link_move;
    const f32 rl = rel.abs();
    if (rl > kParryRelStep && !kCamOld) {
      dc = link_move + rel * (kParryRelStep / rl);
    }
  }
  s_pcenter += dc;
  s_pc_step = dc;
  f32 need = s_p_r;
  for (f32 r = 300.0f; r <= 1500.0f; r += 20.0f) {
    cSGlobe d;
    d.Val(r, s_plat, s_pyaw);
    const cXyz e = s_pcenter + d.Xyz();
    if (InFrame(pl.head, e, s_pcenter, fovy, 0.65f) &&
        InFrame(pl.feet, e, s_pcenter, fovy, 0.65f) &&
        (!target || (InFrame(e_feet, e, s_pcenter, fovy, 0.9f) &&
                     InFrame(e_top, e, s_pcenter, fovy, 0.9f)))) {
      need = r;
      break;
    }
    need = r;
  }
  // never closer than at the A press; out fast, back in slowly
  need = std::max(need, s_p_r0);
  s_p_r += (need - s_p_r) * (need > s_p_r ? 0.5f : 0.08f);
  cSGlobe d;
  d.Val(s_p_r, s_plat, s_pyaw);
  *center = s_pcenter;
  *eye = WallEye(s_pcenter, d);
}

// ---- the lock-on's start (CAMERA 2026-11-22) ----
// WW's lock-on turns its yaw by 0.15 of the way to its goal from the first
// frame (tww lockonCamera: m108 == 0 -> 0.15): from rest straight to 18 degrees
// and the eye 146 units in one frame when the enemy is off to the side (lab
// A0), the "swings in fast" of the user's report. TP Link's own lock-on start
// in the same spots (lab A0_tp, main's ruling D52: no faster than TP's): its
// yaw speeds up by at most 1.5-1.8 degrees a frame each frame and peaks at the
// swing / 14.3 (144 degrees: 10 a frame, 121: 8.5), over about 22 frames. Here
// the view on screen follows the lock-on's own view (which runs untouched
// underneath) from the view on screen when L was pressed, for at most 1 s
// (main's ruling D63):
// - yaw, one rule throughout: speed wanted = 15 % of the angle still to go,
//   plus the lock-on view's own speed weighted in over the last 10 degrees (so
//   they meet without a turn back); the speed changes by at most kStartAcc a
//   frame and stays under kStartVmax (TP's ramp and peak); a step longer than
//   the angle to go (same sign) lands on the lock-on's view and the speed
//   carries on;
// - latitude / distance / field of view ease 25 % a frame; the centre (moving
//   with Link) a quarter of its gap a frame, its speed changing by at most
//   kCenterAcc a frame;
// - while the yaw is still turning, his head and feet are kept inside 85 % of
//   the frame by an offset of the centre that moves at most 4 units a frame
//   (and back to nothing once the yaw has caught up);
// - it ends once all of those have caught up (the keep-inside offset back to
//   nothing); from 0.7 s the gap to the lock-on's view closes along a
//   smoothstep and it ends at 1 s whatever. After it, WW's own framing rules
//   (also its strafe framing).
// Also on a change of target (or the target lost / found while L stays held). A
// re-press of L while easing into TP's view starts at the speed the view had.
// ZM_DEV_LOCKEASE="vmax,acc,k" (vmax 0 = off).
f32 s_start_vmax = 10.0f, s_start_acc = 1.5f, s_start_k = 0.15f;
const bool kStartRead = [] {
  if (const char* v = std::getenv("ZM_DEV_LOCKEASE")) {
    std::sscanf(v, "%f,%f,%f", &s_start_vmax, &s_start_acc, &s_start_k);
  }
  if (kCamOld) {
    s_start_vmax = 0.0f;
  }
  return true;
}();
// (frames: blended into the lock-on's view from 0.7 s, ended at 1 s)
constexpr int kFollowBlend = 21, kFollowMax = 30;
// the keep-inside offset's change a frame, at most
constexpr f32 kKeepStep = 4.0f;
// the centre's speed change a frame / its speed, at most (units)
constexpr f32 kCenterAcc = 3.0f, kCenterVmax = 40.0f;
struct Follow {
  bool on = false;
  int frames = 0;
  cXyz c;     // its eased centre (without the keep-inside offset)
  cXyz keep;  // the keep-inside offset
  cXyz cv;    // its centre's speed (on top of his)
  cSGlobe d;  // centre -> eye on screen (unblocked)
  f32 fovy = 55.0f;
  f32 vel = 0.0f;  // its yaw speed (degrees a frame)
  cXyz last_pl;    // his attention point last frame (the centre moves with him)
  cSAngle alg_u;   // the lock-on view's yaw last frame (its own speed)
} s_fol;
// The lock-on target last frame (a new one starts the follow again).
const fopAc_ac_c* s_last_target = nullptr;
bool s_fol_out = false;  // the follow is easing into TP's view (the lock ended)
// the shown view's last yaw step (the follow starts at that speed)
f32 s_shown_yaw_step = 0.0f;
f32 s_shown_yaw_prev = 0.0f;

// Starts the follow from the view on screen (centre c, direction d, fovy), his
// attention point pl and a yaw speed vel. Does nothing while it is off
// (s_start_vmax 0).
void FollowStart(const cXyz& c, const cSGlobe& d, f32 fovy, const cXyz& pl,
                 f32 vel) {
  if (s_start_vmax <= 0.0f) {
    return;
  }
  s_fol.on = true;
  s_fol.frames = 0;
  s_fol.c = c;
  s_fol.keep = cXyz(0.0f, 0.0f, 0.0f);
  s_fol.cv = cXyz(0.0f, 0.0f, 0.0f);
  s_fol.d = d;
  s_fol.fovy = fovy;
  s_fol.vel = vel;
  s_fol.last_pl = pl;
  s_fol.alg_u = d.U();
}

// The real screen's width / height (the view's last projection; the lab window
// is 1.22, 4:3 is 1.33)
f32 ScreenAspect() {
  const view_class* v = dComIfGd_getView();
  if (v != nullptr && v->projMtx[0][0] > 0.0001f) {
    return std::max(0.5f, std::min(1.33f, v->projMtx[1][1] / v->projMtx[0][0]));
  }
  return 1.33f;
}
// p is inside `lim` of the real screen each way (aspect: its width / height).
bool InScreen(const cXyz& p, const cXyz& eye, const cXyz& center, f32 fovy,
              f32 lim, f32 aspect) {
  f32 x, y;
  if (!ViewNdc(p, eye, center, fovy, &x, &y)) {
    return false;
  }
  x *= 1.33f / aspect;  // (ViewNdc's width is 4:3)
  return std::fabs(x) < lim && std::fabs(y) < lim;
}

// One frame of the follow toward the lock-on's view (c1, d1, fovy1); false once
// it has ended (then off)
bool FollowStep(const cXyz& c1, const cSGlobe& d1, f32 fovy1,
                const WwLockonPlayer& pl, cXyz* c, cXyz* eye, cSGlobe* dir,
                f32* fovy) {
  Follow& f = s_fol;
  f.c += pl.attn_pos - f.last_pl;  // with him
  f.last_pl = pl.attn_pos;
  ++f.frames;
  // yaw
  const f32 alg_vel = (d1.U() - f.alg_u).Degree();
  f.alg_u = d1.U();
  const f32 dy = (d1.U() - f.d.U()).Degree();
  const f32 near = std::max(0.0f, std::min(1.0f, 1.0f - std::fabs(dy) / 10.0f));
  const f32 want = std::max(
      -s_start_vmax, std::min(s_start_vmax, s_start_k * dy + near * alg_vel));
  f.vel += std::max(-s_start_acc, std::min(s_start_acc, want - f.vel));
  f32 step = f.vel;
  // lands on it; the speed carries on
  if (step * dy > 0.0f && std::fabs(step) > std::fabs(dy)) {
    step = dy;
  }
  cSAngle yaw = f.d.U() + cSAngle(step);
  cSAngle lat = f.d.V() + (d1.V() - f.d.V()) * 0.25f;
  f32 r = f.d.R() + (d1.R() - f.d.R()) * 0.25f;
  f.fovy += (fovy1 - f.fovy) * 0.25f;
  // the centre (on top of his own move): a quarter of the gap a frame, its
  // speed changing by at most kCenterAcc a frame
  {
    const cXyz gap = c1 - f.c;
    cXyz want_v = gap * 0.25f;
    const f32 wl = want_v.abs();
    if (wl > kCenterVmax) {
      want_v *= kCenterVmax / wl;
    }
    cXyz dv = want_v - f.cv;
    const f32 dvl = dv.abs();
    if (dvl > kCenterAcc) {
      dv *= kCenterAcc / dvl;
    }
    f.cv += dv;
    cXyz cstep = f.cv;
    const f32 gl = gap.abs();
    // (lands; speed carries on)
    if (cstep.abs() > gl &&
        (cstep.x * gap.x + cstep.y * gap.y + cstep.z * gap.z) > 0.0f) {
      cstep = gap;
    }
    f.c += cstep;
  }
  // from 0.7 s: blended into the lock-on's view, the gap closing along a
  // smoothstep, there at 1 s
  if (f.frames > kFollowBlend) {
    auto smooth = [](f32 n) { return n * n * (3.0f - 2.0f * n); };
    const f32 span = static_cast<f32>(kFollowMax - kFollowBlend);
    const f32 n1 = std::min(1.0f,
                            static_cast<f32>(f.frames - kFollowBlend) / span),
              n0 = static_cast<f32>(f.frames - kFollowBlend - 1) / span;
    const f32 b =
        n1 >= 1.0f ? 1.0f : 1.0f - (1.0f - smooth(n1)) / (1.0f - smooth(n0));
    yaw = yaw + (d1.U() - yaw) * b;
    lat = lat + (d1.V() - lat) * b;
    r += (d1.R() - r) * b;
    f.fovy += (fovy1 - f.fovy) * b;
    f.c += (c1 - f.c) * b;
    f.keep *= 1.0f - b;
  }
  f.d.Val(r, lat, yaw);
  // his head and feet inside 85 % of the frame while the yaw turns: the offset
  // it takes, reached at kKeepStep a frame
  const bool turning = std::fabs((d1.U() - f.d.U()).Degree()) > 0.3f ||
                       std::fabs(f.vel - alg_vel) > 0.3f;
  cXyz keep_want(0.0f, 0.0f, 0.0f);
  if (turning && f.frames <= kFollowBlend) {
    const f32 aspect = ScreenAspect();
    const cXyz mid = (pl.head + pl.feet) * 0.5f;
    cXyz cc = f.c + f.keep;
    for (int i = 0; i < 12; ++i) {
      const cXyz e = cc + f.d.Xyz();
      if (InScreen(pl.head, e, cc, f.fovy, 0.85f, aspect) &&
          InScreen(pl.feet, e, cc, f.fovy, 0.85f, aspect)) {
        break;
      }
      cc += (mid - cc) * 0.2f;
    }
    keep_want = cc - f.c;
  }
  const cXyz dk = keep_want - f.keep;
  const f32 dkl = dk.abs();
  f.keep += dkl > kKeepStep ? dk * (kKeepStep / dkl) : dk;
  const cXyz cs = f.c + f.keep;
  *c = cs;
  *dir = f.d;
  *fovy = f.fovy;
  cXyz e = cs + f.d.Xyz();
  cXyz cross;
  // (as the lock-on view: in front of walls)
  if (LineBg(cs, e, &cross)) {
    e = WallFront(cs, cross, e);
  }
  *eye = e;
  const bool there =
      f.frames >= kFollowMax ||
      (!turning && std::fabs((d1.V() - f.d.V()).Degree()) < 0.3f &&
       std::fabs(d1.R() - f.d.R()) < 2.0f && (c1 - f.c).abs() < 2.0f &&
       f.cv.abs() < 1.0f && f.keep.abs() < 1.0f &&
       std::fabs(fovy1 - f.fovy) < 0.2f);
  if (there) {
    f.on = false;
  }
  return !there;
}
}  // namespace

// ---- keeping him in frame (CAMERA 2026-11-22, main D77) ----
// The port runs WW's "player not in sight" framing (the hidden mode: yaw
// circling +-15, distance x0.75, centre +25) whenever he leaves the screen
// (7bca79b: launched enemies dragged the view away from him). At the screen's
// edge it snapped 100 units / 8 degrees every few frames (strafing far from the
// enemy, lab T3c), and a smoothed version rocked (critic r2). Now:
// - near the edge (head or feet past kEdgeOut of the real screen, the view on
//   screen) a centre bias toward him builds at most kBiasStep units a frame, is
//   held kBiasHold frames once he is back inside, then fades at kBiasFade a
//   frame; the view only slides, it does not turn;
// - the hidden mode runs only as the last resort: his attention point (WW's
//   test point) fully off the view on screen, or a wall between, for more than
//   kLastResortFrames frames; it ends when that point is back inside
//   kLastResortIn; its changes are rate-limited as the follow's (yaw speed
//   change <= 1.5 deg/frame each frame, <= 10; centre speed change <= 6
//   units/frame, <= 60; latitude speed change <= 0.5, <= 4; distance <= 6 a
//   frame).
// ZM_DEV_CAMOLD=1: the old behaviour.
constexpr f32 kEdgeOut = 0.9f, kBiasStep = 4.0f, kBiasFade = 1.5f;
constexpr int kBiasHold = 30, kLastResortFrames = 10;
constexpr f32 kLastResortIn = 0.8f, kRecStep = 6.0f, kRecCenterVmax = 60.0f;
namespace {
cXyz s_bias;          // the centre bias toward him
int s_bias_hold = 0;  // frames it is still held
int s_off_n = 0;  // frames his attention point has been off the view on screen
bool s_last_resort = false;  // the hidden mode runs
constexpr int kLastResortHold = 30;
int s_lr_hold = 0;       // after it: frames its yaw is still held
f32 s_lr_cap = 10.0f;    // the limiter's yaw speed cap (grows back after it)
bool s_rec_lim = false;  // its limiter is on (hidden, or catching up after it)
int s_rec_calm = 0;      // frames the limiter has not had to clamp
// the view's yaw / latitude speed (degrees a frame)
f32 s_rec_vel = 0.0f, s_rec_vv = 0.0f;
cXyz s_rec_cv;  // the centre's speed (from him)

// p on the real screen (x scaled to the window's width; 9 = behind the eye)
f32 ScreenOut(const cXyz& p, const cXyz& eye, const cXyz& center, f32 fovy) {
  f32 x, y;
  if (!ViewNdc(p, eye, center, fovy, &x, &y)) {
    return 9.0f;
  }
  return std::max(std::fabs(x * 1.33f / ScreenAspect()), std::fabs(y));
}

// The edge bias, one frame, on the view about to be shown (c, e): moved with it
void EdgeBias(const WwLockonPlayer& pl, f32 fovy, bool allowed, cXyz* c,
              cXyz* e) {
  cXyz want(0.0f, 0.0f, 0.0f);
  f32 step = kBiasFade;
  if (allowed) {
    const cXyz cc0 = *c + s_bias, ee0 = *e + s_bias;
    const f32 worst = std::max(ScreenOut(pl.head, ee0, cc0, fovy),
                               ScreenOut(pl.feet, ee0, cc0, fovy));
    if (worst > kEdgeOut) {
      const cXyz mid = (pl.head + pl.feet) * 0.5f;
      cXyz cc = cc0;
      for (int i = 0; i < 12; ++i) {
        const cXyz ee = cc + (*e - *c);
        if (ScreenOut(pl.head, ee, cc, fovy) < 0.85f &&
            ScreenOut(pl.feet, ee, cc, fovy) < 0.85f) {
          break;
        }
        cc += (mid - cc) * 0.2f;
      }
      want = cc - *c;
      // (a close camera needs more: 480 / its distance, up to 4x - critic d77
      // cave tunnel, the camera ~150 from him)
      step = kBiasStep *
             std::max(1.0f,
                      std::min(4.0f, 480.0f / std::max(1.0f, (*e - *c).abs())));
      s_bias_hold = kBiasHold;
    } else if (s_bias_hold > 0) {
      --s_bias_hold;
      want = s_bias;
    }
  }
  const cXyz d = want - s_bias;
  const f32 l = d.abs();
  s_bias += l > step ? d * (step / l) : d;
  *c += s_bias;
  *e += s_bias;
  cXyz cross;
  // (as the lock-on view: in front of walls)
  if (s_bias.abs() > 0.5f && LineBg(*c, *e, &cross)) {
    *e = WallFront(*c, cross, *e);
  }
}
}  // namespace

namespace {
// (see kHideIn) the eye about to be shown; allowed = false: never hidden (TP's
// own view, s_tight)
void HideCheck(const cXyz& e, const cXyz& c, const WwLockonPlayer& pl,
               bool allowed) {
  const f32 eye_near = SegDist(e, pl.feet, pl.head);
  s_clear_n = eye_near > kHideOut ? s_clear_n + 1 : 0;
  if (s_clear_n >= kShowAfter) {
    s_hide_armed = true;
  }
  if (!s_hiding) {
    if (allowed && s_hide_armed && eye_near < kHideIn) {
      s_hiding = true;
      s_hide_n = 0;
    }
  } else if (!allowed || s_clear_n >= kShowAfter || eye_near > kShowFar) {
    s_hiding = false;
  } else if (s_hide_n >= kHideMax) {
    // (capped: drawn until the eye has been clear again)
    s_hiding = false;
    s_hide_armed = false;
    ::zm::Dev("lockcam: hide capped at {} frames, eye {:.0f} from his body",
              kHideMax, eye_near);
  }
  if (s_hiding) {
    ++s_hide_n;
    s_hide_frame = static_cast<int>(g_Counter.mCounter0);
    ::zm::Dev(
        "lockcam: hide him, eye {:.0f} from his body (lift {:.0f} deg, distance {:.0f})",
        eye_near, s_lock_lift, (e - c).abs());
  }
}
}  // namespace
// The parry framing's state (PCAM_*). (ZM_DEV_PARRYCAMTRACE, parry.inc)
int WwLockonParryMode() { return s_pmode; }
// (tp_player_hooks.cc: his draw; see kHideIn)
bool WwLockonHidesLink() {
  return s_hide_frame == static_cast<int>(g_Counter.mCounter0);
}

// Lab ZM_DEV_CAMTRACE=1: every game frame he is locked on (WW Link or TP Link),
// the view as TP stores it for drawing (eye, centre, yaw, fovy), the player's
// feet, the lock-on target's attention point, and this camera's state (on /
// hidden / side / parry mode) - for frame-to-frame smoothness, not just where
// it ends up.
namespace {
// This camera's state for the trace, from the frames it ran (frame: g_Counter).
struct LockDbg {
  int frame = -1;
  bool hidden = false;
  int side = 0;
  f32 base_y = 0, off_r = 0, off_v = 0, off_u = 0, reach = 0, tgt_v = 0,
      cushion = 0;
  bool ground = true;
} s_dbg;
}  // namespace
void WwLockonTrace(const camera_class* c) {
  // ZM_DEV_SHAKETRACE=1: TP's screen shake on the view (dCamera_c mShake),
  // every frame it is not ~0
  static const bool kDevShakeTraceOn =
      std::getenv("ZM_DEV_SHAKETRACE") != nullptr;
  if (kDevShakeTraceOn && c != nullptr) {
    const cXyz& sh =
        (static_cast<const camera_process_class*>(c))->mCamera.mShake.mEyeShake;
    if (sh.abs() > 0.05f) {
      ::zm::Dev("shaketrace: eye shake ({:.2f},{:.2f},{:.2f}) size {:.2f}",
                sh.x, sh.y, sh.z, sh.abs());
    }
  }
  // ZM_DEV_CAMTRACE=2: every frame, locked or not (the frame before the L
  // press, the hand-back into TP's camera)
  static const int kDevCamTraceOn = [] {
    const char* v = std::getenv("ZM_DEV_CAMTRACE");
    return v ? std::max(1, std::atoi(v)) : 0;
  }();
  if (!kDevCamTraceOn || c == nullptr) {
    return;
  }
  dAttention_c* attn = dComIfGp_getAttention();
  static int s_lock_f = 0;
  const bool lock = attn && attn->Lockon();
  s_lock_f = lock ? s_lock_f + 1 : 0;
  if (!attn || (!lock && kDevCamTraceOn < 2)) {
    return;
  }
  const fopAc_ac_c* pl = dComIfGp_getPlayer(0);
  const fopAc_ac_c* tg = attn->LockonTruth() ? attn->LockonTarget(0) : nullptr;
  const cXyz& e = c->view.lookat.eye;
  const cXyz& ce = c->view.lookat.center;
  const f32 yaw =
      static_cast<f32>(cM_atan2s(e.x - ce.x, e.z - ce.z)) * (180.0f / 32768.0f);
  const bool ww = s_dbg.frame == static_cast<int>(g_Counter.mCounter0);
  // his head top and feet on screen as drawn (1 = the screen's edge; 9 = behind
  // the eye): WW Link's body, else TP Link's; across from the view's own aspect
  // (its last projection)
  cXyz head, feet;
  WwLockonPlayer me;
  if (WwReadLockonPlayer(&me)) {
    head = me.head;
    feet = me.feet;
  } else if (pl) {
    head = (static_cast<const daPy_py_c*>(pl))->getHeadTopPos();
    feet = pl->current.pos;
  }
  const f32 aspect = c->view.projMtx[0][0] > 0.0001f
                         ? c->view.projMtx[1][1] / c->view.projMtx[0][0]
                         : c->view.aspect;
  auto ndc = [&](const cXyz& p, f32* x, f32* y) {
    *x = *y = 9.0f;
    cXyz fwd = ce - e;
    const f32 fl = fwd.abs();
    if (fl < 1.0f) {
      return;
    }
    fwd *= 1.0f / fl;
    cXyz right(-fwd.z, 0.0f, fwd.x);
    const f32 rl = right.abs();
    if (rl < 0.001f) {
      return;
    }
    right *= 1.0f / rl;
    const cXyz up(right.y * fwd.z - right.z * fwd.y,
                  right.z * fwd.x - right.x * fwd.z,
                  right.x * fwd.y - right.y * fwd.x);
    const cXyz d = p - e;
    const f32 z = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
    if (z <= 1.0f) {
      return;
    }
    const f32 t = std::tan(c->view.fovy * 0.5f * 0.017453293f);
    *x = (d.x * right.x + d.y * right.y + d.z * right.z) / (z * t * aspect);
    *y = -(d.x * up.x + d.y * up.y + d.z * up.z) / (z * t);
  };
  f32 hx, hy, fx, fy;
  ndc(head, &hx, &hy);
  ndc(feet, &fx, &fy);
  ::zm::Dev(
      "camtrace: eye ({:.1f},{:.1f},{:.1f}) ctr ({:.1f},{:.1f},{:.1f}) yaw {:.2f} fovy {:.1f} pl ({:.1f},{:.1f},{:.1f}) tg ({:.1f},{:.1f},{:.1f}) "
      "ww {} hid {} side {} pm {} | baseY {:.1f} off R {:.1f} V {:.2f} U {:.2f} reach {:.1f} tgtV {:.2f} gnd {} cush {:.2f} "
      "| hd {:.2f},{:.2f} ft {:.2f},{:.2f} lock {} lf {} L {} asp {:.2f} bo {} fo {} bias {:.0f} lr {} hide {} lift {:.1f} room {:.0f} tk {:.2f}",
      e.x, e.y, e.z, ce.x, ce.y, ce.z, yaw, c->view.fovy,
      pl ? pl->current.pos.x : 0.0f, pl ? pl->current.pos.y : 0.0f,
      pl ? pl->current.pos.z : 0.0f, tg ? tg->attention_info.position.x : 0.0f,
      tg ? tg->attention_info.position.y : 0.0f,
      tg ? tg->attention_info.position.z : 0.0f, static_cast<int>(ww),
      static_cast<int>(ww && s_dbg.hidden), ww ? s_dbg.side : -1, s_pmode,
      s_dbg.base_y, s_dbg.off_r, s_dbg.off_v, s_dbg.off_u, s_dbg.reach,
      s_dbg.tgt_v, static_cast<int>(s_dbg.ground), s_dbg.cushion, hx, hy, fx,
      fy, static_cast<int>(lock), s_lock_f,
      static_cast<int>(mDoCPd_c::getHoldL(PAD_1) != 0), aspect, s_blend_out,
      static_cast<int>(s_fol.on), s_bias.abs(), static_cast<int>(s_last_resort),
      static_cast<int>(WwLockonHidesLink()), s_lock_lift, s_room, s_tight_k);
}

// Called after TP's camera ran: true = the view was replaced with Wind Waker's
// lock-on view
bool WwLockonCamera(dCamera_c* cam) {
  // s_last_eye / s_last_center / s_last_fovy: the view on screen last frame
  // (this camera's or TP's)
  static int s_last_frame = -10;
  const int now = static_cast<int>(g_Counter.mCounter0);
  // (a frame the camera did not run for - a hit stop, a stalled frame - keeps
  // it: critic r2, a relock after a kill started from TP's swung view)
  const int gap = now - s_last_frame;
  const bool last_fresh = gap >= 1 && gap <= 6;
  s_last_frame = now;
  // the shown view's last yaw step (the follow starts at that speed: a re-press
  // while easing into TP's view)
  {
    const f32 y = static_cast<f32>(cM_atan2s(s_last_eye.x - s_last_center.x,
                                             s_last_eye.z - s_last_center.z)) *
                  (180.0f / 32768.0f);
    f32 d = y - s_shown_yaw_prev;
    while (d > 180.0f) {
      d -= 360.0f;
    }
    while (d < -180.0f) {
      d += 360.0f;
    }
    s_shown_yaw_step = last_fresh ? d / static_cast<f32>(gap) : 0.0f;
    s_shown_yaw_prev = y;
  }
  WwLockonPlayer pl;
  dAttention_c* attn = dComIfGp_getAttention();
  if (!attn || !attn->Lockon() || !WwReadLockonPlayer(&pl)) {
    WwLockonPlayer me;
    const bool has_me = WwReadLockonPlayer(&me);
    if (s_active) {
      s_blend_out = kBlendOutFrames;
      // into TP's view with the follow (critic r2: the blend started from rest,
      // then reached 19 deg/frame)
      s_fol_out = false;
      if (has_me && !kCamOld && s_pmode == kPcamOff && s_start_vmax > 0.0f) {
        FollowStart(s_last_center, cSGlobe(s_last_eye - s_last_center),
                    s_last_fovy, me.attn_pos, s_shown_yaw_step);
        s_fol_out = true;
        s_blend_out = 0;
      }
      s_bias = cXyz(0.0f, 0.0f, 0.0f);
      s_bias_hold = 0;
      s_out.on = false;  // (the hand-back's own eye from here)
      s_last_resort = false;
      s_off_n = 0;
      s_lr_hold = 0;
      s_lr_cap = 10.0f;
    }
    // the lock ended in or after a parry: into TP's view the same way
    if (s_active && s_pmode != kPcamOff) {
      if (s_pmode == kPcamMove) {
        s_ec = s_pcenter;
        s_ec_v =
            // (the move's own centre speed carries on into the ease)
            s_pc_step;
        s_eck_v = cXyz(0.0f, 0.0f, 0.0f);
        s_ed.Val(s_p_r, s_plat, s_pyaw);
        s_yaw_vel = 0.0f;
      }
      s_pmode = kPcamEaseTp;
      s_pframes = 0;
    }
    s_active = false;
    if (s_fol_out) {
      if (has_me && s_fol.on) {
        cXyz c, e;
        cSGlobe d;
        f32 f;
        FollowStep(cam->mCenter, cSGlobe(cam->mEye - cam->mCenter), cam->mFovy,
                   me, &c, &e, &d, &f);
        if (!kCamOld) {
          LimitEyeOut(c, &e, d.R(), last_fresh);
          // (the safety net in the hand-back too: L let go against a wall)
          HideCheck(e, c, me, !s_tight);
        }
        cam->mEye = s_last_eye = e;
        cam->mCenter = s_last_center = c;
        cam->mFovy = s_last_fovy = f;
        return true;
      }
      s_fol_out = false;
      s_fol.on = false;
    }
    // the wall state ends with the lock (or its hand-back): critic d80 nit, the
    // hide's hold carried on
    HideReset();
    s_tight = false;
    s_tight_k = 0.0f;
    s_tight_clear_n = 0;
    s_out.on = false;
    if (s_pmode == kPcamEaseTp) {
      s_blend_out = 0;
      if (EaseView(cam->mCenter, cSGlobe(cam->mEye - cam->mCenter), s_pframes++,
                   has_me ? &me : nullptr, s_last_fovy) ||
          s_pframes > kParryEaseMax) {
        s_pmode = kPcamOff;
        s_lift = 0.0f;
      }
      s_last_center = s_ec;
      s_last_eye = WallEye(s_ec, s_ed);
      s_last_fovy += (cam->mFovy - s_last_fovy) * 0.15f;
      cam->mEye = s_last_eye;
      cam->mCenter = s_last_center;
      cam->mFovy = s_last_fovy;
      return true;
    }
    // ease from the last lock-on view into TP's (smoothstep)
    if (s_blend_out > 0) {
      const f32 t = 1.0f - static_cast<f32>(s_blend_out) /
                               static_cast<f32>(kBlendOutFrames + 1);
      const f32 k = t * t * (3.0f - 2.0f * t);
      s_last_eye += (cam->mEye - s_last_eye) * k;
      s_last_center += (cam->mCenter - s_last_center) * k;
      s_last_fovy += (cam->mFovy - s_last_fovy) * k;
      cam->mEye = s_last_eye;
      cam->mCenter = s_last_center;
      cam->mFovy = s_last_fovy;
      --s_blend_out;
      return true;
    }
    s_last_eye = cam->mEye;  // (TP's own view on screen)
    s_last_center = cam->mCenter;
    s_last_fovy = cam->mFovy;
    return false;
  }
  // entering: from the view TP's camera has (WW: mode change keeps mViewCache)
  if (!s_active) {
    s_active = true;
    s_fol_out = false;
    s_lock_lift = 0.0f;  // (the view on screen it starts from has it already)
    s_lift_since_lower = 99;
    s_lift_lowering = false;
    // from the view on screen last frame (WW: a mode change keeps mViewCache):
    // TP's, or (L pressed again while easing into TP's) the eased one. Not TP's
    // view of this frame: TP's camera reacts to L itself (with no target it
    // cuts behind him: 46 degrees in a frame, lab B0_tp) and the eased one's
    // re-press popped TP's view in for a frame.
    const bool blending = last_fresh && !kCamOld;
    s_view.center = blending ? s_last_center : cam->mCenter;
    s_view.eye = blending ? s_last_eye : cam->mEye;
    s_view.dir.Val(s_view.eye - s_view.center);
    s_view.fovy = blending ? s_last_fovy : cam->mFovy;
    // from his first-person aim (Z pressed while aiming): that eye is inside
    // his head, Link is never in sight from it and the recovery below spun the
    // camera round him (user). Start behind him at the style's distance
    // instead.
    if ((s_view.eye - pl.attn_pos).abs() < 120.0f) {
      const f32 r = (kLL01[kP13] + kLL01[kP14]) * 0.5f;
      s_view.center = pl.attn_pos;
      s_view.dir.Val(r, LockonLatitude(1.0f), cSAngle(cSAngle(pl.yaw).Inv()));
      s_view.eye = s_view.center + s_view.dir.Xyz();
      s_fol.on = false;  // (a cut out of first person, as before)
    } else {
      // (see Follow)
      FollowStart(s_view.center, s_view.dir, s_view.fovy, pl.attn_pos,
                  blending ? s_shown_yaw_step : 0.0f);
    }
    s_last_target = attn->LockonTruth() ? attn->LockonTarget(0) : nullptr;
    s_work = Work();
    s_work.base = s_view.center;
    s_work.offset.Val(s_view.center - pl.attn_pos);
    s_work.w4 = s_work.w3 = 0.0f;
    s_work.cushion = kBaseCushion;
    s_user = false;
    s_turn_speed = 0.0f;
  }
  // his parry: from the A press (WW sets status0 UNK2 in the move's init), the
  // shown view as it is
  //
  // (locked on again while easing into TP's view)
  if (s_pmode == kPcamEaseTp) {
    s_pmode = kPcamEase;
  }
  if (kParryCamOn && pl.parry && s_pmode != kPcamMove) {
    // (unblocked by walls)
    const cSGlobe shown(s_pmode == kPcamOff ? (s_fol.on ? s_fol.d : s_view.dir)
                                            : s_ed);
    s_pframes = 0;
    s_pyaw = shown.U();
    s_plat = cSAngle(std::max(10.0f, std::min(35.0f, shown.V().Degree())));
    s_p_r = s_p_r0 = std::max(300.0f, shown.R());
    // the shown centre: s_view's (last frame's, or TP's at the lock's first
    // frame) or the ease's. Not s_last_center: on a lock's first frame that is
    // still the previous lock's last centre - or (0,0,0) before the first lock:
    // a parry within a frame of L looked from the world's origin and lost him
    // for 6 frames (CAMERA 2026-11-22, main_oc.log)
    s_pcenter = kCamOld               ? s_last_center
                : s_pmode == kPcamOff ? (s_fol.on ? s_fol.c : s_view.center)
                                      : s_ec;
    // (the lock-on view's lift carries on)
    if (s_pmode == kPcamOff) {
      s_lift = s_lock_lift;
    }
    s_fol.on = false;  // (the parry's view takes over from the shown one)
    s_pmode = kPcamMove;
  } else if (s_pmode == kPcamMove && !pl.parry) {
    s_pmode = kPcamEase;
    s_pframes = 0;
    s_ec = s_pcenter;
    // (the move's own centre speed carries on into the ease)
    s_ec_v = s_pc_step;
    s_eck_v = cXyz(0.0f, 0.0f, 0.0f);
    s_ed.Val(s_p_r, s_plat, s_pyaw);
    s_yaw_vel = 0.0f;
  }
  const f32 p4 = kLL01[kP4], p3 = kLL01[kP3];
  fopAc_ac_c* target = attn->LockonTruth() ? attn->LockonTarget(0) : nullptr;
  // another target (L again with several in reach): the lock-on view re-aims at
  // once (WW restarts its mode there - the attention flags this port leaves
  // out): eased the same way from the view on screen
  //
  // (also a target lost / found while locked)
  if (target != s_last_target && !s_fol.on && s_pmode == kPcamOff && !s_user) {
    FollowStart(s_view.center, s_view.dir, s_view.fovy, pl.attn_pos,
                s_shown_yaw_step);
  }
  s_last_target = target;

  f32 release_dist = attn->LockonReleaseDistanse();
  f32 h_dist = 10000.0f;
  f32 ratio;
  cSGlobe to_target;
  if (pl.wall_hide) {
    to_target.Val(kParallelDist, cSAngle::_0, cSAngle(cSAngle(pl.yaw).Inv()));
    ratio = 1.0f;
    target = nullptr;
  } else if (target) {
    const cXyz tp = target->attention_info.position;
    to_target.Val(tp - pl.attn_pos);
    ratio = std::min(1.0f, to_target.R() / release_dist);
    h_dist = XzDist(tp, pl.attn_pos);
  } else {
    to_target.Val(kParallelDist, cSAngle::_0, cSAngle(pl.yaw));
    ratio = 1.0f;
  }

  cSAngle yaw_to_target = to_target.U();
  cSAngle lon = LockonLongitude(ratio);
  if (s_work.frames < kM0B0 && !s_work.settled) {
    lon *= static_cast<f32>(s_work.frames) / static_cast<f32>(kM0B0);
  } else if (s_work.frames >= kM0B0) {
    s_work.settled = true;
  }
  cSAngle rel = cSAngle(s_view.dir.U().Inv()) - yaw_to_target;
  if (rel < cSAngle::_0) {
    s_work.side = 0;
    yaw_to_target -= lon;
    // tww reads 'local_25c = -acStack_254' (the negated world yaw to the
    // target) in this Nonmatching function: the framing then depended on which
    // way the world faced (user: inconsistent, Link off screen). The angle off
    // the camera's facing is meant, mirrored onto the positive side.
    rel = -rel;
  } else {
    s_work.side = 1;
    yaw_to_target += lon;
  }

  const cXyz player_pos = pl.attn_pos;
  bool hidden = false;
  // Link off screen: WW's recovery (tww: under its wall-correction flags
  // 0x80080 only; here always - user: when an enemy is launched the camera
  // follows it and Link is lost) Its turn (below) circles him at a fixed rate
  // (target = its own opposite + 15 deg) until he is seen; tww then keeps
  // circling for 60 frames and for as long as the main stick rests (m388) -
  // harmless under GameCube's wall flags, but here it span round him without
  // end (user). It circles only while he is out of sight or behind a wall.
  if (kCamOld) {
    if (!PointInSight(player_pos, s_view.eye, s_view.center, s_view.fovy)) {
      if (s_work.hidden == 0) {
        s_work.hide_side = s_work.side == 1 ? 0 : 1;
      }
      hidden = true;
    }
    if (LineBg(s_view.center, player_pos) &&
        LineBg(s_view.eye, s_view.center)) {
      if (s_work.hidden == 0) {
        s_work.hide_side = s_work.side == 1 ? 0 : 1;
      }
      hidden = true;
    }
  } else {  // (see s_last_resort): on the view on screen
    const f32 out =
        ScreenOut(player_pos, s_last_eye, s_last_center, s_last_fovy);
    const bool walled =
        LineBg(s_last_center, player_pos) && LineBg(s_last_eye, s_last_center);
    s_off_n = (out > 1.0f || walled) ? s_off_n + 1 : 0;
    if (!s_last_resort && s_off_n > kLastResortFrames) {
      s_last_resort = true;
      s_work.hide_side = s_work.side == 1 ? 0 : 1;
    } else if (s_last_resort && out < kLastResortIn && !walled) {
      s_last_resort = false;
      // (its yaw held, then eased back: critic d77, the cave tunnel's pendulum)
      s_lr_hold = kLastResortHold;
      s_lr_cap = 0.0f;
    }
    hidden = s_last_resort;
    if (hidden) {
      s_rec_lim = true;
    }
  }
  s_work.hidden = hidden ? 1 : 0;
  s_dbg.frame = static_cast<int>(g_Counter.mCounter0);
  s_dbg.hidden = hidden;
  s_dbg.side = s_work.side;
  const f32 c_stick_keep = 1.0f - std::fabs(mDoCPd_c::getSubStickY(PAD_1));

  const f32 cush = pl.on_ground ? kBaseCushion : kJumpCushion;
  s_work.cushion += (cush - s_work.cushion) * kCusCus;
  s_work.base.x = player_pos.x;
  s_work.base.z = player_pos.z;
  const f32 center_h = LockonCenterHeight(ratio) + (hidden ? 25.0f : 0.0f);
  s_work.base.y += s_work.cushion * ((player_pos.y + center_h) - s_work.base.y);

  const f32 near5 = to_target.R() * 0.05f;
  f32 reach;
  if (target) {
    const f32 c1 = rel.Cos();
    const f32 c2 = cSAngle(to_target.V() * 1.3f).Cos();
    reach = (to_target.R() - near5 * 2.0f) *
            std::fabs((std::fabs(c1) < std::fabs(c2) ? c1 : c2) * -0.5f + 0.5f);
  } else {
    reach = to_target.R() * std::fabs(rel.Cos() * -0.5f + 0.5f);
  }

  const cXyz prev_offset = s_work.offset.Xyz();
  const cSGlobe prev_dir = s_view.dir;
  bool clamped = false;
  const cSAngle tgt_yaw = to_target.U();
  s_work.w3 += (p3 - s_work.w3) * kCusCus;
  s_work.w4 += (p4 - s_work.w4) * kCusCus;
  cSAngle off_u = s_work.offset.U() + (tgt_yaw - s_work.offset.U()) * s_work.w3;
  cSAngle off_v;
  f32 off_r;
  if (hidden) {
    off_r = s_work.offset.R() * 0.75f;
    off_v = s_work.offset.V() + (to_target.V() - s_work.offset.V()) * 0.05f;
  } else {
    off_r =
        s_work.offset.R() + s_work.w4 * ((reach + near5) - s_work.offset.R());
    off_v = s_work.offset.V() + (to_target.V() - s_work.offset.V()) * s_work.w3;
  }
  s_work.offset.Val(off_r, off_v, off_u);
  // (see s_last_resort) the centre's speed (from him) changes by at most
  // kRecStep a frame
  if (s_rec_lim) {
    const cXyz want = s_work.offset.Xyz() - prev_offset;
    cXyz dv = want - s_rec_cv;
    const f32 dvl = dv.abs();
    if (dvl > kRecStep) {
      dv *= kRecStep / dvl;
    }
    s_rec_cv += dv;
    const f32 vl = s_rec_cv.abs();
    if (vl > kRecCenterVmax) {
      s_rec_cv *= kRecCenterVmax / vl;
    }
    cXyz step = s_rec_cv;
    // (lands)
    if (step.abs() > want.abs() &&
        (step.x * want.x + step.y * want.y + step.z * want.z) > 0.0f) {
      step = want;
    }
    if ((step - want).abs() > 0.5f) {
      clamped = true;
    }
    s_work.offset.Val(prev_offset + step);
  } else {
    s_rec_cv = s_work.offset.Xyz() - prev_offset;
  }
  s_view.center = s_work.base + s_work.offset.Xyz();
  s_dbg.base_y = s_work.base.y;
  s_dbg.off_r = s_work.offset.R();
  s_dbg.off_v = s_work.offset.V().Degree();
  s_dbg.off_u = s_work.offset.U().Degree();
  s_dbg.reach = reach;
  s_dbg.tgt_v = to_target.V().Degree();
  s_dbg.ground = pl.on_ground;
  s_dbg.cushion = s_work.cushion;

  const cSGlobe last_eye(s_view.eye - s_view.center);
  cSAngle eye_u = s_view.dir.U();
  cSAngle eye_v = s_view.dir.V();
  const f32 last_r = s_view.dir.R();
  cSAngle lag = rel - lon;
  f32 turn;
  if (hidden) {
    const cSAngle side(s_work.hide_side == 1 ? 15.0f : -15.0f);
    eye_u += (cSAngle(s_view.dir.U().Inv()) + side - eye_u) * 0.05f;
  } else {
    if (!target) {
      turn = kM028;
    } else if (!s_work.settled) {
      if (lon == cSAngle::_0) {
        turn = 0.15f;
      } else {
        const f32 t = static_cast<f32>(s_work.frames) / static_cast<f32>(kM0B0);
        const f32 w =
            kLL01[kP21] * CustomRbRatio(-(static_cast<f32>(lag.Val()) /
                                          static_cast<f32>(lon.Val())),
                                        kCurveWeight);
        turn = w + (1.0f - t) * (kM0B4 - w);
      }
    } else if (rel.Val() < lon.Val()) {
      turn = kLL01[kP21] * CustomRbRatio(-(static_cast<f32>(lag.Val()) /
                                           static_cast<f32>(lon.Val())),
                                         kCurveWeight);
    } else {
      cSAngle lim(45.0f);
      if (lon > cSAngle(135.0f)) {
        lim = cSAngle::_180 - lon;
      }
      turn = kLL01[kP20] * RationalBezierRatio(static_cast<f32>(lag.Val()) /
                                                   static_cast<f32>(lim.Val()),
                                               kCurveWeight);
      if (h_dist < 100.0f) {
        turn *= RationalBezierRatio(h_dist / 100.0f, 1.0f);
      }
    }
    const cSAngle want = cSAngle(yaw_to_target.Inv()) - s_view.dir.U();
    eye_u += want * turn;
  }

  // Elevated/flying target framing (D117): strictly gated on both
  // s_work.offset.V() > 12 deg AND target height > 350 units above Link's feet
  // so tall ground bosses (e.g. Ganondorf duel, dy <= 318), ground enemies,
  // indoor/cave/corridor fights, and normal combat are bit-for-bit unchanged
  // (t_elev == 0).
  f32 t_elev = 0.0f;
  f32 off_v_deg = 0.0f;
  if (target && !hidden) {
    off_v_deg = s_work.offset.V().Degree();
    const f32 dy = target->attention_info.position.y - pl.feet.y;
    if (off_v_deg > 12.0f && dy > 350.0f) {
      const f32 t_ang = std::min(1.0f, (off_v_deg - 12.0f) / 33.0f);
      const f32 t_h = std::min(1.0f, (dy - 350.0f) / 200.0f);
      t_elev = t_ang * t_h;
    }
  }

  if (pl.charging) {
    if (s_work.charge_t <= kChargeTimer) {
      const f32 b = RationalBezierRatio(
          static_cast<f32>(s_work.charge_t) / static_cast<f32>(kChargeTimer),
          kChargeBRatio);
      eye_v += (cSAngle(kChargeLatitude) - eye_v) * b;
      ++s_work.charge_t;
    } else {
      eye_v = cSAngle(kChargeLatitude);
    }
  } else if (hidden) {
    // (tww's decompile reads U() here and below; latitudes from a yaw make no
    // sense in a function marked Nonmatching: the latitude V() is used)
    eye_v -= (to_target.V() * 0.7f + eye_v) * 0.1f;
  } else {
    s_work.charge_t = 0;
    if (!pl.on_ground) {
      eye_v += (last_eye.V() - eye_v) * c_stick_keep *
               std::fabs(s_view.dir.V().Cos());
    } else {
      cSAngle base_lat = LockonLatitude(ratio);
      if (t_elev > 0.0f) {
        // ~ -1 when behind Link
        const f32 align = cSAngle(s_work.offset.U() - s_view.dir.U()).Cos();
        // negative -> camera pitches UP (matches TP d_camera.cpp:5221-5227)
        const f32 elev_lat = off_v_deg * align;
        const f32 w = 0.65f * t_elev;
        // Clamp >= -18 deg so eye.y stays safely above the floor (avoids
        // LockWallEye floor-lift bounce).
        base_lat = cSAngle(
            std::max(-18.0f, base_lat.Degree() * (1.0f - w) + elev_lat * w));
      }
      eye_v += (base_lat - eye_v) * kM028;
    }
    const s16 lo = cAngle::d2s(kLatLower), hi = cAngle::d2s(kLatUpper);
    if (eye_v.Val() > hi) {
      eye_v = cSAngle(hi);
    }
    if (eye_v.Val() < lo) {
      eye_v = cSAngle(lo);
    }
  }

  // radius: eased back into the style's default range (LL01: 420-480,
  // +60*t_elev for high flying targets)
  f32 radius = last_r;
  if (hidden) {
    radius = last_r + (280.0f - last_r) * 0.05f;
  } else {
    f32 r = last_eye.R();
    if (!DefaultRadius(&r, t_elev > 0.0f ? 60.0f * t_elev : 0.0f)) {
      radius = last_r + (r - last_r) * 0.05f;
    }
  }

  // (see s_last_resort) yaw / latitude / distance: tracked always, limited
  // while s_rec_lim
  {
    const f32 want = (eye_u - prev_dir.U()).Degree();
    const f32 dv = (eye_v - prev_dir.V()).Degree();
    if (s_rec_lim) {
      s_rec_vel += std::max(-1.5f, std::min(1.5f, want - s_rec_vel));
      // after the last resort: held kLastResortHold frames, then its speed cap
      // grows 0.1 deg/frame each frame
      if (!s_last_resort && s_lr_cap < 10.0f) {
        if (s_lr_hold > 0) {
          --s_lr_hold;
        } else {
          s_lr_cap = std::min(10.0f, s_lr_cap + 0.1f);
        }
      } else if (s_last_resort) {
        s_lr_cap = 10.0f;
      }
      s_rec_vel = std::max(-s_lr_cap, std::min(s_lr_cap, s_rec_vel));
      f32 step = s_rec_vel;
      // (lands; the speed carries on)
      if (step * want > 0.0f && std::fabs(step) > std::fabs(want)) {
        step = want;
      }
      if (std::fabs(step - want) > 0.05f) {
        clamped = true;
      }
      eye_u = prev_dir.U() + cSAngle(step);
      s_rec_vv += std::max(-0.5f, std::min(0.5f, dv - s_rec_vv));
      s_rec_vv = std::max(-4.0f, std::min(4.0f, s_rec_vv));
      f32 vstep = s_rec_vv;
      if (vstep * dv > 0.0f && std::fabs(vstep) > std::fabs(dv)) {
        vstep = dv;
      }
      if (std::fabs(vstep - dv) > 0.05f) {
        clamped = true;
      }
      eye_v = prev_dir.V() + cSAngle(vstep);
      if (std::fabs(radius - prev_dir.R()) > kRecStep) {
        radius = prev_dir.R() + std::copysign(kRecStep, radius - prev_dir.R());
        clamped = true;
      }
      s_rec_calm =
          clamped || s_last_resort || s_lr_cap < 10.0f ? 0 : s_rec_calm + 1;
      if (s_rec_calm >= 3) {
        s_rec_lim = false;
      }
    } else {
      s_rec_vel = want;
      s_rec_vv = dv;
    }
  }
  s_view.dir.Val(radius, eye_v, eye_u);
  s_view.eye = s_view.center + s_view.dir.Xyz();

  // the right stick: Wind Waker's manual camera (see s_user)
  {
    // dev: flip up/down
    static const f32 kInvY = std::getenv("ZM_DEV_LOCKCAM_INVY") ? -1.0f : 1.0f;
    const f32 sx = mDoCPd_c::getSubStickX(PAD_1),
              sy = mDoCPd_c::getSubStickY(PAD_1);
    // mManualStartCThreshold
    if (!s_user && mDoCPd_c::getSubStickValue(PAD_1) > 0.3f) {
      s_user = true;
      s_user_dir.Val(s_view.eye - s_view.center);
      s_turn_speed = 0.0f;
      s_manual_center = s_view.center;
      // from the view on screen, at its speed when the stick turns the same way
      if (s_fol.on) {
        s_user_dir = s_fol.d;
        s_manual_center = s_fol.c + s_fol.keep + (pl.attn_pos - s_fol.last_pl);
        if (s_fol.vel * sx > 0.0f) {
          s_turn_speed =
              std::max(-1.0f, std::min(1.0f, s_fol.vel / (0.92f * 8.0f)));
        }
        s_fol.on = false;
      }
    }
    if (s_user) {
      // centred on Link (the lock-on centre's base: his attention point at the
      // lock-on height), eased there from the lock-on centre
      s_manual_center += (s_work.base - s_manual_center) * 0.15f;
      s_view.center = s_manual_center;
      const f32 want =
          std::fabs(sx) > 0.05f ? RationalBezierRatio(sx, 0.5f) : 0.0f;
      if (s_turn_speed < want) {
        s_turn_speed = std::min(want, s_turn_speed + 0.25f);
      } else if (s_turn_speed > want) {
        s_turn_speed = std::max(want, s_turn_speed - 0.25f);
      }
      cSAngle yaw = s_user_dir.U() + cSAngle(s_turn_speed * 0.92f * 8.0f);
      f32 lat = s_user_dir.V().Degree();
      if (std::fabs(sy) > 0.05f) {
        lat += RationalBezierRatio(sy, 0.5f) * 4.0f * kInvY;
      }
      lat = std::max(kLatLower + 10.0f, std::min(70.0f, lat));
      const f32 base_r =
          std::max(kLL01[kP14], std::min(kLL01[kP13], s_user_dir.R()));
      s_user_dir.Val(base_r, cSAngle(lat), yaw);
      s_view.eye = s_view.center + s_user_dir.Xyz();
      s_view.dir = s_user_dir;
    }
  }
  const f32 want_fovy =
      LockonFovy(ratio) + (t_elev > 0.0f ? 10.0f * t_elev : 0.0f);
  s_view.fovy += (want_fovy - s_view.fovy) * kM028;
  // walls between the centre and the eye: the eye in front of them (WW's camera
  // BG check after its algorithm)
  cXyz cross;
  if (LineBg(s_view.center, s_view.eye, &cross)) {
    s_view.eye = WallFront(s_view.center, cross, s_view.eye);
  }
  static const bool kDevLockCamTraceOn =
      std::getenv("ZM_DEV_LOCKCAMTRACE") != nullptr;
  if (kDevLockCamTraceOn && (s_work.frames % 5) == 0) {
    zm::Dev(
        "lockcam f{} tgt {} hidden {} user {} yaw {:.0f} eyeU {:.0f} rel {:.0f} lon {:.0f} R {:.0f} c->p {:.0f}",
        s_work.frames, target ? 1 : 0, hidden ? 1 : 0, s_user ? 1 : 0,
        cSAngle(pl.yaw).Degree(), s_view.dir.U().Degree(), rel.Degree(),
        lon.Degree(), s_view.dir.R(), (s_view.center - pl.attn_pos).abs());
  }
  ++s_work.frames;

  // his parry (see s_pmode): the lock-on view above keeps running from the
  // shown view, its work never reset
  if (s_pmode == kPcamMove) {
    const fopAc_ac_c* foe =
        attn->LockonTruth() ? attn->LockonTarget(0) : nullptr;
    cXyz c, e;
    ParryView(pl, foe, s_view.fovy, &c, &e);
    s_view.center = c;
    s_view.dir.Val(s_p_r, s_plat, s_pyaw);
    s_view.eye = e;
    ++s_pframes;
  } else if (s_pmode == kPcamEase) {
    const bool done =
        EaseView(s_view.center, s_view.dir, s_pframes++, &pl, s_view.fovy) ||
        s_pframes > kParryEaseMax;
    s_view.center = s_ec;
    s_view.dir = s_ed;
    s_view.eye = WallEye(s_ec, s_ed);
    if (done) {
      s_pmode = kPcamOff;
      s_lift = 0.0f;
    }
  }
  // (the right stick's camera carries on from it)
  if (s_pmode != kPcamOff && s_user) {
    s_user_dir = s_view.dir;
  }

  cXyz shown_c = s_view.center, shown_e = s_view.eye;
  cSGlobe shown_d = s_view.dir;
  f32 shown_f = s_view.fovy;
  if (s_fol.on && s_pmode == kPcamOff && !s_user) {
    FollowStep(s_view.center, s_view.dir, s_view.fovy, pl, &shown_c, &shown_e,
               &shown_d, &shown_f);
  } else {
    s_fol.on = false;
  }
  if (!kCamOld) {
    EdgeBias(pl, shown_f, s_pmode == kPcamOff && !s_user && !s_last_resort,
             &shown_c, &shown_e);
    if (s_pmode == kPcamOff) {
      // (see s_lock_lift)
      shown_e = LockWallEye(shown_c, shown_d, pl.feet, pl.head, &s_room);
      f32 free_r = shown_d.R();  // (the eye's distance with no wall in the way)
      // a room too small for any lift: into TP's own view (see s_tight)
      if (s_room < kTightIn) {
        s_tight = true;
        s_tight_clear_n = 0;
      } else if (s_tight) {
        s_tight_clear_n = s_room > kTightOut ? s_tight_clear_n + 1 : 0;
        if (s_tight_clear_n >= kTightClear) {
          s_tight = false;
        }
      }
      s_tight_k =
          s_tight
              ? std::min(1.0f,
                         s_tight_k + 1.0f / static_cast<f32>(kTightInFrames))
              : std::max(0.0f,
                         s_tight_k - 1.0f / static_cast<f32>(kTightOutFrames));
      // (centre, then direction and distance from it, eased: no straight line
      // through him)
      if (s_tight_k > 0.0f) {
        const f32 k = s_tight_k * s_tight_k * (3.0f - 2.0f * s_tight_k);
        const cSGlobe d_w(shown_e - shown_c), d_t(cam->mEye - cam->mCenter);
        const cXyz c = shown_c + (cam->mCenter - shown_c) * k;
        cSGlobe db;
        db.Val(d_w.R() + (d_t.R() - d_w.R()) * k,
               d_w.V() + (d_t.V() - d_w.V()) * k,
               d_w.U() + (d_t.U() - d_w.U()) * k);
        cXyz e = c + db.Xyz();
        cXyz cross;
        if (k < 1.0f && LineBg(c, e, &cross)) {
          e = WallFront(c, cross, e);
        }
        shown_c = c;
        shown_e = e;
        shown_f += (cam->mFovy - shown_f) * k;
        free_r += (d_t.R() - free_r) * k;
        // (the blend's way out is rate-limited too: into TP's farther view in
        // the cave tunnel it stepped 55-62)
        if (s_tight_k < 1.0f && !s_out.on) {
          s_out.on = true;
          s_out.v = kOutV0;
        }
      }
      LimitEyeOut(shown_c, &shown_e, free_r, last_fresh);
    } else {
      s_lock_lift = 0.0f;
      s_tight = false;
      s_tight_k = 0.0f;
    }
    HideCheck(shown_e, shown_c, pl, !s_tight && s_tight_k <= 0.0f);
  }
  cam->mCenter = s_last_center = shown_c;
  cam->mEye = s_last_eye = shown_e;
  cam->mFovy = s_last_fovy = shown_f;
  s_blend_out = 0;
  return true;
}

}  // namespace zm

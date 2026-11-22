// WW Link's Z-targeting camera: Wind Waker's GameCube lock-on camera (tww d_camera.cpp
// dCamera_c::lockonCamera, the Field camera type's lock-on style LL01 from d_cam_style.cpp and the
// dCamSetup_c defaults from d_cam_param.cpp). User (2026-10-15): TP's camera framed his Z-targeting
// low and from the side ("locked to the ground"); make it Wind Waker's. TP's camera keeps running;
// while he holds Z (TP's attention Lockon(), which his own lock reads too) its eye, centre and field of
// view are replaced with this one's (ww/tp_camera.cpp), and TP's camera carries on from there.
// Not ported: WW's attention edge flags (TP's differ), the force lock-off when a wall hides the
// target, the boomerang-flight latitude case and the 0x80080 "player out of sight" camera flags.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "SSystem/SComponent/c_counter.h"
#include "d/actor/d_a_player.h"
#include "d/d_attention.h"
#include "d/d_bg_s_lin_chk.h"
#include "d/d_camera.h"
#include "f_op/f_op_camera_mng.h"
#include "d/d_com_inf_game.h"
#include "m_Do/m_Do_controller_pad.h"

#include <cmath>
#include <cstdlib>

namespace zm {
// his state for the camera (ww_body.inc)
struct WwLockonPlayer {
    cXyz attnPos;        // attention position (WW: 92.5 over his feet)
    s16 yaw = 0;         // shape angle
    bool onGround = true;
    bool wallHide = false;  // WW status0 UNK1/UNK20/UNK40 (wall-hide moves): parallel framing
    bool charging = false;  // WW status1 UNK20000 (spin charge): charge latitude
    bool parry = false;     // WW status0 UNK400 / UNK4 / UNK2: his parry moves (from the A press until he lands)
    cXyz head, feet;        // his head top and feet (the parry framing keeps both in sight)
};
bool ww_lockon_player(WwLockonPlayer* out);  // false: not his lock-on camera (aiming, events, ...)

namespace {
// ---- tww d_cam_param.cpp (dCamMath) ----
f32 rationalBezierRatio(f32 x, f32 y) {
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
    if (d > 1e-07 || d < -1e-07) {
        const f64 t = n / d;
        const f64 t2 = t * t, u = 1.0 - t;
        const f64 den = t2 + (u * u + y * (2.0 * u * t));
        if (den > 1e-07f) return f32(sign * (t2 / den));
    }
    return 0.0f;
}
f32 customRBRatio(f32 x, f32 y) {
    if (x > 0.70710678f) return x < 0.0f ? -1.0f : 1.0f;
    return rationalBezierRatio(x * 1.41421356f, y);
}
f32 xzDist(const cXyz& a, const cXyz& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }

// ZM_DEV_CAMOLD=1 (lab A/B): the camera as it was before CAMERA's fixes (2026-11-22)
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
constexpr f32 kLatUpper = 80.0f, kLatLower = -60.0f;  // CheckLatitudeRange (m060, m05C)

// ---- LL01: the Field camera type's lock-on style (tww d_cam_style.cpp; Field = types[] "Field") ----
constexpr f32 kLL01[30] = {-99999.99f, -99999.99f, -99999.99f, 0.4f, 0.2f, 7.5f, -17.5f, 20.0f, -22.5f, 5.0f,
    450.0f, 125.0f, 750.0f, 480.0f, 420.0f, 0.0f, -60.0f, 60.0f, 20.0f, -5.0f, 0.04f, 0.02f, -99999.99f, 75.0f,
    20.0f, 55.0f, 52.5f, 54.5f, 48.0f, 62.0f};
enum { P3 = 3, P4 = 4, LOCK_CH_MIN = 8, LOCK_CH_MAX = 9, P10 = 10, P11 = 11, P12 = 12, P13 = 13, P14 = 14, P20 = 20, P21 = 21,
    LOCK_LAT_MIN = 18, LOCK_LAT_MAX = 19, LOCK_LON_MIN = 23, LOCK_LON_MAX = 24, LOCK_FOVY_MIN = 28, LOCK_FOVY_MAX = 29 };
cSAngle lockonLongitude(f32 t) {
    cSAngle r(kLL01[LOCK_LON_MIN]);
    r += (cSAngle(kLL01[LOCK_LON_MAX]) - r) * t;
    return r;
}
cSAngle lockonLatitude(f32 t) {
    cSAngle r(kLL01[LOCK_LAT_MIN]);
    r += (cSAngle(kLL01[LOCK_LAT_MAX]) - r) * t;
    return r;
}
f32 lockonFovy(f32 t) { return kLL01[LOCK_FOVY_MIN] + t * (kLL01[LOCK_FOVY_MAX] - kLL01[LOCK_FOVY_MIN]); }
f32 lockonCenterHeight(f32 t) { return kLL01[LOCK_CH_MIN] + t * (kLL01[LOCK_CH_MAX] - kLL01[LOCK_CH_MIN]); }
f32 radiusRatio(f32 r) {
    const f32 c = kLL01[P10];
    if (r < c) {
        const f32 d = c - r, span = c - kLL01[P11];
        if (d >= span) return -1.0f;
        if (span > 0.0001f) return -d / span;
    } else if (r > c) {
        const f32 d = r - c, span = kLL01[P12] - c;
        if (d >= span) return 1.0f;
        if (span > 0.0001f) return d / span;
    }
    return 0.0f;
}
bool defaultRadius(f32* r) {  // within [P14, P13]: true; else clamped, false
    const f32 lo = std::min(kLL01[P13], kLL01[P14]), hi = std::max(kLL01[P13], kLL01[P14]);
    if (*r > hi) { *r = hi; return false; }
    if (*r < lo) { *r = lo; return false; }
    return true;
}

// tww pointInSight: the point on screen in the current view (here from the view's eye/centre/fovy,
// 16:9, with a small margin)
bool pointInSight(const cXyz& p, const cXyz& eye, const cXyz& center, f32 fovy) {
    cXyz fwd = center - eye;
    const f32 fl = fwd.abs();
    if (fl < 1.0f) return true;
    fwd *= 1.0f / fl;
    cXyz right(fwd.z, 0.0f, -fwd.x);
    const f32 rl = right.abs();
    if (rl < 0.001f) return true;
    right *= 1.0f / rl;
    const cXyz up(right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x);
    const cXyz d = p - eye;
    const f32 z = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
    if (z <= 1.0f) return false;
    const f32 t = std::tan(fovy * 0.5f * 0.017453293f) * 0.9f;
    const f32 x = std::fabs(d.x * right.x + d.y * right.y + d.z * right.z) / z;
    const f32 y = std::fabs(d.x * up.x + d.y * up.y + d.z * up.z) / z;
    return y < t && x < t * (16.0f / 9.0f);
}

bool lineBG(const cXyz& a, const cXyz& b, cXyz* cross = nullptr) {
    dBgS_CamLinChk chk;
    chk.Set(&a, &b, nullptr);
    if (!dComIfG_Bgsp().LineCross(&chk)) return false;
    if (cross) *cross = chk.GetCross();
    return true;
}

// ---- the view (WW: mViewCache) and lock-on work area (WW: mWork.lockon) ----
struct View {
    cXyz center, eye;
    cSGlobe dir;  // centre -> eye
    f32 fovy = 55.0f;
};
struct Work {
    int frames = 0;   // WW m108 / m11C: frames in this mode
    bool settled = false;  // WW flag 0x100
    int chargeT = 0;  // m380
    int hidden = 0;   // m388
    int side = 0, hideSide = 0;  // m3A0, m3A4
    cXyz base;        // m390
    cSGlobe offset;   // m3A8: centre from base
    f32 w4 = 0.0f, w3 = 0.0f;  // m3B0, m3B4
    f32 cushion = kBaseCushion;  // m3B8
};
View s_view;
Work s_work;
bool s_active = false;
// The right stick while locked on: Wind Waker's manual camera (mode 12). tww d_camera.cpp nextMode:
// the C-stick past mManualStartCThreshold (0.3, dCamSetup) switches to manual mode before the lock-on
// modes are even looked at - the lock stays, the lock-on camera stops - and manual stays after the
// stick is let go (it ends on stick released + radius under m098 60, i.e. practically not). The
// GameCube's manualCamera wasn't decompiled; Wind Waker HD's (0250FDC8, wwhd-recomp decomp-notes):
// bezier-shaped stick -> turning speed chased +0.25 a frame -> yaw += speed x 0.92 x 8 degrees, the
// drawn U/V smoothed. Matches the user's WWHD recordings: the camera stays where the stick puts it,
// centred on Link, while the target stays locked. Vertical rate: 4 degrees a frame (not measured).
// Ends with the Z (TP's camera carries on from it).
// Smooth hand-overs (user: transitions not smooth): leaving Z, the view eases from this camera's last
// view into what TP's camera has (TP kept its own view underneath, which popped in at once); entering
// manual, the centre eases from the lock-on centre to Link.
constexpr int kBlendOutFrames = 20;
int s_blendOut = 0;
cXyz s_lastEye, s_lastCenter;
f32 s_lastFovy = 55.0f;
cXyz s_manualCenter;
bool s_user = false;  // manual (this Z)
cSGlobe s_userDir;    // centre -> eye in manual
f32 s_turnSpeed = 0.0f;  // HD this+0x154

// ---- his parry moves (main 2026-11-21) ----
// The lock-on view re-faces the enemy, and a parry puts him on its other side: WW's parry style (LA01) plus a reset of
// the work at the move's start and end gave a half turn after every landing and lost him off the bottom edge (critic
// r2). Here the lock-on work is never reset and, from the A press, the view keeps its yaw, looks at the middle of
// Link and the enemy, and backs off only as far as both need to stay in frame; after the move it eases back into the
// lock-on view over at least a second with its yaw turning at most kParryYawCap a frame (also into TP's camera if the
// lock ends meanwhile). Outside parries nothing here runs. ZM_DEV_PARRYCAM=0: off (the plain lock-on view, as before).
// ZM_DEV_PARRYCAMCAP=deg/s (default 110: under 120 a second with what follows it).
const f32 kParryYawCap = [] {
    const char* v = std::getenv("ZM_DEV_PARRYCAMCAP");
    return (v ? f32(std::atof(v)) : 110.0f) / 30.0f;  // degrees a game frame (30 a second)
}();
const bool kParryCamOn = [] { const char* v = std::getenv("ZM_DEV_PARRYCAM"); return !(v && v[0] == '0'); }();
constexpr int kParryEaseMin = 30;   // frames easing back, at least (1 s)
constexpr int kParryEaseMax = 150;  // ... at most
enum { PCAM_OFF = 0, PCAM_MOVE = 1, PCAM_EASE = 2, PCAM_EASE_TP = 3 };
int s_pmode = PCAM_OFF;
int s_pframes = 0;
cSAngle s_pyaw;     // the yaw it holds (centre -> eye), from the A press
cSAngle s_plat;     // its latitude
f32 s_pR = 450.0f;  // its distance
f32 s_pR0 = 450.0f;  // ... at the A press
cXyz s_pcenter;

// p on screen (-1..1 each way) for this eye / centre / fovy: TP's view is fovy high; across, Dusklight's window keeps
// TP's 4:3 width (d_camera.cpp widezoom_correction), so 1.33 x as wide - the narrower of the two is used
bool viewNdc(const cXyz& p, const cXyz& eye, const cXyz& center, f32 fovy, f32* nx, f32* ny) {
    cXyz fwd = center - eye;
    const f32 fl = fwd.abs();
    if (fl < 1.0f) return false;
    fwd *= 1.0f / fl;
    cXyz right(fwd.z, 0.0f, -fwd.x);
    const f32 rl = right.abs();
    if (rl < 0.001f) return false;
    right *= 1.0f / rl;
    const cXyz up(right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x);
    const cXyz d = p - eye;
    const f32 z = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
    if (z <= 30.0f) return false;
    const f32 t = std::tan(fovy * 0.5f * 0.017453293f);
    *nx = (d.x * right.x + d.y * right.y + d.z * right.z) / (z * t * 1.33f);
    *ny = (d.x * up.x + d.y * up.y + d.z * up.z) / (z * t);
    return true;
}
bool inFrame(const cXyz& p, const cXyz& eye, const cXyz& center, f32 fovy, f32 lim) {
    f32 x, y;
    return viewNdc(p, eye, center, fovy, &x, &y) && std::fabs(x) < lim && std::fabs(y) < lim;
}

// Walls between the centre and the eye: first lift the view over them (a few degrees a frame, back down when clear),
// what is still blocked comes in front of the wall as the lock-on view does. The pull-in alone put the eye against
// his face next to a cliff (lab f_oc: head at 1.7 screen heights). d stays the unblocked direction.
f32 s_lift = 0.0f;  // degrees of latitude added
cXyz wallEye(const cXyz& c, const cSGlobe& d) {
    auto eyeAt = [&](f32 lift) {
        cSGlobe dl;
        dl.Val(d.R(), cSAngle(std::min(75.0f, d.V().Degree() + lift)), d.U());
        return c + dl.Xyz();
    };
    cXyz e = eyeAt(s_lift);
    if (lineBG(c, e)) {
        for (int k = 0; k < 3 && lineBG(c, e); k++) {
            s_lift = std::min(60.0f, s_lift + 6.0f);
            e = eyeAt(s_lift);
        }
    } else if (s_lift > 0.0f) {
        const f32 lower = std::max(0.0f, s_lift - 1.5f);
        const cXyz e2 = eyeAt(lower);
        if (!lineBG(c, e2)) {
            s_lift = lower;
            e = e2;
        }
    }
    cXyz cross;
    if (lineBG(c, e, &cross)) {
        cXyz back = c - cross;
        const f32 l = back.abs();
        if (l > 1.0f) cross += back * (10.0f / l);
        e = cross;
    }
    return e;
}

// The ease back (its own centre and unblocked direction; the yaw's speed smoothed and capped at kParryYawCap: the
// lock-on view's own proposal flips side when the enemy is right by him, the turn must not)
cXyz s_ec;
cSGlobe s_ed;
f32 s_yawVel = 0.0f;
// One frame toward (c1, d1); the centre pulled toward him while he would leave the frame (pl). True: there.
bool easeView(const cXyz& c1, const cSGlobe& d1, int frames, const WwLockonPlayer* pl, f32 fovy) {
    const f32 dy = (d1.U() - s_ed.U()).Degree();
    const f32 want = std::max(-kParryYawCap, std::min(kParryYawCap, dy));
    s_yawVel += (want - s_yawVel) * 0.35f;
    s_yawVel = std::max(-kParryYawCap, std::min(kParryYawCap, s_yawVel));
    const cSAngle yaw = s_ed.U() + cSAngle(s_yawVel);
    const cSAngle lat = s_ed.V() + (d1.V() - s_ed.V()) * 0.15f;
    const f32 r = s_ed.R() + (d1.R() - s_ed.R()) * 0.15f;
    const cXyz dc = c1 - s_ec;
    s_ec += dc * 0.1f;
    s_ed.Val(r, lat, yaw);
    if (pl != nullptr) {
        const cXyz mid = (pl->head + pl->feet) * 0.5f;
        for (int i = 0; i < 12; i++) {
            const cXyz e = s_ec + s_ed.Xyz();
            if (inFrame(pl->head, e, s_ec, fovy, 0.7f) && inFrame(pl->feet, e, s_ec, fovy, 0.7f)) break;
            s_ec += (mid - s_ec) * 0.25f;
        }
    }
    return frames >= kParryEaseMin && std::fabs(dy) < 0.5f && std::fabs(s_yawVel) < 0.3f && dc.abs() < 5.0f &&
           std::fabs(d1.R() - s_ed.R()) < 5.0f && std::fabs((d1.V() - s_ed.V()).Degree()) < 1.0f && s_lift < 0.5f;
}

// While he parries: the yaw held, centred between him and the enemy, as far back as both need (him well inside)
void parryView(const WwLockonPlayer& pl, const fopAc_ac_c* target, f32 fovy, cXyz* center, cXyz* eye) {
    const cXyz linkMid = (pl.head + pl.feet) * 0.5f;
    cXyz want = linkMid;
    cXyz eTop, eFeet;
    if (target) {
        eFeet = target->current.pos;
        eTop = target->attention_info.position;
        want = (linkMid + (eFeet + eTop) * 0.5f) * 0.5f;
    }
    s_pcenter += (want - s_pcenter) * 0.4f;
    f32 need = s_pR;
    for (f32 r = 300.0f; r <= 1500.0f; r += 20.0f) {
        cSGlobe d;
        d.Val(r, s_plat, s_pyaw);
        const cXyz e = s_pcenter + d.Xyz();
        if (inFrame(pl.head, e, s_pcenter, fovy, 0.65f) && inFrame(pl.feet, e, s_pcenter, fovy, 0.65f) &&
            (!target || (inFrame(eFeet, e, s_pcenter, fovy, 0.9f) && inFrame(eTop, e, s_pcenter, fovy, 0.9f)))) {
            need = r;
            break;
        }
        need = r;
    }
    // never closer than at the A press; out fast, back in slowly
    need = std::max(need, s_pR0);
    s_pR += (need - s_pR) * (need > s_pR ? 0.5f : 0.08f);
    cSGlobe d;
    d.Val(s_pR, s_plat, s_pyaw);
    *center = s_pcenter;
    *eye = wallEye(s_pcenter, d);
}
}  // namespace

int ww_lockon_parry_mode() { return s_pmode; }  // (ZM_DEV_PARRYCAMTRACE, ww_parry.inc)

// Lab ZM_DEV_CAMTRACE=1: every game frame he is locked on (WW Link or TP Link), the view as TP stores it for drawing
// (eye, centre, yaw, fovy), the player's feet, the lock-on target's attention point, and this camera's state (on /
// hidden / side / parry mode) - for frame-to-frame smoothness, not just where it ends up.
namespace {
struct LockDbg {
    int frame = -1;
    bool hidden = false;
    int side = 0;
    f32 baseY = 0, offR = 0, offV = 0, offU = 0, reach = 0, tgtV = 0, cushion = 0;
    bool ground = true;
} s_dbg;
}  // namespace
void ww_lockon_trace(const camera_class* c) {
    // ZM_DEV_SHAKETRACE=1: TP's screen shake on the view (dCamera_c mShake), every frame it is not ~0
    static const bool s_shake = std::getenv("ZM_DEV_SHAKETRACE") != nullptr;
    if (s_shake && c != nullptr) {
        const cXyz& sh = ((const camera_process_class*)c)->mCamera.mShake.mEyeShake;
        if (sh.abs() > 0.05f) ::zm::dev("shaketrace: eye shake ({:.2f},{:.2f},{:.2f}) size {:.2f}", sh.x, sh.y, sh.z, sh.abs());
    }
    // ZM_DEV_CAMTRACE=2: also the 2 s after each lock ends (the hand-back into TP's camera) and the frames before
    // (the L press: "L 1")
    static const int s_on = [] { const char* v = std::getenv("ZM_DEV_CAMTRACE"); return v ? std::max(1, std::atoi(v)) : 0; }();
    if (!s_on || c == nullptr) return;
    dAttention_c* attn = dComIfGp_getAttention();
    static int s_after = 0, s_lockF = 0;
    const bool lock = attn && attn->Lockon();
    s_lockF = lock ? s_lockF + 1 : 0;
    if (lock) s_after = 60;
    else if (s_after > 0) s_after--;
    if (!attn || (!lock && !(s_on >= 2 && (s_after > 0 || mDoCPd_c::getHoldL(PAD_1))))) return;
    const fopAc_ac_c* pl = dComIfGp_getPlayer(0);
    const fopAc_ac_c* tg = attn->LockonTruth() ? attn->LockonTarget(0) : nullptr;
    const cXyz& e = c->view.lookat.eye;
    const cXyz& ce = c->view.lookat.center;
    const f32 yaw = f32(cM_atan2s(e.x - ce.x, e.z - ce.z)) * (180.0f / 32768.0f);
    const bool ww = s_dbg.frame == int(g_Counter.mCounter0);
    // his head top and feet on screen as drawn (1 = the screen's edge; 9 = behind the eye): WW Link's body, else
    // TP Link's; across from the view's own aspect (its last projection)
    cXyz head, feet;
    WwLockonPlayer me;
    if (ww_lockon_player(&me)) {
        head = me.head;
        feet = me.feet;
    } else if (pl) {
        head = ((const daPy_py_c*)pl)->getHeadTopPos();
        feet = pl->current.pos;
    }
    const f32 aspect = c->view.projMtx[0][0] > 0.0001f ? c->view.projMtx[1][1] / c->view.projMtx[0][0] : c->view.aspect;
    auto ndc = [&](const cXyz& p, f32* x, f32* y) {
        *x = *y = 9.0f;
        cXyz fwd = ce - e;
        const f32 fl = fwd.abs();
        if (fl < 1.0f) return;
        fwd *= 1.0f / fl;
        cXyz right(-fwd.z, 0.0f, fwd.x);
        const f32 rl = right.abs();
        if (rl < 0.001f) return;
        right *= 1.0f / rl;
        const cXyz up(right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x);
        const cXyz d = p - e;
        const f32 z = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
        if (z <= 1.0f) return;
        const f32 t = std::tan(c->view.fovy * 0.5f * 0.017453293f);
        *x = (d.x * right.x + d.y * right.y + d.z * right.z) / (z * t * aspect);
        *y = -(d.x * up.x + d.y * up.y + d.z * up.z) / (z * t);
    };
    f32 hx, hy, fx, fy;
    ndc(head, &hx, &hy);
    ndc(feet, &fx, &fy);
    ::zm::dev("camtrace: eye ({:.1f},{:.1f},{:.1f}) ctr ({:.1f},{:.1f},{:.1f}) yaw {:.2f} fovy {:.1f} pl ({:.1f},{:.1f},{:.1f}) tg ({:.1f},{:.1f},{:.1f}) "
              "ww {} hid {} side {} pm {} | baseY {:.1f} off R {:.1f} V {:.2f} U {:.2f} reach {:.1f} tgtV {:.2f} gnd {} cush {:.2f} "
              "| hd {:.2f},{:.2f} ft {:.2f},{:.2f} lock {} lf {} L {} asp {:.2f} bo {}",
              e.x, e.y, e.z, ce.x, ce.y, ce.z, yaw, c->view.fovy, pl ? pl->current.pos.x : 0.0f, pl ? pl->current.pos.y : 0.0f,
              pl ? pl->current.pos.z : 0.0f, tg ? tg->attention_info.position.x : 0.0f, tg ? tg->attention_info.position.y : 0.0f,
              tg ? tg->attention_info.position.z : 0.0f, int(ww), int(ww && s_dbg.hidden), ww ? s_dbg.side : -1, s_pmode,
              s_dbg.baseY, s_dbg.offR, s_dbg.offV, s_dbg.offU, s_dbg.reach, s_dbg.tgtV, int(s_dbg.ground), s_dbg.cushion, hx, hy,
              fx, fy, int(lock), s_lockF, int(mDoCPd_c::getHoldL(PAD_1) != 0), aspect, s_blendOut);
}

// Called after TP's camera ran: true = the view was replaced with Wind Waker's lock-on view
bool ww_lockon_camera(dCamera_c* cam) {
    WwLockonPlayer pl;
    dAttention_c* attn = dComIfGp_getAttention();
    if (!attn || !attn->Lockon() || !ww_lockon_player(&pl)) {
        if (s_active) s_blendOut = kBlendOutFrames;
        if (s_active && s_pmode != PCAM_OFF) {  // the lock ended in or after a parry: into TP's view the same way
            if (s_pmode == PCAM_MOVE) {
                s_ec = s_pcenter;
                s_ed.Val(s_pR, s_plat, s_pyaw);
                s_yawVel = 0.0f;
            }
            s_pmode = PCAM_EASE_TP;
            s_pframes = 0;
        }
        s_active = false;
        if (s_pmode == PCAM_EASE_TP) {
            s_blendOut = 0;
            WwLockonPlayer me;
            const bool hasMe = ww_lockon_player(&me);
            if (easeView(cam->mCenter, cSGlobe(cam->mEye - cam->mCenter), s_pframes++, hasMe ? &me : nullptr, s_lastFovy) ||
                s_pframes > kParryEaseMax) {
                s_pmode = PCAM_OFF;
                s_lift = 0.0f;
            }
            s_lastCenter = s_ec;
            s_lastEye = wallEye(s_ec, s_ed);
            s_lastFovy += (cam->mFovy - s_lastFovy) * 0.15f;
            cam->mEye = s_lastEye;
            cam->mCenter = s_lastCenter;
            cam->mFovy = s_lastFovy;
            return true;
        }
        if (s_blendOut > 0) {  // ease from the last lock-on view into TP's (smoothstep)
            const f32 t = 1.0f - f32(s_blendOut) / f32(kBlendOutFrames + 1);
            const f32 k = t * t * (3.0f - 2.0f * t);
            s_lastEye += (cam->mEye - s_lastEye) * k;
            s_lastCenter += (cam->mCenter - s_lastCenter) * k;
            s_lastFovy += (cam->mFovy - s_lastFovy) * k;
            cam->mEye = s_lastEye;
            cam->mCenter = s_lastCenter;
            cam->mFovy = s_lastFovy;
            s_blendOut--;
            return true;
        }
        return false;
    }
    if (!s_active) {  // entering: from the view TP's camera has (WW: mode change keeps mViewCache)
        s_active = true;
        s_view.center = cam->mCenter;
        s_view.eye = cam->mEye;
        s_view.dir.Val(cam->mEye - cam->mCenter);
        s_view.fovy = cam->mFovy;
        // from his first-person aim (Z pressed while aiming): that eye is inside his head, Link is never
        // in sight from it and the recovery below spun the camera round him (user). Start behind him at
        // the style's distance instead.
        if ((cam->mEye - pl.attnPos).abs() < 120.0f) {
            const f32 r = (kLL01[P13] + kLL01[P14]) * 0.5f;
            s_view.center = pl.attnPos;
            s_view.dir.Val(r, lockonLatitude(1.0f), cSAngle(cSAngle(pl.yaw).Inv()));
            s_view.eye = s_view.center + s_view.dir.Xyz();
        }
        s_work = Work();
        s_work.base = s_view.center;
        s_work.offset.Val(s_view.center - pl.attnPos);
        s_work.w4 = s_work.w3 = 0.0f;
        s_work.cushion = kBaseCushion;
        s_user = false;
        s_turnSpeed = 0.0f;
    }
    // his parry: from the A press (WW sets status0 UNK2 in the move's init), the shown view as it is
    if (s_pmode == PCAM_EASE_TP) s_pmode = PCAM_EASE;  // (locked on again while easing into TP's view)
    if (kParryCamOn && pl.parry && s_pmode != PCAM_MOVE) {
        const cSGlobe shown(s_pmode == PCAM_OFF ? s_view.dir : s_ed);  // (unblocked by walls)
        s_pframes = 0;
        s_pyaw = shown.U();
        s_plat = cSAngle(std::max(10.0f, std::min(35.0f, shown.V().Degree())));
        s_pR = s_pR0 = std::max(300.0f, shown.R());
        // the shown centre: s_view's (last frame's, or TP's at the lock's first frame) or the ease's. Not s_lastCenter: on
        // a lock's first frame that is still the previous lock's last centre - or (0,0,0) before the first lock: a parry
        // within a frame of L looked from the world's origin and lost him for 6 frames (CAMERA 2026-11-22, main_oc.log)
        s_pcenter = kCamOld ? s_lastCenter : s_pmode == PCAM_OFF ? s_view.center : s_ec;
        if (s_pmode == PCAM_OFF) s_lift = 0.0f;
        s_pmode = PCAM_MOVE;
    } else if (s_pmode == PCAM_MOVE && !pl.parry) {
        s_pmode = PCAM_EASE;
        s_pframes = 0;
        s_ec = s_pcenter;
        s_ed.Val(s_pR, s_plat, s_pyaw);
        s_yawVel = 0.0f;
    }
    const f32 p4 = kLL01[P4], p3 = kLL01[P3];
    fopAc_ac_c* target = attn->LockonTruth() ? attn->LockonTarget(0) : nullptr;

    f32 releaseDist = attn->LockonReleaseDistanse();
    f32 hDist = 10000.0f;
    f32 ratio;
    cSGlobe toTarget;
    if (pl.wallHide) {
        toTarget.Val(kParallelDist, cSAngle::_0, cSAngle(cSAngle(pl.yaw).Inv()));
        ratio = 1.0f;
        target = nullptr;
    } else if (target) {
        const cXyz tp = target->attention_info.position;
        toTarget.Val(tp - pl.attnPos);
        ratio = std::min(1.0f, toTarget.R() / releaseDist);
        hDist = xzDist(tp, pl.attnPos);
    } else {
        toTarget.Val(kParallelDist, cSAngle::_0, cSAngle(pl.yaw));
        ratio = 1.0f;
    }

    cSAngle yawToTarget = toTarget.U();
    cSAngle lon = lockonLongitude(ratio);
    if (s_work.frames < kM0B0 && !s_work.settled) {
        lon *= f32(s_work.frames) / f32(kM0B0);
    } else if (s_work.frames >= kM0B0) {
        s_work.settled = true;
    }
    cSAngle rel = cSAngle(s_view.dir.U().Inv()) - yawToTarget;
    if (rel < cSAngle::_0) {
        s_work.side = 0;
        yawToTarget -= lon;
        // tww reads 'local_25c = -acStack_254' (the negated world yaw to the target) in this Nonmatching
        // function: the framing then depended on which way the world faced (user: inconsistent, Link
        // off screen). The angle off the camera's facing is meant, mirrored onto the positive side.
        rel = -rel;
    } else {
        s_work.side = 1;
        yawToTarget += lon;
    }

    const cXyz playerPos = pl.attnPos;
    bool hidden = false;
    // Link off screen: WW's recovery (tww: under its wall-correction flags 0x80080 only; here always -
    // user: when an enemy is launched the camera follows it and Link is lost)
    // Its turn (below) circles him at a fixed rate (target = its own opposite + 15 deg) until he is seen;
    // tww then keeps circling for 60 frames and for as long as the main stick rests (m388) - harmless
    // under GameCube's wall flags, but here it span round him without end (user). It circles only while
    // he is out of sight or behind a wall.
    if (!pointInSight(playerPos, s_view.eye, s_view.center, s_view.fovy)) {
        if (s_work.hidden == 0) s_work.hideSide = s_work.side == 1 ? 0 : 1;
        hidden = true;
    }
    if (lineBG(s_view.center, playerPos) && lineBG(s_view.eye, s_view.center)) {
        if (s_work.hidden == 0) s_work.hideSide = s_work.side == 1 ? 0 : 1;
        hidden = true;
    }
    s_work.hidden = hidden ? 1 : 0;
    s_dbg.frame = int(g_Counter.mCounter0);
    s_dbg.hidden = hidden;
    s_dbg.side = s_work.side;
    const f32 cStickKeep = 1.0f - std::fabs(mDoCPd_c::getSubStickY(PAD_1));

    const f32 cush = pl.onGround ? kBaseCushion : kJumpCushion;
    s_work.cushion += (cush - s_work.cushion) * kCusCus;
    s_work.base.x = playerPos.x;
    s_work.base.z = playerPos.z;
    const f32 centerH = lockonCenterHeight(ratio) + (hidden ? 25.0f : 0.0f);
    s_work.base.y += s_work.cushion * ((playerPos.y + centerH) - s_work.base.y);

    const f32 near5 = toTarget.R() * 0.05f;
    f32 reach;
    if (target) {
        const f32 c1 = rel.Cos();
        const f32 c2 = cSAngle(toTarget.V() * 1.3f).Cos();
        reach = (toTarget.R() - near5 * 2.0f) * std::fabs((std::fabs(c1) < std::fabs(c2) ? c1 : c2) * -0.5f + 0.5f);
    } else {
        reach = toTarget.R() * std::fabs(rel.Cos() * -0.5f + 0.5f);
    }

    const cSAngle tgtYaw = toTarget.U();
    s_work.w3 += (p3 - s_work.w3) * kCusCus;
    s_work.w4 += (p4 - s_work.w4) * kCusCus;
    cSAngle offU = s_work.offset.U() + (tgtYaw - s_work.offset.U()) * s_work.w3;
    cSAngle offV;
    f32 offR;
    if (hidden) {
        offR = s_work.offset.R() * 0.75f;
        offV = s_work.offset.V() + (toTarget.V() - s_work.offset.V()) * 0.05f;
    } else {
        offR = s_work.offset.R() + s_work.w4 * ((reach + near5) - s_work.offset.R());
        offV = s_work.offset.V() + (toTarget.V() - s_work.offset.V()) * s_work.w3;
    }
    s_work.offset.Val(offR, offV, offU);
    s_view.center = s_work.base + s_work.offset.Xyz();
    s_dbg.baseY = s_work.base.y;
    s_dbg.offR = s_work.offset.R();
    s_dbg.offV = s_work.offset.V().Degree();
    s_dbg.offU = s_work.offset.U().Degree();
    s_dbg.reach = reach;
    s_dbg.tgtV = toTarget.V().Degree();
    s_dbg.ground = pl.onGround;
    s_dbg.cushion = s_work.cushion;

    const cSGlobe lastEye(s_view.eye - s_view.center);
    cSAngle eyeU = s_view.dir.U();
    cSAngle eyeV = s_view.dir.V();
    const f32 lastR = s_view.dir.R();
    cSAngle lag = rel - lon;
    f32 turn;
    if (hidden) {
        const cSAngle side(s_work.hideSide == 1 ? 15.0f : -15.0f);
        eyeU += (cSAngle(s_view.dir.U().Inv()) + side - eyeU) * 0.05f;
    } else {
        if (!target) {
            turn = kM028;
        } else if (!s_work.settled) {
            if (lon == cSAngle::_0) {
                turn = 0.15f;
            } else {
                const f32 t = f32(s_work.frames) / f32(kM0B0);
                const f32 w = kLL01[P21] * customRBRatio(-(f32(lag.Val()) / f32(lon.Val())), kCurveWeight);
                turn = w + (1.0f - t) * (kM0B4 - w);
            }
        } else if (rel.Val() < lon.Val()) {
            turn = kLL01[P21] * customRBRatio(-(f32(lag.Val()) / f32(lon.Val())), kCurveWeight);
        } else {
            cSAngle lim(45.0f);
            if (lon > cSAngle(135.0f)) lim = cSAngle::_180 - lon;
            turn = kLL01[P20] * rationalBezierRatio(f32(lag.Val()) / f32(lim.Val()), kCurveWeight);
            if (hDist < 100.0f) turn *= rationalBezierRatio(hDist / 100.0f, 1.0f);
        }
        const cSAngle want = cSAngle(yawToTarget.Inv()) - s_view.dir.U();
        eyeU += want * turn;
    }

    if (pl.charging) {
        if (s_work.chargeT <= kChargeTimer) {
            const f32 b = rationalBezierRatio(f32(s_work.chargeT) / f32(kChargeTimer), kChargeBRatio);
            eyeV += (cSAngle(kChargeLatitude) - eyeV) * b;
            s_work.chargeT++;
        } else {
            eyeV = cSAngle(kChargeLatitude);
        }
    } else if (hidden) {
        // (tww's decompile reads U() here and below; latitudes from a yaw make no sense in a function
        // marked Nonmatching: the latitude V() is used)
        eyeV -= (toTarget.V() * 0.7f + eyeV) * 0.1f;
    } else {
        s_work.chargeT = 0;
        if (!pl.onGround) {
            eyeV += (lastEye.V() - eyeV) * cStickKeep * std::fabs(s_view.dir.V().Cos());
        } else {
            eyeV += (lockonLatitude(ratio) - eyeV) * kM028;
        }
        const s16 lo = cAngle::d2s(kLatLower), hi = cAngle::d2s(kLatUpper);
        if (eyeV.Val() > hi) eyeV = cSAngle(hi);
        if (eyeV.Val() < lo) eyeV = cSAngle(lo);
    }

    // radius: eased back into the style's default range (LL01: 420-480)
    f32 radius = lastR;
    if (hidden) {
        radius = lastR + (280.0f - lastR) * 0.05f;
    } else {
        f32 r = lastEye.R();
        if (!defaultRadius(&r)) radius = lastR + (r - lastR) * 0.05f;
    }

    s_view.dir.Val(radius, eyeV, eyeU);
    s_view.eye = s_view.center + s_view.dir.Xyz();

    // the right stick: Wind Waker's manual camera (see s_user)
    {
        static const f32 s_invY = std::getenv("ZM_DEV_LOCKCAM_INVY") ? -1.0f : 1.0f;  // dev: flip up/down
        const f32 sx = mDoCPd_c::getSubStickX(PAD_1), sy = mDoCPd_c::getSubStickY(PAD_1);
        if (!s_user && mDoCPd_c::getSubStickValue(PAD_1) > 0.3f) {  // mManualStartCThreshold
            s_user = true;
            s_userDir.Val(s_view.eye - s_view.center);
            s_turnSpeed = 0.0f;
            s_manualCenter = s_view.center;
        }
        if (s_user) {
            // centred on Link (the lock-on centre's base: his attention point at the lock-on height),
            // eased there from the lock-on centre
            s_manualCenter += (s_work.base - s_manualCenter) * 0.15f;
            s_view.center = s_manualCenter;
            const f32 want = std::fabs(sx) > 0.05f ? rationalBezierRatio(sx, 0.5f) : 0.0f;
            if (s_turnSpeed < want) s_turnSpeed = std::min(want, s_turnSpeed + 0.25f);
            else if (s_turnSpeed > want) s_turnSpeed = std::max(want, s_turnSpeed - 0.25f);
            cSAngle yaw = s_userDir.U() + cSAngle(s_turnSpeed * 0.92f * 8.0f);
            f32 lat = s_userDir.V().Degree();
            if (std::fabs(sy) > 0.05f) lat += rationalBezierRatio(sy, 0.5f) * 4.0f * s_invY;
            lat = std::max(kLatLower + 10.0f, std::min(70.0f, lat));
            const f32 baseR = std::max(kLL01[P14], std::min(kLL01[P13], s_userDir.R()));
            s_userDir.Val(baseR, cSAngle(lat), yaw);
            s_view.eye = s_view.center + s_userDir.Xyz();
            s_view.dir = s_userDir;
        }
    }
    s_view.fovy += (lockonFovy(ratio) - s_view.fovy) * kM028;
    // walls between the centre and the eye: the eye in front of them (WW's camera BG check after its
    // algorithm)
    cXyz cross;
    if (lineBG(s_view.center, s_view.eye, &cross)) {
        cXyz back = s_view.center - cross;
        const f32 l = back.abs();
        if (l > 1.0f) cross += back * (10.0f / l);
        s_view.eye = cross;
    }
    static const bool s_trace = std::getenv("ZM_DEV_LOCKCAMTRACE") != nullptr;
    if (s_trace && (s_work.frames % 5) == 0) {
        zm::dev("lockcam f{} tgt {} hidden {} user {} yaw {:.0f} eyeU {:.0f} rel {:.0f} lon {:.0f} R {:.0f} c->p {:.0f}",
                s_work.frames, target ? 1 : 0, hidden ? 1 : 0, s_user ? 1 : 0, cSAngle(pl.yaw).Degree(),
                s_view.dir.U().Degree(), rel.Degree(), lon.Degree(), s_view.dir.R(),
                (s_view.center - pl.attnPos).abs());
    }
    s_work.frames++;

    // his parry (see s_pmode): the lock-on view above keeps running from the shown view, its work never reset
    if (s_pmode == PCAM_MOVE) {
        const fopAc_ac_c* foe = attn->LockonTruth() ? attn->LockonTarget(0) : nullptr;
        cXyz c, e;
        parryView(pl, foe, s_view.fovy, &c, &e);
        s_view.center = c;
        s_view.dir.Val(s_pR, s_plat, s_pyaw);
        s_view.eye = e;
        s_pframes++;
    } else if (s_pmode == PCAM_EASE) {
        const bool done = easeView(s_view.center, s_view.dir, s_pframes++, &pl, s_view.fovy) || s_pframes > kParryEaseMax;
        s_view.center = s_ec;
        s_view.dir = s_ed;
        s_view.eye = wallEye(s_ec, s_ed);
        if (done) {
            s_pmode = PCAM_OFF;
            s_lift = 0.0f;
        }
    }
    if (s_pmode != PCAM_OFF && s_user) s_userDir = s_view.dir;  // (the right stick's camera carries on from it)

    cam->mCenter = s_lastCenter = s_view.center;
    cam->mEye = s_lastEye = s_view.eye;
    cam->mFovy = s_lastFovy = s_view.fovy;
    s_blendOut = 0;
    return true;
}

}  // namespace zm

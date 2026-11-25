// WW Link's Telescope in TP (user picks 2026-11-01): WW's telescope (tww
// procScope: he stands still, status TELESCOPE_LOOK 0x200000, B ends it) on
// TP's Hawkeye camera - the same status bit, and TP's zoom block in
// d_camera.cpp is WW's own (C-stick, 1 + 8 z, stops at 1x / 5x / 9x) with TP's
// zoom sounds - under Wind Waker HD's telescope view (permanent_2d
// Telescope_00: a round black mask, the wooden zoom arc with its pointer and
// "xN"). Look only, no cost.
//
// WW's d_scope screen (the view's frame) is replaced here: its open / close
// wipe (d_scope.cpp dScp_openProc: the round mask closes from 3x to 1x in 5
// frames, then the scope fades in over 5; dScp_closeProc: back out in 5), and
// the scope status WW's player reads to leave the view (checkScopeEnd: only
// while SCOPE_ACTIVE) - zm::telescope_scope_status.
//
// Called from tp_magic.cpp's meter hooks (telescope_frame on dMeter2_Execute).
// The view is drawn where TP draws its own Hawkeye view (dScope_c::draw, TP's
// meter makes one for camera attention 8: under TP's HUD buttons and "Zoom C"
// hint), instead of TP's round mask (critic r1: TP's smaller mask hid ours; our
// black covered TP's buttons). Critic r1 fixes (2026-11-02): the main stick
// looks around by TP's Hawkeye rule (telescope_look: TP's own
// daAlink_c::setBodyAngleToCamera, its pan sound); he is hidden from the view's
// first frame until TP's camera is out of his head (telescope_hides_link); the
// view's parts are placed from the visible screen (any window shape).
#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/d_com_inf_game.h"
#include "d/d_scope.h"
#include "d/actor/d_a_alink.h"
#include "m_Do/m_Do_audio.h"
#include "m_Do/m_Do_controller_pad.h"
#include "m_Do/m_Do_graphic.h"
#include "JSystem/J2DGraph/J2DGrafContext.h"
#include "JSystem/J2DGraph/J2DOrthoGraph.h"
#include "JSystem/J2DGraph/J2DPicture.h"
#include "JSystem/J2DGraph/J2DPrint.h"
#include "m_Do/m_Do_ext.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

DEFINE_HOOK_SYMBOL("dScope_c::draw", void(dScope_c*), ScopeDraw);

namespace zm {
bool ww_link_active();  // hooks.cpp
// hooks.cpp: WW Link is the one shown (playing, or drawn in TP's event)
bool ww_link_shown();
bool link_tp_mode();                      // ww_linkswitch.inc
u8* ww_res_load(const std::string& rel);  // ww/resources.cpp

namespace {

// WW daPyStts0_TELESCOPE_LOOK_e = TP's Hawkeye status
constexpr u32 kTelescopeLook = 0x200000;
constexpr u8 kScopeActive = 0x0B;  // WW fopMsgStts_SCOPE_ACTIVE_e

// 0 closed, 1..10 opening (wipe 1..5, fade 6..10), 11 open, -1..-5 closing
int g_step = 0;
// frames after the view he stays hidden while TP's camera is still in his head
int g_hideTail = 0;
bool g_scopeHooked = false;  // TP's dScope_c::draw hooked: the view draws there
// ... and it drew this frame (TP makes its view a few frames after the status:
// until then the view draws over TP's HUD, so the camera's way into his head
// isn't seen)
bool g_scopeDrew = false;
// the view's pitch by TP's rule (WW's execute eases his mBodyAngle.x back to 0
// after the proc)
s16 g_lookX = 0;
bool g_lookOn = false;  // (set while the view runs: g_lookX is live)

// layout (Telescope_00.bflyt, 1280x720 units, y up, from the screen centre);
// tuning line TELEHUD=circle,bar_x,bar_scale
struct Tune {
  // the round view's radius (the mask's quarter texture spans one radius)
  f32 circle = 330.0f;
  f32 bar_x = -292.0f;  // N_Zoom_00 -241 + P_TelescopeBar_00 -51
  f32 bar_scale = 1.0f;
} g_tune;

// Reads TELEHUD from the live tuning file (ZM_DEV_LANTERN_FILE) every 30th
// call.
void read_tune() {
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  static int s_n = 0;
  if (!s_file || s_n++ % 30 != 0) {
    return;
  }
  std::FILE* f = std::fopen(s_file, "r");
  if (!f) {
    return;
  }
  char line[200];
  while (std::fgets(line, sizeof(line), f)) {
    if (std::strncmp(line, "TELEHUD=", 8) == 0) {
      std::sscanf(line + 8, "%f,%f,%f", &g_tune.circle, &g_tune.bar_x,
                  &g_tune.bar_scale);
    }
  }
  std::fclose(f);
}

// Returns whether WW Link plays and looks through his telescope (the status).
bool looking() {
  return ww_link_active() && !link_tp_mode() &&
         dComIfGp_checkPlayerStatus0(0, kTelescopeLook);
}

// the pointer's place on the arc (Telescope_00_Scale.bflan: N_Scale_00, frame =
// (zoom - 1) x 10, relative to N_Zoom_00)
void pointer_at(f32 zoom, f32* x, f32* y) {
  static const f32 kX[9] = {-33.67f,  -69.98f,  -95.52f, -110.22f, -119.57f,
                            -120.08f, -105.08f, -80.0f,  -48.62f};
  static const f32 kY[9] = {-208.0f, -165.0f, -112.0f, -55.0f, 0.0f,
                            66.0f,   127.0f,  182.0f,  232.0f};
  const f32 t = std::clamp(zoom, 1.0f, 9.0f) - 1.0f;
  const int i = std::min(static_cast<int>(t), 7);
  const f32 u = t - static_cast<f32>(i);
  *x = kX[i] + (kX[i + 1] - kX[i]) * u;
  *y = kY[i] + (kY[i + 1] - kY[i]) * u;
}

// Returns a picture of the converted WWHD texture tele/<name>.bti (never
// freed), or null when it is missing.
J2DPicture* picture(const char* name) {
  u8* res = ww_res_load(std::string("tele/") + name + ".bti");
  if (res == nullptr) {
    return nullptr;
  }
  return new J2DPicture(reinterpret_cast<const ResTIMG*>(res));
}

}  // namespace

u8 telescope_scope_status() { return g_step == 11 ? kScopeActive : 0; }

// TP's Hawkeye look (daAlink_c::procCoSubjectivity -> setBodyAngleToCamera,
// with TP Link's stick data from setStickData): the main stick turns him and
// tips the view (speed 512 x stick^2 / zoom, TP's pitch limits, Dusklight's
// invert / mouse / gyro settings), TP's camera follows his camera angles. His
// WW angles in, TP's out. The pan sound as TP's execute plays it.
bool telescope_look(s16* shape_y, s16* body_x) {
  daAlink_c* a = daAlink_getAlinkActorClass();
  // (in his execute)
  if (a == nullptr || link_tp_mode() ||
      !dComIfGp_checkPlayerStatus0(0, kTelescopeLook)) {
    return false;
  }
  a->shape_angle.y = *shape_y;
  if (!g_lookOn) {
    g_lookX = 0;  // (TP Link starts level: his body angle X)
  }
  g_lookOn = true;
  a->mBodyAngle.x = g_lookX;
  a->field_0x310a = g_lookX;
  a->field_0x310c = *shape_y;
  // (TP setStickData)
  a->mStickValue = a->mMoveValue = mDoCPd_c::getStickValue(PAD_1);
  a->mStickAngle = static_cast<s16>(mDoCPd_c::getStickAngle3D(PAD_1) - -0x8000);
  a->offEndResetFlg2(daPy_py_c::ERFLG2_UNK_20);
  const s16 in_y = *shape_y, in_x = g_lookX;
  // (TP: only once its camera is in the view, attention 0x10)
  const BOOL ok = a->setBodyAngleToCamera();
  static int s_n = 0;
  if (std::getenv("ZM_DEV_TELETRACE") && s_n++ % 10 == 0) {
    dev("telescope look: ok {} stick {:.2f} ang {:#x} att {:#x} cam {} y {:#x}->{:#x} x {:#x}->{:#x}",
        static_cast<int>(ok), a->mMoveValue,
        static_cast<int>(static_cast<u16>(a->mStickAngle)),
        static_cast<unsigned>(dComIfGp_getCameraAttentionStatus(0)),
        static_cast<int>(a->field_0x317c),
        static_cast<int>(static_cast<u16>(in_y)),
        static_cast<int>(static_cast<u16>(a->shape_angle.y)),
        static_cast<int>(static_cast<u16>(in_x)),
        static_cast<int>(static_cast<u16>(a->mBodyAngle.x)));
  }
  if (!ok) {
    return false;
  }
  if (a->checkEndResetFlg2(daPy_py_c::ERFLG2_UNK_20) &&
      (a->field_0x310e != a->field_0x310a ||
       a->field_0x3110 != a->field_0x310c)) {
    mDoAud_seStartLevel(Z2SE_AL_HAWK_EYE_PAN, nullptr, 0, 0);
  }
  // (TP clears it at its execute's end, which doesn't run for him)
  a->offEndResetFlg2(daPy_py_c::ERFLG2_UNK_20);
  *shape_y = a->shape_angle.y;
  *body_x = g_lookX = a->mBodyAngle.x;
  return true;
}

// TP's camera reads Link's camera angles (daAlink_c::getCameraAngleX); while
// the view runs, its pitch is the view's
void telescope_cam_x(s16* cam_x) {
  if (g_lookOn && dComIfGp_checkPlayerStatus0(0, kTelescopeLook)) {
    *cam_x = g_lookX;
  }
}

// TP's Hawkeye cuts straight in and out: TP Link is hidden while its camera is
// in his head. WW Link: from the frame the view starts (his status) until TP's
// camera has left his head afterwards (critic r1: his head / eyes filled the
// view)
bool telescope_hides_link() {
  if (!ww_link_active() || link_tp_mode()) {
    return false;
  }
  if (looking() || g_step < 0) {
    return true;  // (the view, and its closing wipe)
  }
  if (g_hideTail <= 0) {
    return false;
  }
  const daAlink_c* a = daAlink_getAlinkActorClass();
  const camera_class* cam =
      static_cast<const camera_class*>(dComIfGp_getCamera(0));
  if (a == nullptr || cam == nullptr) {
    return false;
  }
  // TP Link's own rule (checkPlayerNoDraw: camera attention 2 = TP's camera
  // within its player-hide distance), or the camera still at his head
  return dComIfGp_checkCameraAttentionStatus(0, 2) ||
         cam->view.lookat.eye.abs(a->field_0x34e0) < 150.0f;
}

// Draws the view: the round mask with its wipe, then the zoom arc, its pointer
// and "xN" as they fade in.
void telescope_draw_view();

// After TP's HUD: the view, unless TP's scope drew it this frame.
void telescope_draw() {
  // (TP's view not up (yet): over TP's HUD)
  if (!g_scopeHooked || !g_scopeDrew) {
    telescope_draw_view();
  }
  g_scopeDrew = false;
}

// Once a frame (TP's meter execute): steps the open / close wipe and the time
// he stays hidden after the view.
void telescope_frame() {
  read_tune();
  const bool on = looking();
  if (on) {
    g_hideTail = 30;
  } else if (g_hideTail > 0) {
    --g_hideTail;
  }
  if (!on) {
    g_lookOn = false;
  }
  if (on) {
    if (g_step < 0) {
      g_step = 0;
    }
    if (g_step < 11) {
      if (g_step == 0) {
        dev("telescope: view opens");
      }
      ++g_step;
    }
  } else if (g_step > 0) {
    g_step = -1;
    dev("telescope: view closes");
  }
  // (critic r2) an event takes Link: the view goes at once, no closing wipe
  // over the cutscene (TP drops its scope too)
  if (!on && g_step != 0 && dComIfGp_event_runCheck()) {
    g_step = 0;
    g_hideTail = 0;
    dev("telescope: view cut (event)");
  } else if (g_step < 0) {
    g_step = g_step <= -5 ? 0 : g_step - 1;
  }
}

void telescope_draw_view() {
  // (the frame his status starts, before the meter's step: the wipe's first
  // step)
  const int step = g_step == 0 && looking() ? 1 : g_step;
  if (step == 0 || (step < 0 && dComIfGp_event_runCheck())) {
    return;
  }
  static J2DPicture* s_circle = nullptr;
  static J2DPicture* s_bar = nullptr;
  static J2DPicture* s_pointer = nullptr;
  static bool s_loaded = false;
  if (!s_loaded) {
    s_loaded = true;
    s_circle = picture("circle");
    s_bar = picture("bar");
    s_pointer = picture("pointer");
    dev("telescope: view textures {} {} {}", reinterpret_cast<void*>(s_circle),
        reinterpret_cast<void*>(s_bar), reinterpret_cast<void*>(s_pointer));
  }
  J2DGrafContext* g = dComIfGp_getCurrentGrafPort();
  if (g == nullptr) {
    return;
  }
  g->setup2D();
  // the visible screen as TP's own view sees it (dScope_c::draw: centre
  // FB_*_BASE / 2, mDoGph_gInf_c edges); WWHD's layout (1280 x 720 units)
  // scaled to the height, or smaller when the window is too narrow for the arc
  // and its pointer (they reach 515 units left of the centre at x2) - so every
  // part stays on screen at any window shape
  const f32 left = mDoGph_gInf_c::getMinXF(), top = mDoGph_gInf_c::getMinYF();
  const f32 right = mDoGph_gInf_c::getMaxXF(),
            bottom = mDoGph_gInf_c::getMaxYF();
  const f32 cx = FB_WIDTH_BASE / 2, cy = FB_HEIGHT_BASE / 2;
  const f32 half_w = std::min(cx - left, right - cx),
            half_h = std::min(cy - top, bottom - cy);
  // layout unit -> screen
  const f32 s = std::min(2.0f * half_h / 720.0f, half_w / 530.0f);
  // the open / close wipe: the round mask from 3x to 1x (5 frames), then the
  // scope parts fade in (5 frames)
  f32 wipe = 1.0f, alpha = 1.0f;
  if (step > 0 && step <= 5) {
    wipe = 3.0f - 2.0f * static_cast<f32>(step) / 5.0f;
    alpha = 0.0f;
  } else if (step > 5 && step < 11) {
    alpha = static_cast<f32>(step - 5) / 5.0f;
  } else if (step < 0) {
    const f32 t = static_cast<f32>(-step) / 5.0f;
    wipe = 1.0f + 2.0f * t;
    alpha = 1.0f - t;
  }
  // the round mask: four mirrored quarters around the centre, black beyond them
  const f32 r = g_tune.circle * s * wipe;
  if (s_circle != nullptr) {
    s_circle->setAlpha(0xFF);
    s_circle->draw(cx - r, cy - r, r, r, false, false, false);
    s_circle->draw(cx, cy - r, r, r, true, false, false);
    s_circle->draw(cx - r, cy, r, r, false, true, false);
    s_circle->draw(cx, cy, r, r, true, true, false);
  }
  g->setColor(JUtility::TColor(0, 0, 0, 255));
  const f32 pad = 2000.0f;
  if (cx - r > left - pad) {
    g->fillBox(
        JGeometry::TBox2<f32>(left - pad, top - pad, cx - r, bottom + pad));
  }
  g->fillBox(
      JGeometry::TBox2<f32>(cx + r, top - pad, right + pad, bottom + pad));
  g->fillBox(JGeometry::TBox2<f32>(cx - r, top - pad, cx + r, cy - r));
  g->fillBox(JGeometry::TBox2<f32>(cx - r, cy + r, cx + r, bottom + pad));
  if (alpha <= 0.0f) {
    return;
  }
  const u8 a = static_cast<u8>(255.0f * std::clamp(alpha, 0.0f, 1.0f));
  // the wooden zoom arc (P_TelescopeBar_00 170 x 510, centred) and its pointer
  // (P_Scale_00 154 x 56, right edge on the arc) at the camera's zoom, with
  // "xN" (T_NumScale_00, 101.8 left of the pointer's tip)
  const f32 bs = s * g_tune.bar_scale;
  const f32 bx = cx + g_tune.bar_x * s, by = cy;
  if (s_bar != nullptr) {
    s_bar->setAlpha(a);
    s_bar->draw(bx - 85.0f * bs, by - 255.0f * bs, 170.0f * bs, 510.0f * bs,
                false, false, false);
  }
  const f32 zoom = std::clamp(dComIfGp_getCameraZoomScale(0), 1.0f, 9.0f);
  f32 px, py;
  pointer_at(zoom, &px, &py);
  // (N_Zoom_00 = bar centre + 51)
  const f32 tip_x = cx + (g_tune.bar_x + 51.0f + px) * s, tip_y = cy - py * s;
  if (s_pointer != nullptr) {
    s_pointer->setAlpha(a);
    s_pointer->draw(tip_x - 154.0f * bs, tip_y - 28.0f * bs, 154.0f * bs,
                    56.0f * bs, false, false, false);
  }
  if (JUTFont* font = mDoExt_getMesgFont()) {
    J2DPrint p(font, JUtility::TColor(255, 255, 255, a),
               JUtility::TColor(255, 255, 255, a));
    p.setFontSize(22.0f * bs, 22.0f * bs);
    p.print(tip_x - 125.0f * bs, tip_y + 9.0f * bs, a, "x%d",
            static_cast<int>(zoom + 0.5f));
  }
}

namespace {
// TP's view (dScope_c, TP's round mask) for TP Link; his WWHD view in its place
// while his telescope is up
void on_scope_draw(ModContext*, void* args, void*, void*) {
  dScope_c* sc = mods::arg<dScope_c*>(args, 0);
  // (his view, opening to closing: only for WW Link)
  if ((g_step != 0 || looking()) && !link_tp_mode()) {
    telescope_draw_view();
    g_scopeDrew = true;
    return;
  }
  // (critic r2) unless TP Link plays (Switch Link), TP's scope is only ever his
  // telescope's: not its own closing wipe after ours (it drew its round mask
  // over an event's first frames, before TP's event shows WW Link)
  if (!link_tp_mode()) {
    return;
  }
  ScopeDraw::g_orig(sc);
}
}  // namespace

// Hooks dScope_c::draw; without it the view always draws over TP's HUD.
void install_telescope_hooks() {
  g_scopeHooked = mods::hook::replace<ScopeDraw>(on_scope_draw) == MOD_OK;
  if (!g_scopeHooked) {
    dev("telescope: could not hook dScope_c::draw");
  }
}

}  // namespace zm

// WW Link's Telescope in TP (user picks 2026-11-01): WW's telescope (tww procScope: he stands still, status
// TELESCOPE_LOOK 0x200000, B ends it) on TP's Hawkeye camera - the same status bit, and TP's zoom block in d_camera.cpp
// is WW's own (C-stick, 1 + 8 z, stops at 1x / 5x / 9x) with TP's zoom sounds - under Wind Waker HD's telescope view
// (permanent_2d Telescope_00: a round black mask, the wooden zoom arc with its pointer and "xN"). Look only, no cost.
//
// WW's d_scope screen (the view's frame) is replaced here: its open / close wipe (d_scope.cpp dScp_openProc: the round
// mask closes from 3x to 1x in 5 frames, then the scope fades in over 5; dScp_closeProc: back out in 5), and the scope
// status WW's player reads to leave the view (checkScopeEnd: only while SCOPE_ACTIVE) - zm::telescope_scope_status.
//
// Called from tp_magic.cpp's meter hooks (telescope_frame on dMeter2_Execute, telescope_draw after dMeter2Draw_c::draw).
#include "mod.hpp"

#include "d/d_com_inf_game.h"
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

namespace zm {
bool ww_link_active();             // hooks.cpp
bool link_tp_mode();               // ww_linkswitch.inc
u8* ww_res_load(const std::string& rel);  // ww/resources.cpp

namespace {

constexpr u32 kTelescopeLook = 0x200000;  // WW daPyStts0_TELESCOPE_LOOK_e = TP's Hawkeye status
constexpr u8 kScopeActive = 0x0B;         // WW fopMsgStts_SCOPE_ACTIVE_e

// 0 closed, 1..10 opening (wipe 1..5, fade 6..10), 11 open, -1..-5 closing
int g_step = 0;

// layout (Telescope_00.bflyt, 1280x720 units, y up, from the screen centre); tuning line TELEHUD=circle,barX,barScale
struct Tune {
    f32 circle = 330.0f;  // the round view's radius (the mask's quarter texture spans one radius)
    f32 barX = -292.0f;   // N_Zoom_00 -241 + P_TelescopeBar_00 -51
    f32 barScale = 1.0f;
} g_tune;

void read_tune() {
    static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
    static int s_n = 0;
    if (!s_file || s_n++ % 30 != 0) return;
    std::FILE* f = std::fopen(s_file, "r");
    if (!f) return;
    char line[200];
    while (std::fgets(line, sizeof(line), f)) {
        if (std::strncmp(line, "TELEHUD=", 8) == 0) std::sscanf(line + 8, "%f,%f,%f", &g_tune.circle, &g_tune.barX, &g_tune.barScale);
    }
    std::fclose(f);
}

bool looking() {
    return ww_link_active() && !link_tp_mode() && dComIfGp_checkPlayerStatus0(0, kTelescopeLook);
}

// the pointer's place on the arc (Telescope_00_Scale.bflan: N_Scale_00, frame = (zoom - 1) x 10, relative to N_Zoom_00)
void pointer_at(f32 zoom, f32* x, f32* y) {
    static const f32 kX[9] = {-33.67f, -69.98f, -95.52f, -110.22f, -119.57f, -120.08f, -105.08f, -80.0f, -48.62f};
    static const f32 kY[9] = {-208.0f, -165.0f, -112.0f, -55.0f, 0.0f, 66.0f, 127.0f, 182.0f, 232.0f};
    const f32 t = std::clamp(zoom, 1.0f, 9.0f) - 1.0f;
    const int i = std::min(int(t), 7);
    const f32 u = t - f32(i);
    *x = kX[i] + (kX[i + 1] - kX[i]) * u;
    *y = kY[i] + (kY[i + 1] - kY[i]) * u;
}

J2DPicture* picture(const char* name) {
    u8* res = ww_res_load(std::string("tele/") + name + ".bti");
    if (res == nullptr) return nullptr;
    return new J2DPicture(reinterpret_cast<const ResTIMG*>(res));
}

}  // namespace

u8 telescope_scope_status() { return g_step == 11 ? kScopeActive : 0; }

void telescope_frame() {
    read_tune();
    const bool on = looking();
    if (on) {
        if (g_step < 0) g_step = 0;
        if (g_step < 11) {
            if (g_step == 0) dev("telescope: view opens");
            g_step++;
        }
    } else if (g_step > 0) {
        g_step = -1;
        dev("telescope: view closes");
    } else if (g_step < 0) {
        g_step = g_step <= -5 ? 0 : g_step - 1;
    }
}

void telescope_draw() {
    if (g_step == 0) return;
    static J2DPicture* s_circle = nullptr;
    static J2DPicture* s_bar = nullptr;
    static J2DPicture* s_pointer = nullptr;
    static bool s_loaded = false;
    if (!s_loaded) {
        s_loaded = true;
        s_circle = picture("circle");
        s_bar = picture("bar");
        s_pointer = picture("pointer");
        dev("telescope: view textures {} {} {}", (void*)s_circle, (void*)s_bar, (void*)s_pointer);
    }
    J2DGrafContext* g = dComIfGp_getCurrentGrafPort();
    if (g == nullptr) return;
    g->setup2D();
    const JGeometry::TBox2<f32>* o = static_cast<J2DOrthoGraph*>(g)->getOrtho();
    const f32 left = o->i.x, top = o->i.y, right = o->f.x, bottom = o->f.y;
    const f32 cx = 0.5f * (left + right), cy = 0.5f * (top + bottom);
    const f32 s = (bottom - top) / 720.0f;  // layout unit -> screen
    // the open / close wipe: the round mask from 3x to 1x (5 frames), then the scope parts fade in (5 frames)
    f32 wipe = 1.0f, alpha = 1.0f;
    if (g_step > 0 && g_step <= 5) {
        wipe = 3.0f - 2.0f * f32(g_step) / 5.0f;
        alpha = 0.0f;
    } else if (g_step > 5 && g_step < 11) {
        alpha = f32(g_step - 5) / 5.0f;
    } else if (g_step < 0) {
        const f32 t = f32(-g_step) / 5.0f;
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
    if (cx - r > left - pad) g->fillBox(JGeometry::TBox2<f32>(left - pad, top - pad, cx - r, bottom + pad));
    g->fillBox(JGeometry::TBox2<f32>(cx + r, top - pad, right + pad, bottom + pad));
    g->fillBox(JGeometry::TBox2<f32>(cx - r, top - pad, cx + r, cy - r));
    g->fillBox(JGeometry::TBox2<f32>(cx - r, cy + r, cx + r, bottom + pad));
    if (alpha <= 0.0f) return;
    const u8 a = u8(255.0f * std::clamp(alpha, 0.0f, 1.0f));
    // the wooden zoom arc (P_TelescopeBar_00 170 x 510, centred) and its pointer (P_Scale_00 154 x 56, right edge on the
    // arc) at the camera's zoom, with "xN" (T_NumScale_00, 101.8 left of the pointer's tip)
    const f32 bs = s * g_tune.barScale;
    const f32 bx = cx + g_tune.barX * s, by = cy;
    if (s_bar != nullptr) {
        s_bar->setAlpha(a);
        s_bar->draw(bx - 85.0f * bs, by - 255.0f * bs, 170.0f * bs, 510.0f * bs, false, false, false);
    }
    const f32 zoom = std::clamp(dComIfGp_getCameraZoomScale(0), 1.0f, 9.0f);
    f32 px, py;
    pointer_at(zoom, &px, &py);
    const f32 tipX = cx + (g_tune.barX + 51.0f + px) * s, tipY = cy - py * s;  // (N_Zoom_00 = bar centre + 51)
    if (s_pointer != nullptr) {
        s_pointer->setAlpha(a);
        s_pointer->draw(tipX - 154.0f * bs, tipY - 28.0f * bs, 154.0f * bs, 56.0f * bs, false, false, false);
    }
    if (JUTFont* font = mDoExt_getMesgFont()) {
        J2DPrint p(font, JUtility::TColor(255, 255, 255, a), JUtility::TColor(255, 255, 255, a));
        p.setFontSize(22.0f * bs, 22.0f * bs);
        p.print(tipX - 125.0f * bs, tipY + 9.0f * bs, a, "x%d", int(zoom + 0.5f));
    }
}

}  // namespace zm

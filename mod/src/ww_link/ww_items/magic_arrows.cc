// Fire / Ice / Light Arrows in TP (user picks 2026-10-30/31, memory
// zeldamix-magic-items). WW's arrow (tww d_a_arrow.cpp, running inside TP's
// arrow process: arrows.cc) flies as in Wind Waker; port rules make its hits
// TP's: a TP arrow (AT_TYPE_ARROW) with TP's FIRE / ICE / LIGHT material
// (ZmArrowMtrl, arrows.inc) - fire burns what TP's fire burns (webs,
// crates, boxes), ice freezes bombs, light is Zelda's light arrow (TP's enemies
// die at one hit, d_cc_uty.cpp cc_at_check). Here:
//   - FireArrowProbe: TP's torches and candles light only from the Lantern's
//     swing (GetAtType() == AT_TYPE_LANTERN_SWING with FIRE,
//     d_a_obj_lv1Candle00.cpp:186 ...): where a fire arrow hits something, one
//     frame of a lantern-type FIRE sphere that reaches only those torches;
//   - ArrowTintOn: WW's scene colour where an elemental arrow lands (tww
//     d_kankyo.cpp dKy_arrowcol_chg_on / _move: ambient eased to red / blue /
//     yellow and back, through TP's same add-colour setters).
#include <cstdlib>
#include <cstring>

#include "mod.h"

#include "d/d_cc_d.h"
#include "d/d_cc_s.h"
#include "d/d_com_inf_game.h"
#include "d/d_kankyo.h"
#include "d/actor/d_a_alink.h"
#include "f_op/f_op_actor_mng.h"
#include "SSystem/SComponent/c_lib.h"
#include "SSystem/SComponent/c_math.h"
#include "ww_link/tp_side_modules.h"

namespace zm {
namespace {
// the Lantern's flame as TP sets it (d_a_alink_kandelaar.inc
// initKandelaarSwing: LANTERN_SWING, atp 0, FIRE), with "stop
// no-continuous-hit" (it is Link's process id, d_cc_s.cpp:217)
constexpr dCcD_SrcSph kFireProbe = {
    {
        {0x0, {{AT_TYPE_LANTERN_SWING, 0x0, 0x1B}, {0x0, 0x0}, 0x0}},
        {dCcD_SE_NONE, 0x0, 0x0, dCcD_MTRL_FIRE, 0x4},
        {dCcD_SE_NONE, 0x0, 0x0, 0x0, 0x0},
        {0x0},
    },
    {{{0.0f, 0.0f, 0.0f}, 40.0f}},
};
// The probe: that sphere, owned by TP Link.
struct Probe {
  dCcD_Stts stts;
  dCcD_Sph sph;
  bool ready = false;  // its sphere set up from kFireProbe
  int frames = 0;      // frames left to put it into TP's collision pass
};
Probe* g_probe = nullptr;  // made at the first fire arrow hit (never freed)

// Returns whether a TP actor of profile `name` is one the probe may light.
bool Torch(s16 name) {
  switch (name) {
    case fpcNm_Obj_Lv1Cdl00_e:  // (also fireWood2)
    case fpcNm_Obj_Lv1Cdl01_e:
    case fpcNm_Obj_Lv2Candle_e:
    case fpcNm_Obj_FireWood_e:
    case fpcNm_Tag_KtOnFire_e:
    case fpcNm_Obj_WdStick_e: return true;
    default: return false;
  }
}

// WW's tint (d_kankyo.cpp dKy_arrowcol_chg_move): 0x10 fire / 0x20 ice / 0x30
// light rising, +0x30 falling
int g_tint_flag = 0;
f32 g_tint_ratio = 0.0f;  // how far the tint is in (0..1)
}  // namespace

void FireArrowProbe(const cXyz& pos) {
  daAlink_c* link = daAlink_getAlinkActorClass();
  if (link == nullptr) {
    return;
  }
  if (g_probe == nullptr) {
    g_probe = new Probe();  // (mod heap)
  }
  Probe& p = *g_probe;
  p.stts.Init(0xFF, 0xFF, link);
  if (!p.ready) {
    p.sph.Set(kFireProbe);
    p.sph.SetStts(&p.stts);
    p.sph.OnAtNoHitMark();
    p.ready = true;
  }
  p.sph.ResetAtHit();
  p.sph.SetC(pos);
  p.sph.OnAtSetBit();
  p.frames = 1;
  ::zm::Dev("fire arrow: torch probe at ({:.0f}, {:.0f}, {:.0f})", pos.x, pos.y,
            pos.z);
}

// ww_link/ww_items/deku_leaf.cc's dCcS::ChkNoHitGAtTg hook: the probe reaches
// TP's torches only
bool FireProbeBlocks(const cCcD_GObjInf* at, const cCcD_GObjInf* tg) {
  if (g_probe == nullptr || at != &g_probe->sph) {
    return false;
  }
  cCcD_Stts* st = const_cast<cCcD_GObjInf*>(tg)->GetStts();
  fopAc_ac_c* ac = st != nullptr ? st->GetAc() : nullptr;
  return ac == nullptr || !Torch(fopAcM_GetName(ac));
}

// WW's dKy_arrowcol_chg_on: starts the tint, `mode` 1 ice, 2 light, any other
// fire; nothing while one runs.
void ArrowTintOn(int mode) {
  if (g_tint_flag != 0) {
    return;  // (WW: one at a time)
  }
  g_tint_flag = mode == 1 ? 0x20 : mode == 2 ? 0x30 : 0x10;
}

namespace {
// lab ZM_DEV_ARROWGALLERY=kind[,dist]: one TP target that far (default 500) in
// front of Link, 90 frames in: torch (an unlit Forest Temple torch, switch
// 0x7E), web (a wall web, Obj_web0), crate (a wooden crate, Obj_Carry type 2)
void ArrowLab() {
  static int s_frames = 0;
  const char* e = std::getenv("ZM_DEV_ARROWGALLERY");
  if (e == nullptr || s_frames < 0 || ++s_frames < 90) {
    return;
  }
  s_frames = -1;
  daAlink_c* link = daAlink_getAlinkActorClass();
  if (link == nullptr) {
    return;
  }
  struct Kind {
    const char* name;
    s16 proc;
    u32 param;
    s16 angle_z;
  };
  static const Kind kKinds[] = {
      {"torch", fpcNm_Obj_Lv1Cdl00_e, 0xFFFF007E, 0},
      {"web", fpcNm_OBJ_WEB0_e, 0xFFFFFFFF, 0},
      {"crate", fpcNm_Obj_Carry_e, 0x00000000, 2 << 1},
  };
  f32 dist = 500.0f;
  if (const char* c = std::strchr(e, ',')) {
    dist = static_cast<f32>(std::atof(c + 1));
  }
  for (const Kind& k : kKinds) {
    const size_t n = std::strlen(k.name);
    if (std::strncmp(e, k.name, n) != 0 || (e[n] != 0 && e[n] != ',')) {
      continue;
    }
    const s16 yaw = link->shape_angle.y;
    cXyz pos(link->current.pos.x + dist * cM_ssin(yaw), link->current.pos.y,
             link->current.pos.z + dist * cM_scos(yaw));
    csXyz ang(0, static_cast<s16>(yaw + 0x8000), k.angle_z);
    const fpc_ProcID id = fopAcM_create(
        k.proc, k.param, &pos, fopAcM_GetRoomNo(link), &ang, nullptr, -1);
    ::zm::Dev("lab: arrow gallery {} (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
              k.name, static_cast<int>(id), pos.x, pos.y, pos.z);
  }
}
}  // namespace

// Every frame after Link's (tp_player_hooks.cc)
void MagicArrowsFrame() {
  ArrowLab();
  if (g_probe != nullptr && g_probe->ready) {
    if (g_probe->frames > 0) {
      dComIfG_Ccsp()->Set(&g_probe->sph);
      --g_probe->frames;
    } else if (g_probe->sph.ChkAtSet()) {
      g_probe->sph.OffAtSetBit();
      g_probe->sph.ResetAtHit();
    }
  }
  if (g_tint_flag == 0) {
    return;
  }
  // WW's targets (fire, ice, light) in WW's 0-255 ambient; TP's ambient runs at
  // a quarter (its materials light x 4)
  static const s16 kAmb[3][3] = {
      {0xBE, 0x78, 0x78}, {0x3C, 0x96, 0xE6}, {0x50, 0x50, 0x14}};
  static const f32 kScale =
      std::getenv("ZM_DEV_TINTSCALE")
          ? static_cast<f32>(std::atof(std::getenv("ZM_DEV_TINTSCALE")))
          : 0.25f;
  // (0x10 / 0x40 fire, 0x20 / 0x50 ice, 0x30 / 0x60 light)
  const s16* ww_amb = kAmb[((g_tint_flag >> 4) - 1) % 3];
  const s16 amb[3] = {static_cast<s16>(ww_amb[0] * kScale),
                      static_cast<s16>(ww_amb[1] * kScale),
                      static_cast<s16>(ww_amb[2] * kScale)};
  if (g_tint_flag < 0x40) {
    cLib_addCalc(&g_tint_ratio, 1.0f, 0.5f, 0.1f, 0.001f);
    if (g_tint_ratio >= 1.0f) {
      g_tint_flag += 0x30;
    }
  } else {
    cLib_addCalc(&g_tint_ratio, 0.0f, 0.5f, 0.05f, 0.001f);
    if (g_tint_ratio < 1.0e-10f) {
      g_tint_ratio = 0.0f;
      g_tint_flag = 0;
    }
  }
  dScnKy_env_light_c& env = g_env_light;
  dKy_actor_addcol_amb_set(static_cast<s16>(amb[0] - env.actor_amb_col.r),
                           static_cast<s16>(amb[1] - env.actor_amb_col.g),
                           static_cast<s16>(amb[2] - env.actor_amb_col.b),
                           g_tint_ratio);
  dKy_bg_addcol_amb_set(static_cast<s16>(amb[0] - env.bg_amb_col[0].r),
                        static_cast<s16>(amb[1] - env.bg_amb_col[0].g),
                        static_cast<s16>(amb[2] - env.bg_amb_col[0].b),
                        g_tint_ratio);
  dKy_bg1_addcol_amb_set(static_cast<s16>(amb[0] - env.bg_amb_col[1].r),
                         static_cast<s16>(amb[1] - env.bg_amb_col[1].g),
                         static_cast<s16>(amb[2] - env.bg_amb_col[1].b),
                         g_tint_ratio);
}

}  // namespace zm

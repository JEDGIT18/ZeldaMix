// The Skull Hammer in TP (user picks 2026-10-30, memory zeldamix-magic-items).
// WW's hammer (tww d_a_player_hammer.inc) runs as in Wind Waker; port rules
// make its swings TP's Ball and Chain hits (AT_TYPE_IRON_BALL: smash / jump
// smash power 3 = TP's thrown ball, side swing 2) and, when the smash hits the
// ground (WW setHammerQuake with a ground poly), call hammer_shock here: TP's
// Dominion Rod statue ground shock (d_a_cstatue.cpp, daCstatue_c execute: at
// its hammer's ground frame 17 a cylinder of AT type 0x2000000, atp 1, AtSe 21,
// radius 240 growing 36 a frame to 384, height 200, its centre 100 under the
// ground, set until the swing's frame 30 = 13 frames) - TP breaks Armos and
// spike traps and turns over Gohma larvae and Twilight Vermin with it. WW's
// quake look and sound stay WW's. No magic cost; not heavy (WW).
#include <cstdlib>
#include <cstring>

#include "mod.hpp"

#include "d/d_cc_d.h"
#include "d/d_cc_s.h"
#include "d/d_com_inf_game.h"
#include "d/actor/d_a_alink.h"
#include "f_op/f_op_actor_mng.h"
#include "SSystem/SComponent/c_lib.h"
#include "SSystem/SComponent/c_math.h"

namespace zm {
// His Skull Hammer smash is winding up.
bool ww_body_hammer_ready();  // ww_body.inc
namespace {
// d_a_cstatue.cpp l_cylSrc as its ground-shock cylinder sets it (type
// 0x2000000, atp 1, AtSe 21, no TG / CO), plus "stop no-continuous-hit" (GObjAt
// SPrm 0x4): TP's shock is the statue's process, ours is Link's - the swing
// that just hit a target (Link's id) made TP's no-continuous-hit rule
// (dCcS::ChkAtTgHitAfterCross, targets with GObjTg SPrm 2: Armos...) refuse the
// shock for as long as it touched it. TP's own rule for the shock (one hit per
// such target while it stays touching) is kept by hammer_shock_blocks().
constexpr dCcD_SrcCyl kShockCyl = {
    {
        {0x0, {{0x2000000, 0x1, 0x12}, {0x0, 0x0}, 0x0}},
        {21, 0x0, 0x0, 0x0, 0x4},
        {dCcD_SE_NONE, 0x0, 0x0, 0x0, 0x0},
        {0x0},
    },
    {{{0.0f, 0.0f, 0.0f}, 240.0f, 200.0f}},
};
// TP: the statue's swing frames 17..29 at rate 1
constexpr int kShockFrames = 13;

// The shock: one cylinder with Link as its owner, set up on the first smash
// and re-armed by each one.
struct Shock {
  dCcD_Stts stts;
  dCcD_Cyl cyl;
  // cyl is set up (kShockCyl, hit callback).
  bool ready = false;
  int frames = 0;  // frames left set
  // set by hammer_shock this frame (his execute): hammer_frame doesn't grow it
  // yet
  bool fresh = false;
  fpc_ProcID hit[16];  // the targets this shock hit
  int n_hit = 0;
};
// Made on the first smash (never freed); null until then.
Shock* g_shock = nullptr;

// The shock's AT hit callback: notes each target hit (up to 16).
void on_shock_hit(fopAc_ac_c*, dCcD_GObjInf*, fopAc_ac_c* tg_ac,
                  dCcD_GObjInf*) {
  if (g_shock == nullptr || tg_ac == nullptr || g_shock->n_hit >= 16) {
    return;
  }
  g_shock->hit[g_shock->n_hit++] = fopAcM_GetID(tg_ac);
}
}  // namespace

// ww/tp_dekuleaf.cpp's dCcS::ChkNoHitGAtTg hook: TP's no-continuous-hit rule
// for the shock, as for the statue's own (a target that refuses continuous hits
// is hit once while the shock touches it)
bool hammer_shock_blocks(const cCcD_GObjInf* at, const cCcD_GObjInf* tg) {
  if (g_shock == nullptr || at != &g_shock->cyl) {
    return false;
  }
  dCcD_GObjInf* t =
      const_cast<dCcD_GObjInf*>(static_cast<const dCcD_GObjInf*>(tg));
  if (!t->ChkTgNoConHit()) {
    return false;
  }
  cCcD_Stts* st = t->GetStts();
  fopAc_ac_c* ac = st != nullptr ? st->GetAc() : nullptr;
  if (ac == nullptr) {
    return false;
  }
  const fpc_ProcID id = fopAcM_GetID(ac);
  for (int i = 0; i < g_shock->n_hit; ++i) {
    if (g_shock->hit[i] == id) {
      return true;
    }
  }
  return false;
}

void hammer_shock(const cXyz& ground) {
  daAlink_c* link = daAlink_getAlinkActorClass();
  if (link == nullptr) {
    return;
  }
  if (g_shock == nullptr) {
    g_shock = new Shock();  // (mod heap)
  }
  Shock& s = *g_shock;
  // TP: hits name the attacker by process id - Link's (each scene's)
  s.stts.Init(0xFF, 0xFF, link);
  if (!s.ready) {
    s.cyl.Set(kShockCyl);
    s.cyl.SetStts(&s.stts);
    s.cyl.OnAtNoHitMark();
    s.cyl.SetAtHitCallback(on_shock_hit);
    s.ready = true;
  }
  cXyz c = ground;
  c.y -= 100.0f;  // TP: centre 100 under the ground
  s.cyl.ResetAtHit();
  s.n_hit = 0;
  s.cyl.SetC(c);
  s.cyl.SetR(240.0f);
  s.cyl.SetH(200.0f);
  s.cyl.OnAtSetBit();
  dComIfG_Ccsp()->Set(&s.cyl);
  s.frames = kShockFrames - 1;
  s.fresh = true;
  ::zm::dev("hammer: ground shock at ({:.0f}, {:.0f}, {:.0f})", ground.x,
            ground.y, ground.z);
}

namespace {
// lab ZM_DEV_HAMMERGALLERY=kind[,dist]: one TP target that far (default 160) in
// front of Link, 90 frames in (WW or TP Link): icewall (Snowpeak ice wall
// Obj_IceWall, scale 1), iceblock (Snowpeak ice block, no path), stone /
// bigstone (Obj_Stone), armos (E_AI, home 500), larva (Gohma larva E_GM
// normal), vermin (Twilight Vermin E_YG); kind[,dist],late = spawned when his
// smash starts winding up (roaming targets: they're still there at the impact)
void hammer_lab(daAlink_c* link) {
  static int s_frames = 0;
  const char* e = std::getenv("ZM_DEV_HAMMERGALLERY");
  if (e == nullptr || s_frames < 0) {
    return;
  }
  if (std::strstr(e, ",late") != nullptr) {
    if (++s_frames < 90 || !ww_body_hammer_ready()) {
      return;
    }
    s_frames = -1;
  } else {
    if (++s_frames < 90) {
      return;
    }
    s_frames = -1;
  }
  struct Kind {
    const char* name;
    s16 proc;
    u32 param;
    f32 up;
  };
  static const Kind kKinds[] = {
      {"icewall", fpcNm_Obj_IceWall_e,
       (10u << 0x1A) | (10u << 0x15) | (10u << 0x10) | 0xFFu, 0.0f},
      {"iceblock", fpcNm_Obj_IceBlock_e, 0xFFFFFFFF, 0.0f},
      {"stone", fpcNm_Obj_Stone_e, 0xFFFFFF00, 0.0f},
      {"bigstone", fpcNm_Obj_Stone_e, 0xFFFFFF01, 0.0f},
      {"armos", fpcNm_E_AI_e, 0xFFFF0005, 0.0f},
      {"larva", fpcNm_E_GM_e, 0xFFFFFF02, 0.0f},
      {"vermin", fpcNm_E_YG_e, 0xFFFFFFFF, 0.0f},
  };
  f32 dist = 160.0f;
  if (const char* c = std::strchr(e, ',')) {
    dist = static_cast<f32>(std::atof(c + 1));
  }
  for (const Kind& k : kKinds) {
    const size_t n = std::strlen(k.name);
    if (std::strncmp(e, k.name, n) != 0 || (e[n] != 0 && e[n] != ',')) {
      continue;
    }
    const s16 yaw = link->shape_angle.y;
    cXyz pos(link->current.pos.x + dist * cM_ssin(yaw),
             link->current.pos.y + k.up,
             link->current.pos.z + dist * cM_scos(yaw));
    csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
    const fpc_ProcID id = fopAcM_create(
        k.proc, k.param, &pos, fopAcM_GetRoomNo(link), &ang, nullptr, -1);
    ::zm::dev("lab: hammer gallery {} (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
              k.name, static_cast<int>(id), pos.x, pos.y, pos.z);
  }
}
}  // namespace

// Every frame after Link's (hooks.cpp): the shock keeps TP's statue timing and
// growth
void hammer_frame(daAlink_c* link) {
  if (link != nullptr) {
    hammer_lab(link);
  }
  if (g_shock == nullptr || !g_shock->ready) {
    return;
  }
  Shock& s = *g_shock;
  static const bool s_trace = std::getenv("ZM_DEV_HITSETRACE") != nullptr;
  if (s_trace && (s.frames > 0 || s.fresh)) {
    fopAc_ac_c* ac = s.cyl.ChkAtHit() ? s.cyl.GetAtHitAc() : nullptr;
    const cXyz* c = &s.cyl.GetC();
    struct Near {
      const cXyz* c;
      fopAc_ac_c* best;
      f32 d;
    } nr{c, nullptr, 1.0e9f};
    fopAcM_Search(
        [](void* p, void* data) -> void* {
          fopAc_ac_c* a = static_cast<fopAc_ac_c*>(p);
          Near& n = *static_cast<Near*>(data);
          const s16 nm = fopAcM_GetName(a);
          if (nm == fpcNm_E_AI_e || nm == fpcNm_E_GM_e || nm == fpcNm_E_YG_e) {
            const f32 d = a->current.pos.absXZ(*n.c);
            if (d < n.d) {
              n.d = d, n.best = a;
            }
          }
          return nullptr;
        },
        &nr);
    ::zm::dev(
        "hammer shock: frame {} set {} R {:.0f} at ({:.0f}, {:.0f}, {:.0f}) hit {} {:#x} | nearest foe {:#x} xz {:.0f} y {:.0f}",
        kShockFrames - s.frames, static_cast<int>(s.cyl.ChkAtSet() != 0),
        s.cyl.GetR(), c->x, c->y, c->z, static_cast<int>(s.cyl.ChkAtHit() != 0),
        ac ? static_cast<int>(fopAcM_GetName(ac)) : -1,
        nr.best ? static_cast<int>(fopAcM_GetName(nr.best)) : -1, nr.d,
        nr.best ? nr.best->current.pos.y : 0.0f);
  }
  if (s.fresh) {
    s.fresh = false;
    return;
  }
  if (s.frames <= 0) {
    if (s.cyl.ChkAtSet()) {
      s.cyl.OffAtSetBit();
      s.cyl.ResetAtHit();
    }
    return;
  }
  f32 r = s.cyl.GetR();
  cLib_chaseF(&r, 384.0f, 36.0f);
  s.cyl.SetR(r);
  dComIfG_Ccsp()->Set(&s.cyl);
  --s.frames;
}

}  // namespace zm

// The Deku Leaf's gust in TP (user picks 2026-10-30, memory
// zeldamix-magic-items). WW's swing (tww d_a_player_fan.inc) runs as in Wind
// Waker and moves its gust capsule (mFanWindCps) and its burst sphere
// (mFanWindSph); their WW attack type (AT_TYPE_WIND, 1 << 21 = TP's Iron Boots
// roll) is taken off by a port rule and the WW code hands their shape to TP
// colliders here every frame it sets them:
//   - TP's GALE wind: TP's Gale Boomerang gust (d_a_boomerang.cpp
//     l_windAtCylSrc: AT_TYPE_BOOMERANG, atp 0, SPrm 0x1B, material WIND, also
//     a mass collider so grass and flowers sway). TP's propellers
//     (Obj_Swpropeller) spin, torches and candles go out (fireWood2 /
//     lv1Candle00 / 01 / lv2Candle: boomerang type + WIND material), torch
//     stands (EP) fall as for TP's boomerang. Enemies: only the ones with a
//     wind action (e_ba, e_yk, e_st, e_ge, e_ym, e_ws, ni, e_hz: their
//     boomerang branch; with no boomerang to follow they reel and recover).
//     Nothing else: TP's boomerang "carry" (items, keys, pots, bugs, bombs
//     following the boomerang) needs a real boomerang.
//   - TP's TORNADO wind: obj_tornado's capsule (AT_TYPE_LANTERN_SWING, SPrm
//     0x11, material WIND, with the gust's push as its AtVec): TP's pots
//     (Obj_Carry) and bombs (NBOMB) are pushed by it.
// Both are filtered per target in TP's own hit test (dCcS::ChkNoHitGAtTg), so
// each reaches only its list. WW's squal (dKyw_squal_set, the gust's point wind
// for grass / flags / laundry) is TP's dKyw_plight_collision_set (same code,
// TP's name; port rule).
#include <cstdlib>
#include <iterator>

#include "mod.h"

#include "mods/svc/hook.hpp"

#include "d/d_cc_d.h"
#include "d/d_cc_s.h"
#include "d/d_com_inf_game.h"
#include "d/actor/d_a_alink.h"
#include "f_op/f_op_actor_mng.h"
#include "SSystem/SComponent/c_math.h"
#include <cstring>

DEFINE_HOOK_SYMBOL("dCcS::ChkNoHitGAtTg",
                   bool(dCcS*, const cCcD_GObjInf*, const cCcD_GObjInf*,
                        cCcD_GStts*, cCcD_GStts*),
                   CcNoHitAtTg);
// lab ZM_DEV_HITSETRACE=1: every hit of Link's attacks on a TP target, as TP's
// collision records it
DEFINE_HOOK_SYMBOL("dCcS::SetAtTgGObjInf",
                   void(dCcS*, bool, bool, cCcD_Obj*, cCcD_Obj*, cCcD_GObjInf*,
                        cCcD_GObjInf*, cCcD_Stts*, cCcD_Stts*, cCcD_GStts*,
                        cCcD_GStts*, cXyz*),
                   CcSetAtTg);
#include "ww_link/cutscenes/heros_shade_lessons.h"
#include "ww_link/tp_side_modules.h"

namespace zm {
namespace {
// The TP collider sources of the two winds (see the file comment), as a
// capsule (the gust) and a sphere (the burst); shapes are set every frame.
constexpr dCcD_SrcCps kGaleCps = {
    {
        {0, {{AT_TYPE_BOOMERANG, 0, 0x1B}, {0, 0}, 0}},
        {dCcD_SE_NONE, 0, 0, dCcD_MTRL_WIND, {2}},
        {dCcD_SE_NONE, 0, 0, 0, {0}},
        {0},
    },
    {{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 70.0f}},
};
constexpr dCcD_SrcCps kTornadoCps = {
    {
        {0, {{AT_TYPE_LANTERN_SWING, 0, 0x11}, {0, 0}, 0}},
        {dCcD_SE_NONE, 0, 0, dCcD_MTRL_WIND, {2}},
        {dCcD_SE_NONE, 0, 0, 0, {0}},
        {0},
    },
    {{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 70.0f}},
};
constexpr dCcD_SrcSph kGaleSph = {
    {
        {0, {{AT_TYPE_BOOMERANG, 0, 0x1B}, {0, 0}, 0}},
        {dCcD_SE_NONE, 0, 0, dCcD_MTRL_WIND, {2}},
        {dCcD_SE_NONE, 0, 0, 0, {0}},
        {0},
    },
    {{{0.0f, 0.0f, 0.0f}, 100.0f}},
};
constexpr dCcD_SrcSph kTornadoSph = {
    {
        {0, {{AT_TYPE_LANTERN_SWING, 0, 0x11}, {0, 0}, 0}},
        {dCcD_SE_NONE, 0, 0, dCcD_MTRL_WIND, {2}},
        {dCcD_SE_NONE, 0, 0, 0, {0}},
        {0},
    },
    {{{0.0f, 0.0f, 0.0f}, 100.0f}},
};

// The burst sphere (WW pushes each thing away from its centre: tww d_a_tsubo /
// d_a_bomb2 take the sphere's normal at the target, GetNVec). TP's tornado wind
// carries ONE push (AtVec) that pots and bombs read (d_a_nbomb.cpp:64 at the
// hit, d_a_obj_carry.cpp at their execute), so each pot / bomb inside the burst
// gets its own TP tornado sphere, pushing it away from his centre, that reaches
// only it.
constexpr int kBurstMax = 8;

// The gust's TP colliders.
struct Gust {
  dCcD_Stts stts;
  dCcD_Cps gale_cps, tornado_cps;
  dCcD_Sph gale_sph, tornado_sph[kBurstMax];
  // the pot / bomb each burst sphere may reach (fpcM_ERROR_PROCESS_ID_e: none)
  fpc_ProcID burst_target[kBurstMax];
  bool ready = false;
};
// Made by GustState() on first use, never freed.
Gust* g_gust = nullptr;

// Returns the gust's colliders, set up once Link exists; their owner is set to
// this scene's Link on every call.
Gust& GustState() {
  if (g_gust == nullptr) {
    g_gust = new Gust();  // (mod heap: not TP's)
  }
  Gust& g = *g_gust;
  daAlink_c* link = daAlink_getAlinkActorClass();
  // TP: hits name the attacker by process id - Link's (each scene's)
  if (link != nullptr) {
    g.stts.Init(0xFF, 0xFF, link);
  }
  if (!g.ready && link != nullptr) {
    g.gale_cps.Set(kGaleCps);
    g.tornado_cps.Set(kTornadoCps);
    g.gale_sph.Set(kGaleSph);
    for (dCcD_GObjInf* o : {static_cast<dCcD_GObjInf*>(&g.gale_cps),
                            static_cast<dCcD_GObjInf*>(&g.tornado_cps),
                            static_cast<dCcD_GObjInf*>(&g.gale_sph)}) {
      o->SetStts(&g.stts);
      o->OnAtNoHitMark();
    }
    for (int i = 0; i < kBurstMax; ++i) {
      g.tornado_sph[i].Set(kTornadoSph);
      g.tornado_sph[i].SetStts(&g.stts);
      g.tornado_sph[i].OnAtNoHitMark();
      g.burst_target[i] = fpcM_ERROR_PROCESS_ID_e;
    }
    g.ready = true;
  }
  return g;
}

// Returns whether `o` is one of the GALE colliders.
bool IsGale(const cCcD_GObjInf* o) {
  return g_gust != nullptr &&
         (o == &g_gust->gale_cps || o == &g_gust->gale_sph);
}
// burst sphere slot of o, or -1
int BurstSlot(const cCcD_GObjInf* o) {
  if (g_gust == nullptr) {
    return -1;
  }
  for (int i = 0; i < kBurstMax; ++i) {
    if (o == &g_gust->tornado_sph[i]) {
      return i;
    }
  }
  return -1;
}
// Returns whether `o` is one of the TORNADO colliders.
bool IsTornado(const cCcD_GObjInf* o) {
  return g_gust != nullptr && (o == &g_gust->tornado_cps || BurstSlot(o) >= 0);
}

// The TP actors the GALE wind reaches (the file comment's list, and the Hero's
// Shade in his lessons).
bool GaleTarget(s16 name) {
  switch (name) {
    case fpcNm_Obj_Swpropeller_e:
    case fpcNm_Obj_Lv1Cdl00_e:  // (also fireWood2's profile)
    case fpcNm_Obj_Lv1Cdl01_e:
    case fpcNm_Obj_Lv2Candle_e:
    case fpcNm_EP_e:
    case fpcNm_E_BA_e:
    case fpcNm_E_YK_e:
    case fpcNm_E_ST_e:
    case fpcNm_E_GE_e:
    case fpcNm_E_YM_e:
    case fpcNm_E_WS_e:
    case fpcNm_NI_e:
    case fpcNm_E_HZ_e: return true;
    default: return ShadeGustTarget(name);
  }
}
// The TP actors the TORNADO wind reaches: pots and bombs.
bool TornadoTarget(s16 name) {
  return name == fpcNm_Obj_Carry_e || name == fpcNm_NBOMB_e;
}

// TP's AT/TG pair test: our winds reach only their lists (no actor = grass and
// the like: allowed)
void OnNoHit(ModContext*, void* args, void* retval, void*) {
  dCcS* ccs = mods::arg<dCcS*>(args, 0);
  const cCcD_GObjInf* at = mods::arg<const cCcD_GObjInf*>(args, 1);
  const cCcD_GObjInf* tg = mods::arg<const cCcD_GObjInf*>(args, 2);
  bool r = CcNoHitAtTg::g_orig(ccs, at, tg, mods::arg<cCcD_GStts*>(args, 3),
                               mods::arg<cCcD_GStts*>(args, 4));
  if (!r && HammerShockBlocks(at, tg)) {
    r = true;  // (ww_link/ww_items/skull_hammer.cc)
  }
  if (!r && FireProbeBlocks(at, tg)) {
    r = true;  // (ww_link/ww_items/magic_arrows.cc)
  }
  if (!r && (IsGale(at) || IsTornado(at))) {
    cCcD_Stts* st = const_cast<cCcD_GObjInf*>(tg)->GetStts();
    fopAc_ac_c* ac = st != nullptr ? st->GetAc() : nullptr;
    if (ac != nullptr) {
      const s16 name = fopAcM_GetName(ac);
      bool ok = IsGale(at) ? GaleTarget(name) : TornadoTarget(name);
      const int slot = BurstSlot(at);
      // (its own pot / bomb only)
      if (slot >= 0 && fopAcM_GetID(ac) != g_gust->burst_target[slot]) {
        ok = false;
      }
      if (!ok) {
        r = true;
      }
    }
  }
  if (retval) {
    *static_cast<bool*>(retval) = r;
  }
}
}  // namespace

// one of the gust's TP colliders (ww_link/cutscenes/heros_shade_lessons.cc
// tells his lesson hits apart)
bool LeafGustObj(const cCcD_GObjInf* o) { return IsGale(o) || IsTornado(o); }

// Lab ZM_DEV_GUSTTRACE=1: traces the hits TP's collision recorded on the gust's
// colliders.
void TraceHits(Gust& g) {
  static const bool kDevGustTraceOn =
      std::getenv("ZM_DEV_GUSTTRACE") != nullptr;
  if (!kDevGustTraceOn) {
    return;
  }
  auto one = [&](dCcD_GObjInf* o) {
    if (o->ChkAtHit()) {
      fopAc_ac_c* ac = o->GetAtHitAc();
      ::zm::Dev("leaf gust: {} {} hit {:#x}", IsGale(o) ? "gale" : "tornado",
                (o == &g.gale_sph || BurstSlot(o) >= 0) ? "burst" : "gust",
                ac ? static_cast<int>(fopAcM_GetName(ac)) : -1);
    }
  };
  one(&g.gale_cps);
  one(&g.tornado_cps);
  one(&g.gale_sph);
  for (dCcD_Sph& s : g.tornado_sph) {
    one(&s);
  }
}

// TP's tornado push strength (obj_tornado: 30 x its scale; WW's gust step is
// ~200 a frame, which threw TP's pots away). Lab: ZM_DEV_LEAFPUSH=n.
f32 TornadoPush() {
  f32 v = 30.0f;
  if (const char* t = std::getenv("ZM_DEV_LEAFPUSH")) {
    v = static_cast<f32>(std::atof(t));
  }
  return v;
}

// Called by WW's code (port rules after its gust capsule / burst sphere are
// Set) with their shape
void FanWindCps(const cXyz& start, const cXyz& end, f32 radius,
                const cXyz& push) {
  Gust& g = GustState();
  if (!g.ready) {
    return;
  }
  TraceHits(g);
  static const bool kDevGustTraceOn =
      std::getenv("ZM_DEV_GUSTTRACE") != nullptr;
  if (kDevGustTraceOn) {
    ::zm::Dev(
        "leaf gust: capsule ({:.0f}, {:.0f}, {:.0f}) -> ({:.0f}, {:.0f}, {:.0f}) r {:.0f} push {:.1f}",
        start.x, start.y, start.z, end.x, end.y, end.z, radius, push.abs());
  }
  // the push: the gust's way at TP's tornado strength
  cXyz vec = push;
  if (!vec.isZero()) {
    vec.normalize();
    vec *= TornadoPush();
  }
  for (dCcD_Cps* c : {&g.gale_cps, &g.tornado_cps}) {
    c->SetStartEnd(start, end);
    c->SetR(radius);
    c->SetAtVec(vec);
    dComIfG_Ccsp()->Set(c);
  }
  dComIfG_Ccsp()->SetMass(&g.gale_cps, 1);
}
namespace {
// CollectBurstTargets's data (fopAcM_Search): up to kBurstMax pots / bombs
// within `reach` of `center`.
struct BurstSearch {
  cXyz center;
  f32 reach;
  fopAc_ac_c* found[kBurstMax];
  int n;
};
void* CollectBurstTargets(void* p, void* data) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  BurstSearch& b = *static_cast<BurstSearch*>(data);
  if (b.n < kBurstMax && TornadoTarget(fopAcM_GetName(ac)) &&
      ac->current.pos.abs(b.center) < b.reach) {
    b.found[b.n++] = ac;
  }
  return nullptr;
}
}  // namespace

// The burst sphere's part, as FanWindCps: TP's gale sphere at its shape, and
// a tornado sphere for each pot / bomb near it.
void FanWindSph(const cXyz& center, f32 radius) {
  Gust& g = GustState();
  if (!g.ready) {
    return;
  }
  TraceHits(g);
  g.gale_sph.SetC(center);
  g.gale_sph.SetR(radius);
  dComIfG_Ccsp()->Set(&g.gale_sph);
  dComIfG_Ccsp()->SetMass(&g.gale_sph, 1);
  // TP's tornado wind, one sphere per pot / bomb near it, each pushing its own
  // away from the centre (TP's collision test still decides whether it is
  // inside; reach + 150 covers their colliders)
  BurstSearch b{center, radius + 150.0f, {}, 0};
  fopAcM_Search(CollectBurstTargets, &b);
  static const bool kDevGustTraceOn =
      std::getenv("ZM_DEV_GUSTTRACE") != nullptr;
  for (int i = 0; i < kBurstMax; ++i) {
    dCcD_Sph& s = g.tornado_sph[i];
    if (i >= b.n) {
      g.burst_target[i] = fpcM_ERROR_PROCESS_ID_e;
      s.ResetAtHit();
      continue;
    }
    fopAc_ac_c* ac = b.found[i];
    cXyz away = ac->current.pos - center;
    if (away.isZero()) {
      away.set(0.0f, 1.0f, 0.0f);
    }
    away.normalize();
    away *= TornadoPush();
    g.burst_target[i] = fopAcM_GetID(ac);
    s.SetC(center);
    s.SetR(radius);
    s.SetAtVec(away);
    dComIfG_Ccsp()->Set(&s);
    if (kDevGustTraceOn) {
      ::zm::Dev("leaf gust: burst push {:#x} ({:.1f}, {:.1f}, {:.1f})",
                static_cast<int>(fopAcM_GetName(ac)), away.x, away.y, away.z);
    }
  }
}

// Lab ZM_DEV_LEAFGALLERY=1: TP things the gust is meant to move, spawned 3 s
// in, in front of Link (WW or TP Link): a lit torch (fireWood2, switch 0x7D off
// = lit), the propeller switch, a small pot, a Keese (wind action), a
// bomb-flower-free control set (small key, Deku Nut: boomerang "carry" things
// that must stay put) - spawn values as the ZM_DEV_GALE gallery (body.inc),
// placed along the gust's path (it starts 70 wide at his feet and widens to
// ~280 over ~1500 units). Base distance ZM_DEV_LEAFGALLERY=1,dist (default
// 330).
namespace {
// fopAcM_Search callback: a TP bomb (NBOMB).
void* FindBomb(void* p, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  return fopAcM_GetName(ac) == fpcNm_NBOMB_e ? ac : nullptr;
}
// ZM_DEV_BOMBTRACE=1: his bomb's place and speed each frame it moves (leaf push
// vs TP's own wind on a bomb); ZM_DEV_FLATWIND=1: once his bomb has rested 30
// frames on the ground, TP's own wind column (Obj_Tornado, "cylwind", timer /
// switch 0xFF = always on, push 30 x scale.z) laid flat from the bomb along his
// facing, 60 wide (scale.x 0.2: he stands outside it) - TP's tornado push on a
// bomb, measured with the same trace
void BombLab() {
  static const bool kDevBombTraceOn =
      std::getenv("ZM_DEV_BOMBTRACE") != nullptr;
  static const bool kDevFlatWindOn = std::getenv("ZM_DEV_FLATWIND") != nullptr;
  if (!kDevBombTraceOn && !kDevFlatWindOn) {
    return;
  }
  fopAc_ac_c* b = static_cast<fopAc_ac_c*>(fopAcM_Search(FindBomb, nullptr));
  static cXyz s_last;
  static int s_rest = 0;
  static bool s_spawned = false;
  if (b == nullptr) {
    s_rest = 0;
    return;
  }
  const f32 moved = b->current.pos.abs(s_last);
  if (kDevBombTraceOn && moved > 0.5f) {
    ::zm::Dev(
        "bomb trace: ({:.0f}, {:.0f}, {:.0f}) step {:.1f} speedF {:.1f} speed.y {:.1f}",
        b->current.pos.x, b->current.pos.y, b->current.pos.z, moved, b->speedF,
        b->speed.y);
  }
  s_last = b->current.pos;
  daAlink_c* link = daAlink_getAlinkActorClass();
  if (!kDevFlatWindOn || s_spawned || link == nullptr ||
      fopAcM_checkCarryNow(b)) {
    return;
  }
  s_rest = moved < 0.5f ? s_rest + 1 : 0;
  if (s_rest < 30) {
    return;
  }
  s_spawned = true;
  // (its column's +Y turned along his facing)
  csXyz ang(0x4000, link->shape_angle.y, 0);
  cXyz scale(0.2f, 1.0f, 1.0f);
  cXyz pos = b->current.pos;
  const fpc_ProcID id = fopAcM_create(fpcNm_Obj_Tornado_e, 0xFF0000FF, &pos,
                                      fopAcM_GetRoomNo(link), &ang, &scale, -1);
  ::zm::Dev(
      "lab: flat TP wind column (proc id {}) from the bomb at ({:.0f}, {:.0f}, {:.0f})",
      static_cast<int>(id), pos.x, pos.y, pos.z);
}
}  // namespace

// The leaf's lab switches (BombLab, ZM_DEV_LEAFTORNADO, ZM_DEV_LEAFGALLERY
// above); called by item_ring.cc's X / Y meter hook, spawning once 90 calls in.
void DekuleafLab() {
  BombLab();
  static int s_frames = 0;
  if (s_frames < 0 || ++s_frames < 90) {
    return;
  }
  s_frames = -1;
  daAlink_c* link = daAlink_getAlinkActorClass();
  if (link == nullptr) {
    return;
  }
  // ZM_DEV_LEAFTORNADO=dist: TP's Strong Wind Column (Obj_Tornado2: param
  // switch 0xFF + switch type 15 = always on) that far in front of him (the
  // glide / walk into TP's wind)
  if (const char* t = std::getenv("ZM_DEV_LEAFTORNADO")) {
    const f32 d = static_cast<f32>(std::atof(t));
    cXyz pos(link->current.pos.x + d * cM_ssin(link->shape_angle.y),
             link->current.pos.y,
             link->current.pos.z + d * cM_scos(link->shape_angle.y));
    csXyz ang(0, 0, 0);
    const fpc_ProcID id =
        fopAcM_create(fpcNm_Obj_Tornado2_e, 0x000F10FF, &pos,
                      fopAcM_GetRoomNo(link), &ang, nullptr, -1);
    ::zm::Dev("lab: wind column (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
              static_cast<int>(id), pos.x, pos.y, pos.z);
  }
  const char* e = std::getenv("ZM_DEV_LEAFGALLERY");
  if (e == nullptr || *e != '1') {
    return;
  }
  float dist = 330.0f;
  if (const char* c = std::strchr(e, ',')) {
    dist = static_cast<float>(std::atof(c + 1));
  }
  struct Obj {
    const char* what;
    s16 proc;
    u32 param;
    f32 side, fwd, up;
    s16 angle_z;
  };
  const Obj kObjs[] = {
      // (switch type 1: lit while 0x7D is off)
      {"lit torch", fpcNm_Obj_Lv1Cdl00_e, 0x0000017D, -110.0f, 230.0f, 0.0f, 0},
      {"propeller switch", fpcNm_Obj_Swpropeller_e, 0xFF00007E, 0.0f, -80.0f,
       120.0f, 0},
      {"small pot", fpcNm_Obj_Carry_e, 0x00000000, 60.0f, 90.0f, 0.0f, 0 << 1},
      {"Keese", fpcNm_E_BA_e, 0xFFFFF401, 100.0f, 370.0f, 200.0f, 0},
      {"small key", fpcNm_Obj_SmallKey_e, 0xFFFFFF00, 120.0f, 170.0f, 20.0f, 0},
      {"Deku Nut", fpcNm_Obj_Carry_e, 0x00000000, -150.0f, 470.0f, 0.0f,
       6 << 1},
  };
  const int room = fopAcM_GetRoomNo(link);
  const s16 yaw = link->shape_angle.y;
  const f32 sn = cM_ssin(yaw), cs = cM_scos(yaw);
  for (const Obj& o : kObjs) {
    const f32 f = dist + o.fwd;
    cXyz pos(link->current.pos.x + f * sn + o.side * cs,
             link->current.pos.y + o.up,
             link->current.pos.z + f * cs - o.side * sn);
    csXyz ang(0, static_cast<s16>(yaw + 0x8000), o.angle_z);
    const fpc_ProcID id =
        fopAcM_create(o.proc, o.param, &pos, room, &ang, nullptr, -1);
    ::zm::Dev("lab: leaf gallery {} (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
              o.what, static_cast<int>(id), pos.x, pos.y, pos.z);
  }
}

namespace {
// Hook (pre) of dCcS::SetAtTgGObjInf, lab ZM_DEV_HITSETRACE: traces each hit
// of Link's attacks and his boomerang's.
HookAction OnSetAtTg(ModContext*, void* args, void*, void*) {
  const bool set_tg = mods::arg<bool>(args, 2);
  dCcD_GObjInf* at =
      static_cast<dCcD_GObjInf*>(mods::arg<cCcD_GObjInf*>(args, 5));
  cCcD_Stts* at_stts = mods::arg<cCcD_Stts*>(args, 7);
  cCcD_Stts* tg_stts = mods::arg<cCcD_Stts*>(args, 8);
  fopAc_ac_c* at_ac = at_stts != nullptr ? at_stts->GetAc() : nullptr;
  if (!set_tg || at == nullptr || at_ac == nullptr) {
    return HOOK_CONTINUE;
  }
  // (Link's own colliders, and his thrown boomerang's: its colliders belong to
  // TP's boomerang process)
  if (at_ac != daAlink_getAlinkActorClass() &&
      fopAcM_GetName(at_ac) != fpcNm_BOOMERANG_e) {
    return HOOK_CONTINUE;
  }
  fopAc_ac_c* tg_ac = tg_stts != nullptr ? tg_stts->GetAc() : nullptr;
  const u8 se = at->GetAtSe();
  ::zm::Dev(
      "his hit ({}): type {:#x} atp {} se {} (TP sound {:#x}) mtrl {} -> {:#x}",
      at_ac == daAlink_getAlinkActorClass() ? "Link" : "boomerang",
      at->GetAtType(), static_cast<int>(at->GetAtAtp()), static_cast<int>(se),
      static_cast<u32>(dCcD_GObjInf::getHitSeID(se, 0)),
      static_cast<int>(at->GetAtMtrl()),
      tg_ac ? static_cast<int>(fopAcM_GetName(tg_ac)) : -1);
  return HOOK_CONTINUE;
}
}  // namespace

// Hooks TP's AT / TG pair test (OnNoHit) and, for ZM_DEV_HITSETRACE, the hit
// trace; a failed hook is only traced. Called once by InstallHooks
// (tp_player_hooks.cc).
ModResult InstallDekuleafHooks(ModError* error) {
  (void)error;
  if (mods::hook::replace<CcNoHitAtTg>(OnNoHit) != MOD_OK) {
    ::zm::Dev("deku leaf: could not hook dCcS::ChkNoHitGAtTg");
  }
  if (std::getenv("ZM_DEV_HITSETRACE") != nullptr &&
      mods::hook::add_pre<CcSetAtTg>(OnSetAtTg) != MOD_OK) {
    ::zm::Dev("lab: could not hook dCcS::SetAtTgGObjInf");
  }
  if (std::getenv("ZM_DEV_HITSETRACE") != nullptr) {
    ::zm::Dev("lab: TP hit sounds by type: 4 {:#x}, 5 {:#x}, 6 {:#x}, 9 {:#x}",
              static_cast<u32>(dCcD_GObjInf::getHitSeID(4, 0)),
              static_cast<u32>(dCcD_GObjInf::getHitSeID(5, 0)),
              static_cast<u32>(dCcD_GObjInf::getHitSeID(6, 0)),
              static_cast<u32>(dCcD_GObjInf::getHitSeID(9, 0)));
  }
  return MOD_OK;
}

}  // namespace zm

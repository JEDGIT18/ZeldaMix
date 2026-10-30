// The Deku Leaf's gust in TP (user picks 2026-10-30, memory zeldamix-magic-items). WW's swing (tww
// d_a_player_fan.inc) runs as in Wind Waker and moves its gust capsule (mFanWindCps) and its burst sphere
// (mFanWindSph); their WW attack type (AT_TYPE_WIND, 1 << 21 = TP's Iron Boots roll) is taken off by a port rule
// and the WW code hands their shape to TP colliders here every frame it sets them:
//   - TP's GALE wind: TP's Gale Boomerang gust (d_a_boomerang.cpp l_windAtCylSrc: AT_TYPE_BOOMERANG, atp 0, SPrm
//     0x1B, material WIND, also a mass collider so grass and flowers sway). TP's propellers (Obj_Swpropeller)
//     spin, torches and candles go out (fireWood2 / lv1Candle00 / 01 / lv2Candle: boomerang type + WIND
//     material), torch stands (EP) fall as for TP's boomerang. Enemies: only the ones with a wind action
//     (e_ba, e_yk, e_st, e_ge, e_ym, e_ws, ni, e_hz: their boomerang branch; with no boomerang to follow they
//     reel and recover). Nothing else: TP's boomerang "carry" (items, keys, pots, bugs, bombs following the
//     boomerang) needs a real boomerang.
//   - TP's TORNADO wind: obj_tornado's capsule (AT_TYPE_LANTERN_SWING, SPrm 0x11, material WIND, with the
//     gust's push as its AtVec): TP's pots (Obj_Carry) and bombs (NBOMB) are pushed by it.
// Both are filtered per target in TP's own hit test (dCcS::ChkNoHitGAtTg), so each reaches only its list.
// WW's squal (dKyw_squal_set, the gust's point wind for grass / flags / laundry) is TP's
// dKyw_plight_collision_set (same code, TP's name; port rule).
#include <cstdlib>
#include <iterator>

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/d_cc_d.h"
#include "d/d_cc_s.h"
#include "d/d_com_inf_game.h"
#include "d/actor/d_a_alink.h"
#include "f_op/f_op_actor_mng.h"
#include "SSystem/SComponent/c_math.h"
#include <cstring>

DEFINE_HOOK_SYMBOL("dCcS::ChkNoHitGAtTg", bool(dCcS*, const cCcD_GObjInf*, const cCcD_GObjInf*, cCcD_GStts*, cCcD_GStts*),
                   CcNoHitAtTg);

namespace zm {
namespace {
const dCcD_SrcCps kGaleCps = {
    {
        {0, {{AT_TYPE_BOOMERANG, 0, 0x1B}, {0, 0}, 0}},
        {dCcD_SE_NONE, 0, 0, dCcD_MTRL_WIND, {2}},
        {dCcD_SE_NONE, 0, 0, 0, {0}},
        {0},
    },
    {{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 70.0f}},
};
const dCcD_SrcCps kTornadoCps = {
    {
        {0, {{AT_TYPE_LANTERN_SWING, 0, 0x11}, {0, 0}, 0}},
        {dCcD_SE_NONE, 0, 0, dCcD_MTRL_WIND, {2}},
        {dCcD_SE_NONE, 0, 0, 0, {0}},
        {0},
    },
    {{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 70.0f}},
};
const dCcD_SrcSph kGaleSph = {
    {
        {0, {{AT_TYPE_BOOMERANG, 0, 0x1B}, {0, 0}, 0}},
        {dCcD_SE_NONE, 0, 0, dCcD_MTRL_WIND, {2}},
        {dCcD_SE_NONE, 0, 0, 0, {0}},
        {0},
    },
    {{{0.0f, 0.0f, 0.0f}, 100.0f}},
};
const dCcD_SrcSph kTornadoSph = {
    {
        {0, {{AT_TYPE_LANTERN_SWING, 0, 0x11}, {0, 0}, 0}},
        {dCcD_SE_NONE, 0, 0, dCcD_MTRL_WIND, {2}},
        {dCcD_SE_NONE, 0, 0, 0, {0}},
        {0},
    },
    {{{0.0f, 0.0f, 0.0f}, 100.0f}},
};

struct Gust {
    dCcD_Stts stts;
    dCcD_Cps galeCps, tornadoCps;
    dCcD_Sph galeSph, tornadoSph;
    bool ready = false;
};
Gust* g_gust = nullptr;

Gust& gust() {
    if (g_gust == nullptr) g_gust = new Gust();  // (mod heap: not TP's)
    Gust& g = *g_gust;
    daAlink_c* link = daAlink_getAlinkActorClass();
    if (link != nullptr) g.stts.Init(0xFF, 0xFF, link);  // TP: hits name the attacker by process id - Link's (each scene's)
    if (!g.ready && link != nullptr) {
        g.galeCps.Set(kGaleCps);
        g.tornadoCps.Set(kTornadoCps);
        g.galeSph.Set(kGaleSph);
        g.tornadoSph.Set(kTornadoSph);
        for (dCcD_GObjInf* o : {static_cast<dCcD_GObjInf*>(&g.galeCps), static_cast<dCcD_GObjInf*>(&g.tornadoCps),
                                static_cast<dCcD_GObjInf*>(&g.galeSph), static_cast<dCcD_GObjInf*>(&g.tornadoSph)}) {
            o->SetStts(&g.stts);
            o->OnAtNoHitMark();
        }
        g.ready = true;
    }
    return g;
}

bool is_gale(const cCcD_GObjInf* o) {
    return g_gust != nullptr && (o == &g_gust->galeCps || o == &g_gust->galeSph);
}
bool is_tornado(const cCcD_GObjInf* o) {
    return g_gust != nullptr && (o == &g_gust->tornadoCps || o == &g_gust->tornadoSph);
}

bool gale_target(s16 name) {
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
    case fpcNm_E_HZ_e:
        return true;
    default:
        return false;
    }
}
bool tornado_target(s16 name) { return name == fpcNm_Obj_Carry_e || name == fpcNm_NBOMB_e; }

// TP's AT/TG pair test: our winds reach only their lists (no actor = grass and the like: allowed)
void on_no_hit(ModContext*, void* args, void* retval, void*) {
    dCcS* ccs = mods::arg<dCcS*>(args, 0);
    const cCcD_GObjInf* at = mods::arg<const cCcD_GObjInf*>(args, 1);
    const cCcD_GObjInf* tg = mods::arg<const cCcD_GObjInf*>(args, 2);
    bool r = CcNoHitAtTg::g_orig(ccs, at, tg, mods::arg<cCcD_GStts*>(args, 3), mods::arg<cCcD_GStts*>(args, 4));
    if (!r && (is_gale(at) || is_tornado(at))) {
        cCcD_Stts* st = const_cast<cCcD_GObjInf*>(tg)->GetStts();
        fopAc_ac_c* ac = st != nullptr ? st->GetAc() : nullptr;
        if (ac != nullptr) {
            const s16 name = fopAcM_GetName(ac);
            const bool ok = is_gale(at) ? gale_target(name) : tornado_target(name);
            if (!ok) r = true;
        }
    }
    if (retval) *static_cast<bool*>(retval) = r;
}
}  // namespace

// Called by WW's code (port rules after its gust capsule / burst sphere are Set) with their shape
void trace_hits(Gust& g) {
    static const bool s_trace = std::getenv("ZM_DEV_GUSTTRACE") != nullptr;
    if (!s_trace) return;
    for (dCcD_GObjInf* o : {static_cast<dCcD_GObjInf*>(&g.galeCps), static_cast<dCcD_GObjInf*>(&g.tornadoCps),
                            static_cast<dCcD_GObjInf*>(&g.galeSph), static_cast<dCcD_GObjInf*>(&g.tornadoSph)}) {
        if (o->ChkAtHit()) {
            fopAc_ac_c* ac = o->GetAtHitAc();
            ::zm::dev("leaf gust: {} {} hit {:#x}", is_gale(o) ? "gale" : "tornado",
                      (o == &g.galeSph || o == &g.tornadoSph) ? "burst" : "gust", ac ? int(fopAcM_GetName(ac)) : -1);
        }
    }
}

void fan_wind_cps(const cXyz& start, const cXyz& end, f32 radius, const cXyz& push) {
    Gust& g = gust();
    if (!g.ready) return;
    trace_hits(g);
    static const bool s_trace = std::getenv("ZM_DEV_GUSTTRACE") != nullptr;
    if (s_trace) ::zm::dev("leaf gust: capsule ({:.0f}, {:.0f}, {:.0f}) -> ({:.0f}, {:.0f}, {:.0f}) r {:.0f} push {:.1f}", start.x, start.y, start.z, end.x, end.y, end.z, radius, push.abs());
    // the push: the gust's way at TP's tornado strength (obj_tornado: 30 x its scale; WW's gust step is ~200 a
    // frame, which threw TP's pots away)
    cXyz vec = push;
    if (!vec.isZero()) {
        vec.normalize();
        vec *= 30.0f;
    }
    for (dCcD_Cps* c : {&g.galeCps, &g.tornadoCps}) {
        c->SetStartEnd(start, end);
        c->SetR(radius);
        c->SetAtVec(vec);
        dComIfG_Ccsp()->Set(c);
    }
    dComIfG_Ccsp()->SetMass(&g.galeCps, 1);
}
void fan_wind_sph(const cXyz& center, f32 radius) {
    Gust& g = gust();
    if (!g.ready) return;
    trace_hits(g);
    for (dCcD_Sph* s : {&g.galeSph, &g.tornadoSph}) {
        s->SetC(center);
        s->SetR(radius);
        dComIfG_Ccsp()->Set(s);
    }
    dComIfG_Ccsp()->SetMass(&g.galeSph, 1);
}

// Lab ZM_DEV_LEAFGALLERY=1: TP things the gust is meant to move, spawned 3 s in, in front of Link (WW or TP Link):
// a lit torch (fireWood2, switch 0x7D off = lit), the propeller switch, a small pot, a Keese (wind action),
// a bomb-flower-free control set (small key, Deku Nut: boomerang "carry" things that must stay put) - spawn
// values as the ZM_DEV_GALE gallery (ww_body.inc), placed along the gust's path (it starts 70 wide at his
// feet and widens to ~280 over ~1500 units). Base distance ZM_DEV_LEAFGALLERY=1,dist (default 330).
void dekuleaf_lab() {
    static int s_frames = 0;
    if (s_frames < 0 || ++s_frames < 90) return;
    s_frames = -1;
    daAlink_c* link = daAlink_getAlinkActorClass();
    if (link == nullptr) return;
    // ZM_DEV_LEAFTORNADO=dist: TP's Strong Wind Column (Obj_Tornado2: param switch 0xFF + switch type 15 = always on)
    // that far in front of him (the glide / walk into TP's wind)
    if (const char* t = std::getenv("ZM_DEV_LEAFTORNADO")) {
        const f32 d = f32(std::atof(t));
        cXyz pos(link->current.pos.x + d * cM_ssin(link->shape_angle.y), link->current.pos.y, link->current.pos.z + d * cM_scos(link->shape_angle.y));
        csXyz ang(0, 0, 0);
        const fpc_ProcID id = fopAcM_create(fpcNm_Obj_Tornado2_e, 0x000F10FF, &pos, fopAcM_GetRoomNo(link), &ang, nullptr, -1);
        ::zm::dev("lab: wind column (proc id {}) at ({:.0f}, {:.0f}, {:.0f})", int(id), pos.x, pos.y, pos.z);
    }
    const char* e = std::getenv("ZM_DEV_LEAFGALLERY");
    if (e == nullptr || *e != '1') return;
    float dist = 330.0f;
    if (const char* c = std::strchr(e, ',')) dist = float(std::atof(c + 1));
    struct Obj {
        const char* what;
        s16 proc;
        u32 param;
        f32 side, fwd, up;
        s16 angleZ;
    };
    const Obj kObjs[] = {
        {"lit torch", fpcNm_Obj_Lv1Cdl00_e, 0x0000017D,  // (switch type 1: lit while 0x7D is off)
         -110.0f, 230.0f, 0.0f, 0},
        {"propeller switch", fpcNm_Obj_Swpropeller_e, 0xFF00007E, 0.0f, -80.0f, 120.0f, 0},
        {"small pot", fpcNm_Obj_Carry_e, 0x00000000, 60.0f, 90.0f, 0.0f, 0 << 1},
        {"Keese", fpcNm_E_BA_e, 0xFFFFF401, 100.0f, 370.0f, 200.0f, 0},
        {"small key", fpcNm_Obj_SmallKey_e, 0xFFFFFF00, 120.0f, 170.0f, 20.0f, 0},
        {"Deku Nut", fpcNm_Obj_Carry_e, 0x00000000, -150.0f, 470.0f, 0.0f, 6 << 1},
    };
    const int room = fopAcM_GetRoomNo(link);
    const s16 yaw = link->shape_angle.y;
    const f32 sn = cM_ssin(yaw), cs = cM_scos(yaw);
    for (const Obj& o : kObjs) {
        const f32 f = dist + o.fwd;
        cXyz pos(link->current.pos.x + f * sn + o.side * cs, link->current.pos.y + o.up, link->current.pos.z + f * cs - o.side * sn);
        csXyz ang(0, s16(yaw + 0x8000), o.angleZ);
        const fpc_ProcID id = fopAcM_create(o.proc, o.param, &pos, room, &ang, nullptr, -1);
        ::zm::dev("lab: leaf gallery {} (proc id {}) at ({:.0f}, {:.0f}, {:.0f})", o.what, int(id), pos.x, pos.y, pos.z);
    }
}

ModResult install_dekuleaf_hooks(ModError* error) {
    (void)error;
    if (mods::hook::replace<CcNoHitAtTg>(on_no_hit) != MOD_OK) ::zm::dev("deku leaf: could not hook dCcS::ChkNoHitGAtTg");
    return MOD_OK;
}

}  // namespace zm

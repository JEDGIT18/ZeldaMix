// TP's light switch (d_a_obj_swLight, Palace of Twilight candlestick
// "Obj_l8sw0") and Snowpeak's ice switch (d_a_obj_lv5SwIce, "L5SwIce").
// - Light switch: two Tg spheres 90 up. Sphere 0 takes AT_TYPE_NORMAL_SWORD
//   with hit material LIGHT (TP's Light Sword: checkLightSwordMtrl, only in the
//   Palace (save table LV8) or near a Night Stalker; his WW sword's colliders
//   carry it via WwTpSwordMtrl), sphere 1 AT_TYPE_LANTERN_SWING with
//   material LIGHT (a Sol's 500 light sphere, Obj_Carry BALL_S - TP's own
//   lantern swing is FIRE and doesn't light it, in TP either). Its cylinder
//   only clangs (the boomerang check is unused).
// - Ice switch: Tg cylinder (r120 h220) takes AT_TYPE_IRON_BALL only: atp 3
//   (thrown ball) or 100 breaks it, atp 2 (whirl) chips it, 3 chips break it.
//   His ball is TP's own mAtSph (ball_and_chain.inc).
// Included in player_unit.cc inside namespace ww, after throw_damage.inc.
#include "d/actor/d_a_obj_swLight.h"
#include "d/actor/d_a_obj_lv5SwIce.h"

// dev: ZM_DEV_SWLIGHT=1 traces every light switch (mode, hit bits, switch); =2
// also spawns one 250 in front of Link (switch 0x7E, default 5 s light, no
// second switch, no event). ZM_DEV_SWICE=1 spawns an ice switch 350 in front
// (switch 0x7D) and traces its hits and break.
void WwLabSwlight(daAlink_c* alink, daPy_lk_c* b) {
  static const int kLight = [] {
    const char* v = std::getenv("ZM_DEV_SWLIGHT");
    return v ? std::atoi(v) : 0;
  }();
  static const bool kDevSwIceOn = [] {
    const char* v = std::getenv("ZM_DEV_SWICE");
    return v && *v == '1';
  }();
  if (!kLight && !kDevSwIceOn) {
    return;
  }
  static fpc_ProcID s_owner = fpcM_ERROR_PROCESS_ID_e;
  static fpc_ProcID s_ice_id = fpcM_ERROR_PROCESS_ID_e;
  static int s_wait = 0;
  if (s_owner != fopAcM_GetID(alink)) {
    if (++s_wait < 45) {
      return;  // after a ZM_DEV_POS move (frame 30)
    }
    s_wait = 0;
    s_owner = fopAcM_GetID(alink);
    const s16 yaw = alink->shape_angle.y;
    if (kLight == 2) {
      cXyz pos(alink->current.pos.x + 250.0f * cM_ssin(yaw),
               alink->current.pos.y,
               alink->current.pos.z + 250.0f * cM_scos(yaw));
      // angle x = event 0xFF (none)
      csXyz ang(0xFF, static_cast<s16>(yaw + 0x8000), 0);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_Obj_SwLight_e, 0xFFFF007Eu, &pos,
                          fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
      ::zm::Dev(
          "lab: light switch spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          static_cast<int>(id), pos.x, pos.y, pos.z);
    }
    if (kDevSwIceOn) {
      cXyz pos(alink->current.pos.x + 350.0f * cM_ssin(yaw),
               alink->current.pos.y,
               alink->current.pos.z + 350.0f * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      s_ice_id = ::fopAcM_create(fpcNm_Obj_Lv5SwIce_e, 0xFFFFFF7Du, &pos,
                                 fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
      ::zm::Dev(
          "lab: ice switch spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          static_cast<int>(s_ice_id), pos.x, pos.y, pos.z);
    }
    return;
  }
  if (kLight) {
    static u32 s_state[8] = {};
    static int s_n;
    s_n = 0;
    ::fopAcIt_Judge(
        [](void* ac, void*) -> void* {
          fopAc_ac_c* a = static_cast<fopAc_ac_c*>(ac);
          if (fopAcM_GetName(a) != fpcNm_Obj_SwLight_e || s_n >= 8) {
            return nullptr;
          }
          daObjSwLight_c* sw = static_cast<daObjSwLight_c*>(a);
          const bool on = ::fopAcM_isSwitch(sw, sw->getSwbit());
          const u32 st = static_cast<u32>(sw->field_0xae0) |
                         (static_cast<u32>(sw->field_0xae6) << 8) |
                         (static_cast<u32>(on) << 16) | 0x1000000u;
          if (st != s_state[s_n]) {
            auto hit_info = [](dCcD_Sph& s) -> u32 {
              if (!s.ChkTgHit()) {
                return 0;
              }
              dCcD_GObjInf* g = s.GetTgHitGObj();
              return g ? (static_cast<u32>(g->GetAtType()) & 0xFFFFFF) |
                             (static_cast<u32>(g->GetAtMtrl()) << 24)
                       : 1u;
            };
            ::zm::Dev(
                "swlight: {} (swbit {:#x}) mode {} hit bits {} switch {} (tg0 {:#x} tg1 {:#x}) at "
                "({:.0f}, {:.0f}, {:.0f}) dist {:.0f}",
                s_n, sw->getSwbit(), static_cast<int>(sw->field_0xae0),
                static_cast<int>(sw->field_0xae6), on ? "ON" : "off",
                hit_info(sw->mTgSph[0]), hit_info(sw->mTgSph[1]),
                sw->current.pos.x, sw->current.pos.y, sw->current.pos.z,
                sw->current.pos.abs(
                    ::daAlink_getAlinkActorClass()->current.pos));
            s_state[s_n] = st;
          }
          ++s_n;
          return nullptr;
        },
        nullptr);
  }
  if (kDevSwIceOn && s_ice_id != fpcM_ERROR_PROCESS_ID_e) {
    daLv5SwIce_c* ice =
        static_cast<daLv5SwIce_c*>(::fopAcM_SearchByID(s_ice_id));
    static int s_hits = -1;
    if (!ice) {
      if (s_hits != -2) {
        ::zm::Dev(
            "swice: gone (switch 0x7D {})",
            ::dComIfGs_isSwitch(0x7D, fopAcM_GetRoomNo(alink)) ? "ON" : "off");
      }
      s_hits = -2;
      return;
    }
    if (ice->mCcCyl.ChkTgHit()) {
      dCcD_GObjInf* g = ice->mCcCyl.GetTgHitGObj();
      ::zm::Dev("swice: hit by type {:#x} atp {} (chips left {}, mode {})",
                g ? static_cast<u32>(g->GetAtType()) : 0u,
                g ? static_cast<int>(g->GetAtAtp()) : -1,
                static_cast<int>(ice->mHitcount), static_cast<int>(ice->mMode));
    }
    // dev: the ice's walls he touches (TP freezes on att0 8 + arg 0x60)
    for (int i = 0; i < 3; ++i) {
      static int s_wall_key = -1;
      if (b && b->mAcchCir[i].ChkWallHit() &&
          ::dComIfG_Bgsp().ChkPolySafe(b->mAcchCir[i])) {
        const int key = ::dComIfG_Bgsp().GetPolyAtt0(b->mAcchCir[i]) << 8 |
                        ::dKy_pol_argument_get(&b->mAcchCir[i]);
        if (key != s_wall_key) {
          ::zm::Dev("swice: wall {} att0 {} pol arg {:#x} proc {}", i, key >> 8,
                    key & 0xFF, static_cast<int>(b->mCurProc));
        }
        s_wall_key = key;
      }
    }
    static int s_ball_log = 0;
    static float s_min = 1.0e9f, s_max = 0.0f, s_ymin = 1.0e9f,
                 s_ymax = -1.0e9f;
    if (alink->mItemVar0.field_0x3018 == 2) {
      const cXyz& b = alink->mIronBallCenterPos;
      const float d = b.absXZ(ice->current.pos), y = b.y - ice->current.pos.y;
      s_min = d < s_min ? d : s_min;
      s_max = d > s_max ? d : s_max;
      s_ymin = y < s_ymin ? y : s_ymin;
      s_ymax = y > s_ymax ? y : s_ymax;
      if (++s_ball_log % 30 == 0) {
        ::zm::Dev(
            "swice: whirling ball {:.0f}..{:.0f} across, {:.0f}..{:.0f} up from the ice (r120 h220), "
            "Link {:.0f} away, ball r {:.0f}",
            s_min, s_max, s_ymin, s_ymax,
            alink->current.pos.absXZ(ice->current.pos), alink->mAtSph.GetR());
        s_min = 1.0e9f;
        s_max = 0.0f;
        s_ymin = 1.0e9f;
        s_ymax = -1.0e9f;
      }
    }
    if (static_cast<int>(ice->mHitcount) != s_hits) {
      ::zm::Dev("swice: chips left {} mode {}",
                static_cast<int>(ice->mHitcount), static_cast<int>(ice->mMode));
      s_hits = ice->mHitcount;
    }
  }
}

// TP's hit switch (d_a_swhit0, "swHit": the crystal switch hit by attacks). It
// reacts to its sphere's Tg hit; its Tg type mask 0xD8FAFDFF takes TP's sword,
// bombs, slingshot, arrows, clawshot, spinner, ball and chain, Dominion Rod...,
// but not the lantern (1 << 9) or the Gale Boomerang (1 << 16), so his WW
// boomerang (TP's boomerang type) doesn't hit it either, as in TP.
// Its lab. Included in player_unit.cc at global scope, after namespace ww.
#include "d/actor/d_a_swhit0.h"

// ZM_DEV_SWHIT=1: a hit switch (type 2: every hit toggles it; no event; switch
// 0x7E, traced by the lab) 250 (ZM_DEV_SWHIT_DIST) in front of Link, its
// crystal at chest height; every hit is traced with the attack type. Real ones:
// Temple of Time tower (D_MN06 room 4, ZM_DEV_NEAR=0x2e7,150). ZM_DEV_SWHIT=2:
// no spawn; the hits of the scene's own hit switches are traced.
void WwLabSwhit0(daAlink_c* alink) {
  static const char kMode = [] {
    const char* v = std::getenv("ZM_DEV_SWHIT");
    return v ? *v : '0';
  }();
  if (kMode == '2') {
    // (the timer stays at 8 while the switch waits for its event)
    static int s_quiet = 0;
    if (s_quiet > 0 && --s_quiet > 0) {
      return;
    }
    ::fopAcIt_Judge(
        [](void* ac, void*) -> void* {
          fopAc_ac_c* a = reinterpret_cast<fopAc_ac_c*>(ac);
          if (fopAcM_GetName(a) != fpcNm_SWHIT0_e) {
            return nullptr;
          }
          daSwhit0_c* sw = static_cast<daSwhit0_c*>(a);
          // hit this frame (the switch counts it down from 8)
          if (sw->mHitWaitTimer == 8) {
            cCcD_Obj* at = sw->mSph.GetTgHitObj();
            ::zm::Dev(
                "lab: hit switch at ({:.0f}, {:.0f}, {:.0f}) HIT by {:#x} (action {}, switch {:#x} {})",
                a->current.pos.x, a->current.pos.y, a->current.pos.z,
                at ? static_cast<u32>(at->GetAtType()) : 0u,
                static_cast<int>(sw->mAction), sw->getSwNo(),
                ::fopAcM_isSwitch(a, sw->getSwNo()) ? "on" : "off");
            s_quiet = 60;
          }
          return nullptr;
        },
        nullptr);
    return;
  }
  if (kMode != '1') {
    return;
  }
  static fpc_ProcID s_id = fpcM_ERROR_PROCESS_ID_e;
  static fpc_ProcID s_owner = fpcM_ERROR_PROCESS_ID_e;
  static int s_wait = 0;
  if (s_owner != fopAcM_GetID(alink)) {
    // after the start event and a ZM_DEV_POS move (frame 30)
    if (++s_wait < 150) {
      return;
    }
    s_wait = 0;
    s_owner = fopAcM_GetID(alink);
    const s16 yaw = alink->shape_angle.y;
    // how far in front (default 250)
    const char* dv = std::getenv("ZM_DEV_SWHIT_DIST");
    const f32 dist = dv ? static_cast<f32>(std::atoi(dv)) : 250.0f;
    cXyz pos(alink->current.pos.x + dist * cM_ssin(yaw),
             alink->current.pos.y - 30.0f,
             alink->current.pos.z + dist * cM_scos(yaw));
    csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
    const u32 param = 0x80FFFF7Eu;  // type 2, no timer, no event, switch 0x7E
    // (argument != 0: no model)
    s_id = ::fopAcM_create(fpcNm_SWHIT0_e, param, &pos, fopAcM_GetRoomNo(alink),
                           &ang, nullptr, 0);
    ::zm::Dev(
        "lab: hit switch spawned (proc id {}, param {:#x}) at ({:.0f}, {:.0f}, {:.0f})",
        static_cast<int>(s_id), param, pos.x, pos.y, pos.z);
    return;
  }
  daSwhit0_c* sw = static_cast<daSwhit0_c*>(::fopAcM_SearchByID(s_id));
  if (!sw) {
    return;
  }
  static u8 s_timer = 0;
  if (sw->mHitWaitTimer > s_timer) {
    cCcD_Obj* at = sw->mSph.GetTgHitObj();
    ::zm::Dev("lab: hit switch HIT by {:#x} (action {})",
              at ? static_cast<u32>(at->GetAtType()) : 0u,
              static_cast<int>(sw->mAction));
  }
  s_timer = sw->mHitWaitTimer;
}

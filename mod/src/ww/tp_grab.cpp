// TP actors that put themselves in Link's hands (daAlink_c::setForceGrab): the
// Helmasaur helmet his hookshot pulls off (d_a_e_mm_mt.cpp e_mm_hookCheck),
// TP's hookshot bomb. TP's own setForceGrab marks the actor carried by TP
// Link's grab, whose code doesn't run while WW Link is active - the helmet then
// hung in the air where his hookshot let go of it. While he is active he
// catches it (ww_grab.inc); otherwise TP's own code runs.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_e_mm_mt.h"
#include "d/actor/d_a_npc_kakashi.h"
#include "d/d_attention.h"

DEFINE_HOOK_SYMBOL("daAlink_c::setForceGrab",
                   BOOL(daAlink_c*, fopAc_ac_c*, BOOL, BOOL),
                   AlinkSetForceGrab);
DEFINE_HOOK(&dAttCatch_c::request, AttCatchRequest);
// const& as a pointer
DEFINE_HOOK_SYMBOL("dBgS::RideCallBack",
                   void(dBgS*, cBgS_PolyInfo*, fopAc_ac_c*), BgsRideCallBack);
DEFINE_HOOK(&dAttention_c::setOwnerAttentionPos, AttOwnerPos);
DEFINE_HOOK(&daNpc_Kakashi_c::setCollision, KakashiSetCollision);

namespace zm {
bool ww_link_active();  // hooks.cpp
// ww_body.inc
bool ww_force_grab(fopAc_ac_c* actor, int ignore_event, int from_hookshot);
// ww/bridge.cpp: WW body -> daAlink_c
fopAc_ac_c* ww_tp_actor(const void* actor);

namespace {
// The Helmasaur helmet turns itself upside down while it is carried
// (e_mm_mt_carry: its rotation eased toward his facing + 0x4000 (+0x8000 when
// it came the other way round), z flipped; the turn speed builds up from 0). TP
// Link's lift takes long enough to hide that in front of him; his WW lift is
// short, and the helmet swung around him over his head (user). Caught, it
// starts the way it ends up.
void settle_helmet(fopAc_ac_c* actor, const fopAc_ac_c* link) {
  if (fopAcM_GetName(actor) != fpcNm_E_MM_MT_e) {
    return;
  }
  e_mm_mt_class* helmet = reinterpret_cast<e_mm_mt_class*>(actor);
  const s16 base = static_cast<s16>(link->shape_angle.y + 0x4000);
  const s16 delta = static_cast<s16>(helmet->m_rotation.y - base);
  const s16 carry = (delta > 0x4000 || delta < -0x4000)
                        ? static_cast<s16>(-0x8000)
                        : static_cast<s16>(0);
  helmet->m_rotation.y = static_cast<s16>(base + carry);
  helmet->m_rotation.z = static_cast<s16>(0x8000);
  // caught from its pulled-off update (e_mm_mt_hagare), which then copies its
  // shape angles into m_rotation (daE_MM_MT_Execute action 1): those too
  actor->shape_angle.y = helmet->m_rotation.y;
  actor->shape_angle.z = helmet->m_rotation.z;
  helmet->m_carryAngleSpeed = 0x2000;
}

// Hook of daAlink_c::setForceGrab: while WW Link is active his WW grab takes
// the actor (see the file comment); TP's own otherwise.
void on_set_force_grab(ModContext*, void* args, void* retval, void*) {
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  fopAc_ac_c* actor = mods::arg<fopAc_ac_c*>(args, 1);
  const BOOL ignore_event = mods::arg<BOOL>(args, 2);
  const BOOL from_hookshot = mods::arg<BOOL>(args, 3);
  BOOL result;
  if (ww_link_active()) {
    result = ww_force_grab(actor, ignore_event, from_hookshot) ? TRUE : FALSE;
    if (result) {
      settle_helmet(actor, link);
    }
  } else {
    result =
        AlinkSetForceGrab::g_orig(link, actor, ignore_event, from_hookshot);
  }
  if (retval) {
    *static_cast<BOOL*>(retval) = result;
  }
}
}  // namespace

// What his empty bottle and lantern can catch (dAttCatch_c::request: an actor
// offers itself when it is within reach of Link's attention point - for an oil
// pot only 50 above or below it). TP's catch reaches are set from TP Link's
// standing attention point, 150 above his feet (setAttentionPos); WW Link's is
// WW's, 92.5 up, and TP's oil pot (its point 150 up) was out of his reach.
// While he is active the requests measure from TP Link's standing point.
int on_att_catch_request(dAttCatch_c* self, fopAc_ac_c* req, u8 item, f32 horiz,
                         f32 up, f32 down, s16 angle, int prio) {
  fopAc_ac_c* player = dComIfGp_getPlayer(0);
  if (!ww_link_active() || player == nullptr) {
    return AttCatchRequest::g_orig(self, req, item, horiz, up, down, angle,
                                   prio);
  }
  const cXyz keep = player->attention_info.position;
  player->attention_info.position.y = player->current.pos.y + 150.0f;
  const int r =
      AttCatchRequest::g_orig(self, req, item, horiz, up, down, angle, prio);
  player->attention_info.position = keep;
  return r;
}

// Hook of dAttCatch_c::request: on_att_catch_request with the hook's arguments.
void on_att_catch_request_hook(ModContext*, void* args, void* retval, void*) {
  const int r = on_att_catch_request(
      mods::arg<dAttCatch_c*>(args, 0), mods::arg<fopAc_ac_c*>(args, 1),
      mods::arg<u8>(args, 2), mods::arg<f32>(args, 3), mods::arg<f32>(args, 4),
      mods::arg<f32>(args, 5), mods::arg<s16>(args, 6),
      mods::arg<int>(args, 7));
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}

// Standing on a TP collision object (dBgS::RideCallBack, from his ground
// check): TP's objects ask who rides them - Iron Boots switches
// (d_a_obj_swpush5 rideCallBack: TP Link, checkBootsOrArmorHeavy), scales,
// lifts. His ground check names his WW body; they see TP Link (user: the boots
// switch didn't go down).
void on_bgs_ride_callback(ModContext*, void* args, void*, void*) {
  dBgS* bgs = mods::arg<dBgS*>(args, 0);
  cBgS_PolyInfo* poly = mods::arg<cBgS_PolyInfo*>(args, 1);
  fopAc_ac_c* rider = mods::arg<fopAc_ac_c*>(args, 2);
  fopAc_ac_c* who = ww_link_active() ? ww_tp_actor(rider) : rider;
  BgsRideCallBack::g_orig(bgs, poly, who);
}

// TP's attention lists (doors, chests, NPCs, signs, lock-on) measure from the
// player's attention point minus daPy_py_c::getAttentionOffsetY (57.5): TP
// Link's point is 150 above his feet -> 92.5, the height TP's reach tables
// (check_distace upper / lower y) are made for. WW Link's point is WW's, 92.5
// up, which put that 57.5 low (no "Open" at doors or chests). While he is
// active it is TP's height. TP's training scarecrow (Npc_Kakashi): its body
// cylinder starts 80 above its feet (setCollision: pos.y + 80, TP's mCylH up) -
// TP Link's sword reaches there; WW Link's spin attack sweeps lower and passed
// under it (user). While he plays, the cylinder starts at its feet, its top
// where TP's is. The colliders are checked after every actor ran, so this
// frame's hits see it.
void on_kakashi_set_collision(ModContext*, void* args, void*, void*) {
  daNpc_Kakashi_c* self = mods::arg<daNpc_Kakashi_c*>(args, 0);
  KakashiSetCollision::g_orig(self);
  if (!ww_link_active()) {
    return;
  }
  cXyz base = self->current.pos;
  self->mCcCyl.SetC(base);
  self->mCcCyl.SetH(self->mCylH + 80.0f);
}

// Hook of dAttention_c::setOwnerAttentionPos: while WW Link (not the wolf) is
// active, the owner's point is at TP Link's height (the first part of the
// comment above on_kakashi_set_collision).
void on_att_owner_pos(ModContext*, void* args, void*, void*) {
  dAttention_c* self = mods::arg<dAttention_c*>(args, 0);
  AttOwnerPos::g_orig(self);
  if (ww_link_active() && self->mpPlayer != nullptr &&
      fopAcM_GetName(self->mpPlayer) == fpcNm_ALINK_e &&
      !(static_cast<daPy_py_c*>(self->mpPlayer))->checkNowWolf()) {
    self->mOwnerAttnPos.y = self->mpPlayer->current.pos.y + 150.0f -
                            daPy_py_c::getAttentionOffsetY();
  }
}

// tp_lift.cpp: a held TP load's collider at TP Link's hold point
ModResult install_lift_hooks(ModError* error);

// Installs the lift hooks (tp_lift.cpp), then this file's hooks (called once by
// install_hooks, hooks.cpp).
ModResult install_grab_hooks(ModError* error) {
  if (ModResult r = install_lift_hooks(error); r != MOD_OK) {
    return r;
  }
  if (mods::hook::replace<AlinkSetForceGrab>(on_set_force_grab) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::setForceGrab");
  }
  if (mods::hook::replace<AttCatchRequest>(on_att_catch_request_hook) !=
      MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook dAttCatch_c::request");
  }
  if (mods::hook::replace<AttOwnerPos>(on_att_owner_pos) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook dAttention_c::setOwnerAttentionPos");
  }
  if (mods::hook::replace<BgsRideCallBack>(on_bgs_ride_callback) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook dBgS::RideCallBack");
  }
  if (mods::hook::replace<KakashiSetCollision>(on_kakashi_set_collision) !=
      MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daNpc_Kakashi_c::setCollision");
  }
  return MOD_OK;
}

}  // namespace zm

// The bridge between WW Link's code and TP's world (ww/bridge.cpp): TP
// actors behind WW handles, hit sounds and materials in both numberings, WW's
// event bits, the handoff to TP Link, and the lab's enemy helpers.
#ifndef ZELDAMIX_WW_BRIDGE_H_
#define ZELDAMIX_WW_BRIDGE_H_

#include "dolphin/types.h"
#include "f_pc/f_pc_base.h"

class cBgS_PolyInfo;
class daAlink_c;
class fopAc_ac_c;

namespace zm {

// TP's player and the WW body the bridge works with (null, null: none).
void ww_bridge_set(daAlink_c* alink, const void* ww_body);
void ww_enemy_hit_by_ww(fopAc_ac_c* enemy);  // post-hit window cap
// The post-hit window caps, each WW Link frame.
void ww_enemy_hit_windows_frame();
int ww_dev_enemy_state(fpc_ProcID id, bool* tg_on);
fpc_ProcID ww_dev_nearest_helmet(const fopAc_ac_c* link);
void ww_dev_helmet(fpc_ProcID id, const fopAc_ac_c* link);
void ww_dev_helmasaurs_passive();
void ww_dev_enemy_passive(fpc_ProcID id);
// TP's sword hit material for TP's equipped sword (Light Sword: light where
// TP's is)
u8 ww_tp_sword_mtrl();
// TP hit-sound type -> WW's (sheets/hit_sounds.json)
u8 ww_hit_se_from_tp(u8 tp_se);
// his attack's WW hit-sound type -> TP's (same sheet)
u8 ww_hit_se_to_tp(u8 ww_se);
// TP attack class -> WW's (sheets/attack_classes.json)
int ww_at_spl_from_tp(int tp_spl);
// WW body -> daAlink_c; any other actor unchanged
fopAc_ac_c* ww_tp_actor(const void* actor);
// TP's player as WW code sees it: daAlink_c -> WW body
fopAc_ac_c* ww_player(int idx);
// TP's slide rule
bool ww_tp_slide_ground(f32 normal_y, int ground_code, int special_code);
// TP's checkNoLandDamageSlidePolygon
bool ww_tp_no_land_dmg_poly(int att0, const cBgS_PolyInfo& gnd);
// WW's story flags in the WW-only store.
bool ww_event_bit(u16 flag);
void ww_set_event_bit(u16 flag, bool on);
// Asks for Link to go back to TP; `why` goes with the request.
void ww_request_handoff(const char* why);
// Returns whether WW code asked to hand Link to TP this frame (its reason in
// `*why`, if `why` is not null); the request is cleared.
bool ww_take_handoff_request(const char** why);
// Returns WW's message status: always 0 here.
int ww_msg_status(const void* msg);

}  // namespace zm

#endif  // ZELDAMIX_WW_BRIDGE_H_

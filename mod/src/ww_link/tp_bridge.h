// The bridge between WW Link's code and TP's world (ww_link/tp_bridge.cc): TP
// actors behind WW handles, hit sounds and materials in both numberings, WW's
// event bits, the handoff to TP Link, and the lab's enemy helpers.
#ifndef ZELDAMIX_WW_LINK_TP_BRIDGE_H_
#define ZELDAMIX_WW_LINK_TP_BRIDGE_H_

#include "dolphin/types.h"
#include "f_pc/f_pc_base.h"

class cBgS_PolyInfo;
class daAlink_c;
class fopAc_ac_c;

namespace zm {

// TP's player and the WW body the bridge works with (null, null: none).
void WwBridgeSet(daAlink_c* alink, const void* ww_body);
void WwEnemyHitByWw(fopAc_ac_c* enemy);  // post-hit window cap
// The post-hit window caps, each WW Link frame.
void WwEnemyHitWindowsFrame();
int WwDevEnemyState(fpc_ProcID id, bool* tg_on);
fpc_ProcID WwDevNearestHelmet(const fopAc_ac_c* link);
void WwDevHelmet(fpc_ProcID id, const fopAc_ac_c* link);
void WwDevHelmasaursPassive();
void WwDevEnemyPassive(fpc_ProcID id);
// TP's sword hit material for TP's equipped sword (Light Sword: light where
// TP's is)
u8 WwTpSwordMtrl();
// TP hit-sound type -> WW's (sheets/hit_sounds.json)
u8 WwHitSeFromTp(u8 tp_se);
// his attack's WW hit-sound type -> TP's (same sheet)
u8 WwHitSeToTp(u8 ww_se);
// TP attack class -> WW's (sheets/attack_classes.json)
int WwAtSplFromTp(int tp_spl);
// WW body -> daAlink_c; any other actor unchanged
fopAc_ac_c* WwTpActor(const void* actor);
// TP's player as WW code sees it: daAlink_c -> WW body
fopAc_ac_c* WwPlayer(int idx);
// TP's slide rule
bool WwTpSlideGround(f32 normal_y, int ground_code, int special_code);
// TP's checkNoLandDamageSlidePolygon
bool WwTpNoLandDmgPoly(int att0, const cBgS_PolyInfo& gnd);
// WW's story flags in the WW-only store.
bool WwEventBit(u16 flag);
void WwSetEventBit(u16 flag, bool on);
// Asks for Link to go back to TP; `why` goes with the request.
void WwRequestHandoff(const char* why);
// Returns whether WW code asked to hand Link to TP this frame (its reason in
// `*why`, if `why` is not null); the request is cleared.
bool WwTakeHandoffRequest(const char** why);
// Returns WW's message status: always 0 here.
int WwMsgStatus(const void* msg);

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_TP_BRIDGE_H_

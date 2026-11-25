// WW's parry against TP's enemies: the attack windows WW's enemies publish (tww
// fopEn_enemy_c::setBtAttackData, initBt) worked out from TP's own enemy code
// (tp_parry.cpp). Read by WW Link's battle code (d_a_player_battle.inc via
// ww_engine.inc ww_enemy_bt_*) and ww_parry.inc.
#ifndef ZELDAMIX_WW_ZM_PARRY_H_
#define ZELDAMIX_WW_ZM_PARRY_H_

#include "dolphin/types.h"
#include "SSystem/SComponent/c_xyz.h"
#include "mods/api.h"

class fopAc_ac_c;

namespace zm {
// One TP enemy attack's parry chance, in the terms of WW's enemy battle data
// (the fields WW Link's battle code reads through ww_enemy_bt_*).
struct ParryWindow {
  // tww fopEn_enemy_c::ParryOpeningType: 0 none, 1 jump over, 2 roll around, 3
  // hop
  u8 type = 0;
  // the enemy's attack animation frame the chance starts at (WW mBtStartFrame)
  f32 start = 1000.0f;
  f32 end = 1000.0f;   // ... ends before (mBtEndFrame)
  f32 now = 0.0f;      // its frame now (mBtNowFrame)
  f32 max_dis = 0.0f;  // reach: Link within this (XZ) of the enemy (mBtMaxDis)
  f32 height = 0.0f;   // the jump's height over the enemy's feet (mBtHeight)
  f32 body_r = 0.0f;   // where he lands / rolls to behind it (mBtBodyR)
  // TP cut type his jump parry reports to this enemy (0: sheets/cut_types.json,
  // HEAD_JUMP)
  u8 jump_cut = 0;
  const char* what = "";  // dev: enemy + attack
};
// The window the locked-on TP enemy offers this frame (type 0 when none).
const ParryWindow& tp_parry_window(const fopAc_ac_c* enemy);
// An enemy's attack hit him: that attack of that enemy offers no more chance
// (until its window closes)
void tp_parry_spend(const fopAc_ac_c* enemy);
// in a parry move: none of the parried enemy's attack colliders knows of a hit
// (Aeralfos' sword = three spheres; b_gg.cpp:3861 throws Link for any of them),
// and King Bulblin's axe blocks nothing
void tp_parry_clear_hits(const fopAc_ac_c* enemy);
// Lab (ww_lab_setup): ZM_DEV_PARRYFOE spawn, ZM_DEV_PARRYLABELS dump.
void tp_parry_lab(const fopAc_ac_c* link);
// lab trace: the enemy's own attack / guard state
const char* tp_parry_state(const fopAc_ac_c* enemy);
// WW's parry move start aims (port rules in d_a_player_battle.inc): the enemy
// where it is now; "behind it" = on its far side from Link (a spinning enemy's
// facing means nothing). ww_parry.inc then re-aims the move every frame at
// where the enemy is (zm_parry_track).
cXyz tp_parry_enemy_pos(const fopAc_ac_c* enemy);
// Ganondorf's sword duel (B_GND on foot, stage D_MN09B): WW's own rules for the
// Ganondorf fight (ww_parry.inc zm_parry_ganon)
bool tp_parry_gnd_duel(const fopAc_ac_c* enemy);
// Where its body is when that isn't over its feet (Ganondorf's attacks: his
// animation carries him up to 2.5 m from his position); false: the middle of
// its feet and eyes (ww_parry.inc zm_parry_body)
bool tp_parry_body(const fopAc_ac_c* enemy, cXyz* out);
s16 tp_parry_enemy_face(const fopAc_ac_c* enemy);  // enemy -> Link
// Link -> enemy
s16 tp_parry_aim_angle(const fopAc_ac_c* link, const fopAc_ac_c* enemy);

// Installs the hooks that put "Parry" on TP's A button.
ModResult install_parry_hooks(ModError* error);

}  // namespace zm

#endif  // ZELDAMIX_WW_ZM_PARRY_H_

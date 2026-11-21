// WW's parry against TP's enemies: the attack windows WW's enemies publish (tww fopEn_enemy_c::setBtAttackData,
// initBt) worked out from TP's own enemy code (tp_parry.cpp). Read by WW Link's battle code
// (d_a_player_battle.inc via ww_engine.hpp ww_enemy_bt_*) and ww_parry.inc.
#pragma once

#include "dolphin/types.h"
#include "SSystem/SComponent/c_xyz.h"

class fopAc_ac_c;

namespace zm {
struct ParryWindow {
    u8 type = 0;          // tww fopEn_enemy_c::ParryOpeningType: 0 none, 1 jump over, 2 roll around, 3 hop
    f32 start = 1000.0f;  // the enemy's attack animation frame the chance starts at (WW mBtStartFrame)
    f32 end = 1000.0f;    // ... ends before (mBtEndFrame)
    f32 now = 0.0f;       // its frame now (mBtNowFrame)
    f32 maxDis = 0.0f;    // reach: Link within this (XZ) of the enemy (mBtMaxDis)
    f32 height = 0.0f;    // the jump's height over the enemy's feet (mBtHeight)
    f32 bodyR = 0.0f;     // where he lands / rolls to behind it (mBtBodyR)
    f32 lunge = 0.0f;     // how far TP's attack still carries it forward before its last hit frame
    u8 jumpCut = 0;       // TP cut type his jump parry reports to this enemy (0: sheets/cut_types.json, HEAD_JUMP)
    const char* what = "";  // dev: enemy + attack
};
// The window the locked-on TP enemy offers this frame (type 0 when none).
const ParryWindow& tp_parry_window(const fopAc_ac_c* enemy);
// Lab (ww_lab_setup): ZM_DEV_PARRYFOE spawn, ZM_DEV_PARRYLABELS dump.
void tp_parry_lab(const fopAc_ac_c* link);
// Where the enemy will be at its last hit frame (its position + the lunge left, along its facing): WW aims the
// parry moves there (port rule in d_a_player_battle.inc).
cXyz tp_parry_enemy_pos(const fopAc_ac_c* enemy);
}  // namespace zm

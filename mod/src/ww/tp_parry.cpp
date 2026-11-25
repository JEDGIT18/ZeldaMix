// WW's parry against TP's enemies (main's picks 2026-11-21): the window each TP
// enemy offers, from TP's own attack code.
//
// WW (tww): an enemy publishes, every frame of an attack, a window on its
// attack animation (fopEn_enemy_c setBtAttackData(start, end, reach, type) +
// setBtNowFrame) and its size (initBt(height, radius)). WW's Bokoblin
// (d_a_bk.cpp:2230-2245, HIO d_a_bk.h:190-207): window frames 12-25 against its
// hit frames 23-25 (and 0-10 against 5-8) - from about 10 frames before the hit
// to the hit's end -, reach 400, size 162.5 / 125. Darknut
// (d_a_tn.cpp:1520-1572): horizontal slash = roll, vertical = jump, reach 500,
// size 220.5 / 125. WW Link (d_a_player_battle.inc setSpecialBattle) shows the
// chance while locked on, from start - 1.5 (HIO mBattle 1.5) to end, within the
// reach; A then needs start <= now.
//
// TP's enemies publish nothing and have no shared "about to hit" signal: each
// turns its attack collider on for fixed frames of its own attack animation.
// The table below reads each enemy's attack state and animation frame and opens
// WW's window with WW's Bokoblin rule: from 10 frames before TP's first hit
// frame to TP's last. Move by the swing (WW's Darknut rule): overhead /
// vertical = jump over (1), horizontal / thrust = roll around (2); tail spins =
// jump over (WW's hop, 3, isn't used).

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include <cmath>

#include "d/actor/d_a_b_gg.h"
#include "d/actor/d_a_b_gnd.h"
#include "d/actor/d_a_b_tn.h"
#include "d/actor/d_a_e_dn.h"
#include "d/actor/d_a_e_mf.h"
#include "d/actor/d_a_e_oc.h"
#include "d/actor/d_a_e_rd.h"
#include "d/actor/d_a_e_rdb.h"
#include "d/actor/d_a_e_sf.h"
#include "SSystem/SComponent/c_counter.h"
#include "d/d_com_inf_game.h"
#include "d/d_meter2_info.h"
#include "d/d_msg_class.h"
#include "d/d_meter2_draw.h"
#include "f_op/f_op_actor_mng.h"
#include "mods/svc/hook.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ww/zm_parry.hpp"

// TP's A-button texts come straight from the message data
// (dMeter2Info_c::getStringKana reads zel_00.bmg; the MessageService overrides
// only reach talk text), so the label is swapped where the HUD asks for it.
DEFINE_HOOK_SYMBOL("dMeter2Draw_c::getActionString",
                   char*(dMeter2Draw_c*, u8, u8, u8*), MeterGetActionString);
#include "ww/player_tu.hpp"

namespace zm {
namespace {

// game frames of warning before TP's first hit frame (WW's Bokoblin: 11)
constexpr f32 kLead = 10.0f;
// (WW's hop, type 3, isn't used: TP's tail spins carry the enemy through Link)
constexpr u8 kJump = 1, kRoll = 2;

// One attack: TP's hit frames [hit_first, hit_last] on the attack animation,
// played at `rate` (the lead is in game frames: 10 frames at the animation's
// speed - the Bulblin swings at 1.1)
void open(ParryWindow& w, u8 type, f32 hit_first, f32 hit_last, f32 now,
          f32 reach, f32 height, f32 body_r, const char* what,
          f32 rate = 1.0f) {
  w.type = type;
  w.start = hit_first - kLead * (rate > 1.0f ? rate : 1.0f);
  w.end = hit_last + 1.0f;
  w.now = now;
  w.max_dis = reach;
  w.height = height;
  w.body_r = body_r;
  w.what = what;
}

// Bokoblin (d_a_e_oc.cpp executeAttack, 1379-1530): E_OC_ACTION_ATTACK; state 1
// = attack_b (bck 5), state 2 = attack_c (bck 6); both: attack spheres on
// frames 14-22 (:1454). Its jump parry reports TP's finisher, not the Helm
// Splitter: TP kills a Bokoblin outright on HEAD_JUMP (:701), which TP only
// allows after a shield-attack stun (main 2026-11-21).
void bokoblin(const fopAc_ac_c* a, ParryWindow& w) {
  const daE_OC_c* e = static_cast<const daE_OC_c*>(a);
  if (e->mActionMode != 4 /* E_OC_ACTION_ATTACK (d_a_e_oc.cpp) */ ||
      e->mpMorf == nullptr) {
    return;
  }
  const f32 f = e->mpMorf->getFrame();
  if (e->mOcState == 1) {
    open(w, kJump, 14.0f, 22.0f, f, 400.0f, 162.5f, 125.0f,
         "Bokoblin attack_b (overhead club)");
  } else if (e->mOcState == 2) {
    open(w, kRoll, 14.0f, 22.0f, f, 400.0f, 162.5f, 125.0f,
         "Bokoblin attack_c (side swing)");
  }
  w.jump_cut = daPy_py_c::CUT_TYPE_FINISH_VERTICAL;
}

// Bulblin on foot (d_a_e_rd.cpp e_rd_fight, 1446-1548): ACTION_FIGHT (4); mode
// 1 holds the wind-up (frames 0-30 looped), mode 2 swings from frame 30: hit
// frames 44-47 (:1485). Jump parry = TP's finisher, not HEAD_JUMP (an outright
// kill, :4374), as for the Bokoblin.
void bulblin(const fopAc_ac_c* a, ParryWindow& w) {
  const e_rd_class* e = reinterpret_cast<const e_rd_class*>(a);
  if (e->action != 4 || e->mode != 2 || e->anm_p == nullptr) {
    return;
  }
  open(w, kJump, 44.0f, 47.0f, e->anm_p->getFrame(), 400.0f, 170.0f, 125.0f,
       "Bulblin club swing",
       const_cast<mDoExt_McaMorfSO*>(e->anm_p)->getPlaySpeed());
  w.jump_cut = daPy_py_c::CUT_TYPE_FINISH_VERTICAL;
}

// Lizalfos (d_a_e_dn.cpp): ACTION_ATTACK_0 (4, e_dn_attack_0 :1466): sword
// 22-28 (:1479); ACTION_ATTACK (5, e_dn_attack :1500): sword 13-18 (:1528),
// then 25-30 the knife hand (tail_at_sph_flag 1 puts the sphere on it,
// :1533-1535, :3155-3167) with a step of 25 a frame along its heading
// (:1536-1540); ACTION_TAIL_ATTACK (6, :1581): the tail spin 33-41 (:1598), 30
// a frame toward Link (search_angle_y, :1600-1606). These attacks carry the
// enemy a long way while he dodges: the moves follow it (ww_parry.inc
// zm_parry_track), and a tail spin gets the jump over it (main 2026-11-21: WW's
// hop cut hit empty ground).
void lizalfos(const fopAc_ac_c* a, ParryWindow& w) {
  const e_dn_class* e = reinterpret_cast<const e_dn_class*>(a);
  if (e->anm_p == nullptr || e->mode != 1) {
    return;
  }
  const f32 f = e->anm_p->getFrame();
  if (e->action == 4) {
    open(w, kRoll, 22.0f, 28.0f, f, 400.0f, 180.0f, 125.0f,
         "Lizalfos sword (attack_0)");
  } else if (e->action == 5 && f < 19.0f) {
    open(w, kRoll, 13.0f, 18.0f, f, 400.0f, 180.0f, 125.0f,
         "Lizalfos sword (attack)");
  } else if (e->action == 5) {
    open(w, kRoll, 25.0f, 30.0f, f, 400.0f, 180.0f, 125.0f,
         "Lizalfos knife lunge (attack)");
  } else if (e->action == 6) {
    open(w, kJump, 33.0f, 41.0f, f, 400.0f, 180.0f, 125.0f,
         "Lizalfos tail spin");
  }
}

// Dynalfos (d_a_e_mf.cpp): ACTION_ATTACK (5, e_mf_attack :1369): sword 15-20
// (:1396), then 34-43 the axe (field_0x6ce 1, joint 19: :1401-1403, :2935-2950)
// stepping along its heading 25 a frame - or back 35 in the follow-up after a
// spin hit (field_0x6c0[1], :1405-1409); ACTION_TAIL_ATTACK (6,
// e_mf_tail_attack :1452): the tail spin 33-41 (:1468), 30 a frame toward Link
// (mYAngleToPlayer, :1470-1476). Phase field_0x5b4 1 = playing.
void dynalfos(const fopAc_ac_c* a, ParryWindow& w) {
  const e_mf_class* e = reinterpret_cast<const e_mf_class*>(a);
  if (e->mpModelMorf == nullptr || e->field_0x5b4 != 1) {
    return;
  }
  const f32 f = e->mpModelMorf->getFrame();
  if (e->mAction == 5 && f < 21.0f) {
    // (behind it at 95, not 125: this cut lands while it lunges on into the
    // axe, 25 a frame away from him; at 125 its body spheres were 126-141 off
    // and the cut missed 0 of 12 - lab trace q_mf, d_a_e_mf.cpp:2899-2923)
    open(w, kRoll, 15.0f, 20.0f, f, 400.0f, 190.0f, 95.0f, "Dynalfos sword");
  } else if (e->mAction == 5) {
    open(w, kRoll, 34.0f, 43.0f, f, 400.0f, 190.0f, 125.0f, "Dynalfos axe");
  } else if (e->mAction == 6) {
    open(w, kJump, 33.0f, 41.0f, f, 400.0f, 190.0f, 125.0f,
         "Dynalfos tail spin");
  }
}

// Stalfos (d_a_e_sf.cpp), jump parry = TP's finisher (main 2026-11-21):
// ACTION_ATTACK_0 (4, e_sf_attack_0 :547): hit 15-22 (:561); ACTION_ATTACK (5,
// e_sf_attack :591): the animation jumps 10 -> 55, big swing hit 81-86 (:613).
void stalfos(const fopAc_ac_c* a, ParryWindow& w) {
  const e_sf_class* e = reinterpret_cast<const e_sf_class*>(a);
  if (e->mpModelMorf == nullptr || e->mActionPhase != 1) {
    return;
  }
  const f32 f = e->mpModelMorf->getFrame();
  if (e->mAction == 4) {
    open(w, kRoll, 15.0f, 22.0f, f, 400.0f, 200.0f, 125.0f,
         "Stalfos swing (attack_0)");
  } else if (e->mAction == 5) {
    open(w, kJump, 81.0f, 86.0f, f, 400.0f, 200.0f, 125.0f,
         "Stalfos big swing (attack)");
  }
  // (HEAD_JUMP knocks it apart in one parry: e_sf.cpp:978)
  w.jump_cut = daPy_py_c::CUT_TYPE_FINISH_VERTICAL;
}

// Darknut (d_a_b_tn.cpp): armoured ACT_ATTACKH (executeAttackH :2413): mode 1
// atack_a sword on 18-29 (:2470), mode 2 atack_b overhead on 22-30 (:2508,
// impact + rumble at 26); unarmoured ACT_ATTACKL (executeAttackL :3657): mode 1
// / 101 atack_a thrust 7-14 (:3756), mode 2 / 102 atack_b double slash 13-38
// (:3810).
void darknut(const fopAc_ac_c* a, ParryWindow& w) {
  const daB_TN_c* e = static_cast<const daB_TN_c*>(a);
  if (e->mpModelMorf2 == nullptr) {
    return;
  }
  const f32 f = e->mpModelMorf2->getFrame();
  const int m2 = e->mActionMode2;
  if (e->mActionMode1 == daB_TN_c::ACT_ATTACKH) {
    if (m2 == 1) {
      open(w, kRoll, 18.0f, 29.0f, f, 500.0f, 230.0f, 150.0f,
           "Darknut slash (armoured)");
    } else if (m2 == 2) {
      open(w, kJump, 22.0f, 30.0f, f, 500.0f, 230.0f, 150.0f,
           "Darknut overhead (armoured)");
    }
  } else if (e->mActionMode1 == daB_TN_c::ACT_ATTACKL) {
    // (behind it at 110, not 150: without its armour its body spheres shrink
    // from 40 to 30 (d_a_b_tn.cpp:4681-4686) and the cut swung short at 150-166
    // off, 0 of 2 - lab f_tn)
    if (m2 == 1 || m2 == 101) {
      open(w, kRoll, 7.0f, 14.0f, f, 500.0f, 230.0f, 110.0f, "Darknut thrust");
    } else if (m2 == 2 || m2 == 102) {
      open(w, kRoll, 13.0f, 38.0f, f, 500.0f, 230.0f, 110.0f,
           "Darknut double slash");
    }
  }
}

// Ganondorf's sword duel (d_a_b_gnd.cpp b_gnd_g_attack :1364; main D104), on
// foot only. His blade on the hit frames (lab GNDSCAN: the tip from his feet -
// ahead, to his left, up):
//   A  (mode 1, egnd_attacka): 20-28 (:1385), a slash from his upper right
//      (383,-105,157) down to his left (335,194,49): roll.
//   B  (mode 3, egnd_attackb; also from his jump, at frame 10 :1832): 17-23
//      (:1418), a straight lunge (445,2,124), his animation carrying his body
//      2.5 m ahead of his position: roll (as the Darknut's thrust).
//   G  (mode 9, egnd_attackg): 18-24 and back 33-40 (:1522), right to left
//      (332,-64,230) - (328,159,73), then left to right (281,42,117) -
//      (270,-133,208): roll, a chance for each.
//   E  (modes 16-18): leap, flying kick (17, 2-12 :1640), then (18,
//      egnd_attacke_c2) 10-20 (:1655), a flat sweep left to right (369,86,124)
//      - (396,-74,121): roll on the sweep; not on the kick (no blow can hurt
//      him in 16 / 17, :1612 :1637).
// None: D (mode 5, the close kick :1447: his foot is out on frame 3, no time to
// warn), F (mode 7, the advancing spin: no blow can hurt him in the whole of
// it, :1475), C (modes 10-13, his one overhead: no blow can hurt him in it, and
// TP itself offers its "Chance" there - the jump attack into the sword
// struggle, :1564 :1599).
void ganondorf(const fopAc_ac_c* a, ParryWindow& w) {
  const b_gnd_class* g = static_cast<const b_gnd_class*>(a);
  if (g->mDrawHorse || g->mDemoCamMode != 0 ||
      g->mActionMode != 11 /* ACTION_ATTACK */ || g->mpModelMorf == nullptr) {
    return;
  }
  const f32 f = g->mpModelMorf->getFrame();
  switch (g->mMoveMode) {
    case 1:
      open(w, kRoll, 20.0f, 28.0f, f, 500.0f, 230.0f, 125.0f,
           "Ganondorf slash (A)");
      break;
    case 3:
      open(w, kRoll, 17.0f, 23.0f, f, 500.0f, 230.0f, 125.0f,
           "Ganondorf lunge (B)");
      break;
    case 9:
      if (f <= 25.0f) {
        open(w, kRoll, 18.0f, 24.0f, f, 450.0f, 230.0f, 125.0f,
             "Ganondorf double slash, first (G)");
      } else {
        open(w, kRoll, 33.0f, 40.0f, f, 450.0f, 230.0f, 125.0f,
             "Ganondorf double slash, second (G)");
      }
      break;
    // (its last frames, the kick's hit frames 2-12 over: the sweep's warning
    // starts here)
    case 17:
      if (f <= 12.0f) {
        break;
      }
      [[fallthrough]];
    case 18:
      open(w, kRoll, 10.0f, 20.0f, g->mMoveMode == 18 ? f : f - 14.0f, 500.0f,
           230.0f, 125.0f, "Ganondorf sweep (E)");
      break;
    default: break;
  }
}

// Aeralfos (d_a_b_gg.cpp G_AttackAction :2656): ground sword attacks only
// (ACTION_GROUND 1, SUBACT_ATTACK 2, mMode 1):
//   BCK_GGB_ATTACK_A (0x0F): hit frames 20-36 (:2700, :2707).
//   BCK_GGB_ATTACK_B (0x10): hit frames 20-51 (:2700, :2714), stepping forward
//   at frame 37 (:2712).
// None: BCK_GGB_ATTACK_C (0x11, shield bash on frame 0-10), ACTION_FLY air
// dives, ACTION_F_A fly-by. Height guard: WW's setSpecialBattle checks 2D XZ
// distance only, so require |dy| <= 150. jump_cut = CUT_TYPE_FINISH_VERTICAL so
// helmeted TYPE_L7_MBOSS does not restore health = prev_hp on HEAD_JUMP
// (:3967).
void aeralfos(const fopAc_ac_c* a, ParryWindow& w) {
  const daB_GG_c* e = static_cast<const daB_GG_c*>(a);
  const fopAc_ac_c* p = daPy_getPlayerActorClass();
  if (e->mAction != 1 /* ACTION_GROUND */ ||
      e->mSubAction != 2 /* SUBACT_ATTACK */ || e->mMode != 1 ||
      e->mpModelMorf == nullptr || p == nullptr ||
      std::fabs(a->current.pos.y - p->current.pos.y) > 150.0f) {
    return;
  }
  const f32 f = e->mpModelMorf->getFrame();
  if (e->mAnm == 0x0F /* BCK_GGB_ATTACK_A */) {
    open(w, kJump, 20.0f, 36.0f, f, 400.0f, 200.0f, 125.0f,
         "Aeralfos sword (attack_a)");
  } else if (e->mAnm == 0x10 /* BCK_GGB_ATTACK_B */) {
    open(w, kRoll, 20.0f, 51.0f, f, 400.0f, 200.0f, 125.0f,
         "Aeralfos sword (attack_b)");
  }
  w.jump_cut = daPy_py_c::CUT_TYPE_FINISH_VERTICAL;
}

// King Bulblin on foot (d_a_e_rdb.cpp e_rdb_attack :282, ACTION_ATTACK 3;
// Gerudo camp and Hyrule Castle): mode 1 the axe slam, hit frames 64-72 (:302):
// jump; mode 2 the sweep, 62-71 (:337): roll. None: his spin in Hyrule Castle
// (action 4, every frame for 102 frames while he chases), his swing as he gets
// up (action 6; his body takes no blow in it, :497). The jump keeps the Helm
// Splitter's type: he alone may not guard it (:987), and no kill comes of it
// (D119, user 2026-11-24).
void king_bulblin(const fopAc_ac_c* a, ParryWindow& w) {
  const e_rdb_class* e = reinterpret_cast<const e_rdb_class*>(a);
  if (e->mAction != 3 || e->mpModelMorf == nullptr) {
    return;
  }
  const f32 f = e->mpModelMorf->getFrame();
  if (e->mMode == 1) {
    open(w, kJump, 64.0f, 72.0f, f, 500.0f, 230.0f, 150.0f,
         "King Bulblin slam");
  } else if (e->mMode == 2) {
    open(w, kRoll, 62.0f, 71.0f, f, 500.0f, 230.0f, 130.0f,
         "King Bulblin sweep");
  }
}

// The window tp_parry_window returns (made again on each call).
ParryWindow s_win;
// Attacks whose hit landed on him (tp_parry_spend), one per enemy (critic r2:
// with one slot, a second attacker's hit gave the first one its chance back):
// that attack offers none until its window closes, another attack starts (its
// row changes), its animation goes back, or the frames its window had left are
// over (an enemy nobody asked about meanwhile). Oldest overwritten when full.
struct Spent {
  fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
  // The attack (its window's `what`) and its frame when last seen.
  const char* what = nullptr;
  f32 now = 0.0f;
  // When it was spent (s_spent_stamp): the lowest is the oldest.
  u32 stamp = 0;
  u32 until = 0;  // g_Counter frame its window is over by
};
Spent s_spent[8];
// The last stamp given.
u32 s_spent_stamp = 0;
// Returns the spent attack of enemy `id`; null if it has none.
Spent* spent_of(fpc_ProcID id) {
  for (Spent& sp : s_spent) {
    if (sp.id == id) {
      return &sp;
    }
  }
  return nullptr;
}
}  // namespace

void tp_parry_clear_hits(const fopAc_ac_c* a) {
  if (a == nullptr) {
    return;
  }
  switch (fopAcM_GetName(const_cast<fopAc_ac_c*>(a))) {
    case fpcNm_B_GG_e:
      for (dCcD_Sph& sph :
           static_cast<daB_GG_c*>(const_cast<fopAc_ac_c*>(a))->mCcSph) {
        sph.ClrAtHit();
      }
      break;
    // (his swinging axe is a shield too: a cut that touched it as well as him
    // did nothing, :720)
    case fpcNm_E_RDB_e:
      reinterpret_cast<e_rdb_class*>(const_cast<fopAc_ac_c*>(a))
          ->field_0xe64.ClrTgHit();
      break;
    default: break;
  }
}

void tp_parry_spend(const fopAc_ac_c* a) {
  if (a == nullptr) {
    return;
  }
  const fpc_ProcID id = fopAcM_GetID(const_cast<fopAc_ac_c*>(a));
  if (spent_of(id) != nullptr) {
    return;
  }
  const ParryWindow& w = tp_parry_window(a);
  // (before its chance shows: a blow of another part of the attack -
  // Ganondorf's kick before his sweep; an attack's own blows come 10 frames
  // after its chance opens)
  if (w.type == 0 || w.now < w.start - 1.5f) {
    return;
  }
  // (the kick's last hit frame is seen a frame later)
  if (fopAcM_GetName(const_cast<fopAc_ac_c*>(a)) == fpcNm_B_GND_e &&
      static_cast<const b_gnd_class*>(a)->mMoveMode == 17) {
    return;
  }
  Spent* slot = &s_spent[0];
  for (Spent& sp : s_spent) {
    if (sp.id == fpcM_ERROR_PROCESS_ID_e) {
      slot = &sp;
      break;
    }
    if (sp.stamp < slot->stamp) {
      slot = &sp;
    }
  }
  *slot = Spent{id, w.what, w.now, ++s_spent_stamp,
                static_cast<u32>(g_Counter.mCounter0) +
                    static_cast<u32>(w.end - w.now) + 5};
  int n = 0;
  for (const Spent& sp : s_spent) {
    n += sp.id != fpcM_ERROR_PROCESS_ID_e;
  }
  ::zm::dev(
      "parry: {} ({}) hit him at frame {:.1f}: no chance for the rest of that attack ({} enem{} spent)",
      w.what, static_cast<int>(id), w.now, n, n == 1 ? "y" : "ies");
}

const ParryWindow& tp_parry_window(const fopAc_ac_c* a) {
  s_win = ParryWindow{};
  if (a == nullptr ||
      fopAcM_GetGroup(const_cast<fopAc_ac_c*>(a)) != fopAc_ENEMY_e ||
      a->health <= 0) {
    return s_win;
  }
  switch (fopAcM_GetName(const_cast<fopAc_ac_c*>(a))) {
    case fpcNm_E_OC_e: bokoblin(a, s_win); break;
    case fpcNm_E_RD_e: bulblin(a, s_win); break;
    case fpcNm_E_DN_e: lizalfos(a, s_win); break;
    case fpcNm_E_MF_e: dynalfos(a, s_win); break;
    case fpcNm_E_SF_e: stalfos(a, s_win); break;
    case fpcNm_B_TN_e: darknut(a, s_win); break;
    case fpcNm_B_GND_e: ganondorf(a, s_win); break;
    case fpcNm_B_GG_e: aeralfos(a, s_win); break;
    case fpcNm_E_RDB_e: king_bulblin(a, s_win); break;
    default: break;
  }
  // (past its end: none - WW's enemies publish type 0 outside their attacks)
  if (s_win.type != 0 && s_win.now >= s_win.end) {
    s_win = ParryWindow{};
  }
  // its hit has landed: none until this attack's window closes (critic r1:
  // "Parry" flashed after the hit)
  if (Spent* sp = spent_of(fopAcM_GetID(const_cast<fopAc_ac_c*>(a)))) {
    if (s_win.type == 0 || s_win.what != sp->what ||
        s_win.now < sp->now - 0.5f ||
        static_cast<s32>(static_cast<u32>(g_Counter.mCounter0) - sp->until) >
            0) {
      *sp = Spent{};  // (that attack is over)
    } else {
      sp->now = s_win.now;
      s_win = ParryWindow{};
    }
  }
  return s_win;
}

// WW's word for the chance on TP's A button: TP's "Chance" slot
// (BUTTON_STATUS_CHANCE 0x6B, sheets/buttons.json) reads "Parry" while WW
// Link's parry chance shows (main 2026-11-21); TP's own uses keep TP's text.
namespace {
void on_get_action_string(ModContext*, void* args, void* retval, void*) {
  dMeter2Draw_c* self = mods::arg<dMeter2Draw_c*>(args, 0);
  const u8 action = mods::arg<u8>(args, 1);
  const u8 type = mods::arg<u8>(args, 2);
  u8* draw_type = mods::arg<u8*>(args, 3);
  char* r = MeterGetActionString::g_orig(self, action, type, draw_type);
  if (action == BUTTON_STATUS_CHANCE && ww::zm_parry_chance_shown()) {
    static char s_parry[32];
    std::snprintf(s_parry, sizeof(s_parry), "Parry");
    r = s_parry;
  }
  if (retval) {
    *static_cast<char**>(retval) = r;
  }
}
}  // namespace

ModResult install_parry_hooks(ModError* error) {
  if (mods::hook::replace<MeterGetActionString>(on_get_action_string) !=
      MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook dMeter2Draw_c::getActionString");
  }
  return MOD_OK;
}

// (critic r2: aiming once at a predicted spot missed the lizards' sword rolls 0
// of 15 and the Darknut's rolls 0 of 4 - the start aims at it where it is,
// ww_parry.inc then follows it every frame)
cXyz tp_parry_enemy_pos(const fopAc_ac_c* a) { return a->current.pos; }

bool tp_parry_gnd_duel(const fopAc_ac_c* a) {
  return fopAcM_GetName(const_cast<fopAc_ac_c*>(a)) == fpcNm_B_GND_e &&
         !static_cast<const b_gnd_class*>(a)->mDrawHorse &&
         std::strcmp(dComIfGp_getStartStageName(), "D_MN09B") == 0;
}

bool tp_parry_body(const fopAc_ac_c* a, cXyz* out) {
  if (fopAcM_GetName(const_cast<fopAc_ac_c*>(a)) == fpcNm_E_RDB_e) {
    // King Bulblin: his chest (the joint of damage sphere 1,
    // d_a_e_rdb.cpp:1542); in his sweep his head is 2 m from it
    const e_rdb_class* e = reinterpret_cast<const e_rdb_class*>(a);
    J3DModel* m =
        e->mpModelMorf != nullptr ? e->mpModelMorf->getModel() : nullptr;
    if (m == nullptr) {
      return false;
    }
    MtxP mt = m->getAnmMtx(2);
    out->set(mt[0][3], a->current.pos.y, mt[2][3]);
    return true;
  }
  if (fopAcM_GetName(const_cast<fopAc_ac_c*>(a)) != fpcNm_B_GND_e) {
    return false;
  }
  b_gnd_class* g = const_cast<b_gnd_class*>(static_cast<const b_gnd_class*>(a));
  J3DModel* m =
      g->mpModelMorf != nullptr ? g->mpModelMorf->getModel() : nullptr;
  if (m == nullptr) {
    return false;
  }
  // (his hips: the joint of his body collider mCoCyl and of damage sphere 2,
  // :4385-4400)
  MtxP mt = m->getAnmMtx(1);
  out->set(mt[0][3], a->current.pos.y, mt[2][3]);
  return true;
}

s16 tp_parry_enemy_face(const fopAc_ac_c* a) {
  const fopAc_ac_c* p = daPy_getPlayerActorClass();
  return p != nullptr ? cLib_targetAngleY(&a->current.pos, &p->current.pos)
                      : a->shape_angle.y;
}

s16 tp_parry_aim_angle(const fopAc_ac_c* link, const fopAc_ac_c* a) {
  return cLib_targetAngleY(&link->current.pos, &a->current.pos);
}

// ---- lab ----
// Trace: the enemy's own state (action / phase / frame / its can't-be-hit
// timer) - why a cut did or didn't land
const char* tp_parry_state(const fopAc_ac_c* a) {
  static char s_buf[192];
  s_buf[0] = 0;
  if (a == nullptr) {
    return s_buf;
  }
  switch (fopAcM_GetName(const_cast<fopAc_ac_c*>(a))) {
    case fpcNm_E_MF_e: {
      const e_mf_class* e = reinterpret_cast<const e_mf_class*>(a);
      // its body spheres (d_a_e_mf.cpp:2899-2923): height over its feet, XZ
      // distance from the player
      const fopAc_ac_c* p = daPy_getPlayerActorClass();
      f32 h[3] = {}, d[3] = {};
      for (int i = 0; i < 3; ++i) {
        const cXyz c = const_cast<e_mf_class*>(e)->field_0xa7c[i].GetC();
        h[i] = c.y - a->current.pos.y;
        d[i] =
            p ? std::sqrt((c.x - p->current.pos.x) * (c.x - p->current.pos.x) +
                          (c.z - p->current.pos.z) * (c.z - p->current.pos.z))
              : 0.0f;
      }
      std::snprintf(
          s_buf, sizeof(s_buf),
          "mf act %d ph %d f %.0f nohit %d guard %d sph h/d %.0f/%.0f %.0f/%.0f %.0f/%.0f",
          static_cast<int>(e->mAction), static_cast<int>(e->field_0x5b4),
          e->mpModelMorf ? e->mpModelMorf->getFrame() : -1.0f,
          static_cast<int>(e->field_0x6c8), static_cast<int>(e->field_0x6d1),
          h[0], d[0], h[1], d[1], h[2], d[2]);
      break;
    }
    case fpcNm_E_DN_e: {
      const e_dn_class* e = reinterpret_cast<const e_dn_class*>(a);
      const fopAc_ac_c* p = daPy_getPlayerActorClass();
      f32 h[3] = {}, d[3] = {};
      for (int i = 0; i < 3; ++i) {
        const cXyz c = const_cast<e_dn_class*>(e)->cc_sph[i].GetC();
        h[i] = c.y - a->current.pos.y;
        d[i] =
            p ? std::sqrt((c.x - p->current.pos.x) * (c.x - p->current.pos.x) +
                          (c.z - p->current.pos.z) * (c.z - p->current.pos.z))
              : 0.0f;
      }
      std::snprintf(
          s_buf, sizeof(s_buf),
          "dn act %d mode %d f %.0f nohit %d guard %d sph h/d %.0f/%.0f %.0f/%.0f %.0f/%.0f",
          static_cast<int>(e->action), static_cast<int>(e->mode),
          e->anm_p ? e->anm_p->getFrame() : -1.0f,
          static_cast<int>(e->invulnerability_timer),
          static_cast<int>(e->guard_flag), h[0], d[0], h[1], d[1], h[2], d[2]);
      break;
    }
    case fpcNm_B_GND_e: {
      b_gnd_class* g =
          const_cast<b_gnd_class*>(static_cast<const b_gnd_class*>(a));
      const fopAc_ac_c* p = daPy_getPlayerActorClass();
      f32 h[3] = {}, d[3] = {};
      for (int i = 0; i < 3; ++i) {
        // (his damage spheres: eyes, joints 2 and 1, :4362-4385 - moved away
        // while his timer runs)
        cXyz c = a->eyePos;
        if (i > 0 && g->mpModelMorf != nullptr) {
          MtxP mt = g->mpModelMorf->getModel()->getAnmMtx(3 - i);
          c.set(mt[0][3], mt[1][3], mt[2][3]);
        }
        h[i] = c.y - a->current.pos.y;
        d[i] =
            p ? std::sqrt((c.x - p->current.pos.x) * (c.x - p->current.pos.x) +
                          (c.z - p->current.pos.z) * (c.z - p->current.pos.z))
              : 0.0f;
      }
      std::snprintf(
          s_buf, sizeof(s_buf),
          "gnd act %d mode %d f %.0f nohit %d hp %d hits %d faces %.0f sph h/d %.0f/%.0f %.0f/%.0f %.0f/%.0f",
          static_cast<int>(g->mActionMode), static_cast<int>(g->mMoveMode),
          g->mpModelMorf ? g->mpModelMorf->getFrame() : -1.0f,
          static_cast<int>(g->mDamageInvulnerabilityTimer),
          static_cast<int>(a->health), static_cast<int>(g->field_0x1e0a),
          p ? static_cast<f32>(
                  static_cast<s16>(a->shape_angle.y - p->shape_angle.y)) *
                  (180.0f / 32768.0f)
            : 0.0f,
          h[0], d[0], h[1], d[1], h[2], d[2]);
      break;
    }
    case fpcNm_E_RDB_e: {
      const e_rdb_class* e = reinterpret_cast<const e_rdb_class*>(a);
      const fopAc_ac_c* p = daPy_getPlayerActorClass();
      f32 h[3], d[3];
      for (int i = 0; i < 3; ++i) {
        const cXyz c = const_cast<e_rdb_class*>(e)->field_0x944[i].GetC();
        h[i] = c.y - a->current.pos.y;
        d[i] =
            p ? std::sqrt((c.x - p->current.pos.x) * (c.x - p->current.pos.x) +
                          (c.z - p->current.pos.z) * (c.z - p->current.pos.z))
              : 0.0f;
      }
      std::snprintf(
          s_buf, sizeof(s_buf),
          "rdb act %d mode %d f %.0f nohit %d guard %d downs %d hp %d head h %.0f d %.0f chest h %.0f d %.0f arm h %.0f d %.0f",
          static_cast<int>(e->mAction), static_cast<int>(e->mMode),
          e->mpModelMorf ? e->mpModelMorf->getFrame() : -1.0f,
          static_cast<int>(e->field_0x6c0), static_cast<int>(e->field_0x6c6),
          static_cast<int>(e->field_0xfcc), static_cast<int>(a->health), h[0],
          d[0], h[1], d[1], h[2], d[2]);
      break;
    }
    case fpcNm_B_GG_e: {
      const daB_GG_c* e = static_cast<const daB_GG_c*>(a);
      const fopAc_ac_c* p = daPy_getPlayerActorClass();
      const cXyz sh = const_cast<daB_GG_c*>(e)->mCcShieldSph.GetC();
      const f32 shd =
          p ? std::sqrt((sh.x - p->current.pos.x) * (sh.x - p->current.pos.x) +
                        (sh.z - p->current.pos.z) * (sh.z - p->current.pos.z))
            : 0.0f;
      std::snprintf(
          s_buf, sizeof(s_buf),
          "gg act %d sub %d mode %d anm %#x f %.0f nohit %d hp %d met %d shld %d d %.0f dy %.0f",
          static_cast<int>(e->mAction), static_cast<int>(e->mSubAction),
          static_cast<int>(e->mMode), e->mAnm,
          e->mpModelMorf ? e->mpModelMorf->getFrame() : -1.0f,
          static_cast<int>(e->field_0x5cc), static_cast<int>(a->health),
          static_cast<int>(e->field_0x5b1),
          static_cast<int>(const_cast<daB_GG_c*>(e)->mCcCyl.ChkTgShield() != 0),
          shd, p ? a->current.pos.y - p->current.pos.y : 0.0f);
      break;
    }
    default: break;
  }
  return s_buf;
}

namespace {
// TP's A-button texts (d_meter2_draw.cpp getActionString i_action_num: button
// status -> message id)
constexpr u32 kActionMsg[] = {
    0,    1001, 1002, 1003, 1004, 1005, 1006, 1007, 1387, 1009, 1010, 1011,
    1012, 1013, 1014, 1015, 1033, 1016, 1017, 1018, 1019, 1020, 1045, 1022,
    1026, 1027, 1028, 1029, 1030, 1024, 1031, 1025, 1023, 1045, 1036, 1032,
    93,   0,    0,    0,    1035, 1034, 1037, 1038, 1039, 1040, 1041, 998,
    1042, 1043, 1044, 1046, 1047, 1048, 1049, 1050, 1051, 1052, 1053, 1054,
    1055, 1056, 1057, 1058, 1059, 1070, 1060, 1061, 1062, 1063, 1064, 1067,
    1065, 1066, 1211, 1069, 1021, 1072, 1073, 0,    1074, 1075, 1076, 1077,
    1078, 1079, 1080, 1081, 1082, 1083, 1084, 1085, 1086, 1087, 1088, 1089,
    1090, 1092, 1093, 1094, 1095, 1096, 1904, 1097, 1098, 1099, 1100, 1150,
    1149, 1148, 1377, 1147, 1145, 1146, 1161, 1162, 1163, 1164, 1165, 1166,
    1144, 982,  983,  1143, 1160, 1319, 1314, 1399, 1008,
};

// A lab enemy: its ZM_DEV_PARRYFOE key, profile and default parameters.
struct Foe {
  const char* key;
  s16 name;
  u32 param;
};
constexpr Foe kFoes[] = {
    {"oc", fpcNm_E_OC_e, 0xFFFF00FF},  // as ZM_DEV_BOKOBLIN
    {"rd", fpcNm_E_RD_e, 0xFFFF01FF},  // (weapon 1 = club; 0 never attacks)
    {"dn", fpcNm_E_DN_e, 0xFFFFFF00},
    {"mf", fpcNm_E_MF_e, 0xFFFFFF00},
    {"sf", fpcNm_E_SF_e, 0xFFFFFF00},
    // type 1 (Hyrule Castle's Darknut), no switch
    {"tn", fpcNm_B_TN_e, 0x000001FF},
    {"gg", fpcNm_B_GG_e, 0xFFFFFF00},    // Aeralfos
    {"rdb", fpcNm_E_RDB_e, 0xFFFFFF00},  // King Bulblin on foot
};

// The first lab enemy spawned (ZM_DEV_PARRYFOE); its windows are traced.
fpc_ProcID s_foe = fpcM_ERROR_PROCESS_ID_e;

// ZM_DEV_GNDATK=2,15,...: in his wait (ACTION_WAIT mode 2,
// 30 frames in) he starts these attack modes in turn (TP's own numbers: 0 A, 2
// B, 4 D, 6 F, 8 G, 10 C, 15 E) instead of his own pick. ZM_DEV_GNDPOS=x,z: put
// back there whenever he waits more than 60 away from it (the ring's edge).
void gnd_lab(b_gnd_class* g) {
  static const char* s_atk = std::getenv("ZM_DEV_GNDATK");
  static const char* s_pos = std::getenv("ZM_DEV_GNDPOS");
  if (g->mActionMode != 10 || g->mDemoCamMode != 0) {
    return;
  }
  if (s_pos != nullptr) {
    f32 x = 0.0f, z = 0.0f;
    std::sscanf(s_pos, "%f,%f", &x, &z);
    const f32 dx = g->current.pos.x - x, dz = g->current.pos.z - z;
    if (dx * dx + dz * dz > 3600.0f) {
      g->current.pos.x = g->old.pos.x = x;
      g->current.pos.z = g->old.pos.z = z;
      g->current.angle.y = g->shape_angle.y = g->mPlayerAngleY;
      ::zm::dev("gnd lab: put at ({:.0f}, {:.0f})", x, z);
    }
  }
  if (s_atk == nullptr) {
    return;
  }
  static int s_wait = 0;
  static const char* s_at = s_atk;
  s_wait = g->mMoveMode == 2 || g->mMoveMode == 1 ? s_wait + 1 : 0;
  if (s_wait < 30) {
    return;
  }
  s_wait = 0;
  if (*s_at == 0) {
    s_at = s_atk;
  }
  g->mActionMode = 11;
  g->mMoveMode = static_cast<s16>(std::atoi(s_at));
  ::zm::dev("gnd lab: attack mode {} at dist {:.0f}",
            static_cast<int>(g->mMoveMode), g->mPlayerDistXZ);
  while (*s_at != 0 && *s_at != ',') {
    ++s_at;
  }
  if (*s_at == ',') {
    ++s_at;
  }
}

// ZM_DEV_GNDSCAN=1 (Ganondorf's duel, b_gnd.cpp): every change of his action /
// mode / animation, and during ACTION_ATTACK (11) each frame: the animation
// frame, whether his attack sphere is on, where it and his blade are from him
// (ahead, to his left, up), his speed, his damage timer, Link's distance and
// angle off his front. Also runs gnd_lab.
void gnd_scan(const fopAc_ac_c* link) {
  static const bool kDevGndScanOn = std::getenv("ZM_DEV_GNDSCAN") != nullptr;
  if (!kDevGndScanOn) {
    return;
  }
  const fopAc_ac_c* a = ::fopAcM_SearchByName(fpcNm_B_GND_e);
  if (a == nullptr) {
    return;
  }
  b_gnd_class* g = const_cast<b_gnd_class*>(static_cast<const b_gnd_class*>(a));
  if (g->mDrawHorse || g->mpModelMorf == nullptr) {
    return;
  }
  gnd_lab(g);
  // his life (quarter hearts) as it changes, where he is and what Ganondorf
  // does
  {
    static int s_life = -1;
    const int life = static_cast<int>(dComIfGs_getLife());
    if (life != s_life) {
      ::zm::dev(
          "gndscan: Link's life {} -> {} at ({:.0f}, {:.0f}, {:.0f}) while act {} mode {} f {:.0f}",
          s_life, life, link->current.pos.x, link->current.pos.y,
          link->current.pos.z, static_cast<int>(g->mActionMode),
          static_cast<int>(g->mMoveMode), g->mpModelMorf->getFrame());
      s_life = life;
    }
  }
  static int s_key = -1;
  const int key = (static_cast<int>(g->mActionMode) << 16) |
                  ((static_cast<int>(g->mMoveMode) & 0xFF) << 8) |
                  (g->mAnmID & 0xFF);
  const f32 f = g->mpModelMorf->getFrame();
  if (key != s_key) {
    ::zm::dev(
        "gndscan: act {} mode {} anm {:#x} ({:.0f} frames) dist {:.0f} hp {} timer {} hits {} downs {} demo {}",
        static_cast<int>(g->mActionMode), static_cast<int>(g->mMoveMode),
        g->mAnmID, g->mpModelMorf->getEndFrame(), g->mPlayerDistXZ,
        static_cast<int>(a->health),
        static_cast<int>(g->mDamageInvulnerabilityTimer),
        static_cast<int>(g->field_0x1e0a), static_cast<int>(g->field_0x1e0c),
        static_cast<int>(g->mDemoCamMode));
    s_key = key;
  }
  if (g->mActionMode != 11) {
    return;
  }
  const cXyz at = g->mAtSph.GetC();
  const bool on = at.y > a->current.pos.y - 5000.0f;
  const auto rel = [&](const cXyz& p, f32* fwd, f32* left, f32* up) {
    const f32 dx = p.x - a->current.pos.x, dz = p.z - a->current.pos.z;
    const f32 s = cM_ssin(a->shape_angle.y), c = cM_scos(a->shape_angle.y);
    *fwd = dx * s + dz * c;
    *left = dx * c - dz * s;
    *up = p.y - a->current.pos.y;
  };
  f32 af = 0, al = 0, au = 0;
  if (on) {
    rel(at, &af, &al, &au);
  }
  // his blade's base and tip (joint 33, the sword model's matrix: its z runs
  // along the blade)
  f32 bf = 0, bl = 0, bu = 0, tf = 0, tl = 0, tu = 0;
  if (J3DModel* m = g->mpModelMorf->getModel()) {
    MtxP mt = m->getAnmMtx(33);
    const cXyz base(mt[0][3], mt[1][3], mt[2][3]);
    const cXyz tip(mt[0][0] * 40.0f + mt[0][1] * 160.0f + base.x,
                   mt[1][0] * 40.0f + mt[1][1] * 160.0f + base.y,
                   mt[2][0] * 40.0f + mt[2][1] * 160.0f + base.z);
    rel(base, &bf, &bl, &bu);
    rel(tip, &tf, &tl, &tu);
  }
  ::zm::dev(
      "gndatk: mode {} anm {:#x} f {:.1f} at {} ({:.0f},{:.0f},{:.0f}) r {:.0f} hilt ({:.0f},{:.0f},{:.0f}) tip ({:.0f},{:.0f},{:.0f}) spd {:.0f} timer {} "
      "dist {:.0f} side {:.0f} hit {}",
      static_cast<int>(g->mMoveMode), g->mAnmID, f, on ? "ON" : "off", af, al,
      au, g->mAtSph.GetR(), bf, bl, bu, tf, tl, tu, a->speedF,
      static_cast<int>(g->mDamageInvulnerabilityTimer), g->mPlayerDistXZ,
      static_cast<f32>(static_cast<s16>(g->mPlayerAngleY - a->shape_angle.y)) *
          (180.0f / 32768.0f),
      static_cast<int>(g->mAtSph.ChkAtHit() != 0));
}
// ZM_DEV_GGSCAN=1 (Aeralfos): Link's life and its health as they change, and
// every change of its action / mode / animation with the window it offers.
void gg_scan(const fopAc_ac_c* link) {
  static const bool kDevGgScanOn = std::getenv("ZM_DEV_GGSCAN") != nullptr;
  if (!kDevGgScanOn || link == nullptr) {
    return;
  }
  const fopAc_ac_c* a = ::fopAcM_SearchByName(fpcNm_B_GG_e);
  if (a == nullptr) {
    return;
  }
  const daB_GG_c* e = static_cast<const daB_GG_c*>(a);
  static int s_hp = -1, s_life = -1, s_key = -1;
  const int life = static_cast<int>(dComIfGs_getLife());
  if (life != s_life) {
    ::zm::dev(
        "ggscan: Link life {} -> {} while act {} sub {} mode {} anm {:#x} f {:.0f}",
        s_life, life, static_cast<int>(e->mAction),
        static_cast<int>(e->mSubAction), static_cast<int>(e->mMode), e->mAnm,
        e->mpModelMorf ? e->mpModelMorf->getFrame() : -1.0f);
    s_life = life;
  }
  if (a->health != s_hp) {
    ::zm::dev("ggscan: B_GG hp {} -> {} met {} act {} sub {} mode {} anm {:#x}",
              s_hp, static_cast<int>(a->health),
              static_cast<int>(e->field_0x5b1), static_cast<int>(e->mAction),
              static_cast<int>(e->mSubAction), static_cast<int>(e->mMode),
              e->mAnm);
    s_hp = a->health;
  }
  const int key = (static_cast<int>(e->mAction) << 24) |
                  (static_cast<int>(e->mSubAction) << 16) |
                  (static_cast<int>(e->mMode) << 8) | (e->mAnm & 0xFF);
  if (key != s_key) {
    const ParryWindow& w = tp_parry_window(a);
    const f32 dx = a->current.pos.x - link->current.pos.x,
              dz = a->current.pos.z - link->current.pos.z;
    const f32 dy = a->current.pos.y - link->current.pos.y;
    ::zm::dev(
        "ggscan: act {} sub {} mode {} anm {:#x} f {:.0f} hp {} met {} dist {:.0f} dy {:.0f} win_type {} A {:#x}",
        static_cast<int>(e->mAction), static_cast<int>(e->mSubAction),
        static_cast<int>(e->mMode), e->mAnm,
        e->mpModelMorf ? e->mpModelMorf->getFrame() : -1.0f,
        static_cast<int>(a->health), static_cast<int>(e->field_0x5b1),
        std::sqrt(dx * dx + dz * dz), dy, static_cast<int>(w.type),
        static_cast<int>(::dComIfGp_getDoStatus()));
    s_key = key;
  }
}
}  // namespace

void tp_parry_lab(const fopAc_ac_c* link) {
  static int s_frame = 0;
  ++s_frame;
  gnd_scan(link);
  gg_scan(link);
  if (static const bool kDevParryLabelsOn =
          std::getenv("ZM_DEV_PARRYLABELS") != nullptr;
      kDevParryLabelsOn && s_frame == 60) {
    for (u32 i = 0; i < sizeof(kActionMsg) / sizeof(kActionMsg[0]); ++i) {
      if (kActionMsg[i] == 0) {
        continue;
      }
      char buf[64] = {};
      JMSMesgEntry_c entry;
      ::dMeter2Info_getStringKana(kActionMsg[i], buf, &entry);
      ::zm::dev("parry: TP A label {:#04x} msg {} = \"{}\"", i, kActionMsg[i],
                buf);
    }
  }
  // ZM_DEV_PARRYFOE=oc|rd|dn|mf|sf|tn[:param hex][,2]: one TP enemy 450 ahead,
  // 3 s in (traced each attack); ,2: two
  static const char* s_foe_dev = std::getenv("ZM_DEV_PARRYFOE");
  if (s_foe_dev == nullptr) {
    return;
  }
  if (s_frame == 90) {
    char key[8] = {};
    std::sscanf(s_foe_dev, "%7[a-z]", key);
    const char* colon = std::strchr(s_foe_dev, ':');
    for (const Foe& f : kFoes) {
      if (std::strcmp(f.key, key) != 0) {
        continue;
      }
      const u32 param =
          colon ? static_cast<u32>(std::strtoul(colon + 1, nullptr, 16))
                : f.param;
      const s16 yaw = link->shape_angle.y;
      cXyz pos(link->current.pos.x + 450.0f * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + 450.0f * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), 0);
      s_foe = ::fopAcM_create(f.name, param, &pos, fopAcM_GetRoomNo(link), &ang,
                              nullptr, -1);
      ::zm::dev(
          "parry lab: spawned {} (profile {:#x} param {:#x}) proc {} at ({:.0f},{:.0f},{:.0f})",
          key, static_cast<int>(f.name), param, static_cast<int>(s_foe), pos.x,
          pos.y, pos.z);
      // ",2" after it: a second one beside it (two attackers: tp_parry_spend
      // per enemy)
      if (std::strstr(s_foe_dev, ",2") != nullptr) {
        cXyz pos2(pos.x + 220.0f * cM_scos(yaw), pos.y,
                  pos.z - 220.0f * cM_ssin(yaw));
        const fpc_ProcID id2 = ::fopAcM_create(
            f.name, param, &pos2, fopAcM_GetRoomNo(link), &ang, nullptr, -1);
        ::zm::dev(
            "parry lab: spawned a second {} proc {} at ({:.0f},{:.0f},{:.0f})",
            key, static_cast<int>(id2), pos2.x, pos2.y, pos2.z);
      }
    }
  }
  // its windows and the prompt, on every change (also when he is not locked on
  // / out of reach: the "no chance" proof)
  if (s_foe == fpcM_ERROR_PROCESS_ID_e) {
    return;
  }
  const fopAc_ac_c* e = ::fopAcM_SearchByID(s_foe);
  static bool s_open = false;
  static int s_health = -1;
  if (e == nullptr) {
    if (s_health != -2) {
      ::zm::dev("parry lab: foe gone");
    }
    s_health = -2;
    return;
  }
  if (e->health != s_health) {
    ::zm::dev("parry lab: foe health {} -> {}", s_health,
              static_cast<int>(e->health));
    s_health = e->health;
  }
  // ZM_DEV_PARRYFOEFULL=1: its health back up after each drop (more tries per
  // run; the drop is traced first)
  static const bool kDevParryFoeFullOn =
      std::getenv("ZM_DEV_PARRYFOEFULL") != nullptr;
  static int s_max_health = 0;
  if (e->health > s_max_health) {
    s_max_health = e->health;
  }
  if (kDevParryFoeFullOn && e->health > 0 && e->health < s_max_health) {
    const_cast<fopAc_ac_c*>(e)->health = static_cast<s16>(s_max_health);
    s_health = s_max_health;
    ::zm::dev("parry lab: foe health topped up to {}", s_max_health);
  }
  const ParryWindow& w = tp_parry_window(e);
  const bool open = w.type != 0 && w.now >= w.start - 1.5f;
  if (open != s_open) {
    const f32 dx = e->current.pos.x - link->current.pos.x,
              dz = e->current.pos.z - link->current.pos.z;
    ::zm::dev(
        "parry lab: {} window {} type {} frame {:.1f} [{:.0f},{:.0f}) dist {:.0f} (reach {:.0f}) A shows {:#x}",
        w.what[0] ? w.what : "attack", open ? "OPEN" : "closed",
        static_cast<int>(w.type), w.now, w.start, w.end,
        std::sqrt(dx * dx + dz * dz), w.max_dis,
        static_cast<int>(::dComIfGp_getDoStatus()));
    s_open = open;
  }
}
}  // namespace zm

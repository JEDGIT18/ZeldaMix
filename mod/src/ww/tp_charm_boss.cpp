// The Hero's Charm boss bar: how far the player really is in each TP boss /
// miniboss fight (user pick 2026-11-02, critic r1: "per-boss real progress").
// TP's fopAc_ac_c::health is that only for some of them (Diababa sets 50 at
// each stun, Dangoro keeps 1000 and loses by falls, Darknut resets 100 before
// each hit...), so each fight reads TP's own counter of what wins it, as TP's
// code counts it (file:line in dusklight/src/d/actor/, read 2026-11-02). Where
// a fight has phases with their own counters, each phase gets an equal share of
// the bar (TP gives only the counts; the split is ours).
//
// For each: fill (1 = untouched, 0 = beaten), begun (its intro / opening demo
// is over: WW shows the bar only then), beaten (its death / defeat started: the
// bar goes), arena (Link is in its fight area: TP's own check where it has one,
// else the boss's room).
//
// Per fight: the TP actor and boss, then its progress source (TP);
// "over / beaten" is when its intro is over / when it is beaten.
// - B_BQ Diababa: 2 tentacles (b_bh health 1 -> 0, b_bh.cpp:307) + 2 stun
//   rounds: mDamageBackCount 1 -> 3 (b_bq.cpp:646-652), stun health 50 (596).
//   Over / beaten: mDemoMode 0 / mAction 4.
// - E_FM Fyrus: 3 downs mDownCnt (e_fm.cpp:1001-1004, 2181), health 50 per down
//   (2156). Over / beaten: mAction != 11 / 12.
// - B_OB Morpheel: core health 30 (b_ob.cpp:3531) then 3 rounds of 4 stabs
//   mHangFinishCount / mHangHitCount (b_ob.cpp:1058-1083, 1302). Over / beaten:
//   mDemoAction 0 && mAction != 0 / 102.
// - B_DS Stallord: phase 1 (arg0 0): 3 spine hits mBackboneLevel + mDead
//   (b_ds.cpp:2010-2044); phase 2 (arg0 2): health 1080 (field_0x560) to 1
//   (b_ds.cpp:892, 4902). Over / beaten: mAction != 1 / arg0 2 mAction 5.
// - B_YO Blizzeta: 7 ball hits mModelNo (b_yo.cpp:1371, 1660) + 3
//   mLastPhaseDamage (516-526). Over / beaten: mAction != 0 / 9; arena
//   mRoomType 1.
// - B_GM Armogohma: 3 statue punches mHitCount (b_gm.cpp:268-282) + the eye
//   (mDemoMode 40/50). Over / beaten: field_0x566 != 0 / mDemoMode >= 40.
// - B_DR Argorok: 2 tail pulls mBreakPartsNo (b_dr.cpp:3217, 1567) then health
//   24 (4143, 1796-1841; field_0x560 is overwritten at grabs: constant 24).
//   Over / beaten: arg0 != 0xFF / field_0x7d1 2 && health 0.
// - B_ZANT Zant: 6 rooms: 280 health x 2 cycles each (b_zant.cpp:4574,
//   719-739), last room 600 x 3 cycles (3494-3500, 4224). Over / beaten: phase
//   != 0 && mAction not 4/18/22/23 / 22; arena: stay room = his phase's room.
// - B_GND Ganondorf: horse: health 24 / field_0x560 (b_gnd.cpp:4844, 2383);
//   sword: 3 downs field_0x1e0c with health 100 each (1990, 2128, 2180), then
//   the finish. Over / beaten: mDemoCamMode 0 or 50 / mActionMode 22.
// - B_MGN Beast Ganon: min(health / field_0x560 700, (6 - field_0xaff) / 6)
//   (b_mgn.cpp:3529, 2007-2070). Over / beaten: mActionMode != 0 / 9.
// - E_MK Ook: health / field_0x560 200 (e_mk.cpp:2907, 813-823). Over / beaten:
//   action < 20 && demoMode != 1 / action 30.
// - E_GOB Dangoro: 3 lava falls field_0x6d8 (e_gob.cpp:1478-1488, 863-872,
//   931); health is a fixed 1000 (2312), never read. Over / beaten: mAction
//   2..9 / 10; arena: Link y >= 100 (e_gob.cpp:1387 drops his music below).
// - E_DT Deku Toad: min(health / field_0x560 400, (3 - mHitCounter) / 3)
//   (e_dt.cpp:2506, 474, 1276). Over / beaten: mAction != 10 / 9 or mDead;
//   arena: y >= -800 && z <= 3000 (2530).
// - E_VT Death Sword: 1 - max(field_0x1364 / 800, field_0x1384 / 6)
//   (e_vt.cpp:771-773, 2767-2822, 862; health reset to 100 before each hit).
//   Over / beaten: mAction >= 2 / 20.
// - E_TH Darkhammer: health / field_0x560 300 (e_th.cpp:1258, 549-570). Over /
//   beaten: mAction != 22 && mDemoCamMode 0 / 25.
// - B_TN Darknut: armour mNextBreakPart / 12 (b_tn.cpp:1199, 2628), then
//   field_0x6fc / field_0x700 (360) (1213-1217; health reset to 100 before each
//   hit). Over / beaten: mActionMode1 >= (mType == 1 ? 3 : 2) / 0xE.
// - B_GG Aeralfos: health / field_0x560 700 (b_gg.cpp:725, 3796, 2945). Over /
//   beaten: not (mAction 3 && mSubAction 0) / mAction 1 && mSubAction 4.
// - E_PZ Phantom Zant: arg0 0 / 1 only (the real one; others are portals,
//   points, shots): health / field_0x560 540 (e_pz.cpp:2562, 320-373). Over /
//   beaten: mActionMode != 1 / 5.
// - E_RDB King Bulblin (on foot): min(health / field_0x560 (600 / 900), 1 -
//   knockdowns field_0xfcc / 5 (7 in Hyrule Castle)) (e_rdb.cpp:1874, 797-811).
//   Over / beaten: mAction != 0 / 7.
// - E_YMB Twilit Bloat: 3 rounds field_0x6ec (5 bites each, field_0x6f0) + the
//   final Midna lock (e_ymb.cpp:1717-1726, 1987-2046); health toggles 100/0
//   (not used). Over / beaten: mAction not 10/11/12 / 9; arena: within 3000 of
//   field_0x69c (487).
// No fight above lacks a progress source. Every one of them has one.
#include "mod.hpp"

#include "d/d_com_inf_game.h"
#include "d/actor/d_a_player.h"
#include "f_op/f_op_actor_mng.h"
#include "f_pc/f_pc_name.h"
#include "ww/zm_charm.hpp"

#include "d/actor/d_a_b_bq.h"
#include "d/actor/d_a_e_fm.h"
#include "d/actor/d_a_b_ob.h"
#include "d/actor/d_a_b_ds.h"
#include "d/actor/d_a_b_yo.h"
#include "d/actor/d_a_b_gm.h"
#include "d/actor/d_a_b_dr.h"
#include "d/actor/d_a_b_zant.h"
#include "d/actor/d_a_b_gnd.h"
#include "d/actor/d_a_b_mgn.h"
#include "d/actor/d_a_e_mk.h"
#include "d/actor/d_a_e_gob.h"
#include "d/actor/d_a_e_dt.h"
#include "d/actor/d_a_e_vt.h"
#include "d/actor/d_a_e_th.h"
#include "d/actor/d_a_b_tn.h"
#include "d/actor/d_a_b_gg.h"
#include "d/actor/d_a_e_pz.h"
#include "d/actor/d_a_e_rdb.h"
#include "d/actor/d_a_e_ymb.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace zm {

namespace {
f32 clamp01(f32 v) { return std::clamp(v, 0.0f, 1.0f); }
// Returns its health as a share (0..1) of `max`; 1 when `max` is not over 0.
f32 hp_of(const fopAc_ac_c* a, f32 max) {
  return max > 0.0f
             ? clamp01(static_cast<f32>(std::max<int>(0, a->health)) / max)
             : 1.0f;
}
// Returns whether Link stays in `room`; any room counts when it is negative.
bool stay_room_is(int room) {
  return room < 0 || dComIfGp_roomControl_getStayNo() == room;
}
const fopAc_ac_c* player() { return daPy_getPlayerActorClass(); }

// The fights above, in their rank order (charm_boss_rank).
constexpr s16 kBosses[] = {
    fpcNm_B_BQ_e, fpcNm_E_FM_e,  fpcNm_B_OB_e,   fpcNm_B_DS_e,  fpcNm_B_YO_e,
    fpcNm_B_GM_e, fpcNm_B_DR_e,  fpcNm_B_ZANT_e, fpcNm_B_GND_e, fpcNm_B_MGN_e,
    fpcNm_E_MK_e, fpcNm_E_GOB_e, fpcNm_E_DT_e,   fpcNm_E_VT_e,  fpcNm_E_TH_e,
    fpcNm_B_TN_e, fpcNm_B_GG_e,  fpcNm_E_PZ_e,   fpcNm_E_RDB_e, fpcNm_E_YMB_e,
};
}  // namespace

int charm_boss_rank(s16 name) {
  for (int i = 0; i < static_cast<int>(sizeof(kBosses) / sizeof(kBosses[0]));
       ++i) {
    if (kBosses[i] == name) {
      return i;
    }
  }
  return -1;
}

// false: not a fighting boss actor (another profile, or a boss profile's helper
// copy)
bool charm_boss_info(fopAc_ac_c* a, CharmBoss* o) {
  *o = CharmBoss();
  const s16 name = fopAcM_GetName(a);
  o->arena = stay_room_is(fopAcM_GetRoomNo(a));
  const fopAc_ac_c* pl = player();
  switch (name) {
    case fpcNm_B_BQ_e: {
      b_bq_class* b = static_cast<b_bq_class*>(a);
      f32 units;
      int dead = 0;
      if (b->mAction == 4) {  // ACTION_END
        units = 4.0f;
      } else if (b->mAction == 0) {
        // ACTION_STAY: the tentacles' phase (each b_bh: health 1, a bomb takes
        // it)
        for (fpc_ProcID id : b->mTentacleIDs) {
          const fopAc_ac_c* t = fopAcM_SearchByID(id);
          if (t == nullptr || t->health <= 0) {
            ++dead;
          }
        }
        units = static_cast<f32>(dead);
      } else {
        // a stun round in progress (ACTION_DAMAGE, mMode < 20): its 50 health
        // going
        f32 round = 0.0f;
        if (b->mAction == 3 && b->mMode < 20) {
          round = static_cast<f32>(50 - std::max<int>(0, a->health)) / 50.0f;
        }
        // d_a_b_bq.cpp:473,646-654: a 4-hit combo with health > 0 increments
        // mDamageBackCount to 3 without entering ACTION_END; cap completed
        // rounds at 1 while alive so the extra round does not clamp to 0.00
        const int done = std::clamp<int>(b->mDamageBackCount - 1, 0, 1);
        units = 2.0f + std::clamp(static_cast<f32>(done) + round, 0.0f, 2.0f);
      }
      o->fill = 1.0f - units / 4.0f;
      o->begun = b->mDemoMode == 0;
      o->beaten = b->mAction == 4;
      std::snprintf(o->src, sizeof(o->src),
                    "act %d tentacles dead %d back %d mode %d hp %d",
                    static_cast<int>(b->mAction), dead,
                    static_cast<int>(b->mDamageBackCount),
                    static_cast<int>(b->mMode), static_cast<int>(a->health));
      return true;
    }
    case fpcNm_E_FM_e: {
      e_fm_class* b = static_cast<e_fm_class*>(a);
      // ACTION_DOWN / A_DOWN: health 50 per down
      const bool down = b->mAction == 9 || b->mAction == 10;
      const f32 p =
          down ? (static_cast<f32>(b->mDownCnt - 1) +
                  static_cast<f32>(50 - std::max<int>(0, a->health)) / 50.0f) /
                     3.0f
               : static_cast<f32>(std::min<int>(b->mDownCnt, 3)) / 3.0f;
      o->fill = 1.0f - clamp01(p);
      o->begun = b->mAction != 11;
      o->beaten = b->mAction == 12;
      std::snprintf(o->src, sizeof(o->src), "act %d downs %d hp %d",
                    static_cast<int>(b->mAction), static_cast<int>(b->mDownCnt),
                    static_cast<int>(a->health));
      return true;
    }
    case fpcNm_B_OB_e: {
      b_ob_class* b = static_cast<b_ob_class*>(a);
      f32 p;
      if (b->mAction < 100) {
        // the core (health 30)
        p = 0.5f * static_cast<f32>(30 - std::max<int>(0, a->health)) / 30.0f;
      } else {
        const f32 hits = b->mHangHitCount < 4
                             ? static_cast<f32>(b->mHangHitCount) / 4.0f
                             : 0.0f;
        p = 0.5f +
            0.5f *
                std::min(static_cast<f32>(b->mHangFinishCount) + hits, 3.0f) /
                3.0f;
      }
      o->fill = 1.0f - clamp01(p);
      o->begun = b->mAction != 0 && b->mDemoAction == 0;
      o->beaten = b->mAction == 102;
      std::snprintf(o->src, sizeof(o->src),
                    "act %d hp %d hang hits %d finishes %d",
                    static_cast<int>(b->mAction), static_cast<int>(a->health),
                    static_cast<int>(b->mHangHitCount),
                    static_cast<int>(b->mHangFinishCount));
      return true;
    }
    case fpcNm_B_DS_e: {
      daB_DS_c* b = static_cast<daB_DS_c*>(a);
      if (b->arg0 == 0) {
        o->fill = 1.0f - 0.5f *
                             std::min(static_cast<f32>(b->mBackboneLevel +
                                                       (b->mDead ? 1 : 0)),
                                      3.0f) /
                             3.0f;
        o->begun = b->mAction != 1;  // ACT_OPENING_DEMO
      } else if (b->arg0 == 2) {
        const f32 mx =
            a->field_0x560 > 1 ? static_cast<f32>(a->field_0x560) : 1080.0f;
        o->fill = 0.5f - 0.5f * clamp01((mx - static_cast<f32>(std::max<int>(
                                                  1, a->health))) /
                                        (mx - 1.0f));
        o->begun = b->mAction != 0;   // ACT_B2_OPENING_DEMO
        o->beaten = b->mAction == 5;  // ACT_B2_DEAD
      } else {
        return false;
      }
      std::snprintf(
          o->src, sizeof(o->src), "type %d act %d spine %d dead %d hp %d/%d",
          static_cast<int>(b->arg0), b->mAction,
          static_cast<int>(b->mBackboneLevel), static_cast<int>(b->mDead),
          static_cast<int>(a->health), static_cast<int>(a->field_0x560));
      return true;
    }
    case fpcNm_B_YO_e: {
      daB_YO_c* b = static_cast<daB_YO_c*>(a);
      o->fill =
          1.0f -
          clamp01(
              (static_cast<f32>(std::min<int>(b->mModelNo, 7)) / 7.0f +
               static_cast<f32>(std::min<int>(b->mLastPhaseDamage, 3)) / 3.0f) *
              0.5f);
      o->begun = b->mAction != 0;
      o->beaten = b->mAction == 9;
      o->arena = b->mRoomType == 1;
      std::snprintf(o->src, sizeof(o->src),
                    "act %d ball hits %d last hits %d room %d", b->mAction,
                    static_cast<int>(b->mModelNo),
                    static_cast<int>(b->mLastPhaseDamage),
                    static_cast<int>(b->mRoomType));
      return true;
    }
    case fpcNm_B_GM_e: {
      b_gm_class* b = static_cast<b_gm_class*>(a);
      const bool eye = b->mDemoMode >= 40;
      o->fill =
          1.0f -
          clamp01(static_cast<f32>(std::min<int>(b->mHitCount, 3)) / 4.0f +
                  (eye ? 0.25f : 0.0f));
      o->begun = a->field_0x566 != 0;
      o->beaten = eye;
      std::snprintf(o->src, sizeof(o->src), "punches %d demo %d on %d",
                    static_cast<int>(b->mHitCount),
                    static_cast<int>(b->mDemoMode),
                    static_cast<int>(a->field_0x566));
      return true;
    }
    case fpcNm_B_DR_e: {
      daB_DR_c* b = static_cast<daB_DR_c*>(a);
      const f32 p =
          b->field_0x7d1 != 2
              ? 0.5f * std::min(static_cast<f32>(b->mBreakPartsNo), 2.0f) / 2.0f
              : 0.5f + 0.5f *
                           static_cast<f32>(24 - std::max<int>(0, a->health)) /
                           24.0f;
      o->fill = 1.0f - clamp01(p);
      o->begun = b->arg0 != 0xFF;
      o->beaten = b->field_0x7d1 == 2 && a->health <= 0;
      std::snprintf(o->src, sizeof(o->src), "phase %d pulls %d hp %d arg0 %d",
                    static_cast<int>(b->field_0x7d1),
                    static_cast<int>(b->mBreakPartsNo),
                    static_cast<int>(a->health), static_cast<int>(b->arg0));
      return true;
    }
    case fpcNm_B_ZANT_e: {
      daB_ZANT_c* b = static_cast<daB_ZANT_c*>(a);
      // b_zant.cpp:177 warp_next_room
      static const int kRoom[7] = {50, 53, 54, 55, 56, 57, 60};
      const int ph = std::min<int>(b->mFightPhase, 6);
      f32 pf;  // this room's part left
      if (ph == 6) {
        pf = std::min(static_cast<f32>(std::max<int>(0, a->health)),
                      static_cast<f32>(3 - b->mFightCycle) * 200.0f) /
             600.0f;
      } else {
        pf = b->mAction == 23
                 ? 0.0f
                 : std::min(
                       static_cast<f32>(std::max<int>(0, a->health)) / 280.0f,
                       static_cast<f32>(2 - b->mFightCycle) / 2.0f);
      }
      o->fill = ph == 0
                    ? 1.0f
                    : clamp01((static_cast<f32>(6 - ph) + clamp01(pf)) / 6.0f);
      o->begun = ph != 0 && b->mAction != 4 && b->mAction != 18 &&
                 b->mAction != 22 && b->mAction != 23;
      o->beaten = b->mAction == 22;
      o->arena = dComIfGp_roomControl_getStayNo() == kRoom[ph];
      std::snprintf(o->src, sizeof(o->src), "phase %d cycle %d act %d hp %d",
                    ph, static_cast<int>(b->mFightCycle), b->mAction,
                    static_cast<int>(a->health));
      return true;
    }
    case fpcNm_B_GND_e: {
      b_gnd_class* b = static_cast<b_gnd_class*>(a);
      f32 fill;
      if (b->mDrawHorse != 0) {
        fill = 0.5f + 0.5f * hp_of(a, a->field_0x560 > 0
                                          ? static_cast<f32>(a->field_0x560)
                                          : 24.0f);
      } else {
        int downs = b->field_0x1e0c;
        // (a down this frame: health already 100)
        if (b->mActionMode == 21 && b->mMoveMode == 0 && downs < 3) {
          ++downs;
        }
        f32 sw;
        if (b->mActionMode == 22) {
          sw = 0.0f;
        } else if (downs >= 3) {
          sw = b->mActionMode == 21 ? 0.0f : hp_of(a, 300.0f);
        } else {
          sw = (static_cast<f32>(2 - downs) + hp_of(a, 100.0f)) / 3.0f;
        }
        fill = 0.5f * sw;
      }
      o->fill = clamp01(fill);
      o->begun = b->mDemoCamMode == 0 || b->mDemoCamMode == 50;
      o->beaten = b->mActionMode == 22;
      std::snprintf(o->src, sizeof(o->src), "horse %d act %d downs %d hp %d",
                    static_cast<int>(b->mDrawHorse != 0),
                    static_cast<int>(b->mActionMode),
                    static_cast<int>(b->field_0x1e0c),
                    static_cast<int>(a->health));
      return true;
    }
    case fpcNm_B_MGN_e: {
      daB_MGN_c* b = static_cast<daB_MGN_c*>(a);
      o->fill = std::min(
          hp_of(a,
                a->field_0x560 > 0 ? static_cast<f32>(a->field_0x560) : 700.0f),
          static_cast<f32>(6 - std::min<int>(b->field_0xaff, 6)) / 6.0f);
      o->begun = b->mActionMode != 0;
      o->beaten = b->mActionMode == 9;
      std::snprintf(
          o->src, sizeof(o->src), "act %d stage %d hp %d/%d",
          static_cast<int>(b->mActionMode), static_cast<int>(b->field_0xaff),
          static_cast<int>(a->health), static_cast<int>(a->field_0x560));
      return true;
    }
    case fpcNm_E_MK_e: {
      // (its actor is its first member)
      e_mk_class* b = reinterpret_cast<e_mk_class*>(a);
      // ACT_R04_DEMO: the scripted copy in room 4, no fight
      if (b->action == 35) {
        return false;
      }
      o->fill = hp_of(
          a, a->field_0x560 > 0 ? static_cast<f32>(a->field_0x560) : 200.0f);
      o->begun = b->action < 20 && b->demoMode != 1;
      o->beaten = b->action == 30;
      std::snprintf(o->src, sizeof(o->src), "act %d demo %d hp %d/%d",
                    static_cast<int>(b->action), static_cast<int>(b->demoMode),
                    static_cast<int>(a->health),
                    static_cast<int>(a->field_0x560));
      return true;
    }
    case fpcNm_E_GOB_e: {
      e_gob_class* b = static_cast<e_gob_class*>(a);
      o->fill =
          1.0f - static_cast<f32>(std::clamp<int>(b->field_0x6d8, 0, 3)) / 3.0f;
      o->begun = b->mAction >= 2 && b->mAction <= 9;
      o->beaten = b->mAction == 10;
      // (e_gob.cpp:1387: off the arena below 100)
      o->arena = pl != nullptr && pl->current.pos.y >= 100.0f;
      std::snprintf(o->src, sizeof(o->src), "act %d falls %d",
                    static_cast<int>(b->mAction),
                    static_cast<int>(b->field_0x6d8));
      return true;
    }
    case fpcNm_E_DT_e: {
      daE_DT_c* b = static_cast<daE_DT_c*>(a);
      o->fill = std::min(
          hp_of(a,
                a->field_0x560 > 0 ? static_cast<f32>(a->field_0x560) : 400.0f),
          static_cast<f32>(3 - std::min<int>(b->mHitCounter, 3)) / 3.0f);
      o->begun = b->mAction != 10;
      o->beaten = b->mAction == 9 || b->mDead != 0;
      // (e_dt.cpp:2530)
      o->arena = pl != nullptr && pl->current.pos.y >= -800.0f &&
                 pl->current.pos.z <= 3000.0f;
      std::snprintf(o->src, sizeof(o->src), "act %d strong hits %d hp %d/%d",
                    b->mAction, static_cast<int>(b->mHitCounter),
                    static_cast<int>(a->health),
                    static_cast<int>(a->field_0x560));
      return true;
    }
    case fpcNm_E_VT_e: {
      daE_VA_c* b = static_cast<daE_VA_c*>(a);
      o->fill = b->mAction == 20
                    ? 0.0f
                    : 1.0f - clamp01(std::max(
                                 static_cast<f32>(b->field_0x1364) / 800.0f,
                                 static_cast<f32>(b->field_0x1384) / 6.0f));
      o->begun = b->mAction >= 2;
      o->beaten = b->mAction == 20;
      std::snprintf(o->src, sizeof(o->src), "act %d damage %d strong %d",
                    b->mAction, b->field_0x1364,
                    static_cast<int>(b->field_0x1384));
      return true;
    }
    case fpcNm_E_TH_e: {
      e_th_class* b = static_cast<e_th_class*>(a);
      o->fill = hp_of(
          a, a->field_0x560 > 0 ? static_cast<f32>(a->field_0x560) : 300.0f);
      o->begun = b->mAction != 22 && b->mDemoCamMode == 0;
      o->beaten = b->mAction == 25;
      std::snprintf(o->src, sizeof(o->src), "act %d hp %d/%d",
                    static_cast<int>(b->mAction), static_cast<int>(a->health),
                    static_cast<int>(a->field_0x560));
      return true;
    }
    case fpcNm_B_TN_e: {
      daB_TN_c* b = static_cast<daB_TN_c*>(a);
      if (b->mActionMode1 < 8) {
        o->fill =
            1.0f -
            0.5f * std::min(static_cast<f32>(b->mNextBreakPart), 12.0f) / 12.0f;
      } else {
        const f32 need =
            b->field_0x700 > 0 ? static_cast<f32>(b->field_0x700) : 360.0f;
        o->fill =
            0.5f * (1.0f - clamp01(static_cast<f32>(b->field_0x6fc) / need));
      }
      // d_a_b_tn.cpp:5139-5152,4467-4472,2034-2039: mType == 0 enters ACT_WAITH
      // (2) after its opening demo; mType == 1 (Hyrule Castle D_MN09 / Cave of
      // Ordeals) spawns dormant in ACT_WAITH until Link closes within 1500 ->
      // ACT_CHASEH (3)
      o->begun = b->mActionMode1 >= (b->mType == 1 ? 3 : 2);
      o->beaten = b->mActionMode1 == 0xE;
      std::snprintf(o->src, sizeof(o->src),
                    "type %d act %d armour %d damage %d/%d",
                    static_cast<int>(b->mType), b->mActionMode1,
                    b->mNextBreakPart, b->field_0x6fc, b->field_0x700);
      return true;
    }
    case fpcNm_B_GG_e: {
      daB_GG_c* b = static_cast<daB_GG_c*>(a);
      o->fill = a->field_0x560 > 0 ? hp_of(a, static_cast<f32>(a->field_0x560))
                                   : 1.0f;
      o->begun =
          !(b->mAction == 3 && b->mSubAction == 0) && a->field_0x560 != 0;
      o->beaten = b->mAction == 1 && b->mSubAction == 4;
      std::snprintf(
          o->src, sizeof(o->src), "act %d sub %d hp %d/%d",
          static_cast<int>(b->mAction), static_cast<int>(b->mSubAction),
          static_cast<int>(a->health), static_cast<int>(a->field_0x560));
      return true;
    }
    case fpcNm_E_PZ_e: {
      daE_PZ_c* b = static_cast<daE_PZ_c*>(a);
      if (b->arg0 > 1) {
        return false;  // portals, warp points, shots
      }
      o->fill = hp_of(
          a, a->field_0x560 > 0 ? static_cast<f32>(a->field_0x560) : 540.0f);
      o->begun = b->mActionMode != 1;
      o->beaten = b->mActionMode == 5;
      std::snprintf(o->src, sizeof(o->src), "act %d hp %d/%d", b->mActionMode,
                    static_cast<int>(a->health),
                    static_cast<int>(a->field_0x560));
      return true;
    }
    case fpcNm_E_RDB_e: {
      // (its actor is its first member)
      e_rdb_class* b = reinterpret_cast<e_rdb_class*>(a);
      const bool castle =
          std::strcmp(dComIfGp_getStartStageName(), "D_MN09") == 0;
      o->fill = std::min(
          hp_of(a, a->field_0x560 > 0 ? static_cast<f32>(a->field_0x560)
                                      : (castle ? 900.0f : 600.0f)),
          1.0f - clamp01(static_cast<f32>(b->field_0xfcc) /
                         (castle ? 7.0f : 5.0f)));
      o->begun = b->mAction != 0;
      o->beaten = b->mAction == 7;
      std::snprintf(
          o->src, sizeof(o->src), "act %d knockdowns %d hp %d/%d",
          static_cast<int>(b->mAction), static_cast<int>(b->field_0xfcc),
          static_cast<int>(a->health), static_cast<int>(a->field_0x560));
      return true;
    }
    case fpcNm_E_YMB_e: {
      daE_YMB_c* b = static_cast<daE_YMB_c*>(a);
      const f32 bites =
          b->mAction == 7 && b->mMode == 1
              ? static_cast<f32>(std::min(b->field_0x6f0, 5)) / 5.0f
              : 0.0f;
      o->fill =
          b->mAction == 9
              ? 0.0f
              : 1.0f - clamp01((static_cast<f32>(std::min(b->field_0x6ec, 3)) +
                                bites) /
                               4.0f);
      o->begun = b->mAction != 10 && b->mAction != 11 && b->mAction != 12;
      o->beaten = b->mAction == 9;
      // (e_ymb.cpp:487)
      o->arena =
          pl != nullptr && b->field_0x69c.absXZ(pl->current.pos) < 3000.0f;
      std::snprintf(o->src, sizeof(o->src), "act %d rounds %d bites %d",
                    b->mAction, b->field_0x6ec, b->field_0x6f0);
      return true;
    }
    default: return false;
  }
}

// lab ZM_DEV_CHARMPOKE (tp_charm.cpp): one more step of a fight's own TP
// counter (to watch the bar follow it without playing the fight): Diababa a
// tentacle's health to 0, then her stun count; Dangoro one more lava fall
void charm_boss_poke(fopAc_ac_c* a) {
  switch (fopAcM_GetName(a)) {
    case fpcNm_B_BQ_e: {
      b_bq_class* b = static_cast<b_bq_class*>(a);
      for (fpc_ProcID id : b->mTentacleIDs) {
        if (fopAc_ac_c* t = fopAcM_SearchByID(id);
            t != nullptr && t->health > 0) {
          t->health = 0;
          dev("lab: Diababa tentacle {} health 0", static_cast<int>(id));
          return;
        }
      }
      dev("lab: Diababa: no live tentacle");
      return;
    }
    case fpcNm_E_GOB_e: {
      e_gob_class* b = static_cast<e_gob_class*>(a);
      ++b->field_0x6d8;
      dev("lab: Dangoro falls {}", static_cast<int>(b->field_0x6d8));
      return;
    }
    default:
      a->health = static_cast<s16>(std::max<int>(0, a->health - 100));
      dev("lab: boss health {}", static_cast<int>(a->health));
      return;
  }
}

}  // namespace zm

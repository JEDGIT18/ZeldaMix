// Horseback story parts as WW Link (EPONA2, 2026-11-21): lab-only helpers on
// TP's side (TP's actors). All off by default; each one only shortens a part
// that needs a player's skill - TP's own end events and story bits still run.
//
//   ZM_DEV_GOATSIN=s   goat herding (F_SP00 layer 4 / 5): s seconds after Link
//                      is on Epona in the herding, the goats still out run into
//                      the barn on their own, one every half second: TP's own
//                      daCow_c::action_enter (they count themselves in with
//                      TP's setEnterCount, GOAT IN!, and the last one ends TP's
//                      herding: Fado's cutEndBullRunning). Herding a few goats
//                      by hand first is the real game.
//   ZM_DEV_TMPBITS=n,n TP's temporary event flags n on (daNpcT_onTmpBit
//                      numbers, decimal), once, on Link's first frame: what the
//                      story's own events set before a part starts (175 = day-1
//                      herding started by Fado's talk).
//   ZM_DEV_GANONHP=n   Ganondorf's horseback phase (D_MN09B): his health set to
//                      n once (TP: 100) while Link rides - fewer stunned sword
//                      hits before TP's own end of the chase (ACTION_HEND). The
//                      hits themselves stay real.
//   ZM_DEV_KBCHASE=n   the Bulblin chase (F_SP102 layer 0): King Bulblin needs
//                      n more hits (TP: 8, e_rd lap_num) - the rest of TP's
//                      chase (his faint, KIBA_END, the jump onto the bridge,
//                      joust 1) as TP's.
//   ZM_DEV_COACHSAFE=1 Telma's escort (F_SP121): the wagon's fire damage kept
//                      under half its durability (TP: full = game over) - the
//                      fire, its HUD and Midna's hint stay; putting it out is
//                      still the boomerang's job.
//   ZM_DEV_COACHGO=1   Telma's escort: the wagon waiting at a path point on a
//                      dungeon switch (TP: cleared by beating the riders there)
//                      for 4 s gets that switch set - the fights skipped, the
//                      wagon's own path and end TP's.
//   ZM_DEV_KBEND=s     the Bulblin camp (F_SP118 room 1): s seconds into King
//                      Bulblin's fight on foot (after TP's intro, where his
//                      boar rides Link down and is left lying), TP's own defeat
//                      of him runs (e_rdb mAction 7 mode 0: what his 4th down
//                      does) - TP's end events (demo 60-64) then get the boar
//                      up (ACT_WAIT: "Get on" from its side) and King Bulblin
//                      waits for it to break the gate (demo 80 -> room 3, Link
//                      on the boar).
//   ZM_DEV_KB2END=s    joust 2 (F_SP121 layer 3, King Bulblin on the Great
//                      Bridge of Hylia, e_rd ACTOR_SET_IKKI2): s seconds of
//                      Link riding Epona there with no event on, King Bulblin
//                      gets TP's own end of it (e_rd: his 3rd arrow / bomb hit
//                      -> ACTION_IKKI2_END mode 0) - TP's ikki2_end then orders
//                      the boar's demo 90: his fall off the bridge, the key
//                      flying to Link and his catch on Epona (TP demo 59,
//                      PROC_HORSE_GET_KEY), the item get, the escort's next
//                      part.
//   pad script "t=T auto joust MSms" (devpad.cpp): a reactive pilot for King
//                      Bulblin's jousts - pulls Epona aside as his boar comes
//                      (TP's Dodge), presses B as he passes beside her (TP's
//                      Cut). Only the pad: TP's rules decide.

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "mod.hpp"

#include "d/d_com_inf_game.h"
#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_cow.h"
#include "d/actor/d_a_e_wb.h"
#include "d/actor/d_a_e_rdb.h"
#include "d/actor/d_a_e_rd.h"
#include "d/actor/d_a_horse.h"
#include "d/actor/d_a_npc_coach.h"
#include "d/actor/d_a_b_gnd.h"
#include "d/actor/d_a_hozelda.h"
#include "d/d_attention.h"
#include "d/d_meter2_info.h"
#include "d/actor/d_a_npc.h"
#include "f_op/f_op_actor_iter.h"
#include "f_op/f_op_actor_mng.h"
#include "ww/tp_hooks.hpp"

namespace ww {

namespace {
// TP's barn mouth (d_a_cow.cpp pen_pos / pen_dir: the goats run in along
// pen_dir)
constexpr cXyz kPenPos(-10200.0f, 15000.0f, -20246.0f);
constexpr s16 kPenDir = -0x4000;

// a goat inside the barn already (d_a_cow.cpp checkCowInOwn: over 250 in along
// pen_dir)
bool goat_in_barn(const daCow_c* c) {
  const cXyz d = c->current.pos - kPenPos;
  const f32 in = d.x * cM_ssin(kPenDir) + d.z * cM_scos(kPenDir);
  return in > 200.0f;
}

// The find_* functions below are fopAcIt_Executor callbacks: each leaves the
// actor it looks for in the s_* variable above it (null: none found).
daCow_c* s_next = nullptr;  // a goat still out of the barn
// Stops at the first goat neither in the barn nor running in already.
int find_goat_out(void* p, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  if (fopAcM_GetName(ac) != fpcNm_COW_e) {
    return 0;
  }
  daCow_c* c = static_cast<daCow_c*>(ac);
  if (goat_in_barn(c) || c->checkProcess(&daCow_c::action_enter)) {
    return 0;
  }
  s_next = c;
  return 1;
}
}  // namespace

namespace {
fopAc_ac_c* s_king = nullptr;  // King Bulblin's boar (an e_wb leader)
int find_king(void* p, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  if (fopAcM_GetName(ac) != fpcNm_E_WB_e ||
      reinterpret_cast<e_wb_class*>(ac)->leader == 0) {
    return 0;
  }
  s_king = ac;
  return 1;
}
}  // namespace

namespace {
fopAc_ac_c* s_kb_foot = nullptr;  // King Bulblin on foot (e_rdb)
int find_kb_foot(void* p, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  if (fopAcM_GetName(ac) != fpcNm_E_RDB_e) {
    return 0;
  }
  s_kb_foot = ac;
  return 1;
}
fopAc_ac_c* s_kb2 = nullptr;  // King Bulblin of joust 2 (e_rd, IKKI2)
int find_kb2(void* p, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  if (fopAcM_GetName(ac) != fpcNm_E_RD_e ||
      reinterpret_cast<e_rd_class*>(ac)->actor_set != 3 /* ACTOR_SET_IKKI2 */) {
    return 0;
  }
  s_kb2 = ac;
  return 1;
}
fopAc_ac_c* s_boar = nullptr;  // the first boar (e_wb) in the actor list
int find_boar(void* p, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  if (fopAcM_GetName(ac) != fpcNm_E_WB_e) {
    return 0;
  }
  s_boar = ac;
  return 1;
}
}  // namespace

namespace {
fopAc_ac_c* s_coach = nullptr;  // Telma's wagon
int find_coach(void* p, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  if (fopAcM_GetName(ac) != fpcNm_NPC_COACH_e) {
    return 0;
  }
  s_coach = ac;
  return 1;
}
// The Bulblin rider or boar (e_rd / e_wb) nearest to `center` (a cXyz*), and
// its distance; s_foe must be null before the walk.
fopAc_ac_c* s_foe = nullptr;
f32 s_foe_d = 0.0f;
int find_foe(void* p, void* center) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  const s16 n = fopAcM_GetName(ac);
  if (n != fpcNm_E_RD_e && n != fpcNm_E_WB_e) {
    return 0;
  }
  const f32 d = ac->current.pos.abs(*static_cast<cXyz*>(center));
  if (s_foe == nullptr || d < s_foe_d) {
    s_foe = ac;
    s_foe_d = d;
  }
  return 0;
}
fopAc_ac_c* s_ganon = nullptr;  // Ganondorf (B_GND)
int find_ganon(void* p, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
  if (fopAcM_GetName(ac) != fpcNm_B_GND_e) {
    return 0;
  }
  s_ganon = ac;
  return 1;
}
}  // namespace

// every frame (ww_horse.inc zm_horse_lab)
void zm_hstory_tp_lab(::daAlink_c* a) {
  static const int kGanonHp = [] {
    const char* v = std::getenv("ZM_DEV_GANONHP");
    return v ? std::atoi(v) : -1;
  }();
  if (static bool s_hp_done = false;
      kGanonHp > 0 && !s_hp_done && a != nullptr && a->checkHorseRide() &&
      std::strcmp(dComIfGp_getStartStageName(), "D_MN09B") == 0) {
    s_ganon = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_ganon), nullptr);
    if (s_ganon != nullptr && s_ganon->health > kGanonHp) {
      s_ganon->health = static_cast<s16>(kGanonHp);
      s_hp_done = true;
      ::zm::dev("lab GANONHP: Ganondorf's health {} (TP 24 on the horse)",
                kGanonHp);
    }
  }
  static const int kKbChase = [] {
    const char* v = std::getenv("ZM_DEV_KBCHASE");
    return v ? std::atoi(v) : -1;
  }();
  if (static bool s_kb_done = false;
      kKbChase > 0 && !s_kb_done && a != nullptr &&
      std::strcmp(dComIfGp_getStartStageName(), "F_SP102") == 0) {
    s_king = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_king), nullptr);
    if (s_king != nullptr && reinterpret_cast<e_wb_class*>(s_king)->leader ==
                                 1 /* LEADER_B_WAIT: the chase */) {
      reinterpret_cast<e_wb_class*>(s_king)->lap_num =
          static_cast<s8>(8 - kKbChase);
      s_kb_done = true;
      ::zm::dev("lab KBCHASE: King Bulblin needs {} more hits (TP 8)",
                kKbChase);
    }
  }
  static const bool kDevCoachSafeOn =
      std::getenv("ZM_DEV_COACHSAFE") != nullptr;
  if (kDevCoachSafeOn &&
      std::strcmp(dComIfGp_getStartStageName(), "F_SP121") == 0) {
    s_coach = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_coach), nullptr);
    if (daNpcCoach_c* c = static_cast<daNpcCoach_c*>(s_coach)) {
      const int half = c->attr().damage_durability / 2;
      if (c->mTotalDmgRecv > half) {
        c->mTotalDmgRecv = half;
      }
    }
  }
  static const bool kDevCoachGoOn = std::getenv("ZM_DEV_COACHGO") != nullptr;
  if (kDevCoachGoOn &&
      std::strcmp(dComIfGp_getStartStageName(), "F_SP121") == 0) {
    s_coach = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_coach), nullptr);
    static int s_still = 0;
    if (daNpcCoach_c* c = static_cast<daNpcCoach_c*>(s_coach);
        c != nullptr && c->mChPath.isPath()) {
      // (not at its start, where it waits for Link on Epona by it: only once it
      // has driven 3000 from there)
      static cXyz s_from = c->current.pos;
      const bool away = c->current.pos.absXZ(s_from) > 3000.0f;
      s_still = away && c->speedF < 1.0f && !dComIfGp_event_runCheck()
                    ? s_still + 1
                    : 0;
      if (s_still > 120 && c->mChPath.getArg2() == 0 &&
          !dComIfGs_isSaveDunSwitch(c->mChPath.getArg3())) {
        dComIfGs_onSaveDunSwitch(c->mChPath.getArg3());
        ::zm::dev(
            "lab COACHGO: wagon waited at its path point on switch {:#x}: set",
            static_cast<int>(c->mChPath.getArg3()));
        s_still = 0;
      }
    }
  }
  // (dev ZM_DEV_HSTORYDBG=1: the story traces below that walk the actor list
  // every frame; off by default)
  static const bool kDevHstoryDbgOn =
      std::getenv("ZM_DEV_HSTORYDBG") != nullptr;
  // (dev: the wagon's fire / damage as it changes)
  if (static int s_dmg = -1;
      kDevHstoryDbgOn &&
      std::strcmp(dComIfGp_getStartStageName(), "F_SP121") == 0) {
    s_coach = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_coach), nullptr);
    if (daNpcCoach_c* c = static_cast<daNpcCoach_c*>(s_coach);
        c != nullptr && (c->mTotalDmgRecv / 10) != s_dmg) {
      s_dmg = c->mTotalDmgRecv / 10;
      ::zm::dev(
          "story: wagon damage {} / {} (fire arrows stuck {}), at ({:.0f}, {:.0f})",
          c->mTotalDmgRecv, c->attr().damage_durability, c->field_0x24c0,
          c->current.pos.x, c->current.pos.z);
    }
  }
  // (lab ZM_DEV_GANONSLOW=v: Ganondorf's charge at Epona (ACTION_HRUN_P 4)
  // capped at speed v - time for Zelda's draw and aim; her shot, his stun and
  // the sword hits stay TP's)
  static const f32 kGanonSlow = [] {
    const char* v = std::getenv("ZM_DEV_GANONSLOW");
    return v ? static_cast<f32>(std::atof(v)) : -1.0f;
  }();
  if (kGanonSlow > 0.0f &&
      std::strcmp(dComIfGp_getStartStageName(), "D_MN09B") == 0) {
    s_ganon = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_ganon), nullptr);
    if (s_ganon != nullptr &&
        reinterpret_cast<b_gnd_class*>(s_ganon)->mActionMode == 4 &&
        s_ganon->speedF > kGanonSlow) {
      s_ganon->speedF = kGanonSlow;
    }
  }
  // (lab ZM_DEV_GANONSTUN=1: the moment Zelda takes aim at a locked Ganondorf
  // on Epona (TP's own condition: her bow mode on), he is put in TP's
  // light-arrow-hit reaction (h_damage_check, dCcD_MTRL_LIGHT: ACTION_HRUN_A
  // move 7) - her draw / hold time skipped (a pad pilot rides into his charge
  // before her arrow leaves); the stun, the sword hits, his fall and the end
  // stay TP's)
  static const bool kDevGanonStunOn =
      std::getenv("ZM_DEV_GANONSTUN") != nullptr;
  if (kDevGanonStunOn &&
      std::strcmp(dComIfGp_getStartStageName(), "D_MN09B") == 0) {
    s_ganon = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_ganon), nullptr);
    daHorse_c* hz = dComIfGp_getHorseActor();
    daHoZelda_c* z = hz != nullptr ? hz->getZeldaActor() : nullptr;
    static bool s_was_bow = false;
    const bool bow = z != nullptr && z->checkBowMode();
    if (s_ganon != nullptr && bow && !s_was_bow) {
      b_gnd_class* g = reinterpret_cast<b_gnd_class*>(s_ganon);
      if (g->mActionMode == 4 && !g->checkPiyo()) {
        g->mActionMode = 3;
        g->mMoveMode = 7;
        ::zm::dev(
            "lab GANONSTUN: Zelda took aim: Ganondorf in TP's light-arrow hit (HRUN_A move 7)");
      }
    }
    s_was_bow = bow;
  }
  // (dev: Ganondorf's health as it changes - TP's hits on him)
  if (static int s_hp = -999;
      kDevHstoryDbgOn &&
      std::strcmp(dComIfGp_getStartStageName(), "D_MN09B") == 0) {
    s_ganon = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_ganon), nullptr);
    if (s_ganon != nullptr && s_ganon->health != s_hp) {
      ::zm::dev("story: Ganondorf health {} -> {}", s_hp,
                static_cast<int>(s_ganon->health));
      s_hp = s_ganon->health;
    }
    // (dev: his action / move modes and Zelda's bow on Epona, as they change)
    if (s_ganon != nullptr) {
      b_gnd_class* g = reinterpret_cast<b_gnd_class*>(s_ganon);
      daHorse_c* hz = dComIfGp_getHorseActor();
      daHoZelda_c* z = hz != nullptr ? hz->getZeldaActor() : nullptr;
      static int s_am = -1, s_mm = -1, s_bow = -1, s_lock = -1;
      const int bow = z != nullptr ? z->checkBowMode() : -1;
      const int lock = dComIfGp_getAttention()->LockonTruth() ? 1 : 0;
      if (g->mActionMode != s_am || g->mMoveMode != s_mm || bow != s_bow ||
          lock != s_lock) {
        ::zm::dev(
            "story: Ganondorf action {} move {} stunned {} | Zelda bow {} | lock {}",
            static_cast<int>(g->mActionMode), static_cast<int>(g->mMoveMode),
            g->checkPiyo() ? 1 : 0, bow, lock);
        s_am = g->mActionMode;
        s_mm = g->mMoveMode;
        s_bow = bow;
        s_lock = lock;
      }
    }
  }
  if (static bool s_tmp_done = false; !s_tmp_done && a != nullptr) {
    s_tmp_done = true;
    if (const char* v = std::getenv("ZM_DEV_TMPBITS")) {
      for (const char* p = v; p && *p;) {
        daNpcT_onTmpBit(static_cast<u32>(std::strtoul(p, nullptr, 10)));
        p = std::strchr(p, ',');
        if (p) {
          ++p;
        }
      }
      ::zm::dev("lab: TP temporary event flags {} on", v);
    }
  }
  // (lab ZM_DEV_SWITCH=room,hex: one stage switch on, once - what a story event
  // before a part sets, e.g. Kakariko room 0 switch 0x21 for the Epona rodeo
  // tag (TagEv type 5, its swbit2))
  if (static bool s_sw_done = false; !s_sw_done && a != nullptr) {
    s_sw_done = true;
    int room = 0;
    unsigned sw = 0;
    if (const char* v = std::getenv("ZM_DEV_SWITCH");
        v && std::sscanf(v, "%d,%x", &room, &sw) == 2) {
      dComIfGs_onSwitch(static_cast<int>(sw), room);
      ::zm::dev("lab: switch {:#x} room {} on", sw, room);
    }
    // (lab ZM_DEV_EVOFF=hex[,hex]: those save event bits off for this session,
    // then the stage entered again so its actors follow - e.g. 0x601 M_023
    // "Epona rescued": the rodeo tag is not made once it is on. Never saved by
    // the lab.)
  }
  if (static bool s_ev_off_done = false;
      !s_ev_off_done && a != nullptr && !::dComIfGp_event_runCheck()) {
    s_ev_off_done = true;
    if (const char* v = std::getenv("ZM_DEV_EVOFF"); v) {
      for (const char* p = v; p && *p;) {
        const unsigned b = static_cast<unsigned>(std::strtoul(p, nullptr, 16));
        if (b != 0) {
          ::dComIfGs_offEventBit(static_cast<u16>(b));
        }
        p = std::strchr(p, ',');
        if (p) {
          ++p;
        }
      }
      ::dComIfGp_setNextStage(
          ::dComIfGp_getStartStageName(), ::dComIfGs_getStartPoint(),
          ::dComIfGp_roomControl_getStayNo(), ::dComIfGp_getStartStageLayer());
      ::zm::dev("lab: event bits {} off, stage entered again", v);
    }
  }
  // (lab ZM_DEV_KBEND=sec, F_SP118: King Bulblin's fight on foot - TP's own
  // defeat (e_rdb: his 4th down -> mAction 7 mode 0, field_0xfcd 0, field_0x6c0
  // 1000) after sec seconds of it; TP's end events, the boar getting up and the
  // gate stay TP's)
  static const int kKbEnd = [] {
    const char* v = std::getenv("ZM_DEV_KBEND");
    return v ? static_cast<int>(std::atof(v) * 30.0f) : -1;
  }();
  const bool s_camp = std::strcmp(dComIfGp_getStartStageName(), "F_SP118") == 0;
  if (static int s_kb_t = 0;
      kKbEnd >= 0 && s_camp && a != nullptr && !dComIfGp_event_runCheck()) {
    s_kb_foot = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_kb_foot), nullptr);
    e_rdb_class* kb = reinterpret_cast<e_rdb_class*>(s_kb_foot);
    if (kb != nullptr && kb->mAction >= 1 && kb->mAction <= 6 &&
        ++s_kb_t == kKbEnd) {
      kb->mAction = 7;
      kb->mMode = 0;
      kb->field_0xfcd = 0;
      kb->field_0x6c0 = 1000;
      ::zm::dev("lab KBEND: King Bulblin defeated (TP e_rdb end, mAction 7)");
    }
  }
  // (lab ZM_DEV_KB2END=sec, F_SP121: joust 2's end, TP's own - e_rd
  // ACTION_IKKI2_END (46) mode 0, as his 3rd arrow / bomb hit sets it; TP's
  // ikki2_end orders the key-catch demo from there)
  static const int kKb2End = [] {
    const char* v = std::getenv("ZM_DEV_KB2END");
    return v ? static_cast<int>(std::atof(v) * 30.0f) : -1;
  }();
  if (static int s_kb2_t = 0;
      kKb2End >= 0 && a != nullptr && a->checkHorseRide() &&
      !dComIfGp_event_runCheck() &&
      std::strcmp(dComIfGp_getStartStageName(), "F_SP121") == 0) {
    s_kb2 = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_kb2), nullptr);
    e_rd_class* rd = reinterpret_cast<e_rd_class*>(s_kb2);
    if (rd != nullptr && rd->action == 45 /* ACTION_IKKI2_START */ &&
        fopAcM_SearchByID(rd->boar_id) != nullptr && ++s_kb2_t == kKb2End) {
      rd->action = 46;  // (ACTION_IKKI2_END)
      rd->mode = 0;
      ::zm::dev(
          "lab KB2END: King Bulblin's joust 2 ended (TP e_rd ACTION_IKKI2_END)");
    }
  }
  // (dev: TP Link's key catch on Epona (TP demo 59 -> PROC_HORSE_GET_KEY 0x51)
  // and the item get after it)
  if (static int s_gk = -1;
      a != nullptr &&
      (a->mProcID == ::daAlink_c::PROC_HORSE_GET_KEY) != (s_gk == 1)) {
    s_gk = a->mProcID == ::daAlink_c::PROC_HORSE_GET_KEY ? 1 : 0;
    ::zm::dev("story: TP key catch on Epona {}",
              s_gk ? "starts (PROC_HORSE_GET_KEY)" : "over");
  }
  // (dev: the camp boar's action / ride mode / demo / lying flag as they
  // change, and King Bulblin's action / mode)
  if (s_camp && kDevHstoryDbgOn && a != nullptr) {  // (ZM_DEV_HSTORYDBG=1)
    s_boar = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_boar), nullptr);
    s_kb_foot = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_kb_foot), nullptr);
    static int s_l[7] = {-1, -1, -1, -1, -1, -1, -1};
    e_wb_class* wb = reinterpret_cast<e_wb_class*>(s_boar);
    e_rdb_class* kb = reinterpret_cast<e_rdb_class*>(s_kb_foot);
    const int now[7] = {wb ? static_cast<int>(wb->action) : -1,
                        wb ? static_cast<int>(wb->ride_mode) : -1,
                        wb ? static_cast<int>(wb->demo_mode) : -1,
                        wb ? static_cast<int>(wb->field_0x1720) : -1,
                        wb ? static_cast<int>(wb->status_flag & 3) : -1,
                        kb ? static_cast<int>(kb->mAction) : -1,
                        kb ? static_cast<int>(kb->mMode) : -1};
    if (std::memcmp(now, s_l, sizeof(now)) != 0) {
      std::memcpy(s_l, now, sizeof(now));
      ::zm::dev(
          "story camp: boar action {:#x} ride_mode {} demo {} lying {} riders {} at ({:.0f}, {:.0f}, {:.0f}) | King Bulblin action {} mode {} | Link ({:.0f}, {:.0f}, {:.0f})",
          now[0], now[1], now[2], now[3], now[4],
          wb ? wb->enemy.current.pos.x : 0.0f,
          wb ? wb->enemy.current.pos.y : 0.0f,
          wb ? wb->enemy.current.pos.z : 0.0f, now[5], now[6], a->current.pos.x,
          a->current.pos.y, a->current.pos.z);
    }
  }
  // (lab ZM_DEV_BOARHIT=sec: riding a boar that long, the boar takes TP's
  // startle hit (e_wb ACT_S_DAMAGE, as when it is struck under him) - it bolts
  // with him: TP's PROC_BOAR_RUN, Link holding on. Once.)
  if (static int s_boar_t = 0; a != nullptr && a->checkBoarRide()) {
    static const int kHitAt = [] {
      const char* v = std::getenv("ZM_DEV_BOARHIT");
      return v ? static_cast<int>(std::atof(v) * 30.0f) : -1;
    }();
    e_wb_class* wb = reinterpret_cast<e_wb_class*>(a->mRideAcKeep.getActor());
    if (kHitAt >= 0 && wb != nullptr && ++s_boar_t == kHitAt &&
        wb->action == ::ACT_PL_RIDE) {
      wb->old_action = wb->action;
      wb->action = ::ACT_S_DAMAGE;
      wb->ride_mode = 0;
      ::zm::dev("lab BOARHIT: the boar under TP Link startled (ACT_S_DAMAGE)");
    }
  }
  // (dev: TP Link's DASHHBSUP upper animation on her - the Whoop / sword up -
  // in TP Link labs too, for comparisons)
  if (static bool s_up = false; a != nullptr && a->checkHorseRide() &&
                                a->checkHorseSwordUpAnime() != s_up) {
    s_up = !s_up;
    ::zm::dev("tp: DASHHBSUP {} (TP equip {:#x})", s_up ? "on" : "off",
              static_cast<int>(a->mEquipItem));
  }
  // (dev: TP's King Bulblin / escort story bits as they change - e_wb / e_rd:
  // 85 joust 1 won, 86 / 87 later fights, 88 = M_055 a joust hit landed, 90 the
  // Bulblin camp)
  if (static u32 s_kb = 0xFFFFFFFF; a != nullptr) {
    u32 now = 0;
    for (int i = 85; i <= 90; ++i) {
      now |= dComIfGs_isEventBit(dSv_event_flag_c::saveBitLabels[i])
                 ? 1u << (i - 85)
                 : 0u;
    }
    if (now != s_kb) {
      ::zm::dev(
          "story: King Bulblin bits saveBitLabels 85..90 = {:06b} (bit 0 = 85)",
          now);
      s_kb = now;
    }
  }
  // (dev: TP's ranch story flags as they change - the herding / fence parts'
  // own events set them)
  if (static u32 s_ranch = 0xFFFFFFFF;
      a != nullptr &&
      std::strcmp(dComIfGp_getStartStageName(), "F_SP00") == 0) {
    u32 now = 0;
    for (u32 i = 175; i <= 182; ++i) {
      now |= daNpcT_chkTmpBit(i) ? 1u << (i - 175) : 0u;
    }
    if (now != s_ranch) {
      ::zm::dev("story: ranch tmp flags T_0175..T_0182 = {:08b} (bit 0 = 175)",
                now);
      s_ranch = now;
    }
  }
  static const int kGoatsIn = [] {
    const char* v = std::getenv("ZM_DEV_GOATSIN");
    return v ? std::atoi(v) * 30 : -1;
  }();
  if (kGoatsIn >= 0 && a != nullptr && daAlink_c::checkCowGame()) {
    static int s_frames = 0, s_sent = 0;
    // (only while the herding runs: not in Fado's talks, nor before his start
    // talk ends)
    if (a->checkHorseRide() && !dComIfGp_event_runCheck() &&
        ++s_frames > kGoatsIn && s_frames % 15 == 0) {
      s_next = nullptr;
      fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_goat_out),
                       nullptr);
      if (s_next != nullptr) {
        // (just outside the barn mouth, facing in: TP's enter run takes it the
        // rest of the way)
        const cXyz p(kPenPos.x - 300.0f * cM_ssin(kPenDir), kPenPos.y + 60.0f,
                     kPenPos.z - 300.0f * cM_scos(kPenDir));
        s_next->current.pos = s_next->old.pos = p;
        s_next->current.angle.y = s_next->shape_angle.y = kPenDir;
        s_next->mSavedAngle.y = kPenDir;
        s_next->setProcess(&daCow_c::action_enter, 0);
        ::zm::dev("lab GOATSIN: goat {} sent into the barn (count {} / {})",
                  ++s_sent, static_cast<int>(dMeter2Info_getNowCount()),
                  static_cast<int>(dMeter2Info_getMaxCount()));
      }
    }
  }
}

// "auto ganon": how far off a stunned Ganondorf's side the pilot rides (lab
// ZM_DEV_GANONSIDE, default 300).
static f32 g_ganon_side = [] {
  const char* v = std::getenv("ZM_DEV_GANONSIDE");
  return v ? static_cast<f32>(std::atof(v)) : 300.0f;
}();
// Set by zm_pad_auto when its stick is the raw pad stick, not turned to
// Epona's heading (devpad.cpp reads it).
bool g_zm_pad_raw = false;
// devpad.cpp "auto NAME" lines: a reactive pad pilot. hx / hy = the stick
// relative to Epona's heading; buttons added to hold. False: no stick from the
// pilot this frame.
bool zm_pad_auto(const char* name, unsigned& hold, float& hx, float& hy) {
  g_zm_pad_raw = false;
  ::daAlink_c* a = daAlink_getAlinkActorClass();
  daHorse_c* h = dComIfGp_getHorseActor();
  const bool chase = std::strcmp(name, "chase") == 0;
  // ("auto talk": A only while an event / talk runs - no stick)
  if (std::strcmp(name, "talk") == 0) {
    static int s_tk = 0;
    hx = hy = 0.0f;
    if (dComIfGp_event_runCheck() && (++s_tk % 20) == 0) {
      hold |= PAD_BUTTON_A;
    }
    return true;
  }
  if (a != nullptr && std::strcmp(name, "boar") == 0) {
    // ("auto boar": on foot run at the nearest boar and press A (Get on); on it
    // hold the stick forward, A in events)
    static int s_b = 0;
    ++s_b;
    hx = 0.0f;
    hy = 0.0f;
    if (!a->checkBoarRide()) {
      s_boar = nullptr;
      ::fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_boar), nullptr);
      s_foe = s_boar;
      if (s_foe != nullptr && !dComIfGp_event_runCheck()) {
        // (to a spot 160 off its side - its left (TP boarLocalLeft x +200), or
        // ZM_DEV_BOARSIDE=-1 its right: TP gives "Get on" only 0x3000..0x6000
        // off its facing, e_wb action())
        static const f32 kSide = [] {
          const char* v = std::getenv("ZM_DEV_BOARSIDE");
          return v ? static_cast<f32>(std::atof(v)) : 1.0f;
        }();
        const s16 by = s_foe->shape_angle.y;
        const cXyz spot =
            s_foe->current.pos +
            cXyz(cM_scos(by), 0.0f, -cM_ssin(by)) * (160.0f * kSide);
        const cXyz to_spot = spot - a->current.pos;
        const cXyz d = to_spot.absXZ() > 60.0f
                           ? to_spot
                           : s_foe->current.pos - a->current.pos;
        const s16 ly = a->shape_angle.y;
        const f32 f = d.x * cM_ssin(ly) + d.z * cM_scos(ly),
                  l = d.x * cM_scos(ly) - d.z * cM_ssin(ly);
        hx = std::clamp(-std::atan2(l, std::max(1.0f, f)) * 1.5f, -1.0f, 1.0f);
        hy = d.absXZ() > 150.0f ? 1.0f : 0.6f;  // (0.3 left WW Link standing)
        if ((s_b % 30) == 0) {
          const int off = std::abs(static_cast<s16>(
              cLib_targetAngleY(&s_foe->attention_info.position,
                                &a->current.pos) -
              s_foe->shape_angle.y));
          ::zm::dev(
              "auto boar: on foot, boar {:.0f} away, side {:#x} (TP Get on 0x3000..0x6000), its ETC flag {}, do status {:#x}",
              (s_foe->current.pos - a->current.pos).absXZ(), off,
              (s_foe->attention_info.flags & fopAc_AttnFlag_ETC_e) ? 1 : 0,
              static_cast<int>(dComIfGp_getDoStatus()));
        }
      }
      // (A only on TP's "Get on" - else A rolls him into the boar; and in
      // events)
      if ((s_b % 15) == 0 && (dComIfGp_getDoStatus() == BUTTON_STATUS_GET_ON ||
                              dComIfGp_event_runCheck())) {
        hold |= PAD_BUTTON_A;
      }
    } else {
      // (riding: lab ZM_DEV_BOARPATH=x,z;x,z;.. - steered at each point in turn
      // (reached within 250), A (TP's dash) every 1.7 s while ZM_DEV_BOARDASH
      // is set; past the last point, or with no path, straight on)
      static std::vector<cXyz> s_path = [] {
        std::vector<cXyz> v;
        if (const char* e = std::getenv("ZM_DEV_BOARPATH")) {
          for (const char* q = e; q && *q;) {
            float x = 0.0f, z = 0.0f;
            if (std::sscanf(q, "%f,%f", &x, &z) == 2) {
              v.emplace_back(x, 0.0f, z);
            }
            q = std::strchr(q, ';');
            if (q) {
              ++q;
            }
          }
        }
        return v;
      }();
      static size_t s_wp = 0;
      static const bool kDevBoarDashOn =
          std::getenv("ZM_DEV_BOARDASH") != nullptr;
      hy = 1.0f;
      if (s_wp < s_path.size()) {
        const cXyz d = s_path[s_wp] - a->current.pos;
        if (d.absXZ() < 400.0f) {
          ::zm::dev("auto boar: point {} reached at ({:.0f}, {:.0f})", s_wp,
                    a->current.pos.x, a->current.pos.z);
          ++s_wp;
        } else {
          const s16 ly = a->shape_angle.y;
          const f32 f = d.x * cM_ssin(ly) + d.z * cM_scos(ly),
                    l = d.x * cM_scos(ly) - d.z * cM_ssin(ly);
          hx =
              std::clamp(-std::atan2(l, std::max(1.0f, f)) * 1.5f, -1.0f, 1.0f);
        }
      }
      // (A at a standstill is TP's Dismount: only once it runs)
      // (and only from path point ZM_DEV_BOARDASH on (its value), lined up on
      // the next point: a dash turns slowly)
      static const int kDashFrom = [] {
        const char* v = std::getenv("ZM_DEV_BOARDASH");
        return v ? std::atoi(v) : 0;
      }();
      if (kDevBoarDashOn && (s_b % 50) == 0 &&
          static_cast<int>(s_wp) >= kDashFrom && std::fabs(hx) < 0.25f &&
          a->mRideAcKeep.getActor() != nullptr &&
          a->mRideAcKeep.getActor()->speedF > 8.0f) {
        hold |= PAD_BUTTON_A;
      }
      if ((s_b % 30) == 0) {
        ::zm::dev(
            "auto boar: riding, TP proc {:#x} at ({:.0f}, {:.0f}) speed {:.1f}",
            static_cast<int>(a->mProcID), a->current.pos.x, a->current.pos.z,
            a->mRideAcKeep.getActor() ? a->mRideAcKeep.getActor()->speedF
                                      : 0.0f);
      }
      if (dComIfGp_event_runCheck() && (s_b % 20) == 0) {
        hold |= PAD_BUTTON_A;
      }
    }
    return true;
  }
  if (a != nullptr && h != nullptr && std::strcmp(name, "rodeo") == 0) {
    // ("auto rodeo": Epona's rodeo (TP procHorseRun, "Hold on"): R held, stick
    // against her lean (TP: her rodeo side pulls his balance one way, R + the
    // stick the other way brings it back); A when TP shows Seize; A in talks)
    static int s_r = 0;
    ++s_r;
    hx = 0.0f;
    hy = 0.0f;
    // (lab ZM_DEV_RODEOLETGO=1: the first rodeo without the balance fix, so TP
    // throws him - a knock-off and back on her)
    static bool s_let_go = [] {
      const char* v = std::getenv("ZM_DEV_RODEOLETGO");
      return v != nullptr && *v == '1';
    }();
    if (s_let_go && a->mProcID == ::daAlink_c::PROC_LARGE_DAMAGE) {
      s_let_go = false;
    }
    if (a->mProcID == ::daAlink_c::PROC_HORSE_RUN && s_let_go) {
      if ((s_r % 30) == 0) {
        ::zm::dev("auto rodeo: let go (lab), balance {}",
                  static_cast<int>(a->mProcVar5.field_0x3012));
      }
    } else if (a->mProcID == ::daAlink_c::PROC_HORSE_RUN) {
      hold |= PAD_TRIGGER_R;
      // (TP reads the raw pad stick here - mStickAngle - whatever the camera)
      hx = h->checkRodeoLeft() ? 1.0f : -1.0f;
      g_zm_pad_raw = true;
      hy = 0.01f;
      if ((s_r % 30) == 0) {
        ::zm::dev("auto rodeo: her side {} balance {} points {}",
                  h->checkRodeoLeft() ? "left" : "right",
                  static_cast<int>(a->mProcVar5.field_0x3012),
                  static_cast<int>(h->getRodeoPointCnt()));
      }
    }
    // (on foot: run at her - hstick is relative to Link then)
    if (!a->checkHorseRide() && !dComIfGp_event_runCheck()) {
      const cXyz d = h->current.pos - a->current.pos;
      const s16 ly = a->shape_angle.y;
      const f32 f = d.x * cM_ssin(ly) + d.z * cM_scos(ly),
                l = d.x * cM_scos(ly) - d.z * cM_ssin(ly);
      hx = std::clamp(-std::atan2(l, std::max(1.0f, f)) * 1.5f, -1.0f, 1.0f);
      hy = 1.0f;
      if ((s_r % 30) == 0) {
        ::zm::dev("auto rodeo: on foot, Epona {:.0f} away, do status {:#x}",
                  d.absXZ(), static_cast<int>(dComIfGp_getDoStatus()));
      }
    }
    if (dComIfGp_getDoStatus() == BUTTON_STATUS_SEIZE ||
        dComIfGp_event_runCheck() || !a->checkHorseRide()) {
      if ((s_r % 20) == 0) {
        hold |= PAD_BUTTON_A;
      }
    }
    return true;
  }
  if (a != nullptr && h != nullptr && std::strcmp(name, "ganon") == 0) {
    // ("auto ganon": Ganondorf's horseback chase - L locks him while he is
    // ahead (TP: Zelda shoots her light arrows at a locked Ganondorf in front);
    // stunned (checkPiyo), ride to his side and swing B)
    s_ganon = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_ganon), nullptr);
    hx = 0.0f;
    hy = 1.0f;
    static int s_g = 0;
    ++s_g;
    if (s_ganon == nullptr) {
      return true;
    }
    b_gnd_class* g = reinterpret_cast<b_gnd_class*>(s_ganon);
    const s16 y = h->shape_angle.y, gy = s_ganon->shape_angle.y;
    const bool piyo = g->checkPiyo();
    // (stunned: to his right side; else behind him on his right, 900 back - he
    // charges at her head-on: when he faces her within 4000, swerve aside as in
    // the joust)
    const cXyz right(-cM_scos(gy), 0.0f, cM_ssin(gy)),
        back(-cM_ssin(gy), 0.0f, -cM_scos(gy));
    // (stunned: to whichever side of him is nearer, 420 off - not into his
    // horse)
    const cXyz to_hs = h->current.pos - s_ganon->current.pos;
    const f32 side_sign =
        (to_hs.x * right.x + to_hs.z * right.z) >= 0.0f ? 1.0f : -1.0f;
    const cXyz aim =
        piyo ? s_ganon->current.pos + right * (g_ganon_side * side_sign)
             : s_ganon->current.pos + back * 900.0f + right * 300.0f;
    const cXyz da = aim - h->current.pos;
    const f32 afwd = da.x * cM_ssin(y) + da.z * cM_scos(y),
              aleft = da.x * cM_scos(y) - da.z * cM_ssin(y);
    hx = std::clamp(-std::atan2(aleft, std::max(1.0f, afwd)) * 1.5f, -1.0f,
                    1.0f);
    const cXyz to_h = h->current.pos - s_ganon->current.pos;
    // (lab ZM_DEV_GANONPILOT=dodgeDist,dodgeAngle)
    static f32 s_gp[2] = {6000.0f, 12288.0f};
    if (static bool s_rd = false; !s_rd) {
      s_rd = true;
      if (const char* v = std::getenv("ZM_DEV_GANONPILOT")) {
        std::sscanf(v, "%f,%f", &s_gp[0], &s_gp[1]);
      }
    }
    // (in front of her within 60 deg: Zelda's bow_start_angle - she shoots at a
    // locked Ganondorf there, at a gallop)
    const cXyz dgf = s_ganon->current.pos - h->current.pos;
    const bool front =
        std::abs(static_cast<s16>(cM_atan2s(dgf.x, dgf.z) - y)) < 0x2AAA;
    const bool charging =
        !piyo && front && to_h.absXZ() < s_gp[0] &&
        std::abs(static_cast<s16>(cM_atan2s(to_h.x, to_h.z) - gy)) < s_gp[1];
    // (the side picked once per charge: away from him, kept)
    static f32 s_dodge = 0.0f;
    if (charging) {
      if (s_dodge == 0.0f) {
        // (him to her left: +)
        const f32 gleft = -to_h.x * cM_scos(y) + to_h.z * cM_ssin(y);
        s_dodge = gleft > 0.0f ? -1.0f : 1.0f;
      }
      hx = s_dodge;
      if ((s_g % 45) == 0) {
        hold |= PAD_BUTTON_A;  // (spurs)
      }
    } else {
      s_dodge = 0.0f;
    }
    if (afwd > 1500.0f && (s_g % 60) == 0) {
      hold |= PAD_BUTTON_A;
    }
    const cXyz dg = s_ganon->current.pos - h->current.pos;
    (void)dg;
    if (!piyo && front) {  // (him in front: aim at him, L held, galloping)
      hold |= PAD_TRIGGER_L;
      if (!charging) {
        hx = std::clamp(-std::atan2(dgf.x * cM_scos(y) - dgf.z * cM_ssin(y),
                                    std::max(1.0f, dgf.x * cM_ssin(y) +
                                                       dgf.z * cM_scos(y))) *
                            1.5f,
                        -1.0f, 1.0f);
      }
      if ((s_g % 45) == 0) {
        hold |= PAD_BUTTON_A;
      }
    }
    // (just stunned: he still rushes on - swerve away for 1.2 s first, then
    // come to his side)
    static int s_piyo_t = 0;
    static f32 s_piyo_side = 1.0f;
    if (piyo) {
      if (s_piyo_t == 0) {
        const f32 gl = -to_h.x * cM_scos(y) + to_h.z * cM_ssin(y);
        s_piyo_side = gl > 0.0f ? -1.0f : 1.0f;
      }
      if (++s_piyo_t < 36) {
        hx = s_piyo_side;
      }
    } else {
      s_piyo_t = 0;
    }
    // (beside him at his pace)
    if (piyo && s_piyo_t >= 36 && to_hs.absXZ() < 1200.0f) {
      hy = 0.6f;
    }
    if (piyo && to_hs.absXZ() < 650.0f && (s_g % 10) == 0) {
      hold |= PAD_BUTTON_B;
      ::zm::dev(
          "auto ganon: B beside him at {:.0f} (Ganondorf speed {:.1f}, Epona {:.1f})",
          to_hs.absXZ(), s_ganon->speedF, h->speedF);
    }
    if (dComIfGp_event_runCheck() && (s_g % 30) == 0) {
      hold |= PAD_BUTTON_A;
    }
    if ((s_g % 30) == 0 || (charging && (s_g % 5) == 0)) {
      ::zm::dev(
          "auto ganon: {:.0f} ahead {:.0f} left, stunned {}, charging {}, health {}",
          afwd, aleft, piyo ? 1 : 0, charging ? 1 : 0,
          static_cast<int>(s_ganon->health));
    }
    return true;
  }
  if (a != nullptr && h != nullptr && std::strcmp(name, "escort") == 0) {
    // ("auto escort": ride beside Telma's wagon - 350 to its left - spur when
    // behind, B at a rider within 600)
    s_coach = nullptr;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_coach), nullptr);
    hx = 0.0f;
    hy = 0.0f;
    if (s_coach == nullptr) {
      return true;
    }
    const s16 cy = s_coach->shape_angle.y, y = h->shape_angle.y;
    // (behind it)
    cXyz aim =
        s_coach->current.pos - cXyz(cM_ssin(cy), 0.0f, cM_scos(cy)) * 700.0f;
    // (a boar rider within 2500 and the wagon not burning: after him, to his
    // right side - TP: the riders must go)
    s_foe = nullptr;
    {
      cXyz me0 = h->current.pos;
      fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_foe), &me0);
    }
    const bool burning = static_cast<daNpcCoach_c*>(s_coach)->field_0x24c0 > 0;
    // (boar riders only - their boars, on her level: not the archers on the
    // cliffs)
    if (s_foe != nullptr && s_foe_d < 2000.0f && !burning &&
        fopAcM_GetName(s_foe) == fpcNm_E_WB_e &&
        std::fabs(s_foe->current.pos.y - h->current.pos.y) < 300.0f) {
      const s16 fy = s_foe->shape_angle.y;
      aim = s_foe->current.pos + cXyz(-cM_scos(fy), 0.0f, cM_ssin(fy)) * 250.0f;
    }
    const cXyz da = aim - h->current.pos;
    const f32 afwd = da.x * cM_ssin(y) + da.z * cM_scos(y),
              aleft = da.x * cM_scos(y) - da.z * cM_ssin(y);
    static int s_e = 0;
    ++s_e;
    if (da.absXZ() > 150.0f) {
      hy = 1.0f;
      hx = std::clamp(-std::atan2(aleft, std::max(1.0f, afwd)) * 1.5f, -1.0f,
                      1.0f);
      if (afwd > 900.0f && (s_e % 45) == 0) {
        hold |= PAD_BUTTON_A;
      }
    }
    s_foe = nullptr;
    cXyz me = h->current.pos;
    fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_foe), &me);
    if (s_foe != nullptr && s_foe_d < 600.0f && (s_e % 12) == 0) {
      hold |= PAD_BUTTON_B;
    }
    // (the wagon on fire, ahead within reach: a boomerang throw straight ahead
    // - the Y item, a tap - every 3 s; TP's gale puts the fire arrows out)
    const cXyz dc = s_coach->current.pos - h->current.pos;
    const f32 cfwd = dc.x * cM_ssin(y) + dc.z * cM_scos(y);
    // (TP's hint: "lock on with L and use your Gale Boomerang": L held, Y
    // tapped while locked)
    if (static_cast<daNpcCoach_c*>(s_coach)->field_0x24c0 > 0 &&
        cfwd > 200.0f && cfwd < 1400.0f && (s_e % 90) < 40) {
      hold |= PAD_TRIGGER_L;
      // (lab: ZM_DEV_ITEM=boomerang puts it on X)
      if ((s_e % 90) >= 15 && (s_e % 90) < 22) {
        hold |= PAD_BUTTON_X;
      }
      if ((s_e % 90) == 0) {
        ::zm::dev("auto escort: boomerang at the burning wagon ({:.0f} ahead)",
                  cfwd);
      }
    }
    // (a talk - Midna's hints - goes on with A; off Epona, A by her side gets
    // back on)
    if ((dComIfGp_event_runCheck() || !a->checkHorseRide()) &&
        (s_e % 30) == 0) {
      hold |= PAD_BUTTON_A;
    }
    if ((s_e % 60) == 0) {
      ::zm::dev(
          "auto escort: wagon {:.0f} ahead {:.0f} left of the spot; foe {:.0f}",
          afwd, aleft, s_foe ? s_foe_d : -1.0f);
    }
    return true;
  }
  if (a == nullptr || h == nullptr ||
      (std::strcmp(name, "joust") != 0 && !chase)) {
    return false;
  }
  s_king = nullptr;
  fopAcIt_Executor(static_cast<fopAcIt_ExecutorFunc>(find_king), nullptr);
  hx = 0.0f;
  hy = 1.0f;
  if (s_king == nullptr) {
    return true;
  }
  // King Bulblin from Epona: ahead / to her left (+x) in her frame
  const cXyz d = s_king->current.pos - h->current.pos;
  const s16 y = h->shape_angle.y;
  const f32 fwd = d.x * cM_ssin(y) + d.z * cM_scos(y);
  const f32 left = d.x * cM_scos(y) - d.z * cM_ssin(y);
  static int s_t = 0;
  ++s_t;
  // ("auto chase": after King Bulblin - steered to ride beside him, his right
  // side; spurred; B beside him)
  if (chase) {
    const s16 ky = s_king->shape_angle.y;
    // (his right)
    const cXyz aim =
        s_king->current.pos + cXyz(-cM_scos(ky), 0.0f, cM_ssin(ky)) * 260.0f;
    const cXyz da = aim - h->current.pos;
    const f32 afwd = da.x * cM_ssin(y) + da.z * cM_scos(y),
              aleft = da.x * cM_scos(y) - da.z * cM_ssin(y);
    const f32 ang = std::atan2(aleft, std::max(1.0f, afwd));
    hx = std::clamp(-ang * 1.5f, -1.0f, 1.0f);
    if ((s_t % 60) == 0) {
      hold |= PAD_BUTTON_A;
    }
    if (d.abs() < 520.0f && (s_t % 10) == 0) {
      hold |= PAD_BUTTON_B;
    }
    if ((s_t % 30) == 0) {
      ::zm::dev(
          "auto chase: King Bulblin {:.0f} ahead, {:.0f} left; Epona at ({:.0f}, {:.0f}) speed {:.1f}",
          fwd, left, h->current.pos.x, h->current.pos.z, h->speedF);
    }
    return true;
  }
  // (lab ZM_DEV_JOUSTPILOT=from,to,stick,cutFrom,counter: steer away from him
  // while he is from..to ahead - his boar follows her side to side with a lag
  // while far, TP e_wb - then back the other way (counter) to straighten up,
  // and B while he is within cutFrom ahead or beside)
  static f32 s_p[5] = {1300.0f, 450.0f, 1.0f, 600.0f, 0.6f};
  if (static bool s_read = false; !s_read) {
    s_read = true;
    if (const char* v = std::getenv("ZM_DEV_JOUSTPILOT")) {
      std::sscanf(v, "%f,%f,%f,%f,%f", &s_p[0], &s_p[1], &s_p[2], &s_p[3],
                  &s_p[4]);
    }
  }
  static f32 s_side = 1.0f;  // (+1: aside to her right, away from him)
  // (the side: toward the middle of the way - her right, turned to the world,
  // against where she is from the middle of the narrow bridge she starts on:
  // his boar comes down its middle line, x 34800 on the Bridge of Eldin)
  if (fwd > s_p[0] + 500.0f) {
    const f32 right_x = -cM_scos(y);
    // (the bridge's middle line: Bridge of Eldin x 34800 in F_SP102, Great
    // Bridge of Hylia x -93700 in F_SP121)
    const f32 mid_x = std::strcmp(dComIfGp_getStartStageName(), "F_SP121") == 0
                          ? -93700.0f
                          : 34800.0f;
    s_side = (mid_x - h->current.pos.x) * right_x >= 0.0f ? 1.0f : -1.0f;
  }
  if (fwd > s_p[1] && fwd < s_p[0]) {
    hx = s_side * s_p[2];
  } else if (fwd > -300.0f && fwd <= s_p[1]) {
    hx = -s_side * s_p[4];
  }
  if (fwd > -250.0f && fwd < s_p[3] && std::fabs(left) < 900.0f &&
      (s_t % 8) == 0) {
    hold |= PAD_BUTTON_B;
  }
  if ((s_t % 30) == 0 || (fwd > -400.0f && fwd < 3000.0f && (s_t % 3) == 0)) {
    ::zm::dev(
        "auto joust: King Bulblin {:.0f} ahead, {:.0f} left; Epona x {:.0f} speed {:.1f} yaw {:#x}; stick {:.1f}{}",
        fwd, left, h->current.pos.x, h->speedF,
        static_cast<u16>(h->shape_angle.y), hx,
        (hold & PAD_BUTTON_B) ? " B" : "");
  }
  return true;
}

}  // namespace ww

// TP Link's voices while WW Link is the one shown (user pick "catch-all", 2026-11-02): TP Link must never be
// heard then. TP's code voices Link through daAlink_c::voiceStart / voiceStartLevel (inlined at TP's call sites)
// -> Z2CreatureLink::startLinkVoice / startLinkVoiceLevel (its swaps: the _FREE lines with no enemy about,
// JUMP_S -> BACKTEN with one, UNDER_WATER for all in water) -> Z2Creature::startCreatureVoice / ...Level on
// daAlink's mZ2Link (tp_sumo.cpp's hooks). The context mappers (sumo, ice leaf, Epona, transformation) take
// theirs first; every other TP Link voice comes here: his nearest WW voice (daPy_lk_c::voiceStart numbers,
// sheets/ww_voices.json) instead, or muted (traced once per id). His own WW voices never come this way:
// mDoAud_linkVoiceStart -> zm::ww_voice -> ww_se_start (ww/sound.cpp, WW's own sound engine), not TP's.
// TP's cannons start TP Link's cannon yell (CANON_JUMP) as a plain SE (mDoAud_seStart -> Z2SeMgr::seStart:
// d_a_obj_tobyhouse.cpp, d_a_obj_scannon.cpp, d_a_obj_scannon_ten.cpp): caught there too.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "Z2AudioLib/Z2SeMgr.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>

// (JAISoundID has its own copy constructor: passed by address)
DEFINE_HOOK_SYMBOL("Z2SeMgr::seStart", bool(Z2SeMgr*, JAISoundID*, const Vec*, u32, s8, f32, f32, f32, f32, u8), SeMgrStart);

namespace zm {
bool ww_link_shown_for_voice(const char** tpWhy, int* tpProc0);  // hooks.cpp
void ww_voice(u32 wwVoice, const Vec* pos, s8 reverb);  // ww/sound.cpp: his WW voice (as daPy_lk_c::voiceStart)

namespace {

struct VoiceRow {
    u32 tp;
    s8 ww;  // his WW voice; -1 muted (no WW voice fits)
    const char* name;
};

// TP Link's voice ids (Z2SeMgr.h Z2SE_AL_V_*) -> his WW voice. WW voices (sheets/ww_voices.json, tww callers):
// 0 attack (procCutA/F/L/R, throwBoomerang, bomb throw), 1 big attack (jump cut, spin, finishers), 2 damage,
// 3 large damage, 4 lava, 5 small hop (side step, small jump), 6 jump (auto jump, hookshot fly), 7 roll / backflip
// (procFrontRoll, procBackJump, bottle swing), 8 / 9 roll crash (procFrontRollCrash_init / procFrontRollCrash),
// 10 ledge grab (changeFrontWallTypeProc -> hang start, hookshot arrival), 11 losing grip (procHangFallStart),
// 12 long fall (setFallVoice), 13 hard landing (procLandDamage), 15 / 16 lift light / heavy (procGrabUp_init),
// 17 / 18 throw light / heavy (procGrabThrow), 19 push / pull strain, 20 / 21 tired breath (WAITB; life <= 2 = 21),
// 22 / 23 death (dProcDead_init_sub2 / dProcDead), 28 surprised (dProcSurprised), 32 ledge climb (procHangClimb).
// TP callers (dusklight src/d/actor/d_a_alink*.inc / d_a_alink.cpp) per line.
const VoiceRow kVoices[] = {
    // sword
    {Z2SE_AL_V_ATTACK_S, 0, "ATTACK_S"},            // setSwordComboVoice (1st cuts), procHorseCutInit, throwBoomerang,
    {Z2SE_AL_V_ATTACK_S_FREE, 0, "ATTACK_S_FREE"},  //   throwCopyRod, procCopyRodSwingInit, setGrabItemThrow (bombs)
    {Z2SE_AL_V_ATTACK_M, 0, "ATTACK_M"},            // setSwordComboVoice (middle cuts)
    {Z2SE_AL_V_ATTACK_M_FREE, 0, "ATTACK_M_FREE"},  //   (and TATE_OSHI with no enemy about)
    {Z2SE_AL_V_ATTACK_L, 1, "ATTACK_L"},            // setSwordComboVoice (the combo's last cut)
    {Z2SE_AL_V_ATTACK_L_FREE, 1, "ATTACK_L_FREE"},
    {Z2SE_AL_V_ATTACK_RUN, 0, "ATTACK_RUN"},            // setCutDash (dash cut)
    {Z2SE_AL_V_ATTACK_RUN_FREE, 0, "ATTACK_RUN_FREE"},
    {Z2SE_AL_V_KAITEN, 1, "KAITEN"},            // procCutTurnInit, procHorseCutTurnInit, procBoardCutTurnInit (spin)
    {Z2SE_AL_V_KAITEN_FREE, 1, "KAITEN_FREE"},
    {Z2SE_AL_V_KAITENGIRI_L, 1, "KAITENGIRI_L"},  // procCutTurnInit (great spin)
    {Z2SE_AL_V_TAME, -1, "TAME"},                 // setSwordChargeVoiceSe, procBoardWait (charge full: WW's charge is silent)
    {Z2SE_AL_V_TATE_OSHI, 0, "TATE_OSHI"},        // procGuardAttackInit (shield attack)
    {Z2SE_AL_V_IAIGIRI, 1, "IAIGIRI"},            // procCutFinishInit (finishing cut)
    {Z2SE_AL_V_SOTOMO_ATK, 1, "SOTOMO_ATK"},      // procCutFinishJumpUpInit (back slice cut)
    {Z2SE_AL_V_SOTOMO_ROLL, 7, "SOTOMO_ROLL"},    // procSideRollInit, procTurnMoveInit (back slice roll)
    {Z2SE_AL_V_KABUTO_JUMP, 6, "KABUTO_JUMP"},    // procCutHeadInit (helm splitter leap)
    {Z2SE_AL_V_KABUTO_ATK, 1, "KABUTO_ATK"},      // procCutHead (its cut)
    {Z2SE_AL_V_JUMP_ATTACK_L_1, 6, "JUMP_ATTACK_L_1"},  // procCutLargeJumpInit (great jump attack leap)
    {Z2SE_AL_V_JUMP_ATTACK_L_2, 1, "JUMP_ATTACK_L_2"},  // procCutLargeJump (its cut)
    {Z2SE_AL_V_TODOME_JUMP, 1, "TODOME_JUMP"},    // procCutDownInit (ending blow; ww_swordskill.inc plays 1 too)
    {Z2SE_AL_V_TODOME_RETURN, 7, "TODOME_RETURN"},  // procBackJumpInit (backflip after the ending blow)
    {Z2SE_AL_V_OUGI_KAMAE, -1, "OUGI_KAMAE"},     // procSwordReady (hidden skill stance)
    {Z2SE_AL_V_GUARD_BROKEN, 2, "GUARD_BROKEN"},  // procGuardBreakInit
    // moves
    {Z2SE_AL_V_BACKTEN, 7, "BACKTEN"},            // procFrontRollInit, procBackJumpInit (backflip), JUMP_S with an enemy
    {Z2SE_AL_V_BACKTEN_FREE, 7, "BACKTEN_FREE"},  //   about (startLinkVoice); off Epona: muted, below
    {Z2SE_AL_V_JUMP_S, 5, "JUMP_S"},              // procSideStepInit, procSmallJumpInit, procSmallJump, procBoardRideInit,
                                                  //   procSpinnerReadyInit
    {Z2SE_AL_V_JUMP_L, 6, "JUMP_L"},              // procAutoJumpInit, procHookshotFlyInit, procHorseJumpInit
    {Z2SE_AL_V_GORONJUMP, 6, "GORONJUMP"},        // procRollJumpInit (Goron launch; his own procZmRollJump replaces it)
    {Z2SE_AL_V_JUMP_HANG, 10, "JUMP_HANG"},       // procHangStartInit, procHangLeverDown, procClimbUpStartInit
    {Z2SE_AL_V_GRAB, 10, "GRAB"},                 // procHangWallCatchInit (catching a ledge)
    {Z2SE_AL_V_FOOT_MISS, 11, "FOOT_MISS"},       // procHangStartInit, procHangFallStartInit, procClimbUp/DownStartInit;
                                                  //   Z2LinkMgr startLinkSound (jump while FALL plays)
    {Z2SE_AL_V_CLIMB, 32, "CLIMB"},               // procHangClimbInit, procHookshotFly (climbing up a ledge)
    {Z2SE_AL_V_CLIMB_WALL, -1, "CLIMB_WALL"},     // procClimbMoveUpDownInit, procClimbMoveSideInit (ivy / ladder: WW silent)
    {Z2SE_AL_V_FALL, 12, "FALL"},                 // setFallVoice, procCoLargeDamage
    {Z2SE_AL_V_LANDING_FAIL, 13, "LANDING_FAIL"},      // procLandDamageInit; Z2LinkMgr (body fall while FALL plays)
    {Z2SE_AL_V_LANDING_FAIL_2, 13, "LANDING_FAIL_2"},  // procLargeDamageUp (getting up), procHorseComeback
    {Z2SE_AL_V_ZENTEN_FAIL, 8, "ZENTEN_FAIL"},         // procFrontRollCrashInit (roll into a wall)
    {Z2SE_AL_V_ZENTEN_FAIL_2, 9, "ZENTEN_FAIL_2"},     // procFrontRollCrash, checkUpperItemAction, procDkCaught (shaking off)
    {Z2SE_AL_V_DIVING, -1, "DIVING"},                  // procSwimDiveInit (WW: no diving)
    {Z2SE_AL_V_JUMP_DIVING, 6, "JUMP_DIVING"},         // procDiveJumpInit (dive jump into water)
    {Z2SE_AL_V_UNDER_WATER, -1, "UNDER_WATER"},        // every voice in water (startLinkVoice)
    {Z2SE_AL_V_D_MHOP, 5, "D_MHOP"},                   // procLookAroundTurn (event hop)
    // lift, throw, push
    {Z2SE_AL_V_LIFTUP_S, 15, "LIFTUP_S"},      // procGrabUpInit (light load)
    {Z2SE_AL_V_LIFTUP_L, 16, "LIFTUP_L"},      // procGrabUpInit (heavy load), procGoatCatch (goat / Goron lifted)
    {Z2SE_AL_V_THROW_S, 17, "THROW_S"},        // setGrabItemThrow (light load)
    {Z2SE_AL_V_THROW_L, 18, "THROW_L"},        // setGrabItemThrow (heavy load)
    {Z2SE_AL_V_THROW_GORON, 18, "THROW_GORON"},  // procGoatCatch (goat / Goron thrown)
    {Z2SE_AL_V_PUSH_ROCK, 19, "PUSH_ROCK"},    // procDoorOpen, procCoPushMove, procPullMove, procGoatCatchInit
    {Z2SE_AL_V_PULL_CHAIN_FM, 19, "PULL_CHAIN_FM"},  // (no TP caller)
    {Z2SE_AL_V_MAGNET_CAUGHT, 2, "MAGNET_CAUGHT"},   // procFmChainStrongPullInit, procMagneBootsFlyInit (ww_magne.inc: 2)
    {Z2SE_AL_V_SWING_IB, 0, "SWING_IB"},       // setIronBallReadyAnime (ww_ironball.inc: 0)
    {Z2SE_AL_V_THROW_IB, 1, "THROW_IB"},       // procIronBallThrowInit
    {Z2SE_AL_V_MSTR_SW_STICK, 0, "MSTR_SW_STICK"},      // procMasterSwordStickInit
    {Z2SE_AL_V_MSTR_SW_PULLOUT, 16, "MSTR_SW_PULLOUT"},  // procMasterSwordPullInit
    // items
    {Z2SE_AL_V_SWING_BOTTLE, 7, "SWING_BOTTLE"},  // procBottleSwingInit, initKandelaarSwing, procGrassWhistleGetInit
    {Z2SE_AL_V_DRINK, -1, "DRINK"},               // commonBottleDrink (WW's drink lines 39 / 40 have no sound)
    {Z2SE_AL_V_DRINK_2, -1, "DRINK_2"},
    {Z2SE_AL_V_DRINK_DAMAGE, 2, "DRINK_DAMAGE"},  // commonBottleDrink (bad soup)
    {Z2SE_AL_V_TIRED_S, 20, "TIRED_S"},           // setTiredVoice (life > 2: as WW's WAITB breath)
    {Z2SE_AL_V_TIRED_L, 21, "TIRED_L"},           // setTiredVoice (life <= 2)
    // damage, death
    {Z2SE_AL_V_DAMAGE_S, 2, "DAMAGE_S"},          // setDashDamage, checkDamageAction, procDamageInit, procCoPolyDamageInit,
                                                  //   procHorseDamageInit
    {Z2SE_AL_V_DAMAGE_L, 3, "DAMAGE_L"},          // procCoLargeDamageInit (thrown out of a catch: muted, below)
    {Z2SE_AL_V_DAMAGE_FREEZE, 2, "DAMAGE_FREEZE"},  // procDamageInit, procCoLargeDamageInit, procCoSwimFreezeReturnInit
    {Z2SE_AL_V_DAMAGE_ELEC, 2, "DAMAGE_ELEC"},      // procCoElecDamageInit (WW's shock line 44 has no sound)
    {Z2SE_AL_V_DAMAGE_COMIC, 3, "DAMAGE_COMIC"},    // procLargeDamageUpInit
    {Z2SE_AL_V_DAMAGE_ON_HORSE, 3, "DAMAGE_ON_HORSE"},  // procHorseHangInit (ww_horse.inc maps it on her)
    {Z2SE_AL_V_CLING_HORSE, 32, "CLING_HORSE"},         // procHorseHang
    {Z2SE_AL_V_RUSH_HORSE, 0, "RUSH_HORSE"},            // setSyncHorse, procHorseRide (spur)
    {Z2SE_AL_V_FALL_MAGMA, -1, "FALL_MAGMA"},          // procCoLavaReturnInit (lava: his puppet's WW lava voice 4 plays,
                                                       //   ww_freezefire.inc)
    {Z2SE_AL_V_FALL_QUICKSAND, 4, "FALL_QUICKSAND"},   // procCoLavaReturnInit (quicksand: WW's lava burn line)
    {Z2SE_AL_V_DIE, 22, "DIE"},                        // procCoDeadInit, procCoFogDeadInit, procCoFogDead
    {Z2SE_AL_V_DIE_SHORT, 23, "DIE_SHORT"},            // procCoDeadInit
    {Z2SE_AL_V_TW_PULL, 3, "TW_PULL"},                 // procCoTwGateInit (dragged into the twilight)
    // events
    {Z2SE_AL_V_APPEARANCE, 28, "APPEARANCE"},  // procBossAtnWaitInit (a boss appears)
    {Z2SE_AL_V_TERRORED, 28, "TERRORED"},      // setScreamWaitAnime
    {Z2SE_AL_V_D_ODOROKU, 28, "D_ODOROKU"},    // (event surprise)
    {Z2SE_AL_V_ENTRANCE, -1, "ENTRANCE"},      // procCoLookAround
    {Z2SE_AL_V_RELAX_A, -1, "RELAX_A"},        // procServiceWait (idle: WW's idle lines 38 / 47 / 48 have no sound)
    {Z2SE_AL_V_RELAX_B, -1, "RELAX_B"},
    {Z2SE_AL_V_RELAX_C, -1, "RELAX_C"},
    {Z2SE_AL_V_TRANSFORM, -1, "TRANSFORM"},    // procCoMetamorphoseInit (ww_wolf.inc maps it in the transformation)
    {Z2SE_AL_V_VS_GND_TUBA_WIN, 1, "VS_GND_TUBA_WIN"},    // setSwordPushAnime (Ganondorf's sword push won)
    {Z2SE_AL_V_VS_GND_TUBA_LOSE, 3, "VS_GND_TUBA_LOSE"},  //   (lost)
    // sumo (ww_sumo.inc maps them in a bout: the same here)
    {Z2SE_AL_V_SUMO_HARITE_ATK, 0, "SUMO_HARITE_ATK"},
    {Z2SE_AL_V_SUMO_TUCKLE_ATK, 1, "SUMO_TUCKLE_ATK"},
    {Z2SE_AL_V_SUMO_PUSH_LAST, 1, "SUMO_PUSH_LAST"},
    {Z2SE_AL_V_SUMO_PUSH, 19, "SUMO_PUSH"},
    {Z2SE_AL_V_SUMO_HOLD_BACK, 19, "SUMO_HOLD_BACK"},
    {Z2SE_AL_V_SUMO_SHIKO, 0, "SUMO_SHIKO"},
    {Z2SE_AL_V_SUMO_HARITE_DMG, 2, "SUMO_HARITE_DMG"},
    {Z2SE_AL_V_SUMO_HOLDED, 2, "SUMO_HOLDED"},
    {Z2SE_AL_V_SUMO_PUSHED_BACK, 2, "SUMO_PUSHED_BACK"},
    {Z2SE_AL_V_SUMO_FALL_LOSE, 3, "SUMO_FALL_LOSE"},
    // TP's cutscene lines: played by the sound tracks of TP's JStudio demo animations (TP Link drawn himself there),
    // not through startCreatureVoice - they never come here; listed so the table covers every id
    {Z2SE_AL_V_D04_SURPRISE_A, 28, "D04_SURPRISE_A"},
    {Z2SE_AL_V_D04_SURPRISE_B, 28, "D04_SURPRISE_B"},
    {Z2SE_AL_V_D04_SURPRISE_C, 28, "D04_SURPRISE_C"},
    {Z2SE_AL_V_D04_SURPRISE_D, 28, "D04_SURPRISE_D"},
    {Z2SE_AL_V_D04_SURPRISE_E, 28, "D04_SURPRISE_E"},
    {Z2SE_AL_V_D11_SURPRISE, 28, "D11_SURPRISE"},
    {Z2SE_AL_V_D15_SURPRISE, 28, "D15_SURPRISE"},
    {Z2SE_AL_V_D20_SURPRISE, 28, "D20_SURPRISE"},
    {Z2SE_AL_V_D04_ATTACKED, 2, "D04_ATTACKED"},
    {Z2SE_AL_V_D19_HIT_SHOULDER, 2, "D19_HIT_SHOULDER"},
    {Z2SE_AL_V_D20_DAMAGE, 2, "D20_DAMAGE"},
    {Z2SE_AL_V_D04_FALL_DOWN_A, 3, "D04_FALL_DOWN_A"},
    {Z2SE_AL_V_D04_FALL_DOWN_B, 3, "D04_FALL_DOWN_B"},
    {Z2SE_AL_V_D18_SCREAM, 3, "D18_SCREAM"},
    {Z2SE_AL_V_D15_RUSH_HORSE, 0, "D15_RUSH_HORSE"},
    {Z2SE_AL_V_D36_SWAY_JUMP, 6, "D36_SWAY_JUMP"},
    {Z2SE_AL_V_D36_JUMP_TO_HORSE, 6, "D36_JUMP_TO_HORSE"},
    {Z2SE_AL_V_D36_SWAY_LAND, 7, "D36_SWAY_LAND"},
    {Z2SE_AL_V_D36_LOOSE_BALANCE, 11, "D36_LOOSE_BALANCE"},
    {Z2SE_AL_V_D36_HANG_HORSE, 32, "D36_HANG_HORSE"},
    {Z2SE_AL_V_D22_PULLOUT, 16, "D22_PULLOUT"},
    {Z2SE_AL_V_CANON_JUMP, 0, "CANON_JUMP"},  // Fyer's cannon, the Sky Cannon fire (a plain SE: the seStart hook below);
                                              //   WW's launch-out yell (procVomitJump_init, as his Goron launch)
    // every other TP Link line (the other D* demo lines: smiles, nods, looks back, laughs, worries; GET_SWL, TAMING,
    // D_ASHIMOTO, D_UNAZUKU) and the wolf's Z2SE_WL_V_*: muted
};

// looping lines (voiceStartLevel, restarted every frame): BITTEN_LOOP (procDkCaught, checkUpperItemAction),
// INSECT_LOOP (setBlendMoveAnime), VS_GND_TUBA_A/B/C (procSwordPush): WW has no looping voice - all muted

const VoiceRow* find_row(u32 tp) {
    for (const VoiceRow& r : kVoices) {
        if (r.tp == tp) return &r;
    }
    return nullptr;
}

bool trace_on() {
    static const bool s_on = std::getenv("ZM_DEV_VOICETRACE") != nullptr;
    return s_on;
}

// dev: a muted id, once each
void trace_muted(u32 tp, const char* name, const char* why, int tpProc) {
    static std::vector<u32> s_seen;
    if (!trace_on() && std::find(s_seen.begin(), s_seen.end(), tp) != s_seen.end()) return;
    if (std::find(s_seen.begin(), s_seen.end(), tp) == s_seen.end()) s_seen.push_back(tp);
    ::zm::dev("voices: TP voice {:#x} {} muted ({}; TP proc {:#x})", tp, name ? name : "?", why, tpProc);
}

}  // namespace

// tp_sumo.cpp's Z2Creature::startCreatureVoice hook, for TP Link's mZ2Link after the context mappers: true = handled
// (his WW voice played instead, or muted) - TP's is not played
bool tp_voice_catch_all(daAlink_c* a, u32 tp, s8 reverb, const Vec* pos) {
    const char* why = nullptr;
    int proc0 = -1;
    if (!ww_link_shown_for_voice(&why, &proc0)) {
        if (trace_on()) ::zm::dev("voices: TP voice {:#x} plays as TP's (WW Link not shown)", tp);
        return false;
    }
    const VoiceRow* r = find_row(tp);
    const char* name = r != nullptr ? r->name : nullptr;
    const int proc = a->mProcID;
    // TP's backflip off Epona (R+A: setHorseGetOff -> procBackJumpInit, in TP's frame on her): his WW backflip
    // (procBackJump_init, voice 7) takes over right after it (ww_horse.inc zm_horse_flip_start) and voices it
    if (why != nullptr && std::strcmp(why, "horse") == 0 && proc == daAlink_c::PROC_BACK_JUMP &&
        (tp == u32(Z2SE_AL_V_BACKTEN) || tp == u32(Z2SE_AL_V_BACKTEN_FREE))) {
        ::zm::dev("voices: TP voice {:#x} {} muted (his WW backflip off her voices it)", tp, name);
        return true;
    }
    // thrown out of a Goron / goat catch (TP's procCoLargeDamageInit in a catch proc's frame): his WW large damage
    // takes it right after (ww_goroncatch.inc zm_goroncatch_after -> procLargeDamage_init, voice 3)
    if ((proc0 == daAlink_c::PROC_GORON_MOVE || proc0 == daAlink_c::PROC_GOAT_CATCH || proc0 == daAlink_c::PROC_GOAT_MOVE) &&
        proc == daAlink_c::PROC_LARGE_DAMAGE) {
        ::zm::dev("voices: TP voice {:#x} {} muted (his WW large damage voices it)", tp, name);
        return true;
    }
    // Underwater death (TP startLinkVoice swaps in-water voices to UNDER_WATER; Iron Boots drowning
    // enters PROC_DEAD on the bottom with Z2SE_AL_V_DIE while underwater): map both to WW voice 23.
    if (proc == daAlink_c::PROC_DEAD) {
        const bool underwater = tp == u32(Z2SE_AL_V_UNDER_WATER) ||
                                (tp == u32(Z2SE_AL_V_DIE) &&
                                 (a->checkNoResetFlg0(daPy_py_c::FLG0_WATER_IN_MOVE) ||
                                  !a->checkNoResetFlg0(daPy_py_c::FLG0_SWIM_UP) ||
                                  (dComIfGp_getOxygenShowFlag() && dComIfGp_getNowOxygen() == 0)));
        if (underwater) {
            ::zm::ww_voice(23, pos, reverb);
            ::zm::dev("voices: TP voice {:#x} {} -> WW voice 23 (underwater death, TP proc {:#x}, {})",
                      tp, name ? name : "?", proc, why ? why : "outside Link's frames");
            return true;
        }
    }
    if (r == nullptr || r->ww < 0) {
        trace_muted(tp, name, r == nullptr ? "no WW voice" : "table: muted", proc);
        return true;
    }
    ::zm::ww_voice(u32(r->ww), pos, reverb);
    ::zm::dev("voices: TP voice {:#x} {} -> WW voice {} (TP proc {:#x}, {})", tp, name, int(r->ww), proc, why ? why : "outside Link's frames");
    return true;
}

// ... and Z2Creature::startCreatureVoiceLevel (TP's looping lines): true = muted
bool tp_voice_level_catch_all(daAlink_c* a, u32 tp) {
    const char* why = nullptr;
    int proc0 = -1;
    if (!ww_link_shown_for_voice(&why, &proc0)) return false;
    static std::vector<u32> s_seen;
    if (std::find(s_seen.begin(), s_seen.end(), tp) == s_seen.end()) {
        s_seen.push_back(tp);
        ::zm::dev("voices: TP looping voice {:#x} muted (no WW looping voice; TP proc {:#x})", tp, int(a->mProcID));
    }
    return true;
}

namespace {
// TP Link's lines started as plain SEs (the cannons' CANON_JUMP): the same, while he is shown
bool on_se_start_impl(Z2SeMgr* m, JAISoundID* id, const Vec* pos, u32 info, s8 reverb, f32 pitch, f32 vol, f32 pan, f32 dolby, u8 u) {
    const u32 v = id != nullptr ? u32(*id) : 0;
    if (v >= u32(Z2SE_AL_V_ATTACK_S) && v <= u32(Z2SE_WL_V_TITLE_HOWL)) {
        daAlink_c* a = daAlink_getAlinkActorClass();
        if (a != nullptr && tp_voice_catch_all(a, v, reverb, pos)) return false;
    }
    return SeMgrStart::g_orig(m, id, pos, info, reverb, pitch, vol, pan, dolby, u);
}

void on_se_start(ModContext*, void* args, void* retval, void*) {
    const bool r = on_se_start_impl(mods::arg<Z2SeMgr*>(args, 0), mods::arg<JAISoundID*>(args, 1), mods::arg<const Vec*>(args, 2),
                                    mods::arg<u32>(args, 3), mods::arg<s8>(args, 4), mods::arg<f32>(args, 5), mods::arg<f32>(args, 6),
                                    mods::arg<f32>(args, 7), mods::arg<f32>(args, 8), mods::arg<u8>(args, 9));
    if (retval) *static_cast<bool*>(retval) = r;
}
}  // namespace

// (tp_sumo.cpp install_sumo_hooks)
void install_voice_se_hook() {
    if (mods::hook::replace<SeMgrStart>(on_se_start) != MOD_OK) mods::log::warn("voices: no Z2SeMgr::seStart hook");
}

}  // namespace zm

// Horseback story parts as WW Link (EPONA2, 2026-11-21): lab-only helpers on TP's side (TP's actors). All off by
// default; each one only shortens a part that needs a player's skill - TP's own end events and story bits still run.
//
//   ZM_DEV_GOATSIN=s   goat herding (F_SP00 layer 4 / 5): s seconds after Link is on Epona in the herding, the goats
//                      still out run into the barn on their own, one every half second: TP's own daCow_c::action_enter
//                      (they count themselves in with TP's setEnterCount, GOAT IN!, and the last one ends TP's herding:
//                      Fado's cutEndBullRunning). Herding a few goats by hand first is the real game.
//   ZM_DEV_TMPBITS=n,n TP's temporary event flags n on (daNpcT_onTmpBit numbers, decimal), once, on Link's first frame:
//                      what the story's own events set before a part starts (175 = day-1 herding started by Fado's talk).
//   ZM_DEV_GANONHP=n   Ganondorf's horseback phase (D_MN09B): his health set to n once (TP: 100) while Link rides - fewer
//                      stunned sword hits before TP's own end of the chase (ACTION_HEND). The hits themselves stay real.
//   ZM_DEV_KBCHASE=n   the Bulblin chase (F_SP102 layer 0): King Bulblin needs n more hits (TP: 8, e_rd lap_num) - the rest
//                      of TP's chase (his faint, KIBA_END, the jump onto the bridge, joust 1) as TP's.
//   pad script "t=T auto joust MSms" (devpad.cpp): a reactive pilot for King Bulblin's jousts - pulls Epona aside as his
//                      boar comes (TP's Dodge), presses B as he passes beside her (TP's Cut). Only the pad: TP's rules decide.

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "mod.hpp"

#include "d/d_com_inf_game.h"
#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_cow.h"
#include "d/actor/d_a_e_wb.h"
#include "d/actor/d_a_horse.h"
#include "d/d_meter2_info.h"
#include "d/actor/d_a_npc.h"
#include "f_op/f_op_actor_iter.h"
#include "f_op/f_op_actor_mng.h"

namespace ww {

namespace {
// TP's barn mouth (d_a_cow.cpp pen_pos / pen_dir: the goats run in along pen_dir)
const cXyz kPenPos(-10200.0f, 15000.0f, -20246.0f);
constexpr s16 kPenDir = -0x4000;

// a goat inside the barn already (d_a_cow.cpp checkCowInOwn: over 250 in along pen_dir)
bool goat_in_barn(const daCow_c* c) {
    const cXyz d = c->current.pos - kPenPos;
    const f32 in = d.x * cM_ssin(kPenDir) + d.z * cM_scos(kPenDir);
    return in > 200.0f;
}

daCow_c* s_next = nullptr;
int find_goat_out(void* p, void*) {
    fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
    if (fopAcM_GetName(ac) != fpcNm_COW_e) return 0;
    daCow_c* c = static_cast<daCow_c*>(ac);
    if (goat_in_barn(c) || c->checkProcess(&daCow_c::action_enter)) return 0;
    s_next = c;
    return 1;
}
}  // namespace

namespace {
fopAc_ac_c* s_king = nullptr;
int find_king(void* p, void*) {
    fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
    if (fopAcM_GetName(ac) != fpcNm_E_WB_e || reinterpret_cast<e_wb_class*>(ac)->leader == 0) return 0;
    s_king = ac;
    return 1;
}
}  // namespace

namespace {
fopAc_ac_c* s_ganon = nullptr;
int find_ganon(void* p, void*) {
    fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
    if (fopAcM_GetName(ac) != fpcNm_B_GND_e) return 0;
    s_ganon = ac;
    return 1;
}
}  // namespace

// every frame (ww_horse.inc zm_horse_lab)
void zm_hstory_tp_lab(::daAlink_c* a) {
    static const int s_ganonHp = [] { const char* v = std::getenv("ZM_DEV_GANONHP"); return v ? std::atoi(v) : -1; }();
    if (static bool s_hpDone = false; s_ganonHp > 0 && !s_hpDone && a != nullptr && a->checkHorseRide() &&
                                      std::strcmp(dComIfGp_getStartStageName(), "D_MN09B") == 0) {
        s_ganon = nullptr;
        fopAcIt_Executor((fopAcIt_ExecutorFunc)find_ganon, nullptr);
        if (s_ganon != nullptr && s_ganon->health == 100) {
            s_ganon->health = s16(s_ganonHp);
            s_hpDone = true;
            ::zm::dev("lab GANONHP: Ganondorf's health {} (TP 100)", s_ganonHp);
        }
    }
    static const int s_kbChase = [] { const char* v = std::getenv("ZM_DEV_KBCHASE"); return v ? std::atoi(v) : -1; }();
    if (static bool s_kbDone = false; s_kbChase > 0 && !s_kbDone && a != nullptr && std::strcmp(dComIfGp_getStartStageName(), "F_SP102") == 0) {
        s_king = nullptr;
        fopAcIt_Executor((fopAcIt_ExecutorFunc)find_king, nullptr);
        if (s_king != nullptr && reinterpret_cast<e_wb_class*>(s_king)->leader == 1 /* LEADER_B_WAIT: the chase */) {
            reinterpret_cast<e_wb_class*>(s_king)->lap_num = s8(8 - s_kbChase);
            s_kbDone = true;
            ::zm::dev("lab KBCHASE: King Bulblin needs {} more hits (TP 8)", s_kbChase);
        }
    }
    // (dev: Ganondorf's health as it changes - TP's hits on him)
    if (static int s_hp = -999; s_ganon != nullptr || std::strcmp(dComIfGp_getStartStageName(), "D_MN09B") == 0) {
        s_ganon = nullptr;
        fopAcIt_Executor((fopAcIt_ExecutorFunc)find_ganon, nullptr);
        if (s_ganon != nullptr && s_ganon->health != s_hp) {
            ::zm::dev("story: Ganondorf health {} -> {}", s_hp, int(s_ganon->health));
            s_hp = s_ganon->health;
        }
    }
    if (static bool s_tmpDone = false; !s_tmpDone && a != nullptr) {
        s_tmpDone = true;
        if (const char* v = std::getenv("ZM_DEV_TMPBITS")) {
            for (const char* p = v; p && *p;) {
                daNpcT_onTmpBit(u32(std::strtoul(p, nullptr, 10)));
                p = std::strchr(p, ',');
                if (p) p++;
            }
            ::zm::dev("lab: TP temporary event flags {} on", v);
        }
    }
    // (dev: TP Link's DASHHBSUP upper animation on her - the Whoop / sword up - in TP Link labs too, for comparisons)
    if (static bool s_up = false; a != nullptr && a->checkHorseRide() && a->checkHorseSwordUpAnime() != s_up) {
        s_up = !s_up;
        ::zm::dev("tp: DASHHBSUP {} (TP equip {:#x})", s_up ? "on" : "off", int(a->mEquipItem));
    }
    // (dev: TP's King Bulblin / escort story bits as they change - e_wb / e_rd: 85 joust 1 won, 86 / 87 later fights,
    // 88 = M_055 a joust hit landed, 90 the Bulblin camp)
    if (static u32 s_kb = 0xFFFFFFFF; a != nullptr) {
        u32 now = 0;
        for (int i = 85; i <= 90; i++) now |= dComIfGs_isEventBit(dSv_event_flag_c::saveBitLabels[i]) ? 1u << (i - 85) : 0u;
        if (now != s_kb) {
            ::zm::dev("story: King Bulblin bits saveBitLabels 85..90 = {:06b} (bit 0 = 85)", now);
            s_kb = now;
        }
    }
    // (dev: TP's ranch story flags as they change - the herding / fence parts' own events set them)
    if (static u32 s_ranch = 0xFFFFFFFF; a != nullptr && std::strcmp(dComIfGp_getStartStageName(), "F_SP00") == 0) {
        u32 now = 0;
        for (u32 i = 175; i <= 182; i++) now |= daNpcT_chkTmpBit(i) ? 1u << (i - 175) : 0u;
        if (now != s_ranch) {
            ::zm::dev("story: ranch tmp flags T_0175..T_0182 = {:08b} (bit 0 = 175)", now);
            s_ranch = now;
        }
    }
    static const int s_goatsIn = [] { const char* v = std::getenv("ZM_DEV_GOATSIN"); return v ? std::atoi(v) * 30 : -1; }();
    if (s_goatsIn >= 0 && a != nullptr && daAlink_c::checkCowGame()) {
        static int s_frames = 0, s_sent = 0;
        // (only while the herding runs: not in Fado's talks, nor before his start talk ends)
        if (a->checkHorseRide() && !dComIfGp_event_runCheck() && ++s_frames > s_goatsIn && s_frames % 15 == 0) {
            s_next = nullptr;
            fopAcIt_Executor((fopAcIt_ExecutorFunc)find_goat_out, nullptr);
            if (s_next != nullptr) {
                // (just outside the barn mouth, facing in: TP's enter run takes it the rest of the way)
                const cXyz p(kPenPos.x - 300.0f * cM_ssin(kPenDir), kPenPos.y + 60.0f, kPenPos.z - 300.0f * cM_scos(kPenDir));
                s_next->current.pos = s_next->old.pos = p;
                s_next->current.angle.y = s_next->shape_angle.y = kPenDir;
                s_next->mSavedAngle.y = kPenDir;
                s_next->setProcess(&daCow_c::action_enter, 0);
                ::zm::dev("lab GOATSIN: goat {} sent into the barn (count {} / {})", ++s_sent, int(dMeter2Info_getNowCount()),
                          int(dMeter2Info_getMaxCount()));
            }
        }
    }
}


// devpad.cpp "auto NAME" lines: a reactive pad pilot. hx / hy = the stick relative to Epona's heading; buttons added to hold.
// False: no stick from the pilot this frame.
bool zm_pad_auto(const char* name, unsigned& hold, float& hx, float& hy) {
    ::daAlink_c* a = daAlink_getAlinkActorClass();
    daHorse_c* h = dComIfGp_getHorseActor();
    const bool chase = std::strcmp(name, "chase") == 0;
    if (a == nullptr || h == nullptr || (std::strcmp(name, "joust") != 0 && !chase)) return false;
    s_king = nullptr;
    fopAcIt_Executor((fopAcIt_ExecutorFunc)find_king, nullptr);
    hx = 0.0f;
    hy = 1.0f;
    if (s_king == nullptr) return true;
    // King Bulblin from Epona: ahead / to her left (+x) in her frame
    const cXyz d = s_king->current.pos - h->current.pos;
    const s16 y = h->shape_angle.y;
    const f32 fwd = d.x * cM_ssin(y) + d.z * cM_scos(y);
    const f32 left = d.x * cM_scos(y) - d.z * cM_ssin(y);
    static int s_t = 0;
    s_t++;
    if (chase) {  // ("auto chase": after King Bulblin - steered to ride beside him, his right side; spurred; B beside him)
        const s16 ky = s_king->shape_angle.y;
        const cXyz aim = s_king->current.pos + cXyz(-cM_scos(ky), 0.0f, cM_ssin(ky)) * 260.0f;  // (his right)
        const cXyz da = aim - h->current.pos;
        const f32 afwd = da.x * cM_ssin(y) + da.z * cM_scos(y), aleft = da.x * cM_scos(y) - da.z * cM_ssin(y);
        const f32 ang = std::atan2(aleft, std::max(1.0f, afwd));
        hx = std::clamp(-ang * 1.5f, -1.0f, 1.0f);
        if ((s_t % 60) == 0) hold |= PAD_BUTTON_A;
        if (d.abs() < 520.0f && (s_t % 10) == 0) hold |= PAD_BUTTON_B;
        if ((s_t % 30) == 0) ::zm::dev("auto chase: King Bulblin {:.0f} ahead, {:.0f} left; Epona at ({:.0f}, {:.0f}) speed {:.1f}", fwd, left,
                                       h->current.pos.x, h->current.pos.z, h->speedF);
        return true;
    }
    // (lab ZM_DEV_JOUSTPILOT=from,to,stick,cutFrom,counter: steer away from him while he is from..to ahead - his boar
    // follows her side to side with a lag while far, TP e_wb - then back the other way (counter) to straighten up, and
    // B while he is within cutFrom ahead or beside)
    static f32 s_p[5] = {1300.0f, 450.0f, 1.0f, 600.0f, 0.6f};
    if (static bool s_read = false; !s_read) {
        s_read = true;
        if (const char* v = std::getenv("ZM_DEV_JOUSTPILOT")) std::sscanf(v, "%f,%f,%f,%f,%f", &s_p[0], &s_p[1], &s_p[2], &s_p[3], &s_p[4]);
    }
    static f32 s_side = 1.0f;  // (+1: aside to her right, away from him)
    // (the side: toward the middle of the way - her right, turned to the world, against where she is from the middle of
    // the narrow bridge she starts on: his boar comes down its middle line, x 34800 on the Bridge of Eldin)
    if (fwd > s_p[0] + 500.0f) {
        const f32 rightX = -cM_scos(y);
        // (the bridge's middle line: Bridge of Eldin x 34800 in F_SP102, Great Bridge of Hylia x -93700 in F_SP121)
        const f32 midX = std::strcmp(dComIfGp_getStartStageName(), "F_SP121") == 0 ? -93700.0f : 34800.0f;
        s_side = (midX - h->current.pos.x) * rightX >= 0.0f ? 1.0f : -1.0f;
    }
    if (fwd > s_p[1] && fwd < s_p[0]) hx = s_side * s_p[2];
    else if (fwd > -300.0f && fwd <= s_p[1]) hx = -s_side * s_p[4];
    if (fwd > -250.0f && fwd < s_p[3] && std::fabs(left) < 900.0f && (s_t % 8) == 0) hold |= PAD_BUTTON_B;
    if ((s_t % 30) == 0 || (fwd > -400.0f && fwd < 3000.0f && (s_t % 3) == 0))
        ::zm::dev("auto joust: King Bulblin {:.0f} ahead, {:.0f} left; Epona x {:.0f} speed {:.1f} yaw {:#x}; stick {:.1f}{}", fwd, left,
                  h->current.pos.x, h->speedF, u16(h->shape_angle.y), hx, (hold & PAD_BUTTON_B) ? " B" : "");
    return true;
}

}  // namespace ww

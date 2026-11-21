// Horseback story parts as WW Link (EPONA2, 2026-11-21): lab-only helpers on TP's side (TP's actors). All off by
// default; each one only shortens a part that needs a player's skill - TP's own end events and story bits still run.
//
//   ZM_DEV_GOATSIN=s   goat herding (F_SP00 layer 4 / 5): s seconds after Link is on Epona in the herding, the goats
//                      still out run into the barn on their own, one every half second: TP's own daCow_c::action_enter
//                      (they count themselves in with TP's setEnterCount, GOAT IN!, and the last one ends TP's herding:
//                      Fado's cutEndBullRunning). Herding a few goats by hand first is the real game.
//   ZM_DEV_TMPBITS=n,n TP's temporary event flags n on (daNpcT_onTmpBit numbers, decimal), once, on Link's first frame:
//                      what the story's own events set before a part starts (175 = day-1 herding started by Fado's talk).
//   pad script "t=T auto joust MSms" (devpad.cpp): a reactive pilot for King Bulblin's jousts - pulls Epona aside as his
//                      boar comes (TP's Dodge), presses B as he passes beside her (TP's Cut). Only the pad: TP's rules decide.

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

// every frame (ww_horse.inc zm_horse_lab)
void zm_hstory_tp_lab(::daAlink_c* a) {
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

namespace {
fopAc_ac_c* s_king = nullptr;
int find_king(void* p, void*) {
    fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(p);
    if (fopAcM_GetName(ac) != fpcNm_E_WB_e || reinterpret_cast<e_wb_class*>(ac)->leader == 0) return 0;
    s_king = ac;
    return 1;
}
}  // namespace

// devpad.cpp "auto NAME" lines: a reactive pad pilot. hx / hy = the stick relative to Epona's heading; buttons added to hold.
// False: no stick from the pilot this frame.
bool zm_pad_auto(const char* name, unsigned& hold, float& hx, float& hy) {
    ::daAlink_c* a = daAlink_getAlinkActorClass();
    daHorse_c* h = dComIfGp_getHorseActor();
    if (a == nullptr || h == nullptr || std::strcmp(name, "joust") != 0) return false;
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
    if (fwd > 0.0f && fwd < 2600.0f) {  // (aside: his boar passes ~350 from her side)
        const f32 k = std::max(0.0f, (350.0f - std::fabs(left)) / 350.0f);
        hx = (left > 0.0f ? -0.7f : 0.7f) * k;
    }
    if (fwd > -250.0f && fwd < 900.0f && std::fabs(left) < 900.0f && (s_t % 8) == 0) hold |= PAD_BUTTON_B;
    if ((s_t % 30) == 0) ::zm::dev("auto joust: King Bulblin {:.0f} ahead, {:.0f} left, stick {:.1f}", fwd, left, hx);
    return true;
}

}  // namespace ww

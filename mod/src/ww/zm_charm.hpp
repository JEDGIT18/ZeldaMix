// The Hero's Charm's boss bar: each TP boss fight's real progress (ww/tp_charm_boss.cpp), read by ww/tp_charm.cpp.
#pragma once

#include "dolphin/types.h"

class fopAc_ac_c;

namespace zm {

struct CharmBoss {
    f32 fill = 1.0f;      // 1 untouched .. 0 beaten
    bool begun = true;    // its intro / opening demo is over (WW shows the bar only then)
    bool beaten = false;  // its defeat started (the bar goes)
    bool arena = true;    // Link is in its fight area
    char src[96] = {};    // (trace: the TP values read)
};

int charm_boss_rank(s16 name);                    // its place in the boss list, or -1
bool charm_boss_info(fopAc_ac_c* a, CharmBoss* o);  // false: not a fighting boss actor
void charm_boss_poke(fopAc_ac_c* a);               // lab: one more step of its TP counter

}  // namespace zm

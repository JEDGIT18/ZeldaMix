// The Hero's Charm's boss bar: each TP boss fight's real progress
// (ww/tp_charm_boss.cpp), read by ww/tp_charm.cpp; and the Hero's Charm's own
// calls (ww/tp_charm.cpp).
#ifndef ZELDAMIX_WW_ZM_CHARM_H_
#define ZELDAMIX_WW_ZM_CHARM_H_

#include "dolphin/types.h"

class fopAc_ac_c;
class dMeter2Draw_c;

namespace zm {

// One boss fight's state as the boss bar shows it (filled by charm_boss_info).
struct CharmBoss {
  f32 fill = 1.0f;  // 1 untouched .. 0 beaten
  // its intro / opening demo is over (WW shows the bar only then)
  bool begun = true;
  bool beaten = false;  // its defeat started (the bar goes)
  bool arena = true;    // Link is in its fight area
  char src[96] = {};    // (trace: the TP values read)
};

int charm_boss_rank(s16 name);  // its place in the boss list, or -1
// false: not a fighting boss actor
bool charm_boss_info(fopAc_ac_c* a, CharmBoss* o);
void charm_boss_poke(fopAc_ac_c* a);  // lab: one more step of its TP counter

// The Hero's Charm itself (ww/tp_charm.cpp).
// The Hero's Charm owned and worn (WW dComIfGs_isCollect(4, 1)).
bool heros_charm_worn();
// His X / Y button `btn` pressed: toggles the charm (0), or -1 (not the
// charm).
int heros_charm_button(u8 btn);
// WW's mask on his head now (worn, WW Link, no TP demo actor: WW checkMaskDraw)
bool heros_charm_mask_shown();
// The Hero's Charm, once a frame (enemy health, its bars' fades).
void heros_charm_frame();
void heros_charm_draw(dMeter2Draw_c* d);  // its WWHD enemy / boss bars

}  // namespace zm

#endif  // ZELDAMIX_WW_ZM_CHARM_H_

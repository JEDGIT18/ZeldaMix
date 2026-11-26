// The Hero's Charm's boss bar: each TP boss fight's real progress
// (ww_link/ww_items/heros_charm_boss_bar.cc), read by
// ww_link/ww_items/heros_charm.cc; and the Hero's Charm's own calls
// (ww_link/ww_items/heros_charm.cc).
#ifndef ZELDAMIX_WW_LINK_WW_ITEMS_HEROS_CHARM_H_
#define ZELDAMIX_WW_LINK_WW_ITEMS_HEROS_CHARM_H_

#include "dolphin/types.h"

class fopAc_ac_c;
class dMeter2Draw_c;

namespace zm {

// One boss fight's state as the boss bar shows it (filled by CharmBossInfo).
struct CharmBoss {
  f32 fill = 1.0f;  // 1 untouched .. 0 beaten
  // its intro / opening demo is over (WW shows the bar only then)
  bool begun = true;
  bool beaten = false;  // its defeat started (the bar goes)
  bool arena = true;    // Link is in its fight area
  char src[96] = {};    // (trace: the TP values read)
};

int CharmBossRank(s16 name);  // its place in the boss list, or -1
// false: not a fighting boss actor
bool CharmBossInfo(fopAc_ac_c* a, CharmBoss* o);
void CharmBossPoke(fopAc_ac_c* a);  // lab: one more step of its TP counter

// The Hero's Charm itself (ww_link/ww_items/heros_charm.cc).
// The Hero's Charm owned and worn (WW dComIfGs_isCollect(4, 1)).
bool HerosCharmWorn();
// His X / Y button `btn` pressed: toggles the charm (0), or -1 (not the
// charm).
int HerosCharmButton(u8 btn);
// WW's mask on his head now (worn, WW Link, no TP demo actor: WW checkMaskDraw)
bool HerosCharmMaskShown();
// The Hero's Charm, once a frame (enemy health, its bars' fades).
void HerosCharmFrame();
void HerosCharmDraw(dMeter2Draw_c* d);  // its WWHD enemy / boss bars

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_WW_ITEMS_HEROS_CHARM_H_

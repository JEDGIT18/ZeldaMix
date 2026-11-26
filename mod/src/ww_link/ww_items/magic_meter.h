// WW Link's magic meter (magic stage; ww_link/ww_items/magic_meter.cc).
//
// State = TP's own, unused save fields (dSv_player_status_a_c, saved/loaded
// with the TP save as is):
//   mMaxMagic (0 = no magic yet, 16, 32 with WW's upgrade), mMagic,
//   mMagicFlag bit 0 ("magic use" flag).
// WW's code spends and fills magic the WW way, through TP's same-name calls:
//   dComIfGs_getMagic() / dComIfGs_getMaxMagic()  read the save
//   dComIfGp_setItemMagicCount(+-n)               queue a change (WW: -1
//                                                 Deku Leaf, -2 Hurricane
//                                                 Spin...)
//   dComIfGp_setItemMaxMagicCount(+n)             queue a max change
// The queued counts are applied once a frame by the meter (WW's
// dMeter_magicMove rules), see magic_meter.cc.
#ifndef ZELDAMIX_WW_LINK_WW_ITEMS_MAGIC_METER_H_
#define ZELDAMIX_WW_LINK_WW_ITEMS_MAGIC_METER_H_

#include "mods/api.h"

namespace zm {
// The first magic item gives magic (WW item_func_deku_leaf: max 16, full) -
// TP's own dComIfGs_onGetMagicUseFlag does exactly that and sets its magic-use
// flag. No-op once given.
void MagicGrant();
// WW's magic upgrade (item_func_max_mp_up1: max +32, capped at 32 = double);
// grants first if needed.
void MagicUpgrade();
// Magic has been given (max != 0): the meter shows, magic jars can drop (WW
// check_itemno).
bool MagicGranted();
// The meter's shown value (WW mItemNowMagicCount: moves toward the save value
// while it fills/drains).
int MagicShown();
// The Hurricane Spin (WW event bit 0B20, read by WW's spin charge): learned =
// one save bit (magic_meter.cc). HurricaneGrant() is the call for whatever
// teaches it (the Hero's Shade lessons later); lab ZM_DEV_HURRICANE=1.
void HurricaneGrant();
// Returns whether the Hurricane Spin is learned (its save bit is set).
bool HurricaneLearned();

// Installs the hooks of WW Link's magic (the meter, its jars, TP's item calls).
ModResult InstallMagicHooks(ModError* error);

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_WW_ITEMS_MAGIC_METER_H_

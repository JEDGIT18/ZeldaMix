// The WW item ring (ww_link/ww_items/item_ring.cc): Wind Waker-only items on a
// second page of TP's item ring.
//
// HOW AN ITEM AGENT USES IT
//  - Give an item: zm::WwItemGrant(zm::kRingDekuLeaf) (Hero's Shade lessons,
//    lab ZM_DEV_WWITEMS) Owned = TP's own "item got" bit
//    (dSv_player_get_item_c, saved per file) of the item's TP number below:
//    numbers 0xD8-0xDF are TP's unused NOENTRY_216-223, so nothing in TP or
//    Dusklight reads those bits.
//  - What X / Y hold: zm::WwRingSelect(btn) = TP's
//    dComIfGp_getSelectItem(btn), or kTpBowFire / Ice / Light when the bow is
//    combined with that WW arrow on the button (TP's own Bow + Bomb Bag
//    combine, R in the ring). ww::dComIfGp_getSelectItem (ww_engine_calls.inc)
//    maps that value through sheets/items.json to WW's item number: a row
//    switches on when its status is no longer "planned" (until then the item
//    does nothing on X / Y; a combined arrow fires the bow's normal arrows).
//  - TP's own code sees a WW item on X / Y as an item it can't use
//    (daAlink_c::checkNewItemChange: nothing), and the bow with a WW arrow as
//    the plain bow (TP Link: normal arrows).
#ifndef ZELDAMIX_WW_LINK_WW_ITEMS_ITEM_RING_H_
#define ZELDAMIX_WW_LINK_WW_ITEMS_ITEM_RING_H_

#include <cstdint>

#include "mods/api.h"

namespace zm {

// The ring's items; item n has TP number kTpRingItem0 + n and slot
// kRingSlot0 + n. kRingCount: how many there are.
enum WwRingItem : int {
  kRingDekuLeaf,
  kRingSkullHammer,
  kRingFireArrow,
  kRingIceArrow,
  kRingLightArrow,
  kRingTelescope,
  kRingGrapplingHook,
  kRingHerosCharm,
  kRingCount
};

// TP item numbers of the ring's items (TP's NOENTRY_216..223) and of the bow
// combined with a magic arrow (NOENTRY_225..227): sheets/items.json
// tp_item_enum
inline constexpr std::uint8_t kTpRingItem0 = 0xD8;
inline constexpr int kTpDekuLeaf = 0xD8, kTpSkullHammer = 0xD9,
                     kTpFireArrow = 0xDA, kTpIceArrow = 0xDB,
                     kTpLightArrow = 0xDC, kTpTelescope = 0xDD,
                     kTpGrapplingHook = 0xDE, kTpHerosCharm = 0xDF;
inline constexpr int kTpBowFire = 0xE1, kTpBowIce = 0xE2, kTpBowLight = 0xE3;
// Their save "slots" (X / Y select index): 0x18 + item, past TP's 24 (TP's
// getItem returns NONE there, so a save used without the mod just loses them
// from X / Y)
inline constexpr std::uint8_t kRingSlot0 = 0x18;

// Whether he owns a ring item (its item-got bit); false for numbers out of
// range.
bool WwItemOwned(int item);  // WwRingItem
// Gives a ring item; the Deku Leaf also brings the magic meter if he has none.
void WwItemGrant(int item);
// Takes a ring item away, off X / Y too.
void WwItemTake(int item);
// He owns at least one ring item.
bool WwRingAnyOwned();
std::uint8_t WwRingSelect(int btn);  // see above (btn 0 = X, 1 = Y)
// the WW arrow combined with the bow on btn (kRingFireArrow..), or -1
int WwRingArrow(int btn);

// Installs the hooks of the WW item ring.
ModResult InstallRingHooks(ModError* error);

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_WW_ITEMS_ITEM_RING_H_

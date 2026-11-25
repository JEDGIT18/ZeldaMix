// The WW item ring (user design 2026-10-23, memory zeldamix-ww-ring): Wind
// Waker-only items on a second page of TP's item ring (d_menu_ring.cpp), API in
// ww/zm_ww_ring.hpp.
//
// Pages: Z (TP's ring doesn't use Z: d_menu_ring.cpp reads stick, L, X, Y, R,
// A, B, up / down) flips the open ring between TP's items and the WW items: the
// ring fades out as TP's own closing does (isClose, origin 0xFF: no slide), is
// rebuilt in place for the other page (TP's own constructor, so TP's art,
// rotation, L + stick direct select, X / Y set, R combine and the item names
// all work unchanged) and fades in (isOpen). The ring reopens on the last page
// used (user pick 2026-10-30). With no WW item owned (or while TP Link plays:
// Switch Link) it opens on TP's page, Z does nothing and the hint is hidden.
//
// How the WW page reaches TP's ring code: TP builds the ring from the save's
// line-up (dSv_player_item_c:: getLineUpItem) and reads each slot's item
// (getItem). While the WW page is up, the line-up lists the owned WW items as
// save "slots" 0x18 + n (past TP's 24), and getItem answers those slots with
// the item's TP number 0xD8 + n (TP's unused NOENTRY_216..223) everywhere, so X
// / Y keep a WW item after the ring closes (TP's select index = that slot,
// saved with the file; without the mod TP's getItem returns NONE there and TP
// clears the button). Ownership = TP's own "item got" bit of that number
// (dComIfGs_onItemFirstBit), single bits.
//
// Look: TP's ring, with Wind Waker HD's own icons (hd/item_icons.cpp: 48x48 CI8
// converted from the dump into icons/*.bti; the arrows without WWHD's tile,
// user pick) put where TP reads its icons (dMeter2Info_readItemTexture: ring, X
// / Y HUD, explanations), the item names (TP's message ids 0x165 + item would
// be other text) and, on A, TP's info window with WW's own item text
// (icons/*.txt from WWHD's messages).
//
// Magic arrows: R on Fire / Ice / Light Arrows combines it with the bow on X /
// Y exactly as TP combines bombs (setMixItem: select = the arrow's slot, mix =
// the bow's slot 4; R on the combined arrow again splits it). TP's own code
// keeps seeing the plain bow there (TP Link fires normal arrows); WW Link's
// code reads ww_ring_select(): kTpBowFire / Ice / Light, mapped by
// sheets/items.json once MAGICARROWS builds them. The X / Y HUD shows the
// Hero's Bow icon with that arrow's tile.
//
// Lab: ZM_DEV_WWITEMS=all | comma list of
// deku_leaf,skull_hammer,fire_arrow,ice_arrow,light_arrow,telescope,
//      grappling_hook,heros_charm   gives those items (their bits) once the
//                                   game runs
//      ZM_DEV_WWITEMS_X / _Y=name   and puts that one on X / Y
//      ZM_DEV_RINGPANES=1   dumps the ring screens' panes to dev.log when the
//                           ring opens
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/d_com_inf_game.h"
#include "d/d_item_data.h"
#include "d/d_menu_item_explain.h"
#include "d/d_msg_string.h"
#include "d/d_menu_ring.h"
#include "d/d_menu_window.h"
#include "d/d_meter2.h"
#include "d/d_meter2_draw.h"
#include "d/d_meter2_info.h"
#include "d/d_meter_button.h"
#include "d/d_pane_class.h"
#include "d/d_save.h"
#include "d/actor/d_a_alink.h"
#include "JSystem/J2DGraph/J2DGrafContext.h"
#include "JSystem/J2DGraph/J2DPicture.h"
#include "JSystem/J2DGraph/J2DScreen.h"
#include "JSystem/J2DGraph/J2DTextBox.h"
#include "Z2AudioLib/Z2AudioMgr.h"
#include "m_Do/m_Do_controller_pad.h"
#include "m_Do/m_Do_ext.h"
#include "ww/zm_magic.hpp"
#include "ww/zm_ww_ring.hpp"

DEFINE_HOOK(&dSv_player_item_c::getItem, RingGetItem);
// (dSv_player_item_c::getLineUpItem did not resolve)
DEFINE_HOOK_SYMBOL("dComIfGs_getLineUpItem", u8(int), RingLineUp);
DEFINE_HOOK(&dMw_c::ring_move_proc, RingMoveProc);
DEFINE_HOOK(&dMw_c::dMw_ring_create, RingCreate);
DEFINE_HOOK(&dMw_c::dMw_ring_delete, RingDelete);
DEFINE_HOOK(&dMenu_Ring_c::setNameString, RingName);
DEFINE_HOOK(&dMenu_Ring_c::setItem, RingSetItem);
DEFINE_HOOK(&dMenu_Ring_c::setMixItem, RingMix);
DEFINE_HOOK(&dMenu_Ring_c::isMixItemOn, RingMixOn);
DEFINE_HOOK(&dMenu_ItemExplain_c::draw, ExplainDraw);
DEFINE_HOOK(&dMenu_Ring_c::_draw, RingDraw);
DEFINE_HOOK(dMeter2Info_readItemTexture, ReadItemTex);
DEFINE_HOOK(dMeter2Info_setItemColor, SetItemColor);
DEFINE_HOOK(dComIfGp_getSelectItem, GetSelectItem);
DEFINE_HOOK(&dMeter2_c::moveButtonXY, MeterMoveXY);
DEFINE_HOOK(&dMeter2Draw_c::drawButtonXY, MeterDrawXY);
DEFINE_HOOK_SYMBOL("daAlink_c::checkNewItemChange", int(daAlink_c*, u8),
                   AlinkNewItem);
#include "ww/player_tu.hpp"
#include "ww/zm_charm.hpp"
#include "ww/tp_hooks.hpp"

namespace zm {

namespace {
constexpr u8 kNone = dItemNo_NONE_e;  // TP's "no item" (and "no slot")
// A WW ring item's names and icon.
struct RingItemInfo {
  const char* id;    // lab name
  const char* name;  // Wind Waker's name for it (ring label)
  const char* icon;  // icons/<icon>.bti
};
// The WW ring items, in WwRingItem order (zm_ww_ring.hpp).
constexpr RingItemInfo kInfo[kRingCount] = {
    {"deku_leaf", "Deku Leaf", "ww_deku_leaf"},
    {"skull_hammer", "Skull Hammer", "ww_skull_hammer"},
    {"fire_arrow", "Fire Arrows", "ww_fire_arrow"},
    {"ice_arrow", "Ice Arrows", "ww_ice_arrow"},
    {"light_arrow", "Light Arrows", "ww_light_arrow"},
    {"telescope", "Telescope", "ww_telescope"},
    {"grappling_hook", "Grappling Hook", "ww_grappling_hook"},
    {"heros_charm", "Hero's Charm", "ww_heros_charm"},
};
// The icons of the bow combined with Fire / Ice / Light Arrows (kTpBowFire..).
constexpr const char* kBowIcon[3] = {"ww_bow_fire", "ww_bow_ice",
                                     "ww_bow_light"};

int g_page = 0;  // 0 TP's items, 1 the WW items (while a ring is up)
// the page the ring reopens on (user picks 2026-10-30: last page used, kept
// across save and reload): one bit of the save's dSv_player_status_a_c::unk29
// (0x1D), which TP zeroes on a new game and never reads; bit 0 is Switch Link's
// (ww_linkswitch.inc), bit 1 is this
u8& page_save_byte() {
  return g_dComIfG_gameInfo.info.getPlayer().getPlayerStatusA().unk29;
}
int last_page() { return (page_save_byte() >> 1) & 1; }
void set_last_page(int page) {
  if (page) {
    page_save_byte() |= 2;
  } else {
    page_save_byte() &= static_cast<u8>(~2);
  }
}
int g_flip = 0;  // 0 none, 1 fading out, 2 fading in
// The WW arrow on X / Y at the last HUD move (ww_ring_arrow; -2: not read
// yet), to have TP redraw a button when it changes.
int g_last_arrow[2] = {-2, -2};
// the Hero's Charm worn last frame (its X / Y icon changes with it)
int g_last_charm = -1;

bool is_ring_slot(int slot) {
  return slot >= kRingSlot0 && slot < kRingSlot0 + kRingCount;
}
// Returns the ring item whose TP number is `item_no`, or -1.
int ring_item_of_number(int item_no) {
  return item_no >= kTpRingItem0 && item_no < kTpRingItem0 + kRingCount
             ? item_no - kTpRingItem0
             : -1;
}
bool is_arrow_item(int ring_item) {
  return ring_item >= kRingFireArrow && ring_item <= kRingLightArrow;
}

// ---- icons (read once from the HD cache into plain memory; copied into TP's
// 0xC00 icon buffers) ----
// Returns icons/<name>.bti's bytes; empty when missing or over 0xC00 bytes.
const std::vector<u8>& icon(const char* name) {
  static std::vector<std::pair<std::string, std::vector<u8>>> s_cache;
  for (auto& e : s_cache) {
    if (e.first == name) {
      return e.second;
    }
  }
  std::vector<u8> d;
  if (std::FILE* f = std::fopen(
          (hd_cache_dir() + "/icons/" + name + ".bti").c_str(), "rb")) {
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);  // NOLINT(runtime/int): std::ftell's type
    std::fseek(f, 0, SEEK_SET);
    if (n > 0 && n <= 0xC00) {
      d.resize(static_cast<size_t>(n));
      if (std::fread(d.data(), 1, d.size(), f) != d.size()) {
        d.clear();
      }
    }
    std::fclose(f);
  }
  if (d.empty()) {
    ::zm::dev("ring: icon {} missing (HD cache icons/)", name);
  }
  s_cache.push_back({name, std::move(d)});
  return s_cache.back().second;
}
// Returns the WW icon for TP item number `item_no` (a ring item, or the bow
// combined with a WW arrow), or null for every other item.
const char* icon_name_of(int item_no) {
  const int ri = ring_item_of_number(item_no);
  // the Hero's Charm: WWHD's gold mask while worn, its black-eyed one when not
  // (user pick 2026-11-02; ww/tp_charm.cpp)
  if (ri == kRingHerosCharm && !heros_charm_worn()) {
    return "ww_heros_charm_off";
  }
  if (ri >= 0) {
    return kInfo[ri].icon;
  }
  if (item_no >= kTpBowFire && item_no <= kTpBowLight) {
    return kBowIcon[item_no - kTpBowFire];
  }
  return nullptr;
}

dSv_player_item_c& save_items() {
  return g_dComIfG_gameInfo.info.getPlayer().getItem();
}

// the WW arrow combined with the bow on a button (TP's combine stores select =
// arrow, mix = bow slot 4, or the other way round as TP's own lab bomb arrows
// do), or -1
int combo_arrow(int btn) {
  const u8 sel = dComIfGs_getSelectItemIndex(btn),
           mix = dComIfGs_getMixItemIndex(btn);
  if (mix == kNone) {
    return -1;
  }
  int slot = -1;
  if (mix == SLOT_4 && is_ring_slot(sel)) {
    slot = sel;
  }
  if (sel == SLOT_4 && is_ring_slot(mix)) {
    slot = mix;
  }
  if (slot < 0) {
    return -1;
  }
  const int ri = slot - kRingSlot0;
  if (!is_arrow_item(ri) || !ww_item_owned(ri) ||
      save_items().mItems[SLOT_4] != dItemNo_BOW_e) {
    return -1;
  }
  return ri;
}

// a TP slot that TP's getItem(slot, combo) would read as part of a combine with
// a WW arrow (TP's combo table doesn't know them: it would assert and read the
// save past its 24 slots)
bool combo_touches(int slot) {
  for (int i = 0; i < SELECT_ITEM_NUM; ++i) {
    const u8 sel = dComIfGs_getSelectItemIndex(i),
             mix = dComIfGs_getMixItemIndex(i);
    if (mix == kNone || !(is_ring_slot(sel) || is_ring_slot(mix))) {
      continue;
    }
    if (slot == sel || slot == mix) {
      return true;
    }
  }
  return false;
}

// ---- save: TP's getItem / getLineUpItem ----
// Replaces dSv_player_item_c::getItem: a WW slot answers with its item's TP
// number (none when not owned); a TP slot read for a combine with a WW arrow
// answers with its own item.
void on_get_item(ModContext*, void* args, void* retval, void*) {
  const dSv_player_item_c* s = mods::arg<const dSv_player_item_c*>(args, 0);
  const int slot = mods::arg<int>(args, 1);
  const bool combo = mods::arg<bool>(args, 2);
  u8 r;
  if (is_ring_slot(slot)) {
    const int ri = slot - kRingSlot0;
    r = ww_item_owned(ri) ? static_cast<u8>(kTpRingItem0 + ri) : kNone;
  } else if (combo && slot >= 0 && slot < MAX_ITEM_SLOTS &&
             combo_touches(slot)) {
    r = s->mItems[slot];
  } else {
    r = RingGetItem::g_orig(s, slot, combo);
  }
  if (retval) {
    *static_cast<u8*>(retval) = r;
  }
}

// Replaces dComIfGs_getLineUpItem: on the WW page, the owned WW items' slots
// in ring order.
void on_line_up(ModContext*, void* args, void* retval, void*) {
  const int i = mods::arg<int>(args, 0);
  u8 r = kNone;
  if (g_page == 1) {
    int n = 0;
    for (int k = 0; k < kRingCount; ++k) {
      if (!ww_item_owned(k)) {
        continue;
      }
      if (n++ == i) {
        r = static_cast<u8>(kRingSlot0 + k);
        break;
      }
    }
  } else {
    r = RingLineUp::g_orig(i);
  }
  if (retval) {
    *static_cast<u8*>(retval) = r;
  }
}

// ---- the flip ----
// Returns whether the WW page may show: WW Link plays and owns a WW item.
bool can_show_ww() { return !link_tp_mode() && ww_ring_any_owned(); }

// Builds ring `r` again in place for `page` (TP's own constructor and
// _create), and remembers that page.
void rebuild(dMenu_Ring_c* r, int page) {
  JKRExpHeap* heap = r->mpHeap;
  STControl* stick = r->mpStick;
  CSTControl* cstick = r->mpCStick;
  r->~dMenu_Ring_c();
  g_page = page;
  set_last_page(page);
  new (r) dMenu_Ring_c(heap, stick, cstick, 0xFF);
  r->_create();
  ::zm::dev("ring: page {} ({} items)", page == 1 ? "WW" : "TP",
            static_cast<int>(r->mItemsTotal));
}

// Replaces dMw_c::ring_move_proc: Z on a waiting ring starts a flip (fade out,
// rebuild, fade in); TP's own move proc does not run until it is over.
void on_ring_move(ModContext*, void* args, void*, void*) {
  dMw_c* mw = mods::arg<dMw_c*>(args, 0);
  dMenu_Ring_c* r = mw->mpMenuRing;
  if (g_flip == 0) {
    const bool want = r != nullptr && mDoCPd_c::getTrigZ(PAD_1) &&
                      r->mStatus == dMenu_Ring_c::STATUS_WAIT &&
                      r->mpItemExplain->getStatus() == 0 &&
                      (g_page == 1 || can_show_ww());
    if (!want) {
      RingMoveProc::g_orig(mw);
      return;
    }
    g_flip = 1;
    r->mRingOrigin = 0xFF;  // fade only (TP's B close: 0xFF too)
    Z2GetAudioMgr()->seStart(Z2SE_ITEM_RING_OUT, nullptr, 0, 0, 1.0f, 1.0f,
                             -1.0f, -1.0f, 0);
    ::zm::dev("ring: flip to {}", g_page == 1 ? "TP" : "WW");
  }
  if (g_flip == 1) {
    if (r->isClose()) {
      rebuild(r, 1 - g_page);
      g_flip = 2;
    }
    return;
  }
  if (g_flip == 2 && r->isOpen()) {
    g_flip = 0;
  }
}

// Replaces dMw_c::dMw_ring_create: picks the page first.
void on_ring_create(ModContext*, void* args, void*, void*) {
  // reopens on the last page used; TP's page when no WW item is owned or TP
  // Link plays (Switch Link)
  //
  // (the bit stays: WW Link gets his page back)
  g_page = can_show_ww() ? last_page() : 0;
  g_flip = 0;
  RingCreate::g_orig(mods::arg<dMw_c*>(args, 0), mods::arg<u8>(args, 1));
}
// Replaces dMw_c::dMw_ring_delete: TP's page again while no ring is up.
void on_ring_delete(ModContext*, void* args, void* retval, void*) {
  g_page = 0;
  g_flip = 0;
  const bool r = RingDelete::g_orig(mods::arg<dMw_c*>(args, 0));
  if (retval) {
    *static_cast<bool*>(retval) = r;
  }
}

// ---- names, combine, explanation ----
// Copies `src` into TP's text buffer `dst`, cut to fit.
void copy_text(TEXT_SPAN dst, const char* src) {
  if (dst.buffer == nullptr || dst.size == 0) {
    return;
  }
  std::strncpy(dst.buffer, src, dst.size - 1);
  dst.buffer[dst.size - 1] = 0;
}

// Replaces dMenu_Ring_c::setNameString: a WW item's name is written into the
// ring's name text boxes (TP's message for that number is other text).
void on_name(ModContext*, void* args, void*, void*) {
  dMenu_Ring_c* r = mods::arg<dMenu_Ring_c*>(args, 0);
  const u32 id = mods::arg<u32>(args, 1);
  // TP: name message = item + 0x165
  const int ri = static_cast<int>(id) - 0x165 - kTpRingItem0;
  if (ri < 0 || ri >= kRingCount) {
    RingName::g_orig(r, id);
    return;
  }
  if (r->mNameStringID == id) {
    return;
  }
  for (u64 t :
       {MULTI_CHAR('item_n04'), MULTI_CHAR('item_n05'), MULTI_CHAR('item_n06'),
        MULTI_CHAR('item_n07'), MULTI_CHAR('fitem_n1'), MULTI_CHAR('fitem_n2'),
        MULTI_CHAR('fitem_n3'), MULTI_CHAR('fitem_n4')}) {
    if (J2DTextBox* tb =
            static_cast<J2DTextBox*>(r->mpCenterScreen->search(t))) {
      copy_text(tb->getStringPtr(), kInfo[ri].name);
    }
  }
  r->mNameStringID = id;
}

// Returns whether button `btn` holds the bow alone, or the bow as its combine.
bool bow_free_on(int btn) {
  return (dComIfGs_getSelectItemIndex(btn) == SLOT_4 &&
          dComIfGs_getMixItemIndex(btn) == kNone) ||
         dComIfGs_getMixItemIndex(btn) == SLOT_4;
}
// Returns the WW ring item under the ring's cursor, or -1.
int hovered_ring_item(dMenu_Ring_c* r) {
  const u8 slot = r->mItemSlots[r->mCurrentSlot];
  return is_ring_slot(slot) ? slot - kRingSlot0 : -1;
}

// TP's isMixItemOn (the "Combo" hint over R) with the WW arrows as combinable
// as bombs
void on_mix_on(ModContext*, void* args, void* retval, void*) {
  dMenu_Ring_c* r = mods::arg<dMenu_Ring_c*>(args, 0);
  bool on = RingMixOn::g_orig(r);
  const int ri = hovered_ring_item(r);
  if (!on && !r->mPlayerIsWolf && ri >= 0 && is_arrow_item(ri) &&
      ww_item_owned(ri)) {
    on = bow_free_on(0) || bow_free_on(1);
  }
  if (retval) {
    *static_cast<bool*>(retval) = on;
  }
}

int hovered_ring_item(dMenu_Ring_c* r);

// TP's setItem (X / Y pressed on the hovered item), reading what X and Y hold
// from the save rather than from the ring's slots: TP's ring always held the X
// / Y items, a page doesn't (a TP item on X while the WW page is up: TP's code
// read "X empty" and cleared X when Y was set). setActiveCursor saves pending
// choices (setSelectItemForce) right before it calls this, so the save is what
// TP's slots would say.
void on_set_item(ModContext*, void* args, void*, void*) {
  dMenu_Ring_c* r = mods::arg<dMenu_Ring_c*>(args, 0);
  // Fire / Ice / Light Arrows go on the bow only (R combine, user pick
  // 2026-10-30): X / Y on them = TP's "can't"
  if (const int hri = hovered_ring_item(r); hri >= 0 && is_arrow_item(hri)) {
    Z2GetAudioMgr()->seStart(Z2SE_SYS_ERROR, nullptr, 0, 0, 1.0f, 1.0f, -1.0f,
                             -1.0f, 0);
    ::zm::dev("ring: {} can't go on X / Y alone (combine with the bow: R)",
              kInfo[hri].name);
    return;
  }
  u8 u_var1 = dComIfGs_getSelectItemIndex(0);
  u8 u_var2 = dComIfGs_getSelectItemIndex(1);
  const u8 u_var3 =
      r->field_0x6ac != kNone ? r->mItemSlots[r->field_0x6ac] : kNone;
  const u8 u_var4 =
      r->field_0x6ad != kNone ? r->mItemSlots[r->field_0x6ad] : kNone;
  u8 mix0 = dComIfGs_getMixItemIndex(0);
  u8 mix1 = dComIfGs_getMixItemIndex(1);
  for (int i = 0; i < 4; ++i) {
    r->setSelectItemForce(i);
  }
  r->checkExplainForce();
  const u8 cur = r->mItemSlots[r->mCurrentSlot];
  if (r->field_0x6b3 == 0) {
    u_var1 = dComIfGs_getSelectItemIndex(1);
    if (cur == u_var1) {
      u_var2 = dComIfGs_getSelectItemIndex(0);
      mix1 = dComIfGs_getMixItemIndex(0);
      r->mYButtonSlot = u_var2 == kNone ? kNone : r->mXButtonSlot;
    } else if (dComIfGs_getMixItemIndex(1) == cur) {
      u_var2 = dComIfGs_getSelectItemIndex(0);
      mix1 = kNone;
      r->mYButtonSlot = u_var2 == kNone ? kNone : r->mXButtonSlot;
    }
    r->mXButtonSlot = r->mCurrentSlot;
    u_var1 = cur;
    mix0 = kNone;
  } else if (r->field_0x6b3 == 1) {
    if (cur == dComIfGs_getSelectItemIndex(0)) {
      u_var1 = dComIfGs_getSelectItemIndex(1);
      mix0 = dComIfGs_getMixItemIndex(1);
      r->mXButtonSlot = u_var1 == kNone ? kNone : r->mYButtonSlot;
    } else if (dComIfGs_getMixItemIndex(0) == cur) {
      u_var1 = dComIfGs_getSelectItemIndex(1);
      mix0 = kNone;
      r->mXButtonSlot = u_var1 == kNone ? kNone : r->mYButtonSlot;
    }
    r->mYButtonSlot = r->mCurrentSlot;
    u_var2 = cur;
    mix1 = kNone;
  }
  r->field_0x6b4[0] = u_var1;
  r->field_0x6b4[1] = u_var2;
  r->field_0x6b4[2] = u_var3;
  r->field_0x6b4[3] = u_var4;
  r->field_0x6b8[0] = mix0;
  r->field_0x6b8[1] = mix1;
  r->field_0x6b8[2] = kNone;
  r->field_0x6b8[3] = kNone;
  r->field_0x6cd = kNone;
  r->setJumpItem(true);
  ::zm::dev("ring: set {} -> X {:#x}/{:#x} Y {:#x}/{:#x}",
            r->field_0x6b3 == 0 ? "X" : "Y", static_cast<int>(u_var1),
            static_cast<int>(mix0), static_cast<int>(u_var2),
            static_cast<int>(mix1));
}

// TP's setMixItem, its bomb branch for a WW arrow (the "combo off" branch, R on
// the combined item, is TP's own and works for any item)
void on_mix(ModContext*, void* args, void*, void*) {
  dMenu_Ring_c* r = mods::arg<dMenu_Ring_c*>(args, 0);
  const int ri = hovered_ring_item(r);
  const u8 slot = r->mItemSlots[r->mCurrentSlot];
  const bool off = (dComIfGs_getMixItemIndex(0) == SLOT_4 &&
                    slot == dComIfGs_getSelectItemIndex(0)) ||
                   (dComIfGs_getMixItemIndex(1) == SLOT_4 &&
                    slot == dComIfGs_getSelectItemIndex(1));
  if (ri < 0 || !is_arrow_item(ri) || off) {
    RingMix::g_orig(r);
    return;
  }
  u8 sel0 = dComIfGs_getSelectItemIndex(0),
     sel1 = dComIfGs_getSelectItemIndex(1);
  bool done = false;
  if (bow_free_on(0)) {
    Z2GetAudioMgr()->seStart(Z2SE_SY_ITEM_COMBINE_ON, nullptr, 0, 0, 1.0f, 1.0f,
                             -1.0f, -1.0f, 0);
    sel0 = slot;
    r->field_0x6b8[0] = SLOT_4;
    r->field_0x6b3 = 0;
    r->mXButtonSlot = r->mCurrentSlot;
    r->field_0x6cd = 0xFF;
    if (sel1 == slot) {
      sel1 = 0xFF;
      r->mYButtonSlot = 0xFF;
    }
    done = true;
  } else if (bow_free_on(1)) {
    Z2GetAudioMgr()->seStart(Z2SE_SY_ITEM_COMBINE_ON, nullptr, 0, 0, 1.0f, 1.0f,
                             -1.0f, -1.0f, 0);
    sel1 = slot;
    r->field_0x6b8[1] = SLOT_4;
    r->field_0x6b3 = 1;
    r->mYButtonSlot = r->mCurrentSlot;
    r->field_0x6cd = 0xFF;
    if (sel0 == slot) {
      sel0 = 0xFF;
      r->mXButtonSlot = 0xFF;
    }
    done = true;
  }
  if (done) {
    r->field_0x6b4[0] = sel0;
    r->field_0x6b4[1] = sel1;
    r->setJumpItem(false);
    ::zm::dev("ring: {} combined with the bow on {}", kInfo[ri].name,
              r->field_0x6b3 == 0 ? "X" : "Y");
  }
}

// A (Info) on a WW item: TP's info window (TP's openExplain runs as for any
// item) with the item's name and WW's own text (user pick 2026-10-30): WWHD's
// item-get message, cleaned by the converter (icons/<icon>.txt, from the
// player's dump), or a short line of ours when that file is missing. TP fetches
// its two messages in the window's draw when the message id changes; for a WW
// item the texts are written there instead (its icon draws layer glyphs are
// reset: none in ours).
constexpr const char* kDesc[kRingCount] = {
    "A leaf from the Great Deku Tree.\nSwing it to blow a gust of wind,\nor open it in midair to float.",
    "A mighty hammer that can break\nthings and pound obstacles into\nthe ground.",
    "Arrows imbued with fire.",
    "Arrows imbued with ice.",
    "Arrows of sacred light.",
    "Look through it to see far away.",
    "Latch on to things and swing\nacross gaps.",
    "A trinket that shows the life\nforce of your foes.",
};
// Returns ring item `ri`'s info text: icons/<icon>.txt, read once, or else
// its kDesc line.
const std::string& desc_text(int ri) {
  static std::string s_text[kRingCount];
  static bool s_read[kRingCount] = {};
  if (!s_read[ri]) {
    s_read[ri] = true;
    if (std::FILE* f = std::fopen(
            (hd_cache_dir() + "/icons/" + kInfo[ri].icon + ".txt").c_str(),
            "rb")) {
      char buf[1024];
      const size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
      std::fclose(f);
      s_text[ri].assign(buf, n);
    }
    if (s_text[ri].empty()) {
      s_text[ri] = kDesc[ri];
    }
  }
  return s_text[ri];
}

// Before dMenu_ItemExplain_c::draw: for a WW item, when TP would fetch its
// messages, the name and text are written instead.
HookAction on_explain_draw(ModContext*, void* args, void*, void*) {
  dMenu_ItemExplain_c* e = mods::arg<dMenu_ItemExplain_c*>(args, 0);
  const int ri = ring_item_of_number(e->field_0xe1);
  if (ri < 0 || e->mStatus == 0 || e->field_0xc8 == e->field_0xd0) {
    return HOOK_CONTINUE;
  }
  e->field_0xd0 = e->field_0xc8;  // (TP: fetch the messages when this differs)
  for (int i = 0; i < 4; ++i) {
    if (e->mpNameText[i]) {
      copy_text(static_cast<J2DTextBox*>(e->mpNameText[i]->getPanePtr())
                    ->getStringPtr(),
                kInfo[ri].name);
    }
  }
  if (e->mpInfoText) {
    J2DTextBox* tb = static_cast<J2DTextBox*>(e->mpInfoText->getPanePtr());
    e->mpInfoString->resetStringLocal(tb);
    const std::string& t = desc_text(ri);
    copy_text(tb->getStringPtr(), t.c_str());  // (TP's own buffer)
    if (tb->getStringAllocByte() < t.size() + 1) {
      ::zm::dev("ring: info text cut ({} of {} bytes)",
                static_cast<int>(tb->getStringAllocByte()),
                static_cast<int>(t.size()));
    }
  }
  ::zm::dev("ring: info for {}", kInfo[ri].name);
  return HOOK_CONTINUE;
}

// ---- the flip hint, drawn with the ring ----
// dev (ZM_DEV_RINGPANES): logs pane `p` and its children, indented by `depth`.
void dump_panes(J2DPane* p, int depth) {
  if (!p) {
    return;
  }
  const u64 tag = p->mInfoTag;
  char t[9] = {};
  for (int i = 0; i < 8; ++i) {
    t[i] = static_cast<char>((tag >> (56 - 8 * i)) & 0xFF);
  }
  for (char& c : t) {
    if (c == 0) {
      c = ' ';
    }
  }
  std::string extra;
  if (p->getTypeID() == 0x12) {
    J2DPicture* pic = static_cast<J2DPicture*>(p);
    const JUtility::TColor b = pic->getBlack(), w = pic->getWhite();
    extra = " black " + std::to_string(b.r) + "," + std::to_string(b.g) + "," +
            std::to_string(b.b) + "," + std::to_string(b.a) + " white " +
            std::to_string(w.r) + "," + std::to_string(w.g) + "," +
            std::to_string(w.b) + "," + std::to_string(w.a);
  } else if (p->getTypeID() == 0x13) {
    TEXT_SPAN sp = static_cast<J2DTextBox*>(p)->getStringPtr();
    extra = std::string(" text '") + (sp.buffer ? sp.buffer : "") + "'";
  }
  ::zm::dev(
      "ring pane {:>{}}{} kind {:#x} vis {} pos ({:.0f}, {:.0f}) size ({:.0f}, {:.0f}) a {}{}",
      "", depth * 2, t, static_cast<int>(p->getTypeID()),
      static_cast<int>(p->isVisible()), p->getTranslateX(), p->getTranslateY(),
      p->getWidth(), p->getHeight(), static_cast<int>(p->getAlpha()), extra);
  for (JSUTreeIterator<J2DPane> it(p->getFirstChild()); it != p->getEndChild();
       ++it) {
    dump_panes(it.getObject(), depth + 1);
  }
}

// The hint is a third row under TP's "Rotate" / "Direct select" rows, made of
// TP's own panes drawn a second time this frame (moved, then put back): TP's Y
// button pill without its Y (the Z button: GameCube's Z is a grey pill too in
// TP's style), the "Rotate" row's five text layers saying "Z" on the pill and
// the label beside it. Offsets are in the ring layout's units (608 x 448); live
// tuning line ZHINT=row,pill_x,pill_y,z_x,z_y.
struct HintTune {
  f32 row = 74.0f;  // below "Rotate" (rows are 37 apart)
  // Y pill (in "Set item") -> the stick icon's column on the new row
  f32 pill_x = -109.0f, pill_y = 200.0f;
  f32 z_x = -21.0f, z_y = 72.5f;  // "Rotate" text -> centred on the pill
};
HintTune g_hint;  // the values in use (the tuning line's, once read)

// Reads ZHINT from the live tuning file (ZM_DEV_LANTERN_FILE) every 30th call.
void read_hint_tune() {
  static int s_n = 0;
  static const char* s_file = std::getenv("ZM_DEV_LANTERN_FILE");
  if (!s_file || s_n++ % 30 != 0) {
    return;
  }
  if (std::FILE* f = std::fopen(s_file, "r")) {
    char line[200];
    while (std::fgets(line, sizeof(line), f)) {
      HintTune t;
      if (std::sscanf(line, "ZHINT=%f,%f,%f,%f,%f", &t.row, &t.pill_x,
                      &t.pill_y, &t.z_x, &t.z_y) == 5) {
        g_hint = t;
      }
    }
    std::fclose(f);
  }
}

// A pane's place and visibility before the hint moved or hid it.
struct PaneKeep {
  J2DPane* p;
  f32 x, y;
  bool vis;
};
// move_pane moves pane `p` by (dx, dy), hide_pane hides it (a null `p`:
// nothing), each keeping its old state in `keep`; restore puts every kept pane
// back, last first.
void move_pane(std::vector<PaneKeep>& keep, J2DPane* p, f32 dx, f32 dy) {
  keep.push_back({p, p->getTranslateX(), p->getTranslateY(), p->isVisible()});
  p->translate(p->getTranslateX() + dx, p->getTranslateY() + dy);
}
void hide_pane(std::vector<PaneKeep>& keep, J2DPane* p) {
  if (!p) {
    return;
  }
  keep.push_back({p, p->getTranslateX(), p->getTranslateY(), p->isVisible()});
  p->hide();
}
void restore(std::vector<PaneKeep>& keep) {
  for (auto it = keep.rbegin(); it != keep.rend(); ++it) {
    it->p->translate(it->x, it->y);
    if (it->vis) {
      it->p->show();
    } else {
      it->p->hide();
    }
  }
  keep.clear();
}

// draws the "Rotate" row (c_sen_n) once more, moved by (dx, dy), its stick icon
// hidden and saying `text`
void draw_row(J2DScreen* sc, J2DGrafContext* g, f32 dx, f32 dy,
              const char* text) {
  J2DPane* row = sc->search(MULTI_CHAR('c_sen_n'));
  if (!row) {
    return;
  }
  std::vector<PaneKeep> keep;
  std::vector<std::pair<J2DTextBox*, std::string>> texts;
  for (u64 t : {MULTI_CHAR('cbtn1'), MULTI_CHAR('cbtn3'), MULTI_CHAR('cbtn'),
                MULTI_CHAR('cbtn2')}) {
    hide_pane(keep, sc->search(t));
  }
  for (JSUTreeIterator<J2DPane> it(row->getFirstChild());
       it != row->getEndChild(); ++it) {
    J2DPane* c = it.getObject();
    if (c->getTypeID() != 0x13) {
      continue;
    }
    J2DTextBox* tb = static_cast<J2DTextBox*>(c);
    TEXT_SPAN s = tb->getStringPtr();
    texts.push_back({tb, std::string(s.buffer ? s.buffer : "")});
    copy_text(s, text);
  }
  move_pane(keep, row, dx, dy);
  row->draw(0.0f, 0.0f, g, false, true);
  restore(keep);
  for (auto& t : texts) {
    copy_text(t.first->getStringPtr(), t.second.c_str());
  }
}

// Draws the Z hint (see HintTune) whenever the WW page is up or can show.
void draw_hint(dMenu_Ring_c* r) {
  // (drawn through a flip too: it fades with the ring's panes)
  if (g_page == 0 && !can_show_ww()) {
    return;
  }
  read_hint_tune();
  J2DScreen* sc = r->mpScreen;
  J2DPane* pill = sc->search(MULTI_CHAR('y_btn_n'));
  if (!pill) {
    return;
  }
  J2DGrafContext* g = dComIfGp_getCurrentGrafPort();
  g->setup2D();
  std::vector<PaneKeep> keep;
  hide_pane(keep, sc->search(MULTI_CHAR('ybtn_t')));  // its "Y"
  move_pane(keep, pill, g_hint.pill_x, g_hint.pill_y);
  pill->show();  // (TP hides the X / Y pills for the wolf)
  for (u64 t :
       {MULTI_CHAR('ybtn_b'), MULTI_CHAR('ybtn'), MULTI_CHAR('y_btn_l')}) {
    if (J2DPane* c = sc->search(t)) {
      keep.push_back(
          {c, c->getTranslateX(), c->getTranslateY(), c->isVisible()});
      c->show();
    }
  }
  pill->draw(0.0f, 0.0f, g, false, true);
  restore(keep);
  draw_row(sc, g, g_hint.z_x, g_hint.z_y, "Z");
  draw_row(sc, g, 0.0f, g_hint.row,
           g_page == 0 ? "Wind Waker items" : "Twilight items");
}

// Replaces dMenu_Ring_c::_draw: the hint drawn after the ring's screens (and
// the ZM_DEV_RINGPANES dump, once).
void on_ring_draw(ModContext*, void* args, void*, void*) {
  dMenu_Ring_c* r = mods::arg<dMenu_Ring_c*>(args, 0);
  const bool screens = r->mDrawFlag == 0;
  RingDraw::g_orig(r);
  if (!screens) {
    return;
  }
  static bool s_dumped = false;
  if (!s_dumped && std::getenv("ZM_DEV_RINGPANES")) {
    s_dumped = true;
    ::zm::dev("ring panes: message screen");
    dump_panes(r->mpScreen->search(MULTI_CHAR('n_all')), 0);
    ::zm::dev("ring panes: center screen");
    dump_panes(r->mpCenterScreen->search(MULTI_CHAR('center_n')), 0);
    if (dMeter2_c* m = dMeter2Info_getMeterClass();
        m && m->mpMeterDraw && m->mpMeterDraw->mpScreen) {
      ::zm::dev("ring panes: HUD Z button");
      dump_panes(m->mpMeterDraw->mpScreen->search(MULTI_CHAR('zbtn_n')), 0);
      dump_panes(m->mpMeterDraw->mpScreen->search(MULTI_CHAR('z_text_n')), 0);
    }
  }
  draw_hint(r);
}

// ---- icons: TP's item texture reader ----
// Replaces dMeter2Info_readItemTexture: a WW item gets its WWHD icon; the bow
// with a WW arrow gets TP's bow layers plus the arrow's. Returns the layers
// read, as TP's does.
void on_read_tex(ModContext*, void* args, void* retval, void*) {
  const u8 item = mods::arg<u8>(args, 0);
  void* buf1 = mods::arg<void*>(args, 1);
  J2DPicture* pic1 = mods::arg<J2DPicture*>(args, 2);
  const char* name = icon_name_of(item);
  int n;
  if (name != nullptr && item >= kTpBowFire && item <= kTpBowLight) {
    // TP's bow (its own layers), then the arrow layer in the next buffer, as
    // TP's Bomb Arrows add the bomb
    n = ReadItemTex::g_orig(
        static_cast<u8>(dItemNo_BOW_e), buf1, pic1, mods::arg<void*>(args, 3),
        mods::arg<J2DPicture*>(args, 4), mods::arg<void*>(args, 5),
        mods::arg<J2DPicture*>(args, 6), mods::arg<void*>(args, 7),
        mods::arg<J2DPicture*>(args, 8), mods::arg<int>(args, 9));
    void* bufs[4] = {buf1, mods::arg<void*>(args, 3), mods::arg<void*>(args, 5),
                     mods::arg<void*>(args, 7)};
    J2DPicture* pics[4] = {pic1, mods::arg<J2DPicture*>(args, 4),
                           mods::arg<J2DPicture*>(args, 6),
                           mods::arg<J2DPicture*>(args, 8)};
    const std::vector<u8>& d = icon(name);
    if (n >= 1 && n < 4 && bufs[n] != nullptr && !d.empty()) {
      std::memcpy(bufs[n], d.data(), d.size());
      if (pics[n] != nullptr) {
        pics[n]->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                               JUtility::TColor(255, 255, 255, 255));
        pics[n]->changeTexture(static_cast<ResTIMG*>(bufs[n]), 0);
      }
      ++n;
    }
  } else if (name != nullptr && buf1 != nullptr && !icon(name).empty()) {
    const std::vector<u8>& d = icon(name);
    std::memcpy(buf1, d.data(), d.size());
    if (pic1 != nullptr) {
      pic1->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                          JUtility::TColor(255, 255, 255, 255));
      pic1->changeTexture(static_cast<ResTIMG*>(buf1), 0);
    }
    n = 1;
  } else {
    // (no converted icon: a combined arrow shows the bow, a WW item TP's icon
    // of its number)
    const u8 fallback = name != nullptr && item >= kTpBowFire
                            ? static_cast<u8>(dItemNo_BOW_e)
                            : item;
    n = ReadItemTex::g_orig(
        fallback, buf1, pic1, mods::arg<void*>(args, 3),
        mods::arg<J2DPicture*>(args, 4), mods::arg<void*>(args, 5),
        mods::arg<J2DPicture*>(args, 6), mods::arg<void*>(args, 7),
        mods::arg<J2DPicture*>(args, 8), mods::arg<int>(args, 9));
  }
  if (retval) {
    *static_cast<int*>(retval) = n;
  }
}

// Replaces dMeter2Info_setItemColor: WW icons are drawn in their own colours.
void on_item_color(ModContext*, void* args, void*, void*) {
  const u8 item = mods::arg<u8>(args, 0);
  J2DPicture* p1 = mods::arg<J2DPicture*>(args, 1);
  // TP's bow colours, the arrow layer as it is
  if (item >= kTpBowFire && item <= kTpBowLight) {
    SetItemColor::g_orig(static_cast<u8>(dItemNo_BOW_e), p1, nullptr, nullptr,
                         nullptr);
    for (int k = 2; k <= 4; ++k) {
      if (J2DPicture* p = mods::arg<J2DPicture*>(args, k)) {
        p->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                         JUtility::TColor(255, 255, 255, 255));
      }
    }
    return;
  }
  if (icon_name_of(item) != nullptr) {
    if (p1) {
      p1->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                        JUtility::TColor(255, 255, 255, 255));
    }
    return;
  }
  SetItemColor::g_orig(item, p1, mods::arg<J2DPicture*>(args, 2),
                       mods::arg<J2DPicture*>(args, 3),
                       mods::arg<J2DPicture*>(args, 4));
}

// ---- the X / Y HUD: the bow combined with a WW arrow shows the bow + arrow
// icon ----
void lab_items();

// Before dMeter2_c::moveButtonXY: the item labs, then TP made to redraw X / Y
// when its WW arrow or the Hero's Charm's worn state changed.
HookAction on_meter_move_xy(ModContext*, void* args, void*, void*) {
  dMeter2_c* m = mods::arg<dMeter2_c*>(args, 0);
  lab_items();
  dekuleaf_lab();  // (ww/tp_dekuleaf.cpp: ZM_DEV_LEAFGALLERY)
  for (int i = 0; i < 2; ++i) {
    const int a = ww_ring_arrow(i);
    if (a != g_last_arrow[i]) {
      // TP redraws the button (its item "changed")
      if (g_last_arrow[i] != -2) {
        m->mItemStatus[2 * i] = 0xFE;
      }
      g_last_arrow[i] = a;
    }
  }
  const int charm = heros_charm_worn() ? 1 : 0;
  if (charm != g_last_charm) {
    for (int i = 0; i < 2 && g_last_charm >= 0; ++i) {
      // its icon: worn / not worn
      if (dComIfGp_getSelectItem(i) == kTpHerosCharm) {
        m->mItemStatus[2 * i] = 0xFE;
      }
    }
    g_last_charm = charm;
  }
  return HOOK_CONTINUE;
}

// After dMeter2Draw_c::drawButtonXY: the bow on X / Y with a WW arrow gets the
// bow + arrow icon.
void on_meter_draw_xy(ModContext*, void* args, void*, void*) {
  dMeter2Draw_c* d = mods::arg<dMeter2Draw_c*>(args, 0);
  const int no = mods::arg<int>(args, 1);
  const u8 item = mods::arg<u8>(args, 2);
  if (no < 0 || no > 1 || item != dItemNo_BOW_e) {
    return;
  }
  const int a = ww_ring_arrow(no);
  if (a < 0) {
    return;
  }
  const int cur = d->field_0x76c[no];
  const int n = dMeter2Info_readItemTexture(
      static_cast<u8>(kTpBowFire + (a - kRingFireArrow)),
      d->mpItemXYTex[no][cur][0],
      static_cast<J2DPicture*>(d->mpItemXY[no]->getPanePtr()),
      d->mpItemXYTex[no][cur][1], d->mpItemXYPane[no], nullptr, nullptr,
      nullptr, nullptr, -1);
  // (TP: its second layer shows when the icon has one)
  if (n > 1) {
    d->mpItemXYPane[no]->show();
  }
}

// ---- TP Link mode (Switch Link): X / Y holding a WW item read as empty - TP's
// HUD shows nothing there and TP Link can't use it (critic r1: his HUD showed
// the Telescope); the save keeps it for WW Link ----
void on_get_select_item(ModContext*, void*, void* retval, void*) {
  if (retval == nullptr || !link_tp_mode()) {
    return;
  }
  u8& r = *static_cast<u8*>(retval);
  if (icon_name_of(r) != nullptr) {
    r = kNone;
  }
}

// ---- TP Link with a WW item on X / Y: nothing (TP has no use for it) ----
HookAction on_alink_new_item(ModContext*, void* args, void* retval, void*) {
  const u8 btn = mods::arg<u8>(args, 1);
  const u8 sel = dComIfGp_getSelectItem(btn);
  if (icon_name_of(sel) != nullptr) {
    if (retval) {
      *static_cast<int*>(retval) = 0;  // ITEM_PROC_NONE
    }
    return HOOK_SKIP_ORIGINAL;
  }
  return HOOK_CONTINUE;
}

// ---- lab ----
void lab_items_xy();

// ZM_DEV_WWITEMS: the listed WW items given once, 10 frames in (file comment).
void lab_items() {
  lab_items_xy();
  static int s_frames = 0;
  if (s_frames < 0 || ++s_frames < 10) {
    return;
  }
  s_frames = -1;
  const char* e = std::getenv("ZM_DEV_WWITEMS");
  if (!e) {
    return;
  }
  const std::string list = std::string(",") + e + ",";
  std::string got;
  for (int i = 0; i < kRingCount; ++i) {
    if (list == ",all," ||
        list.find(std::string(",") + kInfo[i].id + ",") != std::string::npos) {
      ww_item_grant(i);
      got += std::string(got.empty() ? "" : ", ") + kInfo[i].name;
    }
  }
  ::zm::dev("lab: WW items {}", got);
}

// ZM_DEV_WWITEMS_X / _Y=name: that item on X / Y (item tests without the ring),
// 60 frames in: after ZM_DEV_ITEM's TP items (ww_body.inc, when Link is
// controllable), which would take the button back
void lab_items_xy() {
  static int s_frames = 0;
  if (s_frames < 0 || ++s_frames < 60) {
    return;
  }
  s_frames = -1;
  for (int b = 0; b < 2; ++b) {
    const char* v =
        std::getenv(b == 0 ? "ZM_DEV_WWITEMS_X" : "ZM_DEV_WWITEMS_Y");
    for (int i = 0; v != nullptr && i < kRingCount; ++i) {
      if (std::strcmp(v, kInfo[i].id) != 0 || !ww_item_owned(i)) {
        continue;
      }
      // (an arrow: combined with the bow, as the ring's combine stores it -
      // needs TP's bow, ZM_DEV_ITEM=bow)
      const bool arrow =
          i == kRingFireArrow || i == kRingIceArrow || i == kRingLightArrow;
      dComIfGs_setMixItemIndex(b, arrow ? static_cast<u8>(SLOT_4) : kNone);
      dComIfGs_setSelectItemIndex(b, static_cast<u8>(kRingSlot0 + i));
      dComIfGp_setSelectItem(b);
      ::zm::dev("lab: {} on {}", kInfo[i].name, b == 0 ? "X" : "Y");
    }
  }
}

}  // namespace

// ---- API (zm_ww_ring.hpp) ----
bool ww_item_owned(int item) {
  return item >= 0 && item < kRingCount &&
         dComIfGs_isItemFirstBit(static_cast<u8>(kTpRingItem0 + item)) != 0;
}
void ww_item_grant(int item) {
  if (item < 0 || item >= kRingCount) {
    return;
  }
  dComIfGs_onItemFirstBit(static_cast<u8>(kTpRingItem0 + item));
  // WW's item_func_deku_leaf: the Deku Leaf brings the magic meter (16) if he
  // has none yet
  if (item == kRingDekuLeaf && !magic_granted()) {
    magic_grant();
  }
}
void ww_item_take(int item) {
  if (item < 0 || item >= kRingCount) {
    return;
  }
  dComIfGs_offItemFirstBit(static_cast<u8>(kTpRingItem0 + item));
  // off X / Y too (TP's setSelectItem clears a button whose item is gone)
  for (int b = 0; b < 2; ++b) {
    if (dComIfGs_getSelectItemIndex(b) == kRingSlot0 + item ||
        dComIfGs_getMixItemIndex(b) == kRingSlot0 + item) {
      dComIfGs_setMixItemIndex(b, kNone);
      dComIfGp_setSelectItem(b);
    }
  }
}
bool ww_ring_any_owned() {
  for (int i = 0; i < kRingCount; ++i) {
    if (ww_item_owned(i)) {
      return true;
    }
  }
  return false;
}
int ww_ring_arrow(int btn) {
  return (btn == 0 || btn == 1) && !link_tp_mode() ? combo_arrow(btn) : -1;
}
u8 ww_ring_select(int btn) {
  const int a = ww_ring_arrow(btn);
  if (a >= 0) {
    return static_cast<u8>(kTpBowFire + (a - kRingFireArrow));
  }
  return dComIfGp_getSelectItem(btn);
}

ModResult install_ring_hooks(ModError* error) {
  (void)error;
  struct {
    const char* name;
    ModResult r;
  } res[] = {
      {"dSv_player_item_c::getItem",
       mods::hook::replace<RingGetItem>(on_get_item)},
      {"dComIfGs_getLineUpItem", mods::hook::replace<RingLineUp>(on_line_up)},
      {"dMw_c::ring_move_proc",
       mods::hook::replace<RingMoveProc>(on_ring_move)},
      {"dMw_c::dMw_ring_create",
       mods::hook::replace<RingCreate>(on_ring_create)},
      {"dMw_c::dMw_ring_delete",
       mods::hook::replace<RingDelete>(on_ring_delete)},
      {"dMenu_Ring_c::setNameString", mods::hook::replace<RingName>(on_name)},
      {"dMenu_Ring_c::setItem", mods::hook::replace<RingSetItem>(on_set_item)},
      {"dMenu_Ring_c::setMixItem", mods::hook::replace<RingMix>(on_mix)},
      {"dMenu_Ring_c::isMixItemOn", mods::hook::replace<RingMixOn>(on_mix_on)},
      {"dMenu_ItemExplain_c::draw",
       mods::hook::add_pre<ExplainDraw>(on_explain_draw)},
      {"dMenu_Ring_c::_draw", mods::hook::replace<RingDraw>(on_ring_draw)},
      {"dMeter2Info_readItemTexture",
       mods::hook::replace<ReadItemTex>(on_read_tex)},
      {"dMeter2Info_setItemColor",
       mods::hook::replace<SetItemColor>(on_item_color)},
      {"dMeter2_c::moveButtonXY",
       mods::hook::add_pre<MeterMoveXY>(on_meter_move_xy)},
      {"dMeter2Draw_c::drawButtonXY",
       mods::hook::add_post<MeterDrawXY>(on_meter_draw_xy)},
      {"daAlink_c::checkNewItemChange",
       mods::hook::add_pre<AlinkNewItem>(on_alink_new_item)},
      {"dComIfGp_getSelectItem",
       mods::hook::add_post<GetSelectItem>(on_get_select_item)},
  };
  for (auto& r : res) {
    if (r.r != MOD_OK) {
      ::zm::dev("ring: could not hook {} ({})", r.name, static_cast<int>(r.r));
    }
  }
  return MOD_OK;
}

}  // namespace zm

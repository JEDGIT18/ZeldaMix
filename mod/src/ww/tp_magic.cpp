// WW Link's magic (magic stage, 2026-10-22; API in ww/zm_magic.hpp).
//
// Where it lives: TP's save already has WW's magic fields and never uses them in play
// (dSv_player_status_a_c mMaxMagic 0x1A / mMagic 0x1B / mMagicFlag 0x1C: d_save.cpp sets them 0 on a new
// game, only TP's debug menus touch them; dSv_info_c::memory_to_card / card_to_memory memcpy the whole
// dSv_save_c), so his magic is saved and loaded with the TP save file, per file, with nothing extra.
// TP's leftovers stay inert: its HUD magic meter (d_meter2_draw initMagic) keeps alpha 0 (TP removed its
// move code), and TP's check_itemno turns magic drops into green rupees (part 3 of the magic stage).
//
// WW's code reads/queues magic through TP's same-name calls (dComIfGs_getMagic, dComIfGp_setItemMagicCount...),
// but TP never applies the queued counts (its meter lost moveMagic): applied here once a frame from TP's
// meter execute, by WW's rules (tww d_meter.cpp dMeter_magicMove):
//   max  += max count, capped at 32, count cleared
//   magic += count (not below 0) only while max != 0, count cleared; magic capped at max
// (WW keeps the magic count queued while max == 0; nothing in WW spends magic before the Deku Leaf, but WW
// Link here can - e.g. the Hurricane Spin queues -2 - so a count queued before magic is given is dropped,
// otherwise it would eat the first jar of magic.)
//
// Lab: ZM_DEV_MAGIC=16|32[,N]  gives magic (16 = WW's first magic, 32 = with the upgrade), then N magic.
#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/d_com_inf_game.h"
#include "d/d_meter2.h"
#include "d/actor/d_a_player.h"
#include "ww/zm_magic.hpp"

#include <cstdio>
#include <cstdlib>

DEFINE_HOOK_SYMBOL("src/d/d_meter2.cpp#dMeter2_Execute", int(dMeter2_c*), Meter2Execute);

namespace zm {
namespace {
constexpr int kMagicCap = 32;  // WW: max magic 16, 32 with the upgrade
int g_shown = -1;              // the meter's shown value (-1: not set yet)

dComIfG_item_info_class& item_info() { return g_dComIfG_gameInfo.play.mItemInfo; }

// tww d_meter.cpp dMeter_magicMove (count part)
void apply_counts() {
    dComIfG_item_info_class& info = item_info();
    if (info.mItemMaxMagicCount != 0) {
        int max = dComIfGs_getMaxMagic() + info.mItemMaxMagicCount;
        if (max > kMagicCap) max = kMagicCap;
        if (max < 0) max = 0;
        dComIfGs_setMaxMagic(u8(max));
        info.mItemMaxMagicCount = 0;
    }
    if (info.mItemMagicCount != 0) {
        if (dComIfGs_getMaxMagic() != 0) {
            int magic = dComIfGs_getMagic() + info.mItemMagicCount;
            if (magic < 0) magic = 0;
            dComIfGs_setMagic(u8(magic));
        }
        info.mItemMagicCount = 0;
    }
    if (dComIfGs_getMagic() > dComIfGs_getMaxMagic()) dComIfGs_setMagic(dComIfGs_getMaxMagic());
}

// The shown value follows the save value (the HUD's fill/drain animation steps it; until the HUD is
// built it follows at once). WW code that waits for the meter compares dComIfGp_getItemNowMagic to it.
void update_shown() {
    const int magic = dComIfGs_getMagic();
    g_shown = magic;
    item_info().mItemNowMagicCount = s16(g_shown);
}

// ZM_DEV_MAGICTABLE=1: which of TP's drop tables (res/ItemTable/item_table.bin) hold magic jars (TP item 8/9)
void lab_table_dump() {
    static bool s_done = false;
    if (s_done || !std::getenv("ZM_DEV_MAGICTABLE")) return;
    s_done = true;
    const u8* t = static_cast<const u8*>(dComIfGp_getItemTable());
    if (!t) return;
    const int n = t[0x0B];
    int withMagic = 0;
    for (int i = 0; i < n; i++) {
        const u8* row = t + 0x10 + i * 16;
        int s = 0, l = 0;
        for (int k = 0; k < 16; k++) s += row[k] == 8, l += row[k] == 9;
        if (s || l) {
            withMagic++;
            zm::dev("table {}: small magic x{} large magic x{} ({:02x} {:02x} {:02x} {:02x} ...)", i, s, l, row[0], row[1],
                    row[2], row[3]);
        }
    }
    zm::dev("tables: {} of {} hold magic", withMagic, n);
}

void lab_magic() {
    lab_table_dump();
    static bool s_done = false;
    if (s_done) return;
    const char* env = std::getenv("ZM_DEV_MAGIC");
    if (!env) {
        s_done = true;
        return;
    }
    if (daPy_getPlayerActorClass() == nullptr) return;  // in play first
    s_done = true;
    int max = 16, now = -1;
    std::sscanf(env, "%d,%d", &max, &now);
    magic_grant();
    if (max > 16) magic_upgrade();
    apply_counts();
    if (now < 0) now = dComIfGs_getMaxMagic();  // lab: full unless told
    if (now >= 0) dComIfGs_setMagic(u8(now > dComIfGs_getMaxMagic() ? dComIfGs_getMaxMagic() : now));
    zm::dev("lab: magic {}/{} (flag {})", int(dComIfGs_getMagic()), int(dComIfGs_getMaxMagic()),
            int(dComIfGs_isGetMagicUseFlag()));
}

void trace_changes() {
    static int s_magic = -1, s_max = -1;
    if (!std::getenv("ZM_DEV_MAGIC")) return;
    const int magic = dComIfGs_getMagic(), max = dComIfGs_getMaxMagic();
    if (magic != s_magic || max != s_max) {
        zm::dev("magic: {}/{}", magic, max);
        s_magic = magic;
        s_max = max;
    }
}

void on_meter2_execute_hook(ModContext*, void* args, void* retval, void*) {
    dMeter2_c* meter = mods::arg<dMeter2_c*>(args, 0);
    const int r = Meter2Execute::g_orig(meter);
    if (retval) *static_cast<int*>(retval) = r;
    lab_magic();
    apply_counts();
    update_shown();
    trace_changes();
}
}  // namespace

void magic_grant() {
    if (dComIfGs_getMaxMagic() != 0 && dComIfGs_isGetMagicUseFlag()) return;
    dComIfGs_onGetMagicUseFlag();  // TP: flag on; max 0 -> max count +16, magic count +16 (WW's Deku Leaf)
}

void magic_upgrade() {
    magic_grant();
    dComIfGp_setItemMaxMagicCount(kMagicCap);  // WW item_func_max_mp_up1: max only (capped at 32 when applied)
}

bool magic_granted() { return dComIfGs_getMaxMagic() != 0; }

int magic_shown() { return g_shown < 0 ? dComIfGs_getMagic() : g_shown; }

ModResult install_magic_hooks(ModError*) {
    if (mods::hook::replace<Meter2Execute>(on_meter2_execute_hook) != MOD_OK) {
        zm::dev("magic: could not hook dMeter2_Execute");
    }
    return MOD_OK;
}
}  // namespace zm

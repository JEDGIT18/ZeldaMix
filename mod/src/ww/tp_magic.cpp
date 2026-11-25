// WW Link's magic (magic stage, 2026-10-22/23; API in ww/zm_magic.hpp).
//
// Where it lives: TP's save already has WW's magic fields and never uses them
// in play (dSv_player_status_a_c mMaxMagic 0x1A / mMagic 0x1B / mMagicFlag
// 0x1C: d_save.cpp sets them 0 on a new game, only TP's debug menus touch them;
// dSv_info_c::memory_to_card / card_to_memory memcpy the whole dSv_save_c), so
// his magic is saved and loaded with the TP save file, per file, with nothing
// extra. TP's own magic meter (d_meter2_draw initMagic) stays hidden (alpha 0:
// TP removed its move code).
//
// WW's code reads/queues magic through TP's same-name calls (dComIfGs_getMagic,
// dComIfGp_setItemMagicCount...), but TP never applies the queued counts (its
// meter lost moveMagic): applied here once a frame from TP's meter execute, by
// WW's rules (tww d_meter.cpp dMeter_magicMove):
//   max  += max count, capped at 32, count cleared
//   magic += count (not below 0) only while max != 0, count cleared; magic
//                                      capped at max
// (WW keeps the magic count queued while max == 0; nothing in WW spends magic
// before the Deku Leaf, but WW Link here can - e.g. the Hurricane Spin queues
// -2 - so a count queued before magic is given is dropped, otherwise it would
// eat the first jar of magic.)
//
// HUD (user pick 2026-10-23: option A = WWHD proportions): WWHD's MagicBar_00
// layout (permanent_2d pack, read from the dump: frame W_MagicBase 210 wide at
// x -10, base P_MagicBase 196x18 at x -3, bar P_Magic 190x12 at x 0,
// left-anchored, centred on one line; 32 magic: 400/386/380; the bar's texture
// Magic_00 is half white / half black: segments of 4 magic alternating
// dark/bright green, dark first), placed under the hearts as a WWHD frame shows
// it (heart pitch = 39.7 bar units); colours measured on that frame. Drawn
// after TP's meter (dMeter2Draw_c::draw) with TP's HUD alpha, only once magic
// is given. Fill / drain / growth = WW's dMeter_magicMove: shown value steps
// 0x271 raw units a frame (kFillRate magic), JA_SE_MP_GAUGE_INC (param = tick)
// / _DEC every 2 steps, _DEC_FIN at 0; shown max grows 1 a frame. TP's oxygen
// gauge (it reuses TP's magic meter row) moves one row down while the WW meter
// shows.
//
// Jars (user pick (c)): TP's drop tables have none (ZM_DEV_MAGICTABLE: 0 of
// 255) and TP's check_itemno turns them into green rupees. Once magic is given
// and not full, a share of the hearts/rupees TP's tables roll
// (fopAcM_getItemNoFromTableNo: grass, pots, enemies) become WW jars (small +4
// / large +8, WW's item_func_small/large_magic; TP's item_func_S/L_MAGIC add
// the same), more while magic is below half (WW's Keese rule, d_a_ki: magic <
// max/2 -> magic). Before magic is given none (WW check_itemno: green rupee).
// TP's field item actor (daItem_c) runs them; drawn with WW HD's jar models
// (Always mpoda / mpodb, converted to always/ by hd/convert.cpp v54); picked up
// with WW's JA_SE_MAGIC_POT_GET_S/L.
//
// Lab: ZM_DEV_MAGIC=16|32[,N]          gives magic (16 = WW's first magic, 32 =
// with the upgrade), then N
//      ZM_DEV_MAGICCOST=N[,frames]     spends N magic every `frames` (default
//                                      90) frames (drain test)
//      ZM_DEV_JARS=share,extra,large   jar share of heart/rupee drops in % when
//                                      not full (default 20), extra % when
//                                      below half (default 30), large jars % of
//                                      jars (default 25)
//      ZM_DEV_MAGICHUD=dx,dy           move the meter (bar units) for tuning;
//                                      ZM_DEV_O2ROW=units oxygen row shift
//      ZM_DEV_MAGICTABLE=1             lists TP's drop tables that hold jars
#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/d_com_inf_game.h"
#include "d/d_item.h"
#include "d/d_meter2.h"
#include "d/d_meter2_draw.h"
#include "d/d_pane_class.h"
#include "d/d_meter_HIO.h"
#include "d/d_a_item_static.h"
#include "d/d_resorce.h"
#include "d/d_stage.h"
#include "m_Do/m_Do_MemCard.h"
#include "m_Do/m_Do_MemCardRWmng.h"
#include "d/actor/d_a_player.h"
#include "f_op/f_op_actor_mng.h"
#include "JSystem/J2DGraph/J2DGrafContext.h"
#include "JSystem/J3DGraphBase/J3DSys.h"
#include "JSystem/JKernel/JKRHeap.h"
#include "m_Do/m_Do_ext.h"
#include "m_Do/m_Do_mtx.h"
#include "SSystem/SComponent/c_math.h"
#include "ww/zm_magic.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

DEFINE_HOOK_SYMBOL("src/d/d_meter2.cpp#dMeter2_Execute", int(dMeter2_c*),
                   Meter2Execute);
DEFINE_HOOK_SYMBOL("dMeter2Draw_c::draw", void(dMeter2Draw_c*), Meter2DrawDraw);
DEFINE_HOOK_SYMBOL("fopAcM_getItemNoFromTableNo", u8(u8), ItemNoFromTable);
DEFINE_HOOK_SYMBOL("check_itemno", u8(int), CheckItemNo);
DEFINE_HOOK_SYMBOL("daItem_c::itemGetNextExecute", void(daItem_c*),
                   ItemGetNext);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_obj_item.cpp#daItem_Draw", int(daItem_c*),
                   ItemDraw);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_obj_item.cpp#daItem_Execute",
                   int(daItem_c*), ItemExecute);

namespace zm {
// ww_linkswitch.inc: TP Link plays this file (Switch Link): no WW meter, no
// jars
bool link_tp_mode();
u8* ww_res_load(const std::string& rel);  // ww/resources.cpp
// ww/tp_telescope.cpp: WW's telescope view (wipe, scope status)
void telescope_frame();
void telescope_draw();  // its WWHD frame, over TP's HUD
// ww/tp_charm.cpp: the Hero's Charm (enemy health, its bars' fades)
void heros_charm_frame();
void heros_charm_draw(dMeter2Draw_c* d);  // its WWHD enemy / boss bars
// ww/resources.cpp: his resource heap (the jar models are built on it).
JKRHeap* ww_res_heap();
// ww_body.inc: his HD item models, toon lit
void ww_draw_hd_item(J3DModel* model);
// ww/sound.cpp
u32 ww_se_start(u32 id, const Vec* pos, u32 mapinfo, s8 reverb);

namespace {
constexpr int kMagicCap = 32;  // WW: max magic 16, 32 with the upgrade
// TP numbers (WW 0x09 / 0x0A)
constexpr u8 kSmallJar = dItemNo_S_MAGIC_e, kLargeJar = dItemNo_L_MAGIC_e;
// JA_SE_MP_GAUGE_*
constexpr u32 kSeGaugeInc = 0x087D, kSeGaugeDec = 0x087E,
              kSeGaugeDecFin = 0x0881;
// JA_SE_MAGIC_POT_GET_S/L
constexpr u32 kSeJarSmall = 0x0879, kSeJarLarge = 0x087A;
constexpr u32 kSeJarBound = 0x6A07;  // JA_SE_OBJ_M_POT_BOUND
// WW's fill speed: 0x271 raw units a frame, one magic = 25 * (one 4-magic
// pane's width) raw / 4... on GC about 1.25 magic a frame; the gauge sound
// every 2 steps
constexpr float kFillRate = 1.25f;

float g_shown = -1.0f;     // the meter's shown value (magic)
float g_shownMax = -1.0f;  // the meter's shown length (magic): grows 1 a frame
int g_step = 0;            // fill/drain steps (gauge sound every 2nd)
// The meter the shown values belong to (a new one, at a stage load, restarts
// them).
const dMeter2_c* g_meter = nullptr;
u32 g_frame = 0;  // frames of TP's meter execute (lab timing, jar slots)

// Reads up to `n` comma-separated numbers of environment variable `name` into
// `v` (the rest of `v` stays as it was); returns how many (0: not set).
int env_ints(const char* name, int* v, int n) {
  const char* e = std::getenv(name);
  if (!e) {
    return 0;
  }
  int got = 0;
  for (const char* p = e; *p && got < n;) {
    v[got++] = std::atoi(p);
    while (*p && *p != ',') {
      ++p;
    }
    if (*p == ',') {
      ++p;
    }
  }
  return got;
}

// TP's item info, where WW's code queues its magic counts.
dComIfG_item_info_class& item_info() {
  return g_dComIfG_gameInfo.play.mItemInfo;
}

// tww d_meter.cpp dMeter_magicMove (count part)
void apply_counts() {
  dComIfG_item_info_class& info = item_info();
  if (info.mItemMaxMagicCount != 0) {
    int max = dComIfGs_getMaxMagic() + info.mItemMaxMagicCount;
    if (max > kMagicCap) {
      max = kMagicCap;
    }
    if (max < 0) {
      max = 0;
    }
    dComIfGs_setMaxMagic(static_cast<u8>(max));
    info.mItemMaxMagicCount = 0;
  }
  if (info.mItemMagicCount != 0) {
    if (dComIfGs_getMaxMagic() != 0) {
      int magic = dComIfGs_getMagic() + info.mItemMagicCount;
      if (magic < 0) {
        magic = 0;
      }
      dComIfGs_setMagic(static_cast<u8>(magic));
    }
    info.mItemMagicCount = 0;
  }
  if (dComIfGs_getMagic() > dComIfGs_getMaxMagic()) {
    dComIfGs_setMagic(dComIfGs_getMaxMagic());
  }
}

// tww dMeter_magicMove (meter part): length grows 1 a frame, the shown value
// steps toward the save value with the gauge sounds. A new meter (stage load)
// starts at the save values, as WW's meter init does.
void update_shown(const dMeter2_c* meter) {
  const float magic = dComIfGs_getMagic(), max = dComIfGs_getMaxMagic();
  if (meter != g_meter || g_shown < 0.0f) {
    g_meter = meter;
    g_shown = magic;
    g_shownMax = max;
  }
  if (g_shownMax < max) {
    g_shownMax = std::fmin(max, g_shownMax + 1.0f);
  } else if (g_shownMax > max) {
    g_shownMax = std::fmax(max, g_shownMax - 1.0f);
  }
  if (g_shown < magic) {
    g_shown = std::fmin(magic, g_shown + kFillRate);
    if ((++g_step & 1) == 0) {
      ww_se_start(kSeGaugeInc, nullptr,
                  static_cast<u32>(g_shown / (2.0f * kFillRate)), 0);
    }
  } else if (g_shown > magic) {
    g_shown = std::fmax(magic, g_shown - kFillRate);
    if ((++g_step & 1) == 0) {
      ww_se_start(kSeGaugeDec, nullptr, 0, 0);
    }
    if (g_shown <= 0.0f) {
      ww_se_start(kSeGaugeDecFin, nullptr, 0, 0);
    }
  } else {
    g_step = 0;
  }
  item_info().mItemNowMagicCount = static_cast<s16>(g_shown + 0.5f);
}

// TP's oxygen gauge sits in TP's magic meter row: one row down while the WW
// meter shows
void oxygen_row() {
  static float s_base = -1.0e9f;
  static int s_shift = [] {
    int v[1] = {14};
    env_ints("ZM_DEV_O2ROW", v, 1);
    return v[0];
  }();
  if (s_base < -1.0e8f) {
    s_base = g_drawHIO.mOxygenMeterPosY;
  }
  g_drawHIO.mOxygenMeterPosY =
      s_base +
      (magic_granted() && !link_tp_mode() ? static_cast<float>(s_shift) : 0.0f);
}

// ZM_DEV_MAGICTABLE=1: which of TP's drop tables (res/ItemTable/item_table.bin)
// hold magic jars (TP item 8/9)
void lab_table_dump() {
  static bool s_done = false;
  if (s_done || !std::getenv("ZM_DEV_MAGICTABLE")) {
    return;
  }
  s_done = true;
  const u8* t = static_cast<const u8*>(dComIfGp_getItemTable());
  if (!t) {
    return;
  }
  const int n = t[0x0B];
  int with_magic = 0;
  for (int i = 0; i < n; ++i) {
    const u8* row = t + 0x10 + i * 16;
    int s = 0, l = 0;
    for (int k = 0; k < 16; ++k) {
      s += row[k] == 8, l += row[k] == 9;
    }
    if (s || l) {
      ++with_magic;
      zm::dev(
          "table {}: small magic x{} large magic x{} ({:02x} {:02x} {:02x} {:02x} ...)",
          i, s, l, row[0], row[1], row[2], row[3]);
    }
  }
  zm::dev("tables: {} of {} hold magic", with_magic, n);
}

// ZM_DEV_MAGICSAVE=frames: writes the game to its memory card slot that many
// frames in, as Dusklight's autosave writes it (dusk/autosave.cpp
// writeAutoSave: putSave, TP's memory_to_card, checksum, card save); a later
// lab with ZM_LAB_ARGS="--load-save N" loads it back through TP's
// card_to_memory.
void lab_save() {
  static int s_at[1] = {0};
  static const bool s_have = env_ints("ZM_DEV_MAGICSAVE", s_at, 1) > 0;
  static int s_state = 0;
  static u8 s_buf[QUEST_LOG_SIZE * 3];
  if (!s_have || g_frame < static_cast<u32>(s_at[0]) || s_state >= 3) {
    return;
  }
  if (s_state == 0) {
    mDoMemCd_Load();
    s_state = 1;
  } else if (s_state == 1) {
    const s32 st = mDoMemCd_LoadSync(s_buf, sizeof(s_buf), 0);
    if (st == 0) {
      return;
    }
    // no save file yet: a new one
    if (st != 1) {
      std::memset(s_buf, 0, sizeof(s_buf));
    }
    stage_stag_info_class* stag = dComIfGp_getStageStagInfo();
    if (stag) {
      dComIfGs_putSave(dStage_stagInfo_GetSaveTbl(stag));
    }
    dComIfGs_setMemoryToCard(s_buf, dComIfGs_getDataNum());
    mDoMemCdRWm_SetCheckSumGameData(s_buf, dComIfGs_getDataNum());
    g_mDoMemCd_control.save(s_buf, sizeof(s_buf), 0);
    zm::dev("lab: saving slot {} (card load {}) with magic {}/{}",
            static_cast<int>(dComIfGs_getDataNum()) + 1, st,
            static_cast<int>(dComIfGs_getMagic()),
            static_cast<int>(dComIfGs_getMaxMagic()));
    s_state = 2;
  } else if (s_state == 2) {
    const s32 r = mDoMemCd_SaveSync();
    if (r == 0) {
      return;
    }
    zm::dev("lab: save {}", r == 1 ? "written" : "FAILED");
    s_state = 3;
  }
}

// The magic lab switches (file comment and below), once a frame.
void lab_magic() {
  lab_table_dump();
  // ZM_DEV_HURRICANE=1: the Hurricane Spin learned (its save bit) once in play
  static bool s_hurDone = false;
  if (!s_hurDone && daPy_getPlayerActorClass() != nullptr) {
    s_hurDone = true;
    if (const char* h = std::getenv("ZM_DEV_HURRICANE");
        h != nullptr && *h == '1') {
      hurricane_grant();
      zm::dev("lab: Hurricane Spin learned");
    }
  }
  static bool s_done = false;
  if (!s_done) {
    const char* env = std::getenv("ZM_DEV_MAGIC");
    if (!env) {
      s_done = true;
    } else if (daPy_getPlayerActorClass() != nullptr) {  // in play first
      s_done = true;
      int max = 16, now = -1;
      std::sscanf(env, "%d,%d", &max, &now);
      magic_grant();
      if (max > 16) {
        magic_upgrade();
      }
      apply_counts();
      if (now < 0) {
        now = dComIfGs_getMaxMagic();  // lab: full unless told
      }
      dComIfGs_setMagic(static_cast<u8>(
          now > dComIfGs_getMaxMagic() ? dComIfGs_getMaxMagic() : now));
      zm::dev("lab: magic {}/{} (flag {})",
              static_cast<int>(dComIfGs_getMagic()),
              static_cast<int>(dComIfGs_getMaxMagic()),
              static_cast<int>(dComIfGs_isGetMagicUseFlag()));
    }
  }
  static int s_cost[2] = {0, 90};
  static const bool s_haveCost = env_ints("ZM_DEV_MAGICCOST", s_cost, 2) > 0;
  if (s_haveCost && s_cost[1] > 0 && magic_granted() &&
      g_frame % static_cast<u32>(s_cost[1]) == 0) {
    dComIfGp_setItemMagicCount(static_cast<s16>(-s_cost[0]));
    zm::dev("lab: magic cost {}", s_cost[0]);
  }
  // ZM_DEV_MAGICUP=frames: WW's upgrade after that many frames (the meter
  // grows)
  static int s_up[1] = {0};
  static const bool s_haveUp = env_ints("ZM_DEV_MAGICUP", s_up, 1) > 0;
  if (s_haveUp && g_frame == static_cast<u32>(s_up[0])) {
    magic_upgrade();
    zm::dev("lab: magic upgrade");
  }
  // ZM_DEV_JARDROP=frames[,dist[,still]]: a drop from a TP table that rolls
  // hearts/rupees, `dist` in front of him (still=1: not launched, so he can
  // walk into it)
  static int s_drop[3] = {0, 150, 0};
  static const bool s_haveDrop = env_ints("ZM_DEV_JARDROP", s_drop, 3) > 0;
  if (s_haveDrop && s_drop[0] > 0 && g_frame > 60 &&
      g_frame % static_cast<u32>(s_drop[0]) == 0) {
    fopAc_ac_c* pl = daPy_getPlayerActorClass();
    const u8* t = static_cast<const u8*>(dComIfGp_getItemTable());
    if (pl && t) {
      int table = -1;
      for (int i = 0; i < t[0x0B] && table < 0; ++i) {
        const u8* row = t + 0x10 + i * 16;
        int hits = 0;
        for (int k = 0; k < 16; ++k) {
          hits += row[k] <= dItemNo_RED_RUPEE_e;
        }
        if (hits == 16) {
          table = i;  // every roll a heart or a small rupee
        }
      }
      if (table >= 0) {
        cXyz pos = pl->current.pos;
        pos.x += cM_ssin(pl->shape_angle.y) * s_drop[1];
        pos.z += cM_scos(pl->shape_angle.y) * s_drop[1];
        pos.y += 50.0f;
        zm::dev("lab: table {} drop", table);
        f32 zero = 0.0f, up = 0.0f;
        fopAcM_createItemFromTable(
            &pos, table, -1, fopAcM_GetRoomNo(pl), nullptr, 0, nullptr,
            s_drop[2] ? &zero : nullptr, s_drop[2] ? &up : nullptr, false);
      }
    }
  }
  lab_save();
}

// dev: the save's magic and max whenever they change (once there is magic).
void trace_changes() {
  static int s_magic = -1, s_max = -1;
  const int magic = dComIfGs_getMagic(), max = dComIfGs_getMaxMagic();
  if (magic != s_magic || max != s_max) {
    if (max != 0 || s_max > 0) {
      zm::dev("magic: {}/{}", magic, max);
    }
    s_magic = magic;
    s_max = max;
  }
}

// Replaces dMeter2_Execute (TP's meter, once a frame): after TP's own, the
// telescope and Hero's Charm frames, then the queued magic counts applied and
// the shown meter moved.
void on_meter2_execute(ModContext*, void* args, void* retval, void*) {
  dMeter2_c* meter = mods::arg<dMeter2_c*>(args, 0);
  const int r = Meter2Execute::g_orig(meter);
  zm::telescope_frame();
  zm::heros_charm_frame();
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
  ++g_frame;
  lab_magic();
  apply_counts();
  update_shown(meter);
  oxygen_row();
  trace_changes();
}

// ---- HUD ----

// Fills the box (x0, y0)..(x1, y1), `top` colour at its top blending to
// `bottom`; nothing when it is empty.
void box(J2DGrafContext* g, float x0, float y0, float x1, float y1,
         JUtility::TColor top, JUtility::TColor bottom) {
  if (x1 <= x0 || y1 <= y0) {
    return;
  }
  g->setColor(top, top, bottom, bottom);
  g->fillBox(JGeometry::TBox2<f32>(x0, y0, x1, y1));
}

// A colour with alpha `a` clamped to 0..255.
JUtility::TColor rgba(int r, int gr, int b, float a) {
  return JUtility::TColor(static_cast<u8>(r), static_cast<u8>(gr),
                          static_cast<u8>(b),
                          static_cast<u8>(a < 0     ? 0
                                          : a > 255 ? 255
                                                    : a));
}

// Draws WW's magic meter under TP's hearts (file comment: HUD), at TP's HUD
// alpha, once magic is given; never for TP Link.
void draw_meter(dMeter2Draw_c* d) {
  // (TP Link: TP's HUD, no WW meter; his magic stays in the save)
  if (link_tp_mode()) {
    return;
  }
  if (!magic_granted() || g_shownMax <= 0.0f || d->mpLifeParent == nullptr) {
    return;
  }
  const float hud = d->mpLifeParent->getAlphaRate();
  if (hud <= 0.0f) {
    return;
  }
  // the hearts on screen: left edge, lowest bottom, pitch
  int hearts = dComIfGs_getMaxLife() / 5;
  if (hearts < 1) {
    hearts = 1;
  }
  if (hearts > 20) {
    hearts = 20;
  }
  float left = 1.0e9f, bottom = -1.0e9f;
  for (int i = 0; i < hearts; ++i) {
    if (!d->mpLifeParts[i]) {
      continue;
    }
    const Vec a = d->mpLifeParts[i]->getPanePtr()->getGlbVtx(0),
              b = d->mpLifeParts[i]->getPanePtr()->getGlbVtx(3);
    left = std::fmin(left, std::fmin(a.x, b.x));
    bottom = std::fmax(bottom, std::fmax(a.y, b.y));
  }
  if (left > 1.0e8f || !d->mpLifeParts[0]) {
    return;
  }
  const Vec h0 = d->mpLifeParts[0]->getPanePtr()->getGlbVtx(0),
            h0b = d->mpLifeParts[0]->getPanePtr()->getGlbVtx(3);
  float pitch = std::fabs(h0b.x - h0.x);
  if (hearts > 1 && d->mpLifeParts[1]) {
    pitch = std::fabs(d->mpLifeParts[1]->getPanePtr()->getGlbVtx(0).x - h0.x);
  }
  const float u = pitch / 39.7f;  // WWHD: heart pitch 39.7 bar units
  static int s_tune[2] = {0, 0};
  static const int s_haveTune = env_ints("ZM_DEV_MAGICHUD", s_tune, 2);
  (void)s_haveTune;
  // TP's heart panes reach ~5 units left of / ~6.5 units below the heart drawn:
  // WWHD's frame starts under the first heart's left edge, 8 units under the
  // hearts (measured on a WWHD frame, 1280x720: heart pitch 28.6 px,
  // frame 42.7..331.7 x 52..72, bar 57..65)
  //
  // bar left (frame left = 10 units before it)
  const float x0 = left + (15.0f + s_tune[0]) * u;
  const float cy = bottom + (1.5f + 14.6f + s_tune[1]) * u;  // frame centre
  // bar length (190 at 16, 380 at 32)
  const float full = 380.0f * g_shownMax / 32.0f;
  const float fill = 380.0f * g_shown / 32.0f;

  J2DGrafContext* g = dComIfGp_getCurrentGrafPort();
  g->setup2D();
  // colours as WWHD shows them, un-blended from that frame with the layout's
  // pane alphas (frame 128, base 220): frame grey-green, base dark green, the
  // bar's segments (0,211,0) / (0,255,0)
  const JUtility::TColor frame = rgba(122, 159, 132, 128.0f * hud),
                         base = rgba(51, 86, 59, 220.0f * hud);
  box(g, x0 - 10.0f * u, cy - 14.6f * u, x0 + (full + 10.0f) * u,
      cy + 14.6f * u, frame, frame);
  box(g, x0 - 3.0f * u, cy - 9.0f * u, x0 + (full + 3.0f) * u, cy + 9.0f * u,
      base, base);
  // bar: 4-magic segments, dark first
  const float seg = 380.0f / 8.0f;
  for (int i = 0; i * seg < fill; ++i) {
    const float s0 = i * seg, s1 = std::fmin(fill, (i + 1) * seg);
    const JUtility::TColor c =
        (i & 1) ? rgba(0, 255, 0, 255.0f * hud) : rgba(0, 211, 0, 255.0f * hud);
    box(g, x0 + s0 * u, cy - 6.0f * u, x0 + s1 * u, cy + 6.0f * u, c, c);
  }
}

// Replaces dMeter2Draw_c::draw: after TP's HUD, the magic meter, the Hero's
// Charm bars and, when TP's scope did not draw it, the telescope view.
void on_meter2_draw(ModContext*, void* args, void*, void*) {
  dMeter2Draw_c* d = mods::arg<dMeter2Draw_c*>(args, 0);
  Meter2DrawDraw::g_orig(d);
  draw_meter(d);
  zm::heros_charm_draw(d);
  zm::telescope_draw();
}

// ---- jars ----

// The jar drop chances in % (lab ZM_DEV_JARS, file comment).
struct JarTune {
  int share = 20, extra = 30, large = 25;
};
// Returns them, read once.
const JarTune& jar_tune() {
  static const JarTune t = [] {
    JarTune j;
    int v[3] = {j.share, j.extra, j.large};
    env_ints("ZM_DEV_JARS", v, 3);
    j.share = v[0];
    j.extra = v[1];
    j.large = v[2];
    return j;
  }();
  return t;
}

bool is_jar(int item) { return item == kSmallJar || item == kLargeJar; }

// a TP table roll: hearts and the small rupees may become a jar
void on_table_roll(ModContext*, void* args, void* retval, void*) {
  const u8 table = mods::arg<u8>(args, 0);
  u8 item = ItemNoFromTable::g_orig(table);
  if (link_tp_mode()) {  // TP Link: TP's tables as they are
    if (retval) {
      *static_cast<u8*>(retval) = item;
    }
    return;
  }
  const int magic = dComIfGs_getMagic(), max = dComIfGs_getMaxMagic();
  const bool swappable =
      item == dItemNo_HEART_e || item == dItemNo_GREEN_RUPEE_e ||
      item == dItemNo_BLUE_RUPEE_e || item == dItemNo_YELLOW_RUPEE_e ||
      item == dItemNo_RED_RUPEE_e;
  if (swappable && max != 0 && magic < max) {
    const JarTune& t = jar_tune();
    const int chance = t.share + (magic < max / 2 ? t.extra : 0);
    if (cM_rndF(100.0f) < static_cast<float>(chance)) {
      const u8 jar =
          cM_rndF(100.0f) < static_cast<float>(t.large) ? kLargeJar : kSmallJar;
      zm::dev("magic jar: table {} {} -> {}", static_cast<int>(table),
              static_cast<int>(item),
              jar == kLargeJar ? "large jar" : "small jar");
      item = jar;
    }
  }
  if (retval) {
    *static_cast<u8*>(retval) = item;
  }
}

// TP turns jars into green rupees: WW's rule instead (only before magic is
// given)
void on_check_itemno(ModContext*, void* args, void* retval, void*) {
  const int item = mods::arg<int>(args, 0);
  u8 r;
  // (TP Link: TP's rule)
  if (is_jar(item) && !link_tp_mode()) {
    r = magic_granted() ? static_cast<u8>(item)
                        : static_cast<u8>(dItemNo_GREEN_RUPEE_e);
  } else {
    r = CheckItemNo::g_orig(item);
  }
  if (retval) {
    *static_cast<u8*>(retval) = r;
  }
}

// TP's daItem_c::itemGetNextExecute has no get for jars (its default branch
// only reports it): picked up as TP picks up a heart (procInitSimpleGetDemo +
// the item's get), with WW's sound
void on_item_get_next(ModContext*, void* args, void*, void*) {
  daItem_c* it = mods::arg<daItem_c*>(args, 0);
  const bool fresh = !it->checkFlag(daItem_c::FLAG_DELETE_ITEM_e) &&
                     !it->checkFlag(daItem_c::FLAG_INIT_GET_ITEM_e);
  ItemGetNext::g_orig(it);  // flags, item bit, collision off
  if (!fresh || !is_jar(it->m_itemNo)) {
    return;
  }
  it->procInitSimpleGetDemo();
  ww_se_start(it->m_itemNo == kLargeJar ? kSeJarLarge : kSeJarSmall, nullptr, 0,
              0);
  // TP item_func_S/L_MAGIC: magic count +4 / +8 (= WW's)
  execItemGet(it->m_itemNo);
  zm::dev("magic jar picked up: {}",
          it->m_itemNo == kLargeJar ? "large +8" : "small +4");
}

// WW HD's jar models, one instance per jar on screen
struct JarModel {
  fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
  J3DModel* model = nullptr;
  u32 last_frame = 0;
  bool large = false;
};
// The instances; one not drawn for over 2 frames is taken for another jar of
// its size.
JarModel g_jars[16];
// The small and large jar models' data, loaded on first use.
J3DModelData* g_jarData[2] = {nullptr, nullptr};
// The heap they were loaded on (his resource heap: a new one drops them).
JKRHeap* g_jarHeap = nullptr;
bool g_jarMissing = false;  // the converted jar models are missing: none drawn

// Makes `h` the current heap while it lives.
struct HeapScope {
  JKRHeap* prev;
  explicit HeapScope(JKRHeap* h) : prev(h->becomeCurrentHeap()) {}
  ~HeapScope() { prev->becomeCurrentHeap(); }
};

// Returns the WW HD jar model instance for jar `it`, made on first use; null
// when none can be had (no heap, models missing or not built, every instance
// in use).
J3DModel* jar_model(daItem_c* it) {
  JKRHeap* heap = ww_res_heap();
  if (!heap || g_jarMissing) {
    return nullptr;
  }
  if (heap != g_jarHeap) {  // HD Link (re)loaded: his heap is new
    g_jarHeap = heap;
    g_jarData[0] = g_jarData[1] = nullptr;
    for (JarModel& j : g_jars) {
      j = JarModel();
    }
  }
  const bool large = it->m_itemNo == kLargeJar;
  J3DModelData*& data = g_jarData[large ? 1 : 0];
  if (!data) {
    u8* bmd = ww_res_load(large ? "always/mpodb.bmd" : "always/mpoda.bmd");
    if (!bmd) {
      zm::dev("magic jar: always/mpoda.bmd / mpodb.bmd missing (reconvert)");
      g_jarMissing = true;
      return nullptr;
    }
    HeapScope scope(heap);
    data = dRes_info_c::loaderBasicBmd('BMDR', bmd);
    if (!data) {
      return nullptr;
    }
  }
  const fpc_ProcID id = fopAcM_GetID(it);
  JarModel* free = nullptr;
  for (JarModel& j : g_jars) {
    if (j.id == id && j.large == large && j.model) {
      j.last_frame = g_frame;
      return j.model;
    }
    if (!free && (j.id == fpcM_ERROR_PROCESS_ID_e ||
                  (g_frame - j.last_frame > 2 && j.large == large))) {
      free = &j;
    }
  }
  if (!free) {
    return nullptr;
  }
  if (!free->model || free->large != large) {
    HeapScope scope(heap);
    // his item models' diff flags
    free->model = mDoExt_J3DModel__create(data, 0x80000, 0x37221222);
    if (!free->model) {
      return nullptr;
    }
  }
  free->id = id;
  free->large = large;
  free->last_frame = g_frame;
  return free->model;
}

// Replaces daItem_Draw: a jar is drawn with WW HD's jar model, any other item
// by TP's draw.
void on_item_draw(ModContext*, void* args, void* retval, void*) {
  daItem_c* it = mods::arg<daItem_c*>(args, 0);
  if (!is_jar(it->m_itemNo)) {
    const int r = ItemDraw::g_orig(it);
    if (retval) {
      *static_cast<int*>(retval) = r;
    }
    return;
  }
  if (retval) {
    *static_cast<int*>(retval) = 1;
  }
  if (!it->mpModel || !it->chkDraw()) {
    return;  // TP's blink before it vanishes
  }
  J3DModel* m = jar_model(it);
  if (!m) {
    return;
  }
  // upright, turned about Y only (tww daItem_c::setBaseMtx for jars: no rupee
  // tumble)
  mDoMtx_stack_c::transS(it->current.pos);
  mDoMtx_stack_c::YrotM(it->shape_angle.y);
  m->setBaseTRMtx(mDoMtx_stack_c::get());
  ww_draw_hd_item(m);
}

// TP moves a jar as a rupee (itemActionForRupee: X tumble, slides on); WW's
// itemActionForEmono instead: no tumble, it stops on the ground and turns
// slowly about Y there
void on_item_execute(ModContext*, void* args, void* retval, void*) {
  daItem_c* it = mods::arg<daItem_c*>(args, 0);
  const int r = ItemExecute::g_orig(it);
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
  if (!is_jar(it->m_itemNo)) {
    return;
  }
  it->shape_angle.x = it->shape_angle.z = 0;
  // (WW field_0x650: the last fall speed, for the bounce sound's strength)
  static f32 s_fall = 0.0f;
  if (it->mAcch.ChkGroundLanding()) {
    ww_se_start(kSeJarBound, &it->current.pos,
                static_cast<u32>(std::fmin(100.0f, std::fabs(s_fall) * 4.0f)),
                0);
  }
  if (it->speed.y != 0.0f) {
    s_fall = it->speed.y;
  }
  if (it->mAcch.ChkGroundHit()) {
    it->speedF = 0.0f;
  }
}
}  // namespace

void magic_grant() {
  if (dComIfGs_getMaxMagic() != 0 && dComIfGs_isGetMagicUseFlag()) {
    return;
  }
  // TP: flag on; max 0 -> max count +16, magic count +16 (WW's Deku Leaf)
  dComIfGs_onGetMagicUseFlag();
}

void magic_upgrade() {
  magic_grant();
  // WW item_func_max_mp_up1: max only (capped at 32 when applied)
  dComIfGp_setItemMaxMagicCount(kMagicCap);
}

bool magic_granted() { return dComIfGs_getMaxMagic() != 0; }

// The Hurricane Spin (WW: Orca's lesson sets event bit 0B20;
// procCutTurnMove_init reads it, with sword + magic >= 2). WW event bits here
// aren't saved (bridge.cpp), so it is one bit of the save's
// dSv_player_status_a_c::unk29 (0x1D), which TP zeroes on a new game and never
// reads: bit 0 Switch Link, bit 1 the ring's page, bit 2 this.
namespace {
u8& hurricane_byte() {
  return g_dComIfG_gameInfo.info.getPlayer().getPlayerStatusA().unk29;
}
}  // namespace
void hurricane_grant() { hurricane_byte() |= 4; }
bool hurricane_learned() { return (hurricane_byte() & 4) != 0; }

int magic_shown() {
  return g_shown < 0.0f ? dComIfGs_getMagic()
                        : static_cast<int>(g_shown + 0.5f);
}

void install_telescope_hooks();  // ww/tp_telescope.cpp

ModResult install_magic_hooks(ModError*) {
  install_telescope_hooks();
  if (mods::hook::replace<Meter2Execute>(on_meter2_execute) != MOD_OK) {
    zm::dev("magic: could not hook dMeter2_Execute");
  }
  if (mods::hook::replace<Meter2DrawDraw>(on_meter2_draw) != MOD_OK) {
    zm::dev("magic: could not hook dMeter2Draw_c::draw");
  }
  if (mods::hook::replace<ItemNoFromTable>(on_table_roll) != MOD_OK) {
    zm::dev("magic: could not hook fopAcM_getItemNoFromTableNo");
  }
  if (mods::hook::replace<CheckItemNo>(on_check_itemno) != MOD_OK) {
    zm::dev("magic: could not hook check_itemno");
  }
  if (mods::hook::replace<ItemGetNext>(on_item_get_next) != MOD_OK) {
    zm::dev("magic: could not hook daItem_c::itemGetNextExecute");
  }
  if (mods::hook::replace<ItemDraw>(on_item_draw) != MOD_OK) {
    zm::dev("magic: could not hook daItem_Draw");
  }
  if (mods::hook::replace<ItemExecute>(on_item_execute) != MOD_OK) {
    zm::dev("magic: could not hook daItem_Execute");
  }
  return MOD_OK;
}
}  // namespace zm

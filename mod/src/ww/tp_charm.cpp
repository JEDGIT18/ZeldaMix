// The Hero's Charm for WW Link in TP (user picks 2026-11-02, memory
// zeldamix-magic-items). Look = Wind Waker HD, logic = Wind Waker's (tww
// d_meter.cpp dMeter_enemyMove, d_a_player_main.cpp checkMaskDraw), read from
// TP's enemies.
//
// Worn: WW keeps it in the collection (dComIfGs_isCollect(4, 1)), set in the
// Collection screen. Here it is a WW ring item (TP number 0xDF) on X / Y: its
// button toggles worn / not worn where WW lets him change items (port rule in
// daPy_lk_c::checkNewItemChange -> heros_charm_button; WW's JA_SE_ITEM_EQUIP_ON
// / OFF), its icon is WWHD's gold mask worn and the black-eyed one off
// (tp_ring.cpp). Saved: one bit of the save's dSv_player_status_a_c::unk29
// (0x1D), which TP zeroes on a new game and never reads: bit 0 Switch Link, bit
// 1 the ring's page, bit 2 the Hurricane Spin, bit 3 this. No cost (WW: none).
//
// While worn (WW Link plays, not the wolf, not in TP's events: WW hides both
// bars in events and menus):
//  - the enemy bar (WW dMeter_zakoEnemyMove): on the Z-LOCKED enemy only (TP's
//    attention: LockonTarget(0) while LockonTruth, group ENEMY, not a boss
//    below, its max health > 0), beside its projected attention point: 50 (WW
//    screen units) right of it, or left of it (bar's right end 50 left) when
//    the point is on the right half; fades in over 10 frames (alpha (n / 10)^2)
//    and out the same; fill = health / max health. Look: WWHD EnemyHP_00.
//  - the boss bar (WW dMeter_bossEnemyMove): for a TP boss or miniboss in the
//    room (kBosses, user pick), bottom centre (WWHD Main_00 L_BossHP_00, y
//    -301): WW's intro (rises 80 GC units over 10 frames while the bar is
//    empty, then fills to the health over 20), fade in 10 frames, skull chatter
//    every 300-500 frames and its eyes glowing every other 80-116 frame phase
//    (WW dMeter_bossAnime / bossEyeAnime) with WWHD's LoopBossIcon_00 keys. Its
//    fixed-width stripes crop at the right edge as HP drops (WWHD
//    BossHP_00_BossHP.bflan). Look: WWHD BossHP_00.
//  - the mask on his head (WW: Link.bfres 'yamu' on the head joint):
//    ww_body.inc's draw list, while WW Link is drawn and TP's demo system
//    doesn't hold Link (WW checkMaskDraw: no demo actor).
// Max health: TP's actors have no max health WW's way (user pick 4): the
// highest health seen for each enemy since it appeared (by process id, all
// enemies tracked while the charm is owned), so a boss phase that raises it
// fills the bar.
//
// WWHD's bars (EnemyHP_00 / BossHP_00 layouts, permanent_2d pack): frame window
// (36,0,0) alpha 160, base black alpha 245, bar white (235,5,5) / black
// (190,5,5) over the Magic_00 half-white texture (enemy 1 tile, boss 4 tiles);
// drawn as plain boxes like the magic meter (tp_magic.cpp: its measured WWHD
// colours show the white half as the average of the two colours and the black
// half as the black colour). Layout units: 1280 x 720, screen = units x ortho
// height / 720.
//
// Lab: ZM_DEV_WWITEMS=heros_charm ZM_DEV_WWITEMS_X=heros_charm (tp_ring.cpp),
// ZM_DEV_CHARMWORN=1 (worn once in play),
//      ZM_DEV_CHARMTRACE=1 (bar state every 30 frames),
//      ZM_DEV_CHARMDRAIN=n[,frames] (boss loses n), ZM_DEV_MASKFACE
//      (ww_body.inc). Traces "charm: ..." always on changes (worn, target,
//      health, boss).
#include "mod.hpp"

#include "d/d_attention.h"
#include "d/d_com_inf_game.h"
#include "d/d_demo.h"
#include "d/d_meter2_draw.h"
#include "d/d_pane_class.h"
#include "d/actor/d_a_player.h"
#include "f_op/f_op_actor_iter.h"
#include "f_op/f_op_actor_mng.h"
#include "f_pc/f_pc_name.h"
#include "m_Do/m_Do_graphic.h"
#include "m_Do/m_Do_lib.h"
#include "JSystem/J2DGraph/J2DGrafContext.h"
#include "JSystem/J2DGraph/J2DOrthoGraph.h"
#include "JSystem/J2DGraph/J2DPicture.h"
#include "SSystem/SComponent/c_math.h"
#include "ww/zm_charm.hpp"
#include "ww/zm_ww_ring.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>

namespace zm {
bool link_tp_mode();  // ww_linkswitch.inc
// hooks.cpp: WW Link is the one shown (playing, or drawn in TP's event)
bool ww_link_shown();
u8* ww_res_load(const std::string& rel);  // ww/resources.cpp
// ww/sound.cpp
u32 ww_se_start(u32 id, const Vec* pos, u32 mapinfo, s8 reverb);
// Defined below (API).
bool heros_charm_worn();
bool heros_charm_mask_shown();

namespace {

constexpr u8 kWornBit = 8;  // unk29 bit 3
// JA_SE_ITEM_EQUIP_ON / OFF (WW d_menu_collect.cpp)
constexpr u32 kSeEquipOn = 0x08B7, kSeEquipOff = 0x08B8;

// the boss bar's fights and how far each really is: ww/tp_charm_boss.cpp
// (per-boss TP progress sources, critic r1)
int boss_rank(s16 name) { return charm_boss_rank(name); }

// Returns the save byte that holds the worn bit (unk29; see the file comment).
u8& save_byte() {
  return g_dComIfG_gameInfo.info.getPlayer().getPlayerStatusA().unk29;
}

// ---- max health: the highest seen per enemy ----
struct Seen {
  s16 max = 0;
  u32 frame = 0;  // the g_frame it was last seen
};
// Per enemy, by process id; an enemy the frame's scan misses is dropped.
std::unordered_map<fpc_ProcID, Seen> g_seen;
u32 g_frame = 0;  // heros_charm_frame's count
// this frame's boss (tp_charm_boss.cpp), found by the scan
fopAc_ac_c* g_boss = nullptr;
int g_bossRank = 99;   // its place in the boss list (99: none)
CharmBoss g_bossInfo;  // its progress / state

// fopAcIt_Judge callback: an enemy's highest health, and the frame's boss
// (the first in the boss list).
void* scan_actor(void* p, void*) {
  fopAc_ac_c* a = static_cast<fopAc_ac_c*>(p);
  if (a == nullptr || !fopAcM_IsActor(a) || a->group != fopAc_ENEMY_e) {
    return nullptr;
  }
  Seen& s = g_seen[fopAcM_GetID(a)];
  if (a->health > s.max) {
    s.max = a->health;
  }
  s.frame = g_frame;
  const int r = boss_rank(fopAcM_GetName(a));
  CharmBoss info;
  // first in the list wins; of the same fight's copies (Stallord's two phases)
  // the one further on
  if (r >= 0 && r <= g_bossRank && charm_boss_info(a, &info)) {
    if (r < g_bossRank || info.fill < g_bossInfo.fill) {
      g_boss = a;
      g_bossRank = r;
      g_bossInfo = info;
    }
  }
  return nullptr;
}

// Returns the highest health seen for `a`, 0 if it was never seen.
int max_health(const fopAc_ac_c* a) {
  const auto it = g_seen.find(fopAcM_GetID(a));
  return it == g_seen.end() ? 0 : it->second.max;
}

// ---- the bars' state (WW's counters: sub_meter_class mUserArea fields) ----
// The enemy bar (WW dMeter_zakoEnemyMove).
struct Zako {
  int fade = 0;  // WW field_0x0560.mUserArea: 0..10
  // the target shown (kept while it fades out)
  fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
  f32 ratio = 1.0f;       // health / max
  int hp = -1, max = -1;  // (traces)
} g_zako;

// The boss bar (WW dMeter_bossEnemyMove); hp / max are traces only.
struct Boss {
  fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
  int intro = 0;  // WW field_0x0448[0]: 0..30 (rise 10, fill 20)
  int fade = 0;   // WW field_0x0448[1]: 0..10
  f32 ratio = 1.0f;
  // WW field_0x03d8 / 0x0410: chatter counter, next chatter (300..500)
  int skull = 0, skull_end = 400;
  // WW field_0x0368 / 0x03a0: eye phase counter, its length ((40..58) x 2)
  int eye = 0, eye_end = 96;
  bool eye_on = false;  // WW bossEyeFlag
  int hp = -1, max = -1;
} g_bossBar;

// Returns whether the bars may show this frame (worn, WW Link shown, no TP
// event, not the wolf).
bool can_show() {
  if (!heros_charm_worn() || link_tp_mode() || !ww_link_shown()) {
    return false;
  }
  if (dComIfGp_event_runCheck()) {
    return false;  // (WW: not in events)
  }
  return !daPy_py_c::checkNowWolf();  // (the wolf isn't WW Link)
}

// dev ZM_DEV_CHARMMARK=dx,dy: a white dot on the projected attention point; the
// enemy bar moved dx, dy layout units
bool g_mark = false;
int g_markDx = 0, g_markDy = 0;
const bool g_markRead = [] {
  if (const char* e = std::getenv("ZM_DEV_CHARMMARK")) {
    g_mark = true;
    std::sscanf(e, "%d,%d", &g_markDx, &g_markDy);
  }
  return true;
}();

// Returns whether ZM_DEV_CHARMTRACE is set.
bool trace_on() {
  static const bool s_on = std::getenv("ZM_DEV_CHARMTRACE") != nullptr;
  return s_on;
}

// Lab ZM_DEV_CHARMWORN=1: the charm worn, once, when the player first exists.
void lab_worn() {
  static bool s_done = false;
  if (s_done || daPy_getPlayerActorClass() == nullptr) {
    return;
  }
  s_done = true;
  if (const char* v = std::getenv("ZM_DEV_CHARMWORN");
      v != nullptr && *v == '1') {
    save_byte() |= kWornBit;
    dev("lab: Hero's Charm worn (owned {})", ww_item_owned(kRingHerosCharm));
  }
}

// ZM_DEV_CHARMDRAIN=n[,frames[,start]]: the room's boss loses n health every
// `frames` (default 60) frames (a bar that moves without a real fight; lab
// only); start = health given once to a boss at 0 (Diababa has none until a
// bomb stuns her)
void lab_drain() {
  static int s_v[3] = {0, 60, 0};
  static const bool s_on = [] {
    const char* e = std::getenv("ZM_DEV_CHARMDRAIN");
    if (e != nullptr) {
      std::sscanf(e, "%d,%d,%d", &s_v[0], &s_v[1], &s_v[2]);
    }
    return e != nullptr && s_v[1] > 0;
  }();
  static fpc_ProcID s_started = fpcM_ERROR_PROCESS_ID_e;
  if (s_on && g_boss != nullptr && s_v[2] > 0 && g_boss->health == 0 &&
      s_started != fopAcM_GetID(g_boss) && !dComIfGp_event_runCheck()) {
    s_started = fopAcM_GetID(g_boss);
    g_boss->health = static_cast<s16>(s_v[2]);
    dev("lab: boss health set to {}", s_v[2]);
  }
  if (!s_on || g_boss == nullptr || g_frame % static_cast<u32>(s_v[1]) != 0 ||
      dComIfGp_event_runCheck()) {
    return;
  }
  if (g_boss->health > s_v[0]) {
    g_boss->health -= static_cast<s16>(s_v[0]);
    dev("lab: boss drained to {}", static_cast<int>(g_boss->health));
  }
}

// ZM_DEV_CHARMPOKE=frames: every that many frames of a begun fight, one more
// step of the boss's own counter (lab)
void lab_poke() {
  static const int s_every = std::getenv("ZM_DEV_CHARMPOKE")
                                 ? std::atoi(std::getenv("ZM_DEV_CHARMPOKE"))
                                 : 0;
  static int s_n = 0;
  if (s_every <= 0 || g_boss == nullptr || !g_bossInfo.begun ||
      g_bossInfo.beaten || dComIfGp_event_runCheck()) {
    return;
  }
  if (++s_n % s_every == 0) {
    charm_boss_poke(g_boss);
  }
}

// Once a frame: the enemy bar follows the Z-locked enemy (when `show`) and
// fades in or out.
void zako_frame(bool show) {
  dAttention_c* att = dComIfGp_getAttention();
  fopAc_ac_c* t = nullptr;
  if (show && att != nullptr && att->LockonTruth()) {
    t = att->LockonTarget(0);
    if (t != nullptr &&
        (t->group != fopAc_ENEMY_e || boss_rank(fopAcM_GetName(t)) >= 0 ||
         max_health(t) <= 0)) {
      t = nullptr;
    }
  }
  if (t != nullptr) {
    const int max = max_health(t), hp = std::max<int>(0, t->health);
    if (fopAcM_GetID(t) != g_zako.id || hp != g_zako.hp || max != g_zako.max) {
      dev("charm: enemy bar {:#x} (id {}) health {}/{}",
          static_cast<int>(fopAcM_GetName(t)),
          static_cast<int>(fopAcM_GetID(t)), hp, max);
    }
    g_zako.id = fopAcM_GetID(t);
    g_zako.hp = hp;
    g_zako.max = max;
    g_zako.ratio =
        std::clamp(static_cast<f32>(hp) / static_cast<f32>(max), 0.0f, 1.0f);
    if (g_zako.fade < 10) {
      ++g_zako.fade;
    }
  } else {
    if (g_zako.fade > 0) {
      --g_zako.fade;
    }
    if (g_zako.fade == 0 && g_zako.id != fpcM_ERROR_PROCESS_ID_e) {
      dev("charm: enemy bar off");
      g_zako.id = fpcM_ERROR_PROCESS_ID_e;
      g_zako.hp = g_zako.max = -1;
    }
  }
}

// Once a frame: the boss bar's fill, intro, fade, skull chatter and eye phases.
void boss_frame(bool show) {
  // WW (dMeter_enemyMove): only once the boss's intro demo is over, not after
  // it is beaten; and only while Link is in its fight area (critic r1:
  // Dangoro's bar stayed up after a lava respawn outside his arena)
  const CharmBoss& info = g_bossInfo;
  fopAc_ac_c* b =
      show && g_boss != nullptr && info.begun && !info.beaten && info.arena
          ? g_boss
          : nullptr;
  Boss& s = g_bossBar;
  static fpc_ProcID s_tracedId = fpcM_ERROR_PROCESS_ID_e;
  static char s_traced[96] = {};
  static int s_tracedState = -1;
  if (g_boss != nullptr) {  // (trace: the boss's own values on every change)
    const int st =
        (info.begun ? 1 : 0) | (info.beaten ? 2 : 0) | (info.arena ? 4 : 0);
    if (fopAcM_GetID(g_boss) != s_tracedId || st != s_tracedState ||
        std::strcmp(s_traced, info.src) != 0) {
      dev("charm: boss {:#x} {} -> fill {:.2f} begun {} beaten {} arena {}",
          static_cast<int>(fopAcM_GetName(g_boss)), info.src, info.fill,
          static_cast<int>(info.begun), static_cast<int>(info.beaten),
          static_cast<int>(info.arena));
      s_tracedId = fopAcM_GetID(g_boss);
      s_tracedState = st;
      std::snprintf(s_traced, sizeof(s_traced), "%s", info.src);
    }
  }
  if (b != nullptr) {
    const int max = 1000, hp = static_cast<int>(info.fill * 1000.0f + 0.5f);
    // a new fight: WW's intro again (WW: a new meter per stage)
    if (fopAcM_GetID(b) != s.id) {
      s = Boss();
      s.id = fopAcM_GetID(b);
      s.skull_end = static_cast<int>(cM_rndF(200.0f) + 300.0f);
      s.eye_end = static_cast<int>(cM_rndF(18.0f) + 40.0f) * 2;
      dev("charm: boss bar {:#x} (id {})", static_cast<int>(fopAcM_GetName(b)),
          static_cast<int>(s.id));
    }
    s.hp = hp;
    s.max = max;
    s.ratio = std::clamp(info.fill, 0.0f, 1.0f);
    if (s.intro < 30) {
      ++s.intro;
    }
    if (s.fade < 10) {
      ++s.fade;
    } else {  // WW dMeter_bossAnime: the skull's chatter, then its eyes
      if (++s.skull >= s.skull_end) {
        s.skull = 0;
        s.skull_end = static_cast<int>(cM_rndF(200.0f) + 300.0f);
      }
      if (++s.eye == s.eye_end) {
        s.eye = 0;
        s.eye_end = static_cast<int>(cM_rndF(18.0f) + 40.0f) * 2;
        s.eye_on = !s.eye_on;
      }
    }
  } else if (s.fade > 0) {
    --s.fade;
  }
}

// ---- drawing ----
// Returns a new picture of charm/<name>.bti (WW resources), or null if it is
// missing.
J2DPicture* picture(const char* name) {
  u8* res = ww_res_load(std::string("charm/") + name + ".bti");
  if (res == nullptr) {
    return nullptr;
  }
  return new J2DPicture(reinterpret_cast<const ResTIMG*>(res));
}

// Fills (x0, y0)..(x1, y1) in colour (r, gr, b) at alpha `a` (0..255).
void box(J2DGrafContext* g, f32 x0, f32 y0, f32 x1, f32 y1, int r, int gr,
         int b, f32 a) {
  if (x1 <= x0 || y1 <= y0 || a <= 0.0f) {
    return;
  }
  const JUtility::TColor c(static_cast<u8>(r), static_cast<u8>(gr),
                           static_cast<u8>(b),
                           static_cast<u8>(std::clamp(a, 0.0f, 255.0f)));
  g->setColor(c, c, c, c);
  g->fillBox(JGeometry::TBox2<f32>(x0, y0, x1, y1));
}

// the bar's Magic_00 tiles, in the colours measured on WWHD's own enemy bar
// (critic r1, _ref/wwhd_bow aim_locked: halves (248,36,33) / (225,35,33)); WWHD
// keeps the stripes fixed-width (1/2 bar EnemyHP_00, 1/8 bar BossHP_00) and
// crops at the right edge via Magic_01 alpha mask as HP drops
// (EnemyHP_00_BossHP.bflan / BossHP_00_BossHP.bflan, matching tp_magic.cpp)
void bar(J2DGrafContext* g, f32 x0, f32 cy, f32 full, f32 len, f32 half_h,
         int tiles, f32 a) {
  if (full <= 0.0f || len <= 0.0f) {
    return;
  }
  const f32 fill = std::min(len, full);
  const f32 seg = full / static_cast<f32>(tiles * 2);
  for (int i = 0; i < tiles * 2; ++i) {
    const f32 s0 = seg * static_cast<f32>(i);
    if (s0 >= fill) {
      break;
    }
    const f32 s1 = std::min(fill, seg * static_cast<f32>(i + 1));
    if (i & 1) {
      box(g, x0 + s0, cy - half_h, x0 + s1, cy + half_h, 225, 35, 33, a);
    } else {
      box(g, x0 + s0, cy - half_h, x0 + s1, cy + half_h, 248, 36, 33, a);
    }
  }
}

// WWHD LoopBossIcon_00_BossIcon.bflan (40 frames): the skull's lift (its jaw
// drops as much), layout units
f32 skull_lift(int frame) {
  static const struct {
    f32 f, v;
  } kKeys[] = {{0, 0},  {4, 4},  {21, 4}, {22, 0}, {23, 0}, {24, 4},
               {25, 0}, {26, 0}, {27, 4}, {28, 0}, {29, 0}, {30, 3},
               {31, 0}, {32, 0}, {33, 2}, {34, 0}, {35, 0}, {36, 1},
               {37, 0}, {38, 0}, {39, 1}, {40, 0}};
  if (frame <= 0 || frame >= 40) {
    return 0.0f;
  }
  for (size_t i = 1; i < sizeof(kKeys) / sizeof(kKeys[0]); ++i) {
    if (static_cast<f32>(frame) <= kKeys[i].f) {
      const f32 t = (static_cast<f32>(frame) - kKeys[i - 1].f) /
                    (kKeys[i].f - kKeys[i - 1].f);
      return kKeys[i - 1].v + (kKeys[i].v - kKeys[i - 1].v) * t;
    }
  }
  return 0.0f;
}

// Draws the enemy bar beside the target's projected attention point (its last
// good point while it fades); `s` = screen units per layout unit, `hud` = TP's
// HUD alpha.
void draw_zako(J2DGrafContext* g, f32 left, f32 right, f32 s, f32 hud) {
  if (g_zako.fade <= 0 || g_zako.id == fpcM_ERROR_PROCESS_ID_e) {
    return;
  }
  fopAc_ac_c* t = fopAcM_SearchByID(g_zako.id);
  static cXyz s_last(0, 0, 0);
  if (t != nullptr) {
    cXyz p;
    mDoLib_project(&t->attention_info.position, &p);
    // (critic r1: behind the camera it projects far out)
    if (std::fabs(p.x) < 1.0e4f && std::fabs(p.y) < 1.0e4f) {
      s_last = p;
    }
  }
  if (std::fabs(s_last.x) >= 1.0e4f || std::fabs(s_last.y) >= 1.0e4f) {
    return;
  }
  // WW fopMsgM_valueIncrease(10, n, 0)
  const f32 a = hud * (static_cast<f32>(g_zako.fade) / 10.0f) *
                (static_cast<f32>(g_zako.fade) / 10.0f);
  // WWHD (critic r1, _ref/wwhd_bow aim_locked): the frame's top-left corner at
  // the lock arrow's tip (the attention point, the arrow's model origin:
  // ww_attention.cpp); on the right half (WW's flip) its top-right corner there
  const f32 bar_w = 95.0f * s;
  const f32 cx = 0.5f * (left + right);
  const f32 x0 =
      (s_last.x > cx ? s_last.x - (110.5f - 8.0f) * s : s_last.x + 8.0f * s) +
      static_cast<f32>(g_markDx) * s;
  const f32 y = s_last.y + 9.9f * s + static_cast<f32>(g_markDy) * s;
  // EnemyHP_00: frame W_EnemyBaseHP_00 221 x 33 scaled 0.5 x 0.6 at -8, base
  // 101 x 12 at -3, bar 95 x 6 at 0 (left-centre)
  box(g, x0 - 8.0f * s, y - 9.9f * s, x0 + (-8.0f + 110.5f) * s, y + 9.9f * s,
      36, 0, 0, 160.0f * a);
  box(g, x0 - 3.0f * s, y - 6.0f * s, x0 + 98.0f * s, y + 6.0f * s, 0, 0, 0,
      245.0f * a);
  bar(g, x0, y, bar_w, bar_w * g_zako.ratio, 3.0f * s, 1, 255.0f * a);
  if (g_mark) {  // dev ZM_DEV_CHARMMARK: the projected point
    box(g, s_last.x - 2.0f, s_last.y - 2.0f, s_last.x + 2.0f, s_last.y + 2.0f,
        255, 255, 255, 255.0f);
  }
  if (trace_on() && g_frame % 30 == 0) {
    dev("charm: enemy bar at ({:.0f}, {:.0f}) point ({:.0f}, {:.0f}) ortho {:.0f}..{:.0f} alpha {:.2f} fill {:.2f}",
        x0, y, s_last.x, s_last.y, left, right, a, g_zako.ratio);
  }
}

// TP's bottom HUD row (the ITEMS cross and the rupee counter), as the magic
// meter reads TP's own panes: in a narrow window (the bar scaled to the width)
// the boss bar moves up above them (critic r2: it covered both). At the default
// and wider it stays where WWHD has it: it sits between them there (TP's text
// panes are wider than their glyphs, so their boxes would "touch" it).
f32 boss_bar_lift(const dMeter2Draw_c* d, f32 x0, f32 x1, f32 y0, f32 y1, f32 s,
                  bool narrow) {
  if (d == nullptr) {
    return 0.0f;
  }
  f32 new_bottom = y1;
  f32 boxes[6][2];  // (top, bottom of the HUD panes in its width)
  int n = 0;
  // (the rupee / key parent's box spans the key counter's empty room too: the
  // rupee row's own panes instead)
  // (+ the cross's ITEMS / MAP labels: raised over the cross alone, the bar sat
  // on "ITEMS" - critic b94e070 check)
  for (CPaneMgr* m :
       {d->mpButtonCrossParent, d->mpTextI, d->mpTextM, d->mpRupeeParent[0],
        d->mpRupeeParent[1], d->mpRupeeParent[2]}) {
    if (m == nullptr || m->getPanePtr() == nullptr ||
        !m->getPanePtr()->isVisible() || m->getAlphaRate() <= 0.0f) {
      continue;
    }
    const Vec a = m->getPanePtr()->getGlbVtx(0),
              b = m->getPanePtr()->getGlbVtx(3);
    const f32 px0 = std::fmin(a.x, b.x), px1 = std::fmax(a.x, b.x),
              py0 = std::fmin(a.y, b.y), py1 = std::fmax(a.y, b.y);
    if (trace_on() && g_frame % 90 == 0) {
      dev("charm: HUD pane {} box ({:.0f},{:.0f})..({:.0f},{:.0f}) vs boss bar ({:.0f},{:.0f})..({:.0f},{:.0f})",
          m == d->mpButtonCrossParent ? "cross"
          : m == d->mpTextI           ? "ITEMS"
          : m == d->mpTextM           ? "MAP"
                                      : "rupees",
          px0, py0, px1, py1, x0, y0, x1, y1);
    }
    if (narrow && px1 > x0 && px0 < x1) {
      boxes[n][0] = py0, boxes[n][1] = py1, ++n;
    }
  }
  // checked again from where it moved to: raised over the cross, it reached the
  // ITEMS label above it (critic fa5dcf9 check)
  for (bool moved = true; moved;) {
    moved = false;
    const f32 lift = y1 - new_bottom;
    for (int i = 0; i < n; ++i) {
      // (clear of it)
      if (boxes[i][1] <= y0 - lift || boxes[i][0] >= y1 - lift) {
        continue;
      }
      if (boxes[i][0] - 4.0f * s < new_bottom) {
        new_bottom = boxes[i][0] - 4.0f * s, moved = true;
      }
    }
  }
  return y1 - new_bottom;
}
// TP's meter draw of this frame (set by heros_charm_draw, read by draw_boss).
const dMeter2Draw_c* g_drawMeter = nullptr;

// Draws the boss bar at the bottom centre ((cx, cy): the screen's centre),
// raised over TP's bottom HUD row when `s` is below scale_h (narrow window).
void draw_boss(J2DGrafContext* g, f32 cx, f32 cy, f32 s, f32 scale_h, f32 hud) {
  const bool narrow = s < scale_h * 0.999f;
  const Boss& b = g_bossBar;
  if (b.fade <= 0 || b.id == fpcM_ERROR_PROCESS_ID_e) {
    return;
  }
  static J2DPicture* s_skull = nullptr;
  static J2DPicture* s_jaw = nullptr;
  static J2DPicture* s_eye = nullptr;
  static bool s_loaded = false;
  if (!s_loaded) {
    s_loaded = true;
    s_skull = picture("skull");
    s_jaw = picture("jaw");
    s_eye = picture("eye");
    dev("charm: boss skull textures {} {} {}", reinterpret_cast<void*>(s_skull),
        reinterpret_cast<void*>(s_jaw), reinterpret_cast<void*>(s_eye));
  }
  const f32 a = hud * (static_cast<f32>(b.fade) / 10.0f) *
                (static_cast<f32>(b.fade) / 10.0f);
  // WW intro: the meter rises from 80 (GC units: 120 layout units) below while
  // its bar is empty, then the bar fills
  f32 drop = 0.0f, scale = b.ratio;
  if (b.intro <= 10) {
    const f32 v = static_cast<f32>(10 - b.intro) / 10.0f;
    drop = v * v * 120.0f;
    scale = 0.0f;
  } else if (b.intro < 30) {
    scale = b.ratio * static_cast<f32>(b.intro - 10) / 20.0f;
  }
  // N_All_00 at L_BossHP_00 (0, -301): placed by the screen height
  const f32 base_y = cy + 301.0f * scale_h;
  // its whole extent (the skull at -219.5 .. the frame's end at 220, 18.2 up /
  // down) against TP's bottom HUD row
  static f32 s_lift = 0.0f;
  const f32 hud_lift =
      boss_bar_lift(g_drawMeter, cx - 219.5f * s, cx + 220.0f * s,
                    base_y - 18.2f * s, base_y + 18.2f * s, s, narrow);
  if (std::fabs(hud_lift - s_lift) > 0.5f) {
    dev("charm: boss bar raised {:.0f} over TP's bottom HUD (scale {:.3f})",
        hud_lift, s);
    s_lift = hud_lift;
  }
  const f32 nx = cx, ny = base_y - hud_lift + drop * s;
  // BossHP_00: frame 396 x 33 scaled 1 x 0.7 at -176, base 386 x 14 at -171,
  // bar 380 x 8 at -168 (left-centre), 4 tiles
  box(g, nx - 176.0f * s, ny - 11.55f * s, nx + 220.0f * s, ny + 11.55f * s, 36,
      0, 0, 160.0f * a);
  box(g, nx - 171.0f * s, ny - 7.0f * s, nx + 215.0f * s, ny + 7.0f * s, 0, 0,
      0, 245.0f * a);
  const f32 full = 380.0f * s;
  // (WWHD: fixed stripes, right-cropped)
  bar(g, nx - 168.0f * s, ny, full, full * scale, 4.0f * s, 4, 255.0f * a);
  // the skull L_LoopBossIcon_00 at -202: skull 50 x 42 at (0, 3), jaw 50 x 12
  // at (0, -14), both scaled 0.7; eyes 12 x 12 at (-10.1 / 10, -1) in the
  // skull's space (glow, alpha); the chatter lifts the skull and drops the jaw
  const f32 lift = b.fade >= 10 ? skull_lift(b.skull) : 0.0f;
  const f32 ix = nx - 202.0f * s, iy = ny;
  const u8 ia = static_cast<u8>(std::clamp(255.0f * a, 0.0f, 255.0f));
  const f32 sk_x = ix, sk_y = iy - (3.0f + lift) * s;
  if (s_jaw != nullptr) {
    s_jaw->setAlpha(ia);
    s_jaw->draw(ix - 17.5f * s, iy + (14.0f + lift) * s - 4.2f * s, 35.0f * s,
                8.4f * s, false, false, false);
  }
  if (s_skull != nullptr) {
    s_skull->setAlpha(ia);
    s_skull->draw(sk_x - 17.5f * s, sk_y - 14.7f * s, 35.0f * s, 29.4f * s,
                  false, false, false);
  }
  // eyes: WW's on-phase, with WWHD's 5-frame fade in / out
  // (LoopBossIcon_00_BossEye.bflan)
  f32 eye_a = 0.0f;
  if (b.fade >= 10 && b.eye_on) {
    eye_a = std::clamp(std::min(static_cast<f32>(b.eye) / 5.0f,
                                static_cast<f32>(b.eye_end - b.eye) / 5.0f),
                       0.0f, 1.0f);
  }
  if (s_eye != nullptr && eye_a > 0.0f) {
    s_eye->setAlpha(
        static_cast<u8>(std::clamp(255.0f * a * eye_a, 0.0f, 255.0f)));
    for (const f32 ex : {-10.1f, 10.0f}) {
      s_eye->draw(sk_x + (ex * 0.7f - 4.2f) * s, sk_y + (0.7f - 4.2f) * s,
                  8.4f * s, 8.4f * s, false, false, false);
    }
  }
  if (trace_on() && g_frame % 30 == 0) {
    dev("charm: boss bar alpha {:.2f} fill {:.2f} intro {}", a, scale, b.intro);
  }
}

}  // namespace

// ---- API ----
// Worn: the save's worn bit, and the charm owned.
bool heros_charm_worn() {
  return (save_byte() & kWornBit) != 0 && ww_item_owned(kRingHerosCharm);
}

// Button `btn` (0 X, 1 Y) pressed: when it holds the charm, toggles it worn
// with WW's equip sound and returns 0; otherwise returns -1.
int heros_charm_button(u8 btn) {
  if (btn > 1 || link_tp_mode() || ww_ring_select(btn) != kTpHerosCharm ||
      !ww_item_owned(kRingHerosCharm)) {
    return -1;
  }
  const bool on = !heros_charm_worn();
  if (on) {
    save_byte() |= kWornBit;
  } else {
    save_byte() &= static_cast<u8>(~kWornBit);
  }
  ww_se_start(on ? kSeEquipOn : kSeEquipOff, nullptr, 0, 0);
  dev("charm: {} ({})", on ? "worn" : "taken off", btn == 0 ? "X" : "Y");
  return 0;  // (FALSE: no proc, as WW's own non-proc items)
}

// Returns whether WW's mask shows on his head now (ww_body.inc's draw list).
bool heros_charm_mask_shown() {
  if (!heros_charm_worn() || link_tp_mode()) {
    return false;
  }
  daPy_py_c* pl = daPy_getPlayerActorClass();
  if (pl == nullptr || pl->checkWolf()) {
    return false;
  }
  // WW checkMaskDraw: not while a demo (a scripted cutscene's actor) holds him
  return pl->demoActorID == 0 || dDemo_c::m_object == nullptr ||
         dDemo_c::getActor(pl->demoActorID) == nullptr;
}

// Once a frame, from the magic meter (tp_magic.cpp): enemies' health, the
// room's boss, both bars' state. Charm not owned: the health seen and both
// bars are cleared.
void heros_charm_frame() {
  ++g_frame;
  lab_worn();
  if (!ww_item_owned(kRingHerosCharm)) {
    g_seen.clear();
    g_zako = Zako();
    g_bossBar = Boss();
    return;
  }
  // every enemy's health (the max is the highest seen since it appeared), and
  // the room's boss
  g_boss = nullptr;
  g_bossRank = 99;
  g_bossInfo = CharmBoss();
  fopAcIt_Judge(scan_actor, nullptr);
  for (auto it = g_seen.begin(); it != g_seen.end();) {
    it = it->second.frame != g_frame ? g_seen.erase(it) : std::next(it);
  }
  lab_drain();
  lab_poke();
  const bool show = can_show();
  zako_frame(show);
  boss_frame(show);
  static bool s_lastWorn = false;
  if (heros_charm_worn() != s_lastWorn) {
    s_lastWorn = !s_lastWorn;
    dev("charm: {} (mask {})", s_lastWorn ? "on" : "off",
        heros_charm_mask_shown());
  }
}

// Draws both bars over TP's HUD (from the magic meter's draw, tp_magic.cpp);
// `d` is TP's meter draw, nothing is drawn without it.
void heros_charm_draw(dMeter2Draw_c* d) {
  if (g_zako.fade <= 0 && g_bossBar.fade <= 0) {
    return;
  }
  if (d == nullptr || d->mpLifeParent == nullptr) {
    return;
  }
  // (TP's HUD: hidden in menus etc., as the magic meter)
  const f32 hud = d->mpLifeParent->getAlphaRate();
  if (hud <= 0.0f) {
    return;
  }
  J2DGrafContext* g = dComIfGp_getCurrentGrafPort();
  if (g == nullptr) {
    return;
  }
  g->setup2D();
  // TP's visible screen (mDoGph_gInf_c, as TP's own view draws): WWHD's layout
  // scaled to its height, or smaller in a narrow window, so the boss bar keeps
  // WWHD's share of the width (critic r1: at 620 x 1047 it ran off both sides)
  const f32 left = mDoGph_gInf_c::getMinXF(), top = mDoGph_gInf_c::getMinYF();
  const f32 right = mDoGph_gInf_c::getMaxXF(),
            bottom = mDoGph_gInf_c::getMaxYF();
  const f32 scale_h = (bottom - top) / 720.0f;
  const f32 half_w = 0.5f * (right - left);
  // (16:9: the bar's 450 units are 35 % of the width; kept in narrow windows)
  const f32 s = std::min(scale_h, half_w / 375.0f);
  draw_zako(g, left, right, s, hud);
  g_drawMeter = d;
  draw_boss(g, 0.5f * (left + right), 0.5f * (top + bottom), s, scale_h, hud);
  if (trace_on() && g_frame % 90 == 0) {
    dev("charm: screen {:.0f}..{:.0f} x {:.0f}..{:.0f} scale {:.3f} (height {:.3f})",
        left, right, top, bottom, s, scale_h);
  }
}

}  // namespace zm

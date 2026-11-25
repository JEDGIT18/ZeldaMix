// The Hero's Shade lessons 2-7 for WW Link (user design: the Shade gives a WW
// item, then tests it). TP runs every lesson (daNpc_Kn_c, d_a_npc_kn.cpp:
// events, timers, hints, the lesson flags F_0338..F_0344 its message flow
// sets). WW Link is tested with the WW item that stands for each TP hidden
// skill:
//   Shield Attack -> Deku Leaf gust, Back Slice -> Skull Hammer, Helm Splitter
//   -> Fire Arrow, Mortal Draw -> Ice Arrow, Jump Strike -> Light Arrow, Great
//   Spin -> Hurricane Spin
// When the item hits the Shade, TP Link's cut type is that skill's for the one
// call of TP's test proc, so TP's own check passes it. Nothing here acts in
// Switch Link's TP mode.
#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_npc_kn.h"
#include "d/actor/d_a_obj_knBullet.h"
#include "d/d_com_inf_game.h"
#include "d/d_cc_d.h"
#include "d/d_meter2.h"
#include "m_Do/m_Do_controller_pad.h"
#include "f_op/f_op_actor_mng.h"
#include "ww/zm_magic.hpp"
#include "ww/zm_ww_ring.hpp"
#include "d/d_msg_class.h"
#include "d/d_msg_object.h"
#include "d/d_msg_scrn_item.h"

#include <cstdlib>
#include <cstring>
#include <string>

DEFINE_HOOK_SYMBOL("dMsgObject_c::setMessageIndex",
                   void(dMsgObject_c*, u32, u32, bool), MsgSetIndex);
DEFINE_HOOK_SYMBOL("daNpc_Kn_c::Execute", int(daNpc_Kn_c*), KnExecute);
DEFINE_HOOK_SYMBOL("daObjKnBullet_c::col_chk", BOOL(daObjKnBullet_c*),
                   KnBulletColChk);
DEFINE_HOOK_SYMBOL("src/d/d_meter2.cpp#dMeter2_Execute", int(dMeter2_c*),
                   ShadeMeter2Execute);
// TP's test procs (the Shade waits for the skill on him)
#define ZM_KN_TEST(fn) \
  DEFINE_HOOK_SYMBOL("daNpc_Kn_c::" #fn, int(daNpc_Kn_c*, void*), Kn_##fn);
ZM_KN_TEST(teach02_shieldBashWait)
ZM_KN_TEST(teach02_finishWait)
ZM_KN_TEST(teach03_attackWait)
ZM_KN_TEST(teach04_attackWait)
ZM_KN_TEST(teach04_headBreakWait)
ZM_KN_TEST(teach04_finishWait)
ZM_KN_TEST(teach05_surpriseAttackWait)
ZM_KN_TEST(teach06_superJumpWait)
ZM_KN_TEST(teach06_superJumpWaitDivide)
ZM_KN_TEST(teach07_superTurnAttackWait)
ZM_KN_TEST(teach07_superTurnAttackWaitDivide)
#undef ZM_KN_TEST
DEFINE_HOOK_SYMBOL("daNpc_Kn_c::ECut_secondEncount", int(daNpc_Kn_c*, int),
                   KnSecondEncount);
// lab: ZM_DEV_SHADEBOT
DEFINE_HOOK_SYMBOL("mDoCPd_c::read", void(), ShadePadRead);
DEFINE_HOOK_SYMBOL("dMsgScrnItem_c::isOugiID", bool(dMsgScrnItem_c*),
                   MsgItemIsOugi);

// ww_actors.inc: his arrows and their effects, now
namespace ww {
int zm_drop_arrows_now();
}  // namespace ww

namespace zm {
bool link_tp_mode();                        // ww_linkswitch.inc
bool leaf_gust_obj(const cCcD_GObjInf* o);  // ww/tp_dekuleaf.cpp
u32 ww_bgm_start(u32 ja_id);                // ww/sound.cpp
namespace {

// Returns whether environment variable `n` is set.
bool env_on(const char* n) { return std::getenv(n) != nullptr; }

// ---- lab: message dump (ZM_DEV_MSGDUMP=1): every message of the loaded group
// once, then each shown one ----
// Returns a message's text in [p, end) as one trace line (control codes as
// {hex}).
std::string msg_text(const u8* p, const u8* end) {
  std::string s;
  while (p < end && *p != 0) {
    const u8 c = *p;
    if (c == 0x1A && p + 1 < end) {
      const int len = p[1];
      s += "{";
      for (int i = 2; i < len && p + i < end; ++i) {
        s += fmt::format("{:02x}", p[i]);
      }
      s += "}";
      p += len > 1 ? len : 2;
      continue;
    }
    if (c == '\n') {
      s += "\\n";
    } else if (c >= 0x20 && c < 0x7F) {
      s += static_cast<char>(c);
    } else {
      s += fmt::format("\\x{:02x}", c);
    }
    ++p;
  }
  return s;
}

// Traces the loaded message group's messages and flow (FLW1 nodes, FLI1
// labels), once per group data.
void dump_group(dMsgObject_c* mo) {
  static void* s_done = nullptr;
  void* dt = mo->getMsgDtPtrLocal();
  if (dt == nullptr || dt == s_done) {
    return;
  }
  s_done = dt;
  JMSMesgInfo_c* info =
      reinterpret_cast<JMSMesgInfo_c*>(reinterpret_cast<char*>(dt) + 0x20);
  const u32 n =
      *(reinterpret_cast<BE(u16)*>(reinterpret_cast<char*>(dt) + 0x28));
  const u8* dat = reinterpret_cast<const u8*>(info) + info->header.size;
  const u32 dat_size =
      *(const_cast<BE(u32)*>(reinterpret_cast<const BE(u32)*>(dat + 4)));
  zm::dev("msgdump: group {} entries {}",
          static_cast<int>(dMsgObject_getGroupID()), n);
  for (u32 i = 0; i < n; ++i) {
    const auto& e = info->entries[i];
    const u8* t = dat + 8 + static_cast<u32>(e.string_offset);
    zm::dev("msgdump: id {} label {} box {} | {}",
            static_cast<u32>(e.message_id), static_cast<u32>(e.event_label_id),
            static_cast<int>(e.box_kind), msg_text(t, dat + dat_size));
  }
  // the flow (FLW1): every node; message nodes name their message's INF1 entry
  // (and its id)
  const u32 n_sec =
      *(reinterpret_cast<BE(u32)*>(reinterpret_cast<char*>(dt) + 0xC));
  u32 off = 0x20;
  for (u32 si = 0; si < n_sec; ++si) {
    const u8* sec = reinterpret_cast<const u8*>(dt) + off;
    const u32 size =
        *(const_cast<BE(u32)*>(reinterpret_cast<const BE(u32)*>(sec + 4)));
    if (size == 0) {
      break;
    }
    if (std::memcmp(sec, "FLW1", 4) == 0) {
      const u16 n_nodes =
          *(const_cast<BE(u16)*>(reinterpret_cast<const BE(u16)*>(sec + 8)));
      const u16 n_edges =
          *(const_cast<BE(u16)*>(reinterpret_cast<const BE(u16)*>(sec + 10)));
      const u8* nodes = sec + 0x10;
      const BE(u16)* edges =
          reinterpret_cast<const BE(u16)*>(nodes + n_nodes * 8);
      zm::dev("flowdump: nodes {} edges {}", n_nodes, n_edges);
      for (u32 i = 0; i < n_nodes; ++i) {
        const u8* nd = nodes + i * 8;
        const u16 a = (static_cast<u16>(nd[2]) << 8) | nd[3],
                  b = (static_cast<u16>(nd[4]) << 8) | nd[5],
                  c = (static_cast<u16>(nd[6]) << 8) | nd[7];
        if (nd[0] == 1) {
          const u32 id =
              a < n ? static_cast<u32>(info->entries[a].message_id) : 0;
          zm::dev("flowdump: node {} msg entry {} (id {}) next {} sub {} x {}",
                  i, a, id, b, nd[1], c);
        } else if (nd[0] == 2) {
          std::string res;
          for (int k = 0; k < nd[1]; ++k) {
            res += fmt::format(" {}", static_cast<u16>(edges[c + k]));
          }
          zm::dev("flowdump: node {} branch query {} param {} results{}", i, a,
                  b, res);
        } else if (nd[0] == 3) {
          zm::dev("flowdump: node {} event {} next {} params {} {} {} {}", i,
                  nd[1], a, nd[4], nd[5], nd[6], nd[7]);
        } else {
          zm::dev("flowdump: node {} type {} {} {} {} {}", i, nd[0], nd[1], a,
                  b, c);
        }
      }
    }
    if (std::memcmp(sec, "FLI1", 4) == 0) {
      const u16 cnt =
          *(const_cast<BE(u16)*>(reinterpret_cast<const BE(u16)*>(sec + 8)));
      const u16 esz =
          *(const_cast<BE(u16)*>(reinterpret_cast<const BE(u16)*>(sec + 10)));
      for (u32 i = 0; i < cnt; ++i) {
        const u8* e = sec + 0x10 + i * esz;
        const u32 lab = (static_cast<u32>(e[0]) << 24) |
                        (static_cast<u32>(e[1]) << 16) |
                        (static_cast<u32>(e[2]) << 8) | e[3];
        const u16 node = (static_cast<u16>(e[4]) << 8) | e[5];
        zm::dev("flowdump: flow {:#x} starts at node {}", lab, node);
      }
    }
    off += size;
  }
}

void gift_on_message(u32 id);  // below

// Hook (post) of dMsgObject_c::setMessageIndex: the lab dump and trace, and the
// Shade's gifts (gift_on_message).
void on_msg_set_index(ModContext*, void* args, void*, void*) {
  dMsgObject_c* mo = mods::arg<dMsgObject_c*>(args, 0);
  static const bool s_dump = env_on("ZM_DEV_MSGDUMP");
  if (s_dump) {
    dump_group(mo);
  }
  if (s_dump || env_on("ZM_DEV_SHADETRACE")) {
    zm::dev("msg shown: id {} (asked {}) group {} (sword {:#x} shield {:#x})",
            mo->getMessageIDLocal(), mods::arg<u32>(args, 1),
            static_cast<int>(dMsgObject_getGroupID()),
            static_cast<int>(dComIfGs_getSelectEquipSword()),
            static_cast<int>(dComIfGs_getSelectEquipShield()));
  }
  gift_on_message(mo->getMessageIDLocal());
}

// ---- the lessons ----
// Returns whether the stage is the Hero's Shade's (F_SP200).
bool shade_stage() {
  const char* st = ::dComIfGp_getStartStageName();
  return st != nullptr && std::strcmp(st, "F_SP200") == 0;
}
// Returns whether the lessons are WW Link's: the Shade's stage, not Switch
// Link's TP mode.
bool ww_lessons() { return shade_stage() && !link_tp_mode(); }

// The WW item standing for each TP hidden skill, as TP's lesson checks it (TP
// Link's cut type)
enum ShadeItem {
  kItemNone = -1,
  kItemGust,
  kItemHammer,
  kItemFire,
  kItemIce,
  kItemLight
};
constexpr const char* kItemName[] = {"Deku Leaf gust", "Skull Hammer",
                                     "Fire Arrow", "Ice Arrow", "Light Arrow"};
constexpr u8 kItemCut[] = {
    daPy_py_c::CUT_TYPE_GUARD_ATTACK,   // Shield Attack
    daPy_py_c::CUT_TYPE_TWIRL,          // Back Slice
    daPy_py_c::CUT_TYPE_HEAD_JUMP,      // Helm Splitter
    daPy_py_c::CUT_TYPE_MORTAL_DRAW_A,  // Mortal Draw
    daPy_py_c::CUT_TYPE_LARGE_JUMP,     // Jump Strike
};

// What hit the Shade (his cylinder's TG hit), as one of the items, or none
int hit_item(dCcD_GObjInf& tg) {
  if (!tg.ChkTgHit()) {
    return kItemNone;
  }
  dCcD_GObjInf* at = tg.GetTgHitGObj();
  if (at == nullptr) {
    return kItemNone;
  }
  if (leaf_gust_obj(at)) {
    return kItemGust;
  }
  if (at->ChkAtType(AT_TYPE_ARROW)) {
    switch (at->GetAtMtrl()) {
      case dCcD_MTRL_FIRE: return kItemFire;
      case dCcD_MTRL_ICE: return kItemIce;
      case dCcD_MTRL_LIGHT: return kItemLight;
      default: return kItemNone;
    }
  }
  // the hammer's swing (TP's ball type) or its ground shock (TP's statue
  // shock), from Link - not TP's own ball
  if (at->ChkAtType(AT_TYPE_IRON_BALL | AT_TYPE_2000000)) {
    fopAc_ac_c* ac = tg.GetTgHitAc();
    daAlink_c* link = daAlink_getAlinkActorClass();
    if (ac != nullptr && ac == link && link->mEquipItem != dItemNo_IRONBALL_e) {
      return kItemHammer;
    }
  }
  return kItemNone;
}

// Returns whether `c` is a TP hidden-skill cut type that run_test blocks when
// WW's own moves report it.
bool skill_cut(u8 c) {
  switch (c) {
    case daPy_py_c::CUT_TYPE_GUARD_ATTACK:
    case daPy_py_c::CUT_TYPE_TWIRL:
    case daPy_py_c::CUT_TYPE_HEAD_JUMP:
    case daPy_py_c::CUT_TYPE_MORTAL_DRAW_A:
    case daPy_py_c::CUT_TYPE_MORTAL_DRAW_B:
    case daPy_py_c::CUT_TYPE_LARGE_JUMP_INIT:
    case daPy_py_c::CUT_TYPE_LARGE_JUMP:
    case daPy_py_c::CUT_TYPE_LARGE_JUMP_FINISH: return true;
    // (the Great Spin's LARGE_TURN is WW's Hurricane Spin's own: kept; the
    // Ending Blow's DOWN too)
    default: return false;
  }
}

// One call of TP's test proc with TP Link's cut type as WW Link's item makes
// it: the item that hit him gives that skill's cut type; any TP skill cut type
// WW's own moves report (WW parry cuts) is a blocked hit
template <class Hook>
int run_test(const char* what, daNpc_Kn_c* kn, void* p) {
  daAlink_c* link = daAlink_getAlinkActorClass();
  if (!ww_lessons() || link == nullptr) {
    return Hook::g_orig(kn, p);
  }
  const u8 own = link->mCutType;
  const int item = hit_item(kn->mCylCc);
  u8 cut = own;
  if (item != kItemNone) {
    cut = kItemCut[item];
  } else if (skill_cut(own)) {
    cut = daPy_py_c::CUT_TYPE_NONE;
  }
  const u16 evt0 = kn->mEvtNo;
  const s8 mode0 = kn->mActionMode;
  link->mCutType = cut;
  const int r = Hook::g_orig(kn, p);
  link->mCutType = own;
  if (kn->mCylCc.ChkTgHit() || kn->mEvtNo != evt0 || kn->mActionMode != mode0) {
    zm::dev(
        "shade test {} (type {} mode {}): hit {} cut {:#x} (his own {:#x}) -> event {} mode {}",
        what, static_cast<int>(kn->mType), static_cast<int>(mode0),
        item >= 0 ? kItemName[item]
                  : (kn->mCylCc.ChkTgHit() ? "other" : "none"),
        static_cast<int>(cut), static_cast<int>(own),
        static_cast<int>(kn->mEvtNo), static_cast<int>(kn->mActionMode));
  }
  return r;
}

// The Shade's magic ball: the Deku Leaf's gust sends it back as TP's shield
// attack does (d_a_obj_knBullet.cpp:110)
int on_bullet_col_chk(daObjKnBullet_c* b) {
  if (ww_lessons() && b->mActionMode == 1) {
    b->mCcSph.SetTgType(b->mCcSph.GetTgType() | AT_TYPE_BOOMERANG |
                        AT_TYPE_LANTERN_SWING);
    dCcD_GObjInf* at =
        b->mCcSph.ChkTgHit() ? b->mCcSph.GetTgHitGObj() : nullptr;
    if (at != nullptr && leaf_gust_obj(at)) {
      daNpc_Kn_c* parent =
          static_cast<daNpc_Kn_c*>(fpcM_SearchByID(b->parentActorID));
      if (parent != nullptr) {
        cXyz to(parent->current.pos);
        to.y += 150.0f;
        b->speed = to - b->current.pos;
        b->speed.normalizeZP();
        b->speed *= 20.0f;  // (l_DATA.move_speed)
        b->mCcSph.SetAtSPrm(0x13);
        b->mActionMode = 2;
        b->mTimer = 150;  // (l_DATA.lifetime)
        b->mCcSph.ClrTgHit();
        zm::dev("shade: the gust sent his magic ball back");
      }
    }
  }
  return -1;
}

// ---- gifts: the Shade's "My Nth skill is... X!" line gives the item ----
struct Gift {
  // the line (group 6) that names the new skill: the item is his from here (on
  // its button)
  u16 msg;
  // the title card after it (his event camera shows Link there): WW holdup +
  // item-get fanfare
  u16 banner;
  int type;  // the Shade (TP type)
  int item;  // WwRingItem, or -1 = Hurricane Spin
};
// Lessons 2-7, in order.
constexpr Gift kGifts[] = {
    {6165, 6126, 1, kRingDekuLeaf},   {6194, 6195, 2, kRingSkullHammer},
    {6250, 6251, 3, kRingFireArrow},  {6221, 6222, 4, kRingIceArrow},
    {6280, 6281, 5, kRingLightArrow}, {6311, 6312, 6, -1},
};
// The item each lesson flag stands for (catch-up): F_0338 lesson 2 ... F_0344
// lesson 7
struct LessonFlag {
  u16 flag;
  int item;
};
constexpr LessonFlag kLessonFlags[] = {
    {dSv_event_flag_c::F_0338, kRingDekuLeaf},
    {dSv_event_flag_c::F_0340, kRingSkullHammer},
    {dSv_event_flag_c::F_0341, kRingFireArrow},
    {dSv_event_flag_c::F_0342, kRingIceArrow},
    {dSv_event_flag_c::F_0343, kRingLightArrow},
    {dSv_event_flag_c::F_0344, -1},
};

// Returns whether TP's bow is in its item slot.
bool bow_owned() { return dComIfGs_getItem(SLOT_4, false) == dItemNo_BOW_e; }
// Returns whether ring item `item` is one of the magic arrows.
bool is_arrow(int item) {
  return item == kRingFireArrow || item == kRingIceArrow ||
         item == kRingLightArrow;
}

// Gives ring item `item`, or the Hurricane Spin for -1.
void grant(int item) {
  if (item < 0) {
    hurricane_grant();
  } else {
    ww_item_grant(item);
  }
}
// Returns whether ring item `item` is owned, or for -1 the Hurricane Spin
// learned.
bool owned(int item) {
  return item < 0 ? hurricane_learned() : ww_item_owned(item);
}

// Which button (0 X, 1 Y) holds a ring item: an arrow = the bow with that arrow
// combined; -1 none
int item_button(int item) {
  if (item < 0) {
    return -1;
  }
  const u8 slot = static_cast<u8>(kRingSlot0 + item);
  for (int i = 0; i < 2; ++i) {
    const u8 sel = dComIfGs_getSelectItemIndex(i),
             mix = dComIfGs_getMixItemIndex(i);
    if (is_arrow(item)
            ? ((sel == slot && mix == SLOT_4) || (sel == SLOT_4 && mix == slot))
            : sel == slot) {
      return i;
    }
  }
  return -1;
}
// Returns whether button `b` (0 X, 1 Y) holds the bow, alone or combined.
bool bow_button(int b) {
  return dComIfGs_getSelectItemIndex(b) == SLOT_4 ||
         dComIfGs_getMixItemIndex(b) == SLOT_4;
}

// An item on a button (gift / test start): Y, or the other one when 'keep' (a
// button another needed item is on) is Y; an arrow combined with the bow, on
// the bow's button if that one is free. Returns the button or -1.
int put_on_button(int item, int keep = -1) {
  if (item < 0 || !ww_item_owned(item)) {
    return -1;
  }
  const int have = item_button(item);
  if (have >= 0 && have != keep) {
    return have;
  }
  int b = keep == 1 ? 0 : 1;
  if (is_arrow(item)) {
    if (!bow_owned()) {
      return -1;
    }
    for (int i = 0; i < 2; ++i) {
      if (i != keep && bow_button(i)) {
        b = i;
        break;
      }
    }
    dComIfGs_setMixItemIndex(b, static_cast<u8>(SLOT_4));
  } else {
    dComIfGs_setMixItemIndex(b, static_cast<u8>(dItemNo_NONE_e));
  }
  dComIfGs_setSelectItemIndex(b, static_cast<u8>(kRingSlot0 + item));
  dComIfGp_setSelectItem(b);
  zm::dev("shade: WW item {} put on {}", item, b == 0 ? "X" : "Y");
  return b;
}

// Fills his magic (once he has magic) and, for `arrows` with the bow owned,
// his arrows up to 10.
void refill(bool arrows) {
  if (dComIfGs_getMaxMagic() != 0 &&
      dComIfGs_getMagic() != dComIfGs_getMaxMagic()) {
    dComIfGs_setMagic(dComIfGs_getMaxMagic());
    zm::dev("shade: magic filled {}", static_cast<int>(dComIfGs_getMaxMagic()));
  }
  if (arrows && bow_owned() && dComIfGs_getArrowNum() < 10) {
    dComIfGs_setArrowNum(10);
    zm::dev("shade: arrows up to 10");
  }
}
// (lessons 4-7 test or review an arrow)
bool arrow_lesson(int type) { return type >= 3; }

// extra frames for the Fire Arrow after the gust stagger (WW mode)
constexpr int kFireWindow = 60;
// the item he holds up (shade_gift_show), until the next line shows
int g_giftShow = -1;
int g_lessonType = -1;             // the lesson Shade's TP type (not a divide)
daNpc_Kn_c* g_lessonKn = nullptr;  // (lab bot)

void place_step_items(int mode);  // below

// Gives a gift's item and puts it on a button, with the lesson's test items,
// and refills.
void give(const Gift& g) {
  const bool had = owned(g.item);
  grant(g.item);
  const int b = put_on_button(g.item);
  // (and the lesson's test items where its test will want them, so his lines
  // name the right buttons)
  static const int kTestMode[] = {-1, 5, 8, 9, 12, 13, 19};
  place_step_items(kTestMode[g.type]);
  refill(arrow_lesson(g.type));
  zm::dev(
      "shade: lesson {} gives {}{} (on {})", g.type + 1,
      g.item < 0 ? "the Hurricane Spin" : "WW item " + std::to_string(g.item),
      had ? " (already owned)" : "",
      b == 0   ? "X"
      : b == 1 ? "Y"
               : "no button");
}

// Quiet catch-up (lesson passed as TP Link, or an old save): the item of every
// passed lesson
void catch_up() {
  for (const LessonFlag& f : kLessonFlags) {
    if (dComIfGs_isEventBit(f.flag) && !owned(f.item)) {
      grant(f.item);
      zm::dev("shade: catch-up: lesson flag {:#x} set -> {}", f.flag,
              f.item < 0 ? std::string("Hurricane Spin")
                         : "WW item " + std::to_string(f.item));
    }
  }
}

// The items one TP test step needs (TP action mode): -1 = none (the sword)
void step_items(int mode, int out[2]) {
  out[0] = out[1] = -1;
  switch (mode) {
    // shield bash / the ball
    case 5:
    case 7: out[0] = kRingDekuLeaf; break;
    // back slice
    case 8: out[0] = kRingSkullHammer; break;
    // shield bash, then the helm splitter
    case 9:
      out[0] = kRingDekuLeaf;
      out[1] = kRingFireArrow;
      break;
    case 12: out[0] = kRingIceArrow; break;    // mortal draw
    case 13: out[0] = kRingLightArrow; break;  // jump strike
    default: break;  // (2 Ending Blow, 19 Great Spin: the sword)
  }
}
// Returns whether TP action mode `mode` is a test step (step_items' modes, the
// Ending Blow's 2 and the Great Spin's 19).
bool test_mode(int mode) {
  return mode == 2 || mode == 5 || mode == 7 || mode == 8 || mode == 9 ||
         mode == 12 || mode == 13 || mode == 19;
}

// A test run starts (TP mode change into a test, or his fail talk over): magic
// and arrows refilled, the step's items on X / Y (the second one on the button
// the first one doesn't use)
void place_step_items(int mode) {
  int items[2];
  step_items(mode, items);
  const int b0 = put_on_button(items[0], put_on_button(items[1]));
  if (items[1] >= 0 && b0 >= 0 && item_button(items[1]) == b0) {
    put_on_button(items[1], b0);
  }
}
// The above for Shade `kn`'s lesson and current action mode.
void test_start(daNpc_Kn_c* kn) {
  refill(arrow_lesson(kn->mType));
  place_step_items(kn->mActionMode);
  zm::dev("shade: test run starts (type {} mode {})",
          static_cast<int>(kn->mType), static_cast<int>(kn->mActionMode));
}

// ---- traces: the Shade's lesson state ----
// Hook (post) of daNpc_Kn_c::Execute. For the lesson Shade (not a divide): the
// WW-mode fixes below (the player's distance at his events, his arrows, test
// starts, the Fire Arrow's window); traces of every Shade's state.
void on_kn_execute_post(ModContext*, void* args, void*, void*) {
  daNpc_Kn_c* kn = mods::arg<daNpc_Kn_c*>(args, 0);
  if (kn->mDivideNo == 0 || kn->mDivideNo > 2) {
    g_lessonType = kn->mType;
    g_lessonKn = kn;
    // His lesson events open with him turning to face the player (ECut_*Explain
    // / *SkillGet prm 0: step() until his facing matches). WW Link's blows land
    // from closer than TP Link's (a jump attack ends ~90 from him, inside the
    // reach his turn pushes the player with): the player was pushed round him
    // as he turned and the event waited 45 s. In WW mode the player starts his
    // events at least 150 from him (TP Link's sword reach), along the same
    // line.
    daAlink_c* pl = daAlink_getAlinkActorClass();
    if (ww_lessons() && pl != nullptr && dComIfGp_event_runCheck()) {
      static int s_evId = -2;
      const int ev = dComIfGp_getEventManager().getRunEventName() != nullptr
                         ? static_cast<int>(kn->mEvtId)
                         : -1;
      const char* name = dComIfGp_getEventManager().getRunEventName();
      const bool lesson_ev =
          name != nullptr && (std::strstr(name, "_EXPLAIN") != nullptr ||
                              std::strstr(name, "SKILL_GET") != nullptr);
      if (lesson_ev && s_evId != ev) {
        s_evId = ev;
        cXyz d = pl->current.pos - kn->current.pos;
        d.y = 0.0f;
        const f32 dist = d.absXZ();
        if (dist < 150.0f) {
          if (dist < 1.0f) {
            d.set(cM_ssin(kn->current.angle.y), 0.0f,
                  cM_scos(kn->current.angle.y));
          }
          d.normalize();
          cXyz to = kn->current.pos + d * 150.0f;
          to.y = pl->current.pos.y;
          pl->current.pos = pl->old.pos = to;
          zm::dev(
              "shade: event {} starts with the player {:.0f} from him: moved out to 150",
              name, dist);
        }
      }
      if (!lesson_ev) {
        s_evId = -2;
      }
    }
    // His events stop the arena's actors; a WW magic arrow that struck him as
    // one began froze in the air with its glow for the whole event (lesson 7's
    // review), and so did the light arrow nocked in his bow (his bow is not
    // drawn in the event). At each of his events his arrows go (TP arrow
    // shells: their WW arrows and effects go with them; a new one is nocked
    // when he aims again).
    static bool s_evPrev = false;
    const bool ev_now = dComIfGp_event_runCheck();
    if (ww_lessons() && ev_now && !s_evPrev && pl != nullptr) {
      const int n = ww::zm_drop_arrows_now();
      if (n > 0) {
        zm::dev("shade: his event began: {} WW arrow / arrow effect(s) removed",
                n);
      }
    }
    s_evPrev = ev_now;
    // (lab trace: in his events, every second: his facing vs the player's
    // direction, the distance)
    static int s_tr = 0;
    static const bool s_trace = env_on("ZM_DEV_SHADETRACE");
    daAlink_c* tl = daAlink_getAlinkActorClass();
    if (s_trace && dComIfGp_event_runCheck() && tl != nullptr &&
        (++s_tr % 30) == 0) {
      zm::dev(
          "shade turn: his {:#06x} to player {:#06x} dist {:.0f} player ({:.0f},{:.0f}) spd {:.1f} motion {} step {}",
          static_cast<u16>(kn->mCurAngle.y),
          static_cast<u16>(fopAcM_searchPlayerAngleY(kn)),
          kn->current.pos.absXZ(tl->current.pos), tl->current.pos.x,
          tl->current.pos.z, tl->speedF, kn->mMotionSeqMngr.getNo(),
          kn->mMotionSeqMngr.getStepNo());
    }
    // (trace: the lesson's flag, set by TP's flow at its SKILL_GET)
    static int s_flagSeen = -1;
    if (kn->mType >= 1 && kn->mType <= 6) {
      const bool on = dComIfGs_isEventBit(kLessonFlags[kn->mType - 1].flag);
      if (static_cast<int>(on) != s_flagSeen) {
        s_flagSeen = on;
        zm::dev("shade: lesson {} flag {:#x} {}", kn->mType + 1,
                kLessonFlags[kn->mType - 1].flag, on ? "SET" : "not set");
      }
    }
  }
  if (ww_lessons() && (kn->mDivideNo == 0 || kn->mDivideNo > 2)) {
    static int s_mode = -1;
    static bool s_event = false;
    const bool ev = dComIfGp_event_runCheck();
    if ((kn->mActionMode != s_mode || (s_event && !ev)) && !ev &&
        test_mode(kn->mActionMode)) {
      test_start(kn);
    }
    // The helm splitter's window (teach04_headBreakWait: followup_wait_time 90
    // frames after his shield-bash stagger) is the Fire Arrow's: WW Link has to
    // put the Deku Leaf away and take out the bow first (measured the lab bot's
    // best: bow drawn 2.1 s after the stagger, hit 3.4 s = 103 frames, past
    // TP's 90). WW mode only: +kFireWindow. (the mode changes in one frame,
    // TP's wait proc starts its timer in the next: added then)
    static int s_fire = 0;
    if (kn->mActionMode != 10 || ev) {
      s_fire = 0;
    } else if (++s_fire == 2) {
      kn->field_0xdec += kFireWindow;
      zm::dev("shade: Fire Arrow window {} frames left (TP's 90 + {})",
              kn->field_0xdec, kFireWindow);
    }
    if (!ev) {
      s_mode = kn->mActionMode;
    }
    s_event = ev;
  }
  static int s_last[8][4];
  const int slot = kn->mType & 7;
  const int div = kn->mDivideNo & 3;
  const int key = kn->mActionMode * 256 + (kn->field_0xe2c ? 1 : 0);
  if (s_last[slot][div] != key + 1) {
    s_last[slot][div] = key + 1;
    zm::dev(
        "shade: type {} divide {} action mode {} hidden {} flow {:#x} event '{}'",
        static_cast<int>(kn->mType), div, static_cast<int>(kn->mActionMode),
        static_cast<int>(kn->field_0xe2c), kn->mFlowNodeNo,
        dComIfGp_event_runCheck() ? dComIfGp_getEventManager().getRunEventName()
                                  : "");
  }
}

// TP's lesson-end item box (box 9, "You learned the Nth hidden skill...") shows
// the hidden-skill scroll (dMsgScrnItem_c::isOugiID, its icon read once in its
// constructor). For a WW item lesson it shows the WW item's own icon: the box
// takes the ring item's TP number, whose icon the ring's
// dMeter2Info_readItemTexture hook gives (ww/tp_ring.cpp). The constructor asks
// twice: first "out of range and not a skill?" (true keeps our number), then
// "skill?" for the icon (false: the item's).
bool on_msg_item_is_ougi_impl(dMsgScrnItem_c* m) {
  static const struct {
    u16 msg;
    int item;
  } kBoxes[] = {
      {6125, kRingDekuLeaf}, {6207, kRingSkullHammer}, {6263, kRingFireArrow},
      {6236, kRingIceArrow}, {6293, kRingLightArrow},
  };
  const u32 id = dMsgObject_getMessageID();
  if (ww_lessons()) {
    for (const auto& b : kBoxes) {
      if (b.msg != id) {
        continue;
      }
      const int no = kTpRingItem0 + b.item;
      if (m->mItemIndex == no) {
        return false;
      }
      m->mItemIndex = no;
      zm::dev("shade: box 9 ({}) shows the WW item's icon ({:#x})", id, no);
      return true;
    }
  }
  return MsgItemIsOugi::g_orig(m);
}
// Hook of dMsgScrnItem_c::isOugiID: on_msg_item_is_ougi_impl.
void on_msg_item_is_ougi(ModContext*, void* args, void* retval, void*) {
  const bool r = on_msg_item_is_ougi_impl(mods::arg<dMsgScrnItem_c*>(args, 0));
  if (retval) {
    *static_cast<bool*>(retval) = r;
  }
}

// Lab ZM_DEV_KNMODE=mode: the lesson Shade (not a divide) starts in that TP
// action mode instead of his encounter (shown at once, the golden wolf gone):
// straight to a test (5 shield bash, 7 ball, 8 back slice, 9 helm splitter, 12
// mortal draw, 13 jump strike, 19 great spin)
HookAction on_kn_execute_pre(ModContext*, void* args, void*, void*) {
  // lab ZM_DEV_SHADEGEAR=1|2|4 (bits): TP's sword and shield worn from the
  // start; 2 + F_0339 (Ending Blow); 4 + TP's bow (his encounter event checks
  // the shield before the lab's ZM_DEV_EQUIP, which waits for WW Link to run)
  static bool s_gear = env_on("ZM_DEV_SHADEGEAR");
  if (s_gear) {
    s_gear = false;
    dComIfGs_setSelectEquipSword(dItemNo_SWORD_e);
    dComIfGs_setSelectEquipShield(dItemNo_SHIELD_e);
    // (his flow asks whether he owns a shield)
    dComIfGs_onItemFirstBit(dItemNo_SWORD_e);
    dComIfGs_onItemFirstBit(dItemNo_SHIELD_e);
    // (lesson 2 reviews the Ending Blow: WW Link's needs lesson 1's flag,
    // F_0339 - one bit)
    const int g = std::atoi(std::getenv("ZM_DEV_SHADEGEAR"));
    if (g & 2) {
      dComIfGs_onEventBit(dSv_event_flag_c::F_0339);
    }
    if (g & 4) {  // (and TP's bow, for the arrow lessons)
      dComIfGs_setItem(SLOT_4, dItemNo_BOW_e);
      dComIfGs_onItemFirstBit(dItemNo_BOW_e);
      dComIfGs_setArrowMax(30);
      dComIfGs_setArrowNum(30);
    }
    zm::dev("lab: TP sword and shield worn before the Shade's encounter");
  }
  static const char* s_mode = std::getenv("ZM_DEV_KNMODE");
  if (s_mode == nullptr) {
    return HOOK_CONTINUE;
  }
  daNpc_Kn_c* kn = mods::arg<daNpc_Kn_c*>(args, 0);
  static void* s_done = nullptr;
  if (s_done != kn && kn->mActionMode == 4 &&
      (kn->mDivideNo == 0 || kn->mDivideNo > 2)) {
    s_done = kn;
    fopAc_ac_c* wolf =
        static_cast<fopAc_ac_c*>(fpcM_SearchByID(kn->parentActorID));
    if (wolf != nullptr && fopAcM_GetName(wolf) == fpcNm_NPC_GWOLF_e) {
      fopAcM_delete(wolf);
    }
    kn->parentActorID = fpcM_ERROR_PROCESS_ID_e;
    kn->field_0xe2c = 0;
    kn->mActionMode = static_cast<s8>(std::atoi(s_mode));
    zm::dev("lab: Shade type {} starts in action mode {}",
            static_cast<int>(kn->mType), static_cast<int>(kn->mActionMode));
  }
  return HOOK_CONTINUE;
}

// Hook of daObjKnBullet_c::col_chk: the gust's send-back (on_bullet_col_chk),
// then TP's own.
void on_bullet_col_chk_replace(ModContext*, void* args, void* retval, void*) {
  daObjKnBullet_c* b = mods::arg<daObjKnBullet_c*>(args, 0);
  on_bullet_col_chk(b);
  const BOOL r = KnBulletColChk::g_orig(b);
  if (retval) {
    *static_cast<BOOL*>(retval) = r;
  }
}

// Hook (post) of dMeter2_Execute: every 30 calls, outside Switch Link's TP
// mode, the lessons' catch-up.
void on_meter_execute_post(ModContext*, void*, void*, void*) {
  static int s_n = 0;
  if (++s_n % 30 != 0 || link_tp_mode()) {
    return;
  }
  catch_up();
}

// No bow at a lesson that needs one (4-7): after his "I do" talk (its "Very
// well..." line says so, tp_shade_text.cpp) TP's own "I do not" scene change
// sends him back to the field
bool g_noBowBack = false;  // (not read)
// Hook of daNpc_Kn_c::ECut_secondEncount: the above, at the cut's step with
// prm 10.
void on_second_encount_replace(ModContext*, void* args, void* retval, void*) {
  daNpc_Kn_c* kn = mods::arg<daNpc_Kn_c*>(args, 0);
  const int idx = mods::arg<int>(args, 1);
  int r = KnSecondEncount::g_orig(kn, idx);
  if (ww_lessons() && arrow_lesson(kn->mType) && !bow_owned() && r != 0) {
    int* prm = dComIfGp_evmng_getMyIntegerP(idx, "prm");
    static void* s_sent = nullptr;
    if (prm != nullptr && *prm == 10) {
      if (s_sent != kn) {
        s_sent = kn;
        zm::dev("shade: lesson {} without a bow: back to the field",
                kn->mType + 1);
        kn->setSceneChange(0);
      }
      r = 0;
    } else {
      // (a later Shade at the same address must be sent back too)
      s_sent = nullptr;
    }
  }
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}

// Message `id` shows: gives the gift its line names, and holds the item up at
// its title card with WW's item-get fanfare.
void gift_on_message(u32 id) {
  if (!ww_lessons()) {
    return;
  }
  static u32 s_last = 0;
  // (one gift per showing: TP sets the same message again for its selection
  // text)
  if (id == s_last) {
    return;
  }
  s_last = id;
  if (g_giftShow >= 0) {
    zm::dev("shade: gift shown until line {}", id);
  }
  g_giftShow = -1;
  for (const Gift& g : kGifts) {
    if (g.msg == id) {
      give(g);
    }
    // (at "The X! ..." his event camera holds a close-up of the Shade - an item
    // held up there filled the screen; the title card's shot shows Link: the
    // holdup and fanfare go there)
    if (g.banner == id && g.item >= 0 && owned(g.item)) {
      g_giftShow = g.item;
      ww_bgm_start(0x80000002);  // WW's item-get fanfare (JA_BGM_ITEM_GET)
      zm::dev("shade: gift held up at the title card {} (WW item-get fanfare)",
              id);
    }
  }
}

// Lab ZM_DEV_SHADEBOT=1: a pad that plays the lesson as a player would (written
// into TP's pad 1 right after its read, like the pad feeder): L held; in his
// events A every 20 frames; in each test step the WW item the step wants, on
// the button it is on (leaf: press out + swing; hammer: out + smash; bow: hold
// to draw, let go to shoot; Hurricane: B held 2.7 s); his stagger: B, A (jump
// attack). =2: the WRONG answer - sword only (B / A) in every step.
void on_shade_pad_read(ModContext*, void*, void*, void*) {
  static const int s_bot = [] {
    const char* v = std::getenv("ZM_DEV_SHADEBOT");
    return v ? std::atoi(v) : 0;
  }();
  if (s_bot == 0 || !ww_lessons() || g_lessonKn == nullptr) {
    return;
  }
  static int s_mode = -1, s_c = 0, s_n = 0;
  static u32 s_prev = 0;
  u32 hold = PAD_TRIGGER_L;
  const int m = g_lessonKn->mActionMode;
  if (m != s_mode) {
    s_mode = m;
    s_c = 0;
  }
  const auto btn = [](int item) -> u32 {
    const int b = item_button(item);
    return b == 0 ? PAD_BUTTON_X : PAD_BUTTON_Y;
  };
  const auto press = [&](u32 b, int at, int c) {
    if (c >= at && c < at + 3) {
      hold |= b;
    }
  };
  ++s_n;
  if (dComIfGp_event_runCheck()) {
    hold = (s_n % 20) < 3 ? PAD_BUTTON_A : 0;
    s_c = 0;
  } else if (s_bot == 2 && m == 19) {
    // (a plain spin attack: released before the Hurricane's 47 frames)
    if (s_c % 60 < 25) {
      hold |= PAD_BUTTON_B;
    }
  } else if (s_bot == 2 && m != 2) {
    const int c = s_c % 30;
    press(PAD_BUTTON_B, 0, c);
    press(PAD_BUTTON_A, 15, c);
  } else {
    switch (m) {
      case 2: press(PAD_BUTTON_A, 0, s_c % 25); break;
      // (stunned: the Ending Blow)
      case 3: press(PAD_BUTTON_A, 0, s_c % 12); break;
      case 5:
      case 7:
      case 9: {
        const int c = s_c % (m == 7 ? 25 : 40);
        press(btn(kRingDekuLeaf), 0, c);
        press(btn(kRingDekuLeaf), 12, c);
        break;
      }
      case 6: {
        const int c = s_c % 30;
        press(PAD_BUTTON_B, 0, c);
        press(PAD_BUTTON_A, 8, c);
        break;
      }
      // (any blow finishes: another arrow)
      case 11:
        if (s_c % 45 < 30) {
          hold |= btn(kRingFireArrow);
        }
        break;
      case 8: {
        const int c = s_c % 50;
        press(btn(kRingSkullHammer), 0, c);
        press(btn(kRingSkullHammer), 15, c);
        break;
      }
      case 10:
      case 12:
      case 13: {
        const int item = m == 10   ? kRingFireArrow
                         : m == 12 ? kRingIceArrow
                                   : kRingLightArrow;
        if (s_c % 60 < 40) {
          hold |= btn(item);
        }
        break;
      }
      case 19:
        if (s_c % 100 < 80) {
          hold |= PAD_BUTTON_B;
        }
        break;
      default: break;
    }
  }
  ++s_c;
  interface_of_controller_pad& p = mDoCPd_c::getCpadInfo(PAD_1);
  p.mButtonFlags = hold;
  p.mPressedButtonFlags = hold & ~s_prev;
  p.mAnalogA = (hold & PAD_BUTTON_A) ? 1.0f : 0.0f;
  p.mAnalogB = (hold & PAD_BUTTON_B) ? 1.0f : 0.0f;
  const bool l = (hold & PAD_TRIGGER_L) != 0;
  p.mTriggerLeft = l ? 1.0f : 0.0f;
  p.mHoldLockL = l;
  p.mTrigLockL = l && !(s_prev & PAD_TRIGGER_L);
  s_prev = hold;
}

}  // namespace

// ---- for tp_shade_text.cpp and ww_cs_shade.inc: the lesson state above ----
bool shade_ww_lessons() { return ww_lessons(); }
int shade_gift_show() {
  // (his event is gone: a reset, a skip)
  if (!dComIfGp_event_runCheck()) {
    g_giftShow = -1;
  }
  return ww_lessons() ? g_giftShow : -1;
}
int shade_lesson_item() {
  if (!ww_lessons()) {
    return -1;
  }
  for (const Gift& g : kGifts) {
    if (g.type == g_lessonType) {
      return g.item;
    }
  }
  return -1;
}
int shade_item_button(int item) { return item_button(item); }
bool shade_bow_owned() { return bow_owned(); }
bool shade_bow_lesson() { return arrow_lesson(g_lessonType); }
void install_shade_text();  // ww/tp_shade_text.cpp

// Installs the Shade's text (tp_shade_text.cpp) and lesson hooks, and the lab
// bot's for ZM_DEV_SHADEBOT; a failed hook is only traced. Called by
// install_shade_lab_hooks (tp_shade_lab.cpp).
ModResult install_shade_lesson_hooks(ModError*) {
  install_shade_text();
  struct H {
    const char* name;
    ModResult r;
  };
  const H hooks[] = {
    {"daNpc_Kn_c::ECut_secondEncount",
     mods::hook::replace<KnSecondEncount>(on_second_encount_replace)},
    {"dMsgScrnItem_c::isOugiID",
     mods::hook::replace<MsgItemIsOugi>(on_msg_item_is_ougi)},
    {"dMsgObject_c::setMessageIndex",
     mods::hook::add_post<MsgSetIndex>(on_msg_set_index)},
    {"daNpc_Kn_c::Execute (pre)",
     mods::hook::add_pre<KnExecute>(on_kn_execute_pre)},
    {"daNpc_Kn_c::Execute",
     mods::hook::add_post<KnExecute>(on_kn_execute_post)},
    {"daObjKnBullet_c::col_chk",
     mods::hook::replace<KnBulletColChk>(on_bullet_col_chk_replace)},
    {"dMeter2_Execute",
     mods::hook::add_post<ShadeMeter2Execute>(on_meter_execute_post)},
#define ZM_KN_TEST(fn)                                                       \
  {"daNpc_Kn_c::" #fn,                                                       \
   mods::hook::replace<Kn_##fn>(+[](ModContext*, void* a, void* rv, void*) { \
     const int r = run_test<Kn_##fn>(#fn, mods::arg<daNpc_Kn_c*>(a, 0),      \
                                     mods::arg<void*>(a, 1));                \
     if (rv) *static_cast<int*>(rv) = r;                                     \
   })},
    // clang-format off
    ZM_KN_TEST(teach02_shieldBashWait)
    ZM_KN_TEST(teach02_finishWait)
    ZM_KN_TEST(teach03_attackWait)
    ZM_KN_TEST(teach04_attackWait)
    ZM_KN_TEST(teach04_headBreakWait)
    ZM_KN_TEST(teach04_finishWait)
    ZM_KN_TEST(teach05_surpriseAttackWait)
    ZM_KN_TEST(teach06_superJumpWait)
    ZM_KN_TEST(teach06_superJumpWaitDivide)
    ZM_KN_TEST(teach07_superTurnAttackWait)
    ZM_KN_TEST(teach07_superTurnAttackWaitDivide)
  // clang-format on
#undef ZM_KN_TEST
  };
  for (const H& h : hooks) {
    if (h.r != MOD_OK) {
      zm::dev("shade: could not hook {}", h.name);
    }
  }
  if (env_on("ZM_DEV_SHADEBOT") &&
      mods::hook::add_post<ShadePadRead>(on_shade_pad_read) != MOD_OK) {
    zm::dev("shade: could not hook mDoCPd_c::read (lab bot)");
  }
  return MOD_OK;
}

// the Deku Leaf's gale reaches the Shade and his magic ball in his lessons
// (ww/tp_dekuleaf.cpp)
bool shade_gust_target(s16 name) {
  return (name == fpcNm_NPC_KN_e || name == fpcNm_KN_BULLET_e) && ww_lessons();
}
}  // namespace zm

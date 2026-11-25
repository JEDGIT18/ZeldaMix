// The bridge between Wind Waker Link's code (namespace ww) and Twilight
// Princess: identity (the WW body acts through daAlink_c), WW-only story flags,
// particle and sound routing, and handoff requests.

#include <bitset>

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_e_oc.h"  // Bokoblin: hit window, dev state
// Helmasaur helmet: dev state (ZM_DEV_HELMASAUR)
#include "d/actor/d_a_e_mm_mt.h"
#include "gen/sheet_enemy_hit_windows.gen.hpp"
#include "gen/sheet_hit_sounds.gen.hpp"
#include "gen/sheets.gen.hpp"
#include "ww/bridge.hpp"

namespace zm {

namespace {
daAlink_c* g_alink = nullptr;        // TP's player while WW Link is active
const void* g_wwBody = nullptr;      // the ww::daPy_lk_c instance
std::bitset<0x10000> g_wwEventBits;  // WW story flags (never TP's save)
// WW Link's code asked to hand Link to TP's code (ww_request_handoff), and
// why; taken by ww_take_handoff_request.
bool g_handoffRequested = false;
const char* g_handoffWhy = "";
}  // namespace

// Sets the pair the WW body acts through: TP's player and the ww::daPy_lk_c
// (both null when the body is gone).
void ww_bridge_set(daAlink_c* alink, const void* ww_body) {
  g_alink = alink;
  g_wwBody = ww_body;
}

// TP Link's sword hit material: daAlink_c::checkLightSwordMtrl turns the Light
// Sword's hits to light in the Palace of Twilight and near Shadow Insects; WW
// Link's hits follow the same rule. TP enemies ignore hits for a few frames
// after each hit, each with its own timer; WW Link's combo is faster than TP
// Link's, so after his hits the timer is capped
// (sheets/enemy_hit_windows.json).
static s16* ww_enemy_hit_timer(fopAc_ac_c* a) {
  switch (fopAcM_GetName(a)) {
    case fpcNm_E_OC_e: return &static_cast<daE_OC_c*>(a)->field_0x6cc;
    default: return nullptr;
  }
}
namespace {
// An enemy WW Link hit: frames since the hit, and the sheet's cap on its hit
// timer (ww_cap_frames). An unused slot has the error process ID.
struct RecentHit {
  fpc_ProcID id = fpcM_ERROR_PROCESS_ID_e;
  int age = 0, cap = 0;
};
// The enemies he hit lately; when all 8 are taken, a new hit reuses the first.
RecentHit g_recentHits[8];
}  // namespace

void ww_enemy_hit_by_ww(fopAc_ac_c* enemy) {
  if (!enemy) {
    return;
  }
  for (const auto* row : sheets::kEnemy_hit_windowsAll) {
    if (row->proc_enum != fopAcM_GetName(enemy)) {
      continue;
    }
    RecentHit* slot = &g_recentHits[0];
    for (RecentHit& h : g_recentHits) {
      if (h.id == fopAcM_GetID(enemy) || h.id == fpcM_ERROR_PROCESS_ID_e) {
        slot = &h;
        break;
      }
    }
    *slot = {fopAcM_GetID(enemy), 0, static_cast<int>(row->ww_cap_frames)};
    return;
  }
}

// Each WW Link frame: the enemy sets its timer in its own damage check (before
// or after him), so the cap is applied over the next frames, counting down as
// the enemy's own timer would.
void ww_enemy_hit_windows_frame() {
  for (RecentHit& h : g_recentHits) {
    if (h.id == fpcM_ERROR_PROCESS_ID_e) {
      continue;
    }
    fopAc_ac_c* a = fopAcM_SearchByID(h.id);
    s16* timer = a ? ww_enemy_hit_timer(a) : nullptr;
    if (!timer || h.age > 12) {
      h = {};
      continue;
    }
    const int allowed = h.cap - h.age > 0 ? h.cap - h.age : 0;
    if (*timer > allowed) {
      *timer = static_cast<s16>(allowed);
    }
    ++h.age;
  }
}

// dev: the lab Bokoblin's action and whether its hurtboxes are on (-1 when it
// isn't one)
int ww_dev_enemy_state(fpc_ProcID id, bool* tg_on) {
  fopAc_ac_c* a = fopAcM_SearchByID(id);
  if (!a || fopAcM_GetName(a) != fpcNm_E_OC_e) {
    return -1;
  }
  daE_OC_c* e = static_cast<daE_OC_c*>(a);
  *tg_on = e->mSphs_cc[0].ChkTgSet() || e->mSphs_cc[1].ChkTgSet();
  return e->getActionMode();
}

// dev (ZM_DEV_HELMASAUR): the scene's Helmasaur helmet (E_MM_MT) nearest to
// Link
fpc_ProcID ww_dev_nearest_helmet(const fopAc_ac_c* link) {
  struct Best {
    const fopAc_ac_c* link;
    fopAc_ac_c* a;
    f32 d;
  } best{link, nullptr, 1.0e9f};
  fpcM_Search(
      [](void* p, void* data) -> void* {
        Best* b = static_cast<Best*>(data);
        if (fopAcM_IsActor(p) && fopAcM_GetName(p) == fpcNm_E_MM_MT_e) {
          fopAc_ac_c* a = static_cast<fopAc_ac_c*>(p);
          const f32 d = a->current.pos.abs(b->link->current.pos);
          if (d < b->d) {
            b->d = d;
            b->a = a;
          }
        }
        return nullptr;
      },
      &best);
  return best.a ? fopAcM_GetID(best.a) : fpcM_ERROR_PROCESS_ID_e;
}

// dev (ZM_DEV_HELMASAUR): the helmet's action (d_a_e_mm_mt.cpp: 0 worn, 1
// pulled off, 2 carried, 3 dropped / thrown), mode, hook / carry status and
// position, on every change
void ww_dev_helmet(fpc_ProcID id, const fopAc_ac_c* link) {
  static int s_key = -1;
  static cXyz s_pos;
  fopAc_ac_c* a = fopAcM_SearchByID(id);
  if (!a || fopAcM_GetName(a) != fpcNm_E_MM_MT_e || fpcM_IsCreating(id)) {
    return;
  }
  e_mm_mt_class* m = reinterpret_cast<e_mm_mt_class*>(a);
  const bool hook = fopAcM_CheckStatus(a, fopAcStts_HOOK_CARRY_NOW_e) != 0;
  const bool carry = fopAcM_checkCarryNow(a) != 0;
  const int key = m->m_action | (m->m_mode & 0xFF) << 4 |
                  static_cast<int>(hook) << 12 | static_cast<int>(carry) << 13 |
                  static_cast<int>(m->field_0x68A[0]) << 14;
  if (key == s_key && a->current.pos.abs(s_pos) < 30.0f) {
    return;
  }
  ::zm::dev(
      "helmet {}: action {} mode {} hook carry {} carry {} hooked {} | pos ({:.0f},{:.0f},{:.0f}) speed y "
      "{:.1f} F {:.1f} gnd {:.0f} | link dist {:.0f}",
      static_cast<int>(id), m->m_action, m->m_mode, static_cast<int>(hook),
      static_cast<int>(carry), static_cast<int>(m->field_0x68A[0]),
      a->current.pos.x, a->current.pos.y, a->current.pos.z, a->speed.y,
      a->speedF, m->m_acch.GetGroundH(), a->current.pos.abs(link->current.pos));
  s_key = key;
  s_pos = a->current.pos;
}

// Lab (ZM_DEV_HELMASAUR): every Helmasaur (E_MM) in the scene stays where it is
// and never charges him (item tests without being rammed, user); it still takes
// hits and loses its helmet. d_a_e_mm.cpp: action 0 (normal) mode 1 = standing,
// looking around while timers[0] runs; 1 = dash (charge), 4 = turn; field_0x5b4
// = its player search range / 10.
void ww_dev_helmasaurs_passive() {
  fpcM_Search(
      [](void* p, void*) -> void* {
        if (!fopAcM_IsActor(p) || fopAcM_GetName(p) != fpcNm_E_MM_e ||
            fpcM_IsCreating(fopAcM_GetID(p))) {
          return nullptr;
        }
        e_mm_class* e = static_cast<e_mm_class*>(p);
        e->field_0x5b4 = 1;  // sees him only within 10 units
        if (e->action == 0 || e->action == 1 || e->action == 4) {
          e->action = 0;
          e->mode = 1;
          e->timers[0] = 100;
          e->enemy.speedF = 0.0f;
        }
        return nullptr;
      },
      nullptr);
}

// Lab (ZM_DEV_BOKOBLIN=3): a Bokoblin that never looks for Link or attacks; it
// still takes hits and reacts. Search range 0, and back to waiting whenever it
// would walk, find, watch or attack him.
void ww_dev_enemy_passive(fpc_ProcID id) {
  fopAc_ac_c* a = fopAcM_SearchByID(id);
  if (!a || fopAcM_GetName(a) != fpcNm_E_OC_e) {
    return;
  }
  daE_OC_c* e = static_cast<daE_OC_c*>(a);
  e->mPlayerRange = 0.0f;
  switch (e->getActionMode()) {  // d_a_e_oc.cpp OC_ACTIONS
    case 1:                      // WALK (stays where it is, a steady target)
    case 3:                      // FIND
    case 4:                      // ATTACK
    case 7:                      // WATCH
    case 8:                      // SOUND_WATCH
    case 15:                     // FIND_STAY
      e->setActionMode(0, 0);    // WAIT
      break;
    default: break;
  }
}

u8 ww_tp_sword_mtrl() {
  if (!g_alink) {
    return dCcD_MTRL_NONE;
  }
  // lab: as in the Palace of Twilight
  static const bool s_labLight = std::getenv("ZM_DEV_LIGHTMTRL") != nullptr;
  if (s_labLight) {
    return dCcD_MTRL_LIGHT;
  }
  g_alink->checkLightSwordMtrl();
  return g_alink->checkNoResetFlg3(daPy_py_c::FLG3_UNK_100000) ? dCcD_MTRL_LIGHT
                                                               : dCcD_MTRL_NONE;
}

// A TP attack's hit-sound type in WW's numbering, for WW Link's guard clang
// (sheets/hit_sounds.json)
u8 ww_hit_se_from_tp(u8 tp_se) {
  for (const auto* row : sheets::kHit_soundsAll) {
    if (row->tp_se_enum == tp_se) {
      return static_cast<u8>(row->ww_se);
    }
  }
  return 0;
}

// His own attack's hit-sound type (WW's numbering) in TP's, for the TP target's
// hit sound (the same sheet read the other way; WW 0, 1, 7 arrow and 8 hookshot
// are TP's numbers too, so unlisted values pass as they are)
u8 ww_hit_se_to_tp(u8 ww_se) {
  for (const auto* row : sheets::kHit_soundsAll) {
    if (static_cast<u8>(row->ww_se) == ww_se) {
      return static_cast<u8>(row->tp_se_enum);
    }
  }
  return ww_se;
}

// A TP attack's class (AT spl) in WW's numbering for his damage code
// (sheets/attack_classes.json)
int ww_at_spl_from_tp(int tp_spl) {
  for (const auto* row : sheets::kAttack_classesAll) {
    if (static_cast<int>(row->tp_spl) == tp_spl) {
      return static_cast<int>(row->ww_spl);
    }
  }
  return 0;
}

fopAc_ac_c* ww_tp_actor(const void* actor) {
  if (actor != nullptr && actor == g_wwBody && g_alink != nullptr) {
    return g_alink;
  }
  return const_cast<fopAc_ac_c*>(reinterpret_cast<const fopAc_ac_c*>(actor));
}

fopAc_ac_c* ww_player(int idx) {
  fopAc_ac_c* p = ::dComIfGp_getPlayer(idx);
  if (p != nullptr && p == g_alink && g_wwBody != nullptr) {
    return const_cast<fopAc_ac_c*>(
        reinterpret_cast<const fopAc_ac_c*>(g_wwBody));
  }
  return p;
}

// TP's maps rely on TP Link's slide rule (daAlink_c::getSlidePolygon): ground
// marked slide (special code 1), or steeper than TP's slide angle (50 degrees)
// unless marked no-slide (code 2); never on ground code 8 or special code 6.
// Wind Waker only slides on code 1, so WW Link climbed TP's steep banks.
bool ww_tp_slide_ground(f32 normal_y, int ground_code, int special_code) {
  if (ground_code == 8 || special_code == 6) {
    return false;
  }
  if (special_code == 1) {
    return true;
  }
  static const f32 s_slideCos =
      cM_scos(cM_deg2s(daAlinkHIO_slide_c0::m.mSlideAngle));
  return special_code != 2 && normal_y < s_slideCos;
}

// TP's daAlink_c::checkNoLandDamageSlidePolygon (d_a_alink_damage.inc:70-85):
// No fall damage on sand (GetPolyAtt0 == 3) or slopes steeper than TP's slide
// angle (50 degrees).
bool ww_tp_no_land_dmg_poly(int att0, const cBgS_PolyInfo& gnd) {
  if (att0 == 3) {
    return true;
  }
  if (::dComIfG_Bgsp().ChkPolySafe(gnd)) {
    if (::dComIfG_Bgsp().GetPolyAtt0(gnd) == 3) {
      return true;
    }
    cM3dGPla poly;
    ::dComIfG_Bgsp().GetTriPla(gnd, &poly);
    static const f32 s_slideCos =
        cM_scos(cM_deg2s(daAlinkHIO_slide_c0::m.mSlideAngle));
    if (poly.mNormal.y < s_slideCos) {
      return true;
    }
  }
  return false;
}

bool hurricane_learned();  // ww/tp_magic.cpp: the Hurricane Spin's save bit
// WW story flags: kept here for the session, apart from the Hurricane Spin's,
// which comes from its save bit.
bool ww_event_bit(u16 flag) {
  // WW's "Hurricane Spin learned" (dSv_event_flag_c::UNK_0B20)
  if (flag == 0x0B20 && hurricane_learned()) {
    return true;
  }
  return g_wwEventBits.test(flag);
}
void ww_set_event_bit(u16 flag, bool on) { g_wwEventBits.set(flag, on); }

// WW Link's code asks to hand Link to TP's code; the end of his frame
// (ww_body_execute) takes the request with ww_take_handoff_request, which
// returns it once and clears it.
void ww_request_handoff(const char* why) {
  g_handoffRequested = true;
  g_handoffWhy = why;
}

bool ww_take_handoff_request(const char** why) {
  const bool r = g_handoffRequested;
  if (why) {
    *why = g_handoffWhy;
  }
  g_handoffRequested = false;
  return r;
}

// Stub of WW's message status for WW's code: always 0.
int ww_msg_status(const void*) { return 0; }

}  // namespace zm

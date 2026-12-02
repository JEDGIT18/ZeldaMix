// Hooks on TP's player (daAlink_c). See sheets/hooks.json and
// sheets/handoffs.json.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "mod.h"

#include "hd_link.h"
#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/d_meter2_info.h"
#include "d/d_bg_w.h"
#include "d/d_bg_w_kcol.h"
#include "d/d_com_inf_game.h"
#include "d/d_demo.h"
#include "f_op/f_op_actor_iter.h"
#include "JSystem/JKernel/JKRExpHeap.h"
#include "m_Do/m_Do_controller_pad.h"
#include "m_Do/m_Do_ext.h"

// TP Link's execute and draw, replaced so that WW Link runs and is drawn in his
// place (OnAlinkExecuteReplace, OnAlinkDrawReplace).
DEFINE_HOOK(&daAlink_c::execute, AlinkExecute);
DEFINE_HOOK(&daAlink_c::draw, AlinkDraw);
// dev: ZM_DEV_KEYSTICK for TP actors
DEFINE_HOOK_SYMBOL("mDoCPd_c::read", void(), PadRead);
#include "tp_player_hooks.h"
#include "ww_link/particle_unit.h"
#include "ww_link/camera/lock_on_camera.h"
#include "ww_link/audio/battle_music.h"
#include "dev_tools/dev_tools.h"
#include "ww_link/player_unit.h"
#include "ww_link/ww_items/item_ring.h"
#include "ww_link/ww_items/magic_meter.h"
#include "ww_link/moves/parry.h"
#include "ww_link/tp_side_modules.h"

namespace zm {

namespace {
// dev (TP Link lab, ZM_DEV_TPLINK=1): ZM_DEV_TPANIM=f:HEX@FRAME,u:HEX@FRAME,...
// poses TP Link for pose comparisons while his Dominion Rod is out - f =
// full-body daAlink_ANM id (played in TP's rod swing proc, which ends only at
// the anim's end), u = upper-body AlAnm bck id (FRAME "end" = last); each
// frozen 3 s, logged as "dev tp anim: ENTRY"
void DevTpAnim(daAlink_c* link) {
  static const char* s_spec = std::getenv("ZM_DEV_TPANIM");
  if (!s_spec || link->mEquipItem != dItemNo_COPY_ROD_e ||
      link->mHeldItemModel == nullptr) {
    return;
  }
  struct Entry {
    bool full;
    int id;
    f32 frame;
    std::string text;
  };
  static std::vector<Entry> s_list = [] {
    std::vector<Entry> v;
    std::string all = s_spec;
    size_t pos = 0;
    while (pos < all.size()) {
      size_t e = all.find(',', pos);
      std::string t =
          all.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
      pos = e == std::string::npos ? all.size() : e + 1;
      if (t.size() < 3) {
        continue;
      }
      Entry en{t[0] == 'f',
               static_cast<int>(std::strtol(t.c_str() + 2, nullptr, 16)), 0.0f,
               t};
      if (size_t at = t.find('@'); at != std::string::npos) {
        en.frame = t.compare(at + 1, 3, "end") == 0
                       ? -1.0f
                       : static_cast<f32>(std::atof(t.c_str() + at + 1));
      }
      v.push_back(en);
    }
    return v;
  }();
  static size_t s_i = 0;
  static int s_left = 0;
  static const Entry* s_cur = nullptr;
  if (s_list.empty()) {
    return;
  }
  // ZM_DEV_TPANIMYAW=degrees: turned once, for a side / front view
  if (s_cur == nullptr) {
    if (const char* y = std::getenv("ZM_DEV_TPANIMYAW")) {
      link->shape_angle.y = link->current.angle.y = static_cast<s16>(
          link->shape_angle.y + static_cast<s16>(std::atof(y) * 182.044f));
    }
  }
  if (--s_left <= 0) {
    s_cur = &s_list[s_i++ % s_list.size()];
    s_left = 90;
    ::zm::Dev("dev tp anim: {}", s_cur->text);
    if (s_cur->full) {
      link->procCopyRodSwingInit();
      link->setSingleAnimeBase(static_cast<daAlink_c::daAlink_ANM>(s_cur->id));
    } else {
      link->setUpperAnimeBaseSpeed(static_cast<u16>(s_cur->id), 0.0f, 0.0f);
    }
  }
  if (s_cur->full) {
    // (TP ends it at a still anim's end)
    if (link->mProcID != daAlink_c::PROC_COPY_ROD_SWING) {
      link->procCopyRodSwingInit();
      link->setSingleAnimeBase(static_cast<daAlink_c::daAlink_ANM>(s_cur->id));
    }
    daPy_frameCtrl_c* fc = &link->mUnderFrameCtrl[0];
    const f32 f = s_cur->frame < 0.0f ? static_cast<f32>(fc->getEnd()) - 2.0f
                                      : s_cur->frame;
    fc->setFrame(f);
    if (J3DAnmTransform* t = link->getNowAnmPackUnder(daAlink_c::UNDER_0)) {
      t->setFrame(f);
    }
  } else {
    daPy_frameCtrl_c* fc = &link->mUpperFrameCtrl[2];
    const f32 f = s_cur->frame < 0.0f ? static_cast<f32>(fc->getEnd()) - 1.0f
                                      : s_cur->frame;
    fc->setRate(0.0f);
    fc->setFrame(f);
    if (J3DAnmTransform* t = link->getNowAnmPackUpper(daAlink_c::UPPER_2)) {
      t->setFrame(f);
    }
  }
}

// Calls of Link's execute since the mod loaded (the dev scans wait for a
// count).
int g_execute_frames = 0;
// WW Link's code ran Link (else TP's did: handoff)
bool g_ww_ran_this_frame = false;
// TP's event ran Link and WW Link is drawn in his place (event_puppet.inc)
bool g_ww_puppet = false;
bool g_ww_shown_last = false;  // WW Link was the one shown last frame
// whose Link code runs right now (TP Link's voices from inside it:
// ww_link/audio/tp_link_voices.cc): 1 WW Link's frame, 2 TP's execute
// (g_tp_exec_why its hand-off reason, g_tp_exec_draws_ww: WW Link drawn in its
// place this frame)
int g_link_exec = 0;
const char* g_tp_exec_why = nullptr;
int g_tp_exec_proc = -1;  // TP Link's proc as TP's execute began
bool g_tp_exec_draws_ww = false;
// Who ran Link last frame, as logged ("WW Link" or the hand-off reason): a
// change is logged once.
const char* g_last_mode = "";
// dev: TP's code ran Link last frame, so ZM_DEV_KEYSTICK feeds TP's pad 1
bool g_key_stick_tp = false;

// dev: ZM_DEV_KEYSTICK written into TP's pad 1 stick. Also right after the pad
// read (PadRead), for TP actors that read the pad before Link runs (Epona: list
// 4, Link list 5).
void DevKeyStickPad() {
  float kx, ky;
  if (!::zm::DevKeyStick(&kx, &ky)) {
    return;
  }
  interface_of_controller_pad& pad = mDoCPd_c::getCpadInfo(PAD_1);
  pad.mMainStickPosX = kx;
  pad.mMainStickPosY = ky;
  pad.mMainStickValue = std::sqrt(kx * kx + ky * ky);
  pad.mMainStickAngle =
      static_cast<s16>((0x8000 / 3.1415926f) * std::atan2(kx, -ky));
}

// Hooked mDoCPd_c::read (lab only: installed for ZM_DEV_KEYSTICK or
// ZM_DEV_PADSCRIPT): after TP's pad read, the lab's stick and pad script are
// written into pad 1, so TP's actors that read the pad before Link see them.
void OnPadRead(ModContext*, void*, void*, void*) {
  PadRead::g_orig();
  if (g_key_stick_tp) {
    DevKeyStickPad();
  }
  ::zm::DevPadScript();  // (lab: a scripted pad, no focus needed)
}

// TP's sumo: from the wrestler's setSumouReady (SMODE_SUMO_READY) to the bout's
// end (cancelSumouMode); TP's procs wrestle, WW Link is drawn in TP Link's
// place (sumo.inc)
bool TpSumo(daAlink_c* link) {
  return link->getSumouMode() ||
         (link->mProcID >= daAlink_c::PROC_SUMOU_READY &&
          link->mProcID <= daAlink_c::PROC_SUMOU_SHIKO);
}

// TP's ice leaf: TP's board procs ride it, WW Link is drawn on it
// (snowboard.inc); TP puts Link back on it after a crash (checkBoardRestart)
bool TpBoard(daAlink_c* link) {
  return link->checkBoardRide() || link->checkBoardRestart() ||
         (link->mProcID >= daAlink_c::PROC_BOARD_RIDE &&
          link->mProcID <= daAlink_c::PROC_BOARD_CUT_TURN);
}

// TP's Epona (and a boar): TP's horse procs ride, WW Link is drawn on her
// (epona.inc), from TP's mount to the end of its get off (TP's rideGetOff
// comes before the get-off animation ends)
bool TpHorse(daAlink_c* link) {
  // (and TP's clawshot pull off her)
  return link->checkHorseRide() || link->checkBoarRide() ||
         ww::ZmHorsePulled(link) ||
         (link->mProcID >= daAlink_c::PROC_HORSE_RIDE &&
          link->mProcID <= daAlink_c::PROC_BOAR_RUN);
}

// Room/area overview tours (D115, #236/#239): JStudio events with JACT Link
// that only walk/run Link in and hold him idle during a room camera pan (no
// custom TOOL_DEMO acting or LOOK_AROUND). Exact (stage, event) pairs only —
// these stay on WW Link's puppet ("event") instead of handing off to TP Link
// ("scripted").
bool IsWwOverviewEvent() {
  struct OverviewEvent {
    const char* stage;
    const char* event;
  };
  static constexpr OverviewEvent kOverviewEvents[] = {
      {"D_MN04", "R01-start"},
      {"D_MN04", "R13-start"},
      {"D_MN09", "R06_start"},
      {"D_MN09", "R13_start"},
      {"D_MN10", "R00_demo"},
      {"D_MN10", "R02_start"},
      {"F_SP109", "kakariko"},
      {"F_SP111", "R00_in00"},
      {"F_SP113", "takimise"},
      {"F_SP114", "yuki00"},
      {"F_SP128", "R00_start"},
      // TP Link looks around in these (PROC_LOOK_AROUND; user, 2026-11-25): WW
      // Link looks up (event_puppet.inc)
      {"D_MN05", "R22-opening"},
      {"D_MN09", "R11_start"},
      {"D_SB01", "R00_in"},
      {"F_SP117", "info"},
      {"F_SP121", "hc_1st"},
  };
  const char* stage = dComIfGp_getStartStageName();
  const char* event = dComIfGp_getEventManager().getRunEventName();
  if (!stage || !event) {
    return false;
  }
  for (const OverviewEvent& e : kOverviewEvents) {
    if (std::strcmp(stage, e.stage) == 0 && std::strcmp(event, e.event) == 0) {
      return true;
    }
  }
  return false;
}

// TP's scripted (JStudio) cutscenes: a demo actor drives TP Link -
// daAlink_c::setDemoData binds him to dDemo_c::getActor(demoActorID) and
// switches him to the tool demo type (PROC_TOOL_DEMO and the demo archive's own
// modes). User (2026-10-22): TP Link plays them himself, his own model,
// animations and items, for their feel; WW Link is back as soon as no demo
// actor drives him (the rest of the event: the puppet).
bool TpScripted(daAlink_c* link) {
  if (IsWwOverviewEvent()) {
    return false;
  }
  return link->mDemo.getDemoType() == daPy_demo_c::DEMO_TYPE_TOOL_e &&
         dDemo_c::getActor(link->demoActorID) != nullptr;
}

// TP's canoe (Iza's rapids ride, Hena's pond canoe; decisions D18 + D25): WW
// has no canoe, so TP runs the whole ride and TP Link is drawn in it, from TP's
// get-in (procCanoeRideInit / procCanoeJumpRideInit: event, stage start) to the
// end of TP's get-off (procCanoeGetOffInit leaves the canoe procs); WW Link is
// back when he stands free.
bool TpCanoe(daAlink_c* link) {
  // TP's get-off jump: TP Link drawn until he lands (critic r2: WW took over
  // mid-air, no speed)
  static bool s_out = false;
  if (link->checkCanoeRide() ||
      (link->mProcID >= daAlink_c::PROC_CANOE_RIDE &&
       link->mProcID <= daAlink_c::PROC_CANOE_KANDELAAR_POUR)) {
    s_out = link->mProcID == daAlink_c::PROC_CANOE_GETOFF;
    return true;
  }
  // (0x8e -> 0x18 -> 0x19: WW Link from TP's landing)
  if (s_out && link->mProcID == daAlink_c::PROC_FALL) {
    return true;
  }
  s_out = false;
  return false;
}

// TP's Deku Baba catch (critic r1, main D59): the bite sets TP Link's
// FLG1_DK_CAUGHT (d_a_e_db.cpp:650 setDkCaught); TP's checkDamageAction turns
// it into PROC_DK_CAUGHT (held, tethered to the Baba, a heart lost at the
// Baba's timer, shaken free by stick / buttons, procDkCaught
// d_a_alink_damage.inc:1840), then PROC_FRONT_ROLL_SUCCESS. WW Link had no such
// state: he was knocked back and the flag never cleared (the Baba stayed
// latched in mode 5, other Babas stopped biting). TP runs it from the flag to
// the end of the roll out; WW Link drawn as the puppet.
bool TpDkCaught(daAlink_c* link) {
  static bool s_on = false;
  // (the same TP family: E_HB and E_YD catch with setDkCaught too; E_DB's
  // second bite and E_YH set FLG0_DK_CAUGHT2, which TP's checkDamageAction
  // turns into a held wait until its anime ends - never cleared by WW either)
  if (link->getDkCaught() || link->getDkCaught2() ||
      link->mProcID == daAlink_c::PROC_DK_CAUGHT) {
    s_on = true;
    return true;
  }
  if (s_on && link->mProcID == daAlink_c::PROC_FRONT_ROLL_SUCCESS) {
    return true;
  }
  s_on = false;
  return false;
}

// sheets/handoffs.json: when TP's own code runs Link.
const char* TpHandoffReason(daAlink_c* link) {
  // Switch Link: this file plays TP Link, vanilla TP (link_switch.inc)
  if (LinkTpMode()) {
    return "TP Link";
  }
  if (link->checkWolf()) {
    return "wolf";
  }
  // TP's transformation (wolf_transform.inc): TP runs it from its first frame
  // (Quick Transform starts it in WW's frame, before TP's event runs), WW Link
  // drawn until the wolf is TP's
  if (link->mProcID == daAlink_c::PROC_METAMORPHOSE ||
      link->mProcID == daAlink_c::PROC_METAMORPHOSE_ONLY) {
    return "transform";
  }
  if (TpHorse(link)) {
    return "horse";
  }
  // TP Link in TP's canoe (not a WW puppet: WW has no canoe)
  if (TpCanoe(link)) {
    return "canoe";
  }
  // TP's Deku Baba catch: TP runs it, WW Link drawn
  if (TpDkCaught(link)) {
    return "dkcaught";
  }
  // TP Link in TP's JStudio cutscenes
  if (dComIfGp_event_runCheck() && TpScripted(link)) {
    return "scripted";
  }
  // his own (bottles) stay his
  if (dComIfGp_event_runCheck() && !WwBodyOwnEvent()) {
    return "event";
  }
  if (TpBoard(link)) {
    return "board";
  }
  // TP's call grass and hawk: TP runs them, WW Link drawn (call_grass.inc)
  if (WwWhistleTpRuns(link)) {
    return "whistle";
  }
  if (TpSumo(link)) {
    return "sumo";
  }
  // TP's boss body hang (Morpheel, Argorok's back): TP runs it, WW Link drawn
  // (hookshot_on_actors.inc)
  if (ww::ZmBosshangTpRuns(link)) {
    return "bosshang";
  }
  // TP's Goron / goat catch: TP runs it, WW Link drawn (goron_catch.inc)
  if (WwGoroncatchTpRuns(link)) {
    return "goroncatch";
  }
  // Lab only: TP Link in the same lab setup, for side-by-side comparisons (must
  // outrank "dead")
  static const bool kDevTpLinkOn = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  if (kDevTpLinkOn) {
    return "lab: TP Link";
  }
  // sheets/handoffs.json "dead": WW's death is part of its event/demo procs,
  // which hand off to TP; TP runs death and game over (or a fairy revive, after
  // which WW Link is back)
  //
  // (TP: after the shock)
  if ((dComIfGs_getLife() == 0 || WwBodyOutOfAir()) &&
      WwBodyShockHoldsDeath()) {
    return nullptr;
  }
  if (dComIfGs_getLife() == 0) {
    return "dead";
  }
  // drowned: TP's death (checkDeadHP: air meter empty)
  if (WwBodyOutOfAir()) {
    return "dead";
  }
  return nullptr;
}

// TP's code runs Link for this reason and WW Link is drawn in his place (the
// puppet: WwBodyPuppet): TP's events, transformation, call grass / hawk,
// sumo, Goron / goat catch, Epona, ice leaf, and the frame TP's transformation
// turns the wolf back into Link. (Read again after TP's execute: the wolf and
// ice leaf tests follow its frame.) Never in Switch Link's TP mode (TP Link
// rides the ice leaf himself there).
bool TpReasonDrawsWw(daAlink_c* link, const char* why) {
  if (why && std::strcmp(why, "TP Link") == 0) {
    return false;
  }
  const bool wolf_back =
      why && std::strcmp(why, "wolf") == 0 && !link->checkWolf();
  return wolf_back ||
         (why &&
          (std::strcmp(why, "event") == 0 ||
           std::strcmp(why, "transform") == 0 ||
           std::strcmp(why, "whistle") == 0 || std::strcmp(why, "sumo") == 0 ||
           std::strcmp(why, "goroncatch") == 0 ||
           std::strcmp(why, "horse") == 0 ||
           std::strcmp(why, "bosshang") == 0 ||
           std::strcmp(why, "dkcaught") == 0 ||
           (!link->checkWolf() && std::strcmp(why, "dead") == 0))) ||
         (TpBoard(link) && !(why && std::strncmp(why, "lab:", 4) == 0));
}

// dev (ZM_DEV_ACTORS=1): every actor in the scene, 3 s after Link starts
// (stage, room, name, profile, params, position), to find the puzzle objects a
// lab test needs in a real stage.
int DevLogActor(void* a, void*) {
  const fopAc_ac_c* ac = static_cast<const fopAc_ac_c*>(a);
  const char* name = fopAcM_getProcNameString(ac);
  // (Obj_Carry: pot, box, barrel... type)
  const int carry = TpCarryType(const_cast<fopAc_ac_c*>(ac));
  ::zm::Dev(
      "actor: room {} {} (profile {:#x}) param {:#010x} at ({:.0f}, {:.0f}, {:.0f}){}",
      static_cast<int>(fopAcM_GetRoomNo(ac)), name ? name : "?",
      static_cast<int>(fopAcM_GetName(const_cast<fopAc_ac_c*>(ac))),
      fopAcM_GetParam(ac), ac->current.pos.x, ac->current.pos.y,
      ac->current.pos.z,
      carry >= 0 ? fmt::format(" carry type {}", carry) : std::string());
  return 0;
}

// Logs every actor once, at Link's 90th execute (ZM_DEV_ACTORS).
void DevDumpActors() {
  static const bool kDevActorsOn = std::getenv("ZM_DEV_ACTORS") != nullptr;
  if (!kDevActorsOn || g_execute_frames != 90) {
    return;
  }
  ::zm::Dev("actors in {} (stay room {}):", dComIfGp_getStartStageName(),
            static_cast<int>(dComIfGp_roomControl_getStayNo()));
  fopAcIt_Executor(DevLogActor, nullptr);
}

// dev: ZM_DEV_HSSCAN=1 - the loaded rooms' clawshot surfaces (TP's targets are
// collision, not actors): polygons the hookshot sticks to, by facing (ceiling /
// wall / floor), one line per 200-unit cell. ZM_DEV_HSSCAN=2 lists climbable
// vine walls instead (TP checkClimbCode: wall code 1, upright), 3 TP's monkey
// bars (GetMonkeyBarsCode), 4 TP's magnet surfaces (GetMagnetCode).
void DevScanHookshotSurfaces() {
  static const bool kDevHsScanOn = std::getenv("ZM_DEV_HSSCAN") != nullptr;
  static const bool kVines =
      kDevHsScanOn && std::getenv("ZM_DEV_HSSCAN")[0] == '2';
  static const bool kBars =
      kDevHsScanOn && std::getenv("ZM_DEV_HSSCAN")[0] == '3';
  // TP's Iron Boots magnets
  static const bool kMagnet =
      kDevHsScanOn && std::getenv("ZM_DEV_HSSCAN")[0] == '4';
  // TP light snow (special code 5) slopes 27-50 deg
  static const bool kSnow =
      kDevHsScanOn && std::getenv("ZM_DEV_HSSCAN")[0] == '5';
  // Obj_Onsen's hot spring water (bottle labs)
  static const bool kOnsen =
      kDevHsScanOn && std::getenv("ZM_DEV_HSSCAN")[0] == '6';
  // area exits (GetExitId), one line each
  static const bool kExit =
      kDevHsScanOn && std::getenv("ZM_DEV_HSSCAN")[0] == '7';
  // TP's crawl holes (wall code 6: daAlink's "Enter"), one line each
  static const bool kCrawl =
      kDevHsScanOn && std::getenv("ZM_DEV_HSSCAN")[0] == '8';
  // rooms loaded (frame 120 was too early: empty)
  if (!kDevHsScanOn || g_execute_frames != 300) {
    return;
  }
  dBgS& bg = dComIfG_Bgsp();
  int cells[3] = {0, 0, 0};
  struct Cell {
    int x, y, z, kind, n;
  };
  static Cell s_cells[400];
  int n_cells = 0, n_bg = 0, n_tri = 0, n_stick = 0;
  for (int i = 0; i < 256; ++i) {
    cBgS_ChkElm& elm = bg.m_chk_element[i];
    if (elm.m_bgw_base_ptr == nullptr || !elm.ChkUsed()) {
      continue;
    }
    dBgW_Base* base = elm.m_bgw_base_ptr;
    dBgWKCol* kc = dynamic_cast<dBgWKCol*>(base);
    cBgW* w = kc ? nullptr : dynamic_cast<cBgW*>(base);
    int tri_num = 0, first = 0;
    if (kc) {  // KCL (the rooms): prisms 1..n (0 unused)
      KC_Header* h = kc->m_pkc_head;
      tri_num = static_cast<int>(static_cast<KC_PrismData*>(h->m_block_data) -
                                 &h->m_prism_data[0]);
      first = 1;
    } else if (w && w->GetBgd()) {
      tri_num = w->GetBgd()->m_t_num;
    } else {
      continue;
    }
    ++n_bg;
    n_tri += tri_num;
    for (int t = first; t < tri_num; ++t) {
      cBgS_PolyInfo pi;
      pi.SetActorInfo(i, elm.m_actor_ptr, fpcM_ERROR_PROCESS_ID_e);
      pi.SetPolyIndex(t);
      if (kVines) {
        if (base->GetWallCode(pi) != 1 ||
            std::fabs(base->GetTriPla(pi).mNormal.y) > 0.05f) {
          continue;
        }
      } else if (kBars) {
        if (!base->GetMonkeyBarsCode(pi)) {
          continue;
        }
      } else if (kMagnet) {
        if (bg.GetMagnetCode(pi) == 0) {
          continue;
        }
      } else if (kOnsen) {
        if (elm.m_actor_ptr == nullptr ||
            fopAcM_GetName(elm.m_actor_ptr) != fpcNm_Obj_Onsen_e) {
          continue;
        }
      } else if (kExit) {
        if (bg.GetExitId(pi) == 0x3F) {
          continue;
        }
      } else if (kCrawl) {
        if (base->GetWallCode(pi) != 6) {
          continue;
        }
      } else if (kSnow) {
        // TP getSlidePolygon: light snow slides above the climb angle (27), all
        // ground above 50
        const f32 ny = base->GetTriPla(pi).mNormal.y;
        if (bg.GetSpecialCode(pi) != 5 || ny > cM_scos(cM_deg2s(27.0f)) ||
            ny < cM_scos(cM_deg2s(50.0f))) {
          continue;
        }
      } else if (!base->GetPolyHSStick(t)) {
        continue;
      }
      ++n_stick;
      const cM3dGPla pla = base->GetTriPla(pi);
      cXyz a, b, c;
      base->GetTriPnt(pi, &a, &b, &c);
      // ceiling / wall / floor
      const int kind =
          pla.mNormal.y < -0.5f ? 0 : (pla.mNormal.y > 0.5f ? 2 : 1);
      if (kCrawl) {
        ::zm::Dev(
            "crawl hole tri ({:.0f}, {:.0f}, {:.0f}) normal ({:.2f}, {:.2f}, {:.2f}) faces {:.0f} deg",
            (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f,
            (a.z + b.z + c.z) / 3.0f, pla.mNormal.x, pla.mNormal.y,
            pla.mNormal.z,
            static_cast<f32>(cM_atan2s(pla.mNormal.x, pla.mNormal.z)) *
                (180.0f / 32768.0f));
        ::zm::Dev(
            "crawl hole tri corners ({:.0f}, {:.0f}, {:.0f}) ({:.0f}, {:.0f}, {:.0f}) ({:.0f}, {:.0f}, {:.0f}) Link passes {}",
            a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z,
            static_cast<int>(base->GetPolyLinkThrough(t)));
      }
      if (kExit) {
        ::zm::Dev("exit tri ({:.0f}, {:.0f}, {:.0f}) exit {:#x}",
                  (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f,
                  (a.z + b.z + c.z) / 3.0f, static_cast<int>(bg.GetExitId(pi)));
      }
      // each light-snow slope triangle: centre, slope, area (lab spots)
      if (kSnow) {
        const f32 area = 0.5f * ((b - a).outprod(c - a)).abs();
        ::zm::Dev(
            "snow slope tri ({:.0f}, {:.0f}, {:.0f}) {:.0f} deg area {:.0f}",
            (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f,
            (a.z + b.z + c.z) / 3.0f, std::acos(pla.mNormal.y) * 57.2958f,
            area);
      }
      if (kOnsen) {
        ::zm::Dev("onsen tri ({:.0f}, {:.0f}, {:.0f}) n.y {:.2f} att0 {}",
                  (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f,
                  (a.z + b.z + c.z) / 3.0f, pla.mNormal.y, bg.GetPolyAtt0(pi));
      }
      // each magnetic triangle: its centre and normal (lab spots)
      if (kMagnet) {
        ::zm::Dev(
            "magnet tri ({:.0f}, {:.0f}, {:.0f}) n ({:.2f}, {:.2f}, {:.2f})",
            (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f,
            (a.z + b.z + c.z) / 3.0f, pla.mNormal.x, pla.mNormal.y,
            pla.mNormal.z);
      }
      const int cx = static_cast<int>((a.x + b.x + c.x) / 3.0f) / 200 * 200,
                cy = static_cast<int>((a.y + b.y + c.y) / 3.0f) / 200 * 200,
                cz = static_cast<int>((a.z + b.z + c.z) / 3.0f) / 200 * 200;
      int k = 0;
      for (; k < n_cells; ++k) {
        if (s_cells[k].x == cx && s_cells[k].y == cy && s_cells[k].z == cz &&
            s_cells[k].kind == kind) {
          break;
        }
      }
      if (k == n_cells) {
        if (n_cells == 400) {
          continue;
        }
        s_cells[n_cells++] = {cx, cy, cz, kind, 0};
        ++cells[kind];
      }
      ++s_cells[k].n;
    }
  }
  static const char* const kKind[3] = {"CEILING", "wall", "floor"};
  ::zm::Dev(
      "hookshot surfaces in {} room {}: {} ceiling cells, {} wall cells, {} floor cells ({} static BGs, {} tris, {} stick)",
      dComIfGp_getStartStageName(),
      static_cast<int>(dComIfGp_roomControl_getStayNo()), cells[0], cells[1],
      cells[2], n_bg, n_tri, n_stick);
  for (int k = 0; k < n_cells; ++k) {
    // walls: many (vines)
    if (s_cells[k].kind == 1 && !kVines && !kSnow) {
      continue;
    }
    ::zm::Dev("hookshot surface {} cell ({}, {}, {}) {} tris",
              kKind[s_cells[k].kind], s_cells[k].x, s_cells[k].y, s_cells[k].z,
              s_cells[k].n);
  }
}

// Replaces daAlink_c::execute. Picks who runs Link this frame: WW Link's code,
// or TP's own execute for a hand-off reason (TpHandoffReason), with WW Link
// drawn as the puppet for some reasons. Then the per-frame work of his items,
// music and the dev aids.
void OnAlinkExecuteReplace(ModContext*, void* args, void* retval, void*) {
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  // (a spinner gone with TP's ride status still set crashed
  // setPlayerPosAndAngle)
  ww::ZmSpinnerRideGuard(link);
  // dev: whole frames that took long (anything between two of Link's executes)
  {
    static auto s_last = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    const double ms =
        std::chrono::duration<double, std::milli>(now - s_last).count();
    if (ms > 50.0 && g_execute_frames > 0) {
      ::zm::Dev("SLOW: frame {:.0f} ms", ms);
    }
    s_last = now;
  }
  if (g_execute_frames++ == 0) {
    mods::log::info(
        "daAlink_c::execute reached: Link at ({:.1f}, {:.1f}, {:.1f})",
        link->current.pos.x, link->current.pos.y, link->current.pos.z);
  }
  DumpTpLinkMaterials(link);
  DevDemoDump();
  DevDumpActors();
  DevCarrySpawn(link);  // lab: ZM_DEV_CARRY (ww_link/moves/lift.cc)
  WwGoroncatchDev();
  DevScanHookshotSurfaces();
  int result = 1;
  g_ww_ran_this_frame = false;
  g_ww_puppet = false;
  ww::ZmCsduelLab(link);  // lab: CSDEMO tuning line (duel_demos.inc)
  ww::ZmHorseLab(link);   // lab: HORSE* tuning lines (epona.inc)
  LeafLab(link);          // lab: LEAFDROP tuning line (deku_leaf_lab.inc)
  WwMiniLab(link);        // lab: ZM_DEV_MINIFILE (miniboss_lab.inc)
  ww::ZmCsAutoa();        // lab: ZM_DEV_CSAUTOA (scripted_cutscenes.inc)
  // Switch Link picked in the Collection screen: swap now the menu is closed
  LinkSwitchFrame(link);
  const char* why =
      HdLinkReady() ? TpHandoffReason(link) : "hd files not ready";
  // (lab ZM_DEV_HORSESETUP=1: the lab setup - sword, items - on a stage started
  // on Epona too, where WW never runs first)
  static const bool kDevHorseSetupOn =
      std::getenv("ZM_DEV_HORSESETUP") != nullptr;
  // once Link is controllable
  if (!why || std::strncmp(why, "lab:", 4) == 0 ||
      (kDevHorseSetupOn && std::strcmp(why, "horse") == 0)) {
    WwLabSetup(link);
  }
  JKRHeap* const heap_before = JKRHeap::getCurrentHeap();
  g_link_exec = 1;
  const bool ww_ran = !why && WwBodyCreate(link) && WwBodyExecute(link);
  g_link_exec = 0;
  WwBodyShockWatch(link, ww_ran);
  if (ww_ran) {
    g_ww_ran_this_frame = true;
    // TP's clothes change (collection menu setClothesChange) reloads TP Link's
    // model from the top of his execute (loadModelDVD), which doesn't run while
    // WW Link plays: the menu's preview and the events he plays kept the old
    // clothes (user: Ordon attire on TP Link, Hero's on WW Link)
    if (link->getClothesChangeWaitTimer() != 0) {
      link->loadModelDVD();
    }
  }
  // WW's code must leave TP's current heap as it found it (menus allocate from
  // it).
  if (JKRHeap::getCurrentHeap() != heap_before) {
    static int s_heap_warn = 0;
    if (s_heap_warn++ < 5) {
      mods::log::warn(
          "WW Link left the current heap changed ({} -> {}), restoring",
          reinterpret_cast<const void*>(heap_before),
          reinterpret_cast<const void*>(JKRHeap::getCurrentHeap()));
    }
    heap_before->becomeCurrentHeap();
  }
  if (!g_ww_ran_this_frame && why && std::strcmp(why, "lab: TP Link") == 0) {
    // dev: ZM_DEV_POS for TP's own Link too (side-by-side references), once,
    // after his room start
    static int s_tp_frames = 0;
    // (ZM_DEV_POSDELAY: later)
    static const int kTpPosAt =
        std::getenv("ZM_DEV_POSDELAY")
            ? 30 + std::atoi(std::getenv("ZM_DEV_POSDELAY"))
            : 60;
    if (++s_tp_frames == kTpPosAt) {
      cXyz p;
      f32 yaw = -1.0f;
      if (const char* pv = std::getenv("ZM_DEV_POS");
          pv && std::sscanf(pv, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
        link->current.pos = link->old.pos = p;
        if (yaw >= 0.0f) {
          link->shape_angle.y = link->current.angle.y =
              static_cast<s16>(yaw * 182.044f);
        }
        ::zm::Dev("lab: TP Link moved to ({:.0f}, {:.0f}, {:.0f})", p.x, p.y,
                  p.z);
      }
      // a stage loaded directly skips TP's new-game init: max air 0 drowned TP
      // Link at once (WW Link's frame sets it)
      if (::dComIfGp_getMaxOxygen() <= 0) {
        ::dComIfGp_setMaxOxygen(600);
        // (the meter's shown value ramps up from this)
        ::dComIfGp_setOxygen(600);
      }
      // dev: ZM_DEV_CLOTHES=zora|magic|kokiri, as the collection menu changes
      // them (d_menu_collect changeClothe)
      const char* c = std::getenv("ZM_DEV_CLOTHES");
      // the Collection screen shows the clothes row
      if (!c && std::getenv("ZM_DEV_COLLECTION")) {
        c = "kokiri";
      }
      if (c) {
        const u8 item = std::strcmp(c, "zora") == 0
                            ? static_cast<u8>(::dItemNo_WEAR_ZORA_e)
                        : std::strcmp(c, "magic") == 0
                            ? static_cast<u8>(::dItemNo_ARMOR_e)
                            : static_cast<u8>(::dItemNo_WEAR_KOKIRI_e);
        ::dMeter2Info_setCloth(item, false);
        link->setClothesChange(0);
        ::zm::Dev("lab: TP Link wears {} ({:#x})", c, item);
      }
    }
  }
  if (!g_ww_ran_this_frame) {
    // (TP runs him: no PROC_FRONT_ROLL left from WW's roll, roll_rules.inc)
    ww::ZmTpRollRestore(link);
    // dev: ZM_DEV_KEYSTICK for TP's own Link too (lab: TP Link) - the same
    // scripted stick WW Link gets, written into TP's pad 1 stick, for 1:1
    // comparisons
    g_key_stick_tp =
        why &&
        (std::strcmp(why, "lab: TP Link") == 0 ||
         std::strcmp(why, "TP Link") == 0 || std::strcmp(why, "whistle") == 0 ||
         std::strcmp(why, "sumo") == 0 || std::strcmp(why, "board") == 0 ||
         // (and the hawk aim, sumo, ice leaf, Epona)
         std::strcmp(why, "goroncatch") == 0 || std::strcmp(why, "horse") == 0);
    if (g_key_stick_tp) {
      DevKeyStickPad();
    }
    // On Epona TP's item aim views (bow, boomerang) pitch the other way round
    // from his aim on foot (WW's: stick up looks up); user: the same as on
    // foot. TP Link reads the stick upside down there. (Epona read the pad
    // before Link: her own steering is untouched.)
    interface_of_controller_pad& pad = mDoCPd_c::getCpadInfo(PAD_1);
    const bool aim_flip =
        why && std::strcmp(why, "horse") == 0 &&
        (link->mProcID == daAlink_c::PROC_HORSE_BOW_SUBJECT ||
         link->mProcID == daAlink_c::PROC_HORSE_BOOMERANG_SUBJECT ||
         link->mProcID == daAlink_c::PROC_HORSE_HOOKSHOT_SUBJECT);
    const interface_of_controller_pad pad_keep = pad;
    if (aim_flip) {
      pad.mMainStickPosY = -pad.mMainStickPosY;
      pad.mMainStickAngle =
          static_cast<s16>((0x8000 / 3.1415926f) *
                           std::atan2(pad.mMainStickPosX, -pad.mMainStickPosY));
    }
    g_link_exec = 2;
    g_tp_exec_why = why;
    g_tp_exec_proc = link->mProcID;
    // (no reason: WW Link handed over to TP himself this frame - lava,
    // quicksand, void out, exits - TP's frame continues from his, he was the
    // one shown: WwRequestHandoff)
    g_tp_exec_draws_ww =
        TpReasonDrawsWw(link, why) || (!why && g_ww_shown_last);
    result = AlinkExecute::g_orig(link);
    g_link_exec = 0;
    g_tp_exec_why = nullptr;
    if (aim_flip) {
      pad = pad_keep;
    }
    if (why && std::strcmp(why, "lab: TP Link") == 0) {
      DevTpAnim(link);
      ww::WwLabBossTp(link);  // dev ZM_DEV_BOSSFILE (boss_lab.inc)
    }
    ww::ZmHorseTrace("tpexec");  // dev HORSEDBG=2 (epona.inc)
    ww::ZmWolfTraceTp(link);     // dev WOLFDBG=2 (wolf_transform.inc)
    ww::ZmSandTrace(link);       // dev ZM_DEV_SANDTRACE (quicksand.inc)
    WwBodyFollow(link);
    // TP's events as WW Link (user): drawn in TP Link's place with his own
    // animations and TP's sumo bouts (sumo.inc), TP's call grass and hawk
    // (call_grass.inc) and on TP's ice leaf (from the frame he gets on:
    // snowboard.inc hands over then) (and the frame TP's transformation turns
    // the wolf back into Link: WW Link, not one frame of TP Link) (and the
    // frame he hands himself to TP getting on Epona - no reason yet, TP's ride
    // init ran in his frame: one frame of TP Link at her side was drawn there -
    // critic)
    if (TpReasonDrawsWw(link, why) ||
        (!why && g_ww_shown_last && TpHorse(link))) {
      g_ww_puppet = WwBodyPuppet(link);
      // on TP's Epona his WW effects run (his spin trail, his charge effect:
      // epona.inc) - WW's particles are calculated after his own frames
      // only, which TP's riding replaces; the same in TP's events (a WW hit
      // spark from the blow that started one stayed frozen on screen through
      // the whole event)
      if (g_ww_puppet) {
        WwParticlesCalc();
      }
    }
    // dev: TP Link's proc changes while TP runs him (reference moves). Two
    // procs taking turns every frame (the title scene's Link) are said a few
    // times, then not again until it ends: 30 lines a second otherwise
    static int s_tp_proc = -1, s_tp_proc_before = -1, s_since = 0, s_turns = 0;
    ++s_since;
    if (link->mProcID != s_tp_proc) {
      s_turns =
          (link->mProcID == s_tp_proc_before && s_since <= 2) ? s_turns + 1 : 0;
      if (s_turns < 4) {
        ::zm::Dev("TP Link proc {:#x} -> {:#x} ({}){}", s_tp_proc,
                  static_cast<int>(link->mProcID), why ? why : "",
                  s_turns == 3 ? " - and so on, taking turns" : "");
      }
      s_tp_proc_before = s_tp_proc;
      s_tp_proc = link->mProcID;
      s_since = 0;
    }
  }
  const char* mode = g_ww_ran_this_frame ? "WW Link" : (why ? why : "handoff");
  if (std::strcmp(mode, g_last_mode) != 0) {
    mods::log::info("Link is run by: {}", mode);
    ::zm::Dev("Link is run by: {}", mode);
    g_last_mode = mode;
  }
  // Quick Transform / TP's forced change on his frames
  // (ww_link/tp_world/wolf_transform.cc)
  WwWolfFrame(link);
  // his lift / put moments for TP's objects (ww_link/moves/lift.cc)
  WwLiftFrame(link);
  // the Skull Hammer's TP ground shock, kept set for TP's frames
  // (ww_link/ww_items/skull_hammer.cc)
  HammerFrame(link);
  MagicArrowsFrame();  // (ww_link/ww_items/magic_arrows.cc)
  // (hosted_item_actors.inc: his magic arrows on Epona, their effects)
  ww::ZmHorseArrowsFrame(g_ww_puppet && !g_ww_ran_this_frame);
  // (the Collection screen's Switch Link: greyed unless he stands on the
  // ground)
  LinkSwitchAfter(link, why);
  // WW's battle theme while WW Link fights
  WwBattleMusicFrame(g_ww_ran_this_frame);
  // WW's item-get fanfare over TP's (ww_link/audio/item_get_fanfare.cc)
  WwFanfareFrame();
  g_ww_shown_last = g_ww_ran_this_frame || g_ww_puppet;
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

// TP's transformation swapping Link's archives (procCoMetamorphose / Only:
// mClothesChangeWaitTimer 4 -> 0, loadModelDVD frees TP Link's models): TP's
// draw shows only WL_CHANGE then (or nothing: PROC_METAMORPHOSE_ONLY); and the
// wolf from the frame the swap ends in (TP's execute turned him into the wolf
// after the hand-off chose the puppet: one frame of WW Link in colour)
bool TpTransformSwap(daAlink_c* link) {
  return (link->mProcID == daAlink_c::PROC_METAMORPHOSE ||
          link->mProcID == daAlink_c::PROC_METAMORPHOSE_ONLY) &&
         (link->mClothesChangeWaitTimer != 0 || link->checkWolf());
}

// TP's transformation colour on WW Link's draw (procCoMetamorphose: TP's draw
// sets TevColor = mProcVar3.field_0x300e, -64 black .. +64 white, which TP
// Link's materials add x4; his toon materials add C0 once). His eye and brow
// masks take no C0: hidden while he is mostly black / white. TP's AL_WF shell
// (setMetamorphoseModel: mHeldItemModel, mEquipItem 0x106, on TP Link's joint
// 4, calculated in TP's execute) drawn as TP's draw does (modelDraw, same
// colour).
struct WolfTint {
  daAlink_c* link;
  J3DModel* model;
  bool on = false;
  s16 v = 0;
  GXColorS10 keep{};
  std::vector<u16> hidden;
  WolfTint(daAlink_c* l, bool puppet, J3DModel* m) : link(l), model(m) {
    on =
        puppet && l->mProcID == daAlink_c::PROC_METAMORPHOSE && !l->checkWolf();
    if (!on) {
      return;
    }
    keep = l->tevStr.TevColor;
    v = l->mProcVar3.field_0x300e;
    const s16 c = static_cast<s16>(std::clamp(v * 4, -1023, 1023));
    l->tevStr.TevColor.r = l->tevStr.TevColor.g = l->tevStr.TevColor.b = c;
    // (darkening: hidden from -12 - TP's -15 already darkens the face a lot and
    // his eye whites stayed bright on it; whitening: from +40)
    if (v <= -12 || v >= 40) {
      J3DModelData* d = m->getModelData();
      for (u16 i = 0; i < d->getMaterialNum(); ++i) {
        const char* name = d->getMaterialName()->getName(i);
        J3DShape* sh = d->getMaterialNodePointer(i)->getShape();
        if (name &&
            (std::strncmp(name, "eye", 3) == 0 ||
             std::strncmp(name, "mayu", 4) == 0) &&
            sh && sh->checkFlag(J3DShpFlag_Visible) == 0) {
          sh->hide();
          hidden.push_back(i);
        }
      }
    }
  }
  void Shell() {
    if (!on || link->mEquipItem != 0x106 || link->mHeldItemModel == nullptr ||
        ww::g_zm_wolf_shell_off) {
      return;
    }
    link->tevStr.TevColor.r = link->tevStr.TevColor.g =
        link->tevStr.TevColor.b = v;
    link->modelDraw(link->mHeldItemModel, 0);
  }
  ~WolfTint() {
    if (!on) {
      return;
    }
    J3DModelData* d = model->getModelData();
    for (u16 i : hidden) {
      d->getMaterialNodePointer(i)->getShape()->show();
    }
    link->tevStr.TevColor = keep;
  }
};

// Replaces daAlink_c::draw. When WW Link ran or is the puppet: his body, the
// models drawn with him, lantern, shadow and effects, lit by TP's lights
// (HdLink::DrawModel); else TP's own draw.
void OnAlinkDrawReplace(ModContext*, void* args, void* retval, void*) {
  const auto t_draw = std::chrono::steady_clock::now();  // dev: slow frames
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  int result = 1;
  J3DModel* model = WwBodyModel();
  WwWoodLab(link);           // lab: ZM_DEV_EQUIP=3 (wooden_sword.inc)
  WwTpshieldLab(link);       // lab: ZM_DEV_SHIELD (wooden_shields.inc)
  ww::ZmHorseTrace("draw");  // dev HORSEDBG=2 (epona.inc)
  // dev: lighting checks (TP actors' colours while WW Link is drawn)
  static const int kEnvDev = std::getenv("ZM_DEV_ENVDRAW")
                                 ? std::atoi(std::getenv("ZM_DEV_ENVDRAW"))
                                 : 0;
  // 1: nothing drawn for him
  if (g_ww_ran_this_frame && model && kEnvDev == 1) {
  } else if (g_ww_ran_this_frame && model && kEnvDev == 4) {
    // 4: TP Link's own draw
    result = AlinkDraw::g_orig(link);
  } else if ((g_ww_ran_this_frame || g_ww_puppet) && model &&
             LinkPreviewActive()) {
    // the Collection screen poses his body for its preview (link_switch.inc):
    // not in the world meanwhile
  } else if (g_ww_ran_this_frame && model && WwLockonHidesLink()) {
    // the lock-on camera's eye is inside him (against a wall even after its
    // lift): not drawn, as TP hides its Link (lock_on_camera.cc kHideIn)
  } else if (g_ww_puppet && model &&
             link->checkNoResetFlg0(daPy_py_c::FLG0_PLAYER_NO_DRAW)) {
    // TP's event hides Link (onPlayerNoDraw: inside Fyer's cannon, the Sky
    // Cannon): WW Link too
  } else if (g_ww_puppet && model && TpTransformSwap(link)) {
    // TP's transformation swaps Link's archives (mClothesChangeWaitTimer): TP
    // draws only its change model (WL_CHANGE, black or white), then its wolf -
    // TP's own draw (wolf_transform.inc)
    result = AlinkDraw::g_orig(link);
  } else if ((g_ww_ran_this_frame || g_ww_puppet) && model) {
    // his hands, sword, shield, item ... and the magic armour aura (6) + shell
    J3DModel* extra[24];
    bool update[24], effect[24];
    // first: it sets which hand shapes cl shows
    int n = WwBodyHidden()
                ? WwBodyDrawListFirstPerson(extra, update, effect, 24)
                : WwBodyDrawList(extra, update, effect, 24);
    // TP's Wooden Sword: TP's al_SWB toon-shaded (wooden_sword.inc)
    if (!WwBodyHidden()) {
      WwWoodDrawList(extra, update, effect, &n);
    }
    // TP's wooden shields (wooden_shields.inc)
    if (!WwBodyHidden()) {
      WwTpshieldDrawList(extra, update, effect, &n);
    }
    // TP's transformation colours him as TP Link (wolf_transform.inc): black on
    // the way to the wolf, white back
    WolfTint wolf_tint(link, g_ww_puppet, model);
    // WW draws cl with mDoExt_modelEntryDL: its execute already calculated the
    // pose. A second calc here ran WW's old-frame morf counter twice a frame,
    // so animation blends took half as long.
    if (!WwBodyHidden()) {
      // not in first person (WW's draw)
      g_hd_link.DrawModel(link, model, false, kEnvDev != 2);
    } else if (const char* sleeves = WwBodyFirstPersonMaterial()) {
      // first-person bow: his sleeves only (HD)
      g_hd_link.DrawModel(link, model, false, true, sleeves);
    }
    for (int i = 0; i < n; ++i) {
      // a burning wooden shield darkened (TP)
      const bool tint = WwTpshieldTint(link, extra[i], true);
      g_hd_link.DrawModel(link, extra[i], update[i],
                          !effect[i] && kEnvDev != 2);
      if (tint) {
        WwTpshieldTint(link, extra[i], false);
      }
    }
    WwLanternDraw(link);
    // TP's real-time shadow
    WwBodyDrawShadow(link, extra, effect, n,
                     !WwBodyHidden() || WwBodyFirstPersonMaterial() != nullptr);
    // (on Epona: his hookshot's chain, epona.inc)
    if (g_ww_puppet) {
      ww::ZmHorseDraw();
    }
    wolf_tint.Shell();  // TP's wolf shell (AL_WF) as TP draws it
    if (kEnvDev != 3) {
      WwBodyDrawEffects();  // 2: unlit, 3: no effects
    }
    const double ms = std::chrono::duration<double, std::milli>(
                          std::chrono::steady_clock::now() - t_draw)
                          .count();
    if (ms > 15.0) {
      ::zm::Dev("SLOW: WW draw {:.1f} ms", ms);
    }
  } else {
    result = AlinkDraw::g_orig(link);
    // dev: TP Link's lights (ZM_DEV_LIGHTTRACE)
    DevLightTrace(link, link->eyePos);
    DevLabHour();  // lab: ZM_DEV_HOUR
  }
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

}  // namespace

// WW Link's code ran Link this frame (his item actors run only then).
bool WwLinkActive() { return g_ww_ran_this_frame; }

// WW Link is the one shown (playing, or drawn in TP's event) - this frame or
// the last, for calls from inside TP's own Link code
bool WwLinkShown() {
  return g_ww_ran_this_frame || g_ww_puppet || g_ww_shown_last;
}

// Exact current-frame visibility (no 1-frame g_ww_shown_last lag when handing
// off to TP-only modes)
bool WwLinkShownNow() {
  return g_link_exec == 2 ? g_tp_exec_draws_ww
                          : (g_ww_ran_this_frame || g_ww_puppet);
}

// For TP Link's voices (ww_link/audio/tp_link_voices.cc): WW Link is the one
// shown as this voice starts - in his own frame yes, in TP's execute if WW Link
// is drawn for it this frame or he handed over to it in his own frame (*tp_why:
// its hand-off reason, *tp_proc0: TP Link's proc as it began, else -1), else
// WwLinkShown(). Never in Switch Link's TP mode.
bool WwLinkShownForVoice(const char** tp_why, int* tp_proc0) {
  *tp_why = g_link_exec == 2
                ? (g_tp_exec_why ? g_tp_exec_why : "TP after his hand-over")
            : g_link_exec == 1 ? "his frame"
                               : nullptr;
  *tp_proc0 = g_link_exec == 2 ? g_tp_exec_proc : -1;
  if (LinkTpMode()) {
    return false;
  }
  if (g_link_exec == 1) {
    return true;
  }
  if (g_link_exec == 2) {
    return g_tp_exec_draws_ww;
  }
  return WwLinkShown();
}

ModResult InstallHooks(ModError* error) {
  if (mods::hook::replace<AlinkExecute>(OnAlinkExecuteReplace) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::execute");
  }
  if (mods::hook::replace<AlinkDraw>(OnAlinkDrawReplace) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook daAlink_c::draw");
  }
  if ((std::getenv("ZM_DEV_KEYSTICK") || std::getenv("ZM_DEV_PADSCRIPT")) &&
      mods::hook::replace<PadRead>(OnPadRead) != MOD_OK) {
    ::zm::Dev("lab: could not hook mDoCPd_c::read");
  }
  if (ModResult r = InstallBoomerangHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallArrowHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallHdLinkHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallGrabHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallLaunchHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallShadeLabHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallGoroncatchHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallThrowDamageHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallGuardHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallParryHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallHookActorHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallFishingHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallFanfareHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallBombHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallAttentionHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallSumoHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallMagicHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallCollectHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallWolfHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallRingHooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = InstallDekuleafHooks(error); r != MOD_OK) {
    return r;
  }
  return InstallCameraHooks(error);
}

}  // namespace zm

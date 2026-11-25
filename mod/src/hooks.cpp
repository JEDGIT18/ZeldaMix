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

#include "mod.hpp"

#include "link/hd_link.hpp"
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
// place (on_alink_execute_replace, on_alink_draw_replace).
DEFINE_HOOK(&daAlink_c::execute, AlinkExecute);
DEFINE_HOOK(&daAlink_c::draw, AlinkDraw);
// dev: ZM_DEV_KEYSTICK for TP actors
DEFINE_HOOK_SYMBOL("mDoCPd_c::read", void(), PadRead);
#include "hooks.hpp"

// lab previews (ww_cs_duel.inc)
namespace ww {
void zm_csduel_lab(daAlink_c* a);
}  // namespace ww
// lab: HORSE* tuning lines, camera on Epona (ww_horse.inc)
namespace ww {
void zm_horse_lab(daAlink_c* a);
// Dev trace (HORSEDBG=2); `where` names the caller.
void zm_horse_trace(const char* where);
// On Epona: his hookshot's chain.
void zm_horse_draw();
// TP's clawshot pull off Epona runs.
bool zm_horse_pulled(daAlink_c* a);
}  // namespace ww
// lab: TP event messages advance by themselves (ww_cs_scripted.inc)
namespace ww {
void zm_cs_autoa();
}  // namespace ww
// magic arrows on Epona (ww_actors.inc)
namespace ww {
void zm_horse_arrows_frame(bool puppet);
}  // namespace ww
// TP's wolf shell shrunk away on his way back (ww_wolf.inc)
namespace ww {
extern bool g_zmWolfShellOff;
}  // namespace ww
// dev WOLFDBG=2 (ww_wolf.inc)
namespace ww {
void zm_wolf_trace_tp(daAlink_c* a);
}  // namespace ww
// dev ZM_DEV_SANDTRACE (ww_sand.inc)
namespace ww {
void zm_sand_trace(daAlink_c* a);
}  // namespace ww
// dev ZM_DEV_BOSSFILE (ww_boss_lab.inc)
namespace ww {
void ww_lab_boss_tp(daAlink_c* a);
}  // namespace ww
// TP's boss body hang from his Clawshot (ww_hookactor.inc)
namespace ww {
bool zm_bosshang_tp_runs(daAlink_c* link);
}  // namespace ww
// TP's spinner ride status vs its keep (ww_spinner.inc)
namespace ww {
void zm_spinner_ride_guard(daAlink_c* a);
}  // namespace ww
// TP Link's proc back from WW's roll before TP runs him (ww_tproll.inc)
namespace ww {
void zm_tp_roll_restore(daAlink_c* a);
}  // namespace ww
namespace zm {
// debug_dump.cpp: TP Link's first materials to the game log, once a session.
void dump_tp_link_materials(daAlink_c* link);
// dev: ZM_DEV_DEMODUMP=<dir> copies TP object + stage archives off the disc
// (devdemodump.cpp)
void dev_demo_dump();
// ww_body.inc: makes WW Link's body for this daAlink_c (a new one for a new
// daAlink_c). False: no body (HD Link not loaded, or it failed to start; a
// failed start is retried only for the next daAlink_c).
bool ww_body_create(daAlink_c* alink);
// ww_body.inc: runs one frame of WW Link onto daAlink_c. False: hand Link to
// TP's own code this frame.
bool ww_body_execute(daAlink_c* alink);
// ww_body.inc: after TP's code ran Link, the body takes TP Link's pose so WW
// Link resumes from there.
void ww_body_follow(daAlink_c* alink);
// ww_body.inc: WW Link drawn in TP Link's place while TP's code runs him (the
// puppet). False: no body yet.
bool ww_body_puppet(daAlink_c* alink);
void ww_particles_calc();  // particle_tu.cpp: WW particles, once a frame
// ww_body.inc: WW Link's cl model; null while there is no body.
J3DModel* ww_body_model();
// ww_body.inc: fills `out` with up to `max` models to draw besides cl (hands,
// items, effects) and returns their count. update[i]: recalculate the model's
// matrices first; effect[i]: an unlit effect model.
int ww_body_draw_list(J3DModel** out, bool* update, bool* effect, int max);
// ww_body.inc: as ww_body_draw_list, for his first-person bow or hookshot view.
int ww_body_draw_list_first_person(J3DModel** out, bool* update, bool* effect,
                                   int max);
// ww_body.inc: draws his item actors and queues his WW effects (aiming dot,
// sword blur, particles).
void ww_body_draw_effects();
void ww_lantern_draw(daAlink_c* link);  // TP's Lantern in his hand / at his hip
bool ww_body_own_event();               // his own event (bottle use)
bool ww_body_out_of_air();  // TP's air meter ran out (Iron Boots under water)
// TP's electric shock runs on him (ww_elec.inc)
bool ww_body_shock_holds_death();
void ww_body_shock_watch(daAlink_c* link, bool ww_ran);
// TP's call grass and hawk procs (ww_whistle.inc)
bool ww_whistle_tp_runs(daAlink_c* link);
// TP's Goron / goat catch procs (ww_goroncatch.inc)
bool ww_goroncatch_tp_runs(daAlink_c* link);
// dev: thrown Gorons (ww_goroncatch.inc, ZM_DEV_CATCHTRACE)
void ww_goroncatch_dev();
// ww_body.inc: WW does not draw him now (first person, or TP's Hawkeye view).
bool ww_body_hidden();
// The lock-on camera's eye is inside him: he is not drawn.
bool ww_lockon_hides_link();  // ww_lockon_camera.cpp
// ww_body.inc: in his first-person bow view, the names of cl's materials to
// draw (his sleeves); null when not in that view.
const char* ww_body_first_person_material();
// ww_shadow.inc
// TP's real-time shadow cast by his models: list / effect / n as drawn with him
// (ww_body_draw_list); cl_drawn: cl was drawn this frame.
void ww_body_draw_shadow(daAlink_c* link, J3DModel** list, const bool* effect,
                         int n, bool cl_drawn);
// ww_body.inc: the lab setup (ZM_DEV_* switches: sword, items, lab enemies,
// cutscene labs). Called each frame Link is controllable.
void ww_lab_setup(daAlink_c* alink);
void ww_wood_lab(daAlink_c* link);  // lab: ZM_DEV_EQUIP=3 (ww_wood.inc)
// TP's Wooden Sword (TP's al_SWB toon-shaded, ww_wood.inc)
void ww_wood_draw_list(J3DModel** list, bool* update, bool* effect, int* n);
void ww_tpshield_lab(daAlink_c* link);  // lab: ZM_DEV_SHIELD (ww_tpshield.inc)
// TP's wooden shields (ww_tpshield.inc)
void ww_tpshield_draw_list(J3DModel** list, bool* update, bool* effect, int* n);
// a burning wooden shield darkened (ww_tpshield.inc)
bool ww_tpshield_tint(daAlink_c* link, J3DModel* m, bool on);
// WW's battle theme, once a frame; ww_active: WW Link ran this frame.
void ww_battle_music_frame(bool ww_active);          // ww/battle_music.cpp
ModResult install_boomerang_hooks(ModError* error);  // ww/tp_boomerang.cpp
ModResult install_arrow_hooks(ModError* error);      // ww/tp_arrow.cpp
ModResult install_camera_hooks(ModError* error);     // ww/tp_camera.cpp
ModResult install_wolf_hooks(ModError* error);       // ww/tp_wolf.cpp
// ww/tp_ring.cpp: the WW item ring
ModResult install_ring_hooks(ModError* error);
// ww/tp_dekuleaf.cpp: the Deku Leaf gust as TP's winds
ModResult install_dekuleaf_hooks(ModError* error);
// ww/tp_wolf.cpp: after each of Link's frames
void ww_wolf_frame(daAlink_c* a);
// ww/tp_lift.cpp: his grab moments as TP Link's flags
void ww_lift_frame(daAlink_c* a);
// ww/tp_hammer.cpp: TP's statue ground shock timing (+ lab)
void hammer_frame(daAlink_c* link);
// ww/tp_magicarrows.cpp: fire arrows' torch probe, WW's arrow tint
void magic_arrows_frame();
void dev_carry_spawn(daAlink_c* link);  // ww/tp_lift.cpp (lab: ZM_DEV_CARRY)
// ww/tp_lift.cpp: a TP carry object's type
int tp_carry_type(fopAc_ac_c* actor);
ModResult install_grab_hooks(ModError* error);    // ww/tp_grab.cpp
ModResult install_launch_hooks(ModError* error);  // ww/tp_launch.cpp
// ww/tp_shade_lab.cpp (lab only)
ModResult install_shade_lab_hooks(ModError* error);
ModResult install_goroncatch_hooks(ModError* error);    // ww/tp_goroncatch.cpp
ModResult install_throw_damage_hooks(ModError* error);  // ww/tp_throwdmg.cpp
ModResult install_guard_hooks(ModError* error);         // ww/tp_guard.cpp
// ww/tp_parry.cpp: "Parry" on TP's A button
ModResult install_parry_hooks(ModError* error);
ModResult install_hook_actor_hooks(ModError* error);  // ww/tp_hookactor.cpp
ModResult install_fishing_hooks(ModError* error);     // ww/tp_fishing.cpp
ModResult install_fanfare_hooks(ModError* error);     // ww/tp_fanfare.cpp
void ww_fanfare_frame();                              // ww/tp_fanfare.cpp
ModResult install_bomb_hooks(ModError* error);        // ww/tp_bomb.cpp
ModResult install_hd_link_hooks(ModError* error);     // link/hd_link.cpp
ModResult install_attention_hooks(ModError* error);   // ww/ww_attention.cpp
ModResult install_sumo_hooks(ModError* error);        // ww/tp_sumo.cpp
ModResult install_magic_hooks(ModError* error);       // ww/tp_magic.cpp
// ww/tp_collect.cpp (Switch Link button)
ModResult install_collect_hooks(ModError* error);

// Lab (ZM_DEV_KEYSTICK=1): the WASD stick in x / y. False: off, or no key held.
bool dev_key_stick(float* x, float* y);  // devstick.cpp
void dev_pad_script();                   // devpad.cpp (lab: ZM_DEV_PADSCRIPT)
// ww_linkswitch.inc: TP Link plays this save file (Switch Link)
bool link_tp_mode();
void leaf_lab(daAlink_c* link);  // ww_dekuleaf.inc: lab LEAFDROP line
// ww_mini_lab.inc: lab ZM_DEV_MINIFILE (miniboss tests)
void ww_mini_lab(daAlink_c* link);
// ww_linkswitch.inc: the picked swap, at the top of Link's execute
void link_switch_frame(daAlink_c* link);
// ww_linkswitch.inc: whether a swap is allowed now
void link_switch_after(daAlink_c* link, const char* why);
// ww_linkswitch.inc: WW Link posed in the Collection screen's preview
bool link_preview_active();
namespace {
// dev (TP Link lab, ZM_DEV_TPLINK=1): ZM_DEV_TPANIM=f:HEX@FRAME,u:HEX@FRAME,...
// poses TP Link for pose comparisons while his Dominion Rod is out - f =
// full-body daAlink_ANM id (played in TP's rod swing proc, which ends only at
// the anim's end), u = upper-body AlAnm bck id (FRAME "end" = last); each
// frozen 3 s, logged as "dev tp anim: ENTRY"
void dev_tp_anim(daAlink_c* link) {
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
    ::zm::dev("dev tp anim: {}", s_cur->text);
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
int g_executeFrames = 0;
// WW Link's code ran Link (else TP's did: handoff)
bool g_wwRanThisFrame = false;
// TP's event ran Link and WW Link is drawn in his place (ww_puppet.inc)
bool g_wwPuppet = false;
bool g_wwShownLast = false;  // WW Link was the one shown last frame
// whose Link code runs right now (TP Link's voices from inside it:
// ww/tp_voices.cpp): 1 WW Link's frame, 2 TP's execute (g_tpExecWhy its
// hand-off reason, g_tpExecDrawsWw: WW Link drawn in its place this frame)
int g_linkExec = 0;
const char* g_tpExecWhy = nullptr;
int g_tpExecProc = -1;  // TP Link's proc as TP's execute began
bool g_tpExecDrawsWw = false;
// Who ran Link last frame, as logged ("WW Link" or the hand-off reason): a
// change is logged once.
const char* g_lastMode = "";
// dev: TP's code ran Link last frame, so ZM_DEV_KEYSTICK feeds TP's pad 1
bool g_keyStickTp = false;

// dev: ZM_DEV_KEYSTICK written into TP's pad 1 stick. Also right after the pad
// read (PadRead), for TP actors that read the pad before Link runs (Epona: list
// 4, Link list 5).
void dev_key_stick_pad() {
  float kx, ky;
  if (!::zm::dev_key_stick(&kx, &ky)) {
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
void on_pad_read(ModContext*, void*, void*, void*) {
  PadRead::g_orig();
  if (g_keyStickTp) {
    dev_key_stick_pad();
  }
  ::zm::dev_pad_script();  // (lab: a scripted pad, no focus needed)
}

// TP's sumo: from the wrestler's setSumouReady (SMODE_SUMO_READY) to the bout's
// end (cancelSumouMode); TP's procs wrestle, WW Link is drawn in TP Link's
// place (ww_sumo.inc)
bool tp_sumo(daAlink_c* link) {
  return link->getSumouMode() ||
         (link->mProcID >= daAlink_c::PROC_SUMOU_READY &&
          link->mProcID <= daAlink_c::PROC_SUMOU_SHIKO);
}

// TP's ice leaf: TP's board procs ride it, WW Link is drawn on it
// (ww_board.inc); TP puts Link back on it after a crash (checkBoardRestart)
bool tp_board(daAlink_c* link) {
  return link->checkBoardRide() || link->checkBoardRestart() ||
         (link->mProcID >= daAlink_c::PROC_BOARD_RIDE &&
          link->mProcID <= daAlink_c::PROC_BOARD_CUT_TURN);
}

// TP's Epona (and a boar): TP's horse procs ride, WW Link is drawn on her
// (ww_horse.inc), from TP's mount to the end of its get off (TP's rideGetOff
// comes before the get-off animation ends)
bool tp_horse(daAlink_c* link) {
  // (and TP's clawshot pull off her)
  return link->checkHorseRide() || link->checkBoarRide() ||
         ww::zm_horse_pulled(link) ||
         (link->mProcID >= daAlink_c::PROC_HORSE_RIDE &&
          link->mProcID <= daAlink_c::PROC_BOAR_RUN);
}

// Room/area overview tours (D115, #236/#239): JStudio events with JACT Link
// that only walk/run Link in and hold him idle during a room camera pan (no
// custom TOOL_DEMO acting or LOOK_AROUND). Exact (stage, event) pairs only —
// these stay on WW Link's puppet ("event") instead of handing off to TP Link
// ("scripted").
bool is_ww_overview_event() {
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
      // Link looks up (ww_puppet.inc)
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
bool tp_scripted(daAlink_c* link) {
  if (is_ww_overview_event()) {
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
bool tp_canoe(daAlink_c* link) {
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
bool tp_dk_caught(daAlink_c* link) {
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
const char* tp_handoff_reason(daAlink_c* link) {
  // Switch Link: this file plays TP Link, vanilla TP (ww_linkswitch.inc)
  if (link_tp_mode()) {
    return "TP Link";
  }
  if (link->checkWolf()) {
    return "wolf";
  }
  // TP's transformation (ww_wolf.inc): TP runs it from its first frame (Quick
  // Transform starts it in WW's frame, before TP's event runs), WW Link drawn
  // until the wolf is TP's
  if (link->mProcID == daAlink_c::PROC_METAMORPHOSE ||
      link->mProcID == daAlink_c::PROC_METAMORPHOSE_ONLY) {
    return "transform";
  }
  if (tp_horse(link)) {
    return "horse";
  }
  // TP Link in TP's canoe (not a WW puppet: WW has no canoe)
  if (tp_canoe(link)) {
    return "canoe";
  }
  // TP's Deku Baba catch: TP runs it, WW Link drawn
  if (tp_dk_caught(link)) {
    return "dkcaught";
  }
  // TP Link in TP's JStudio cutscenes
  if (dComIfGp_event_runCheck() && tp_scripted(link)) {
    return "scripted";
  }
  // his own (bottles) stay his
  if (dComIfGp_event_runCheck() && !ww_body_own_event()) {
    return "event";
  }
  if (tp_board(link)) {
    return "board";
  }
  // TP's call grass and hawk: TP runs them, WW Link drawn (ww_whistle.inc)
  if (ww_whistle_tp_runs(link)) {
    return "whistle";
  }
  if (tp_sumo(link)) {
    return "sumo";
  }
  // TP's boss body hang (Morpheel, Argorok's back): TP runs it, WW Link drawn
  // (ww_hookactor.inc)
  if (ww::zm_bosshang_tp_runs(link)) {
    return "bosshang";
  }
  // TP's Goron / goat catch: TP runs it, WW Link drawn (ww_goroncatch.inc)
  if (ww_goroncatch_tp_runs(link)) {
    return "goroncatch";
  }
  // Lab only: TP Link in the same lab setup, for side-by-side comparisons (must
  // outrank "dead")
  static const bool s_tpLink = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  if (s_tpLink) {
    return "lab: TP Link";
  }
  // sheets/handoffs.json "dead": WW's death is part of its event/demo procs,
  // which hand off to TP; TP runs death and game over (or a fairy revive, after
  // which WW Link is back)
  //
  // (TP: after the shock)
  if ((dComIfGs_getLife() == 0 || ww_body_out_of_air()) &&
      ww_body_shock_holds_death()) {
    return nullptr;
  }
  if (dComIfGs_getLife() == 0) {
    return "dead";
  }
  // drowned: TP's death (checkDeadHP: air meter empty)
  if (ww_body_out_of_air()) {
    return "dead";
  }
  return nullptr;
}

// TP's code runs Link for this reason and WW Link is drawn in his place (the
// puppet: ww_body_puppet): TP's events, transformation, call grass / hawk,
// sumo, Goron / goat catch, Epona, ice leaf, and the frame TP's transformation
// turns the wolf back into Link. (Read again after TP's execute: the wolf and
// ice leaf tests follow its frame.) Never in Switch Link's TP mode (TP Link
// rides the ice leaf himself there).
bool tp_reason_draws_ww(daAlink_c* link, const char* why) {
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
         (tp_board(link) && !(why && std::strncmp(why, "lab:", 4) == 0));
}

// dev (ZM_DEV_ACTORS=1): every actor in the scene, 3 s after Link starts
// (stage, room, name, profile, params, position), to find the puzzle objects a
// lab test needs in a real stage.
int dev_log_actor(void* a, void*) {
  const fopAc_ac_c* ac = static_cast<const fopAc_ac_c*>(a);
  const char* name = fopAcM_getProcNameString(ac);
  // (Obj_Carry: pot, box, barrel... type)
  const int carry = tp_carry_type(const_cast<fopAc_ac_c*>(ac));
  ::zm::dev(
      "actor: room {} {} (profile {:#x}) param {:#010x} at ({:.0f}, {:.0f}, {:.0f}){}",
      static_cast<int>(fopAcM_GetRoomNo(ac)), name ? name : "?",
      static_cast<int>(fopAcM_GetName(const_cast<fopAc_ac_c*>(ac))),
      fopAcM_GetParam(ac), ac->current.pos.x, ac->current.pos.y,
      ac->current.pos.z,
      carry >= 0 ? fmt::format(" carry type {}", carry) : std::string());
  return 0;
}

// Logs every actor once, at Link's 90th execute (ZM_DEV_ACTORS).
void dev_dump_actors() {
  static const bool s_on = std::getenv("ZM_DEV_ACTORS") != nullptr;
  if (!s_on || g_executeFrames != 90) {
    return;
  }
  ::zm::dev("actors in {} (stay room {}):", dComIfGp_getStartStageName(),
            static_cast<int>(dComIfGp_roomControl_getStayNo()));
  fopAcIt_Executor(dev_log_actor, nullptr);
}

// dev: ZM_DEV_HSSCAN=1 - the loaded rooms' clawshot surfaces (TP's targets are
// collision, not actors): polygons the hookshot sticks to, by facing (ceiling /
// wall / floor), one line per 200-unit cell. ZM_DEV_HSSCAN=2 lists climbable
// vine walls instead (TP checkClimbCode: wall code 1, upright), 3 TP's monkey
// bars (GetMonkeyBarsCode), 4 TP's magnet surfaces (GetMagnetCode).
void dev_scan_hookshot_surfaces() {
  static const bool s_on = std::getenv("ZM_DEV_HSSCAN") != nullptr;
  static const bool s_vines = s_on && std::getenv("ZM_DEV_HSSCAN")[0] == '2';
  static const bool s_bars = s_on && std::getenv("ZM_DEV_HSSCAN")[0] == '3';
  // TP's Iron Boots magnets
  static const bool s_magnet = s_on && std::getenv("ZM_DEV_HSSCAN")[0] == '4';
  // TP light snow (special code 5) slopes 27-50 deg
  static const bool s_snow = s_on && std::getenv("ZM_DEV_HSSCAN")[0] == '5';
  // Obj_Onsen's hot spring water (bottle labs)
  static const bool s_onsen = s_on && std::getenv("ZM_DEV_HSSCAN")[0] == '6';
  // area exits (GetExitId), one line each
  static const bool s_exit = s_on && std::getenv("ZM_DEV_HSSCAN")[0] == '7';
  // rooms loaded (frame 120 was too early: empty)
  if (!s_on || g_executeFrames != 300) {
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
      if (s_vines) {
        if (base->GetWallCode(pi) != 1 ||
            std::fabs(base->GetTriPla(pi).mNormal.y) > 0.05f) {
          continue;
        }
      } else if (s_bars) {
        if (!base->GetMonkeyBarsCode(pi)) {
          continue;
        }
      } else if (s_magnet) {
        if (bg.GetMagnetCode(pi) == 0) {
          continue;
        }
      } else if (s_onsen) {
        if (elm.m_actor_ptr == nullptr ||
            fopAcM_GetName(elm.m_actor_ptr) != fpcNm_Obj_Onsen_e) {
          continue;
        }
      } else if (s_exit) {
        if (bg.GetExitId(pi) == 0x3F) {
          continue;
        }
      } else if (s_snow) {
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
      if (s_exit) {
        ::zm::dev("exit tri ({:.0f}, {:.0f}, {:.0f}) exit {:#x}",
                  (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f,
                  (a.z + b.z + c.z) / 3.0f, static_cast<int>(bg.GetExitId(pi)));
      }
      // each light-snow slope triangle: centre, slope, area (lab spots)
      if (s_snow) {
        const f32 area = 0.5f * ((b - a).outprod(c - a)).abs();
        ::zm::dev(
            "snow slope tri ({:.0f}, {:.0f}, {:.0f}) {:.0f} deg area {:.0f}",
            (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f,
            (a.z + b.z + c.z) / 3.0f, std::acos(pla.mNormal.y) * 57.2958f,
            area);
      }
      if (s_onsen) {
        ::zm::dev("onsen tri ({:.0f}, {:.0f}, {:.0f}) n.y {:.2f} att0 {}",
                  (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f,
                  (a.z + b.z + c.z) / 3.0f, pla.mNormal.y, bg.GetPolyAtt0(pi));
      }
      // each magnetic triangle: its centre and normal (lab spots)
      if (s_magnet) {
        ::zm::dev(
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
  ::zm::dev(
      "hookshot surfaces in {} room {}: {} ceiling cells, {} wall cells, {} floor cells ({} static BGs, {} tris, {} stick)",
      dComIfGp_getStartStageName(),
      static_cast<int>(dComIfGp_roomControl_getStayNo()), cells[0], cells[1],
      cells[2], n_bg, n_tri, n_stick);
  for (int k = 0; k < n_cells; ++k) {
    // walls: many (vines)
    if (s_cells[k].kind == 1 && !s_vines && !s_snow) {
      continue;
    }
    ::zm::dev("hookshot surface {} cell ({}, {}, {}) {} tris",
              kKind[s_cells[k].kind], s_cells[k].x, s_cells[k].y, s_cells[k].z,
              s_cells[k].n);
  }
}

// Replaces daAlink_c::execute. Picks who runs Link this frame: WW Link's code,
// or TP's own execute for a hand-off reason (tp_handoff_reason), with WW Link
// drawn as the puppet for some reasons. Then the per-frame work of his items,
// music and the dev aids.
void on_alink_execute_replace(ModContext*, void* args, void* retval, void*) {
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  // (a spinner gone with TP's ride status still set crashed
  // setPlayerPosAndAngle)
  ww::zm_spinner_ride_guard(link);
  // dev: whole frames that took long (anything between two of Link's executes)
  {
    static auto s_last = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    const double ms =
        std::chrono::duration<double, std::milli>(now - s_last).count();
    if (ms > 50.0 && g_executeFrames > 0) {
      ::zm::dev("SLOW: frame {:.0f} ms", ms);
    }
    s_last = now;
  }
  if (g_executeFrames++ == 0) {
    mods::log::info(
        "daAlink_c::execute reached: Link at ({:.1f}, {:.1f}, {:.1f})",
        link->current.pos.x, link->current.pos.y, link->current.pos.z);
  }
  dump_tp_link_materials(link);
  dev_demo_dump();
  dev_dump_actors();
  dev_carry_spawn(link);  // lab: ZM_DEV_CARRY (ww/tp_lift.cpp)
  ww_goroncatch_dev();
  dev_scan_hookshot_surfaces();
  int result = 1;
  g_wwRanThisFrame = false;
  g_wwPuppet = false;
  ww::zm_csduel_lab(link);  // lab: CSDEMO tuning line (ww_cs_duel.inc)
  ww::zm_horse_lab(link);   // lab: HORSE* tuning lines (ww_horse.inc)
  leaf_lab(link);           // lab: LEAFDROP tuning line (ww_dekuleaf.inc)
  ww_mini_lab(link);        // lab: ZM_DEV_MINIFILE (ww_mini_lab.inc)
  ww::zm_cs_autoa();        // lab: ZM_DEV_CSAUTOA (ww_cs_scripted.inc)
  // Switch Link picked in the Collection screen: swap now the menu is closed
  link_switch_frame(link);
  const char* why =
      hd_link_ready() ? tp_handoff_reason(link) : "hd files not ready";
  // (lab ZM_DEV_HORSESETUP=1: the lab setup - sword, items - on a stage started
  // on Epona too, where WW never runs first)
  static const bool s_horseSetup = std::getenv("ZM_DEV_HORSESETUP") != nullptr;
  // once Link is controllable
  if (!why || std::strncmp(why, "lab:", 4) == 0 ||
      (s_horseSetup && std::strcmp(why, "horse") == 0)) {
    ww_lab_setup(link);
  }
  JKRHeap* const heap_before = JKRHeap::getCurrentHeap();
  g_linkExec = 1;
  const bool ww_ran = !why && ww_body_create(link) && ww_body_execute(link);
  g_linkExec = 0;
  ww_body_shock_watch(link, ww_ran);
  if (ww_ran) {
    g_wwRanThisFrame = true;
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
    static int s_heapWarn = 0;
    if (s_heapWarn++ < 5) {
      mods::log::warn(
          "WW Link left the current heap changed ({} -> {}), restoring",
          reinterpret_cast<const void*>(heap_before),
          reinterpret_cast<const void*>(JKRHeap::getCurrentHeap()));
    }
    heap_before->becomeCurrentHeap();
  }
  if (!g_wwRanThisFrame && why && std::strcmp(why, "lab: TP Link") == 0) {
    // dev: ZM_DEV_POS for TP's own Link too (side-by-side references), once,
    // after his room start
    static int s_tpFrames = 0;
    // (ZM_DEV_POSDELAY: later)
    static const int s_tpPosAt =
        std::getenv("ZM_DEV_POSDELAY")
            ? 30 + std::atoi(std::getenv("ZM_DEV_POSDELAY"))
            : 60;
    if (++s_tpFrames == s_tpPosAt) {
      cXyz p;
      f32 yaw = -1.0f;
      if (const char* pv = std::getenv("ZM_DEV_POS");
          pv && std::sscanf(pv, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
        link->current.pos = link->old.pos = p;
        if (yaw >= 0.0f) {
          link->shape_angle.y = link->current.angle.y =
              static_cast<s16>(yaw * 182.044f);
        }
        ::zm::dev("lab: TP Link moved to ({:.0f}, {:.0f}, {:.0f})", p.x, p.y,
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
        ::zm::dev("lab: TP Link wears {} ({:#x})", c, item);
      }
    }
  }
  if (!g_wwRanThisFrame) {
    // (TP runs him: no PROC_FRONT_ROLL left from WW's roll, ww_tproll.inc)
    ww::zm_tp_roll_restore(link);
    // dev: ZM_DEV_KEYSTICK for TP's own Link too (lab: TP Link) - the same
    // scripted stick WW Link gets, written into TP's pad 1 stick, for 1:1
    // comparisons
    g_keyStickTp =
        why &&
        (std::strcmp(why, "lab: TP Link") == 0 ||
         std::strcmp(why, "TP Link") == 0 || std::strcmp(why, "whistle") == 0 ||
         std::strcmp(why, "sumo") == 0 || std::strcmp(why, "board") == 0 ||
         // (and the hawk aim, sumo, ice leaf, Epona)
         std::strcmp(why, "goroncatch") == 0 || std::strcmp(why, "horse") == 0);
    if (g_keyStickTp) {
      dev_key_stick_pad();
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
    g_linkExec = 2;
    g_tpExecWhy = why;
    g_tpExecProc = link->mProcID;
    // (no reason: WW Link handed over to TP himself this frame - lava,
    // quicksand, void out, exits - TP's frame continues from his, he was the
    // one shown: ww_request_handoff)
    g_tpExecDrawsWw = tp_reason_draws_ww(link, why) || (!why && g_wwShownLast);
    result = AlinkExecute::g_orig(link);
    g_linkExec = 0;
    g_tpExecWhy = nullptr;
    if (aim_flip) {
      pad = pad_keep;
    }
    if (why && std::strcmp(why, "lab: TP Link") == 0) {
      dev_tp_anim(link);
      ww::ww_lab_boss_tp(link);  // dev ZM_DEV_BOSSFILE (ww_boss_lab.inc)
    }
    ww::zm_horse_trace("tpexec");  // dev HORSEDBG=2 (ww_horse.inc)
    ww::zm_wolf_trace_tp(link);    // dev WOLFDBG=2 (ww_wolf.inc)
    ww::zm_sand_trace(link);       // dev ZM_DEV_SANDTRACE (ww_sand.inc)
    ww_body_follow(link);
    // TP's events as WW Link (user): drawn in TP Link's place with his own
    // animations and TP's sumo bouts (ww_sumo.inc), TP's call grass and hawk
    // (ww_whistle.inc) and on TP's ice leaf (from the frame he gets on:
    // ww_board.inc hands over then) (and the frame TP's transformation turns
    // the wolf back into Link: WW Link, not one frame of TP Link) (and the
    // frame he hands himself to TP getting on Epona - no reason yet, TP's ride
    // init ran in his frame: one frame of TP Link at her side was drawn there -
    // critic)
    if (tp_reason_draws_ww(link, why) ||
        (!why && g_wwShownLast && tp_horse(link))) {
      g_wwPuppet = ww_body_puppet(link);
      // on TP's Epona his WW effects run (his spin trail, his charge effect:
      // ww_horse.inc) - WW's particles are calculated after his own frames
      // only, which TP's riding replaces; the same in TP's events (a WW hit
      // spark from the blow that started one stayed frozen on screen through
      // the whole event)
      if (g_wwPuppet) {
        ww_particles_calc();
      }
    }
    // dev: TP Link's proc changes while TP runs him (reference moves). Two
    // procs taking turns every frame (the title scene's Link) are said a few
    // times, then not again until it ends: 30 lines a second otherwise
    static int s_tpProc = -1, s_tpProcBefore = -1, s_since = 0, s_turns = 0;
    ++s_since;
    if (link->mProcID != s_tpProc) {
      s_turns =
          (link->mProcID == s_tpProcBefore && s_since <= 2) ? s_turns + 1 : 0;
      if (s_turns < 4) {
        ::zm::dev("TP Link proc {:#x} -> {:#x} ({}){}", s_tpProc,
                  static_cast<int>(link->mProcID), why ? why : "",
                  s_turns == 3 ? " - and so on, taking turns" : "");
      }
      s_tpProcBefore = s_tpProc;
      s_tpProc = link->mProcID;
      s_since = 0;
    }
  }
  const char* mode = g_wwRanThisFrame ? "WW Link" : (why ? why : "handoff");
  if (std::strcmp(mode, g_lastMode) != 0) {
    mods::log::info("Link is run by: {}", mode);
    ::zm::dev("Link is run by: {}", mode);
    g_lastMode = mode;
  }
  // Quick Transform / TP's forced change on his frames (ww/tp_wolf.cpp)
  ww_wolf_frame(link);
  // his lift / put moments for TP's objects (ww/tp_lift.cpp)
  ww_lift_frame(link);
  // the Skull Hammer's TP ground shock, kept set for TP's frames
  // (ww/tp_hammer.cpp)
  hammer_frame(link);
  magic_arrows_frame();  // (ww/tp_magicarrows.cpp)
  // (ww_actors.inc: his magic arrows on Epona, their effects)
  ww::zm_horse_arrows_frame(g_wwPuppet && !g_wwRanThisFrame);
  // (the Collection screen's Switch Link: greyed unless he stands on the
  // ground)
  link_switch_after(link, why);
  // WW's battle theme while WW Link fights
  ww_battle_music_frame(g_wwRanThisFrame);
  ww_fanfare_frame();  // WW's item-get fanfare over TP's (ww/tp_fanfare.cpp)
  g_wwShownLast = g_wwRanThisFrame || g_wwPuppet;
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

// TP's transformation swapping Link's archives (procCoMetamorphose / Only:
// mClothesChangeWaitTimer 4 -> 0, loadModelDVD frees TP Link's models): TP's
// draw shows only WL_CHANGE then (or nothing: PROC_METAMORPHOSE_ONLY); and the
// wolf from the frame the swap ends in (TP's execute turned him into the wolf
// after the hand-off chose the puppet: one frame of WW Link in colour)
bool tp_transform_swap(daAlink_c* link) {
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
  void shell() {
    if (!on || link->mEquipItem != 0x106 || link->mHeldItemModel == nullptr ||
        ww::g_zmWolfShellOff) {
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
// (HdLink::draw_model); else TP's own draw.
void on_alink_draw_replace(ModContext*, void* args, void* retval, void*) {
  const auto t_draw = std::chrono::steady_clock::now();  // dev: slow frames
  daAlink_c* link = mods::arg<daAlink_c*>(args, 0);
  int result = 1;
  J3DModel* model = ww_body_model();
  ww_wood_lab(link);           // lab: ZM_DEV_EQUIP=3 (ww_wood.inc)
  ww_tpshield_lab(link);       // lab: ZM_DEV_SHIELD (ww_tpshield.inc)
  ww::zm_horse_trace("draw");  // dev HORSEDBG=2 (ww_horse.inc)
  // dev: lighting checks (TP actors' colours while WW Link is drawn)
  static const int s_envDev = std::getenv("ZM_DEV_ENVDRAW")
                                  ? std::atoi(std::getenv("ZM_DEV_ENVDRAW"))
                                  : 0;
  if (g_wwRanThisFrame && model && s_envDev == 1) {  // 1: nothing drawn for him
  } else if (g_wwRanThisFrame && model && s_envDev == 4) {
    // 4: TP Link's own draw
    result = AlinkDraw::g_orig(link);
  } else if ((g_wwRanThisFrame || g_wwPuppet) && model &&
             link_preview_active()) {
    // the Collection screen poses his body for its preview (ww_linkswitch.inc):
    // not in the world meanwhile
  } else if (g_wwRanThisFrame && model && ww_lockon_hides_link()) {
    // the lock-on camera's eye is inside him (against a wall even after its
    // lift): not drawn, as TP hides its Link (ww_lockon_camera.cpp kHideIn)
  } else if (g_wwPuppet && model &&
             link->checkNoResetFlg0(daPy_py_c::FLG0_PLAYER_NO_DRAW)) {
    // TP's event hides Link (onPlayerNoDraw: inside Fyer's cannon, the Sky
    // Cannon): WW Link too
  } else if (g_wwPuppet && model && tp_transform_swap(link)) {
    // TP's transformation swaps Link's archives (mClothesChangeWaitTimer): TP
    // draws only its change model (WL_CHANGE, black or white), then its wolf -
    // TP's own draw (ww_wolf.inc)
    result = AlinkDraw::g_orig(link);
  } else if ((g_wwRanThisFrame || g_wwPuppet) && model) {
    // his hands, sword, shield, item ... and the magic armour aura (6) + shell
    J3DModel* extra[24];
    bool update[24], effect[24];
    // first: it sets which hand shapes cl shows
    int n = ww_body_hidden()
                ? ww_body_draw_list_first_person(extra, update, effect, 24)
                : ww_body_draw_list(extra, update, effect, 24);
    // TP's Wooden Sword: TP's al_SWB toon-shaded (ww_wood.inc)
    if (!ww_body_hidden()) {
      ww_wood_draw_list(extra, update, effect, &n);
    }
    // TP's wooden shields (ww_tpshield.inc)
    if (!ww_body_hidden()) {
      ww_tpshield_draw_list(extra, update, effect, &n);
    }
    // TP's transformation colours him as TP Link (ww_wolf.inc): black on the
    // way to the wolf, white back
    WolfTint wolf_tint(link, g_wwPuppet, model);
    // WW draws cl with mDoExt_modelEntryDL: its execute already calculated the
    // pose. A second calc here ran WW's old-frame morf counter twice a frame,
    // so animation blends took half as long.
    if (!ww_body_hidden()) {
      // not in first person (WW's draw)
      g_hdLink.draw_model(link, model, false, s_envDev != 2);
    } else if (const char* sleeves = ww_body_first_person_material()) {
      // first-person bow: his sleeves only (HD)
      g_hdLink.draw_model(link, model, false, true, sleeves);
    }
    for (int i = 0; i < n; ++i) {
      // a burning wooden shield darkened (TP)
      const bool tint = ww_tpshield_tint(link, extra[i], true);
      g_hdLink.draw_model(link, extra[i], update[i],
                          !effect[i] && s_envDev != 2);
      if (tint) {
        ww_tpshield_tint(link, extra[i], false);
      }
    }
    ww_lantern_draw(link);
    // TP's real-time shadow
    ww_body_draw_shadow(
        link, extra, effect, n,
        !ww_body_hidden() || ww_body_first_person_material() != nullptr);
    // (on Epona: his hookshot's chain, ww_horse.inc)
    if (g_wwPuppet) {
      ww::zm_horse_draw();
    }
    wolf_tint.shell();  // TP's wolf shell (AL_WF) as TP draws it
    if (s_envDev != 3) {
      ww_body_draw_effects();  // 2: unlit, 3: no effects
    }
    const double ms = std::chrono::duration<double, std::milli>(
                          std::chrono::steady_clock::now() - t_draw)
                          .count();
    if (ms > 15.0) {
      ::zm::dev("SLOW: WW draw {:.1f} ms", ms);
    }
  } else {
    result = AlinkDraw::g_orig(link);
    // dev: TP Link's lights (ZM_DEV_LIGHTTRACE)
    dev_light_trace(link, link->eyePos);
    dev_lab_hour();  // lab: ZM_DEV_HOUR
  }
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

}  // namespace

// WW Link's code ran Link this frame (his item actors run only then).
bool ww_link_active() { return g_wwRanThisFrame; }

// WW Link is the one shown (playing, or drawn in TP's event) - this frame or
// the last, for calls from inside TP's own Link code
bool ww_link_shown() { return g_wwRanThisFrame || g_wwPuppet || g_wwShownLast; }

// Exact current-frame visibility (no 1-frame g_wwShownLast lag when handing off
// to TP-only modes)
bool ww_link_shown_now() {
  return g_linkExec == 2 ? g_tpExecDrawsWw : (g_wwRanThisFrame || g_wwPuppet);
}

// For TP Link's voices (ww/tp_voices.cpp): WW Link is the one shown as this
// voice starts - in his own frame yes, in TP's execute if WW Link is drawn for
// it this frame or he handed over to it in his own frame (*tp_why: its hand-off
// reason, *tp_proc0: TP Link's proc as it began, else -1), else
// ww_link_shown(). Never in Switch Link's TP mode.
bool ww_link_shown_for_voice(const char** tp_why, int* tp_proc0) {
  *tp_why = g_linkExec == 2
                ? (g_tpExecWhy ? g_tpExecWhy : "TP after his hand-over")
            : g_linkExec == 1 ? "his frame"
                              : nullptr;
  *tp_proc0 = g_linkExec == 2 ? g_tpExecProc : -1;
  if (link_tp_mode()) {
    return false;
  }
  if (g_linkExec == 1) {
    return true;
  }
  if (g_linkExec == 2) {
    return g_tpExecDrawsWw;
  }
  return ww_link_shown();
}

ModResult install_hooks(ModError* error) {
  if (mods::hook::replace<AlinkExecute>(on_alink_execute_replace) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daAlink_c::execute");
  }
  if (mods::hook::replace<AlinkDraw>(on_alink_draw_replace) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook daAlink_c::draw");
  }
  if ((std::getenv("ZM_DEV_KEYSTICK") || std::getenv("ZM_DEV_PADSCRIPT")) &&
      mods::hook::replace<PadRead>(on_pad_read) != MOD_OK) {
    ::zm::dev("lab: could not hook mDoCPd_c::read");
  }
  if (ModResult r = install_boomerang_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_arrow_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_hd_link_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_grab_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_launch_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_shade_lab_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_goroncatch_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_throw_damage_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_guard_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_parry_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_hook_actor_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_fishing_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_fanfare_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_bomb_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_attention_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_sumo_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_magic_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_collect_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_wolf_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_ring_hooks(error); r != MOD_OK) {
    return r;
  }
  if (ModResult r = install_dekuleaf_hooks(error); r != MOD_OK) {
    return r;
  }
  return install_camera_hooks(error);
}

}  // namespace zm

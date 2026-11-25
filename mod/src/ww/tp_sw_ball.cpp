// TP's ball switches (d_a_obj_swBallA/B/C, d_a_swBall, d_a_swLBall): pedestals
// that switch on while a carried ball (daObjCarry_c: the Palace of Twilight
// Sols, light balls A/B, and its Lv8 balls) sits on them. The switches go by
// where the ball is (not carried, within their area); while Link carries one
// near them they ask TP Link's grab which actor he holds
// (daPy_py_c::getGrabActorID) to turn him to the pedestal (setForcePutPos) and
// show TP's "Put" prompt; the Sols also keep their Palace progress bits by it
// (daObjCarry_c::mode_init_carry / _delete), and TP's scene change keeps a
// carried Sol in Link's hands into the next stage (daAlink_c::setLastSceneMode
// -> setForceGrab at create).
//
// WW Link lifts them with WW's grab (ww_grab.inc zm_ww_liftable). Here TP
// Link's grab mirrors what he holds (mGrabItemAcKeep + TP's carry upper body,
// so TP's own checks see a consistent carry), and when TP takes Link over
// (events: doors, scene changes) TP Link keeps holding it instead of dropping
// it; when WW Link is back he takes what TP Link holds.

#include <cstdlib>
#include <cstring>
#include <string>

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_obj_carry.h"
#include "d/actor/d_a_nbomb.h"
#include "d/d_com_inf_game.h"
#include "d/d_door_param2.h"
#include "f_op/f_op_actor_mng.h"
#include "ww/tp_hooks.hpp"

namespace zm {
namespace {
// what TP Link's grab holds for WW Link
fpc_ProcID s_mirrored = fpcM_ERROR_PROCESS_ID_e;

// TP's carry objects (pots, balls...): the actors whose carry TP's objects
// check through TP Link's grab
bool tp_carry_object(fopAc_ac_c* actor) {
  return actor != nullptr && fopAcM_GetName(actor) == fpcNm_Obj_Carry_e;
}

// What TP Link's grab holds for WW Link (TP actors that ask getGrabActorID / TP
// Link's grab flags): every TP actor he lifts (ww_grab.inc zm_ww_liftable:
// pots, rocks, bombs, statues, Sols, Ordon's cradle - Uli's carry tutorial,
// chkPlayerCarryBasket) but the Helmasaur helmet, whose carry is its own (TP's
// force grab)
bool tp_grab_shared(fopAc_ac_c* actor) {
  return actor != nullptr && fopAcM_GetName(actor) != fpcNm_E_MM_MT_e;
}
// Returns a TP carry object's type (daObjCarry_c); -1 for any other actor.
int tp_held_type(fopAc_ac_c* actor) {
  return tp_carry_object(actor) ? (static_cast<daObjCarry_c*>(actor))->getType()
                                : -1;
}

// dev: ZM_DEV_SOLS=1 in the Palace of Twilight main hall (D_MN08 room 0): both
// Sols, made the way TP makes them there once they are brought back (event bits
// "use 1" / "use 2": each at its reset tag). ZM_DEV_SOLS=2: Sol B already on
// its pedestal (the east one, switch object 5: "control use 12").
// ZM_DEV_SOLS=3: as 1, and they may be carried through doors as in the wings
// (TP sets that status for Sols outside the main hall: CreateInit_LightBall).
int dev_sol_door_ok(void* a, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(a);
  if (fopAcM_GetName(ac) == fpcNm_Obj_Carry_e &&
      (static_cast<daObjCarry_c*>(ac))->prm_chk_type_lightball()) {
    fopAcM_OnStatus(ac, fopAcStts_UNK_0x2000000_e);
    ::zm::dev("lab: Sol {} may go through doors",
              static_cast<int>(fopAcM_GetID(ac)));
  }
  return 0;
}

// ZM_DEV_SOLS (above): the Sols on his 30th frame, the door status (=3) on his
// 60th.
void dev_spawn_sols(daAlink_c* alink) {
  static const int kDevSolsOn = [] {
    const char* v = std::getenv("ZM_DEV_SOLS");
    return v ? std::atoi(v) : 0;
  }();
  static int s_frames = 0;
  if (kDevSolsOn <= 0) {
    return;
  }
  if (++s_frames == 60 && kDevSolsOn == 3) {
    fopAcIt_Executor(dev_sol_door_ok, nullptr);
  }
  if (s_frames != 30) {
    return;
  }
  // =4: Sol A where TP gives it (a Phantom Zant arena, D_MN08B room 51), no
  // progress bits
  if (kDevSolsOn == 4) {
    csXyz ang(0, 0, static_cast<s16>(daObjCarry_c::TYPE_BALL_S << 1));
    cXyz pos = alink->current.pos;  // (in front of him: A lifts it)
    pos.x += 70.0f * cM_ssin(alink->shape_angle.y);
    pos.z += 70.0f * cM_scos(alink->shape_angle.y);
    const fpc_ProcID id =
        fopAcM_create(fpcNm_Obj_Carry_e, 0x00003FFF, &pos,
                      fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
    ::zm::dev("lab: Sol type 8 spawned (proc id {})", static_cast<int>(id));
    return;
  }
  dComIfGs_onEventBit(dSv_event_flag_c::F_0311);
  dComIfGs_onEventBit(dSv_event_flag_c::F_0312);
  if (kDevSolsOn == 2) {
    dComIfGs_onEventBit(dSv_event_flag_c::F_0562);
  }
  for (int type = daObjCarry_c::TYPE_BALL_S;
       type <= daObjCarry_c::TYPE_BALL_S_2; ++type) {
    // daObjCarry_c type: home.angle.z >> 1
    csXyz ang(0, 0, static_cast<s16>(type << 1));
    cXyz pos = alink->current.pos;
    const fpc_ProcID id =
        fopAcM_create(fpcNm_Obj_Carry_e, 0x00003FFF, &pos,
                      fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
    ::zm::dev("lab: Sol type {} spawned (proc id {})", type,
              static_cast<int>(id));
  }
}

// dev: ZM_DEV_DOORSW=1 - the Palace's doors (L8Mdoor, d_a_door_mbossL1;
// shutters, d_a_door_shutter) unbarred: their switch bits on (a Phantom Zant
// arena's door opens once its phantoms are beaten), for carry-through-door
// tests, in each stage
int dev_door_sw_one(void* a, void*) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(a);
  if (fopAcM_GetName(ac) != fpcNm_L1MBOSS_DOOR_e &&
      fopAcM_GetName(ac) != fpcNm_DOOR20_e) {
    return 0;
  }
  for (const u8 bit :
       {door_param2_c::getSwbit(ac), door_param2_c::getSwbit2(ac)}) {
    if (bit != 0xFF) {
      fopAcM_onSwitch(ac, bit);
    }
  }
  ::zm::dev("lab: door {} switches {:#x} {:#x} on",
            static_cast<int>(fopAcM_GetID(ac)), door_param2_c::getSwbit(ac),
            door_param2_c::getSwbit2(ac));
  return 0;
}

// ZM_DEV_DOORSW (above), on his 20th frame in each stage.
void dev_door_sw(daAlink_c* alink) {
  static const bool kDevDoorSwOn = [] {
    const char* v = std::getenv("ZM_DEV_DOORSW");
    return v && *v == '1';
  }();
  static int s_frames = 0;
  // (each stage: a new TP Link)
  static fpc_ProcID s_link = fpcM_ERROR_PROCESS_ID_e;
  if (s_link != fopAcM_GetID(alink)) {
    s_frames = 0;
  }
  s_link = fopAcM_GetID(alink);
  if (!kDevDoorSwOn || ++s_frames != 20) {
    return;
  }
  fopAcIt_Executor(dev_door_sw_one, nullptr);
  // ZM_DEV_DOORSW=1,bit,bit...: those dungeon switches on too (doors of the
  // next stages, which TP's shutters read only when they are made: D_MN08 room
  // 2's locked shutter to room 1 is 0x23)
  const char* p = std::strchr(std::getenv("ZM_DEV_DOORSW"), ',');
  while (p != nullptr) {
    const int bit = static_cast<int>(std::strtol(p + 1, nullptr, 0));
    dComIfGs_onSwitch(bit, dComIfGp_roomControl_getStayNo());
    ::zm::dev("lab: switch {:#x} on", bit);
    p = std::strchr(p + 1, ',');
  }
}

// dev: ZM_DEV_SWTAG=profile,param,x,y,z[,scale] - one of TP's invisible ball
// switch areas (SwLBall 0x17d / SwBall 0x17e: no stage of the scans has a
// SwBall) made there, for a carried ball test
void dev_spawn_tag(daAlink_c* alink) {
  static int s_frames = 0;
  const char* v = std::getenv("ZM_DEV_SWTAG");
  if (v == nullptr || ++s_frames != 30) {
    return;
  }
  unsigned prof = 0, prm = 0;
  cXyz pos, scale(1.0f, 1.0f, 1.0f);
  // <cstdio> comes from mod.hpp: adding it to the top block reorders the
  // object's linker directives.
  // NOLINTNEXTLINE(build/include_what_you_use)
  if (std::sscanf(v, "%x,%x,%f,%f,%f,%f", &prof, &prm, &pos.x, &pos.y, &pos.z,
                  &scale.x) < 5) {
    return;
  }
  scale.y = scale.z = scale.x;
  csXyz ang(0, 0, 0);
  const fpc_ProcID id =
      fopAcM_create(static_cast<s16>(prof), prm, &pos, fopAcM_GetRoomNo(alink),
                    &ang, &scale, -1);
  ::zm::dev(
      "lab: switch area {:#x} param {:#010x} at ({:.0f}, {:.0f}, {:.0f}) scale {:.1f} (proc id {})",
      prof, prm, pos.x, pos.y, pos.z, scale.x, static_cast<int>(id));
}

// dev: ZM_DEV_NOMIST=1 - no Palace of Twilight dark mist (d_a_kytag12: its
// touch turns Link into the wolf, which ends a ball switch test as soon as the
// carried ball's light is set down); =2 also no Midna hints (Tag_Mhint: their
// talk puts down what he carries)
int dev_delete_mist(void* a, void* hints) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(a);
  if (fopAcM_GetName(ac) == fpcNm_KYTAG12_e ||
      (hints != nullptr && fopAcM_GetName(ac) == fpcNm_Tag_Mhint_e)) {
    fopAcM_delete(ac);
    ::zm::dev("lab: {} removed", fopAcM_getProcNameString(ac));
  }
  return 0;
}

// ZM_DEV_NOMIST (above), on his 20th frame.
void dev_no_mist() {
  static const int kDevNoMistOn = [] {
    const char* v = std::getenv("ZM_DEV_NOMIST");
    return v ? std::atoi(v) : 0;
  }();
  static int s_frames = 0;
  static int s_hints = 0;
  if (kDevNoMistOn > 0 && ++s_frames == 20) {
    fopAcIt_Executor(dev_delete_mist, kDevNoMistOn >= 2 ? &s_hints : nullptr);
  }
}

// dev: ZM_DEV_SWBALL=1 traces the balls, the ball switches' switch bits and TP
// Link's grab, on changes
struct DevTrace {
  std::string full, key;  // key: without positions (logged when it changes)
};

// Appends one ball's or ball switch's state to the DevTrace in `out`.
int dev_trace_one(void* a, void* out) {
  fopAc_ac_c* ac = static_cast<fopAc_ac_c*>(a);
  DevTrace& t = *static_cast<DevTrace*>(out);
  std::string& s = t.full;
  const s16 name = fopAcM_GetName(ac);
  if (name == fpcNm_Obj_Carry_e) {
    daObjCarry_c* c = static_cast<daObjCarry_c*>(ac);
    const int type = c->getType();
    if (type != daObjCarry_c::TYPE_BALL_S &&
        type != daObjCarry_c::TYPE_BALL_S_2 &&
        type != daObjCarry_c::TYPE_LV8_BALL) {
      return 0;
    }
    s += fmt::format(" ball{}#{} ({:.0f},{:.0f},{:.0f}){}", type,
                     static_cast<int>(fopAcM_GetID(ac)), ac->current.pos.x,
                     ac->current.pos.y, ac->current.pos.z,
                     fopAcM_checkCarryNow(ac) ? " carried" : "");
    t.key += fmt::format(" {}{}", static_cast<int>(fopAcM_GetID(ac)),
                         fopAcM_checkCarryNow(ac) ? "c" : "");
  } else if (name == fpcNm_Obj_SwBallA_e || name == fpcNm_Obj_SwBallB_e ||
             name == fpcNm_SwBall_e || name == fpcNm_SwLBall_e ||
             name == fpcNm_Obj_SwBallC_e) {
    const int bit = (fopAcM_GetParam(ac) >> 16) & 0xFF;
    s += fmt::format(" {}@({:.0f},{:.0f}) sw{:#x}={}",
                     fopAcM_getProcNameString(ac), ac->current.pos.x,
                     ac->current.pos.z, bit,
                     bit != 0xFF && fopAcM_isSwitch(ac, bit) ? 1 : 0);
    t.key += bit != 0xFF && fopAcM_isSwitch(ac, bit) ? "1" : "0";
  }
  return 0;
}

// Logs the ZM_DEV_SWBALL line (at most 600 lines a session).
void dev_trace(daAlink_c* alink) {
  static const bool kDevSwBallOn = [] {
    const char* v = std::getenv("ZM_DEV_SWBALL");
    return v && *v == '1';
  }();
  if (!kDevSwBallOn) {
    return;
  }
  DevTrace t;
  fopAcIt_Executor(dev_trace_one, &t);
  t.full +=
      fmt::format(" | grab id {}", static_cast<int>(alink->getGrabActorID()));
  t.key += fmt::format("|{}", static_cast<int>(alink->getGrabActorID()));
  static std::string s_last;
  static int s_frames = 0;
  // on changes, and once a second
  if (t.key != s_last || ++s_frames % 60 == 0) {
    s_last = t.key;
    static int s_lines = 0;
    if (s_lines++ < 600) {
      ::zm::dev("swball:{}", t.full);
    }
  }
}
}  // namespace

// Ball switches' balls: WW Link may lift these (ww_grab.inc zm_ww_liftable)
bool tp_switch_ball(fopAc_ac_c* actor) {
  if (!tp_carry_object(actor)) {
    return false;
  }
  const int type = (static_cast<daObjCarry_c*>(actor))->getType();
  return type == daObjCarry_c::TYPE_BALL_S ||
         type == daObjCarry_c::TYPE_BALL_S_2 ||
         type == daObjCarry_c::TYPE_LV8_BALL;
}

// TP Link walks slowly with it (daAlink_c::checkGrabSlowMoveActor: HEAVY, big
// pots, barrels)
bool tp_carry_slow(fopAc_ac_c* actor) {
  if (actor == nullptr) {
    return false;
  }
  if (fopAcM_CheckCarryType(actor, fopAcM_CARRY_HEAVY)) {
    return true;
  }
  if (!tp_carry_object(actor)) {
    return false;
  }
  const int type = (static_cast<daObjCarry_c*>(actor))->getType();
  return type == daObjCarry_c::TYPE_OOTSUBO ||
         type == daObjCarry_c::TYPE_AOTSUBO || type == daObjCarry_c::TYPE_TARU;
}

// One of Link's own TP bombs (TP checkNextActionGrab: its item button throws or
// places it too)
bool tp_bomb_player_made(fopAc_ac_c* actor) {
  return actor != nullptr && fopAcM_GetName(actor) == fpcNm_NBOMB_e &&
         static_cast<daNbomb_c*>(actor)->checkPlayerMake();
}

// Start of his frame, before the mirror: an actor TP Link holds that WW Link
// didn't give him (TP kept it through an event, or TP's scene start put it in
// his hands): WW Link takes it.
fopAc_ac_c* tp_grab_take_back(fopAc_ac_c* ww_held) {
  daAlink_c* alink = daAlink_getAlinkActorClass();
  if (alink == nullptr || ww_held != nullptr) {
    return nullptr;
  }
  fopAc_ac_c* held = alink->mGrabItemAcKeep.getActor();
  if (!tp_grab_shared(held) || fopAcM_GetID(held) == s_mirrored ||
      !fopAcM_checkCarryNow(held)) {
    return nullptr;
  }
  s_mirrored = fpcM_ERROR_PROCESS_ID_e;  // (the mirror sets it again for him)
  ::zm::dev("grab: WW Link takes {} (profile {:#x} type {}) from TP Link",
            static_cast<int>(fopAcM_GetID(held)),
            static_cast<int>(fopAcM_GetName(held)), tp_held_type(held));
  return held;
}

// Each of his frames: TP Link's grab holds what he holds (TP carry objects),
// with TP's carry upper body (TP's execute frees a held actor without it:
// daAlink_c::checkGrabAnime).
void tp_grab_mirror(fopAc_ac_c* ww_held) {
  daAlink_c* alink = daAlink_getAlinkActorClass();
  if (alink == nullptr) {
    return;
  }
  dev_spawn_sols(alink);
  dev_no_mist();
  dev_spawn_tag(alink);
  dev_door_sw(alink);
  const fpc_ProcID id =
      tp_grab_shared(ww_held) ? fopAcM_GetID(ww_held) : fpcM_ERROR_PROCESS_ID_e;
  if (id != s_mirrored) {
    if (id != fpcM_ERROR_PROCESS_ID_e) {
      alink->mGrabItemAcKeep.setData(ww_held);
      alink->field_0x33e4 = 38.0f;  // TP's put reach (setForceGrab)
      alink->setGrabUpperAnime(0.0f);
    } else if (alink->mGrabItemAcKeep.getID() == s_mirrored) {
      alink->mGrabItemAcKeep.clearData();
      alink->resetUpperAnime(daAlink_c::UPPER_2, 0.0f);
    }
    s_mirrored = id;
  }
  dev_trace(alink);
}

// TP's ball switches turn Link to their pedestal when he puts their ball down
// near them (setForcePutPos: daAlink_c::procGrabPutInit faces mForcePutPos when
// the switch asked since TP Link's last execute). TP clears that request at the
// end of each of his executes, which don't run for WW Link: read and cleared
// here at the start of each of his frames. Returns true with the pedestal's
// position when asked.
bool tp_force_put_pos(cXyz* pos) {
  daAlink_c* alink = daAlink_getAlinkActorClass();
  if (alink == nullptr ||
      !alink->checkEndResetFlg1(daPy_py_c::ERFLG1_UNK_2000)) {
    return false;
  }
  alink->mEndResetFlg1 &= ~static_cast<u32>(daPy_py_c::ERFLG1_UNK_2000);
  *pos = alink->mForcePutPos;
  return true;
}

// TP takes Link over (ww_grab.inc zm_grab_release) while he holds a TP carry
// object: TP Link's grab (mirrored) keeps it - true = WW Link just lets go of
// his hold, the actor stays carried.
bool tp_grab_handover(fopAc_ac_c* ww_held) {
  daAlink_c* alink = daAlink_getAlinkActorClass();
  if (alink == nullptr || !tp_grab_shared(ww_held) ||
      alink->mGrabItemAcKeep.getActor() != ww_held) {
    return false;
  }
  s_mirrored = fpcM_ERROR_PROCESS_ID_e;  // TP Link's own now
  ::zm::dev(
      "grab: TP Link keeps {} (profile {:#x} type {}) through the handoff",
      static_cast<int>(fopAcM_GetID(ww_held)),
      static_cast<int>(fopAcM_GetName(ww_held)), tp_held_type(ww_held));
  return true;
}

}  // namespace zm

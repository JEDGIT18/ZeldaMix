// What TP Link lifts, lifted by WW Link (grab_and_lift.inc: TP's lift rule,
// carry classes, controls and throw; WW's lift, carry and throw poses). Here:
// after each of his frames TP Link's grab reset flags (TP's objects read them:
// Obj_Carry's model and shadow, Dominion statues, signs, the cannon, the shop),
// and lab tools.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "mod.h"  // before the game headers (fmt)
#include "ww_link/player_unit/engine/tp_engine_headers.h"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_e_db.h"
#include "d/actor/d_a_obj_carry.h"
#include "d/d_cc_uty.h"
#include "d/actor/d_a_obj_Y_taihou.h"
#include "d/d_meter2_info.h"
#include "d/d_attention.h"
#include "d/d_com_inf_game.h"
#include "f_op/f_op_actor_mng.h"

DEFINE_HOOK_SYMBOL("src/d/actor/d_a_obj_carry.cpp#daObjCarry_Execute",
                   int(daObjCarry_c*), CarryExecute);
#include "tp_player_hooks.h"
#include "ww_link/player_unit.h"
#include "ww_link/tp_side_modules.h"

namespace ww {
class daPy_lk_c;
}  // namespace ww

namespace zm {

namespace {
// A TP carry object WW Link holds: its collider where TP Link holds it
// (grab_and_lift.inc ZmCarryTpHold - a Deku Baba's bite hit his lower pot
// instead of him: no catch). After its execute set the collider
// (d_a_obj_carry.cpp execute: mCyl.SetC(current.pos), dComIfG_Ccsp()->Set) and
// before TP's collision pass runs over it. (lab: ZM_DEV_CARRYCC=0 leaves it at
// his hands - the old behaviour, for before / after runs)
void OnCarryExecute(ModContext*, void* args, void* retval, void*) {
  daObjCarry_c* c = mods::arg<daObjCarry_c*>(args, 0);
  const int r = CarryExecute::g_orig(c);
  static const bool kDevCarryCcOn = [] {
    const char* v = std::getenv("ZM_DEV_CARRYCC");
    return v != nullptr && *v == '0';
  }();
  cXyz at;
  if (!kDevCarryCcOn && WwLinkActive() &&
      c->mMode == daObjCarry_c::MODE_CARRY &&
      ww::ZmCarryTpHold(WwBody(), c, &at)) {
    c->mCyl.SetC(at);
  }
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}
}  // namespace

ModResult InstallLiftHooks(ModError* error) {
  (void)error;
  if (mods::hook::replace<CarryExecute>(OnCarryExecute) != MOD_OK) {
    mods::log::warn("lift: no daObjCarry_Execute hook");
  }
  return MOD_OK;
}

// After each of Link's frames (tp_player_hooks.cc): his grab moments as TP
// Link's reset flags
void WwLiftFrame(daAlink_c* a) {
  if (WwLinkActive() && WwBody() != nullptr) {
    ww::ZmGrabAfter(a, WwBody());
  }
  // dev (ZM_DEV_CARRY labs, TP Link and WW Link alike): where a thrown load
  // flies, lands and breaks - TP Link's grab (his mirrored) lets go with TP's
  // GRAB_THROW flag; its place every 3 frames for 3 s, and where it went
  static const bool kDevCarryOn = std::getenv("ZM_DEV_CARRY") != nullptr;
  if (!kDevCarryOn || a == nullptr) {
    return;
  }
  static fpc_ProcID s_held = fpcM_ERROR_PROCESS_ID_e,
                    s_thrown = fpcM_ERROR_PROCESS_ID_e;
  static int s_frames = 0;
  static cXyz s_last;
  // (ZM_DEV_CARRYPOS: Link's place and TP move five times a second - TP Link's
  // own, or WW Link's copied onto him: the same line for both, to compare a
  // jump or a glide)
  static const bool kDevCarryPosOn = std::getenv("ZM_DEV_CARRYPOS") != nullptr;
  if (kDevCarryPosOn) {
    static int s_pos_t = 0;
    if ((s_pos_t++ % 6) == 0) {
      ::zm::Dev(
          "carry: Link at ({:.0f}, {:.0f}, {:.0f}) TP proc {:#x} holds {}",
          a->current.pos.x, a->current.pos.y, a->current.pos.z,
          static_cast<int>(a->mProcID),
          a->getGrabActorID() != fpcM_ERROR_PROCESS_ID_e ? 1 : 0);
    }
  }
  // (TP's camera through a throw: its mode and letterbox, on a change)
  if (dCamera_c* cam = dCam_getBody()) {
    static int s_mode = -1;
    static f32 s_trim = -1.0f;
    const int mode = static_cast<int>(cam->Mode());
    const f32 trim = static_cast<f32>(cam->mTrimSize);
    if (mode != s_mode || trim != s_trim) {
      dAttention_c* attn = dComIfGp_getAttention();
      ::zm::Dev(
          "carry: camera mode {} -> {} trim {} type {} lock {} truth {} status0 {:#x} status1 {:#x} TP proc {:#x} throw flag {}",
          s_mode, mode, trim, static_cast<int>(cam->mCurType),
          attn != nullptr && attn->Lockon() ? 1 : 0,
          attn != nullptr && attn->LockonTruth() ? 1 : 0,
          static_cast<u32>(::dComIfGp_checkPlayerStatus0(0, 0xFFFFFFFF)),
          static_cast<u32>(::dComIfGp_checkPlayerStatus1(0, 0xFFFFFFFF)),
          static_cast<int>(a->mProcID), a->checkGrabThrow() ? 1 : 0);
      ::zm::Dev(
          "carry: camera forced {} lock id {} fast {} target {} flg3 {:#x} ironball {}",
          cam->mForcedMode, static_cast<int>(cam->mLockOnActorID),
          static_cast<int>(cam->mFastShotState),
          cam->mpLockonTarget != nullptr
              ? static_cast<int>(fopAcM_GetName(cam->mpLockonTarget))
              : -1,
          static_cast<u32>(a->mNoResetFlg3),
          a->checkIronBallThrowMode() ? 1 : 0);
      s_mode = mode;
      s_trim = trim;
    }
  }
  if (a->checkResetFlg0(daPy_py_c::RFLG0_GRAB_THROW) &&
      s_held != fpcM_ERROR_PROCESS_ID_e) {
    s_thrown = s_held;
    s_frames = 0;
    ::zm::Dev("carry: thrown {} by {} Link at ({:.0f}, {:.0f}, {:.0f})",
              static_cast<int>(s_thrown), WwLinkActive() ? "WW" : "TP",
              a->current.pos.x, a->current.pos.y, a->current.pos.z);
  }
  // (an Obj_Carry he holds or held: its tilt - TP's quaternion - and TP Link's
  // base anim rate, every 10 frames)
  static fpc_ProcID s_watch = fpcM_ERROR_PROCESS_ID_e;
  static int s_watch_frames = 0;
  if (a->mGrabItemAcKeep.getID() != fpcM_ERROR_PROCESS_ID_e) {
    s_watch = a->mGrabItemAcKeep.getID();
  }
  if (s_watch != fpcM_ERROR_PROCESS_ID_e && ++s_watch_frames % 10 == 0) {
    fopAc_ac_c* w = fopAcM_SearchByID(s_watch);
    if (w != nullptr && fopAcM_GetName(w) == fpcNm_Obj_Carry_e) {
      const Quaternion& q = (static_cast<daObjCarry_c*>(w))->field_0xd3c;
      const cXyz d = w->current.pos - a->current.pos;
      const dCcD_Cyl& cyl = (static_cast<daObjCarry_c*>(w))->mCyl;
      ::zm::Dev(
          "carry: watch {} carried {} quat ({:.2f}, {:.2f}, {:.2f}, {:.2f}) angle ({:#x}, {:#x}) TP rate {:.2f} | at {:.0f} up {:.0f} "
          "out, cyl r {:.0f} h {:.0f}",
          static_cast<int>(s_watch),
          static_cast<int>(fopAcM_checkCarryNow(w) != 0), q.x, q.y, q.z, q.w,
          static_cast<int>(static_cast<u16>(w->shape_angle.x)),
          static_cast<int>(static_cast<u16>(w->shape_angle.z)),
          a->getBaseAnimeFrameRate(), d.y, d.absXZ(), cyl.GetR(), cyl.GetH());
      // (TP Link's body: his 3 TG cylinders, from his feet)
      if (!WwLinkActive() && fopAcM_checkCarryNow(w)) {
        for (int i = 0; i < 3; ++i) {
          const cXyz c = a->mTgCyls[i].GetC() - a->current.pos;
          const f32 ahead =
              c.x * cM_ssin(a->shape_angle.y) + c.z * cM_scos(a->shape_angle.y);
          ::zm::Dev(
              "carry: TP Link body cyl {} from {:.0f} to {:.0f} up, {:.0f} ahead, r {:.0f}",
              i, c.y, c.y + a->mTgCyls[i].GetH(), ahead, a->mTgCyls[i].GetR());
        }
      }
    }
  }
  // (a Deku Baba's bite: what its jaw sphere hit, and where, from Link's feet -
  // d_a_e_db.cpp:650 catches only when that is Link)
  fopAcM_Search(
      [](void* p, void* l) -> void* {
        fopAc_ac_c* e = reinterpret_cast<fopAc_ac_c*>(p);
        if (fopAcM_GetName(e) != fpcNm_E_DB_e) {
          return nullptr;
        }
        dCcD_Sph& s = (reinterpret_cast<e_db_class*>(e))->atSph;
        if (!s.ChkAtHit() || s.GetAtHitObj() == nullptr) {
          return nullptr;
        }
        fopAc_ac_c* hit = dCc_GetAc(s.GetAtHitObj()->GetAc());
        const cXyz d =
            s.GetC() - (reinterpret_cast<fopAc_ac_c*>(l))->current.pos;
        ::zm::Dev(
            "carry: Deku Baba {} bite hit {} ({}) | sphere {:.0f} up {:.0f} out r {:.0f}",
            static_cast<int>(fopAcM_GetID(e)),
            hit ? fopAcM_getProcNameString(hit) : "-",
            hit == l ? "Link" : "not Link", d.y, d.absXZ(), s.GetR());
        return nullptr;
      },
      a);
  s_held = a->mGrabItemAcKeep.getID();
  if (s_thrown == fpcM_ERROR_PROCESS_ID_e) {
    return;
  }
  fopAc_ac_c* t = fopAcM_SearchByID(s_thrown);
  if (t == nullptr) {
    ::zm::Dev(
        "carry: thrown load gone (broke) at ({:.0f}, {:.0f}, {:.0f}) frame {}",
        s_last.x, s_last.y, s_last.z, s_frames);
    s_thrown = fpcM_ERROR_PROCESS_ID_e;
    return;
  }
  s_last = t->current.pos;
  if (s_frames % 3 == 0) {
    ::zm::Dev(
        "carry: thrown load frame {} at ({:.0f}, {:.0f}, {:.0f}) speed {:.1f}/{:.1f}",
        s_frames, t->current.pos.x, t->current.pos.y, t->current.pos.z,
        t->speedF, t->speed.y);
  }
  if (++s_frames > 90) {
    s_thrown = fpcM_ERROR_PROCESS_ID_e;
  }
}

// dev (ZM_DEV_ACTORS): a TP carry object's type (Obj_Carry reads it from
// home.angle.z at its start, then clears it)
int TpCarryType(fopAc_ac_c* actor) {
  return actor != nullptr && fopAcM_GetName(actor) == fpcNm_Obj_Carry_e
             ? (static_cast<daObjCarry_c*>(actor))->getType()
             : -1;
}

// lab (ZM_DEV_CARRY): the Snowpeak cannons' state (ball loaded, bomb started,
// event command) when it changes
static void* DevCannonWatch(void* a, void*) {
  if (fopAcM_GetName(reinterpret_cast<fopAc_ac_c*>(a)) != fpcNm_Obj_Ytaihou_e) {
    return nullptr;
  }
  daObjYtaihou_c* c = reinterpret_cast<daObjYtaihou_c*>(a);
  static u32 s_last[8] = {};
  static fpc_ProcID s_ids[8] = {};
  const u32 key = static_cast<u32>(c->mIronBallId != -1) |
                  (static_cast<u32>(static_cast<u16>(c->mStartBomb)) << 1) |
                  (static_cast<u32>(c->eventInfo.mCommand) << 17);
  for (int i = 0; i < 8; ++i) {
    if (s_ids[i] != fopAcM_GetID(c) && s_ids[i] != 0) {
      continue;
    }
    s_ids[i] = fopAcM_GetID(c);
    if (s_last[i] != key) {
      s_last[i] = key;
      ::zm::Dev("cannon {}: ball {} start {} event cmd {}",
                static_cast<int>(fopAcM_GetID(c)), c->mIronBallId != -1 ? 1 : 0,
                static_cast<int>(c->mStartBomb),
                static_cast<int>(c->eventInfo.mCommand));
    }
    break;
  }
  return nullptr;
}

// lab: ZM_DEV_UNSWORD=N - N frames after his start TP takes the sword away the
// way Talo's day-3 event does (d_a_npc_taro.cpp evtCutProc case 11:
// dMeter2Info_setSword(0xff, 0)), to see WW Link's sword state after it
static void DevUnsword(daAlink_c* link) {
  static const char* s_v = std::getenv("ZM_DEV_UNSWORD");
  if (s_v == nullptr || link == nullptr) {
    return;
  }
  static int s_frames = 0;
  if (++s_frames != std::atoi(s_v)) {
    return;
  }
  ::dMeter2Info_setSword(0xff, 0);
  ::zm::Dev(
      "lab: sword taken (dMeter2Info_setSword 0xff) - equip sword now {:#x}",
      static_cast<int>(::dComIfGs_getSelectEquipSword()));
}

// lab: ZM_DEV_DOTRACE=1 - the A button's status and TP's lock state whenever
// they change (TP Link and WW Link)
static void DevDoTrace(daAlink_c* link) {
  static const bool kDevDoTraceOn = std::getenv("ZM_DEV_DOTRACE") != nullptr;
  if (!kDevDoTraceOn || link == nullptr) {
    return;
  }
  dAttention_c* att = dComIfGp_getAttention();
  const int st = static_cast<int>(dComIfGp_getDoStatus());
  const int lock =
      att ? (att->LockonTruth() ? 2 : 0) | (att->Lockon() ? 1 : 0) : -1;
  fopAc_ac_c* tgt = att ? att->LockonTarget(0) : nullptr;
  const int key = st | (lock << 8) | ((tgt ? 1 : 0) << 12);
  static int s_last = -1;
  if (key == s_last) {
    return;
  }
  s_last = key;
  ::zm::Dev("do: A status {:#x} lock {} target {} equip {:#x}", st, lock,
            tgt ? fopAcM_getProcNameString(tgt) : "-",
            static_cast<int>(link->mEquipItem));
}

// lab: ZM_DEV_POS2=x,y,z,yawDeg@frame for TP's own Link (ZM_DEV_TPLINK=1; WW
// Link's: body.inc)
static void DevPos2Tp(daAlink_c* link) {
  static const char* s_v = std::getenv("ZM_DEV_POS2");
  static const bool kDevTpLinkOn = std::getenv("ZM_DEV_TPLINK") != nullptr;
  if (s_v == nullptr || !kDevTpLinkOn || link == nullptr ||
      std::strchr(s_v, '@') == nullptr) {
    return;
  }
  static int s_frames = 0;
  if (++s_frames != std::atoi(std::strchr(s_v, '@') + 1)) {
    return;
  }
  cXyz p;
  f32 yaw = -1.0f;
  if (std::sscanf(s_v, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) < 3) {
    return;
  }
  link->current.pos = link->old.pos = p;
  if (yaw >= 0.0f) {
    link->shape_angle.y = link->current.angle.y =
        static_cast<s16>(yaw * 182.044f);
  }
  ::zm::Dev("lab: TP Link moved (POS2) to ({:.0f}, {:.0f}, {:.0f})", p.x, p.y,
            p.z);
}

// lab: ZM_DEV_TRACEACTOR=profileHex - that actor's position (and Link's) once a
// second
static void DevTraceActor(daAlink_c* link) {
  static const char* s_v = std::getenv("ZM_DEV_TRACEACTOR");
  if (s_v == nullptr || link == nullptr) {
    return;
  }
  static int s_frames = 0;
  if (++s_frames % 30 != 0) {
    return;
  }
  static s16 s_prof = static_cast<s16>(std::strtol(s_v, nullptr, 16));
  fopAc_ac_c* a = static_cast<fopAc_ac_c*>(fopAcM_Search(
      [](void* p, void*) -> void* {
        return fopAcM_GetName(reinterpret_cast<fopAc_ac_c*>(p)) == s_prof
                   ? p
                   : nullptr;
      },
      nullptr));
  if (a == nullptr) {
    return;
  }
  ::zm::Dev(
      "trace actor {:#x}: ({:.0f}, {:.0f}, {:.0f}) | Link ({:.0f}, {:.0f}, {:.0f}) dist {:.0f}",
      static_cast<int>(s_prof), a->current.pos.x, a->current.pos.y,
      a->current.pos.z, link->current.pos.x, link->current.pos.y,
      link->current.pos.z, (a->current.pos - link->current.pos).absXZ());
}

// lab: ZM_DEV_PROCPOS=1 - TP Link's proc changes with his position and speed
// (slide distances for TP references)
static void DevProcPos(daAlink_c* link) {
  static const bool kDevProcPosOn = std::getenv("ZM_DEV_PROCPOS") != nullptr;
  if (!kDevProcPosOn || link == nullptr) {
    return;
  }
  static int s_last = -1;
  if (link->mProcID == s_last) {
    return;
  }
  s_last = link->mProcID;
  ::zm::Dev("procpos: TP proc {:#x} at ({:.0f}, {:.0f}, {:.0f}) speed {:.1f}",
            static_cast<int>(link->mProcID), link->current.pos.x,
            link->current.pos.y, link->current.pos.z, link->mNormalSpeed);
}

// dev: ZM_DEV_CARRY=kind[@frame][,kind...][:dist] - TP objects Link can lift,
// made in front of him once per stage, 100 frames (or `frame`) after his start
// (after ZM_DEV_POS), for TP Link and WW Link alike (lab: TP vs WW). The first
// one stands `dist` (80) ahead, A lifts it; the others in an arc further out.
// Kinds: Obj_Carry types (tsubo, ootsubo, kibako, ironball, taru, dokuro,
// bokkuri, tsubo2, aotsubo, tsubos, tsubob; type << 1 in home.angle.z), stone /
// bigstone (Obj_Stone small / big), bombf (a Bomb Flower), cstatue (a small
// Dominion statue), boko (a Bokoblin: tsubo,boko@250 = hit while carrying),
// dekubaba (a Deku Baba), kago (Uli's cradle).
// Also lizalfos and hebibaba (kKinds below). Runs from the daAlink_c execute
// hook (tp_player_hooks.cc), and runs the other lab tools above first.
void DevCarrySpawn(daAlink_c* link) {
  DevUnsword(link);
  DevProcPos(link);
  DevTraceActor(link);
  DevPos2Tp(link);
  DevDoTrace(link);
  static const char* s_v = std::getenv("ZM_DEV_CARRY");
  if (s_v == nullptr || link == nullptr) {
    return;
  }
  fopAcM_Search(DevCannonWatch, nullptr);
  // (each stage: a new TP Link)
  static fpc_ProcID s_link = fpcM_ERROR_PROCESS_ID_e;
  static int s_frames = 0;
  if (s_link != fopAcM_GetID(link)) {
    s_frames = 0;
  }
  s_link = fopAcM_GetID(link);
  if (++s_frames > 600) {
    return;
  }
  struct Kind {
    const char* name;
    s16 proc;
    u32 param;
    s16 angle_z;
  };
  static const Kind kKinds[] = {
      {"tsubo", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_TSUBO << 1},
      {"ootsubo", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_OOTSUBO << 1},
      {"kibako", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_KIBAKO << 1},
      {"ironball", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_IRON_BALL << 1},
      {"taru", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_TARU << 1},
      {"dokuro", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_DOKURO << 1},
      {"bokkuri", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_BOKKURI << 1},
      {"tsubo2", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_TSUBO_2 << 1},
      {"aotsubo", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_AOTSUBO << 1},
      {"tsubos", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_TSUBO_S << 1},
      {"tsubob", fpcNm_Obj_Carry_e, 0, daObjCarry_c::TYPE_TSUBO_B << 1},
      {"stone", fpcNm_Obj_Stone_e, 0xFFFFFF00, 0},
      {"bigstone", fpcNm_Obj_Stone_e, 0xFFFFFF01, 0},
      {"bombf", fpcNm_Obj_Bombf_e, 0x00000000, 0},
      // (the Temple of Time's small statues)
      {"cstatue", fpcNm_CSTATUE_e, 0xFFFFF1FF, 0},
      // a Bokoblin that attacks (hit while carrying: boko@250)
      {"boko", fpcNm_E_OC_e, 0xFFFF00FF, 0},
      // a Deku Baba (Forest Temple room 10's param): knock-back tests
      {"dekubaba", fpcNm_E_DB_e, 0xD4F1FFFF, 0},
      // Uli's cradle (type 0 = the liftable story one; argument 0)
      {"kago", fpcNm_OBJ_KAGO_e, 0x00000000, 0},
      // a Lizalfos (guard-slip tests: large blows)
      {"lizalfos", fpcNm_E_DD_e, 0xFFFFFFFF, 0},
      // a Baba Serpent (catch tests, like the Deku Baba's)
      {"hebibaba", fpcNm_E_HB_e, 0xFFFFFFFF, 0},
      // a cucco (colour 0) and a golden one (colour 3: no slow glide in TP)
      {"ni", fpcNm_NI_e, 0x00000000, 0},
      {"goldni", fpcNm_NI_e, 0x00000300, 0},
  };
  f32 dist = 80.0f;
  if (const char* c = std::strchr(s_v, ':')) {
    dist = static_cast<f32>(std::atof(c + 1));
  }
  int i = 0;
  for (const char* p = s_v; *p != '\0' && *p != ':'; ++i) {
    const char* end = p + std::strcspn(p, ",:");
    // kind@frame: made that many frames after his start (default 100)
    const char* at = std::find(p, end, '@');
    const int when = at != end ? std::atoi(at + 1) : 100;
    for (const Kind& k : kKinds) {
      if (when != s_frames) {
        break;
      }
      if (std::strlen(k.name) != static_cast<size_t>(at - p) ||
          std::strncmp(k.name, p, at - p) != 0) {
        continue;
      }
      const f32 d = i == 0 ? dist : 260.0f;
      const s16 yaw = static_cast<s16>(
          link->shape_angle.y +
          (i == 0 ? 0 : ((i + 1) / 2) * ((i & 1) ? 0x1400 : -0x1400)));
      cXyz pos(link->current.pos.x + d * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + d * cM_scos(yaw));
      csXyz ang(0, static_cast<s16>(yaw + 0x8000), k.angle_z);
      // (Obj_Kago reads its type from the argument too)
      const int arg = k.proc == fpcNm_OBJ_KAGO_e ? 0 : -1;
      const fpc_ProcID id = fopAcM_create(
          k.proc, k.param, &pos, fopAcM_GetRoomNo(link), &ang, nullptr, arg);
      ::zm::Dev(
          "lab: carry {} spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          k.name, static_cast<int>(id), pos.x, pos.y, pos.z);
    }
    p = *end == ',' ? end + 1 : end;
  }
}
}  // namespace zm

// WW Link's boomerang as TP's real Gale Boomerang process (sheets/items.json
// "boomerang"). When his code takes the boomerang out, TP's daBoomerang_c is
// created through TP as TP Link does (daAlink_c::setItemActor), so it has a
// process id and the name TP's enemies, objects and collision look for
// (cc_at_check: boomerang hits are not Link's hits, so no hit stop). While WW
// Link is active its execute and draw run WW's boomerang
// (ww/compat/ww_actors.inc), whose colliders this process owns; TP's own
// boomerang code doesn't run on it.

#include <algorithm>

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_boomerang.h"

#include "d/d_cc_uty.h"

DEFINE_HOOK(&cc_at_check, CcAtCheck);

// The process methods (static, called through TP's method table: the members
// may be inlined into them)
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_boomerang.cpp#daBoomerang_Execute",
                   int(daBoomerang_c*), BoomerangExecute);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_boomerang.cpp#daBoomerang_Draw",
                   int(daBoomerang_c*), BoomerangDraw);
DEFINE_HOOK(&daBoomerang_c::setEffect, BoomerangSetEffect);

namespace ww {
// ww_actors.inc: false = not his boomerang
bool zm_shell_execute(fopAc_ac_c* shell);
bool zm_shell_draw(fopAc_ac_c* shell);
// ww_horse.inc: TP Link's own on Epona, drawn as his WW one
J3DModel* zm_horse_shot_hide(fopAc_ac_c* tp, cXyz* keep_scale);
// ww_horse.inc: TP Link on Epona throwing TP's boomerang, he drawn
bool zm_horse_shot_mode();
// ww_horse.inc: his WW boomerang's flight pose and trail
void zm_horse_boom_execute(fopAc_ac_c* tp);
// ww_horse.inc: TP's boomerang thrown from Epona (its whole flight)
bool zm_horse_boom_ours(fopAc_ac_c* tp);
// ww_actors.inc
void zm_boomerang_wind_touch(fopAc_ac_c* shell, fopAc_ac_c* touched);
// ww_actors.inc
bool zm_boomerang_wind_damage(fopAc_ac_c* shell, fopAc_ac_c* enemy, u8* atp);
fopAc_ac_c* zm_boomerang_shell();  // ww_actors.inc
// ww_actors.inc: the item's hit_damage_scale; < 0 when `shell` is not his
f32 zm_shell_damage_scale(fopAc_ac_c* shell);
}  // namespace ww

namespace zm {
void ww_boomerang_hit_mark(fopAc_ac_c* enemy, const cXyz& from);  // ww_body.inc

// Creates TP's Gale Boomerang process at `pos` in room `room_no` (param 0:
// held); returns it, or null.
fopAc_ac_c* tp_boomerang_create(const cXyz* pos, int room_no) {
  return fopAcM_fastCreate(fpcNm_BOOMERANG_e, 0, pos, room_no, nullptr, nullptr,
                           -1, nullptr, nullptr);
}

// Each frame after his boomerang ran: what TP reads of a Gale Boomerang follows
// WW's. Returns true when TP asked for it to go (onForceDelete: sumo, events).
bool tp_boomerang_sync(fopAc_ac_c* shell, u32 mode, bool returning) {
  daBoomerang_c* b = static_cast<daBoomerang_c*>(shell);
  fopAcM_SetParam(b, mode);  // 0 held, 1 thrown: the same in both games
  if (returning) {
    b->onStateFlg0(daBoomerang_c::FLG0_1);
  } else {
    b->offStateFlg0(daBoomerang_c::FLG0_1);
  }
  b->attention_info.position = b->current.pos;
  b->eyePos = b->current.pos;
  // TP Link keeps the thrown boomerang in mThrowBoomerangAcKeep
  // (procBoomerangThrow); TP's actors find it there
  // (daPy_py_c::getThrowBoomerangActor)
  if (daAlink_c* link = daAlink_getAlinkActorClass()) {
    daPy_actorKeep_c* keep = link->getThrowBoomerangAcKeep();
    if (mode == 1) {
      if (keep->getActor() != shell) {
        keep->setData(shell);
      }
    } else if (keep->getActor() == shell) {
      keep->clearData();
    }
  }
  return b->checkForceDelete();
}

// TP's gale on his boomerang (user choice: WW's boomerang plus TP's gale for
// TP's puzzles, with TP's whirlwind visuals). While it flies, TP's own gale
// code runs on TP's actor at WW's boomerang's position, as
// daBoomerang_c::procMove/execute do: whirlwind model, tornado and ground
// effects, the tornado sound and TP's wind collider (windmills, pinwheels,
// carrying items and small enemies). WW's code keeps the flight.
namespace {
// The wind cylinder's hit callback: TP's own (daBoomerang_moveLineCallback:
// drops a touched actor from TP's lock list), then the same for WW's lock list
// (ww_actors.inc zm_boomerang_wind_touch).
void wind_hit_callback(fopAc_ac_c* shell, dCcD_GObjInf*, fopAc_ac_c* touched,
                       dCcD_GObjInf*) {
  static_cast<daBoomerang_c*>(shell)->moveLineCallback(touched);
  ww::zm_boomerang_wind_touch(shell, touched);
}
}  // namespace

// Something rides the gale (TP's riders call onWindCatch on Link's thrown
// boomerang every frame: daPy_boomerangMove_c::posMove); TP never clears the
// flag, so it is cleared at each throw.
bool tp_boomerang_carrying(fopAc_ac_c* shell) {
  return static_cast<daBoomerang_c*>(shell)->checkStateFlg0(
             daBoomerang_c::WIND_CATCH) != 0;
}
void tp_boomerang_carry_reset(fopAc_ac_c* shell) {
  static_cast<daBoomerang_c*>(shell)->offStateFlg0(daBoomerang_c::WIND_CATCH);
}

// One frame of TP's gale on his boomerang (see above), called after WW's
// boomerang ran (ww_actors.inc). Held (param 0): only its whirlwind is reset.
void tp_boomerang_gale(fopAc_ac_c* shell) {
  daBoomerang_c* b = static_cast<daBoomerang_c*>(shell);
  if (fopAcM_GetParam(b) == 0) {
    b->m_shippuSize = 1.0f;
    b->m_shippuFrame = 0.0f;
    return;
  }
  b->setRoomInfo();
  cLib_addCalc(&b->m_shippuSize, 1.0f, 0.5f, 0.5f, 0.1f);
  Vec shippu_size = {b->m_shippuSize, 1.0f, b->m_shippuSize};
  b->mp_shippuModel->setBaseScale(shippu_size);
  // TP banks the whirlwind a little with its turns; WW's boomerang model rolls
  // a fixed 0x2000, which would tilt the whirlwind
  const s16 roll = b->shape_angle.z;
  b->shape_angle.z = 0;
  // TP's setRotAngle spin (its sparkles hang off the spinning blade); WW plays
  // the fly sound
  b->m_modelRotY -= 0x1F00;
  b->setMoveMatrix();
  b->shape_angle.z = roll;
  // TP's setEffect without its ground effects (user: no dust ring under the
  // boomerang): the sparkles and wind streaks, and the wind collider from the
  // ground up to the boomerang
  b->setEffectTraceMatrix(&b->field_0x96c, 0x1FE);
  b->setEffectTraceMatrix(&b->field_0x970, 0x1FF);
  b->field_0x974 =
      dComIfGp_particle_set(b->field_0x974, 0x24C, &b->current.pos, &b->tevStr);
  const cXyz no_crr(b->current.pos);
  b->m_acch.CrrPos(dComIfG_Bgsp());
  b->current.pos = no_crr;
  cXyz center(b->mp_shippuModel->getAnmMtx(4)[0][3],
              b->mp_shippuModel->getAnmMtx(5)[1][3],
              b->mp_shippuModel->getAnmMtx(4)[2][3]);
  if (b->m_acch.ChkWaterHit() &&
      dComIfG_Bgsp().GetPolyAtt0(b->m_acch.m_wtr) != 6 &&
      b->m_acch.m_wtr.GetHeight() > b->m_acch.GetGroundH() &&
      b->m_acch.m_wtr.GetHeight() > center.y) {
    center.y = b->m_acch.m_wtr.GetHeight();
  } else if (b->m_acch.GetGroundH() > center.y) {
    center.y = b->m_acch.GetGroundH();
  }
  b->m_windAtCyl.SetC(cXyz(b->current.pos.x, center.y, b->current.pos.z));
  b->m_windAtCyl.SetH(std::max(b->current.pos.y - center.y, 0.01f));
  b->m_sound.startLevelSound(Z2SE_BOOM_TORNADO, 0, -1);
  b->m_sound.framework(0, b->m_reverb);
  if (!dComIfGp_event_runCheck()) {
    b->m_windAtCyl.SetAtHitCallback(wind_hit_callback);
    dComIfG_Ccsp()->Set(&b->m_windAtCyl);
    dComIfG_Ccsp()->SetMass(&b->m_windAtCyl, 1);
  } else {
    b->m_windAtCyl.ResetAtHit();
  }
}

// TP's whirlwind model is not drawn: the user found the tornado looks bad on
// WW's boomerang (2026-10-14); its sparkles and ground effects stay. The model
// still runs (its joints place the effects), and its lighting is still set up
// as TP's draw does: the effects take their colors from it (without it they
// drew invisible).
void tp_boomerang_gale_draw(fopAc_ac_c* shell) {
  daBoomerang_c* b = static_cast<daBoomerang_c*>(shell);
  if (fopAcM_GetParam(b) == 0) {
    return;
  }
  g_env_light.settingTevStruct(0, &b->current.pos, &b->tevStr);
}

// His boomerang is gone: so is TP's process.
void tp_boomerang_delete(fopAc_ac_c* shell) {
  if (daAlink_c* link = daAlink_getAlinkActorClass()) {
    daPy_actorKeep_c* keep = link->getThrowBoomerangAcKeep();
    if (keep->getActor() == shell) {
      keep->clearData();
    }
  }
  fopAcM_delete(shell);
}

namespace {
// Hook of daBoomerang_Execute: his boomerang runs WW's code (zm_shell_execute);
// any other runs TP's, then (on Epona) his WW boomerang's flight follows it.
void on_boomerang_execute(ModContext*, void* args, void* retval, void*) {
  daBoomerang_c* b = mods::arg<daBoomerang_c*>(args, 0);
  int result = 1;
  if (!ww::zm_shell_execute(b)) {
    result = BoomerangExecute::g_orig(b);
    ww::zm_horse_boom_execute(b);  // (on Epona: his WW boomerang's flight)
  }
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

// TP Link's own boomerang thrown from Epona (TP's code flies it; he is drawn on
// her): his WW boomerang is drawn in its place (ww_horse.inc) and it looks as
// his on foot does (tp_boomerang_gale above): no whirlwind model (its shapes
// hidden while TP enters it: J3D reads the hide flag at entry) and no ground
// effects (setEffect below); TP's sight, sparkles, wind streaks, tornado sound
// and wind collider stay.
void on_boomerang_set_effect(ModContext*, void* args, void*, void*) {
  daBoomerang_c* b = mods::arg<daBoomerang_c*>(args, 0);
  if (!ww::zm_horse_boom_ours(b) || fopAcM_GetParam(b) == 0) {
    BoomerangSetEffect::g_orig(b);
    // held ready on her: TP's ready swirl (0x740 traced on the held boomerang,
    // TP Link's aim bit) is not his - no gale look anywhere (user), WW's red
    // dot instead (ww_horse.inc)
    if (fopAcM_GetParam(b) == 0 && ww::zm_horse_boom_ours(b)) {
      if (JPABaseEmitter* e = dComIfGp_particle_getEmitter(b->field_0x968)) {
        e->stopDrawParticle();
      }
    }
    return;
  }
  // TP's setEffect for the thrown boomerang without its ground / water ring
  // (m_papo, 0x256 / 0x257)
  b->setEffectTraceMatrix(&b->field_0x96c, 0x1FE);
  b->setEffectTraceMatrix(&b->field_0x970, 0x1FF);
  b->field_0x974 =
      dComIfGp_particle_set(b->field_0x974, 0x24C, &b->current.pos, &b->tevStr);
  const cXyz no_crr(b->current.pos);
  b->m_acch.CrrPos(dComIfG_Bgsp());
  b->current.pos = no_crr;
  cXyz center(b->mp_shippuModel->getAnmMtx(4)[0][3],
              b->mp_shippuModel->getAnmMtx(5)[1][3],
              b->mp_shippuModel->getAnmMtx(4)[2][3]);
  if (b->m_acch.ChkWaterHit() &&
      dComIfG_Bgsp().GetPolyAtt0(b->m_acch.m_wtr) != 6 &&
      b->m_acch.m_wtr.GetHeight() > b->m_acch.GetGroundH() &&
      b->m_acch.m_wtr.GetHeight() > center.y) {
    center.y = b->m_acch.m_wtr.GetHeight();
  } else if (b->m_acch.GetGroundH() > center.y) {
    center.y = b->m_acch.GetGroundH();
  }
  // (TP's wind: its rules stay)
  b->m_windAtCyl.SetC(cXyz(b->current.pos.x, center.y, b->current.pos.z));
  b->m_windAtCyl.SetH(std::max(b->current.pos.y - center.y, 0.01f));
  if (JPABaseEmitter* e = dComIfGp_particle_getEmitter(b->field_0x968)) {
    e->stopDrawParticle();
  }
}

// Hook of daBoomerang_Draw: his boomerang is drawn by WW's code
// (zm_shell_draw). Any other draws as TP's; while zm_horse_shot_hide hides TP
// Link's own one on Epona, its whirlwind and ready swirl models are hidden too.
void on_boomerang_draw(ModContext*, void* args, void* retval, void*) {
  daBoomerang_c* b = mods::arg<daBoomerang_c*>(args, 0);
  int result = 1;
  if (!ww::zm_shell_draw(b)) {
    cXyz keep;
    J3DModel* hidden = ww::zm_horse_shot_hide(b, &keep);
    // TP's whirlwind and its held-ready swirl model (mp_setboomEfModel, drawn
    // while TP Link aims it) hidden
    J3DModelData* gale = hidden != nullptr && b->mp_shippuModel != nullptr
                             ? b->mp_shippuModel->getModelData()
                             : nullptr;
    J3DModelData* ready = hidden != nullptr && b->mp_setboomEfModel != nullptr
                              ? b->mp_setboomEfModel->getModelData()
                              : nullptr;
    for (J3DModelData* d : {gale, ready}) {
      if (d != nullptr) {
        for (u16 i = 0; i < d->getMaterialNum(); ++i) {
          d->getMaterialNodePointer(i)->getShape()->hide();
        }
      }
    }
    result = BoomerangDraw::g_orig(b);
    for (J3DModelData* d : {gale, ready}) {
      if (d != nullptr) {
        for (u16 i = 0; i < d->getMaterialNum(); ++i) {
          d->getMaterialNodePointer(i)->getShape()->show();
        }
      }
    }
    if (hidden) {
      hidden->setBaseScale(keep);
    }
  }
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

// A TP enemy hit by one of his items: TP works out the hit as for its own item
// (the Gale Boomerang's stun reaction, the enemy's own damage table), then the
// health it took is scaled by the item's hit_damage_scale (sheets/items.json;
// boomerang half, at least 1).
void on_cc_at_check(ModContext*, void* args, void* retval, void*) {
  fopAc_ac_c* enemy = mods::arg<fopAc_ac_c*>(args, 0);
  dCcU_AtInfo* info = mods::arg<dCcU_AtInfo*>(args, 1);
  const s16 before = enemy ? enemy->health : 0;
  // the gale's wind on one of his locked targets: his boomerang's damage
  // (ww_actors.inc)
  daBoomerang_c* wind_shell = nullptr;
  if (fopAc_ac_c* shell = ww::zm_boomerang_shell();
      shell && info &&
      info->mpCollider == &static_cast<daBoomerang_c*>(shell)->m_windAtCyl) {
    u8 atp = 0;
    if (ww::zm_boomerang_wind_damage(shell, enemy, &atp) && atp != 0) {
      wind_shell = static_cast<daBoomerang_c*>(shell);
      wind_shell->m_windAtCyl.SetAtAtp(atp);
    }
  }
  fopAc_ac_c* attacker = CcAtCheck::g_orig(enemy, info);
  if (wind_shell) {
    wind_shell->m_windAtCyl.SetAtAtp(0);
    // the boomerang's hit spark
    ww_boomerang_hit_mark(enemy, wind_shell->current.pos);
  }
  if (retval) {
    *static_cast<fopAc_ac_c**>(retval) = attacker;
  }
  if (!enemy || !attacker || info->mAttackPower == 0) {
    return;
  }
  const f32 scale = ww::zm_shell_damage_scale(attacker);
  if (scale < 0.0f) {
    return;
  }
  const int full = info->mAttackPower;
  const int dealt =
      std::max(1, static_cast<int>(static_cast<f32>(full) * scale + 0.5f));
  info->mAttackPower = static_cast<u16>(dealt);
  enemy->health = static_cast<s16>(before - dealt);
  // TP's full hit would have killed it
  if (enemy->health > 0 && info->mHitStatus == 2) {
    info->mHitStatus = 0;
  }
  if (enemy->health <= 0) {
    enemy->health = 0;
    info->mHitStatus = 2;
  }
  ::zm::dev("WW item hit: {} health {} -> {} (TP {} x {:.2f})",
            static_cast<int>(fopAcM_GetName(enemy)), static_cast<int>(before),
            static_cast<int>(enemy->health), full, scale);
}
}  // namespace

// Hooks TP's boomerang process and cc_at_check (called once by install_hooks,
// hooks.cpp); the setEffect hook alone may fail (only traced).
ModResult install_boomerang_hooks(ModError* error) {
  if (mods::hook::replace<BoomerangExecute>(on_boomerang_execute) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daBoomerang_Execute");
  }
  if (mods::hook::replace<BoomerangDraw>(on_boomerang_draw) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook daBoomerang_Draw");
  }
  if (mods::hook::replace<BoomerangSetEffect>(on_boomerang_set_effect) !=
      MOD_OK) {
    // not fatal
    ::zm::dev(
        "could not hook daBoomerang_c::setEffect (Epona: TP's ground effects stay)");
  }
  if (mods::hook::replace<CcAtCheck>(on_cc_at_check) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook cc_at_check");
  }
  return MOD_OK;
}

}  // namespace zm

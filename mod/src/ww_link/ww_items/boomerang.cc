// WW Link's boomerang as TP's real Gale Boomerang process (sheets/items.json
// "boomerang"). When his code takes the boomerang out, TP's daBoomerang_c is
// created through TP as TP Link does (daAlink_c::setItemActor), so it has a
// process id and the name TP's enemies, objects and collision look for
// (cc_at_check: boomerang hits are not Link's hits, so no hit stop). While WW
// Link is active its execute and draw run WW's boomerang
// (ww_link/player_unit/ww_items/hosted_item_actors.inc), whose colliders this
// process owns; TP's own boomerang code doesn't run on it.

#include <algorithm>

#include "mod.h"  // before the game headers: they break fmt otherwise
#include "ww_link/player_unit/engine/tp_engine_headers.h"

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
#include "ww_link/player_unit.h"
#include "ww_link/tp_side_modules.h"

namespace zm {

// Creates TP's Gale Boomerang process at `pos` in room `room_no` (param 0:
// held); returns it, or null.
fopAc_ac_c* TpBoomerangCreate(const cXyz* pos, int room_no) {
  return fopAcM_fastCreate(fpcNm_BOOMERANG_e, 0, pos, room_no, nullptr, nullptr,
                           -1, nullptr, nullptr);
}

// Each frame after his boomerang ran: what TP reads of a Gale Boomerang follows
// WW's. Returns true when TP asked for it to go (onForceDelete: sumo, events).
bool TpBoomerangSync(fopAc_ac_c* shell, u32 mode, bool returning) {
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
// (hosted_item_actors.inc ZmBoomerangWindTouch).
void WindHitCallback(fopAc_ac_c* shell, dCcD_GObjInf*, fopAc_ac_c* touched,
                     dCcD_GObjInf*) {
  static_cast<daBoomerang_c*>(shell)->moveLineCallback(touched);
  ww::ZmBoomerangWindTouch(shell, touched);
}
}  // namespace

// Something rides the gale (TP's riders call onWindCatch on Link's thrown
// boomerang every frame: daPy_boomerangMove_c::posMove); TP never clears the
// flag, so it is cleared at each throw.
bool TpBoomerangCarrying(fopAc_ac_c* shell) {
  return static_cast<daBoomerang_c*>(shell)->checkStateFlg0(
             daBoomerang_c::WIND_CATCH) != 0;
}
void TpBoomerangCarryReset(fopAc_ac_c* shell) {
  static_cast<daBoomerang_c*>(shell)->offStateFlg0(daBoomerang_c::WIND_CATCH);
}

// One frame of TP's gale on his boomerang (see above), called after WW's
// boomerang ran (hosted_item_actors.inc). Held (param 0): only its whirlwind is
// reset.
void TpBoomerangGale(fopAc_ac_c* shell) {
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
    b->m_windAtCyl.SetAtHitCallback(WindHitCallback);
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
void TpBoomerangGaleDraw(fopAc_ac_c* shell) {
  daBoomerang_c* b = static_cast<daBoomerang_c*>(shell);
  if (fopAcM_GetParam(b) == 0) {
    return;
  }
  g_env_light.settingTevStruct(0, &b->current.pos, &b->tevStr);
}

// His boomerang is gone: so is TP's process.
void TpBoomerangDelete(fopAc_ac_c* shell) {
  if (daAlink_c* link = daAlink_getAlinkActorClass()) {
    daPy_actorKeep_c* keep = link->getThrowBoomerangAcKeep();
    if (keep->getActor() == shell) {
      keep->clearData();
    }
  }
  fopAcM_delete(shell);
}

namespace {
// Hook of daBoomerang_Execute: his boomerang runs WW's code (ZmShellExecute);
// any other runs TP's, then (on Epona) his WW boomerang's flight follows it.
void OnBoomerangExecute(ModContext*, void* args, void* retval, void*) {
  daBoomerang_c* b = mods::arg<daBoomerang_c*>(args, 0);
  int result = 1;
  if (!ww::ZmShellExecute(b)) {
    result = BoomerangExecute::g_orig(b);
    ww::ZmHorseBoomExecute(b);  // (on Epona: his WW boomerang's flight)
  }
  if (retval) {
    *static_cast<int*>(retval) = result;
  }
}

// TP Link's own boomerang thrown from Epona (TP's code flies it; he is drawn on
// her): his WW boomerang is drawn in its place (epona.inc) and it looks as
// his on foot does (TpBoomerangGale above): no whirlwind model (its shapes
// hidden while TP enters it: J3D reads the hide flag at entry) and no ground
// effects (setEffect below); TP's sight, sparkles, wind streaks, tornado sound
// and wind collider stay.
void OnBoomerangSetEffect(ModContext*, void* args, void*, void*) {
  daBoomerang_c* b = mods::arg<daBoomerang_c*>(args, 0);
  if (!ww::ZmHorseBoomOurs(b) || fopAcM_GetParam(b) == 0) {
    BoomerangSetEffect::g_orig(b);
    // held ready on her: TP's ready swirl (0x740 traced on the held boomerang,
    // TP Link's aim bit) is not his - no gale look anywhere (user), WW's red
    // dot instead (epona.inc)
    if (fopAcM_GetParam(b) == 0 && ww::ZmHorseBoomOurs(b)) {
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
// (ZmShellDraw). Any other draws as TP's; while ZmHorseShotHide hides TP
// Link's own one on Epona, its whirlwind and ready swirl models are hidden too.
void OnBoomerangDraw(ModContext*, void* args, void* retval, void*) {
  daBoomerang_c* b = mods::arg<daBoomerang_c*>(args, 0);
  int result = 1;
  if (!ww::ZmShellDraw(b)) {
    cXyz keep;
    J3DModel* hidden = ww::ZmHorseShotHide(b, &keep);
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
void OnCcAtCheck(ModContext*, void* args, void* retval, void*) {
  fopAc_ac_c* enemy = mods::arg<fopAc_ac_c*>(args, 0);
  dCcU_AtInfo* info = mods::arg<dCcU_AtInfo*>(args, 1);
  const s16 before = enemy ? enemy->health : 0;
  // the gale's wind on one of his locked targets: his boomerang's damage
  // (hosted_item_actors.inc)
  daBoomerang_c* wind_shell = nullptr;
  if (fopAc_ac_c* shell = ww::ZmBoomerangShell();
      shell && info &&
      info->mpCollider == &static_cast<daBoomerang_c*>(shell)->m_windAtCyl) {
    u8 atp = 0;
    if (ww::ZmBoomerangWindDamage(shell, enemy, &atp) && atp != 0) {
      wind_shell = static_cast<daBoomerang_c*>(shell);
      wind_shell->m_windAtCyl.SetAtAtp(atp);
    }
  }
  fopAc_ac_c* attacker = CcAtCheck::g_orig(enemy, info);
  if (wind_shell) {
    wind_shell->m_windAtCyl.SetAtAtp(0);
    // the boomerang's hit spark
    WwBoomerangHitMark(enemy, wind_shell->current.pos);
  }
  if (retval) {
    *static_cast<fopAc_ac_c**>(retval) = attacker;
  }
  if (!enemy || !attacker || info->mAttackPower == 0) {
    return;
  }
  const f32 scale = ww::ZmShellDamageScale(attacker);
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
  ::zm::Dev("WW item hit: {} health {} -> {} (TP {} x {:.2f})",
            static_cast<int>(fopAcM_GetName(enemy)), static_cast<int>(before),
            static_cast<int>(enemy->health), full, scale);
}
}  // namespace

// Hooks TP's boomerang process and cc_at_check (called once by InstallHooks,
// tp_player_hooks.cc); the setEffect hook alone may fail (only traced).
ModResult InstallBoomerangHooks(ModError* error) {
  if (mods::hook::replace<BoomerangExecute>(OnBoomerangExecute) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook daBoomerang_Execute");
  }
  if (mods::hook::replace<BoomerangDraw>(OnBoomerangDraw) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook daBoomerang_Draw");
  }
  if (mods::hook::replace<BoomerangSetEffect>(OnBoomerangSetEffect) != MOD_OK) {
    // not fatal
    ::zm::Dev(
        "could not hook daBoomerang_c::setEffect (Epona: TP's ground effects stay)");
  }
  if (mods::hook::replace<CcAtCheck>(OnCcAtCheck) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR, "could not hook cc_at_check");
  }
  return MOD_OK;
}

}  // namespace zm

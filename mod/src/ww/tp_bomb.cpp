// WW Link's bombs are TP's own bomb actor (daNbomb_c; user choice: TP logic, WW
// handling and look). For the bombs he pulled out (ww_bomb.inc keeps them),
// TP's look is swapped for Wind Waker's:
// - draw: WW's HD bomb model where TP's is (TP's rolling matrix), WW's fuse
//   colour, TP's shadow;
// - fuse effect: WW's sparks and smoke at the fuse (TP's setEffect);
// - fuse sound: WW's fuse (JA_SE_OBJ_BOMB_IGNITION) where TP starts its own
//   each frame;
// - explosion: TP's explosion (procExplodeInit: blast sphere and reach, light,
//   wind, rumble) without TP's particles and sound - WW's explosion and sound
//   instead. Underwater explosions stay TP's (Wind Waker has none).
// Other bombs (enemies', bomb flowers, while TP's code runs Link) keep TP's own
// code.

#include "mod.hpp"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_nbomb.h"
#include "d/d_bomb.h"
#include "d/d_com_inf_game.h"
#include "d/d_kankyo.h"
#include "d/d_kankyo_wether.h"
#include "Z2AudioLib/Z2SoundObject.h"
#include <cstddef>

DEFINE_HOOK_SYMBOL("src/d/actor/d_a_nbomb.cpp#daNbomb_Draw", int(daNbomb_c*),
                   NbombDraw);
DEFINE_HOOK_SYMBOL("src/d/actor/d_a_nbomb.cpp#daNbomb_Delete", int(daNbomb_c*),
                   NbombDelete);
DEFINE_HOOK_SYMBOL("daNbomb_c::setEffect", void(daNbomb_c*), NbombSetEffect);
DEFINE_HOOK_SYMBOL("daNbomb_c::procExplodeInit", BOOL(daNbomb_c*),
                   NbombExplodeInit);
DEFINE_HOOK_SYMBOL("Z2SoundObjSimple::startLevelSound",
                   Z2SoundHandlePool*(Z2SoundObjSimple*, JAISoundID, u32, s8),
                   SoundObjLevel);
#include "ww/sound.hpp"
#include "ww/player_tu.hpp"
#include "ww/tp_hooks.hpp"

namespace zm {

namespace {
// TpBombExplodeWw: the bomb about to be made explodes with WW's look
bool s_next_explode_is_his = false;
// JA_SE_OBJ_BOMB_EXPLODE (tww procExplode_init)
constexpr u32 kWwSeBombExplode = 0x6901;
// JA_SE_OBJ_BOMB_IGNITION (tww execute, every frame it burns)
constexpr u32 kWwSeBombFuse = 0x6100;

// TP's bomb starts its fuse sound every frame it burns (daNbomb_c::execute:
// mSound.startLevelSound( Z2SE_OBJ_BOMB_IGNITION)); for his bombs WW's fuse
// sounds instead, started every frame as tww does. The sound object is the
// bomb's own (daNbomb_c::mSound): known by its address among his bombs.
void OnLevelSoundHook(ModContext*, void* args, void* retval, void*) {
  Z2SoundObjSimple* obj = mods::arg<Z2SoundObjSimple*>(args, 0);
  const JAISoundID id = mods::arg<JAISoundID>(args, 1);
  if (static_cast<u32>(id) == Z2SE_OBJ_BOMB_IGNITION) {
    daNbomb_c* bomb = reinterpret_cast<daNbomb_c*>(
        reinterpret_cast<char*>(obj) - offsetof(daNbomb_c, mSound));
    if (ww_bomb_is_his_ptr(bomb)) {
      WwSound(kWwSeBombFuse, &bomb->current.pos, 0, mods::arg<s8>(args, 3));
      // dev: once per bomb
      static fpc_ProcID s_traced = fpcM_ERROR_PROCESS_ID_e;
      if (s_traced != fopAcM_GetID(bomb)) {
        s_traced = fopAcM_GetID(bomb);
        ::zm::Dev("bomb: WW fuse sound for bomb {}",
                  static_cast<int>(s_traced));
      }
      if (retval) {
        *static_cast<Z2SoundHandlePool**>(retval) = nullptr;
      }
      return;
    }
  }
  Z2SoundHandlePool* r = SoundObjLevel::g_orig(obj, id, mods::arg<u32>(args, 2),
                                               mods::arg<s8>(args, 3));
  if (retval) {
    *static_cast<Z2SoundHandlePool**>(retval) = r;
  }
}

// Replaces daNbomb_Draw: his bombs draw WW's model and TP's shadow, others
// TP's own draw.
void OnDraw(ModContext*, void* args, void* retval, void*) {
  daNbomb_c* bomb = mods::arg<daNbomb_c*>(args, 0);
  if (!ww_bomb_is_his(bomb)) {
    const int r = NbombDraw::g_orig(bomb);
    if (retval) {
      *static_cast<int*>(retval) = r;
    }
    return;
  }
  if (retval) {
    *static_cast<int*>(retval) = 1;
  }
  // as TP: gone when it blows
  if (fopAcM_GetParam(bomb) == daNbomb_c::PRM_NORMAL_BOMB_EXPLODE) {
    return;
  }
  ww_bomb_draw(bomb, bomb->mpModel->getBaseTRMtx(), bomb->mExTime);
  // TP's shadow under it (daNbomb_c::draw)
  if (bomb->mAcch.GetGroundH() != -G_CM3D_F_INF &&
      !fopAcM_checkCarryNow(bomb)) {
    cM3dGPla ground_poly;
    if (dComIfG_Bgsp().GetTriPla(bomb->mAcch.m_gnd, &ground_poly)) {
      dComIfGd_setSimpleShadow(&bomb->current.pos, bomb->mAcch.GetGroundH(),
                               bomb->scale.x * 25.0f, &ground_poly.mNormal, 0,
                               1.0f, dDlst_shadowControl_c::getSimpleTex());
    }
  }
}

// Replaces daNbomb_Delete: the bomb is forgotten (its WW model freed) before
// TP deletes it.
void OnDelete(ModContext*, void* args, void* retval, void*) {
  daNbomb_c* bomb = mods::arg<daNbomb_c*>(args, 0);
  ww_bomb_forget(bomb);
  const int r = NbombDelete::g_orig(bomb);
  if (retval) {
    *static_cast<int*>(retval) = r;
  }
}

// Replaces daNbomb_c::setEffect: WW's fuse effect for his bombs out of water.
void OnSetEffect(ModContext*, void* args, void*, void*) {
  daNbomb_c* bomb = mods::arg<daNbomb_c*>(args, 0);
  if (ww_bomb_is_his(bomb) && !bomb->checkWaterBomb()) {
    ww_bomb_fuse(bomb);
  } else {
    NbombSetEffect::g_orig(bomb);
  }
}

// TP's daNbomb_c::procExplodeInit for his bombs above water, as TP has it,
// minus its particles and sound (WW's instead)
BOOL ExplodeInitWw(daNbomb_c* bomb) {
  fopAcM_OnStatus(bomb, fopAcStts_NOPAUSE_e);
  daAlink_c* player = daAlink_getAlinkActorClass();
  bomb->scale.x = player->getBombEffScale();
  bomb->scale.y = bomb->scale.x;
  bomb->scale.z = bomb->scale.x;
  bomb->shape_angle.y = cM_rndF(0x10000);
  bomb->field_0xbe4 = cXyz::Zero;
  g_env_light.settingTevStruct(0, &bomb->current.pos, &bomb->tevStr);

  ww_bomb_explode(bomb);  // WW's explosion (was TP's normalNameID particles)

  bomb->mLightInfluence.mPosition = bomb->current.pos;
  bomb->mLightInfluence.mPosition.y += 100.0f;
  bomb->mLightInfluence.mColor.r = 100;
  bomb->mLightInfluence.mColor.g = 100;
  bomb->mLightInfluence.mColor.b = 80;
  bomb->mLightInfluence.mPow = 600.0f;
  bomb->mLightInfluence.mFluctuation = 100.0f;
  dKy_plight_set(&bomb->mLightInfluence);

  bomb->mWindInfluence.position = bomb->current.pos;
  bomb->mWindInfluence.mDirection.x = 0.0f;
  bomb->mWindInfluence.mDirection.y = 1.0f;
  bomb->mWindInfluence.mDirection.z = 0.0f;
  bomb->mWindInfluence.mRadius = 500.0f;
  bomb->mWindInfluence.field_0x20 = 0.0f;
  bomb->mWindInfluence.mStrength = 0.5f;
  dKyw_pntwind_set(&bomb->mWindInfluence);

  bomb->mExplodeMode = 0;
  bomb->mExplosionStrength = 0.0f;
  bomb->mProcFunc = &daNbomb_c::procExplode;
  bomb->speedF = 0.0f;
  bomb->speed = cXyz::Zero;
  bomb->gravity = 0.0f;
  fopAcM_SetParam(bomb, daNbomb_c::PRM_NORMAL_BOMB_EXPLODE);
  cLib_offBit<u32>(bomb->attention_info.flags, fopAc_AttnFlag_CARRY_e);

  bomb->mCcSph.OffTgSetBit();
  bomb->mCcSph.OffCoSetBit();
  bomb->mCcSph.OnAtSetBit();
  bomb->mCcSph.SetR(player->getBombAtR());
  bomb->mCcSph.SetC(bomb->current.pos);
  dComIfG_Ccsp()->Set(&bomb->mCcSph);
  dComIfG_Ccsp()->SetMass(&bomb->mCcSph, 1);

  // WW's (was Z2SE_OBJ_BOMB_EXPLODE)
  WwSound(kWwSeBombExplode, &bomb->current.pos, 0, bomb->mSoundReverb);

  fopAcM_cancelCarryNow(bomb);
  fopAcM_cancelHookCarryNow(bomb);
  dKy_Sound_set(bomb->current.pos, 0xFF, fopAcM_GetID(bomb), 10);
  bomb->mExTime = 0;

  const f32 dist2 = bomb->current.pos.abs2(player->current.pos);
  if (dist2 < 160000.0f) {
    dComIfGp_getVibration().StartShock(4, 31, cXyz(0.0f, 1.0f, 0.0f));
  } else if (dist2 < 640000.0f) {
    dComIfGp_getVibration().StartShock(2, 31, cXyz(0.0f, 1.0f, 0.0f));
  }
  bomb->field_0xb51 = 1;
  return true;
}

// Replaces daNbomb_c::procExplodeInit: his bombs (and his bomb arrow's) explode
// with WW's look above water; underwater, TP's own explosion.
void OnExplodeInit(ModContext*, void* args, void* retval, void*) {
  daNbomb_c* bomb = mods::arg<daNbomb_c*>(args, 0);
  const bool water = bomb->checkStateFlg0(daNbomb_c::FLG0_UNDERWATER) ||
                     fopAcM_GetParam(bomb) == daNbomb_c::PRM_WATER_BOMB_EXPLODE;
  BOOL r;
  if ((ww_bomb_is_his(bomb) || s_next_explode_is_his) && !water) {
    r = ExplodeInitWw(bomb);
  } else {
    ww_bomb_forget(bomb);  // underwater: TP's explosion and look (his fuse out)
    r = NbombExplodeInit::g_orig(bomb);
  }
  if (retval) {
    *static_cast<BOOL*>(retval) = r;
  }
}
}  // namespace

// His bomb arrow's explosion: TP's (daArrow_c::setBombArrowExplode:
// createNormalBombExplode, which explodes as it is made) with WW's look and
// sound
void TpBombExplodeWw(const cXyz& pos) {
  cXyz p = pos;
  s_next_explode_is_his = true;
  dBomb_c::createNormalBombExplode(&p);
  s_next_explode_is_his = false;
}

ModResult InstallBombHooks(ModError* error) {
  if (mods::hook::replace<NbombDraw>(OnDraw) != MOD_OK ||
      mods::hook::replace<NbombDelete>(OnDelete) != MOD_OK ||
      mods::hook::replace<NbombSetEffect>(OnSetEffect) != MOD_OK ||
      mods::hook::replace<NbombExplodeInit>(OnExplodeInit) != MOD_OK ||
      mods::hook::replace<SoundObjLevel>(OnLevelSoundHook) != MOD_OK) {
    return mods::set_error(error, MOD_ERROR,
                           "could not hook TP's bomb (daNbomb_c)");
  }
  return MOD_OK;
}

}  // namespace zm

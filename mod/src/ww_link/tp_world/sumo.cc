// TP's sumo as WW Link (ww_link/player_unit/tp_world/sumo.inc): TP's procs
// wrestle and call TP Link's sumo voices (Z2SE_AL_V_SUMO_*, through
// daAlink_c::voiceStart, inlined at TP's call sites) - while WW Link is the one
// shown, his own WW voice plays at those moments instead
// (Z2Creature::startCreatureVoice, where TP Link's voices end up). Every other
// TP Link voice while he is shown: ww_link/audio/tp_link_voices.cc.

#include "mod.h"  // before the game headers: they break fmt otherwise
#include "ww_link/player_unit/engine/tp_engine_headers.h"

#include "mods/svc/hook.hpp"

#include "d/actor/d_a_alink.h"
#include "Z2AudioLib/Z2Creature.h"

// (JAISoundID has its own copy constructor: passed by address)
DEFINE_HOOK_SYMBOL("Z2Creature::startCreatureVoice",
                   Z2SoundHandlePool*(Z2Creature*, JAISoundID*, s8),
                   CreatureVoice);
DEFINE_HOOK_SYMBOL("Z2Creature::startCreatureVoiceLevel",
                   Z2SoundHandlePool*(Z2Creature*, JAISoundID*, s8),
                   CreatureVoiceLevel);
#include "tp_player_hooks.h"
#include "ww_link/player_unit.h"
#include "ww_link/tp_side_modules.h"

namespace zm {

namespace {
// Replaces Z2Creature::startCreatureVoice. TP Link's voices while WW Link is
// shown: his WW voice in TP's sumo, on the ice leaf, on Epona and in TP's
// transformation, else the catch-all (ww_link/audio/tp_link_voices.cc); any
// other voice as TP starts it.
void OnCreatureVoice(ModContext*, void* args, void* retval, void*) {
  Z2Creature* c = mods::arg<Z2Creature*>(args, 0);
  JAISoundID* id = mods::arg<JAISoundID*>(args, 1);
  const s8 reverb = mods::arg<s8>(args, 2);
  daAlink_c* a = daAlink_getAlinkActorClass();
  if (a != nullptr && id != nullptr &&
      c == static_cast<Z2Creature*>(&a->mZ2Link) && WwLinkShown() &&
      (ww::ZmSumoTpVoice(static_cast<u32>(*id)) ||
       ww::ZmBoardTpVoice(static_cast<u32>(*id)) ||
       ww::ZmHorseTpVoice(static_cast<u32>(*id)) ||
       ww::ZmWolfTpVoice(static_cast<u32>(*id)))) {
    if (retval) {
      *static_cast<Z2SoundHandlePool**>(retval) = nullptr;
    }
    return;
  }
  // (the rest while he is shown: his nearest WW voice or nothing, never TP
  // Link's - ww_link/audio/tp_link_voices.cc)
  if (a != nullptr && id != nullptr &&
      c == static_cast<Z2Creature*>(&a->mZ2Link) &&
      TpVoiceCatchAll(a, static_cast<u32>(*id), reverb, &a->eyePos)) {
    if (retval) {
      *static_cast<Z2SoundHandlePool**>(retval) = nullptr;
    }
    return;
  }
  Z2SoundHandlePool* r = CreatureVoice::g_orig(c, id, reverb);
  if (retval) {
    *static_cast<Z2SoundHandlePool**>(retval) = r;
  }
}

// Replaces Z2Creature::startCreatureVoiceLevel: TP Link's looping voices go
// to the catch-all (ww_link/audio/tp_link_voices.cc) first.
void OnCreatureVoiceLevel(ModContext*, void* args, void* retval, void*) {
  Z2Creature* c = mods::arg<Z2Creature*>(args, 0);
  JAISoundID* id = mods::arg<JAISoundID*>(args, 1);
  const s8 reverb = mods::arg<s8>(args, 2);
  daAlink_c* a = daAlink_getAlinkActorClass();
  if (a != nullptr && id != nullptr &&
      c == static_cast<Z2Creature*>(&a->mZ2Link) &&
      TpVoiceLevelCatchAll(a, static_cast<u32>(*id))) {
    if (retval) {
      *static_cast<Z2SoundHandlePool**>(retval) = nullptr;
    }
    return;
  }
  Z2SoundHandlePool* r = CreatureVoiceLevel::g_orig(c, id, reverb);
  if (retval) {
    *static_cast<Z2SoundHandlePool**>(retval) = r;
  }
}
}  // namespace

// Installs the voice hooks (and tp_link_voices.cc's SE hook). Always MOD_OK: a
// hook that fails is logged, and TP Link's own voices play there.
ModResult InstallSumoHooks(ModError* error) {
  (void)error;
  // (optional: without it TP Link's own sumo voices play)
  if (mods::hook::replace<CreatureVoice>(OnCreatureVoice) != MOD_OK) {
    mods::log::warn("sumo: no Z2Creature::startCreatureVoice hook");
  }
  if (mods::hook::replace<CreatureVoiceLevel>(OnCreatureVoiceLevel) != MOD_OK) {
    mods::log::warn("voices: no Z2Creature::startCreatureVoiceLevel hook");
  }
  InstallVoiceSeHook();
  return MOD_OK;
}

}  // namespace zm

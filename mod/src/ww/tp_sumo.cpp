// TP's sumo as WW Link (ww/compat/ww_sumo.inc): TP's procs wrestle and call TP
// Link's sumo voices (Z2SE_AL_V_SUMO_*, through daAlink_c::voiceStart, inlined
// at TP's call sites) - while WW Link is the one shown, his own WW voice plays
// at those moments instead (Z2Creature::startCreatureVoice, where TP Link's
// voices end up). Every other TP Link voice while he is shown:
// ww/tp_voices.cpp.

#include "mod.hpp"  // before the game headers: they break fmt otherwise
#include "ww/compat/pre.hpp"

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

namespace ww {
// ww_sumo.inc: true = his WW voice played instead
bool zm_sumo_tp_voice(u32 tp_voice);
// ww_board.inc: the same while he rides TP's ice leaf
bool zm_board_tp_voice(u32 tp_voice);
bool zm_horse_tp_voice(u32 tp_voice);  // ww_horse.inc: and on TP's Epona
bool zm_wolf_tp_voice(u32 tp_voice);  // ww_wolf.inc: and in TP's transformation
}  // namespace ww

namespace zm {
bool ww_link_shown();  // hooks.cpp
// ww/tp_voices.cpp: every other TP Link voice
bool tp_voice_catch_all(daAlink_c* a, u32 tp_voice, s8 reverb, const Vec* pos);
// ... and his looping ones
bool tp_voice_level_catch_all(daAlink_c* a, u32 tp_voice);
void install_voice_se_hook();  // ... and those started as plain SEs

namespace {
// Replaces Z2Creature::startCreatureVoice. TP Link's voices while WW Link is
// shown: his WW voice in TP's sumo, on the ice leaf, on Epona and in TP's
// transformation, else the catch-all (ww/tp_voices.cpp); any other voice as TP
// starts it.
void on_creature_voice(ModContext*, void* args, void* retval, void*) {
  Z2Creature* c = mods::arg<Z2Creature*>(args, 0);
  JAISoundID* id = mods::arg<JAISoundID*>(args, 1);
  const s8 reverb = mods::arg<s8>(args, 2);
  daAlink_c* a = daAlink_getAlinkActorClass();
  if (a != nullptr && id != nullptr &&
      c == static_cast<Z2Creature*>(&a->mZ2Link) && ww_link_shown() &&
      (ww::zm_sumo_tp_voice(static_cast<u32>(*id)) ||
       ww::zm_board_tp_voice(static_cast<u32>(*id)) ||
       ww::zm_horse_tp_voice(static_cast<u32>(*id)) ||
       ww::zm_wolf_tp_voice(static_cast<u32>(*id)))) {
    if (retval) {
      *static_cast<Z2SoundHandlePool**>(retval) = nullptr;
    }
    return;
  }
  // (the rest while he is shown: his nearest WW voice or nothing, never TP
  // Link's - ww/tp_voices.cpp)
  if (a != nullptr && id != nullptr &&
      c == static_cast<Z2Creature*>(&a->mZ2Link) &&
      tp_voice_catch_all(a, static_cast<u32>(*id), reverb, &a->eyePos)) {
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
// to the catch-all (ww/tp_voices.cpp) first.
void on_creature_voice_level(ModContext*, void* args, void* retval, void*) {
  Z2Creature* c = mods::arg<Z2Creature*>(args, 0);
  JAISoundID* id = mods::arg<JAISoundID*>(args, 1);
  const s8 reverb = mods::arg<s8>(args, 2);
  daAlink_c* a = daAlink_getAlinkActorClass();
  if (a != nullptr && id != nullptr &&
      c == static_cast<Z2Creature*>(&a->mZ2Link) &&
      tp_voice_level_catch_all(a, static_cast<u32>(*id))) {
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

// Installs the voice hooks (and tp_voices.cpp's SE hook). Always MOD_OK: a
// hook that fails is logged, and TP Link's own voices play there.
ModResult install_sumo_hooks(ModError* error) {
  (void)error;
  // (optional: without it TP Link's own sumo voices play)
  if (mods::hook::replace<CreatureVoice>(on_creature_voice) != MOD_OK) {
    mods::log::warn("sumo: no Z2Creature::startCreatureVoice hook");
  }
  if (mods::hook::replace<CreatureVoiceLevel>(on_creature_voice_level) !=
      MOD_OK) {
    mods::log::warn("voices: no Z2Creature::startCreatureVoiceLevel hook");
  }
  install_voice_se_hook();
  return MOD_OK;
}

}  // namespace zm

// Wind Waker engine calls whose shape differs from TP's, re-declared inside namespace ww so the
// player code's unqualified calls bind here first. Particles and sounds route through the mod's
// effects/sounds tables (sheets/effects.json, sheets/sounds.json): WW IDs are mapped to TP's own
// effects and sounds there; an unmapped ID plays nothing.
#pragma once

#include "ww/compat/ww_particle_name.hpp"

// WW: dComIfG_Bgsp() returns a pointer; TP returns a reference.
inline dBgS* dComIfG_Bgsp() { return &::dComIfG_Bgsp(); }

// ---- particles -> zm::ww_particle (effects table) ----
}  // namespace ww
namespace zm {
JPABaseEmitter* ww_particle(u16 wwId, const cXyz* pos, const csXyz* angle, const cXyz* scale);
void ww_sound(u32 wwSe, const Vec* pos, u32 param, s8 reverb);
void ww_voice(u32 wwVoice, const Vec* pos);
}  // namespace zm
namespace ww {

template <class... A>
inline JPABaseEmitter* dComIfGp_particle_setP1(u16 id, const cXyz* pos, const csXyz* angle = nullptr,
    const cXyz* scale = nullptr, A&&...) { return zm::ww_particle(id, pos, angle, scale); }
template <class... A>
inline JPABaseEmitter* dComIfGp_particle_setToonP1(u16 id, const cXyz* pos, const csXyz* angle = nullptr,
    const cXyz* scale = nullptr, A&&...) { return zm::ww_particle(id, pos, angle, scale); }
template <class... A>
inline JPABaseEmitter* dComIfGp_particle_setShipTail(u16, const cXyz*, A&&...) { return nullptr; }  // no ship
template <class... A>
inline JPABaseEmitter* dComIfGp_particle_setSingleRipple(u16 id, const cXyz* pos, const csXyz* angle = nullptr,
    const cXyz* scale = nullptr, A&&...) { return zm::ww_particle(id, pos, angle, scale); }
template <class... A>
inline JPABaseEmitter* dComIfGp_particle_setSimpleLand(int, const cXyz*, A&&...) { return nullptr; }

// ---- audio -> zm::ww_sound (sounds table) ----
inline void mDoAud_seStart(u32 se, Vec* pos = nullptr, u32 param = 0, s8 reverb = 0) { zm::ww_sound(se, pos, param, reverb); }
inline void mDoAud_seDeleteObject(Vec*) {}
template <class... A> inline void mDoAud_subBgmStart(A&&...) {}
template <class... A> inline void mDoAud_subBgmStop(A&&...) {}
template <class... A> inline void mDoAud_bgmStart(A&&...) {}
template <class... A> inline void mDoAud_setLinkShieldType(A&&...) {}
template <class... A> inline void mDoAud_setLinkSwordType(A&&...) {}
template <class... A> inline void mDoAud_setLinkBootsType(A&&...) {}
template <class... A> inline void mDoAud_setLinkOnBoard(A&&...) {}
template <class... A> inline void mDoAud_bgmSetSwordUsing(A&&...) {}
template <class... A> inline void mDoAud_taktModeMute(A&&...) {}
template <class... A> inline void mDoAud_taktModeMuteOff(A&&...) {}
template <class... A> inline void mDoAud_bgmNowKaitengiri(A&&...) {}
inline BOOL mDoAud_checkPlayingMainBgmFlag() { return FALSE; }
inline int mDoAud_getLinkVoiceVowel(s32) { return 0; }
// Wind Waker baton (tact): not in Twilight Princess.
inline int mDoAud_getTactDirection(int, int) { return 0; }
template <class... A> inline void mDoAud_tact_reset(A&&...) {}
inline f32 mDoAud_tact_getBeatFrames() { return 30.0f; }
template <class... A> inline void mDoAud_tact_setVolume(A&&...) {}
template <class... A> inline void mDoAud_tact_ambientPlay(A&&...) {}
template <class... A> inline void mDoAud_tact_setStickPos(A&&...) {}
template <class... A> inline void mDoAud_tact_setBeat(A&&...) {}
template <class... A> inline void mDoAud_tact_playArmSwing(A&&...) {}
template <class... A> inline void mDoAud_tact_stopArmSwing(A&&...) {}
template <class... A> inline void mDoAud_tact_play(A&&...) {}
template <class... A> inline void mDoAud_tact_metronomePlay(A&&...) {}
template <class... A> inline void mDoAud_tact_melodyPlay(A&&...) {}
template <class... A> inline int mDoAud_tact_judge(A&&...) { return -1; }
template <class... A> inline int mDoAud_tact_getBeat(A&&...) { return 0; }
template <class... A> inline void mDoAud_tact_armSoundPlay(A&&...) {}

// ---- HUD button labels: WW dActStts_* -> TP dComIfG_ButtonStatus (sheets/buttons.json) ----
#include "gen/sheet_buttons.gen.hpp"
inline u8 zm_tp_button_status(u8 wwStatus) {
    for (const auto* row : zm::sheets::kButtonsAll) {
        if (row->ww_value_enum == wwStatus) return u8(row->tp_status_enum);
    }
    return BUTTON_STATUS_NONE;
}
inline void dComIfGp_setDoStatus(u8 s) { ::dComIfGp_setDoStatus(zm_tp_button_status(s), 0); }
inline void dComIfGp_setRStatus(u8 s) { ::dComIfGp_setRStatus(zm_tp_button_status(s), 0); }
inline void dComIfGp_setAStatus(u8 s) { ::dComIfGp_setAStatus(zm_tp_button_status(s), 0); }

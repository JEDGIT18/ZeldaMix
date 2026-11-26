// WW's battle and miniboss music for WW Link (ww_link/audio/battle_music.cc).
#ifndef ZELDAMIX_WW_LINK_AUDIO_BATTLE_MUSIC_H_
#define ZELDAMIX_WW_LINK_AUDIO_BATTLE_MUSIC_H_

namespace zm {

// His sword out or not, for the miniboss theme's layers
// (mDoAud_bgmSetSwordUsing).
void WwBgmSwordUsing(bool on);
// Tells the battle music of his spin attack (mDoAud_bgmNowKaitengiri).
void WwBgmSpin();
// A sword hit landed (`hit_id` as tww's cc_at_check picks it): the battle
// theme answers with a phrase.
void WwBattleMusicHit(int hit_id);
// WW's battle theme, once a frame; ww_active: WW Link ran this frame.
void WwBattleMusicFrame(bool ww_active);

}  // namespace zm

#endif  // ZELDAMIX_WW_LINK_AUDIO_BATTLE_MUSIC_H_

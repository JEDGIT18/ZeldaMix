// WW's battle and miniboss music for WW Link (ww/battle_music.cpp).
#ifndef ZELDAMIX_WW_BATTLE_MUSIC_H_
#define ZELDAMIX_WW_BATTLE_MUSIC_H_

namespace zm {

// His sword out or not, for the miniboss theme's layers
// (mDoAud_bgmSetSwordUsing).
void ww_bgm_sword_using(bool on);
// Tells the battle music of his spin attack (mDoAud_bgmNowKaitengiri).
void ww_bgm_spin();
// A sword hit landed (`hit_id` as tww's cc_at_check picks it): the battle
// theme answers with a phrase.
void ww_battle_music_hit(int hit_id);
// WW's battle theme, once a frame; ww_active: WW Link ran this frame.
void ww_battle_music_frame(bool ww_active);

}  // namespace zm

#endif  // ZELDAMIX_WW_BATTLE_MUSIC_H_

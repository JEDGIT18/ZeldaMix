// Hooks on TP's player (tp_player_hooks.cc): whether WW Link runs and is drawn
// this frame, for the other modules that follow him.
#ifndef ZELDAMIX_TP_PLAYER_HOOKS_H_
#define ZELDAMIX_TP_PLAYER_HOOKS_H_

namespace zm {

// WW Link's code ran Link this frame.
bool WwLinkActive();
// WW Link is the one shown (playing, or drawn in TP's event), this
// frame or the last.
bool WwLinkShown();
// Exact current-frame visibility: playing or event puppet.
bool WwLinkShownNow();
bool WwLinkShownForVoice(const char** tp_why, int* tp_proc0);

}  // namespace zm

#endif  // ZELDAMIX_TP_PLAYER_HOOKS_H_

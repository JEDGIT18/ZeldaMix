// TP's wooden shields on WW Link (ww_tpshield.inc): what the vendored player
// code and ww_body.inc call. Included at the end of ww_engine.inc, inside
// namespace ww.
class daPy_lk_c;
// TP's Ordon Shield or Wooden Shield equipped (TP checkWoodShieldEquip)
bool zm_tpshield_wood();
// before his execute: last frame's fire on his shield (TP's burn start)
void zm_tpshield_pre(daPy_lk_c* b);
// after his item models: TP's shield placed; TP's burn rule (not preview)
void zm_tpshield_frame(daPy_lk_c* b, bool preview);
// a guarded blow: TP's wood-shield guard sound (true: played, WW's not)
bool zm_tpshield_guard(daPy_lk_c* b);

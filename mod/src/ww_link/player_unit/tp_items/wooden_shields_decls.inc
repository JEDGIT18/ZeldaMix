// TP's wooden shields on WW Link (wooden_shields.inc): what the vendored player
// code and body.inc call. Included at the end of ww_engine_calls.inc, inside
// namespace ww.
class daPy_lk_c;
// TP's Ordon Shield or Wooden Shield equipped (TP checkWoodShieldEquip)
bool ZmTpshieldWood();
// before his execute: last frame's fire on his shield (TP's burn start)
void ZmTpshieldPre(daPy_lk_c* b);
// after his item models: TP's shield placed; TP's burn rule (not preview)
void ZmTpshieldFrame(daPy_lk_c* b, bool preview);
// a guarded blow: TP's wood-shield guard sound (true: played, WW's not)
bool ZmTpshieldGuard(daPy_lk_c* b);

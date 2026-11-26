// TP's Wooden Sword on WW Link (wooden_sword.inc): what the vendored player
// code calls (port rules). Included at the end of ww_engine_calls.inc, inside
// namespace ww.
class daPy_lk_c;
// TP's Wooden Sword is the sword he carries (dItemNo_WOOD_STICK_e)
bool ZmWoodSword();
// after his item models: TP's sword placed (hand / back), its tip (his reach)
void ZmWoodFrame(daPy_lk_c* b);
// TP's rule: the Wooden Sword's sword hit sounds are wood (dCcD_SE_WOOD)
u8 ZmWoodSe(u8 tp_se);
// Wooden Sword: WW's parry-chance flash only, on the blade (then no other
// glint)
BOOL ZmWoodParryFlash(daPy_lk_c* b);
// draw / put-away sound: WW's item take-out for the Wooden Sword (traced)
u32 ZmWoodDrawSe(u32 se);
// a wall hit with the Wooden Sword: WW's wood-weapon sound (traced)
bool ZmWoodWallHit(daPy_lk_c* b);
// the spin charge is full: TP's Wooden Sword sound (Z2SE_WOLF_POWER_COME)
void ZmWoodCharged(daPy_lk_c* b);

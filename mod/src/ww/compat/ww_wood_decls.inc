// TP's Wooden Sword on WW Link (ww_wood.inc): what the vendored player code
// calls (port rules). Included at the end of ww_engine.inc, inside namespace
// ww.
class daPy_lk_c;
// TP's Wooden Sword is the sword he carries (dItemNo_WOOD_STICK_e)
bool zm_wood_sword();
// after his item models: TP's sword placed (hand / back), its tip (his reach)
void zm_wood_frame(daPy_lk_c* b);
// TP's rule: the Wooden Sword's sword hit sounds are wood (dCcD_SE_WOOD)
u8 zm_wood_se(u8 tp_se);
// Wooden Sword: WW's parry-chance flash only, on the blade (then no other
// glint)
BOOL zm_wood_parry_flash(daPy_lk_c* b);
// draw / put-away sound: WW's item take-out for the Wooden Sword (traced)
u32 zm_wood_draw_se(u32 se);
// a wall hit with the Wooden Sword: WW's wood-weapon sound (traced)
bool zm_wood_wall_hit(daPy_lk_c* b);
// the spin charge is full: TP's Wooden Sword sound (Z2SE_WOLF_POWER_COME)
void zm_wood_charged(daPy_lk_c* b);

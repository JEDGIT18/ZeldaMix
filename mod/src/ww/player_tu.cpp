// The Wind Waker player (zeldaret/tww daPy_lk_c, vendored under mod/ww/tww)
// compiled into the mod inside namespace ww, bound to Dusklight's (TP's) engine
// through compat/.

#include <chrono>
#include <sys/stat.h>

#include "mod.hpp"  // before the game headers (fmt)
#include "ww/compat/pre.hpp"
#include "ww/zm_charm.hpp"               // (the boss lab's progress trace)
#include "JSystem/JKernel/JKRExpHeap.h"  // TP's game heap, for hosted actors
#include "d/d_bomb.h"  // TP's bombs (his bombs are TP's: ww_bomb.inc)
// TP's chus (a yellow one fills the lantern: ww_bottle.inc)
#include "d/actor/d_a_e_sm2.h"
// TP's shop drinks (its oil fills the lantern)
#include "d/actor/d_a_tag_ss_drink.h"
#include "d/d_insect.h"               // TP's worm let out of his bottle
#include "d/actor/d_a_tag_magne.h"    // TP's magnet surfaces (Iron Boots)
#include "d/actor/d_a_mg_rod.h"       // TP's fishing rod actor (ww_rod.inc)
#include "d/actor/d_a_spinner.h"      // TP's Spinner (ww_spinner.inc)
#include "d/actor/d_a_obj_iceleaf.h"  // TP's ice leaf (ww_board.inc)
#include "d/actor/d_a_horse.h"        // TP's Epona (ww_horse.inc)
#include "d/actor/d_a_npc_kolin.h"    // Colin's no-ride talk (ww_horse.inc)
#include "d/d_camera.h"               // the boss lab steering (ww_boss_lab.inc)
#include "d/actor/d_a_b_ob.h"         // (the boss lab: Morpheel)
#include "d/actor/d_a_b_ds.h"         // (the boss lab: Stallord)
#include "d/actor/d_a_b_yo.h"         // (the boss lab: Blizzeta)
#include "d/actor/d_a_e_hzelda.h"     // (the boss lab: Puppet Zelda)
#include "d/actor/d_a_b_gnd.h"        // (the boss lab: Ganondorf)
#include "d/actor/d_a_b_zant.h"       // (the boss lab: Zant)
#include "d/actor/d_a_b_mgn.h"        // (the boss lab: Beast Ganon)
#include "d/actor/d_a_b_gm.h"         // (the boss lab: Armogohma)
#include "m_Do/m_Do_controller_pad.h"
#include "d/actor/d_a_crod.h"     // TP's Dominion Rod light ball (ww_crod.inc)
#include "d/actor/d_a_cstatue.h"  // its statues
#include "d/actor/d_a_demo_item.h"    // the item he gets (ww_puppet.inc)
#include "d/actor/d_a_tbox.h"         // the chest he opens (ww_puppet.inc)
#include "d/actor/d_a_obj_swchain.h"  // TP's chain switches (ww_sw_swchain.inc)
#include "d/actor/d_a_obj_yobikusa.h"  // TP's call grass (ww_whistle.inc)
#include "d/actor/d_a_npc_tk.h"        // TP's hawk (ww_whistle.inc)
#include "d/actor/d_a_e_gob.h"         // TP's Dangoro (ww_goroncatch.inc lab)
#include "d/actor/d_a_obj_gra2.h"      // TP's trail Gorons (ww_goroncatch.inc)
#include "d/actor/d_a_cow.h"       // TP's goats and cows (ww_goroncatch.inc)
#include "d/d_com_inf_actor.h"     // (dComIfGoat_GetThrow)
#include "f_op/f_op_actor_iter.h"  // (ww_whistle.inc lab)
// TP's clothes change as its menu does it (ww_body.inc lab)
#include "d/d_meter2_info.h"
#include "d/actor/d_a_tag_mhint.h"  // TP's Midna hint tags (ww_midnacall.inc)
#include "d/actor/d_a_midna.h"      // Midna's transform checks (ww_wolf.inc)
#include "d/d_meter2.h"
#include "d/d_meter2_draw.h"  // (TP's Z button alpha: ww_wolf.inc)
// ww/tp_wolf.cpp: Dusklight's Quick Transform setting (ww_wolf.inc)
namespace zm {
bool ww_quick_transform_on();
// ww/tp_wolf.cpp: Dusklight's Fast Iron Boots setting (ww_bootswater.inc).
bool ww_fast_iron_boots_on();
}  // namespace zm
// TP's Master Sword pedestals (ww_cs_pedestal.inc)
#include "d/actor/d_a_tag_Lv6Gate.h"
#include "d/actor/d_a_tag_kmsg.h"
// Argorok: TP's Clawshot hang on him (ww_hookactor.inc)
#include "d/actor/d_a_b_dr.h"
#include "d/actor/d_a_e_ph.h"   // Peahats (dev trace)
#include "d/actor/d_a_grass.h"  // TP's grass (lab ZM_DEV_GRASS)
#include "d/actor/d_grass.h"
#include "d/d_camera.h"        // the miniboss lab steering (ww_mini_lab.inc)
#include "d/actor/d_a_e_mk.h"  // Ook (ww_mini_lab.inc)
#include "d/actor/d_a_e_dt.h"  // the Deku Toad (ww_mini_lab.inc)
#include "d/actor/d_a_b_tn.h"  // Darknut (ww_mini_lab.inc)
#include "ww/zm_charm.hpp"  // the bosses' own fight counters (ww_mini_lab.inc)
#include <sys/stat.h>
#include "hooks.hpp"
#include "ww/sound.hpp"
#include "ww/bridge.hpp"
#include "ww/resources.hpp"
#include "ww/particle_tu.hpp"
#include "ww/ww_lockon_camera.hpp"
#include "ww/battle_music.hpp"
#include "dev.hpp"
#include "ww/zm_ww_ring.hpp"

// tww's version switches, for the USA release (GZLE01) that Wind Waker HD is
// based on. TP's `VERSION` means something else; from here on this file is Wind
// Waker code only.
#undef VERSION
#define VERSION_DEMO 0
#define VERSION_JPN 1
#define VERSION_USA 2
#define VERSION_PAL 3
#define VERSION VERSION_USA
#undef VERSION_SELECT
#define VERSION_SELECT(DEMO, JPN, USA, PAL) (USA)
#undef DEMO_SELECT
#define DEMO_SELECT(DEMO, RETAIL) (RETAIL)

namespace zm {
// link/hd_link.cpp (ww_lantern.inc)
void lantern_light_set(bool on, const float* flame, const float* at);
// link/hd_link.cpp (ZM_DEV_MATDUMP)
void dev_mat_dump(J3DModelData* data, const char* who);
}  // namespace zm
namespace ww {
#include "ww/compat/ww_only.inc"
#include "ww/compat/ww_engine.inc"
#include "ww/compat/ww_anim.inc"
#include "ww/compat/ww_face.inc"
// GF calls and rebuilt display lists (his aim sight, his item actors)
#include "ww/compat/ww_gx.inc"
// WW's boomerang (ww::daBoomerang_c), before the player uses it
#include "ww/tww/include/d_a_boomerang.h"
// WW's arrow (ww::daArrow_c), before the player uses it
#include "ww/tww/include/d_a_arrow.h"
// WW's hookshot (ww::daHookshot_c), before the player uses it
#include "ww/tww/include/d_a_hookshot.h"
// ww_grab.inc: TP Link's lift rule
bool zm_ww_liftable(daPy_lk_c* link, fopAc_ac_c* actor);
// ww_grab.inc: TP's carry classes as WW's status bits
BOOL zm_grab_stts(fopAc_ac_c* actor, u32 ww_mask);
// ww_grab.inc: TP Link lifts heavy loads without gloves
bool zm_grab_no_glove(fopAc_ac_c* actor);
// ww_grab.inc: TP's heavy load in WW's heavy carry pose
BOOL zm_grab_special_heavy(daPy_lk_c* link);
// ww_grab.inc: TP's carry controls (Place / Throw)
BOOL zm_carry_next_action(daPy_lk_c* link);
// ww_grab.inc: TP's throw values
void zm_tp_grab_throw(daPy_lk_c* link, fopAc_ac_c* held);
f32 zm_carry_speed(daPy_lk_c* link, f32 speed);  // ww_grab.inc: TP's slow carry
// ww_bomb.inc: his bomb is TP's
fopAc_ac_c* zm_tp_bomb_create(daPy_lk_c* link, int btn);
// ww_bomb.inc: the bombs left of the item on button `btn`; one of them used;
// as many of his bombs out as TP allows (3, bomblings 2).
int zm_bomb_num(int btn);     // ww_bomb.inc
void zm_bomb_use(int btn);    // ww_bomb.inc
bool zm_bombs_full(int btn);  // ww_bomb.inc
// ww_bomb.inc: at the start of his execute, starts a queued bomb put-down.
void zm_bomb_put_start(daPy_lk_c* link);  // ww_bomb.inc
f32 zm_tp_bomb_damage();  // ww_bomb.inc: TP's bomb damage on him
// ww_sw_swchain.inc: R takes a TP chain switch
bool zm_swchain_check(daPy_lk_c* link);
// ww_whistle.inc: A picks a reed of TP's call grass
bool zm_whistle_check(daPy_lk_c* link);
// ww_cs_handoff.inc: X / Y shows a TP trade item (TP orderTalk)
bool zm_trade_talk(daPy_lk_c* link);
// ww_goroncatch.inc: TP's Goron side move / "Grab" catch
bool zm_goroncatch_check(daPy_lk_c* link);
// ww_cs_pedestal.inc: TP's "Strike" at the Master Sword pedestal
bool zm_pedestal_check(daPy_lk_c* link);
// ww_cs_pedestal.inc: his shield on his back with his sword out (TP)
bool zm_shield_back(daPy_lk_c* link);
// ww_cs_pedestal.inc: TP's "Strike" shown this frame (not WW's jump label)
bool zm_pedestal_strike();
// ww_sw_turn.inc: TP's push/pull wall within reach
bool zm_push_wall_near(daPy_lk_c* link);
BOOL zm_freeze_check(daPy_lk_c* link);  // ww_freezefire.inc: TP's freezing ice
// ww_freezefire.inc: TP's ice blows
BOOL zm_freeze_hit(daPy_lk_c* link, int spl);
// ww_freezefire.inc: a TP hit of ice material (dCcD_MTRL_ICE).
bool zm_tp_ice_hit(::dCcD_GObjInf* g);   // ww_freezefire.inc
bool zm_tp_fire_hit(::dCcD_GObjInf* g);  // ww_freezefire.inc: TP's fire blows
bool zm_tp_elec_hit(::dCcD_GObjInf* g);  // ww_elec.inc: TP's electric blows
// ww_elec.inc, his electric damage as TP's procElecDamage runs it: its event
// (as TP orders it); its start (returns the time held); its end (0 thrown, 1
// he stands again, 2 he swims again); its start while swimming.
bool zm_elec_event(daPy_lk_c* link);             // ww_elec.inc
s16 zm_elec_start(daPy_lk_c* link, bool sword);  // ww_elec.inc
int zm_elec_end(daPy_lk_c* link);                // ww_elec.inc
void zm_elec_swim(daPy_lk_c* link);              // ww_elec.inc
// ww_ledge.inc: no ledge catch from a slide (TP)
BOOL zm_tp_hang_catch(daPy_lk_c* link, f32 drop);
// ww_magne.inc: X on a magnetic wall/ceiling falls off immediately (TP)
bool zm_magne_boots_button(daPy_lk_c* link, u16 item_no);
#include "ww/tww/src/d_a_player_main.cpp"
#include "ww/tww/src/d_a_player.cpp"
// one translation unit with the player's
#define l_at_cps_src l_boomerang_at_cps_src
#include "ww/tww/src/d_a_boomerang.cpp"  // his boomerang actor
#undef l_at_cps_src
// what his arrows need from WW's engine, in TP's terms
#include "ww/compat/ww_arrow.inc"
#include "ww/tww/src/d_a_arrow.cpp"  // his arrows
// his magic arrows' WW effects (hosted: ww_actors.inc)
#include "ww/tww/include/d_a_arrow_iceeff.h"
#include "ww/tww/include/d_a_arrow_lighteff.h"
#include "ww/tww/src/d_a_arrow_iceeff.cpp"
// (the ice effect's has the same name, same TU)
#define CheckCreateHeap lighteff_CheckCreateHeap
#include "ww/tww/src/d_a_arrow_lighteff.cpp"
#undef CheckCreateHeap
#include "ww/compat/ww_hookshot.inc"  // his hookshot's chain draw (rebuilt)
// one translation unit with the player's
#define l_at_cps_src l_hookshot_at_cps_src
#include "ww/tww/src/d_a_hookshot.cpp"  // his hookshot
#include "ww/compat/ww_hookhang.inc"  // his hookshot hang (TP Clawshot puzzles)
// TP's Clawshot on actors: Peahats, Argorok, pull switches
#include "ww/compat/ww_hookactor.inc"
#undef l_at_cps_src
// his Grappling Hook in TP (stand-ins, TP target search)
#include "ww/compat/ww_himo2_pre.inc"
// his Grappling Hook (hosted: ww_actors.inc)
#include "ww/tww/src/d_a_himo2.cpp"
#include "ww/compat/ww_himo2.inc"
// his grab / carry of TP actors (TP's force grab: hookshot catch)
#include "ww/compat/ww_grab.inc"
// his bombs: TP's bomb actors, WW handling and look
#include "ww/compat/ww_bomb.inc"
// TP's Lantern (TP Link's state, WW handling)
#include "ww/compat/ww_lantern.inc"
// TP's bottles (TP contents and rules, WW animations and look)
#include "ww/compat/ww_bottle.inc"
// TP's item show and shop drink (TP runs, WW poses)
#include "ww/compat/ww_cs_handoff.inc"
// TP's Magic Armor: rupees for hearts, drain, heavy when broke
#include "ww/compat/ww_magicarmor.inc"
#include "ww/compat/ww_bootswater.inc"  // TP's Iron Boots under water
// TP's Zora Armor under water: dive, swim freely
#include "ww/compat/ww_zoraswim.inc"
#include "ww/compat/ww_swimhook.inc"  // TP's Clawshot while swimming
#include "ww/compat/ww_magne.inc"     // TP's Iron Boots on magnets
// TP's Slingshot (TP model and seed, WW bow moves)
#include "ww/compat/ww_sling.inc"
// TP's Fishing Rod (TP rod actor and rules, WW poses)
#include "ww/compat/ww_rod.inc"
// TP's Spinner (TP spinner actor and rules, WW stance)
#include "ww/compat/ww_spinner.inc"
#include "ww/compat/ww_sand.inc"      // TP's quicksand
#include "ww/compat/ww_ironball.inc"  // TP's Ball and Chain
#include "ww/compat/ww_crod.inc"      // TP's Dominion Rod
#include "ww/compat/ww_sw_turn.inc"   // TP's turning switches (push/pull keep)
#include "ww/compat/ww_sw_pushblock.inc"  // TP's push blocks (lab spawn/trace)
#include "ww/compat/ww_climb.inc"  // ledges above WW's reach: a hop and climb
#include "ww/compat/ww_knock.inc"  // knock-back from TP hits: TP's speed cap
// TP takes his sword: gone from his hand (TP rule)
#include "ww/compat/ww_tpequip.inc"
// TP's Deku Baba catch: drawn held at the waist
#include "ww/compat/ww_dkcaught.inc"
// TP's ledge catch rule walking / sliding off an edge
#include "ww/compat/ww_ledge.inc"
// his tunics for TP's armours (optional packs)
#include "ww/compat/ww_clothes.inc"
#include "ww/compat/ww_sw_monkey.inc"   // TP's monkey chain (Obj_sw type 8)
#include "ww/compat/ww_sw_swchain.inc"  // TP's chain switches (grab and pull)
#include "ww/compat/ww_freezefire.inc"  // TP's freezing and burning (WW look)
#include "ww/compat/ww_elec.inc"        // TP's electric damage (WW's shock)
// TP's sword rules: Ending Blow, spin reach (TP rules, WW poses)
#include "ww/compat/ww_swordskill.inc"
// TP's ice leaf snowboarding (TP rides, WW stance)
#include "ww/compat/ww_board.inc"
// TP's roll rules for TP's actors (checkFrontRoll, rollPlayerCrash)
#include "ww/compat/ww_tproll.inc"
// TP's pressed damage (Deku Toad): WW down on his back while TP holds him
#include "ww/compat/ww_pressed.inc"
// TP's sumo (TP wrestles, WW poses, optional sumo body)
#include "ww/compat/ww_sumo.inc"
// TP's call grass and hawk (TP runs, WW poses)
#include "ww/compat/ww_whistle.inc"
// TP's Goron / goat catch (TP runs, WW poses)
#include "ww/compat/ww_goroncatch.inc"
// TP's boss / miniboss demos (TP runs, WW draw, stance, cheer, look up)
#include "ww/compat/ww_cs_boss.inc"
// TP's scripted cutscenes: lab tools (PLAYEVT / CSEVT / CSAUTOA)
#include "ww/compat/ww_cs_scripted.inc"
// the Hero's Shade lessons (TP runs, WW poses)
#include "ww/compat/ww_cs_shade.inc"
// TP's duel / boss demos as WW poses, lab previews (CSDEMO / CSPOSE)
#include "ww/compat/ww_cs_duel.inc"
#include "ww/compat/ww_lkd.inc"  // WW demo animations by name (lkd/<name>.bck)
// TP's Master Sword pedestal, sword / rod revive (TP runs, WW poses)
#include "ww/compat/ww_cs_pedestal.inc"
#include "ww/compat/ww_horse.inc"  // TP's Epona (TP rides, WW drawn on her)
// TP's transformation to the wolf and back (TP runs, WW poses + colour)
#include "ww/compat/ww_wolf.inc"
// TP's twilight gates: pulled in (TP runs, WW pose)
#include "ww/compat/ww_twgate.inc"
// TP's death: WW death animations (TP runs game over, WW poses)
#include "ww/compat/ww_dead.inc"
// TP's cutscene / sumo face expressions on WW Link
#include "ww/compat/ww_cs_face.inc"
#include "ww/compat/ww_puppet.inc"  // WW Link drawn in TP's events
// TP's story cannons (Fyer's, the Sky Cannon)
#include "ww/compat/ww_cannon.inc"
// lab tools for the boss fight tests (ZM_DEV_BOSSFILE)
#include "ww/compat/ww_boss_lab.inc"
// TP's throw damage (rolling Gorons...): WW's large damage
#include "ww/compat/ww_throwdmg.inc"
// TP's light and ice switches (lab spawn/trace)
#include "ww/compat/ww_sw_swlight.inc"
#include "ww/compat/ww_actors.inc"  // hosts his item actors
#include "ww/compat/ww_statics.inc"
// his head turn toward his talk partner (TP's look target)
#include "ww/compat/ww_headturn.inc"
}  // namespace ww

#include "link/hd_link.hpp"
#include "JSystem/JKernel/JKRExpHeap.h"
#include "d/d_particle_copoly.h"
#include "ww/compat/ww_sw_swhit0.inc"  // TP's hit switch (lab spawn)
#include "ww/compat/ww_body.inc"
// his shadow: TP's real-time shadow with his WW models
#include "ww/compat/ww_shadow.inc"
// Switch Link: the runtime WW <-> TP Link swap
#include "ww/compat/ww_linkswitch.inc"
#include "ww/compat/ww_dekuleaf.inc"  // Deku Leaf lab (LEAFDROP tuning line)
// TP's Wooden Sword (TP's al_SWB toon-shaded, TP rules)
#include "ww/compat/ww_wood.inc"
// TP's wooden shields (TP model and burn rule, WW shield moves)
#include "ww/compat/ww_tpshield.inc"
// WW's parry against TP's enemies (WW moves, TP windows / cut types)
#include "ww/compat/ww_parry.inc"
// lab tools for the miniboss fight tests (ZM_DEV_MINIFILE)
#include "ww/compat/ww_mini_lab.inc"

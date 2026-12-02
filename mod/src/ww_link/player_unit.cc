// The Wind Waker player (zeldaret/tww daPy_lk_c, vendored under
// mod/third_party/tww) compiled into the mod inside namespace ww, bound to
// Dusklight's (TP's) engine through player_unit/.

#include <chrono>
#include <sys/stat.h>

#include "mod.h"  // before the game headers (fmt)
#include "ww_link/player_unit/engine/tp_engine_headers.h"
#include "ww_link/ww_items/heros_charm.h"  // (the boss lab's progress trace)
#include "JSystem/JKernel/JKRExpHeap.h"    // TP's game heap, for hosted actors
#include "d/d_bomb.h"  // TP's bombs (his bombs are TP's: bombs.inc)
// TP's chus (a yellow one fills the lantern: bottles.inc)
#include "d/actor/d_a_e_sm2.h"
// TP's shop drinks (its oil fills the lantern)
#include "d/actor/d_a_tag_ss_drink.h"
#include "d/d_insect.h"             // TP's worm let out of his bottle
#include "d/actor/d_a_tag_magne.h"  // TP's magnet surfaces (Iron Boots)
#include "d/actor/d_a_mg_rod.h"     // TP's fishing rod actor (fishing_rod.inc)
#include "d/actor/d_a_ni.h"         // TP's cucco (cucco_glide.inc)
#include "d/actor/d_a_spinner.h"    // TP's Spinner (spinner.inc)
#include "d/actor/d_a_obj_iceleaf.h"  // TP's ice leaf (snowboard.inc)
#include "d/actor/d_a_horse.h"        // TP's Epona (epona.inc)
#include "d/actor/d_a_npc_kolin.h"    // Colin's no-ride talk (epona.inc)
#include "d/d_camera.h"               // the boss lab steering (boss_lab.inc)
#include "d/actor/d_a_b_ob.h"         // (the boss lab: Morpheel)
#include "d/actor/d_a_b_ds.h"         // (the boss lab: Stallord)
#include "d/actor/d_a_b_yo.h"         // (the boss lab: Blizzeta)
#include "d/actor/d_a_e_hzelda.h"     // (the boss lab: Puppet Zelda)
#include "d/actor/d_a_b_gnd.h"        // (the boss lab: Ganondorf)
#include "d/actor/d_a_b_zant.h"       // (the boss lab: Zant)
#include "d/actor/d_a_b_mgn.h"        // (the boss lab: Beast Ganon)
#include "d/actor/d_a_b_gm.h"         // (the boss lab: Armogohma)
#include "m_Do/m_Do_controller_pad.h"
// TP's Dominion Rod light ball (dominion_rod.inc)
#include "d/actor/d_a_crod.h"
#include "d/actor/d_a_cstatue.h"       // its statues
#include "d/actor/d_a_demo_item.h"     // the item he gets (event_puppet.inc)
#include "d/actor/d_a_tbox.h"          // the chest he opens (event_puppet.inc)
#include "d/actor/d_a_obj_swchain.h"   // TP's chain switches (switch_chain.inc)
#include "d/actor/d_a_obj_yobikusa.h"  // TP's call grass (call_grass.inc)
#include "d/actor/d_a_npc_tk.h"        // TP's hawk (call_grass.inc)
#include "d/actor/d_a_e_gob.h"         // TP's Dangoro (goron_catch.inc lab)
#include "d/actor/d_a_obj_gra2.h"      // TP's trail Gorons (goron_catch.inc)
#include "d/actor/d_a_cow.h"           // TP's goats and cows (goron_catch.inc)
#include "d/d_com_inf_actor.h"         // (dComIfGoat_GetThrow)
#include "f_op/f_op_actor_iter.h"      // (call_grass.inc lab)
// TP's clothes change as its menu does it (body.inc lab)
#include "d/d_meter2_info.h"
#include "d/actor/d_a_tag_mhint.h"  // TP's Midna hint tags (midna_call.inc)
#include "d/actor/d_a_midna.h"  // Midna's transform checks (wolf_transform.inc)
#include "d/d_meter2.h"
#include "d/d_meter2_draw.h"  // (TP's Z button alpha: wolf_transform.inc)
// ww_link/tp_world/wolf_transform.cc: Dusklight's Quick Transform setting
// (wolf_transform.inc)
namespace zm {
bool WwQuickTransformOn();
// ww_link/tp_world/wolf_transform.cc: Dusklight's Fast Iron Boots setting
// (iron_boots_underwater.inc).
bool WwFastIronBootsOn();
}  // namespace zm
// TP's Master Sword pedestals (master_sword_pedestal.inc)
#include "d/actor/d_a_tag_Lv6Gate.h"
#include "d/actor/d_a_tag_kmsg.h"
// Argorok: TP's Clawshot hang on him (hookshot_on_actors.inc)
#include "d/actor/d_a_b_dr.h"
#include "d/actor/d_a_e_ph.h"   // Peahats (dev trace)
#include "d/actor/d_a_grass.h"  // TP's grass (lab ZM_DEV_GRASS)
#include "d/actor/d_grass.h"
#include "d/actor/d_a_e_mk.h"  // Ook (miniboss_lab.inc)
#include "d/actor/d_a_e_dt.h"  // the Deku Toad (miniboss_lab.inc)
#include "d/actor/d_a_b_tn.h"  // Darknut (miniboss_lab.inc)
#include "tp_player_hooks.h"
#include "ww_link/audio/sound.h"
#include "ww_link/tp_bridge.h"
#include "ww_link/resources.h"
#include "ww_link/particle_unit.h"
#include "ww_link/camera/lock_on_camera.h"
#include "ww_link/audio/battle_music.h"
#include "dev_tools/dev_tools.h"
#include "ww_link/ww_items/item_ring.h"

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
// hd_link.cc (lantern.inc)
void LanternLightSet(bool on, const float* flame, const float* at);
// hd_link.cc (ZM_DEV_MATDUMP)
void DevMatDump(J3DModelData* data, const char* who);
}  // namespace zm
namespace ww {
#include "ww_link/player_unit/engine/ww_only_engine.inc"
#include "ww_link/player_unit/engine/ww_engine_calls.inc"
#include "ww_link/player_unit/engine/anim_blend.inc"
#include "ww_link/player_unit/moves/face_anims.inc"
// GF calls and rebuilt display lists (his aim sight, his item actors)
#include "ww_link/player_unit/engine/item_actor_gx.inc"
// WW's boomerang (ww::daBoomerang_c), before the player uses it
#include "third_party/tww/include/d_a_boomerang.h"
// WW's arrow (ww::daArrow_c), before the player uses it
#include "third_party/tww/include/d_a_arrow.h"
// WW's hookshot (ww::daHookshot_c), before the player uses it
#include "third_party/tww/include/d_a_hookshot.h"
// grab_and_lift.inc: TP Link's lift rule
bool ZmWwLiftable(daPy_lk_c* link, fopAc_ac_c* actor);
// grab_and_lift.inc: TP's carry classes as WW's status bits
BOOL ZmGrabStts(fopAc_ac_c* actor, u32 ww_mask);
// grab_and_lift.inc: TP Link lifts heavy loads without gloves
bool ZmGrabNoGlove(fopAc_ac_c* actor);
// grab_and_lift.inc: TP's heavy load in WW's heavy carry pose
BOOL ZmGrabSpecialHeavy(daPy_lk_c* link);
// grab_and_lift.inc: TP's carry controls (Place / Throw)
BOOL ZmCarryNextAction(daPy_lk_c* link);
// grab_and_lift.inc: TP's throw values
void ZmTpGrabThrow(daPy_lk_c* link, fopAc_ac_c* held);
// grab_and_lift.inc: TP's slow carry
f32 ZmCarrySpeed(daPy_lk_c* link, f32 speed);
// bombs.inc: his bomb is TP's
fopAc_ac_c* ZmTpBombCreate(daPy_lk_c* link, int btn);
// bombs.inc: the bombs left of the item on button `btn`; one of them used;
// as many of his bombs out as TP allows (3, bomblings 2).
int ZmBombNum(int btn);     // bombs.inc
void ZmBombUse(int btn);    // bombs.inc
bool ZmBombsFull(int btn);  // bombs.inc
// bombs.inc: at the start of his execute, starts a queued bomb put-down.
void ZmBombPutStart(daPy_lk_c* link);  // bombs.inc
f32 ZmTpBombDamage();                  // bombs.inc: TP's bomb damage on him
// switch_chain.inc: R takes a TP chain switch
bool ZmSwchainCheck(daPy_lk_c* link);
// call_grass.inc: A picks a reed of TP's call grass
bool ZmWhistleCheck(daPy_lk_c* link);
// item_handoff.inc: X / Y shows a TP trade item (TP orderTalk)
bool ZmTradeTalk(daPy_lk_c* link);
// goron_catch.inc: TP's Goron side move / "Grab" catch
bool ZmGoroncatchCheck(daPy_lk_c* link);
// master_sword_pedestal.inc: TP's "Strike" at the Master Sword pedestal
bool ZmPedestalCheck(daPy_lk_c* link);
// master_sword_pedestal.inc: his shield on his back with his sword out (TP)
bool ZmShieldBack(daPy_lk_c* link);
// master_sword_pedestal.inc: TP's "Strike" shown this frame (not WW's jump
// label)
bool ZmPedestalStrike();
// switch_turn.inc: TP's push/pull wall within reach
bool ZmPushWallNear(daPy_lk_c* link);
// crawl_holes.inc: no wall collision at a TP crawl hole's mouth
void ZmCrawlHoleCollision(daPy_lk_c* link);
// crawl_holes.inc: TP's "Enter" at a crawl hole, A crawls in
bool ZmCrawlHoleCheck(daPy_lk_c* link);
// crawl_holes.inc: that crawl still on its way in (as R held, stick ahead)
bool ZmCrawlEntering();
// cucco_glide.inc: TP's cucco jump and glide in WW's ledge jump
void ZmCuccoJumpInit(daPy_lk_c* link);
bool ZmCuccoGlideFrame(daPy_lk_c* link);
void ZmCuccoGlidePre(daPy_lk_c* link);
bool ZmCuccoInHand(daPy_lk_c* link);
BOOL ZmFreezeCheck(daPy_lk_c* link);  // freeze_and_burn.inc: TP's freezing ice
// freeze_and_burn.inc: TP's ice blows
BOOL ZmFreezeHit(daPy_lk_c* link, int spl);
// freeze_and_burn.inc: a TP hit of ice material (dCcD_MTRL_ICE).
bool ZmTpIceHit(::dCcD_GObjInf* g);   // freeze_and_burn.inc
bool ZmTpFireHit(::dCcD_GObjInf* g);  // freeze_and_burn.inc: TP's fire blows
// electric_damage.inc: TP's electric blows
bool ZmTpElecHit(::dCcD_GObjInf* g);
// electric_damage.inc, his electric damage as TP's procElecDamage runs it: its
// event (as TP orders it); its start (returns the time held); its end (0
// thrown, 1 he stands again, 2 he swims again); its start while swimming.
bool ZmElecEvent(daPy_lk_c* link);             // electric_damage.inc
s16 ZmElecStart(daPy_lk_c* link, bool sword);  // electric_damage.inc
int ZmElecEnd(daPy_lk_c* link);                // electric_damage.inc
void ZmElecSwim(daPy_lk_c* link);              // electric_damage.inc
// ledge_catch.inc: no ledge catch from a slide (TP)
BOOL ZmTpHangCatch(daPy_lk_c* link, f32 drop);
// iron_boots_magnets.inc: X on a magnetic wall/ceiling falls off immediately
// (TP)
bool ZmMagneBootsButton(daPy_lk_c* link, u16 item_no);
#include "third_party/tww/src/d_a_player_main.cpp"
#include "third_party/tww/src/d_a_player.cpp"
// one translation unit with the player's
#define l_at_cps_src l_boomerang_at_cps_src
#include "third_party/tww/src/d_a_boomerang.cpp"  // his boomerang actor
#undef l_at_cps_src
// what his arrows need from WW's engine, in TP's terms
#include "ww_link/player_unit/ww_items/arrows.inc"
#include "third_party/tww/src/d_a_arrow.cpp"  // his arrows
// his magic arrows' WW effects (hosted: hosted_item_actors.inc)
#include "third_party/tww/include/d_a_arrow_iceeff.h"
#include "third_party/tww/include/d_a_arrow_lighteff.h"
#include "third_party/tww/src/d_a_arrow_iceeff.cpp"
// (the ice effect's has the same name, same TU)
#define CheckCreateHeap lighteff_CheckCreateHeap
#include "third_party/tww/src/d_a_arrow_lighteff.cpp"
#undef CheckCreateHeap
// his hookshot's chain draw (rebuilt)
#include "ww_link/player_unit/ww_items/hookshot_chain.inc"
// one translation unit with the player's
#define l_at_cps_src l_hookshot_at_cps_src
#include "third_party/tww/src/d_a_hookshot.cpp"  // his hookshot
// his hookshot hang (TP Clawshot puzzles)
#include "ww_link/player_unit/ww_items/hookshot_hang.inc"
// TP's Clawshot on actors: Peahats, Argorok, pull switches
#include "ww_link/player_unit/ww_items/hookshot_on_actors.inc"
#undef l_at_cps_src
// his Grappling Hook in TP (stand-ins, TP target search)
#include "ww_link/player_unit/ww_items/grappling_hook_pre.inc"
// his Grappling Hook (hosted: hosted_item_actors.inc)
#include "third_party/tww/src/d_a_himo2.cpp"
#include "ww_link/player_unit/ww_items/grappling_hook.inc"
// his grab / carry of TP actors (TP's force grab: hookshot catch)
#include "ww_link/player_unit/moves/grab_and_lift.inc"
// his bombs: TP's bomb actors, WW handling and look
#include "ww_link/player_unit/ww_items/bombs.inc"
// TP's Lantern (TP Link's state, WW handling)
#include "ww_link/player_unit/tp_items/lantern.inc"
// TP's bottles (TP contents and rules, WW animations and look)
#include "ww_link/player_unit/tp_items/bottles.inc"
// TP's item show and shop drink (TP runs, WW poses)
#include "ww_link/player_unit/cutscenes/item_handoff.inc"
// TP's Magic Armor: rupees for hearts, drain, heavy when broke
#include "ww_link/player_unit/tp_items/magic_armor.inc"
// TP's Iron Boots under water
#include "ww_link/player_unit/tp_items/iron_boots_underwater.inc"
// TP's Zora Armor under water: dive, swim freely
#include "ww_link/player_unit/tp_items/zora_armor_swim.inc"
// TP's Clawshot while swimming
#include "ww_link/player_unit/ww_items/hookshot_swimming.inc"
// TP's Iron Boots on magnets
#include "ww_link/player_unit/tp_items/iron_boots_magnets.inc"
// TP's Slingshot (TP model and seed, WW bow moves)
#include "ww_link/player_unit/tp_items/slingshot.inc"
// TP's Fishing Rod (TP rod actor and rules, WW poses)
#include "ww_link/player_unit/tp_items/fishing_rod.inc"
// TP's Spinner (TP spinner actor and rules, WW stance)
#include "ww_link/player_unit/tp_items/spinner.inc"
#include "ww_link/player_unit/tp_world/quicksand.inc"  // TP's quicksand
// TP's Ball and Chain
#include "ww_link/player_unit/tp_items/ball_and_chain.inc"
#include "ww_link/player_unit/tp_items/dominion_rod.inc"  // TP's Dominion Rod
// TP's turning switches (push/pull keep)
#include "ww_link/player_unit/tp_world/switch_turn.inc"
// TP's crawl holes (WW's crawl through their mouths)
#include "ww_link/player_unit/tp_world/crawl_holes.inc"
// TP's cucco glide (WW's ledge jump with a cucco in hand)
#include "ww_link/player_unit/tp_world/cucco_glide.inc"
// TP's push blocks (lab spawn/trace)
#include "ww_link/player_unit/tp_world/switch_push_blocks.inc"
// ledges above WW's reach: a hop and climb
#include "ww_link/player_unit/moves/high_ledge_climb.inc"
// knock-back from TP hits: TP's speed cap
#include "ww_link/player_unit/moves/knock_back.inc"
// TP takes his sword: gone from his hand (TP rule)
#include "ww_link/player_unit/moves/sword_taken_away.inc"
// TP's Deku Baba catch: drawn held at the waist
#include "ww_link/player_unit/tp_world/deku_baba_catch.inc"
// TP's ledge catch rule walking / sliding off an edge
#include "ww_link/player_unit/moves/ledge_catch.inc"
// his tunics for TP's armours (optional packs)
#include "ww_link/player_unit/moves/clothes.inc"
// TP's monkey chain (Obj_sw type 8)
#include "ww_link/player_unit/tp_world/switch_monkey_chain.inc"
// TP's chain switches (grab and pull)
#include "ww_link/player_unit/tp_world/switch_chain.inc"
// TP's freezing and burning (WW look)
#include "ww_link/player_unit/tp_world/freeze_and_burn.inc"
// TP's electric damage (WW's shock)
#include "ww_link/player_unit/tp_world/electric_damage.inc"
// TP's sword rules: Ending Blow, spin reach (TP rules, WW poses)
#include "ww_link/player_unit/moves/ending_blow.inc"
// TP's ice leaf snowboarding (TP rides, WW stance)
#include "ww_link/player_unit/tp_items/snowboard.inc"
// TP's roll rules for TP's actors (checkFrontRoll, rollPlayerCrash)
#include "ww_link/player_unit/moves/roll_rules.inc"
// TP's pressed damage (Deku Toad): WW down on his back while TP holds him
#include "ww_link/player_unit/tp_world/pressed_damage.inc"
// TP's sumo (TP wrestles, WW poses, optional sumo body)
#include "ww_link/player_unit/tp_world/sumo.inc"
// TP's call grass and hawk (TP runs, WW poses)
#include "ww_link/player_unit/tp_world/call_grass.inc"
// TP's Goron / goat catch (TP runs, WW poses)
#include "ww_link/player_unit/tp_world/goron_catch.inc"
// TP's boss / miniboss demos (TP runs, WW draw, stance, cheer, look up)
#include "ww_link/player_unit/cutscenes/boss_demos.inc"
// TP's scripted cutscenes: lab tools (PLAYEVT / CSEVT / CSAUTOA)
#include "ww_link/player_unit/cutscenes/scripted_cutscenes.inc"
// the Hero's Shade lessons (TP runs, WW poses)
#include "ww_link/player_unit/cutscenes/heros_shade_demos.inc"
// TP's duel / boss demos as WW poses, lab previews (CSDEMO / CSPOSE)
#include "ww_link/player_unit/cutscenes/duel_demos.inc"
// WW demo animations by name (lkd/<name>.bck)
#include "ww_link/player_unit/cutscenes/ww_demo_anims.inc"
// TP's Master Sword pedestal, sword / rod revive (TP runs, WW poses)
#include "ww_link/player_unit/cutscenes/master_sword_pedestal.inc"
// TP's Epona (TP rides, WW drawn on her)
#include "ww_link/player_unit/tp_world/epona.inc"
// TP's transformation to the wolf and back (TP runs, WW poses + colour)
#include "ww_link/player_unit/tp_world/wolf_transform.inc"
// TP's twilight gates: pulled in (TP runs, WW pose)
#include "ww_link/player_unit/tp_world/twilight_gates.inc"
// TP's death: WW death animations (TP runs game over, WW poses)
#include "ww_link/player_unit/moves/death.inc"
// TP's cutscene / sumo face expressions on WW Link
#include "ww_link/player_unit/cutscenes/cutscene_faces.inc"
// WW Link drawn in TP's events
#include "ww_link/player_unit/cutscenes/event_puppet.inc"
// TP's story cannons (Fyer's, the Sky Cannon)
#include "ww_link/player_unit/tp_world/cannons.inc"
// lab tools for the boss fight tests (ZM_DEV_BOSSFILE)
#include "ww_link/player_unit/lab/boss_lab.inc"
// TP's throw damage (rolling Gorons...): WW's large damage
#include "ww_link/player_unit/tp_world/throw_damage.inc"
// TP's light and ice switches (lab spawn/trace)
#include "ww_link/player_unit/tp_world/switch_light.inc"
// hosts his item actors
#include "ww_link/player_unit/ww_items/hosted_item_actors.inc"
#include "ww_link/player_unit/engine/deferred_statics.inc"
// his head turn toward his talk partner (TP's look target)
#include "ww_link/player_unit/moves/head_turn.inc"
}  // namespace ww

#include "hd_link.h"
#include "JSystem/JKernel/JKRExpHeap.h"
#include "d/d_particle_copoly.h"
// TP's hit switch (lab spawn)
#include "ww_link/player_unit/tp_world/switch_hit.inc"
#include "ww_link/player_unit/moves/body.inc"
// his shadow: TP's real-time shadow with his WW models
#include "ww_link/player_unit/moves/shadow.inc"
// Switch Link: the runtime WW <-> TP Link swap
#include "ww_link/player_unit/link_switch.inc"
// Deku Leaf lab (LEAFDROP tuning line)
#include "ww_link/player_unit/lab/deku_leaf_lab.inc"
// TP's Wooden Sword (TP's al_SWB toon-shaded, TP rules)
#include "ww_link/player_unit/tp_items/wooden_sword.inc"
// TP's wooden shields (TP model and burn rule, WW shield moves)
#include "ww_link/player_unit/tp_items/wooden_shields.inc"
// WW's parry against TP's enemies (WW moves, TP windows / cut types)
#include "ww_link/player_unit/moves/parry.inc"
// lab tools for the miniboss fight tests (ZM_DEV_MINIFILE)
#include "ww_link/player_unit/lab/miniboss_lab.inc"

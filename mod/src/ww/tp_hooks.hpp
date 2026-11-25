// The TP-side modules of WW Link (ww/tp_*.cpp: TP's own actors and procs
// hooked for him, and ww/ww_attention.cpp): their install_*_hooks entry points
// and the calls the rest of the mod makes into them, grouped by the file that
// defines each. The modules with a header of their own (zm_*.hpp) are not
// here.
//
// The player unit (ww/player_tu.cpp, ww/particle_tu.cpp and their
// ww/compat/*.inc parts) does not include this header: it keeps its own
// prototypes, because these declarations up front re-order its functions in the
// object (measured: 57 moved).
#ifndef ZELDAMIX_WW_TP_HOOKS_H_
#define ZELDAMIX_WW_TP_HOOKS_H_

#include "dolphin/types.h"
#include "mods/api.h"

class cCcD_GObjInf;
class daAlink_c;
class fopAc_ac_c;
struct cXyz;
struct Vec;

namespace zm {

// ww/tp_arrow.cpp
// Creates TP's arrow process for one of his arrows: his arrows are TP's arrow
// processes running WW's arrows.
fopAc_ac_c* tp_arrow_create(const cXyz* pos, int room_no);
// Deletes TP's arrow process when his arrow is gone.
void tp_arrow_delete(fopAc_ac_c* shell);
ModResult install_arrow_hooks(ModError* error);

// ww/tp_bomb.cpp
// TP's bomb explosion at `pos`, with WW's look (his bomb arrow's explosion).
void tp_bomb_explode_ww(const cXyz& pos);
ModResult install_bomb_hooks(ModError* error);

// ww/tp_boomerang.cpp
// Creates TP's Gale Boomerang process for his boomerang: his boomerang is TP's
// Gale Boomerang process running WW's boomerang.
fopAc_ac_c* tp_boomerang_create(const cXyz* pos, int room_no);
// After his boomerang ran: makes TP's Gale Boomerang follow it. Returns true
// when TP asked it to go.
bool tp_boomerang_sync(fopAc_ac_c* shell, u32 mode, bool returning);
// Something rides the gale (TP's WIND_CATCH).
bool tp_boomerang_carrying(fopAc_ac_c* shell);
// Clears what rides the gale (TP's WIND_CATCH) for a new throw.
void tp_boomerang_carry_reset(fopAc_ac_c* shell);
// TP's gale while it flies (after the shell follows).
void tp_boomerang_gale(fopAc_ac_c* shell);
// Sets up the lighting of TP's whirlwind model, as TP's draw does, without
// drawing it (its effects take their colors from it).
void tp_boomerang_gale_draw(fopAc_ac_c* shell);
// Deletes TP's process when his boomerang is gone.
void tp_boomerang_delete(fopAc_ac_c* shell);
ModResult install_boomerang_hooks(ModError* error);

// ww/tp_camera.cpp
ModResult install_camera_hooks(ModError* error);

// ww/tp_collect.cpp
// Installs the Collection screen's Switch Link button.
ModResult install_collect_hooks(ModError* error);

// ww/tp_dekuleaf.cpp
// One of the Deku Leaf gust's TP colliders.
bool leaf_gust_obj(const cCcD_GObjInf* o);
// The Deku Leaf gust as TP's winds: called by WW's code (port rules after WW
// sets its gust colliders) with the gust capsule's shape; fan_wind_sph: the
// burst sphere's.
void fan_wind_cps(const cXyz& start, const cXyz& end, f32 radius,
                  const cXyz& push);
void fan_wind_sph(const cXyz& center, f32 radius);
// The Deku Leaf's lab switches (called by tp_ring.cpp's X / Y meter hook).
void dekuleaf_lab();
// Installs the hooks of the Deku Leaf gust as TP's winds.
ModResult install_dekuleaf_hooks(ModError* error);

// ww/tp_fanfare.cpp
extern f32 g_zm_fanfare_gap;  // the FANGAP tuning line
void ww_fanfare_frame();
ModResult install_fanfare_hooks(ModError* error);

// ww/tp_fishing.cpp
ModResult install_fishing_hooks(ModError* error);

// ww/tp_goroncatch.cpp
ModResult install_goroncatch_hooks(ModError* error);

// ww/tp_grab.cpp
ModResult install_grab_hooks(ModError* error);

// ww/tp_guard.cpp
ModResult install_guard_hooks(ModError* error);

// ww/tp_hammer.cpp
// TP's no-continuous-hit rule for the Skull Hammer's shock (a target that
// refuses continuous hits is hit once while the shock touches it).
bool hammer_shock_blocks(const cCcD_GObjInf* at, const cCcD_GObjInf* tg);
// TP's statue ground shock at the Skull Hammer's smash.
void hammer_shock(const cXyz& ground);
// TP's statue ground shock timing (+ lab).
void hammer_frame(daAlink_c* link);

// ww/tp_hookactor.cpp
ModResult install_hook_actor_hooks(ModError* error);

// ww/tp_launch.cpp
ModResult install_launch_hooks(ModError* error);

// ww/tp_lift.cpp
// Installs the hooks that keep a held TP load's collider at TP Link's hold
// point.
ModResult install_lift_hooks(ModError* error);
// His grab moments as TP Link's flags.
void ww_lift_frame(daAlink_c* a);
// A TP carry object's type.
int tp_carry_type(fopAc_ac_c* actor);
void dev_carry_spawn(daAlink_c* link);  // lab: ZM_DEV_CARRY

// ww/tp_magicarrows.cpp
// His fire arrow's probe at `pos`: TP's torches light (lantern-type fire).
void fire_arrow_probe(const cXyz& pos);
// The fire arrows' probe reaches TP's torches only.
bool fire_probe_blocks(const cCcD_GObjInf* at, const cCcD_GObjInf* tg);
// WW's dKy_arrowcol_chg_on: WW's scene tint where an elemental arrow lands
// (`mode` 1 ice, 2 light, any other fire).
void arrow_tint_on(int mode);
// The fire arrows' torch probe and WW's arrow tint, once a frame.
void magic_arrows_frame();

// ww/tp_shade_lab.cpp
// Installs the Hero's Shade lesson hooks, then each lab hook only when its
// switch is set (lab only).
ModResult install_shade_lab_hooks(ModError* error);

// ww/tp_shade_text.cpp
// Registers the Hero's Shade's text overrides.
void install_shade_text();

// ww/tp_sumo.cpp
ModResult install_sumo_hooks(ModError* error);

// ww/tp_sw_ball.cpp
bool tp_switch_ball(fopAc_ac_c* actor);  // a ball switch's ball
// TP carries `actor` slowly (checkGrabSlowMoveActor).
bool tp_carry_slow(fopAc_ac_c* actor);
bool tp_bomb_player_made(fopAc_ac_c* actor);  // one of Link's own TP bombs
// What TP Link holds, for him to take.
fopAc_ac_c* tp_grab_take_back(fopAc_ac_c* ww_held);
void tp_grab_mirror(fopAc_ac_c* ww_held);  // TP Link's grab holds what he holds
// A ball switch's pedestal to put its ball on, into `pos`.
bool tp_force_put_pos(cXyz* pos);
// TP Link keeps what he holds through a handoff.
bool tp_grab_handover(fopAc_ac_c* ww_held);

// ww/tp_telescope.cpp
// WW's fopMsgStts_SCOPE_ACTIVE_e while his telescope view is open.
u8 telescope_scope_status();
// TP's Hawkeye stick look for his telescope view
bool telescope_look(s16* shape_y, s16* body_x);
// TP's camera pitch while his telescope view runs
void telescope_cam_x(s16* cam_x);
// He is hidden for his telescope view (TP Hawkeye's cut).
bool telescope_hides_link();
void telescope_draw();  // its WWHD frame, over TP's HUD
// WW's telescope view (wipe, scope status), once a frame.
void telescope_frame();
// Hooks dScope_c::draw, so that his telescope view draws under TP's HUD.
void install_telescope_hooks();

// ww/tp_throwdmg.cpp
ModResult install_throw_damage_hooks(ModError* error);

// ww/tp_voices.cpp
// Every other TP Link voice (tp_sumo.cpp's voice hook): true = handled (his WW
// voice played instead, or muted).
bool tp_voice_catch_all(daAlink_c* a, u32 tp_voice, s8 reverb, const Vec* pos);
// The same for TP Link's looping voices: true = muted.
bool tp_voice_level_catch_all(daAlink_c* a, u32 tp_voice);
void install_voice_se_hook();  // the same for those started as plain SEs

// ww/tp_wolf.cpp
// Dusklight's Quick Transform setting (R+Y) is on.
bool ww_quick_transform_on();
// Dusklight's Fast Iron Boots setting (ww_bootswater.inc).
bool ww_fast_iron_boots_on();
// After each of Link's frames.
void ww_wolf_frame(daAlink_c* a);
ModResult install_wolf_hooks(ModError* error);

// ww/ww_attention.cpp
ModResult install_attention_hooks(ModError* error);

}  // namespace zm

namespace ww {

// ww/tp_horse_story.cpp
// Lab helpers on TP's actors (Epona's story parts), every frame.
void zm_hstory_tp_lab(::daAlink_c* a);
// The pilot's stick this frame is the raw pad stick, not heading-relative.
extern bool g_zm_pad_raw;
// The pilot of an "auto" line: adds its buttons to `hold` and puts its stick,
// relative to Epona's heading, in hx / hy. False: no stick from it this frame.
bool zm_pad_auto(const char* name, unsigned& hold, float& hx, float& hy);

}  // namespace ww

#endif  // ZELDAMIX_WW_TP_HOOKS_H_

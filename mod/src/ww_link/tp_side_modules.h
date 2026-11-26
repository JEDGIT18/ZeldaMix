// The TP-side modules of WW Link (the .cc files in the folders of ww_link/:
// TP's own actors and procs hooked for him, and camera/lock_on_arrow.cc):
// their Install*Hooks entry points and the calls the rest of the mod makes
// into them, grouped by the file that defines each. The modules with a
// header of their own (audio/sound.h, audio/battle_music.h,
// camera/lock_on_camera.h, moves/parry.h, ww_items/heros_charm.h,
// ww_items/magic_meter.h, ww_items/item_ring.h,
// cutscenes/heros_shade_lessons.h) are not here.
//
// The player unit (ww_link/player_unit.cc, ww_link/particle_unit.cc and their
// .inc parts under ww_link/player_unit/) does not include this header: it keeps
// its own prototypes, because these declarations up front re-order its
// functions in the object (measured: 57 moved).
#ifndef ZELDAMIX_WW_LINK_TP_SIDE_MODULES_H_
#define ZELDAMIX_WW_LINK_TP_SIDE_MODULES_H_

#include "dolphin/types.h"
#include "mods/api.h"

class cCcD_GObjInf;
class daAlink_c;
class fopAc_ac_c;
struct cXyz;
struct Vec;

namespace zm {

// ww_link/ww_items/arrows.cc
// Creates TP's arrow process for one of his arrows: his arrows are TP's arrow
// processes running WW's arrows.
fopAc_ac_c* TpArrowCreate(const cXyz* pos, int room_no);
// Deletes TP's arrow process when his arrow is gone.
void TpArrowDelete(fopAc_ac_c* shell);
ModResult InstallArrowHooks(ModError* error);

// ww_link/ww_items/bombs.cc
// TP's bomb explosion at `pos`, with WW's look (his bomb arrow's explosion).
void TpBombExplodeWw(const cXyz& pos);
ModResult InstallBombHooks(ModError* error);

// ww_link/ww_items/boomerang.cc
// Creates TP's Gale Boomerang process for his boomerang: his boomerang is TP's
// Gale Boomerang process running WW's boomerang.
fopAc_ac_c* TpBoomerangCreate(const cXyz* pos, int room_no);
// After his boomerang ran: makes TP's Gale Boomerang follow it. Returns true
// when TP asked it to go.
bool TpBoomerangSync(fopAc_ac_c* shell, u32 mode, bool returning);
// Something rides the gale (TP's WIND_CATCH).
bool TpBoomerangCarrying(fopAc_ac_c* shell);
// Clears what rides the gale (TP's WIND_CATCH) for a new throw.
void TpBoomerangCarryReset(fopAc_ac_c* shell);
// TP's gale while it flies (after the shell follows).
void TpBoomerangGale(fopAc_ac_c* shell);
// Sets up the lighting of TP's whirlwind model, as TP's draw does, without
// drawing it (its effects take their colors from it).
void TpBoomerangGaleDraw(fopAc_ac_c* shell);
// Deletes TP's process when his boomerang is gone.
void TpBoomerangDelete(fopAc_ac_c* shell);
ModResult InstallBoomerangHooks(ModError* error);

// ww_link/camera/item_cameras.cc
ModResult InstallCameraHooks(ModError* error);

// ww_link/moves/link_switch_button.cc
// Installs the Collection screen's Switch Link button.
ModResult InstallCollectHooks(ModError* error);

// ww_link/ww_items/deku_leaf.cc
// One of the Deku Leaf gust's TP colliders.
bool LeafGustObj(const cCcD_GObjInf* o);
// The Deku Leaf gust as TP's winds: called by WW's code (port rules after WW
// sets its gust colliders) with the gust capsule's shape; FanWindSph: the
// burst sphere's.
void FanWindCps(const cXyz& start, const cXyz& end, f32 radius,
                const cXyz& push);
void FanWindSph(const cXyz& center, f32 radius);
// The Deku Leaf's lab switches (called by item_ring.cc's X / Y meter hook).
void DekuleafLab();
// Installs the hooks of the Deku Leaf gust as TP's winds.
ModResult InstallDekuleafHooks(ModError* error);

// ww_link/audio/item_get_fanfare.cc
extern f32 g_zm_fanfare_gap;  // the FANGAP tuning line
void WwFanfareFrame();
ModResult InstallFanfareHooks(ModError* error);

// ww_link/tp_items/fishing_rod.cc
ModResult InstallFishingHooks(ModError* error);

// ww_link/tp_world/goron_catch.cc
ModResult InstallGoroncatchHooks(ModError* error);

// ww_link/moves/forced_grab.cc
ModResult InstallGrabHooks(ModError* error);

// ww_link/moves/guard_query.cc
ModResult InstallGuardHooks(ModError* error);

// ww_link/ww_items/skull_hammer.cc
// TP's no-continuous-hit rule for the Skull Hammer's shock (a target that
// refuses continuous hits is hit once while the shock touches it).
bool HammerShockBlocks(const cCcD_GObjInf* at, const cCcD_GObjInf* tg);
// TP's statue ground shock at the Skull Hammer's smash.
void HammerShock(const cXyz& ground);
// TP's statue ground shock timing (+ lab).
void HammerFrame(daAlink_c* link);

// ww_link/ww_items/hookshot_on_actors.cc
ModResult InstallHookActorHooks(ModError* error);

// ww_link/tp_world/goron_launch.cc
ModResult InstallLaunchHooks(ModError* error);

// ww_link/moves/lift.cc
// Installs the hooks that keep a held TP load's collider at TP Link's hold
// point.
ModResult InstallLiftHooks(ModError* error);
// His grab moments as TP Link's flags.
void WwLiftFrame(daAlink_c* a);
// A TP carry object's type.
int TpCarryType(fopAc_ac_c* actor);
void DevCarrySpawn(daAlink_c* link);  // lab: ZM_DEV_CARRY

// ww_link/ww_items/magic_arrows.cc
// His fire arrow's probe at `pos`: TP's torches light (lantern-type fire).
void FireArrowProbe(const cXyz& pos);
// The fire arrows' probe reaches TP's torches only.
bool FireProbeBlocks(const cCcD_GObjInf* at, const cCcD_GObjInf* tg);
// WW's dKy_arrowcol_chg_on: WW's scene tint where an elemental arrow lands
// (`mode` 1 ice, 2 light, any other fire).
void ArrowTintOn(int mode);
// The fire arrows' torch probe and WW's arrow tint, once a frame.
void MagicArrowsFrame();

// ww_link/cutscenes/heros_shade_lab.cc
// Installs the Hero's Shade lesson hooks, then each lab hook only when its
// switch is set (lab only).
ModResult InstallShadeLabHooks(ModError* error);

// ww_link/cutscenes/heros_shade_text.cc
// Registers the Hero's Shade's text overrides.
void InstallShadeText();

// ww_link/tp_world/sumo.cc
ModResult InstallSumoHooks(ModError* error);

// ww_link/tp_world/switch_ball.cc
bool TpSwitchBall(fopAc_ac_c* actor);  // a ball switch's ball
// TP carries `actor` slowly (checkGrabSlowMoveActor).
bool TpCarrySlow(fopAc_ac_c* actor);
bool TpBombPlayerMade(fopAc_ac_c* actor);  // one of Link's own TP bombs
// What TP Link holds, for him to take.
fopAc_ac_c* TpGrabTakeBack(fopAc_ac_c* ww_held);
void TpGrabMirror(fopAc_ac_c* ww_held);  // TP Link's grab holds what he holds
// A ball switch's pedestal to put its ball on, into `pos`.
bool TpForcePutPos(cXyz* pos);
// TP Link keeps what he holds through a handoff.
bool TpGrabHandover(fopAc_ac_c* ww_held);

// ww_link/ww_items/telescope.cc
// WW's fopMsgStts_SCOPE_ACTIVE_e while his telescope view is open.
u8 TelescopeScopeStatus();
// TP's Hawkeye stick look for his telescope view
bool TelescopeLook(s16* shape_y, s16* body_x);
// TP's camera pitch while his telescope view runs
void TelescopeCamX(s16* cam_x);
// He is hidden for his telescope view (TP Hawkeye's cut).
bool TelescopeHidesLink();
void TelescopeDraw();  // its WWHD frame, over TP's HUD
// WW's telescope view (wipe, scope status), once a frame.
void TelescopeFrame();
// Hooks dScope_c::draw, so that his telescope view draws under TP's HUD.
void InstallTelescopeHooks();

// ww_link/tp_world/throw_damage.cc
ModResult InstallThrowDamageHooks(ModError* error);

// ww_link/audio/tp_link_voices.cc
// Every other TP Link voice (sumo.cc's voice hook): true = handled (his WW
// voice played instead, or muted).
bool TpVoiceCatchAll(daAlink_c* a, u32 tp_voice, s8 reverb, const Vec* pos);
// The same for TP Link's looping voices: true = muted.
bool TpVoiceLevelCatchAll(daAlink_c* a, u32 tp_voice);
void InstallVoiceSeHook();  // the same for those started as plain SEs

// ww_link/tp_world/wolf_transform.cc
// Dusklight's Quick Transform setting (R+Y) is on.
bool WwQuickTransformOn();
// Dusklight's Fast Iron Boots setting (iron_boots_underwater.inc).
bool WwFastIronBootsOn();
// After each of Link's frames.
void WwWolfFrame(daAlink_c* a);
ModResult InstallWolfHooks(ModError* error);

// ww_link/camera/lock_on_arrow.cc
ModResult InstallAttentionHooks(ModError* error);

}  // namespace zm

namespace ww {

// ww_link/tp_world/epona_story.cc
// Lab helpers on TP's actors (Epona's story parts), every frame.
void ZmHstoryTpLab(::daAlink_c* a);
// The pilot's stick this frame is the raw pad stick, not heading-relative.
extern bool g_zm_pad_raw;
// The pilot of an "auto" line: adds its buttons to `hold` and puts its stick,
// relative to Epona's heading, in hx / hy. False: no stick from it this frame.
bool ZmPadAuto(const char* name, unsigned& hold, float& hx, float& hy);

}  // namespace ww

#endif  // ZELDAMIX_WW_LINK_TP_SIDE_MODULES_H_

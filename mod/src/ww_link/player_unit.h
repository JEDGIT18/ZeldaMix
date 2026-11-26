// What WW Link's player translation unit (ww_link/player_unit.cc: tww's player
// and ZeldaMix's .inc parts under ww_link/player_unit/, most of them inside
// namespace ww)
// exports to the rest of the mod, grouped by the .inc file that defines it.
// Only TP types and forward declarations appear here, so a TP-side file can
// include it without WW's headers.
#ifndef ZELDAMIX_WW_LINK_PLAYER_UNIT_H_
#define ZELDAMIX_WW_LINK_PLAYER_UNIT_H_

#include "dolphin/mtx.h"
#include "dolphin/types.h"
#include "f_pc/f_pc_base.h"

class daAlink_c;
class fopAc_ac_c;
class J3DModel;
struct cXyz;

namespace ww {
class daPy_lk_c;
}  // namespace ww
namespace zm {
// his state for WW's lock-on camera (defined in body.inc and,
// with the same layout, in lock_on_camera.cc)
struct WwLockonPlayer;
}  // namespace zm

namespace zm {

// ww_link/player_unit/moves/body.inc
// Returns true while his bow (or hookshot) aim view is on, with its eye, centre
// and field of view in `*eye`, `*center`, `*fovy`, eased in from TP's `tp_*`.
bool WwBowCamera(const cXyz& tp_eye, const cXyz& tp_center, f32 tp_fovy,
                 cXyz* eye, cXyz* center, f32* fovy);
// His first-person bow view is on this frame.
bool WwBowCameraActive();
// The camera while the Hero's Shade's gift is held up (heros_shade_demos.inc).
bool WwShadeGiftCamera(cXyz* eye, cXyz* center, f32* fovy);
// WW Link's body; null while there is none.
ww::daPy_lk_c* WwBody();
// The lab setup (ZM_DEV_* switches: sword, items, lab enemies, cutscene labs).
// Called each frame Link is controllable.
void WwLabSetup(daAlink_c* alink);
// Makes WW Link's body for this daAlink_c (a new one for a new daAlink_c).
// False: no body (HD Link not loaded, or it failed to start; a failed start is
// retried only for the next daAlink_c).
bool WwBodyCreate(daAlink_c* alink);
// Runs one frame of WW Link onto daAlink_c. False: hand Link to TP's own code
// this frame.
bool WwBodyExecute(daAlink_c* alink);
// Draws WW Link in TP Link's place while TP's code runs him (the puppet).
// False: no body yet.
bool WwBodyPuppet(daAlink_c* alink);
// After TP's code ran Link, the body takes TP Link's pose so WW Link resumes
// from there.
void WwBodyFollow(daAlink_c* alink);
// TP's setForceGrab for him (ww_link/moves/forced_grab.cc): he catches `actor`.
bool WwForceGrab(fopAc_ac_c* actor, int ignore_event, int from_hookshot);
// His boomerang's hit spark for a hit its gale's wind delivered
// (ww_link/ww_items/boomerang.cc): at `enemy`'s eye, facing away from the
// boomerang at `from`.
void WwBoomerangHitMark(fopAc_ac_c* enemy, const cXyz& from);
// Fills `out` with his state for WW's lock-on camera; false when that camera is
// not his (aiming, events, ...).
bool WwReadLockonPlayer(WwLockonPlayer* out);
// His bombs' WW look: whether a bomb is his (by ID, or by address only: safe
// on any pointer); his model at TP's matrix with WW's fuse colour (frames_left:
// TP's fuse count); WW's fuse effect; WW's explosion; the bomb gone (its WW
// model and heap freed).
bool WwBombIsHis(fopAc_ac_c* bomb);
bool WwBombIsHisPtr(const void* p);
void WwBombDraw(fopAc_ac_c* bomb, f32 (*tp_base_mtx)[4] /* MtxP */,
                int frames_left);
void WwBombFuse(fopAc_ac_c* bomb);
void WwBombExplode(fopAc_ac_c* bomb);
void WwBombForget(fopAc_ac_c* bomb);
// WW Link's cl model; null while there is no body.
J3DModel* WwBodyModel();
// Draws one of his HD item models, lit like his body (HD Link's toon lighting).
void WwDrawHdItem(J3DModel* model);
// WW does not draw him now (first person, or TP's Hawkeye view).
bool WwBodyHidden();
// His Skull Hammer smash is winding up.
bool WwBodyHammerReady();
// His hand (TP's item joint, the `right` one or the left) while he holds TP's
// rod, into `out`.
bool WwRodItemMtx(bool right, Mtx out);
// His left hand while TP's hawk perches on it (TP's hawk procs), into `out`.
bool WwHawkHandMtx(Mtx out);
bool WwBodyOwnEvent();  // his own event (bottle use)
bool WwBodyOutOfAir();  // TP's air meter ran out (Iron Boots under water)
// TP's electric shock runs on him (electric_damage.inc): his death waits for
// its end.
bool WwBodyShockHoldsDeath();
void WwBodyShockWatch(daAlink_c* link, bool ww_ran);
void WwLanternDraw(daAlink_c* link);  // TP's Lantern in his hand / at his hip
// Draws his item actors and queues his WW effects (aiming dot, sword blur,
// particles).
void WwBodyDrawEffects();
// Fills `out` with up to `max` models to draw besides cl (hands, items,
// effects) and returns their count. update[i]: recalculate the model's matrices
// first; effect[i]: an unlit effect model.
int WwBodyDrawList(J3DModel** out, bool* update, bool* effect, int max);
// In his first-person bow view, the names of cl's materials to draw (his
// sleeves); null when not in that view.
const char* WwBodyFirstPersonMaterial();
// As WwBodyDrawList, for his first-person bow or hookshot view (0 when he
// holds neither).
int WwBodyDrawListFirstPerson(J3DModel** out, bool* update, bool* effect,
                              int max);
// Frees WW Link's body (only its memory: its scene state went with the old
// scene).
void WwBodyDestroy();

// ww_link/player_unit/lab/deku_leaf_lab.inc
// Lab: a new LEAFDROP line of the tuning file, applied to both Links.
void LeafLab(daAlink_c* link);

// ww_link/player_unit/tp_world/goron_catch.inc
// Lab (ZM_DEV_CATCHTRACE): traces thrown Gorons, each of Link's frames.
void WwGoroncatchDev();
// TP's Goron / goat catch procs run Link now.
bool WwGoroncatchTpRuns(daAlink_c* link);

// ww_link/player_unit/moves/link_switch.inc
// TP Link plays this save file (Switch Link).
bool LinkTpMode();
// Switch Link's state: a swap may happen now (Link stands on the ground, as of
// his last execute; the Collection screen greys its button otherwise); a swap
// is picked for the menu's close, and picking / unpicking it.
bool LinkSwitchAllowed();
bool LinkSwitchPending();
void LinkSwitchSetPending(bool on);
// Asks for a Switch Link swap, as picking the Collection screen's button.
void LinkSwitchDevRequest();
// At the top of Link's execute: the picked swap, once the menu is closed.
void LinkSwitchFrame(daAlink_c* link);
// At the end of Link's execute: whether a swap may happen (what the menu shows
// when it opens).
void LinkSwitchAfter(daAlink_c* link, const char* why);
// WW Link is posed in the Collection screen's preview now (not drawn in the
// world meanwhile).
bool LinkPreviewActive();
// The preview ends (the menu closed, or Link runs again): the body as it was.
void LinkPreviewEnd();
// TP's statusWindowExecute, each menu frame: true = WW Link posed for the
// preview.
bool LinkPreviewExecute(daAlink_c* a, const cXyz* pos, s16 angle);
// TP's statusWindowDraw: WW Link's models in the preview.
bool LinkPreviewDraw(daAlink_c* a);

// ww_link/player_unit/lab/miniboss_lab.inc
// Lab (ZM_DEV_MINIFILE, miniboss tests): the command file's lines on him, at
// the top of Link's frame.
void WwMiniLab(daAlink_c* link);

// ww_link/player_unit/moves/shadow.inc
// TP's real-time shadow cast by his models: list / effect / n as drawn with him
// (WwBodyDrawList); cl_drawn: cl was drawn this frame.
void WwBodyDrawShadow(daAlink_c* link, J3DModel** list, const bool* effect,
                      int n, bool cl_drawn);

// ww_link/player_unit/tp_items/wooden_shields.inc
// Lab (ZM_DEV_SHIELD and the timed shield switches), every frame of either
// Link.
void WwTpshieldLab(daAlink_c* link);
// His draw list with TP's wooden shields in place of the Hero's Shield.
void WwTpshieldDrawList(J3DModel** list, bool* update, bool* effect, int* n);
// Around each of his models' draw: a burning wooden shield darkened as TP does;
// true = changed (call again with `on` false after the draw).
bool WwTpshieldTint(daAlink_c* link, J3DModel* m, bool on);

// ww_link/player_unit/tp_world/call_grass.inc
// TP's own code runs Link through the call grass and the hawk now.
bool WwWhistleTpRuns(daAlink_c* link);

// ww_link/player_unit/tp_items/wooden_sword.inc
// His draw list with TP's Wooden Sword (TP's al_SWB, toon-shaded) in place of
// the Hero's Sword.
void WwWoodDrawList(J3DModel** list, bool* update, bool* effect, int* n);
// Lab (ZM_DEV_EQUIP=3): TP's Wooden Sword and Wooden Shield.
void WwWoodLab(daAlink_c* link);

}  // namespace zm

namespace ww {

// ww_link/player_unit/ww_items/hosted_item_actors.inc
// The share of TP's damage a hit by one of his items' TP processes does (its
// hit_damage_scale); < 0 when `shell` is not his.
f32 ZmShellDamageScale(fopAc_ac_c* shell);
// The gale of his boomerang's shell touched `touched` (may be null: then
// nothing happens).
void ZmBoomerangWindTouch(fopAc_ac_c* shell, fopAc_ac_c* touched);
// TP's damage check of a wind hit on one of his locked targets: his boomerang's
// attack power.
bool ZmBoomerangWindDamage(fopAc_ac_c* shell, fopAc_ac_c* enemy, u8* atp);
// His boomerang's TP process while it is out.
fopAc_ac_c* ZmBoomerangShell();
// TP's execute of a shell. False: not one of his (TP's code runs it).
bool ZmShellExecute(fopAc_ac_c* shell);
// TP's draw of a shell: draws its WW actor. False: not one of his (TP's code
// draws it).
bool ZmShellDraw(fopAc_ac_c* shell);
// After TP's execute of each TP arrow: a magic arrow combo on Epona runs WW's
// arrow with TP's.
void ZmHorseArrowAfter(fopAc_ac_c* tp);
// Every frame, after Link: his magic arrows on Epona (a nocked one TP put away
// goes; their effects run).
void ZmHorseArrowsFrame(bool puppet);
// His arrows and their magic effects go now (for the Hero's Shade's events).
int ZmDropArrowsNow();

// ww_link/player_unit/tp_items/snowboard.inc
// As ZmSumoTpVoice, while he rides TP's ice leaf: true = his WW voice played
// instead of TP Link's.
bool ZmBoardTpVoice(u32 tp_voice);

// ww_link/player_unit/lab/boss_lab.inc
// Lab (ZM_DEV_BOSSFILE): the part of the boss lab's file that TP Link runs
// without WW Link.
void WwLabBossTp(daAlink_c* a);

// ww_link/player_unit/tp_world/cannons.inc
// Queues TP's roll jump for WW Link (procZmRollJump).
void ZmRollJumpRequest(f32 h, f32 v, s16 angle);

// ww_link/player_unit/cutscenes/duel_demos.inc
// Lab: the tuning file's previews (CSARC, CSDEMO, CSCAM) and the parry lab.
void ZmCsduelLab(daAlink_c* a);

// ww_link/player_unit/cutscenes/scripted_cutscenes.inc
// Lab (ZM_DEV_CSAUTOA): TP event messages advance by themselves.
void ZmCsAutoa();

// ww_link/player_unit/tp_world/goron_catch.inc
// Where WW Link holds a caught Goron, goat or cow. ZmGcHold: where it is
// drawn, from `tp_pos` (weight 0) to over his hands (1); false while not held
// or before his hands are known. ZmGcHoldW: that weight. ZmGcHoldTurn:
// how far a held animal has turned with him in TP's throw. ZmGcHoldSpot:
// over his hands, whatever the weight. The rest: dev trace and lab switches.
s16 ZmGcHoldTurn(fopAc_ac_c* t);
void ZmGcTraceDrawn(fopAc_ac_c* t, const cXyz& root, f32 w);
f32 ZmGcHoldW(fopAc_ac_c* t);
bool ZmGcHoldSpot(fopAc_ac_c* t, cXyz* out);
bool ZmGcGoatDrawOn();
int ZmGcGoatFlyIn();
bool ZmGcHold(fopAc_ac_c* t, const cXyz& tp_pos, cXyz* out);

// ww_link/player_unit/moves/grab_and_lift.inc
// Where TP Link holds a load while he carries it (for its collider), into
// `out`.
bool ZmCarryTpHold(daPy_lk_c* link, fopAc_ac_c* held, cXyz* out);
// After his frame: his grab reset flags mirrored onto TP Link `tp`, and the put
// prompts objects asked for cleared.
void ZmGrabAfter(daAlink_c* tp, daPy_lk_c* link);

// ww_link/player_unit/ww_items/hookshot_on_actors.inc
// Sets the hook point's offset on actor `id` when his hookshot flies to or
// hangs on it; false for any other actor.
bool ZmHookActorSetOffset(fpc_ProcID id, const cXyz& off);
// TP's boss body hang from his Clawshot runs Link now.
bool ZmBosshangTpRuns(daAlink_c* link);

// ww_link/player_unit/tp_world/epona.inc
// TP's clawshot pull off Epona runs.
bool ZmHorsePulled(daAlink_c* a);
// Dev trace (HORSEDBG=2); `where` names the caller.
void ZmHorseTrace(const char* where);
// On Epona: his hookshot's chain.
void ZmHorseDraw();
// The WW arrow model drawn for TP arrow `tp`, shot from Epona.
J3DModel* ZmHorseArrowOf(fopAc_ac_c* tp);
// True when `tp` (may be null) is TP's boomerang thrown from Epona (its whole
// flight).
bool ZmHorseBoomOurs(fopAc_ac_c* tp);
// After TP's boomerang's execute: his WW boomerang's flight pose and trail.
void ZmHorseBoomExecute(fopAc_ac_c* tp);
// Before TP's draw of arrow or boomerang `tp`: TP Link's own on Epona drawn as
// his WW one. Returns TP's model with its scale in `keep_scale`, or null when
// TP's own is drawn.
J3DModel* ZmHorseShotHide(fopAc_ac_c* tp, cXyz* keep_scale);
// As ZmSumoTpVoice, on TP's Epona.
bool ZmHorseTpVoice(u32 tp_voice);
// TP Link on Epona throws or shoots TP's boomerang or arrows while he is drawn
// (they are drawn as his WW ones).
bool ZmHorseShotMode();
// Lab, each frame: the HORSE* tuning lines (HORSECAM: the camera on Epona's
// rider).
void ZmHorseLab(daAlink_c* a);
// TP's arrow shot in his first-person bow view on Epona: true while that view
// is on or just ended.
bool ZmHorseFpShot();
int ZmHorseArrowAim();  // dev: HORSEARROWAIM

// ww_link/player_unit/moves/parry.inc
// The parry chance shows this frame or the last.
bool ZmParryChanceShown();

// ww_link/player_unit/tp_world/quicksand.inc
// Lab (ZM_DEV_SANDTRACE): traces TP's sand / lava return.
void ZmSandTrace(daAlink_c* a);

// ww_link/player_unit/tp_items/spinner.inc
// At the start of TP Link's every frame: TP's spinner ride status and its keep
// made to agree.
void ZmSpinnerRideGuard(daAlink_c* a);

// ww_link/player_unit/tp_world/sumo.inc
// TP Link's sumo voice -> his own WW voice, while TP's code wrestles for him.
// True: played (TP's is dropped).
bool ZmSumoTpVoice(u32 tp_voice);

// ww_link/player_unit/tp_world/throw_damage.inc
// Queues TP's throw for WW Link's large damage.
void ZmThrowDamageRequest(s16 angle, f32 h, f32 v, int damage, int any_time,
                          int kind);

// ww_link/player_unit/moves/roll_rules.inc
// TP's own code is about to run TP Link: his proc back from WW's roll.
void ZmTpRollRestore(daAlink_c* a);
// TP actors' guard question, for him.
bool ZmTpPlayerGuard();
// Whether WW Link swings the empty bottle now.
bool ZmTpBottleSwing();

// ww_link/player_unit/tp_world/wolf_transform.inc
// TP's wolf shell shrunk away on his way back.
extern bool g_zm_wolf_shell_off;
// As ZmSumoTpVoice, in TP's transformation.
bool ZmWolfTpVoice(u32 tp_voice);
// Lab (WOLFDBG=2): traces TP Link's place and his load through TP's change.
void ZmWolfTraceTp(daAlink_c* a);
// Runs orig (TP's handleQuickTransform) on TP Link with WW Link's state
// mirrored.
void ZmWolfQuick(daAlink_c* a, daPy_lk_c* b, void (*orig)(daAlink_c*));
// After his frame: TP's forced change (the Palace of Twilight's mist).
void ZmWolfAfterWw(daAlink_c* a, daPy_lk_c* b);

}  // namespace ww

#endif  // ZELDAMIX_WW_LINK_PLAYER_UNIT_H_

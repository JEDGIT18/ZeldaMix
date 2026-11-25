// Wind Waker engine calls whose shape differs from TP's, re-declared inside
// namespace ww so the player code's unqualified calls bind here first.
// Particles and sounds route through the mod's effects/sounds tables
// (sheets/effects.json, sheets/sounds.json): WW IDs are mapped to TP's own
// effects and sounds there; an unmapped ID plays nothing.
// Included in player_tu.cpp and particle_tu.cpp after ww_only.inc, inside
// namespace ww; it closes and reopens it where it declares functions of
// namespace zm.

// ---- collision world. WW: dComIfG_Bgsp() returns a pointer and a few queries
// have other shapes; this adapter gives the WW signatures over TP's dBgS. ----
class dBgS_ww {
 public:
  ::dBgS& bg() const { return ::dComIfG_Bgsp(); }
  bool LineCross(cBgS_LinChk* c) { return bg().LineCross(c); }
  f32 GroundCross(cBgS_GndChk* c) { return bg().GroundCross(c); }
  f32 RoofChk(dBgS_RoofChk* c) { return bg().RoofChk(c); }
  bool ChkPolySafe(const cBgS_PolyInfo& p) { return bg().ChkPolySafe(p); }
  bool ChkMoveBG(const cBgS_PolyInfo& p) { return bg().ChkMoveBG(p); }
  fopAc_ac_c* GetActorPointer(const cBgS_PolyInfo& p) {
    return bg().GetActorPointer(p);
  }
  fopAc_ac_c* GetActorPointer(int i) { return bg().cBgS::GetActorPointer(i); }
  operator ::dBgS&() const { return bg(); }
  // WW returns a pointer to the polygon's plane in the BG data (each call its
  // own); TP fills one in. A ring of planes, so the pointers WW keeps across
  // calls stay valid: one shared plane made WW's ledge check intersect the wall
  // with itself (the ledge top's plane overwrote the wall's: setFrontWallType
  // cM3d_3PlaneCrossPos failed, he climbed no ledges, user 2026-10-14).
  cM3dGPla* GetTriPla(const cBgS_PolyInfo& p) {
    static cM3dGPla s_pla[16];
    static unsigned s_next = 0;
    cM3dGPla* pla = &s_pla[s_next++ % 16];
    bg().GetTriPla(p, pla);
    return pla;
  }
  // WW's by-index lookup: light arrows against Puppet Ganon only (never in TP);
  // unused result
  cM3dGPla* GetTriPla(int, int) {
    static cM3dGPla s_pla;
    return &s_pla;
  }
  // WW's polygon group info (0x200: lava, where ice arrows make magma rock):
  // ice arrows only
  bool ChkGrpInf(const cBgS_PolyInfo&, u32) { return false; }
  bool GetTriPnt(const cBgS_PolyInfo& p, cXyz* a, cXyz* b, cXyz* c) {
    return bg().GetTriPnt(p, a, b, c);
  }
  // WW's attribute code read as TP's attribute 0. Only some codes mean the same
  // in both (4 grass, 6 lava); others differ (TP: 3 sinks Link, 11 slows him
  // like deep water, 13 snow; its arrows rebound off 2, 8, 10, 0xE), so WW code
  // that tests a surface gets TP's own test (tools/ww_port_patch.py).
  int GetAttributeCode(const cBgS_PolyInfo& p) { return bg().GetPolyAtt0(p); }
  s32 GetWallCode(const cBgS_PolyInfo& p) { return bg().GetWallCode(p); }
  int GetSpecialCode(const cBgS_PolyInfo& p) { return bg().GetSpecialCode(p); }
  int GetGroundCode(const cBgS_PolyInfo& p) { return bg().GetGroundCode(p); }
  int GetRoomId(const cBgS_PolyInfo& p) { return bg().GetRoomId(p); }
  s32 GetPolyColor(const cBgS_PolyInfo& p) { return bg().GetPolyColor(p); }
  s32 GetExitId(const cBgS_PolyInfo& p) { return bg().GetExitId(p); }
  // Where his hookshot sticks: TP's Clawshot rule
  // (daAlink_c::checkHookshotStickBG: the polygon's hookshot flag, as WW reads
  // it, and its BG allowing push/pull; Dusklight's super clawshot)
  u32 ChkPolyHSStick(const cBgS_PolyInfo& p) {
    if (::daAlink_c* link = ::daAlink_getAlinkActorClass()) {
      return link->checkHookshotStickBG(const_cast<cBgS_PolyInfo&>(p));
    }
    return bg().ChkPolyHSStick(p);
  }
  u32 GetMtrlSndId(const cBgS_PolyInfo& p) { return bg().GetMtrlSndId(p); }
  int GetGrpSoundId(const cBgS_PolyInfo& p) { return bg().GetGrpSoundId(p); }
  // WW link polygon index (ladders): none in TP data
  int GetLinkNo(const cBgS_PolyInfo&) { return 0; }
  // TP adds two flags (WW behaviour: false, false)
  void MoveBgCrrPos(const cBgS_PolyInfo& p, bool b, cXyz* pos, csXyz* ang,
                    csXyz* shape) {
    bg().MoveBgCrrPos(p, b, pos, ang, shape, false, false);
  }
  void MoveBgTransPos(const cBgS_PolyInfo& p, bool b, cXyz* pos, csXyz* ang,
                      csXyz* shape) {
    bg().MoveBgTransPos(p, b, pos, ang, shape);
  }
  template <class... A>
  fopAc_ac_c* PushPullCallBack(A&&... a) {
    return bg().PushPullCallBack(std::forward<A>(a)...);
  }
};
// WW's dComIfG_Bgsp(): a pointer to the one adapter.
inline dBgS_ww* dComIfG_Bgsp() {
  static dBgS_ww s_bgs;
  return &s_bgs;
}

// ---- particles: Wind Waker's own particle control (d_particle.h, JPA1; one
// instance in particle_tu.cpp, null until common.jpc is loaded). Wrappers as in
// tww's d_com_inf_game.h. ----
dPa_control_c* ww_particle_control();
// dev: first spawn of each ID
JPABaseEmitter* ww_particle_trace(u16 particle_id, JPABaseEmitter* emitter);

}  // namespace ww
namespace zm {
// ww/sound.cpp: plays WW sound effect `ww_se` (mDoAud_seStart).
void ww_sound(u32 ww_se, const Vec* pos, u32 param, s8 reverb);
// ww/sound.cpp: plays one of WW's lines for his voice type `ww_voice_id`
// (sheets/ww_voices.json); a new line cuts the one playing.
void ww_voice(u32 ww_voice_id, const Vec* pos, s8 reverb);
// The handle of his last voice line (0: none yet).
u32 ww_voice_handle();
// Stops every playing WW sound with that ID, or tied to that position.
void ww_se_stop_id(u32 id);
void ww_se_stop_pos(const Vec* pos);
// ww/battle_music.cpp: the miniboss theme's layers
void ww_bgm_sword_using(bool on);
// ww/battle_music.cpp: tells the battle music of his spin attack
// (mDoAud_bgmNowKaitengiri).
void ww_bgm_spin();
// ww/sound.cpp: keeps his sword, shield and boots types (and their states)
// for WW's sounds (mDoAud_setLink*Type).
void ww_audio_link_sword(s32 type, s32 state);
void ww_audio_link_shield(s32 type, s32 state);
void ww_audio_link_boots(s32 type);
// the Deku Leaf gust as TP's winds (ww/tp_dekuleaf.cpp; port rules after WW
// Sets its gust colliders)
void fan_wind_cps(const cXyz& start, const cXyz& end, f32 radius,
                  const cXyz& push);
void fan_wind_sph(const cXyz& center, f32 radius);
// ww/tp_hammer.cpp: TP's statue ground shock at the Skull Hammer's smash
void hammer_shock(const cXyz& ground);
// ww/particle_tu.cpp: the smash's whirl (WW JPABaseEmitter): not drawn (WWHD)
void hammer_whirl(void* emitter, MtxP mtx);
}  // namespace zm
namespace ww {

// His attacks' target groups in TP's numbering (tools/ww_port_patch.py): TP's
// other objects are group 0x10 (WW's 'vs other' bit 0x08 doesn't reach them);
// TP's own Link and arrow attacks set 0x08 | 0x10 (d_a_alink.cpp l_atCpsSrc
// 0x1B, d_a_arrow.cpp l_atCpsSrc 0x1B); all groups = TP's mask 0x1E (cCcD_ObjAt
// GetGrp).
constexpr u32 ZM_TP_AT_VS_OTHER = 0x18;
// His hookshot's reach: TP's Clawshot's (daAlinkHIO_hookshot_c0::m mMaxLength),
// which TP's Clawshot spots are spaced for; WW's hookshot reached 1500
// (tools/ww_port_patch.py) In Argorok's arena TP's reaches further and flies
// faster out and back (checkLv7BossRoom, d_a_alink_hook.inc:312, 481, 925-928,
// 945: mBoss* values); elsewhere WW's own shot and return (15 x 7 = 105 a
// frame, 9 x 7 = 63; TP 100, 150 / 60).
inline f32 zm_hookshot_range() {
  return ::daAlink_c::checkStageName("D_MN07A")
             ? ::daAlinkHIO_hookshot_c0::m.mBossMaxLength
             : ::daAlinkHIO_hookshot_c0::m.mMaxLength;
}
inline f32 zm_hookshot_shot_units() {
  return ::daAlink_c::checkStageName("D_MN07A")
             ? ::daAlinkHIO_hookshot_c0::m.mBossShootSpeed / 7.0f
             : 15.0f;
}
inline int zm_hookshot_return_units(bool carry) {
  if (!::daAlink_c::checkStageName("D_MN07A")) {
    return 9;
  }
  return int((carry ? ::daAlinkHIO_hookshot_c0::m.mBossStickReturnSpeed
                    : ::daAlinkHIO_hookshot_c0::m.mBossReturnSpeed) /
             7.0f);
}
#define ZM_HOOKSHOT_RANGE zm_hookshot_range()
// ww_hookactor.inc: the shot turns after the locked target (TP
// checkChaseHookshot)
bool zm_hookshot_chasing();
// All of TP's attack target groups (TP's mask, see ZM_TP_AT_VS_OTHER).
constexpr u32 ZM_TP_AT_GRP_ALL = 0x1E;

class daPy_lk_c;
// ww_body.inc
void zm_fp_arm_pose(daPy_lk_c* b, int joint_no, J3DTransformInfo* info,
                    Quaternion* quat);
// TP's Double Clawshot (ww_hookhang.inc): the hand the next shot leaves from -
// TP alternates hands at each hang (field_0x3020); his left hand is WW's own
// hookshot hand
inline bool g_zmHookRight = false;
bool zm_hook_double(daPy_lk_c* b);  // the Double Clawshot on his ready button
// Returns the joint the next hookshot shot leaves from: cl_RhandA or
// cl_LhandA.
inline int zm_hook_hand_jnt() {
  return g_zmHookRight ? 0x0C /* cl_RhandA */ : 0x08 /* cl_LhandA */;
}
// both hands grip a hookshot
void zm_double_hands(daPy_lk_c* b, u8* l_hand, u8* r_hand);
// TP's Lantern (ww_lantern.inc)
bool zm_lantern_in_hand(daPy_lk_c* b);  // lit and no WW item drawn
// its button pressed (-1: not the lantern)
int zm_lantern_button(daPy_lk_c* b, u8 btn);
void zm_lantern_put_away(daPy_lk_c* b);  // A "Put away" (TP: the lantern first)
// TP's bottles (ww_bottle.inc)
// its button pressed (-1: not a bottle)
int zm_bottle_button(daPy_lk_c* b, u8 btn);
// his own event (bottle use): not handed to TP Link
bool zm_own_event(daPy_lk_c* b);
// the lantern dipped into oil (TP: its bottle swing)
BOOL zm_lantern_scoop(daPy_lk_c* b);
// TP's Magic Armor (ww_magicarmor.inc)
// Returns whether the Magic Armor weighs him down (worn, out of rupees).
bool zm_magic_armor_heavy();
// ww_lantern.inc: items taken off X / Y go
void zm_item_unset_check(daPy_lk_c* b);
// ww_crod.inc: TP Link's held TP item put away (unless `keep`)
void zm_tp_item_clear(::daAlink_c* a, u8 keep);
// Returns whether WW HD's Magic Armor glow shows: TP's armour protects him.
bool zm_magic_armor_glow();
// setDamagePoint (port rule): deals his damage through TP Link's
// setDamagePoint.
void zm_damage_point(daPy_lk_c* b, f32 amount);
// Set while the damage dealt is TP's freezing ice (ww_freezefire.inc).
extern bool g_zmIceDamage;
// Returns whether the hit is a TP ice / fire blow (its AT material); false for
// null.
bool zm_tp_ice_hit(::dCcD_GObjInf* g);
bool zm_tp_fire_hit(::dCcD_GObjInf* g);
// Runs TP's Magic Armor rupee drain and its sounds, each frame he plays.
void zm_magic_armor_frame(daPy_lk_c* b);
// TP's Zora Armor under water (ww_zoraswim.inc)
// At the surface in WW's swim wait / move: offers A = Dive with the Zora
// Armor and dives on A. Always returns FALSE.
BOOL zm_zora_dive(daPy_lk_c* b);
void zm_zora_water_entry(daPy_lk_c* b);  // ww_zoraswim.inc
// From WW's changeSwimUpProc: runs TP's free swim under the surface. Returns
// -1 without the Zora Armor (WW's own swim).
int zm_zora_swim_up(daPy_lk_c* b);
// After his frame: puts him upright again once he no longer swims under the
// surface.
void zm_zora_tilt_guard(daPy_lk_c* b);
// TP's Iron Boots under water (ww_bootswater.inc)
// Guard TP Link's Z2Creature::framework against running twice in the same game
// frame (e.g. Spinner over quicksand, magnet boots in water).
inline void zm_z2link_framework_once(::daAlink_c* a, u32 map_info) {
  static u32 s_lastFrame = 0xFFFFFFFFu;
  const u32 now = u32(::g_Counter.mTimer);
  if (s_lastFrame == now) {
    return;
  }
  s_lastFrame = now;
  a->mVoiceReverbIntensity = ::dComIfGp_getReverb(fopAcM_GetRoomNo(a));
  a->mZ2Link.Z2Creature::framework(map_info, a->mVoiceReverbIntensity);
}
// changeSwimProc: with the boots he walks the bottom
BOOL zm_boots_no_swim(daPy_lk_c* b);
// the Iron Boots' sink touches the bottom (ww_bootswater.inc)
bool zm_boots_sink_land(daPy_lk_c* b);
// TP's Clawshot while swimming (ww_swimhook.inc)
// From WW's swim wait / move: TRUE when the Clawshot aim starts.
BOOL zm_swimhook_start(daPy_lk_c* b);
// only TP's water items under water
BOOL zm_boots_water_item_ok(daPy_lk_c* b, u8 btn);
void zm_boots_water_pre(daPy_lk_c* b);  // before his execute: water gravity
// after it: in/out, sink/float, air meter
void zm_boots_water_frame(daPy_lk_c* b);
bool zm_out_of_air();  // TP: drowned
// TP's Iron Boots on magnets (ww_magne.inc)
// Returns whether he is on a magnet (the Iron Boots holding him to it).
bool zm_magne_on();
// on a magnet or pulled to one: no flat ground
bool zm_magne_hold(daPy_lk_c* b);
void zm_magne_neck(daPy_lk_c* b);  // off the floor: no head look
// after his ground check: the magnet takes hold
void zm_magne_check(daPy_lk_c* b);
// at his CrrPos: on the surface instead
BOOL zm_magne_move(daPy_lk_c* b, const cXyz& start);
void zm_magne_concat(daPy_lk_c* b);  // setWorldMatrix: his model on the surface
// before his execute: an electromagnet's pull
void zm_magne_pull(daPy_lk_c* b);
// setNormalSpeedF: TP's cap at a strip's edge
f32 zm_magne_edge_speed(daPy_lk_c* b, f32 speed);
// setStickData: TP's stick on a magnet
s16 zm_magne_stick_angle(daPy_lk_c* b, s16 angle);
// ww_bootswater.inc: walking the bottom in the Iron Boots (TP
// FLG0_WATER_IN_MOVE)
bool zm_boots_water(daPy_lk_c* b);
void zm_bottle_insect_draw(daPy_lk_c* b);  // TP's larva / worm in his bottle
// HD Link's toon light (ww_body.inc): TP models shaded like him
J3DLightObj* zm_toon_light();
// TP's Slingshot as his bow (ww_sling.inc)
bool zm_sling_on(daPy_lk_c* b);  // the slingshot is in his hand
// setBowModel: TP's slingshot model instead
BOOL zm_sling_set_model(daPy_lk_c* b);
// the bow's animation, or TP's band one
J3DAnmTransform* zm_bow_item_anime(daPy_lk_c* b, u16 idx);
f32 zm_item_anim_frame(daPy_lk_c* b, f32 frame);  // its frame
// bind pose if the anim has too few joints
void zm_item_anim_entry(mDoExt_bckAnm& anm, J3DModelData* md, f32 frame);
// ledges above WW's reach (ww_climb.inc)
f32 zm_ledge_max(daPy_lk_c* b);
// small-jump limit: WW's 75, TP's 100 while carrying
f32 zm_step_max(daPy_lk_c* b);
// knock speed from a TP hit: TP's cap (ww_knock.inc)
void zm_knock_cap(daPy_lk_c* b);
// guard slips: TP's speed by attack class and slow-down (ww_knock.inc)
void zm_guard_slip_tp(daPy_lk_c* b);
// TP's Deku Baba catch: drawn lifted (ww_dkcaught.inc)
void zm_puppet_dkcaught_place(daPy_lk_c* b, ::daAlink_c* tp);
// TP has no sword equipped: none in his hand (ww_tpequip.inc)
void zm_sword_taken(daPy_lk_c* b);
// ww_climb.inc: at the start of his vertical jump to a ledge, works out how
// far the ledge is above WW's reach (the hop's extra height).
void zm_vjump_init(daPy_lk_c* b);
// Raises him for the hop over the jump animation.
void zm_vjump_rise(daPy_lk_c* b);
// Returns true where he must not fall on his own: during the hop, and pushing
// / pulling over a floor a little lower.
bool zm_no_auto_fall(daPy_lk_c* b);
// his tunic for TP's armours (ww_clothes.inc)
void zm_armour_tunic(daPy_lk_c* b);
void zm_bow_model_mtx(daPy_lk_c* b, MtxP hand);  // placed in his bow hand
u8 zm_bow_ammo(daPy_lk_c* b);                    // TP's arrows or seeds
BOOL zm_sling_make(daPy_lk_c* b);  // makeArrow: a seed, no WW arrow
// Returns whether the slingshot is in his hand with a seed loaded.
bool zm_sling_loaded(daPy_lk_c* b);
void zm_bow_draw_se(daPy_lk_c* b);  // draw sound: WW's bow or TP's slingshot
// released: TP's seed (FALSE: not the slingshot)
BOOL zm_sling_shoot(daPy_lk_c* b);
// another bow combo's button pressed (-1: not that case)
int zm_bow_button(daPy_lk_c* b, u8 btn);
// dev tuning (ZM_DEV_LANTERN_FILE SLING / SLINGSHOT)
extern f32 g_zmSlingMount[7];
extern f32 g_zmSlingShot[3];
extern f32 g_zmSlingPull;
// TP's Fishing Rod (ww_rod.inc)
bool zm_rod_out();  // TP's rod in his hand (its actor alive)
// TP's lantern or rod in his hand: Put away offered
bool zm_tp_item_in_hand(daPy_lk_c* b);
// its button pressed (-1: not the rod)
int zm_rod_button(daPy_lk_c* b, u8 btn);
bool zm_rod_put_away(daPy_lk_c* b);  // Put away: the rod first
extern f32 g_zmRodMount[6];          // dev tuning (ROD line)
// TP's Spinner (ww_spinner.inc)
// its button pressed (-1: not the Spinner)
int zm_spinner_button(daPy_lk_c* b, u8 btn);
void zm_spinner_hold(daPy_lk_c* b);  // after his execute: on the spinner
// setWorldMatrix: tilted with the spinner
void zm_spinner_concat(daPy_lk_c* b);
// TP's ice leaf snowboarding (ww_board.inc)
bool zm_board_check(daPy_lk_c* b);   // by the leaf: "Get on", A gets on
void zm_board_concat(daPy_lk_c* b);  // setWorldMatrix: on the leaf as TP Link
// TP's Epona (ww_horse.inc)
bool zm_horse_check(daPy_lk_c* b);   // by her: "Get on", A gets on
void zm_horse_concat(daPy_lk_c* b);  // setWorldMatrix: tilted with her
// execute, before his joints: TP's aim twist on her
void zm_horse_body(daPy_lk_c* b);
// TP's bow aim view on her (his first-person bow)
bool zm_horse_bow_subject(daPy_lk_c* b);
// lab HORSEAIM: 0 TP's camera, 1 WW's on-foot bow camera
int zm_horse_aim_view();
// his first-person hide held while TP's camera leaves his eyes
bool zm_horse_fp_hold();
// (that hold, the bow view over: nothing of him drawn)
bool zm_horse_fp_hold_after();
// on Epona his shield stays on his back (TP)
bool zm_horse_shield_back(daPy_lk_c* b);
// setCollision (port rule): on TP's horse procs only TP Link's colliders
bool zm_horse_no_collision(daPy_lk_c* b);
// checkFallCode (port rule "tp void drop"): TP's void-out drop
// (ww_horse_story.inc)
f32 zm_tp_void_drop();
// zm_puppet_leave: knocked off Epona -> WW large damage at TP's knock
// (ww_horse_story.inc)
bool zm_hstory_leave_large(daPy_lk_c* b);
// TP's Ball and Chain (ww_ironball.inc)
// Returns whether TP Link holds the Ball and Chain for him (its model made).
bool zm_ironball_out();
// his swing/throw pose mirrored (the ball in his right hand)
bool zm_ironball_mirror(daPy_lk_c* b);
// its button pressed (-1: not it)
int zm_ironball_button(daPy_lk_c* b, u8 btn);
// A "Put away": puts the ball away; false when it is not out.
bool zm_ironball_put_away(daPy_lk_c* b);
// held still: it blocks from the front (TP)
bool zm_ironball_blocks(daPy_lk_c* b);
BOOL zm_ironball_guard(daPy_lk_c* b);  // ... and took a blow
// after his execute: TP's ball from his hands
void zm_ironball_frame(daPy_lk_c* b);
extern f32 g_zmIbGrip[6], g_zmIbHold[6];  // dev tuning (IBGRIP / IBHOLD lines)
// TP's Dominion Rod (ww_crod.inc)
// Returns whether TP Link holds the Dominion Rod for him (its model made).
bool zm_crod_out();
int zm_crod_button(daPy_lk_c* b, u8 btn);  // its button pressed (-1: not it)
// A "Put away": puts the rod and its ball away; false when it is not out.
bool zm_crod_put_away(daPy_lk_c* b);
// setDoStatusBasic: A = Quit while it controls a statue
bool zm_crod_do_status(daPy_lk_c* b);
// TP's sword rules (ww_swordskill.inc): Ending Blow, spin reach
// setDoStatusBasic: A = Finish over a downed enemy
bool zm_cut_down_do_status(daPy_lk_c* b);
bool zm_cut_down_trigger(daPy_lk_c* b);  // A: the blow
void zm_spin_sphere(daPy_lk_c* b);       // his spin: TP's spin sphere too
// Turns TP's spin sphere off: the swing is over.
void zm_spin_sphere_off();
// WW's throw frame: TP's ball flies (false: not the rod)
bool zm_crod_throw(daPy_lk_c* b);
// after his execute: TP's rod and ball at his baton
void zm_crod_frame(daPy_lk_c* b);
J3DModel* zm_crod_model(daPy_lk_c* b);  // his baton, drawn with him
extern f32 g_zmCrodTip[3];              // dev tuning (CROD line)
// WW Link in TP's events (ww_puppet.inc)
// after TP Link's execute
void zm_puppet_frame(daPy_lk_c* b, ::daAlink_c* tp, f32 tp_speed);
// Returns whether he is the event puppet now (daPyProc_ZM_PUPPET_e); false
// for null.
bool zm_puppet_on(daPy_lk_c* b);
// setNeckAngle: his look in TP's events
bool zm_puppet_look(daPy_lk_c* b, cXyz* out);
// (ww_headturn.inc) his head to his talk partner
void zm_headturn_talk(daPy_lk_c* b, ::daAlink_c* tp, int proc);
// setNeckAngle: sideways limit (TP's while talking)
s16 zm_neck_max_h(daPy_lk_c* b, s16 ww);
// lab: ZM_DEV_MIDNACALL / MIDNACALL line
void zm_headturn_lab(::daAlink_c* alink, daPy_lk_c* body);
// (ww_midnacall.inc) TP's Z: Midna call (WW orderTalk)
bool zm_midna_ztalk(daPy_lk_c* b);
void zm_midna_tick(::daAlink_c* a);  // (ww_midnacall.inc) every frame he runs
extern f32 g_zmChestDist[2];         // dev tuning (CHESTDIST line)
// dev tuning (EYEUP line)
extern f32 g_zmItemEyeUp, g_zmTalkEyeUp, g_zmTalkPitch;
extern f32 g_zmItemGetUp, g_zmItemGetIn;  // dev tuning (ITEMGET line)
// TP's damage polygons (thorns, electric floors...): TP marks them with the
// polygon's light-argument bits 0x60 (daAlink_c::checkPolyDamage:
// dKy_pol_argument_get & 0x60), not WW's surface codes 9 / 0x16 (TP's attribute
// 0 numbers surfaces differently - Link's house floor read as WW's damage)
inline bool zm_tp_damage_poly_any(const cBgS_PolyInfo& p) {
  return ::dComIfG_Bgsp().ChkPolySafe(p) &&
         (::dKy_pol_argument_get(&p) & 0x60) != 0;
}
// ... except TP's freezing ice (attribute 0 8): TP freezes him there
// (ww_freezefire.inc), no flinch
inline bool zm_tp_damage_poly(const cBgS_PolyInfo& p) {
  return zm_tp_damage_poly_any(p) && ::dComIfG_Bgsp().GetPolyAtt0(p) != 8;
}
// TP's lava and void floors in WW's attribute codes (checkLavaFace): void =
// polygon argument 0x80 (daAlink_c::checkRestartRoom), lava = attribute 0 6;
// TP's attribute 0 8 is ICE, not WW's void - Snowpeak's frozen floors voided
// him out the moment he landed on them
inline int zm_tp_lava_void_code(const cBgS_PolyInfo& p) {
  if (!::dComIfG_Bgsp().ChkPolySafe(p)) {
    return 0;  // dBgS_Attr_NORMAL_e
  }
  if (::dKy_pol_argument_get(&p) & 0x80) {
    return 8;  // dBgS_Attr_VOID_e
  }
  return ::dComIfG_Bgsp().GetPolyAtt0(p) == 6 ? 6 : 0;  // dBgS_Attr_LAVA_e
}
// TP's quicksand (ww_sand.inc)
f32 zm_sand_sink();  // his model's depth in TP's sand (TP mSinkShapeOffset)
// after his execute: sinking, speed, swallowed
void zm_sand_frame(daPy_lk_c* b);
// setWorldMatrix: his model down into the sand
void zm_sand_concat(daPy_lk_c* b);
// hanging by the Double Clawshot: the held claw's hook
bool zm_hang_held_hook(daPy_lk_c* b, cXyz* hook);
// ww_hookshot.inc: its chain this frame
void zm_held_chain_entry(const cXyz& from, const cXyz& to);
// ww_hookhang.inc: up a vine wall onto TP's monkey bars
bool zm_climb_to_monkey_bars(daPy_lk_c* b);
class daBoomerang_c;
// ww_actors.inc: TP's flight through a wind-caught lock
bool zm_boomerang_hold_aim(daBoomerang_c* b, cXyz* target);
// ww_actors.inc: in TP's 10-frame hold
bool zm_boomerang_holding(daBoomerang_c* b);
// ww_actors.inc: a target reached
void zm_boomerang_reached(daBoomerang_c* b, const cXyz& pos);
// ww_actors.inc: TP's R lock
void zm_boomerang_r_lock(daBoomerang_c* b, const cXyz& sight, BOOL sight_bg);
// ww_actors.inc: a spot lock's position
cXyz* zm_boomerang_spot(daBoomerang_c* b, int i);
// ww_actors.inc: BG at a spot lock
bool zm_boomerang_spot_bg(daBoomerang_c* b, const cXyz& cross);
// ww_actors.inc: lock mark i is an R spot lock
bool zm_boomerang_mark_red(int i);

// WW's actor toon colours (tevStr mColorC0 shade / mColorK0 lit: the two ends
// of the toon ramp, set by WW's kankyo per actor; tools/ww_port_patch.py points
// the player code's reads here). TP lights actors with GX lights instead and
// has no such pair, so a fixed daylight one, matched by eye to Wind Waker HD:
// shade a slightly blue grey, lit white. Tints his particles and the toon
// smoke.
inline GXColorS10& zm_actor_c0() {
  static GXColorS10 c = {0x78, 0x78, 0x88, 0xFF};
  return c;
}
inline GXColor& zm_actor_k0() {
  static GXColor c = {0xFF, 0xFF, 0xFF, 0xFF};
  return c;
}

// clang-format off
#define ZM_PA_PARAMS                                                         \
  u16 particle_id, const cXyz* pos, const csXyz* angle = nullptr,             \
  const cXyz* scale = nullptr, u8 alpha = 0xFF,                              \
  dPa_levelEcallBack* p_call_back = nullptr, s8 setup_info = -1,             \
  const GXColor* p_prm_color = nullptr,                                      \
  const GXColor* p_env_color = nullptr,                                      \
  const cXyz* p_scale_2d = nullptr
#define ZM_PA_ARGS                                                           \
  particle_id, pos, angle, scale, alpha, p_call_back, setup_info,            \
  p_prm_color, p_env_color, p_scale_2d
// clang-format on
// WW's particle calls on WW's own particle control: null while it is not
// loaded; every emitter goes through ww_particle_trace.
inline JPABaseEmitter* dComIfGp_particle_set(ZM_PA_PARAMS) {
  dPa_control_c* pc = ww_particle_control();
  return ww_particle_trace(particle_id,
                           pc ? pc->setNormal(ZM_PA_ARGS) : nullptr);
}
inline JPABaseEmitter* dComIfGp_particle_setP1(ZM_PA_PARAMS) {
  dPa_control_c* pc = ww_particle_control();
  return ww_particle_trace(particle_id,
                           pc ? pc->setNormalP1(ZM_PA_ARGS) : nullptr);
}
inline JPABaseEmitter* dComIfGp_particle_setToon(ZM_PA_PARAMS) {
  dPa_control_c* pc = ww_particle_control();
  return ww_particle_trace(particle_id, pc ? pc->setToon(ZM_PA_ARGS) : nullptr);
}
// tww dComIfGp_particle_setBombSmoke: the bomb's smoke clouds, WW's bomb-smoke
// callback (d_particle.cpp)
inline JPABaseEmitter* dComIfGp_particle_setBombSmoke(
    u16 particle_id, const cXyz* pos, const csXyz* angle = nullptr,
    const cXyz* scale = nullptr, u8 alpha = 0xFF) {
  dPa_control_c* pc = ww_particle_control();
  return ww_particle_trace(
      particle_id,
      pc ? pc->setBombSmoke(particle_id, pos, angle, scale, alpha) : nullptr);
}
inline JPABaseEmitter* dComIfGp_particle_setToonP1(ZM_PA_PARAMS) {
  dPa_control_c* pc = ww_particle_control();
  return ww_particle_trace(particle_id,
                           pc ? pc->setToonP1(ZM_PA_ARGS) : nullptr);
}
inline JPABaseEmitter* dComIfGp_particle_setProjection(ZM_PA_PARAMS) {
  dPa_control_c* pc = ww_particle_control();
  return ww_particle_trace(particle_id,
                           pc ? pc->setProjection(ZM_PA_ARGS) : nullptr);
}
// no ship in TP
inline JPABaseEmitter* dComIfGp_particle_setShipTail(ZM_PA_PARAMS) {
  return nullptr;
}
#undef ZM_PA_PARAMS
#undef ZM_PA_ARGS
inline JPABaseEmitter* dComIfGp_particle_setSingleRipple(
    u16 particle_id, const cXyz* pos, const csXyz* angle = nullptr,
    const cXyz* scale = nullptr, u8 alpha = 0xFF) {
  dPa_control_c* pc = ww_particle_control();
  return ww_particle_trace(
      particle_id,
      pc ? pc->setSingleRipple(particle_id, pos, angle, scale, alpha)
         : nullptr);
}
inline void dComIfGp_particle_setStripes(u16 particle_id, const cXyz* pos,
                                         const csXyz* angle, const cXyz* scale,
                                         u8 a, u16 b) {
  if (dPa_control_c* pc = ww_particle_control()) {
    pc->setNormalStripes(particle_id, pos, angle, scale, a, b);
  }
}
// (fire arrow heat haze)
inline void dComIfGp_particle_setSimple(u16 particle_id, cXyz* pos,
                                        u8 alpha = 0xFF) {
  static const GXColor kWhite = {0xFF, 0xFF, 0xFF, 0xFF};
  if (dPa_control_c* pc = ww_particle_control()) {
    pc->setSimple(particle_id, pos, alpha, kWhite, kWhite, 0);
  }
}
// WW's ground-type puff (dPa_control_c::setSimpleLand: grass clippings on
// grass, water spray, else toon smoke), used by his Deku Leaf swing and Skull
// Hammer smash only; TP's attribute 4 is grass as WW's.
inline JPABaseEmitter* dComIfGp_particle_setSimpleLand(
    int code, const cXyz* pos, const csXyz* angle, f32 s1, f32 s2, f32 s3,
    dKy_tevstr_c* tev_str, int* id, int flag) {
  dPa_control_c* pc = ww_particle_control();
  JPABaseEmitter* e =
      pc ? pc->setSimpleLand(code, pos, angle, s1, s2, s3, tev_str, id, flag)
         : nullptr;
  ::zm::dev("WW ground puff: attribute {} -> particle {:#x}{}", code, *id,
            e ? "" : " (none)");
  return e ? ww_particle_trace(u16(*id), e) : nullptr;
}
inline void dComIfGp_particle_forceDeleteEmitter(JPABaseEmitter* emitter) {
  dPa_control_c::forceDeleteEmitter(emitter);
}
// WW's ground-attribute effect table (dPa_control_c::checkAtrCodeEffect: water
// splash, grass, else toon smoke) for setFootEffect: his roll's smoke trail,
// landing and grass/water steps (footstep dust on plain ground stays TP's,
// foot_dust in ww_body.inc; WW's setFootEffect makes none there).
inline s32 dComIfGp_particle_checkAtrCodeEffect(int code) {
  dPa_control_c* pc = ww_particle_control();
  return pc ? pc->checkAtrCodeEffect(code) : -1;
}
// WW's rain check for his wet drips (d_a_player_particle.inc): never.
inline BOOL dKyr_player_overhead_bg_chk() { return FALSE; }

// ---- audio -> ww/sound.cpp (Wind Waker's own sounds, played natively) ----
inline void mDoAud_seStart(u32 se, Vec* pos = nullptr, u32 param = 0,
                           s8 reverb = 0) {
  ::zm::ww_sound(se, pos, param, reverb);
}
inline void mDoAud_seDeleteObject(const cXyz* pos) {
  ::zm::ww_se_stop_pos(pos);
}
// WW's music: TP's plays on.
template <class... A>
inline void mDoAud_subBgmStart(A&&...) {}
template <class... A>
inline void mDoAud_subBgmStop(A&&...) {}
template <class... A>
inline void mDoAud_bgmStart(A&&...) {}
inline void mDoAud_setLinkShieldType(s32 type, s32 state) {
  ::zm::ww_audio_link_shield(type, state);
}
inline void mDoAud_setLinkSwordType(s32 type, s32 state) {
  ::zm::ww_audio_link_sword(type, state);
}
inline void mDoAud_setLinkBootsType(s32 type) {
  ::zm::ww_audio_link_boots(type);
}
// WW's boat: none in TP.
template <class... A>
inline void mDoAud_setLinkOnBoard(A&&...) {}
// ww/battle_music.cpp
inline void mDoAud_bgmSetSwordUsing(s32 on) {
  ::zm::ww_bgm_sword_using(on != 0);
}
// The baton's music mute: no baton in TP.
template <class... A>
inline void mDoAud_taktModeMute(A&&...) {}
template <class... A>
inline void mDoAud_taktModeMuteOff(A&&...) {}
inline void mDoAud_bgmNowKaitengiri() { ::zm::ww_bgm_spin(); }
// No WW main music plays here; the vowel is unused (ww_voice).
inline BOOL mDoAud_checkPlayingMainBgmFlag() { return FALSE; }
inline int mDoAud_getLinkVoiceVowel(s32) { return 0; }
// Wind Waker baton (tact): not in Twilight Princess.
inline int mDoAud_getTactDirection(int, int) { return 0; }
template <class... A>
inline void mDoAud_tact_reset(A&&...) {}
inline f32 mDoAud_tact_getBeatFrames() { return 30.0f; }
template <class... A>
inline void mDoAud_tact_setVolume(A&&...) {}
template <class... A>
inline void mDoAud_tact_ambientPlay(A&&...) {}
template <class... A>
inline void mDoAud_tact_setStickPos(A&&...) {}
template <class... A>
inline void mDoAud_tact_setBeat(A&&...) {}
template <class... A>
inline void mDoAud_tact_playArmSwing(A&&...) {}
template <class... A>
inline void mDoAud_tact_stopArmSwing(A&&...) {}
template <class... A>
inline void mDoAud_tact_play(A&&...) {}
template <class... A>
inline void mDoAud_tact_metronomePlay(A&&...) {}
template <class... A>
inline void mDoAud_tact_melodyPlay(A&&...) {}
template <class... A>
inline int mDoAud_tact_judge(A&&...) {
  return -1;
}
template <class... A>
inline int mDoAud_tact_getBeat(A&&...) {
  return 0;
}
template <class... A>
inline void mDoAud_tact_armSoundPlay(A&&...) {}

// ---- HUD button labels: WW dActStts_* -> TP dComIfG_ButtonStatus
// (sheets/buttons.json) ----
#include "gen/sheet_buttons.gen.hpp"
// Returns WW button label `ww_status` (dActStts_*) as TP's; unmapped: none.
inline u8 zm_tp_button_status(u8 ww_status) {
  for (const auto* row : zm::sheets::kButtonsAll) {
    if (row->ww_value_enum == ww_status) {
      return u8(row->tp_status_enum);
    }
  }
  return BUTTON_STATUS_NONE;
}
// WW's code also reads the labels back and compares them with its own values
// (the A-button roll checks for dActStts_ATTACK_e, talking for SPEAK...): reads
// map TP -> WW through the same rows.
inline u8 zm_ww_button_status(u8 tp_status) {
  for (const auto* row : zm::sheets::kButtonsAll) {
    if (u8(row->tp_status_enum) == tp_status) {
      return u8(row->ww_value_enum);
    }
  }
  return dActStts_BLANK_e;
}
inline u8 dComIfGp_getDoStatus() {
  return zm_ww_button_status(::dComIfGp_getDoStatus());
}
inline u8 dComIfGp_getRStatus() {
  return zm_ww_button_status(::dComIfGp_getRStatus());
}
inline u8 dComIfGp_getAStatus() {
  return zm_ww_button_status(::dComIfGp_getAStatus());
}
// (TP's "Lift" is emphasised: TP Link's
// setDoStatusEmphasys(BUTTON_STATUS_UNK_31) - ww_grab.inc zm_ww_liftable)
inline void dComIfGp_setDoStatus(u8 s) {
  ::dComIfGp_setDoStatus(
      zm_tp_button_status(s),
      s == dActStts_LIFT_e ? u8(::BUTTON_STATUS_FLAG_EMPHASIS) : u8(0));
}
// TP draws R's prompt only when emphasised (d_meter2: isRSetFlag(2)); TP Link's
// push-pull "Grab" always is (setWallGrabStatus(BUTTON_STATUS_GRAB,
// BUTTON_STATUS_FLAG_EMPHASIS))
inline void dComIfGp_setRStatus(u8 s) {
  ::dComIfGp_setRStatus(
      zm_tp_button_status(s),
      s == dActStts_GRAB_e ? u8(::BUTTON_STATUS_FLAG_EMPHASIS) : u8(0));
}
inline void dComIfGp_setAStatus(u8 s) {
  ::dComIfGp_setAStatus(zm_tp_button_status(s), 0);
}

// ---- Player status: WW's own words; flags whose TP reaction differs stay out
// of TP's (sheets/player_status.json) ----
#include "gen/sheet_player_status.gen.hpp"
// WW's player status words 0 and 1 as his code set them; TP's get only what
// the sheet lets through.
inline u32 g_zm_ww_status[2];
// Returns the WW flags of status word `word` kept out of TP's.
inline u32 zm_withheld_status(int word) {
  u32 mask = 0;
  for (const auto* row : zm::sheets::kPlayer_statusAll) {
    if (row->word_enum == word) {
      mask |= u32(row->ww_flag_enum);
    }
  }
  return mask;
}
// TP's flags standing in for withheld WW flags among f
inline u32 zm_tp_stand_in_status(int word, u32 f) {
  u32 tp = 0;
  for (const auto* row : zm::sheets::kPlayer_statusAll) {
    if (row->word_enum == word && (f & u32(row->ww_flag_enum))) {
      tp |= u32(row->tp_flag_enum);
    }
  }
  return tp;
}
// Sets / clears flags: his own words take every flag, TP's the rest and the
// stand-ins.
inline void dComIfGp_setPlayerStatus0(int p, u32 f) {
  g_zm_ww_status[0] |= f;
  ::dComIfGp_setPlayerStatus0(
      p, (f & ~zm_withheld_status(0)) | zm_tp_stand_in_status(0, f));
}
inline void dComIfGp_setPlayerStatus1(int p, u32 f) {
  g_zm_ww_status[1] |= f;
  ::dComIfGp_setPlayerStatus1(
      p, (f & ~zm_withheld_status(1)) | zm_tp_stand_in_status(1, f));
}
inline void dComIfGp_clearPlayerStatus0(int p, u32 f) {
  g_zm_ww_status[0] &= ~f;
  ::dComIfGp_clearPlayerStatus0(
      p, (f & ~zm_withheld_status(0)) | zm_tp_stand_in_status(0, f));
}
inline void dComIfGp_clearPlayerStatus1(int p, u32 f) {
  g_zm_ww_status[1] &= ~f;
  ::dComIfGp_clearPlayerStatus1(
      p, (f & ~zm_withheld_status(1)) | zm_tp_stand_in_status(1, f));
}
// The camera's attention status as WW reads it: WW's "first person reached"
// (dCamAttnStts_SUBJECT, which hides him: checkPlayerNoDraw) is TP's 0x20
// (daAlink_c::draw hides TP Link on it).
inline u32 dComIfGp_checkCameraAttentionStatus(int i, u32 f) {
  // (on Epona, his bow view just left: ww_horse.inc)
  if ((f & 0x2u) && zm_horse_fp_hold()) {
    return 0x2u;
  }
  // (TP's Hawkeye zoom view, which his telescope uses, reports only its own 8 -
  // WW's TELESCOPE_LOOK - not 0x20: the view sat inside his head; WW's subject
  // camera hides him there too)
  return ::dComIfGp_checkCameraAttentionStatus(
      i, (f & ~0x2u) | ((f & 0x2u) ? 0x28u : 0u));
}
// His code reads its own words back.
inline u32 dComIfGp_checkPlayerStatus0(int, u32 f) {
  return g_zm_ww_status[0] & f;
}
inline u32 dComIfGp_checkPlayerStatus1(int, u32 f) {
  return g_zm_ww_status[1] & f;
}

// ---- WW story flags: a WW-only store (they mean nothing in TP's save) ----
#include "ww/compat/ww_event_flags.inc"
}  // namespace ww
namespace zm {
// ww/bridge.cpp: WW's story flags in the WW-only store.
bool ww_event_bit(u16 flag);
void ww_set_event_bit(u16 flag, bool on);
}  // namespace zm
namespace ww {
inline BOOL dComIfGs_isEventBit(u16 f) { return ::zm::ww_event_bit(f); }
inline void dComIfGs_onEventBit(u16 f) { ::zm::ww_set_event_bit(f, true); }
inline void dComIfGs_offEventBit(u16 f) { ::zm::ww_set_event_bit(f, false); }
// WW's temporary bits: the same store, keyed with bit 15 flipped.
inline BOOL dComIfGs_isTmpBit(u16 f) {
  return ::zm::ww_event_bit(u16(f ^ 0x8000));
}

// ---- the WW body vs TP's player: engine calls that register Link go through
// daAlink_c ----
}  // namespace ww
namespace zm {
// WW body -> daAlink_c; any other actor unchanged
fopAc_ac_c* ww_tp_actor(const void* actor);
// TP's sword hit material for TP's equipped sword (Light Sword: light where
// TP's is)
u8 ww_tp_sword_mtrl();
// TP hit-sound type -> WW's (sheets/hit_sounds.json)
u8 ww_hit_se_from_tp(u8 tp_se);
// his attack's WW hit-sound type -> TP's (same sheet)
u8 ww_hit_se_to_tp(u8 ww_se);
// TP attack class -> WW's (sheets/attack_classes.json)
int ww_at_spl_from_tp(int tp_spl);
// one of his HD item models, lit like his body (ww_body.inc)
void ww_draw_hd_item(J3DModel* model);
// one of his HD effect models, unlit (ww_body.inc)
void ww_draw_hd_effect(J3DModel* model);
// a magic arrow's aura: not while the camera is inside it (ww_body.inc)
void ww_draw_arrow_aura(J3DModel* model, int type);
// an ice arrow crystal shard: not while the camera is inside it (ww_body.inc)
void ww_draw_ice_shard(J3DModel* model);
// a point within dist of the camera's eye (ww_body.inc)
bool ww_near_eye(const cXyz& p, f32 dist);
// TP's player as WW code sees it: daAlink_c -> WW body
fopAc_ac_c* ww_player(int idx);
// TP's slide rule
bool ww_tp_slide_ground(f32 normal_y, int ground_code, int special_code);
// TP's checkNoLandDamageSlidePolygon
bool ww_tp_no_land_dmg_poly(int att0, const cBgS_PolyInfo& gnd);
bool ww_link_active();  // WW Link's code ran Link this frame (hooks.cpp)
// link/hd_link.cpp: his eyes and brows not lifted toward the camera (his face
// under TP's sand)
extern bool g_faceLiftOff;
// ww/tp_telescope.cpp: WW fopMsgStts_SCOPE_ACTIVE_e while his telescope view is
// open
u8 telescope_scope_status();
// ww/tp_telescope.cpp: TP's Hawkeye stick look for his telescope view
bool telescope_look(s16* shape_y, s16* body_x);
// ww/tp_telescope.cpp: TP's camera pitch while his telescope view runs
void telescope_cam_x(s16* cam_x);
// ww/tp_telescope.cpp: he is hidden for his telescope view (TP Hawkeye's cut)
bool telescope_hides_link();
// ww/tp_charm.cpp: the Hero's Charm owned and worn (WW dComIfGs_isCollect(4,
// 1))
bool heros_charm_worn();
// its X / Y button pressed: toggles it (0), or -1 (not the charm)
int heros_charm_button(u8 btn);
// WW's mask on his head now (worn, WW Link, no TP demo actor: WW checkMaskDraw)
bool heros_charm_mask_shown();
// His boomerang is TP's Gale Boomerang process running WW's boomerang
// (ww/tp_boomerang.cpp)
fopAc_ac_c* tp_boomerang_create(const cXyz* pos, int room_no);
// After his boomerang ran: makes TP's Gale Boomerang follow it. Returns true
// when TP asked it to go.
bool tp_boomerang_sync(fopAc_ac_c* shell, u32 mode, bool returning);
// Deletes TP's process when his boomerang is gone.
void tp_boomerang_delete(fopAc_ac_c* shell);
// TP's gale while it flies (after the shell follows)
void tp_boomerang_gale(fopAc_ac_c* shell);
void tp_boomerang_gale_draw(fopAc_ac_c* shell);  // TP's whirlwind model
// something rides the gale (TP WIND_CATCH)
bool tp_boomerang_carrying(fopAc_ac_c* shell);
// TP's bomb explosion there, WW's look (ww/tp_bomb.cpp)
void tp_bomb_explode_ww(const cXyz& pos);
// Clears what rides the gale (TP's WIND_CATCH) for a new throw.
void tp_boomerang_carry_reset(fopAc_ac_c* shell);
// His arrows are TP's arrow processes running WW's arrows (ww/tp_arrow.cpp)
fopAc_ac_c* tp_arrow_create(const cXyz* pos, int room_no);
// Deletes TP's arrow process when his arrow is gone.
void tp_arrow_delete(fopAc_ac_c* shell);
}  // namespace zm
namespace ww {
// To WW's code the player is the WW body (its "am I the player" checks gate the
// stick and buttons).
inline fopAc_ac_c* dComIfGp_getPlayer(int idx) { return ::zm::ww_player(idx); }
inline fopAc_ac_c* dComIfGp_getLinkPlayer() { return ::zm::ww_player(0); }

// events (TP signatures add priority/flag; WW uses the defaults)
inline s32 fopAcM_orderTalkEvent(fopAc_ac_c* a, fopAc_ac_c* b) {
  return ::fopAcM_orderTalkEvent(::zm::ww_tp_actor(a), b, 0, 0);
}
// WW's X / Y / Z talks: TP's talk event.
inline s32 fopAcM_orderTalkXBtnEvent(fopAc_ac_c* a, fopAc_ac_c* b) {
  return fopAcM_orderTalkEvent(a, b);
}
inline s32 fopAcM_orderTalkYBtnEvent(fopAc_ac_c* a, fopAc_ac_c* b) {
  return fopAcM_orderTalkEvent(a, b);
}
inline s32 fopAcM_orderTalkZBtnEvent(fopAc_ac_c* a, fopAc_ac_c* b) {
  return fopAcM_orderTalkEvent(a, b);
}
// Tingle/King of Red Lions hint: none
inline s32 fopAcM_orderZHintEvent(fopAc_ac_c*, fopAc_ac_c*) { return 0; }
inline s32 fopAcM_orderDoorEvent(fopAc_ac_c* a, fopAc_ac_c* b) {
  return ::fopAcM_orderDoorEvent(::zm::ww_tp_actor(a), b, 0, 0);
}
inline s32 fopAcM_orderTreasureEvent(fopAc_ac_c* a, fopAc_ac_c* b) {
  return ::fopAcM_orderTreasureEvent(::zm::ww_tp_actor(a), b, 0, 0);
}
inline BOOL dComIfGp_event_compulsory(void* a, const char* n = nullptr,
                                      u16 f = 0xFFFF) {
  return ::dComIfGp_event_compulsory(::zm::ww_tp_actor(a), n, f);
}
inline int dComIfGp_evmng_getMyStaffId(const char* n, fopAc_ac_c* a = nullptr,
                                       int t = 0) {
  return ::dComIfGp_evmng_getMyStaffId(n, a ? ::zm::ww_tp_actor(a) : nullptr,
                                       t);
}
// WW's demo actors (its own cutscenes): none here.
inline dDemo_actor_c* dComIfGp_demo_getActor(u8) { return nullptr; }

// scene changes WW Link would request (falling into the sea, warps): TP's own
// code handles voiding out and exits for Link, so these hand Link back to TP
// instead (::zm::ww_request_handoff).
}  // namespace ww
namespace zm {
// ww/bridge.cpp: asks for Link to go back to TP; `why` goes with the
// request.
void ww_request_handoff(const char* why);
extern f32 g_zmFanfareGap;  // ww/tp_fanfare.cpp (FANGAP tuning line)
}  // namespace zm
namespace ww {
template <class... A>
inline void dComIfGp_setNextStage(A&&...) {
  ::zm::ww_request_handoff("scene change");
}
template <class... A>
inline void dStage_changeScene(A&&...) {
  ::zm::ww_request_handoff("scene change");
}
template <class... A>
inline BOOL dStage_changeSceneExitId(A&&...) {
  ::zm::ww_request_handoff("exit");
  return FALSE;
}
// ww_sw_monkey.inc: TP's own restart (TP Link's startRestartRoom); false: it
// killed him
bool zm_tp_void_out();
template <class... A>
inline void dStage_restartRoom(A&&...) {
  if (zm_tp_void_out()) {
    ::zm::ww_request_handoff("void out");
  }
}
// WW-only stage checks: never true here.
inline BOOL dStage_chkPlayerId(int, int) { return FALSE; }
inline BOOL dComIfGs_checkSeaLandingEvent(s8) { return FALSE; }

// HUD counters / timers WW uses that TP doesn't have
inline void dComIfGp_setItemLifeCount(f32 v) {
  ::dComIfGp_setItemLifeCount(v, 0);
}
template <class... A>
inline void dComIfGp_setItemBombNumCount(A&&...) {}
inline u8 dComIfGs_getBombNum() { return 0; }
// WW's swim air meter (dComIfGp mAirMeter: 900 frames, counted down by WW's
// HUD, d_meter dMeter_swimMainDown; at 0 he drowns: room restart). Stored, not
// counted down: no WW HUD here, so he swims as long as TP Link does (a stub
// returning 0 drowned him the frame he swam, user 2026-10-14).
inline s16& zm_item_time_count() {
  static s16 s_count = 0;
  return s_count;
}
inline s16 dComIfGp_getItemTimeCount() { return zm_item_time_count(); }
inline void dComIfGp_setItemTimeCount(int v) { zm_item_time_count() = s16(v); }
template <class... A>
inline void dComIfGp_setItemTimeMax(A&&...) {}
inline void dComIfGp_clearItemTimeCount() { zm_item_time_count() = 0; }
inline u8 dComIfGp_getItemSwimTimerStatus() { return 0; }
inline void dComIfGp_startItemSwimTimer() {}
inline void dComIfGp_stopItemSwimTimer() {}
inline s16 dComIfGs_getFwaterTimer() { return 0; }
template <class... A>
inline void dComIfGs_startFwaterTimer(A&&...) {}
inline BOOL dComIfGs_checkGetItemNum(u8) { return FALSE; }
// (WW's collection (4, 1) = the Hero's Charm worn: ww/tp_charm.cpp; the rest of
// WW's collection isn't in TP)
inline BOOL dComIfGs_isCollect(int i, u8 b) {
  return i == 4 && b == 1 && ::zm::heros_charm_worn();
}
// (port rule: checkNewItemChange)
inline int zm_charm_button(daPy_lk_c*, u8 btn) {
  return ::zm::heros_charm_button(btn);
}
// WW-only states (reserve item, the baton's metronome, the scope type): none.
template <class... A>
inline void dComIfGs_setReserveItemEmpty(A&&...) {}
inline void dComIfGp_setMetronomeOff() {}
inline void dComIfGp_setMetronomeOn() {}
inline u8 dComIfGp_getScopeType() { return 0; }
// WW's scope screen: ww/tp_telescope.cpp
inline u8 dComIfGp_getScopeMesgStatus() {
  return ::zm::telescope_scope_status();
}
// (port rule, procScope) TP's Hawkeye turns the view with the main stick: his
// angles by TP's rule (TP's camera follows them)
template <class P>
inline BOOL zm_telescope_look(P* p) {
  return ::zm::telescope_look(&p->shape_angle.y, &p->mBodyAngle.x);
}
// Which buttons WW's player may use, set by WW's HUD from its icons
// (d_meter.cpp: 1 A, 2 B sword, 4/8/0x20 X/Y/Z items). TP's HUD keeps no such
// mask: A, B and the X/Y items in normal play, none during events. TP has no Z
// item (its Z calls Midna); X/Y holding a TP item WW Link doesn't have read as
// empty (dComIfGp_getSelectItem below).
inline u8 dComIfGp_getButtonActionMode() {
  return ::dComIfGp_event_runCheck() ? 0 : 0x0F;
}

// Item aiming (boomerang): in Wind Waker the camera turns the aim with the
// stick and Link's setBodyAngleToCamera follows the camera
// (dCamera_c::CalcSubjectAngle). TP's camera does it the other way round (it
// follows Link's angles), so the GameCube camera's turn runs here: camera style
// SY01 (d_cam_style.cpp: the item-aim style of every field camera type) - yaw
// up to 90 deg x rate per frame, pitch within +-70 deg, rate 0.04, curve
// weight 1.0 (dCamSetup). The GameCube's pitch is inverted (stick up looks
// down: positive body angle X tips him forward); Wind Waker HD's isn't.
// Returns the main stick for the aim (or the dev key stick).
inline f32 zm_stick_x(u32 p) {
  float x, y;
  return ::zm::dev_key_stick(&x, &y) ? x : mDoCPd_c::getStickX(p);
}
inline f32 zm_stick_y(u32 p) {
  float x, y;
  return ::zm::dev_key_stick(&x, &y) ? y : mDoCPd_c::getStickY(p);
}
// dev ZM_DEV_AIMAT (ww_cannon.inc): body pitch to aim at, 0x7FFF = none
inline s16 g_zmAimPitchSet = 0x7FFF;
// Turns the aim as the GameCube camera does (above): `out_y` and `out_x` get
// his aim's yaw and pitch. Always TRUE.
template <class P>
inline BOOL zm_calc_subject_angle(P* p, s16* out_x, s16* out_y) {
  constexpr f32 kPitchMax = 70.0f, kRate = 0.04f, kYaw = 90.0f, kCurve = 1.0f;
  // CalcSubjectAngle's m388: -1..1 of the pitch range
  static f32 s_pitch = 0.0f;
  static u32 s_lastFrame = 0;
  // aim starts
  if (g_Counter.mCounter0 - s_lastFrame > 2) {
    s_pitch = f32(p->mBodyAngle.x) / cM_deg2s(kPitchMax);
  }
  if (g_zmAimPitchSet != 0x7FFF) {
    s_pitch =
        std::clamp(f32(g_zmAimPitchSet) / cM_deg2s(kPitchMax), -1.0f, 1.0f);
  }
  s_lastFrame = g_Counter.mCounter0;
  auto clamp_stick = [](f32 v) {
    return v > 0.7f ? 1.0f : v < -0.7f ? -1.0f : v / 0.7f;
  };
  // HD: stick up looks up
  const f32 sx = clamp_stick(zm_stick_x(0)), sy = -clamp_stick(zm_stick_y(0));
  const f32 yaw_rate = std::clamp(
      -::dCamMath::rationalBezierRatio(sx, kCurve) * kRate, -1.0f, 1.0f);
  s_pitch =
      std::clamp(s_pitch + ::dCamMath::rationalBezierRatio(sy, kCurve) * kRate,
                 -1.0f, 1.0f);
  *out_y = s16(cM_deg2s(kYaw * yaw_rate) + p->shape_angle.y);
  *out_x = s16(cM_deg2s(kPitchMax * s_pitch));
  return TRUE;
}
inline fopAc_ac_c* dComIfGp_getAgb() { return nullptr; }  // Tingle Tuner: none
// WW's detect checks (quake, light, attention): nothing detected here.
struct ww_detect_c {
  template <class... A>
  BOOL chk_quake(A&&...) {
    return FALSE;
  }
  template <class... A>
  BOOL chk_light(A&&...) {
    return FALSE;
  }
  template <class... A>
  BOOL chk_attention(A&&...) {
    return FALSE;
  }
};
inline ww_detect_c& dComIfGp_getDetect() {
  static ww_detect_c d;
  return d;
}
// More WW-only calls: no-ops, or nothing made or found.
inline void dKy_Itemgetcol_chg_off() {}
template <class... A>
inline void fopMsgM_demoMsgFlagOn(A&&...) {}
template <class... A>
inline BOOL fopMsgM_messageSet(A&&...) {
  return FALSE;
}
template <class... A>
inline fpc_ProcID fopKyM_createWpillar(A&&...) {
  return fpcM_ERROR_PROCESS_ID_e;
}
inline void* dComIfGp_getLkDemoAnmArchive() { return nullptr; }
inline void mDoAud_seStop(u32 se, u32 = 0) { ::zm::ww_se_stop_id(se); }
inline void mDoAud_linkVoiceStart(u32 voice, Vec* pos, u8, s8 reverb) {
  ::zm::ww_voice(voice, pos, reverb);
}

// draw lists (WW names)
inline void dComIfGd_setListP0() { ::dComIfGd_setList(); }
inline void dComIfGd_setListP1() { ::dComIfGd_setList(); }
// (his magic arrows' effects)
inline void dComIfGd_setListMaskOff() { ::dComIfGd_setList(); }
inline J3DDrawBuffer* dComIfGd_getXluList() {
  return ::dComIfGd_getXluListBG();
}
// his hookshot chain
inline J3DDrawBuffer* dComIfGd_getOpaListP1() {
  return ::dComIfGd_getOpaList();
}
// WW's second simple shadow: none drawn.
template <class... A>
inline int dComIfGd_setSimpleShadow2(A&&...) {
  return 0;
}
// WW's has defaults for angle, depth scale and texture; TP's takes them all
inline int dComIfGd_setSimpleShadow(cXyz* pos, f32 ground_y, f32 scale_xz,
                                    cXyz* floor_nrm, s16 angle = 0,
                                    f32 scale_z = 1.0f) {
  return ::dComIfGd_setSimpleShadow(pos, ground_y, scale_xz, floor_nrm, angle,
                                    scale_z,
                                    dDlst_shadowControl_c::getSimpleTex());
}

// GX blend names (WW spelling)
#define GX_BL_SRC_ALPHA GX_BL_SRCALPHA
#define GX_BL_INV_SRC_ALPHA GX_BL_INVSRCALPHA
typedef unsigned int uint;

// WW's EFB-alpha eye packets (TP's framebuffer has no alpha; the mod lifts the
// eyes instead).
struct mDoExt_onCupOffAupPacket {
  void entryOpa() {}
};
// WW's ripple callback type (an empty stand-in).
struct ww_ripple_cb_c {};
// The other eye packet.
struct mDoExt_offCupOnAupPacket {
  void entryOpa() {}
};
typedef int cPhs_State;
// WW Link's item actors (his boomerang...) aren't TP processes:
// ww/compat/ww_actors.inc hosts them, and WW code finds and deletes them
// through these (other actors go to TP as before).
fopAc_ac_c* zm_actor_create(s16 name, u32 param, cXyz* pos);
fopAc_ac_c* zm_actor_find(fpc_ProcID id);
bool zm_actor_delete(fopAc_ac_c* actor);
// The WW actor behind a TP process that owns its colliders (TP's collision
// passes the owner to hit callbacks)
fopAc_ac_c* zm_actor_of_owner(fopAc_ac_c* owner);
fopAc_ac_c* zm_hookshot_of_owner(fopAc_ac_c* owner);  // ww_actors.inc
// WW's fast create: creates his hosted actors only (zm_actor_create);
// others: null.
template <class... A>
inline void* fopAcM_fastCreate(s16 name, u32 param, cXyz* pos, A&&...) {
  return zm_actor_create(name, param, pos);
}
// An ID his gone (or going) WW actor had: its TP process (the shell, a TP
// arrow) may still be there, and is not the WW actor WW code asks for (an ice
// arrow's aura read TP's arrow as WW's at its delete: no re-nock)
bool zm_actor_dead_id(fpc_ProcID id);
// Finds his hosted actors first; a gone one's ID finds nothing; else TP's
// search.
inline fopAc_ac_c* fopAcM_SearchByID(fpc_ProcID id) {
  if (fopAc_ac_c* a = zm_actor_find(id)) {
    return a;
  }
  if (zm_actor_dead_id(id)) {
    return nullptr;
  }
  return ::fopAcM_SearchByID(id);
}
inline s32 fopAcM_SearchByID(fpc_ProcID id, fopAc_ac_c** out) {
  if (fopAc_ac_c* a = zm_actor_find(id)) {
    *out = a;
    return 1;
  }
  if (zm_actor_dead_id(id)) {
    *out = nullptr;
    return 0;
  }
  return ::fopAcM_SearchByID(id, out);
}
// Deletes: his hosted actors are freed later (zm_actor_delete), others go to
// TP's delete.
inline s32 fopAcM_delete(fopAc_ac_c* actor) {
  return zm_actor_delete(actor) ? 1 : ::fopAcM_delete(actor);
}
}  // namespace ww
namespace zm {
// ww/bridge.cpp: returns WW's message status: always 0 here.
int ww_msg_status(const void* msg);
}  // namespace zm
namespace ww {
// partner control switching (Medli/Makar): none in TP
inline void dComIfGp_att_ChangeOwner() {}

// ---- item slots: the TP item in X/Y as WW Link's code sees it
// (sheets/items.json) ----
#include "gen/sheet_items.gen.hpp"
// Slots 0/1 are X/Y in both games; TP has no Z item slot. Only finished items
// (rows not "planned") map. The X/Y value is TP's, or the WW item ring's
// (ww/tp_ring.cpp, zm_ww_ring.hpp: a WW-only item on X/Y has its TP number
// 0xD8.., the bow combined with a WW magic arrow kTpBowFire/Ice/Light); a
// combined arrow whose row is still planned fires the bow's normal arrows.
inline u8 zm_ww_item_of_tp(int tp_item) {
  for (const auto* row : zm::sheets::kItemsAll) {
    if (row->tp_item_enum != ::dItemNo_NONE_e && row->tp_item_enum == tp_item &&
        row->status[0] != 'p') {
      return u8(row->ww_item_enum);
    }
  }
  return 0xFF;
}
// Returns the WW item on X (0) / Y (1) as his code sees it; 0xFF: none
// (another button, or no finished row for the TP item there).
inline u8 dComIfGp_getSelectItem(int btn) {
  if (btn != 0 && btn != 1) {
    return 0xFF;  // dItemNo_NONE
  }
  const u8 tp_item = ::zm::ww_ring_select(btn);
  const u8 ww = zm_ww_item_of_tp(tp_item);
  if (ww == 0xFF && tp_item >= ::zm::kTpBowFire &&
      tp_item <= ::zm::kTpBowLight) {
    return zm_ww_item_of_tp(::dItemNo_BOW_e);
  }
  return ww;
}

// ---- equipment: TP's equipped sword/shield -> WW Link's own
// (sheets/equipment.json) ----
#include "gen/sheet_equipment.gen.hpp"
// Returns TP's sword or shield `tp_item` as WW's item (0xFF: none).
inline u8 zm_ww_equip(u8 tp_item) {
  for (const auto* row : zm::sheets::kEquipmentAll) {
    if (row->tp_item_enum == tp_item) {
      return u8(row->ww_item_enum);
    }
  }
  return 0xFF;  // dItemNo_NONE
}
// WW Link's sword hits use TP Link's attack power for the swing class (WW's
// values are WW's scale): spl 0 = normal swing, otherwise finisher/jump/spin.
// Other attack types keep WW's value.
inline int zm_tp_sword_atp(int ww_atp, int spl) {
  for (const auto* row : zm::sheets::kEquipmentAll) {
    if (row->tp_item_enum == ::dComIfGs_getSelectEquipSword() &&
        row->tp_atp_normal > 0) {
      return int(spl == 0 ? row->tp_atp_normal : row->tp_atp_finish);
    }
  }
  return ww_atp;
}
// A TP attack's class (AT spl) in WW's numbering for his damage code
// (sheets/attack_classes.json): TP's small hits and guard breakers would
// otherwise be unguardable to him.
template <class Spl>
inline Spl zm_tp_at_spl(Spl tp_spl) {
  return Spl(::zm::ww_at_spl_from_tp(int(tp_spl)));
}
// WW slots: 0 sword, 1 shield, 2 bracelet/other
inline u8 dComIfGs_getSelectEquip(int i_no) {
  if (i_no == 0) {
    return zm_ww_equip(::dComIfGs_getSelectEquipSword());
  }
  if (i_no == 1) {
    return zm_ww_equip(::dComIfGs_getSelectEquipShield());
  }
  return 0xFF;
}
// WW's minigames: none.
inline u8 dComIfGp_getMiniGameType() { return 0; }
// WW spawns with WW process names (tornado warp, ...): only reached on WW-only
// paths.
template <class... A>
inline fpc_ProcID fopAcM_create(A&&...) {
  return fpcM_ERROR_PROCESS_ID_e;
}

// ---- resources: WW's "Link"/"LkAnm"/"Always" archives come from the HD
// conversion (resources.cpp) ----
}  // namespace ww
namespace zm {
// resources.cpp: returns resource `idx` of WW's "Link" archive from the HD
// conversion (loaded once; null when missing); "Always" gives a white texture
// (or the Grappling Hook's rope).
void* ww_res_get(const char* arc, int idx);
// a converted texture by name (bti/<name>.bti), ResTIMG
void* ww_res_bti(const char* name);
// Returns a token for WW's "LkAnm" archive: reads by index from it go to
// ww_read_idx.
JKRArchive* ww_anm_archive();
// Reads his LkAnm resource `idx` into `buf`; returns the bytes read, 0 when
// it is missing or larger than `buf_size`.
u32 ww_read_idx(void* buf, u32 buf_size, u32 idx);
JKRHeap* ww_res_heap();                  // his resource heap (resources.cpp)
int ww_res_lkanm_bck(const char* name);  // dev: LkAnm bck index by name
}  // namespace zm
namespace ww {
inline void* dComIfG_getObjectRes(const char* arc, int idx) {
  if (!std::strcmp(arc, "Link") || !std::strcmp(arc, "Always")) {
    return ::zm::ww_res_get(arc, idx);
  }
  return ::dComIfG_getObjectRes(arc, idx);
}
inline JKRArchive* dComIfGp_getAnmArchive() { return ::zm::ww_anm_archive(); }
// (renamed by macro: TP's same-signature functions would be found by argument
// lookup too)
inline u32 ww_JKRReadIdxResource(void* buf, u32 size, u32 idx,
                                 JKRArchive* arc) {
  if (arc == ::zm::ww_anm_archive()) {
    return ::zm::ww_read_idx(buf, size, idx);
  }
  return ::JKRReadIdxResource(buf, size, idx, arc);
}
#define JKRReadIdxResource ww_JKRReadIdxResource
// WW start-of-stage events and WW's own player light: TP runs its own.
inline int dComIfGp_evmng_startDemo(int) { return -1; }
inline void ww_dKy_plight_set(LIGHT_INFLUENCE*) {}
inline void ww_dKy_plight_cut(LIGHT_INFLUENCE*) {}
#define dKy_plight_set ww_dKy_plight_set
#define dKy_plight_cut ww_dKy_plight_cut

// Animations read by index into raw buffers (ww_read_idx): material animations
// aren't converted yet, so a buffer the read didn't fill gets an empty
// animation (updates no material).
template <class T>
inline T* ww_anm_load_or_empty(const void* buffer) {
  if (buffer != nullptr && std::memcmp(buffer, "J3D1", 4) == 0) {
    return static_cast<T*>(J3DAnmLoaderDataBase::load(buffer));
  }
  return new T();
}

// Parry windows: WW enemies publish them (fopEn_enemy_c::setBtAttackData); TP's
// enemies don't, so tp_parry.cpp works them out from each TP enemy's attack
// state (type 0 = no chance).
}  // namespace ww
#include "ww/zm_parry.hpp"
namespace ww {
inline u8 ww_enemy_bt_AttackType(const fopAc_ac_c* e) {
  return ::zm::tp_parry_window(e).type;
}
inline f32 ww_enemy_bt_StartFrame(const fopAc_ac_c* e) {
  return ::zm::tp_parry_window(e).start;
}
inline f32 ww_enemy_bt_NowFrame(const fopAc_ac_c* e) {
  return ::zm::tp_parry_window(e).now;
}
inline f32 ww_enemy_bt_EndFrame(const fopAc_ac_c* e) {
  return ::zm::tp_parry_window(e).end;
}
inline f32 ww_enemy_bt_MaxDis(const fopAc_ac_c* e) {
  return ::zm::tp_parry_window(e).max_dis;
}
inline f32 ww_enemy_bt_Height(const fopAc_ac_c* e) {
  return ::zm::tp_parry_window(e).height;
}
inline f32 ww_enemy_bt_BodyR(const fopAc_ac_c* e) {
  return ::zm::tp_parry_window(e).body_r;
}
class daPy_lk_c;
// ww_parry.inc: WW showed the chance (port rule)
void zm_parry_prompt(daPy_lk_c* b, const fopAc_ac_c* enemy);
// ww_parry.inc: A took it (port rule)
void zm_parry_start(daPy_lk_c* b, const fopAc_ac_c* enemy);
// ww_parry.inc: lab spawn / traces (ww_lab_setup)
void zm_parry_lab(const fopAc_ac_c* link, daPy_lk_c* b);
// ww_parry.inc: TP cut type per enemy (ww_body.inc)
void zm_parry_cut_type(::daAlink_c* alink, daPy_lk_c* b);
// ww_parry.inc: the parried enemy can't hit him (ww_body.inc)
void zm_parry_guard(daPy_lk_c* b);
// ww_parry.inc: the move follows the enemy (port rules)
void zm_parry_track(daPy_lk_c* b);
// ww_parry.inc: the cut faces it (port rules)
void zm_parry_cut_aim(daPy_lk_c* b);
// ww_parry.inc: the roll faces it (port rule)
void zm_parry_roll_face(daPy_lk_c* b);
// ww_parry.inc: locked on to Ganondorf in his duel (port rule)
bool zm_parry_ganon(const daPy_lk_c* b);
// TP's Wooden Sword (TP's al_SWB toon-shaded, ww_wood.inc)
#include "ww/compat/ww_wood_decls.inc"
// TP's wooden shields (ww_tpshield.inc)
#include "ww/compat/ww_tpshield_decls.inc"

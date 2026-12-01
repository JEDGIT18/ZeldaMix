// Wind Waker engine calls whose shape differs from TP's, re-declared inside
// namespace ww so the player code's unqualified calls bind here first.
// Particles and sounds route through the mod's effects/sounds tables
// (sheets/effects.json, sheets/sounds.json): WW IDs are mapped to TP's own
// effects and sounds there; an unmapped ID plays nothing.
// Included in player_unit.cc and particle_unit.cc after ww_only_engine.inc,
// inside namespace ww; it closes and reopens it where it declares functions of
// namespace zm.

// ---- collision world. WW: dComIfG_Bgsp() returns a pointer and a few queries
// have other shapes; this adapter gives the WW signatures over TP's dBgS. ----
class WwBgs {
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
inline WwBgs* dComIfG_Bgsp() {
  static WwBgs s_bgs;
  return &s_bgs;
}

// ---- particles: Wind Waker's own particle control (d_particle.h, JPA1; one
// instance in particle_unit.cc, null until common.jpc is loaded). Wrappers as
// in tww's d_com_inf_game.h. ----
dPa_control_c* WwParticleControl();
// dev: first spawn of each ID
JPABaseEmitter* WwParticleTrace(u16 particle_id, JPABaseEmitter* emitter);

}  // namespace ww
namespace zm {
// the Deku Leaf gust as TP's winds (ww_link/ww_items/deku_leaf.cc; port rules
// after WW Sets its gust colliders)
void FanWindCps(const cXyz& start, const cXyz& end, f32 radius,
                const cXyz& push);
void FanWindSph(const cXyz& center, f32 radius);
// ww_link/ww_items/skull_hammer.cc: TP's statue ground shock at the Skull
// Hammer's smash
void HammerShock(const cXyz& ground);
// ww_link/particle_unit.cc: the smash's whirl (WW JPABaseEmitter): not drawn
// (WWHD)
void HammerWhirl(void* emitter, MtxP mtx);
}  // namespace zm
namespace ww {

// His attacks' target groups in TP's numbering (tools/ww_port_patch.py): TP's
// other objects are group 0x10 (WW's 'vs other' bit 0x08 doesn't reach them);
// TP's own Link and arrow attacks set 0x08 | 0x10 (d_a_alink.cpp l_atCpsSrc
// 0x1B, d_a_arrow.cpp l_atCpsSrc 0x1B); all groups = TP's mask 0x1E (cCcD_ObjAt
// GetGrp).
constexpr u32 kZmTpAtVsOther = 0x18;
// His hookshot's reach: TP's Clawshot's (daAlinkHIO_hookshot_c0::m mMaxLength),
// which TP's Clawshot spots are spaced for; WW's hookshot reached 1500
// (tools/ww_port_patch.py) In Argorok's arena TP's reaches further and flies
// faster out and back (checkLv7BossRoom, d_a_alink_hook.inc:312, 481, 925-928,
// 945: mBoss* values); elsewhere WW's own shot and return (15 x 7 = 105 a
// frame, 9 x 7 = 63; TP 100, 150 / 60).
inline f32 ZmHookshotRange() {
  return ::daAlink_c::checkStageName("D_MN07A")
             ? ::daAlinkHIO_hookshot_c0::m.mBossMaxLength
             : ::daAlinkHIO_hookshot_c0::m.mMaxLength;
}
inline f32 ZmHookshotShotUnits() {
  return ::daAlink_c::checkStageName("D_MN07A")
             ? ::daAlinkHIO_hookshot_c0::m.mBossShootSpeed / 7.0f
             : 15.0f;
}
inline int ZmHookshotReturnUnits(bool carry) {
  if (!::daAlink_c::checkStageName("D_MN07A")) {
    return 9;
  }
  return static_cast<int>(
      (carry ? ::daAlinkHIO_hookshot_c0::m.mBossStickReturnSpeed
             : ::daAlinkHIO_hookshot_c0::m.mBossReturnSpeed) /
      7.0f);
}
#define ZM_HOOKSHOT_RANGE ZmHookshotRange()
// hookshot_on_actors.inc: the shot turns after the locked target (TP
// checkChaseHookshot)
bool ZmHookshotChasing();
// All of TP's attack target groups (TP's mask, see kZmTpAtVsOther).
constexpr u32 kZmTpAtGrpAll = 0x1E;

class daPy_lk_c;
// body.inc
void ZmFpArmPose(daPy_lk_c* b, int joint_no, J3DTransformInfo* info,
                 Quaternion* quat);
// TP's Double Clawshot (hookshot_hang.inc): the hand the next shot leaves from
// - TP alternates hands at each hang (field_0x3020); his left hand is WW's own
// hookshot hand
inline bool g_zm_hook_right = false;
bool ZmHookDouble(daPy_lk_c* b);  // the Double Clawshot on his ready button
// Returns the joint the next hookshot shot leaves from: cl_RhandA or
// cl_LhandA.
inline int ZmHookHandJnt() {
  return g_zm_hook_right ? 0x0C /* cl_RhandA */ : 0x08 /* cl_LhandA */;
}
// both hands grip a hookshot
void ZmDoubleHands(daPy_lk_c* b, u8* l_hand, u8* r_hand);
// TP's Lantern (lantern.inc)
bool ZmLanternInHand(daPy_lk_c* b);  // lit and no WW item drawn
// its button pressed (-1: not the lantern)
int ZmLanternButton(daPy_lk_c* b, u8 btn);
void ZmLanternPutAway(daPy_lk_c* b);  // A "Put away" (TP: the lantern first)
// TP's bottles (bottles.inc)
// its button pressed (-1: not a bottle)
int ZmBottleButton(daPy_lk_c* b, u8 btn);
// his own event (bottle use): not handed to TP Link
bool ZmOwnEvent(daPy_lk_c* b);
// the lantern dipped into oil (TP: its bottle swing)
BOOL ZmLanternScoop(daPy_lk_c* b);
// TP's Magic Armor (magic_armor.inc)
// Returns whether the Magic Armor weighs him down (worn, out of rupees).
bool ZmMagicArmorHeavy();
// lantern.inc: items taken off X / Y go
void ZmItemUnsetCheck(daPy_lk_c* b);
// dominion_rod.inc: TP Link's held TP item put away (unless `keep`)
void ZmTpItemClear(::daAlink_c* a, u8 keep);
// Returns whether WW HD's Magic Armor glow shows: TP's armour protects him.
bool ZmMagicArmorGlow();
// setDamagePoint (port rule): deals his damage through TP Link's
// setDamagePoint.
void ZmDamagePoint(daPy_lk_c* b, f32 amount);
// Set while the damage dealt is TP's freezing ice (freeze_and_burn.inc).
extern bool g_zm_ice_damage;
// Returns whether the hit is a TP ice / fire blow (its AT material); false for
// null.
bool ZmTpIceHit(::dCcD_GObjInf* g);
bool ZmTpFireHit(::dCcD_GObjInf* g);
// Runs TP's Magic Armor rupee drain and its sounds, each frame he plays.
void ZmMagicArmorFrame(daPy_lk_c* b);
// TP's Zora Armor under water (zora_armor_swim.inc)
// At the surface in WW's swim wait / move: offers A = Dive with the Zora
// Armor and dives on A. Always returns FALSE.
BOOL ZmZoraDive(daPy_lk_c* b);
void ZmZoraWaterEntry(daPy_lk_c* b);  // zora_armor_swim.inc
// From WW's changeSwimUpProc: runs TP's free swim under the surface. Returns
// -1 without the Zora Armor (WW's own swim).
int ZmZoraSwimUp(daPy_lk_c* b);
// After his frame: puts him upright again once he no longer swims under the
// surface.
void ZmZoraTiltGuard(daPy_lk_c* b);
// TP's Iron Boots under water (iron_boots_underwater.inc)
// Guard TP Link's Z2Creature::framework against running twice in the same game
// frame (e.g. Spinner over quicksand, magnet boots in water).
inline void ZmZ2LinkFrameworkOnce(::daAlink_c* a, u32 map_info) {
  static u32 s_last_frame = 0xFFFFFFFFu;
  const u32 now = static_cast<u32>(::g_Counter.mTimer);
  if (s_last_frame == now) {
    return;
  }
  s_last_frame = now;
  a->mVoiceReverbIntensity = ::dComIfGp_getReverb(fopAcM_GetRoomNo(a));
  a->mZ2Link.Z2Creature::framework(map_info, a->mVoiceReverbIntensity);
}
// changeSwimProc: with the boots he walks the bottom
BOOL ZmBootsNoSwim(daPy_lk_c* b);
// the Iron Boots' sink touches the bottom (iron_boots_underwater.inc)
bool ZmBootsSinkLand(daPy_lk_c* b);
// TP's Clawshot while swimming (hookshot_swimming.inc)
// From WW's swim wait / move: TRUE when the Clawshot aim starts.
BOOL ZmSwimhookStart(daPy_lk_c* b);
// only TP's water items under water
BOOL ZmBootsWaterItemOk(daPy_lk_c* b, u8 btn);
void ZmBootsWaterPre(daPy_lk_c* b);  // before his execute: water gravity
// after it: in/out, sink/float, air meter
void ZmBootsWaterFrame(daPy_lk_c* b);
bool ZmOutOfAir();  // TP: drowned
// TP's Iron Boots on magnets (iron_boots_magnets.inc)
// Returns whether he is on a magnet (the Iron Boots holding him to it).
bool ZmMagneOn();
// on a magnet or pulled to one: no flat ground
bool ZmMagneHold(daPy_lk_c* b);
void ZmMagneNeck(daPy_lk_c* b);  // off the floor: no head look
// after his ground check: the magnet takes hold
void ZmMagneCheck(daPy_lk_c* b);
// at his CrrPos: on the surface instead
BOOL ZmMagneMove(daPy_lk_c* b, const cXyz& start);
void ZmMagneConcat(daPy_lk_c* b);  // setWorldMatrix: his model on the surface
// before his execute: an electromagnet's pull
void ZmMagnePull(daPy_lk_c* b);
// setNormalSpeedF: TP's cap at a strip's edge
f32 ZmMagneEdgeSpeed(daPy_lk_c* b, f32 speed);
// setStickData: TP's stick on a magnet
s16 ZmMagneStickAngle(daPy_lk_c* b, s16 angle);
// iron_boots_underwater.inc: walking the bottom in the Iron Boots (TP
// FLG0_WATER_IN_MOVE)
bool ZmBootsWater(daPy_lk_c* b);
void ZmBottleInsectDraw(daPy_lk_c* b);  // TP's larva / worm in his bottle
// HD Link's toon light (body.inc): TP models shaded like him
J3DLightObj* ZmToonLight();
// TP's Slingshot as his bow (slingshot.inc)
bool ZmSlingOn(daPy_lk_c* b);  // the slingshot is in his hand
// setBowModel: TP's slingshot model instead
BOOL ZmSlingSetModel(daPy_lk_c* b);
// the bow's animation, or TP's band one
J3DAnmTransform* ZmBowItemAnime(daPy_lk_c* b, u16 idx);
f32 ZmItemAnimFrame(daPy_lk_c* b, f32 frame);  // its frame
// bind pose if the anim has too few joints
void ZmItemAnimEntry(mDoExt_bckAnm& anm, J3DModelData* md, f32 frame);
// ledges above WW's reach (high_ledge_climb.inc)
f32 ZmLedgeMax(daPy_lk_c* b);
// small-jump limit: WW's 75, TP's 100 while carrying
f32 ZmStepMax(daPy_lk_c* b);
// knock speed from a TP hit: TP's cap (knock_back.inc)
void ZmKnockCap(daPy_lk_c* b);
// guard slips: TP's speed by attack class and slow-down (knock_back.inc)
void ZmGuardSlipTp(daPy_lk_c* b);
// TP's Deku Baba catch: drawn lifted (deku_baba_catch.inc)
void ZmPuppetDkcaughtPlace(daPy_lk_c* b, ::daAlink_c* tp);
// TP has no sword equipped: none in his hand (sword_taken_away.inc)
void ZmSwordTaken(daPy_lk_c* b);
// high_ledge_climb.inc: at the start of his vertical jump to a ledge, works out
// how far the ledge is above WW's reach (the hop's extra height).
void ZmVjumpInit(daPy_lk_c* b);
// Raises him for the hop over the jump animation.
void ZmVjumpRise(daPy_lk_c* b);
// Returns true where he must not fall on his own: during the hop, and pushing
// / pulling over a floor a little lower.
bool ZmNoAutoFall(daPy_lk_c* b);
// his tunic for TP's armours (clothes.inc)
void ZmArmourTunic(daPy_lk_c* b);
void ZmBowModelMtx(daPy_lk_c* b, MtxP hand);  // placed in his bow hand
u8 ZmBowAmmo(daPy_lk_c* b);                   // TP's arrows or seeds
BOOL ZmSlingMake(daPy_lk_c* b);               // makeArrow: a seed, no WW arrow
// Returns whether the slingshot is in his hand with a seed loaded.
bool ZmSlingLoaded(daPy_lk_c* b);
void ZmBowDrawSe(daPy_lk_c* b);  // draw sound: WW's bow or TP's slingshot
// released: TP's seed (FALSE: not the slingshot)
BOOL ZmSlingShoot(daPy_lk_c* b);
// another bow combo's button pressed (-1: not that case)
int ZmBowButton(daPy_lk_c* b, u8 btn);
// dev tuning (ZM_DEV_LANTERN_FILE SLING / SLINGSHOT)
extern f32 g_zm_sling_mount[7];
extern f32 g_zm_sling_shot[3];
extern f32 g_zm_sling_pull;
// TP's Fishing Rod (fishing_rod.inc)
bool ZmRodOut();  // TP's rod in his hand (its actor alive)
// TP's lantern or rod in his hand: Put away offered
bool ZmTpItemInHand(daPy_lk_c* b);
// its button pressed (-1: not the rod)
int ZmRodButton(daPy_lk_c* b, u8 btn);
bool ZmRodPutAway(daPy_lk_c* b);  // Put away: the rod first
extern f32 g_zm_rod_mount[6];     // dev tuning (ROD line)
// TP's Spinner (spinner.inc)
// its button pressed (-1: not the Spinner)
int ZmSpinnerButton(daPy_lk_c* b, u8 btn);
void ZmSpinnerHold(daPy_lk_c* b);  // after his execute: on the spinner
// setWorldMatrix: tilted with the spinner
void ZmSpinnerConcat(daPy_lk_c* b);
// TP's ice leaf snowboarding (snowboard.inc)
bool ZmBoardCheck(daPy_lk_c* b);   // by the leaf: "Get on", A gets on
void ZmBoardConcat(daPy_lk_c* b);  // setWorldMatrix: on the leaf as TP Link
// TP's Epona (epona.inc)
bool ZmHorseCheck(daPy_lk_c* b);   // by her: "Get on", A gets on
void ZmHorseConcat(daPy_lk_c* b);  // setWorldMatrix: tilted with her
// execute, before his joints: TP's aim twist on her
void ZmHorseBody(daPy_lk_c* b);
// TP's bow aim view on her (his first-person bow)
bool ZmHorseBowSubject(daPy_lk_c* b);
// lab HORSEAIM: 0 TP's camera, 1 WW's on-foot bow camera
int ZmHorseAimView();
// his first-person hide held while TP's camera leaves his eyes
bool ZmHorseFpHold();
// (that hold, the bow view over: nothing of him drawn)
bool ZmHorseFpHoldAfter();
// on Epona his shield stays on his back (TP)
bool ZmHorseShieldBack(daPy_lk_c* b);
// setCollision (port rule): on TP's horse procs only TP Link's colliders
bool ZmHorseNoCollision(daPy_lk_c* b);
// checkFallCode (port rule "tp void drop"): TP's void-out drop
// (epona_story.inc)
f32 ZmTpVoidDrop();
// ZmPuppetLeave: knocked off Epona -> WW large damage at TP's knock
// (epona_story.inc)
bool ZmHstoryLeaveLarge(daPy_lk_c* b);
// TP's Ball and Chain (ball_and_chain.inc)
// Returns whether TP Link holds the Ball and Chain for him (its model made).
bool ZmIronballOut();
// his swing/throw pose mirrored (the ball in his right hand)
bool ZmIronballMirror(daPy_lk_c* b);
// its button pressed (-1: not it)
int ZmIronballButton(daPy_lk_c* b, u8 btn);
// A "Put away": puts the ball away; false when it is not out.
bool ZmIronballPutAway(daPy_lk_c* b);
// held still: it blocks from the front (TP)
bool ZmIronballBlocks(daPy_lk_c* b);
BOOL ZmIronballGuard(daPy_lk_c* b);  // ... and took a blow
// after his execute: TP's ball from his hands
void ZmIronballFrame(daPy_lk_c* b);
// dev tuning (IBGRIP / IBHOLD lines)
extern f32 g_zm_ib_grip[6], g_zm_ib_hold[6];
// TP's Dominion Rod (dominion_rod.inc)
// Returns whether TP Link holds the Dominion Rod for him (its model made).
bool ZmCrodOut();
int ZmCrodButton(daPy_lk_c* b, u8 btn);  // its button pressed (-1: not it)
// A "Put away": puts the rod and its ball away; false when it is not out.
bool ZmCrodPutAway(daPy_lk_c* b);
// setDoStatusBasic: A = Quit while it controls a statue
bool ZmCrodDoStatus(daPy_lk_c* b);
// TP's sword rules (ending_blow.inc): Ending Blow, spin reach
// setDoStatusBasic: A = Finish over a downed enemy
bool ZmCutDownDoStatus(daPy_lk_c* b);
bool ZmCutDownTrigger(daPy_lk_c* b);  // A: the blow
void ZmSpinSphere(daPy_lk_c* b);      // his spin: TP's spin sphere too
// Turns TP's spin sphere off: the swing is over.
void ZmSpinSphereOff();
// WW's throw frame: TP's ball flies (false: not the rod)
bool ZmCrodThrow(daPy_lk_c* b);
// after his execute: TP's rod and ball at his baton
void ZmCrodFrame(daPy_lk_c* b);
J3DModel* ZmCrodModel(daPy_lk_c* b);  // his baton, drawn with him
extern f32 g_zm_crod_tip[3];          // dev tuning (CROD line)
// WW Link in TP's events (event_puppet.inc)
// after TP Link's execute
void ZmPuppetFrame(daPy_lk_c* b, ::daAlink_c* tp, f32 tp_speed);
// Returns whether he is the event puppet now (daPyProc_ZM_PUPPET_e); false
// for null.
bool ZmPuppetOn(daPy_lk_c* b);
// setNeckAngle: his look in TP's events
bool ZmPuppetLook(daPy_lk_c* b, cXyz* out);
// (head_turn.inc) his head to his talk partner
void ZmHeadturnTalk(daPy_lk_c* b, ::daAlink_c* tp, int proc);
// setNeckAngle: sideways limit (TP's while talking)
s16 ZmNeckMaxH(daPy_lk_c* b, s16 ww);
// lab: ZM_DEV_MIDNACALL / MIDNACALL line
void ZmHeadturnLab(::daAlink_c* alink, daPy_lk_c* body);
// (midna_call.inc) TP's Z: Midna call (WW orderTalk)
bool ZmMidnaZtalk(daPy_lk_c* b);
void ZmMidnaTick(::daAlink_c* a);  // (midna_call.inc) every frame he runs
extern f32 g_zm_chest_dist[2];     // dev tuning (CHESTDIST line)
// dev tuning (EYEUP line)
extern f32 g_zm_item_eye_up, g_zm_talk_eye_up, g_zm_talk_pitch;
extern f32 g_zm_item_get_up, g_zm_item_get_in;  // dev tuning (ITEMGET line)
// TP's damage polygons (thorns, electric floors...): TP marks them with the
// polygon's light-argument bits 0x60 (daAlink_c::checkPolyDamage:
// dKy_pol_argument_get & 0x60), not WW's surface codes 9 / 0x16 (TP's attribute
// 0 numbers surfaces differently - Link's house floor read as WW's damage)
inline bool ZmTpDamagePolyAny(const cBgS_PolyInfo& p) {
  return ::dComIfG_Bgsp().ChkPolySafe(p) &&
         (::dKy_pol_argument_get(&p) & 0x60) != 0;
}
// ... except TP's freezing ice (attribute 0 8): TP freezes him there
// (freeze_and_burn.inc), no flinch
inline bool ZmTpDamagePoly(const cBgS_PolyInfo& p) {
  return ZmTpDamagePolyAny(p) && ::dComIfG_Bgsp().GetPolyAtt0(p) != 8;
}
// TP's lava and void floors in WW's attribute codes (checkLavaFace): void =
// polygon argument 0x80 (daAlink_c::checkRestartRoom), lava = attribute 0 6;
// TP's attribute 0 8 is ICE, not WW's void - Snowpeak's frozen floors voided
// him out the moment he landed on them
inline int ZmTpLavaVoidCode(const cBgS_PolyInfo& p) {
  if (!::dComIfG_Bgsp().ChkPolySafe(p)) {
    return 0;  // dBgS_Attr_NORMAL_e
  }
  if (::dKy_pol_argument_get(&p) & 0x80) {
    return 8;  // dBgS_Attr_VOID_e
  }
  return ::dComIfG_Bgsp().GetPolyAtt0(p) == 6 ? 6 : 0;  // dBgS_Attr_LAVA_e
}
// TP's quicksand (quicksand.inc)
f32 ZmSandSink();  // his model's depth in TP's sand (TP mSinkShapeOffset)
// after his execute: sinking, speed, swallowed
void ZmSandFrame(daPy_lk_c* b);
// setWorldMatrix: his model down into the sand
void ZmSandConcat(daPy_lk_c* b);
// hanging by the Double Clawshot: the held claw's hook
bool ZmHangHeldHook(daPy_lk_c* b, cXyz* hook);
// hookshot_chain.inc: its chain this frame
void ZmHeldChainEntry(const cXyz& from, const cXyz& to);
// hookshot_hang.inc: up a vine wall onto TP's monkey bars
bool ZmClimbToMonkeyBars(daPy_lk_c* b);
class daBoomerang_c;
// hosted_item_actors.inc: TP's flight through a wind-caught lock
bool ZmBoomerangHoldAim(daBoomerang_c* b, cXyz* target);
// hosted_item_actors.inc: in TP's 10-frame hold
bool ZmBoomerangHolding(daBoomerang_c* b);
// hosted_item_actors.inc: a target reached
void ZmBoomerangReached(daBoomerang_c* b, const cXyz& pos);
// hosted_item_actors.inc: TP's R lock
void ZmBoomerangRLock(daBoomerang_c* b, const cXyz& sight, BOOL sight_bg);
// hosted_item_actors.inc: a spot lock's position
cXyz* ZmBoomerangSpot(daBoomerang_c* b, int i);
// hosted_item_actors.inc: BG at a spot lock
bool ZmBoomerangSpotBg(daBoomerang_c* b, const cXyz& cross);
// hosted_item_actors.inc: lock mark i is an R spot lock
bool ZmBoomerangMarkRed(int i);

// WW's actor toon colours (tevStr mColorC0 shade / mColorK0 lit: the two ends
// of the toon ramp, set by WW's kankyo per actor; tools/ww_port_patch.py points
// the player code's reads here). TP lights actors with GX lights instead and
// has no such pair, so a fixed daylight one, matched by eye to Wind Waker HD:
// shade a slightly blue grey, lit white. Tints his particles and the toon
// smoke.
inline GXColorS10& ZmActorC0() {
  static GXColorS10 c = {0x78, 0x78, 0x88, 0xFF};
  return c;
}
inline GXColor& ZmActorK0() {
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
// loaded; every emitter goes through WwParticleTrace.
inline JPABaseEmitter* dComIfGp_particle_set(ZM_PA_PARAMS) {
  dPa_control_c* pc = WwParticleControl();
  return WwParticleTrace(particle_id, pc ? pc->setNormal(ZM_PA_ARGS) : nullptr);
}
inline JPABaseEmitter* dComIfGp_particle_setP1(ZM_PA_PARAMS) {
  dPa_control_c* pc = WwParticleControl();
  return WwParticleTrace(particle_id,
                         pc ? pc->setNormalP1(ZM_PA_ARGS) : nullptr);
}
inline JPABaseEmitter* dComIfGp_particle_setToon(ZM_PA_PARAMS) {
  dPa_control_c* pc = WwParticleControl();
  return WwParticleTrace(particle_id, pc ? pc->setToon(ZM_PA_ARGS) : nullptr);
}
// tww dComIfGp_particle_setBombSmoke: the bomb's smoke clouds, WW's bomb-smoke
// callback (d_particle.cpp)
inline JPABaseEmitter* dComIfGp_particle_setBombSmoke(
    u16 particle_id, const cXyz* pos, const csXyz* angle = nullptr,
    const cXyz* scale = nullptr, u8 alpha = 0xFF) {
  dPa_control_c* pc = WwParticleControl();
  return WwParticleTrace(
      particle_id,
      pc ? pc->setBombSmoke(particle_id, pos, angle, scale, alpha) : nullptr);
}
inline JPABaseEmitter* dComIfGp_particle_setToonP1(ZM_PA_PARAMS) {
  dPa_control_c* pc = WwParticleControl();
  return WwParticleTrace(particle_id, pc ? pc->setToonP1(ZM_PA_ARGS) : nullptr);
}
inline JPABaseEmitter* dComIfGp_particle_setProjection(ZM_PA_PARAMS) {
  dPa_control_c* pc = WwParticleControl();
  return WwParticleTrace(particle_id,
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
  dPa_control_c* pc = WwParticleControl();
  return WwParticleTrace(
      particle_id,
      pc ? pc->setSingleRipple(particle_id, pos, angle, scale, alpha)
         : nullptr);
}
inline void dComIfGp_particle_setStripes(u16 particle_id, const cXyz* pos,
                                         const csXyz* angle, const cXyz* scale,
                                         u8 a, u16 b) {
  if (dPa_control_c* pc = WwParticleControl()) {
    pc->setNormalStripes(particle_id, pos, angle, scale, a, b);
  }
}
// (fire arrow heat haze)
inline void dComIfGp_particle_setSimple(u16 particle_id, cXyz* pos,
                                        u8 alpha = 0xFF) {
  static const GXColor kWhite = {0xFF, 0xFF, 0xFF, 0xFF};
  if (dPa_control_c* pc = WwParticleControl()) {
    pc->setSimple(particle_id, pos, alpha, kWhite, kWhite, 0);
  }
}
// WW's ground-type puff (dPa_control_c::setSimpleLand: grass clippings on
// grass, water spray, else toon smoke), used by his Deku Leaf swing and Skull
// Hammer smash only; TP's attribute 4 is grass as WW's.
inline JPABaseEmitter* dComIfGp_particle_setSimpleLand(
    int code, const cXyz* pos, const csXyz* angle, f32 s1, f32 s2, f32 s3,
    dKy_tevstr_c* tev_str, int* id, int flag) {
  dPa_control_c* pc = WwParticleControl();
  JPABaseEmitter* e =
      pc ? pc->setSimpleLand(code, pos, angle, s1, s2, s3, tev_str, id, flag)
         : nullptr;
  ::zm::Dev("WW ground puff: attribute {} -> particle {:#x}{}", code, *id,
            e ? "" : " (none)");
  return e ? WwParticleTrace(static_cast<u16>(*id), e) : nullptr;
}
inline void dComIfGp_particle_forceDeleteEmitter(JPABaseEmitter* emitter) {
  dPa_control_c::forceDeleteEmitter(emitter);
}
// WW's ground-attribute effect table (dPa_control_c::checkAtrCodeEffect: water
// splash, grass, else toon smoke) for setFootEffect: his roll's smoke trail,
// landing and grass/water steps (footstep dust on plain ground stays TP's,
// FootDust in body.inc; WW's setFootEffect makes none there).
inline s32 dComIfGp_particle_checkAtrCodeEffect(int code) {
  dPa_control_c* pc = WwParticleControl();
  return pc ? pc->checkAtrCodeEffect(code) : -1;
}
// WW's rain check for his wet drips (d_a_player_particle.inc): never.
inline BOOL dKyr_player_overhead_bg_chk() { return FALSE; }

// ---- audio -> ww_link/audio/sound.cc (Wind Waker's own sounds, played
// natively) ----
inline void mDoAud_seStart(u32 se, Vec* pos = nullptr, u32 param = 0,
                           s8 reverb = 0) {
  ::zm::WwSound(se, pos, param, reverb);
}
inline void mDoAud_seDeleteObject(const cXyz* pos) { ::zm::WwSeStopPos(pos); }
// WW's music: TP's plays on.
template <class... A>
inline void mDoAud_subBgmStart(A&&...) {}
template <class... A>
inline void mDoAud_subBgmStop(A&&...) {}
template <class... A>
inline void mDoAud_bgmStart(A&&...) {}
inline void mDoAud_setLinkShieldType(s32 type, s32 state) {
  ::zm::WwAudioLinkShield(type, state);
}
inline void mDoAud_setLinkSwordType(s32 type, s32 state) {
  ::zm::WwAudioLinkSword(type, state);
}
inline void mDoAud_setLinkBootsType(s32 type) { ::zm::WwAudioLinkBoots(type); }
// WW's boat: none in TP.
template <class... A>
inline void mDoAud_setLinkOnBoard(A&&...) {}
// ww_link/audio/battle_music.cc
inline void mDoAud_bgmSetSwordUsing(s32 on) { ::zm::WwBgmSwordUsing(on != 0); }
// The baton's music mute: no baton in TP.
template <class... A>
inline void mDoAud_taktModeMute(A&&...) {}
template <class... A>
inline void mDoAud_taktModeMuteOff(A&&...) {}
inline void mDoAud_bgmNowKaitengiri() { ::zm::WwBgmSpin(); }
// No WW main music plays here; the vowel is unused (WwVoice).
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
#include "generated/sheet_buttons.gen.h"
// Returns WW button label `ww_status` (dActStts_*) as TP's; unmapped: none.
inline u8 ZmTpButtonStatus(u8 ww_status) {
  for (const auto* row : zm::sheets::kButtonsAll) {
    if (row->ww_value_enum == ww_status) {
      return static_cast<u8>(row->tp_status_enum);
    }
  }
  return BUTTON_STATUS_NONE;
}
// WW's code also reads the labels back and compares them with its own values
// (the A-button roll checks for dActStts_ATTACK_e, talking for SPEAK...): reads
// map TP -> WW through the same rows.
inline u8 ZmWwButtonStatus(u8 tp_status) {
  for (const auto* row : zm::sheets::kButtonsAll) {
    if (static_cast<u8>(row->tp_status_enum) == tp_status) {
      return static_cast<u8>(row->ww_value_enum);
    }
  }
  return dActStts_BLANK_e;
}
inline u8 dComIfGp_getDoStatus() {
  return ZmWwButtonStatus(::dComIfGp_getDoStatus());
}
inline u8 dComIfGp_getRStatus() {
  return ZmWwButtonStatus(::dComIfGp_getRStatus());
}
inline u8 dComIfGp_getAStatus() {
  return ZmWwButtonStatus(::dComIfGp_getAStatus());
}
// (TP's "Lift" is emphasised: TP Link's
// setDoStatusEmphasys(BUTTON_STATUS_UNK_31) - grab_and_lift.inc ZmWwLiftable)
inline void dComIfGp_setDoStatus(u8 s) {
  ::dComIfGp_setDoStatus(ZmTpButtonStatus(s),
                         s == dActStts_LIFT_e
                             ? static_cast<u8>(::BUTTON_STATUS_FLAG_EMPHASIS)
                             : static_cast<u8>(0));
}
// TP draws R's prompt only when emphasised (d_meter2: isRSetFlag(2)); TP Link's
// push-pull "Grab" always is (setWallGrabStatus(BUTTON_STATUS_GRAB,
// BUTTON_STATUS_FLAG_EMPHASIS))
inline void dComIfGp_setRStatus(u8 s) {
  ::dComIfGp_setRStatus(ZmTpButtonStatus(s),
                        s == dActStts_GRAB_e
                            ? static_cast<u8>(::BUTTON_STATUS_FLAG_EMPHASIS)
                            : static_cast<u8>(0));
}
inline void dComIfGp_setAStatus(u8 s) {
  ::dComIfGp_setAStatus(ZmTpButtonStatus(s), 0);
}

// ---- Player status: WW's own words; flags whose TP reaction differs stay out
// of TP's (sheets/player_status.json) ----
#include "generated/sheet_player_status.gen.h"
// WW's player status words 0 and 1 as his code set them; TP's get only what
// the sheet lets through.
inline u32 g_zm_ww_status[2];
// Returns the WW flags of status word `word` kept out of TP's.
inline u32 ZmWithheldStatus(int word) {
  u32 mask = 0;
  for (const auto* row : zm::sheets::kPlayer_statusAll) {
    if (row->word_enum == word) {
      mask |= static_cast<u32>(row->ww_flag_enum);
    }
  }
  return mask;
}
// TP's flags standing in for withheld WW flags among f
inline u32 ZmTpStandInStatus(int word, u32 f) {
  u32 tp = 0;
  for (const auto* row : zm::sheets::kPlayer_statusAll) {
    if (row->word_enum == word && (f & static_cast<u32>(row->ww_flag_enum))) {
      tp |= static_cast<u32>(row->tp_flag_enum);
    }
  }
  return tp;
}
// Sets / clears flags: his own words take every flag, TP's the rest and the
// stand-ins.
inline void dComIfGp_setPlayerStatus0(int p, u32 f) {
  g_zm_ww_status[0] |= f;
  ::dComIfGp_setPlayerStatus0(
      p, (f & ~ZmWithheldStatus(0)) | ZmTpStandInStatus(0, f));
}
inline void dComIfGp_setPlayerStatus1(int p, u32 f) {
  g_zm_ww_status[1] |= f;
  ::dComIfGp_setPlayerStatus1(
      p, (f & ~ZmWithheldStatus(1)) | ZmTpStandInStatus(1, f));
}
inline void dComIfGp_clearPlayerStatus0(int p, u32 f) {
  g_zm_ww_status[0] &= ~f;
  ::dComIfGp_clearPlayerStatus0(
      p, (f & ~ZmWithheldStatus(0)) | ZmTpStandInStatus(0, f));
}
inline void dComIfGp_clearPlayerStatus1(int p, u32 f) {
  g_zm_ww_status[1] &= ~f;
  ::dComIfGp_clearPlayerStatus1(
      p, (f & ~ZmWithheldStatus(1)) | ZmTpStandInStatus(1, f));
}
// The camera's attention status as WW reads it: WW's "first person reached"
// (dCamAttnStts_SUBJECT, which hides him: checkPlayerNoDraw) is TP's 0x20
// (daAlink_c::draw hides TP Link on it).
inline u32 dComIfGp_checkCameraAttentionStatus(int i, u32 f) {
  // (on Epona, his bow view just left: epona.inc)
  if ((f & 0x2u) && ZmHorseFpHold()) {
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
#include "ww_link/player_unit/engine/ww_event_flags.inc"
inline BOOL dComIfGs_isEventBit(u16 f) { return ::zm::WwEventBit(f); }
inline void dComIfGs_onEventBit(u16 f) { ::zm::WwSetEventBit(f, true); }
inline void dComIfGs_offEventBit(u16 f) { ::zm::WwSetEventBit(f, false); }
// WW's temporary bits: the same store, keyed with bit 15 flipped.
inline BOOL dComIfGs_isTmpBit(u16 f) {
  return ::zm::WwEventBit(static_cast<u16>(f ^ 0x8000));
}

// ---- the WW body vs TP's player: engine calls that register Link go through
// daAlink_c ----
}  // namespace ww
namespace zm {
// one of his HD item models, lit like his body (body.inc)
void WwDrawHdItem(J3DModel* model);
// one of his HD effect models, unlit (body.inc)
void WwDrawHdEffect(J3DModel* model);
// a magic arrow's aura: not while the camera is inside it (body.inc)
void WwDrawArrowAura(J3DModel* model, int type);
// an ice arrow crystal shard: not while the camera is inside it (body.inc)
void WwDrawIceShard(J3DModel* model);
// a point within dist of the camera's eye (body.inc)
bool WwNearEye(const cXyz& p, f32 dist);
// hd_link.cc: his eyes and brows not lifted toward the camera (his face
// under TP's sand)
extern bool g_face_lift_off;
// ww_link/ww_items/telescope.cc: WW fopMsgStts_SCOPE_ACTIVE_e while his
// telescope view is open
u8 TelescopeScopeStatus();
// ww_link/ww_items/telescope.cc: TP's Hawkeye stick look for his telescope view
bool TelescopeLook(s16* shape_y, s16* body_x);
// ww_link/ww_items/telescope.cc: TP's camera pitch while his telescope view
// runs
void TelescopeCamX(s16* cam_x);
// ww_link/ww_items/telescope.cc: he is hidden for his telescope view (TP
// Hawkeye's cut)
bool TelescopeHidesLink();
// His boomerang is TP's Gale Boomerang process running WW's boomerang
// (ww_link/ww_items/boomerang.cc)
fopAc_ac_c* TpBoomerangCreate(const cXyz* pos, int room_no);
// After his boomerang ran: makes TP's Gale Boomerang follow it. Returns true
// when TP asked it to go.
bool TpBoomerangSync(fopAc_ac_c* shell, u32 mode, bool returning);
// Deletes TP's process when his boomerang is gone.
void TpBoomerangDelete(fopAc_ac_c* shell);
// TP's gale while it flies (after the shell follows)
void TpBoomerangGale(fopAc_ac_c* shell);
void TpBoomerangGaleDraw(fopAc_ac_c* shell);  // TP's whirlwind model
// something rides the gale (TP WIND_CATCH)
bool TpBoomerangCarrying(fopAc_ac_c* shell);
// TP's bomb explosion there, WW's look (ww_link/ww_items/bombs.cc)
void TpBombExplodeWw(const cXyz& pos);
// Clears what rides the gale (TP's WIND_CATCH) for a new throw.
void TpBoomerangCarryReset(fopAc_ac_c* shell);
// His arrows are TP's arrow processes running WW's arrows
// (ww_link/ww_items/arrows.cc)
fopAc_ac_c* TpArrowCreate(const cXyz* pos, int room_no);
// Deletes TP's arrow process when his arrow is gone.
void TpArrowDelete(fopAc_ac_c* shell);
}  // namespace zm
namespace ww {
// To WW's code the player is the WW body (its "am I the player" checks gate the
// stick and buttons).
inline fopAc_ac_c* dComIfGp_getPlayer(int idx) { return ::zm::WwPlayer(idx); }
inline fopAc_ac_c* dComIfGp_getLinkPlayer() { return ::zm::WwPlayer(0); }

// events (TP signatures add priority/flag; WW uses the defaults)
inline s32 fopAcM_orderTalkEvent(fopAc_ac_c* a, fopAc_ac_c* b) {
  return ::fopAcM_orderTalkEvent(::zm::WwTpActor(a), b, 0, 0);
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
  return ::fopAcM_orderDoorEvent(::zm::WwTpActor(a), b, 0, 0);
}
inline s32 fopAcM_orderTreasureEvent(fopAc_ac_c* a, fopAc_ac_c* b) {
  return ::fopAcM_orderTreasureEvent(::zm::WwTpActor(a), b, 0, 0);
}
inline BOOL dComIfGp_event_compulsory(void* a, const char* n = nullptr,
                                      u16 f = 0xFFFF) {
  return ::dComIfGp_event_compulsory(::zm::WwTpActor(a), n, f);
}
inline int dComIfGp_evmng_getMyStaffId(const char* n, fopAc_ac_c* a = nullptr,
                                       int t = 0) {
  return ::dComIfGp_evmng_getMyStaffId(n, a ? ::zm::WwTpActor(a) : nullptr, t);
}
// WW's demo actors (its own cutscenes): none here.
inline dDemo_actor_c* dComIfGp_demo_getActor(u8) { return nullptr; }

// scene changes WW Link would request (falling into the sea, warps): TP's own
// code handles voiding out and exits for Link, so these hand Link back to TP
// instead (::zm::WwRequestHandoff).
}  // namespace ww
namespace zm {
// ww_link/audio/item_get_fanfare.cc (FANGAP tuning line)
extern f32 g_zm_fanfare_gap;
}  // namespace zm
namespace ww {
template <class... A>
inline void dComIfGp_setNextStage(A&&...) {
  ::zm::WwRequestHandoff("scene change");
}
template <class... A>
inline void dStage_changeScene(A&&...) {
  ::zm::WwRequestHandoff("scene change");
}
template <class... A>
inline BOOL dStage_changeSceneExitId(A&&...) {
  ::zm::WwRequestHandoff("exit");
  return FALSE;
}
// switch_monkey_chain.inc: TP's own restart (TP Link's startRestartRoom);
// false: it killed him
bool ZmTpVoidOut();
template <class... A>
inline void dStage_restartRoom(A&&...) {
  if (ZmTpVoidOut()) {
    ::zm::WwRequestHandoff("void out");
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
inline s16& ZmItemTimeCount() {
  static s16 s_count = 0;
  return s_count;
}
inline s16 dComIfGp_getItemTimeCount() { return ZmItemTimeCount(); }
inline void dComIfGp_setItemTimeCount(int v) {
  ZmItemTimeCount() = static_cast<s16>(v);
}
template <class... A>
inline void dComIfGp_setItemTimeMax(A&&...) {}
inline void dComIfGp_clearItemTimeCount() { ZmItemTimeCount() = 0; }
inline u8 dComIfGp_getItemSwimTimerStatus() { return 0; }
inline void dComIfGp_startItemSwimTimer() {}
inline void dComIfGp_stopItemSwimTimer() {}
inline s16 dComIfGs_getFwaterTimer() { return 0; }
template <class... A>
inline void dComIfGs_startFwaterTimer(A&&...) {}
inline BOOL dComIfGs_checkGetItemNum(u8) { return FALSE; }
// (WW's collection (4, 1) = the Hero's Charm worn:
// ww_link/ww_items/heros_charm.cc; the rest of WW's collection isn't in TP)
inline BOOL dComIfGs_isCollect(int i, u8 b) {
  return i == 4 && b == 1 && ::zm::HerosCharmWorn();
}
// (port rule: checkNewItemChange)
inline int ZmCharmButton(daPy_lk_c*, u8 btn) {
  return ::zm::HerosCharmButton(btn);
}
// WW-only states (reserve item, the baton's metronome, the scope type): none.
template <class... A>
inline void dComIfGs_setReserveItemEmpty(A&&...) {}
inline void dComIfGp_setMetronomeOff() {}
inline void dComIfGp_setMetronomeOn() {}
inline u8 dComIfGp_getScopeType() { return 0; }
// WW's scope screen: ww_link/ww_items/telescope.cc
inline u8 dComIfGp_getScopeMesgStatus() { return ::zm::TelescopeScopeStatus(); }
// (port rule, procScope) TP's Hawkeye turns the view with the main stick: his
// angles by TP's rule (TP's camera follows them)
template <class P>
inline BOOL ZmTelescopeLook(P* p) {
  return ::zm::TelescopeLook(&p->shape_angle.y, &p->mBodyAngle.x);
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
inline f32 ZmStickX(u32 p) {
  float x, y;
  return ::zm::DevKeyStick(&x, &y) ? x : mDoCPd_c::getStickX(p);
}
inline f32 ZmStickY(u32 p) {
  float x, y;
  return ::zm::DevKeyStick(&x, &y) ? y : mDoCPd_c::getStickY(p);
}
// dev ZM_DEV_AIMAT (cannons.inc): body pitch to aim at, 0x7FFF = none
inline s16 g_zm_aim_pitch_set = 0x7FFF;
// Turns the aim as the GameCube camera does (above): `out_y` and `out_x` get
// his aim's yaw and pitch. Always TRUE.
template <class P>
inline BOOL ZmCalcSubjectAngle(P* p, s16* out_x, s16* out_y) {
  constexpr f32 kPitchMax = 70.0f, kRate = 0.04f, kYaw = 90.0f, kCurve = 1.0f;
  // CalcSubjectAngle's m388: -1..1 of the pitch range
  static f32 s_pitch = 0.0f;
  static u32 s_last_frame = 0;
  // aim starts
  if (g_Counter.mCounter0 - s_last_frame > 2) {
    s_pitch = static_cast<f32>(p->mBodyAngle.x) / cM_deg2s(kPitchMax);
  }
  if (g_zm_aim_pitch_set != 0x7FFF) {
    s_pitch =
        std::clamp(static_cast<f32>(g_zm_aim_pitch_set) / cM_deg2s(kPitchMax),
                   -1.0f, 1.0f);
  }
  s_last_frame = g_Counter.mCounter0;
  auto clamp_stick = [](f32 v) {
    return v > 0.7f ? 1.0f : v < -0.7f ? -1.0f : v / 0.7f;
  };
  // HD: stick up looks up
  const f32 sx = clamp_stick(ZmStickX(0)), sy = -clamp_stick(ZmStickY(0));
  const f32 yaw_rate = std::clamp(
      -::dCamMath::rationalBezierRatio(sx, kCurve) * kRate, -1.0f, 1.0f);
  s_pitch =
      std::clamp(s_pitch + ::dCamMath::rationalBezierRatio(sy, kCurve) * kRate,
                 -1.0f, 1.0f);
  *out_y = static_cast<s16>(cM_deg2s(kYaw * yaw_rate) + p->shape_angle.y);
  *out_x = static_cast<s16>(cM_deg2s(kPitchMax * s_pitch));
  return TRUE;
}
inline fopAc_ac_c* dComIfGp_getAgb() { return nullptr; }  // Tingle Tuner: none
// WW's detect checks (quake, light, attention): nothing detected here.
struct WwDetect {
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
inline WwDetect& dComIfGp_getDetect() {
  static WwDetect d;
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
inline void mDoAud_seStop(u32 se, u32 = 0) { ::zm::WwSeStopId(se); }
inline void mDoAud_linkVoiceStart(u32 voice, Vec* pos, u8, s8 reverb) {
  ::zm::WwVoice(voice, pos, reverb);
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
struct WwRippleCb {};
// The other eye packet.
struct mDoExt_offCupOnAupPacket {
  void entryOpa() {}
};
typedef int cPhs_State;
// WW Link's item actors (his boomerang...) aren't TP processes:
// ww_link/player_unit/ww_items/hosted_item_actors.inc hosts them, and WW code
// finds and deletes them through these (other actors go to TP as before).
fopAc_ac_c* ZmActorCreate(s16 name, u32 param, cXyz* pos);
fopAc_ac_c* ZmActorFind(fpc_ProcID id);
bool ZmActorDelete(fopAc_ac_c* actor);
// The WW actor behind a TP process that owns its colliders (TP's collision
// passes the owner to hit callbacks)
fopAc_ac_c* ZmActorOfOwner(fopAc_ac_c* owner);
fopAc_ac_c* ZmHookshotOfOwner(fopAc_ac_c* owner);  // hosted_item_actors.inc
// WW's fast create: creates his hosted actors only (ZmActorCreate);
// others: null.
template <class... A>
inline void* fopAcM_fastCreate(s16 name, u32 param, cXyz* pos, A&&...) {
  return ZmActorCreate(name, param, pos);
}
// An ID his gone (or going) WW actor had: its TP process (the shell, a TP
// arrow) may still be there, and is not the WW actor WW code asks for (an ice
// arrow's aura read TP's arrow as WW's at its delete: no re-nock)
bool ZmActorDeadId(fpc_ProcID id);
// Finds his hosted actors first; a gone one's ID finds nothing; else TP's
// search.
inline fopAc_ac_c* fopAcM_SearchByID(fpc_ProcID id) {
  if (fopAc_ac_c* a = ZmActorFind(id)) {
    return a;
  }
  if (ZmActorDeadId(id)) {
    return nullptr;
  }
  return ::fopAcM_SearchByID(id);
}
inline s32 fopAcM_SearchByID(fpc_ProcID id, fopAc_ac_c** out) {
  if (fopAc_ac_c* a = ZmActorFind(id)) {
    *out = a;
    return 1;
  }
  if (ZmActorDeadId(id)) {
    *out = nullptr;
    return 0;
  }
  return ::fopAcM_SearchByID(id, out);
}
// Deletes: his hosted actors are freed later (ZmActorDelete), others go to
// TP's delete.
inline s32 fopAcM_delete(fopAc_ac_c* actor) {
  return ZmActorDelete(actor) ? 1 : ::fopAcM_delete(actor);
}
// partner control switching (Medli/Makar): none in TP
inline void dComIfGp_att_ChangeOwner() {}

// ---- item slots: the TP item in X/Y as WW Link's code sees it
// (sheets/items.json) ----
#include "generated/sheet_items.gen.h"
// Slots 0/1 are X/Y in both games; TP has no Z item slot. Only finished items
// (rows not "planned") map. The X/Y value is TP's, or the WW item ring's
// (ww_link/ww_items/item_ring.cc, item_ring.h: a WW-only item on X/Y has its TP
// number 0xD8.., the bow combined with a WW magic arrow kTpBowFire/Ice/Light);
// a combined arrow whose row is still planned fires the bow's normal arrows.
inline u8 ZmWwItemOfTp(int tp_item) {
  for (const auto* row : zm::sheets::kItemsAll) {
    if (row->tp_item_enum != ::dItemNo_NONE_e && row->tp_item_enum == tp_item &&
        row->status[0] != 'p') {
      return static_cast<u8>(row->ww_item_enum);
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
  const u8 tp_item = ::zm::WwRingSelect(btn);
  const u8 ww = ZmWwItemOfTp(tp_item);
  if (ww == 0xFF && tp_item >= ::zm::kTpBowFire &&
      tp_item <= ::zm::kTpBowLight) {
    return ZmWwItemOfTp(::dItemNo_BOW_e);
  }
  return ww;
}

// ---- equipment: TP's equipped sword/shield -> WW Link's own
// (sheets/equipment.json) ----
#include "generated/sheet_equipment.gen.h"
// Returns TP's sword or shield `tp_item` as WW's item (0xFF: none).
inline u8 ZmWwEquip(u8 tp_item) {
  for (const auto* row : zm::sheets::kEquipmentAll) {
    if (row->tp_item_enum == tp_item) {
      return static_cast<u8>(row->ww_item_enum);
    }
  }
  return 0xFF;  // dItemNo_NONE
}
// WW Link's sword hits use TP Link's attack power for the swing class (WW's
// values are WW's scale): spl 0 = normal swing, otherwise finisher/jump/spin.
// Other attack types keep WW's value.
inline int ZmTpSwordAtp(int ww_atp, int spl) {
  for (const auto* row : zm::sheets::kEquipmentAll) {
    if (row->tp_item_enum == ::dComIfGs_getSelectEquipSword() &&
        row->tp_atp_normal > 0) {
      return static_cast<int>(spl == 0 ? row->tp_atp_normal
                                       : row->tp_atp_finish);
    }
  }
  return ww_atp;
}
// A TP attack's class (AT spl) in WW's numbering for his damage code
// (sheets/attack_classes.json): TP's small hits and guard breakers would
// otherwise be unguardable to him.
template <class Spl>
inline Spl ZmTpAtSpl(Spl tp_spl) {
  return static_cast<Spl>(::zm::WwAtSplFromTp(static_cast<int>(tp_spl)));
}
// WW slots: 0 sword, 1 shield, 2 bracelet/other
inline u8 dComIfGs_getSelectEquip(int i_no) {
  if (i_no == 0) {
    return ZmWwEquip(::dComIfGs_getSelectEquipSword());
  }
  if (i_no == 1) {
    return ZmWwEquip(::dComIfGs_getSelectEquipShield());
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
// conversion (resources.cc) ----
inline void* dComIfG_getObjectRes(const char* arc, int idx) {
  if (!std::strcmp(arc, "Link") || !std::strcmp(arc, "Always")) {
    return ::zm::WwResGet(arc, idx);
  }
  return ::dComIfG_getObjectRes(arc, idx);
}
inline JKRArchive* dComIfGp_getAnmArchive() { return ::zm::WwAnmArchive(); }
// (renamed by macro: TP's same-signature functions would be found by argument
// lookup too)
inline u32 ww_JKRReadIdxResource(void* buf, u32 size, u32 idx,
                                 JKRArchive* arc) {
  if (arc == ::zm::WwAnmArchive()) {
    return ::zm::WwReadIdx(buf, size, idx);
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

// Animations read by index into raw buffers (WwReadIdx): material animations
// aren't converted yet, so a buffer the read didn't fill gets an empty
// animation (updates no material).
template <class T>
inline T* WwAnmLoadOrEmpty(const void* buffer) {
  if (buffer != nullptr && std::memcmp(buffer, "J3D1", 4) == 0) {
    return static_cast<T*>(J3DAnmLoaderDataBase::load(buffer));
  }
  return new T();
}

// Parry windows: WW enemies publish them (fopEn_enemy_c::setBtAttackData); TP's
// enemies don't, so parry.cc works them out from each TP enemy's attack
// state (type 0 = no chance).
}  // namespace ww
#include "ww_link/moves/parry.h"
namespace ww {
inline u8 ww_enemy_bt_AttackType(const fopAc_ac_c* e) {
  return ::zm::TpParryWindow(e).type;
}
inline f32 ww_enemy_bt_StartFrame(const fopAc_ac_c* e) {
  return ::zm::TpParryWindow(e).start;
}
inline f32 ww_enemy_bt_NowFrame(const fopAc_ac_c* e) {
  return ::zm::TpParryWindow(e).now;
}
inline f32 ww_enemy_bt_EndFrame(const fopAc_ac_c* e) {
  return ::zm::TpParryWindow(e).end;
}
inline f32 ww_enemy_bt_MaxDis(const fopAc_ac_c* e) {
  return ::zm::TpParryWindow(e).max_dis;
}
inline f32 ww_enemy_bt_Height(const fopAc_ac_c* e) {
  return ::zm::TpParryWindow(e).height;
}
inline f32 ww_enemy_bt_BodyR(const fopAc_ac_c* e) {
  return ::zm::TpParryWindow(e).body_r;
}
class daPy_lk_c;
// parry.inc: WW showed the chance (port rule)
void ZmParryPrompt(daPy_lk_c* b, const fopAc_ac_c* enemy);
// parry.inc: A took it (port rule)
void ZmParryStart(daPy_lk_c* b, const fopAc_ac_c* enemy);
// parry.inc: lab spawn / traces (WwLabSetup)
void ZmParryLab(const fopAc_ac_c* link, daPy_lk_c* b);
// parry.inc: TP cut type per enemy (body.inc)
void ZmParryCutType(::daAlink_c* alink, daPy_lk_c* b);
// parry.inc: the parried enemy can't hit him (body.inc)
void ZmParryGuard(daPy_lk_c* b);
// parry.inc: the move follows the enemy (port rules)
void ZmParryTrack(daPy_lk_c* b);
// parry.inc: the cut faces it (port rules)
void ZmParryCutAim(daPy_lk_c* b);
// parry.inc: the roll faces it (port rule)
void ZmParryRollFace(daPy_lk_c* b);
// parry.inc: locked on to Ganondorf in his duel (port rule)
bool ZmParryGanon(const daPy_lk_c* b);
// TP's Wooden Sword (TP's al_SWB toon-shaded, wooden_sword.inc)
#include "ww_link/player_unit/tp_items/wooden_sword_decls.inc"
// TP's wooden shields (wooden_shields.inc)
#include "ww_link/player_unit/tp_items/wooden_shields_decls.inc"

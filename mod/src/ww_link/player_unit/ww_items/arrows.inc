// WW Link's arrows (tww d_a_arrow.cpp, inside namespace ww): what the arrow
// needs from WW's engine, in TP's terms. Included in player_unit.cc before the
// arrow's code.

constexpr f32 FLOAT_MAX = 3.402823466e+38f;  // tww's

// tww's HIO debug registers (REGn_F / REGn_S): zero in a release build
#define REG0_F(i) 0.0f
#define REG0_S(i) 0
#define REG8_F(i) 0.0f

// Elemental arrows (fire/ice/light, user picks 2026-10-30): WW's scene tint
// where they land (ww_link/ww_items/magic_arrows.cc); the WW effect actors TP
// has no profile for (ARROW_LIGHTEFF, ARROW_ICEEFF) run hosted
// (hosted_item_actors.inc).
}  // namespace ww
namespace zm {
void ArrowTintOn(int mode);  // ww_link/ww_items/magic_arrows.cc
// ww_link/ww_items/magic_arrows.cc: TP's torches light (lantern-type fire)
void FireArrowProbe(const cXyz& pos);
}  // namespace zm
namespace ww {
// WW's scene tint where an elemental arrow lands (`mode` as WW passes it);
// the position is not used.
inline void dKy_arrowcol_chg_on(cXyz*, int mode) { ::zm::ArrowTintOn(mode); }
// The type his next arrow is nocked with: the WW arrow combined with the bow on
// its TP button (the item ring's combine; WW's own R swap is off: user pick).
// WW's daArrow_c types: 0 normal, 1 fire, 2 ice, 3 light.
//
// (hosted_item_actors.inc: a magic arrow made on Epona, the combo on TP's
// button) g_zm_arrow_type_override holds that type while hosted_item_actors.inc
// makes the arrow, -1 otherwise.
inline int g_zm_arrow_type_override = -1;
// Returns the type for an arrow being made (daArrow_c's m_keep_type): the
// override when set, else the arrow combined with the bow on his ready button.
inline u8 ZmArrowKeepType() {
  if (g_zm_arrow_type_override >= 0) {
    return static_cast<u8>(g_zm_arrow_type_override);
  }
  daPy_lk_c* link = daPy_getPlayerLinkActorClass();
  if (link == nullptr) {
    return 0;
  }
  const int a = ::zm::WwRingArrow(link->mReadyItemBtn);
  return a == ::zm::kRingFireArrow    ? 1
         : a == ::zm::kRingIceArrow   ? 2
         : a == ::zm::kRingLightArrow ? 3
                                      : 0;
}
// TP's material for each: fire, ice, light (Zelda's light arrow)
inline u8 ZmArrowMtrl(int type) {
  return type == 1   ? static_cast<u8>(::dCcD_MTRL_FIRE)
         : type == 2 ? static_cast<u8>(::dCcD_MTRL_ICE)
         : type == 3 ? static_cast<u8>(::dCcD_MTRL_LIGHT)
                     : static_cast<u8>(::dCcD_MTRL_NONE);
}
// hosted_item_actors.inc
fpc_ProcID fopAcM_createChild(s16 name, fpc_ProcID parent, u32 param, cXyz* pos,
                              int room_no, csXyz* angle);

// WW's bow slot item says which arrows he owns (Hero's Bow, + Fire & Ice, +
// Light): TP has no magic arrows, so the plain Hero's Bow until the magic items
// stage gives them.
inline u8 dComIfGs_getItem(int ww_slot) {
  return ww_slot == dInvSlot_BOW_e ? static_cast<u8>(dItemNo_BOW_e)
                                   : static_cast<u8>(dItemNo_NONE_e);
}

// Princess Zelda's light arrows (Ganondorf fight) only: she never shoots WW
// arrows in TP.
struct daPz_c : fopAc_ac_c {
  MtxP getRightHandMatrix() { return nullptr; }
};

// WW sticks arrows into an enemy's bones through its joint-hit list (JntHit_c).
// TP's enemies carry the same kind of data as dJntCol_c (fopAcM_GetJntCol),
// which TP's own arrows use: this gives WW's interface over it. Both keep the
// hit as a joint-local offset; WW's is an angle, TP's a direction, turned into
// WW's angle here with the convention WW's arrow model uses (forward =
// ZXYrot(x, y) * +Z, x = atan2(-y, xz): cXyz::atan2sY_XZ), so WW's
// setStopActorMatrix places the arrow unchanged.
struct JntHit_c {
  // The actor's TP joint collision; null when it has none.
  ::dJntCol_c* mCol = nullptr;
  J3DModel* getModel() { return mCol->mModel; }
  // Joint number, or WW's codes, which TP kept: -1 JntHitIdx_NONE_e (pass
  // through), -3 JntHitIdx_DELETE_e (the arrow ends at the hit); TP adds -2, a
  // shield joint.
  int searchJntHitPosAngleOffset(cXyz* hit_pos, csXyz* angle, cXyz* offset_pos,
                                 csXyz* offset_angle) {
    // no joint data: TP's arrow ends at the hit (Bokoblins)
    if (!mCol) {
      return JntHitIdx_DELETE_e;
    }
    cXyz dir;
    const int r =
        mCol->getArrowOffsetPosAndAngle(hit_pos, angle, offset_pos, &dir);
    if (r >= 0) {
      offset_angle->set(dir.atan2sY_XZ(), dir.atan2sX_Z(), 0);
    }
    return r;
  }
};
// Every actor answers: WW's enemies all have joint data, TP's don't (Bokoblins
// have none), and TP's arrow ends at the hit on those (TP d_a_arrow.cpp
// procMove) where WW's would fly through.
inline JntHit_c* fopAcM_GetJntHit(fopAc_ac_c* actor) {
  static JntHit_c s_hit;
  s_hit.mCol = ::fopAcM_GetJntCol(actor);
  return &s_hit;
}

// The Wind Waker body next to TP's player. Included at the end of player_tu.cpp
// (outside namespace ww, after tww's code), so it sees ww::daPy_lk_c.
//
// TP's daAlink_c stays the registered player: every TP actor, the camera and
// the event system keep talking to it. While WW Link is active,
// daAlink_c::execute is replaced by the body's execute (tww's own update:
// input, procs, movement, collision against TP's world, animation), and the
// result is copied onto daAlink_c each frame. TP-only situations hand Link back
// to daAlink_c's own code.
// It opens namespaces ww and zm itself.

namespace ww {

// First-person bow arms, posed for the camera as Wind Waker HD does (user:
// break the model, stretch the arms): the string arm a long strip from the
// bottom-left corner to the hand, the bow arm running off the bottom-right
// corner. Per joint, an extra rotation (degrees, X/Y/Z, after the animation's)
// and a factor on its offset from its parent (stretches the bone before it).
// Only while his bow view is first person.
// ZM_DEV_FPARM="joint:rx,ry,rz,len;..." overrides the table (dev sweeps).
struct FpArmJoint {
  int joint;
  f32 rx, ry, rz, len;
};
// Returns the table: ZM_DEV_FPARM's joints, read on the first call (empty
// without it).
inline const std::vector<FpArmJoint>& fp_arm_table() {
  static std::vector<FpArmJoint> s_table = [] {
    std::vector<FpArmJoint> t;
    if (const char* v = std::getenv("ZM_DEV_FPARM")) {
      for (const char* p = v; *p;) {
        FpArmJoint j = {0, 0.0f, 0.0f, 0.0f, 1.0f};
        if (std::sscanf(p, "%d:%f,%f,%f,%f", &j.joint, &j.rx, &j.ry, &j.rz,
                        &j.len) >= 2) {
          t.push_back(j);
        }
        const char* e = std::strchr(p, ';');
        if (!e) {
          break;
        }
        p = e + 1;
      }
    }
    return t;
  }();
  return s_table;
}

// The Double Clawshot's right-hand shots: WW's pose with his arms swapped and
// mirrored (WW has no right-hand hookshot animation; user: alternate hands,
// mirrored pose). cl's arms are mirror images in their parents' frames,
// mirrored across the local z axis (rest poses: shoulder and upper arm Euler
// (x, y, z) <-> (-x, -y, z), forearm the same, the hands a fixed roll apart): a
// joint's local rotation goes to its partner as q -> (-qx, -qy, qz, qw) times
// the rest correction conj(S(rest)) * partner rest, its translation with z
// negated. The callback runs in joint order (left arm 5-8, then right 9-12):
// the right arm takes the left's pose of this frame, the left the right's of
// the last frame.
namespace {
constexpr int kArmL[4] = {CL_JNT_LSHOULDER_JNT_e, CL_JNT_LARMA_JNT_e,
                          CL_JNT_LARMB_JNT_e, CL_JNT_CL_LHANDA_e};
constexpr int kArmR[4] = {CL_JNT_RSHOULDER_JNT_e, CL_JNT_RARMA_JNT_e,
                          CL_JNT_RARMB_JNT_e, CL_JNT_CL_RHANDA_e};
// Each arm joint's own WW pose as the callback last saw it (rotation,
// transform; g_armHave: seen yet), kept for its mirror partner.
Quaternion g_armQ[CL_NUM_JNTS_e];
J3DTransformInfo g_armT[CL_NUM_JNTS_e];
bool g_armHave[CL_NUM_JNTS_e] = {};

// the reflected axis of the arms' parent frames (dev: ZM_DEV_ARMMIR=x|y|z)
int g_armMirAxis = 2;
// Returns rotation `q` mirrored by the reflection of axis g_armMirAxis.
Quaternion quat_mirror(const Quaternion& q) {
  switch (g_armMirAxis) {
    case 0: return Quaternion{q.x, -q.y, -q.z, q.w};
    case 1: return Quaternion{-q.x, q.y, -q.z, q.w};
    default: return Quaternion{-q.x, -q.y, q.z, q.w};
  }
}
Quaternion quat_conj(const Quaternion& q) {
  return Quaternion{-q.x, -q.y, -q.z, q.w};
}
// Returns joint `jnt`'s rest rotation in cl's model data.
Quaternion rest_quat(daPy_lk_c* b, int jnt) {
  const J3DTransformInfo& t =
      b->mpCLModelData->getJointNodePointer(jnt)->getTransformInfo();
  Quaternion q;
  JMAEulerToQuat(t.mRotation.x, t.mRotation.y, t.mRotation.z, &q);
  return q;
}
// the partner's local pose mirrored onto this joint
void arm_mirror_from(daPy_lk_c* b, int jnt, int partner, J3DTransformInfo* info,
                     Quaternion* quat) {
  if (!g_armHave[partner]) {
    return;
  }
  const Quaternion corr = [&] {
    Quaternion c, a = quat_conj(quat_mirror(rest_quat(b, partner))),
                  r = rest_quat(b, jnt);
    mDoMtx_QuatConcat(&a, &r, &c);
    return c;
  }();
  Quaternion m = quat_mirror(g_armQ[partner]);
  mDoMtx_QuatConcat(&m, &corr, quat);
  info->mScale = g_armT[partner].mScale;
  info->mTranslate = g_armT[partner].mTranslate;
  if (g_armMirAxis == 0) {
    info->mTranslate.x = -info->mTranslate.x;
  } else if (g_armMirAxis == 1) {
    info->mTranslate.y = -info->mTranslate.y;
  } else {
    info->mTranslate.z = -info->mTranslate.z;
  }
}
}  // namespace

// At the end of WW's joint callback, per joint of cl (its local pose `info`,
// `quat`, changed in place): his legs in TP's sand, the Double Clawshot's and
// the Ball and Chain's mirrored arms and torso, and the first-person bow table.
void zm_fp_arm_pose(daPy_lk_c* b, int joint_no, J3DTransformInfo* info,
                    Quaternion* quat) {
  // drowning in TP's sand: his legs stay under it (ww_sand.inc)
  zm_sand_legs(joint_no, info);
  static const bool s_axisRead = [] {
    if (const char* v = std::getenv("ZM_DEV_ARMMIR")) {
      g_armMirAxis = v[0] == 'x' ? 0 : v[0] == 'y' ? 1 : 2;
    }
    return true;
  }();
  (void)s_axisRead;
  // his torso too: WW's hookshot aim turns his chest to bring the left shoulder
  // forward; with only the arms swapped that twist pointed the right arm out
  // sideways (user). The torso joints are their own mirror partners (frames
  // lateral along z; rests symmetric). BODY_CHN carries his aim (mBodyAngle,
  // added in WW's callback before this) and stays. Dev: ZM_DEV_TORSOMIR=list of
  // joint numbers.
  static std::vector<int> s_torso = [] {
    // head too: it kept the left-handed counter-turn
    std::vector<int> t = {CL_JNT_STOMACH_JNT_e, CL_JNT_CHEST_JNT_e,
                          CL_JNT_NECK_JNT_e, CL_JNT_HEAD_JNT_e};
    if (const char* v = std::getenv("ZM_DEV_TORSOMIR")) {
      t.clear();
      for (const char* p = v; *p;) {
        t.push_back(std::atoi(p));
        const char* e = std::strchr(p, ',');
        if (!e) {
          break;
        }
        p = e + 1;
      }
    }
    return t;
  }();
  if ((g_zmHookRight && zm_hook_double(b)) || zm_ironball_mirror(b)) {
    for (int t : s_torso) {
      if (t != joint_no) {
        continue;
      }
      if (joint_no == CL_JNT_HEAD_JNT_e) {
        // WW turned his head toward what he looks at (jointBeforeCB: head gets
        // m3564 as Euler (y, z, x): Euler(x, y, 0) then Euler(0, 0, z) after
        // the animation): only the animation is mirrored, his look kept
        // (mirrored, it looked the other way: user, head broken)
        const s16 lx = b->m3564.y, ly = b->m3564.z, lz = b->m3564.x;
        Quaternion lxy, lzq, look, look_inv, anim, tmp;
        JMAEulerToQuat(lx, ly, 0, &lxy);
        JMAEulerToQuat(0, 0, lz, &lzq);
        mDoMtx_QuatConcat(&lxy, &lzq, &look);
        look_inv = quat_conj(look);
        mDoMtx_QuatConcat(quat, &look_inv, &anim);
        tmp = quat_mirror(anim);
        mDoMtx_QuatConcat(&tmp, &look, quat);
      } else {
        *quat = quat_mirror(*quat);
      }
      info->mTranslate.z = -info->mTranslate.z;
    }
  }
  for (int i = 0; i < 4; ++i) {
    const bool left = joint_no == kArmL[i], right = joint_no == kArmR[i];
    if (!left && !right) {
      continue;
    }
    g_armQ[joint_no] = *quat;  // WW's own pose, kept for the partner
    g_armT[joint_no] = *info;
    g_armHave[joint_no] = true;
    if ((g_zmHookRight && zm_hook_double(b)) || zm_ironball_mirror(b)) {
      arm_mirror_from(b, joint_no, left ? kArmR[i] : kArmL[i], info, quat);
    }
    break;
  }
  if (!b->checkPlayerNoDraw() || !b->checkBowItem(b->mEquipItem)) {
    return;
  }
  for (const FpArmJoint& j : fp_arm_table()) {
    if (j.joint != joint_no) {
      continue;
    }
    if (j.rx != 0.0f || j.ry != 0.0f || j.rz != 0.0f) {
      Quaternion add, cur = *quat;
      JMAEulerToQuat(s16(j.rx * 182.044f), s16(j.ry * 182.044f),
                     s16(j.rz * 182.044f), &add);
      mDoMtx_QuatConcat(&cur, &add, quat);
    }
    info->mTranslate.x *= j.len;
    info->mTranslate.y *= j.len;
    info->mTranslate.z *= j.len;
  }
}

// tww's makeBgWait (create phase 3), reduced to what a body joining a running
// TP scene needs: settle on TP's ground, choose the starting proc, bind the
// animation calculators to the joints and pose once. WW's start modes,
// restart-room saves and ship starts belong to WW's scenes and stay out.
inline bool ww_body_start(daPy_lk_c* b) {
  b->mAcch.CrrPos(*dComIfG_Bgsp());
  if (b->mAcch.GetGroundH() == -G_CM3D_F_INF) {
    return false;
  }
  b->setWaterY();
  b->setRoomInfo();
  if (b->changeSwimProc()) {
    b->procSwimWait_init(0);
    b->m34C2 = 0;
  } else if (b->current.pos.y - b->mAcch.GetGroundH() > 30.1f) {
    b->procFall_init(1, 0.0f);
  } else {
    b->procWait_init();
  }
  b->m_old_fdata->initOldFrameMorf(0.0f, 0, CL_NUM_JNTS_e);
  b->setWorldMatrix();
  b->mpCLModelData->getJointNodePointer(CL_JNT_LINK_ROOT_e)
      ->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UNDER_e]);
  b->mpCLModelData->getJointNodePointer(CL_JNT_BODY_CHN_e)
      ->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UPPER_e]);
  b->mpCLModelData->getJointNodePointer(CL_JNT_WAIST_CHN_e)
      ->setMtxCalc(b->m_pbCalc[daPy_lk_c::PART_UNDER_e]);
  b->checkOriginalHatAnimation();
  b->animeUpdate();
  b->mpCLModel->calc();
  b->mpKatsuraModel->setBaseTRMtx(b->mpCLModel->getAnmMtx(CL_JNT_HEAD_JNT_e));
  b->mpKatsuraModel->calc();
  b->mpYamuModel->setBaseTRMtx(b->mpCLModel->getAnmMtx(CL_JNT_HEAD_JNT_e));
  b->mpYamuModel->calc();
  b->setItemModel();
  b->mCyl.SetC(b->current.pos);
  b->setAttentionPos();
  b->m3580 = dComIfG_Bgsp()->GetGroundCode(b->mAcch.m_gnd);
  b->m357C = b->m3580;
  return true;
}

}  // namespace ww

// his sword moves as TP cut types (sheets/cut_types.json)
#include "gen/sheet_cut_types.gen.hpp"

namespace zm {

// bridge.cpp: TP's player and the WW body the bridge works with (null, null:
// none).
void ww_bridge_set(daAlink_c* alink, const void* ww_body);
u8* ww_res_load(const std::string& rel);  // ww/resources.cpp
JKRHeap* ww_res_heap();                   // ww/resources.cpp: his resource heap
// bridge.cpp: whether WW code asked to hand Link to TP this frame (its reason
// in `*why`, if `why` is not null); the request is cleared.
bool ww_take_handoff_request(const char** why);

namespace {

// The WW body (null: none yet, or released).
ww::daPy_lk_c* g_body = nullptr;
void* g_bodyMem = nullptr;  // (its memory, in HD Link's heap)
// Making the body failed; set back by ww_body_destroy.
bool g_bodyFailed = false;
// the daAlink_c the body belongs to
fpc_ProcID g_owner = fpcM_ERROR_PROCESS_ID_e;

// While he aims an item, TP's item-aim camera is centred on his eye moved per
// sheets/items.json (aim_cam_*), framing him as Wind Waker HD does (boomerang
// over the shoulder; the bow has its own camera, ww_bow_camera); otherwise it
// is his eye.
cXyz ww_aim_camera_eye(ww::daPy_lk_c* b) {
  // (rows generated inside namespace ww)
  if (b->mCurProc == ww::daPy_lk_c::daPyProc_ROPE_SUBJECT_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_ROPE_THROW_CATCH_e) {
    // Grappling Hook aim (TP camera mode 7, over his shoulder): pitched up,
    // that camera swings down behind him into what stands beside him (the ranch
    // weeds filled the view, hook critic r1); TP Link's own Clawshot aims from
    // his eye, above them - the pivot rises with the aim pitch (WW: negative
    // body angle x = looking up) to keep it there
    static f32 s_rise = 120.0f;
    // dev
    if (const char* v = std::getenv("ZM_DEV_ROPECAMRISE")) {
      s_rise = f32(std::atof(v));
    }
    // (held from the throw while the hook is out: his body pitch eases back to
    // level then)
    static f32 s_up = 0.0f;
    fopAc_ac_c* hook = b->mActorKeepEquip.getActor();
    if (hook == nullptr || fopAcM_GetParam(hook) == 0) {
      s_up = std::clamp(-f32(b->mBodyAngle.x) / f32(0x3000), 0.0f, 1.0f);
    }
    // (at least 50 at level aim: TP's weeds beside him reached into the view
    // there too - hook critic r2)
    static f32 s_min = 50.0f;
    // dev
    if (const char* v = std::getenv("ZM_DEV_ROPECAMMIN")) {
      s_min = f32(std::atof(v));
    }
    return cXyz(b->eyePos.x, b->eyePos.y + s_min + s_up * (s_rise - s_min),
                b->eyePos.z);
  }
  if (b->mCurProc != ww::daPy_lk_c::daPyProc_BOOMERANG_SUBJECT_e &&
      b->mCurProc != ww::daPy_lk_c::daPyProc_ZM_CROD_SUBJECT_e) {
    return b->eyePos;
  }
  const auto& row = ::ww::zm::sheets::kItems_boomerang;
  f32 side = f32(row.aim_cam_side), up = f32(row.aim_cam_up),
      forward = f32(row.aim_cam_forward);
  // dev: framing sweeps
  if (const char* v = std::getenv("ZM_DEV_AIMCAM")) {
    std::sscanf(v, "%f,%f,%f", &side, &up, &forward);
  }
  const s16 yaw = b->shape_angle.y;
  const f32 s = cM_ssin(yaw), c = cM_scos(yaw);
  // local +x is his left (facing +z)
  return cXyz(b->eyePos.x + side * c + forward * s, b->eyePos.y + up,
              b->eyePos.z - side * s + forward * c);
}

// Copies `src`'s position (current and old), facing and speeds onto `dst`.
void copy_pose(fopAc_ac_c* dst, const fopAc_ac_c* src) {
  dst->current = src->current;
  dst->old = src->old;
  dst->shape_angle = src->shape_angle;
  dst->speed = src->speed;
  dst->speedF = src->speedF;
}

// TP Link's footstep dust (daAlink_c::setEffect, d_a_alink_effect.inc): on the
// frame a foot lands, TP hands that foot's position to its ground-coloured dust
// effect for one frame. WW's own code marks the same moments
// (daPyRFlg0_LEFT/RIGHT_FOOT_ON_GROUND, from each animation's foot-on frames)
// for its setFootEffect, whose particles don't exist in TP; WW Link gets TP's
// dust at those moments instead.
dPaPoT_c g_footFx;
bool g_footFxReady = false;  // (g_footFx set up for this body's collision)

// Gives TP's dust to each of his feet that landed this frame.
void foot_dust(daAlink_c* alink) {
  ww::daPy_lk_c* b = g_body;
  if (!g_footFxReady) {
    std::memset(static_cast<void*>(&g_footFx), 0, sizeof(g_footFx));
    g_footFx.init(&b->mAcch, daAlinkHIO_basic_c0::m.mWaterSurfaceEffectHeight,
                  125.0f);
    g_footFxReady = true;
  }
  static const ww::daPy_lk_c::daPy_RFLG0 kFlag[2] = {
      ww::daPy_lk_c::daPyRFlg0_LEFT_FOOT_ON_GROUND,
      ww::daPy_lk_c::daPyRFlg0_RIGHT_FOOT_ON_GROUND};
  static const int kFoot[2] = {ww::CL_JNT_LFOOT_JNT_e, ww::CL_JNT_RFOOT_JNT_e};
  static const int kToe[2] = {ww::CL_JNT_LTOE_JNT_e, ww::CL_JNT_RTOE_JNT_e};
  const f32 ground = b->mAcch.GetGroundH();
  cXyz pos[2];
  const cXyz* landed[2] = {nullptr, nullptr};
  for (int i = 0; i < 2; ++i) {
    if (!b->mAcch.ChkGroundHit() || !b->checkResetFlg0(kFlag[i])) {
      continue;
    }
    MtxP foot = b->mpCLModel->getAnmMtx(kFoot[i]);
    MtxP toe = b->mpCLModel->getAnmMtx(kToe[i]);
    pos[i].set(0.5f * (foot[0][3] + toe[0][3]), ground,
               0.5f * (foot[2][3] + toe[2][3]));
    landed[i] = &pos[i];
  }
  g_footFx.setEffectTwo(&alink->tevStr, &b->current.pos, 0, 0, nullptr,
                        landed[0], landed[1], &b->current.angle, nullptr,
                        fopAcM_GetRoomNo(alink), 0.0f, std::abs(b->speedF));
}

// A J3DFrameCtrl with a huge rate never leaves its loop-wrap (frame - length ==
// frame), which froze the game once. Catch it after WW's update, trace what
// produced it, and reset it.
void guard_anim_rates() {
  ww::daPy_lk_c* b = g_body;
  J3DFrameCtrl* ctrls[] = {&b->mFrameCtrlUnder[0], &b->mFrameCtrlUnder[1],
                           &b->mFrameCtrlUpper[0], &b->mFrameCtrlUpper[1],
                           &b->mFrameCtrlUpper[2]};
  for (int i = 0; i < int(std::size(ctrls)); ++i) {
    J3DFrameCtrl* c = ctrls[i];
    const f32 rate = c->getRate(), frame = c->getFrame();
    if (std::isfinite(rate) && std::abs(rate) < 100.0f &&
        std::isfinite(frame) && std::abs(frame) < 100000.0f) {
      continue;
    }
    ::zm::dev(
        "BAD ANIM RATE ctrl {} rate {} frame {} end {} | proc {} dir {} m34C3 {} normalSpeed {} maxNormal {} stick {} speedF {}",
        i, rate, frame, c->getEnd(), int(b->mCurProc), int(b->mDirection),
        int(b->m34C3), b->mNormalSpeed, b->mMaxNormalSpeed, b->mStickDistance,
        b->speedF);
    c->setRate(1.0f);
    c->setFrame(0.0f);
  }
}

}  // namespace

// His bow aim on TP's camera (ww/tp_camera.cpp): Wind Waker's subject camera
// with its bow style (tww d_camera.cpp subjectCamera, d_cam_type.cpp mode 10 =
// style SX01, d_cam_style.cpp SX01: p0 20, p1 0, p5 -2, p10 40, p25 50): centre
// = his attention point + (p1, p5, p0) = (0, -2, 20) in his aim's frame
// (subjectCamera: xyzRotateX(camRel, angX) then xyzRotateY, so the offset turns
// with his pitch too), eye = 40 behind the centre along the aim, field of view
// 50; eased in from TP's view over 10 frames (subjectCamera's start: centre +=
// (target - centre) / framesLeft).
//
// ww_bow_camera ran this frame (ww/tp_camera.cpp: its near plane)
bool g_bowCameraActive = false;
cXyz g_fpEye, g_fpDir(0.0f, 0.0f, 1.0f);  // its eye and view direction

// Returns true while his bow (or hookshot) aim view is on, with its eye,
// centre and field of view in `*eye`, `*center`, `*fovy` (eased in from TP's
// `tp_*`); false writes none of them.
bool ww_bow_camera(const cXyz& tp_eye, const cXyz& tp_center, f32 tp_fovy,
                   cXyz* eye, cXyz* center, f32* fovy) {
  static int s_frame = 0;
  g_bowCameraActive = false;
  static cXyz s_eye, s_center;
  static f32 s_fovy;
  ww::daPy_lk_c* b = g_body;
  // WW's subject camera mode 10 (style SX01) serves the bow and the hookshot
  // (tww d_camera.cpp: BOW_AIM or HOOKSHOT_AIM status, not L-locked)
  const bool hook =
      b &&
      (b->mCurProc == ww::daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e ||
       ((b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e ||
         b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e) &&
        // aiming from his hang
        ww::dComIfGp_checkPlayerStatus0(0, ww::daPyStts0_HOOKSHOT_AIM_e)) ||
       // (aiming it while swimming: ww_swimhook.inc)
       ww::zm_swimhook_subject(b) ||
       // (TP's Clawshot aim on Epona: ww_horse.inc)
       ww::zm_horse_hook_subject(b));
  // (and TP's bow aim on Epona, TP Link aiming: ww_horse.inc - the same view on
  // foot or on her)
  const bool horse = b && ww::zm_horse_bow_subject(b);
  if (!b || (!ww_link_active() && !horse) ||
      (b->mCurProc != ww::daPy_lk_c::daPyProc_BOW_SUBJECT_e && !hook &&
       !horse)) {
    s_frame = 0;
    return false;
  }
  if (horse && ww::zm_horse_aim_view() == 0) {
    // TP's own aim camera moved from TP Link's eyes to his (TP's framing and
    // field of view; TP Link's eyes sit far above his), his arms placed for it
    daAlink_c* link = (daAlink_c*)ww_tp_actor(b);
    const cXyz shift = link != nullptr ? b->eyePos - link->eyePos : cXyz::Zero;
    *eye = tp_eye + shift;
    *center = tp_center + shift;
    *fovy = tp_fovy;
    g_bowCameraActive = true;
    g_fpEye = *eye;
    g_fpDir = *center - *eye;
    if (g_fpDir.abs() > 0.001f) {
      g_fpDir.normalizeZP();
    }
    s_frame = 0;
    return true;
  }
  // his aim, as his arrow flies (WW body angle X positive = down)
  const s16 yaw = s16(b->shape_angle.y + b->getBodyAngleY());
  const s16 pitch = b->getBodyAngleX();
  const cXyz dir(cM_ssin(yaw) * cM_scos(pitch), -cM_ssin(pitch),
                 cM_scos(yaw) * cM_scos(pitch));
  const cXyz& att = b->attention_info.position;
  // Wind Waker HD draws his hands and bow in first person (GameCube draws
  // nothing of him there) and frames them differently: its offset on top of
  // GameCube's camera, moving eye and centre together (items.json bow
  // aim_cam_*: side = to his left, up, forward = along the aim)
  const auto& row =
      hook ? ::ww::zm::sheets::kItems_hookshot : ::ww::zm::sheets::kItems_bow;
  f32 side = f32(row.aim_cam_side), up = f32(row.aim_cam_up),
      forward = f32(row.aim_cam_forward);
  // dev: framing sweeps
  if (const char* v = std::getenv("ZM_DEV_AIMCAM")) {
    std::sscanf(v, "%f,%f,%f", &side, &up, &forward);
  }
  // the aim's frame, as GameCube's rotation of the offset gives it: left from
  // his yaw alone (facing +z, left is +x), up = forward x left (straight up at
  // pitch 0, tilting with the aim). World up and an unnormalised left made the
  // offset slide along the aim looking up or down: the camera went into his
  // arms (user, 2026-10-14).
  const cXyz left(cM_scos(yaw), 0.0f, -cM_ssin(yaw));
  const cXyz upv(dir.y * left.z - dir.z * left.y,
                 dir.z * left.x - dir.x * left.z,
                 dir.x * left.y - dir.y * left.x);
  // Pivot: the joint his aim turns his upper body about (tww
  // d_a_player_main.cpp joint callback: CL_JNT_BODY_CHN gets mBodyAngle), so
  // his hands and bow keep their place in view at any pitch as in HD.
  // GameCube's camera turns about his attention point instead, a fixed point
  // above his feet (92.5 above his cylinder centre), which is fine with nothing
  // of him drawn. The offset from the pivot to that point is taken level (yaw
  // only) and then turned with the aim, so at pitch 0 this is GameCube's
  // framing exactly.
  MtxP chn = b->mpCLModel->getAnmMtx(ww::CL_JNT_BODY_CHN_e);
  const cXyz pivot(chn[0][3], chn[1][3], chn[2][3]);
  const cXyz fwd0(cM_ssin(yaw), 0.0f, cM_scos(yaw));
  const cXyz d = att - pivot;
  // Hanging from his hookshot his attention point stays 92.5 over his position,
  // which the hang poses put at his hands (above his head on a ceiling): the
  // view went far above his arm and hookshot (user: no second clawshot in view
  // aiming from the hang). There his pivot is taken at its standing height
  // under the attention point (measured on the ground, ZM_DEV_HANGDU to tune).
  static f32 s_hangDu = 51.4f;
  static const bool s_readDu = [] {
    if (const char* v = std::getenv("ZM_DEV_HANGDU")) {
      s_hangDu = f32(std::atof(v));
    }
    return true;
  }();
  (void)s_readDu;
  const bool hang = b->mCurProc != ww::daPy_lk_c::daPyProc_HOOKSHOT_SUBJECT_e &&
                    hook && !ww::zm_horse_hook_subject(b);

  f32 dl = d.x * left.x + d.z * left.z, du = hang ? s_hangDu : d.y,
      df = d.x * fwd0.x + d.z * fwd0.z;
  // seated on Epona: his standing drawn-bow pose's offsets (measured on foot),
  // the same framing
  if (horse) {
    dl = 2.0f;
    du = 55.0f;
    df = 4.0f;
  }
  // HD's offset on SX01's (p5 -2, p0 20)
  const f32 sx = dl + side, u = du + up - 2.0f, f = df + forward + 20.0f;
  const cXyz center_t(pivot.x + left.x * sx + upv.x * u + dir.x * f,
                      pivot.y + left.y * sx + upv.y * u + dir.y * f,
                      pivot.z + left.z * sx + upv.z * u + dir.z * f);
  const cXyz eye_t(center_t.x - dir.x * 40.0f, center_t.y - dir.y * 40.0f,
                   center_t.z - dir.z * 40.0f);
  if (s_frame == 0) {
    ::zm::dev(
        "bow camera: attention ({:.0f},{:.0f},{:.0f}) eye ({:.0f},{:.0f},{:.0f}) feet ({:.0f},{:.0f},{:.0f}) tp eye ({:.0f},{:.0f},{:.0f}) fovy {:.0f} pivot under attention {:.1f}{}",
        att.x, att.y, att.z, b->eyePos.x, b->eyePos.y, b->eyePos.z,
        b->current.pos.x, b->current.pos.y, b->current.pos.z, tp_eye.x,
        tp_eye.y, tp_eye.z, tp_fovy, d.y, hang ? " (hang)" : "");  // dev
    s_eye = tp_eye;
    s_center = tp_center;
    s_fovy = tp_fovy;
    // (on Epona TP cuts to its aim view at once: no ease in from behind his
    // head)
    if (horse) {
      s_eye = eye_t;
      s_center = center_t;
      s_fovy = 50.0f;
      s_frame = 10;
    }
  }
  if (s_frame < 10) {
    const f32 t = 1.0f / f32(10 - s_frame);
    s_eye += (eye_t - s_eye) * t;
    s_center += (center_t - s_center) * t;
    s_fovy += (50.0f - s_fovy) * t;
    ++s_frame;
  } else {
    s_eye = eye_t;
    s_center = center_t;
    s_fovy = 50.0f;
  }
  // dev: where his bow and hand are against the camera
  if (s_frame == 10 && b->mpEquipItemModel) {
    MtxP bm = b->mpEquipItemModel->getBaseTRMtx();
    MtxP lh = b->getLeftHandMatrix();
    ::zm::dev(
        "bow camera: eye ({:.0f},{:.0f},{:.0f}) bow ({:.0f},{:.0f},{:.0f}) left hand ({:.0f},{:.0f},{:.0f}) dir ({:.2f},{:.2f},{:.2f})",
        s_eye.x, s_eye.y, s_eye.z, bm[0][3], bm[1][3], bm[2][3], lh[0][3],
        lh[1][3], lh[2][3], dir.x, dir.y, dir.z);
    ++s_frame;
  }
  *eye = s_eye;
  *center = s_center;
  *fovy = s_fovy;
  g_bowCameraActive = true;
  // for his first-person arm pose (fp_arm_*), next frame's calc
  g_fpEye = s_eye;
  g_fpDir = s_center - s_eye;
  if (g_fpDir.abs() > 0.001f) {
    g_fpDir.normalizeZP();
  }
  return true;
}

bool ww_bow_camera_active() { return g_bowCameraActive; }
// ww_cs_shade.inc
bool ww_shade_gift_camera(cXyz* eye, cXyz* center, f32* fovy) {
  return ww::zm_shade_gift_camera(eye, center, fovy);
}

// First-person bow, drawn: his arms placed for the camera as Wind Waker HD
// shows them (user: break the model, stretch the arms). Each arm goes from the
// shoulder to an elbow held low at the edge of the view (string arm: bottom
// left; bow arm: bottom right), then a stretched forearm to the hand, which
// keeps WW's place and turn (the arrow and the bow ride them). WW's pose has
// the string elbow up behind his head, so that forearm never showed, and the
// bow arm's shoulder showed as a flap. Done in the joint callbacks of cl's arm
// joints (J3DJoint::recursiveCalc calls them right after a joint's world
// matrix, before its children): a joint is turned to point its bone at the
// target and stretched along it. Blends in over 5 frames of the draw.
// ZM_DEV_FPELBOW / ZM_DEV_FPELBOWR = "forward,left,down" from his first-person
// eye (dev sweeps).
namespace {
struct FpArm {
  int upper, fore, hand;  // cl joints: upper arm, forearm, hand
  cXyz elbow;             // elbow target (forward, left, down) from the eye
  // the upper arm's and forearm's matrices before and after the change
  Mtx orig_upper, mod_upper, orig_fore, mod_fore;
  J3DJointCallBack prev[3];  // (the joints' callbacks before ours, still run)
};
// [0] the string arm (left), [1] the bow arm (right).
FpArm g_fpArms[2] = {
    {ww::CL_JNT_LARMA_JNT_e,
     ww::CL_JNT_LARMB_JNT_e,
     ww::CL_JNT_CL_LHANDA_e,
     cXyz(20.0f, 30.0f, 26.0f),
     {},
     {},
     {},
     {},
     {}},
    {ww::CL_JNT_RARMA_JNT_e,
     ww::CL_JNT_RARMB_JNT_e,
     ww::CL_JNT_CL_RHANDA_e,
     cXyz(22.0f, -18.0f, 18.0f),
     {},
     {},
     {},
     {},
     {}},
};
// 0 .. 1: how far the arms are placed (blends in by 0.2 a calc).
f32 g_fpBlend = 0.0f;
bool g_fpOn = false;  // (g_fpBlend > 0)
// first person, bow not drawn: his string arm is not shown (HD)
bool g_fpHideString = false;
bool g_fpHook = false;  // hookshot aim: his hookshot arm placed instead
// its elbow from his hand: back along the aim, left, down (HD: the arm runs in
// from the bottom left)
cXyz g_fpHookElbow(22.0f, 14.0f, 10.0f);
cXyz g_fpHookHand;  // his hookshot hand last frame (WW's place)
// how far from WW's elbow toward the in-line one: none - WW's own pose under
// the HD-framed camera (aim_cam) already comes in from the bottom left like
// HD's (user: bent/straightened arms looked wrong). Dev: ZM_DEV_FPHOOKBEND
f32 g_fpHookBend = 0.0f;
// degrees the bow hand turns about the view axis: HD's bow leans further left
// (overlay sweep)
f32 g_fpBowRoll = -12.0f;

// Reads the ZM_DEV_FPELBOW / FPELBOWR / FPBOWROLL / FPELBOWH / FPHOOKBEND dev
// overrides, on the first call only.
void fp_load_dev() {
  static bool s_done = false;
  if (s_done) {
    return;
  }
  s_done = true;
  const char* vars[2] = {"ZM_DEV_FPELBOW", "ZM_DEV_FPELBOWR"};
  for (int i = 0; i < 2; ++i) {
    if (const char* v = std::getenv(vars[i])) {
      std::sscanf(v, "%f,%f,%f", &g_fpArms[i].elbow.x, &g_fpArms[i].elbow.y,
                  &g_fpArms[i].elbow.z);
    }
  }
  if (const char* v = std::getenv("ZM_DEV_FPBOWROLL")) {
    g_fpBowRoll = f32(std::atof(v));
  }
  if (const char* v = std::getenv("ZM_DEV_FPELBOWH")) {
    std::sscanf(v, "%f,%f,%f", &g_fpHookElbow.x, &g_fpHookElbow.y,
                &g_fpHookElbow.z);
  }
  if (const char* v = std::getenv("ZM_DEV_FPHOOKBEND")) {
    g_fpHookBend = f32(std::atof(v));
  }
}

// (forward, left, down) from his first-person eye
cXyz fp_cam_point(const cXyz& off) {
  const cXyz& d = g_fpDir;
  cXyz left(d.z, 0.0f, -d.x);
  if (left.abs() < 0.001f) {
    left.set(1.0f, 0.0f, 0.0f);
  }
  left.normalizeZP();
  const cXyz up(d.y * left.z - d.z * left.y, d.z * left.x - d.x * left.z,
                d.x * left.y - d.y * left.x);
  return g_fpEye + d * off.x + left * off.y - up * off.z;
}

cXyz mtx_pos(const Mtx m) { return cXyz(m[0][3], m[1][3], m[2][3]); }
// Returns `v` turned by `m`'s rotation (no translation).
cXyz mtx_dir(const Mtx m, const Vec& v) {
  return cXyz(m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
              m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
              m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z);
}

// out = the joint `orig` turned so its bone (child offset t) points at `to`,
// stretched to reach it
void fp_bone_to(const Mtx orig, const Vec& t, const cXyz& to, Mtx out) {
  MTXCopy(orig, out);
  const cXyz pos = mtx_pos(orig);
  cXyz a = mtx_dir(orig, t);
  const f32 la = a.abs();
  cXyz b = to - pos;
  const f32 lb = b.abs();
  if (la < 0.001f || lb < 0.001f) {
    return;
  }
  a = a * (1.0f / la);
  b = b * (1.0f / lb);
  // rotation taking a to b (Rodrigues, from the cross product)
  const cXyz v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
               a.x * b.y - a.y * b.x);
  const f32 c = a.x * b.x + a.y * b.y + a.z * b.z;
  if (c < -0.999f) {
    return;
  }
  const f32 k = 1.0f / (1.0f + c);
  Mtx r = {{1.0f - k * (v.y * v.y + v.z * v.z), -v.z + k * v.x * v.y,
            v.y + k * v.x * v.z, 0.0f},
           {v.z + k * v.x * v.y, 1.0f - k * (v.x * v.x + v.z * v.z),
            -v.x + k * v.y * v.z, 0.0f},
           {-v.y + k * v.x * v.z, v.x + k * v.y * v.z,
            1.0f - k * (v.x * v.x + v.y * v.y), 0.0f}};
  // stretch along the new bone: I + (s - 1) b b^T
  const f32 s = lb / la - 1.0f;
  Mtx st = {{1.0f + s * b.x * b.x, s * b.x * b.y, s * b.x * b.z, 0.0f},
            {s * b.y * b.x, 1.0f + s * b.y * b.y, s * b.y * b.z, 0.0f},
            {s * b.z * b.x, s * b.z * b.y, 1.0f + s * b.z * b.z, 0.0f}};
  Mtx rot;
  MTXCopy(orig, rot);
  rot[0][3] = rot[1][3] = rot[2][3] = 0.0f;
  MTXConcat(r, rot, out);
  MTXConcat(st, out, out);
  out[0][3] = pos.x;
  out[1][3] = pos.y;
  out[2][3] = pos.z;
}

// Makes `m` the world matrix of joint `jnt`, the one being calculated: for its
// children (J3DSys::mCurrentMtx) and in the model.
void fp_set(int jnt, const Mtx m) {
  MTXCopy(m, J3DSys::mCurrentMtx);
  j3dSys.getModel()->setAnmMtx(jnt, const_cast<MtxP>(m));
}

// the joint's own world matrix under the original parent: orig parent *
// (modified parent^-1 * current)
void fp_unmodified(const Mtx orig_parent, const Mtx mod_parent, Mtx out) {
  Mtx inv, local;
  MTXInverse(mod_parent, inv);
  MTXConcat(inv, J3DSys::mCurrentMtx, local);
  MTXConcat(orig_parent, local, out);
}

// Returns joint `jnt`'s rest offset from its parent in the model being
// calculated.
const Vec& fp_offset(int jnt) {
  return j3dSys.getModel()
      ->getModelData()
      ->getJointNodePointer(jnt)
      ->getTransformInfo()
      .mTranslate;
}

void fp_upper(FpArm& a) {  // shoulder -> elbow
  MTXCopy(J3DSys::mCurrentMtx, a.orig_upper);
  const Vec& t = fp_offset(a.fore);
  const cXyz natural = mtx_pos(a.orig_upper) + mtx_dir(a.orig_upper, t);
  cXyz target;
  if (g_fpHook) {
    // straight wrist (user): forearm along the hookshot, i.e. back along the
    // aim from his hand, a little below it (HD's arm runs from the bottom
    // straight into the hookshot)
    const cXyz down = g_fpEye - fp_cam_point(cXyz(0.0f, 0.0f, -1.0f));
    const cXyz left = fp_cam_point(cXyz(0.0f, 1.0f, 0.0f)) - g_fpEye;
    // the right arm: its elbow to the right
    const f32 side = ww::g_zmHookRight ? -1.0f : 1.0f;
    const cXyz aligned = g_fpHookHand - g_fpDir * g_fpHookElbow.x +
                         left * (g_fpHookElbow.y * side) +
                         down * g_fpHookElbow.z;
    // only part of the way from WW's own elbow: a natural bend, not a straight
    // pole (user)
    target = natural + (aligned - natural) * g_fpHookBend;
  } else {
    target = fp_cam_point(a.elbow);
  }
  fp_bone_to(a.orig_upper, t, natural + (target - natural) * g_fpBlend,
             a.mod_upper);
  fp_set(a.upper, a.mod_upper);
}

void fp_fore(FpArm& a) {  // elbow -> hand (where WW put it)
  fp_unmodified(a.orig_upper, a.mod_upper, a.orig_fore);
  const Vec& t = fp_offset(a.hand);
  const cXyz hand = mtx_pos(a.orig_fore) + mtx_dir(a.orig_fore, t);
  if (g_fpHook) {
    g_fpHookHand = hand;
  }
  // WW's forearm turn, from the moved elbow (where the stretched upper arm
  // ends)
  Mtx start;
  MTXCopy(a.orig_fore, start);
  start[0][3] = J3DSys::mCurrentMtx[0][3];
  start[1][3] = J3DSys::mCurrentMtx[1][3];
  start[2][3] = J3DSys::mCurrentMtx[2][3];
  fp_bone_to(start, t, hand, a.mod_fore);
  fp_set(a.fore, a.mod_fore);
}

void fp_hand(FpArm& a, bool bow_hand) {  // the hand as WW posed it
  Mtx orig;
  fp_unmodified(a.orig_fore, a.mod_fore, orig);
  // turned about the view axis through the hand
  if (bow_hand && g_fpBowRoll != 0.0f) {
    Mtx r, m;
    MTXRotAxisRad(r, &g_fpDir, g_fpBowRoll * g_fpBlend * 0.0174533f);
    const cXyz p = mtx_pos(orig);
    MTXCopy(orig, m);
    m[0][3] = m[1][3] = m[2][3] = 0.0f;
    MTXConcat(r, m, orig);
    orig[0][3] = p.x;
    orig[1][3] = p.y;
    orig[2][3] = p.z;
  }
  fp_set(a.hand, orig);
}

// The joint callback of g_fpArms[arm]'s joint `part` (0 upper arm, 1 forearm,
// 2 hand): runs the callback it replaced, then, at timing 0, places the joint.
// The first one each calc also decides the mode and the blend.
template <int arm, int part>
int fp_cb(J3DJoint* node, int timing) {
  FpArm& a = g_fpArms[arm];
  if (a.prev[part]) {
    a.prev[part](node, timing);
  }
  if (timing != 0) {
    return 1;
  }
  // first of his arm joints each calc: switch on/off, blend
  if (arm == 0 && part == 0) {
    ww::daPy_lk_c* b = g_body;
    const bool fp = b && g_bowCameraActive && b->checkPlayerNoDraw() &&
                    b->checkBowItem(b->mEquipItem);
    // hookshot aim: his hookshot arm (left: setDrawHandModel holds it in
    // LHANDC) comes up from the bottom of the view as in HD (user), WW's pose
    // brings it in from the left edge
    g_fpHook = b && g_bowCameraActive && b->checkPlayerNoDraw() &&
               b->mEquipItem == ww::dItemNo_HOOKSHOT_e;
    // drawn = drawing (reload) or holding (wait); undrawn aiming is the shoot
    // animation held at its end (tww d_a_player_bow.inc setBowReadyAnime), so
    // the shoot animation counts as undrawn
    const bool want = (fp && b->checkBowReadyAnime()) || g_fpHook;
    g_fpBlend = want ? std::min(g_fpBlend + 0.2f, 1.0f) : 0.0f;
    g_fpOn = g_fpBlend > 0.0f;
    // Undrawn (aim taken, after a shot, nocking the next arrow) HD shows no
    // string arm; WW swings it past the camera (a big hand at the top left,
    // user)
    g_fpHideString = fp && !want;
    static int s_last = -1;  // dev: arm mode changes
    const int mode = g_fpHideString ? 2 : (g_fpOn ? 1 : 0);
    if (mode != s_last) {
      ::zm::dev("fp arms: mode {} (0 off, 1 placed, 2 string arm hidden)",
                mode);
    }
    s_last = mode;
  }
  // the whole string arm folded into the shoulder
  if (arm == 0 && part == 0 && g_fpHideString) {
    Mtx m;
    MTXCopy(J3DSys::mCurrentMtx, m);
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 3; ++c) {
        m[r][c] *= 0.001f;
      }
    }
    fp_set(a.upper, m);
    return 1;
  }
  if (!g_fpOn) {
    return 1;
  }
  // hookshot: only his hookshot arm (the Double Clawshot's firing one)
  if (g_fpHook && arm != (ww::g_zmHookRight ? 1 : 0)) {
    return 1;
  }
  if (part == 0) {
    fp_upper(a);
  } else if (part == 1) {
    fp_fore(a);
  } else {
    fp_hand(a, arm == 1 && !g_fpHook);
  }
  return 1;
}
}  // namespace

// Puts fp_cb on cl's arm joints of a new body `b` (a joint's own callback is
// kept and run first) and starts the blend from 0.
void fp_arm_install(ww::daPy_lk_c* b) {
  fp_load_dev();
  // (the horse arm callbacks of the last body: ww_horse_story.inc)
  ww::zm_hstory_arm_remove(b);
  static const J3DJointCallBack kCb[2][3] = {
      {fp_cb<0, 0>, fp_cb<0, 1>, fp_cb<0, 2>},
      {fp_cb<1, 0>, fp_cb<1, 1>, fp_cb<1, 2>}};
  for (int arm = 0; arm < 2; ++arm) {
    FpArm& a = g_fpArms[arm];
    const int jnt[3] = {a.upper, a.fore, a.hand};
    for (int i = 0; i < 3; ++i) {
      J3DJoint* j = b->mpCLModelData->getJointNodePointer(jnt[i]);
      if (j->getCallBack() != kCb[arm][i]) {
        a.prev[i] = j->getCallBack();
      }
      j->setCallBack(kCb[arm][i]);
    }
  }
  g_fpBlend = 0.0f;
}

void ww_hookshot_to_tp(daAlink_c* alink, ww::daPy_lk_c* b);  // below
void ww_switch_hang_check(ww::daPy_lk_c* b);                 // below
// Returns the WW body, or null.
ww::daPy_lk_c* ww_body() { return g_body; }

void ww_body_destroy();  // below
// particle_tu.cpp: WW's particles (load once, each frame, draw, before the body
// goes)
bool ww_particles_init();
void ww_particles_calc();
void ww_particles_queue(cXyz sort_pos);
void ww_particles_clear();

// TP's sword type: with the Master / Light Sword TP Link's sword hits carry
// AT_TYPE_MASTER_SWORD too (daAlink_c:: getSwordAtType, d_a_alink_cut.inc:71).
// Zant takes no other sword hit as one (d_a_b_zant.cpp:366: he warps away);
// Beast Ganon asks for it too (d_a_b_mgn.cpp:1126). After his execute (his cuts
// set the type), before TP's collision reads it. TP's spin sphere takes it
// itself (zm_spin_sphere)
void ww_sword_at_type(ww::daPy_lk_c* b) {
  const u32 type = ::daPy_py_c::checkMasterSwordEquip()
                       ? (::AT_TYPE_NORMAL_SWORD | ::AT_TYPE_MASTER_SWORD)
                       : ::AT_TYPE_NORMAL_SWORD;
  dCcD_GObjInf* objs[] = {&b->mAtCps[0], &b->mAtCps[1], &b->mAtCps[2],
                          &b->mAtCyl};
  for (dCcD_GObjInf* o : objs) {
    if (o->ChkAtType(::AT_TYPE_NORMAL_SWORD)) {
      o->SetAtType(type);
    }
  }
  static u32 s_type = 0;  // (trace: each change)
  if (type != s_type) {
    s_type = type;
    ::zm::dev("sword hit type {:#x} (TP equip {:#x})", type,
              int(::dComIfGs_getSelectEquipSword()));
  }
}

void ww_enemy_hit_by_ww(fopAc_ac_c* enemy);  // bridge.cpp: post-hit window cap
// bridge.cpp: the post-hit window caps, each WW Link frame
void ww_enemy_hit_windows_frame();
void ww_battle_music_hit(int hit_id);  // ww/battle_music.cpp

// Wind Waker's hit marks for his attacks (tww dCcS::ProcAtTgHitmark). His
// colliders carry WW hit-mark values (WW particle IDs: 0xD normal, 0xF big);
// TP's collision system reads them as TP hit-mark types, so TP's own mark is
// switched off for them and WW's particles play here, once per new hit.
void ww_hit_marks(ww::daPy_lk_c* b) {
  dCcD_GObjInf* objs[] = {&b->mAtCps[0], &b->mAtCps[1], &b->mAtCps[2],
                          &b->mAtCyl};
  static bool s_wasHit[4] = {};
  bool spawned = false;
  for (int i = 0; i < 4; ++i) {
    dCcD_GObjInf* o = objs[i];
    o->OnAtNoHitMark();
    const bool hit = o->ChkAtHit() && o->GetAtHitAc() != nullptr;
    if (hit && !s_wasHit[i] && !spawned) {
      spawned = true;
      // his combo is faster than TP Link's (sheets/enemy_hit_windows.json)
      ww_enemy_hit_by_ww(o->GetAtHitAc());
      // the battle theme's answer to the hit (tww cc_at_check's hit sound ID)
      {
        int hit_id = 0;
        const int cut = int(b->mCutType);
        if (b->getCutCount() == 3) {
          hit_id = 1;
        } else if (b->getCutCount() == 4) {
          hit_id = 4;
        } else if (cut == ww::daPy_py_c::CUT_TYPE_JUMPCUT_SWORD) {
          hit_id = 2;
        } else if (cut == ww::daPy_py_c::CUT_TYPE_BT_JUMPCUT ||
                   cut == ww::daPy_py_c::CUT_TYPE_BT_ROLLCUT ||
                   cut == ww::daPy_py_c::CUT_TYPE_BT_VERTICALJUMPCUT) {
          hit_id = 3;
        }
        ww_battle_music_hit(hit_id);
      }
      cXyz* pos = o->GetAtHitPosP();
      cXyz vec(*o->GetAtVecP());
      if (cM3d_IsZero(VECMag(&vec))) {
        vec = o->GetAtHitAc()->current.pos - b->current.pos;
        if (cM3d_IsZero(VECMag(&vec))) {
          vec.set(0.0f, -1.0f, 0.0f);
        }
      }
      VECNormalize(&vec, &vec);
      csXyz angle;
      cM3d_CalcVecZAngle(vec, &angle);
      // (ww_swordskill.inc)
      const int mark = ww::zm_hit_mark(o, o->GetAtHitMark(), &angle);
      ::zm::dev(
          "WW hit mark {:#x} at ({:.0f},{:.0f},{:.0f}) atp {} proc {} cut {} normal sword {}",
          mark, pos->x, pos->y, pos->z, int(o->GetAtAtp()), int(b->mCurProc),
          int(b->mCutType), int(b->checkNormalSwordEquip()));
    }
    s_wasHit[i] = hit;
  }
  // His shield: WW's dCcS::ProcAtTgHitmark spawns his body collider's TG hit
  // mark (WW particle ID_AK_JN_NG) with a sword flash on a guarded hit; TP's
  // has no such mark, so it gets none.
  b->mCyl.SetTgHitMark(CcG_Tg_HitMark(0));
  static bool s_wasShieldHit = false;
  const bool shield_hit = b->mCyl.ChkTgHit() && b->mCyl.ChkTgShieldHit();
  if (shield_hit && !s_wasShieldHit) {
    cXyz* pos = b->mCyl.GetTgHitPosP();
    const ::fopAc_ac_c* at = b->mCyl.GetTgHitAc();
    cXyz vec = at ? b->current.pos - at->current.pos : cXyz(0.0f, -1.0f, 0.0f);
    if (cM3d_IsZero(VECMag(&vec))) {
      vec.set(0.0f, -1.0f, 0.0f);
    }
    VECNormalize(&vec, &vec);
    csXyz angle;
    cM3d_CalcVecZAngle(vec, &angle);
    ww::dComIfGp_particle_set(ww::dPa_name::ID_AK_JN_NG, pos, &angle);
    ::dKy_SordFlush_set(*pos, 0);
    ::zm::dev(
        "WW guard mark at ({:.0f},{:.0f},{:.0f}) hit sound TP {} -> WW {}",
        pos->x, pos->y, pos->z, int(b->mCyl.GetTgHitObjSe()),
        int(::zm::ww_hit_se_from_tp(b->mCyl.GetTgHitObjSe())));
  }
  s_wasShieldHit = shield_hit;
}

// Lab only (scripts set ZM_DEV_*): the lab boots into a stage on an empty save.
// Runs once per daAlink, whether WW Link's or TP's own code runs him
// (ZM_DEV_TPLINK=1 compares with TP Link).
//
// lab enemy (ZM_DEV_BOKOBLIN), traced
fpc_ProcID g_labEnemy = fpcM_ERROR_PROCESS_ID_e;
// the gale gallery's Keese (ZM_DEV_GALE), traced
fpc_ProcID g_galeKeese = fpcM_ERROR_PROCESS_ID_e;
// more of them (ZM_DEV_BOKOBLIN_N), not traced
fpc_ProcID g_labExtra[4] = {fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e,
                            fpcM_ERROR_PROCESS_ID_e, fpcM_ERROR_PROCESS_ID_e};
void ww_dev_helmet(fpc_ProcID id, const fopAc_ac_c* link);  // bridge.cpp
void ww_dev_helmasaurs_passive();                           // bridge.cpp
fpc_ProcID ww_dev_nearest_helmet(const fopAc_ac_c* link);   // bridge.cpp
int ww_dev_enemy_state(fpc_ProcID id, bool* tg_on);         // bridge.cpp
void ww_dev_enemy_passive(fpc_ProcID id);                   // bridge.cpp
void dev_stall_begin();                                     // devstall.cpp
void dev_stall_end();                                       // devstall.cpp

void ww_lab_enemy(const fopAc_ac_c* link, fpc_ProcID owner);  // below

// The lab's setup and traces ("Lab only" above); hooks.cpp calls it on the
// frames Link is controllable, before his execute.
void ww_lab_setup(daAlink_c* alink) {
  // lab: TP's trade item on X, TP's shop drink (ww_cs_handoff.inc)
  ww::zm_handoff_lab(alink);
  // lab: TP's scripted cutscenes on order (ww_cs_scripted.inc)
  ww::zm_cs_lab(alink);
  ww::zm_csboss_lab(alink);  // lab: ZM_DEV_BOSSCLEAR (ww_cs_boss.inc)
  // lab: TP's Midna call on order (ww_headturn.inc)
  ww::zm_headturn_lab(alink, g_body);
  static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
  // ZM_DEV_TPLINK=1 (TP's own code runs Link, for reference): the lab enemies
  // spawn in front of TP Link
  static const bool s_tpLink = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  if (s_tpLink) {
    ww_lab_enemy(alink, fopAcM_GetID(alink));
  }
  if (g_labEnemy != fpcM_ERROR_PROCESS_ID_e) {
    // dev: the lab enemy's health and position (damage, knockback), on every
    // change
    static s16 s_health = -1;
    static cXyz s_pos;
    static bool s_gone = false;
    if (::fopAc_ac_c* e = ::fopAcM_SearchByID(g_labEnemy)) {
      // ZM_DEV_BOKOBLIN=2: a practice Bokoblin that never dies (health topped
      // up every frame); =3: the same, and it never looks for Link or attacks
      // (item tests); =4: passive, normal health (it can die)
      static const char s_mode = [] {
        const char* d = std::getenv("ZM_DEV_BOKOBLIN");
        return d ? *d : '0';
      }();
      if ((s_mode == '2' || s_mode == '3') && e->health > 0 &&
          e->health < 20000) {
        e->health = 30000;
      }
      if (s_mode == '3' || s_mode == '4') {
        ww_dev_enemy_passive(g_labEnemy);
      }
      const cXyz d = e->current.pos - s_pos;
      if (e->health != s_health || d.abs() > 15.0f) {
        ::zm::dev(
            "lab enemy: health {} at ({:.0f},{:.0f},{:.0f}) moved {:.0f} speedF {:.1f} | link {} health {}",
            int(e->health), e->current.pos.x, e->current.pos.y,
            e->current.pos.z, d.abs(), e->speedF,
            (g_body && !std::getenv("ZM_DEV_TPLINK")) ? "WW" : "TP",
            int(::dComIfGs_getLife()));
        s_health = e->health;
        s_pos = e->current.pos;
      }
    } else if (!s_gone) {
      s_gone = true;
      ::zm::dev("lab enemy: gone (defeated or deleted)");
    }
    static const char s_modeX = [] {
      const char* d = std::getenv("ZM_DEV_BOKOBLIN");
      return d ? *d : '0';
    }();
    for (fpc_ProcID id : g_labExtra) {
      ::fopAc_ac_c* e =
          id != fpcM_ERROR_PROCESS_ID_e ? ::fopAcM_SearchByID(id) : nullptr;
      if (!e) {
        continue;
      }
      if ((s_modeX == '2' || s_modeX == '3') && e->health > 0 &&
          e->health < 20000) {
        e->health = 30000;
      }
      if (s_modeX == '3' || s_modeX == '4') {
        ww_dev_enemy_passive(id);
      }
    }
  }
  // ZM_DEV_HELMASAUR (any value): the scene's Helmasaurs stay put and never
  // charge (passive, user: no hits during tests); the helmet nearest to him is
  // traced (hookshot pull, catch, throw)
  static const bool s_helmTrace = std::getenv("ZM_DEV_HELMASAUR") != nullptr;
  if (s_helmTrace) {
    ww_dev_helmasaurs_passive();
    static int s_helmScan = 0;
    static fpc_ProcID s_helm = fpcM_ERROR_PROCESS_ID_e;
    if (++s_helmScan % 30 == 0) {
      s_helm = ww_dev_nearest_helmet(alink);
    }
    if (s_helm != fpcM_ERROR_PROCESS_ID_e) {
      ww_dev_helmet(s_helm, alink);
    }
  }
  {  // dev: the lab propeller's switch (gale puzzles)
    static int s_sw = -1;
    const int on = ::dComIfGs_isSwitch(0x7E, fopAcM_GetRoomNo(alink)) ? 1 : 0;
    if (s_sw >= 0 && on != s_sw) {
      ::zm::dev("lab: switch 0x7E {}", on ? "on" : "off");
    }
    s_sw = on;
  }
  {  // dev: rupee count changes (boomerang fetching)
    static int s_rupee = -1;
    const int r = ::dComIfGs_getRupee();
    if (s_rupee >= 0 && r != s_rupee) {
      ::zm::dev("lab: rupees {} -> {}", s_rupee, r);
    }
    s_rupee = r;
  }
  {  // dev: life changes (damage checks)
    static int s_life = -1;
    const int l = ::dComIfGs_getLife();
    if (s_life >= 0 && l != s_life) {
      ::zm::dev("lab: life {} -> {}", s_life, l);
    }
    s_life = l;
  }
  ww_lab_swhit0(alink);       // ZM_DEV_SWHIT (ww_sw_swhit0.inc)
  ww::ww_lab_swchain(alink);  // ZM_DEV_SWCHAIN (ww_sw_swchain.inc)
  // ZM_DEV_SWLIGHT / ZM_DEV_SWICE (ww_sw_swlight.inc)
  ww::ww_lab_swlight(alink, g_body);
  ww::ww_lab_monkey(alink);           // ZM_DEV_MONKEYCHAIN (ww_sw_monkey.inc)
  ww::ww_lab_swturn(alink);           // ZM_DEV_NOFOE (ww_sw_turn.inc)
  ww::ww_lab_freezefire(alink);       // ZM_DEV_FIREJET (ww_freezefire.inc)
  ww::ww_lab_pushblock(alink);        // ZM_DEV_PUSHBLOCK (ww_sw_pushblock.inc)
  ww::ww_lab_cannon(alink);           // ZM_DEV_CANNON (ww_cannon.inc)
  ww::zm_hook_actor_lab(alink);       // ZM_DEV_PEAHAT (ww_hookactor.inc)
  ww::zm_hook_actor_aim_lab(g_body);  // ZM_DEV_AIMACT (ww_hookactor.inc)
  ww::ww_lab_boss(alink);             // ZM_DEV_BOSSFILE (ww_boss_lab.inc)
  ww::ww_lab_whistle(alink);          // ZM_DEV_WHISTLE (ww_whistle.inc)
  // ZM_DEV_PARRYFOE / PARRYTRACE / PARRYLABELS (ww_parry.inc)
  ww::zm_parry_lab(alink, g_body);
  // dev: green, blue, red, casual every 4 s
  if (static const bool s_cyc = std::getenv("ZM_DEV_CLOTHESCYCLE") != nullptr;
      s_cyc) {
    static int s_f = 0;
    static const u8 kCycle[] = {
        u8(::dItemNo_WEAR_KOKIRI_e), u8(::dItemNo_WEAR_ZORA_e),
        u8(::dItemNo_ARMOR_e), u8(::dItemNo_WEAR_CASUAL_e)};
    if (++s_f % 120 == 0) {
      ::dComIfGs_setSelectEquipClothes(kCycle[(s_f / 120) % 4]);
      ::zm::dev("lab: clothes {:#x}", kCycle[(s_f / 120) % 4]);
    }
  }
  ww::zm_armour_tunic(g_body);  // his tunic for TP's armours (ww_clothes.inc)
  // upright once out of the Zora swim (ww_zoraswim.inc)
  ww::zm_zora_tilt_guard(g_body);
  // TP's Magic Armor rupee drain (ww_magicarmor.inc)
  ww::zm_magic_armor_frame(g_body);
  // ZM_DEV_NODEATH=1: Link's health stays full (practice against lab enemies
  // without dying)
  static const bool s_noDeath = [] {
    const char* d = std::getenv("ZM_DEV_NODEATH");
    return d && *d == '1';
  }();
  if (s_noDeath && ::dComIfGs_getLife() < 12) {
    ::dComIfGs_setLife(12);
  }
  if (s_done == fopAcM_GetID(alink)) {
    return;
  }
  s_done = fopAcM_GetID(alink);
  // ZM_DEV_LIFE=N: start with N quarter hearts (1: the next hit kills, for
  // death and handoff checks)
  if (const char* dev = std::getenv("ZM_DEV_LIFE"); dev && std::atoi(dev) > 0) {
    ::dComIfGs_setLife(u16(std::atoi(dev)));
    ::zm::dev("lab: life set to {}", std::atoi(dev));
  }
  // A sword and shield (sheets/equipment.json maps them for WW Link). 1 = Ordon
  // Sword and Shield (WW Hero's Sword/Shield), 2 = Light Sword and Hylian
  // Shield (WW full-power Master Sword / Mirror Shield, as in the player's HD
  // save).
  if (const char* dev = std::getenv("ZM_DEV_EQUIP"); dev && *dev == '1') {
    ::dComIfGs_setSelectEquipSword(::dItemNo_SWORD_e);
    ::dComIfGs_setSelectEquipShield(::dItemNo_SHIELD_e);
    ::zm::dev("lab: equipped TP sword and shield");
  } else if (dev && *dev == '2') {
    ::dComIfGs_setSelectEquipSword(::dItemNo_LIGHT_SWORD_e);
    ::dComIfGs_setSelectEquipShield(::dItemNo_HYLIA_SHIELD_e);
    ::zm::dev("lab: equipped TP Light Sword and Hylian Shield");
  }
  // TP's clothes as its collection menu changes them (d_menu_collect
  // changeClothe): the save and TP Link's model (setClothesChange; hooks.cpp
  // runs his loadModelDVD) - WW Link follows the save
  auto wear = [&](u8 item) {
    ::dMeter2Info_setCloth(item, false);
    alink->setClothesChange(0);
  };
  // ZM_DEV_CLOTHES=zora|magic|kokiri|casual: TP's clothes (ww_clothes.inc);
  // anything else is ignored ("sumo" put him in the Hero's Clothes while TP
  // still had its sumo outfit on, and TP crashed on the missing model)
  const char* c = std::getenv("ZM_DEV_CLOTHES");
  if (c != nullptr &&
      (!std::strcmp(c, "zora") || !std::strcmp(c, "magic") ||
       !std::strcmp(c, "kokiri") || !std::strcmp(c, "casual"))) {
    wear(std::strcmp(c, "zora") == 0     ? u8(::dItemNo_WEAR_ZORA_e)
         : std::strcmp(c, "magic") == 0  ? u8(::dItemNo_ARMOR_e)
         : std::strcmp(c, "casual") == 0 ? u8(::dItemNo_WEAR_CASUAL_e)
                                         : u8(::dItemNo_WEAR_KOKIRI_e));
    ::zm::dev("lab: TP clothes {}", c);
  }
  // ZM_DEV_COLLECTION=1: everything TP's Collection screen shows
  // (d_menu_collect.cpp) owned - swords, shields, clothes (item first bits), 20
  // hearts, the full Fused Shadow, giant wallet and quiver, a golden bug, a
  // hidden skill, a scent, a Poe soul, a fish in the journal - one of each
  // counted thing only: whole sets unlock Dusklight achievements (all seven
  // skills did: 'Master of Secrets'). The Hero's Clothes on unless
  // ZM_DEV_CLOTHES says otherwise (TP hides the clothes row in the Ordon
  // clothes)
  if (std::getenv("ZM_DEV_COLLECTION")) {
    for (u8 it : {u8(::dItemNo_SWORD_e), u8(::dItemNo_MASTER_SWORD_e),
                  u8(::dItemNo_LIGHT_SWORD_e), u8(::dItemNo_SHIELD_e),
                  u8(::dItemNo_HYLIA_SHIELD_e), u8(::dItemNo_WEAR_KOKIRI_e),
                  u8(::dItemNo_WEAR_ZORA_e), u8(::dItemNo_ARMOR_e)}) {
      ::dComIfGs_onItemFirstBit(it);
    }
    ::dComIfGs_setMaxLife(100);
    ::dComIfGs_setLife(80);
    for (u8 c = 0; c < 4; ++c) {
      ::dComIfGs_onCollectCrystal(c);
    }
    ::dComIfGs_setWalletSize(GIANT_WALLET);
    ::dComIfGs_setArrowMax(GIANT_QUIVER_MAX);
    ::dComIfGs_onItemFirstBit(::dItemNo_M_BEETLE_e);
    ::dComIfGs_onEventBit(::dSv_event_flag_c::saveBitLabels[338]);
    ::dComIfGs_setCollectSmell(::dItemNo_SMELL_POH_e);
    ::dComIfGs_setPohSpiritNum(1);
    if (!std::getenv("ZM_DEV_CLOTHES")) {
      wear(::dItemNo_WEAR_KOKIRI_e);
    }
    ::dComIfGs_addFishNum(0);
    ::zm::dev("lab: collection screen filled");
  }
  // dev: start with this many rupees (Magic Armor tests)
  if (const char* r = std::getenv("ZM_DEV_RUPEECOUNT")) {
    ::dComIfGs_setRupee(u16(std::atoi(r)));
    ::zm::dev("lab: rupees {}", std::atoi(r));
  }
  // ZM_DEV_ITEM=boomerang|hookshot|bow, a comma list of them, or "all": those
  // TP items owned; the first goes on X, the second on Y, the rest wait on TP's
  // item wheel (TP has no Z item)
  const char* dev_items = std::getenv("ZM_DEV_ITEM");
  int dev_item_button = 0;
  auto dev_item = [&](const char* name) {
    if (dev_items == nullptr) {
      return false;
    }
    if (std::strcmp(dev_items, "all") == 0) {
      return true;
    }
    const size_t n = std::strlen(name);
    for (const char* p = dev_items; (p = std::strstr(p, name)) != nullptr;
         p += n) {
      if ((p == dev_items || p[-1] == ',') && (p[n] == 0 || p[n] == ',')) {
        return true;
      }
    }
    return false;
  };
  // a WW item put on X / Y with ZM_DEV_WWITEMS_X / _Y keeps that button,
  // whichever of the two ran first (the WW one runs at meter frame 60
  // (tp_ring.cpp lab_items_xy), this once Link is controllable, after the
  // stage's opening event)
  auto ww_on_button = [&]() {
    return dev_item_button < 2 &&
           std::getenv(dev_item_button == 0 ? "ZM_DEV_WWITEMS_X"
                                            : "ZM_DEV_WWITEMS_Y") != nullptr;
  };
  auto dev_item_select = [&](int slot, const char* what) {
    if (dev_item_button < 2 && !ww_on_button()) {
      const int btn = dev_item_button == 0 ? SELECT_ITEM_X : SELECT_ITEM_Y;
      ::dComIfGs_setSelectItemIndex(btn, slot);
      ::dComIfGp_setSelectItem(btn);
    }
    ::zm::dev("lab: {} {}{}", what,
              dev_item_button == 0   ? "on X"
              : dev_item_button == 1 ? "on Y"
                                     : "on the item wheel",
              ww_on_button() ? " (kept for the WW item there)" : "");
    ++dev_item_button;
  };
  if (dev_item("boomerang")) {
    ::dComIfGs_setItem(SLOT_0, ::dItemNo_BOOMERANG_e);
    dev_item_select(SLOT_0, "Gale Boomerang");
  }
  // ZM_DEV_KEYS=N: N small keys for the current dungeon (locked doors in
  // dungeon labs)
  if (const char* kv = std::getenv("ZM_DEV_KEYS"); kv && std::atoi(kv) > 0) {
    ::dComIfGs_setKeyNum(u8(std::atoi(kv)));
    ::zm::dev("lab: {} small keys", std::atoi(kv));
  }
  // hookshot: TP's Clawshot (its inventory slot 9, d_save.cpp)
  if (dev_item("hookshot")) {
    ::dComIfGs_setItem(SLOT_9, ::dItemNo_HOOKSHOT_e);
    dev_item_select(SLOT_9, "Clawshot");
  }
  // bottles: TP's four bottles (slots 11-14) - ZM_DEV_BOTTLES = up to four TP
  // item numbers (hex, comma-separated; default red potion, milk, lantern oil,
  // fairy), the first two on the next free buttons
  if (dev_item("bottles")) {
    u8 items[4] = {::dItemNo_RED_BOTTLE_e, ::dItemNo_MILK_BOTTLE_e,
                   ::dItemNo_OIL_BOTTLE_e, ::dItemNo_FAIRY_e};
    if (const char* v = std::getenv("ZM_DEV_BOTTLES")) {
      unsigned a[4] = {0, 0, 0, 0};
      const int n = std::sscanf(v, "%x,%x,%x,%x", &a[0], &a[1], &a[2], &a[3]);
      for (int i = 0; i < n; ++i) {
        items[i] = u8(a[i]);
      }
    }
    for (int i = 0; i < 4; ++i) {
      ::dComIfGs_setItem(SLOT_11 + i, items[i]);
    }
    dev_item_select(SLOT_11, "bottle");
    // with the lantern: it takes Y (oil pours)
    if (!dev_item("lantern")) {
      dev_item_select(SLOT_12, "second bottle");
    }
  }
  // lantern: TP's Lantern (its slot 1, d_save.cpp) with a full tank (TP's
  // 21600)
  if (dev_item("lantern")) {
    ::dComIfGs_setItem(SLOT_1, ::dItemNo_KANTERA_e);
    ::dComIfGs_setMaxOil(21600);
    // with bottles: part-used, to see oil poured in
    ::dComIfGs_setOil(dev_item("bottles") ? 6000 : 21600);
    dev_item_select(SLOT_1, "Lantern");
  }
  // ironboots: TP's Iron Boots (its slot 3, d_item.cpp)
  if (dev_item("ironboots")) {
    ::dComIfGs_setItem(SLOT_3, ::dItemNo_HVY_BOOTS_e);
    dev_item_select(SLOT_3, "Iron Boots");
  }
  // doublehookshot: TP's Double Clawshot (its slot 10, d_save.cpp)
  if (dev_item("doublehookshot")) {
    ::dComIfGs_setItem(SLOT_10, ::dItemNo_W_HOOKSHOT_e);
    dev_item_select(SLOT_10, "Double Clawshot");
  }
  // bow: TP's Hero's Bow with a full quiver (30 arrows)
  if (dev_item("bow")) {
    ::dComIfGs_setItem(SLOT_4, ::dItemNo_BOW_e);
    ::dComIfGs_setArrowMax(30);
    ::dComIfGs_setArrowNum(30);
    dev_item_select(SLOT_4, "Hero's Bow (30 arrows)");
  }
  // slingshot: TP's Slingshot (its slot 23, d_item.cpp) with a full bag of
  // seeds (TP's 50)
  if (dev_item("slingshot")) {
    ::dComIfGs_setItem(SLOT_23, ::dItemNo_PACHINKO_e);
    ::dComIfGs_setPachinkoNum(::dComIfGs_getPachinkoMax());
    dev_item_select(SLOT_23, "Slingshot");
  }
  // copyrod: TP's Dominion Rod (its slot 8, d_item.cpp), its power on (F_0302,
  // checkCopyRodTopUse)
  if (dev_item("copyrod")) {
    ::dComIfGs_setItem(SLOT_8, ::dItemNo_COPY_ROD_e);
    ::dComIfGs_onEventBit(::dSv_event_flag_c::F_0302);
    dev_item_select(SLOT_8, "Dominion Rod");
  }
  // ironball: TP's Ball and Chain (its slot 6, d_item.cpp)
  if (dev_item("ironball")) {
    ::dComIfGs_setItem(SLOT_6, ::dItemNo_IRONBALL_e);
    dev_item_select(SLOT_6, "Ball and Chain");
  }
  // spinner: TP's Spinner (its slot 2, d_item.cpp)
  if (dev_item("spinner")) {
    ::dComIfGs_setItem(SLOT_2, ::dItemNo_SPINNER_e);
    dev_item_select(SLOT_2, "Spinner");
  }
  // hawkeye: TP's Hawkeye (its slot 5, d_item.cpp item_func_HAWK_EYE) - the
  // telescope's TP reference
  if (dev_item("hawkeye")) {
    ::dComIfGs_setItem(SLOT_5, ::dItemNo_HAWK_EYE_e);
    dev_item_select(SLOT_5, "Hawkeye");
  }
  // fishingrod: TP's Fishing Rod (its slot 20, d_item.cpp)
  if (dev_item("fishingrod")) {
    ::dComIfGs_setItem(SLOT_20, ::dItemNo_FISHING_ROD_1_e);
    dev_item_select(SLOT_20, "Fishing Rod");
  }
  // bombarrows: TP's Bomb Arrows - the bow combined with a bag of 30 bombs on
  // one button (TP's mix item: select index = the bow, mix index = the bomb
  // bag; dComIfGp_setSelectItem works out the combo)
  if (dev_item("bombarrows")) {
    ::dComIfGs_setItem(SLOT_4, ::dItemNo_BOW_e);
    ::dComIfGs_setArrowMax(30);
    ::dComIfGs_setArrowNum(30);
    // its bombs: the Bombs bag below when that is loaded too (it fills slot 15
    // with them); else its own (a second bag of bombs took the Bomblings' slot
    // with ZM_DEV_ITEM=all, user)
    if (!dev_item("bombs")) {
      ::dComIfGs_setEmptyBombBag(::dItemNo_NORMAL_BOMB_e, 30);
    }
    if (dev_item_button < 2 && !ww_on_button()) {
      const int btn = dev_item_button == 0 ? SELECT_ITEM_X : SELECT_ITEM_Y;
      ::dComIfGs_setSelectItemIndex(btn, SLOT_4);
      ::dComIfGs_setMixItemIndex(btn, SLOT_15);
      ::dComIfGp_setSelectItem(btn);
    }
    ::zm::dev("lab: Bomb Arrows (bow + 30 bombs) {}",
              dev_item_button == 0   ? "on X"
              : dev_item_button == 1 ? "on Y"
                                     : "unassigned");
    ++dev_item_button;
  }
  // bombs / waterbombs / bomblings: a TP bomb bag of each (bags fill slots
  // 15-17 in order)
  {
    int bag = 0;
    const struct {
      const char* name;
      u8 item;
      u8 num;
      const char* what;
    } kBags[] = {
        {"bombs", ::dItemNo_NORMAL_BOMB_e, 30, "Bombs (30)"},
        {"waterbombs", ::dItemNo_WATER_BOMB_e, 15, "Water Bombs (15)"},
        {"bomblings", ::dItemNo_POKE_BOMB_e, 10, "Bomblings (10)"},
    };
    for (const auto& b : kBags) {
      if (!dev_item(b.name)) {
        continue;
      }
      ::dComIfGs_setEmptyBombBag(b.item, b.num);
      dev_item_select(SLOT_15 + bag++, b.what);
    }
  }
  // ZM_DEV_WALLTULA=x,y,z,yawDeg: TP's Walltula (E_WS; the one on Link's ladder
  // in Ordon must be shot down with the slingshot) - param low byte 1: clings
  // to the nearest wall within 200 along its facing or the three turns of it
  // (checkInitialWall), no switch, normal size
  if (const char* v = std::getenv("ZM_DEV_WALLTULA")) {
    f32 x = 0, y = 0, z = 0, yaw = 0;
    if (std::sscanf(v, "%f,%f,%f,%f", &x, &y, &z, &yaw) >= 3) {
      cXyz pos(x, y, z);
      csXyz ang(0, s16(yaw * 65536.0f / 360.0f), 0);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_E_WS_e, 0x0000FF01, &pos,
                          fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
      ::zm::dev(
          "lab: Walltula spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          int(id), x, y, z);
    }
  }
  // ZM_DEV_CHESTS=1: a small chest (red rupee) left and a large one (piece of
  // heart) right, 250 in front of Link, facing him (TP tbox: shape << 20, chest
  // no << 6 (61-63: unused), function 0 = standing; item in angle z >> 8; angle
  // x 0x0F = no switch)
  if (const char* v = std::getenv("ZM_DEV_CHESTS"); v && *v == '1') {
    const s16 yaw = alink->shape_angle.y;
    // 0 small, 1 large, 2 the big ornate (boss) chest, further back in the
    // middle
    for (int k = 0; k < 3; ++k) {
      const f32 side = k == 0 ? 120.0f : (k == 1 ? -120.0f : 0.0f);
      const f32 ahead = k == 2 ? 480.0f : 250.0f;
      cXyz pos(
          alink->current.pos.x + ahead * cM_ssin(yaw) + side * cM_scos(yaw),
          alink->current.pos.y,
          alink->current.pos.z + ahead * cM_scos(yaw) - side * cM_ssin(yaw));
      {  // on the ground there (TP's chests don't fall; the ranch slopes)
        dBgS_ObjGndChk gc;
        cXyz from(pos.x, pos.y + 300.0f, pos.z);
        gc.SetPos(&from);
        const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
        if (gy > -G_CM3D_F_INF) {
          pos.y = gy;
        }
      }
      const u8 item = k == 0 ? u8(::dItemNo_RED_RUPEE_e)
                             : (k == 1 ? u8(::dItemNo_KAKERA_HEART_e)
                                       : u8(::dItemNo_UTAWA_HEART_e));
      csXyz ang(0x000F, s16(yaw + 0x8000), s16(item << 8));
      // (chest nos 61-63: 6 bits)
      const u32 param = 0xFF000000u | (u32(k) << 20) | (u32(61 + k) << 6);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_TBOX_e, param, &pos, fopAcM_GetRoomNo(alink),
                          &ang, nullptr, -1);
      ::zm::dev("lab: {} chest spawned (proc id {}, param {:#x})",
                k == 0 ? "small" : (k == 1 ? "large" : "big"), int(id), param);
    }
  }
  // ZM_DEV_CSTATUE=type: a TP Dominion Rod statue (CSTATUE; type 1 small, 0
  // normal; no switch) 300 in front of Link, for the rod's control and swing
  if (const char* v = std::getenv("ZM_DEV_CSTATUE")) {
    // (the big one is 1.6x)
    const f32 dist = std::atoi(v) == 0 ? 500.0f : 300.0f;
    cXyz pos(alink->current.pos.x + dist * cM_ssin(alink->shape_angle.y),
             alink->current.pos.y,
             alink->current.pos.z + dist * cM_scos(alink->shape_angle.y));
    csXyz ang(0, s16(alink->shape_angle.y + 0x8000), 0);
    // switches 0xFF: no awaken demo
    const u32 param = 0x000FF0FFu | (u32(std::atoi(v) & 0xF) << 8);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_CSTATUE_e, param, &pos, fopAcM_GetRoomNo(alink),
                        &ang, nullptr, -1);
    ::zm::dev(
        "lab: Dominion Rod statue spawned (proc id {}, param {:#x}) at ({:.0f}, {:.0f}, {:.0f})",
        int(id), param, pos.x, pos.y, pos.z);
  }
  // ZM_DEV_DUMMY=1: TP's training scarecrow (Npc_Kakashi type 2, never deletes
  // itself) in front of Link, a Z-target for practising sword combos.
  if (const char* dev = std::getenv("ZM_DEV_DUMMY"); dev && *dev == '1') {
    cXyz pos(alink->current.pos.x + 250.0f * cM_ssin(alink->shape_angle.y),
             alink->current.pos.y,
             alink->current.pos.z + 250.0f * cM_scos(alink->shape_angle.y));
    csXyz ang(0, s16(alink->shape_angle.y + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_NPC_KAKASHI_e, 0xFFFFFF02, &pos,
                        fopAcM_GetRoomNo(alink), &ang, nullptr, -1);
    ::zm::dev(
        "lab: training dummy spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
        int(id), pos.x, pos.y, pos.z);
  }
}

// ZM_DEV_BOKOBLIN=1: a TP Bokoblin (E_OC, 40 health; params: type 0, small
// search range, no defeat switch) 400 units in front of Link, for damage and
// knockback checks against a real enemy. Spawned once his body runs, in front
// of where it faces (TP Link's facing at the end of the scene's start event can
// differ). ZM_DEV_BOKOBLIN_N=2..5: that many in an arc in front of him (multi
// lock-on); the middle one is the traced one.
void ww_lab_enemy(const fopAc_ac_c* link, fpc_ProcID owner) {
  static fpc_ProcID s_done = fpcM_ERROR_PROCESS_ID_e;
  if (s_done == owner) {
    return;
  }
  // spawn in front of the ZM_DEV_POS spot (moved at frame 30, TP Link 60)
  if (std::getenv("ZM_DEV_POS")) {
    static fpc_ProcID s_waitOwner = fpcM_ERROR_PROCESS_ID_e;
    static int s_wait = 0;
    if (s_waitOwner != owner) {
      s_waitOwner = owner;
      s_wait = 0;
    }
    if (++s_wait < 70) {
      return;
    }
  }
  s_done = owner;
  if (const char* dev = std::getenv("ZM_DEV_BOKOBLIN");
      dev && (*dev == '1' || *dev == '2' || *dev == '3' || *dev == '4')) {
    const char* nv = std::getenv("ZM_DEV_BOKOBLIN_N");
    const int n = std::clamp(nv ? std::atoi(nv) : 1, 1, 5);
    int extra = 0;
    for (int i = 0; i < n; ++i) {
      // 22.5 degrees apart
      const s16 yaw = s16(link->shape_angle.y + (i - n / 2) * 0x1000);
      cXyz pos(link->current.pos.x + 400.0f * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + 400.0f * cM_scos(yaw));
      csXyz ang(0, s16(yaw + 0x8000), 0);
      const fpc_ProcID id =
          ::fopAcM_create(fpcNm_E_OC_e, 0xFFFF00FF, &pos,
                          fopAcM_GetRoomNo(link), &ang, nullptr, -1);
      if (i == n / 2) {
        g_labEnemy = id;
      } else {
        g_labExtra[extra++] = id;
      }
      ::zm::dev(
          "lab: Bokoblin spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f}) yaw {:#x}",
          int(id), pos.x, pos.y, pos.z, u16(yaw));
    }
  }
  // ZM_DEV_RUPEES=N (1..5): green rupees in an arc 600 units in front of him
  // (boomerang fetching: TP's items ride TP's thrown boomerang back to Link)
  if (const char* rv = std::getenv("ZM_DEV_RUPEES"); rv && std::atoi(rv) > 0) {
    const int n = std::clamp(std::atoi(rv), 1, 5);
    for (int i = 0; i < n; ++i) {
      const s16 yaw = s16(link->shape_angle.y + (i - n / 2) * 0x1000);
      cXyz pos(link->current.pos.x + 600.0f * cM_ssin(yaw),
               link->current.pos.y + 20.0f,
               link->current.pos.z + 600.0f * cM_scos(yaw));
      ::fopAcM_createItem(&pos, ::dItemNo_GREEN_RUPEE_e, -1,
                          fopAcM_GetRoomNo(link), nullptr, nullptr, 0);
    }
    ::zm::dev("lab: {} rupees spawned", n);
  }
  // ZM_DEV_PROPELLER=1: TP's Forest Temple propeller switch (Obj_Swpropeller:
  // switch bit 0x7E, type 0 = turned by the boomerang, model K_prop00) 500
  // units in front of him, at chest height (gale puzzles)
  if (const char* pv = std::getenv("ZM_DEV_PROPELLER"); pv && *pv == '1') {
    cXyz pos(link->current.pos.x + 500.0f * cM_ssin(link->shape_angle.y),
             link->current.pos.y + 120.0f,
             link->current.pos.z + 500.0f * cM_scos(link->shape_angle.y));
    csXyz ang(0, s16(link->shape_angle.y + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_Obj_Swpropeller_e, 0xFF00007E, &pos,
                        fopAcM_GetRoomNo(link), &ang, nullptr, -1);
    ::zm::dev("lab: propeller switch spawned (proc id {})", int(id));
  }
  // ZM_DEV_HELMASAUR=1: TP's Helmasaur (E_MM, Lakebed Temple; param 0xFFFF as
  // room 1's) 400 units in front of him; passive, as all Helmasaurs with the
  // switch on; its helmet (E_MM_MT) comes off on a hookshot hit.
  if (const char* hv = std::getenv("ZM_DEV_HELMASAUR"); hv && *hv == '1') {
    cXyz pos(link->current.pos.x + 400.0f * cM_ssin(link->shape_angle.y),
             link->current.pos.y,
             link->current.pos.z + 400.0f * cM_scos(link->shape_angle.y));
    csXyz ang(0, s16(link->shape_angle.y + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_E_MM_e, 0x0000FFFF, &pos, fopAcM_GetRoomNo(link),
                        &ang, nullptr, -1);
    ::zm::dev("lab: Helmasaur spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
              int(id), pos.x, pos.y, pos.z);
  }
  // ZM_DEV_GALE=1: a gallery of TP's Gale Boomerang reactors in an arc 600
  // units in front of him, one of each kind (spawn values from TP's own
  // placements where the Forest Temple has one: the ZM_DEV_ACTORS room scan):
  // things it carries back (small pot, Deku Nut, small key, heart piece, golden
  // beetle), enemies it catches or stuns (Keese, Deku Baba), a lit torch its
  // wind blows out (Forest Temple fire wood, switch 0x7D) and, in the middle,
  // the propeller switch (as ZM_DEV_PROPELLER). The heart piece uses save bit
  // 0x7F (0xFF reads as already taken).
  if (const char* gv = std::getenv("ZM_DEV_GALE"); gv && *gv == '1') {
    struct GaleObj {
      const char* what;
      s16 proc;
      u32 param;
      f32 up;       // above his feet
      s16 angle_z;  // Obj_Carry reads its type from home.angle.z (type << 1)
    };
    const int room = fopAcM_GetRoomNo(link);
    static const GaleObj kObjs[] = {
        {"small pot", fpcNm_Obj_Carry_e, 0x00000000, 0.0f, 0 << 1},
        {"Deku Nut", fpcNm_Obj_Carry_e, 0x00000000, 0.0f, 6 << 1},
        {"Keese", fpcNm_E_BA_e, 0xFFFFF401, 250.0f,
         0},  // Forest Temple room 4's
        {"Deku Baba", fpcNm_E_DB_e, 0xD4F1FFFF, 0.0f, 0},  // room 10's
        {"propeller switch", fpcNm_Obj_Swpropeller_e, 0xFF00007E, 120.0f, 0},
        {"small key", fpcNm_Obj_SmallKey_e, 0xFFFFFF00, 20.0f, 0},
        {"heart piece", fpcNm_Obj_LifeContainer_e,
         0x00007F00 | ::dItemNo_KAKERA_HEART_e, 20.0f, 0},
        // Obj_fw (fireWood2; its profile is named Lv1Cdl00): room 10's, lit
        // while switch 0x7D is off
        {"lit torch", fpcNm_Obj_Lv1Cdl00_e, 0xFFFFFF7D, 0.0f, 0},
        {"golden beetle", fpcNm_Obj_Kuw_e, 0x00000000, 20.0f, 0},
    };
    const int n = int(std::size(kObjs));
    for (int i = 0; i < n; ++i) {
      // ~17 degrees apart
      const s16 yaw = s16(link->shape_angle.y + (i - n / 2) * 0x0C00);
      cXyz pos(link->current.pos.x + 600.0f * cM_ssin(yaw),
               link->current.pos.y + kObjs[i].up,
               link->current.pos.z + 600.0f * cM_scos(yaw));
      csXyz ang(0, s16(yaw + 0x8000), kObjs[i].angle_z);
      const fpc_ProcID id = ::fopAcM_create(kObjs[i].proc, kObjs[i].param, &pos,
                                            room, &ang, nullptr, -1);
      if (kObjs[i].proc == fpcNm_E_BA_e) {
        g_galeKeese = id;
      }
      ::zm::dev(
          "lab: gale gallery {} spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          kObjs[i].what, int(id), pos.x, pos.y, pos.z);
    }
  }
  // ZM_DEV_BOMBGALLERY=1: TP objects bombs act on, in an arc 500 units in front
  // of him (with ZM_DEV_ITEM=bombs[,bomblings]; add ZM_DEV_BOKOBLIN=3 for a
  // passive Bokoblin): a large and a small stone (d_a_obj_stone: type in bits
  // 0-3, broken by AT_TYPE_BOMB), a breakable barrel, a sign and a Bomb Flower
  // (grows a TP flower bomb he can lift and throw).
  if (const char* bv = std::getenv("ZM_DEV_BOMBGALLERY"); bv && *bv == '1') {
    struct BombObj {
      const char* what;
      s16 proc;
      u32 param;
    };
    static const BombObj kObjs[] = {
        {"large stone", fpcNm_Obj_Stone_e, 0xFFFFFF01},
        {"small stone", fpcNm_Obj_Stone_e, 0xFFFFFF00},
        {"barrel", fpcNm_Obj_HBarrel_e, 0xFFFFFFFF},
        {"sign", fpcNm_OBJ_KANBAN2_e, 0xF003FFFF},
        {"bomb flower", fpcNm_Obj_Bombf_e, 0x00000000},
    };
    const int room = fopAcM_GetRoomNo(link);
    const int n = int(std::size(kObjs));
    for (int i = 0; i < n; ++i) {
      // ~20 degrees apart
      const s16 yaw = s16(link->shape_angle.y + (i - n / 2) * 0x0E00);
      const f32 dist = kObjs[i].proc == fpcNm_Obj_Bombf_e ? 250.0f : 500.0f;
      cXyz pos(link->current.pos.x + dist * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + dist * cM_scos(yaw));
      csXyz ang(0, s16(yaw + 0x8000), 0);
      const fpc_ProcID id = ::fopAcM_create(kObjs[i].proc, kObjs[i].param, &pos,
                                            room, &ang, nullptr, -1);
      ::zm::dev(
          "lab: bomb gallery {} spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          kObjs[i].what, int(id), pos.x, pos.y, pos.z);
    }
  }
  // ZM_DEV_FAIRY=1: a wandering TP fairy (Obj_Yousei, parameter past 0-4: it
  // asks to be caught) 150 ahead of him, for the empty bottle
  if (const char* fv = std::getenv("ZM_DEV_FAIRY"); fv && *fv == '1') {
    cXyz pos(link->current.pos.x + 150.0f * cM_ssin(link->shape_angle.y),
             link->current.pos.y + 40.0f,
             link->current.pos.z + 150.0f * cM_scos(link->shape_angle.y));
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_Obj_Yousei_e, 0xFF, &pos, fopAcM_GetRoomNo(link),
                        nullptr, nullptr, -1);
    ::zm::dev("lab: fairy spawned (proc id {})", int(id));
  }
  // ZM_DEV_OILPOT=1: TP's oil pot (Coro's, Obj_Oiltubo: it asks to be caught as
  // lantern oil) 200 ahead
  if (const char* ov = std::getenv("ZM_DEV_OILPOT"); ov && *ov == '1') {
    cXyz pos(link->current.pos.x + 200.0f * cM_ssin(link->shape_angle.y),
             link->current.pos.y,
             link->current.pos.z + 200.0f * cM_scos(link->shape_angle.y));
    csXyz ang(0, s16(link->shape_angle.y + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_OBJ_OILTUBO_e, 0, &pos, fopAcM_GetRoomNo(link),
                        &ang, nullptr, -1);
    ::zm::dev("lab: oil pot spawned (proc id {})", int(id));
  }
  // ZM_DEV_TORCH=1: two unlit TP torches 300 ahead, left and right, for the
  // lantern (Obj_fw, switch type 0: lit by a lantern swing's fire, which sets
  // its switch 0x7E / 0x7F)
  if (const char* tv = std::getenv("ZM_DEV_TORCH"); tv && *tv == '1') {
    const int room = fopAcM_GetRoomNo(link);
    for (int i = 0; i < 2; ++i) {
      const s16 yaw = s16(link->shape_angle.y + (i == 0 ? 0x1000 : -0x1000));
      cXyz pos(link->current.pos.x + 300.0f * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + 300.0f * cM_scos(yaw));
      csXyz ang(0, s16(yaw + 0x8000), 0);
      const fpc_ProcID id = ::fopAcM_create(
          fpcNm_Obj_Lv1Cdl00_e, 0xFFFF007E + i, &pos, room, &ang, nullptr, -1);
      ::zm::dev("lab: torch spawned (proc id {}) switch {:#x} on {}", int(id),
                0x7E + i, int(::dComIfGs_isSwitch(0x7E + i, room)));
    }
  }
  // ZM_DEV_TORCH=2: TP's lantern fire spot (Tag_KtOnFire, no switch: unlit) 70
  // ahead - the lantern's swing lights it, poured water (bottle) puts it out
  // (d_a_obj_ktOnFire.cpp:128-142)
  if (const char* tv = std::getenv("ZM_DEV_TORCH"); tv && *tv == '2') {
    const s16 yaw = link->shape_angle.y;
    cXyz pos(link->current.pos.x + 70.0f * cM_ssin(yaw), link->current.pos.y,
             link->current.pos.z + 70.0f * cM_scos(yaw));
    csXyz ang(0, s16(yaw + 0x8000), 0);
    const fpc_ProcID id =
        ::fopAcM_create(fpcNm_Tag_KtOnFire_e, 0xFFFF00FF, &pos,
                        fopAcM_GetRoomNo(link), &ang, nullptr, -1);
    ::zm::dev(
        "lab: lantern fire spot (Tag_KtOnFire) spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
        int(id), pos.x, pos.y, pos.z);
  }
  // ZM_DEV_SHOPOIL=type: TP's shop drink tag (Tag_SSDrink, the oil / potion a
  // shop lets him scoop once paid; type 4 = lantern oil, checkShopOil) 90 ahead
  // at his hand height, facing him, its "paid" switch 0x7C set (session only):
  // in front of it the lantern / an empty bottle catches it (TP
  // dComIfGp_att_CatchRequest, d_a_tag_ss_drink.cpp:186)
  if (const char* sv = std::getenv("ZM_DEV_SHOPOIL")) {
    const int room = fopAcM_GetRoomNo(link);
    ::dComIfGs_onSwitch(0x7C, room);
    const s16 yaw = link->shape_angle.y;
    cXyz pos(link->current.pos.x + 90.0f * cM_ssin(yaw),
             link->current.pos.y + 60.0f,
             link->current.pos.z + 90.0f * cM_scos(yaw));
    csXyz ang(s16(-1), s16(yaw + 0x8000), 0);  // (x: no talk flow)
    const fpc_ProcID id = ::fopAcM_create(fpcNm_TAG_SSDRINK_e,
                                          0x7C0u | (u32(std::atoi(sv)) & 0xF),
                                          &pos, room, &ang, nullptr, -1);
    ::zm::dev(
        "lab: shop drink tag type {} (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
        std::atoi(sv), int(id), pos.x, pos.y, pos.z);
  }
  // ZM_DEV_GRASS=n[,table]: an n x n patch of TP's cuttable grass (daGrass
  // m_grass newData, the stage's own grass system - needs a stage with grass)
  // 100 ahead, 45 apart, its drops from TP item table `table` (default 0)
  if (const char* gv = std::getenv("ZM_DEV_GRASS");
      gv && ::daGrass_c::getGrass() != nullptr) {
    int n = 3, table = 0;
    std::sscanf(gv, "%d,%d", &n, &table);
    const int room = fopAcM_GetRoomNo(link);
    const s16 yaw = link->shape_angle.y;
    const f32 fs = cM_ssin(yaw), fc = cM_scos(yaw);
    int made = 0;
    for (int i = 0; i < n; ++i) {
      for (int j = 0; j < n; ++j) {
        const f32 fwd = 100.0f + 45.0f * i, side = 45.0f * (j - (n - 1) * 0.5f);
        cXyz pos(link->current.pos.x + fwd * fs + side * fc,
                 link->current.pos.y,
                 link->current.pos.z + fwd * fc - side * fs);
        ::dBgS_ObjGndChk gc;
        cXyz top(pos.x, pos.y + 100.0f, pos.z);
        gc.SetPos(&top);
        const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
        if (gy > -1.0e9f) {
          pos.y = gy;
        }
        if (::daGrass_c::getGrass()->newData(pos, room, u8(table), 0xFF, 0,
                                             0) != nullptr) {
          ++made;
        }
      }
    }
    ::zm::dev("lab: {} TP grass bunches ahead (table {})", made, table);
  }
  // ZM_DEV_CLAWSHOT=1: TP's clawshot targets in front of him (with
  // ZM_DEV_ITEM=hookshot): two hookshot targets (Obj_HsTarget, the Lakebed/City
  // wall targets: their collision is hookshot-stick BG), one low 500 ahead, one
  // high 900 ahead, and a green rupee 400 ahead to pull back.
  // ZM_DEV_CLAWSHOT=2: no enemies (user: passive tests) and a third target 150
  // ahead, 480 up, to hang from its underside (a ceiling hang) and shoot the
  // others from there (Double Clawshot). ZM_DEV_CLAWSHOT=3: wall to ceiling (no
  // enemies): a target stood upright facing him 500 ahead (a wall hang), a flat
  // one up to its right (a ceiling hang from the wall) and another further up
  // ahead to its left (ceiling to ceiling); the Obj_HsTarget
  // plate lies flat unless tilted (its shape angle, d_a_obj_hsTarget.cpp).
  // ZM_DEV_HSWALLX = the upright tilt (dev).
  if (const char* cv = std::getenv("ZM_DEV_CLAWSHOT");
      cv && (*cv == '1' || *cv == '2' || *cv == '3')) {
    const bool passive = *cv != '1';
    const bool wall_ceil = *cv == '3';
    const int room = fopAcM_GetRoomNo(link);
    struct Target {
      f32 dist, up;
      s16 yaw_off, tilt;
    };
    static s16 s_wallTilt = 0x4000;
    if (const char* v = std::getenv("ZM_DEV_HSWALLX")) {
      s_wallTilt = s16(std::strtol(v, nullptr, 0));
    }
    const Target kTargets[] = {{500.0f, 150.0f, -0x1000, 0},
                               {900.0f, 450.0f, 0x1000, 0},
                               {150.0f, 480.0f, 0, 0}};
    const Target kWallCeil[] = {{500.0f, 200.0f, 0, s_wallTilt},
                                {420.0f, 650.0f, 0x0C00, 0},
                                {750.0f, 650.0f, -0x0A00, 0}};
    const int n = wall_ceil ? 3 : (passive ? 3 : 2);
    for (int i = 0; i < n; ++i) {
      const Target& t = wall_ceil ? kWallCeil[i] : kTargets[i];
      const s16 yaw = s16(link->shape_angle.y + t.yaw_off);
      cXyz pos(link->current.pos.x + t.dist * cM_ssin(yaw),
               link->current.pos.y + t.up,
               link->current.pos.z + t.dist * cM_scos(yaw));
      csXyz ang(t.tilt, s16(yaw + 0x8000), 0);
      const fpc_ProcID id = ::fopAcM_create(fpcNm_Obj_HsTarget_e, 0xFFFFFFF0,
                                            &pos, room, &ang, nullptr, -1);
      ::zm::dev(
          "lab: clawshot target spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          int(id), pos.x, pos.y, pos.z);
    }
    cXyz rp(link->current.pos.x + 400.0f * cM_ssin(link->shape_angle.y),
            link->current.pos.y + 20.0f,
            link->current.pos.z + 400.0f * cM_scos(link->shape_angle.y));
    ::fopAcM_createItem(&rp, ::dItemNo_GREEN_RUPEE_e, -1, room, nullptr,
                        nullptr, 0);
    // and enemies TP's Clawshot reacts to: a Keese (pulled to him) and a Deku
    // Baba, to his right (spawn values from the Forest Temple, as the gale
    // gallery); add ZM_DEV_BOKOBLIN=3 for a Bokoblin
    struct Foe {
      const char* what;
      s16 proc;
      u32 param;
      f32 up;
      s16 yaw_off;
    };
    static const Foe kFoes[] = {
        {"Keese", fpcNm_E_BA_e, 0xFFFFF401, 250.0f, -0x2000},
        {"Deku Baba", fpcNm_E_DB_e, 0xD4F1FFFF, 0.0f, -0x3000}};
    for (const Foe& f : kFoes) {
      if (passive) {
        break;
      }
      const s16 yaw = s16(link->shape_angle.y + f.yaw_off);
      cXyz pos(link->current.pos.x + 600.0f * cM_ssin(yaw),
               link->current.pos.y + f.up,
               link->current.pos.z + 600.0f * cM_scos(yaw));
      csXyz ang(0, s16(yaw + 0x8000), 0);
      const fpc_ProcID id =
          ::fopAcM_create(f.proc, f.param, &pos, room, &ang, nullptr, -1);
      ::zm::dev("lab: clawshot {} spawned (proc id {})", f.what, int(id));
    }
  }
  // ZM_DEV_ARCHERY=1: TP's arrow targets in an arc 800 units in front of him
  // (with ZM_DEV_ITEM=bow): the practice target (Obj_BouMato: arrows stick, it
  // finds them through TP's arrow getHitAcID), a sign (cut apart), the training
  // scarecrow, and a barrel and a small pot, which TP's arrows don't break
  // (barrel: bombs/iron ball only, d_a_obj_hakai_brl.cpp; pot: arrows excluded,
  // d_a_obj_carry.cpp). Enemies: add ZM_DEV_BOKOBLIN=3.
  if (const char* av = std::getenv("ZM_DEV_ARCHERY"); av && *av == '1') {
    struct ArcheryObj {
      const char* what;
      s16 proc;
      u32 param;
    };
    static const ArcheryObj kObjs[] = {
        {"sign", fpcNm_OBJ_KANBAN2_e, 0xF003FFFF},  // all parts, mode 0
        {"small pot", fpcNm_Obj_Carry_e, 0x00000000},
        // middle: at the ranch's arc end it fell through
        {"training scarecrow", fpcNm_NPC_KAKASHI_e, 0xFFFFFF02},
        {"barrel", fpcNm_Obj_HBarrel_e, 0xFFFFFFFF},  // no item
        {"practice target", fpcNm_OBJ_BOUMATO_e, 0xFFFFFFFF},
    };
    const int room = fopAcM_GetRoomNo(link);
    const int n = int(std::size(kObjs));
    for (int i = 0; i < n; ++i) {
      // ~20 degrees apart
      const s16 yaw = s16(link->shape_angle.y + (i - n / 2) * 0x0E00);
      cXyz pos(link->current.pos.x + 800.0f * cM_ssin(yaw), link->current.pos.y,
               link->current.pos.z + 800.0f * cM_scos(yaw));
      csXyz ang(0, s16(yaw + 0x8000), 0);
      const fpc_ProcID id = ::fopAcM_create(kObjs[i].proc, kObjs[i].param, &pos,
                                            room, &ang, nullptr, -1);
      ::zm::dev(
          "lab: archery {} spawned (proc id {}) at ({:.0f}, {:.0f}, {:.0f})",
          kObjs[i].what, int(id), pos.x, pos.y, pos.z);
    }
  }
}

void ww_sound_preload();  // ww/sound.cpp
void ww_anim_preload();   // ww/resources.cpp

// Makes the WW body for `alink` if there is none yet (a new daAlink_c gets a
// new body). Returns true at once when g_body is already set, without looking
// at g_bodyFailed; false when making it failed or cannot start this frame.
bool ww_body_create(daAlink_c* alink) {
  // his sounds load in the background (first use stalled a frame)
  ww_sound_preload();
  // and his animation files (a file open on the game thread can stall)
  ww_anim_preload();
  // A new daAlink_c (scene or room change) gets a new body, as WW creates Link
  // per scene.
  if (g_owner != fopAcM_GetID(alink)) {
    ww_body_destroy();
    g_owner = fopAcM_GetID(alink);
    // (a roll's PROC_FRONT_ROLL from the last scene: ww_tproll.inc)
    ww::zm_tp_roll_restore(alink);
  }
  if (g_body) {
    return true;
  }
  if (g_bodyFailed) {
    return false;
  }
  const size_t size = sizeof(ww::daPy_lk_c);
  // In HD Link's heap: TP's system heap has only a few KB to spare (menus need
  // them).
  if (!g_hdLink.heap()) {
    return false;
  }
  g_bodyMem = g_hdLink.heap()->alloc(u32(size), 32);
  if (!g_bodyMem) {
    g_bodyFailed = true;
    return false;
  }
  std::memset(g_bodyMem, 0, size);
  ww::daPy_lk_c* b = new (g_bodyMem) ww::daPy_lk_c();
  // the body starts where TP Link stands, in his room
  b->home = alink->home;
  copy_pose(b, alink);
  b->scale.set(1.0f, 1.0f, 1.0f);
  b->tevStr = alink->tevStr;
  g_body = b;
  ww_bridge_set(alink, b);
  mods::log::info("WW Link body: {} bytes, initializing", size);
  const auto t0 = std::chrono::steady_clock::now();
  b->playerInit();
  // His colliders belong to TP's Link: TP reports hits by process ID
  // (dCcD_GObjInf::ChkTgHit drops a hit whose attacker it can't find), and the
  // WW body isn't a TP process. Enemies then see the player.
  b->mStts.Init(120, 0xFF, alink);
  fp_arm_install(b);  // first-person bow arm pose (ww_bow_camera's neighbour)
  if (!b->mpCLModel) {
    mods::log::error("WW Link body: model did not load");
    g_bodyFailed = true;
    return false;
  }
  b->attention_info.flags = ~0;
  if (!ww::ww_body_start(b)) {
    mods::log::error("WW Link body: no ground under Link");
    g_bodyFailed = true;
    return false;
  }
  const double ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - t0)
                        .count();
  mods::log::info("WW Link body ready at ({:.1f}, {:.1f}, {:.1f})",
                  b->current.pos.x, b->current.pos.y, b->current.pos.z);
  ::zm::dev("WW Link body ready in {:.0f} ms at ({:.1f}, {:.1f}, {:.1f})", ms,
            b->current.pos.x, b->current.pos.y, b->current.pos.z);
  return true;
}

// Runs one frame of WW Link and puts the result on daAlink_c. Returns false
// when Link must be handed to TP's own code this frame.
bool ww_body_execute(daAlink_c* alink) {
  if (!g_body) {
    return false;
  }
  ww_bridge_set(alink, g_body);
  // What fopAc_Execute does for every TP actor before its execute: the
  // collision correction and the wall/line checks trace from old to current, so
  // a stale old position lets him through walls.
  //
  // ZM_DEV_POS=x,y,z[,yawDeg]: put him there once his body runs (dungeon labs:
  // past doors he can't open yet - WW Link doesn't start TP's door/talk/chest
  // events), after TP's room start has placed him (ZM_DEV_POSDELAY=frames:
  // later than 30, e.g. for a recording to be running first)
  {
    auto zm_dev_pos_delay = [](int def) {
      static const char* d = std::getenv("ZM_DEV_POSDELAY");
      return d ? std::atoi(d) : def;
    };
    static fpc_ProcID s_moved = fpcM_ERROR_PROCESS_ID_e;
    static fpc_ProcID s_counted = fpcM_ERROR_PROCESS_ID_e;
    static int s_frames = 0;
    static int s_traceFrames = 0;
    if (s_counted != g_owner) {
      s_counted = g_owner;
      s_frames = 0;
    }
    ++s_frames;
    if (s_traceFrames > 0) {  // dev: where he is the frames after
      --s_traceFrames;
      ::zm::dev(
          "lab: after move: body ({:.0f}, {:.0f}, {:.0f}) old ({:.0f}, {:.0f}) tp link ({:.0f}, {:.0f})",
          g_body->current.pos.x, g_body->current.pos.y, g_body->current.pos.z,
          g_body->old.pos.x, g_body->old.pos.z, alink->current.pos.x,
          alink->current.pos.z);
    }
    // once a launch (a respawn after lava/void kept dropping him back)
    if (const char* pv = std::getenv("ZM_DEV_POS");
        pv && s_moved == fpcM_ERROR_PROCESS_ID_e &&
        s_frames > zm_dev_pos_delay(30)) {
      s_moved = g_owner;
      cXyz p;
      f32 yaw = -1.0f;
      if (std::sscanf(pv, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
        g_body->current.pos = g_body->old.pos = p;
        alink->current.pos = alink->old.pos = p;
        // (WW's execute restored his position from its own copy: port rule "no
        // debug keep pos restore"); the floor he stood on is forgotten (its
        // moving-BG correction)
        g_body->mAcch.m_gnd.ClearPi();
        g_body->mAcch.ClrGroundHit();
        g_body->mAcch.m_ground_h = -G_CM3D_F_INF;
        if (yaw >= 0.0f) {
          g_body->shape_angle.y = g_body->current.angle.y = s16(yaw * 182.044f);
        }
        ::zm::dev("lab: moved to ({:.0f}, {:.0f}, {:.0f})", p.x, p.y, p.z);
        s_traceFrames = 6;
      }
    }
    // dev: ZM_DEV_POS2=x,y,z,yawDeg@when[;x,y,z,yawDeg@when...] - more moves,
    // whatever he holds (a carried load follows his hands): long carry walks
    // (Uli's cradle) without the walk; TP Link: tp_lift.cpp. when = a frame of
    // his body, "carry" (he has carried something for 2 s) or "+N" (N of his
    // frames after the move before)
    static int s_carryFrames = 0;
    static int s_pos2Step = 0, s_pos2Last = 0;
    s_carryFrames = g_body->checkGrabAnime() ? s_carryFrames + 1 : 0;
    if (const char* pv = std::getenv("ZM_DEV_POS2"); pv != nullptr) {
      const char* e = pv;
      for (int k = 0; k < s_pos2Step && e != nullptr; ++k) {
        e = std::strchr(e, ';') ? std::strchr(e, ';') + 1 : nullptr;
      }
      const char* at = e ? std::strchr(e, '@') : nullptr;
      bool now = false;
      if (at != nullptr) {
        if (std::strncmp(at + 1, "carry", 5) == 0) {
          now = s_carryFrames == 60;
        } else if (at[1] == '+') {
          now = s_frames == s_pos2Last + std::atoi(at + 2);
        } else {
          now = s_frames == std::atoi(at + 1);
        }
      }
      cXyz p;
      f32 yaw = -1.0f;
      if (now && std::sscanf(e, "%f,%f,%f,%f", &p.x, &p.y, &p.z, &yaw) >= 3) {
        g_body->current.pos = g_body->old.pos = p;
        alink->current.pos = alink->old.pos = p;
        g_body->mAcch.m_gnd.ClearPi();
        g_body->mAcch.ClrGroundHit();
        g_body->mAcch.m_ground_h = -G_CM3D_F_INF;
        if (yaw >= 0.0f) {
          g_body->shape_angle.y = g_body->current.angle.y = s16(yaw * 182.044f);
        }
        ::zm::dev("lab: moved (POS2 #{}) to ({:.0f}, {:.0f}, {:.0f})",
                  s_pos2Step + 1, p.x, p.y, p.z);
        ++s_pos2Step;
        s_pos2Last = s_frames;
      }
    }
    // dev: ZM_DEV_NEAR=profile[,dist] - once, he is put in front of the nearest
    // actor of that profile (along its facing, default 120 away), facing it:
    // doors, chests, NPCs, signs for interaction tests
    static fpc_ProcID s_near = fpcM_ERROR_PROCESS_ID_e;
    if (const char* nv = std::getenv("ZM_DEV_NEAR");
        nv && s_near == fpcM_ERROR_PROCESS_ID_e && s_frames > 40) {
      s_near = g_owner;
      // ZM_DEV_NEAR=profile[,dist[,skip]]: skip = how many nearer ones of that
      // profile to pass over
      struct Find {
        s16 name;
        cXyz from;
        fopAc_ac_c* list[16];
        f32 d[16];
        int n;
      } find{s16(std::strtol(nv, nullptr, 0)), g_body->current.pos, {}, {}, 0};
      f32 dist = 120.0f;
      int skip = 0;
      if (const char* c = std::strchr(nv, ',')) {
        dist = f32(std::atof(c + 1));
        if (const char* c2 = std::strchr(c + 1, ',')) {
          skip = std::atoi(c2 + 1);
        }
      }
      ::fopAcIt_Judge(
          [](void* ac, void* data) -> void* {
            Find* f = (Find*)data;
            fopAc_ac_c* a = (fopAc_ac_c*)ac;
            if (fopAcM_GetName(a) == f->name && f->n < 16) {
              f->list[f->n] = a;
              f->d[f->n++] = a->current.pos.abs2(f->from);
            }
            return nullptr;
          },
          &find);
      for (int i = 0; i < find.n; ++i) {  // nearest first
        for (int j = i + 1; j < find.n; ++j) {
          if (find.d[j] < find.d[i]) {
            std::swap(find.d[i], find.d[j]);
            std::swap(find.list[i], find.list[j]);
          }
        }
      }
      struct {
        fopAc_ac_c* best;
      } pick{skip < find.n ? find.list[skip] : nullptr};
      struct {
        s16 name;
        fopAc_ac_c* best;
      } find2{find.name, pick.best};
      auto& find_out = find2;
      if (find_out.best != nullptr) {
        const s16 ang = find_out.best->shape_angle.y;
        cXyz p(find_out.best->current.pos.x + dist * cM_ssin(ang),
               find_out.best->current.pos.y + 20.0f,
               find_out.best->current.pos.z + dist * cM_scos(ang));
        g_body->current.pos = g_body->old.pos = p;
        alink->current.pos = alink->old.pos = p;
        g_body->mAcch.m_gnd.ClearPi();
        g_body->mAcch.ClrGroundHit();
        g_body->mAcch.m_ground_h = -G_CM3D_F_INF;
        g_body->shape_angle.y = g_body->current.angle.y = s16(ang + 0x8000);
        ::zm::dev(
            "lab: put in front of profile {:#x} at ({:.0f}, {:.0f}, {:.0f}) facing {:#x}",
            int(find.name), find_out.best->current.pos.x,
            find_out.best->current.pos.y, find_out.best->current.pos.z,
            u16(ang));
      } else {
        ::zm::dev("lab: no actor of profile {:#x}", int(find.name));
      }
    }
  }
  g_body->old = g_body->current;
  // once: WW's particle control, with common.jpc from the HD dump
  ww_particles_init();
  // last frame's hits (TP's collision runs after the actors)
  ww_hit_marks(g_body);
  if (g_body->mCyl.ChkTgHit()) {
    // dev: what hits his body, and whether his shield took it (shield stage)
    const ::fopAc_ac_c* a = g_body->mCyl.GetTgHitAc();
    ::zm::dev(
        "WW Link body hit by {} proc {} guard {} shield {} front {} | shield hit {} atp {} life {}",
        a ? int(fopAcM_GetProfName(a)) : -1, int(g_body->mCurProc),
        int(g_body->checkPlayerGuard()), int(g_body->mCyl.ChkTgShield()),
        int(g_body->mCyl.ChkTgShieldFrontRange()),
        int(g_body->mCyl.ChkTgShieldHit()),
        int(g_body->mCyl.GetTgHitObj() ? g_body->mCyl.GetTgHitObj()->GetAtAtp()
                                       : -1),
        int(::dComIfGs_getLife()));
  }
  const auto t_exec = std::chrono::steady_clock::now();  // dev: slow frames
  // caught by TP's force grab (hookshot catch): over his head
  ww::zm_grab_execute(g_body);
  dev_stall_begin();  // dev: ZM_DEV_STALLDUMP dumps long stalls (devstall.cpp)
  ww::zm_board_pre(g_body);    // back from TP's ice leaf (ww_board.inc)
  ww::zm_tp_roll_pre(g_body);  // a TP actor made his roll crash (ww_tproll.inc)
  // TP's event over: no longer its stand-in (ww_sw_monkey.inc)
  ww::zm_puppet_leave(g_body);
  // clear any cutscene / sumo pri face (ww_cs_face.inc)
  ww::zm_cs_face_off(g_body);
  ww::zm_roll_jump_pre(g_body);     // TP's Goron launch (ww_cannon.inc)
  ww::zm_throw_damage_pre(g_body);  // TP's throw damage (ww_throwdmg.inc)
  // TP's pressed damage (the Deku Toad lands on him: ww_pressed.inc)
  ww::zm_pressed_pre(g_body);
  ww::zm_boots_water_pre(g_body);  // TP's Iron Boots under water: its gravity
  ww::zm_magne_pull(g_body);       // TP's electromagnets: pulled up, not hit
  // the enemy being parried can't hit him (ww_parry.inc)
  ww::zm_parry_guard(g_body);
  // fire on his wooden shield catches it (TP, ww_tpshield.inc)
  ww::zm_tpshield_pre(g_body);
  ww::zm_pushpull_keep(g_body);  // TP's turning switches keep his push going
  // TP took his sword (Talo, day 3): not in his hand (ww_tpequip.inc)
  ww::zm_sword_taken(g_body);
  g_body->execute();
  ww_sword_at_type(g_body);  // TP's Master Sword hit type
  dev_stall_end();
  // hanging from a TP hang switch: held at the bar
  ww::zm_switch_hang_hold(g_body);
  ww::zm_hook_side_update(g_body);  // the Double Clawshot's firing hand
  // an item taken off X / Y in TP's item wheel goes (TP)
  ww::zm_item_unset_check(g_body);
  // TP's Lantern: placed, its flame, oil and light
  ww::zm_lantern_frame(g_body);
  ww::zm_rod_frame(g_body);  // TP's Fishing Rod: TP's rod flags, his hold pose
  ww::zm_spinner_hold(g_body);  // TP's Spinner: on it
  ww::zm_board_frame(g_body);   // TP's roll crash flag (the ice leaf's tree...)
  // TP Link's proc says "front roll" while he rolls (ww_tproll.inc)
  ww::zm_tp_roll_frame(g_body);
  ww::zm_sand_frame(g_body);      // TP's quicksand
  ww::zm_ironball_frame(g_body);  // TP's Ball and Chain
  ww::zm_crod_frame(g_body);      // TP's Dominion Rod
  // TP's moving BG his hookshot is stuck in (ww_cannon.inc)
  ww::zm_hook_bg_carry_frame(g_body, false);
  // TP's actors his hookshot holds / he hangs on (ww_hookactor.inc)
  ww::zm_hook_actor_frame(g_body, false);
  // TP's chain switches: off the chain once he leaves the hold
  ww::zm_swchain_frame(g_body);
  // TP's Iron Boots under water: sink, float, air
  ww::zm_boots_water_frame(g_body);
  // TP's freezing: frozen look (ww_freezefire.inc)
  ww::zm_freeze_frame(g_body);
  // Snowpeak's freezing water: TP's freeze return
  ww::zm_freeze_water_check(g_body);
  // TP's call grass / hawk / cradle (ww_whistle.inc)
  ww::zm_whistle_trace(g_body);
  // dev: ZM_DEV_TAKT=1 puts WW's baton (Wind Waker) in his hand while he stands
  // (pose comparisons)
  if (static const bool s_takt = std::getenv("ZM_DEV_TAKT") != nullptr;
      s_takt && g_body->mCurProc == ww::daPy_lk_c::daPyProc_WAIT_e &&
      g_body->mEquipItem != ww::dItemNo_WIND_WAKER_e) {
    // (WW setTactModel, whose d_a_player_tact.inc is stubbed out here)
    g_body->deleteEquipItem(FALSE);
    g_body->mEquipItem = ww::dItemNo_WIND_WAKER_e;
    JKRHeap* old_heap = g_body->setItemHeap();
    g_body->initModel(&g_body->mpEquipItemModel, ww::dRes_INDEX_LINK_BDL_TAKT_e,
                      0x37221222);
    mDoExt_setCurrentHeap(old_heap);
    J3DModelData* td = g_body->mpEquipItemModel
                           ? g_body->mpEquipItemModel->getModelData()
                           : nullptr;
    if (td && g_body->mpEquipItemBrk && std::getenv("ZM_DEV_TAKTNOBRK")) {
      td->removeTevRegAnimator(g_body->mpEquipItemBrk);
    }
    ::zm::dev("dev: baton in hand (model {} mats {} joints {} brk {})",
              (const void*)g_body->mpEquipItemModel,
              td ? int(td->getMaterialNum()) : -1,
              td ? int(td->getJointNum()) : -1,
              (const void*)g_body->mpEquipItemBrk);
  }
  // dev: ZM_DEV_ANIMFULL=hex,hex,... (WW daPy_ANM ids, full body) - each held 3
  // s while he stands, frozen at frame ZM_DEV_ANIMFRAME (default 6), logged as
  // "dev full anim: id" (pose comparisons)
  if (static const char* s_full = std::getenv("ZM_DEV_ANIMFULL");
      s_full && (g_body->mCurProc == ww::daPy_lk_c::daPyProc_WAIT_e ||
                 g_body->mCurProc == ww::daPy_lk_c::daPyProc_ZM_DEV_POSE_e)) {
    static std::vector<int> s_ids = [] {
      std::vector<int> v;
      for (const char* p = s_full; *p;) {
        v.push_back(int(std::strtol(p, const_cast<char**>(&p), 16)));
        while (*p == ',') {
          ++p;
        }
      }
      return v;
    }();
    static size_t s_i = 0;
    static int s_left = 0, s_cur = -1;
    static u16 s_idx = 0xFFFF;
    if (!s_ids.empty() && --s_left <= 0) {
      s_cur = s_ids[s_i++ % s_ids.size()];
      s_left = 90;
      s_idx = 0xFFFF;
      ::zm::dev("dev full anim: {:#x}", s_cur);
    }
    if (s_cur >= 0 && s_idx == 0xFFFF) {
      g_body->procZmDevPose_init(s_cur);
      s_idx = 0;
    }
  }
  // dev: ZM_DEV_ANIM=name,name,... (LkAnm bck names, lowercase) plays each on
  // his upper body in turn while he stands still, twice through or 3 s, logged
  // as "dev anim: name" (pose comparisons)
  if (static const char* s_anims = std::getenv("ZM_DEV_ANIM");
      s_anims && g_body->mCurProc == ww::daPy_lk_c::daPyProc_WAIT_e) {
    static std::vector<std::string> s_list = [] {
      std::vector<std::string> v;
      std::string cur;
      for (const char* p = s_anims;; ++p) {
        if (*p == ',' || *p == 0) {
          if (!cur.empty()) {
            v.push_back(cur);
          }
          cur.clear();
          if (*p == 0) {
            break;
          }
        } else {
          cur += *p;
        }
      }
      return v;
    }();
    static size_t s_i = 0;
    static int s_left = 0;
    if (!s_list.empty() && --s_left <= 0) {
      const std::string& name = s_list[s_i++ % s_list.size()];
      const int idx = ::zm::ww_res_lkanm_bck(name.c_str());
      if (idx >= 0) {
        g_body->setActAnimeUpper(u16(idx), ww::daPy_lk_c::UPPER_MOVE2_e, 1.0f,
                                 0.0f, -1, 3.0f);
        const f32 len =
            g_body->mFrameCtrlUpper[ww::daPy_lk_c::UPPER_MOVE2_e].getEnd();
        s_left = std::max(90, int(len * 2.0f));
        ::zm::dev("dev anim: {} ({} frames)", name, int(len));
      } else {
        s_left = 1;
        ::zm::dev("dev anim: {} not found", name);
      }
    }
  }
  // standing on a TP collision object: tell it TP Link rides it, every frame
  // (TP's ground check calls it whenever it lifts TP Link back onto the floor -
  // every frame, gravity pulls him in; WW Link rests on the floor, so it never
  // did: TP's Iron Boots switches stayed up, user)
  if (g_body->mAcch.ChkGroundHit() &&
      ::dComIfG_Bgsp().ChkPolySafe(g_body->mAcch.m_gnd)) {
    ::dComIfG_Bgsp().RideCallBack(g_body->mAcch.m_gnd, alink);
  }
  // dev: ZM_DEV_HOLDBOTTLE = a TP bottle item (hex) held in his hand while he
  // stands (its look up close)
  static const int s_holdBottle = [] {
    const char* v = std::getenv("ZM_DEV_HOLDBOTTLE");
    return v ? int(std::strtol(v, nullptr, 16)) : 0;
  }();
  if (s_holdBottle && g_body->mEquipItem == ww::daPy_lk_c::daPyItem_NONE_e &&
      g_body->mCurProc == ww::daPy_lk_c::daPyProc_WAIT_e) {
    ww::zm_bottle_set(g_body, u16(s_holdBottle));
  }
  {  // dev: his water state (swimming)
    static int s_wtr = -1;
    const int wtr =
        int(g_body->mAcch.ChkWaterHit()) |
        (int(g_body->mAcch.ChkWaterIn()) << 1) |
        (int(g_body->checkNoResetFlg0(ww::daPy_lk_c::daPyFlg0_UNK80)) << 2);
    static int s_tick = 0;
    if (wtr != s_wtr || (wtr != 0 && (s_tick++ % 30) == 0)) {
      s_wtr = wtr;
      ::zm::dev(
          "water: hit {} in {} flag80 {} water y {:.0f} pos y {:.0f} ground {:.0f} ground code {} proc {} no-control {}",
          wtr & 1, (wtr >> 1) & 1, (wtr >> 2) & 1, g_body->mWaterY,
          g_body->current.pos.y, g_body->mAcch.GetGroundH(), int(g_body->m3580),
          int(g_body->mCurProc), int(g_body->checkNoControll()));
    }
  }
  // dev: floor heights around a point (x,z,yTop)
  if (const char* pv = std::getenv("ZM_DEV_PROBE"); pv) {
    static bool s_probed = false;
    f32 px, pz, top;
    if (!s_probed && std::sscanf(pv, "%f,%f,%f", &px, &pz, &top) == 3) {
      s_probed = true;
      for (int r = 100; r <= 700; r += 100) {
        for (int k = 0; k < 16; ++k) {
          const s16 ang = s16(k * 0x1000);
          cXyz at(px + r * cM_ssin(ang), top, pz + r * cM_scos(ang));
          dBgS_ObjGndChk gc;
          gc.SetPos(&at);
          const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
          if (gy > top - 900.0f) {
            ::zm::dev("probe: ({:.0f}, {:.0f}) floor {:.0f}", at.x, at.z, gy);
          }
        }
      }
    }
  }
  ww_lab_enemy(g_body, g_owner);  // lab only (ZM_DEV_BOKOBLIN)
  const double exec_ms = std::chrono::duration<double, std::milli>(
                             std::chrono::steady_clock::now() - t_exec)
                             .count();
  if (exec_ms > 15.0) {
    ::zm::dev("SLOW: WW execute {:.1f} ms proc {}", exec_ms,
              int(g_body->mCurProc));
  }
  // his item actors (boomerang), after him as TP runs actors
  ww::zm_actors_execute();
  // let down from a ceiling: the hookshot's chain up to the hook
  ww::zm_roof_chain_hold(g_body);
  if (static const bool s_smoke = std::getenv("ZM_DEV_SMOKE_SPAWN") != nullptr;
      s_smoke) {
    // dev: the spin's toon smoke every 15 frames, 80 units to his side (smoke
    // draw debugging)
    static int s_tick = 0;
    if (s_tick++ % 15 == 0) {
      static cXyz s_pos;
      s_pos = g_body->current.pos;
      s_pos.x += 80.0f * cM_ssin(s16(g_body->shape_angle.y + 0x4000));
      s_pos.z += 80.0f * cM_scos(s16(g_body->shape_angle.y + 0x4000));
      dComIfGp_particle_setToonP1(
          0x201F /* ID_AK_JT_ROUNDATTACKSMOKE */, &s_pos, nullptr, nullptr,
          0xFF, &g_body->mSmokeEcallBack, -1, nullptr, nullptr, nullptr);
    }
  }
  ww_particles_calc();
  ww_enemy_hit_windows_frame();
  if (g_labEnemy != fpcM_ERROR_PROCESS_ID_e) {
    // dev: during swings, the sword colliders vs the lab enemy's action and
    // hurtboxes (missed hits)
    bool tg = false;
    const int act = ww_dev_enemy_state(g_labEnemy, &tg);
    const int at = (g_body->mAtCps[0].ChkAtSet() ? 1 : 0) |
                   (g_body->mAtCps[1].ChkAtSet() ? 2 : 0) |
                   (g_body->mAtCps[2].ChkAtSet() ? 4 : 0) |
                   (g_body->mAtCyl.ChkAtSet() ? 8 : 0);
    static int s_state = -1;
    const int state = int(g_body->mCurProc) << 16 | at << 8 |
                      (act & 0x7F) << 1 | (tg ? 1 : 0);
    if (state != s_state && (at || s_state >> 8 & 0xFF)) {
      const cXyz* tip = &g_body->mSwordTopPos;
      const ::fopAc_ac_c* e = ::fopAcM_SearchByID(g_labEnemy);
      ::zm::dev(
          "swing: proc {} at {:#x} | enemy action {} hurtbox {} dist {:.0f}",
          int(g_body->mCurProc), at, act, tg ? "on" : "OFF",
          e ? (e->current.pos - *tip).abs() : -1.0f);
    }
    s_state = state;
  }
  if (g_galeKeese != fpcM_ERROR_PROCESS_ID_e) {
    // dev: the gallery Keese against the thrown boomerang (TP e_ba_wind rides
    // it: pos = boomerang + offset)
    static cXyz s_last;
    static int s_tick = 0;
    if (const ::fopAc_ac_c* k = ::fopAcM_SearchByID(g_galeKeese)) {
      const ::fopAc_ac_c* boom = ::fopAcM_SearchByName(fpcNm_BOOMERANG_e);
      // e_ba_class mAction
      const s16 action =
          *reinterpret_cast<const s16*>(reinterpret_cast<const u8*>(k) + 0x672);
      // mMode
      const s16 mode =
          *reinterpret_cast<const s16*>(reinterpret_cast<const u8*>(k) + 0x674);
      if ((k->current.pos - s_last).abs() > 60.0f || ++s_tick % 15 == 0) {
        ::zm::dev(
            "keese: action {} mode {} pos ({:.0f}, {:.0f}, {:.0f}) speed ({:.0f}, {:.0f}, {:.0f}) | boomerang {} param {} pos ({:.0f}, {:.0f}, {:.0f})",
            int(action), int(mode), k->current.pos.x, k->current.pos.y,
            k->current.pos.z, k->speed.x, k->speed.y, k->speed.z,
            boom ? int(fopAcM_GetID(boom)) : -1,
            boom ? int(fopAcM_GetParam(boom)) : -1,
            boom ? boom->current.pos.x : 0.0f,
            boom ? boom->current.pos.y : 0.0f,
            boom ? boom->current.pos.z : 0.0f);
      }
      s_last = k->current.pos;
    }
  }
  // dev: ledges he walks into (climb-up checks)
  if (g_body->mAcch.ChkWallHit()) {
    static int s_lastWall = -1;
    const int wc = ::dComIfG_Bgsp().GetWallCode(g_body->mLinkLinChk);
    const int key = int(g_body->mFrontWallType) << 8 | (wc & 0xFF);
    if (key != s_lastWall) {
      // the ledge's top: ground 60 ahead, from 400 above
      dBgS_ObjGndChk gc;
      cXyz top(g_body->current.pos.x + 60.0f * cM_ssin(g_body->shape_angle.y),
               g_body->current.pos.y + 400.0f,
               g_body->current.pos.z + 60.0f * cM_scos(g_body->shape_angle.y));
      gc.SetPos(&top);
      const f32 gy = ::dComIfG_Bgsp().GroundCross(&gc);
      ::zm::dev(
          "wall: type {} code {} ledge top {:.0f} above him proc {} item {}",
          int(g_body->mFrontWallType), wc, gy - g_body->current.pos.y,
          int(g_body->mCurProc), int(g_body->mEquipItem));
      s_lastWall = key;
    }
  }
  if (g_body->mEquipItem == ww::dItemNo_HOOKSHOT_e &&
      ww::dComIfGp_checkPlayerStatus0(0, ww::daPyStts0_HOOKSHOT_AIM_e)) {
    // dev: what his hookshot sight's line hits (lock = it would stick there)
    static int s_lastKey = -1;
    ::dBgS& bg = ::dComIfG_Bgsp();
    const fopAc_ac_c* hit_ac = bg.GetActorPointer(g_body->mRopeLinChk);
    const int hs = bg.ChkPolyHSStick(g_body->mRopeLinChk) ? 1 : 0;
    dBgW_Base* bgw = bg.GetBgWBasePointer(g_body->mRopeLinChk);
    const int pp = (bgw && bgw->ChkPushPullOk()) ? 1 : 0;
    const int lock = g_body->mSightPacket.getLockFlg() ? 1 : 0;
    const int key =
        (hit_ac ? int(fopAcM_GetName(const_cast<fopAc_ac_c*>(hit_ac))) : 0xFFFF)
            << 4 |
        hs << 2 | pp << 1 | lock;
    if (key != s_lastKey) {
      ::zm::dev(
          "hook sight: hit actor {} hsStick {} pushPull {} lock {}",
          hit_ac ? int(fopAcM_GetName(const_cast<fopAc_ac_c*>(hit_ac))) : -1,
          hs, pp, lock);
      s_lastKey = key;
    }
  }
  static int s_lastProc = -1;
  if (int(g_body->mCurProc) != s_lastProc) {
    // dev: which moves he goes through (slopes / ledges)
    // (pos + facing in degrees: a ZM_DEV_POS lab spot is read off where he
    // stops)
    ::zm::dev(
        "WW Link proc {} -> {} at y {:.1f} wall type {} speedF {:.1f} pos {:.0f},{:.0f},{:.0f},{:.0f}",
        s_lastProc, int(g_body->mCurProc), g_body->current.pos.y,
        int(g_body->mFrontWallType), g_body->speedF, g_body->current.pos.x,
        g_body->current.pos.y, g_body->current.pos.z,
        f32(u16(g_body->shape_angle.y)) / 182.044f);
    s_lastProc = int(g_body->mCurProc);
  }
  static int s_lastCut = 0;
  if (int(g_body->m34C4) != s_lastCut) {
    // dev: sword combo count (WW adds 2 when hit 2 or 3 connects) and which AT
    // collider hit
    ::zm::dev("WW Link cut count {} -> {} proc {} at hit {}{}{}", s_lastCut,
              int(g_body->m34C4), int(g_body->mCurProc),
              int(g_body->mAtCps[0].ChkAtHit() != 0),
              int(g_body->mAtCps[1].ChkAtHit() != 0),
              int(g_body->mAtCps[2].ChkAtHit() != 0));
    s_lastCut = int(g_body->m34C4);
  }
  guard_anim_rates();
  ww_switch_hang_check(g_body);  // TP's jump-grab hang switches
  copy_pose(alink, g_body);
  // on a magnet TP keeps his local facing apart (field_0x3118) and gives TP's
  // code - its camera (magneCamera, MagneRoof / MagneWall styles) - his facing
  // as seen in the world (end of its execute: getMagneBootsLocalAngleY),
  // flipped on a ceiling (user: the camera went wrong when he flipped)
  if (ww::zm_magne_on()) {
    alink->field_0x3118 = g_body->shape_angle.y;
    alink->shape_angle.y =
        alink->getMagneBootsLocalAngleY(g_body->shape_angle.y, 0);
  }
  // on TP's monkey bars: TP's Link where TP keeps it
  ww::zm_monkey_bars_tp_pos(alink, g_body);
  // TP's actors read TP Link's Clawshot state
  ww_hookshot_to_tp(alink, g_body);
  // TP's actors read the swing from TP Link's cut type (daPy_py_c::getCutType:
  // signs split along it, enemies pick their hit reaction); only TP's own sword
  // code sets it (sheets/cut_types.json)
  alink->mCutType = ::daPy_py_c::CUT_TYPE_NONE;
  for (const auto* row : ::zm::sheets::kCut_typesAll) {
    if (int(g_body->mCurProc) == row->ww_proc_enum) {
      alink->mCutType = u8(row->tp_cut_type_enum);
      break;
    }
  }
  // a parry's TP cut type per enemy (ww_parry.inc)
  ww::zm_parry_cut_type(alink, g_body);
  // TP's swing count (ww_swordskill.inc)
  alink->mComboCutCount = ww::zm_tp_cut_count(g_body, alink->mCutType);
  foot_dust(alink);
  alink->attention_info.position = g_body->attention_info.position;
  if (ww::zm_magne_on()) {
    // his attention point (the camera's centre) along his up on the surface (TP
    // setAttentionPos: concatMagneBootMtx), not 92.5 world-up - inside the
    // ceiling
    const cXyz rel = g_body->attention_info.position - g_body->current.pos;
    alink->attention_info.position =
        g_body->current.pos + alink->mMagneBootsTopVec * rel.y;
  }
  // sunk in TP's sand (ww_sand.inc): TP's camera centres on this point and
  // keeps chasing it down once the sand swallows him; TP Link's never goes
  // lower than 30 over his feet (setAttentionPos: base + 150, the base sunk at
  // most 120). His (92.5 over his model's base) went ~12 lower, the swallow
  // camera's centre then crossed the sand surface and its eye was pulled down
  // into the sand (black). TP's floor for it.
  if (ww::zm_sand_sink() < -15.0f) {
    alink->attention_info.position.y = std::max(
        alink->attention_info.position.y, g_body->current.pos.y + 30.0f);
  }
  alink->eyePos = g_body->eyePos;
  // TP's events start only when both sides allow them
  // (dEvt_control_c::commonCheck): TP Link's own condition, which TP's execute
  // sets each frame (d_a_alink.cpp: on walkable ground and not flying - doors,
  // chests' item get, talk; swimming - talk), from his WW state (doors, chests,
  // NPCs, signs) (TP: not in MODE_PLAYER_FLY - climbing, hanging, ladders and
  // ropes are "flying" to TP; a talk started as he topped out of a climb ran
  // before Jaggle stood up and never went on)
  if (!g_body->checkModeFlg(ww::daPy_lk_c::ModeFlg_MIDAIR) &&
      g_body->mAcch.ChkGroundHit() &&
      !g_body->checkModeFlg(
          ww::daPy_lk_c::ModeFlg_SWIM | ww::daPy_lk_c::ModeFlg_HANG |
          ww::daPy_lk_c::ModeFlg_CLIMB | ww::daPy_lk_c::ModeFlg_LADDER |
          ww::daPy_lk_c::ModeFlg_ROPE)) {
    cM3dGPla tri;
    if (dComIfG_Bgsp().GetTriPla(g_body->mAcch.m_gnd, &tri) &&
        cBgW_CheckBGround(tri.mNormal.y)) {
      alink->eventInfo.onCondition(dEvtCnd_40_e | dEvtCnd_10_e |
                                   dEvtCnd_CANGETITEM_e | dEvtCnd_CANDOOR_e |
                                   dEvtCnd_CANTALK_e);
    }
  } else if (g_body->checkModeFlg(ww::daPy_lk_c::ModeFlg_SWIM)) {
    alink->eventInfo.onCondition(dEvtCnd_CANTALK_e);
  }
  ww::zm_midna_tick(alink);  // TP's Midna call delay (ww_midnacall.inc)
  // TP's climb top-out (d_a_alink_hang.inc: checkClimbGround ->
  // RFLG0_CLIMB_END_HANG + procHangClimbInit, in MODE_CLIMB): actors read it on
  // TP Link that frame (Jaggle on Ordon's hill stands up for his NEED_YOUR_HELP
  // talk - without it he stayed crouched and the event never went on). His WW
  // wall climb topping out into his hang climb is the same moment; a reset
  // flag, so ours to clear the next frame.
  {
    static int s_prevProc = -1;
    static bool s_climbEnd = false;
    if (s_climbEnd) {
      alink->offResetFlg0(daPy_py_c::RFLG0_CLIMB_END_HANG);
      alink->offModeFlg(daAlink_c::MODE_CLIMB);
      s_climbEnd = false;
    }
    const int proc = int(g_body->mCurProc);
    if (proc == ww::daPy_lk_c::daPyProc_HANG_CLIMB_e &&
        (s_prevProc == ww::daPy_lk_c::daPyProc_CLIMB_MOVE_UP_DOWN_e ||
         s_prevProc == ww::daPy_lk_c::daPyProc_CLIMB_UP_START_e)) {
      alink->onResetFlg0(daPy_py_c::RFLG0_CLIMB_END_HANG);
      alink->onModeFlg(daAlink_c::MODE_CLIMB);
      s_climbEnd = true;
      ::zm::dev(
          "climb top-out: TP climb end hang mirrored at ({:.0f}, {:.0f}, {:.0f})",
          g_body->current.pos.x, g_body->current.pos.y, g_body->current.pos.z);
    }
    s_prevProc = proc;
  }
  // Room / scene exits (user: he couldn't go from room to room): TP's exit
  // areas (daScex_c) only tell TP Link (onSceneChangeArea: mExitID), and exit
  // floors carry an exit id; TP's execute then runs checkSceneChange with its
  // ground and clears the area exit. His ground and speed go to TP Link for
  // TP's own checkSceneChange (its exit walk then plays through the event
  // handoff).
  {
    const bool gnd = g_body->mAcch.ChkGroundHit();
    alink->mLinkAcch.m_gnd.SetPolyInfo(g_body->mAcch.m_gnd);
    if (gnd) {
      alink->mLinkAcch.SetGroundHit();
    } else {
      alink->mLinkAcch.ClrGroundHit();
    }
    alink->mGroundCode =
        gnd ? dComIfG_Bgsp().GetGroundCode(g_body->mAcch.m_gnd) : -1;
    alink->mNormalSpeed = g_body->mNormalSpeed;
    if (!alink->checkRestartRoom() && !alink->checkDeadHP()) {
      const int exit_id =
          gnd ? dComIfG_Bgsp().GetExitId(g_body->mAcch.m_gnd) : 0x3F;
      // (jump / fall exits, mExitID | 0x8000, go while TP Link's mode is
      // midair: TP mode 2)
      const bool air = g_body->checkModeFlg(ww::daPy_lk_c::ModeFlg_MIDAIR) &&
                       !alink->checkModeFlg(2);
      if (air) {
        alink->onModeFlg(2);
      }
      if ((exit_id != 0x3F || alink->mExitID != 0x3F) &&
          alink->checkSceneChange(exit_id)) {
        ::zm::dev("scene change: exit {:#x} (area {:#x}) from room {}", exit_id,
                  int(alink->mExitID), int(fopAcM_GetRoomNo(alink)));
      }
      if (air) {
        alink->offModeFlg(2);
      }
    }
    alink->mExitID = 0x3F;
    alink->mpScnChg = nullptr;
  }
  // TP's body-part positions (daAlink_c::setBodyPartPos, in TP's execute, which
  // doesn't run for him): its camera aims around the subject eye and frames his
  // head; stale, they stayed where TP Link was.
  *alink->getSubjectEyePos() = ww_aim_camera_eye(g_body);
  alink->field_0x34e0 = g_body->eyePos;  // head center
  alink->mHeadTopPos = g_body->mHeadTopPos;
  // his Iron Boots as TP's (user): TP's heavy switches, Goron sumo, pushers and
  // wind read TP Link's boots flag (daPy_py_c::checkEquipHeavyBoots /
  // getHeavyStateAndBoots)
  if (g_body->checkEquipHeavyBoots()) {
    alink->onNoResetFlg0(::daPy_py_c::FLG0_EQUIP_HVY_BOOTS);
  } else {
    alink->offNoResetFlg0(::daPy_py_c::FLG0_EQUIP_HVY_BOOTS);
  }
  alink->mLeftHandPos = g_body->mLeftHandPos;
  alink->mRightHandPos = g_body->mRightHandPos;
  // TP's item-aim camera follows Link's aim angles
  // (daAlink_c::getCameraAngleX/Y)
  alink->field_0x310a = g_body->mBodyAngle.x;
  alink->field_0x310c = g_body->shape_angle.y;
  // (his telescope view: TP's Hawkeye pitch, tp_telescope.cpp)
  telescope_cam_x(&alink->field_0x310a);
  // (critic r2) whatever ended his telescope view (B / A / X, a hit, an
  // event...): he holds nothing after it (no "Put away")
  {
    static int s_lastProc = -1;
    if (s_lastProc == ww::daPy_lk_c::daPyProc_SCOPE_e &&
        g_body->mCurProc != ww::daPy_lk_c::daPyProc_SCOPE_e &&
        g_body->mEquipItem == ww::dItemNo_TELESCOPE_e) {
      g_body->deleteEquipItem(FALSE);
      ::zm::dev("telescope: put away after the view (proc {})",
                int(g_body->mCurProc));
    }
    s_lastProc = g_body->mCurProc;
  }
  ww::zm_board_handoff(alink);  // his hop onto TP's ice leaf (ww_board.inc)
  ww::zm_horse_handoff(alink);  // TP's mount start kept (ww_horse.inc)
  const char* why = nullptr;
  if (ww_take_handoff_request(&why)) {
    mods::log::info("WW Link hands over to TP: {}", why ? why : "");
    ::zm::dev(
        "WW Link hands over to TP: {} (proc {} ground code {} water y {:.0f} pos y {:.0f})",
        why ? why : "", int(g_body->mCurProc), int(g_body->m3580),
        g_body->mWaterY, g_body->current.pos.y);
    return false;
  }
  return true;
}

// TP's event ran Link this frame (hooks.cpp): WW Link is drawn in TP Link's
// place, following him with his own animations (ww_puppet.inc). False: no body
// yet.
bool ww_body_puppet(daAlink_c* alink) {
  // (lab ZM_DEV_TPLINK=1, TP's own Link for references: TP Link drawn in events
  // too)
  static const bool s_tpLab = [] {
    const char* v = std::getenv("ZM_DEV_TPLINK");
    return v && *v == '1';
  }();
  if (s_tpLab) {
    return false;
  }
  // (a new scene's arrival event comes before he runs there: the old scene's
  // body - its collision gone with that scene - is replaced first, as
  // ww_body_create does once he runs)
  if (!ww_body_create(alink)) {
    return false;
  }
  static cXyz s_last = alink->current.pos;
  const f32 moved = std::sqrt(SQUARE(alink->current.pos.x - s_last.x) +
                              SQUARE(alink->current.pos.z - s_last.z));
  s_last = alink->current.pos;
  static int s_deadEntryProc = -1;
  if (ww::zm_dead_swim_entry(alink)) {
    if (int(alink->mProcID) != s_deadEntryProc) {
      s_deadEntryProc = int(alink->mProcID);
      ::zm::dev(
          "dead: hold WW swim pose across TP entry proc {:#x} (y {:.1f} < water {:.1f})",
          s_deadEntryProc, alink->current.pos.y, alink->mWaterY);
    }
    return true;
  }
  s_deadEntryProc = -1;
  ww::zm_cannon_event_trace(alink);  // dev (ww_cannon.inc)
  ww::zm_hook_bg_carry_frame(g_body, true);
  ww::zm_hook_actor_frame(g_body, true);
  // thrown out of TP's Goron catch: his own knock-back (ww_goroncatch.inc)
  ww::zm_goroncatch_after(alink);
  // (a warp is no walk)
  ww::zm_puppet_frame(g_body, alink, moved > 100.0f ? 0.0f : moved);
  ww::zm_whistle_trace(g_body);  // (ww_whistle.inc)
  if (ww::zm_whistle_puppet_on()) {
    // TP's whistle / hawk cameras (event camera 12, the hawk aim) frame TP
    // Link's head, eyes and attention point, set by TP's execute for TP Link's
    // height: his (shorter) instead, as he plays
    alink->attention_info.position = g_body->attention_info.position;
    alink->eyePos = g_body->eyePos;
    alink->field_0x34e0 = g_body->eyePos;
    alink->mHeadTopPos = g_body->mHeadTopPos;
    *alink->getSubjectEyePos() = ww_aim_camera_eye(g_body);
  }
  ww::ww_face_frame(g_body);
  return true;
}

// TP's code ran Link this frame: the body follows so WW Link resumes from
// there.
void ww_body_follow(daAlink_c* alink) {
  if (!g_body) {
    return;
  }
  if (ww::zm_dead_swim_entry(alink)) {
    return;
  }
  // what he held is let go (TP's grab doesn't know it)
  ww::zm_grab_release(g_body);
  copy_pose(g_body, alink);
}

// TP's daAlink_c::setForceGrab while he is active (ww/tp_grab.cpp): he catches
// it (ww_grab.inc)
bool ww_force_grab(fopAc_ac_c* actor, int ignore_event, int from_hookshot) {
  return g_body != nullptr &&
         ww::zm_force_grab(g_body, actor, ignore_event, from_hookshot);
}

// His boomerang's hit spark (its capsule's WW hit mark: dCcG_AtHitMark_Unk1 ->
// ID_AK_JN_OK) for a hit the gale's wind delivered (ww/tp_boomerang.cpp: the
// capsule's own hit comes during the enemy's immunity after the wind's, so it
// shows none): at the enemy's eye, facing away from the boomerang
void ww_boomerang_hit_mark(fopAc_ac_c* enemy, const cXyz& from) {
  if (!enemy) {
    return;
  }
  cXyz pos = enemy->eyePos;
  cXyz vec = pos - from;
  if (cM3d_IsZero(VECMag(&vec))) {
    vec.set(0.0f, -1.0f, 0.0f);
  }
  VECNormalize(&vec, &vec);
  csXyz angle;
  cM3d_CalcVecZAngle(vec, &angle);
  ww::dComIfGp_particle_set(ww::dPa_name::ID_AK_JN_OK, &pos, &angle);
}

// His state for Wind Waker's lock-on camera (ww_lockon_camera.cpp): not while
// he aims an item (WW's subject cameras: boomerang/hookshot aim, first-person
// bow) or an event runs
struct WwLockonPlayer {
  cXyz attn_pos;
  s16 yaw = 0;
  bool on_ground = true;
  bool wall_hide = false;
  bool charging = false;
  bool parry = false;  // (same layout as ww_lockon_camera.cpp's)
  cXyz head, feet;
};
bool ww_lockon_player(WwLockonPlayer* out) {
  ww::daPy_lk_c* b = g_body;
  if (!b || !ww_link_active() || ::dComIfGp_event_runCheck() ||
      ww_bow_camera_active()) {
    return false;
  }
  if (ww::dComIfGp_checkPlayerStatus0(
          0, ww::daPyStts0_BOOMERANG_AIM_e | ww::daPyStts0_HOOKSHOT_AIM_e)) {
    return false;
  }
  // on the Grappling Hook's rope (swing, hang, climb: status0 UNK800000) WW's
  // camera keeps its rope modes (0xC / 0x12), which tww d_camera.cpp nextMode
  // picks before any lock-on: L doesn't turn it into the lock-on camera (with L
  // held from the aim into the swing, the lock-on view chased him 600+ away and
  // circled round). (TP's attention ignores L under that status too:
  // dAttention_c::checkButton mask 0x36a02311.)
  //
  // dev: the old behaviour, for A/B
  static const bool s_ropeLockcam =
      std::getenv("ZM_DEV_ROPELOCKCAM") != nullptr;
  if (!s_ropeLockcam &&
      ww::dComIfGp_checkPlayerStatus0(0, ww::daPyStts0_UNK800000_e)) {
    return false;
  }
  if (b->checkPlayerNoDraw()) {
    return false;  // first person
  }
  out->attn_pos = b->attention_info.position;
  out->yaw = b->shape_angle.y;
  out->on_ground = b->mAcch.ChkGroundHit();
  out->wall_hide = ww::dComIfGp_checkPlayerStatus0(
                       0, ww::daPyStts0_UNK1_e | ww::daPyStts0_UNK20_e |
                              ww::daPyStts0_UNK40_e) != 0;
  out->charging =
      ww::dComIfGp_checkPlayerStatus1(0, ww::daPyStts1_UNK20000_e) != 0;
  // (ww_parry.inc)
  out->parry = ww::dComIfGp_checkPlayerStatus0(
                   0, ww::daPyStts0_UNK400_e | ww::daPyStts0_UNK4_e |
                          ww::daPyStts0_UNK2_e) != 0;
  out->head = b->mHeadTopPos;
  out->feet = b->current.pos;
  return true;
}

// His bombs' WW look on TP's bomb actor (ww/tp_bomb.cpp hooks -> ww_bomb.inc)
bool ww_bomb_is_his(fopAc_ac_c* bomb) { return ww::zm_bomb_is_his(bomb); }
bool ww_bomb_is_his_ptr(const void* p) { return ww::zm_bomb_is_his_ptr(p); }
void ww_bomb_draw(fopAc_ac_c* bomb, MtxP tp_base_mtx, int frames_left) {
  ww::zm_bomb_draw(bomb, tp_base_mtx, frames_left);
}
void ww_bomb_fuse(fopAc_ac_c* bomb) { ww::zm_bomb_fuse(bomb); }
void ww_bomb_explode(fopAc_ac_c* bomb) { ww::zm_bomb_explode(bomb); }
void ww_bomb_forget(fopAc_ac_c* bomb) { ww::zm_bomb_forget(bomb); }

// Returns his cl model, or null with no body.
J3DModel* ww_body_model() { return g_body ? g_body->mpCLModel : nullptr; }

// His item actors' HD models (converted from Wind Waker HD) need HD Link's toon
// lighting, as his body.
void ww_draw_hd_item(J3DModel* model) {
  daAlink_c* link = (daAlink_c*)ww_tp_actor(g_body);
  if (!link) {
    return;
  }
  // then drawn as his body's models are (entry only, as WW's entryDL)
  model->calc();
  g_hdLink.draw_model(link, model, false);
}
// (his magic arrows' WW effect models: their brk / btk set)
void ww_draw_hd_effect(J3DModel* model) {
  daAlink_c* link = (daAlink_c*)ww_tp_actor(g_body);
  if (!link) {
    return;
  }
  model->calc();
  g_hdLink.draw_model(link, model, false, false);
}
// A point within dist of the camera's eye (his first-person view: an effect
// there would fill it)
bool ww_near_eye(const cXyz& p, f32 dist) {
  view_class* v = ::dComIfGd_getView();
  return v != nullptr && (v->lookat.eye - p).abs2() < dist * dist;
}
// One ice arrow crystal shard (gicer00, +-11 at scale 6.3-10.8): toon lit as WW
// lights it, not while the camera is in or within 260 of it (a hit in front of
// his first-person view filled the view with shards: arrows critic r1 / r2)
void ww_draw_ice_shard(J3DModel* model) {
  if (view_class* v = ::dComIfGd_getView()) {
    MtxP m = model->getBaseTRMtx();
    const cXyz c(m[0][3], m[1][3], m[2][3]);
    // (a margin: shards right before the eye fill the view)
    const f32 r = 13.0f * model->getBaseScale()->x + 260.0f;
    if ((v->lookat.eye - c).abs2() < r * r) {
      return;
    }
  }
  ww_draw_hd_item(model);
}
// A magic arrow's aura (garwfi00 fire / garwfi01 ice / garwg00 light, type
// 1-3): a cone round the arrow, its tip at the model's origin, r ~42, 74-85
// back along -Z; outer shells (shapes 1, 3) and inner ones (0, 2). Drawn from
// both sides, not at all while the camera is inside it (his first-person bow
// view sits in it: WW's brk then fades its inside shells to ~0.1 and culls the
// outside ones from within, lighteff brk_play). Fire / ice: the outer flame
// shells only - their inner ones are HD's indirect-warped flame (zel_aFcolor00
// through zel_indwp_ia8_01, not rebuilt here), which unwarped ended in a
// straight bright cut across his face (arrows critic r1). Dev
// ZM_DEV_AURAHIDE=mask: shapes off.
void ww_draw_arrow_aura(J3DModel* model, int type) {
  if (view_class* v = ::dComIfGd_getView()) {
    Mtx inv;
    if (PSMTXInverse(model->getBaseTRMtx(), inv)) {
      cXyz e;
      PSMTXMultVec(inv, &v->lookat.eye, &e);
      const cXyz& sc = *model->getBaseScale();
      if (sc.x > 0.0f && sc.y > 0.0f && sc.z > 0.0f) {
        e.x /= sc.x;
        e.y /= sc.y;
        e.z /= sc.z;
        // (with a margin: his first-person eye behind the arrow)
        if (e.z > -170.0f && e.z < 20.0f &&
            e.x * e.x + e.y * e.y < 75.0f * 75.0f) {
          return;
        }
      }
    }
  }
  static const char* s_dev = std::getenv("ZM_DEV_AURAHIDE");
  const int hide = s_dev != nullptr           ? std::atoi(s_dev)
                   : (type == 1 || type == 2) ? 0x5
                                              : 0;
  J3DModelData* md = model->getModelData();
  for (u16 i = 0; i < md->getShapeNum(); ++i) {
    if (hide & (1 << i)) {
      md->getShapeNodePointer(i)->hide();
    } else {
      md->getShapeNodePointer(i)->show();
    }
  }
  ww_draw_hd_effect(model);
}

// WW doesn't draw him in first person (checkPlayerNoDraw: the camera reached
// his eyes). (also through his telescope view: TP's Hawkeye cuts him out from
// its first frame until its camera has left his head)
bool ww_body_hidden() {
  return g_body && (g_body->checkPlayerNoDraw() || telescope_hides_link());
}
// his Skull Hammer smash is winding up (lab: ww/tp_hammer.cpp)
bool ww_body_hammer_ready() {
  return g_body &&
         g_body->mCurProc == ww::daPy_lk_c::daPyProc_HAMMER_FRONT_SWING_READY_e;
}

// TP's item joints while he holds TP's rod (ww/tp_fishing.cpp)
bool ww_rod_item_mtx(bool right, Mtx out) {
  return g_body && ww::zm_rod_item_mtx(g_body, right, out);
}
// TP's hawk on his left hand while he stands in for TP's hawk procs
// (ww/tp_fishing.cpp, ww_whistle.inc)
bool ww_hawk_hand_mtx(Mtx out) {
  return g_body && ww::zm_whistle_hawk_mtx(g_body, out);
}

cXyz ww_hook_mouth(ww::daPy_lk_c* b, int hand_jnt);  // below

// His own events (bottle use, ww_bottle.inc): his to run, not handed to TP Link
// (hooks.cpp)
//
// (his bottles, a throw getting up, his hookshot fly into the Sky Cannon:
// ww_cannon.inc; his Clawshot hang: ww_hookactor.inc; his shock: ww_elec.inc)
bool ww_body_own_event() {
  return g_body &&
         (ww::zm_own_event(g_body) || ww::zm_throw_own_event(g_body) ||
          ww::zm_cannon_hook_fly(g_body) ||
          ww::zm_hook_hang_own_event(g_body) || ww::zm_elec_own_event(g_body));
}
bool ww_body_out_of_air() { return g_body && ww::zm_out_of_air(); }
// TP's shock (ww_elec.inc): his death waits for its end; it is let go however
// it was cut short
bool ww_body_shock_holds_death() {
  return g_body && ww::zm_elec_holds_death(g_body);
}
void ww_body_shock_watch(daAlink_c* link, bool ww_ran) {
  ww::zm_elec_watch(link, g_body, ww_ran);
}

// TP's Lantern (ww_lantern.inc keeps its TP state on TP Link): drawn as TP
// Link's draw does (modelDraw: TP's lighting from his tevStr, which his body's
// draw just set; mirror entry), first person too (TP: no-draw flag =
// material/diff only)
void ww_lantern_draw(daAlink_c* link) {
  // TP's reed (ww_whistle.inc)
  if (g_body && ww::zm_whistle_reed_shown()) {
    link->modelDraw(link->mHeldItemModel, 0);
  }
  // TP's Ball and Chain (ww_ironball.inc): its ball and chain as TP Link's draw
  // does
  if (g_body && ww::zm_ironball_out() && link->mHeldItemModel != nullptr) {
    link->modelDraw(link->mHeldItemModel, 0);
    if (link->mpHookChain != nullptr) {
      dComIfGd_getOpaListDark()->entryImm(link->mpHookChain, 0);
    }
  }
  // TP's larva / worm in his bottle (TP's draw too)
  if (g_body) {
    ww::zm_bottle_insect_draw(g_body);
  }
  if (link->mpKanteraModel == nullptr ||
      !link->checkNoResetFlg2(::daPy_py_c::FLG2_UNK_1)) {
    return;
  }
  const int no_draw = (g_body && g_body->checkPlayerNoDraw()) ? 1 : 0;
  link->modelDraw(link->mpKanteraModel, no_draw);
  link->preKandelaarDraw();
  link->modelDraw(link->mpKanteraGlowModel, no_draw);
}

// WW draw()'s translucent extras after the models: the sword swing blur
// (swoosh arc).
// Also his item actors, the held claw's chain, his aiming dot and his
// particles.
void ww_body_draw_effects() {
  ww::zm_actors_draw();  // his hookshot (no TP process draws it)
  ww::daPy_lk_c* b = g_body;
  if (!b) {
    return;
  }
  // the Double Clawshot's held claw: its chain from the holding hand's barrel
  cXyz hook;
  if (b->mpCLModel && ww::zm_hang_held_hook(b, &hook)) {
    ww::zm_held_chain_entry(
        ww_hook_mouth(b, ww::g_zmHookRight ? ww::CL_JNT_CL_LHANDA_e
                                           : ww::CL_JNT_CL_RHANDA_e),
        hook);
  }
  // dev: render-state checks
  static const bool s_noSight = std::getenv("ZM_DEV_NOSIGHT") != nullptr;
  // his aiming dot (WW's draw())
  if (b->mSightPacket.getDrawFlg() && !s_noSight) {
    b->mSightPacket.setSight();
  }
  if (b->mSwBlur.field_0x014 > 0) {
    ::dComIfGd_entryZSortXluList(&b->mSwBlur, b->mSwBlur.field_0x304[0]);
  }
  ww_particles_queue(b->current.pos);
}

// TP's actors ask TP Link about his Clawshot (d_a_alink_hook.inc):
// getHookshotTopPos (the tip, which a pulled actor follows),
// checkHookshotReturnMode / ShootReturnMode (from mItemMode). Only TP's own
// Clawshot code sets those, so they're mirrored from his hookshot each frame (a
// Chu's core hooked by it let go at once: d_a_e_sm.cpp E_SM_C_Hook, user). WW
// hookshot mode -> TP mItemMode: wait -> none/ready, shot -> shoot (3), return
// -> return (6), pull (Link pulled to the target) -> fly (4).
void ww_hookshot_to_tp(daAlink_c* alink, ww::daPy_lk_c* b) {
  auto* hs = b->mEquipItem == ww::dItemNo_HOOKSHOT_e
                 ? (ww::daHookshot_c*)b->mActorKeepEquip.getActor()
                 : nullptr;
  if (!hs) {
    if (alink->mEquipItem == ::dItemNo_HOOKSHOT_e) {
      alink->mEquipItem = ::dItemNo_NONE_e;
      alink->mItemMode = 0;
    }
    return;
  }
  // a TP item still out (its actor) goes first
  ww::zm_tp_item_clear(alink, ::dItemNo_HOOKSHOT_e);
  alink->mEquipItem = ::dItemNo_HOOKSHOT_e;
  // Mode_Wait, Mode_Shot, Mode_Return, Mode_Pull
  static const s16 kMode[4] = {1, 3, 6, 4};
  const u32 m = fopAcM_GetParam(hs);
  alink->mItemMode = m < 4 ? kMode[m] : 0;
  // (TP: flying to a hang actor)
  if (m == 3 && ww::zm_hook_actor_flying()) {
    alink->mItemMode = 5;
  }
  alink->mHookshotTopPos = hs->current.pos;
}

// TP's jump-grab hang switches (Obj_SwHang types 0-2): grabbed when his hands
// come near the bar in mid-air (TP: his body's collision touching it,
// d_a_alink.cpp -> procRoofSwitchHangInit; WW's collision groups differ),
// within TP Link's reach (ww_hookhang.inc zm_switch_hang_near); and the bars
// take his hookshot while he plays (zm_switch_hang_hookable).
void ww_switch_hang_check(ww::daPy_lk_c* b) {
  ::fopAcM_Search(ww::zm_switch_hang_hookable, nullptr);
  // just let go of one: not until he lands
  if (ww::zm_switch_hang_let_go(b->mAcch.ChkGroundHit())) {
    return;
  }
  if (!b->checkModeFlg(ww::daPy_lk_c::ModeFlg_MIDAIR) ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_SWITCH_HANG_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_HOOKSHOT_FLY_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_HOOKSHOT_WALL_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_ZM_HOOKSHOT_ROOF_e) {
    return;
  }
  if (fopAc_ac_c* sw =
          ww::zm_switch_hang_near(b->current.pos, b->old.pos, 70.0f)) {
    b->procZmSwitchHang_init(sw);
  }
}

// The Double Clawshot's held claw (hanging): its tip matrix at the hook, along
// the chain from `from` as tww turns a stuck hookshot's (zm_roof_chain_hold:
// shape angles along the chain, YrotM -0x4000)
void ww_held_tip_mtx(const cXyz& from, const cXyz& hook, Mtx out) {
  const cXyz d = hook - from;
  mDoMtx_stack_c::transS(hook);
  mDoMtx_stack_c::ZXYrotM(cM_atan2s(-d.y, d.absXZ()), cM_atan2s(d.x, d.z), 0);
  mDoMtx_stack_c::YrotM(-0x4000);
  MTXCopy(mDoMtx_stack_c::get(), out);
}

// a hookshot's barrel mouth in a hand (WW's hookshot_root: 22 along the hand's
// x)
cXyz ww_hook_mouth(ww::daPy_lk_c* b, int hand_jnt) {
  static const Vec root = {22.0f, 0.0f, 0.0f};
  cXyz rp;
  cMtx_multVec(b->mpCLModel->getAnmMtx(hand_jnt), &root, &rp);
  return rp;
}

// WW's draw places the hookshot's tip joint at the hookshot actor (tww
// d_a_player_main.cpp draw: setAnmMtx(HOOKSHOT_JNT_HSHOTTIP_e, getMtxTop()));
// his draw lists skipped it, so the tip stayed in its bind pose, turned back
// into the barrel (spikes facing the camera in first person, user)
void ww_hookshot_tip(ww::daPy_lk_c* b) {
  if (b->mEquipItem != ww::dItemNo_HOOKSHOT_e || !b->mpEquipItemModel) {
    return;
  }
  cXyz hook;
  // the left one holds the hang
  if (ww::g_zmHookRight && ww::zm_hang_held_hook(b, &hook)) {
    static Mtx s_held;
    ww_held_tip_mtx(ww_hook_mouth(b, ww::CL_JNT_CL_LHANDA_e), hook, s_held);
    b->mpEquipItemModel->setAnmMtx(ww::HOOKSHOT_JNT_HSHOTTIP_e, s_held);
    return;
  }
  // the Double Clawshot fires from the right: the left one's tip stays home
  if (ww::g_zmHookRight) {
    static Mtx s_tip;
    MtxP lh = b->mpCLModel->getAnmMtx(ww::CL_JNT_CL_LHANDA_e);
    static const Vec root = {22.0f, 0.0f, 0.0f};
    cXyz rp;
    cMtx_multVec(lh, &root, &rp);
    MTXCopy(lh, s_tip);
    s_tip[0][3] = rp.x;
    s_tip[1][3] = rp.y;
    s_tip[2][3] = rp.z;
    b->mpEquipItemModel->setAnmMtx(ww::HOOKSHOT_JNT_HSHOTTIP_e, s_tip);
    return;
  }
  if (auto* hs = (ww::daHookshot_c*)b->mActorKeepEquip.getActor()) {
    b->mpEquipItemModel->setAnmMtx(ww::HOOKSHOT_JNT_HSHOTTIP_e,
                                   hs->getMtxTop());
  }
}

// TP's Double Clawshot (user: two WW hookshots): WW's hookshot stays in his
// left hand (WW holds it there: mHookshotRootPos from cl_LhandA), a second WW
// hookshot model rides his right hand. The right hand joint mirrors the left,
// so the model is turned onto it (ZM_DEV_HOOK2ROT=x,y,z s16 to tune; dev) and
// its claw tip placed at the barrel's mouth as WW places the first one's
// (hookshot_root 22 along the hand's x).
J3DModel* g_hook2 = nullptr;
JKRSolidHeap* g_hook2Heap = nullptr;  // (the heap g_hook2 is made in)

// Returns whether the hookshot in his hand is TP's Double Clawshot (its item
// on the button he readied it from).
bool ww_double_hookshot(ww::daPy_lk_c* b) {
  return b->mEquipItem == ww::dItemNo_HOOKSHOT_e && b->mReadyItemBtn <= 1 &&
         ::dComIfGp_getSelectItem(b->mReadyItemBtn) == ::dItemNo_W_HOOKSHOT_e;
}

// Returns the second hookshot model placed on his right hand for this frame
// (made on first use), or null: no Double Clawshot in his hand, or the model
// could not be made.
J3DModel* ww_hook2_model(ww::daPy_lk_c* b) {
  if (!ww_double_hookshot(b)) {
    return nullptr;
  }
  if (!g_hook2) {
    // its own copy of the model data: a mirror image (scaled -1 on one axis,
    // below) turns its triangles' winding round, so its materials cull the
    // front faces instead (user: mirrored)
    static J3DModelData* s_data = [] {
      u8* bmd = ::zm::ww_res_load("models/hookshot.bmd");
      if (!bmd) {
        return (J3DModelData*)nullptr;
      }
      JKRHeap* old = mDoExt_setCurrentHeap(::zm::ww_res_heap());
      J3DModelData* d = (J3DModelData*)dRes_info_c::loaderBasicBmd('BMDR', bmd);
      mDoExt_setCurrentHeap(old);
      if (d) {
        for (u16 i = 0; i < d->getMaterialNum(); ++i) {
          J3DMaterial* m = d->getMaterialNodePointer(i);
          J3DColorBlock* cb = m->getColorBlock();
          if (cb && cb->getCullMode() == GX_CULL_BACK) {
            cb->setCullMode(GX_CULL_FRONT);
          } else if (cb && cb->getCullMode() == GX_CULL_FRONT) {
            cb->setCullMode(GX_CULL_BACK);
          }
          // the cull mode is baked into the material's display list at load
          // (J3DMaterial:: makeDisplayList_private: J3DGDSetGenMode): rebuilt
          if (m->getSharedDisplayListObj() != nullptr) {
            m->makeSharedDisplayList();
          }
        }
      }
      return d;
    }();
    J3DModelData* data = s_data;
    if (!data) {
      return nullptr;
    }
    g_hook2Heap = mDoExt_createSolidHeapFromGameToCurrent(0x4000, 0x20);
    if (!g_hook2Heap) {
      return nullptr;
    }
    g_hook2 = mDoExt_J3DModel__create(data, 0x80000, 0x37221222);
    mDoExt_restoreCurrentHeap();
    mDoExt_adjustSolidHeap(g_hook2Heap);
    if (!g_hook2) {
      return nullptr;
    }
  }
  static s16 s_rot[3] = {s16(0x8000), 0, 0};
  static const bool s_read = [] {
    if (const char* v = std::getenv("ZM_DEV_HOOK2ROT")) {
      int x = 0, y = 0, z = 0;
      if (std::sscanf(v, "%i,%i,%i", &x, &y, &z) == 3) {
        s_rot[0] = s16(x), s_rot[1] = s16(y), s_rot[2] = s16(z);
      }
    }
    return true;
  }();
  (void)s_read;
  MtxP rh = b->mpCLModel->getAnmMtx(ww::CL_JNT_CL_RHANDA_e);
  mDoMtx_stack_c::copy(rh);
  mDoMtx_stack_c::XYZrotM(s_rot[0], s_rot[1], s_rot[2]);
  // a mirror image of the left one (user): one axis scaled by -1
  // (ZM_DEV_HOOK2MIR=x|y|z; dev)
  static int s_mir = 2;
  static const bool s_readMir = [] {
    if (const char* v = std::getenv("ZM_DEV_HOOK2MIR")) {
      s_mir = v[0] == 'x' ? 0 : v[0] == 'y' ? 1 : v[0] == 'z' ? 2 : -1;
    }
    return true;
  }();
  (void)s_readMir;
  if (s_mir >= 0) {
    mDoMtx_stack_c::scaleM(s_mir == 0 ? -1.0f : 1.0f, s_mir == 1 ? -1.0f : 1.0f,
                           s_mir == 2 ? -1.0f : 1.0f);
  }
  g_hook2->setBaseTRMtx(mDoMtx_stack_c::get());
  Mtx base;
  MTXCopy(mDoMtx_stack_c::get(), base);
  g_hook2->calc();
  // the claw tip: at the barrel's mouth, turned as the barrel - or, firing from
  // the right, where the hookshot is (its matrix as the left one's, turned and
  // mirrored as this model's base)
  static const Vec root = {22.0f, 0.0f, 0.0f};
  Mtx tip;
  auto* hs = (ww::daHookshot_c*)b->mActorKeepEquip.getActor();
  cXyz hook;
  Mtx held;
  // the right one holds the hang
  const bool holds = !ww::g_zmHookRight && ww::zm_hang_held_hook(b, &hook);
  if (holds) {
    ww_held_tip_mtx(ww_hook_mouth(b, ww::CL_JNT_CL_RHANDA_e), hook, held);
  }
  if ((ww::g_zmHookRight && hs) || holds) {
    mDoMtx_stack_c::copy(holds ? held : hs->getMtxTop());
    mDoMtx_stack_c::XYZrotM(s_rot[0], s_rot[1], s_rot[2]);
    if (s_mir >= 0) {
      mDoMtx_stack_c::scaleM(s_mir == 0 ? -1.0f : 1.0f,
                             s_mir == 1 ? -1.0f : 1.0f,
                             s_mir == 2 ? -1.0f : 1.0f);
    }
    MTXCopy(mDoMtx_stack_c::get(), tip);
  } else {
    MTXCopy(base, tip);
    cXyz rp;
    cMtx_multVec(rh, &root, &rp);
    tip[0][3] = rp.x;
    tip[1][3] = rp.y;
    tip[2][3] = rp.z;
  }
  g_hook2->setAnmMtx(ww::HOOKSHOT_JNT_HSHOTTIP_e, tip);
  return g_hook2;
}

// The Hero's Charm's mask (ww/tp_charm.cpp): WW draws 'yamu' (placed on his
// head joint in his execute) after his face and hair and before the
// depth-tested pass of his eyes and brows (tww draw(): checkMaskDraw). Its eye
// rings are open (no lens in the HD mesh), so his eyes show through them as in
// WW. Dev ZM_DEV_MASKFACE = 1 hides his eyes, 2 eyes and brows.
void zm_charm_face(ww::daPy_lk_c* b, bool masked) {
  static J3DModelData* s_data = nullptr;
  static J3DShape* s_hidden[16];
  static int s_n = 0;
  static const int s_mode = [] {
    const char* v = std::getenv("ZM_DEV_MASKFACE");
    return v ? std::atoi(v) : 0;
  }();
  J3DModelData* d = b->mpCLModelData;
  if (d != s_data) {  // (a new body: its shapes are new)
    s_data = d;
    s_n = 0;
  }
  if (!masked || s_mode == 0) {
    for (int i = 0; i < s_n; ++i) {
      s_hidden[i]->show();
    }
    s_n = 0;
    return;
  }
  for (int jnt : {int(ww::CL_JNT_CL_EYE_e), int(ww::CL_JNT_CL_MAYU_e)}) {
    if (jnt == ww::CL_JNT_CL_MAYU_e && s_mode < 2) {
      continue;
    }
    for (J3DMaterial* m = d->getJointNodePointer(u16(jnt))->getMesh();
         m != nullptr && s_n < 16; m = m->getNext()) {
      J3DShape* sh = m->getShape();
      // (hidden: by hd_link.cpp, or by us)
      if (sh == nullptr || sh->checkFlag(J3DShpFlag_Visible)) {
        continue;
      }
      sh->hide();
      s_hidden[s_n++] = sh;
    }
  }
}

// The models WW's daPy_lk_c::draw draws besides cl, with its conditions (the
// eye/brow handling is HdLink's). Call before drawing cl: setDrawHandModel
// hides cl's open hands while the hands model shows the grip WW's code chose.
// Fills `out` (with `update`, `effect` per model) up to `max`; returns the
// count.
int ww_body_draw_list(J3DModel** out, bool* update, bool* effect, int max) {
  ww::daPy_lk_c* b = g_body;
  if (!b) {
    return 0;
  }
  int n = 0;
  // update: WW's updateDLSetLight (recalculate), else entryDLSetLight (draw the
  // matrices WW set, e.g. the hands model's, which setDrawHandModel copies from
  // cl's hand joints)
  // effect: unlit WW effect models (glows, stab flash): TP's lighting setup
  // must not touch them
  auto add = [&](J3DModel* m, bool upd = false, bool fx = false) {
    if (m && n < max) {
      update[n] = upd;
      effect[n] = fx;
      out[n++] = m;
    }
  };
  b->setDrawHandModel();
  ww::ww_face_frame(b);  // eyes, brows, mouth (WW draw()'s face part)
  add(b->mpHandsModel);
  // his hair, no hat (casual clothes: TP's Ordon clothes, ww_clothes.inc)
  if (b->checkNoResetFlg1(ww::daPy_lk_c::daPyFlg1_CASUAL_CLOTHES) &&
      !b->checkCaughtShapeHide()) {
    add(b->mpKatsuraModel);
  }
  // the Hero's Charm worn (ww/tp_charm.cpp)
  const bool masked = heros_charm_mask_shown() && b->mpYamuModel != nullptr;
  zm_charm_face(b, masked);
  // (WW: his eyes and brows show through its open eye rings)
  if (masked) {
    add(b->mpYamuModel);
  }
  add(ww::zm_crod_model(b));  // TP's Dominion Rod as WW's baton (ww_crod.inc)
  ww_hookshot_tip(b);
  // TP's sumo outfit: no sword or shield, as TP draws it (ww_sumo.inc)
  const bool sumo = ww::zm_sumo_outfit();
  if (b->checkMasterSwordEquip() && !b->checkDemoShieldNoDraw() && !sumo) {
    add(b->mpPodmsModel, true);
  }
  if (b->checkSwordEquip() && !b->checkDemoSwordNoDraw(1) && !sumo) {
    add(b->mpEquippedSwordModel);
  }
  if (b->checkShieldEquip() && !b->checkDemoShieldNoDraw() && !sumo) {
    add(b->mpEquippedShieldModel);
  }
  // dev: ZM_DEV_HBOOTSCULL = 0 none, 1 front, 2 back (the boots' material cull,
  // to check their winding)
  static const int s_bootsCull = [] {
    const char* v = std::getenv("ZM_DEV_HBOOTSCULL");
    return v ? std::atoi(v) : -1;
  }();
  if (s_bootsCull >= 0 && b->mpHbootsModels[0]) {
    static bool s_done = false;
    if (!s_done) {
      s_done = true;
      J3DModelData* d = b->mpHbootsModels[0]->getModelData();
      for (u16 i = 0; i < d->getMaterialNum(); ++i) {
        J3DMaterial* m = d->getMaterialNodePointer(i);
        if (m->getColorBlock()) {
          m->getColorBlock()->setCullMode(u8(s_bootsCull == 0 ? GX_CULL_NONE
                                             : s_bootsCull == 1
                                                 ? GX_CULL_FRONT
                                                 : GX_CULL_BACK));
        }
        if (m->getSharedDisplayListObj() != nullptr) {
          m->makeSharedDisplayList();
        }
      }
    }
  }
  // dev: ZM_DEV_HBOOTSMAP = "a,b,c": the right leg's cl joints for the boots'
  // pieces A, B, C (WW setBootsModel: RLEGB, RTOE, RFOOT = 0x26,0x28,0x27; left
  // = right - 5), to check their rig
  static int s_bootsMap[3] = {-1, -1, -1};
  static const bool s_readMap = [] {
    if (const char* v = std::getenv("ZM_DEV_HBOOTSMAP")) {
      std::sscanf(v, "%i,%i,%i", &s_bootsMap[0], &s_bootsMap[1],
                  &s_bootsMap[2]);
    }
    return true;
  }();
  (void)s_readMap;
  if (s_bootsMap[0] >= 0 && b->checkEquipHeavyBoots()) {
    for (int k = 0; k < 3; ++k) {
      b->mpHbootsModels[0]->setAnmMtx(1 + k,
                                      b->mpCLModel->getAnmMtx(s_bootsMap[k]));
      b->mpHbootsModels[1]->setAnmMtx(
          1 + k, b->mpCLModel->getAnmMtx(s_bootsMap[k] - 5));
    }
  }
  // WW's Iron Boots (WW draw: entryDLSetLight both, placed by setBootsModel)
  if (b->checkEquipHeavyBoots()) {
    add(b->mpHbootsModels[0]);
    add(b->mpHbootsModels[1]);
  }
  if (b->mpEquipItemModel && !b->checkDemoSwordNoDraw(0) &&
      (!b->checkBowItem(b->mEquipItem) || !b->checkPlayerGuard())) {
    add(b->mpEquipItemModel);
    // the Double Clawshot's second hookshot
    if (J3DModel* h2 = ww_hook2_model(b)) {
      add(h2);
    }
    // a bottle's liquid / fairy and cap (WW draw)
    if (b->checkBottleItem(b->mEquipItem)) {
      if (b->mpBottleContentsModel) {
        add(b->mpBottleContentsModel, true);
      }
      if (b->mpBottleCapModel && b->m355E != 0) {
        add(b->mpBottleCapModel, true);
      }
    }
    if (b->mpSwordModel1 &&
        (b->checkChanceMode() || b->checkFinalMasterSwordEquip())) {
      add(b->mpSwordModel1, true, true);
    }
  }
  if (b->mCurProc == ww::daPy_lk_c::daPyProc_CUT_F_e ||
      b->mCurProc == ww::daPy_lk_c::daPyProc_BT_VERTICAL_JUMP_CUT_e) {
    add(b->mpSwordTipStabModel, true, true);
  }
  // his magic armour aura and shell (WW draw(): yaura00 on six joints, ymgcs00)
  // - TP's Magic Armor glows with them (ww_magicarmor.inc zm_magic_armor_glow,
  // setAuraEffect)
  if (b->mYaura00rBrk.getBrkAnm() != nullptr) {
    const f32 frame = b->mYaura00rBrk.getBrkAnm()->getFrame();
    if (frame > 0.0f) {
      ww::daPy_aura_c* aura = &b->mMagicArmorAuraEntries[0];
      b->mYaura00rBrk.entry(aura->getModel()->getModelData(), frame);
      if (b->mpYaura00Btk) {
        b->mpYaura00Btk->setFrame(aura->getFrame());
      }
      for (int i = 0; i < ARRAY_SSIZE(b->mMagicArmorAuraEntries); ++i, ++aura) {
        add(aura->getModel(), true, true);
      }
    }
  }
  if (b->mYmgcs00Brk.getBrkAnm() != nullptr && b->mpYmgcs00Model) {
    const f32 frame = b->mYmgcs00Brk.getBrkAnm()->getFrame();
    if (frame > 0.0f) {
      b->mYmgcs00Brk.entry(b->mpYmgcs00Model->getModelData(), frame);
      add(b->mpYmgcs00Model, false, true);
    }
  }
  // the Deku Leaf's gust (WW draw(): yuchw00 while it travels, ybafo00 where it
  // hits a wall; tww d_a_player_main.cpp, their frames set in his execute)
  if (b->mpYuchw00Model && b->fanWindEffectDraw()) {
    add(b->mpYuchw00Model, true, true);
  }
  if (b->mpYbafo00Model && b->fanWindCrashEffectDraw()) {
    add(b->mpYbafo00Model, true, true);
  }
  return n;
}

// In first person with the bow, Wind Waker HD shows his arms (sleeves, hands)
// and the bow: his body is drawn with only its sleeve mesh (HD cl material
// "sleeve"; the hands are their own model). User: break the model for a 1:1
// first-person view. nullptr = not in that view.
const char* ww_body_first_person_material() {
  ww::daPy_lk_c* b = g_body;
  if (!b || !b->checkPlayerNoDraw() ||
      !(b->checkBowItem(b->mEquipItem) ||
        b->mEquipItem == ww::dItemNo_HOOKSHOT_e)) {
    return nullptr;
  }
  // (on Epona, the bow view just over: ww_horse.inc)
  if (ww::zm_horse_fp_hold_after()) {
    return nullptr;
  }
  // dev: which of cl's materials show
  if (const char* dev = std::getenv("ZM_DEV_FPMATS")) {
    return dev;
  }
  // only his sleeves: his arms are placed for the camera (fp_arm_install), so
  // they reach the edges of the view; his tunic ('ear' in HD cl's shifted
  // names) showed as a flap there
  return "sleeve";
}

// In first person WW draws nothing of him (checkPlayerNoDraw). Wind Waker HD
// keeps his hands and his bow in view while he aims it (recorded 2026-10-14,
// _ref/wwhd_bow): those two models only (his whole body from behind the head
// showed the back of his eyes and hat).
// As ww_body_draw_list, for that view: his hands and his bow or hookshot;
// returns 0 when he holds neither.
int ww_body_draw_list_first_person(J3DModel** out, bool* update, bool* effect,
                                   int max) {
  ww::daPy_lk_c* b = g_body;
  // his first-person items as Wind Waker HD shows them: the bow, and the
  // hookshot in his hand
  if (!b || max < 2 || !b->mpEquipItemModel ||
      !(b->checkBowItem(b->mEquipItem) ||
        b->mEquipItem == ww::dItemNo_HOOKSHOT_e)) {
    return 0;
  }
  // (on Epona, the bow view just over: ww_horse.inc)
  if (ww::zm_horse_fp_hold_after()) {
    return 0;
  }
  b->setDrawHandModel();
  ww_hookshot_tip(b);
  update[0] = update[1] = false;
  effect[0] = effect[1] = false;
  out[0] = b->mpHandsModel;
  out[1] = b->mpEquipItemModel;
  // the Double Clawshot firing from the right: that hookshot in view instead
  // (its hand is placed for the camera: fp_cb)
  if (ww::g_zmHookRight) {
    if (J3DModel* h2 = ww_hook2_model(b)) {
      out[1] = h2;
    }
  }
  return 2;
}

// The body is not a TP process: its scene state (collision, events, resources)
// went away with the old scene, so only its memory is released here (tww's
// playerDelete would touch that state).
void ww_body_destroy() {
  ww::zm_actors_destroy();  // his item actors go with him
  if (g_body) {
    ww_particles_clear();  // his emitters hold callbacks inside the body
    if (g_body->heap) {
      mDoExt_destroySolidHeap(g_body->heap);
    }
    g_body = nullptr;
  }
  if (g_bodyMem) {
    if (g_hdLink.heap()) {
      g_hdLink.heap()->free(g_bodyMem);
    }
    g_bodyMem = nullptr;
  }
  g_bodyFailed = false;
  g_footFxReady = false;  // its collision pointer was the old body's
  ww::zm_cs_face_reset();
  ww::zm_dead_reset();
  ww::zm_goroncatch_reset();
  g_owner = fpcM_ERROR_PROCESS_ID_e;
  ww_bridge_set(nullptr, nullptr);
}

}  // namespace zm

// HD Link's toon light for TP models shaded like him (ww_sling.inc
// zm_toon_model_data)
J3DLightObj* ww::zm_toon_light() {
  return const_cast<J3DLightObj*>(::zm::g_hdLink.toon_light());
}
